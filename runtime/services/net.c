// Network services, answered as a console with no network: nifm:u (internet connection) and ldn:u (local wireless
// between consoles). FAST RMX's Multiplayer > Online / Local Communication open them; with only the logging stub the
// SDK got no session object back and crashed on a null pointer. Here the objects exist, a connection request is
// never accepted and local wireless fails to start, so the game shows its own "no connection" handling.
#include <string.h>

#include "../hle.h"
#include "../ipc.h"
#include "../kernel.h"

void menu_coming_soon(const char *text);  // runtime/ui/menu.h

static uint32_t new_event_handle(bool signalled) {
    uint32_t w, r;
    KEvent *ev = kernel_create_event_pair(&w, &r);
    if (signalled) {  // (a request that has already finished, as a failure)
        pthread_mutex_lock(&g_klock);
        kernel_signal(ev);
        pthread_mutex_unlock(&g_klock);
    }
    return r;
}

#define RESULT(module, desc) ((uint32_t)(module) | (uint32_t)(desc) << 9)
#define NIFM_NOT_CONNECTED RESULT(110, 300)   // nn::nifm: no connection
#define LDN_DISABLED RESULT(203, 23)          // nn::ldn: wireless off (flight mode)

// ------------------------------------------------------------------ nifm
static void nifm_request(Service *s, IpcReq *req, IpcResp *resp) {
    (void)s;
    switch (req->cmd) {
    case 0: OUT(uint32_t, 0) = 1; resp_size(resp, 4); break;  // GetRequestState: NotSubmitted (never accepted)
    case 1: resp->result = NIFM_NOT_CONNECTED; break;         // GetResult
    case 2:                                                   // GetSystemEventReadableHandles
        resp->copy_handles[resp->ncopy++] = new_event_handle(true);
        resp->copy_handles[resp->ncopy++] = new_event_handle(true);
        break;
    default: break;  // Cancel, Submit, Set*: accept
    }
}

static void nifm_general(Service *s, IpcReq *req, IpcResp *resp) {
    (void)s;
    switch (req->cmd) {
    case 1: OUT(uint32_t, 0) = 1; resp_size(resp, 4); break;  // GetClientId
    case 4:  // CreateRequest: the game wants to go online
        menu_coming_soon("Online play is not part of this build yet. Close this box, then press B to go back to the menu.");
        ipc_return_object(resp, service_new("nifm:IRequest", nifm_request, NULL));
        break;
    case 5: case 12: case 15: resp->result = NIFM_NOT_CONNECTED; break;  // current profile / IP address / IP config
    case 17: case 20: case 21: case 22: OUT(uint8_t, 0) = 0; resp_size(resp, 1); break;  // wireless / ethernet / any request: no
    case 18: resp->result = NIFM_NOT_CONNECTED; break;        // GetInternetConnectionStatus
    default: resp_size(resp, 0x10); break;
    }
}

SERVICE("nifm:u", nifm_u) {
    (void)s;
    if (req->cmd == 4 || req->cmd == 5)  // CreateGeneralServiceOld / CreateGeneralService
        ipc_return_object(resp, service_new("nifm:IGeneralService", nifm_general, NULL));
}

// ------------------------------------------------------------------ ldn
// Local wireless starts and runs, but there is never another console: a scan finds nothing and nobody joins a
// hosted network. (Refusing to start instead left the game spinning without drawing.)
static uint32_t ldn_state;  // nn::ldn::State: 0 none, 1 initialized, 2 access point, 3 network created, 4 station
static void ldn_user(Service *s, IpcReq *req, IpcResp *resp) {
    (void)s;
    LOG("[ldn] cmd %u (state %u)\n", req->cmd, ldn_state);
    switch (req->cmd) {
    case 0: OUT(uint32_t, 0) = ldn_state; resp_size(resp, 4); break;  // GetState
    case 100: resp->copy_handles[resp->ncopy++] = new_event_handle(false); break;  // AttachStateChangeEvent
    case 102: OUT(uint16_t, 0) = 0; resp_size(resp, 2); break;  // Scan: no networks
    case 103: OUT(uint16_t, 0) = 0; resp_size(resp, 2); break;  // ScanPrivate
    case 200: ldn_state = 2; break;                              // OpenAccessPoint
    case 201: case 301: ldn_state = 1; break;                    // CloseAccessPoint / CloseStation
    case 202: case 203: ldn_state = 3; break;                    // CreateNetwork (nobody ever joins)
    case 204: ldn_state = 2; break;                              // DestroyNetwork
    case 300: ldn_state = 4; break;                              // OpenStation
    case 302: case 303: resp->result = RESULT(203, 64); break;   // Connect: network not found
    case 400: case 402:                                          // Initialize
        ldn_state = 1;
        menu_coming_soon("Local wireless play is not part of this build yet. The game stops responding from here: close it and start it again. Split screen works.");
        break;
    case 401: ldn_state = 0; break;                              // Finalize
    default: resp_size(resp, 0x10); break;
    }
}

SERVICE("ldn:u", ldn_u) {
    (void)s;
    if (req->cmd == 0) ipc_return_object(resp, service_new("ldn:IUserLocalCommunicationService", ldn_user, NULL));
}
