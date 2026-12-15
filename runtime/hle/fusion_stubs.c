// FAST Fusion (Switch 2, SDK 20): SDK calls answered on the host, because the lifted SDK would send them to
// system interfaces this runtime does not provide.
#include "../hle.h"

// nn::oe graphics scale (Switch 2: the system can change the render scale and tell the game). The host never changes
// it, so there is nothing to enable.
HLE_FUNC("_ZN2nn2oe42SetGraphicsScaleChangedNotificationEnabledEb", oe_set_graphics_scale_notify) { (void)c; }
// The SDK maps the system's scale 10 / 20 / 30 to GraphicsScale 0 / 1 / 2. 1 is a guess (the middle one): revisit
// once the renderer runs and the resolutions the game picks for each value are known.
HLE_FUNC("_ZN2nn2oe23GetCurrentGraphicsScaleEv", oe_get_graphics_scale) { c->x[0] = 1; }

// Docked / handheld. SDK 20 caches these behind a "mode changed" system event that this runtime's applet service
// does not hand out, so the SDK's own version polled a bad handle forever. A PC is always docked (TV mode,
// OperationMode 1) at full performance (PerformanceMode 1, Boost).
HLE_FUNC("_ZN2nn2oe16GetOperationModeEv", oe_get_operation_mode) { c->x[0] = 1; }
HLE_FUNC("_ZN2nn2oe18GetPerformanceModeEv", oe_get_performance_mode) { c->x[0] = 1; }

// nn::vi::QueryDisplayBufferMaxResolution(BufferMaxResolution *out, const Display *): the largest framebuffer the
// display path takes right now, an enum 0..3 the SDK gets from a vi event this runtime does not have (the SDK's own
// version failed and the game aborted on its Result). 1 is a guess, as with the graphics scale above.
HLE_FUNC("_ZN2nn2vi31QueryDisplayBufferMaxResolutionEPNS0_19BufferMaxResolutionEPKNS0_7DisplayE", vi_query_buffer_max_res) {
    *(uint32_t *)(uintptr_t)c->x[0] = 1;
    c->x[0] = 0;
}

// HDR output (Switch 2). The host window is SDR: no HDR, and the luminance metadata the game would attach to its
// layer goes nowhere (the SDK's own versions call through the vi layer object, which is a bare handle here).
HLE_FUNC("_ZN2nn2vi21QueryDisplayHdrStatusEPbPNS0_15HdrOutputFormatEPtPKNS0_7DisplayE", vi_query_hdr_status) {
    if (c->x[0]) *(uint8_t *)(uintptr_t)c->x[0] = 0;
    if (c->x[1]) *(uint32_t *)(uintptr_t)c->x[1] = 0;
    if (c->x[2]) *(uint16_t *)(uintptr_t)c->x[2] = 0;
    c->x[0] = 0;
}
HLE_FUNC("_ZN2nn2vi25QueryDisplayHdrPaperWhiteEPtPKNS0_7DisplayE", vi_query_hdr_paper_white) {
    if (c->x[0]) *(uint16_t *)(uintptr_t)c->x[0] = 200;
    c->x[0] = 0;
}
HLE_FUNC("_ZN2nn2vi52SetLayerNextHdrExtendedContentLuminanceRangeMetadataEPNS0_5LayerEtt", vi_set_hdr_ext_meta) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn2vi52SetLayerNextHdrStandardContentLuminanceRangeMetadataEPNS0_5LayerEtt", vi_set_hdr_std_meta) { c->x[0] = 0; }

// The message the system shows if the application dies: nothing reads it here.
HLE_FUNC("_ZN2nn2os21SetDyingMessageRegionEmm", os_set_dying_message_region) { (void)c; }

// Switch 2 "aud:u" (system volume auto-tune): no such thing on the host.
HLE_FUNC("_ZN2nn5audio40SetDeviceOutputVolumeAutoTuneModeEnabledEb", audio_set_auto_tune) { c->x[0] = 0; }

// The engine's frame-rate switch (main 0x120ce0, user 2026-12-12: a steady 30 that plays at full speed): it asks the
// display's refresh rate (nn::vi::RefreshRate, an int in Hz; 120 lets the game offer 120, anything else is taken as
// 60) and, when its scripts ask for a rate below that, sets the layer to show a frame every so many vsyncs:
// SetLayerExtendedSwapInterval(layer, 1, rate). The host display is treated as 60 Hz; the rate becomes the present
// interval the frame limiter waits out (vulkan/device.c frame_limit), as nvnWindowSetPresentInterval's does.
HLE_FUNC("_ZN2nn2vi30QueryDisplayCurrentRefreshRateEPNS0_11RefreshRateEPKNS0_7DisplayE", vi_query_refresh_rate) {
    if (c->x[0]) *(int32_t *)(uintptr_t)c->x[0] = 60;
    c->x[0] = 0;
}
HLE_FUNC("_ZN2nn2vi28SetLayerExtendedSwapIntervalEPNS0_5LayerEii", vi_set_layer_ext_swap_interval) {
    extern int g_present_interval;
    int rate = (int)c->x[2];
    int iv = rate > 0 ? (60 + rate / 2) / rate : 1;
    g_present_interval = iv < 1 ? 1 : iv > 4 ? 4 : iv;
    LOG("[vi] layer swap interval: %d fps -> a frame every %d vsyncs\n", rate, g_present_interval);
    c->x[0] = 0;
}

// Desktop-generated packs call these hooks. Mobile keeps the original vignette and chromatic strengths.
#ifdef __ANDROID__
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
    return off ? 0.0f : v;
}

float fusion_fx_chromatic(float v) {
    static int off = -1;
    if (off < 0) off = env_off("LARECOMP_NO_CHROMATIC");
    return off ? 0.0f : v;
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


#endif
