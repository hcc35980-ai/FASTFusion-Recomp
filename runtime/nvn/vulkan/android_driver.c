// Android: which Vulkan driver the backend uses. LARECOMP_VK_DRIVER=<path of a driver library in the app's internal
// storage> (the activity sets it from the player's driver package, e.g. Turnip): loaded through libadrenotools, in a
// linker namespace of its own (its hook libraries are in nativeLibraryDir, LARECOMP_NATIVE_LIB_DIR). Otherwise, or when
// that fails or offers no GPU, the system's driver. volk then takes every Vulkan function from it (device.c).
// From LASRecompAndroid by mamcjr (MIT). (Empty elsewhere: the desktop builds compile every file here.)
#ifdef __ANDROID__
#include <adrenotools/driver.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vk.h"

// Does this driver offer a Vulkan GPU at all? (Turnip v26.0.0 R8, built for the A7xx: none on an Adreno 830 - the app
// stopped at "no Vulkan device" on every start, its settings out of reach.)
static bool driver_has_gpu(PFN_vkGetInstanceProcAddr gipa) {
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    if (!create) return false;
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_3};
    VkInstanceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    VkInstance inst;
    if (create(&ci, NULL, &inst) != VK_SUCCESS) return false;
    PFN_vkEnumeratePhysicalDevices enumerate = (PFN_vkEnumeratePhysicalDevices)gipa(inst, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties props = (PFN_vkGetPhysicalDeviceProperties)gipa(inst, "vkGetPhysicalDeviceProperties");
    PFN_vkDestroyInstance destroy = (PFN_vkDestroyInstance)gipa(inst, "vkDestroyInstance");
    bool ok = false;
    uint32_t n = 0;
    if (enumerate && props && enumerate(inst, &n, NULL) == VK_SUCCESS && n) {
        VkPhysicalDevice pd[8];
        if (n > 8) n = 8;
        if (enumerate(inst, &n, pd) >= 0)
            for (uint32_t i = 0; i < n && !ok; i++) {
                VkPhysicalDeviceProperties p;
                props(pd[i], &p);
                ok = p.apiVersion >= VK_API_VERSION_1_3;
            }
    }
    if (destroy) destroy(inst, NULL);
    return ok;
}

#include <sys/mman.h>
#include <unistd.h>

void vk_android_load(void) {
    void *lib = NULL;
    const char *drv = getenv("LARECOMP_VK_DRIVER"), *hooks = getenv("LARECOMP_NATIVE_LIB_DIR");
    if (drv && *drv && hooks && *hooks) {
        const char *slash = strrchr(drv, '/');
        char dir[1024];
        if (slash && (size_t)snprintf(dir, sizeof dir, "%.*s/", (int)(slash - drv), drv) < sizeof dir)
            lib = adrenotools_open_libvulkan(RTLD_NOW | RTLD_LOCAL, ADRENOTOOLS_DRIVER_CUSTOM, NULL, hooks, dir, slash + 1,
                                             NULL, NULL);
        LOG("[vk] driver %s: %s\n", drv, lib ? "loaded through adrenotools" : "FAILED, using the system driver");
        PFN_vkGetInstanceProcAddr g = lib ? (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr") : NULL;
        if (lib && (!g || !driver_has_gpu(g))) {
            LOG("[vk] driver %s: no Vulkan 1.3 GPU it supports here - using the system driver\n", drv);
            lib = NULL;  // (left loaded: a driver doesn't always unload cleanly)
        }
    }
    // (what is in use, for the start screen's Graphics driver row: the package's library, or "" for the system's)
    setenv("LARECOMP_VK_DRIVER_IN_USE", lib && drv ? (strrchr(drv, '/') ? strrchr(drv, '/') + 1 : drv) : "", 1);
    if (!lib) lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) FATAL("no Vulkan driver: %s\n", dlerror());
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr");
    if (!gipa) FATAL("the Vulkan driver has no vkGetInstanceProcAddr\n");
    volkInitializeCustom(gipa);
}

// LARECOMP_VK_MEMPROBE=1: which ways this driver has to make one block of memory both the game's (mapped at an address
// of our choosing) and the GPU's. Logged; nothing is kept.
#include <android/hardware_buffer.h>
#include <SDL3/SDL.h>
#include <stdatomic.h>
#include <errno.h>
#include <fcntl.h>
void vk_android_mem_probe(void) {
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(g_vk.phys, &mp);
    for (uint32_t t = 0; t < mp.memoryTypeCount; t++)
        LOG("[memprobe] memory type %u: flags %#x, heap %u (%llu MB)\n", t, mp.memoryTypes[t].propertyFlags, mp.memoryTypes[t].heapIndex,
            (unsigned long long)(mp.memoryHeaps[mp.memoryTypes[t].heapIndex].size >> 20));
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                                     VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    // 1: memory exported as a file descriptor, mapped by us
    for (uint32_t t = 0; t < mp.memoryTypeCount; t++) {
        if (!(mp.memoryTypes[t].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) continue;
        const uint64_t size = 16 << 20;
        VkExportMemoryAllocateInfo ex = {.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO,
                                         .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
        VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &ex, .allocationSize = size, .memoryTypeIndex = t};
        VkDeviceMemory mem;
        VkResult r = vkAllocateMemory(g_vk.dev, &ai, NULL, &mem);
        if (r != VK_SUCCESS) { LOG("[memprobe] fd export, type %u: allocation failed (%d)\n", t, r); continue; }
        VkMemoryGetFdInfoKHR gi = {.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR, .memory = mem,
                                   .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
        int fd = -1;
        r = vkGetMemoryFdKHR ? vkGetMemoryFdKHR(g_vk.dev, &gi, &fd) : VK_ERROR_EXTENSION_NOT_PRESENT;
        if (r != VK_SUCCESS || fd < 0) { LOG("[memprobe] fd export, type %u: no fd (%d)\n", t, r); vkFreeMemory(g_vk.dev, mem, NULL); continue; }
        char link[64], what[256] = "?";
        snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
        ssize_t n = readlink(link, what, sizeof what - 1);
        if (n > 0) what[n] = 0;
        void *want = mmap(NULL, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);  // (an address of our choosing)
        void *p = mmap(want, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0);
        int e = errno;
        void *q = NULL;
        bool same = false;
        if (p != MAP_FAILED && vkMapMemory(g_vk.dev, mem, 0, size, 0, &q) == VK_SUCCESS) {
            memset(p, 0, 4096);
            ((volatile uint32_t *)p)[100] = 0xC0FFEE11;
            same = ((volatile uint32_t *)q)[100] == 0xC0FFEE11;
            ((volatile uint32_t *)q)[200] = 0x12345678;
            same = same && ((volatile uint32_t *)p)[200] == 0x12345678;
            vkUnmapMemory(g_vk.dev, mem);
        }
        LOG("[memprobe] fd export, type %u: fd is %s; mmap at our address %s (errno %d); %s\n", t, what,
            p != MAP_FAILED ? "worked" : "FAILED", p != MAP_FAILED ? 0 : e,
            same ? "SAME memory as the GPU's - usable" : "not the same memory");
        if (p != MAP_FAILED) munmap(p, size); else munmap(want, size);
        close(fd);
        vkFreeMemory(g_vk.dev, mem, NULL);
    }
    // 2: an Android hardware buffer (BLOB), moved to our address, imported as the GPU's memory
    static const uint64_t sizes[] = {256ull << 20, 512ull << 20, 768ull << 20};
    for (int i = 0; i < 3; i++) {
        uint64_t size = sizes[i];
        AHardwareBuffer_Desc d = {.width = (uint32_t)size, .height = 1, .layers = 1, .format = AHARDWAREBUFFER_FORMAT_BLOB,
                                  .usage = AHARDWAREBUFFER_USAGE_GPU_DATA_BUFFER | AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN |
                                           AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN};
        AHardwareBuffer *hb = NULL;
        int ar = AHardwareBuffer_allocate(&d, &hb);
        if (ar || !hb) { LOG("[memprobe] hardware buffer %llu MB: allocation failed (%d)\n", (unsigned long long)(size >> 20), ar); continue; }
        void *p = NULL;
        int lr = AHardwareBuffer_lock(hb, AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN | AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, -1, NULL, &p);
        void *want = mmap(NULL, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        void *moved = !lr && p ? mremap(p, size, size, MREMAP_MAYMOVE | MREMAP_FIXED, want) : MAP_FAILED;
        int me = errno;
        if (moved != MAP_FAILED && i == 0) {  // is it ordinary cached memory? (speed against malloc's; an atomic in it; its mapping)
            const size_t tn = 64 << 20;
            void *ref = malloc(tn);
            uint64_t t0 = SDL_GetTicksNS();
            memset(ref, 1, tn);
            uint64_t t1 = SDL_GetTicksNS();
            memset(moved, 1, tn);
            uint64_t t2 = SDL_GetTicksNS();
            volatile uint64_t sum = 0;
            for (size_t k = 0; k < tn; k += 8) sum += *(uint64_t *)((char *)ref + k);
            uint64_t t3 = SDL_GetTicksNS();
            for (size_t k = 0; k < tn; k += 8) sum += *(uint64_t *)((char *)moved + k);
            uint64_t t4 = SDL_GetTicksNS();
            _Atomic uint32_t *at = (_Atomic uint32_t *)moved;
            atomic_store(at, 5);
            uint32_t exp = 5;
            bool cas = atomic_compare_exchange_strong(at, &exp, 9) && atomic_fetch_add(at, 1) == 9;
            LOG("[memprobe] 64 MB: first write %llu ms (malloc %llu), read %llu ms (malloc %llu); atomics %s\n",
                (unsigned long long)((t2 - t1) / 1000000), (unsigned long long)((t1 - t0) / 1000000),
                (unsigned long long)((t4 - t3) / 1000000), (unsigned long long)((t3 - t2) / 1000000), cas ? "work" : "FAIL");
            free(ref);
            FILE *f = fopen("/proc/self/maps", "r");
            char line[512];
            while (f && fgets(line, sizeof line, f))
                if (strtoull(line, NULL, 16) == (uintptr_t)moved) LOG("[memprobe] its mapping: %s", line);
            if (f) fclose(f);
        }
        VkAndroidHardwareBufferPropertiesANDROID hp = {.sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_PROPERTIES_ANDROID};
        VkResult pr = vkGetAndroidHardwareBufferPropertiesANDROID ? vkGetAndroidHardwareBufferPropertiesANDROID(g_vk.dev, hb, &hp)
                                                                   : VK_ERROR_EXTENSION_NOT_PRESENT;
        VkResult mr = VK_ERROR_UNKNOWN, br = VK_ERROR_UNKNOWN, bb = VK_ERROR_UNKNOWN;
        VkDeviceMemory mem = VK_NULL_HANDLE;
        VkBuffer buf = VK_NULL_HANDLE;
        uint32_t type = 0;
        if (pr == VK_SUCCESS && hp.memoryTypeBits) {
            type = (uint32_t)__builtin_ctz(hp.memoryTypeBits);
            VkImportAndroidHardwareBufferInfoANDROID imp = {.sType = VK_STRUCTURE_TYPE_IMPORT_ANDROID_HARDWARE_BUFFER_INFO_ANDROID, .buffer = hb};
            VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &imp, .allocationSize = hp.allocationSize,
                                       .memoryTypeIndex = type};
            mr = vkAllocateMemory(g_vk.dev, &ai, NULL, &mem);
            VkExternalMemoryBufferCreateInfo eb = {.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,
                                                   .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID};
            VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = &eb, .size = 16 << 20, .usage = usage};
            br = vkCreateBuffer(g_vk.dev, &bi, NULL, &buf);
            if (mr == VK_SUCCESS && br == VK_SUCCESS) bb = vkBindBufferMemory(g_vk.dev, buf, mem, 32 << 20);  // (a 16 MB chunk inside it)
        }
        LOG("[memprobe] hardware buffer %llu MB: lock %d at %p; moved to our address: %s (errno %d); GPU properties %d (size %llu, "
            "types %#x); import %d; chunk buffer %d, bound at an offset %d\n", (unsigned long long)(size >> 20), lr, p,
            moved != MAP_FAILED ? "worked" : "FAILED", moved != MAP_FAILED ? 0 : me, pr, (unsigned long long)hp.allocationSize,
            hp.memoryTypeBits, mr, br, bb);
        if (buf) vkDestroyBuffer(g_vk.dev, buf, NULL);
        if (mem) vkFreeMemory(g_vk.dev, mem, NULL);
        if (moved != MAP_FAILED) munmap(moved, size); else munmap(want, size);
        AHardwareBuffer_release(hb);
    }
}
#endif
