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
            const auto slash = out.find_last_of("/\\");
            if (slash != std::string::npos) open_folder(out.substr(0, slash));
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
