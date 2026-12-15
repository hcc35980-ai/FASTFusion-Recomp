<p align="center">
  <img src="docs/fusion/icon.png" width="128" alt="FAST Fusion Recomp icon">
</p>

<h1 align="center">FAST Fusion Recomp</h1>

<p align="center">
  <b>FAST Fusion for Windows, with an experimental native Linux build.</b><br>
  A static recompilation. Bring your own copy of FAST Fusion 1.4.
</p>

<p align="center">
  <a href="https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/latest"><b>Download for Windows</b></a> · <a href="docs/fusion-linux.md">Linux preview and Steam Deck setup</a>
</p>

<p align="center">
  <a href="https://recomplauncher.com/game/fastfusion-recomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

![Racing through the canyon in FAST Fusion Recomp](docs/fusion/images/race-canyon-3.jpg)

> [!IMPORTANT]
> **Unofficial fan project.** Not affiliated with Shin'en Multimedia or Nintendo. **No game files and no game code
> are included**, in this repository or in the downloads. You need your own legally obtained copy of FAST Fusion
> with its 1.4 update. See [NOTICE.md](NOTICE.md).

## What's new in v0.2.0

- **High-refresh displays.** Open **Settings > Display > Frame rate** or press **F1** or **Esc** in a race. Choose **Display refresh** to generate extra frames above 60 Hz, or set a cap of 30, 40, 45, 50 or 60 FPS. The simulation targets 60 updates per second. Generated frames can show artifacts, and very slow hardware can still fall behind.
- **Track fixes.** Restored missing slopes under the trees on Alpine Trust, reduced the moving shadow grid on Guriin Paaku and fitted the 3, 2, 1 countdown inside the start sign.
- **Matching settings.** Both menus group picture settings, effects and controls under the same names. Adjust motion blur, vignette and chromatic aberration independently. A graphics mode change applies the next time you select Play in the launcher.
- **Linux preview.** Try the [native x86-64 build](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/tag/v0.2.0-linux-preview.1) with your own extracted 1.4 folder. The [Steam Deck guide](docs/fusion-linux.md) covers Desktop Mode setup. Testing on a physical Deck is still needed.

All 15 Time Attack tracks reached the finish during Windows development testing on a Radeon RX 9070 XT. Championship with opponents also reached the standings on Tempesta on that PC.

> [!WARNING]
> **Tempesta on NVIDIA.** Some players report collisions at the start of races with opponents. [Issue #17](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues/17) remains open. If it happens, please include the game mode, ship, graphics settings, driver version and a log captured just after the problem. Remove private paths before posting.
>
> **Other known issues.** We saw [one intermittent title-screen crash](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues/23) during testing. A standings transition can miss some effects. We are also investigating [brightness on SDR displays](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues/11) and [first-time setup through Proton](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues/16).

> [!NOTE]
> This project builds on [LAS Recomp](https://github.com/peiikai/LASRecomp) by Peiikai. Both projects use AI-assisted development.

## Key features

**Picture**
- **Graphics modes.** In the launcher, Quality balances detail and speed, Pure prioritizes detail and Performance reduces GPU load.
- **AMD FSR 4 on Windows.** SETTINGS > DISPLAY > **Get FSR 4** shows AMD's licence; accept it and the program
  downloads AMD's signed FSR files, checks them and uses them from the next race. **FSR 4** runs on Radeon RX 9000
  cards, **FSR 3.1** on every other graphics card (NVIDIA and Intel too). It replaces the Switch 2's DLSS with the
  same inputs the game made for it: a steady, sharp image without shimmer.
- **Up to 4K, never above it.** The 3D image follows the resolution you choose. Choose 2x on a 1440p monitor for a
  supersampled 4K image.
- **Ultrawide screens (21:9, 32:9).** On a screen wider than 16:9 the race fills the whole width with a wider view,
  and the HUD and menus keep their normal shape in the middle. Choose **Settings > Display > Aspect ratio** for
  Fill screen (default) or Original 16:9.
- **Frame rate** is in Display on the launcher and in the in-game settings. Choose 30, 40, 45, 50 or 60 FPS. Display refresh generates extra images on faster screens when the GPU has time. Fusion targets 60 updates a second. Ultra Quality normally draws every other update.
- **Colour profiles** (Default, Vivid, Racing, Realistic, Cinematic) with brightness, gamma and saturation sliders,
  SMAA anti-aliasing, motion blur on or off, and a performance overlay.

**Playing**
- **Xbox, PlayStation and Switch controllers** with rumble, plus keyboard controls; every key and button can be
  changed, with a picture of your controller showing what each button does.
- **Auto accelerate** under Controls. Semi holds the throttle after three seconds. Full accelerates throughout the race. You still steer.
- **Unlock everything** and **Add 1 million coins** buttons (SETTINGS > GENERAL), for when you just want to race.
- **An in-game menu** (F1 or Esc) for settings while you play.

**Setup and updates**
- **One program:** a title screen with PLAY, SETTINGS and QUIT that also sets the game up the first time.
- **Self-repairing game files.** If unpacking was interrupted, files went missing, or an update changed how the
  game is unpacked, the program notices and unpacks your `.nup` again by itself.
- **Built-in updater**, and support for [RecompLauncher](https://recomplauncher.com/game/fastfusion-recomp).
- **Plain-language crash screen** that says what went wrong (missing files, out of graphics memory, ...).
- **Portable Windows build.** Standalone settings and saves stay beside the program.

## Settings in v0.2.0

Open settings in a race with **F1** or **Esc**. On a controller, press **View + Menu** or **Minus + Plus** together.

| In-game display settings | PC graphics settings |
|:---:|:---:|
| ![In-game display settings](docs/fusion/images/v020-overlay.png) | ![PC graphics settings](docs/fusion/images/v020-display.png) |
| Press **F1** or **Esc** during a race. Choose **Display refresh** for generated frames above 60 Hz. | Set a frame cap, pick an aspect ratio and adjust motion blur, vignette and colour. |

| Controller and keyboard | Audio and shader cache |
|:---:|:---:|
| ![Controller and keyboard](docs/fusion/images/v020-controls.png) | ![Audio and shader cache](docs/fusion/images/v020-general.png) |
| Remap buttons, adjust vibration or turn on auto acceleration. You still steer. | Adjust audio, open the data folder and manage shader preloading. |

## On the track

| Choose a Time Attack track | Choose your machine |
|:---:|:---:|
| ![Choose a Time Attack track](docs/fusion/images/track-select.jpg) | ![Choose your machine](docs/fusion/images/machines.jpg) |
| Pick from 15 courses and compare your best time with the track record. | Compare top speed, boost and acceleration before you race. |

| Tunnel starting grid | Forest starting grid |
|:---:|:---:|
| ![Tunnel starting grid](docs/fusion/images/start-tunnel.jpg) | ![Forest starting grid](docs/fusion/images/start-forest.jpg) |
| Check your lap and race clock in the upper left. | Use the course map in the lower right to plan the next turn. |

| Canyon boost pads | High-speed banking |
|:---:|:---:|
| ![Canyon boost pads](docs/fusion/images/race-canyon-1.jpg) | ![High-speed banking](docs/fusion/images/race-canyon-4.jpg) |
| Press **L** on the keyboard to switch phase and match the blue pad. | Lean through tight bends with **1** and **3** on the keyboard. |

[More racing screenshots](docs/fusion/gallery.md) · [Windows setup](#quick-start-on-windows) · [Linux and Steam Deck setup](docs/fusion-linux.md)

## Quick start on Windows

For the native Linux preview, follow the [Linux and Steam Deck guide](docs/fusion-linux.md).

1. **Download** `FASTFusion-v<version>-Windows-x64.zip` from the
   [Releases page](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/latest) and unpack it anywhere.
   No installer, no administrator rights.
2. **Start `FAST Fusion.exe`.** It is the only program: title screen, setup and game.
3. **Select game file:** your own FAST Fusion with its 1.4 update as a decrypted `.nup` (one that holds the base game and the update works), or **Select folder** for a folder that
   already holds the extracted game (`exefs` and `romfs`). No keys are needed.
4. **The second step runs by itself.** It unpacks the game and rebuilds its program for your PC, with a progress
   bar. It takes a few minutes, only once.
5. **Press PLAY.** For the best picture, open SETTINGS > DISPLAY and press **Get FSR 4** once.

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
| Disk | About 5 GB: the release, the unpacked game and the built game code |
| Game | Your own copy of FAST Fusion with its 1.4 update (title ID `040041E0212AE000`), as a decrypted `.nup` |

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
| In-game menu | Minus + Plus | F1 or Esc |

Every key and button can be changed under SETTINGS > CONTROLS.

## What works

| Feature | State |
|---|---|
| Boot, menus, the game's Options | Works |
| Championship and Time Attack races | Selectable frame rate, with a known Tempesta issue on NVIDIA |
| Machine select, Fusion Shop purchases with coins | Work |
| Saves | Work |
| AMD FSR 4 / FSR 3.1 | Optional Windows download |
| Rumble | Works as ordinary two-motor rumble |
| Ultrawide (21:9 and wider) | Works: wider view, HUD kept 16:9 (32:9 not tested yet) |
| Crash effects (fire and smoke) | Work |
| Super Hero Mode, Jukebox | Not fully tested |
| Split screen | Not tested yet |
| **Online play** | **Not available.** The menu shows a notice |
| NVIDIA DLSS | Not planned for now: FSR covers every graphics card |
| Linux x86-64 | [Experimental native build and setup](docs/fusion-linux.md) |
| Steam Deck | Experimental Linux profile. Hardware testing pending. |
| macOS, Android | Not built or tested for this fork |

Only the game with its 1.4 update is supported (main program build ID `E76E60EF...`). The first release without the update, and other versions, are refused with a clear message.

## RecompLauncher

The Windows release carries a `recomplauncher.json`, so [RecompLauncher](https://recomplauncher.com/game/fastfusion-recomp) can install the game,
ask for your `.nup`, run the one-time setup and show frame rate, graphics, effects, auto accelerate and other settings. Under RecompLauncher all data goes to its
`recompdata` folder.

For Windows reports, attach the latest `log.txt` from the launcher data folder or the standalone `FAST Fusion` folder. Remove private paths first. Please leave out game files and generated code.

For scripts, the same setup runs without a window:

```
"FAST Fusion.exe" --prepare "--game=<your .nup or extracted folder>"
```

It prints `progress <0..1> <text>` lines and exits with 0 when the game is ready.

## Building from source

The build is LAS Recomp's, in an MSYS2 UCRT64 shell on Windows. In short:

1. `powershell -ExecutionPolicy Bypass -File tools\setup_windows.ps1` (MSYS2 with clang, SDL3, FFmpeg, Vulkan, shaderc)
2. `make -j` builds `build/lasrecomp.exe`
3. For a release: `make deps-windows` (LGPL FFmpeg), the code generator helper (PyInstaller with Python 3.12 on
   `tools/lasgen.spec`), `tools/fetch_zig.sh`, then `tools/release_fast.sh <version>`

`tools/release_fast.sh` checks that the result holds no game code, no GPL codec libraries and no path of the build
machine. More detail is in [docs/BUILD-windows.md](docs/BUILD-windows.md) and in LAS Recomp's README.

## Credits

- **[LAS Recomp](https://github.com/peiikai/LASRecomp) by Peiikai and its contributors.** The recompiler, the
  runtime, the NVN-to-Vulkan renderer, the shader translator, the in-game menu and the game code builder all come
  from it. This project would not exist without it. Its README, with the full list of contributors and libraries, is
  kept at [docs/LAS-RECOMP-README.md](docs/LAS-RECOMP-README.md).
- **[Shin'en Multimedia](https://www.shinen.com)** made FAST Fusion. If you enjoy it, buy their games.
- **[AMD FidelityFX SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK)**: FSR 4 and FSR 3.1, downloaded
  from AMD by the player after accepting AMD's licence (never bundled); its API headers are MIT.
- **[Mesa](https://mesa3d.org)'s NAK compiler**, whose encoder documents the instruction set of the Switch 2's GPU.
- **[Zig](https://ziglang.org)** compiles the game code on your PC (MIT; LLVM, Clang and LLD under Apache 2.0 with
  LLVM exceptions).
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
own licences: see [NOTICE.md](NOTICE.md) and `THIRD-PARTY-NOTICES.txt`.
