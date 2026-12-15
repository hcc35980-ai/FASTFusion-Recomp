// FAST Fusion 1.4: what the game code patches of tools/patches_fusion.py ask, and a change to its script file.
//
// Picture effects: the game copies its tone mapper's settings (C3dFxHdrTonemap) and its motion blur's
// (C3dFxMotionblur) into their shaders every frame. The copies of three of them come here: the vignette's strength, the
// chromatic aberration's scale and the motion blur's stretch. A setting that is off gives 0 instead (no darkened
// corners, no colour fringes, no blur), so a change shows at the next frame.
//
// Keeping game speed when frames are slow: the game steps its world in fixed 60 Hz updates and draws after each one
// (every second one in its 30 fps mode). A frame that takes longer than that plays in slow motion. Before each update the
// engine stores whether that update draws (bit 1 of the flags at +0x68 of its timer, by the mode at +0x64: 0 every
// update, 4 every second one); fusion_frame_draw decides instead: when the time since the last drawn frame is more than
// the updates it covered, up to 4 updates run for one drawn frame, so the race keeps real time. LARECOMP_FRAME_SKIP=0
// turns it off. Pauses and loads (over 150 ms) are not made up for.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "../platform.h"
#include "../rt.h"
#include "../settings.h"

static bool env_off(const char *name) { const char *e = getenv(name); return e && *e && strcmp(e, "0"); }

float fusion_fx_vignette(float v) {
    static int off = -1;
    if (off < 0) off = env_off("LARECOMP_NO_VIGNETTE");
    return off || !g_settings.vignette ? 0.0f : v;
}

float fusion_fx_chromatic(float v) {
    static int off = -1;
    if (off < 0) off = env_off("LARECOMP_NO_CHROMATIC");
    return off || !g_settings.chromatic_aberration ? 0.0f : v;
}

float fusion_fx_motion_blur(float v) {
    static int off = -1;
    if (off < 0) off = env_off("LARECOMP_NO_MOTION_BLUR");
    return off || !g_settings.motion_blur ? 0.0f : v;
}

// ------------------------------------------------------------------ keeping game speed

#define TICK_NS (1000000000.0 / 60.0)
#define MAX_UPDATES 4

uint32_t fusion_frame_draw(uint32_t mode, uint32_t flags) {
    static int on = -1, stats = -1;
    if (on < 0) {
        const char *e = getenv("LARECOMP_FRAME_SKIP");
        on = !e || atoi(e) != 0;
        stats = env_off("LARECOMP_FRAME_STATS");
        LOG("[frames] keeping game speed on slow frames: %s\n", on ? "on" : "off (LARECOMP_FRAME_SKIP=0)");
    }
    static uint64_t group_start;  // when the current drawn frame's updates began (0: start again)
    static double behind;         // how far real time is ahead of game time, ns
    static int left;              // updates still to run before the one that draws
    static uint64_t stat_at, n_updates, n_drawn;
    uint64_t now = plat_now_ns();
    if (stats) {
        if (!stat_at) stat_at = now;
        if (now - stat_at >= 5000000000ull) {
            double s = (double)(now - stat_at) * 1e-9;
            LOG("[frames] %.1f updates/s, %.1f drawn/s\n", n_updates / s, n_drawn / s);
            stat_at = now, n_updates = n_drawn = 0;
        }
        n_updates++;
    }
    int per = mode == 4 ? 2 : 1;  // the updates a drawn frame normally covers
    if (!on || (mode != 0 && mode != 4)) {
        group_start = 0, left = 0;
        if (stats && (flags & 2)) n_drawn++;
        return flags;
    }
    if (left == 0) {  // a new drawn frame: how many updates it covers
        if (!group_start || now - group_start > 150000000ull) behind = 0;
        else behind += (double)(now - group_start) - per * TICK_NS;
        if (behind < -2 * TICK_NS) behind = -2 * TICK_NS;
        if (behind > MAX_UPDATES * TICK_NS) behind = MAX_UPDATES * TICK_NS;
        left = per;
        while (behind >= TICK_NS && left < MAX_UPDATES) left++, behind -= TICK_NS;
        group_start = now;
    }
    if (--left) return flags & ~2u;
    if (stats) n_drawn++;
    return flags | 2u;
}

// Debug: LARECOMP_DEBUG_RENDER_FPS=n makes each presented frame take at least 1/n s (5-60), a slow PC to test the above
// with. Called by every present (nvn/pace.c pace_frame).
void fusion_debug_slow_present(void) {
    static int fps = -1;
    static uint64_t last;
    if (fps < 0) {
        const char *e = getenv("LARECOMP_DEBUG_RENDER_FPS");
        fps = e ? atoi(e) : 0;
        if (fps < 5 || fps > 60) fps = 0;
        else LOG("[frames] debug: presents held to %d per second\n", fps);
    }
    if (!fps) return;
    uint64_t due = last + 1000000000ull / (uint64_t)fps;
    if (last && plat_now_ns() < due) plat_sleep_until_ns(due);
    last = plat_now_ns();
}

// ------------------------------------------------------------------ the game's pool of reusable render targets
// Before the game appends a texture to the pool (an array of 24-byte entries {u32 kind; u64 texture at +8; u32 frames
// left at +16}: +8 the array, +16 its size in bytes), entries of that same texture are taken out. The game sometimes gives
// a target back twice (the first frame of a 3D picture as large as the finished one); two users then got it from the
// pool, and one of them used it after it was deleted. Returns the size, which the patched instruction loads.
uint64_t fusion_tex_give_back(uint64_t pool, uint64_t texture) {
    uint64_t *size = (uint64_t *)(uintptr_t)(pool + 16);
    uint8_t *e = (uint8_t *)(uintptr_t)*(uint64_t *)(uintptr_t)(pool + 8);
    uint64_t n = *size / 24;
    if (!e) return *size;
    for (uint64_t i = 0; i < n;) {
        if (*(uint64_t *)(e + i * 24 + 8) == texture) {
            static int logged;
            if (logged++ < 4) LOG("[fusion] render target %llx given back twice: the older pool entry is taken out\n", (unsigned long long)texture);
            memmove(e + i * 24, e + (n - 1) * 24, 24);
            n--;
        } else i++;
    }
    return *size = n * 24;
}

// ------------------------------------------------------------------ busy waits (tools/patches_fusion.py SPINS)
void rt_spin_pause(void) {
#if defined(__x86_64__) || defined(_M_X64)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    __asm__ volatile("yield");
#endif
}

// ------------------------------------------------------------------ the script file (testing only)
// LARECOMP_AI_DRIVE=1: the computer drives the player's ship (the camera and HUD stay on it), so hidden test races
// finish their laps. sVehicle::isBot (romfs scripts/scripts.vma, FAST Fusion 1.4) answers "no" for the player: its
// return of 0 becomes 1. A script file that differs there is left alone. Called with each read of the file.
void fusion_scripts_read(void *data, uint64_t offset, uint64_t size) {
    extern bool fusion_boost_session;
    // FAST Fusion 1.4 only. Refill phaseEnergy on the human path in processBoost.
    // Reuse the zero in slot 8 and branch directly on isBot, freeing 14 bytes.
    // All branch destinations and the original track files remain unchanged.
    const uint64_t start = 0x81480, length = 0x1a8;
    if (fusion_boost_session && offset <= start && size >= start - offset + length) {
        uint8_t *code = (uint8_t *)data + (start - offset);
        uint64_t digest = UINT64_C(14695981039346656037);
        for (size_t k = 0; k < length; k++) digest = (digest ^ code[k]) * UINT64_C(1099511628211);
        if (digest == UINT64_C(0xc799268460b41274)) {
            memmove(code + 0x1e, code + 0x25, 28);
            const uint8_t refill[] = {
                0x06, 0, 0, 0x8b, 0,         // bot -> original update
                0x26, 0, 0, 0, 0, 128, 63,  // scratch float = 1.0
                0x31, 0, 0, 4, 0, 96, 1     // stats.phaseEnergy = scratch
            };
            memcpy(code + 0x3a, refill, sizeof refill);
            code[0xe2] = 8;
            LOG("[fusion] Unlimited Boost practice enabled\n");
        } else LOG("[fusion] Unrecognized script version, boost unchanged\n");
    }
    const uint64_t at = 0x901b1;
    // Fingerprint only the patch site. Reject an unfamiliar version or a partial read.
    if (!env_off("LARECOMP_AI_DRIVE") || offset > at || size < at - offset + 19) return;
    uint8_t *p = (uint8_t *)data + (at - offset);
    uint64_t hash = UINT64_C(14695981039346656037);
    for (int i = 0; i < 19; i++) hash = (hash ^ p[i]) * UINT64_C(1099511628211);
    if (hash != UINT64_C(0xc483ad7f35569df4) || p[14] != 0) {
        LOG("[fusion] AI driving: unknown script file, left alone\n");
        return;
    }
    p[14] = 1;
    LOG("[fusion] AI driving: the computer drives the player's ship\n");
}
