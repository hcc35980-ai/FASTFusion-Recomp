<p align="center">
  <img src="docs/fusion/icon.png" width="128" alt="FAST Fusion Recomp icon">
</p>

<h1 align="center">FAST Fusion Recomp</h1>

<p align="center">
  <b>FAST Fusion (Nintendo Switch 2, 2025), running as a native Windows program.</b><br>
  A static recompilation, not an emulator. Bring your own copy of the game.
</p>

<p align="center">
  <a href="https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/latest"><b>Download the latest release</b></a>
</p>

<p align="center">
  <a href="https://recomplauncher.com/game/fastfusion-recomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

![Racing through the canyon in FAST Fusion Recomp](docs/fusion/images/race-canyon-3.jpg)

> [!IMPORTANT]
> **Unofficial fan project.** Not affiliated with Shin'en Multimedia or Nintendo. **No game files and no game code
> are included**, in this repository or in the downloads. You need your own legally obtained copy of FAST Fusion
> with its 1.4 update. See [NOTICE.md](NOTICE.md).

> [!NOTE]
> **Made almost entirely with AI.** This is a fork of [LAS Recomp](https://github.com/peiikai/LASRecomp) by Peiikai.
> Both the original and this fork were written with Anthropic's Claude (Claude Code), directed and tested by a human.
> Run it at your own discretion.

> [!WARNING]
> **Built and tested on one PC with an AMD Radeon RX 9070 XT.** It hasn't been tested on NVIDIA or Intel graphics
> cards yet. **Testers with other hardware are very welcome.** If it crashes or looks wrong, please
> [open an issue](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues) and attach `log.txt` from the game folder.

## Key features

**Picture**
- **The game's own graphics modes, on your PC.** Performance, Balanced, Quality and Ultra Quality (Options >
  Graphics in the game) work as on the console, scaled to your monitor. New saves start on **Quality**.
- **AMD FSR 4 in one click.** SETTINGS > DISPLAY > **Get FSR 4** shows AMD's licence; accept it and the program
  downloads AMD's signed FSR files, checks them and uses them from the next race. **FSR 4** runs on Radeon RX 9000
  cards, **FSR 3.1** on every other graphics card (NVIDIA and Intel too). It replaces the Switch 2's DLSS with the
  same inputs the game made for it: a steady, sharp image without shimmer.
- **Up to 4K, never above it.** The 3D image follows the resolution you choose. Choose 2x on a 1440p monitor for a
  supersampled 4K image.
- **Ultrawide screens (21:9, 32:9).** On a screen wider than 16:9 the race fills the whole width with a wider view,
  and the HUD and menus keep their normal shape in the middle. SETTINGS > DISPLAY > Advanced > **Wide screens**:
  Fill the screen (default) or 16:9 with bars.
- **60 fps** in every mode except Ultra Quality, which is the game's own 30 fps mode.
- **Colour profiles** (Default, Vivid, Racing, Realistic, Cinematic) with brightness, gamma and saturation sliders,
  SMAA anti-aliasing, motion blur on or off, and a performance overlay.

**Playing**
- **Xbox, PlayStation and Switch controllers** with rumble, plus keyboard controls; every key and button can be
  changed, with a picture of your controller showing what each button does.
- **Auto accelerate** (Off, Semi, Full).
- **Unlock everything** and **Add 1 million coins** buttons (SETTINGS > GENERAL), for when you just want to race.
- **An in-game menu** (F1 or Esc) for settings while you play.

**Setup and updates**
- **One program:** a title screen with PLAY, SETTINGS and QUIT that also sets the game up the first time.
- **Self-repairing game files.** If unpacking was interrupted, files went missing, or an update changed how the
  game is unpacked, the program notices and unpacks your `.nup` again by itself.
- **Built-in updater**, and support for [RecompLauncher](https://recomplauncher.com/game/fastfusion-recomp).
- **Plain-language crash screen** that says what went wrong (missing files, out of graphics memory, ...).
- **Portable:** everything stays in the folder next to the program.

## In the game

| | |
|---|---|
| ![Start of a race in the industrial tunnel](docs/fusion/images/start-tunnel.jpg) | ![Start of a race in the forest](docs/fusion/images/start-forest.jpg) |
| ![Boost pads in the canyon](docs/fusion/images/race-canyon-1.jpg) | ![The canyon at 500 mph](docs/fusion/images/race-canyon-2.jpg) |
| ![A banked turn over the canyon](docs/fusion/images/race-canyon-4.jpg) | ![Speed lines in the tunnel](docs/fusion/images/race-tunnel-1.jpg) |
| ![An orb ahead in the tunnel](docs/fusion/images/race-tunnel-2.jpg) | ![Phase gates in the tunnel](docs/fusion/images/race-tunnel-3.jpg) |
| ![Blue boost pad in the forest](docs/fusion/images/race-forest-1.jpg) | ![Full speed through the forest](docs/fusion/images/race-forest-2.jpg) |
| ![Boost arrows in the forest](docs/fusion/images/race-forest-3.jpg) | ![Forest straight](docs/fusion/images/race-forest-4.jpg) |
| ![Crash: smoke and sparks](docs/fusion/images/crash-smoke.jpg) | ![Crash: fire trail](docs/fusion/images/crash-fire.jpg) |
| ![Crash in the forest](docs/fusion/images/crash-forest.jpg) | ![Main menu](docs/fusion/images/main-menu.jpg) |
| ![Track select](docs/fusion/images/track-select.jpg) | ![Machine select](docs/fusion/images/machines.jpg) |
| ![The game's own Options: Graphics set to Quality](docs/fusion/images/options-graphics.jpg) | |

## The launcher and settings

![Title screen](docs/fusion/images/launcher-title.png)

| | |
|---|---|
| ![Settings: Game (game files, this PC, how to play)](docs/fusion/images/launcher-game.png) | ![Settings: Display (resolution, FSR 4, colour)](docs/fusion/images/launcher-display.png) |
| ![Settings: Controls (controller picture and button map)](docs/fusion/images/launcher-controls.png) | ![Settings: General (sound, folders, cache, game progress)](docs/fusion/images/launcher-general.png) |

**Get FSR 4:** AMD's licence is shown in full before anything is downloaded.

![The AMD FSR 4 licence box](docs/fusion/images/launcher-fsr_licence.png)

## Quick start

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
| In-game menu | | F1 or Esc |

Every key and button can be changed under SETTINGS > CONTROLS.

## What works

| Feature | State |
|---|---|
| Boot, menus, the game's Options | Works |
| Championship and Time Attack races | Work, 60 fps (Ultra Quality: 30 fps, as on the console) |
| Machine select, Fusion Shop purchases with coins | Work |
| Saves | Work |
| AMD FSR 4 / FSR 3.1 | Work (one-click download) |
| Rumble | Works as ordinary two-motor rumble |
| Ultrawide (21:9 and wider) | Works: wider view, HUD kept 16:9 (32:9 not tested yet) |
| Crash effects (fire and smoke) | Work |
| Super Hero Mode, Jukebox | Not fully tested |
| Split screen | Not tested yet |
| **Online play** | **Not available.** The menu shows a notice |
| NVIDIA DLSS | Not planned for now: FSR covers every graphics card |
| Linux, macOS, Steam Deck, Android | Not built or tested for this fork |

Only the game with its 1.4 update is supported (main program build ID `E76E60EF...`). The first release without the update, and other versions, are refused with a clear message.

## RecompLauncher

The release carries a `recomplauncher.json`, so [RecompLauncher](https://recomplauncher.com/game/fastfusion-recomp) can install the game,
ask for your `.nup`, run the one-time setup and show the main settings. Under RecompLauncher all data goes to its
`recompdata` folder.

> [!NOTE]
> **This is an early build, tested on one PC.** If something doesn't work for you, please
> [report it on GitHub](https://github.com/hcc35980-ai/FASTFusion-Recomp/issues) with `log.txt` instead of leaving a
> low rating. A report is how problems on other hardware get found and fixed.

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
