#!/usr/bin/env bash
# The renderer regression set (docs/MODERN.md, M-21): the same scenes with
# each renderer of a modern game directory, at three screen sizes, and the
# difference of each pair of screenshots.
#
#   build/test-renderers.sh [gamedir]        (in the build container;
#                                             `make test-renderers` runs it)
#
# gamedir   a modern game directory (default out/shogo-modern-release)
#
# Scenes: the main menu, the intro movie (Smacker), and the first view of
# 01_Ambush (sky, fog, snow), 03_MCA_DOCK (water), 04_SHUTTLEBAY (the sky
# shadows) and 16_SLUMS (light maps). Renderers: TEST_RENDERERS (default
# "d3d9.ren d3d6.ren"). Sizes: TEST_SIZES (default "640x480 1280x720
# 3840x2160"). More engine arguments for all runs: TEST_ARGS (e.g.
# "+Antialiasing 4").
#
# Each run is a build/playtest.sh run, out/play/r-<scene>-<size>-<renderer>/.
# The shots go to out/play/renderers/<scene>-<size>-<renderer>.png, and
# out/play/renderers/report.txt has, for each scene and size, the result
# of each run and the difference of the first renderer's shot from the
# others' (ImageMagick's RMSE, 0 is the same picture, and PSNR in dB).
# A level shot is never the same picture twice (the animation, the AI);
# the numbers find a scene that is wrong, the eye does the rest.
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO"
GAMEDIR="${1:-out/shogo-modern-release}"
RENDERERS="${TEST_RENDERERS:-d3d9.ren d3d6.ren}"
SIZES="${TEST_SIZES:-640x480 1280x720 3840x2160}"
OUT="$REPO/out/play/renderers"
mkdir -p "$OUT"
SCRIPTS="$OUT/scripts"
mkdir -p "$SCRIPTS"

printf 'window\nwait 15\nshot view\n' > "$SCRIPTS/menu.txt"
printf 'window\nwait 6\nshot view\n' > "$SCRIPTS/movie.txt"
printf 'window\nwait 25\nshot view\n' > "$SCRIPTS/level.txt"

# <scene> <world> <script> <extra engine arguments>
SCENES=(
    "menu - menu.txt"
    "movie - movie.txt +DisableMovies 0"
    "ambush Worlds\\01_Ambush level.txt"
    "dock Worlds\\03_MCA_DOCK level.txt"
    "shuttlebay Worlds\\04_SHUTTLEBAY level.txt"
    "slums Worlds\\16_SLUMS level.txt"
)

REPORT="$OUT/report.txt"
{
    echo "# build/test-renderers.sh $GAMEDIR: renderers $RENDERERS; ${TEST_ARGS:-no extra arguments}"
    echo "# scene size renderer result rmse psnr(dB) (the difference from the first renderer's shot)"
} > "$REPORT"

for size in $SIZES; do
    for line in "${SCENES[@]}"; do
        read -r scene world script extra <<< "$line"
        first=""
        for ren in $RENDERERS; do
            name="r-$scene-$size-${ren%.ren}"
            PLAYTEST_RES="$size" PLAYTEST_RENDERER="$ren" PLAYTEST_NAME="$name" \
                PLAYTEST_SCRIPT="$SCRIPTS/$script" PLAYTEST_ARGS="${TEST_ARGS:-} ${extra:-}" \
                bash build/playtest.sh "$GAMEDIR" "$world" > "$OUT/$name.log" 2>&1
            result="$(head -n1 "out/play/$name/result.txt" 2>/dev/null || echo NONE)"
            shot="$OUT/$scene-$size-${ren%.ren}.png"
            rm -f "$shot"
            [ -f "out/play/$name/shots/view.png" ] && cp "out/play/$name/shots/view.png" "$shot"
            rmse="-"; psnr="-"
            if [ -z "$first" ]; then
                first="$shot"
            elif [ -f "$first" ] && [ -f "$shot" ]; then
                rmse="$(compare -metric RMSE "$first" "$shot" null: 2>&1 | sed 's/.*(\(.*\))/\1/')"
                psnr="$(compare -metric PSNR "$first" "$shot" null: 2>&1)"
            fi
            echo "$scene $size $ren $result $rmse $psnr" | tee -a "$REPORT"
        done
    done
done
echo "== $REPORT"
