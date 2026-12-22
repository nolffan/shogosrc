# Sourced by the Makefile (and later build scripts): the retail game the
# build takes its data from -- Shogo: Mobile Armor Division (Europe) with
# Monolith's last patch, 2.2 (9 March 1999), over it, from your own image of
# the disc and the patch, by build/discs.py -- and whether it is the right
# one. Shogo had no GOTY edition, and the European disc is the one we
# prefer. Without it, the USA disc is good too: it gives the same binaries
# (build/discs.py; the directory keeps the name shogo-eu-2.2). Its layout,
# for ext/tools/retailextract.py, is build/retail.py.
#
# RETAIL_RELEASE     the name of the install directory
# SHOGOSRC_RETAIL    where it is installed: out/retail/shogo-eu-2.2 by default.
#                    It is the game directory.
# retail_dir         prints out/retail/shogo-eu-2.2, if it is installed
# retail_install     installs the release from the disc image and the patch
#                    in isos/ (or $SHOGOSRC_ISOS), unless it is installed
#                    already from the same build/retail-files.txt (`make
#                    retail` runs it)
# retail_verify      checks every installed file against
#                    build/retail-files.txt (SHOGOSRC_SKIP_RETAIL_CHECK=1
#                    skips it)
RETAIL_RELEASE=shogo-eu-2.2

retail_repo() { (cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd); }

retail_root() { echo "${SHOGOSRC_RETAIL:-$(retail_repo)/out/retail/$RETAIL_RELEASE}"; }

retail_dir() {
    local d
    d="$(retail_root)"
    if [ -f "$d/.retail-files" ] && [ -f "$d/Client.exe" ] && [ -f "$d/SHOGOP3.REZ" ]; then
        echo "$d"; return 0
    fi
    echo "error: the retail game is not installed in $d" >&2
    echo "       run make retail (it needs your disc image and the 2.2 patch in isos/: see docs/BUILDING.md)" >&2
    return 1
}

retail_install() {
    local d list
    d="$(retail_root)"
    list="$(retail_repo)/build/retail-files.txt"
    if [ -f "$d/.retail-files" ] && cmp -s "$d/.retail-files" "$list"; then
        return 0
    fi
    echo "== installing $RETAIL_RELEASE from your disc image and the 2.2 patch (build/discs.py, once)"
    python3 "$(retail_repo)/build/discs.py" install "$d"
}

retail_verify() {
    local d
    d="$(retail_dir)" || return 1
    [ "${SHOGOSRC_SKIP_RETAIL_CHECK:-0}" = 1 ] && return 0
    # a stamp skips re-hashing 480 MB on every build while the files are unchanged
    local stamp key
    stamp="$(retail_repo)/out/.retail-verified"
    key="$( { cat "$(retail_repo)/build/retail-files.txt";
              cd "$d" && find . -type f -printf '%p %s %T@\n' | sort; } | sha256sum | cut -d' ' -f1)"
    if [ -f "$stamp" ] && [ "$(cat "$stamp")" = "$key" ]; then
        return 0
    fi
    echo "== checking $d against build/retail-files.txt"
    if ! python3 "$(retail_repo)/build/discs.py" verify "$d"; then
        echo "error: the installed $RETAIL_RELEASE does not match build/retail-files.txt." >&2
        echo "       Install it again: rm -rf $d && make retail" >&2
        return 1
    fi
    mkdir -p "$(dirname "$stamp")" && echo "$key" > "$stamp"
}
