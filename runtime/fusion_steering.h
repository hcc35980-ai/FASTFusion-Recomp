#pragma once

#include <math.h>
#include <stdint.h>

// A radial dead zone preserves the stick angle. Scale the usable travel
// continuously from the edge of the dead zone to the original full throw.
static inline void fusion_steering(int32_t *x, int32_t *y, int step) {
    if (step <= 0 || step > 6) return;
    const float threshold = 32767.0f * (step / 20.0f);
    float r2 = (float)*x * *x + (float)*y * *y;
    if (r2 <= threshold * threshold) {
        *x = *y = 0;
    } else if (r2 < 32767.0f * 32767.0f) {
        float scale = (1.0f - threshold / sqrtf(r2)) / (1.0f - step / 20.0f);
        *x = (int32_t)lroundf(*x * scale);
        *y = (int32_t)lroundf(*y * scale);
    }
}
