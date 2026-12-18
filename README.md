<h1 align="center"><img src="docs/fusion/icon.png" width="36" alt=""> FAST Fusion Recomp</h1>

<p align="center"><a href="https://recomplauncher.com/game/fastfusion-recomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a></p>

<p align="center">Run your own copy of FAST Fusion 1.4 natively on Windows, Android and Linux-Experimental.</p>

![Ultrawide race at 3440 × 1440 with the 120 FPS counter, centered HUD and AUTO indicator](docs/fusion/images/v020-ultrawide.jpg)

<p align="center"><b>4K output · 120 FPS with frame generation · 21:9 and 32:9 · AMD FSR 4 · Auto accelerate</b></p>

<p align="center"><a href="https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.1.0/FASTFusion-v1.1.0-Windows-x64.zip"><b>Windows x64 · 1.1.0</b></a> · <a href="https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.1.0/FASTFusion-v1.0.0-Android-arm64.apk"><b>Android ARM64 · 1.0.0</b></a> · <a href="https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.1.0/FASTFusion-v1.1.0-Linux-Experimental-x86_64.AppImage"><b>Linux-Experimental AppImage</b></a> · <a href="https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/tag/v1.1.0">Release notes</a> · <a href="https://recomplauncher.com/game/fastfusion-recomp">RecompLauncher</a></p>

## What’s new in 1.1.0

**Windows and Linux** now match the render target to the game window by default. On a 1280 × 800 handheld, **75%** renders at 960 × 600. At 4K, **Two thirds** renders at 2560 × 1440. The launcher previews the size before you play. FSR 1 skips the unused area around the game image.

| Linux · Choose how frames reach the display | Windows · Check the result during a race |
|:---:|:---:|
| [![Linux launcher showing Match window, GPU preference and Vulkan presentation](docs/fusion/images/v110-linux-display.png)](docs/fusion-linux.md) | [![Detailed overlay showing a 960 × 600 input and a 1280 × 800 window in a Windows test](docs/fusion/images/v110-overlay.png)](docs/fusion/images/v110-overlay.png) |
| Start with **Presentation → Auto**. Try **FIFO** for VSync or **Mailbox** for the newest complete frame. New **36** and **48 FPS** caps are available on both platforms. | Press **F10** to cycle Off, Frame rate and Detailed. Compare the scaling input with the window size and check the 95th percentile frame time for stutters. This capture is from an uncapped Windows test. |

- **Hybrid laptops** can prefer integrated graphics or follow the Vulkan driver’s device order. Auto favors a dedicated GPU. Reopen the app after changing GPU preference.
- **Road detail** can be easier to see at a distance with **Display → Anisotropic filtering**. Try 4× or 8× and start the game again.
- **Stick drift** can be corrected under **Controls → Left stick dead zone**. Start at 5% or leave it Off if Steam Input already handles it.

[Windows setup](#quick-start-on-windows) · [Linux and Steam Deck setup](docs/fusion-linux.md) · [Android setup](docs/fusion-android.md) · [Testing and release notes](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/tag/v1.1.0)

## Android

**Android stays on 1.0.0.** If your game pack already works, keep it. This update changes the desktop apps.

Slide up from Gas to lock acceleration. Choose Buttons for edge lean or Touch zones for a two-second hold to lean. Add gyro steering to either layout. Try **Game → Unlimited Boost** for practice without saving results.

### Racing on Android

Captured on a Snapdragon 8 Elite phone. The on-screen buttons stay visible while racing.

| Port Genkai · Boost | Vanilla Haze · Sunset turn |
|:---:|:---:|
| ![Blue boost trail on the Port Genkai straight](docs/fusion/android/port-genkai.jpg) | ![Banking into the sunset on Vanilla Haze](docs/fusion/android/vanilla-haze.jpg) |
| **Zenshoh Habitat · City lights** | **Mori Icepark · Boost** |
| ![Racing under purple lights on Zenshoh Habitat](docs/fusion/android/zenshoh-habitat.jpg) | ![Boosting through the covered straight on Mori Icepark](docs/fusion/android/mori-icepark.jpg) |

[Mobile graphics presets](docs/fusion/android/settings.jpg) · [Quality mode with performance overlay](docs/fusion/android/quality.jpg)

Once the Windows launcher shows **Game files ready**, select **Build for Android → Build game pack** on the Play screen. Copy the pack to your phone and import it. Requires ARM64 Android 11+, Vulkan 1.3 and a mid- to high-end device. The tested Adreno 619 phone is unsupported.

[**Get the Android APK**](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.1.0/FASTFusion-v1.0.0-Android-arm64.apk) · [**Windows launcher**](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.1.0/FASTFusion-v1.1.0-Windows-x64.zip) · [Setup and gameplay gallery](docs/fusion-android.md)

## PC features

### Racing on Windows

| Alpine Trust · Snowy slopes | Canyon · Banked turn |
|:---:|:---:|
| ![Snow-covered hillside beside the track on Alpine Trust](docs/fusion/images/v020-alpine.jpg) | ![Taking the high line above the canyon](docs/fusion/images/race-canyon-3.jpg) |
| **Forest · High-speed straight** | **Tunnel · Energy pickups** |
| ![Speed lines through the forest](docs/fusion/images/race-forest-2.jpg) | ![Energy pickups inside the green tunnel](docs/fusion/images/race-tunnel-2.jpg) |

### Display and controls

| 4K output and ultrawide support | 120 FPS with Display refresh |
|:---:|:---:|
| ![3840 × 2160 race with the performance overlay in the upper right](docs/fusion/images/v020-4k.jpg) | ![In-game Display menu with Frame rate set to Display refresh](docs/fusion/images/v020-overlay.png) |
| This capture is **3840 × 2160**. The **3440 × 1440** view above shows how **Fill screen** widens the track view while keeping the HUD centered. | Press **F1** or **Esc** in a race and select **Display → Frame rate → Display refresh**. The ultrawide test reached 120 FPS with generated frames. Race timing targets 60 updates per second. |

| AMD FSR 4 and FSR 3.1 | Auto accelerate and custom controls |
|:---:|:---:|
| ![Windows Display settings with Get FSR 4, internal resolution and effects](docs/fusion/images/v110-windows-display.png) | ![Controller diagram, 5% left stick dead zone and keyboard bindings](docs/fusion/images/v110-controls.png) |
| On Windows, **Get FSR 4** downloads verified AMD files after you accept the licence. Use FSR 4 on Radeon RX 9000 cards or FSR 3.1 on other supported GPUs. | In **Controls**, choose **Semi** and hold **K** or **A** for three seconds, or choose **Full** for automatic throttle. You steer. Remap buttons and adjust rumble here too. |

| Shader cache and preloading | Linux and Steam Deck (Experimental) |
|:---:|:---:|
| ![General settings with Preload shaders and cache controls](docs/fusion/images/v020-general.png) | ![FAST Fusion launcher at 1280 × 800 showing Play, Settings and Quit](docs/fusion/images/v020-linux.png) |
| **Preload shaders** moves work to startup to reduce hitches during a race. The Vulkan renderer also reuses shader IDs to save CPU time. | The **AppImage** opens this launcher first. Choose your game folder, review settings and press **Play**. New Steam Deck profiles default to Performance. |

| Original gameplay · All 15 tracks tested | Unlock every track and add coins anytime |
|:---:|:---:|
| ![All 15 courses on the Time Attack selection screen](docs/fusion/images/track-select.jpg) | ![Game tab with Unlock all and Add 1 million under Quick Settings](docs/fusion/images/v020-progress.png) |
| Earlier Windows tests completed **all 15 Time Attack tracks** with the computer driver. **Ultrawide support** widens the view and keeps the original HUD centered, as shown at 3440 × 1440 above. | In **Settings → Game**, select **Unlock all** for every track, cup, league and ship. Press **Add 1 million** as often as you like, up to **2 billion coins**. |

## Notice

> [!IMPORTANT]
> **Unofficial fan project.** You need a legally obtained copy of FAST Fusion with update **1.4**. No game files or game code are included. This project is independent of Shin'en Multimedia and Nintendo. See [NOTICE.md](NOTICE.md).

> [!NOTE]
> This fork builds on [LAS Recomp](https://github.com/peiikai/LASRecomp) by Peiikai. Both projects rely extensively on AI-assisted development and human testing.

## Updating to 1.1.0

**Windows** — Use **Update** in the standalone launcher. If an older updater stalls, close FAST Fusion, extract the [Windows ZIP](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.1.0/FASTFusion-v1.1.0-Windows-x64.zip) and copy the contents of **FASTFusion** over your installation. Keep the existing data folders. If you installed through RecompLauncher, update there.

**Linux-Experimental** — Replace the AppImage, allow it to run and update any Steam shortcut that points to the old file. [Setup and data locations](docs/fusion-linux.md)

**Android** — The signed APK is unchanged. For a new installation, use **Build for Android** on the Windows Play screen. [Phone setup guide](docs/fusion-android.md)

### Testing and known issues

The Windows build launched on a Radeon RX 9070 XT and integrated Radeon graphics. The desktop race tests used the RX 9070 XT. Linux checks used software Vulkan under WSL2. Native Linux performance, physical Steam Deck behavior and 32:9 output still need testing.

> [!WARNING]
> **Known issues** include [Tempesta collisions on NVIDIA](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues/17), [an intermittent title-screen crash](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues/23), [SDR brightness](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues/11), [title screen rendering](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues/34) and [setup under Proton](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues/16). Some effects can be missing during the transition to the standings. [Report a problem](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues) with your GPU, driver, mode and a log from the affected run. Remove personal paths before posting.

## More PC options

- **Unlimited Boost** is available under **Game → Quick settings** on all three platforms. Switch it on before practice. Results and progress are discarded during that session.
- **Display** offers Quality, Pure and Performance presets, internal resolution, SMAA and a performance overlay. Choose **Fill screen** or keep **Original 16:9** with side bars on a wider display.
- **Frame rate** defaults to 60 FPS. Choose 30, 36, 40, 45, 48 or 50 FPS to reduce load. Display refresh can introduce artifacts and requires GPU headroom. Switch back to 60 FPS if motion looks wrong.
- **Colour and effects** include Default, Vivid, Racing, Realistic and Cinematic profiles, brightness, gamma and saturation. Toggle motion blur, vignette and chromatic aberration separately.
- **In-game settings** open with **F1**, **Esc**, **View + Menu** or **Minus + Plus**. The launcher and overlay share the same setting names. Graphics mode changes apply the next time you select **Play**.
- **Controllers** include Xbox, PlayStation and Switch pads with two-motor rumble. Keyboard and controller bindings are configurable.
- **Save data.** Start the game once to create a save before using the unlock or coin buttons. Back up your save before changing it.
- **Windows setup** can unpack your original game file again if an extraction was interrupted. Standalone saves and settings stay beside the program. The launcher explains common startup failures and offers updates.

## Quick start on Windows

Using Linux? [Download the experimental AppImage](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.1.0/FASTFusion-v1.1.0-Linux-Experimental-x86_64.AppImage) and follow the [Linux and Steam Deck guide](docs/fusion-linux.md).

1. **Download** `FASTFusion-v<version>-Windows-x64.zip` from the
   [Releases page](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/latest) and unpack it anywhere.
   No installer, no administrator rights.
2. **Start `FAST Fusion.exe`.** The launcher handles setup, settings and Play.
3. Choose **Select game file** for your decrypted `.nup` with the 1.4 update, or **Select folder** for an extracted copy containing `exefs` and `romfs`.
4. **Wait for the first build.** The launcher prepares your files and compiles the game locally. This can take several minutes and may repeat after an update.
5. Open **Settings** to choose display and controller options, then select **Play**.

`"FAST Fusion.exe" --direct` skips the title screen and starts the game with your saved settings.

### Updates

When a new release is out, the title screen offers **UPDATE**. The program downloads the release from this GitHub
page, checks it, installs it over itself and starts again. Your game files, saves and settings are not touched.
Under RecompLauncher the updater is off, because RecompLauncher installs the releases itself.

### What you need

| | Minimum |
|---|---|
| OS | Windows 10 or 11, 64-bit |
| CPU | x86-64 with AVX2 and FMA (Intel 4th gen or newer, AMD Ryzen) |
| GPU | Vulkan 1.3 with a current driver. A discrete card is recommended |
| RAM | 8 GB |
| Disk | About 5 GB for the release, extracted files and local build |
| Game | Your own copy of FAST Fusion with its 1.4 update (title ID `040041E0212AE000`), as a decrypted `.nup` or extracted folder |

How to dump your own game from your own console is covered by the Switch homebrew community's guides. This project
cannot help you get the game any other way.

## Controls

| Action | Controller | Keyboard |
|---|---|---|
| Accelerate | A | K |
| Boost | R | E |
| Steer | Left stick | W A S D |
| Lean left / right | ZL / ZR | 1 / 3 |
| Jump | L | Q |
| Switch phase | X | L |
| Change view | D-pad up | Up arrow |
| Pause | Plus | Enter |
| In-game menu | View + Menu or Minus + Plus | F1 or Esc |
| Cycle performance overlay | Map F10 in Steam Input | F10 |
| Toggle fullscreen | — | F11 |

Check **Settings → Controls** for your controller’s button labels and custom bindings. A game action bound to F10 takes priority over the overlay.

## What works

| Feature | State |
|---|---|
| Boot, menus, the game's Options | Works |
| Championship and Time Attack races | Selectable frame rate, with a known Tempesta issue on NVIDIA |
| Machine select, Fusion Shop purchases with coins | Work |
| Saves | Work |
| AMD FSR 4 / FSR 3.1 | Optional Windows download |
| Rumble | Works as ordinary two-motor rumble |
| Ultrawide (21:9 and wider) | Tested at 3440 × 1440 with the HUD centered. 32:9 remains unverified. |
| Crash effects (fire and smoke) | Work |
| Super Hero Mode, Jukebox | Not fully tested |
| Split screen | Not tested yet |
| **Online play** | **Not available.** The menu shows a notice |
| NVIDIA DLSS | Unavailable |
| Linux x86-64 | [Experimental native build and setup](docs/fusion-linux.md) |
| Steam Deck | Experimental Linux profile. Hardware testing pending. |
| Android ARM64 | [Setup and device requirements](docs/fusion-android.md) |
| macOS | Not built or tested for this fork |

Only the game with its 1.4 update is supported (main program build ID `E76E60EF...`). The first release without the update, and other versions, are refused with a clear message.

## RecompLauncher

The Windows release carries a `recomplauncher.json`, so [RecompLauncher](https://recomplauncher.com/game/fastfusion-recomp) can install the game,
ask for your `.nup`, run the one-time setup and show GPU preference, resolution, filtering, frame rate and stick dead zone. Under RecompLauncher all data goes to its
`recompdata` folder.

For Android, select **Build for Android** on the Windows launcher’s Play screen or under **Settings → Game**. The Android app imports the resulting .fastpack. See the [phone setup guide](docs/fusion-android.md).

The Linux AppImage includes a separate manifest. RecompLauncher extracts the AppImage and runs `AppRun`, which opens the FAST Fusion launcher for setup and play. Your standalone profile stays separate.

For Windows reports, attach the latest `log.txt` from the launcher data folder or the standalone `FAST Fusion` folder. Remove private paths first. Please leave out game files and generated code.

For scripts, the same setup runs without a window:

```
"FAST Fusion.exe" --prepare "--game=<your .nup or extracted folder>"
```

It prints `progress <0..1> <text>` lines and exits with 0 when the game is ready.

## Building from source

See the [native Linux build and AppImage instructions](docs/fusion-linux.md) for Linux. On Windows, use an MSYS2 UCRT64 shell and the LAS Recomp build tools.

1. `powershell -ExecutionPolicy Bypass -File tools\setup_windows.ps1` (MSYS2 with clang, SDL3, FFmpeg, Vulkan, shaderc)
2. `make -j` builds `build/lasrecomp.exe`
3. To package a release, run `make deps-windows` (LGPL FFmpeg), the code generator helper (PyInstaller with Python 3.12 on
   `tools/lasgen.spec`), `tools/fetch_zig.sh`, then `tools/release_fast.sh <version>`

`tools/release_fast.sh` checks that the result holds no game code, no GPL codec libraries and no path of the build
machine. More detail is in [docs/BUILD-windows.md](docs/BUILD-windows.md) and in LAS Recomp's README.

## More screenshots

<details>
<summary>View the original gallery and earlier Windows launcher</summary>

| Auto accelerate indicator | Performance overlay off |
|:---:|:---:|
| ![The canyon at 500 mph](docs/fusion/images/race-canyon-2.jpg) | ![Racing through the canyon in FAST Fusion Recomp](docs/fusion/images/race-canyon-3.jpg) |

| Race HUD in a tunnel | Race HUD in daylight |
|:---:|:---:|
| ![Start of a race in the industrial tunnel](docs/fusion/images/start-tunnel.jpg) | ![Start of a race in the forest](docs/fusion/images/start-forest.jpg) |

| Track textures | Distant terrain |
|:---:|:---:|
| ![Boost pads in the canyon](docs/fusion/images/race-canyon-1.jpg) | ![A banked turn over the canyon](docs/fusion/images/race-canyon-4.jpg) |

| Motion blur | Reflections |
|:---:|:---:|
| ![Speed lines in the tunnel](docs/fusion/images/race-tunnel-1.jpg) | ![An orb ahead in the tunnel](docs/fusion/images/race-tunnel-2.jpg) |

| Emissive lighting | Daylight shadows |
|:---:|:---:|
| ![Phase gates in the tunnel](docs/fusion/images/race-tunnel-3.jpg) | ![Blue boost pad in the forest](docs/fusion/images/race-forest-1.jpg) |

| Foliage detail | Road markings at speed |
|:---:|:---:|
| ![Full speed through the forest](docs/fusion/images/race-forest-2.jpg) | ![Boost arrows in the forest](docs/fusion/images/race-forest-3.jpg) |

| Tree cover | Smoke particles |
|:---:|:---:|
| ![Forest straight](docs/fusion/images/race-forest-4.jpg) | ![Impact with smoke and sparks](docs/fusion/images/crash-smoke.jpg) |

| Fire effects | Impact effects |
|:---:|:---:|
| ![Impact with fire trail](docs/fusion/images/crash-fire.jpg) | ![Crash in the forest](docs/fusion/images/crash-forest.jpg) |

| Game menus | In-game graphics modes |
|:---:|:---:|
| ![Main menu](docs/fusion/images/main-menu.jpg) | ![The game's own Options with Graphics set to Quality](docs/fusion/images/options-graphics.jpg) |

| Vehicle selection | Race start |
|:---:|:---:|
| ![Machine select](docs/fusion/images/machines.jpg) | ![The complete countdown ring above the starting grid](docs/fusion/images/v020-countdown.jpg) |

| Snow-covered terrain | AppImage first launch |
|:---:|:---:|
| ![Restored trackside slopes under the trees on Alpine Trust](docs/fusion/images/v020-alpine.jpg) | ![FAST Fusion asks for an extracted folder on Linux](docs/fusion/images/v020-setup.png) |

### Earlier Windows launcher

These screenshots show the earlier layout. Use the **PC features** section above for the current settings.

| Windows title screen | Game setup |
|:---:|:---:|
| ![Title screen](docs/fusion/images/launcher-title.png) | ![Game (game files, this PC, how to play)](docs/fusion/images/launcher-game.png) |

| Display settings | AMD licence prompt |
|:---:|:---:|
| ![Display (resolution, FSR 4, colour)](docs/fusion/images/launcher-display.png) | ![The AMD FSR 4 licence box](docs/fusion/images/launcher-fsr_licence.png) |

| Controller mapping | General settings |
|:---:|:---:|
| ![Controls (controller picture and button map)](docs/fusion/images/launcher-controls.png) | ![General (sound, folders, cache, game progress)](docs/fusion/images/launcher-general.png) |

</details>

[Open the full gallery on its own page](docs/fusion/gallery.md)

## Credits

- **[LAS Recomp](https://github.com/peiikai/LASRecomp) by Peiikai and its contributors.** The recompiler, the
  runtime, the NVN-to-Vulkan renderer, the shader translator, the in-game menu and the game code builder all come
  from it. This project would not exist without it. Its README, with the full list of contributors and libraries, is
  kept at [docs/LAS-RECOMP-README.md](docs/LAS-RECOMP-README.md).
- **[Shin'en Multimedia](https://www.shinen.com)** made FAST Fusion. If you enjoy it, buy their games.
- **[AMD FidelityFX SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK)** provides FSR 4 and FSR 3.1. The player downloads them from AMD after accepting AMD's licence. The API headers use the MIT licence.
- **[Mesa](https://mesa3d.org)'s NAK compiler**, whose encoder documents the instruction set of the Switch 2's GPU.
- **[Zig](https://ziglang.org)** compiles the game code on your PC under the MIT licence. LLVM, Clang and LLD use Apache 2.0 with LLVM exceptions.
- **[SDL 3](https://libsdl.org)**, **[FFmpeg](https://ffmpeg.org)** (LGPL build), **[Dear ImGui](https://github.com/ocornut/imgui)**,
  **[Vulkan Memory Allocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator)**,
  **[SMAA](https://github.com/iryoku/smaa)**, **[AMD FSR 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR)**,
  **[shaderc](https://github.com/google/shaderc)**, **[Capstone](https://www.capstone-engine.org)**,
  **[Unicorn](https://www.unicorn-engine.org)**, **[PyInstaller](https://pyinstaller.org)**.
- The Switch homebrew community's documentation ([Switchbrew](https://switchbrew.org)).

Full licence texts of everything bundled are in `THIRD-PARTY-NOTICES.txt`.

## Legal

FAST Fusion Recomp is a fan project. It is not affiliated with, endorsed by or sponsored by Shin'en Multimedia or
Nintendo. *FAST Fusion* belongs to Shin'en Multimedia GmbH. No game files, game code, assets or fonts are included.
You must provide your own legally obtained copy of the game. Do not share the game code that is built on your PC.

## License

This project's own code is under the [MIT License](LICENSE), as LAS Recomp's is. Third-party components keep their
own licences. See [NOTICE.md](NOTICE.md) and `THIRD-PARTY-NOTICES.txt`.
