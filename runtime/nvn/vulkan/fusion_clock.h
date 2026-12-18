#pragma once
#include <stdint.h>

// Recover small scheduling delays gradually. After a missed frame or a
// pause, discard the old deadline so the limiter cannot issue a burst.
static inline uint64_t fusion_next_tick(uint64_t deadline, uint64_t now, uint64_t period) {
    if (!deadline || now < deadline || now - deadline >= period)
        return now + period;
    uint64_t late = now - deadline;
    uint64_t correction = (late + 3) / 4;
    if (correction > 500000) correction = 500000;
    return now + period - correction;
}
