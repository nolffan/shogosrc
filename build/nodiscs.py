#!/usr/bin/env python3
"""A game directory's MANIFEST.txt rows of the retail data, without the
retail game (NODISCS=1: build/all.sh, SHOGOSRC_NODISCS=1).

  build/nodiscs.py resources  <gamedir>
  build/nodiscs.py thirdparty <gamedir>
  build/nodiscs.py interim    <gamedir> <file>...
  build/nodiscs.py movies     <gamedir>    (the modern build: intro.smk, logo.smk)

A build with the retail game copies its data into the game directory
(ext/tools/retailextract.py resources and thirdparty, with build/retail.py's
layout, and build/all.sh's INTERIM binaries) and records each file in
MANIFEST.txt. A build without it copies nothing, but writes the same rows,
from build/retail-files.txt: build/mkinstall.py makes the public archive's
install scripts from them, so the archive is the same in both builds. (The
rows of the files that assets/update/ holds are then written again by
build/assets.py install, in both builds.)
"""
import os
import sys
from pathlib import Path

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "ext", "tools"))
sys.path.insert(0, os.path.join(REPO, "build"))
import retailextract as rx  # noqa: E402  (the layout, build/retail.py; Manifest)
import discs as disclist  # noqa: E402


def main():
    a = sys.argv[1:]
    if len(a) < 2 or a[0] not in ("resources", "thirdparty", "interim", "movies"):
        sys.exit(__doc__)
    cmd, gamedir = a[0], Path(a[1])
    release = disclist.RELEASE
    files = [f.path for f in disclist.List().files]

    def find(name):
        for p in files:
            if p.lower() == name.lower():
                return p
        sys.exit(f"nodiscs.py: no {name} in build/retail-files.txt")

    gamedir.mkdir(parents=True, exist_ok=True)
    man = rx.Manifest(gamedir)
    if cmd == "resources":
        for p in files:
            if p.split("/", 1)[0] in rx.DATA_DIRS and "/" in p:
                man.add(p, f"data {release}:{p}")
                # (the directory itself, as a build with the disc has it)
                (gamedir / p).parent.mkdir(parents=True, exist_ok=True)
        for name, copy in rx.RETAIL_COPIES:
            man.add(copy, f"data {release}:{find(name)}")
        for name in rx.REZ:
            p = find(name)
            man.add(p, f"data {release}:{p} (game binaries inside zeroed)")
    elif cmd == "thirdparty":
        for p in files:
            if "/" not in p and rx.is_third_party(p):
                man.add(p, f"THIRD-PARTY {release}:{p}")
    elif cmd == "movies":
        # as build/all.sh writes them with the retail game
        for name in ("intro.smk", "logo.smk"):
            p = find(name)
            man.add(p, f"data {release}:{p} (the movies, M-13)")
    else:
        for name in a[2:]:
            man.add(name, f"INTERIM {release}:{find(name)} (no source yet)")
    man.save()


if __name__ == "__main__":
    main()
