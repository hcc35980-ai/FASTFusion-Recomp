// FAST RMX: imports from the game's other subsdk modules that have no PC counterpart.
#include "../hle.h"

// libcurl (subsdk0): online features stay off. curl_easy_init returns no handle, and every other call fails with
// CURLE_FAILED_INIT, so a caller that skips the null check still sees an error instead of the generic stub's 0
// (CURLE_OK).
#define CURLE_FAILED_INIT 2
HLE_FUNC("curl_easy_init", curl_init_stub) { c->x[0] = 0; }
HLE_FUNC("curl_easy_cleanup", curl_cleanup_stub) { (void)c; }
HLE_FUNC("curl_easy_setopt", curl_setopt_stub) { c->x[0] = CURLE_FAILED_INIT; }
HLE_FUNC("curl_easy_perform", curl_perform_stub) { c->x[0] = CURLE_FAILED_INIT; }
HLE_FUNC("curl_easy_send", curl_send_stub) { c->x[0] = CURLE_FAILED_INIT; }
HLE_FUNC("curl_easy_recv", curl_recv_stub) { c->x[0] = CURLE_FAILED_INIT; }

// nn::hid::ShowControllerSupport: the Controllers applet, which FAST RMX opens at boot (NxAppletController::open) and
// waits on. The host runs no library applets, so the wait never ended; answer as the applet does when the player
// confirms one controller: ControllerSupportResultInfo {int8 player count, pad[3], u32 selected npad id 0}, success.
HLE_FUNC("_ZN2nn3hid21ShowControllerSupportEPNS0_27ControllerSupportResultInfoERKNS0_20ControllerSupportArgE",
         hid_show_controller_support) {
    uint8_t *info = (uint8_t *)(uintptr_t)c->x[0];
    if (info) {
        info[0] = 1;
        info[1] = info[2] = info[3] = 0;
        *(uint32_t *)(info + 4) = 0;
    }
    c->x[0] = 0;
}

// nn::err::ShowError: the system's error applet, which shows the code and returns when the player closes it. The host
// runs no library applets; the SDK's own code waited on the applet's event for ever (FAST Fusion: GameShare, a
// session that never opens -> the game's thread shows the error, and backing out joined that thread: the game froze).
// The code goes to the log and the call returns, as after the player closed the box.
HLE_FUNC("_ZN2nn3err9ShowErrorENS_6ResultE", err_show_error_result) {
    uint32_t r = (uint32_t)c->x[0];
    LOG("[err] ShowError result %#x (%04u-%04u)\n", r, 2000 + (r & 0x1ff), (r >> 9) & 0x1fff);
    (void)c;
}
HLE_FUNC("_ZN2nn3err9ShowErrorENS0_9ErrorCodeE", err_show_error_code) {  // ErrorCode {u32 category, u32 number}, in x0
    LOG("[err] ShowError code %04u-%04u\n", (unsigned)(uint32_t)c->x[0], (unsigned)(c->x[0] >> 32));
    (void)c;
}

// nn::vi (subsdk4): the host window scales the output itself (runtime/nvn/output_scale.c).
HLE_FUNC("_ZN2nn2vi19SetLayerScalingModeEPNS0_5LayerENS0_11ScalingModeE", vi_set_layer_scaling_mode) {
    c->x[0] = 0;
}
