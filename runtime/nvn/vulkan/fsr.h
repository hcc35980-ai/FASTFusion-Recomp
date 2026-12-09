// AMD FSR (fsr.c) in place of the DLSS stand-in's own temporal resolve.
#pragma once
#include "vk.h"

typedef struct {
    VkImage color, depth, mv, out;         // the game's: colour and motion at the render size, its D32 (+S8) depth, the output
    VkFormat color_fmt, depth_fmt, mv_fmt, out_fmt;
    uint32_t rw, rh, ow, oh;               // render and output sizes (ours, not the guest's)
    float jx, jy;                          // the frame's jitter, pixels of the render size
    float mvx, mvy;                        // motion texel * mv = pixels of the render size
    bool reset;
    float dt_ms;
} FsrIn;

// Records FSR into cb (through the recorder). false: not available here (no library, the context was refused):
// the caller does its own resolve. Every image stays in VK_IMAGE_LAYOUT_GENERAL.
bool vk_fsr_upscale(VkCommandBuffer cb, const FsrIn *in);
bool vk_fsr_enabled(void);  // LARECOMP_FSR (or the setting) asks for it
