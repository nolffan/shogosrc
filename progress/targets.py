"""What the scoreboard scores: the binaries of Shogo: Mobile Armor Division
2.2 (Europe, with Monolith's 2.2 patch) -- its engine, launcher, dedicated
server and game DLLs -- and where each one's own code, and ours, is.

ext/tools/progress.py and ext/tools/ratchet.py read this file and nothing
else about the project, so they know no binary by name: a binary is added
here, not in the tools. Plain data, with the evidence for every address
beside it.

TARGETS, one dict per shipped binary, in the README's order:

  label      the binary's name, as the README and functions.csv show it
  what       what it is, for the README
  kind       "image": scored function by function against the shipped
             image's code; "resources": a resource-only image, scored
             resource by resource and left out of the total
  shipped    the retail binary, extracted by build/reference.sh
  stem       the prefix of its files here and in out/reference/
             (<stem>-functions.csv)
  built      our build of it: a path or glob under the repository, or None
             while it has no source. Its link is read from the response
             file beside it (<built>.rsp): every object and library of ours
             it names is scored, and its .map places our functions. A
             target without a build scores as all unwritten. The engine's and
             the launcher's paths are placeholders until they have source
  optional   True: a missing build is expected (no source yet)
  app        [(lo, hi)]: the image's own code -- everything the scoreboard
             counts. Above it is the runtime (the static C runtime
             libcmt.lib, MFC's nafxcw.lib where it is linked, and the
             import thunks): status `crt`, listed, not counted
  middleware [(lo, hi)]: third-party code linked inside `app`: status
             `middleware`, listed, not counted
  third_party  link inputs of ours (file names) that build `middleware`

The reconstruction tools (ext/tools/tgt.py) read the same entries: a tool
is given a target by label or stem (`Client.exe`, `Client`).

How the ranges were found: `ext/tools/libscan.py <image> <lib>...` puts
each library's functions in the image. Every binary of Monolith's links
the C runtime statically. The Rich headers (progress/COMPILERS.md) name no
compiler for the runtime's objects (Visual C++ 5.0 writes no @comp.id),
and VC5's libcmt.lib (msvc-5.00-7303) finds three to four times as many of
the runtime's functions as VC6's (msvc-6.00-8168): in Client.exe 323 to
92, in CShell.dll 295 to 77. So the runtime is VC5's. The launcher, the
dedicated server and cdaudio.dll link MFC 4.2 statically too (their class
names end in "42s": AfxWnd42s, ...). We do not hold VC5's MFC libraries
(COMPILERS.md): VC6's nafxcw.lib (msvc-6.00-8168) stands in for them, and
it finds MFC's code before the C runtime in all three. The image's own
code ends where the first runtime member libscan.py finds starts. Until a
binary has a link of ours, that boundary is "provisional", to be pinned
from our .map (which names the library of every function) once there is
one, as nolfsrc did. Library members are packed; a packed stretch just
below the first hit may be runtime too (noted per target).

No middleware is placed yet. The game DLLs and the dedicated server of 2.0
and later report to GameSpy: the source release links Monolith's prebuilt
Misc/GameSpyMgr.lib (package 4 places it, if it is GameSpy's code and not
Monolith's).
"""

REFERENCE = "out/reference"     # build/reference.sh writes it
OUT = "out/progress"            # each run's functions.csv and summary.json
DATA = "progress"               # the recorded baseline and the evidence

# Every hex address cited in these source trees marks the address
# `attempted` in a target with `cites`.
CITED_SRC = []

# No prebuilt static library of the game's is scored yet: every library is
# built from source and scored inside the binaries that link it.
LIBS = []
SHIPPED_LIB = None
SHIPPED_AS = {}
SHIPPED_ENV = None

DRIVER_OBJS = set()

# icl's register-entry stubs (d3d.ren icl 2.4, soft.ren icl 3.0). A static
# function that gets a /Qip register entry starts with a stack entry: one
# `mov reg,[esp+n]` (or `fld dword [esp+n]`) for each argument that goes in
# a register, and then it falls into the register entry, which the callers
# of its own file call directly. Our objects name the stack entry X and the
# register entry `X.`, two symbols in one section, so the scorer scores
# them apart: the 4 to 12 bytes of X are the same in every function with
# the same arguments, and their match made a row "identical" in front of a
# body that is near. These are our stack-entry symbols (each one directly
# in front of its `X.` in its section); `discarded` sets them aside, so
# they pair with nothing. The shipped stack-entry rows are excluded in
# progress/<stem>-screen-exclude.csv, and the body rows are proven starts
# in progress/extent-splits.csv: the body row stands for the function.
# (The stub bytes are thus not counted. A scorer that joins X and X. into
# one function scores them too: out/ren-rows/progress-join-stubs.patch.)
ICL_STUBS_D3D = [
    "common_draw.obj:?d3d_SetupProjectionTerms@@YAXPAUViewParams@@@Z",   # 4 bytes
    "common_init.obj:?d3d_GetSurfaceFormat@@YAHPAUIDirectDrawSurface4@@PAK@Z",   # 8 bytes
    "d3d_draw.obj:?d3d_DeferPoly@@YAXPAUWorldPoly@@@Z",   # 4 bytes
    "d3d_draw.obj:?d3d_SetDrawMode@@YAXH@Z",   # 4 bytes
    "d3d_draw.obj:?d3d_DrawWorldPolies@@YAXH@Z",   # 4 bytes
    "d3d_draw.obj:?d3d_SetD3DMat@@YAXPAUTLMatrix@@PAU_D3DMATRIX@@@Z",   # 8 bytes
    "d3d_draw.obj:?d3d_DrawPolyFlat@@YAXPAUWorldPoly@@@Z",   # 4 bytes
    "d3d_init.obj:?d3d_IsForceMode@@YAHPAD0@Z",   # 8 bytes
    "d3d_optimizedsurface.obj:?d3d_FillOptimizedSurface@@YAHPAUD3DSurface@@PAUTextureFormat@@K@Z",   # 12 bytes
    "d3d_skyobjects.obj:?d3d_DrawSkyPoly@@YAXPAUWorldPoly@@PAUDMatrix@@@Z",   # 8 bytes
    "d3d_surface.obj:?d3d_BlitNormal@@YAXPAUBlitRequest@@@Z",   # 4 bytes
    "d3d_texture.obj:?d3d_GetPaletteData@@YAPAUPaletteData@@PAXH@Z",   # 8 bytes
    "d3d_texture.obj:?d3d_SetTexture@@YAHPAXKK@Z",   # 12 bytes
    "drawgouraud.obj:?d3d_DrawGouraudPoly@@YAXPAUWorldPoly@@@Z",   # 4 bytes
    "drawmodel.obj:?d3d_TransformModelVerts@@YAXP6AXXZP6IXPAUModelVert@@PAUTLVertex@@PAUModelNodeXForm@@@ZP6IX12@Z@Z",   # 12 bytes
    "drawmodel.obj:??0DPlane_t@@QAE@XZ",   # 4 bytes
    "drawmodel_tri.obj:?GetTextureLOD@@YAHH@Z",   # 4 bytes
    "drawmodelshadows.obj:?d3d_DrawModelShadows@@YAXPAUDMatrix@@@Z",   # 4 bytes
    "drawpolygrid.obj:?d3d_DrawPolyGrid@@YAXPAULTObject@@PAUViewParams@@K@Z",   # 12 bytes
    "drawsprite.obj:?d3d_DrawSprite@@YAXPAUViewParams@@PAULTObject@@@Z",   # 8 bytes
    "gdenum.obj:?d3d_EnumDDrawCallback@@YGHPAU_GUID@@PAD1PAX@Z",   # 12 bytes
    "lmpaging.obj:?d3d_AddLMPage@@YAPAULMPage@@PAULMContext@@@Z",   # 4 bytes
    "lmpaging.obj:?d3d_PageInPolyLM@@YAHPAULMContext@@PAKPAULMPoly@@@Z",   # 12 bytes
    "tagnodes.obj:?d3d_ProcessObjectCB@@YAXPAULTObject@@PAX@Z",   # 8 bytes
    "tagnodes.obj:?d3d_TagNodes@@YAXPAUNode@@@Z",   # 4 bytes
    "tagnodes.obj:?d3d_DrawNodes@@YAXPAUNode@@@Z",   # 4 bytes
]
ICL_STUBS_SOFT = [
    "common_draw.obj:?soft_SetupProjectionTerms@@YAXPAUViewParams@@@Z",   # 4 bytes
    "common_init.obj:?soft_GetSurfaceFormat@@YAHPAUIDirectDrawSurface4@@PAK@Z",   # 8 bytes
    "drawmodel.obj:?soft_SetupModelTexture@@YAXMPAK@Z",   # 8 bytes
    "drawpolygrid.obj:?soft_DrawTriList@@YAXPAUClipVert@@PAGH@Z",   # 12 bytes
    "drawpolygrid.obj:?soft_DrawPolyGrid@@YAXPAULTObject@@PAUViewParams@@K@Z",   # 12 bytes
    "drawpolygrid.obj:?soft_GetTriArea@@YAMPAUClipVert@@00@Z",   # 12 bytes
    "drawworldmodel.obj:?soft_GetPolyMipmap@@YAKPAUClipVert@@K@Z",   # 8 bytes
    "drawworldmodel.obj:?soft_LightWMPoly@@YAXPAUWorldPoly@@PAUClipVert@@K@Z",   # 12 bytes
    "drawworldmodel.obj:?soft_DrawWMPoly@@YAXPAUWorldPoly@@PAUViewParams@@HHP6AXPAUSpanEdge@@HHGEHPAUSpanGradients@@@Z@Z",   # 12 bytes
    "gdenum.obj:?soft_EnumDDrawCallback@@YGHPAU_GUID@@PAD1PAX@Z",   # 12 bytes
    "rast_draw.obj:?DrawAffineTriangle@CRasterizer@@QAEXPAUSpanVert@@@Z",   # 4 bytes
    "rast_perspgrad.obj:?GetEdgeRound@CPerspGradients@@QAEXPAJMMMM@Z",   # 4 bytes
    "soft_clip.obj:?soft_DrawNodes@@YAXPAUNode@@K@Z",   # 8 bytes
    "soft_context.obj:??1CSpanDrawer@@UAE@XZ",   # 4 bytes
    "soft_context.obj:?DrawLine@CSpanDrawer@@IAEXPAVCActiveEdgeList@@H@Z",   # 4 bytes
    "soft_context.obj:?DrawSpan@CSpanDrawer@@IAEXJJHPAUSSurf@@@Z",   # 4 bytes
    "soft_model.obj:?soft_TransformModelVerts@@YAXP6IXXZP6IXPAUModelVert@@PAURastVert@@PAUModelNodeXForm@@@ZP6IX12@Z@Z",   # 12 bytes
    "soft_surface.obj:?soft_BlitNormal@@YAXPAUBlitRequest@@@Z",   # 4 bytes
    "soft_texture.obj:?soft_FreeRTexture@@YAXPAURTexture@@@Z",   # 4 bytes
    "tagnodes.obj:?Term@CActiveEdgeList@@QAEXXZ",   # 4 bytes
    "tagnodes.obj:?Term@CEdgeTable@@QAEXXZ",   # 4 bytes
    "tagnodes.obj:?AddEdge@CEdgeTable@@QAEHPAUClipVert@@0PAUSSurf@@MMM@Z",   # 4 bytes
    "tagnodes.obj:?SetupSurf@CEdgeTable@@QAEXPAUSSurf@@PAUClipVert@@HPAUViewParams@@MPAM33@Z",   # 4 bytes
]


def _exact(names):
    """A `discarded` regex that names exactly these module:symbol keys."""
    import re
    return "(?i)^(?:%s)$" % "|".join(re.escape(n) for n in names)

TARGETS = [
    # ---- the engine ----------------------------------------------------
    dict(label="Client.exe", what="the engine", kind="image",
         shipped=REFERENCE + "/Client.exe", stem="Client",
         built="src/engine/client/Release/Client.exe", optional=True,
         # provisional: libcmt.lib from malloc.obj (__nh_malloc, 0x465730)
         # to 0x476210. A second run of libcmt.lib (strupr.obj to
         # ehvecdtr.obj) is at 0x478d90..0x47a51a; the 11 KB between the two
         # runs (0x476210..0x478d90) has C++ unwind funclets and is not in
         # `app` until our .map says whose it is. (One 31-byte hit of
         # strftime.obj at 0x40a6a0 is a coincidence: it is inside the
         # engine's own code.) Lith's dprintf.obj (pulled in by a TRACE in
         # rezmgr.cpp) is at 0x479fc0..0x47a360, after libcmt; its $E
         # stubs pair with ours only when it is in `app`.
         # 0x464b10..0x464e08 is library code and data, not ours: the import
         # thunks of dplayx.lib (`jmp [DPLAYX ordinal 2, 1, 4]`, IAT
         # 0x47b010..0x47b008) and dinput.lib (`jmp [DirectInputCreateA]`,
         # 0x47b000), then c_dfDIJoystick of dinput.lib's dilib3.obj (44
         # DIOBJECTDATAFORMAT rows from 0x464b30, the DIDATAFORMAT at
         # 0x464df0 that points to them).
         app=[(0x00401000, 0x00464b10), (0x00464e08, 0x00465730),
              (0x00479fc0, 0x0047a360)]),
    dict(label="server.dll", what="the engine's server", kind="image",
         shipped=REFERENCE + "/server.dll", stem="server",
         built="src/engine/server/Release/server.dll", optional=True,
         # provisional: libcmt.lib from sqrt.obj (__CIsqrt, 0x1002bf80) to
         # 0x1003d0c0, and again from strupr.obj (0x1003fc40); the stretch
         # between them as in Client.exe. Lith's dprintf.obj: as Client.exe.
         # 0x1002b936..0x1002b948 are the three import thunks of dplayx.lib
         # (`jmp [DPLAYX ordinal 2, 1, 4]`, IAT 0x10042000..0x10042008)
         # between visit_pvs.obj and StdLith: linker code, not ours.
         app=[(0x10001000, 0x1002b936), (0x1002b950, 0x1002bf80),
              (0x10040e60, 0x100411f2)]),
    dict(label="d3d.ren", what="the Direct3D renderer", kind="image",
         shipped=REFERENCE + "/d3d.ren", stem="d3d",
         built="src/engine/d3d/Release/d3d.ren", optional=True,
         # Intel C/C++ 2.4 /O1 (out/engine/survey-ren/REPORT.md). The app
         # code ends at 0x100338c0; then the ddraw thunks, operator delete
         # (0x100338d0), StdLith's struct_bank (0x100338e0, the one cl 8168
         # object), icl-2.4's libm (0x10033a10), libcmt (0x10033cb0)
         app=[(0x10001000, 0x100338c0)],
         discarded=_exact(ICL_STUBS_D3D)),
    dict(label="soft.ren", what="the software renderer", kind="image",
         shipped=REFERENCE + "/soft.ren", stem="soft",
         built="src/engine/soft/Release/soft.ren", optional=True,
         # Intel C/C++ 3.0 /O2 (progress/COMPILERS.md); the same code as
         # Blood II's SOFT.REN (out/engine/survey-ren/REPORT.md).
         # The app code ends at 0x100284b0; then the ddraw thunks,
         # struct_bank (VC5, 0x100284c0), Intel's libm (0x10028630),
         # libcmt (0x10028810)
         app=[(0x10001000, 0x100284b0)],
         discarded=_exact(ICL_STUBS_SOFT)),
    dict(label="SoftSnd.dll", what="the sound driver", kind="image",
         shipped=REFERENCE + "/SoftSnd.dll", stem="SoftSnd",
         built="src/engine/softsnd/Release/SoftSnd.dll", optional=True,
         # the app; libcmt.lib from lldiv.obj (__alldiv, 0x10003b40); the
         # Monolith libraries StdLith + DSndMgr 0x1000eac0..0x10010ce0;
         # libcmt again from log.obj; Lith 0x10012380..0x10012840
         app=[(0x10001000, 0x10003b40), (0x1000eac0, 0x10010ce0), (0x10012380, 0x10012840)]),
    dict(label="cdaudio.dll", what="the CD-audio music driver", kind="image",
         shipped=REFERENCE + "/cdaudio.dll", stem="cdaudio",
         built="src/engine/cdaudio/Release/cdaudio.dll", optional=True,
         # VC5 SP3, MFC 4.2 static. The app code ends at 0x10001cc0 (MFC's
         # from there: 0x10001cc0 is nafxcw except.obj's scalar deleting
         # destructor); libcmt.lib 0x10002250 .. 0x100095b3; lithshared's
         # CRedMgr 0x100095c0 .. 0x10009b80; MFC again to the end
         # (out/engine/survey-ren/REPORT.md)
         app=[(0x10001000, 0x10001cc0), (0x100095b0, 0x10009b80)]),
    dict(label="ima.dll", what="the Interactive Music driver",
         kind="image",
         shipped=REFERENCE + "/ima.dll", stem="ima",
         built="src/engine/ima/Release/ima.dll", optional=True,
         # provisional: libcmt.lib from onexit.obj (0x10002cb0)
         app=[(0x10001000, 0x10002cb0)]),
    dict(label="Launch.dll", what="the engine's command-line helper", kind="image",
         shipped=REFERENCE + "/Launch.dll", stem="Launch",
         built="src/engine/launch/Release/Launch.dll", optional=True,
         # provisional: libcmt.lib from trnsctrl.obj (0x10001fc0)
         app=[(0x10001000, 0x10001fc0)]),
    # ---- the launcher and the dedicated server --------------------------
    dict(label="Shogo.exe", what="the launcher", kind="image",
         shipped=REFERENCE + "/Shogo.exe", stem="Shogo",
         built="src/Shogo/Launcher/Release/Shogo.exe", optional=True,
         # our project src/Shogo/Launcher/Launcher.dsp (VC5 SP3, its MFC).
         # The layout (out/launcher/lib/objmap.txt): the app objects
         # 0x401000 .. 0x4088d0 (Utils.cpp ends 0x4088c4); MFC's inline
         # COMDATs from 0x4088d0; libcmt.lib 0x409040 ..; Monolith's
         # libraries 0x4161f0 .. 0x418070 (CRegMgr, CRegMgr32, CDibMgr, CDib,
         # CDibPal, a music manager: src/lithshared/, scored when they are
         # linked from our source); import thunks, three late libcmt
         # members, MFC's .text$AFX_* from 0x418360; the app's EH funclets
         # (.text$x) 0x4242a0 .. 0x424b14, then MFC's and the dib library's
         #
         # Our link (build/one.sh Launcher) puts the app objects at the
         # retail addresses. Monolith's libraries come to the link as default
         # libraries (#pragma comment(lib) in their headers), thus the .rsp
         # does not name them: `objs` names them here. But progress.py reads
         # `objs` only when there is no .rsp, thus it does not score them
         # yet: their range (0x4161f0 .. 0x418070) is not in `app` until it
         # does. Our map places them from 0x4161f0 in the retail order
         # (RegMgr, RegMgr32, DibMgr, MusicMgr); RegMgr32 is 0x20 bytes
         # shorter than retail (a compiler that we do not hold), thus DibMgr
         # and MusicMgr are 0x20 lower. The app's EH funclets (.text$x
         # 0x4242a0 .. 0x424b14; ours 0x30 lower) have no names in our map,
         # thus they are not in `app` either.
         objs=["src/Shogo/Launcher/Release/*.obj",
               "src/lithshared/RegMgr/Release/RegMgr.lib",
               "src/lithshared/RegMgr32/Release/RegMgr32.lib",
               "src/lithshared/DibMgr/Release/DibMgr.lib",
               "src/lithshared/MusicMgr/Release/MusicMgr.lib"],
         app=[(0x00401000, 0x004088d0)]),
    dict(label="ShogoSrv.exe", what="the dedicated server", kind="image",
         shipped=REFERENCE + "/ShogoSrv.exe", stem="ShogoSrv",
         built="src/Shogo/ShogoServ/Release/ShogoSrv.exe", optional=True,
         # MFC 4.2, static (VC5 SP3's nafxcw.lib). Pinned from our .map:
         # the application ends with Utils.obj (TimeToString, 0x4083a0);
         # nafxcw.lib starts at 0x4084a0 (apphelpx.obj's AfxGetMainWnd, then
         # inline COMDATs of appcore, thrdcore, dlgcore, wincore, sockcore,
         # afxstate and occmgr.obj's $E initializers; no 16-byte alignment)
         # and goes to 0x40de37; libcmt.lib from onexit.obj (0x40de40) to
         # 0x41b0ff; nafxcw.lib again after that
         app=[(0x00401000, 0x004084a0)],
         # our link lays out .text as the retail one: every byte of .text
         # and .rsrc is retail's (the image has no .reloc). .rdata (157
         # bytes) and .data (191) differ only in the RTTI descriptors,
         # interface maps and vtables of two MFC objects (occsite.obj,
         # olemsgf.obj), which no application function names
         # (progress/COMPILERS.md, "Gaps"); the header in the time stamp.
         # So each function is also compared byte for byte, with nothing
         # masked, with our link at its own address
         linked_oracle="same-address"),
    # ---- the game ------------------------------------------------------
    dict(label="CShell.dll", what="the game: client", kind="image",
         shipped=REFERENCE + "/CShell.dll", stem="CShell",
         built="src/Shogo/Shogo/CShell.dll", optional=True,
         # pinned from our .map: the first runtime function our link
         # places is libcmt.lib's fpinit.obj (__fpmath, retail 0x10058fc0;
         # libscan.py found ftol.obj, 0x10059020, first). Four hits of
         # VC5's libcpmt.lib (locale facets' destructors, 0x100305e0) are
         # template code inside the game's own
         app=[(0x10001000, 0x10058fc0)],
         # our link lays the image out as the retail one: every byte of
         # .text, .rdata, .data and .reloc is retail's (the header is not:
         # progress/COMPILERS.md, "The linker"). So each function is also
         # compared byte for byte, with nothing masked, with our link at
         # its own address: the $E initializers and the jmp thunks too
         linked_oracle="same-address"),
    dict(label="Object.lto", what="the game: server objects", kind="image",
         shipped=REFERENCE + "/Object.lto", stem="Object",
         built="src/Shogo/Shogo/Object.lto", optional=True,
         # pinned from our .map: the first runtime function our link
         # places is libcmt.lib's delete.obj (operator delete, retail
         # 0x1006dc90; libscan.py found trnsctrl.obj, 0x1006dca0, first)
         app=[(0x10001000, 0x1006dc90)],
         # our link lays the image out as the retail one: every byte of
         # .text, .rdata, .data and .reloc is retail's (the header is not:
         # progress/COMPILERS.md, "The linker"). So each function is also
         # compared byte for byte, with nothing masked, with our link at
         # its own address: the $E initializers and the jmp thunks too
         linked_oracle="same-address"),
    # ---- resources -----------------------------------------------------
    dict(label="DE_Msg.dll", what="the engine's messages", kind="resources",
         shipped=REFERENCE + "/DE_Msg.dll", stem="DE_Msg",
         built="src/built/Release/DE_Msg/DE_Msg.dll", optional=True),
    dict(label="CRes.dll", what="the game's client resources", kind="resources",
         shipped=REFERENCE + "/CRes.dll", stem="CRes",
         built="src/Shogo/Shogo/CRes.dll", optional=True),
    dict(label="SRes.dll", what="the game's server resources", kind="resources",
         shipped=REFERENCE + "/SRes.dll", stem="SRes",
         built="src/Shogo/Shogo/SRes.dll", optional=True),
]
