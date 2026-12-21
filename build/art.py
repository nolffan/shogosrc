#!/usr/bin/env python3
"""The retail art our binaries are compiled with, in assets/art/.

  build/art.py write <retaildir>    write assets/art/ again from the retail game
  build/art.py check <retaildir>    check assets/art/ against the retail game

One of our programs has resources whose art is not in Monolith's source
release: the launcher (src/Shogo/Launcher/Shogo.rc: Shogo.exe's icon, its
two cursors, its bitmap with its palette, and its sound). That art is the
retail game's. It is committed, unchanged, in assets/art/
(assets/README.md):

  assets/art/launcher/   Shogo.exe's art (shogo-eu-2.2: the 2.2 patch's
                         Shogo.exe)

build/build.mk copies these files into src/Shogo/Launcher/res/, where the
resource script includes them from. So every build has them, with or
without the retail game (NODISCS=1), and every binary is the same.

ext/tools/rsrc2rc.py reads the art out of the retail binary in <retaildir>
(out/retail/shogo-eu-2.2: build/retail.sh), with the same arguments as
build/build.mk used before (--order=image). `write` (make art) writes it
into assets/art/. `check` (make art-check; every build with the retail
game runs it) writes it into a temporary directory and compares: exit
status 1 if a file differs, is missing or is extra.
"""
import filecmp
import os
import shutil
import subprocess
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(REPO, "assets", "art")
RSRC2RC = os.path.join(REPO, "ext", "tools", "rsrc2rc.py")

# <assets/art/ directory>: (<retail image in <retaildir>>, <name of the
# resource script rsrc2rc writes>); every file rsrc2rc writes into res/
SETS = {
    "launcher": ("Shogo.exe", "Shogo.rc"),
}


def extract(retaildir, dest):
    """Every set's files into dest/<set>/."""
    for d, (image, rc) in SETS.items():
        work = tempfile.mkdtemp(prefix="art-")
        try:
            subprocess.run([sys.executable, RSRC2RC, "--order=image",
                            os.path.join(retaildir, image), os.path.join(work, rc)],
                           check=True, stdout=subprocess.DEVNULL)
            out = os.path.join(dest, d)
            os.makedirs(out, exist_ok=True)
            res = os.path.join(work, "res")
            for f in sorted(os.listdir(res)):
                shutil.copyfile(os.path.join(res, f), os.path.join(out, f))
        finally:
            shutil.rmtree(work)


def listing(root):
    out = set()
    for d, _dirs, files in os.walk(root):
        for f in files:
            out.add(os.path.relpath(os.path.join(d, f), root))
    return out


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ("write", "check"):
        sys.exit(__doc__)
    mode, retaildir = sys.argv[1], sys.argv[2]
    if mode == "write":
        for d in SETS:
            shutil.rmtree(os.path.join(ART, d), ignore_errors=True)
        extract(retaildir, ART)
        print(f"   wrote assets/art/ ({len(listing(ART))} files) from {retaildir}")
        return 0
    tmp = tempfile.mkdtemp(prefix="art-check-")
    try:
        extract(retaildir, tmp)
        want, have = listing(tmp), listing(ART) if os.path.isdir(ART) else set()
        have = {f for f in have if f.split(os.sep, 1)[0] in SETS}
        bad = [f"missing  assets/art/{f}" for f in sorted(want - have)]
        bad += [f"extra    assets/art/{f}" for f in sorted(have - want)]
        bad += [f"differs  assets/art/{f}" for f in sorted(want & have)
                if not filecmp.cmp(os.path.join(tmp, f), os.path.join(ART, f), shallow=False)]
    finally:
        shutil.rmtree(tmp)
    for line in bad:
        print(f"   {line}")
    if bad:
        print("error: assets/art/ is not the retail art: run make art", file=sys.stderr)
        return 1
    print(f"   assets/art/ is the retail art ({len(want)} files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
