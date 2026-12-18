# FAST Fusion on Linux and Steam Deck

This x86-64 build uses native SDL3 and Vulkan. It requires AVX2, glibc 2.38 or newer, libstdc++ providing GLIBCXX_3.4.32 or newer, and a Vulkan 1.3 driver. The AppImage contains the host and local compiler. You supply your own extracted FAST Fusion 1.4 folder.

## AppImage setup for SteamOS, CachyOS and desktop Linux

Choose **Linux-Experimental** in the 1.1.0 release. SteamOS and CachyOS still need testing on physical hardware.

1. Download the [Linux x86-64 AppImage](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.1.0/FASTFusion-v1.1.0-Linux-Experimental-x86_64.AppImage). In Properties, allow the file to run as a program.
2. Open it in Desktop Mode. FAST Fusion's own launcher handles folder selection and settings. Select your extracted 1.4 folder, let the first build finish and choose Play. Keep that folder writable and in place.
3. On Steam Deck, add the AppImage to Steam as a non-Steam game, leave compatibility tools off and choose a gamepad layout. For the Performance default on a new profile outside Gaming Mode, pass `--deck`.

If your distribution cannot mount AppImages, run `./FASTFusion-v1.1.0-Linux-Experimental-x86_64.AppImage --appimage-extract-and-run`. RecompLauncher extracts AppImages and starts AppRun. The embedded manifest leaves setup to FAST Fusion and keeps managed saves, settings and logs under RecompLauncher's data folder. Standalone profiles stay separate.

### Updating the AppImage

Close FAST Fusion. Replace the old AppImage, allow the new file to run, and update your Steam shortcut if the path changed. Keep the existing data folder and your game files. For a RecompLauncher installation, use its update action.

A new Steam Deck profile starts in Performance mode. Set **Display > Internal resolution** to **Match window** for native output, or try **75%** to reduce the load. If you use the game’s frame limiter, disable any second limiter when comparing settings.

## Legacy tar archive (Preview 1 only)

1. Extract the archive on a Linux filesystem that permits executable files and file locks. Keep the entire FAST-Fusion folder together. Allow several GB of free space for the first build.
2. On Steam Deck, switch to Desktop Mode and start `Play-Deck.sh`. On other Linux systems, start `Play-Fusion.sh`. If necessary, enable the executable permission in Properties. Select the folder containing both `exefs` and `romfs`. Leave the window open while the one-time build completes.
3. Select Play. Press both shoulder buttons together at the title screen. The start screen supports controller navigation.
4. On Steam Deck, add `Play-Deck.sh` as a non-Steam game, leave compatibility tools off and use a gamepad layout. Return to Gaming Mode and launch without extra arguments to see the settings screen first.

A fresh profile uses Performance mode with `Play-Deck.sh` or when Steam supplies `SteamDeck=1`. To select that default explicitly on first launch, pass `--deck` first. Existing settings take priority. For a lighter load, use the Display page to try 75% internal resolution. The integrated temporal resolve runs without the optional Windows FidelityFX libraries.

## Frame rate and controls

Open **Settings > Display > Frame rate** in the launcher or the in-game menu. **60 FPS** is the default. **Display refresh** uses frame generation on faster screens, including 90 Hz. This increases graphics load and can show artifacts. Race simulation still targets 60 updates a second. For a lower power target select **30**, **36**, **40**, **45**, **48** or **50 FPS**. Match the screen refresh to the cap or a multiple of it when possible. A machine overloaded even at the lower cap can still stutter.

### Handheld and hybrid GPU settings

Windows and Linux 1.1.0 share these settings across the launcher, in-game menu and RecompLauncher manifests.

- **Display > GPU preference** takes effect after closing and reopening the app. Auto favors a dedicated GPU. Prefer integrated favors the built-in GPU. Driver order respects the first compatible hardware device from Vulkan. If the preferred GPU cannot present or lacks required Vulkan features, the launcher tries another compatible device. Check the active GPU on the Game page or in the detailed overlay.
- **Display > Anisotropic filtering** improves the clarity of surfaces viewed at a shallow angle. Game default keeps the original filtering. Try 4x on a handheld or 8x on a desktop and start the game again. This raises filtering on eligible textures up to the GPU limit. It leaves point sampling and shadow comparisons alone.
- **Controls > Left stick dead zone** adds a circular dead zone for the primary gamepad. Start at 5% if the ship moves with the stick centered. Leave it Off if Steam Input already corrects the drift. Full stick travel still reaches maximum steering.
- **F10** cycles Off, Frame rate and Detailed without changing the overlay corner. An existing game binding for F10 takes priority. On Steam Deck, you can assign F10 to a back button using Steam Input.

### Finding a comfortable setting

**Display > Internal resolution** defaults to **Match window**. The launcher and in-game menu use the same setting. A 1280 x 800 game window with Fill screen uses a 1280 x 800 target, or 960 x 600 at 75%. Original aspect fits 1280 x 720 in that window. The target follows window size without a 1080p minimum. Graphics mode controls game effects separately. The renderer preserves proportions when limiting targets to 3840 x 2160.

Start with a cap that divides evenly into your refresh rate. For example, try 45 FPS on a 90 Hz screen or 48 FPS on a 144 Hz screen. Keep one limiter active while comparing settings.

Use **Display > Performance overlay > Detailed** to compare the scaling input with the window size. With a 3840 × 2160 window, **85%** targets 3264 × 1836, **75%** targets 2880 × 1620 and **Two thirds** targets 2560 × 1440. These sizes describe the visible image entering the final scaling pass. Individual effects and the 3D scene can use different resolutions.

The overlay reports the active Vulkan presentation mode and the 95th percentile of up to 120 recent game frame times. A value of 18 ms means at least 95% of those frames finished within 18 ms. For 60 FPS aim for 16.7 ms, for 45 FPS aim for 22.2 ms. Generated frames do not count toward this measurement.

### Comparing builds on real hardware

1. Use the same physical GPU, driver, refresh rate and power profile for both builds. On Steam Deck, keep the same TDP and use Gaming Mode for both runs. Disable frame generation and any second limiter.
2. Set the same output, visible render size, aspect ratio, effects and presentation mode. Start at 1280 x 800 on a handheld or 1920 x 1080 on desktop, then repeat at 75%. Check the actual render size, since preset names can differ.
3. Use the same ship and Time Attack course. Record the first lap separately to catch shader compilation, then run three warm laps. Alternate the order of the builds. Include a busy race with opponents as a separate test.
4. Compare the median of the three runs using the same frame-time recorder for both games. Report average FPS, 95th and 99th percentile frame times, drops over 33 ms, race clock drift and any visual differences. A 60 FPS average can hide frequent stalls. The in-game overlay is a rolling sample and cannot summarize a full lap.
5. For a Deck result, test suspend, resume and controller reconnection too. Label software-rendering or virtual-machine results separately from native GPU measurements.

### Troubleshooting uneven frames

In **Display > Presentation**, start with **Auto**. It prefers Mailbox, which shows the newest complete frame. Try **FIFO (VSync)** if frames arrive unevenly under your compositor. **Immediate** can reduce waiting but can cause tearing. Unsupported modes fall back to FIFO. Display refresh with frame generation requests FIFO to keep intermediate frames in order. An explicit `LARECOMP_VK_PRESENT` environment override takes priority.

For a repeatable test, use the same track twice at a fixed frame rate. Compare the same bend on the first and second laps with **Performance overlay > Detailed**. Record the GPU, driver, desktop or Gaming Mode, refresh rate and the swapchain line in `lasrecomp.log`. If GPU time exceeds 16.7 ms at 60 FPS, try 75% internal resolution before changing presentation again.

**Controls > Auto accelerate** offers Off, Semi and Full. You still steer the ship. Semi latches after holding the throttle for three seconds. The computer driver used in automated testing is separate.

## Files and troubleshooting

Settings, saves and the latest log are in `$XDG_DATA_HOME/fastfusion-recomp`, normally `~/.local/share/fastfusion-recomp`. The log is `lasrecomp.log`. If setup fails, check that the game folder and data storage are writable and that the file picker can reach the game folder. For a terminal setup, run `./Play-Fusion.sh --prepare --game="/path/to/game folder"`. On first use, resolve any missing library errors from your distribution's packages.

## Validation

Linux remains experimental. We tested the 1.1.0 AppImage on Debian under WSL2 with software Vulkan. At 1280 × 800, the two-thirds preset fed 853 × 533 into FSR 1. We verified the launcher, presentation modes, startup rendering, GPU fallback, F10 and scripted stick input. An earlier Linux build reached the first Time Attack grid at 480 × 270.

These tests do not establish native GPU performance. Physical Steam Deck controls, Gaming Mode, audio, suspend and resume, and the Windows build under Proton still need hardware testing.

## Building the portable host

The Linux build uses Clang and LLD, Make, SDL 3.4, FFmpeg, Opus, zlib, zstd, Vulkan headers and loader, Vulkan Memory Allocator and shaderc. Use a Linux checkout with LF scripts. In the checkout, make a virtual environment and install the versions of capstone, unicorn, lz4 and PyInstaller listed in `tools/linux/rando_helper.sh`. Run these commands with its Python environment active.

```sh
python -m PyInstaller --noconfirm --clean --distpath build/helper --workpath build/pyi tools/lasgen.spec
bash tools/fetch_zig.sh
make -j4 B=portable DEPS=/absolute/path/to/deps portable/lasrecomp
bash tools/linux/fusion-portable.sh portable/lasrecomp build/dist
FUSION_VERSION=v1.1.0 bash tools/linux/fusion-appimage.sh build/dist/FAST-Fusion-Linux-x86_64.tar.gz
```

Use the small shared SDL and LGPL FFmpeg configurations in `tools/linux/build_deps.sh` for the dependency prefix. The package step needs patchelf, binutils and tar. It checks library resolution, refuses unexpected dependencies and excludes player files. For local development with a full distro FFmpeg installation, the make command alone builds a runnable host. Set up the generator and compiler as above and use the same `lasgen`, `zig` and `gamelib-src` layout as the packaging script.
