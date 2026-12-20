# Source this to get the build environment: Visual C++ 5.0, and the hybrid
# compiler of the 2.2 objects, under Wine (progress/COMPILERS.md). It runs
# inside the build container (docker/Dockerfile; `make shell` gives you
# one), where Wine is on PATH and the toolchains are ext/toolchains/ in this
# checkout (ext/toolchains/README.md). The compile and link command lines
# themselves are build/build.mk's.

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
for f in msvc-5.00-7303/BIN/link.exe msvc-5.00-7303/MFC/LIB/nafxcw.lib icl-4.5/BIN/Msvcrt.dll \
         msvc-6.00-8168-c1xx7307/BIN/cl.exe msvc-6.00-9782/Common/MSDev98/Bin/RC.EXE \
         dxsdk-6.0/include/dplobby.h; do
    if [ ! -f "$REPO/ext/toolchains/$f" ]; then
        echo "error: ext/toolchains/$f not found -- the toolchain is missing (ext/toolchains/README.md)" >&2
        return 1 2>/dev/null || exit 1
    fi
done
if ! command -v wine >/dev/null 2>&1; then
    echo "error: wine is not on PATH -- run this inside the build container (make shell)" >&2
    return 1 2>/dev/null || exit 1
fi
export WINEDEBUG=-all
export WINEDLLOVERRIDES="mscoree,mshtml="

# Extra flags for every compile, link and resource compile, for the debug
# and modern builds. Empty otherwise -- and the legacy build's command
# lines are then exactly what the project files say.
export SHOGOSRC_CFLAGS="${SHOGOSRC_CFLAGS:-}"
export SHOGOSRC_LDFLAGS="${SHOGOSRC_LDFLAGS:-}"
export SHOGOSRC_RCFLAGS="${SHOGOSRC_RCFLAGS:-}"

# Compile and link through build/build.mk, in this tree: every listed
# target, SHOGOSRC_JOBS at a time (default: one per CPU), each job's output
# kept together.
shogosrc_make() {
    make -C "$REPO" -f build/build.mk --no-print-directory -Otarget \
        -j"${SHOGOSRC_JOBS:-$(nproc)}" "$@"
}

# ---------------------------------------------------------------------------
# The tools by hand, for the one-object loop and experiments, in the same
# environment as build/build.mk's -- src/ as drive S:, ext/toolchains/ as
# T:, the DirectX 6.0 SDK and VC5 SP3's headers and libraries on INCLUDE
# and LIB -- so a command line copied out of an object's <object>.cmd gives
# the same object. (A compile's .cmd starts with `cd <dir> &&`: run it from
# that directory.) They use their own Wine prefix, out/tools-wine.
#
#   run_cl /nologo /O2 /c foo.cpp   the hybrid (msvc-6.00-8168-c1xx7307),
#                                   with /D_MSC_VER=1100; CL_TREE=msvc-5.00-7303
#                                   for VC5 SP3's own compiler
#   run_link, run_lib               VC5 SP3's link 5.10.7303 and lib, with
#                                   Microsoft's msvcrt.dll (out/linkbin:
#                                   build/build.mk says why)
#   run_rc                          VC6 SP6's rc
#   shogosrc_wpath <path>           the Windows path the tools see
TC="$REPO/ext/toolchains"
VC5="$TC/msvc-5.00-7303"
shogosrc_wpath() {
    local p
    p="$(realpath -m "$1")"
    case "$p" in
        "$REPO/src"|"$REPO/src"/*)      p="s:${p#"$REPO/src"}" ;;
        "$TC"|"$TC"/*)                  p="t:${p#"$TC"}" ;;
        *)                              p="z:$p" ;;
    esac
    echo "${p//\//\\}"
}
shogosrc_tools_env() {   # the prefix, made the first time, with S: and T:
    export WINEPREFIX="$REPO/out/tools-wine"
    if [ ! -f "$WINEPREFIX/.ready" ]; then
        mkdir -p "$WINEPREFIX"
        wine wineboot -i >/dev/null 2>&1 || true
        wineserver -w || true
        touch "$WINEPREFIX/.ready"
    fi
    ln -sfn "$REPO/src" "$WINEPREFIX/dosdevices/s:"
    ln -sfn "$TC" "$WINEPREFIX/dosdevices/t:"
    local v d
    v="$(shogosrc_wpath "$VC5")"; d="$(shogosrc_wpath "$TC/dxsdk-6.0")"
    export INCLUDE="$d\\include;$v\\INCLUDE;$v\\MFC\\INCLUDE"
    export LIB="$d\\lib;$v\\LIB;$v\\MFC\\LIB"
}
run_cl() {
    local tree="${CL_TREE:-msvc-6.00-8168-c1xx7307}" msc=()
    [ "$tree" = msvc-6.00-8168-c1xx7307 ] && msc=(/D_MSC_VER=1100)
    ( shogosrc_tools_env && wine "$TC/$tree/BIN/cl.exe" "${msc[@]}" "$@" $SHOGOSRC_CFLAGS )
}
shogosrc_linkbin() {     # out/linkbin, as build/build.mk makes it
    local d="$REPO/out/linkbin" f
    [ -f "$d/.ready" ] && return 0
    rm -rf "$d" && mkdir -p "$d" || return 1
    for f in "$VC5"/BIN/*; do
        [ -f "$f" ] || continue
        ln -f "$f" "$d/" 2>/dev/null || cp "$f" "$d/"
    done
    ln -f "$TC/icl-4.5/BIN/Msvcrt.dll" "$d/msvcrt.dll" 2>/dev/null || cp "$TC/icl-4.5/BIN/Msvcrt.dll" "$d/msvcrt.dll"
    touch "$d/.ready"
}
run_link() { ( shogosrc_tools_env && shogosrc_linkbin && WINEDLLOVERRIDES='mscoree,mshtml=;msvcrt=n' wine "$REPO/out/linkbin/link.exe" $SHOGOSRC_LDFLAGS "$@" ); }
run_lib()  { ( shogosrc_tools_env && shogosrc_linkbin && WINEDLLOVERRIDES='mscoree,mshtml=;msvcrt=n' wine "$REPO/out/linkbin/lib.exe" "$@" ); }
run_rc()   { ( shogosrc_tools_env && wine "$TC/msvc-6.00-9782/Common/MSDev98/Bin/RC.EXE" $SHOGOSRC_RCFLAGS "$@" ); }
