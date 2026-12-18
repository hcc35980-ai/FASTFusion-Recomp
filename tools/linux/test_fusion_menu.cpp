#include <cassert>
#include "settings.h"
#include "fusion_steering.h"
#include "nvn/vulkan/fusion_graphics.h"
#include "ui/fast_display.inc"

Settings g_settings{};
int g_default_upscaler = UPSCALE_FSR1;
int g_default_res_mode = RES_MATCH;

int main() {
    using namespace FusionDisplay;
    for (int step = 0; step <= 6; ++step) {
        int32_t last = 0;
        for (int raw = 0; raw <= 32767; ++raw) {
            int32_t x = raw, y = 0;
            fusion_steering(&x, &y, step);
            assert(x >= last && x <= raw && !y);
            if (!step || raw == 32767) assert(x == raw);
            if (raw * 20 <= 32767 * step) assert(!x);
            last = x;
        }
        int32_t x = -9000, y = 12000;
        fusion_steering(&x, &y, step);
        assert(x < 0 && y > 0 && abs(4*x + 3*y) <= 4);
        x = 300; y = -600;
        fusion_steering(&x, &y, step);
        if (step) assert(!x && !y);
    }
    for (int mode = 0; mode <= 2; ++mode) {
        int discrete = fusion_gpu_score(mode, true, false, false, false);
        int integrated = fusion_gpu_score(mode, false, true, false, false);
        int cpu = fusion_gpu_score(mode, false, false, true, false);
        assert(cpu < discrete && cpu < integrated);
        assert(fusion_gpu_score(mode, false, false, true, true) > discrete);
        if (!mode) assert(discrete > integrated);
        if (mode == 1) assert(integrated > discrete);
        if (mode == 2) assert(integrated == discrete);
    }
    for (int i = 0; i <= 4; ++i) {
        aniso_set(i);
        assert(aniso_get() == i && g_settings.fusion_aniso == (i ? (1 << i) : 0));
    }
    assert(fusion_filter_level(1, 16, 8, true, true, false) == 8);
    assert(fusion_filter_level(1, 16, 1, true, true, false) == 1);
    assert(fusion_filter_level(4, 2, 16, true, true, false) == 4);
    assert(fusion_filter_level(1, 4, 16, true, true, false) == 4);
    assert(fusion_filter_level(1, 16, 16, false, true, false) == 1);
    assert(fusion_filter_level(1, 16, 16, true, false, false) == 1);
    assert(fusion_filter_level(1, 16, 16, true, true, true) == 1);
    g_settings.fps_corner = FPS_BOTTOM_RIGHT;
    for (int i = 1; i <= 3; ++i) {
        overlay_cycle();
        assert(overlay_get() == i % 3);
        assert(g_settings.show_fps == (i == 3 ? FPS_OFF : FPS_BOTTOM_RIGHT));
        assert(g_settings.fps_corner == FPS_BOTTOM_RIGHT);
    }
    const int expected[] = {RES_MATCH, RES_Q85, RES_Q75, RES_TWO_THIRDS, RES_Q50, RES_Q25, 2};
    static_assert(resolution_count == sizeof expected / sizeof expected[0]);
    for (int i = 0; i < resolution_count; ++i) {
        g_settings.dyn_res = true;
        res_set(i);
        assert(!g_settings.dyn_res && !g_settings.res_auto);
        assert(g_settings.res_mode == expected[i] && res_get() == i);
    }
    g_settings.res_auto = true;
    g_settings.dyn_res = true;
    res_set(res_get());
    assert(g_settings.res_mode == RES_MATCH && !g_settings.dyn_res && !g_settings.res_auto);
    res_set(resolution_count - 1);
    const int caps[] = {0, 0, 50, 48, 45, 40, 36, 30};
    static_assert(rate_count == sizeof caps / sizeof caps[0]);
    for (int i = 0; i < rate_count; ++i) {
        rate_set(i);
        assert(g_settings.frame_interp == (i == 0));
        assert(g_settings.fusion_fps_cap == caps[i] && rate_get() == i);
    }
    rate_set(-1);
    res_set(resolution_count);
    assert(rate_get() == rate_count - 1 && res_get() == resolution_count - 1);
}
