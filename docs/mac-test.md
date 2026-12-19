# FAST Fusion on Apple Silicon

**Development build for macOS 15 or later.** The first target is the 2020 M1 MacBook Air. Gameplay, graphics and performance need a physical Mac check. This app is ad hoc signed and has no Apple notarization. Leave macOS security protections enabled. If a security prompt blocks launch, record the exact message and stop.

## Run a test

1. Extract the inner test zip to a writable local folder. Keep the app, command and revision file together. Quit any other copy of the app.
2. Double-click **Run Benchmark.command**. This starts the launcher in its own profile. Opening the app by itself uses a different profile.
3. Select your own extracted **FAST Fusion 1.4** folder with **exefs** and **romfs**. The first setup compiles game code locally. No game files are included.
4. Choose **Time Attack** and race on the first course for at least a minute. Auto acceleration is on by default. You still steer. Quit the app to finish the report.
5. Repeat on the same course to compare the first run with a warm cache. Check the countdown, shadows, terrain, steering, sound and timing. If those work, try Alpine Trust and Tempesta. Record track and power mode for each run.

The initial profile requests Performance, two-thirds render scale, MetalFX and frame interpolation off. Check actual resolution in the overlay. Later runs retain changes. Compare the same settings and camera. The script measures presented frames and simulation updates separately. It discards five reporting intervals per race and excludes menus using the race HUD. A missing HUD or under 30 seconds of measured driving gives no usable benchmark. A crash or broken rendering invalidates performance comparisons.

## For Codex on the Mac

Work locally. Start with the extracted test folder and the user’s permission to run the app. Confirm the OS, machine architecture and memory, check the revision and verify the app with the commands below. Use the matching source from branch **feature/fusion-macos** in **hcc35980-ai/FASTFusion-Recomp** if needed. Keep changes on a test branch. Do not publish or merge.

```sh
sw_vers
uname -m
sysctl -n hw.memsize
cat revision.txt
codesign --verify --strict --verbose "FAST Fusion.app"
./"Run Benchmark.command"
```

The test profile is in **~/Library/Application Support/io.github.hcc35980-ai.fastfusion-benchmark/**. Inspect the most recent **run.*/report.txt**, **startup.log** and **lasrecomp.log** locally. The log rotates on restart. Check for setup failures, missing libraries, Metal validation errors, shader translation failures and device memory pressure before benchmarking. If blocked, record the first relevant diagnostic and the last successful stage. Confirm race timing against wall time. Compare two runs before and after any fix.

The command does not upload results. Share only the report and relevant redacted errors. Keep local paths, game files, generated game code, caches, keys and saves private.
