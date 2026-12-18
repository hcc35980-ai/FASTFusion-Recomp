#pragma once

#include <stdbool.h>

// Preserve the enumeration order on ties. Software devices are a last resort
// unless the user explicitly selects a device by index for diagnostics.
static inline int fusion_gpu_score(int preference, bool discrete, bool integrated, bool cpu, bool forced) {
    if (forced) return 100;
    if (cpu) return 0;
    if (preference == 2) return 1;
    if (discrete) return preference == 1 ? 2 : 3;
    if (integrated) return preference == 1 ? 3 : 2;
    return 1;
}

// Only increase filtering for regular texture samples with accessible mipmaps.
// Shadows, point sampling, UI and screen-space buffers keep the original sampler.
static inline float fusion_filter_level(float original, int requested, float limit, bool linear,
                                         bool mipmaps, bool comparison) {
    if (limit <= 1) return 1;
    float level = original;
    if (linear && mipmaps && !comparison && requested > level) level = (float)requested;
    if (level > limit) level = limit;
    return level > 1 ? level : 1;
}
