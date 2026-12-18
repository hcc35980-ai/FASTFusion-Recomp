# FAST Fusion on Linux and Steam Deck

This x86-64 build uses native SDL3 and Vulkan. It requires AVX2, glibc 2.38 or newer, libstdc++ providing GLIBCXX_3.4.32 or newer, and a Vulkan 1.3 driver. The AppImage contains the host and local compiler. You supply your own extracted FAST Fusion 1.4 folder.

## AppImage setup for SteamOS, CachyOS and desktop Linux

Choose **Linux (Experimental)** in the v1.0.0 release. The source ZIP contains code for developers. The older tar package belongs to Preview 1. SteamOS and CachyOS are targets for testing. Neither has been verified on physical hardware.

1. Download the [Linux x86-64 AppImage](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.0.0/FASTFusion-v1.0.0-Linux-Experimental-x86_64.AppImage). In Properties, allow the file to run as a program.
2. Open it in Desktop Mode. FAST Fusion's own launcher handles folder selection and settings. Select your extracted 1.4 folder, let the first build finish and choose Play. Keep that folder writable and in place.
3. On Steam Deck, add the AppImage to Steam as a non-Steam game, leave compatibility tools off and choose a gamepad layout. For the Performance default on a new profile outside Gaming Mode, pass `--deck`.

If your distribution cannot mount AppImages, run `./FASTFusion-v1.0.0-Linux-Experimental-x86_64.AppImage --appimage-extract-and-run`. RecompLauncher extracts AppImages and starts AppRun. The embedded manifest leaves setup to FAST Fusion and keeps managed saves, settings and logs under RecompLauncher's data folder. Standalone profiles stay separate.

## Legacy tar archive (Preview 1 only)

1. Extract the archive on a Linux filesystem that permits executable files and file locks. Keep the entire FAST-Fusion folder together. Allow several GB of free space for the first build.
2. On Steam Deck, switch to Desktop Mode and start `Play-Deck.sh`. On other Linux systems, start `Play-Fusion.sh`. If necessary, enable the executable permission in Properties. Select the folder containing both `exefs` and `romfs`. Leave the window open while the one-time build completes.
3. Select Play. Press both shoulder buttons together at the title screen. The start screen supports controller navigation.
4. On Steam Deck, add `Play-Deck.sh` as a non-Steam game, leave compatibility tools off and use a gamepad layout. Return to Gaming Mode and launch without extra arguments to see the settings screen first.

A fresh profile uses Performance mode with `Play-Deck.sh` or when Steam supplies `SteamDeck=1`. To select that default explicitly on first launch, pass `--deck` first. Existing settings take priority. For a lighter load, use the Display page to try 75% internal resolution. The integrated temporal resolve runs without the optional Windows FidelityFX libraries.

## Frame rate and controls

Open **Settings > Display > Frame rate** in the launcher or the in-game menu. **60 FPS** is the default. **Display refresh** uses frame generation on faster screens, including 90 Hz. This increases graphics load and can show artifacts. Race simulation still targets 60 updates a second. For a lower power target select **30**, **40**, **45** or **50 FPS**. Match the screen refresh to the cap or a multiple of it when possible. A machine overloaded even at the lower cap can still stutter.

### Troubleshooting uneven frames

In **Display > Presentation**, start with **Auto**. It prefers Mailbox, which shows the newest complete frame. Try **FIFO (VSync)** if frames arrive unevenly under your compositor. **Immediate** can reduce waiting but can cause tearing. Unsupported modes fall back to FIFO. Display refresh with frame generation requests FIFO to keep intermediate frames in order. An explicit `LARECOMP_VK_PRESENT` environment override takes priority.

For a repeatable test, use the same track twice at a fixed frame rate. Compare the same bend on the first and second laps with **Performance overlay > Detailed**. Record the GPU, driver, desktop or Gaming Mode, refresh rate and the swapchain line in `lasrecomp.log`. If GPU time exceeds 16.7 ms at 60 FPS, try 75% internal resolution before changing presentation again.

**Controls > Auto accelerate** offers Off, Semi and Full. You still steer the ship. Semi latches after holding the throttle for three seconds. The computer driver used in automated testing is separate.

## Files and troubleshooting

Settings, saves and the latest log are in `$XDG_DATA_HOME/fastfusion-recomp`, normally `~/.local/share/fastfusion-recomp`. The log is `lasrecomp.log`. If setup fails, check that the game folder and data storage are writable and that the file picker can reach the game folder. For a terminal setup, run `./Play-Fusion.sh --prepare --game="/path/to/game folder"`. On first use, resolve any missing library errors from your distribution's packages.

## Validation

Linux remains experimental. The native app and game library were built on Debian 13 under WSL2. Software Vulkan reached the first Time Attack starting grid at 480x270. The CPU renderer managed about one frame per second there. This only verifies startup and rendering. The 1280x800 launcher and simulated controller handoff were also tested. Physical Deck controls, Gaming Mode, audio, suspend and resume, native hardware speed and the Windows build through Proton still need hardware testing.

## Building the portable host

The Linux build uses Clang and LLD, Make, SDL 3.4, FFmpeg, Opus, zlib, zstd, Vulkan headers and loader, Vulkan Memory Allocator and shaderc. Use a Linux checkout with LF scripts. In the checkout, make a virtual environment and install the versions of capstone, unicorn, lz4 and PyInstaller listed in `tools/linux/rando_helper.sh`. Run these commands with its Python environment active.

```sh
python -m PyInstaller --noconfirm --clean --distpath build/helper --workpath build/pyi tools/lasgen.spec
bash tools/fetch_zig.sh
make -j4 B=portable DEPS=/absolute/path/to/deps portable/lasrecomp
bash tools/linux/fusion-portable.sh portable/lasrecomp build/dist
bash tools/linux/fusion-appimage.sh build/dist/FAST-Fusion-Linux-x86_64.tar.gz
```

Use the small shared SDL and LGPL FFmpeg configurations in `tools/linux/build_deps.sh` for the dependency prefix. The package step needs patchelf, binutils and tar. It checks library resolution, refuses unexpected dependencies and excludes player files. For local development with a full distro FFmpeg installation, the make command alone builds a runnable host. Set up the generator and compiler as above and use the same `lasgen`, `zig` and `gamelib-src` layout as the packaging script.
