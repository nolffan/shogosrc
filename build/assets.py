#!/usr/bin/env python3
"""The 2.2 patch's files in assets/update/.

  build/assets.py list                  the files, and where each comes from
  build/assets.py write <retaildir>     write assets/update/ again from the
                                        retail game
  build/assets.py check <retaildir>     check assets/update/ against it
  build/assets.py install <gamedir>     copy assets/update/ into a game
                                        directory, with its MANIFEST.txt rows

Monolith's 2.2 patch (shogo_2214_full.zip) is public. assets/update/ holds
the files that the game directory takes from it, other than the binaries
that we build (build/retail.py, UPDATE_EXTRA, says which): the archives
ShogoP.rez to SHOGOP4.REZ, the joystick configurations (Joystick/), the
Miles Sound System that the 2.2 engine uses (mss32.dll and the others), the
engine's message strings (DE_Msg.dll) and the console's background
(console.pcx). Thus the public archive's install scripts need only the
disc (build/mkinstall.py). Each file is at its path in the game directory.

The archives hold the retail 2.0 and 2.2 game DLLs. In assets/update/
these entries are zeros, as in every game directory
(ext/tools/retailextract.py resources): no retail game code is committed.
Every other byte is the patch's.

<retaildir> is out/retail/shogo-eu-2.2 (build/retail.sh): the disc and the
patch, as build/discs.py installs them. `check` (make art-check; every
build with the retail game runs it) fails unless each file of
assets/update/ is the retail file of the same path (an archive: with its
PE entries zeroed), the patch gives it (build/retail-files.txt), and no
file is missing or extra.

`install` is build/all.sh's step 1b, with or without the retail game: it
copies each file that is not the same in the game directory already, and
writes its MANIFEST.txt row: `asset assets/update/<path> (...)`, or for a
binary `THIRD-PARTY` (Miles) or `INTERIM` (DE_Msg.dll), which
ext/tools/retailextract.py audit accepts. These rows have no
`<release>:<path>` form: build/mkinstall.py does not take them from the
disc, and build/package.sh keeps them in the public archive.
"""
import filecmp
import hashlib
import os
import shutil
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "build"))
sys.path.insert(0, os.path.join(REPO, "ext", "tools"))
import discs  # noqa: E402  (build/retail-files.txt)
import retailextract as rx  # noqa: E402  (the layout: build/retail.py; rez_pe_entries)

UPDATE = os.path.join(REPO, "assets", "update")


def layout():
    ns = {}
    path = os.path.join(REPO, "build", "retail.py")
    with open(path) as f:
        exec(compile(f.read(), path, "exec"), ns)
    return ns


def wanted():
    """{game path: kind} of the files assets/update/ holds; kind is "rez",
    "data", "third-party" or "interim"."""
    ns = layout()
    rez = {n.lower() for n in ns["REZ"]}
    # every third-party name, also in the modern build's layout
    # (SHOGOSRC_MIDDLEWARE=open), which takes no Miles
    third = ns["THIRD_PARTY_SMACKER"] | ns["THIRD_PARTY_MILES"] | ns["THIRD_PARTY_IMA"]
    out = {}
    for f in discs.List().files:
        if f.kind != "patch":
            continue
        p, low = f.path, f.path.lower()
        if low in rez:
            out[p] = "rez"
        elif "/" in p and p.split("/", 1)[0] in ns["DATA_DIRS"]:
            out[p] = "data"
        elif "/" not in p and low in third:
            out[p] = "third-party"
    paths = {f.path.lower(): f for f in discs.List().files}
    for name in ns["UPDATE_EXTRA"]:
        f = paths.get(name.lower())
        if not f or f.kind != "patch":
            sys.exit(f"assets.py: {name} (UPDATE_EXTRA) is not a file of the 2.2 patch")
        out[f.path] = "interim" if name.lower().endswith(".dll") else "data"
    return out


def extract(retaildir, dest):
    """Each wanted file of <retaildir> into dest/, the archives zeroed."""
    for p, kind in wanted().items():
        src, to = os.path.join(retaildir, p), os.path.join(dest, p)
        os.makedirs(os.path.dirname(to), exist_ok=True)
        shutil.copyfile(src, to)
        if kind == "rez":
            rx.scrub_rez(to)
        else:
            with open(to, "rb") as f:
                pe = f.read(2) == b"MZ"
            if pe != (kind in ("third-party", "interim")):
                sys.exit(f"assets.py: {p}: a {'binary' if pe else 'data file'}, not {kind}")


def listing(root):
    out = set()
    for d, _dirs, files in os.walk(root):
        for f in files:
            out.add(os.path.relpath(os.path.join(d, f), root).replace(os.sep, "/"))
    return out


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def origin(p, kind):
    src = layout()["UPDATE_SOURCE"][0]
    if kind == "third-party":
        return f"THIRD-PARTY assets/update/{p} (the 2.2 patch, {src})"
    if kind == "interim":
        return f"INTERIM assets/update/{p} (the 2.2 patch, {src}; no source yet)"
    if kind == "rez":
        return f"asset assets/update/{p} (the 2.2 patch, {src}; game binaries inside zeroed)"
    return f"asset assets/update/{p} (the 2.2 patch, {src})"


def install(gamedir):
    man = rx.Manifest(gamedir)
    files = wanted()
    have = listing(UPDATE) if os.path.isdir(UPDATE) else set()
    if set(files) != have:
        sys.exit("assets.py: assets/update/ is not the list build/retail.py gives "
                 f"(missing {sorted(set(files) - have)[:5]}, extra {sorted(have - set(files))[:5]})")
    n = skipped = 0
    for p, kind in sorted(files.items(), key=lambda i: i[0].lower()):
        # the modern build (SHOGOSRC_MIDDLEWARE=open, build/retail.py) has
        # OpenMiles: the patch's Miles is for the legacy build only
        if kind == "third-party" and not rx.is_third_party(p):
            skipped += 1
            continue
        src, dest = os.path.join(UPDATE, p), os.path.join(gamedir, p)
        # (over a copy of another case that an earlier build left)
        d = os.path.dirname(dest)
        os.makedirs(d, exist_ok=True)
        for other in os.listdir(d):
            if other.lower() == os.path.basename(p).lower() and other != os.path.basename(p):
                os.remove(os.path.join(d, other))
                man.rows.pop(os.path.relpath(os.path.join(d, other), gamedir), None)
        if not (os.path.isfile(dest) and filecmp.cmp(src, dest, shallow=False)):
            shutil.copyfile(src, dest + ".part")
            os.replace(dest + ".part", dest)
            n += 1
        man.add(p, origin(p, kind))
    man.save()
    print(f"   {len(files) - skipped} files of the 2.2 patch from assets/update/ ({n} copied"
          + (f"; not its Miles: {skipped} files" if skipped else "") + ")")


def main():
    a = sys.argv[1:]
    if a == ["list"]:
        for p, kind in sorted(wanted().items(), key=lambda i: i[0].lower()):
            print(f"{kind:12} {p}")
        return 0
    if len(a) != 2 or a[0] not in ("write", "check", "install"):
        sys.exit(__doc__)
    if a[0] == "install":
        install(a[1])
        return 0
    retaildir = a[1]
    if a[0] == "write":
        shutil.rmtree(UPDATE, ignore_errors=True)
        extract(retaildir, UPDATE)
        print(f"   wrote assets/update/ ({len(listing(UPDATE))} files) from {retaildir}")
        return 0
    tmp = tempfile.mkdtemp(prefix="update-check-")
    try:
        extract(retaildir, tmp)
        want, have = listing(tmp), listing(UPDATE) if os.path.isdir(UPDATE) else set()
        bad = [f"missing  assets/update/{f}" for f in sorted(want - have)]
        bad += [f"extra    assets/update/{f}" for f in sorted(have - want)]
        bad += [f"differs  assets/update/{f}" for f in sorted(want & have)
                if not filecmp.cmp(os.path.join(tmp, f), os.path.join(UPDATE, f), shallow=False)]
    finally:
        shutil.rmtree(tmp)
    for line in bad:
        print(f"   {line}")
    if bad:
        print("error: assets/update/ is not the 2.2 patch's data: run build/assets.py write",
              file=sys.stderr)
        return 1
    print(f"   assets/update/ is the 2.2 patch's data ({len(want)} files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
