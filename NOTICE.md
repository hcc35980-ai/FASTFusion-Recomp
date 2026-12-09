# Notice

**FAST Fusion Recomp is an unofficial fan project.** It is not affiliated with, endorsed by or sponsored by
Shin'en Multimedia or Nintendo. *FAST Fusion* is a game by Shin'en Multimedia GmbH. *Nintendo Switch* is a trademark of
Nintendo. All other trademarks belong to their owners.

## What is and is not in this project

- **No game files.** No ROM, no game package, no extracted assets, no keys, no game fonts, no game art: not in this repository
  and not in the release downloads.
- **No game code.** The release holds only the recompiler and the runtime. The game's program is rebuilt on your own
  PC, from your own dump, the first time you set the game up. That rebuilt code stays on your PC and must not be
  shared.
- **You need your own copy.** A legally obtained copy of FAST Fusion 1.0.0 (title ID `040041E0212AE000`), made from a
  game you own.
- The screenshots in this repository show the game running through this project and are used to document it. The
  game's content in them belongs to Shin'en Multimedia.

If you are a rights holder and have a concern about this project, please open an issue on the repository.

## Where the code comes from

FAST Fusion Recomp is a fork of **[LAS Recomp](https://github.com/peiikai/LASRecomp)** by Peiikai (MIT License), a static
recompiler and runtime for Nintendo Switch games. The recompiler, the NVN-to-Vulkan renderer, the kernel and service
emulation, the shader translator, the in-game menu and the game code builder are LAS Recomp's work. This fork adds
what FAST Fusion needs on top of it. LAS Recomp's own README, with its full credits, is kept at
[docs/LAS-RECOMP-README.md](docs/LAS-RECOMP-README.md).

## Licences

- This project's own code: [MIT License](LICENSE), as LAS Recomp's.
- Bundled third-party components keep their own licences. The full texts ship with every release in
  `THIRD-PARTY-NOTICES.txt` (sources in [`licenses/`](licenses)). In the Windows release these are: SDL 3 (zlib),
  FFmpeg 9.0.2 in its LGPL configuration (LGPL 2.1+, linked dynamically), Dear ImGui (MIT), Vulkan Memory Allocator
  (MIT), SMAA (MIT), AMD FSR 1 (MIT), shaderc with glslang and SPIRV-Tools (Apache 2.0), the Zig compiler (MIT; LLVM,
  Clang and LLD under Apache 2.0 with LLVM exceptions), the code generator helper packed by PyInstaller with CPython
  (PSF), Capstone (BSD), Unicorn (GPL 2.0, a separate helper program) and python-lz4 (BSD), hactool 1.4.0 by SciresM
  (ISC, with mbed TLS under Apache 2.0, a separate program), the Baloo 2 font (SIL OFL 1.1), the DejaVu fonts
  (Bitstream Vera / DejaVu licence), and the MinGW-w64 / GCC / libc++ runtime libraries.

## AI disclosure

Like LAS Recomp, this fork was written almost entirely with an AI coding assistant (Anthropic's Claude, through
Claude Code), directed and tested by a human. Run it at your own discretion.
