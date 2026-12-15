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
