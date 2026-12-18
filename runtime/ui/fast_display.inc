// Shared values and conversions for the launcher and the in-game menu.
namespace FusionDisplay {
#if defined(__linux__) && !defined(__ANDROID__)
static const char *const k_present[] = {"Auto", "FIFO (VSync)", "Mailbox", "Immediate"};
static const char *present_help = "FIFO waits for refresh. Mailbox shows the newest frame. Immediate can tear. Unsupported modes and frame generation use FIFO.";
#endif
static int res_get() {
    if (g_settings.res_auto) return 0;
    switch (g_settings.res_mode) { case RES_Q75: return 2; case RES_Q50: return 3; case RES_Q25: return 4; case 2: return 5; default: return 1; }
}
static void res_set(int i) {
    static const int modes[] = {RES_MATCH, RES_MATCH, RES_Q75, RES_Q50, RES_Q25, 2};
    g_settings.res_auto = i == 0;
    g_settings.dyn_res = false;
    g_settings.res_mode = i == 0 ? g_default_res_mode : modes[i];
    if (i == 0 && g_settings.res_mode == RES_DYNAMIC) g_settings.res_mode = RES_MATCH;
}
static int ups_get() { return g_settings.upscaler_auto ? 0 : g_settings.upscaler == UPSCALE_FSR1 ? 2 : 1; }
static void ups_set(int i) {
    g_settings.upscaler_auto = i == 0;
    g_settings.upscaler = i == 0 ? g_default_upscaler : i == 2 ? UPSCALE_FSR1 : UPSCALE_BILINEAR;
    g_settings.antialias = g_settings.upscaler == UPSCALE_BILINEAR ? AA_SMAA : AA_OFF;  // (anti-aliasing follows the upscaler)
}
static int overlay_get() { return g_settings.show_fps == FPS_OFF ? 0 : g_settings.fps_advanced ? 2 : 1; }
static void overlay_set(int i) {
    if (g_settings.fps_corner < FPS_TOP_LEFT || g_settings.fps_corner >= N_FPS_CORNERS) g_settings.fps_corner = FPS_TOP_LEFT;
    g_settings.show_fps = i ? g_settings.fps_corner : FPS_OFF;
    g_settings.fps_advanced = i == 2;
}
const char *const k_res[] = {"Auto", "Match display", "75%", "50%", "25%", "2x supersampling"};
const char *const k_ups[] = {"Auto", "Bilinear", "AMD FSR 1"};
const char *const k_overlay[] = {"Off", "Frame rate", "Detailed"};
static const char *const k_rates[] = {"Display refresh", "60 FPS", "50 FPS", "45 FPS", "40 FPS", "30 FPS"};
static const int k_caps[] = {0, 0, 50, 45, 40, 30};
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
    for (int i = 2; i < 6; i++) if (g_settings.fusion_fps_cap == k_caps[i]) return i;
    return 1;
}
static void rate_set(int i) {
    g_settings.frame_interp = i == 0;
    g_settings.fusion_fps_cap = k_caps[i];
}
}
