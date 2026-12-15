// FAST: the phone's side of the Android game pack (runtime/androidexport.h): the .fastpack the PC launcher made is
// unpacked into the app's game folder - the game code library for the phone and the player's exefs/ and romfs/ - and
// the game then plays as if it had been set up here. Nothing is built on the phone.
#include "androidimport.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "androidexport.h"
#include "gamelib.h"
#include "paths.h"
#include "platform.h"
#include "rt.h"
#include "zipfile.h"
#ifdef __ANDROID__
#include "platform/android_storage.h"
#endif

static bool has_ext(const char *name, const char *ext) {
    size_t n = strlen(name), e = strlen(ext);
    return n > e && !strcasecmp(name + n - e, ext);
}

// The newest .fastpack in dir (path into out), or false
static bool newest_in(const char *dir, char *out, size_t n, time_t *best) {
    DIR *d = opendir(dir);
    if (!d) return false;
    bool found = false;
    for (struct dirent *e; (e = readdir(d));) {
        if (!has_ext(e->d_name, ANDROID_PACK_EXT)) continue;
        char p[1200];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0 || !S_ISREG(st.st_mode) || st.st_mtime < *best) continue;
        *best = st.st_mtime;
        snprintf(out, n, "%s", p);
        found = true;
    }
    closedir(d);
    return found;
}

bool androidimport_find(char *out, size_t n) {
    // the app's own folder (Android/data/<app>/files: reachable from a PC over USB, no permission needed), then
    // Download (readable only where the phone lets apps list it)
    time_t best = 0;
    bool found = newest_in(rt_data_root(), out, n, &best);
    found |= newest_in("/storage/emulated/0/Download", out, n, &best);
    found |= newest_in("/sdcard/Download", out, n, &best);
    return found;
}

bool androidimport_run(const char *src, const char *dst, void (*progress)(uint64_t done, uint64_t total),
                       bool (*cancelled)(void), char *why, size_t why_size) {
    FILE *picked = NULL;
#ifdef __ANDROID__
    if (!strncmp(src, "content://", 10)) {
        // The picker grants access to the descriptor. Reopening it by path can fail.
        int fd = android_open_uri(src);
        if (fd < 0 || !(picked = fdopen(fd, "rb"))) {
            if (fd >= 0) close(fd);
            snprintf(why, why_size, "Can't open this file. Select the .fastpack from Downloads.");
            return false;
        }
        if (fseeko(picked, 0, SEEK_SET)) {
            fclose(picked);
            snprintf(why, why_size, "Copy the .fastpack to Downloads first, then select the local file.");
            return false;
        }
    }
#endif
    char zwhy[256];
    ZipReader *z = picked ? zip_open_stream(picked, zwhy, sizeof zwhy) : zip_open(src, zwhy, sizeof zwhy);
    if (!z) {
        if (picked) fclose(picked);
        snprintf(why, why_size, "Can't read this game pack (%s)", zwhy);
        return false;
    }
    bool ok = false;
    int m = zip_find(z, ANDROID_PACK_MANIFEST);
    size_t ms = 0;
    char *man = m >= 0 ? (char *)zip_read(z, m, &ms) : NULL;
    const char *lib = man ? strstr(man, "\nlibrary ") : NULL;
    if (!man || strncmp(man, "FAST game pack\n", 15) || !lib) {
        snprintf(why, why_size, "Not a FAST game pack");
        goto out;
    }
    // the library must be this app's: made by the same FAST version (its id: GAMELIB_ID-<the game's build>)
    lib += 9;
    if (strncmp(lib, GAMELIB_ID, strlen(GAMELIB_ID)) || lib[strlen(GAMELIB_ID)] != '-') {
        snprintf(why, why_size, "This pack is for another version of the app: make it again with the matching FAST Fusion on the PC");
        goto out;
    }
    // the old game folder goes first (a pack from another version may lay out other files)
    plat_remove_tree(dst);
    mkdir(dst, 0755);
    uint64_t total = 0, done = 0;
    int count = zip_count(z);
    for (int i = 0; i < count; i++) {
        ZipEntry e;
        if (zip_entry_at(z, i, &e)) total += e.size;
    }
    for (int i = 0; i < count; i++) {
        if (cancelled && cancelled()) { snprintf(why, why_size, "Cancelled"); goto out; }
        ZipEntry e;
        if (!zip_entry_at(z, i, &e)) { snprintf(why, why_size, "The pack is damaged"); goto out; }
        if (!strcmp(e.name, ANDROID_PACK_MANIFEST)) continue;
        if (!zip_extract_one(z, i, dst, zwhy, sizeof zwhy)) {
            LOG("[androidimport] %s\n", zwhy);
            snprintf(why, why_size, "Couldn't unpack %s (%s)", e.name, zwhy);
            goto out;
        }
        done += e.size;
        if (progress) progress(done, total);
    }
    // the folder counts as one the launcher unpacked (fast_game_files.inc UNPACK_MARKER / UNPACK_VERSION)
    char mark[1200];
    snprintf(mark, sizeof mark, "%s/unpacked.txt", dst);
    FILE *f = fopen(mark, "wb");
    if (f) fputs("1\n", f), fclose(f);
    LOG("[androidimport] %s -> %s: %d entries, %.0f MB\n", src, dst, count, (double)total / 1e6);
    ok = true;
out:
    free(man);
    zip_close(z);
    if (picked) fclose(picked);
    if (!ok && strcmp(why, "Cancelled")) LOG("[androidimport] failed: %s\n", why);
    return ok;
}
