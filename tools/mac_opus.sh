#!/bin/bash
# The Fusion sound service needs the Opus API independently of FFmpeg.
set -euo pipefail
cd "$(dirname "$0")/.."
dest="$PWD/build/deps"
src="$dest/src/opus-1.5.2"
if [ -f "$dest/lib/libopus.a" ] && [ -f "$dest/opus-COPYING" ]; then exit 0; fi
mkdir -p "$dest/src"
curl -fLsS --retry 3 https://downloads.xiph.org/releases/opus/opus-1.5.2.tar.gz -o "$src.tar.gz"
echo "65c1d2f78b9f2fb20082c38cbe47c951ad5839345876e46941612ee87f9a7ce1  $src.tar.gz" | shasum -a 256 -c
tar -xzf "$src.tar.gz" -C "$dest/src"
cmake -S "$src" -B "$src/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$dest" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="${MACOS_MIN:-15.0}" -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DOPUS_BUILD_SHARED_LIBRARY=OFF -DOPUS_BUILD_TESTING=OFF
cmake --build "$src/build" -j "$(sysctl -n hw.ncpu)"
cmake --install "$src/build"
cp "$src/COPYING" "$dest/opus-COPYING"
