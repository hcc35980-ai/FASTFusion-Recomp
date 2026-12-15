#!/usr/bin/env bash
# Package the native Fusion host, tools and dependencies. No player input directories.
# Run from the checkout after building the host, SDL3/FFmpeg and lasgen (docs/fusion-linux.md).
set -euo pipefail
cd "$(dirname "$0")/../.."
[[ $(uname -m) == x86_64 && $(uname -s) == Linux ]]
host=${1:-portable/lasrecomp}
dest=${2:-build/dist}
[[ -x "$host" && -x build/helper/lasgen/lasgen && -x build/zig/zig ]]
mkdir -p "$dest"
stage=$(mktemp -d build/fusion-linux.XXXXXXXX)
app="$stage/FAST-Fusion"
mkdir -p "$app"/{lib,gamelib-src,licenses}
install -m755 "$host" "$app/lasrecomp"
cp -a build/helper/lasgen build/zig "$app/"
cp runtime/{cpu.h,simd.h,simd_fp.h,gamelib.h} tools/gamelib_entry.c runtime/hle/hle_symbols.txt "$app/gamelib-src/"
cp LICENSE THIRD-PARTY-NOTICES.txt docs/fusion-linux.md "$app/"
install -m755 tools/linux/Play-Fusion.sh "$app/Play-Fusion.sh"
# Desktop Mode does not always supply the SteamDeck environment variable.
install -m755 tools/linux/Play-Fusion.sh "$app/Play-Deck.sh"
chmod 644 "$app"/{LICENSE,THIRD-PARTY-NOTICES.txt,fusion-linux.md,gamelib-src/*}
# Leave the loader, Vulkan driver, glibc and C++ runtime to the OS. Fail on
# unexpected transitive dependencies, e.g. a distro build of all FFmpeg codecs.
ldd "$host" > "$stage/needed"
if grep -q 'not found' "$stage/needed"; then cat "$stage/needed" >&2; exit 1; fi
while read -r soname arrow file rest; do
    [[ $arrow == '=>' ]] || continue
    case "$soname" in
        libvulkan.so.*|libc.so.*|libm.so.*|libdl.so.*|libpthread.so.*|libstdc++.so.*|libgcc_s.so.*|librt.so.*) continue ;;
        libSDL3.so.*|libavformat.so.*|libavcodec.so.*|libavutil.so.*|libswscale.so.*|libshaderc*.so.*|libopus.so.*|libzstd.so.*|libz.so.*) ;;
        *) echo "Unexpected dependency $soname. Use the minimal FFmpeg configuration." >&2; exit 1 ;;
    esac
    cp -L "$file" "$app/lib/$soname"
    patchelf --set-rpath '$ORIGIN' "$app/lib/$soname"
    if command -v dpkg-query >/dev/null; then
        pkg=$(dpkg-query -S "$(realpath "$file")" 2>/dev/null | head -1 | cut -d: -f1 || true)
        if [[ -n "$pkg" && -f /usr/share/doc/"$pkg"/copyright ]]; then
            cp -L "/usr/share/doc/$pkg/copyright" "$app/licenses/$pkg.txt"
        fi
    fi
done < "$stage/needed"
strip --strip-debug "$app/lasrecomp"
patchelf --set-rpath '$ORIGIN/lib' "$app/lasrecomp"
ldd -r "$app/lasrecomp" > "$stage/check"
if grep -Eq 'not found|undefined symbol' "$stage/check"; then cat "$stage/check" >&2; exit 1; fi
if find "$app" \( -name 'lasgame*' -o -name 'exefs' -o -name 'romfs' -o -name 'save.bin' -o -name 'generated' \) -print -quit | grep -q .; then
    echo "Unexpected game files in package" >&2; exit 1
fi
out="$dest/FAST-Fusion-Linux-x86_64.tar.gz"
tar --owner=0 --group=0 -C "$stage" -czf "$out" FAST-Fusion
sha256sum "$out"
echo "Staged at $app"
