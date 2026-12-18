#!/usr/bin/env bash
# Wrap a verified native Fusion portable build. The AppImage and extracted
# AppRun both open the Fusion launcher, including on an existing profile.
set -euo pipefail
cd "$(dirname "$0")/../.."
archive=${1:?path to a FAST-Fusion-Linux-x86_64.tar.gz built by fusion-portable.sh}
out=${2:-build/dist/FASTFusion-x86_64.AppImage}
[[ $(uname -m) = x86_64 && $(uname -s) = Linux && -f "$archive" && ! -e "$out" ]]
mkdir -p build/linux/src "$(dirname "$out")"
tools=build/linux/src
fetch() {
    local file="$tools/$1" url=$2 sha=$3
    [[ -e "$file" ]] || curl --fail --location --retry 2 --output "$file" "$url"
    echo "$sha  $file" | sha256sum --check
}
fetch appimagetool-x86_64.AppImage https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
    ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
fetch runtime-x86_64 https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
    2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
chmod +x "$tools/appimagetool-x86_64.AppImage"
app=$(mktemp -d build/Fusion.AppDir.XXXXXXXX)
mkdir -p "$app/usr/lib"
tar -xzf "$archive" --no-same-owner -C "$app/usr/lib"
host="$app/usr/lib/FAST-Fusion"
test -x "$host/lasrecomp" && test -x "$host/zig/zig" && test -x "$host/lasgen/lasgen" || exit 1
if find "$host" \( -name 'lasgame*' -o -name 'exefs' -o -name 'romfs' -o -name 'save.bin' -o -name 'generated' \) -print -quit | grep -q .; then exit 1; fi
install -m755 tools/linux/Fusion.AppRun "$app/AppRun"
install -m644 docs/fusion/icon.png "$app/fastfusion.png"
install -m644 docs/fusion/icon.png "$host/icon.png"
printf '%s\n' "${FUSION_VERSION:-v0.2.0 preview 2}" > "$host/version.txt"
install -m644 docs/fusion-linux.md "$host/fusion-linux.md"
install -m644 THIRD-PARTY-NOTICES.txt "$app/"
cat > "$app/fastfusion.desktop" <<'DESKTOP'
[Desktop Entry]
Name=FAST Fusion Recomp
Comment=Open FAST Fusion setup and settings
Exec=AppRun
Icon=fastfusion
Type=Application
Categories=Game;SportsGame;
Terminal=false
DESKTOP
# No external input wizard or headless prepare step. Keep the same settings
# and backup keys on both systems. RecompLauncher extracts and runs AppRun.
python3 - "$app/recomplauncher.json" <<'PY'
import json, pathlib, sys
cfg = json.loads(pathlib.Path("recomplauncher.json").read_text(encoding="utf-8"))
cfg.pop("inputs", None)
cfg.pop("prepare", None)
cfg["start"] = {"program": ["FASTFusion.AppImage"]}
cfg["folders"].pop("game", None)
rates = next(i for i, item in enumerate(cfg["settings"]) if item["id"] == "frame_rate")
cfg["settings"].insert(rates + 1, {
    "id": "presentation", "label": "Presentation", "group": "Display",
    "help": "Frame generation requests FIFO. Immediate can cause tearing.",
    "choices": [{"label": label, "set": {"fusion_present": value}} for label, value in
                [("Auto", "auto"), ("FIFO (VSync)", "fifo"), ("Mailbox", "mailbox"), ("Immediate", "immediate")]],
    "defaults": {"fusion_present": "auto"}
})
pathlib.Path(sys.argv[1]).write_text(json.dumps(cfg, indent=2) + "\n", encoding="utf-8")
PY
APPIMAGE_EXTRACT_AND_RUN=1 ARCH=x86_64 "$tools/appimagetool-x86_64.AppImage" --no-appstream \
    --runtime-file "$tools/runtime-x86_64" "$app" "$out"
sha256sum "$out"
