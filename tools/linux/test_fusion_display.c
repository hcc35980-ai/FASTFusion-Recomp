// Run with tools/linux/test_fusion_display.sh. No game files or GPU required.
#include "settings.h"
#include "nvn/output_scale.h"
#include "nvn/vulkan/fusion_clock.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

Settings g_settings;
bool g_gpu_integrated;
bool game_is_fusion(void) { return true; }
bool game_is_las(void) { return false; }

static void check_size(int base, int w, int h, int expected) {
    double x, y;
    output_scale_estimate(w, h, true, &x, &y);
    assert(lround(base * x) == expected);
    assert(lround(base * y * 9 / 16) == lround((double)expected * h / w));
}

int main(void) {
    const int widths[] = {1120, 1920, 960};
    for (int i = 0; i < 3; ++i) {
        output_scale_fusion_start(i);
        g_settings.fusion_mode = (i + 1) % 3;
        g_settings.res_mode = RES_MATCH;
        check_size(widths[i], 1920, 1080, 1920);
        check_size(widths[i], 3440, 1440, 3440);
        g_settings.res_mode = RES_Q75;
        check_size(widths[i], 3840, 2160, 2880);
        g_settings.res_mode = RES_MATCH;
        output_scale_fusion_start(-1);
        check_size(widths[g_settings.fusion_mode], 1920, 1080, 1920);
    }
    for (int fps = 30; fps <= 60; ++fps) {
        uint64_t p = 1000000000 / fps, start = 1000000000;
        assert(fusion_next_tick(0, start, p) == start + p);
        assert(fusion_next_tick(start, start, p) == start + p);
        assert(fusion_next_tick(start, start + 400000, p) == start + p + 300000);
        assert(fusion_next_tick(start, start + p, p) == start + 2*p);
        uint64_t target = start, actual = start + 3000000;
        for (int n = 0; n < 64; ++n) {
            uint64_t next = fusion_next_tick(target, actual, p);
            assert(next - actual >= p - 500000 && next - actual <= p);
            if (!n) assert(next == actual + p - 500000);
            else assert(next == actual + p);
            actual = next;
            target = next;
        }
    }
    puts("Fusion scaling and frame deadline checks passed");
}
