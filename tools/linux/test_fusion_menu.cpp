#include <cassert>
#include "settings.h"
#include "ui/fast_display.inc"

Settings g_settings{};
int g_default_upscaler = UPSCALE_FSR1;
int g_default_res_mode = RES_MATCH;

int main() {
    using namespace FusionDisplay;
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
