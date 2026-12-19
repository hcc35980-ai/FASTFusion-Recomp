// Shared values and conversions for the launcher and the in-game menu.
namespace FusionDisplay {
#if defined(__linux__) && !defined(__ANDROID__)
static const char *const k_present[] = {"Auto", "FIFO (VSync)", "Mailbox", "Immediate"};
static const char *present_help = "FIFO waits for refresh. Mailbox shows the newest frame. Immediate can tear. Unsupported modes and frame generation use FIFO.";
#endif
static const char *const k_deadzone[] = {"Off", "5%", "10%", "15%", "20%", "25%", "30%"};
static const char *deadzone_help = "Ignore left-stick drift. Try 5% first. Leave off if Steam Input already corrects drift.";
static const char *const k_gpu[] = {"Auto", "Prefer integrated", "Driver order"};
static const char *const k_aniso[] = {"Game default", "2x", "4x", "8x", "16x"};
static const char *gpu_help = "Auto prefers a dedicated GPU. Driver order follows Vulkan. Close and reopen the app to switch GPUs.";
static const char *aniso_help = "Improve road texture clarity at an angle. Higher levels can cost GPU time. Applies on next game start.";
static int aniso_get() {
    for (int i = 1; i <= 4; ++i) if (g_settings.fusion_aniso == (1 << i)) return i;
    return 0;
}
static void aniso_set(int i) {
    if (i >= 0 && i <= 4) g_settings.fusion_aniso = i ? (1 << i) : 0;
}
static const int resolution_modes[] = {RES_MATCH, RES_Q85, RES_Q75, RES_TWO_THIRDS, RES_Q50, RES_Q25, 2};
static constexpr int resolution_count = sizeof resolution_modes / sizeof resolution_modes[0];
static int res_get() {
    if (g_settings.res_auto) return 0;
    for (int i = 1; i < resolution_count; ++i) if (g_settings.res_mode == resolution_modes[i]) return i;
    return 0;
}
static void res_set(int i) {
    if (i < 0 || i >= resolution_count) return;
    g_settings.res_auto = false;
    g_settings.dyn_res = false;
    g_settings.res_mode = resolution_modes[i];
}
static int ups_get() { return g_settings.upscaler_auto ? 0 : g_settings.upscaler == UPSCALE_SHARP ? 2 : 1; }
static void ups_set(int i) {
    g_settings.upscaler_auto = i == 0;
    g_settings.upscaler = i == 0 ? g_default_upscaler : i == 2 ? UPSCALE_SHARP : UPSCALE_BILINEAR;
    g_settings.antialias = g_settings.upscaler == UPSCALE_BILINEAR ? AA_SMAA : AA_OFF;  // (anti-aliasing follows the upscaler)
}
static int overlay_get() { return g_settings.show_fps == FPS_OFF ? 0 : g_settings.fps_advanced ? 2 : 1; }
static void overlay_set(int i) {
    if (g_settings.fps_corner < FPS_TOP_LEFT || g_settings.fps_corner >= N_FPS_CORNERS) g_settings.fps_corner = FPS_TOP_LEFT;
    g_settings.show_fps = i ? g_settings.fps_corner : FPS_OFF;
    g_settings.fps_advanced = i == 2;
}
static void overlay_cycle() { overlay_set((overlay_get() + 1) % 3); }
const char *const k_res[] = {"Match window", "85%", "75%", "Two thirds", "50%", "25%", "2x supersampling"};
#ifdef __APPLE__
const char *const k_ups[] = {"Auto", "Bilinear", "MetalFX"};
static const char *const upscale_help = "MetalFX scales the image up when rendering below the window resolution.";
#else
const char *const k_ups[] = {"Auto", "Bilinear", "AMD FSR 1"};
static const char *const upscale_help = "Scale the rendered image to the window. AMD FSR 1 adds sharpening.";
#endif
const char *const k_overlay[] = {"Off", "Frame rate", "Detailed"};
static const char *const k_rates[] = {"Display refresh", "60 FPS", "50 FPS", "48 FPS", "45 FPS", "40 FPS", "36 FPS", "30 FPS"};
static const int k_caps[] = {0, 0, 50, 48, 45, 40, 36, 30};
static constexpr int rate_count = sizeof k_caps / sizeof k_caps[0];
static_assert(sizeof k_rates / sizeof k_rates[0] == rate_count, "frame rate labels");
static_assert(sizeof k_res / sizeof k_res[0] == resolution_count, "resolution labels");
static const char *const k_modes[] = {"Quality", "Pure", "Performance"};
static const char *const k_look[] = {"Default", "Vivid", "Racing", "Realistic", "Cinematic"};
static const char *const k_aspects[] = {"Fill screen", "Original 16:9"};
static const char *const k_places[] = {"Top left", "Top right", "Bottom left", "Bottom right"};
static const char *const k_drive[] = {"Off", "Semi", "Full"};
static const char *const rate_help = "Display refresh generates extra frames above 60 Hz when the GPU has time. Physics and the race clock stay at 60 updates per second. Choose a lower cap to reduce GPU load.";
static const char *const mode_help = "Quality balances sharpness and speed. Pure renders at full detail. Performance reduces GPU load. Applies at the next Play from the launcher.";
static const char *const drive_help = "Semi holds the throttle after three seconds. Brake or press Accelerate again to release it. Full accelerates throughout the race. You still steer.";
static int rate_get() {
    if (g_settings.frame_interp) return 0;
    for (int i = 2; i < rate_count; i++) if (g_settings.fusion_fps_cap == k_caps[i]) return i;
    return 1;
}
static void rate_set(int i) {
    if (i < 0 || i >= rate_count) return;
    g_settings.frame_interp = i == 0;
    g_settings.fusion_fps_cap = k_caps[i];
}
}
