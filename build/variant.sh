#!/usr/bin/env bash
# The game built from the same source with project defines that the
# release build never has. It is never for measuring: progress is scored
# only on the release build (`make`, `make progress`).
#
#   build/variant.sh debug         make debug          -> out/build-debug/
#   build/variant.sh modern        make modern         -> out/build-modern/
#   build/variant.sh modern-debug  make modern-debug   -> out/build-modern-debug/
#
# (on the host the make targets run this in the build container; in
# `make shell` run it directly).
#
#   debug    SHOGOSRC_DEBUG and symbols, to find out why something goes
#            wrong. Compile + /Z7 /Oy- /D SHOGOSRC_DEBUG (debug information,
#            and frame pointers, so that a backtrace can walk the stack;
#            every other flag, the optimisation too, is the release one);
#            resource scripts + /d SHOGOSRC_DEBUG; link + /DEBUG /OPT:REF
#            /INCREMENTAL:NO.
#   modern   SHOGOSRC_MODERN: the modern build's fixes and features
#            (docs/PLAN.md, package 9). Compile + /D SHOGOSRC_MODERN,
#            resource scripts + /d SHOGOSRC_MODERN.
#   modern-debug   both.
#
# The flags reach every compile and link through build/env.sh's
# SHOGOSRC_CFLAGS / SHOGOSRC_LDFLAGS / SHOGOSRC_RCFLAGS. These are empty
# for every release command, and build/env.sh refuses them outside the
# trees this script makes, so they cannot reach the release build by
# accident.
#
# It never touches the release build. The source is copied (without build
# outputs) into out/build-<variant>/ and built there by the same
# build/compile.sh, so src/ -- what `make progress` scores -- stays as it
# was. The copy keeps its build outputs from one run to the next, and only
# changed sources are written again, so a rebuild does only what changed.
# The binaries are in the copy's src/Shogo/Shogo/ and
# src/Shogo/ShogoServ/Release/. build/all.sh makes a game directory of them
# (SHOGOSRC_VARIANT=<variant>).
set -e
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO"

VARIANT="${1:-}"
case "$VARIANT" in
    debug)        CFLAGS="/Z7 /Oy- /D SHOGOSRC_DEBUG"
                  LDFLAGS="/DEBUG /OPT:REF /INCREMENTAL:NO"
                  RCFLAGS="/d SHOGOSRC_DEBUG" ;;
    modern)       CFLAGS="/D SHOGOSRC_MODERN"
                  LDFLAGS=""
                  RCFLAGS="/d SHOGOSRC_MODERN" ;;
    modern-debug) CFLAGS="/Z7 /Oy- /D SHOGOSRC_DEBUG /D SHOGOSRC_MODERN"
                  LDFLAGS="/DEBUG /OPT:REF /INCREMENTAL:NO"
                  RCFLAGS="/d SHOGOSRC_DEBUG /d SHOGOSRC_MODERN" ;;
    *) echo "usage: build/variant.sh debug|modern|modern-debug" >&2; exit 2 ;;
esac

if ! command -v wine >/dev/null 2>&1; then
    echo "error: no wine here -- run \`make $VARIANT\` from the repository root, or" >&2
    echo "       run this inside \`make shell\`." >&2
    exit 1
fi

TREE="$REPO/out/build-$VARIANT"
echo "== $VARIANT tree: src/ build/ ext/tools/ -> out/build-$VARIANT/ (sources only; its outputs kept)"
mkdir -p "$TREE/ext"
source build/env.sh   # RELEASESRC_* for releasesrc.py
python3 ext/tools/releasesrc.py mirror "$REPO/src" "$TREE/src"
rm -rf "$TREE/build" "$TREE/ext/tools"
tar -C "$REPO" -cf - --exclude='__pycache__' --exclude=.git build ext/tools | tar -C "$TREE" -xf -
[ -L "$TREE/ext/toolchains" ] || ln -s ../../../ext/toolchains "$TREE/ext/toolchains"
[ -L "$TREE/progress" ] || ln -s ../../progress "$TREE/progress"
mkdir -p "$TREE/out"; [ -L "$TREE/out/reference" ] || ln -s ../../reference "$TREE/out/reference"

export SHOGOSRC_CFLAGS="$CFLAGS"
export SHOGOSRC_LDFLAGS="$LDFLAGS"
export SHOGOSRC_RCFLAGS="$RCFLAGS"
bash "$TREE/build/compile.sh" all
echo "== done: out/build-$VARIANT/src/Shogo/Shogo/, src/Shogo/ShogoServ/Release/"
