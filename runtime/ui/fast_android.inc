// fast_launcher.mm (inside its namespace): "Build for Android" on the PLAY page, once the game files are verified.
// The game code is built again for the phone (runtime/gamebuild.c GAMEBUILD_ANDROID) and written with the player's
// game files into one game pack (runtime/androidexport.c), in Downloads. The phone app (the release's APK) asks for it
// on its first start and unpacks it. The pack holds the player's own game: it is for their phone only.
#if FAST_ANDROID_EXPORT
std::atomic<int> g_and_state{BLD_IDLE};  // (BLD_IDLE: never run / done, BLD_RUNNING, BLD_FAILED)
std::atomic<int> g_and_pct{0};
std::atomic<bool> g_and_cancel{false}, g_and_done{false};
std::mutex g_and_mu;
std::string g_and_step, g_and_msg, g_and_out;
std::thread g_and_thread;

void and_progress(double f, const char *step) {
    g_and_pct = f >= 1.0 ? 99 : (int)(f * 100);
    std::lock_guard<std::mutex> l(g_and_mu);
    g_and_step = step ? step : "";
}
bool and_cancelled() { return g_and_cancel.load(); }

void and_start() {
    if (g_and_state == BLD_RUNNING) return;
    if (g_and_thread.joinable()) g_and_thread.join();
    char out[1100];
    androidexport_default_path(out, sizeof out);
    { std::lock_guard<std::mutex> l(g_and_mu); g_and_out = out; g_and_msg.clear(); g_and_step = "Starting..."; }
    g_and_cancel = false, g_and_done = false, g_and_pct = 0;
    g_and_state = BLD_RUNNING;
    g_and_thread = std::thread([root = g_root] {
        std::string o;
        { std::lock_guard<std::mutex> l(g_and_mu); o = g_and_out; }
        AndroidExportOpts opts = {and_progress, and_cancelled, build_jobs(), o.c_str()};
        char why[512] = "";
        bool ok = androidexport_run(root.c_str(), &opts, why, sizeof why);
        { std::lock_guard<std::mutex> l(g_and_mu); g_and_msg = ok ? "" : why; }
        g_and_done = ok;
        g_and_state = ok ? BLD_IDLE : BLD_FAILED;
    });
}

void android_pack_folder(const std::string &out) {
    const auto slash = out.find_last_of("/\\");
    if (slash != std::string::npos) open_folder(out.substr(0, slash));
}

// The title shortcut and the Game tab share one export worker and its result.
void android_pack_popup() {
    const char *id = "Build for Android##export";
    if (!ImGui::IsPopupOpen(id)) return;
    const ImVec2 ds = ImGui::GetIO().DisplaySize, size(1010*S, 440*S);
    ImGui::SetNextWindowPos(ImVec2((ds.x-size.x)/2, (ds.y-size.y)/2));
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(16,17,24,255));
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, IM_COL32(0,0,0,190));
    ImGui::PushStyleColor(ImGuiCol_Border, C_ACC);
    const bool open = ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav);
    ImGui::PopStyleColor(3);
    if (!open) return;
    const int state = g_and_state.load();
    const bool running = state == BLD_RUNNING;
    std::string step, message, out;
    { std::lock_guard<std::mutex> lock(g_and_mu); step = g_and_step; message = g_and_msg; out = g_and_out; }
    const bool done = !running && g_and_done && exists(out);
    static bool replace_pack;
    if (ImGui::IsWindowAppearing() && !running) {
        char path[1100];
        androidexport_default_path(path, sizeof path);
        replace_pack = exists(path);
    }
    popup_nav_begin(running ? "pack-running" : done ? "pack-ready" : "pack-start", 0);
    const ImVec2 p = ImGui::GetWindowPos();
    const float x = p.x+50*S, y = p.y+342*S;
    text(F_nav, C_ACC_HI, ImVec2(x,p.y+35*S), "BUILD FOR ANDROID");
    auto line = [&](float offset, const char *value, ImU32 color) {
        ImGui::GetWindowDrawList()->AddText(F_body, F_body->FontSize, ImVec2(x,p.y+offset*S), color, value, nullptr, 910*S);
    };
    if (running) {
        const int pct = g_and_pct.load();
        line(112, g_and_cancel ? "Stopping..." : step.c_str(), C_TEXT);
        ImGui::SetCursorScreenPos(ImVec2(x,p.y+185*S));
        ImGui::ProgressBar(pct/100.f, ImVec2(910*S,35*S));
        line(252, "Keep the launcher open until your pack is ready.", C_DIM);
        if (flat_button("Cancel build", ImVec2(x,y), ImVec2(260*S,56*S))) g_and_cancel = true;
    } else {
        if (done) {
            line(110, "Ready to copy", IM_COL32(110,230,150,255));
            line(165, "Copy FAST Fusion-Android.fastpack to Downloads on your phone.", C_TEXT);
            line(239, "Open the Android app and tap Select game pack.", C_DIM);
        } else if (state == BLD_FAILED) {
            line(110, g_and_cancel ? "Build cancelled" : "The game pack could not be completed.", C_TEXT);
            ImGui::SetCursorScreenPos(ImVec2(x,p.y+164*S));
            ImGui::BeginChild("pack-error", ImVec2(910*S,145*S));
            ImGui::TextWrapped("%s", message.c_str());
            ImGui::EndChild();
        } else {
            line(110, "Create a game pack for the Android app (about 4 GB).", C_TEXT);
            line(167, "Downloads / FAST Fusion-Android.fastpack", C_DIM);
            if (replace_pack) line(213, "Building again will replace your existing pack.", IM_COL32(255,200,90,255));
            line(265, "Copy it to your phone and tap Select game pack in the app.", C_TEXT);
        }
        if (pink_button("pack", done ? "OPEN FOLDER" : "BUILD GAME PACK", F_nav, ImVec2(x,y), ImVec2(360*S,56*S))) {
            if (done) android_pack_folder(out);
            else and_start();
        }
        if (done && flat_button("Rebuild pack", ImVec2(x+380*S,y), ImVec2(235*S,56*S))) and_start();
        if (flat_button("Back", ImVec2(x+710*S,y), ImVec2(200*S,56*S)) || g_nav.back || ImGui::IsKeyPressed(ImGuiKey_Escape))
            ImGui::CloseCurrentPopup();
    }
    popup_nav_end();
    ImGui::EndPopup();
}

void rows_android() {
    if (g_game_state != G_OK || g_import_state == IMP_RUNNING || g_build_state == BLD_RUNNING) return;
    const ImU32 good = IM_COL32(110, 230, 150, 255), bad = IM_COL32(255, 110, 110, 255), busy = IM_COL32(255, 200, 90, 255);
    int st = g_and_state;
    std::string step, msg, out;
    { std::lock_guard<std::mutex> l(g_and_mu); step = g_and_step; msg = g_and_msg; out = g_and_out; }
    if (st == BLD_RUNNING) {
        char line[300];
        snprintf(line, sizeof line, "%d%% - %s", g_and_pct.load(), step.c_str());
        info_row("Android", line, busy);
        if (button_row("Stop", "Stop making the Android game pack. What was built so far is kept for next time.", "Cancel")) g_and_cancel = true;
        g_hint = "Building the game for Android phones (a few minutes), then writing the game pack (about 4 GB).";
        return;
    }
    if (g_and_done && exists(out)) {
        info_row("Android", "Ready to copy: FAST Fusion-Android.fastpack", good);
        if (button_row("Open pack folder", "Copy FAST Fusion-Android.fastpack to your phone. Open the Android app and tap Select game pack.", "Open folder")) {
            android_pack_folder(out);
        }
    }
    else if (st == BLD_FAILED) info_row("Android", msg.c_str(), bad);
    if (button_row("Build for Android", "Save one .fastpack in Downloads (about 4 GB). Copy it to your phone, "
                   "then open the matching Android app and tap Select game pack. Keep your pack private.",
                   g_and_done ? "Build again" : "Build game pack"))
        and_start();
}
void and_stop() {
    g_and_cancel = true;
    if (g_and_thread.joinable()) g_and_thread.join();
}
#else
void rows_android() {}
void and_stop() {}
#endif
