#!/usr/bin/env bash
# Extract the retail binaries -- the engine (Client.exe, server.dll, the
# renderers d3d.ren and soft.ren, the sound driver SoftSnd.dll, the music
# drivers cdaudio.dll and ima.dll, DE_Msg.dll, Launch.dll), the launcher
# Shogo.exe, the dedicated server ShogoSrv.exe, and the 2.2 game DLLs
# (CShell.dll, Object.lto, CRes.dll, SRes.dll out of SHOGOP3.REZ:
# build/retail.py) -- from the installed retail game (build/retail.sh) into
# out/reference/, with their function and vtable tables
# (<stem>-functions.csv, <stem>-vtables.csv), for the checks that compare
# our build against them. Nothing in the build reads them, and nothing in
# out/reference/ is ever run.
#
#   build/reference.sh            (in the build container, or on a host with
#                                  Python 3; no Wine involved)
set -e
cd "$(dirname "${BASH_SOURCE[0]}")/.."
source build/retail.sh
python3 ext/tools/retailextract.py reference "$(retail_dir)" out/reference

# The function table of each image (ext/tools/enumfuncs.py --csv): addr, size,
# how the start was found, and the name an error-tag literal or export gives
# it. The reconstruction tools read these; like the images, they are
# derived, never committed. The resource DLLs (DE_Msg.dll, CRes.dll,
# SRes.dll) are scored by their resources, not their code.
for pair in Client:Client.exe server:server.dll d3d:d3d.ren soft:soft.ren \
            SoftSnd:SoftSnd.dll cdaudio:cdaudio.dll ima:ima.dll Launch:Launch.dll \
            Shogo:Shogo.exe ShogoSrv:ShogoSrv.exe \
            CShell:CShell.dll Object:Object.lto; do
    python3 ext/tools/enumfuncs.py "out/reference/${pair#*:}" \
        --csv "out/reference/${pair%%:*}-functions.csv" | tail -1
done
# ... and the vtables of the C++ images, one row per slot
# (ext/tools/vtabaudit.py), which ext/tools/vtabcheck.py compares our linked
# images against.
for pair in Client:Client.exe server:server.dll d3d:d3d.ren soft:soft.ren \
            Shogo:Shogo.exe ShogoSrv:ShogoSrv.exe \
            CShell:CShell.dll Object:Object.lto; do
    python3 ext/tools/vtabaudit.py "out/reference/${pair#*:}" \
        --csv="out/reference/${pair%%:*}-vtables.csv" | tail -1
done
