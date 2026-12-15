// FAST: unpacking the Android game pack on the phone (runtime/androidimport.c; the pack: runtime/androidexport.h)
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// A .fastpack already on the phone (the app's folder, then Download): its path into out, false when none
bool androidimport_find(char *out, size_t n);
// Unpacks src (a path, or the system file picker's content:// link) into dst (its old contents removed first), after
// checking the pack is for this app's version. progress(done, total bytes) now and then. false: why (one line).
bool androidimport_run(const char *src, const char *dst, void (*progress)(uint64_t done, uint64_t total),
                       bool (*cancelled)(void), char *why, size_t why_size);

#ifdef __cplusplus
}
#endif
