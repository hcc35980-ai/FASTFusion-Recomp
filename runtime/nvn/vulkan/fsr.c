// AMD FSR in place of the DLSS stand-in's temporal resolve (exec.c dlss_resolve). The game hands its DLSS everything a
// temporal upscaler takes - the colour at the render size, moved by a sub-pixel jitter each frame, its depth, motion
// vectors and a history reset - and FSR makes the output from them: far steadier fine detail (railings, grates, cliff
// edges) and a sharper image than our own blend.
//
// AMD's FidelityFX API library, loaded at run time: amd_fidelityfx_loader_vk.dll with amd_fidelityfx_upscaler_vk.dll
// beside it (FidelityFX SDK 2.4.0's signed files, Kits/FidelityFX/signedbin). The upscaler library holds FSR 3.1 (any
// GPU) and FSR 4 (Radeon RX 9000). Neither file is in this repository or a release (AMD's licence): the player's copy,
// next to lasrecomp.exe or in LARECOMP_FSR_DIR. The headers are AMD's (third_party/ffx_sdk, MIT).
//
// The flags the game gives its DLSS (0x42: motion vectors at the render size, auto exposure; no HDR, depth not
// inverted) are FSR's defaults bar auto exposure. The depth is copied into an R32F image (FSR reads a colour view of
// it; ours is D32_SFLOAT_S8_UINT, AMD having no D24S8), FSR writes an image of our own and that is copied to the
// game's output (whose image is not made for storage).
//
// LARECOMP_FSR=0 off (our blend), 3 FSR 3.1, 4 FSR 4 (unset: the newest the library offers here, else 3.1).
// LARECOMP_FSR_DIR=<folder> the DLLs' folder. LARECOMP_FSR_JX / _JY / _MX / _MY: factors on the jitter and the motion
// (signs, for testing). LARECOMP_FSR_DEBUG=1: FSR's debug view. LARECOMP_FSR_NOAUTOEXP=1, LARECOMP_FSR_SHARP=<0..1>.
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "../../rt.h"
#include "fsr.h"
#include "record.h"
#ifndef _WIN32
#define __declspec(x)  // (ffx_api.h marks its entry points dllexport unconditionally; only Windows loads AMD's DLL)
#endif
#include "../../../third_party/ffx_sdk/api/include/ffx_api.h"
#include "../../../third_party/ffx_sdk/upscalers/include/ffx_upscale.h"
#include "../../../third_party/ffx_sdk/api/include/vk/ffx_api_vk.h"

static struct {
    int tried, ok;
    PfnFfxCreateContext create;
    PfnFfxDestroyContext destroy;
    PfnFfxQuery query;
    PfnFfxDispatch dispatch;
    uint64_t ver;           // the version asked for (0: the library's default)
    char name[32];
} A;
static int want = -1;       // LARECOMP_FSR: -1 not read, 0 off, 3, 4, 1 newest
static float fjx = 1, fjy = 1, fmx = 1, fmy = 1, sharp = 0;
static int dbg, noautoexp;

static void read_env(void) {
    const char *e = getenv("LARECOMP_FSR");
    want = e ? atoi(e) : 1;
    if (want != 0 && want != 3 && want != 4) want = 1;
    if ((e = getenv("LARECOMP_FSR_JX"))) fjx = (float)atof(e);
    if ((e = getenv("LARECOMP_FSR_JY"))) fjy = (float)atof(e);
    if ((e = getenv("LARECOMP_FSR_MX"))) fmx = (float)atof(e);
    if ((e = getenv("LARECOMP_FSR_MY"))) fmy = (float)atof(e);
    if ((e = getenv("LARECOMP_FSR_SHARP"))) sharp = (float)atof(e);
    dbg = getenv("LARECOMP_FSR_DEBUG") != NULL;
    noautoexp = getenv("LARECOMP_FSR_NOAUTOEXP") != NULL;
}
bool vk_fsr_enabled(void) {
    if (want < 0) read_env();
    return want != 0;
}

static void message(uint32_t type, const wchar_t *msg) {
    static int n;
    if (n++ >= 40) return;
    char s[400];
    size_t i = 0;
    for (; msg && msg[i] && i < sizeof s - 1; i++) s[i] = msg[i] < 128 ? (char)msg[i] : '?';
    s[i] = 0;
    LOG("[fsr] %s %s\n", type == FFX_API_MESSAGE_TYPE_ERROR ? "error:" : "warning:", s);
}

// The launcher installed the DLLs (fast_fsr.inc): a failed load is tried again, so FSR comes on without a restart
static volatile int g_fsr_retry;
void vk_fsr_installed(void) { g_fsr_retry = 1; }

static bool load(void) {
    if (A.tried && !A.ok && g_fsr_retry) A.tried = 0, g_fsr_retry = 0;
    if (A.tried) return A.ok;
    A.tried = 1;
#ifdef _WIN32
    // LARECOMP_FSR_DIR, else <data>/fsr (where the launcher's "Get FSR 4" puts them), else beside the program
    wchar_t dirs[2][MAX_PATH], path[MAX_PATH + 64];
    int nd = 0;
    const char *e = getenv("LARECOMP_FSR_DIR");
    if (e) MultiByteToWideChar(CP_UTF8, 0, e, -1, dirs[nd++], MAX_PATH);
    else {
        extern const char *rt_data_root(void);
        char d[MAX_PATH];
        snprintf(d, sizeof d, "%s/fsr", rt_data_root());
        MultiByteToWideChar(CP_UTF8, 0, d, -1, dirs[nd++], MAX_PATH);
        DWORD n = GetModuleFileNameW(NULL, dirs[nd], MAX_PATH);
        while (n && dirs[nd][n - 1] != L'\\' && dirs[nd][n - 1] != L'/') n--;
        dirs[nd++][n ? n - 1 : 0] = 0;
    }
    HMODULE m = NULL;
    for (int i = 0; i < nd && !m; i++) {
        _snwprintf(path, MAX_PATH + 64, L"%ls\\amd_fidelityfx_loader_vk.dll", dirs[i]);
        m = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    }
    if (!m) {
        LOG("[fsr] AMD's amd_fidelityfx_loader_vk.dll is not installed (error %lu): our own resolve\n", GetLastError());
        return false;
    }
    A.create = (PfnFfxCreateContext)(void *)GetProcAddress(m, "ffxCreateContext");
    A.destroy = (PfnFfxDestroyContext)(void *)GetProcAddress(m, "ffxDestroyContext");
    A.query = (PfnFfxQuery)(void *)GetProcAddress(m, "ffxQuery");
    A.dispatch = (PfnFfxDispatch)(void *)GetProcAddress(m, "ffxDispatch");
    if (!A.create || !A.destroy || !A.query || !A.dispatch) { LOG("[fsr] the loader lacks an entry point\n"); return false; }
    // the versions the library has for this device, newest first
    VkDeviceContext dc = {g_vk.dev, g_vk.phys, vkGetDeviceProcAddr};
    uint64_t cnt = 8, ids[8] = {0};
    const char *names[8] = {0};
    struct ffxQueryDescGetVersions q = {.header = {.type = FFX_API_QUERY_DESC_TYPE_GET_VERSIONS},
                                        .createDescType = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE, .device = &dc,
                                        .outputCount = &cnt, .versionIds = ids, .versionNames = names};
    if (A.query(NULL, &q.header) != FFX_API_RETURN_OK) cnt = 0;
    for (uint64_t i = 0; i < cnt && i < 8; i++) {
        LOG("[fsr] the library offers FSR %s\n", names[i] ? names[i] : "?");
        int major = names[i] ? atoi(names[i]) : 0;
        if (!A.ver && ((want == 1 && i == 0) || major == want)) {
            A.ver = ids[i];
            snprintf(A.name, sizeof A.name, "%s", names[i] ? names[i] : "?");
        }
    }
    if (!A.ver) {
        if (want != 1 || !cnt) { LOG("[fsr] FSR %d is not offered here: our own resolve\n", want); return false; }
    }
    A.ok = 1;
    return true;
#else
    return false;
#endif
}

// ---- the context and our images, at one render and output size
static ffxContext ctx;
static uint32_t c_rw, c_rh, c_ow, c_oh;
static VkFormat c_ofmt;
static VkImage zimg, oimg;
static VmaAllocation zmem, omem;
static VkBuffer zbuf;
static VmaAllocation zbmem;
static int failed;

static void drop(void) {
    if (ctx) {
        vkDeviceWaitIdle(g_vk.dev);  // (rare: a new size; FSR's own resources go with the context)
        A.destroy(&ctx, NULL);
        ctx = NULL;
    }
    if (zimg) vk_defer_image(zimg, zmem), zimg = VK_NULL_HANDLE;
    if (oimg) vk_defer_image(oimg, omem), oimg = VK_NULL_HANDLE;
    if (zbuf) vmaDestroyBuffer(g_vk.vma, zbuf, zbmem), zbuf = VK_NULL_HANDLE;  // (after the wait above)
}

static bool image(VkImage *img, VmaAllocation *mem, VkFormat f, uint32_t w, uint32_t h, VkImageUsageFlags usage) {
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = f,
                            .extent = {w, h, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
                            .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = usage};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    return vmaCreateImage(g_vk.vma, &ci, &ai, img, mem, NULL) == VK_SUCCESS;
}

static bool setup(VkCommandBuffer cb, const FsrIn *in) {
    if (ctx && in->rw <= c_rw && in->rh <= c_rh && in->ow == c_ow && in->oh == c_oh && in->out_fmt == c_ofmt) return true;
    if (failed >= 3) return false;
    rec_drain();
    drop();
    struct ffxCreateContextDescUpscale d = {.header = {.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE},
                                            .flags = (noautoexp ? 0 : FFX_UPSCALE_ENABLE_AUTO_EXPOSURE) |
                                                     FFX_UPSCALE_ENABLE_DYNAMIC_RESOLUTION |
                                                     (dbg ? FFX_UPSCALE_ENABLE_DEBUG_VISUALIZATION : 0),
                                            .maxRenderSize = {in->rw, in->rh}, .maxUpscaleSize = {in->ow, in->oh},
                                            .fpMessage = message};
    struct ffxCreateBackendVKDesc be = {.header = {.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_VK},
                                        .deviceContext = {g_vk.dev, g_vk.phys, vkGetDeviceProcAddr}};
    struct ffxOverrideVersion ov = {.header = {.type = FFX_API_DESC_TYPE_OVERRIDE_VERSION}, .versionId = A.ver};
    d.header.pNext = &be.header;
    if (A.ver) be.header.pNext = &ov.header;
    ffxReturnCode_t r = A.create(&ctx, &d.header, NULL);
    if (r != FFX_API_RETURN_OK) {
        ctx = NULL;
        LOG("[fsr] FSR %s refused a context %ux%u -> %ux%u (%u)\n", A.ver ? A.name : "(default)", in->rw, in->rh, in->ow, in->oh, r);
        failed++;
        return false;
    }
    struct ffxQueryGetProviderVersion pv = {.header = {.type = FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION}};
    A.query(&ctx, &pv.header);
    VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = (VkDeviceSize)in->rw * in->rh * 4,
                             .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    if (!image(&zimg, &zmem, VK_FORMAT_R32_SFLOAT, in->rw, in->rh,
               VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT) ||
        !image(&oimg, &omem, in->out_fmt, in->ow, in->oh,
               VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT) ||
        vmaCreateBuffer(g_vk.vma, &bi, &ai, &zbuf, &zbmem, NULL) != VK_SUCCESS) {
        LOG("[fsr] out of memory for its images\n");
        drop();
        failed = 3;
        return false;
    }
    vk_image_init_layout(cb, zimg, VK_IMAGE_ASPECT_COLOR_BIT);
    vk_image_init_layout(cb, oimg, VK_IMAGE_ASPECT_COLOR_BIT);
    c_rw = in->rw, c_rh = in->rh, c_ow = in->ow, c_oh = in->oh, c_ofmt = in->out_fmt;
    LOG("[fsr] FSR %s: %ux%u -> %ux%u\n", pv.versionName ? pv.versionName : A.name, in->rw, in->rh, in->ow, in->oh);
    return true;
}

static uint32_t surface(VkFormat f) {
    switch (f) {
    case VK_FORMAT_R16G16B16A16_SFLOAT: return FFX_API_SURFACE_FORMAT_R16G16B16A16_FLOAT;
    case VK_FORMAT_R16G16_SFLOAT: return FFX_API_SURFACE_FORMAT_R16G16_FLOAT;
    case VK_FORMAT_R32G32_SFLOAT: return FFX_API_SURFACE_FORMAT_R32G32_FLOAT;
    case VK_FORMAT_R32_SFLOAT: return FFX_API_SURFACE_FORMAT_R32_FLOAT;
    case VK_FORMAT_R8G8B8A8_UNORM: return FFX_API_SURFACE_FORMAT_R8G8B8A8_UNORM;
    case VK_FORMAT_B10G11R11_UFLOAT_PACK32: return FFX_API_SURFACE_FORMAT_R11G11B10_FLOAT;
    case VK_FORMAT_A2B10G10R10_UNORM_PACK32: return FFX_API_SURFACE_FORMAT_R10G10B10A2_UNORM;
    default: return FFX_API_SURFACE_FORMAT_UNKNOWN;
    }
}
static struct FfxApiResource res(VkImage img, VkFormat f, uint32_t w, uint32_t h, bool write) {
    struct FfxApiResourceDescription d = {.type = FFX_API_RESOURCE_TYPE_TEXTURE2D, .format = surface(f), .width = w,
                                          .height = h, .depth = 1, .mipCount = 1, .flags = FFX_API_RESOURCE_FLAGS_NONE,
                                          .usage = write ? FFX_API_RESOURCE_USAGE_UAV : FFX_API_RESOURCE_USAGE_READ_ONLY};
    return (struct FfxApiResource){.resource = (void *)img, .description = d, .state = FFX_API_RESOURCE_STATE_COMMON};  // (ffxApiGetResourceVK: C++ only)
}

static void barrier(VkCommandBuffer cb) {
    VkMemoryBarrier2 mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                           .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT, .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                           .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};
    VkDependencyInfo di = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &mb};
    vkCmdPipelineBarrier2(cb, &di);
}

typedef struct {
    FsrIn in;
    ffxContext ctx;
    VkImage zimg, oimg;
    VkBuffer zbuf;
} Job;

// (the recorder thread, in order with the rec_Cmd* calls around it)
static void run(VkCommandBuffer cb, const void *p) {
    const Job *j = p;
    const FsrIn *in = &j->in;
    barrier(cb);
    VkBufferImageCopy z = {.imageSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1}, .imageExtent = {in->rw, in->rh, 1}};
    vkCmdCopyImageToBuffer(cb, in->depth, VK_IMAGE_LAYOUT_GENERAL, j->zbuf, 1, &z);
    barrier(cb);
    z.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    vkCmdCopyBufferToImage(cb, j->zbuf, j->zimg, VK_IMAGE_LAYOUT_GENERAL, 1, &z);
    barrier(cb);
    struct ffxDispatchDescUpscale d = {
        .header = {.type = FFX_API_DISPATCH_DESC_TYPE_UPSCALE}, .commandList = (void *)cb,
        .color = res(in->color, in->color_fmt, in->rw, in->rh, false),
        .depth = res(j->zimg, VK_FORMAT_R32_SFLOAT, in->rw, in->rh, false),
        .motionVectors = res(in->mv, in->mv_fmt, in->rw, in->rh, false),
        .output = res(j->oimg, in->out_fmt, in->ow, in->oh, true),
        .jitterOffset = {in->jx * fjx, in->jy * fjy}, .motionVectorScale = {in->mvx * fmx, in->mvy * fmy},
        .renderSize = {in->rw, in->rh}, .upscaleSize = {in->ow, in->oh},
        .enableSharpening = sharp > 0, .sharpness = sharp, .frameTimeDelta = in->dt_ms, .preExposure = 1,
        .reset = in->reset, .cameraNear = 0.1f, .cameraFar = 10000.0f, .cameraFovAngleVertical = 1.0f,
        .viewSpaceToMetersFactor = 1, .flags = dbg ? FFX_UPSCALE_FLAG_DRAW_DEBUG_VIEW : 0};
    ffxContext c = j->ctx;
    ffxReturnCode_t r = A.dispatch(&c, &d.header);
    static int bad;
    if (r != FFX_API_RETURN_OK && bad++ < 4) LOG("[fsr] dispatch failed (%u)\n", r);
    barrier(cb);
    VkImageCopy o = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                     .extent = {in->ow, in->oh, 1}};
    vkCmdCopyImage(cb, j->oimg, VK_IMAGE_LAYOUT_GENERAL, in->out, VK_IMAGE_LAYOUT_GENERAL, 1, &o);
    barrier(cb);
}

// FSR is on and its library loads here (textures.c depth24_stencil8: FSR reads only 32-bit float depth)
bool vk_fsr_available(void) { return vk_fsr_enabled() && load(); }

bool vk_fsr_upscale(VkCommandBuffer cb, const FsrIn *in) {
    if (!vk_fsr_enabled() || !load()) return false;
    if (!surface(in->color_fmt) || !surface(in->mv_fmt) || !surface(in->out_fmt) ||
        (in->depth_fmt != VK_FORMAT_D32_SFLOAT && in->depth_fmt != VK_FORMAT_D32_SFLOAT_S8_UINT)) {
        static int told;
        if (!told++) LOG("[fsr] formats %d / %d / %d / depth %d not handled: our own resolve\n", in->color_fmt, in->mv_fmt, in->out_fmt, in->depth_fmt);
        return false;
    }
    if (!setup(cb, in)) return false;
    Job j = {*in, ctx, zimg, oimg, zbuf};
    rec_call(cb, run, &j, sizeof j);
    return true;
}
