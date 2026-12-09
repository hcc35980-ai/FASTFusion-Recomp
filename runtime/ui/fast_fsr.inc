// fast_launcher.mm (inside its namespace, after fast_update.inc): AMD FSR 4 in one click (user 2026-12-09: "the user
// just agrees to the agreement, we do the rest"). Settings > Display > GRAPHICS has an "AMD FSR 4" row; its button
// fetches AMD's licence for the FidelityFX SDK and shows it, and only after "I accept" fetches the SDK's two signed
// Vulkan libraries - the files the game's DLSS calls are handed to (runtime/nvn/vulkan/fsr.c) - into <data>/fsr, with
// the licence beside them (its MIT part asks that the notice go with copies). Then FSR is used from the next frame
// that asks for it, no restart (vk_fsr_installed).
//
// Neither file is in this repository or a release: AMD's own repository at a fixed release (TAG) is the source, read
// from raw.githubusercontent.com (a public download, no login), and every file - the licence too - is checked against
// the SHA-256 and size here before it is used; a new SDK release means new hashes here and a new acceptance. A file
// that fails its check is deleted. The same pins as dkb-pc-recomp's installer/fsr4.py. FSR 4 runs on Radeon RX 9000
// cards; the same library gives every other GPU FSR 3.1 (fsr.c picks the newest it offers).
//   LARECOMP_FSR_GET=1 (test): accept and install without clicks, then exit (0: installed, 3: failed); 2: show the licence
extern "C" void vk_fsr_installed(void);  // runtime/nvn/vulkan/fsr.c
namespace fsrdl {
struct File { const wchar_t *src; const char *name; long long size; const char *sha; };
const wchar_t *const BASE = L"https://raw.githubusercontent.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/v2.4.0/";
const char *const PAGE = "https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/v2.4.0/docs/license.md";
const File LICENSE = {L"docs/license.md", "AMD-FidelityFX-SDK-license.md", 65681,
                      "410f9c138e766e846acf2dc93db768198def0293a017d7e3296815b451688dbe"};
const File DLLS[2] = {
    {L"Kits/FidelityFX/signedbin/amd_fidelityfx_loader_vk.dll", "amd_fidelityfx_loader_vk.dll", 39184,
     "38a56a01fb3565c0757d9f5c1e4e69de4b65e5f2e5769b323b200dc1f142bab9"},
    {L"Kits/FidelityFX/signedbin/amd_fidelityfx_upscaler_vk.dll", "amd_fidelityfx_upscaler_vk.dll", 36135696,
     "4a7e895af6e0b615d40a84d59eb8c2b1054ad91cdd0c739567940270d51bdab7"},
};
}  // namespace fsrdl

enum { FSRDL_NONE, FSRDL_LICENSE_LOADING, FSRDL_LICENSE, FSRDL_DOWNLOADING, FSRDL_DONE, FSRDL_FAILED };
std::atomic<int> g_fsrdl_state{FSRDL_NONE}, g_fsrdl_pct{0};
std::mutex g_fsrdl_mu;
std::string g_fsrdl_license, g_fsrdl_shown, g_fsrdl_msg;  // (under g_fsrdl_mu; shown: as drawn)

std::string fsrdl_dir() { return slashes(std::string(rt_data_root())) + "/fsr"; }
// installed: both libraries there at their sizes (their hashes were checked when they were fetched)
bool fsrdl_installed() {
    std::error_code ec;
    for (const auto &f : fsrdl::DLLS)
        if ((long long)fs::file_size(u8p(fsrdl_dir() + "/" + f.name), ec) != f.size || ec) return false;
    return true;
}
void fsrdl_fail(const std::string &m) {
    { std::lock_guard<std::mutex> l(g_fsrdl_mu); g_fsrdl_msg = m; }
    fprintf(stderr, "[fsr] get: %s\n", m.c_str());
    g_fsrdl_state = FSRDL_FAILED;
}
std::string fsrdl_sha(const std::string &data) {
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE h = NULL;
    unsigned char d[32];
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0 && BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0) == 0 &&
              BCryptHashData(h, (PUCHAR)data.data(), (ULONG)data.size(), 0) == 0 && BCryptFinishHash(h, d, 32, 0) == 0;
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    char s[65] = "";
    for (int i = 0; ok && i < 32; i++) snprintf(s + i * 2, 3, "%02x", d[i]);
    return s;
}

// The licence as the launcher's font can draw it: typographic quotes, dashes and odd spaces as plain ASCII (the
// file saved beside the libraries keeps AMD's exact text)
std::string fsrdl_ascii(const std::string &in) {
    struct Map { const char *from, *to; };
    static const Map m[] = {{"\xE2\x80\x98", "'"}, {"\xE2\x80\x99", "'"}, {"\xE2\x80\x9C", "\""}, {"\xE2\x80\x9D", "\""},
                            {"\xE2\x80\x93", "-"}, {"\xE2\x80\x94", "-"}, {"\xE2\x80\xA6", "..."}, {"\xC2\xA0", " "},
                            {"\xE2\x80\x82", " "}, {"\xE2\x80\x83", " "}, {"\xE2\x80\x89", " "}, {"\xC2\xA9", "(c)"},
                            {"\xC2\xAE", "(R)"}, {"\xE2\x84\xA2", "(TM)"}, {"\r", ""}};
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size();) {
        bool hit = false;
        for (const Map &e : m) {
            size_t n = strlen(e.from);
            if (!in.compare(i, n, e.from)) { out += e.to, i += n, hit = true; break; }
        }
        if (hit) continue;
        unsigned char c = (unsigned char)in[i];
        if (c < 0x80) { out += in[i++]; continue; }
        int n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;  // (anything else: one space)
        out += ' ', i += n;
    }
    return out;
}

// 1: AMD's licence, checked, to be shown
void fsrdl_fetch_license() {
    std::string body;
    if (!upd_http_get(std::wstring(fsrdl::BASE) + fsrdl::LICENSE.src, &body, NULL, 0))
        return fsrdl_fail("Could not reach AMD's download page. Check your internet connection and try again.");
    if ((long long)body.size() != fsrdl::LICENSE.size || fsrdl_sha(body) != fsrdl::LICENSE.sha)
        return fsrdl_fail("AMD's licence text was not the expected one, so nothing was downloaded.");
    { std::lock_guard<std::mutex> l(g_fsrdl_mu); g_fsrdl_license = body, g_fsrdl_shown = fsrdl_ascii(body); }
    g_fsrdl_state = FSRDL_LICENSE;
}
// 2: accepted - the libraries, each checked, then the licence beside them
void fsrdl_fetch_files() {
    std::string dir = fsrdl_dir();
    std::error_code ec;
    fs::create_directories(u8p(dir), ec);
    for (int i = 0; i < 2; i++) {
        const auto &f = fsrdl::DLLS[i];
        std::string part = dir + "/" + f.name + ".part", dst = dir + "/" + f.name;
        g_fsrdl_pct = 0;
        FILE *o = fopen_u8(part, L"wb");
        if (!o) return fsrdl_fail("Could not write to " + dir);
        bool ok = upd_http_get(std::wstring(fsrdl::BASE) + f.src, NULL, o, f.size, &g_fsrdl_pct);
        ok = fclose(o) == 0 && ok;
        std::string have;
        if (!ok || !upd_sha256(widen(part).c_str(), &have) || have != f.sha) {
            fs::remove(u8p(part), ec);
            return fsrdl_fail(ok ? "A downloaded file was damaged (its checksum is wrong), so it was deleted. Try again."
                                 : "The download stopped. Check your internet connection and try again.");
        }
        fs::remove(u8p(dst), ec);
        fs::rename(u8p(part), u8p(dst), ec);
        if (ec) { fs::remove(u8p(part), ec); return fsrdl_fail("Could not save " + std::string(f.name)); }
    }
    std::string lic;
    { std::lock_guard<std::mutex> l(g_fsrdl_mu); lic = g_fsrdl_license; }
    if (FILE *o = fopen_u8(dir + "/" + fsrdl::LICENSE.name, L"wb")) fwrite(lic.data(), 1, lic.size(), o), fclose(o);
    vk_fsr_installed();
    fprintf(stderr, "[fsr] get: installed in %s\n", dir.c_str());
    g_fsrdl_state = FSRDL_DONE;
}
void fsrdl_start(void (*fn)(), int state) {
    int s = g_fsrdl_state;
    if (s == FSRDL_LICENSE_LOADING || s == FSRDL_DOWNLOADING) return;
    g_fsrdl_state = state;
    std::thread(fn).detach();  // (nothing to finish at exit: a .part left behind is fetched again)
}

// The row in Settings > Display > GRAPHICS
void fsrdl_rows() {
    if (fsrdl_installed() && g_fsrdl_state != FSRDL_DOWNLOADING)
        info_row("AMD FSR 4", "Installed - used in every race", C_TEXT);
    else if (button_row("AMD FSR 4", "AMD's upscaler: a much steadier, sharper picture in races (FSR 4 on Radeon RX 9000 cards, FSR 3.1 on "
                        "other GPUs). Downloaded from AMD once you accept AMD's licence.", "Get FSR 4"))
        fsrdl_start(fsrdl_fetch_license, FSRDL_LICENSE_LOADING);
}

// The box over the settings while the licence is shown or the files download
void fsrdl_popup() {
    static const int test = getenv("LARECOMP_FSR_GET") ? atoi(getenv("LARECOMP_FSR_GET")) : 0;  // (2: stop at the licence)
    if (test) {
        static bool started;
        if (!started) started = true, fsrdl_start(fsrdl_fetch_license, FSRDL_LICENSE_LOADING);
        if (test == 1 && g_fsrdl_state == FSRDL_LICENSE) fsrdl_start(fsrdl_fetch_files, FSRDL_DOWNLOADING);
        if (g_fsrdl_state == FSRDL_DONE || g_fsrdl_state == FSRDL_FAILED) { fflush(stderr); exit(g_fsrdl_state == FSRDL_DONE ? 0 : 3); }
    }
    int st = g_fsrdl_state;
    if (st == FSRDL_NONE) return;
    const char *id = "##fsrget";
    if (!ImGui::IsPopupOpen(id)) ImGui::OpenPopup(id);
    ImVec2 ds = ImGui::GetIO().DisplaySize, sz(fminf(1300 * S, ds.x - 80 * S), fminf(st == FSRDL_LICENSE ? 900 * S : 380 * S, ds.y - 80 * S));
    ImGui::SetNextWindowPos(ImVec2((ds.x - sz.x) * 0.5f, (ds.y - sz.y) * 0.5f));
    ImGui::SetNextWindowSize(sz);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(16, 17, 24, 255));
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 190));
    ImGui::PushStyleColor(ImGuiCol_Border, C_ACC);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 2.0f);
    bool open = ImGui::BeginPopupModal(id, NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    if (!open) return;
    popup_nav_begin(st == FSRDL_LICENSE ? "fsr-licence" : st == FSRDL_FAILED ? "fsr-failed" : st == FSRDL_DONE ? "fsr-done" : "fsr-busy",
                    st == FSRDL_LICENSE ? 1 : 0);  // (each view its own: the licence starts on Cancel)
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetWindowPos();
    float x = p.x + 50 * S, W = sz.x - 100 * S, y = p.y + 34 * S, by = p.y + sz.y - 84 * S;
    text(F_nav, C_TEXT, ImVec2(x, y), st == FSRDL_LICENSE ? "AMD FSR 4 - AMD'S LICENCE" : "AMD FSR 4");
    y += 70 * S;
    auto close = [&]() { g_fsrdl_state = FSRDL_NONE; ImGui::CloseCurrentPopup(); };
    if (g_nav.back && (st == FSRDL_LICENSE || st == FSRDL_FAILED || st == FSRDL_DONE)) close();  // (B: Cancel / Close)
    if (st == FSRDL_LICENSE) {
        text(F_small, C_DIM, ImVec2(x, y), "FSR is AMD's software. To download it, please read and accept AMD's licence:");
        static const char *hint = "Scroll: stick or D-pad, LB / RB a page";
        text(F_small, C_DIM, ImVec2(x + W - text_w(F_small, hint), y), hint);
        y += 40 * S;
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(255, 255, 255, 12));
        ImGui::BeginChild("##lic", ImVec2(W, by - y - 24 * S), 0, ImGuiWindowFlags_NoNav);
        ImGui::PushFont(F_small);
        popup_nav_scroll();  // (Up / Down: reads the licence)
        ImGui::PushTextWrapPos(0);
        { std::lock_guard<std::mutex> l(g_fsrdl_mu); ImGui::TextUnformatted(g_fsrdl_shown.c_str(), g_fsrdl_shown.c_str() + g_fsrdl_shown.size()); }
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        ImGui::EndChild();
        ImGui::PopStyleColor();
        if (pink_button("##fsr_accept", "I ACCEPT", F_body, ImVec2(x, by), ImVec2(260 * S, 54 * S))) fsrdl_start(fsrdl_fetch_files, FSRDL_DOWNLOADING);
        if (flat_button("Cancel", ImVec2(x + 280 * S, by), ImVec2(200 * S, 54 * S))) close();
        text(F_small, C_DIM, ImVec2(x + 510 * S, by + 4 * S), "Also online: AMD FidelityFX SDK v2.4.0,");
        text(F_small, C_DIM, ImVec2(x + 510 * S, by + 28 * S), "docs/license.md on AMD's GitHub");
    } else if (st == FSRDL_FAILED) {
        std::string m;
        { std::lock_guard<std::mutex> l(g_fsrdl_mu); m = g_fsrdl_msg; }
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::PushFont(F_body);
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + W);
        ImGui::TextUnformatted(m.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::PopFont();
        text(F_small, C_DIM, ImVec2(x, y + 100 * S), "The game works as before without it.");
        if (flat_button("Try again", ImVec2(x, by), ImVec2(220 * S, 50 * S))) fsrdl_start(fsrdl_fetch_license, FSRDL_LICENSE_LOADING);
        if (flat_button("Close", ImVec2(x + 236 * S, by), ImVec2(180 * S, 50 * S))) close();
    } else if (st == FSRDL_DONE) {
        text(F_body, C_TEXT, ImVec2(x, y), "FSR is installed. It is used from your next race.");
        if (pink_button("##fsr_ok", "OK", F_body, ImVec2(x, by), ImVec2(200 * S, 54 * S))) close();
    } else {
        int pct = st == FSRDL_DOWNLOADING ? g_fsrdl_pct.load() : 0;
        char line[96];
        snprintf(line, sizeof line, st == FSRDL_LICENSE_LOADING ? "Getting AMD's licence..." : "Downloading FSR from AMD...  %d%%", pct);
        text(F_body, C_TEXT, ImVec2(x, y), line);
        y += 50 * S;
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + W, y + 16 * S), IM_COL32(255, 255, 255, 30));
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + W * pct / 100.0f, y + 16 * S), C_ACC);
        text(F_small, C_DIM, ImVec2(x, y + 44 * S), "About 36 MB. Please keep this window open.");
    }
    popup_nav_end();
    ImGui::EndPopup();
}
