# Client.exe and server.dll: the layout and the work split

This file tells the writing agents of Client.exe and server.dll (LithTech
1.0, Shogo 2.2) where the sources are, how they build, which headers they
share, and which package has which files. The base is the survey
(docs/surveys/engine-client-server.md, its section 5). Read
out/engine/BRIEF.md first: its rules apply.

## 1. The layout

| Directory | Content |
|---|---|
| src/engine/shared/ | The 42 files (and two new ones, packet.cpp and s_net.cpp) that are in both binaries. One source gives two objects: Client.exe (/O2) and server.dll (/O1). |
| src/engine/client/ | The 25 files (and load_pcx.cpp) that only Client.exe has, and Client.dsp. |
| src/engine/server/ | server_interface.cpp (server.dll only) and server.dsp. |
| src/engine/inc/ | The common internal headers (section 3). |
| src/engine/lib/StdLith, RezMgr, Lith/ | The three static libraries, each with its own .dsp. They are complete: every retail function is identical. |

All sources are in the retail link order (alphabetical) in the .dsp
files. Every stand-in source gives its address ranges in its first
comment. Some file names are ours: they keep the alphabetical order (see
the notes of P1, P6 and P8). Change a name when the evidence gives the
real one.

## 2. The build

- The compiler is the hybrid of the game DLLs (ext/toolchains/msvc-6.00-8168-c1xx7307,
  /D_MSC_VER=1100, VC5 SP3's headers and libraries): build/build.mk's
  default CL and ENV_GAME.
- Client.dsp: `/nologo /MT /W3 /O2`, Application. server.dsp: `/nologo /MT /W3 /O1`,
  DLL. No /GX. /O1 and /O2 include /Gf /Gy: the string literals are shared
  between objects (one "DE_INVALIDPARAMS" at Client 0x48012c for all files).
- Defines: Client.dsp gives `LT_CLIENT_BUILD`, server.dsp gives
  `LT_SERVER_BUILD`. A shared function whose two copies differ has an
  `#ifdef` of these (example: dsi_PrintToConsole in dsys_interface.cpp).
  These names are ours.
- Include path: ..\inc, ..\shared, src/Shogo/AppHeaders, src/Shogo/Misc
  (server_interface.h), ..\lib\StdLith, ..\lib\RezMgr, ..\lib\Lith.
- The libraries: `/nologo /MT /W3 /GX /O2`. Both binaries link StdLith,
  RezMgr and Lith (workspace dependencies), and Miles' mss32dec.lib
  (build/build.mk XLIBS_Client, XLIBS_server).
- Each project has its own Release directory, so the two objects of a
  shared source do not collide:
    build/one.sh src/engine/client/Release/csbase.obj src/engine/server/Release/csbase.obj
    python3 ext/tools/fndiff.py 0x4171c0 src/engine/client/Release/csbase.obj WriteToMessageFloat --image=out/reference/Client.exe
    python3 ext/tools/fndiff.py 0x10004859 src/engine/server/Release/csbase.obj WriteToMessageFloat --image=out/reference/server.dll
- Link: `build/one.sh Client` and `build/one.sh server`. Both link now.
- **The two .dsp files are shared by all packages.** Edit only the lines
  of your own files (add, rename or remove one source entry), in the link
  order. Do not rewrite or reformat a .dsp.
- **shared/_linkstubs.cpp** is not a retail file. It holds stand-in
  definitions (dalloc, dfree, g_DebugLevel, g_ReturnErrString,
  g_pServerMgr, CServerMgr::Init/Term, ...) so that the binaries link
  while their files are stand-ins. When you write the real definition,
  remove its stand-in there (a duplicate symbol tells you if you forget).
- A scratch compile with the project flags, outside the tree:
  `out/engine/lead-cs/hdrtest.sh client|server <file.cpp>` (objects in
  out/engine/lead-cs/ht/client or ht/server).

## 3. The common headers (src/engine/inc)

Every engine source includes `bdefs.h` first. Each structure field gives
its offset and the retail function that proves it. Fields that are not
known are `m_Unknown_0x..`. Each structure with a proven size has a
compile-time size check. The headers are not complete: add members and
methods as your code proves them, and keep the proof comments. If you
change a header that other packages use, keep the offsets and say so in
your report.

| Header | Content |
|---|---|
| bdefs.h | The base header. windows.h, the C library, the SDK (basedefs_de.h, with DIRECTENGINE_COMPILE: the engine sees the SDK as C; proven by ClientShellDE calls), StdLith. `#define DObject LTObject` (HOBJECT is LTObject*). dalloc/dfree. g_DebugLevel, g_ReturnErrString ("DE ERROR: %s returned %s (%s)", the first .data item), dsi_OnReturnError, dsi_PrintToConsole. The error macros RETURN_ERROR(level, fn, err) (pushes " ", "#err", "#fn", g_ReturnErrString), RETURN_ERROR_PARAM, GENERATE_ERROR, CHECK_PARAMS. |
| de_objects.h | LTObject (0x128) and its kinds: ModelInstance 0x180, WorldModel 0x1ac, Container 0x1b0, Sprite 0x148, Light 0x12c, Camera 0x150, ParticleSystem 0x1c8, PolyGrid 0x1178, LineSystem 0x19c; ClientData (0x44), SObjData (0x4c, the server part), Attachment (0x28), the trackers. LTObject must stay a `class`. |
| de_world.h | WorldBsp 0x168, Node 0x34, Leaf 0x30, Surface 0x5c, WorldPoly (0x44 + n*0x18), Vertex, ObjectTreeNode, WorldData 0x14, MainWorld 0xcc. |
| objectmgr.h | ObjectMgr (0x218: the object banks and lists per type), ObjectTypeFns, g_ObjectTypeFns. |
| console.h | ConsoleState (0x4c), LTCommandVar (0x24), LTEngineVar (20 bytes: the 70-entry table), LTCommandStruct (12 bytes), LTExtraCommandStruct; the cc_ functions with both addresses; con_PrintString. |
| filemgr.h | FileTree, LTFindInfo, BaseFileStream (DStream; Dos/Rez streams), UsedFile, ServerFileMgr (0x38), FileTreeLink, FileRef, FileIdentifier, ClientFileMgr (0xe78). |
| clientmgr.h | CClientMgr (0x10b8; Client only): the ClientDE instance, the shell, the net manager, the sound and music members, the ObjectMgr, the frame time, the console mirror, the input, the file manager, the resource trees. g_pClientMgr. |
| clientshell.h | CClientShell (0xb4; a CNetHandler): the server manager pointer, the world, the client manager, the game time. |
| servermgr.h | CServerMgr (0x820; a CNetHandler): the world, the time, the CNetMgr (+0x220), the clients, the class manager (+0x344), the banks, the objects, the ServerDE instance, the ObjectMgr, the file manager, the console state, the app handler (+0x81c). Inline constructor and destructor (proven). g_pServerMgr. |
| s_client.h | Client (0x2d8): the server's record of a client. ClientRef, ObjInfo, CLIENT_ / CFLAG_ values. |
| classmgr.h, classbind.h | CClassMgr (0x34), CClassData (0x3c), ClassBindModule (0x14), the cb_ functions. |
| motion.h | MotionInfo (0x40). |
| server_interface_impl.h | MyServerInterface (0xc): the 27 ServerInterface functions in vtable order. g_ServerInterface. |
| netmgr.h | CNetHandler (the base of CClientShell and CServerMgr: DisconnectNotify has ONE argument), CBaseConn (0xa0), CBaseDriver (0x50, 26 virtuals; a slot table per driver), CNetMgr (at least 0xd4), CSentPacket, CNetQueue, CRateTracker. |
| packet.h | CRefObject, CPacket (0x5c, with the inline ReadType/WriteType overrun checks), CPacketRef. |
| ltmessage.h | LMessageImpl (0x2c, the 33 LMessage virtuals), CMsgObjectIO. |
| packetdefs.h | The SMSG_ / CMSG_ ids (Shogo's numbers differ from 3.x) and the two handler tables. |

The proofs (scratch sources with identical functions that you can take
over into your files) are in out/engine/lead-cs/ht/a (objects, world),
ht/b (server managers; its sources include "inc2/..." copies: use the
real headers), ht/c (console, files, client managers), ht/d (packets,
messages, net). Section 5 lists them per package.

## 4. Facts for all packages

- The parameter check of every interface function is RETURN_ERROR
  (bdefs.h). The function name string is the name in the string
  ("ClientDE::SetupEuler"), not the C++ name of our class.
- The engine's ClientDE implementation is class CLTClient (the 3.x name)
  in clientde_impl.cpp. ServerDE's is in serverde_impl.cpp.
- The linker folds identical functions (/OPT:ICF), also across files and
  with library code: a function-list row can be the shared copy of many
  functions (an empty `ret`, a `return 0`). Compare the function, not the
  address of its callers.
- The static initializer table (.CRT$XCU: Client 0x480004.., server
  0x10046004..) gives, in link order, the files that have static objects
  with constructors. Client: clientde_impl (3), collision (5), console,
  de_file (2), de_mainworld (2), de_objects (2), dplaydriver, errorlog (2),
  game_serialize (5), input (2), moveobject, netmgr, parse_world_info,
  serverde_impl (3), sound, text_mgr, timemgr, then the libraries. server:
  collision (5), de_file (2), de_mainworld (2), de_objects (2),
  dplaydriver, filetransfer (2), game_serialize (4), impl_common,
  moveobject, netmgr, parse_world_info, server_interface, serverde_impl (3),
  servermgr, timemgr. Use it to check file boundaries.
- Function-list rows can be wrong (see each package's notes, and the
  brief). The first agent of each package checks the first and last
  function of each file.
- Globals that the header agents found (name: Client, server):
  g_DebugLevel 0x489d10, 0x1004d8d0; g_ReturnErrString 0x4800d0,
  0x100460d0; g_bBreakOnError 0x489d7c, -; g_pServerMgr 0x48c6a8,
  0x1004e570; g_pClassMgr 0x48c6ac, 0x1004e574; g_ServerInterface -,
  0x1004e4a8; g_pClientMgr 0x48a898, -; g_pCurClientShell 0x48a8a0, -;
  g_ClientConsoleState 0x48af78, -; g_EngineVars 0x482800, 0x10046ce0;
  g_ServerConsoleCommands 0x484330, 0x10048258; g_ClientConsoleCommands
  0x4815f0, -; g_ObjectTypeFns 0x4840b0, 0x10048088; g_CurFrameCode
  0x484098, 0x10048070; g_ShellHandlers 0x48c6b0, -; g_ServerHandlers
  0x48c20c, 0x1004e0a4. The headers give their types.

## 5. The packages

Eleven packages, as in the survey. Each package has whole files and one
address range in each binary (P1 has two in Client.exe). A package with a
shared file matches **both** copies of each function: the Client copy
(/O2) and the server copy (/O1). Do not give the two copies to two
agents. Function counts are the survey's rows (some rows are wrong).
"Jupiter" is the LithTech 3.x source (~/src/nolf2src/src/Engine/runtime:
original names); "NOLF" is ~/src/nolfsrc/src/engine (names ours). AVP2's
engine (~/src/avp2src/src/engine) and Blood II's binaries
(~/src/blood2src/out/reference, out/engine/survey-cs/b2*.dis, b2match.json)
are more witnesses.

### P1: animation trackers, binding, classes, the client program and its managers

Ranges: Client 0x401000..0x404a70 and 0x40d980..0x411ad0; server 0x10001000..0x10001a2f. Functions: 195 in Client.exe, 32 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| shared/animtracker.cpp | 0x401000..0x401467 | 11 | 0x10001000..0x100013ad | 10 | (trk_ functions) | modelinstance code |
| shared/bindmgr.cpp | 0x401470..0x401603 | 7 | 0x100013ad..0x1000145f | 4 | kernel/src/sys/win/bindmgr.cpp | server/counter.cpp (part) |
| client/c_unknown.cpp | 0x401610..0x402823 | 36 | - | - | none | lithtech/clienttexmgr.cpp (part) |
| shared/classbind.cpp | 0x402830..0x402a71 | 6 | 0x1000145f..0x10001544 | 2 | shared/src/classbind.cpp | server/counter.cpp |
| shared/classmgr.cpp | 0x402a80..0x403181 | 15 | 0x10001544..0x10001a2f | 16 | server/src/classmgr.cpp | server/counter.cpp |
| client/client.cpp | 0x403190..0x403e91 | 6 | - | - | kernel/src/sys/win/client.cpp | lithtech/clientwin.cpp |
| client/client_filemgr.cpp | 0x403ea0..0x404784 | 17 | - | - | client/src/client_filemgr.cpp | lithtech/clientwin.cpp (AVP2: clientfilemgr.cpp) |
| client/client_ticks.cpp | 0x404790..0x404a6e | 4 | - | - | client/src/client_ticks.cpp | none |
| client/clientmgr.cpp | 0x40d980..0x40ff2c | 54 | - | - | client/src/clientmgr.cpp | lithtech/clientmgr2.cpp, clientmgr3.cpp, startload.cpp |
| client/clientshell.cpp | 0x40ff30..0x4111ea | 28 | - | - | client/src/clientshell.cpp | lithtech/clientshell.cpp |
| client/cmoveabstract.cpp | 0x4111f0..0x411ac8 | 11 | - | - | client/src/cmoveabstract.cpp | lithtech/clientmgr2.cpp |

Headers: bdefs.h, classbind.h, classmgr.h, clientmgr.h, clientshell.h, servermgr.h (CClientShell::CreateServerMgr), netmgr.h, filemgr.h (client_filemgr.cpp), de_objects.h, motion.h, console.h.

Notes:

- Two Client ranges: the first four files of the alphabet, then clientmgr.cpp, clientshell.cpp and cmoveabstract.cpp after clientde_impl.cpp (P2).
- c_unknown.cpp is the survey's `?b-c` file (Client only; CPacket writes and `obj_WarnLargeDims`). Its name only keeps the alphabetical order. Find the real name.
- classbind.cpp in server.dll runs to 0x100015bb, not 0x10001544 (header agent B).
- client.cpp has a STAND-IN WinMain so that Client.exe links. Replace it.

### P2: the ClientDE implementation

Ranges: Client 0x404a70..0x40d980. Functions: 288 in Client.exe, 0 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| client/clientde_impl.cpp | 0x404a70..0x40d97b | 288 | - | - | client/src/clientde_impl.cpp + winclientde_impl.cpp | lithtech/clientinterface.cpp |

Headers: bdefs.h, clientmgr.h, clientshell.h, de_objects.h, de_world.h, objectmgr.h, console.h, filemgr.h, ltmessage.h, packet.h.

Notes:

- clientde_impl.cpp has CLTClient::GetRotationVectors (0x406220) and SetupEuler (0x4062a0), identical. Add the other ClientDE virtuals to class CLTClient in vtable order.
- Client 0x40ab50 (ConParse::Parse, the twin of server 0x10004614) is inside this range: check if it belongs here.
- Scratch functions to take over: out/engine/lead-cs/ht/a/a_t2.cpp (object functions 0x4097c0..0x40a4c0), ht/c/c_cmgr.cpp (0x408fd0..0x4090f0).

### P3: collision and the console (all packages call the console: start it first)

Ranges: Client 0x411ad0..0x4170b0; server 0x10001a2f..0x100047b5. Functions: 131 in Client.exe, 58 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| shared/collision.cpp | 0x411ad0..0x414211 | 31 | 0x10001a2f..0x10003e38 | 36 | shared/src/collision.cpp | lithtech/csvis.cpp, server/worldsim.cpp |
| shared/console.cpp | 0x414220..0x416238 | 61 | 0x10003e38..0x100047b5 | 22 | client/src/sys/win/winconsole_impl.cpp, shared/src/concommand.cpp | lithtech/clientconsole.cpp, server/console.cpp |
| client/consolecommands.cpp | 0x416240..0x4170a3 | 39 | - | - | client/src/consolecommands.cpp | lithtech/ccclient.cpp |

Headers: bdefs.h, console.h, de_objects.h, de_world.h, clientmgr.h, servermgr.h (the console state of each side).

Notes:

- Start this package first: every package calls the console.
- Client 0x414220 is collision code: console.cpp starts at 0x414440 (header agent C).
- Scratch functions to take over: ht/c/c_con.cpp (cc_AddString, cc_AddConsoleVar, cc_FindEngineVar, cc_SetEngineVar, cc_InitState, cc_AddCommand, cc_RemoveCommand, cc_FindConsoleVar, cc_PrintVarDescription; both builds). cc_UpperStrcmp must be `inline` (Client inlines it, server does not).
- `_linkstubs.cpp` holds con_PrintString and g_bBreakOnError: remove them when you write them.

### P4: counters, CSBase, files, the main world, memory, objects, Smacker, demos, DirectPlay

Ranges: Client 0x4170b0..0x4201b0; server 0x100047b5..0x1000a713. Functions: 235 in Client.exe, 221 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| shared/counter.cpp | 0x4170b0..0x41719e | 6 | 0x100047b5..0x10004847 | 5 | (counter) | server/counter.cpp |
| shared/csbase.cpp | 0x4171a0..0x417ba4 | 35 | 0x10004847..0x100050ff | 32 | none (CSBase removed in 3.x) | server/csbase.cpp |
| shared/de_file.cpp | 0x417bb0..0x41891e | 31 | 0x100050ff..0x10005b56 | 35 | kernel/io/src/sys/win/de_file.cpp | server/fsstream.cpp |
| shared/de_mainworld.cpp | 0x418920..0x41b66d | 30 | 0x10005b56..0x10007d84 | 29 | world/src/world_shared_bsp.cpp | server/commonmodel.cpp |
| shared/de_memory.cpp | 0x41b670..0x41b8da | 13 | 0x10007d84..0x10007ee7 | 9 | (de_memory) | server/dalloc.cpp |
| shared/de_objects.cpp | 0x41b8e0..0x41bef1 | 14 | 0x10007ee7..0x100088bb | 19 | shared/src/de_objects.cpp | server/objtypes.cpp (part) |
| client/de_smacker.cpp | 0x41bf00..0x41caf5 | 8 | - | - | none | lithtech/smackvideo.cpp (other API) |
| shared/debugging.cpp | 0x41cb00..0x41cb39 | 1 | 0x100088bb..0x100088ed | 1 | - | - |
| client/demomgr.cpp | 0x41cb40..0x41d34a | 12 | - | - | none | lithtech/demodtx.cpp |
| shared/dplaydriver.cpp | 0x41d350..0x4201a2 | 85 | 0x100088ed..0x1000a713 | 91 | none | none |

Headers: bdefs.h, de_objects.h, de_world.h, objectmgr.h, filemgr.h (de_file.cpp), netmgr.h (dplaydriver.cpp), packet.h, ltmessage.h (csbase.cpp), clientmgr.h (demomgr.cpp).

Notes:

- csbase.cpp has CSBase::WriteToMessageFloat and WriteToMessageByte, identical in both binaries.
- de_memory.cpp: dalloc Client 0x41b800 / server 0x10007e4a, dalloc_z Client 0x41b880, dfree Client 0x41b8b0 / server 0x10007ec9. The first function of the survey's range (0x41b670) looks like de_mainworld code. `_linkstubs.cpp` has stand-in dalloc/dfree.
- de_objects.cpp starts with a Node constructor (server 0x10007ef9) and the static NODE_IN / NODE_OUT initializers.
- Scratch: ht/a/a_t1.cpp obj_UnlinkFromWorld (server 0x10008313); ht/c/c_fm.cpp df_GetTreeType (0x417e60 / 0x100052ef).

### P5: the system interface, DTX, error log, file transfer, save games, the common interface

Ranges: Client 0x4201b0..0x42aae0; server 0x1000a713..0x10010fa3. Functions: 218 in Client.exe, 177 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| shared/dsys_interface.cpp | 0x4201b0..0x4212fa | 38 | 0x1000a713..0x1000ada6 | 11 | kernel/src/sys/win/dsys_interface.cpp | lithtech/clientdsi.cpp, server/dsi.cpp |
| client/dtxmgr.cpp | 0x421300..0x421812 | 3 | - | - | shared/src/dtxmgr.cpp | lithtech/demodtx.cpp |
| client/dutil.cpp | 0x421820..0x421e13 | 13 | - | - | - | lithtech/clientdsi.cpp (part) |
| client/errorlog.cpp | 0x421e20..0x421f5a | 9 | - | - | client/src/errorlog.cpp | lithtech/clientdsi.cpp |
| shared/filetransfer.cpp | 0x421f60..0x422d7e | 27 | 0x1000ada6..0x1000b6d5 | 32 | (ftclient, ftserv) | lithtech/ftclient*, server/ftserv* |
| shared/game_serialize.cpp | 0x422d80..0x4269f7 | 61 | 0x1000b6d5..0x1000e1ab | 32 | server/src/game_serialize.cpp | server/saveio.cpp, savrest.cpp, lithtech/savobj.cpp |
| shared/impl_common.cpp | 0x426a00..0x42aad2 | 67 | 0x1000e1ab..0x10010fa3 | 102 | shared/src/shared_iltcommon.cpp, shared_iltphysics.cpp | server/commonphysics.cpp, sharedcommon.cpp |

Headers: bdefs.h, servermgr.h, clientmgr.h, console.h, filemgr.h, packet.h, ltmessage.h, de_objects.h, de_world.h, classmgr.h (game_serialize.cpp).

Notes:

- dsys_interface.cpp has dsi_OnReturnError (Client 0x4202e0; server 0x1001d6f4, a shared `ret`) and dsi_PrintToConsole (Client 0x421240, server 0x1000ad1d), identical. One function, two bodies (LT_CLIENT_BUILD / LT_SERVER_BUILD).
- filetransfer.cpp is the survey's `?ftclient-ftserv` (one shared range in each binary). It can be two files (ftclient, ftserv): split it if the evidence shows a boundary.
- `_linkstubs.cpp` holds dsi_InitResources / dsi_TermResources (server 0x1000a8c9 / 0x1000a92c, names ours).

### P6: input, interface helpers, LASM, messages, the local driver, memory watch, models

Ranges: Client 0x42aae0..0x436b50; server 0x10010fa3..0x100151a5. Functions: 217 in Client.exe, 139 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| client/input.cpp | 0x42aae0..0x42e18d | 47 | - | - | kernel/src/sys/win/input.cpp | lithtech/clientinput.cpp |
| client/interface_helpers.cpp | 0x42e190..0x42f521 | 13 | - | - | kernel/src/sys/win/interface_helpers.cpp | lithtech/diblit.cpp, cissurf.cpp |
| shared/lasm.cpp | 0x42f530..0x4314ed | 51 | 0x10010fa3..0x100128c5 | 50 | none | none |
| shared/lmessage.cpp | 0x4314f0..0x4335f4 | 38 | 0x100128c5..0x10012c4f | 17 | (lmessage) | lithtech/lmessage.cpp |
| shared/localdriver.cpp | 0x433600..0x433f01 | 21 | 0x10012c4f..0x100135c3 | 35 | kernel/net/src/localdriver.cpp | server/localdriver.cpp |
| client/memorywatch.cpp | 0x433f01..0x43426c | 8 | - | - | client/src/memorywatch.cpp | none |
| shared/model.cpp | 0x434270..0x436b45 | 39 | 0x100135c3..0x100151a5 | 37 | model/src/model.cpp | server/commonmodel.cpp, lithtech/modchunk.cpp |

Headers: bdefs.h, ltmessage.h, packet.h, netmgr.h (localdriver.cpp), console.h (lasm.cpp), de_objects.h (model.cpp), clientmgr.h (input.cpp).

Notes:

- lmessage.cpp is the survey's `ltmessage.cpp` (renamed for the alphabetical order). Header agent D: the LMessage code is Client 0x431ba0..0x43363a; Client 0x4314f0..0x431b98 is container code of another file; Client 0x433640 and 0x4337c0 are a PCX loader (new stand-in client/load_pcx.cpp); localdriver.cpp starts at 0x4337d0.
- Two localdriver functions (Client 0x433e10, 0x433e80) have ebp frames: compiled without optimization (#pragma optimize?).
- Scratch: ht/d/d_after.cpp, d_packet.cpp (LMessageImpl functions, both builds).

### P7: physics (move object), music, the net manager, the object manager, world info, rendering

Ranges: Client 0x436b50..0x442b00; server 0x100151a5..0x1001b20c. Functions: 221 in Client.exe, 164 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| shared/moveobject.cpp | 0x436b50..0x43bd6d | 37 | 0x100151a5..0x1001823f | 34 | shared/src/moveobject.cpp | server/worldsim.cpp, lithtech/csvis.cpp |
| client/musicdriver.cpp | 0x43bd70..0x43be9a | 3 | - | - | kernel/src/sys/win/musicdriver.cpp | lithtech/wmrotate.cpp |
| shared/netmgr.cpp | 0x43bea0..0x43ee10 | 71 | 0x1001823f..0x1001a0f2 | 68 | kernel/net/src/netmgr.cpp | server/netmgr.cpp |
| shared/objectmgr.cpp | 0x43ee10..0x43f724 | 34 | 0x1001a0f2..0x1001aad9 | 34 | shared/src/objectmgr.cpp | server/objtypes.cpp |
| shared/parse_world_info.cpp | 0x43f724..0x440758 | 37 | 0x1001aad9..0x1001b20c | 28 | shared/src/parse_world_info.cpp | lithtech/cltrest.cpp |
| client/render.cpp | 0x440760..0x442af9 | 39 | - | - | kernel/src/sys/win/render.cpp | lithtech/clientrender.cpp |

Headers: bdefs.h, de_objects.h, de_world.h, objectmgr.h, netmgr.h, packet.h, motion.h, clientmgr.h (render.cpp).

Notes:

- packet.cpp is new (header agent D): Client about 0x43fc40..0x4401f2. objectmgr.cpp: om_CreateObject (Client 0x43f6d0) runs to 0x43f8df, and server 0x1001aad9..0x1001ad5f is objectmgr code (header agent A). Thus parse_world_info.cpp starts later than the survey says in both binaries. Check the order objectmgr, packet, parse_world_info.
- The CRateTracker functions (Client 0x4418f0..0x441964) are inside the survey's render.cpp range: probably a file of their own (a name between parse_world_info and render).
- Scratch: ht/d/d_netmgr.cpp (CNetMgr GetServiceList, GetSessionList, GetSessionName, GetTcpIpAddress, Term, InitDrivers, TermDrivers); ht/a/a_t1.cpp (om_ClearSerializeIDs, the type Init/GetCenter/GetRadius functions).

### P8: the server's clients, console commands, objects, demos, extra data, files, and server_interface.cpp

Ranges: Client 0x442b00..0x44b490; server 0x1001b20c..0x10020f1a. Functions: 147 in Client.exe, 194 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| shared/s_client.cpp | 0x442b00..0x44650c | 55 | 0x1001b20c..0x1001d2ec | 51 | server/src/s_client.cpp | server/smgr.cpp |
| shared/s_concommand.cpp | 0x446530..0x4490de | 37 | 0x1001d2ec..0x1001e91a | 41 | server/src/s_concommand.cpp | server/console.cpp |
| shared/s_object.cpp | 0x4490e0..0x44a0ab | 17 | 0x1001e91a..0x1001f5c9 | 21 | server/src/s_object.cpp | server/servermodel.cpp |
| shared/server_demo.cpp | 0x44a0b0..0x44a8f0 | 17 | 0x1001f5c9..0x1001fc6e | 17 | none | none |
| shared/server_extload.cpp | 0x44a8f0..0x44ae28 | 6 | 0x1001fc6e..0x100200d3 | 6 | server/src/server_extradata.cpp (part) | server/serverengine.cpp |
| shared/server_extradata.cpp | 0x44ae30..0x44af8b | 4 | 0x100200d3..0x10020200 | 4 | server/src/server_extradata.cpp | server/servercommon.cpp |
| shared/server_filemgr.cpp | 0x44af90..0x44b48c | 11 | 0x10020200..0x100205eb | 11 | server/src/server_filemgr.cpp | server/fsstream.cpp (part) |
| server/server_interface.cpp | - | - | 0x100205eb..0x10020f1a | 43 | kernel/src/server_interface.cpp | server/servermgr.cpp |

Headers: bdefs.h, servermgr.h, s_client.h, server_interface_impl.h, de_objects.h, console.h, filemgr.h, packet.h, packetdefs.h, classmgr.h.

Notes:

- server_interface.cpp (server only) has CreateServer (0x10020bf3) and DeleteServer (0x10020e51), exported, identical; the inline CServerMgr constructor (0x10020c96) and destructor (0x10020dd4) from servermgr.h are identical too. Its 27 ServerInterface functions are STAND-INs: four are identical in ht/b/b_smgr2.cpp.
- s_net.cpp is new (header agents B and D): server about 0x1001d973..0x1001e9db (the CServerMgr CNetHandler virtuals, then the CMSG_ handlers from 0x1001e6cd). The survey gave this code to s_concommand.cpp and s_object.cpp. Locate it in Client.exe.
- server_demo.cpp and server_extload.cpp are the survey's `?serverdemo` and `?server_load` (renamed for the alphabetical order: they must sort between s_object and server_extradata).
- Client.exe has its own operator new / delete (s_client.cpp, Client only); server.dll uses libcmt's. The linker folds them with s_concommand.cpp's sm_ConsoleAlloc / sm_ConsoleFree (same bytes) and keeps those copies, at 0x446510 / 0x446520: s_concommand.cpp starts at 0x446510.

### P9: the ServerDE implementation

Ranges: Client 0x44b490..0x451a90; server 0x10020f1a..0x10025826. Functions: 201 in Client.exe, 207 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| shared/serverde_impl.cpp | 0x44b490..0x451a87 | 201 | 0x10020f1a..0x10025826 | 207 | server/src/serverde_impl.cpp | server/servermessage.cpp, smgr.cpp |

Headers: bdefs.h, servermgr.h, s_client.h, de_objects.h, de_world.h, objectmgr.h, classmgr.h, ltmessage.h, console.h.

Notes:

- Scratch: ht/a/a_t1.cpp (GetObjectUserFlags, GetObjectFlags, GetObjectPos, GetObjectScale, Get/SetBlockingPriority, HandleToObject, SetNextUpdate: server), ht/b/b_smgr2.cpp (GetServerFlags, SetServerFlags, GetTime, GetFrameTime, GetGameInfo, GetClientID, Set/GetClientUserData, GetNextClientRef: server).

### P10: the server manager, object setup, shell binding, the client's net handler, move abstract, sound

Ranges: Client 0x451a90..0x45feb0; server 0x10025826..0x10028b14. Functions: 255 in Client.exe, 96 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| shared/servermgr.cpp | 0x451a90..0x455454 | 77 | 0x10025826..0x100286d4 | 78 | server/src/servermgr.cpp | server/smgr.cpp, smgrnew.cpp, lithtech/cmodelload.cpp |
| client/setupobject.cpp | 0x455460..0x455a3a | 10 | - | - | client/src/setupobject.cpp | lithtech/cmodelload.cpp |
| shared/shellbind.cpp | 0x455a40..0x455bd7 | 6 | 0x100286d4..0x100287c0 | 3 | none | server/counter.cpp |
| client/shellnet.cpp | 0x455be0..0x459f5c | 43 | - | - | client/src/shellnet.cpp | lithtech/cchandler.cpp, ccobj.cpp |
| shared/smoveabstract.cpp | 0x459f60..0x45a2e1 | 10 | 0x100287c0..0x10028b14 | 15 | server/src/smoveabstract.cpp | server/spritecontrol.cpp |
| client/sound.cpp | 0x45a2f0..0x45feae | 109 | - | - | sound/src/soundmgr.cpp | lithtech/clientsoundmgr.cpp, clientsoundinst.cpp |

Headers: bdefs.h, servermgr.h, clientmgr.h, clientshell.h, classbind.h, classmgr.h, netmgr.h, packet.h, packetdefs.h, motion.h.

Notes:

- servermgr.cpp: CServerMgr::SetupGlobals (server 0x10026d1a, Client 0x4532b0), GetErrorCode, GetErrorString are in ht/b/b_smgr2.cpp. `_linkstubs.cpp` holds stand-ins of g_pServerMgr, CServerMgr::Init/Term and the three CNetHandler virtuals (these three are s_net.cpp's, P8).
- shellnet.cpp fills the server-to-client handler table (Client 0x48c6b0): packetdefs.h has the ids.

### P11: sound tracks, sprites, strings, TCP/IP, text, time, PVS

Ranges: Client 0x45feb0..0x464b10; server 0x10028b14..0x1002b936. Functions: 104 in Client.exe, 98 in server.dll.

| File | Client.exe | C fns | server.dll | S fns | Jupiter (3.x) | NOLF (1.5) |
|---|---|---|---|---|---|---|
| shared/soundtrack.cpp | 0x45feb0..0x4601e9 | 3 | 0x10028b14..0x10029015 | 10 | server/src/soundtrack.cpp | lithtech/clientstreams.cpp |
| client/sprite.cpp | 0x4601f0..0x460431 | 2 | - | - | client/src/sprite.cpp | lithtech/sprite.cpp (AVP2) |
| client/spritecontrolimpl.cpp | 0x460440..0x460af5 | 18 | - | - | (spritecontrolimpl) | server/spritecontrol.cpp |
| shared/stringmgr.cpp | 0x460b00..0x460c80 | 5 | 0x10029015..0x100294a0 | 22 | kernel/src/sys/win/stringmgr.cpp | lithtech/clientstreams.cpp |
| shared/tcpdriver.cpp | 0x460c80..0x463830 | 52 | 0x100294a0..0x1002b526 | 56 | kernel/net/src/sys/win/udpdriver.cpp | server/tcpdriver.cpp |
| client/text_mgr.cpp | 0x463830..0x4642ef | 17 | - | - | none | lithtech/fntdraw.cpp (other API) |
| shared/timemgr.cpp | 0x4642f0..0x46433b | 3 | 0x1002b526..0x1002b55a | 3 | (timemgr) | - |
| shared/visit_pvs.cpp | 0x464340..0x464b05 | 4 | 0x1002b55a..0x1002b935 | 7 | (visit_pvs) | - |

Headers: bdefs.h, servermgr.h, clientmgr.h, netmgr.h (tcpdriver.cpp), de_objects.h (sprite.cpp).

Notes:

- timemgr.cpp: time_GetTime (Client 0x464310, server 0x1002b537; name ours).

### The libraries (done)

StdLith (struct_bank, Helpers, StringHolder, MemoryIO, AbstractIO,
LithException), RezMgr (rezmgr, rezhash, rezfile) and Lith (basehash,
baselist, virtlist, dprintf): every retail function is identical in both
binaries. StdLith's Dynarray.h templates (CMoArray) are instantiated in
engine objects (Client 0x40ab90, 0x4200a0, 0x4200b0, 0x420140, 0x4269e0,
0x43edf0): they are identical with the current header. Do not change the
library headers without a recompile of the libraries.
