// nn::streamplay: the Switch 2's GameShare (FAST Fusion: Multiplayer > GameShare, "With local users" / "Via
// GameChat"). It streams the game to a second console; on a PC there is none. The guest SDK's own code went
// straight to the console's display driver (CreateIndividualDisplays -> nv::InitCheck) and aborted the game, so the
// whole library answers here: nothing to share with, the session never opens (the game shows the system error
// box - nn::err::ShowError, fast_stubs.c - and goes back to its GameShare menu by itself), and the player sees a
// notice. Split screen is the way to play together.
#include "../hle.h"

void menu_coming_soon(const char *text);  // runtime/ui/menu.h

// A failed session open: the user cancelled the invitation (the result the game gets when the player backs out of
// the system's GameShare screen; any failure takes the game's own "not started" path).
#define STREAMPLAY_CANCELLED 0x2a7c  // (module 124, description 83)

static void streamplay_notice(void) {
    menu_coming_soon("GameShare streams the game to another Nintendo Switch 2, so it can't work on PC. Close this box "
                     "to go back to the menu. Use Splitscreen to play together on this PC.");
}

HLE_FUNC("_ZN2nn10streamplay24CreateIndividualDisplaysEi", sp_create_displays) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay25DestroyIndividualDisplaysEv", sp_destroy_displays) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay21GetRequiredMemorySizeENS0_14StreamPlayTypeENS0_13StreamingModeEi", sp_mem_size) {
    c->x[0] = 0x1000;  // (the game allocates this and hands it to Initialize; nothing uses it)
}
HLE_FUNC("_ZN2nn10streamplay10InitializeENS0_14StreamPlayTypeENS0_13StreamingModeEPvm", sp_init) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay8FinalizeEv", sp_finalize) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay31OpenSessionWithMatchmakeSupportEPNS0_11SessionInfoERKNS0_15MatchmakeConfigE",
         sp_open_session) {
    LOG("[streamplay] GameShare session asked for: not on PC\n");
    streamplay_notice();
    c->x[0] = STREAMPLAY_CANCELLED;
}
HLE_FUNC("_ZN2nn10streamplay12CloseSessionEv", sp_close_session) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay14StartStreamingEv", sp_start_streaming) { c->x[0] = STREAMPLAY_CANCELLED; }
HLE_FUNC("_ZN2nn10streamplay18GetConnectionStateEPNS0_15ConnectionStateE", sp_connection_state) {
    uint32_t *st = (uint32_t *)(uintptr_t)c->x[0];
    if (st) *st = 0;  // not connected
    c->x[0] = 0;
}
HLE_FUNC("_ZN2nn10streamplay13GetGuestNsaIdEPNS_7account23NetworkServiceAccountIdENS0_7GuestIdE", sp_guest_nsa) {
    c->x[0] = STREAMPLAY_CANCELLED;
}
HLE_FUNC("_ZN2nn10streamplay16GetGuestNicknameEPNS_7account8NicknameENS0_7GuestIdE", sp_guest_nickname) {
    char *n = (char *)(uintptr_t)c->x[0];
    if (n) n[0] = 0;
    c->x[0] = STREAMPLAY_CANCELLED;
}
HLE_FUNC("_ZN2nn10streamplay20GetGuestProfileImageEPmPvmNS0_7GuestIdE", sp_guest_image) {
    uint64_t *size = (uint64_t *)(uintptr_t)c->x[0];
    if (size) *size = 0;
    c->x[0] = STREAMPLAY_CANCELLED;
}
// GetGuestPadStates<style>: the number of states written - no guests, none
HLE_FUNC("_ZN2nn10streamplay17GetGuestPadStatesEPNS0_13GuestPadStateINS_3hid16NpadFullKeyStateEEEiRKNS0_10GuestPadIdE",
         sp_pads_fullkey) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay17GetGuestPadStatesEPNS0_13GuestPadStateINS_3hid16NpadJoyDualStateEEEiRKNS0_10GuestPadIdE",
         sp_pads_dual) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay17GetGuestPadStatesEPNS0_13GuestPadStateINS_3hid16NpadJoyLeftStateEEEiRKNS0_10GuestPadIdE",
         sp_pads_left) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay17GetGuestPadStatesEPNS0_13GuestPadStateINS_3hid17NpadHandheldStateEEEiRKNS0_10GuestPadIdE",
         sp_pads_handheld) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay17GetGuestPadStatesEPNS0_13GuestPadStateINS_3hid17NpadJoyRightStateEEEiRKNS0_10GuestPadIdE",
         sp_pads_right) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay19GetGuestPadStyleSetERKNS0_10GuestPadIdE", sp_pad_style) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay21GetNativeWindowHandleENS0_7GuestIdE", sp_window) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay21WriteGuestAudioStreamENS0_7GuestIdEPKvi", sp_audio) { c->x[0] = 0; }
HLE_FUNC("_ZN2nn10streamplay23SetGuestNpadJoyHoldTypeENS_3hid15NpadJoyHoldTypeE", sp_hold_type) { (void)c; }
HLE_FUNC("_ZN2nn10streamplay29SetSupportedGuestNpadStyleSetENS_4util10BitFlagSetILi32ENS_3hid12NpadStyleTagEEE",
         sp_style_set) { (void)c; }
