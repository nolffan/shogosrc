#!/usr/bin/env bash
# The scoreboard: how much of the build is byte-identical to the retail game,
# held to what has already been recorded. See progress/README.md.
#
#   make progress           (on the host: runs `build/progress.sh check` in a
#                            container)
#   make progress-update    (`build/progress.sh update`: record the run)
#   make progress-ci        (`build/progress.sh ci`: the check without the
#                            retail game)
#   build/progress.sh check|update|ci   (inside the build container, or on
#                                        a host with Python 3)
#
# Scores what the last build left in the tree (each binary progress/targets.py
# names, and the objects and libraries its link read); it compiles nothing.
# Needs the installed retail game (build/retail.sh): its binaries are
# copied into out/reference/ the first time.
#
#   check   ext/tools/progress.py, then ext/tools/ratchet.py check: fails if
#           a function recorded in progress/identical.txt no longer matches
#           (COMPLETE=1: also unless every function matches; COVERED=1:
#           unless nothing is unwritten or unplaced)
#   update  ext/tools/progress.py, then ext/tools/ratchet.py update: records
#           the run in progress/ and rewrites the table in progress/README.md
#           (ACCEPT_LOSSES=1 to record a run that lost functions). Each check
#           also records what it compared against as hashes (--hashes), into
#           progress/hashes/ when every check passes: what `ci` checks against
#   ci      the same checks without the retail game or its images, against
#           progress/hashes/ (ext/tools/hashcheck.py, `datacheck.py ci`,
#           `fpconst.py --targets --ci`, `vtabcheck.py --targets --ci`,
#           `datatabcheck.py ci`)
#   both    then ext/tools/datacheck.py: the text in our images' data against
#           the retail images'; fails on a difference progress/data-known.txt
#           does not list; ext/tools/fpconst.py --targets: the float
#           constants our placed functions load; ext/tools/vtabcheck.py
#           --targets: our vtables and the callees and globals our placed
#           functions reach (progress/vtab-known.txt);
#           ext/tools/datatabcheck.py: our initialised data tables entry by
#           entry, and the pairing of look-alike functions, against retail
#           (progress/datatab-known.txt); ext/tools/evidence.py:
#           what the run rested on
#
# Before anything is scored, the cached retail images in out/reference/ are
# checked against progress/reference.sha256 (copied again once if they
# differ, or if the tables' stamp does): a stale or altered cache would be
# scored as if it were retail.
set -e
cd "$(dirname "${BASH_SOURCE[0]}")/.."

mode="${1:-check}"
case "$mode" in
    check|update) ;;
    ci)
        if [ ! -d progress/hashes ]; then
            echo "PASS: nothing recorded in progress/hashes/ yet (no function of ours is identical)"
            exit 0
        fi
        rc=0
        echo "functions and resources (ext/tools/hashcheck.py, progress/hashes/):"
        python3 ext/tools/hashcheck.py check || rc=1
        echo
        python3 ext/tools/datacheck.py ci || rc=1
        echo
        echo "float constants (ext/tools/fpconst.py --ci):"
        python3 ext/tools/fpconst.py --targets --ci || rc=1
        echo
        echo "vtables and wiring (ext/tools/vtabcheck.py --ci):"
        python3 ext/tools/vtabcheck.py --targets --ci || rc=1
        echo
        python3 ext/tools/datatabcheck.py ci || rc=1
        echo
        if [ $rc = 0 ]; then
            echo "PASS: everything recorded in progress/hashes/ is unchanged (new matches are found only by make progress-update)"
        else
            echo "FAIL: see above"
        fi
        exit $rc ;;
    *) echo "usage: build/progress.sh check|update|ci" >&2; exit 2 ;;
esac
H=
[ "$mode" = update ] && H=--hashes
rm -rf out/progress/hashes

# The cached retail images in out/reference/ are what is scored: they have
# to be the retail images progress/reference.sha256 names, every run, not
# merely present. The tables derived from them are stamped with what made
# them (that list and ext/tools/enumfuncs.py, by content): a different stamp
# copies everything again.
refcheck() { (cd out/reference && sha256sum --quiet -c ../../progress/reference.sha256); }
stamp=$(cat progress/reference.sha256 ext/tools/enumfuncs.py build/reference.sh | sha256sum | cut -d' ' -f1)
if ! refcheck 2>/dev/null || [ "$(cat out/reference/.stamp 2>/dev/null)" != "$stamp" ]; then
    echo "== retail images -> out/reference/ (for scoring only; missing, stale, or not the ones progress/reference.sha256 names)"
    bash build/reference.sh
    refcheck || { echo "error: out/reference/ still differs from progress/reference.sha256" >&2; exit 1; }
    echo "$stamp" > out/reference/.stamp
fi

python3 ext/tools/progress.py $H
echo
rc=0
if [ "$mode" = check ]; then
    python3 ext/tools/ratchet.py check ${COMPLETE:+--complete} ${COVERED:+--covered} || rc=$?
else
    python3 ext/tools/ratchet.py update ${ACCEPT_LOSSES:+--accept-losses} || rc=$?
fi
# ... the text in the images' data against the retail text, held to the
# differences progress/data-known.txt lists (update: drops the ones that are
# gone)
echo
python3 ext/tools/datacheck.py "$mode" $H || rc=1
# ... and the float constants behind the masked relocations
echo
echo "float constants (ext/tools/fpconst.py):"
python3 ext/tools/fpconst.py --targets $H || rc=1
# ... and every vtable slot and every call and global our identically placed
# functions reach, against the shipped ones (progress/vtab-known.txt)
echo
echo "vtables and wiring (ext/tools/vtabcheck.py):"
python3 ext/tools/vtabcheck.py --targets $H || rc=1
# ... and every initialised data table (function-pointer tables, structs with
# pointers), entry by entry, and the pairing of look-alike functions by what
# they name (progress/datatab-known.txt)
echo
python3 ext/tools/datatabcheck.py "$mode" $H || rc=1
# ... and what all of it rested on, kept with the baseline when one is
# recorded
echo
python3 ext/tools/evidence.py || rc=1
[ "$mode" = update ] && [ $rc = 0 ] && cp out/progress/evidence.json progress/evidence.json
if [ "$mode" = update ] && [ $rc = 0 ] && [ -d out/progress/hashes ]; then
    rm -rf progress/hashes && cp -r out/progress/hashes progress/hashes
fi
exit $rc
