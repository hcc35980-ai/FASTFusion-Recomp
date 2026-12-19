#!/bin/bash
# Run from the extracted test folder. Nothing is sent to a server.
set -eu
umask 077
cd "$(dirname "$0")"
export LC_ALL=C
summarize() {
    awk '
    /\[race\] HUD [01] (on|off) at frame/ {
        hud[$3] = ($4=="on")
        if (!(hud[0] && hud[1])) { warm=0; prev=0 }
    }
    /\[(shader|compute)\].*(translate|compile|pipeline) failed/ { errors++ }
    /^\[metal\] t=.* frame .* fps max .*ms/ && hud[0] && hud[1] {
        t=substr($2,3)+0
        if (++warm>5 && prev>0 && t>prev) {
            elapsed+=t-prev; count++; frames+=$5*(t-prev)
            if ($8+0>gap) gap=$8+0
        }
        prev=t
    }
    /^\[frames\] [0-9.]+ updates\/s/ && hud[0] && hud[1] && warm>10 { updates+=$2; n++ }
    END {
        printf "Shader error lines: %d\n", errors
        if (elapsed < 30) {
            printf "No usable benchmark. Only %.1f seconds of racing detected after warm-up.\n", elapsed
            exit 2
        }
        printf "Race time sampled: %.1f s in %d intervals\n", elapsed, count
        printf "Mean presented FPS (approx.): %.1f\nLargest present gap: %.0f ms\n", frames/elapsed, gap
        if (n) printf "Mean game updates per second: %.1f\n", updates/n
        if (errors) print "Rendering errors detected. Check the image before using these numbers."
    }' "$1"
}
if [ "$#" = 2 ] && [ "$1" = --summarize ]; then summarize "$2"; exit; fi
exe="$PWD/FAST Fusion.app/Contents/MacOS/lasrecomp"
[ -x "$exe" ] || { echo "Keep this command beside the extracted FAST Fusion.app."; exit 1; }
export LARECOMP_DATA_ROOT="$HOME/Library/Application Support/io.github.hcc35980-ai.fastfusion-benchmark"
export LARECOMP_SAVE_DIR="$LARECOMP_DATA_ROOT/save"
export LARECOMP_SETTINGS="$LARECOMP_DATA_ROOT/larecomp.ini"
mkdir -p "$LARECOMP_SAVE_DIR"
if [ ! -f "$LARECOMP_SETTINGS" ]; then
    cat > "$LARECOMP_SETTINGS" <<'SETTINGS'
fullscreen = 1
show_fps = 1
fps_advanced = 1
auto_accelerate = 2
frame_interp = 0
resolution = 2/3
dynamic_resolution = 0
upscaler = metalfx
graphics_mode = performance
update_check = 0
SETTINGS
fi
export LARECOMP_FRAME_STATS=1 LARECOMP_FPS_INTERVAL=1
echo "Use your own FAST Fusion 1.4 folder. Race for at least 60 seconds, then quit the app."
echo "Automatic acceleration is enabled on first run. Steering is manual."
cd "$LARECOMP_DATA_ROOT"
run=$(mktemp -d "$PWD/run.XXXXXXXX")
log="$PWD/lasrecomp.log"
touch "$run/start-marker"
status=0
"$exe" > "$run/startup.log" 2>&1 || status=$?
if [ ! -s "$log" ] || [ "$log" -ot "$run/start-marker" ]; then log="$run/startup.log"; fi
{
    echo "FAST Fusion Mac test"
    sw_vers -productVersion
    sysctl -n machdep.cpu.brand_string
    echo "App exit status: $status"
    grep -E '^(resolution|upscaler|graphics_mode|dynamic_resolution|frame_interp|fullscreen|auto_accelerate) =' "$LARECOMP_SETTINGS" || true
    summarize "$log" || true
} | tee "$run/report.txt"
echo "Local report: $run/report.txt"
echo "Local log: $log"
exit "$status"
