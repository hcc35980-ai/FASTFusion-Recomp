// FAST: the Android game pack, made on the desktop (the launcher's "Build for Android"). The phone app (the release's
// APK, the same for everyone, no game code in it) is handed one file: the game code library built here for the phone
// (runtime/gamebuild.c GAMEBUILD_ANDROID) and the player's own game files (exefs/, romfs/). The app unpacks it into its
// game folder and plays - nothing is built on the phone. The pack holds the player's game: it is theirs, never to share.
#pragma once
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// The pack's file name extension and the name of its manifest entry (runtime/androidimport.c reads it on the phone)
#define ANDROID_PACK_EXT ".fastpack"
#define ANDROID_PACK_MANIFEST "fastpack.txt"
#define ANDROID_PACK_FORMAT 1

typedef struct {
    void (*progress)(double fraction, const char *step);  // now and then, from the calling thread
    bool (*cancelled)(void);                              // optional
    int jobs;                                             // compiler processes at once
    const char *out_pack;                                 // where to write it (an existing file is replaced)
} AndroidExportOpts;

// Builds the library (minutes) from game_dir (any folder setup would accept) and writes the pack. The build's files go
// to <data root>/cache/android-build; game_dir isn't written to. false: why says what went wrong (details in the log).
bool androidexport_run(const char *game_dir, const AndroidExportOpts *o, char *why, size_t why_size);
// Where the launcher suggests saving it (~/Downloads/FAST Fusion-<version>-Android.fastpack)
void androidexport_default_path(char *out, size_t n);
// The Android build's folder in the data root (its exefs copy, .gamebuild/, library)
void androidexport_build_dir(char *out, size_t n);
// `lasrecomp --build-android [game files]` (runtime/main.c): without a window, progress on stderr, to
// androidexport_default_path or LARECOMP_ANDROID_OUT=<path>
bool androidexport_run_cli(const char *game_dir);

#ifdef __cplusplus
}
#endif
