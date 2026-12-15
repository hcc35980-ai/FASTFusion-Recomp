#!/bin/bash
# The Windows release of FAST Fusion Recomp: a zip anyone can unpack and run. It holds NO game code and no game files -
# the start screen builds the game code on the player's PC from their own dump (runtime/gamebuild.c).
#   <out>/v<version>/FASTFusion-v<version>-Windows-x64.zip   (top folder FASTFusion/)
#   <out>/v<version>/FASTFusion/                             the same, unpacked (to try it)
#   <out>/v<version>/SHA256SUMS.txt
# Inside: "FAST Fusion.exe" (the one program: title screen, setup, game), recomplauncher.json, README, LICENSE, and
# the "FAST Fusion" folder, with no folders in it: lasrecomp.exe, its DLLs (LGPL FFmpeg), hactool.exe (unpacks an .nsp
# with the player's own keys), fonts, the notices, and builder.zip - lasgen/ (the code generator), zig/ (the
# compiler), gamelib-src/, lasrecomp.dll.a - which the game code build unpacks beside it and removes after
# (runtime/gamebuild.c, user 2026-12-08: a tight folder).
# Needs (once): make deps-windows, the lasgen helper (build/helper/lasgen), tools/fetch_zig.sh, hactool built in
# build/hactool-src/src. usage (MSYS2 UCRT64 shell): tools/release_fast.sh <version> [out folder]
set -euo pipefail
cd "$(dirname "$0")/.."
V="${1:?version, e.g. 0.1.0}"
OUT="${2:-/d/FASTFusion-Recomp-Releases}/v$V"
WIN_B=build/win-release
NAME=FASTFusion
D="$OUT/$NAME"
A="$D/FAST Fusion"
[ -f build/deps-win/lib/libavcodec.dll.a ] || { echo "make deps-windows first (LGPL FFmpeg)"; exit 1; }
[ -d build/helper/lasgen ] || { echo "the lasgen helper is missing (PyInstaller, tools/lasgen.spec)"; exit 1; }
[ -x build/zig/zig.exe ] || { echo "tools/fetch_zig.sh first (the compiler)"; exit 1; }
[ -x build/hactool-src/src/hactool.exe ] || { echo "build hactool first (build/hactool-src/src)"; exit 1; }

make -j"$(nproc)" B=$WIN_B DEPS=build/deps-win RELEASE=1 PATHMAP= $WIN_B/lasrecomp.exe
! nm $WIN_B/lasrecomp.exe | grep ' f_70' >/dev/null  # (no game code inside)
rm -rf "$OUT"
K="$OUT/builder"  # (what goes into builder.zip)
mkdir -p "$A" "$K/gamelib-src"
cp $WIN_B/lasrecomp.exe "$A/"
cp $WIN_B/lasrecomp.dll.a "$K/"
ANDROID_FLAGS="$(make -s print-android-flags)" tools/zig_slim.sh $(make -s print-genflags)  # (zig with its runtime built ahead of time; + the phone's headers)
cp -R build/helper/lasgen "$K/"
cp -R build/zig-slim "$K/zig"
cp runtime/cpu.h runtime/simd.h runtime/simd_fp.h runtime/gamelib.h tools/gamelib_entry.c runtime/hle/hle_symbols.txt "$K/gamelib-src/"
# (zig's prebuilt runtime libraries name their objects by the path they were built at: blanked, same length)
find "$K/zig/rt" -type f -name "*.lib" -exec "${GEN_PY:-build/gen-venv/Scripts/python.exe}" -I tools/blank_paths.py "$(cygpath -w "$PWD")" {} +
(cd "$K" && zip -qr -9 "$A/builder.zip" zig lasgen gamelib-src lasrecomp.dll.a)
rm -rf "$K"
cp build/hactool-src/src/hactool.exe "$A/"
cp docs/fusion/icon.png "$A/icon.png"
cp third_party/fonts/Baloo2/Baloo2-SemiBold.ttf third_party/fonts/DejaVu/DejaVuSans.ttf third_party/fonts/DejaVu/DejaVuSans-Bold.ttf "$A/"
PATH="$PWD/build/deps-win/bin:$PATH" ldd $WIN_B/lasrecomp.exe | sed -n 's/.*=> \(.*\) (0x.*/\1/p' | grep -E 'ucrt64|deps-win' | grep -v vulkan-1 | sort -u | while IFS= read -r f; do cp -u "$f" "$A/"; done
! ls "$A" | grep -iE 'x264|x265|xvid|postproc'  # (no GPL codec libraries in the release)
! ls "$A" | grep -iE '^lasgame'                 # (no game code)
# the two programs, with the project's own icon
T="$(mktemp -d)"
cp docs/fusion/icon.ico "$T/icon.ico"
(cd "$T" && echo '1 ICON "icon.ico"' > icon.rc && windres icon.rc -O coff -o icon.res)
clang -O2 -municode -mwindows -static -o "$D/FAST Fusion.exe" tools/fast_launcher_stub/stub.c "$T/icon.res"
echo "v$V" > "$A/version.txt"
rm -rf "$T"
cp README.md LICENSE recomplauncher.json "$D/"
cp NOTICE.md THIRD-PARTY-NOTICES.txt "$A/"
! find "$A" -mindepth 1 -type d | grep .  # (no folders inside "FAST Fusion")
# no game code and no vendor libraries (AMD's FSR files are downloaded by the player, never shipped)
if find "$D" -iname 'lasgame*' -o -iname 'amd_fidelityfx*' -o -iname 'nvngx*' -o -iname '*.nup' -o -iname '*.keys' | grep .; then echo "game code or a vendor library in the release"; exit 1; fi
# no path of this machine inside
h=$(cygpath -m "${USERPROFILE:-$HOME}")
if unzip -p "$A/builder.zip" | grep -qaiF -e "$(cygpath -m "$PWD")" -e "$(cygpath -w "$PWD")" -e "$h" -e "$(cygpath -w "$h")"; then echo "a path of this machine in builder.zip"; exit 1; fi
if grep -rlaiF -e "$(cygpath -m "$PWD")" -e "$(cygpath -w "$PWD")" -e "$h" -e "$(cygpath -w "$h")" "$D"; then echo "a path of this machine in the release"; exit 1; fi
(cd "$OUT" && { if command -v zip >/dev/null; then zip -qr "$NAME-v$V-Windows-x64.zip" "$NAME"; else /c/Windows/System32/tar.exe -a -cf "$NAME-v$V-Windows-x64.zip" "$NAME"; fi; } && sha256sum "$NAME-v$V-Windows-x64.zip" > SHA256SUMS.txt)
du -sh "$D" "$OUT/$NAME-v$V-Windows-x64.zip"
