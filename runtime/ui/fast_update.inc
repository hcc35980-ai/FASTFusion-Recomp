// fast_launcher.mm (inside its namespace): updates from the title screen. A new release on the project's GitHub page
// is noticed when the title screen opens (one small request, nothing about the player in it), shown as a notice and
// an UPDATE entry, and installed on the player's click: the release zip is downloaded into the data folder, checked
// against the SHA-256 GitHub keeps for it, and unpacked over the program's files. Files in use (this program, its
// DLLs) are renamed to *.old first and removed at the next start. The player's own files (the unpacked game, saves,
// settings, the shader cache) are not in a release zip and are never touched. Then the program starts again
// (a file "update_restart" in the data folder: tools/fast_launcher_stub/stub.c starts the new "FAST Fusion.exe").
// Off under RecompLauncher (RECOMPLAUNCHER=1: it installs the releases itself), in a dev build (no version.txt), and
// with "Check for updates" off.
//   LARECOMP_UPDATE_VERSION=<vX.Y.Z> (test): this copy's version, as far as the check goes
//   LARECOMP_UPDATE_NOW=1 (test): install an available update without a click, and do not start again (2: start again)
enum { UPD_IDLE, UPD_CHECKING, UPD_NONE, UPD_AVAILABLE, UPD_DOWNLOADING, UPD_INSTALLING, UPD_DONE, UPD_FAILED };
std::atomic<int> g_upd_state{UPD_IDLE};
std::atomic<int> g_upd_pct{0};
std::mutex g_upd_mu;
std::string g_upd_tag, g_upd_url, g_upd_sha, g_upd_msg;  // (g_upd_mu)

const char *upd_own_version() {
    const char *e = getenv("LARECOMP_UPDATE_VERSION");
    return e && *e ? e : fast_version();
}
bool upd_allowed() {
#ifdef _WIN32
    const char *v = upd_own_version();
    return !getenv("RECOMPLAUNCHER") && v[0] == 'v' && v[1] >= '0' && v[1] <= '9';
#else
    return false;
#endif
}
std::string upd_tag() { std::lock_guard<std::mutex> l(g_upd_mu); return g_upd_tag; }
std::string upd_msg() { std::lock_guard<std::mutex> l(g_upd_mu); return g_upd_msg; }
void upd_fail(const std::string &m) {
    { std::lock_guard<std::mutex> l(g_upd_mu); g_upd_msg = m; }
    fprintf(stderr, "[update] failed: %s\n", m.c_str());
    g_upd_state = UPD_FAILED;
}

#ifdef _WIN32
}  // namespace (the Windows headers below are not ours to nest)
#include <winhttp.h>
#include <bcrypt.h>
#include <shlobj.h>
#include <shobjidl.h>
#include "../zipfile.h"
namespace {

// "FAST Fusion.lnk" on the desktop -> <the unpacked release>\FAST Fusion.exe (user 2026-12-08: easy to start). Made once,
// when the game is first ready, and again from the General tab. Not under RecompLauncher (it has its own) and not in
// test runs, unless LARECOMP_SHORTCUT_DIR names the folder to put it in. True when the shortcut is there.
std::wstring upd_install_dir();
bool make_desktop_shortcut(bool by_hand) {
    const char *test = getenv("LARECOMP_SHORTCUT_DIR");
    if (getenv("RECOMPLAUNCHER") || (getenv("LARECOMP_HIDDEN") && !test)) return false;
    if (!by_hand && g_settings.desktop_shortcut) return false;
    std::wstring inst = upd_install_dir();
    if (inst.empty()) return false;
    std::wstring exe = inst + L"\\FAST Fusion.exe", dir;
    if (test) dir = widen(test);
    else {
        PWSTR desk = NULL;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, NULL, &desk))) return false;
        dir = desk;
        CoTaskMemFree(desk);
    }
    std::wstring lnk = dir + L"\\FAST Fusion.lnk";
    g_settings.desktop_shortcut = true;
    settings_save();
    if (!by_hand && GetFileAttributesW(lnk.c_str()) != INVALID_FILE_ATTRIBUTES) return true;
    HRESULT ci = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    bool ok = false;
    IShellLinkW *sl = NULL;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void **)&sl))) {
        sl->SetPath(exe.c_str());
        sl->SetWorkingDirectory(inst.c_str());
        sl->SetIconLocation(exe.c_str(), 0);
        sl->SetDescription(L"FAST Fusion Recomp");
        IPersistFile *pf = NULL;
        if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, (void **)&pf))) {
            ok = SUCCEEDED(pf->Save(lnk.c_str(), TRUE));
            pf->Release();
        }
        sl->Release();
    }
    if (SUCCEEDED(ci)) CoUninitialize();
    fprintf(stderr, "[launcher] desktop shortcut %s\n", ok ? "made" : "could not be made");
    return ok;
}

// GET an https URL (redirects followed). The body into *body, or into out (then *pct, else g_upd_pct, follows total).
bool upd_http_get(const std::wstring &url, std::string *body, FILE *out, long long total, std::atomic<int> *pct = nullptr) {
    URL_COMPONENTS uc = {};
    wchar_t host[256], path[2048];
    uc.dwStructSize = sizeof uc;
    uc.lpszHostName = host, uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path, uc.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) return false;
    bool ok = false;
    HINTERNET s = WinHttpOpen(L"FASTFusion-Recomp", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET c = s ? WinHttpConnect(s, host, uc.nPort, 0) : NULL;
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
    // The release asset redirects to a different host. Allow the connection and
    // first byte more time than the small background version check.
    if (r) {
        if (out && !pct) WinHttpSetTimeouts(r, 30000, 60000, 30000, 60000);
        else WinHttpSetTimeouts(r, 10000, 10000, 20000, 30000);
    }
    if (r && WinHttpSendRequest(r, L"Accept: application/vnd.github+json, application/octet-stream\r\n", (DWORD)-1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(r, NULL)) {
        DWORD code = 0, sz = sizeof code;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
        if (code == 200) {
            std::vector<char> buf(1 << 16);
            long long got = 0;
            ok = true;
            for (;;) {
                DWORD n = 0;
                if (!WinHttpReadData(r, buf.data(), (DWORD)buf.size(), &n)) {
                    fprintf(stderr, "[download] read failed after %lld bytes (WinHTTP %lu)\n", got, GetLastError());
                    ok = false;
                    break;
                }
                if (!n) break;
                if (body) { if (body->size() + n > (8u << 20)) { ok = false; break; } body->append(buf.data(), n); }
                if (out && fwrite(buf.data(), 1, n, out) != n) { ok = false; break; }
                got += n;
                if (out && total > 0) (pct ? *pct : g_upd_pct) = (int)(got * 100 / total);
            }
            if (ok && out && total > 0 && got != total) {
                fprintf(stderr, "[download] expected %lld bytes, received %lld\n", total, got);
                ok = false;
            }
        } else fprintf(stderr, "[download] HTTP status %lu\n", code);
    } else fprintf(stderr, "[download] request failed (WinHTTP %lu)\n", GetLastError());
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return ok;
}

// "key" : value in a JSON text, from position from: the text of a string value, or the digits of a number
std::string upd_json(const std::string &j, const char *key, size_t from) {
    std::string k = std::string("\"") + key + "\"";
    size_t a = j.find(k, from);
    if (a == std::string::npos) return "";
    a += k.size();
    while (a < j.size() && (j[a] == ' ' || j[a] == ':')) a++;
    if (a >= j.size()) return "";
    if (j[a] == '"') {
        size_t b = j.find('"', a + 1);
        return b == std::string::npos ? "" : j.substr(a + 1, b - a - 1);
    }
    size_t b = a;
    while (b < j.size() && j[b] >= '0' && j[b] <= '9') b++;
    return j.substr(a, b - a);
}
bool upd_newer(const std::string &tag, const char *own) {
    int a[3] = {0, 0, 0}, b[3] = {0, 0, 0};
    if (sscanf(tag.c_str(), "v%d.%d.%d", &a[0], &a[1], &a[2]) < 2 || sscanf(own, "v%d.%d.%d", &b[0], &b[1], &b[2]) < 2) return false;
    for (int i = 0; i < 3; i++) if (a[i] != b[i]) return a[i] > b[i];
    return false;
}

long long g_upd_size;
void upd_check_run() {
    std::string j;
    if (!upd_http_get(L"https://api.github.com/repos/hcc35980-ai/FASTFusion-Recomp/releases/latest", &j, NULL, 0)) {
        fprintf(stderr, "[update] the check did not get an answer\n");
        g_upd_state = UPD_NONE;
        return;
    }
    std::string tag = upd_json(j, "tag_name", 0);
    size_t asset = j.find("Windows-x64.zip\"");  // (the asset's "name": its size, digest and link follow it)
    std::string url = asset == std::string::npos ? "" : upd_json(j, "browser_download_url", asset);
    std::string sha = asset == std::string::npos ? "" : upd_json(j, "digest", asset);
    std::string size = asset == std::string::npos ? "" : upd_json(j, "size", asset);
    fprintf(stderr, "[update] this copy %s, latest release %s\n", upd_own_version(), tag.c_str());
    if (!upd_newer(tag, upd_own_version()) || url.compare(0, 19, "https://github.com/") != 0) { g_upd_state = UPD_NONE; return; }
    {
        std::lock_guard<std::mutex> l(g_upd_mu);
        g_upd_tag = tag, g_upd_url = url, g_upd_sha = sha.compare(0, 7, "sha256:") ? "" : sha.substr(7);
        g_upd_size = atoll(size.c_str());
    }
    g_upd_state = UPD_AVAILABLE;
}

bool upd_sha256(const wchar_t *path, std::string *hex) {
    FILE *f = _wfopen(path, L"rb");
    if (!f) return false;
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE h = NULL;
    unsigned char d[32];
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0 && BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0) == 0;
    std::vector<unsigned char> buf(1 << 20);
    for (size_t n; ok && (n = fread(buf.data(), 1, buf.size(), f)) > 0;) ok = BCryptHashData(h, buf.data(), (ULONG)n, 0) == 0;
    ok = ok && BCryptFinishHash(h, d, 32, 0) == 0;
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    fclose(f);
    char s[65];
    for (int i = 0; ok && i < 32; i++) snprintf(s + i * 2, 3, "%02x", d[i]);
    if (ok) *hex = s;
    return ok;
}

// the folder the release was unpacked to: the parent of this program's folder, with "FAST Fusion.exe" in it
std::wstring upd_install_dir() {
    wchar_t p[2048];
    DWORD n = GetModuleFileNameW(NULL, p, 2048);
    if (!n || n >= 2048) return L"";
    std::wstring d = p;
    for (int up = 0; up < 2; up++) {
        size_t s = d.find_last_of(L"\\/");
        if (s == std::wstring::npos) return L"";
        d.resize(s);
    }
    return GetFileAttributesW((d + L"\\FAST Fusion.exe").c_str()) == INVALID_FILE_ATTRIBUTES ? L"" : d;
}
void upd_make_dirs(const std::wstring &file) {
    for (size_t i = 3; i < file.size(); i++)
        if (file[i] == L'\\') CreateDirectoryW(file.substr(0, i).c_str(), NULL);
}
// *.old files left by an update (a program can't delete its own running files, only rename them)
void upd_clean(const std::wstring &dir, int depth) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = fd.cFileName, p = dir + L"\\" + n;
        if (n == L"." || n == L"..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth < 8 && n != L"extracted" && n != L"save" && n != L"cache") upd_clean(p, depth + 1);
        } else if (n.size() > 4 && n.compare(n.size() - 4, 4, L".old") == 0) DeleteFileW(p.c_str());
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

void upd_install_run() {
    std::string tag, url, sha;
    long long size;
    { std::lock_guard<std::mutex> l(g_upd_mu); tag = g_upd_tag, url = g_upd_url, sha = g_upd_sha, size = g_upd_size; }
    std::wstring inst = upd_install_dir();
    if (inst.empty()) return upd_fail("This copy was not unpacked from a release zip");
    g_upd_pct = 0;
    FILE *f = _wfopen(L"update.zip", L"wb");  // (the data folder is the working directory: runtime/paths.h)
    if (!f) return upd_fail("Could not write the download into the data folder");
    bool got = upd_http_get(widen(url), NULL, f, size);
    fclose(f);
    if (!got) { _wremove(L"update.zip"); return upd_fail("The download did not finish. Check your connection and try again."); }
    g_upd_state = UPD_INSTALLING;
    std::string have;
    if (!sha.empty() && (!upd_sha256(L"update.zip", &have) || have != sha)) { _wremove(L"update.zip"); return upd_fail("The downloaded file is damaged (its checksum is wrong)"); }
    char why[256] = "";
    ZipReader *z = zip_open("update.zip", why, sizeof why);
    if (!z) { _wremove(L"update.zip"); return upd_fail(std::string("Could not open the download: ") + why); }
    int n = zip_count(z), done = 0;
    bool ok = n > 0;
    for (int i = 0; ok && i < n; i++) {
        ZipEntry e;
        if (!zip_entry_at(z, i, &e)) { ok = false; break; }
        g_upd_pct = i * 100 / n;
        std::string name = e.name;
        size_t top = name.find('/');  // (one folder on top: FASTFusion/)
        if (e.is_dir || e.is_symlink || top == std::string::npos || top + 1 >= name.size()) continue;
        name = name.substr(top + 1);
        if (name.find("..") != std::string::npos || name.find(':') != std::string::npos || name[0] == '/' || name[0] == '\\') continue;
        std::wstring dest = inst + L"\\" + widen(name);
        for (wchar_t &c : dest) if (c == L'/') c = L'\\';
        upd_make_dirs(dest);
        size_t sz = 0;
        void *data = zip_read(z, i, &sz);
        if (!data) { ok = false; break; }
        std::wstring fresh = dest + L".new", old = dest + L".old";
        FILE *o = _wfopen(fresh.c_str(), L"wb");
        ok = o && fwrite(data, 1, sz, o) == sz;
        if (o) fclose(o);
        free(data);
        if (!ok) break;
        if (!MoveFileExW(fresh.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING)) {  // (in use: renamed out of the way)
            if (!MoveFileExW(dest.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(fresh.c_str()); ok = false; break; }
            if (!MoveFileExW(fresh.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                MoveFileExW(old.c_str(), dest.c_str(), 0);  // (back as it was)
                DeleteFileW(fresh.c_str());
                ok = false;
                break;
            }
        }
        done++;
    }
    zip_close(z);
    _wremove(L"update.zip");
    fprintf(stderr, "[update] %s: %d files %s\n", tag.c_str(), done, ok ? "installed" : "then a file could not be replaced");
    if (!ok) return upd_fail("A file could not be replaced. Close other copies of the game and try again, or unpack the new release by hand.");
    if (FILE *m = fopen("update_cleanup", "wb")) fclose(m);
    g_upd_pct = 100;
    g_upd_state = UPD_DONE;
}

// once, when the title screen opens
void upd_start_check() {
    if (FILE *m = fopen("update_cleanup", "rb")) {  // (the start after an update: the renamed old files go)
        fclose(m);
        remove("update_cleanup");
        std::wstring inst = upd_install_dir();
        if (!inst.empty()) std::thread(upd_clean, inst, 0).detach();
    }
    if (!upd_allowed() || !g_settings.update_check || g_upd_state != UPD_IDLE) return;
    g_upd_state = UPD_CHECKING;
    std::thread(upd_check_run).detach();
}
void upd_start_install() {
    if (g_upd_state != UPD_AVAILABLE && g_upd_state != UPD_FAILED) return;
    g_upd_state = UPD_DOWNLOADING;
    std::thread(upd_install_run).detach();
}
#else
void upd_start_check() {}
void upd_start_install() {}
#endif
// the window closes: files being replaced are finished first (a download just stops)
void upd_stop() { while (g_upd_state == UPD_INSTALLING) SDL_Delay(50); }

// The box over the title while an update downloads and installs; true: installed, the program should start again
bool upd_popup() {
    int st = g_upd_state;
    if (st != UPD_DOWNLOADING && st != UPD_INSTALLING && st != UPD_DONE && st != UPD_FAILED) return false;
    const char *id = "##update";
    if (!ImGui::IsPopupOpen(id)) ImGui::OpenPopup(id);
    ImVec2 ds = ImGui::GetIO().DisplaySize, sz(900 * S, 360 * S);
    ImGui::SetNextWindowPos(ImVec2((ds.x - sz.x) * 0.5f, (ds.y - sz.y) * 0.5f));
    ImGui::SetNextWindowSize(sz);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(16, 17, 24, 255));
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 190));
    ImGui::PushStyleColor(ImGuiCol_Border, C_ACC);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 2.0f);
    bool open = ImGui::BeginPopupModal(id, NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    if (!open) return false;
    popup_nav_begin(st == UPD_FAILED ? "upd-failed" : "upd-busy", 0);
    if (g_nav.back && st == UPD_FAILED) g_upd_state = UPD_AVAILABLE, ImGui::CloseCurrentPopup();  // (B: Close)
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetWindowPos();
    float x = p.x + 50 * S, W = sz.x - 100 * S, y = p.y + 34 * S;
    std::string title = "UPDATING TO " + upd_tag();
    text(F_nav, C_TEXT, ImVec2(x, y), title.c_str());
    y += 70 * S;
    bool restart = false;
    if (st == UPD_FAILED) {
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::PushFont(F_body);
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + W);
        ImGui::TextUnformatted(upd_msg().c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::PopFont();
        text(F_small, C_DIM, ImVec2(x, y + 100 * S), "Nothing of yours was changed. The game you have still works.");
        if (flat_button("Try again", ImVec2(x, p.y + sz.y - 84 * S), ImVec2(220 * S, 50 * S))) upd_start_install();
        if (flat_button("Close", ImVec2(x + 236 * S, p.y + sz.y - 84 * S), ImVec2(180 * S, 50 * S))) g_upd_state = UPD_AVAILABLE, ImGui::CloseCurrentPopup();
    } else {
        int pct = g_upd_pct.load();
        char line[96];
        if (st == UPD_DOWNLOADING && pct == 0) snprintf(line, sizeof line, "Waiting for download...");
        else snprintf(line, sizeof line, st == UPD_DOWNLOADING ? "Downloading...  %d%%" : st == UPD_INSTALLING ? "Installing...  %d%%" : "Done. Starting again...", pct);
        text(F_body, C_TEXT, ImVec2(x, y), line);
        y += 50 * S;
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + W, y + 16 * S), IM_COL32(255, 255, 255, 30));
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + W * pct / 100.0f, y + 16 * S), C_ACC);
        text(F_small, C_DIM, ImVec2(x, y + 44 * S), "Your game files, saves and settings stay as they are.");
        text(F_small, C_DIM, ImVec2(x, y + 74 * S), "Please keep this window open.");
        static int done_frames;
        if (st == UPD_DONE && ++done_frames > 40) restart = true;  // (the "Done" line is seen for a moment)
    }
    popup_nav_end();
    ImGui::EndPopup();
    return restart;
}
