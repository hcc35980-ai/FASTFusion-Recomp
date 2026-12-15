// FAST: the Android game pack (runtime/androidexport.h), on any desktop: the game code library for the phone, built by
// runtime/gamebuild.c GAMEBUILD_ANDROID, and the player's game files, in one zip-format file the app unpacks
// (runtime/androidimport.c). Modelled on runtime/iosexport.c (LAS Recomp's iOS export).
#include "androidexport.h"

#include <dirent.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <SDL3/SDL_cpuinfo.h>

#include "gamebuild.h"
#include "gamelib.h"
#include "paths.h"
#include "platform.h"
#include "romfs_build.h"
#include "rt.h"
#include "zipfile.h"

#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

void androidexport_build_dir(char *out, size_t n) { snprintf(out, n, "%s" SEP "cache" SEP "android-build", rt_data_root()); }

void androidexport_default_path(char *out, size_t n) {
#ifdef _WIN32
    const char *home = getenv("USERPROFILE");
#else
    const char *home = getenv("HOME");
#endif
    snprintf(out, n, "%s" SEP "Downloads" SEP "FAST Fusion-Android" ANDROID_PACK_EXT, home && *home ? home : ".");
}

// The build's folder (<data root>/cache/android-build) with a copy of the game's exefs files (the generator's input),
// as iosexport.c's ios_dir does; exefs and romfs (where the player's files are) come back for the pack.
static bool android_dir(const char *game_dir, char *out, size_t n, char *exefs, size_t ne, char *romfs, size_t nr,
                        char *why, size_t why_size) {
    bool unusable = false;
    romfs_find_game(game_dir, exefs, ne, romfs, nr, &unusable);
    if (*exefs && !*romfs) {  // (romfs_find_game knows LAS's data root, region_common: FAST's romfs sits beside exefs)
        char up[2300];
        snprintf(up, sizeof up, "%s" SEP ".." SEP "romfs", exefs);
        struct stat st;
        if (stat(up, &st) == 0 && S_ISDIR(st.st_mode)) snprintf(romfs, nr, "%s", up);
    }
    if (!*exefs || !*romfs) {
        snprintf(why, why_size, unusable ? "that folder holds game packages (.xci / .nsp / .nca), not the game's files"
                                         : "no game files in that folder (exefs with main, and romfs)");
        return false;
    }
    char parent[1100];
    snprintf(parent, sizeof parent, "%s" SEP "cache", rt_data_root());
    mkdir(parent, 0755);
    androidexport_build_dir(out, n);
    mkdir(out, 0755);
    char to[1100], main_nso[1200], src_main[2300];
    snprintf(to, sizeof to, "%s" SEP "exefs", out);
    snprintf(main_nso, sizeof main_nso, "%s" SEP "main", to);
    snprintf(src_main, sizeof src_main, "%s" SEP "main", exefs);
    struct stat a, b;
    bool same = stat(main_nso, &a) == 0 && stat(src_main, &b) == 0 && a.st_size == b.st_size && a.st_mtime == b.st_mtime;
    if (!same) {
        plat_remove_tree(to);
        mkdir(to, 0755);
        static const char *const names[] = {"main", "main.npdm", "sdk", "rtld", "subsdk0", "subsdk1", "subsdk2", "subsdk3"};
        for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
            char from[2300], dst[1200];
            snprintf(from, sizeof from, "%s" SEP "%s", exefs, names[i]);
            snprintf(dst, sizeof dst, "%s" SEP "%s", to, names[i]);
            struct stat st;
            if (stat(from, &st) != 0) continue;
            if (!romfs_copy_file(from, dst)) { snprintf(why, why_size, "can't copy the game's %s into %s", names[i], out); return false; }
        }
    }
    LOG("[androidexport] exefs %s -> %s%s\n", exefs, to, same ? " (there already)" : "");
    return true;
}

// ------------------------------------------------------------------ the pack's files
typedef struct {
    char **name, **path;  // zip entry name (forward slashes), file on disk
    uint64_t *size, total;
    int n, cap;
} FileList;

static void list_add(FileList *l, const char *name, const char *path, uint64_t size) {
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 256;
        l->name = realloc(l->name, sizeof *l->name * l->cap);
        l->path = realloc(l->path, sizeof *l->path * l->cap);
        l->size = realloc(l->size, sizeof *l->size * l->cap);
    }
    l->name[l->n] = strdup(name), l->path[l->n] = strdup(path), l->size[l->n] = size;
    l->total += size;
    l->n++;
}

static void list_free(FileList *l) {
    for (int i = 0; i < l->n; i++) free(l->name[i]), free(l->path[i]);
    free(l->name), free(l->path), free(l->size);
    memset(l, 0, sizeof *l);
}

// every file under dir, as prefix/<relative path> (sorted per folder, so two packs of the same files list alike)
static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static bool list_tree(FileList *l, const char *dir, const char *prefix) {
    DIR *d = opendir(dir);
    if (!d) return false;
    char **names = NULL;
    int n = 0, cap = 0;
    for (struct dirent *e; (e = readdir(d));) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (n == cap) cap = cap ? cap * 2 : 64, names = realloc(names, sizeof *names * cap);
        names[n++] = strdup(e->d_name);
    }
    closedir(d);
    if (n) qsort(names, (size_t)n, sizeof *names, cmp_str);
    bool ok = true;
    for (int i = 0; i < n; i++) {
        char path[2400], name[2400];
        snprintf(path, sizeof path, "%s" SEP "%s", dir, names[i]);
        snprintf(name, sizeof name, "%s/%s", prefix, names[i]);
        struct stat st;
        if (ok && stat(path, &st) == 0) {
            if (S_ISDIR(st.st_mode)) ok = list_tree(l, path, name);
            else if (S_ISREG(st.st_mode)) list_add(l, name, path, (uint64_t)st.st_size);
        }
        free(names[i]);
    }
    free(names);
    return ok;
}

// ------------------------------------------------------------------ the export
// One 0-1 across it: the game code build fills the first BUILD_SHARE, writing the pack the rest (by bytes).
#define BUILD_SHARE 0.6
static void (*g_outer_progress)(double, const char *);
static void build_progress(double f, const char *step) {
    if (g_outer_progress) g_outer_progress(f * BUILD_SHARE, step);
}

bool androidexport_run(const char *game_dir, const AndroidExportOpts *o, char *why, size_t why_size) {
    uint64_t t0 = plat_now_ns();
    // 1. the game code library for the phone (<data root>/cache/android-build/lasgame.so; its own build cache)
    char dir[1100], exefs[2200], romfs[2200];
    g_outer_progress = o->progress;
    GameBuildOpts b = {o->progress ? build_progress : NULL, o->jobs, o->cancelled, GAMEBUILD_ANDROID, NULL};
    bool built = android_dir(game_dir, dir, sizeof dir, exefs, sizeof exefs, romfs, sizeof romfs, why, why_size) &&
                 gamebuild_run(dir, &b, why, why_size);
    g_outer_progress = NULL;
    if (!built) return false;

    // 2. the pack: the manifest, the library and its id, the player's exefs and romfs (stored: the game's data is
    //    compressed already, and the phone unpacks it faster)
    char lib[1100], id[1200], idtext[128] = "";
    snprintf(lib, sizeof lib, "%s" SEP "lasgame.so", dir);
    snprintf(id, sizeof id, "%s.id", lib);
    FILE *idf = fopen(id, "rb");
    if (idf) {
        size_t k = fread(idtext, 1, sizeof idtext - 1, idf);
        fclose(idf);
        idtext[k] = 0;
        idtext[strcspn(idtext, "\r\n")] = 0;
    }
    FileList files = {0};
    list_add(&files, "lasgame.so", lib, 0);
    list_add(&files, "lasgame.so.id", id, 0);
    if (!list_tree(&files, exefs, "exefs") || !list_tree(&files, romfs, "romfs")) {
        list_free(&files);
        snprintf(why, why_size, "couldn't read the game files in %s", game_dir);
        return false;
    }
    char tmp[1200], manifest[1200], zwhy[256];
    snprintf(tmp, sizeof tmp, "%s.tmp", o->out_pack);
    snprintf(manifest, sizeof manifest, "%s" SEP ANDROID_PACK_MANIFEST, dir);
    FILE *mf = fopen(manifest, "wb");
    if (mf) {
        // (format, the library's id - the app checks it against its own before unpacking 4 GB - and the file count)
        fprintf(mf, "FAST game pack\nformat %d\nlibrary %s\nfiles %d\n", ANDROID_PACK_FORMAT, idtext, files.n);
        fclose(mf);
    }
    ZipWriter *w = zip_create(tmp, zwhy, sizeof zwhy);
    if (!w) { list_free(&files); snprintf(why, why_size, "can't write %s: %s", tmp, zwhy); return false; }
    bool ok = zip_add_file(w, ANDROID_PACK_MANIFEST, manifest, true);
    uint64_t done = 0;
    for (int i = 0; i < files.n && ok; i++) {
        if (o->cancelled && o->cancelled()) { ok = false; break; }
        bool small = files.size[i] < (1u << 20);  // (the library and small files: compressed)
        ok = zip_add_file(w, files.name[i], files.path[i], small || i < 2);
        if (!ok) LOG("[androidexport] couldn't add %s\n", files.path[i]);
        done += files.size[i];
        if (o->progress && (i % 16 == 0 || i == files.n - 1))
            o->progress(BUILD_SHARE + (1 - BUILD_SHARE) * (files.total ? (double)done / (double)files.total : 1),
                        "Writing the game pack...");
    }
    ok = zip_finish(w) && ok;
    int count = files.n;
    list_free(&files);
    if (!ok) {
        remove(tmp);
        snprintf(why, why_size, "%s", o->cancelled && o->cancelled() ? "Cancelled." : "couldn't write the game pack (is the disk full?)");
        return false;
    }
    // Keep the previous pack until the completed sibling file can replace it.
    if (o->cancelled && o->cancelled()) {
        remove(tmp);
        snprintf(why, why_size, "Cancelled.");
        return false;
    }
#ifdef _WIN32
    bool replaced = MoveFileExA(tmp, o->out_pack, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    bool replaced = rename(tmp, o->out_pack) == 0;
#endif
    if (!replaced) {
        snprintf(why, why_size, "Could not save the pack. Close any app using the file and check folder permissions.");
        remove(tmp);
        return false;
    }
    struct stat st;
    double mb = stat(o->out_pack, &st) == 0 ? (double)st.st_size / 1e6 : 0;
    LOG("[androidexport] %s (%.0f MB, %d files, library %s) in %.0fs\n", o->out_pack, mb, count, idtext,
        (double)(plat_now_ns() - t0) / 1e9);
    if (o->progress) o->progress(1, "Done");
    return true;
}

// ------------------------------------------------------------------ the command line
static void cli_say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void cli_say(const char *fmt, ...) {
    char line[1400];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof line - 1, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n >= (int)sizeof line - 1) n = (int)sizeof line - 2;
    fprintf(stderr, "%s\n", line);
    line[n] = '\n', line[n + 1] = 0;
    plat_cli_write(line, (size_t)n + 1);
}

static void cli_progress(double f, const char *step) {
    static int last = -1;
    int pct = (int)(f * 100);
    if (pct != last) { last = pct; cli_say("[androidexport] %3d%% %s", pct, step); }
}

bool androidexport_run_cli(const char *game_dir) {
    char why[512], out[1100];
    const char *e = getenv("LARECOMP_ANDROID_OUT");
    if (e && *e) snprintf(out, sizeof out, "%s", e);
    else androidexport_default_path(out, sizeof out);
    int cores = plat_cpu_count();
    if (cores < 1) cores = SDL_GetNumLogicalCPUCores();
    AndroidExportOpts o = {cli_progress, NULL, cores > 1 ? cores : 1, out};
    if (!androidexport_run(game_dir, &o, why, sizeof why)) { cli_say("[androidexport] failed: %s", why); return false; }
    cli_say("[androidexport] wrote %s", out);
    return true;
}

// Component revision for offline build identification.
const char *fusion_export_revision(void) { return "c3dbaed032"; }
