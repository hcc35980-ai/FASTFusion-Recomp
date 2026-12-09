// NVN entry points: every NVN function is looked up by name and bound to a host stub.
#include <stdlib.h>
#include <string.h>

#include "../hle.h"

static uint64_t nvn_proc(const char *name) {
    if (!name || !*name) return 0;
    HostFn impl = hle_lookup_impl(name);
    // (FAST Fusion, Switch 2 NVN: the list of entry points this layer lacks; LARECOMP_LOG_NVN_MISSING=1)
    static int log_missing = -1;
    if (log_missing < 0) { const char *e = getenv("LARECOMP_LOG_NVN_MISSING"); log_missing = e && *e == '1'; }
    if (!impl && log_missing) LOG("[nvn] no host function: %s\n", name);
    return hle_register(name, impl);
}

HLE_FUNC("nvnBootstrapLoader", nvn_bootstrap_loader) {
    const char *name = (const char *)(uintptr_t)c->x[0];
    c->x[0] = nvn_proc(name);
}

// void* nvnDeviceGetProcAddress(const NVNdevice*, const char*)
HLE_FUNC("nvnDeviceGetProcAddress", nvn_device_get_proc_address) {
    const char *name = (const char *)(uintptr_t)c->x[1];
    c->x[0] = nvn_proc(name);
}
