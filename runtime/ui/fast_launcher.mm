// FAST Fusion's start screen: PLAY and the settings, as numbered pages down the left side (main.c shows it instead of
// launcher.mm's when the game files are FAST Fusion's). ImGui + SDL3 on Metal or Vulkan.
//   LARECOMP_LAUNCHER_SHOT=<frame>[:<page 0..3>] (test): save build/launcher.png at that frame and exit
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <zstd.h>
#endif
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <vector>
#include <dirent.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <string>
#include <sys/stat.h>
#include <chrono>
#include <unistd.h>

#include "imgui.h"
#include "imgui_internal.h"  // (ImHashStr: the test hook that opens a dropdown)
#include "imgui_impl_sdl3.h"
#ifdef __APPLE__
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include "imgui_impl_metal.h"
#else
#include "imgui_impl_vulkan.h"
#endif

#include "../gamebuild.h"
#include "../gamelib.h"
#if defined(_WIN32) && LARECOMP_IOSEXPORT
#include "../androidexport.h"
#define FAST_ANDROID_EXPORT 1
#else
#define FAST_ANDROID_EXPORT 0
#endif
extern "C" {
#include "input_bind.h"
#include "game_addresses.h"
#include "paths.h"
#include "settings.h"
#include "nvn/output_scale.h"
void ui_window_init(void);
extern bool g_window_remember_hold;  // runtime/ui/menu.mm
SDL_Window *ui_window(void);
#ifdef __APPLE__
void *ui_metal_layer(void);
void *ui_metal_device(void);
#else
bool vk_frame_begin(const float clear[4]);
void vk_frame_end(const char *shot_path);
void *vk_frame_cmd(void);
bool vk_imgui_backend_init(void);
void vk_imgui_backend_shutdown(void);
void vk_imgui_fonts_rebuild(void);
const char *vk_gpu_name(void);
#endif
}

#include "fast_display.inc"
#include "fast_icons.inc"

namespace {
using namespace FusionDisplay;

#ifdef __APPLE__
#include "fast_metal.inc"
#endif

enum { P_PLAY, P_DISPLAY, P_CONTROLS, P_GENERAL, P_N };
const char *const k_pages[P_N] = {"GAME", "DISPLAY", "CONTROLS", "GENERAL"};
const char *const k_subs[P_N] = {"Your game files, and how to play", "Screen, performance and picture quality", "Vibration, button layout and key bindings",
                                 "Sound, folders, shaders and defaults"};
const ImU32 C_ACC = IM_COL32(255, 42, 122, 255), C_ACC_HI = IM_COL32(255, 96, 160, 255), C_TEXT = IM_COL32(236, 238, 244, 255),
            C_DIM = IM_COL32(140, 146, 160, 255), C_LINE = IM_COL32(255, 255, 255, 26), C_BOX = IM_COL32(24, 26, 34, 255),
            C_ROW = IM_COL32(255, 255, 255, 12);
ImFont *F_body, *F_small, *F_head, *F_nav, *F_menu, *F_title, *F_big;
float S = 1;         // layout scale: 1 at 1080 lines
std::string g_hint;  // the hovered row's description (bottom bar)
std::string g_root;
long long g_cache_bytes = -1;
const int k_win_dims[][2] = {{1280, 720}, {1280, 800}, {1600, 900}, {1920, 1080}, {1920, 1200}, {2560, 1080}, {2560, 1440}, {2560, 1600}, {3200, 1800}, {3440, 1440}, {3840, 2160}, {5120, 1440}, {5120, 2880}};
constexpr int win_count = sizeof k_win_dims / sizeof k_win_dims[0];
std::string g_display = "Unknown";  // this PC's display, e.g. "1920 x 1080, 60 Hz"
int g_disp_w, g_disp_h;  // (its size in pixels: the Display page's picture advice)

// The display this PC has: shown on the Display page, and the default for the game's window (the largest listed size
// that still fits inside it) until the player picks one. Fullscreen (the default) uses the whole display as it is.
void display_defaults(SDL_Window *win) {
    const SDL_DisplayMode *m = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(win));
    if (!m || m->w <= 0) return;
    char b[64];
    g_disp_w = (int)lround(m->w * m->pixel_density);
    g_disp_h = (int)lround(m->h * m->pixel_density);
    if (m->refresh_rate > 0) snprintf(b, sizeof b, "%d x %d, %d Hz", g_disp_w, g_disp_h, (int)(m->refresh_rate + 0.5f));
    else snprintf(b, sizeof b, "%d x %d", g_disp_w, g_disp_h);
    g_display = b;
    if (g_settings.game_w > 0 && g_settings.game_h > 0) return;
    int k = 0;
    for (int i = 1; i < win_count; i++) {
        int w = k_win_dims[i][0], h = k_win_dims[i][1];
        if (w < m->w && h < m->h && w*h > k_win_dims[k][0]*k_win_dims[k][1]) k = i;
    }
    g_settings.game_w = k_win_dims[k][0], g_settings.game_h = k_win_dims[k][1];
    fprintf(stderr, "[launcher] display %s: default game window %dx%d\n", b, g_settings.game_w, g_settings.game_h);
}

void load_fonts(float s, float density) {
    ImGuiIO &io = ImGui::GetIO();
    io.Fonts->Clear();
#ifdef _WIN32
    const char *body = "C:/Windows/Fonts/bahnschrift.ttf", *bold = "C:/Windows/Fonts/segoeuib.ttf", *big = "C:/Windows/Fonts/impact.ttf";
#else
    // Arch / SteamOS, Debian and Fedora install DejaVu in different folders.
    auto face = [](const char *file) {
        char bundled[1100];
        if (rt_resource(file, NULL, bundled, sizeof bundled)) return std::string(bundled);
        for (const char *dir : {"/usr/share/fonts/TTF/", "/usr/share/fonts/truetype/dejavu/", "/usr/share/fonts/dejavu-sans-fonts/"}) {
            std::string path = std::string(dir) + file;
            if (access(path.c_str(), R_OK) == 0) return path;
        }
        return std::string();
    };
    auto regular = face("DejaVuSans.ttf"), heavy = face("DejaVuSans-Bold.ttf");
    const char *body = regular.c_str(), *bold = heavy.empty() ? body : heavy.c_str(), *big = bold;
#endif
    auto add = [&](const char *p, float px) -> ImFont * {
        ImFontConfig cfg;
        cfg.RasterizerDensity = density;
        ImFont *f = access(p, R_OK) == 0 ? io.Fonts->AddFontFromFileTTF(p, px * s, &cfg) : NULL;
        if (f) return f;
        cfg.SizePixels = px * s;
        return io.Fonts->AddFontDefault(&cfg);
    };
    F_body = add(body, 27), F_small = add(body, 21), F_head = add(bold, 24), F_nav = add(body, 34), F_menu = add(body, 50);
    F_title = add(big, 68), F_big = add(big, 120);
    io.Fonts->Build();
}

long long dir_bytes(const std::string &d) {
    long long n = 0;
    DIR *dp = opendir(d.c_str());
    if (!dp) return 0;
    while (struct dirent *e = readdir(dp)) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        std::string p = d + "/" + e->d_name;
        struct stat sb;
        if (stat(p.c_str(), &sb)) continue;
        n += S_ISDIR(sb.st_mode) ? dir_bytes(p) : (long long)sb.st_size;
    }
    closedir(dp);
    return n;
}
void dir_clear(const std::string &d) {
    DIR *dp = opendir(d.c_str());
    if (!dp) return;
    while (struct dirent *e = readdir(dp)) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        std::string p = d + "/" + e->d_name;
        struct stat sb;
        if (stat(p.c_str(), &sb)) continue;
        if (S_ISDIR(sb.st_mode)) dir_clear(p), rmdir(p.c_str());
        else remove(p.c_str());
    }
    closedir(dp);
}
std::string cache_dir() { return std::string(rt_data_root()) + "/cache"; }
bool exists(const std::string &p) { struct stat sb; return stat(p.c_str(), &sb) == 0; }
void open_folder(const std::string &p) {
    std::string u = "file:///" + p;
    for (char &c : u) if (c == '\\') c = '/';
    SDL_OpenURL(u.c_str());
}

void text(ImFont *f, ImU32 col, ImVec2 at, const char *s) { ImGui::GetWindowDrawList()->AddText(f, f->FontSize, at, col, s); }
float text_w(ImFont *f, const char *s) { return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, s).x; }

// ---------------------------------------------------------------- rows (inside a column child window)
// ---------------------------------------------------------------- controller and keyboard focus (settings screen)
// Every control of the page is one list in drawing order (left column, right column, then the bottom bar): Up/Down
// move along it, Left/Right change the focused setting, A picks (opens a list, presses a button), B goes back, LB/RB
// change tabs. ImGui's own navigation is only used inside a list that is open (user 2026-12-08: the settings weren't
// easy to use with a controller).
struct FocusNav {
    bool screen;  // the settings screen is being drawn
    bool live;    // it takes the keys this frame (no list or box open, no key being captured)
    bool on;      // the focus is shown: a controller or keyboard key was used since the mouse last moved
    int focus, count, prev_count;
    int dx, tab;  // Left/Right, LB/RB this frame
    bool act, back, moved;
    int sub = 1;  // the bindings table: 0 the keyboard box, 1 the controller box
} g_nav;
bool g_row_focus;  // the row row() just started has the focus

bool nav_key(ImGuiKey a, ImGuiKey b, ImGuiKey c) { return ImGui::IsKeyPressed(a) || ImGui::IsKeyPressed(b) || ImGui::IsKeyPressed(c); }
void nav_begin(bool live) {
    FocusNav &n = g_nav;
    n.screen = true, n.live = live;
    n.prev_count = n.count, n.count = 0, n.dx = n.tab = 0, n.act = n.back = n.moved = false;
    ImGuiIO &io = ImGui::GetIO();
    if (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) n.on = false;
    if (!live) return;
    int dy = nav_key(ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown, ImGuiKey_DownArrow) -
             nav_key(ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp, ImGuiKey_UpArrow);
    int dx = nav_key(ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight, ImGuiKey_RightArrow) -
             nav_key(ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft, ImGuiKey_LeftArrow);
    bool act = nav_key(ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, ImGuiKey_KeypadEnter);
    n.back = ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
    n.tab = (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) ? 1 : 0) - (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) ? 1 : 0);
    if (n.tab) n.focus = 0, n.moved = true;
    if (!n.on) {  // (the first press only shows where the focus is)
        if (dy || dx || act || n.tab) n.on = true;
        return;
    }
    n.dx = dx, n.act = act;
    if (dy && n.prev_count > 0) {
        n.focus += dy, n.moved = true;
        if (n.focus < 0) n.focus = n.prev_count - 1;
        if (n.focus >= n.prev_count) n.focus = 0;
    }
    if (n.prev_count > 0 && n.focus >= n.prev_count) n.focus = n.prev_count - 1;
}
void nav_end() { g_nav.screen = g_nav.live = false, g_nav.dx = g_nav.tab = 0, g_nav.act = g_nav.back = false; }
// `id`: one string literal per view of the popup (compared by address). A popup's own controller focus (the page's is off while a popup is open): its buttons are one row, Left / Right
// between them, A presses, g_nav.back is B. The focus starts on button `start` when the popup opens, and A does
// nothing until it was let go (the press that opened the popup, held, must not press a button in it).
void popup_nav_begin(const char *id, int start) {
    static const char *last_id;
    static int last_frame = -10;
    static bool armed;
    int fc = ImGui::GetFrameCount();
    bool first = last_id != id || fc > last_frame + 1;
    last_id = id, last_frame = fc;
    int keep = g_nav.focus;
    nav_begin(true);
    g_nav.focus = first ? start : keep;  // (Up / Down are not the popup's: a popup has one row of buttons)
    if (first) armed = false;
    if (!ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown) && !ImGui::IsKeyDown(ImGuiKey_Enter) && !ImGui::IsKeyDown(ImGuiKey_KeypadEnter)) armed = true;
    if (!armed || first) g_nav.act = false;
    if (first) g_nav.back = false;
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);  // (this focus, not ImGui's own navigation: one press, one button)
}
void popup_nav_end() {
    FocusNav &n = g_nav;
    if (n.count > 0) {  // (Left past the first button: the last, Right past the last: the first)
        if (n.focus < 0) n.focus = n.count - 1;
        if (n.focus >= n.count) n.focus = 0;
    }
    ImGui::PopItemFlag();
    nav_end();
}
// Up / Down (D-pad, either stick, the arrow keys) held: scrolls the current child window
void popup_nav_scroll() {
    auto down = [](ImGuiKey a, ImGuiKey b, ImGuiKey c) { return ImGui::IsKeyDown(a) || ImGui::IsKeyDown(b) || ImGui::IsKeyDown(c); };
    float d = (down(ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown, ImGuiKey_DownArrow) || ImGui::IsKeyDown(ImGuiKey_GamepadRStickDown) ? 1.0f : 0.0f) -
              (down(ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp, ImGuiKey_UpArrow) || ImGui::IsKeyDown(ImGuiKey_GamepadRStickUp) ? 1.0f : 0.0f);
    if (d != 0) ImGui::SetScrollY(ImGui::GetScrollY() + d * 2800 * S * ImGui::GetIO().DeltaTime);
    // LB / RB (Page Up / Page Down): a page at a time (user 2026-12-10: the licence must be quick to scroll)
    float pg = (ImGui::IsKeyPressed(ImGuiKey_GamepadR1) || ImGui::IsKeyPressed(ImGuiKey_PageDown) ? 1.0f : 0.0f) -
               (ImGui::IsKeyPressed(ImGuiKey_GamepadL1) || ImGui::IsKeyPressed(ImGuiKey_PageUp) ? 1.0f : 0.0f);
    if (pg != 0) ImGui::SetScrollY(ImGui::GetScrollY() + pg * ImGui::GetWindowHeight() * 0.9f);
}
// the next control in the list: true when it has the focus
bool nav_item() {
    FocusNav &n = g_nav;
    if (!n.screen) return false;
    int me = n.count++;
    return n.on && me == n.focus;
}
bool item_disabled() { return (GImGui->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0; }
void focus_frame(ImVec2 a, ImVec2 b) {  // (the pink outline round a focused button)
    ImGui::GetWindowDrawList()->AddRect(ImVec2(a.x - 3 * S, a.y - 3 * S), ImVec2(b.x + 3 * S, b.y + 3 * S), C_ACC, 0, 0, 3 * S);
}

// ---- the button map by FAST Fusion's own actions (its Controller Configuration screen, default layout): A accelerate,
// R boost, X switch phase, L jump, ZL / ZR lean, D-pad change view, Plus pause, left stick steer; B brakes (and is
// the menus' back). The Switch inputs the game doesn't use (Y, Minus, the stick presses) aren't listed. The swap toggles are gone from the page: a
// rebind stores the button pressed (bindings.c label_swap), so this map is the one place a button is chosen.
struct FastAction { int slot; const char *name, *note; };
static const FastAction k_fast_actions[] = {
    {BIND_A, "Accelerate", "menus: select"}, {BIND_B, "Brake", "menus: back"}, {BIND_X, "Switch phase", nullptr},
    {BIND_R, "Boost", nullptr}, {BIND_L, "Jump", nullptr}, {BIND_ZL, "Lean left", nullptr}, {BIND_ZR, "Lean right", nullptr},
    {BIND_UP, "Change view", "menus: up"}, {BIND_PLUS, "Pause", nullptr},
    {BIND_LS_LEFT, "Steer left", nullptr}, {BIND_LS_RIGHT, "Steer right", nullptr},
    {BIND_LS_UP, "Stick up", "menus"}, {BIND_LS_DOWN, "Stick down", "menus"},
    {BIND_DOWN, "Menu down", nullptr}, {BIND_LEFT, "Menu left", nullptr}, {BIND_RIGHT, "Menu right", nullptr},
};
enum { N_FAST_ACTIONS = sizeof k_fast_actions / sizeof *k_fast_actions };

// The actions on controller button `host` now ("Accelerate / Pause"), "" for none
static std::string fast_host_actions(int host) {
    std::string s;
    for (int i = 0; i < N_FAST_ACTIONS; i++) {
        int slot = k_fast_actions[i].slot;
        if (slot >= BIND_PAD_COUNT || slot == BIND_DOWN || slot == BIND_LEFT || slot == BIND_RIGHT) continue;
        if (bind_pad_host(slot) == host) s += (s.empty() ? "" : " / "), s += k_fast_actions[i].name;
    }
    return s;
}

// A controller drawn with a callout per button: what it does in FAST Fusion with the current map (Xbox-shaped; the
// buttons' own letters from the connected pad's family).
static void fast_pad_diagram(float w) {
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 o = ImGui::GetCursorScreenPos();
    float bw = w * 0.40f, bh = bw * 0.68f, h = bh + 70 * S;
    float bx = o.x + (w - bw) * 0.5f, by = o.y + 34 * S;
    auto P = [&](float u, float v) { return ImVec2(bx + u * bw, by + v * bh); };
    ImU32 body = IM_COL32(52, 56, 70, 255), edge = IM_COL32(120, 126, 145, 255), btn = IM_COL32(28, 30, 38, 255);
    // shoulders, then the body (two grips and the middle)
    dl->AddRectFilled(P(0.12f, -0.10f), P(0.32f, 0.02f), body, 6 * S), dl->AddRectFilled(P(0.68f, -0.10f), P(0.88f, 0.02f), body, 6 * S);
    dl->AddRectFilled(P(0.14f, -0.20f), P(0.28f, -0.10f), body, 5 * S), dl->AddRectFilled(P(0.72f, -0.20f), P(0.86f, -0.10f), body, 5 * S);
    dl->AddCircleFilled(P(0.21f, 0.62f), bw * 0.20f, body, 40), dl->AddCircleFilled(P(0.79f, 0.62f), bw * 0.20f, body, 40);
    dl->AddRectFilled(P(0.06f, 0.0f), P(0.94f, 0.60f), body, bw * 0.14f);
    dl->AddRectFilled(P(0.30f, 0.35f), P(0.70f, 0.80f), body, bw * 0.10f);
    int fam = bind_label_family();
    struct Spot { int host; float u, v; bool left; const char *fixed; };
    // (callout order top to bottom on each side)
    static const Spot spots[] = {
        {PADB_LTRIGGER, 0.21f, -0.15f, true, nullptr}, {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 0.22f, -0.04f, true, nullptr},
        {SDL_GAMEPAD_BUTTON_BACK, 0.41f, 0.30f, true, nullptr}, {-2, 0.25f, 0.30f, true, "Steer"},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, 0.37f, 0.56f, true, nullptr}, {SDL_GAMEPAD_BUTTON_LEFT_STICK, 0.25f, 0.30f, true, nullptr},
        {PADB_RTRIGGER, 0.79f, -0.15f, false, nullptr}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0.78f, -0.04f, false, nullptr},
        {SDL_GAMEPAD_BUTTON_START, 0.59f, 0.30f, false, nullptr}, {SDL_GAMEPAD_BUTTON_NORTH, 0.78f, 0.17f, false, nullptr},
        {SDL_GAMEPAD_BUTTON_EAST, 0.86f, 0.30f, false, nullptr}, {SDL_GAMEPAD_BUTTON_WEST, 0.70f, 0.30f, false, nullptr},
        {SDL_GAMEPAD_BUTTON_SOUTH, 0.78f, 0.43f, false, nullptr}, {-1, 0.63f, 0.56f, false, nullptr},
    };
    // buttons
    dl->AddCircleFilled(P(0.25f, 0.30f), bw * 0.075f, btn, 30), dl->AddCircle(P(0.25f, 0.30f), bw * 0.075f, edge, 30, 2 * S);
    dl->AddCircleFilled(P(0.63f, 0.56f), bw * 0.075f, btn, 30), dl->AddCircle(P(0.63f, 0.56f), bw * 0.075f, edge, 30, 2 * S);
    ImVec2 dp = P(0.37f, 0.56f);
    float dw = bw * 0.035f, dlen = bw * 0.085f;
    dl->AddRectFilled(ImVec2(dp.x - dw, dp.y - dlen), ImVec2(dp.x + dw, dp.y + dlen), btn, 2 * S);
    dl->AddRectFilled(ImVec2(dp.x - dlen, dp.y - dw), ImVec2(dp.x + dlen, dp.y + dw), btn, 2 * S);
    dl->AddCircleFilled(P(0.41f, 0.30f), bw * 0.025f, btn), dl->AddCircleFilled(P(0.59f, 0.30f), bw * 0.025f, btn);
    static const struct { int host; float u, v; ImU32 col; } face[] = {
        {SDL_GAMEPAD_BUTTON_NORTH, 0.78f, 0.17f, IM_COL32(230, 190, 40, 255)}, {SDL_GAMEPAD_BUTTON_EAST, 0.86f, 0.30f, IM_COL32(220, 60, 60, 255)},
        {SDL_GAMEPAD_BUTTON_WEST, 0.70f, 0.30f, IM_COL32(50, 120, 230, 255)}, {SDL_GAMEPAD_BUTTON_SOUTH, 0.78f, 0.43f, IM_COL32(70, 180, 80, 255)},
    };
    auto draw_face = [&]() {
    for (auto &f : face) {
        ImVec2 c = P(f.u, f.v);
        float r = bw * 0.05f;
        dl->AddCircleFilled(c, r, f.col, 24);
        const char *l = bind_pad_label(f.host, fam);
        if (l && strlen(l) <= 2) {
            ImVec2 ts = F_small->CalcTextSizeA(F_small->FontSize * 0.8f, FLT_MAX, 0, l);
            dl->AddText(F_small, F_small->FontSize * 0.8f, ImVec2(c.x - ts.x / 2, c.y - ts.y / 2), IM_COL32(255, 255, 255, 255), l);
        }
    }
    };  // (drawn after the callouts: over their lines)
    // callouts: a line from the button out to its side, the action, then the button's own name under it
    int nl = 0, nr = 0;
    for (auto &s : spots)
        if (s.fixed || (s.host >= 0 && !fast_host_actions(s.host).empty())) (s.left ? nl : nr)++;
    int nmax = nl > nr ? nl : nr;
    float top = by - 30 * S, step = (bh + 70 * S) / (nmax > 5 ? nmax : 5);
    // (each side in the order the buttons sit, top to bottom; at the same height the one nearer the side first, so
    // the lines don't cross)
    Spot order[sizeof spots / sizeof *spots];
    int no = 0;
    for (auto &s : spots) order[no++] = s;
    std::stable_sort(order, order + no, [](const Spot &a, const Spot &b) {
        if (a.left != b.left) return a.left;
        if (fabsf(a.v - b.v) > 0.01f) return a.v < b.v;
        return a.left ? a.u < b.u : a.u > b.u;
    });
    int il = 0, ir = 0;
    for (auto &s : order) {
        std::string act = s.fixed ? s.fixed : s.host >= 0 ? fast_host_actions(s.host) : "";
        if (act.empty()) continue;  // (a button the game doesn't use: no callout)
        int k = s.left ? il++ : ir++;
        float ly = top + step * k + step * 0.5f;
        ImVec2 a = P(s.u, s.v), b(s.left ? bx - 14 * S : bx + bw + 14 * S, ly);
        bool none = act.empty();
        ImU32 lc = none ? IM_COL32(255, 255, 255, 40) : IM_COL32(255, 255, 255, 120);
        dl->AddLine(a, ImVec2(a.x + (b.x - a.x) * 0.35f, b.y), lc, 1.5f * S);
        dl->AddLine(ImVec2(a.x + (b.x - a.x) * 0.35f, b.y), b, lc, 1.5f * S);
        dl->AddCircleFilled(a, 3 * S, lc);
        const char *t = none ? "-" : act.c_str();
        const char *sub = s.fixed ? "Left stick" : bind_pad_label(s.host, fam);
        ImVec2 ts = F_small->CalcTextSizeA(F_small->FontSize, FLT_MAX, 0, t);
        float tx = s.left ? b.x - 8 * S - ts.x : b.x + 8 * S;
        dl->AddText(F_small, F_small->FontSize, ImVec2(tx, ly - ts.y * 0.75f), none ? C_DIM : C_TEXT, t);
        if (sub) {
            float fs = F_small->FontSize * 0.78f;
            ImVec2 ss = F_small->CalcTextSizeA(fs, FLT_MAX, 0, sub);
            dl->AddText(F_small, fs, ImVec2(s.left ? b.x - 8 * S - ss.x : b.x + 8 * S, ly + ts.y * 0.2f), C_DIM, sub);
        }
    }
    draw_face();
    ImGui::Dummy(ImVec2(w, h + 30 * S));
}

void section(const char *name) {
    ImGui::Dummy(ImVec2(0, 14 * S));
    ImVec2 p = ImGui::GetCursorScreenPos();
    fusion_icon(name, p, 26 * S, C_ACC);
    text(F_head, C_TEXT, ImVec2(p.x + 38 * S, p.y - 2 * S), name);
    ImGui::Dummy(ImVec2(0, 38 * S));
}
// A row: its label on the left; returns where the control goes (right part), sets *w to its width
ImVec2 row(const char *label, const char *desc, float *w, float frac = 0.48f, bool nav = true) {
    float W = ImGui::GetContentRegionAvail().x, H = 52 * S;
    ImVec2 p = ImGui::GetCursorScreenPos();
    bool hov = ImGui::IsMouseHoveringRect(p, ImVec2(p.x + W, p.y + H)) && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    g_row_focus = nav && nav_item();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    if (hov || g_row_focus) dl->AddRectFilled(p, ImVec2(p.x + W, p.y + H), C_ROW), g_hint = desc;
    if (g_row_focus) {
        dl->AddRectFilled(p, ImVec2(p.x + 5 * S, p.y + H), C_ACC);
        if (g_nav.moved) ImGui::SetScrollHereY(0.5f);
    }
    dl->AddLine(ImVec2(p.x, p.y + H), ImVec2(p.x + W, p.y + H), C_LINE);
    text(F_body, C_TEXT, ImVec2(p.x + 14 * S, p.y + (H - F_body->FontSize) * 0.5f), label);
    *w = W * frac;
    ImVec2 at(p.x + W - *w - 8 * S, p.y + 7 * S);
    ImGui::Dummy(ImVec2(W, H));
    return at;
}
void control_style(bool push) {
    if (push) {
        ImGui::PushStyleColor(ImGuiCol_FrameBg, C_BOX);
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(38, 41, 54, 255));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(48, 52, 68, 255));
        ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(255, 255, 255, 50));
        ImGui::PushStyleColor(ImGuiCol_Button, C_BOX);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(38, 41, 54, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, C_ACC);
        ImGui::PushStyleColor(ImGuiCol_SliderGrab, C_ACC);
        ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, C_ACC_HI);
        ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(18, 20, 27, 250));
        ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(255, 42, 122, 90));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, IM_COL32(255, 42, 122, 140));
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, C_ACC);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(14 * S, (38 * S - F_body->FontSize) * 0.5f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8 * S, 8 * S));
        ImGui::PushFont(F_body);
    } else {
        ImGui::PopFont();
        ImGui::PopStyleVar(4);
        ImGui::PopStyleColor(13);
    }
}
bool combo(const char *label, const char *desc, int *idx, const char *const *items, int n) {
    float w;
    ImVec2 at = row(label, desc, &w), back = ImGui::GetCursorScreenPos();
    bool changed = false;
    ImGui::SetCursorScreenPos(at);
    ImGui::SetNextItemWidth(w);
    control_style(true);
    ImGui::PushID(label);
    if (*idx < 0 || *idx >= n) *idx = 0;
    bool foc = g_row_focus && !item_disabled();
    if (foc && g_nav.dx) *idx = (*idx + g_nav.dx + n) % n, changed = true;  // (Left/Right: the next value)
    if (foc && g_nav.act) ImGui::OpenPopup(ImHashStr("##ComboPopup", 0, ImGui::GetID("##c")));  // (A: the list)
    // the list: every entry in view (no 8-entry limit), with room round the text (the window's padding is 0)
    static const char *open_test = getenv("LARECOMP_LAUNCHER_OPEN");  // (test) <row label>: its list open
    if (open_test && !strcmp(open_test, label) && ImGui::GetFrameCount() == 20)
        ImGui::OpenPopup(ImHashStr("##ComboPopup", 0, ImGui::GetID("##c")));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6 * S, 6 * S));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8 * S, 4 * S));
    if (ImGui::BeginCombo("##c", items[*idx], ImGuiComboFlags_HeightLargest)) {
        ImGui::PushItemFlag(ImGuiItemFlags_NoNav, false);  // (the open list: ImGui's own navigation)
        float ih = F_body->FontSize + 14 * S;
        for (int i = 0; i < n; i++) {
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::PushID(i);
            if (ImGui::Selectable("##i", i == *idx, 0, ImVec2(0, ih)) && i != *idx) *idx = i, changed = true;
            if (i == *idx) ImGui::SetItemDefaultFocus();
            ImGui::PopID();
            ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + 10 * S, p.y + 7 * S), C_TEXT, items[i]);
        }
        ImGui::PopItemFlag();
        ImGui::EndCombo();
    }
    ImGui::PopStyleVar(3);
    ImGui::PopID();
    control_style(false);
    ImGui::SetCursorScreenPos(back);
    return changed;
}
bool toggle(const char *label, const char *desc, bool *v) {
    static const char *const onoff[] = {"Off", "On"};
    int i = *v;
    bool c = combo(label, desc, &i, onoff, 2);
    *v = i != 0;
    return c;
}
bool slider(const char *label, const char *desc, int *v, int lo, int hi) {
    float w;
    ImVec2 at = row(label, desc, &w), back = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(at);
    ImGui::SetNextItemWidth(w);
    control_style(true);
    ImGui::PushID(label);
    bool fc = g_row_focus && !item_disabled() && g_nav.dx;
    if (fc) *v = *v + g_nav.dx * 5 < lo ? lo : *v + g_nav.dx * 5 > hi ? hi : *v + g_nav.dx * 5;  // (Left/Right: 5% steps)
    bool c = ImGui::SliderInt("##s", v, lo, hi, "%d%%", ImGuiSliderFlags_AlwaysClamp) || fc;
    ImGui::PopID();
    control_style(false);
    ImGui::SetCursorScreenPos(back);
    return c;
}
bool button_row(const char *label, const char *desc, const char *btn) {
    float w;
    ImVec2 at = row(label, desc, &w), back = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos(at);
    control_style(true);
    ImGui::PushID(label);
    bool foc = g_row_focus && !item_disabled();
    bool c = ImGui::Button(btn, ImVec2(w, 38 * S)) || (foc && g_nav.act);
    ImGui::PopID();
    control_style(false);
    ImGui::SetCursorScreenPos(back);
    return c;
}
void info_row(const char *label, const char *value, ImU32 col = C_TEXT) {
    float w;
    ImVec2 at = row(label, "", &w, 0.55f, false);
    text(F_body, col, ImVec2(at.x, at.y + (38 * S - F_body->FontSize) * 0.5f), value);
}

// ---------------------------------------------------------------- settings <-> rows

static bool g_disp_adv;  // Settings > Display: the ADVANCED rows shown
// Use the same window and display budget for the launcher preview and Play.
static void play_window_size(SDL_Window *win, int &w, int &h) {
    w = g_settings.game_w > 0 ? g_settings.game_w : 1280;
    h = g_settings.game_h > 0 ? g_settings.game_h : 720;
    if (g_settings.remember_window && g_settings.window_w >= 320 && g_settings.window_h >= 180) {
        w = g_settings.window_w;
        h = g_settings.window_h;
    }
    SDL_Rect ub;
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(win), &ub)) {
        int bt = 0, bl = 0, bb = 0, br = 0;
        SDL_GetWindowBordersSize(win, &bt, &bl, &bb, &br);
        double k = fmin((ub.w - bl - br) / (double)w, (ub.h - bt - bb) / (double)h);
        if (k > 0 && k < 1) { w = (int)(w * k); h = (int)(h * k); }
    }
}

static void picture_advice(SDL_Window *win, char *b, size_t n) {
    int tw = g_disp_w, th = g_disp_h, rw, rh;
    if (!g_settings.fullscreen) {
        play_window_size(win, tw, th);
        float density = std::max(1.0f, SDL_GetWindowPixelDensity(win));
        tw = (int)lround(tw * density);
        th = (int)lround(th * density);
    }
    if (tw <= 0 || th <= 0) { snprintf(b, n, "-"); return; }
    bool fill = g_settings.aspect == ASPECT_UNLOCKED;
    output_scale_fusion_preview(tw, th, fill, &rw, &rh);
    if (!fill) {
        double fit = fmin(tw / 1920.0, th / 1080.0);
        tw = (int)lround(1920 * fit);
        th = (int)lround(1080 * fit);
    }
    if (rw == tw && rh == th) snprintf(b, n, "%d x %d (native)", rw, rh);
    else snprintf(b, n, "%d x %d to %d x %d", rw, rh, tw, th);
}
void rows_resolution() {
    int i = res_get();
    if (combo("Internal resolution", "Follow the game window or select a percentage. Render targets are limited to 3840 x 2160.", &i, k_res, resolution_count)) res_set(i);
    i = ups_get();
    if (combo("Upscaler", upscale_help, &i, k_ups, 3)) ups_set(i);
}
void rows_overlay() {
    int i = overlay_get();
    if (combo("Performance overlay", "F10 cycles between Off, Frame rate and Detailed during play.", &i, k_overlay, 3)) overlay_set(i);
    static const char *const corners[] = {"Top left", "Top right", "Bottom left", "Bottom right"};
    i = g_settings.fps_corner >= FPS_TOP_LEFT && g_settings.fps_corner < N_FPS_CORNERS ? g_settings.fps_corner - 1 : 0;
    if (combo("Overlay position", "Which corner of the screen the overlay sits in.", &i, corners, 4)) {
        g_settings.fps_corner = i + 1;
        if (g_settings.show_fps != FPS_OFF) g_settings.show_fps = g_settings.fps_corner;
    }
}
void row_fullscreen(SDL_Window *win) {
    // The game's: this launcher always fills the screen (user 2026-12-10: switching it off here made the launcher a
    // small fixed window)
    (void)win;
    toggle("Fullscreen", "Play the game fullscreen. Off: the game opens in a window of the size below. This launcher always fills the screen.", &g_settings.fullscreen);
}

// Unlock everything: the game's save is "sSavedata" + a JSON text. Every league and cup gets "unlocked":1 and the
// vehicle count goes to all 15. Times, ranks and settings in the save stay as they are. A copy of the old save is
// kept beside it (save.bin.bak). Returns 1 done, 0 nothing to change, -1 no save yet, -2 could not write.
// The launcher's Graphics mode into the game's save at PLAY (user 2026-12-10: one place for it, the in-game option
// overruled): "renderModeConsole" and "renderModeHandheld" become RenderMode::quality / pure / performance. The game
// reads its save when it starts, so it starts in that mode. No save yet: the game's first one is made Quality (fs.c).
static void fast_write_graphics_mode(void) {
    output_scale_fusion_start(g_settings.fusion_mode);
    char path[700];
    const char *dir = getenv("LARECOMP_SAVE_DIR");
    if (dir) snprintf(path, sizeof path, "%s/save_0/save.bin", dir);
    else snprintf(path, sizeof path, "%s/save/save_0/save.bin", rt_data_root());
    FILE *f = fopen(path, "rb");
    if (!f) {
        // Before the first save the game always boots in Performance.
        if (errno == ENOENT) output_scale_fusion_start(2);
        return;
    }
    std::string s;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) s.append(buf, n);
    fclose(f);
    if (s.compare(0, 9, "sSavedata") != 0) return;
    const char *mode = g_settings.fusion_mode == 1 ? "pure" : g_settings.fusion_mode == 2 ? "performance" : "quality";
    std::string out = s;
    for (const char *key : {"\"renderModeConsole\":\"RenderMode::", "\"renderModeHandheld\":\"RenderMode::"}) {
        size_t at = out.find(key);
        if (at == std::string::npos) continue;
        size_t v = at + strlen(key), e = out.find('"', v);
        if (e != std::string::npos) out.replace(v, e - v, mode);
    }
    if (out == s) return;
    if (!(f = fopen(path, "wb"))) return;
    bool ok = fwrite(out.data(), 1, out.size(), f) == out.size();
    fclose(f);
    fprintf(stderr, "[launcher] graphics mode %s%s\n", mode, ok ? "" : " (write failed)");
}

static int fast_unlock_all(void) {
    char path[700], bak[720];
    const char *dir = getenv("LARECOMP_SAVE_DIR");
    if (dir) snprintf(path, sizeof path, "%s/save_0/save.bin", dir);
    else snprintf(path, sizeof path, "%s/save/save_0/save.bin", rt_data_root());
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    std::string in;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) in.append(buf, n);
    fclose(f);
    if (in.compare(0, 9, "sSavedata") != 0) return -1;
    std::string out = in;
    const std::string lock = "\"unlocked\":0", open = "\"unlocked\":1", veh = "\"unlockedVehicles\":";
    for (size_t at = 0; (at = out.find(lock, at)) != std::string::npos; at += open.size()) out.replace(at, lock.size(), open);
    auto set_number = [&out](const std::string &key, const char *value) {
        size_t v = out.find(key);
        if (v == std::string::npos) return;
        size_t a = v + key.size(), b = a;
        while (b < out.size() && out[b] >= '0' && out[b] <= '9') b++;
        if (out.compare(a, b - a, value) != 0 && std::stol("0" + out.substr(a, b - a)) < std::stol(value)) out.replace(a, b - a, value);
    };
    set_number(veh, "15");
    // FAST Fusion: its 15 ships are each "bought" (vehicleSaveInfo), and coins buy the fused ships and the songs
    const std::string not_bought = "\"bought\":0", bought = "\"bought\":1";
    for (size_t at = 0; (at = out.find(not_bought, at)) != std::string::npos; at += bought.size()) out.replace(at, not_bought.size(), bought);
    set_number("\"coins\":", "1000000");
    {   // FAST Fusion: the jukebox's 39 songs (12 track themes, the ceremony, 24 jukebox pieces, Alpine Trust, Sunahara
        // Valley: mainMenu's song list), each bought as {"index":N,"month","year","day"} in "songsBought". The songs
        // already bought keep their entry; the rest are bought today.
        const int n_songs = 39;
        const std::string key = "\"songsBought\":[";
        size_t s0 = out.find(key);
        size_t s1 = s0 == std::string::npos ? s0 : out.find(']', s0 + key.size());
        if (s1 != std::string::npos) {
            std::string list = out.substr(s0 + key.size(), s1 - s0 - key.size());
            bool have[n_songs] = {};
            for (size_t at = 0; (at = list.find("\"index\":", at)) != std::string::npos; at += 8) {
                int i = atoi(list.c_str() + at + 8);
                if (i >= 0 && i < n_songs) have[i] = true;
            }
            time_t t = time(NULL);
            struct tm *lt = localtime(&t);
            std::string add;
            for (int i = 0; i < n_songs; i++) {
                if (have[i]) continue;
                char e[128];
                snprintf(e, sizeof e, "{\n\"index\":%d,\n\"month\":%d,\n\"year\":%d,\n\"day\":%d\n}\n", i, lt->tm_mon + 1, lt->tm_year + 1900,
                         lt->tm_mday);
                add += (list.empty() && add.empty() ? "" : ",") + std::string(e);
            }
            if (!add.empty()) out.insert(s1, add);
        }
    }
    if (out == in) return 0;
    snprintf(bak, sizeof bak, "%s.bak", path);
    if ((f = fopen(bak, "wb"))) fwrite(in.data(), 1, in.size(), f), fclose(f);
    if (!(f = fopen(path, "wb"))) return -2;
    bool ok = fwrite(out.data(), 1, out.size(), f) == out.size();
    fclose(f);
    fprintf(stderr, "[launcher] unlock all: %s\n", ok ? "saved" : "write failed");
    return ok ? 1 : -2;
}

// FAST Fusion: 1,000,000 more coins in the save (they buy fused ships and songs), up to 2,000,000,000. A copy of the old
// save is kept beside it. Returns 1 done, -1 no save (or no coins in it: FAST RMX), -2 could not write.
static int fast_add_coins(void) {
    char path[700], bak[720];
    const char *dir = getenv("LARECOMP_SAVE_DIR");
    if (dir) snprintf(path, sizeof path, "%s/save_0/save.bin", dir);
    else snprintf(path, sizeof path, "%s/save/save_0/save.bin", rt_data_root());
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    std::string in;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;) in.append(buf, n);
    fclose(f);
    const std::string key = "\"coins\":";
    size_t v = in.find(key);
    if (in.compare(0, 9, "sSavedata") != 0 || v == std::string::npos) return -1;
    size_t a = v + key.size(), b = a;
    while (b < in.size() && in[b] >= '0' && in[b] <= '9') b++;
    long long coins = atoll(in.substr(a, b - a).c_str()) + 1000000;
    if (coins > 2000000000) coins = 2000000000;
    std::string out = in;
    out.replace(a, b - a, std::to_string(coins));
    snprintf(bak, sizeof bak, "%s.bak", path);
    if ((f = fopen(bak, "wb"))) fwrite(in.data(), 1, in.size(), f), fclose(f);
    if (!(f = fopen(path, "wb"))) return -2;
    bool ok = fwrite(out.data(), 1, out.size(), f) == out.size();
    fclose(f);
    fprintf(stderr, "[launcher] coins: %lld (%s)\n", coins, ok ? "saved" : "write failed");
    return ok ? 1 : -2;
}

void reset_page(int page, SDL_Window *win) {
    const Settings *d = settings_defaults();
    switch (page) {
    case P_DISPLAY:
        g_settings.fusion_gpu = d->fusion_gpu;
        g_settings.fusion_aniso = d->fusion_aniso;
        g_settings.fusion_fps_cap = d->fusion_fps_cap, g_settings.frame_interp = d->frame_interp;
#if defined(__linux__) && !defined(__ANDROID__)
        g_settings.fusion_present = d->fusion_present;
#endif
        g_settings.aspect = d->aspect, g_settings.fusion_mode = d->fusion_mode;
        g_settings.fullscreen = d->fullscreen, g_settings.pause_unfocused = d->pause_unfocused, g_settings.remember_window = d->remember_window, g_settings.game_w = g_settings.game_h = 0, display_defaults(win);
        g_settings.window_w = g_settings.game_w, g_settings.window_h = g_settings.game_h;
        // fallthrough (resolution, anti-aliasing and the overlay are on the Display page too)
    case P_PLAY:
        if (page == P_PLAY) g_settings.unlimited_boost = d->unlimited_boost;
        res_set(0), ups_set(0);
        g_settings.colour_profile = d->colour_profile, g_settings.colour_brightness = d->colour_brightness, g_settings.colour_gamma = d->colour_gamma, g_settings.colour_saturation = d->colour_saturation;
        g_settings.antialias = d->antialias, g_settings.motion_blur = d->motion_blur, g_settings.vignette = d->vignette, g_settings.chromatic_aberration = d->chromatic_aberration, g_settings.show_fps = d->show_fps, g_settings.fps_corner = d->fps_corner, g_settings.fps_advanced = d->fps_advanced;
        break;
    case P_GENERAL:
        g_settings.volume = d->volume, g_settings.audio_out = d->audio_out;
        g_settings.menu_sounds = d->menu_sounds, g_settings.movie_audio = d->movie_audio;
        g_settings.shader_prep = d->shader_prep, g_settings.shader_wait = d->shader_wait;
        break;
    case P_CONTROLS:
        g_settings.fusion_deadzone = d->fusion_deadzone;
        g_settings.rumble = d->rumble, g_settings.rumble_strength = d->rumble_strength, g_settings.face_by_label = d->face_by_label, g_settings.face_swap_xy = d->face_swap_xy, g_settings.bg_input = d->bg_input, g_settings.auto_accel = d->auto_accel;
        bind_reset(BIND_DEV_KEY), bind_reset(BIND_DEV_PAD);
        break;
    default: break;
    }
}

bool pink_button(const char *id, const char *label, ImFont *f, ImVec2 at, ImVec2 size);
bool flat_button(const char *label, ImVec2 at, ImVec2 size);
// ---------------------------------------------------------------- pages
#include "fast_game_files.inc"
#include "fast_android.inc"

// the version of this copy: version.txt beside the program (tools/release_fast.sh writes it)
const char *fast_version() {
#ifdef __APPLE__
    return "Mac test";
#else
    static char v[40];
    if (!v[0]) {
        char p[1100];
        FILE *f = rt_resource("version.txt", "build/version.txt", p, sizeof p) ? fopen(p, "rb") : NULL;
        if (f) { if (fgets(v, sizeof v, f)) v[strcspn(v, "\r\n")] = 0; fclose(f); }
        if (!v[0]) snprintf(v, sizeof v, "dev build");
    }
    return v;
#endif
}

#include "fast_update.inc"
#ifdef _WIN32
#include "fast_fsr.inc"
#else
void fsrdl_rows() {}
void fsrdl_popup() {}
#endif

// The GAME page's quick settings: the ones a controller player looks for first (user 2026-12-10: Auto accelerate,
// Unlock everything and Coins were hard to find on the other pages)
static void rows_quick() {
    {
        int a = g_settings.auto_accel;
        if (combo("Auto accelerate", drive_help, &a, k_drive, 3))
            g_settings.auto_accel = a;
    }
    toggle("Unlimited Boost", "Practice only. Refill Boost automatically. Game progress and times are not saved while enabled.", &g_settings.unlimited_boost);
    if (g_settings.unlimited_boost) info_row("Practice mode", "Game progress and records will not be saved.");
    static bool ask_unlock;
    static int unlocked = 2;  // (2: not pressed yet)
    static const char *const said[] = {"Could not write the save file.", "Start the game once first, so it makes a save.", "Everything was already unlocked.", "Done: every league, cup, track and vehicle is unlocked."};
    if (button_row("Unlock everything", unlocked != 2 ? said[unlocked + 2] : "Opens every league, cup and track and all 15 vehicles in your save, with coins to fuse ships and buy songs. Your times and trophies stay. Cannot be undone from here.",
                   ask_unlock ? "Press again to confirm" : "Unlock all")) {
        if (ask_unlock) unlocked = fast_unlock_all();
        ask_unlock = !ask_unlock;
    }
    static int coins_added = 2, coins_presses;  // (2: not pressed yet)
    static char coins_said[96];
    if (coins_added == 1) snprintf(coins_said, sizeof coins_said, "Done: %d million coins added.", coins_presses);
    static const char *const coins_err[] = {"Could not write the save file.", "Start the game once first, so it makes a save."};
    if (button_row("Coins", coins_added == 2 ? "Adds 1,000,000 coins to your save, to fuse ships and buy songs. Press again for more."
                            : coins_added == 1 ? coins_said : coins_err[coins_added + 2], "Add 1 million")) {
        coins_added = fast_add_coins();
        if (coins_added == 1) coins_presses++;
    }
}

void page_play(SDL_Window *win, float x0, float y0, float w, float h) {
    text(F_body, C_DIM, ImVec2(x0, y0), k_subs[P_PLAY]);
    float cy = y0 + 46 * S, cw = (w - 40 * S) * 0.5f, ch = h - 46 * S;
    ImGui::SetCursorScreenPos(ImVec2(x0, cy));
    ImGui::BeginChild("status", ImVec2(cw, ch), 0, ImGuiWindowFlags_NoBackground);
    section("GAME FILES");
    rows_game_files(win, cw);
    rows_android();
    section("QUICK SETTINGS");
    rows_quick();
#ifdef __APPLE__
    section("THIS MAC");
    id<MTLDevice> gpu = (__bridge id<MTLDevice>)ui_metal_device();
    info_row("Metal GPU", gpu.name.UTF8String);
#else
    section("THIS PC");
    info_row("Graphics card", vk_gpu_name());
#endif
    info_row("Display", g_display.c_str());
    if (g_cache_bytes < 0) g_cache_bytes = dir_bytes(cache_dir());
    char buf[96];
    snprintf(buf, sizeof buf, g_cache_bytes ? "%.1f MB saved" : "Empty (first run compiles shaders)", g_cache_bytes / 1048576.0);
    info_row("Shader cache", buf);
    ImGui::EndChild();
    ImGui::SetCursorScreenPos(ImVec2(x0 + cw + 40 * S, cy));
    ImGui::BeginChild("quick", ImVec2(cw, ch), 0, ImGuiWindowFlags_NoBackground);
    section("HOW TO PLAY");
    info_row("Accelerate / Boost", "K  /  E    (A / R)");
    info_row("Steer", "W A S D    (left stick)");
    info_row("Lean left / right", "1  /  3    (ZL / ZR)");
    info_row("Jump / Switch phase", "Q  /  L    (L / X)");
    info_row("In-game menu", "F1 or Esc    (Home, or Back + Start)");
    info_row("Quit from the title", "B    (Return to Launcher / Quit)");
    info_row("Version", fast_version());
    ImGui::EndChild();
}

void page_settings(int page, SDL_Window *win, float x0, float y0, float w, float h) {
    text(F_body, C_DIM, ImVec2(x0, y0), k_subs[page]);
    float cy = y0 + 46 * S, cw = (w - 40 * S) * 0.5f, ch = h - 46 * S;
    ImGui::SetCursorScreenPos(ImVec2(x0, cy));
    ImGui::BeginChild("left", ImVec2(cw, ch), 0, ImGuiWindowFlags_NoBackground);
    int i;
    switch (page) {
    case P_DISPLAY: {
        // The everyday rows; the rest under ADVANCED, folded away until asked for (user 2026-12-10)
        section("SCREEN");
        // the game's window, from PLAY on (this launcher keeps its own size); not past the screen's
        static const char *const sizes[] = {"1280 x 720", "1280 x 800", "1600 x 900", "1920 x 1080", "1920 x 1200", "2560 x 1080", "2560 x 1440", "2560 x 1600", "3200 x 1800", "3440 x 1440", "3840 x 2160 (4K)", "5120 x 1440", "5120 x 2880 (5K)"};
        static_assert(sizeof sizes / sizeof sizes[0] == win_count);
        const int (*dims)[2] = k_win_dims;
        info_row("Your display", g_display.c_str());
        row_fullscreen(win);
        i = 0;
        for (int k = 0; k < win_count; k++) if (dims[k][0] == g_settings.game_w && dims[k][1] == g_settings.game_h) i = k;
        if (combo("Window size", "Applies when Fullscreen is off. Fullscreen uses the display size.", &i, sizes, win_count))
            g_settings.game_w = dims[i][0], g_settings.game_h = dims[i][1], g_settings.window_w = dims[i][0], g_settings.window_h = dims[i][1];
        i = g_settings.aspect == ASPECT_ORIGINAL;
        if (combo("Aspect ratio", "Choose how to use the extra space on a wide display.", &i, k_aspects, 2))
            g_settings.aspect = i ? ASPECT_ORIGINAL : ASPECT_UNLOCKED;
        section("PERFORMANCE");
        i = rate_get();
        if (combo("Frame rate", rate_help, &i, k_rates, rate_count)) rate_set(i);
#if defined(__linux__) && !defined(__ANDROID__)
        combo("Presentation", present_help, &g_settings.fusion_present, k_present, 4);
#endif
        rows_overlay();
        section("WINDOW");
        toggle("Remember window size", "Reuse the last window size on launch.", &g_settings.remember_window);
        toggle("Pause in background", "Pause while using another window.", &g_settings.pause_unfocused);
        break;
    }
    case P_CONTROLS: {
        section("YOUR CONTROLLER");
        fast_pad_diagram(ImGui::GetContentRegionAvail().x);
        section("DRIVING");
        combo("Auto accelerate", drive_help, &g_settings.auto_accel, k_drive, 3);
        combo("Left stick dead zone", deadzone_help, &g_settings.fusion_deadzone, k_deadzone, 7);
        section("CONTROLLER");
        toggle("Vibration", "Controller rumble from the game.", &g_settings.rumble);
        static const char *const str[] = {"25%", "50%", "75%", "100%"};
        i = g_settings.rumble_strength <= 25 ? 0 : g_settings.rumble_strength <= 50 ? 1 : g_settings.rumble_strength <= 75 ? 2 : 3;
        if (combo("Vibration strength", "How strong the rumble is.", &i, str, 4)) g_settings.rumble_strength = (i + 1) * 25;
        toggle("Background input", "The controller keeps working while the window is not in front.", &g_settings.bg_input);
        section("BINDINGS");
        if (button_row("Keyboard", "Put every key back to its default.", "Reset keys")) bind_reset(BIND_DEV_KEY);
        if (button_row("Controller", "Put every controller button back to its default.", "Reset buttons")) {
            const Settings *d = settings_defaults();
            g_settings.face_by_label = d->face_by_label, g_settings.face_swap_xy = d->face_swap_xy;
            bind_reset(BIND_DEV_PAD);
        }
        break;
    }
    case P_GENERAL: {
        section("SOUND");
        int pct = (int)(g_settings.volume * 100 + 0.5f);
        if (slider("Master volume", "Volume of everything the game plays.", &pct, 0, 200)) g_settings.volume = pct / 100.0f;
        static const char *const outs[] = {"Stereo", "5.1 surround"};
        i = g_settings.audio_out == AUDIO_OUT_51;
        if (combo("Output", "Speaker layout of the game's sound.", &i, outs, 2)) g_settings.audio_out = i ? AUDIO_OUT_51 : AUDIO_OUT_STEREO;
        toggle("Movie audio", "Play sound in movies.", &g_settings.movie_audio);
        toggle("Menu sounds", "Play sounds while navigating the menu.", &g_settings.menu_sounds);
        section("FOLDERS");
        if (button_row("Data folder", "Settings, saves and the shader cache live here.", "Open")) open_folder(rt_data_root());
        if (button_row("Game files folder", "The extracted game this build runs from.", "Open")) open_folder(g_root);
        section("DEBUG");
        toggle("Debug mode", "Records every game session as a video (1280x720, 30 fps) with its log and this PC's details, one folder per session. For finding bugs: it costs some CPU and about 50 MB of disk a minute.", &g_settings.debug_mode);
        if (button_row("Debug recordings", "One folder per session: session.mkv, log.txt, info.txt.", "Open")) {
            std::string d = std::string(rt_data_root()) + "/debug";
            std::error_code ec;
            std::filesystem::create_directories(d, ec);
            open_folder(d.c_str());
        }
        section("SHADERS");
        toggle("Preload shaders", "Build the shaders seen in earlier runs before the first frame, so races start without hitches.", &g_settings.shader_prep);
        toggle("Wait for shaders", "Draws wait for a shader that is still compiling. Off: such draws are skipped for a moment (objects pop in).", &g_settings.shader_wait);
        break;
    }
    }
    ImGui::EndChild();
    ImGui::SetCursorScreenPos(ImVec2(x0 + cw + 40 * S, cy));
    ImGui::BeginChild("right", ImVec2(cw, ch), 0, ImGuiWindowFlags_NoBackground);
    switch (page) {
    case P_DISPLAY: {
        section("GRAPHICS");
#ifndef __APPLE__
        combo("GPU preference", gpu_help, &g_settings.fusion_gpu, k_gpu, 3);
#endif
        combo("Graphics mode", mode_help, &g_settings.fusion_mode, k_modes, 3);
        i = res_get();
        if (combo("Internal resolution", "Lower the rendering resolution for a lighter GPU load.", &i, k_res, resolution_count)) res_set(i);
        {
            char adv[160];
            picture_advice(win, adv, sizeof adv);
            info_row("Render target", adv, C_TEXT);
        }
        i = ups_get();
        if (combo("Upscaler", upscale_help, &i, k_ups, 3)) ups_set(i);
#ifndef __APPLE__
        i = aniso_get();
        if (combo("Anisotropic filtering", aniso_help, &i, k_aniso, 5)) aniso_set(i);
        fsrdl_rows();
#endif
        // Anti-aliasing follows the upscaler, shown only: FSR smooths edges itself (SMAA on top only softens), plain
        // Bilinear gets SMAA (user 2026-12-10)
        g_settings.antialias = g_settings.upscaler == UPSCALE_BILINEAR ? AA_SMAA : AA_OFF;
        info_row("Anti-aliasing", g_settings.antialias == AA_SMAA ? "SMAA (with Bilinear)" : "Done by the upscaler", C_TEXT);
        section("EFFECTS");
        toggle("Motion blur", "Blur fast movement.", &g_settings.motion_blur);
        toggle("Vignette", "Darken the edges of the picture.", &g_settings.vignette);
        toggle("Chromatic aberration", "Add colour fringes near the edges.", &g_settings.chromatic_aberration);
        section("COLOUR");
        combo("Colour profile", "Choose a palette for the picture.", &g_settings.colour_profile, k_look, 5);
        if (button_row("Fine tuning", "Adjust brightness, gamma and saturation.", g_disp_adv ? "Hide" : "Show"))
            g_disp_adv = !g_disp_adv;
        if (g_disp_adv) {
            slider("Brightness", "Makes the whole picture lighter or darker, on top of the colour profile.", &g_settings.colour_brightness, 50, 150);
            slider("Gamma", "Lifts or deepens the mid tones and shadows without changing black and white.", &g_settings.colour_gamma, 50, 150);
            slider("Saturation", "How strong the colours are. 0% is black and white.", &g_settings.colour_saturation, 0, 200);
        }
        break;
    }
    case P_CONTROLS: {
        section("BUTTON MAP");
        int cdev, cslot, ms;
        bool cap = bind_capture_active(&cdev, &cslot, &ms);
        int fam = bind_label_family();
        float W = ImGui::GetContentRegionAvail().x, c1 = W * 0.40f, cwid = (W - c1 - 16 * S) * 0.5f;
        ImVec2 p = ImGui::GetCursorScreenPos();
        text(F_small, C_DIM, ImVec2(p.x + 14 * S, p.y), "ACTION");
        text(F_small, C_DIM, ImVec2(p.x + c1, p.y), "KEYBOARD");
        text(F_small, C_DIM, ImVec2(p.x + c1 + cwid + 8 * S, p.y), "CONTROLLER");
        ImGui::Dummy(ImVec2(0, 30 * S));
        control_style(true);
        for (int ai = 0; ai < N_FAST_ACTIONS; ai++) {
            const FastAction &fa = k_fast_actions[ai];
            int slot = fa.slot;
            if (slot == BIND_LS_LEFT) {  // (the keyboard's stick, then the menus' own directions)
                ImVec2 q = ImGui::GetCursorScreenPos();
                text(F_small, C_DIM, ImVec2(q.x + 14 * S, q.y + 8 * S), "KEYBOARD STEERING AND MENUS");
                ImGui::Dummy(ImVec2(0, 36 * S));
            }
            ImVec2 r = ImGui::GetCursorScreenPos();
            float H = 44 * S;
            if (ImGui::IsMouseHoveringRect(r, ImVec2(r.x + W, r.y + H)) && ImGui::IsWindowHovered())
                g_hint = "Click a box, then press the new key or button. Esc cancels.";
            bool foc = nav_item();  // (controller: Left/Right picks the keyboard or the controller box, A changes it)
            if (foc) {
                if (g_nav.dx) g_nav.sub = g_nav.dx > 0;
                ImGui::GetWindowDrawList()->AddRectFilled(r, ImVec2(r.x + W, r.y + H), C_ROW);
                ImGui::GetWindowDrawList()->AddRectFilled(r, ImVec2(r.x + 5 * S, r.y + H), C_ACC);
                g_hint = "Left / Right picks the keyboard or the controller box, A changes it: then press the new key or button. Esc cancels.";
                if (g_nav.moved) ImGui::SetScrollHereY(0.5f);
            }
            int fdev = g_nav.sub && slot < BIND_PAD_COUNT ? BIND_DEV_PAD : BIND_DEV_KEY;
            if (fa.note) {
                text(F_body, C_TEXT, ImVec2(r.x + 14 * S, r.y + 1 * S), fa.name);
                text(F_small, C_DIM, ImVec2(r.x + 14 * S, r.y + F_body->FontSize - 1 * S), fa.note);
            } else text(F_body, C_TEXT, ImVec2(r.x + 14 * S, r.y + (H - F_body->FontSize) * 0.5f), fa.name);
            for (int dev = BIND_DEV_KEY; dev >= BIND_DEV_PAD; dev--) {
                ImGui::SetCursorScreenPos(ImVec2(r.x + c1 + (dev == BIND_DEV_PAD ? cwid + 8 * S : 0), r.y + 3 * S));
                if (dev == BIND_DEV_PAD && slot >= BIND_PAD_COUNT) {  // (a controller steers with its stick)
                    text(F_small, C_DIM, ImVec2(r.x + c1 + cwid + 22 * S, r.y + (H - F_small->FontSize) * 0.5f), "Left stick");
                    continue;
                }
                ImGui::PushID(slot * 2 + dev);
                bool mine = cap && cdev == dev && cslot == slot;
                // (the button that does it now, with Swap A and B / X and Y applied: bind_pad_host)
                const char *lbl = mine ? "Press..." : dev == BIND_DEV_KEY ? bind_key_label(g_bind_key[slot]) : bind_pad_label(bind_pad_host(slot), fam);
                if (mine) ImGui::PushStyleColor(ImGuiCol_Button, C_ACC);
                bool sel = foc && dev == fdev;
                if ((ImGui::Button(lbl && *lbl ? lbl : "-", ImVec2(cwid, 38 * S)) || (sel && g_nav.act)) && !cap) bind_capture_begin(dev, slot);
                if (sel) focus_frame(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
                if (mine) ImGui::PopStyleColor();
                ImGui::PopID();
            }
            ImGui::SetCursorScreenPos(ImVec2(r.x, r.y + H));
            ImGui::Dummy(ImVec2(W, 0));
        }
        {   ImVec2 q = ImGui::GetCursorScreenPos();
            ImGui::PushTextWrapPos(q.x + W);
            ImGui::PushFont(F_small);
            ImGui::Dummy(ImVec2(0, 10 * S));
            ImGui::PushStyleColor(ImGuiCol_Text, C_DIM);
            ImGui::TextWrapped("Leave the game's own Options > Controls on DEFAULT: this map and Auto accelerate expect its layout.");
            ImGui::PopStyleColor();
            ImGui::PopFont();
            ImGui::PopTextWrapPos();
        }
        control_style(false);
        break;
    }
    case P_GENERAL: {
        section("DEFAULTS");
        static bool ask;
        if (button_row("All settings", "Put every setting and binding back to its default.", ask ? "Press again to confirm" : "Reset everything")) {
            if (ask) {
                for (int pg = 0; pg < P_N; pg++) reset_page(pg, win);
            }
            ask = !ask;
        }
        info_row("Version", fast_version());
#ifdef _WIN32
        if (!getenv("RECOMPLAUNCHER")) {
            static int made = -1;
            if (button_row("Desktop shortcut", made == 1 ? "Done: FAST Fusion is on your desktop." : made == 0 ? "The shortcut could not be made." : "Put a FAST Fusion shortcut on your desktop.", "Create"))
                made = make_desktop_shortcut(true);
        }
#endif
        if (getenv("RECOMPLAUNCHER")) info_row("Updates", "RecompLauncher keeps this up to date");
        else if (upd_allowed()) {
            toggle("Check for updates", "Look for a newer release on the project's GitHub page when the title screen opens. Nothing is installed without your click.", &g_settings.update_check);
            int us = g_upd_state;
            std::string ut = "Version " + upd_tag() + " is out";
            if (us == UPD_AVAILABLE) { if (button_row(ut.c_str(), "Download the new release and install it over this copy. Your game files, saves and settings stay.", "Update now")) upd_start_install(); }
            else info_row("Updates", us == UPD_CHECKING ? "Checking..." : us == UPD_NONE ? "Up to date" : "Not checked");
        }
        section("CACHE");
        if (g_cache_bytes < 0) g_cache_bytes = dir_bytes(cache_dir());
        char buf[64];
        snprintf(buf, sizeof buf, "%.1f MB", g_cache_bytes / 1048576.0);
        info_row("Cache size", buf);
        static bool ask_cache;
        if (button_row("Shader cache", "Delete the saved shaders. The next run compiles them again (a slower first race).", ask_cache ? "Press again to confirm" : "Clear cache")) {
            if (ask_cache) dir_clear(cache_dir()), g_cache_bytes = -1;
            ask_cache = !ask_cache;
        }
        if (button_row("Cache folder", "Where compiled shaders are kept.", "Open")) open_folder(cache_dir());
        break;
    }
    }
    ImGui::EndChild();
}

bool pink_button(const char *id, const char *label, ImFont *f, ImVec2 at, ImVec2 size) {
    ImGui::SetCursorScreenPos(at);
    bool foc = nav_item();
    bool c = ImGui::InvisibleButton(id, size) || (foc && g_nav.act);
    bool hov = ImGui::IsItemHovered() || foc;
    if (foc && g_nav.dx) g_nav.focus += g_nav.dx, g_nav.dx = 0;  // (the bottom bar: Left/Right to the next button)
    ImDrawList *dl = ImGui::GetWindowDrawList();
    if (foc) focus_frame(at, ImVec2(at.x + size.x, at.y + size.y));
    float sk = size.y * 0.35f;  // slanted ends
    ImVec2 q[4] = {ImVec2(at.x + sk, at.y), ImVec2(at.x + size.x, at.y), ImVec2(at.x + size.x - sk, at.y + size.y), ImVec2(at.x, at.y + size.y)};
    dl->AddConvexPolyFilled(q, 4, hov ? C_ACC_HI : C_ACC);
    float tw = text_w(f, label);
    text(f, IM_COL32(255, 255, 255, 255), ImVec2(at.x + (size.x - tw) * 0.5f, at.y + (size.y - f->FontSize) * 0.5f), label);
    return c;
}
bool flat_button(const char *label, ImVec2 at, ImVec2 size) {
    ImGui::SetCursorScreenPos(at);
    bool foc = nav_item();
    control_style(true);
    bool c = ImGui::Button(label, size) || (foc && g_nav.act);
    control_style(false);
    if (foc) {
        focus_frame(at, ImVec2(at.x + size.x, at.y + size.y));
        if (g_nav.dx) g_nav.focus += g_nav.dx, g_nav.dx = 0;  // (the bottom bar: Left/Right to the next button)
    }
    return c;
}

}  // namespace

// "FAST Fusion.exe" (--direct): straight into the game with the settings saved here. The game files folder chosen on
// the start screen, if it still verifies; NULL when there is none yet (the start screen comes up instead).
// "--prepare [--game=<an .nsp, or a folder with exefs and romfs>] [--keys=<prod.keys>]": the setup without a window,
// for RecompLauncher and scripts. Unpacks an .nsp, checks the game, builds the game code. Progress as
// "progress <0..1> <text>" lines on stdout. With no --game: the game files chosen before (a new release builds the
// game code again from them). 0 done, 1 the build failed, 2 no usable game files, 3 the builder is missing.
static void prepare_say(double f, const char *text) { printf("progress %.2f %s\n", f < 0 ? 0 : f > 1 ? 1 : f, text); fflush(stdout); }
static void prepare_build_cb(double f, const char *step) {
    std::string s = std::string(step && *step ? step : "Building the game code") + " (" + build_eta(f) + ")";
    prepare_say(0.15 + 0.84 * f, s.c_str());
}
extern "C" int fast_prepare(const char *game, const char *keys) {
    std::string saved;
    game_path_load(&saved, &g_keys);
    if (keys && *keys) g_keys = slashes(keys);
    if (game && *game) {
        std::string g = slashes(game);
        if (is_file(g)) {
            prepare_say(0.02, "Unpacking the game file");
            g_last_file = g;  // (remembered: unpacked again if a later version needs it)
            import_nsp(g);
            if (g_import_state != IMP_DONE) {
                std::string m = import_msg();
                printf("wrong-input %s %s\n", m.find("keys") != std::string::npos ? "prod" : "game", m.c_str());
                fflush(stdout);
                return 2;
            }
            std::string out;
            { std::lock_guard<std::mutex> l(g_import_mu); out = g_import_out; }
            set_game_folder(out);
        } else if (getenv("RECOMPLAUNCHER_DATA")) {
            // RecompLauncher: everything the game needs stays in its data folder, so the player's own folder is
            // neither written to (the game code is built beside exefs) nor needed again
            set_game_folder(g);
            if (g_game_state != G_OK) { printf("wrong-input game %s\n", g_game_msg.c_str()); fflush(stdout); return 2; }
            std::string src = g_root, out = slashes(std::string(rt_data_root())) + "/extracted";
            std::error_code ec;
            if (!fs::equivalent(u8p(src), u8p(out), ec)) {
                prepare_say(0.02, "Copying the game files");
                fs::remove_all(u8p(out + "/exefs"), ec);
                fs::remove_all(u8p(out + "/romfs"), ec);
                fs::create_directories(u8p(out), ec);
                fs::copy(u8p(src + "/exefs"), u8p(out + "/exefs"), fs::copy_options::recursive, ec);
                prepare_say(0.04, "Copying the game files");
                if (!ec) fs::copy(u8p(src + "/romfs"), u8p(out + "/romfs"), fs::copy_options::recursive, ec);
                if (ec) { fprintf(stderr, "[prepare] could not copy the game files: %s\n", ec.message().c_str()); return 2; }
                std::ofstream(u8p(out + UNPACK_MARKER), std::ios::binary) << UNPACK_VERSION << "\n";  // (a copy, not stale)
                set_game_folder(out);
            }
        } else set_game_folder(g);
    } else {
        g_root = saved, check_game();
        // our own unpacked folder, stale or incomplete (check_game): again, from the .nup picked before
        if (g_game_state == G_BAD && our_unpack() && is_file(g_last_file)) {
            prepare_say(0.02, "Unpacking the game file again");
            import_nsp(g_last_file);
            if (g_import_state != IMP_DONE) {
                printf("wrong-input game %s\n", import_msg().c_str());
                fflush(stdout);
                return 2;
            }
            std::string out;
            { std::lock_guard<std::mutex> l(g_import_mu); out = g_import_out; }
            set_game_folder(out);
        }
    }
    if (g_game_state != G_OK) {
        if (game && *game) printf("wrong-input game %s\n", g_game_msg.c_str()), fflush(stdout);
        fprintf(stderr, "[prepare] game files: %s\n", g_game_msg.c_str());
        return 2;
    }
    game_path_save();
    if (g_code_ready) { prepare_say(1, "Already built"); return 0; }
    if (!gamebuild_available()) { fprintf(stderr, "[prepare] the game code builder is missing from this copy\n"); return 3; }
    prepare_say(0.15, "Building the game code");
    GameBuildOpts o = {prepare_build_cb, build_jobs(), NULL};
    g_build_t0 = now_ms();
    char why[256] = "";
    if (!gamebuild_run(g_root.c_str(), &o, why, sizeof why)) { fprintf(stderr, "[prepare] game code: %s\n", why); return 1; }
    build_seconds_save();
    prepare_say(1, "Done");
    return 0;
}

// The window normally reads settings on first initialization. Load them
// before normalizing legacy Fusion settings, including on --direct startup.
static void load_fusion_display() {
    settings_load();
    res_set(res_get());
}

extern "C" const char *fast_direct_root(const char *root) {
    std::string saved;
    game_path_load(&saved, &g_keys);
    g_root = slashes(root ? root : "");
    check_game();
    if (g_game_state != G_OK && !saved.empty()) g_root = saved, check_game();
    if (g_game_state == G_OK && g_code_ready) load_fusion_display();
    return g_game_state == G_OK && g_code_ready ? g_root.c_str() : NULL;  // (no game code yet: the start screen builds it)
}

extern "C" const char *fast_launcher_run(const char *root) {
    load_fusion_display();
    output_scale_fusion_start(-1); // Preview the pending mode when returning from a race.
    gamebuild_tidy();  // (an unpacked builder left over, or an older release's builder folders after an update)
    {   // the folder chosen before, else the one given on the command line
        std::string saved;
        game_path_load(&saved, &g_keys);
        g_root = slashes(root ? root : "");
        check_game();
        if (g_game_state != G_OK && !saved.empty()) g_root = saved, check_game();
    }
    // The start screen is always fullscreen (user 2026-12-10); the Fullscreen setting and the window sizes on the
    // Display page are the game's, applied at PLAY (fullscreen: the game carries on in the same window).
    bool want_fs = !getenv("LARECOMP_HIDDEN") && !getenv("LARECOMP_WINDOW");
    g_window_remember_hold = true;  // (and at its own size from the start: rt_window_size)
    ui_window_init();
    SDL_Window *win = ui_window();
    SDL_SetWindowTitle(win, "FAST Fusion Recomp");
    g_window_remember_hold = true;
    if (!getenv("LARECOMP_WINDOW")) {
        // (the windowed size: SDL keeps it for leaving fullscreen, so an already fullscreen window doesn't flicker)
        if (!want_fs) SDL_RestoreWindow(win);
        SDL_SetWindowSize(win, 1280, 720);
        SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    if (want_fs) SDL_SetWindowFullscreen(win, true);
    else if (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) SDL_SetWindowFullscreen(win, false);
    SDL_SetWindowResizable(win, false);
    SDL_SyncWindow(win);
    display_defaults(win);
    int ngp = 0;  // (controllers: for the bindings page and ImGui's own gamepad navigation)
    if (SDL_JoystickID *ids = SDL_GetGamepads(&ngp)) {
        for (int i = 0; i < ngp; i++) SDL_OpenGamepad(ids[i]);
        SDL_free(ids);
    }
    ImGuiContext *prev_ctx = ImGui::GetCurrentContext();
    ImGuiContext *ctx = ImGui::CreateContext();
    ImGui::SetCurrentContext(ctx);
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.IniFilename = NULL;
    // Draw in SDL points. Rasterize at the screen density for Retina text.
    int pw, ph;
    SDL_GetWindowSize(win, &pw, &ph);
    float font_s = std::max(1, ph) / 1080.0f;
    float density = std::max(1.0f, SDL_GetWindowPixelDensity(win));
    load_fonts(font_s, density);
    ImGuiStyle &st = ImGui::GetStyle();
    st.WindowRounding = st.ChildRounding = st.PopupRounding = 0;
    st.WindowPadding = ImVec2(0, 0);
    st.Colors[ImGuiCol_NavCursor] = ImVec4(1, 0.2f, 0.5f, 1);
    st.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
#ifdef __APPLE__
    FastMetal screen_gpu(win);
    ImGui_ImplSDL3_InitForMetal(win);
    ImGui_ImplMetal_Init(screen_gpu.device);
#else
    ImGui_ImplSDL3_InitForVulkan(win);
    vk_imgui_backend_init();
#endif
    // every controller drives the menus, not only the first one listed (one pad can be listed twice: Steam Input or
    // DS4Windows add a virtual Xbox 360 pad, and the idle copy listed first left the real one dead; user 2026-12-10)
    ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);

    enum { SCR_TITLE, SCR_SETTINGS };
    int screen = SCR_TITLE, page = P_DISPLAY;
    long shot_at = getenv("LARECOMP_LAUNCHER_SHOT") ? atol(getenv("LARECOMP_LAUNCHER_SHOT")) : 0, frame = 0;
    if (shot_at) {
        const char *pg = strchr(getenv("LARECOMP_LAUNCHER_SHOT"), ':');
        if (pg && atoi(pg + 1) >= 0 && atoi(pg + 1) < P_N) page = atoi(pg + 1), screen = SCR_SETTINGS;  // (no page: the title)
    }
    upd_start_check();
    bool play = false;
    while (!play) {
#ifdef __APPLE__
        @autoreleasepool {
#endif
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (screen == SCR_SETTINGS && page == P_CONTROLS && bind_capture_event(&e)) continue;
            ImGui_ImplSDL3_ProcessEvent(&e);
            if (e.type == SDL_EVENT_QUIT) { settings_save(); and_stop(); build_stop(); upd_stop(); fflush(stderr); exit(0); }
        }
        SDL_GetWindowSize(win, &pw, &ph);
        float next_density = std::max(1.0f, SDL_GetWindowPixelDensity(win));
        if (ph > 0 && (fabsf(ph / 1080.0f - font_s) > 0.04f * font_s || density != next_density)) {
            font_s = ph / 1080.0f;
            density = next_density;
            load_fonts(font_s, density);
#ifdef __APPLE__
            ImGui_ImplMetal_DestroyFontsTexture();
            ImGui_ImplMetal_CreateFontsTexture(screen_gpu.device);
#else
            vk_imgui_fonts_rebuild();
#endif
        }
        static const float clear_col[4] = {0.035f, 0.038f, 0.05f, 1};
#ifdef __APPLE__
        if (!screen_gpu.begin(clear_col)) { SDL_Delay(16); continue; }
#else
        if (!vk_frame_begin(clear_col)) { SDL_Delay(16); continue; }
        ImGui_ImplVulkan_NewFrame();
#endif
        ImGui_ImplSDL3_NewFrame();
        {   // LARECOMP_LAUNCHER_KEYS=<frame>:<up|down|left|right|a|b|lb|rb>,... (test): controller presses, one frame each
            static const char *keys = getenv("LARECOMP_LAUNCHER_KEYS");
            static ImGuiKey held = ImGuiKey_None;
            if (held != ImGuiKey_None) io.AddKeyEvent(held, false), held = ImGuiKey_None;
            static int padb_left;
            if (padb_left && !--padb_left) io.AddKeyEvent(ImGuiKey_GamepadFaceRight, false);
            int fc = ImGui::GetFrameCount();
            for (const char *k = keys; k && *k;) {
                long f = strtol(k, (char **)&k, 10);
                char nm[8] = "";
                if (*k == ':') sscanf(k + 1, "%7[a-z]", nm);
                static const struct { const char *n; ImGuiKey k; } map[] = {
                    {"up", ImGuiKey_GamepadDpadUp}, {"down", ImGuiKey_GamepadDpadDown}, {"left", ImGuiKey_GamepadDpadLeft},
                    {"right", ImGuiKey_GamepadDpadRight}, {"a", ImGuiKey_GamepadFaceDown}, {"b", ImGuiKey_GamepadFaceRight},
                    {"lb", ImGuiKey_GamepadL1}, {"rb", ImGuiKey_GamepadR1}};
                if (f == fc) {
                    for (auto &m : map) if (!strcmp(m.n, nm)) io.AddKeyEvent(m.k, true), held = m.k;
                    // "capb": start a controller rebind of B (Brake); "padb": B as a pad gives it - the button event
                    // (taken by the rebind) and the held state the menus read
                    if (!strcmp(nm, "capb")) bind_capture_begin(BIND_DEV_PAD, BIND_B);
                    if (!strcmp(nm, "padb")) {
                        SDL_Event ev = {};
                        ev.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, ev.gbutton.button = SDL_GAMEPAD_BUTTON_EAST, ev.gbutton.down = true;
                        SDL_PushEvent(&ev);
                        io.AddKeyEvent(ImGuiKey_GamepadFaceRight, true), padb_left = 12;  // (held 12 frames)
                    }
                }
                k = strchr(k, ',');
                if (k) k++;
            }
        }
        ImGui::NewFrame();
        ImVec2 ds = io.DisplaySize;
        S = ds.y / 1080.0f;
        if (ds.x / 1920.0f < S) S = ds.x / 1920.0f;  // (a narrow window)
        g_hint.clear();
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ds);
        ImGui::PushFont(F_body);
        ImGui::Begin("fast", NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoSavedSettings);
        ImDrawList *dl = ImGui::GetWindowDrawList();
        // background: a dark gradient with slanted pink stripes at the top right
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ds, IM_COL32(12, 13, 19, 255), IM_COL32(22, 14, 26, 255), IM_COL32(8, 9, 13, 255), IM_COL32(8, 9, 13, 255));
        for (int k = 0; k < 4; k++) {
            float x = ds.x - (120 + k * 70) * S, wd = (34 - k * 7) * S, hh = (300 - k * 50) * S;
            ImVec2 q[4] = {ImVec2(x, 0), ImVec2(x + wd, 0), ImVec2(x + wd - hh * 0.45f, hh), ImVec2(x - hh * 0.45f, hh)};
            dl->AddConvexPolyFilled(q, 4, IM_COL32(255, 42, 122, 50 - k * 10));
        }
        if (screen == SCR_TITLE)  // (the title: wide slanted bands coming in from the right)
            for (int k = 0; k < 5; k++) {
                float x = ds.x - (40 + k * 190) * S, wd = (150 - k * 22) * S, sl = ds.y * 0.45f;
                ImVec2 q[4] = {ImVec2(x, 0), ImVec2(x + wd, 0), ImVec2(x + wd - sl, ds.y), ImVec2(x - sl, ds.y)};
                dl->AddConvexPolyFilled(q, 4, IM_COL32(255, 42, 122, 34 - k * 6));
            }
        {   // LARECOMP_FAST_IMPORT=<nsp> (test): import it now, print the outcome and exit
            static int t;
            const char *e = getenv("LARECOMP_FAST_IMPORT");
            if (e && !t) t = 1, import_start(slashes(e));
            game_files_poll();
            if (t && g_import_state != IMP_RUNNING) {
                fprintf(stderr, "[import] %s | %s | %s\n", g_import_state == IMP_FAILED ? "failed" : "ok", import_msg().c_str(), g_game_msg.c_str());
                build_stop();
                exit(g_game_state == G_OK ? 0 : 1);
            }
        }
        bool ready = g_game_state == G_OK && g_import_state != IMP_RUNNING && g_code_ready;
        bool busy = g_build_state == BLD_RUNNING || g_import_state == IMP_RUNNING;
        bool want = false, quit = false;
        float bar_h = 110 * S;
        if (screen == SCR_TITLE) {
            // One screen: the title, PLAY / SETTINGS / QUIT, and the state of the game files (user 2026-12-08)
            float x = 150 * S;
            text(F_big, C_TEXT, ImVec2(x, 130 * S), "FAST FUSION");
            text(F_title, C_ACC, ImVec2(x + text_w(F_big, "FAST FUSION "), 178 * S), "RECOMP");
            dl->AddRectFilled(ImVec2(x, 276 * S), ImVec2(x + 150 * S, 281 * S), C_ACC);
            text(F_body, C_DIM, ImVec2(x + 2 * S, 300 * S), "Native PC build of the Nintendo Switch 2 game, recompiled from your own copy.");
            bool has_upd = g_upd_state == UPD_AVAILABLE;
            std::string upd_item = "UPDATE TO " + upd_tag();
            const char *items[5] = {ready ? "PLAY" : busy ? "SETTING UP..." : "SET UP GAME", "SETTINGS"};
            int NI = 2;
#if FAST_ANDROID_EXPORT
            const int android_item = ready ? NI : -1;
            if (ready) items[NI++] = "BUILD FOR ANDROID";
#endif
            const int update_item = has_upd ? NI : -1;
            if (has_upd) items[NI++] = upd_item.c_str();
            const int quit_item = NI;
            items[NI++] = "QUIT";
            static int sel;
            if (sel >= NI) sel = NI - 1;
            int act = -1;
            if (ready && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) {  // (not under the setup or update box)
                if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickDown) || ImGui::IsKeyPressed(ImGuiKey_S)) sel = (sel + 1) % NI;
                if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickUp) || ImGui::IsKeyPressed(ImGuiKey_W)) sel = (sel + NI - 1) % NI;
                if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown)) act = sel;
            }
            ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
            for (int i = 0; i < NI; i++) {
                ImVec2 at(0, (560 - (NI - 3) * 82 + i * 82) * S), sz(820 * S, 74 * S);
                ImGui::SetCursorScreenPos(at);
                ImGui::PushID(200 + i);
                if (ImGui::InvisibleButton("m", sz)) act = i;
                if (ImGui::IsItemHovered() && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) sel = i;
                ImGui::PopID();
                if (i == sel) {
                    dl->AddRectFilledMultiColor(at, ImVec2(at.x + sz.x, at.y + sz.y), IM_COL32(255, 42, 122, 80), IM_COL32(255, 42, 122, 0), IM_COL32(255, 42, 122, 0), IM_COL32(255, 42, 122, 80));
                    dl->AddRectFilled(at, ImVec2(at.x + 8 * S, at.y + sz.y), C_ACC);
                }
                text(F_menu, i == sel ? C_ACC_HI : C_TEXT, ImVec2(x, at.y + (sz.y - F_menu->FontSize) * 0.5f), items[i]);
            }
            ImGui::PopItemFlag();
            if (act == 0) want = true;
            else if (act == 1) screen = SCR_SETTINGS, page = P_DISPLAY;
#if FAST_ANDROID_EXPORT
            else if (act >= 0 && act == android_item) ImGui::OpenPopup("Build for Android##export");
            android_pack_popup();
#endif
            if (act >= 0 && act == update_item) upd_start_install();
            else if (act == quit_item) quit = true;
            // the game files, bottom left: ready (a green tick), or what is still to do
            float sy = ds.y - 150 * S;
            const ImU32 good = IM_COL32(110, 230, 150, 255), warn = IM_COL32(255, 200, 90, 255);
            if (ready) {
                ImVec2 t[3] = {ImVec2(x + 2 * S, sy + 14 * S), ImVec2(x + 11 * S, sy + 23 * S), ImVec2(x + 28 * S, sy + 4 * S)};
                dl->AddPolyline(t, 3, good, 0, 4 * S);
            } else dl->AddCircleFilled(ImVec2(x + 14 * S, sy + 14 * S), 7 * S, warn);
            text(F_body, ready ? good : warn, ImVec2(x + 44 * S, sy), ready ? "Game files ready." : busy ? "Setting up your game..." : "Game files needed.");
            text(F_small, C_DIM, ImVec2(x, sy + 44 * S), ready ? g_game_msg.c_str() + (g_game_msg.compare(0, 11, "Verified - ") ? 0 : 11) : "Select your FAST Fusion 1.4 game files");
            text(F_small, C_DIM, ImVec2(x + text_w(F_small, "FAST Fusion 1.4   ") + 40 * S, sy + 44 * S), ready ? "Nintendo Switch 2" : "");
            const char *ver = fast_version();
            text(F_body, C_TEXT, ImVec2(ds.x - 150 * S - text_w(F_body, ver), sy), ver);
            if (has_upd) {  // (the notice: a new release is out)
                std::string nt = "New version " + upd_tag() + " is available";
                float nw = text_w(F_body, nt.c_str()) + 44 * S;
                ImVec2 a(ds.x - 150 * S - nw, sy - 64 * S);
                dl->AddRectFilled(a, ImVec2(a.x + nw, a.y + 46 * S), IM_COL32(255, 42, 122, 60));
                dl->AddRectFilled(a, ImVec2(a.x + 6 * S, a.y + 46 * S), C_ACC);
                text(F_body, C_TEXT, ImVec2(a.x + 24 * S, a.y + (46 * S - F_body->FontSize) * 0.5f), nt.c_str());
            }
            text(F_small, C_DIM, ImVec2(ds.x - 150 * S - text_w(F_small, "Unofficial fan project"), sy + 44 * S), "Unofficial fan project");
        } else {
            // SETTINGS: four tabs across the top, BACK returns to the title
            bool any_popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
            // A rebind takes the button from its event, but the menus read the pad's state each frame (ImGui's SDL
            // backend): the button just bound is still down, and B would go back. After a capture the menus wait
            // until every pad button is up (user 2026-12-08).
            static bool was_cap, hold_off;
            bool cap_now = bind_capture_active(NULL, NULL, NULL);
            if (was_cap && !cap_now) hold_off = true;
            was_cap = cap_now;
            if (getenv("LARECOMP_TEST_NO_HOLDOFF")) hold_off = false;  // (test: the old behaviour)
            if (hold_off) {
                bool any = false;
                for (int k = ImGuiKey_GamepadStart; k <= ImGuiKey_GamepadR3; k++) any |= ImGui::IsKeyDown((ImGuiKey)k);
                hold_off = any;
            }
            nav_begin(!any_popup && !cap_now && !hold_off);
            ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);  // (the focus list above, not ImGui's navigation)
            if (g_nav.tab) page = (page + g_nav.tab + P_N) % P_N;
            if (g_nav.on || ImGui::GetIO().BackendFlags & ImGuiBackendFlags_HasGamepad) {  // (LB / RB beside the tabs)
                text(F_small, C_DIM, ImVec2(30 * S, 34 * S + (66 * S - F_small->FontSize) * 0.5f), "LB");
                text(F_small, C_DIM, ImVec2((80 + P_N * 290) * S, 34 * S + (66 * S - F_small->FontSize) * 0.5f), "RB");
            }
            for (int i = 0; i < P_N; i++) {
                ImVec2 at((80 + i * 290) * S, 34 * S), sz(270 * S, 66 * S);
                ImGui::SetCursorScreenPos(at);
                ImGui::PushID(i);
                if (ImGui::InvisibleButton("tab", sz)) page = i;
                bool hov = ImGui::IsItemHovered();
                ImGui::PopID();
                if (i == page) dl->AddRectFilled(ImVec2(at.x, at.y + sz.y - 5 * S), ImVec2(at.x + sz.x, at.y + sz.y), C_ACC);
                else if (hov) dl->AddRectFilled(at, ImVec2(at.x + sz.x, at.y + sz.y), C_ROW);
                float left = at.x + (sz.x - text_w(F_nav, k_pages[i]) - 38*S) * 0.5f;
                ImU32 tc = i == page || hov ? C_TEXT : IM_COL32(170, 174, 186, 255);
                fusion_icon(k_pages[i], ImVec2(left, at.y+17*S), 27*S, i == page ? C_ACC : tc);
                text(F_nav, tc, ImVec2(left + 38*S, at.y + (sz.y - F_nav->FontSize)*0.5f - 3*S), k_pages[i]);
            }
            dl->AddLine(ImVec2(0, 100 * S), ImVec2(ds.x, 100 * S), C_LINE);
            float x0 = 80 * S, y0 = 124 * S, w = ds.x - 160 * S, h = ds.y - y0 - bar_h - 10 * S;
            if (page == P_PLAY) page_play(win, x0, y0, w, h);
            else page_settings(page, win, x0, y0, w, h);
            float by = ds.y - bar_h, bx = x0;
            dl->AddLine(ImVec2(0, by), ImVec2(ds.x, by), C_LINE);
            if (flat_button("Reset this page", ImVec2(bx, by + 30 * S), ImVec2(230 * S, 50 * S))) reset_page(page, win);
            bx += 246 * S;
            static Uint64 saved_at;
            if (flat_button(saved_at && SDL_GetTicks() - saved_at < 1500 ? "Saved" : "Save settings", ImVec2(bx, by + 30 * S), ImVec2(210 * S, 50 * S)))
                settings_save(), saved_at = SDL_GetTicks();
            bx += 230 * S;
            ImVec2 psz(260 * S, 70 * S), pat(ds.x - 80 * S - psz.x, by + 20 * S);
            if (g_hint.empty() && g_nav.on) g_hint = "Up / Down: move     Left / Right: change     A: select     B: back     LB / RB: tabs";
            if (!g_hint.empty()) {
                ImGui::SetCursorScreenPos(ImVec2(bx, by + 28 * S));
                ImGui::PushFont(F_small);
                ImGui::PushStyleColor(ImGuiCol_Text, C_DIM);
                ImGui::PushTextWrapPos(pat.x - 30 * S);
                ImGui::TextUnformatted(g_hint.c_str());
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
                ImGui::PopFont();
            }
            bool back = pink_button("back", "BACK", F_nav, pat, psz);
            back |= ready && ImGui::IsKeyPressed(ImGuiKey_Escape) && !bind_capture_active(NULL, NULL, NULL) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
            back |= ready && g_nav.back;
            ImGui::PopItemFlag();
            nav_end();
            if (back) bind_capture_cancel(), settings_save(), screen = SCR_TITLE;  // (settings are kept as they are changed)
        }
        if (quit) { settings_save(); and_stop(); build_stop(); upd_stop(); fflush(stderr); exit(0); }
        static bool unlock_test = getenv("LARECOMP_LAUNCHER_UNLOCK") != NULL;  // (test) press "Unlock everything"
        if (unlock_test) unlock_test = false, fast_unlock_all();
        static bool coins_test = getenv("LARECOMP_LAUNCHER_COINS") != NULL;  // (test) press "Add 1 million"
        if (coins_test) coins_test = false, fast_add_coins();
        static const long play_at = getenv("LARECOMP_LAUNCHER_PLAY") ? atol(getenv("LARECOMP_LAUNCHER_PLAY")) : 0;  // (test) PLAY at that frame
        if (play_at && ImGui::GetFrameCount() == play_at) want = true;
        if (want && ready) play = true;
        setup_popup(win, ready);
#ifdef _WIN32
        if (ready && !g_settings.desktop_shortcut) make_desktop_shortcut(false);  // (once, when the game is first ready)
#endif
        static const bool upd_now = getenv("LARECOMP_UPDATE_NOW") != NULL;  // (test) install without a click
        if (upd_now && g_upd_state == UPD_AVAILABLE) upd_start_install();
        if (upd_now && (g_upd_state == UPD_NONE || g_upd_state == UPD_FAILED)) { fprintf(stderr, "[update] test: nothing installed\n"); fflush(stderr); exit(3); }
        fsrdl_popup();
        if (ready && upd_popup()) {  // (installed: the starter program runs the new copy)
            settings_save();
            fflush(stderr);
            // (the process's exit code is always 0 here, so the word to start again is a file in the data folder;
            // test 1: no restart, test 2: start again, as a click would)
            if (!(upd_now && atoi(getenv("LARECOMP_UPDATE_NOW")) == 1))
                if (FILE *m = fopen("update_restart", "wb")) fclose(m);
            exit(0);
        }
        ImGui::End();
        ImGui::PopFont();
        ImGui::Render();
        bool shot = shot_at && !upd_now && ++frame == shot_at;
#ifdef __APPLE__
        screen_gpu.end(shot);
#else
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), (VkCommandBuffer)vk_frame_cmd());
        vk_frame_end(shot ? "build/launcher.png" : NULL);
#endif
        if (shot) { and_stop(); build_stop(); exit(0); }
#ifdef __APPLE__
        } // autoreleasepool
#endif
    }
    bind_capture_cancel();
    settings_save();
    fast_write_graphics_mode();
    // PLAY: the window becomes the game's - its chosen size (the remembered one with Remember window size), fitted to
    // the screen; fullscreen is set by the game on its first frame
    SDL_SetWindowResizable(win, true);
    g_window_remember_hold = false;
    if (!getenv("LARECOMP_WINDOW")) {
        int gw, gh;
        play_window_size(win, gw, gh);
        fprintf(stderr, "[launcher] game window %dx%d\n", gw, gh);
        // a dark LOADING picture before and after the window changes, so the start screen is never seen stretched to
        // the game's size or to the whole screen (user 2026-12-08)
        auto loading = [&](int frames) {
            for (int k = 0; k < frames; k++) {
                SDL_Event e;
                while (SDL_PollEvent(&e)) ImGui_ImplSDL3_ProcessEvent(&e);
                static const float dark[4] = {0.02f, 0.022f, 0.03f, 1};
#ifdef __APPLE__
                if (!screen_gpu.begin(dark)) { SDL_Delay(16); continue; }
#else
                if (!vk_frame_begin(dark)) { SDL_Delay(16); continue; }
                ImGui_ImplVulkan_NewFrame();
#endif
                ImGui_ImplSDL3_NewFrame();
                ImGui::NewFrame();
                ImVec2 ds = ImGui::GetIO().DisplaySize;
                float fs = F_title->FontSize * 0.6f;
                ImVec2 ts = F_title->CalcTextSizeA(fs, FLT_MAX, 0, "LOADING");
                ImGui::GetForegroundDrawList()->AddText(F_title, fs, ImVec2((ds.x - ts.x) * 0.5f, (ds.y - ts.y) * 0.5f), C_ACC, "LOADING");
                ImGui::Render();
#ifdef __APPLE__
                screen_gpu.end(false);
#else
                ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), (VkCommandBuffer)vk_frame_cmd());
                vk_frame_end(NULL);
#endif
            }
        };
        loading(2);
        if (g_settings.fullscreen && !getenv("LARECOMP_HIDDEN")) SDL_SetWindowFullscreen(win, true);
        else {
            if (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) SDL_SetWindowFullscreen(win, false), SDL_SyncWindow(win);
            SDL_SetWindowSize(win, gw, gh);
            SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
        SDL_SyncWindow(win);
        loading(4);
    }
#ifdef __APPLE__
    ImGui_ImplMetal_Shutdown();
#else
    vk_imgui_backend_shutdown();
#endif
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext(ctx);
    ImGui::SetCurrentContext(prev_ctx);
    and_stop();
    if (g_import_thread.joinable()) g_import_thread.join();
    return g_root.c_str();
}
