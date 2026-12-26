#!/usr/bin/env bash
# The modern build's open-source middleware, built from the submodules in
# ext/ into out/ext/ (build/all.sh runs it for the modern builds,
# SHOGOSRC_MODERN; build/variant.sh points SHOGOSRC_EXT_OUT at the one
# out/ext/ every variant shares):
#
#   out/ext/mss32.dll     OpenMiles (ext/openmiles), with the export table
#                         of the early Miles 5.0 releases (-Dmss-version=
#                         5.0f), in place of RAD's Miles Sound System 5.0h
#                         (docs/MODERN.md, M-14)
#   out/ext/smackw32.dll  our Smacker player (src/modern/smackw32/) on
#                         FFmpeg's Smacker demuxer and decoders (ext/ffmpeg,
#                         static, only what Smacker needs), in place of
#                         RAD's Smacker (M-13)
#   out/ext/dslite.dll    our forwarder of DirectSoundCreate to dsound.dll
#                         (src/modern/dslite/), which Microsoft's
#                         Interactive Music Architecture needs on Windows
#                         NT and later and under Wine (M-15)
#
# This is the reference projects' build/ext.sh (avp2src, tron20src), with
# Smacker in place of Bink and Miles 5.0 in place of 6.0.
#
# Everything is compiled with Zig (the build image has the version
# ext/openmiles/build.zig.zon asks for, docker/Dockerfile): OpenMiles is
# Zig, and `zig cc` is clang with its own mingw-w64 headers and libraries,
# cross-compiling for 32-bit Windows -- no VC5 here: FFmpeg is C99 and the
# player is built against it. Nothing is written into ext/ (OpenMiles is
# built from a patched copy, see below). Each piece is rebuilt only when its
# inputs change (stamps in out/ext/).
#
#   build/ext.sh          (inside the build container; build/all.sh calls it)
set -e
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO"
OUT="${SHOGOSRC_EXT_OUT:-$REPO/out/ext}"
TARGET=x86-windows-gnu
export ZIG_GLOBAL_CACHE_DIR="$OUT/zig-cache" ZIG_LOCAL_CACHE_DIR="$OUT/zig-cache"

for d in ext/openmiles ext/ffmpeg; do
    if [ ! -f "$d/LICENSE" ] && [ ! -f "$d/LICENSE.md" ]; then
        echo "error: $d is empty -- run: git submodule update --init $d" >&2
        exit 1
    fi
done
if ! command -v zig >/dev/null 2>&1; then
    echo "error: no zig here -- run this in the build container (make shell)" >&2
    exit 1
fi
want="$(sed -n 's/^ *\.minimum_zig_version *= *"\([^"]*\)".*/\1/p' ext/openmiles/build.zig.zon)"
if [ "$(zig version)" != "$want" ]; then
    echo "error: ext/openmiles needs zig $want, the image has $(zig version) (docker/Dockerfile)" >&2
    exit 1
fi
mkdir -p "$OUT"

# stamp <name> <inputs...>: true (and nothing to do) when <name>'s inputs
# are what they were when it was last built.
# A submodule counts by its checked-out commit, read without git (which the
# image does not have); where its git directory is out of reach of the
# container (a worktree of ext/tools/agentwt.sh keeps it outside the
# checkout), or where it has none (a tree whose submodule is a copy), by
# its files' names, sizes and times instead.
gitrev() { local g="$1/.git" h
           [ -f "$g" ] && g="$1/$(sed -n 's/^gitdir: //p' "$g")"
           if [ -f "$g/HEAD" ]; then
               h="$(cat "$g/HEAD")"
               case "$h" in "ref: "*) cat "$g/${h#ref: }" ;; *) echo "$h" ;; esac
           else
               find -H "$1" -name .git -prune -o -type f -printf '%P %s %T@\n' | sort | sha256sum
           fi; }
inputs() { for f in "$@"; do
               if [ -e "$f/.git" ] || [ -d "$f" ]; then echo "$f $(gitrev "$f")"
               else sha256sum "$f"; fi
           done; zig version; }
fresh()  { local s="$OUT/.$1.stamp"; shift
           [ -f "$s" ] && [ "$(inputs "$@" | sha256sum)" = "$(cat "$s")" ]; }
stamp()  { local s="$OUT/.$1.stamp"; shift; inputs "$@" | sha256sum > "$s"; }

# --- OpenMiles -> out/ext/mss32.dll ------------------------------------------
# Built from a copy (out/ext/openmiles-src/). ext/openmiles is the fork's
# miles6-fixes branch (upstream's main with fixes as commits, as the
# references'); ext/patches/openmiles/*.patch would be applied to the copy,
# in order (none today).
# -Dmss-version=5.0f: the export table of Miles 5.0f..5.0h. Shogo ships
# 5.0h and Blood II 5.0f; the engine and the launcher of both import
# _AIL_set_sample_reverb@16, which the plain 5.0 table (5.0m) has not.
PATCHES=$(ls ext/patches/openmiles/*.patch 2>/dev/null || true)
if fresh openmiles ext/openmiles build/ext.sh $PATCHES; then
    echo "== OpenMiles: up to date ($OUT/mss32.dll)"
else
    echo "== OpenMiles: ext/openmiles -> $OUT/mss32.dll (Miles 5.0f exports, as Shogo's 5.0h needs)"
    rm -rf "$OUT/openmiles" "$OUT/openmiles-src"
    mkdir -p "$OUT/openmiles-src"
    tar -C ext/openmiles --exclude=.git -cf - . | tar -C "$OUT/openmiles-src" -xf -
    for p in $PATCHES; do
        echo "   patch: $p"
        patch -s -p1 -d "$OUT/openmiles-src" < "$p"
    done
    # OpenMiles (upstream, from 2026-12) refuses to build when the Zig cache
    # variables are set; it takes its cache from --cache-dir only.
    # -Dplugin-scan=false: ignore the retail .asi/.m3d/.flt plugins that are
    # in the directory when the user installs over a retail game.
    ( cd "$OUT/openmiles-src" &&
      env -u ZIG_GLOBAL_CACHE_DIR -u ZIG_LOCAL_CACHE_DIR \
      zig build -Dtarget=x86-windows -Doptimize=ReleaseFast -Dmss-version=5.0f \
          -Dplugin-scan=false \
          --prefix "$OUT/openmiles" --cache-dir "$OUT/zig-cache/openmiles" )
    dll="$(find "$OUT/openmiles" -iname 'mss32.dll' | head -1)"
    [ -n "$dll" ] || { echo "error: OpenMiles built no mss32.dll" >&2; exit 1; }
    cp "$dll" "$OUT/mss32.dll"
    stamp openmiles ext/openmiles build/ext.sh $PATCHES
fi

# --- FFmpeg -> out/ext/ffmpeg/ (static libraries) -----------------------------
# Only what Shogo's two movies need: the Smacker demuxer, its video and
# audio decoders, and the PCM decoders of an uncompressed Smacker track.
# The player converts the 8-bit palette frames itself (no libswscale).
# The image has no gcc: `zig cc` is also the host compiler (--host-cc) of
# the tools that configure builds and runs.
if fresh ffmpeg ext/ffmpeg build/ext.sh; then
    echo "== FFmpeg: up to date ($OUT/ffmpeg)"
else
    echo "== FFmpeg: ext/ffmpeg -> $OUT/ffmpeg (Smacker decoders only, static)"
    rm -rf "$OUT/ffmpeg-build" "$OUT/ffmpeg"
    mkdir -p "$OUT/ffmpeg-build"
    ( cd "$OUT/ffmpeg-build" &&
      "$REPO/ext/ffmpeg/configure" --prefix="$OUT/ffmpeg" \
          --enable-cross-compile --target-os=mingw32 --arch=x86 \
          --cc="zig cc -target $TARGET" --ar="zig ar" --ranlib="zig ranlib" \
          --host-cc="zig cc" --host-ld="zig cc" \
          --nm=nm --disable-stripping \
          --disable-everything --disable-autodetect --disable-programs \
          --disable-doc --disable-network --disable-x86asm \
          --disable-avdevice --disable-avfilter --disable-swresample --disable-swscale \
          --enable-static --disable-shared --enable-w32threads \
          --enable-decoder=smacker,smackaud,pcm_u8,pcm_s16le \
          --enable-demuxer=smacker --enable-protocol=file \
          > configure.log 2>&1 ||
          { tail -20 configure.log; [ -f ffbuild/config.log ] && tail -40 ffbuild/config.log; exit 1; }
      make -j"$(nproc)" > make.log 2>&1 || { tail -40 make.log; exit 1; }
      make install > install.log 2>&1 || { tail -20 install.log; exit 1; } )
    stamp ffmpeg ext/ffmpeg build/ext.sh
fi

# --- our Smacker player -> out/ext/smackw32.dll ------------------------------
S=src/modern/smackw32
if fresh smackw32 ext/ffmpeg build/ext.sh "$S/m13_smackw32.c" "$S/m13_smackw32.def"; then
    echo "== smackw32.dll: up to date ($OUT/smackw32.dll)"
else
    echo "== smackw32.dll: $S/ + FFmpeg -> $OUT/smackw32.dll"
    zig cc -target $TARGET -O2 -s -shared -Wall -o "$OUT/smackw32.dll" \
        -I"$OUT/ffmpeg/include" "$S/m13_smackw32.c" "$S/m13_smackw32.def" \
        -L"$OUT/ffmpeg/lib" -lavformat -lavcodec -lavutil \
        -lwinmm -lbcrypt
    rm -f "$OUT/smackw32.lib" "$OUT/smackw32.pdb"
    stamp smackw32 ext/ffmpeg build/ext.sh "$S/m13_smackw32.c" "$S/m13_smackw32.def"
fi

# --- the IMA runtime's dslite.dll -> out/ext/dslite.dll ----------------------
# One forwarded export and no C runtime (src/modern/dslite/, M-15).
D=src/modern/dslite
if fresh dslite build/ext.sh "$D/m15_dslite.c" "$D/m15_dslite.def"; then
    echo "== dslite.dll: up to date ($OUT/dslite.dll)"
else
    echo "== dslite.dll: $D/ -> $OUT/dslite.dll"
    zig cc -target $TARGET -O2 -s -shared -nostdlib -Wl,--entry=DllMainCRTStartup \
        -o "$OUT/dslite.dll" "$D/m15_dslite.c" "$D/m15_dslite.def"
    rm -f "$OUT/dslite.lib" "$OUT/dslite.pdb"
    stamp dslite build/ext.sh "$D/m15_dslite.c" "$D/m15_dslite.def"
fi
