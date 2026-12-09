#!/bin/bash
# Places a runnable FAST Fusion Recomp beside the game files:
#   <game folder>/FAST Fusion.exe            the one program: title screen, settings, game (tools/fast_launcher_stub/stub.c)
#   <game folder>/FAST Fusion/        lasrecomp.exe, the game code, the libraries it needs, settings, saves, cache
#   (the game files are chosen on the start screen: an .nsp, or a folder with exefs and romfs)
# usage (MSYS2 UCRT64 shell, after make): tools/package_fast.sh "<game folder>"
set -e
cd "$(dirname "$0")/.."
G="${1:?game folder}"
A="$G/FAST Fusion"
mkdir -p "$A"
cp -u build/lasrecomp.exe build/lasgame.dll build/lasgame.dll.id "$A/"
# hactool (unpacks an .nsp picked on the start screen with the player's own keys): beside the program
[ ! -f "$G/tools/hactool/hactool.exe" ] || cp -u "$G/tools/hactool/hactool.exe" "$A/"
ldd build/lasrecomp.exe | awk '/ucrt64/ && !/vulkan-1/ {print $3}' | sort -u | xargs -I{} cp -u {} "$A/"
cp -u third_party/fonts/Baloo2/Baloo2-SemiBold.ttf third_party/fonts/DejaVu/DejaVuSans.ttf third_party/fonts/DejaVu/DejaVuSans-Bold.ttf "$A/" 2>/dev/null || true
# settings, saves and the shader cache of the development build, the first time only
for d in larecomp.ini save cache; do [ -e "$A/$d" ] || [ ! -e "build/$d" ] || cp -R "build/$d" "$A/$d"; done
# the icon: the game's own picture from the player's dump (control/icon_*.dat, a 256x256 JPEG), corners rounded -
# icon.png beside the program (the window's and the taskbar's: rt_window_icon) and inside "FAST Fusion.exe"
RES=""
ICON="$G/extracted/control/icon_AmericanEnglish.dat"
if [ -f "$ICON" ] && command -v ffmpeg >/dev/null && command -v windres >/dev/null; then
    T="$(mktemp -d)"
    R=180  # (corner radius at 1024)
    ffmpeg -loglevel error -y -f image2 -i "$ICON" -vf "scale=1024:1024:flags=lanczos,format=rgba,geq=r='r(X,Y)':g='g(X,Y)':b='b(X,Y)':a='if(gt(abs(X-511.5),511.5-$R)*gt(abs(Y-511.5),511.5-$R),if(lte(hypot(abs(X-511.5)-(511.5-$R),abs(Y-511.5)-(511.5-$R)),$R),255,0),255)',scale=256:256:flags=lanczos" -frames:v 1 "$T/256.png"
    for n in 64 48 32 24 16; do ffmpeg -loglevel error -y -i "$T/256.png" -vf "scale=$n:$n:flags=lanczos" -frames:v 1 "$T/$n.png"; done
    cp "$T/256.png" "$A/icon.png"
    python tools/fast_launcher_stub/mkico.py "$T/icon.ico" "$T/256.png" "$T/64.png" "$T/48.png" "$T/32.png" "$T/24.png" "$T/16.png"
    (cd "$T" && echo '1 ICON "icon.ico"' > icon.rc && windres icon.rc -O coff -o icon.res)
    RES="$T/icon.res"
fi
# two programs: the game itself (with the settings saved on the start screen), and the start screen
clang -O2 -municode -mwindows -static -o "$G/FAST Fusion.exe" tools/fast_launcher_stub/stub.c $RES
rm -f "$G/FAST Fusion Launcher.exe"  # (before v0.2.0 the title screen was a second program)
echo "$G/FAST Fusion.exe"
