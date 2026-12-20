# Shogo 2.2 engine survey: Client.exe and server.dll

This report gives the results of a read-only survey of the two engine
binaries of Shogo 2.2 (LithTech 1.0):

- `out/reference/Client.exe` (engine client, link date 1999-03-05, 2,602
  function rows in `Client-functions.csv`).
- `out/reference/server.dll` (engine server, 1,844 function rows in
  `server-functions.csv`).

All work files are in `out/engine/survey-cs/`. The survey did not change
files outside that directory.

Markers in the tables:

- `?` before a file name: the name is provisional. The name is a guess from
  the LithTech 3.x (Jupiter) file names or from the strings.
- "Jupiter" is the LithTech 3.x source tree at
  `~/src/nolf2src/src/Engine/runtime`. It has the original Monolith file
  names. Most Shogo file names are the same.
- "NOLF" is the reconstruction at `~/src/nolfsrc/src/engine/{lithtech,server}`.
  Those file names are the names that the NOLF project made. They are not
  the original Monolith names.

---------------------------------------------------------------------------

## 1. Compiler, flags and linker

### 1.1 Result

The engine uses the same hybrid compiler as the game DLLs:

- Tree: `ext/toolchains/msvc-6.00-8168-c1xx7307` (VC6 SP0 `c2.dll` back end,
  VC5 SP3 `c1xx.dll` 7307 C++ front end, VC6 `c1.dll` C front end).
- Headers and libraries: VC5 SP3. `/D_MSC_VER=1100`.
- Client.exe flags: `/nologo /MT /W3 /O2` (no `/GX`).
- server.dll flags: `/nologo /MT /W3 /O1` (no `/GX`).
- Linker: **link 5.10 (5.10.7287)**, not link 6.00.

### 1.2 Evidence: Rich header

| Rich row | Client.exe | server.dll | Meaning |
|---|---|---|---|
| 5.12 build 8034 | 5 | 5 | DirectX 6 SDK import libraries |
| no `@comp.id` (VC5 tools and older) | 377 | 338 | libcmt (VC5), import members, data objects |
| `0x0a` (C compiler) 12.00.8168 | 130 | 88 | All engine objects plus StdLith, Lith, RezMgr |
| `0x0b` (C++ compiler) 12.00.8168 | 0 | 0 | No C++ through the VC6 front end |
| Linker600 8168 | 63 | 0 | Import members of `mss32.lib` (59 imports + descriptors). The Miles SDK made this library with VC6 `lib.exe`. |
| Linker510 7287 | 0 | 1 | The `.exp` file of server.dll |
| cvtres 5.00.1668 | 1 | 1 | Resources |

Notes:

1. The PE header of both files gives linker version 5.10. The server.dll
   `.exp` row gives link 5.10.7287. Thus the linker is link 5.10.7287. The
   Linker600 rows in Client.exe come only from the `mss32.lib` import
   library. They do not show that link 6.00 linked the file.
2. VC6 `cl` with its own C++ front end writes `@comp.id 0x0b`. There are
   zero `0x0b` rows. The hybrid tree writes `0x0a` for `.cpp` files too
   (tested: `q1/hyb_o2/t_cpp.obj` has `0x0a`, `q1/vc6_o2/t_cpp.obj` has
   `0x0b`).
3. VC5 `cl` writes no `@comp.id`. The count of no-comp.id objects is equal
   to the import members plus the VC5 libcmt objects (residual about 15 to
   34). Thus no engine object is a pure VC5 object.
4. StdLith.lib, Lith.lib and RezMgr.lib are also hybrid builds. Test: the
   NOLF Lith sources (basehash, baselist, virtlist) compiled with VC5 give
   9 matching functions. With the hybrid or VC6 tree they give 13 matching
   functions. Only the hybrid tree also gives `0x0a`. (The Blood II
   `StdLith.lib` in `src/Blood2/Misc` is pure VC6 `0x0b`, but its code
   matches 21 Shogo functions.)

### 1.3 Evidence: compiled test functions

The tests used `python3 ext/tools/fndiff.py` against the reference images.
The sources are in `q1/`. The script `q1/run.sh` runs `q1/cc.sh` in
docker (image `shogosrc-build`, under `flock out/one.lock`).

| Function (address) | Language | Hybrid | VC6 | VC5 |
|---|---|---|---|---|
| `dsi_OnReturnError` Client 0x4202e0, /O2 | C | same | same | same |
| `dsi_PrintToConsole` Client 0x421240, /O2 | C | same (53 B) | same | differs (59 B) |
| `CPhysicsLT::SetVelocity` Client 0x404b00, /O2 | C++ | same | same | same |
| `ClientDE::GetRotationVectors` Client 0x406220, /O2 | C++ | same (115 B) | same | differs (116 B) |
| `ClientDE::SetupEuler` Client 0x4062a0, /O2 | C++ | same | same | same |
| `CSBase::WriteToMessageFloat` server 0x10004859, /O1 | C++ | same | - | same |
| `CSBase::WriteToMessageByte` server 0x100048a4, /O1 | C++ | same | - | same |
| `ServerDE::GetRotationVectors` server 0x10021c47, /O1 | C++ | same | same | same |
| `dsi_ServerError` server 0x1000ad1d, /O1 | C++ | same | - | same |
| `CreateServer` server 0x10020bf3, /O1 | C++ | same | same | differs (pushes `edi` at entry) |

- The VC5 failures show the VC6 back end. The zero `0x0b` rows remove pure
  VC6. Only the hybrid tree agrees with all the evidence.
- `/O1` for server.dll: `CSBase::WriteToMessageFloat` is 78 bytes at
  `/O2` and 75 bytes at `/O1` (reference 75). The server code has
  unaligned functions, `push 3ch; pop eax` and `ebp` frames. The Client
  code has 16-byte function alignment and `mov eax, 3ch`.
- No `/GX`: the engine region has zero `mov eax, fs:[0]` sequences. The
  `/GX` code (and the `.text$x` unwind funclets at the end of `.text`)
  comes from StdLith, RezMgr and Lith.

---------------------------------------------------------------------------

## 2. Where engine code stops and libraries start

The link order of the engine objects is alphabetical by source file name
(the same as the NOLF `lithtech.exe`). Libraries follow the objects.

### 2.1 Client.exe

| Range | Content | Rows | Bytes |
|---|---|---|---|
| 0x401000 .. 0x464b10 | Engine objects | 2,212 | 393,039 |
| 0x464b10 .. 0x464e10 | DirectX 6 import libraries: `dplayx.lib` jump thunks (0x464b10, 0x464b16, 0x464b1c); `dinput.lib` `DirectInputCreateA` thunk (0x464b22) and `c_dfDI*` data formats (0x464b30 .. 0x464e08) | 5 | 760 |
| 0x464e10 .. 0x465730 | StdLith.lib (struct_bank, Helpers, StringHolder, CompressedIO/MemoryIO, AbstractIO) | 32 | 2,107 |
| 0x465730 .. 0x476210 | libcmt.lib (VC5) | 401 | 65,951 |
| 0x476210 .. 0x478d90 | RezMgr.lib (rezdir, rezmgr, rezhash, rezmgr2, rezfile, rezemu) | 84 | 10,504 |
| 0x478d90 .. 0x479d00 | libcmt.lib | 18 | 3,855 |
| 0x479d00 .. 0x47a360 | Lith.lib (basehash, baselist, virtlist; at 0x479fc0 .. 0x47a360 a static object with `DPRINTF` environment lookup, probably the Lith debug-print object) | 22 | 1,450 |
| 0x47a360 .. 0x47a540 | libcmt.lib (`ehvecctr`, `ehvecdtr`) | 10 | 450 |
| 0x47a540 .. 0x47a800 | `.text$x` unwind funclets (for the `/GX` libraries) | 50 | 537 |

Note: two library-like functions are inside the engine range. 0x401470
is a vector constructor iterator (`??_H`) that the compiler made, and
0x40a6a0 matches `strftime` only by chance.

### 2.2 server.dll

| Range | Content | Rows | Bytes |
|---|---|---|---|
| 0x10001000 .. 0x1002b936 | Engine objects | 1,386 | 174,389 |
| 0x1002b936 .. 0x1002b950 | `dplayx.lib` thunks | 3 | 18 |
| 0x1002b950 .. 0x1002bf80 | StdLith.lib | 26 | 1,401 |
| 0x1002bf80 .. 0x1003d0c0 | libcmt.lib | 423 | 67,439 |
| 0x1003d0c0 .. 0x1003fc40 | RezMgr.lib | 84 | 10,507 |
| 0x1003fc40 .. 0x10040bb0 | libcmt.lib | 18 | 3,855 |
| 0x10040bb0 .. 0x10041200 | Lith.lib (and its static object at 0x10040e60) | 21 | 1,449 |
| 0x10041200 .. 0x100413e0 | libcmt.lib (`ehvecctr`, `ehvecdtr`) | 11 | 446 |
| 0x100413e0 .. 0x10041680 | `.text$x` unwind funclets | 49 | 519 |

### 2.3 Third-party code

There is no static third-party code (no zlib, no Smacker, no Miles code):

- Miles: Client.exe imports 59 functions from `mss32.dll`.
- Smacker: Client.exe loads `smackw32.dll` with `LoadLibrary` and
  `GetProcAddress` (`_SmackOpen@12` and others, code at 0x41bf00).
- DirectPlay: `DPLAYX` ordinals 1, 2 and 4 in both binaries.
- DirectInput: `DINPUT` `DirectInputCreateA`.
- Winsock: `WSOCK32` 19 ordinals in both binaries.

Full import lists: `imports.txt`. Library scans: `libscan-*.txt`.

### 2.4 Relation to Blood II

Blood II (`~/src/blood2src/out/reference/CLIENT.EXE`, `SERVER.DLL`) has
the same link order. With masked instruction hashes, 982 of 2,217 Client
functions (44 %) and 853 of 1,389 server functions (61 %) have a twin in
Blood II (`b2match.json`). Blood II is a good help for names and
structures, but most bodies changed.

---------------------------------------------------------------------------

## 3. Source files

### 3.1 Method

1. Anchor functions: unique strings, `RETURN_ERROR` function names
   (`printer(fmt, "Function", "DE_...")`), console tables, exports and
   imports (`py/anchors_def.py`, `Client-anchors.txt`,
   `server-anchors.txt`).
2. Alphabetical link order: each anchor gives a file name. The file
   boundaries must be in alphabetical order.
3. Call-graph affinity: a function without an anchor goes to the
   neighbour file that it calls most, or that calls it most
   (`py/split.py`).
4. Twins: Client.exe contains all the server sources again (like the NOLF
   `lithtech.exe`). `py/twins.py` pairs 490 server functions with their
   Client copies. The splitter imports anchors from the other binary
   (`--cross`). After this, 457 of 490 twin pairs have the same file in
   both binaries.
5. Strings of each file were looked up in the NOLF, Jupiter and AVP2
   sources (`py/xref.py`, `xref.json`).

Machine-readable results:

- `modules.csv`: one row for each file, with Client and server ranges and
  counts.
- `Client-files.json`, `server-files.json`: file label for each function.
- `Client-split.txt`, `server-split.txt`: the full function list with
  labels.

### 3.2 Common engine routines

- `dsi_OnReturnError(code)`: Client 0x4202e0 (`if (g_bBreak) DebugBreak()`),
  server 0x1001d6f4 (bare `ret`).
- Error printer: Client 0x421240 (`vsprintf` into `char[500]`, then
  `con_PrintString(0xFFFF, 0, msg)` at 0x416000). Server 0x1000ad1d
  `dsi_ServerError` (`char[1000]`, then
  `g_pServerMgr->m_pServerAppHandler->vtbl[1](msg)`).
- `dalloc`: Client 0x41b8b0 (121 callers), server 0x10007e4a.
- Console variable table (both binaries, 70 entries of 20 bytes):
  Client 0x482800, server 0x10046ce0 (`BindIP`, `IP`, `CacheFiles`, ...,
  `TimeScale`, `AckTimeout`).
- Server console commands (both binaries, 10 entries of 12 bytes):
  Client 0x484330, server 0x10048258 (`Portal`, `ShowGameVars`, ...,
  `SpawnObject`).
- Client console commands (30 entries of 12 bytes) at 0x4815f0
  (`BlastServer` .. `ShowInputDevices`, handlers 0x416240 .. 0x416fb0).
- Interface table setup: ClientDE at Client 0x406c40 and 0x406f4b (87 and
  109 stores); ServerDE at Client 0x44cd60 and server 0x10022556 (162 and
  160 stores).

### 3.3 File table

"C" = Client.exe, "S" = server.dll. Counts are function rows. Ranges start
at the first function of the file. Boundaries can move by one or two
functions.

| File | C start | C fns | S start | S fns | Jupiter counterpart | NOLF counterpart |
|---|---|---|---|---|---|---|
| animtracker.cpp | 0x401000 | 11 | 0x10001000 | 10 | (trk_ functions) | modelinstance code |
| bindmgr.cpp | 0x401470 | 7 | 0x100013ad | 4 | kernel/src/sys/win/bindmgr.cpp | server/counter.cpp (part) |
| ?b-c (unknown, `obj_WarnLargeDims`) | 0x401610 | 36 | - | - | none | lithtech/clienttexmgr.cpp |
| classbind.cpp | 0x402830 | 6 | 0x1000145f | 2 | shared/src/classbind.cpp | server/counter.cpp |
| classmgr.cpp | 0x402a80 | 15 | 0x10001544 | 16 | server/src/classmgr.cpp | server/counter.cpp |
| client.cpp (WinMain, WndProc) | 0x403190 | 6 | - | - | kernel/src/sys/win/client.cpp | lithtech/clientwin.cpp |
| client_filemgr.cpp | 0x403ea0 | 17 | - | - | client/src/client_filemgr.cpp | lithtech/clientwin.cpp (AVP2: clientfilemgr.cpp) |
| client_ticks.cpp | 0x404790 | 4 | - | - | client/src/client_ticks.cpp | none |
| clientde_impl.cpp | 0x404a70 | 288 | - | - | client/src/clientde_impl.cpp + winclientde_impl.cpp | lithtech/clientinterface.cpp |
| clientmgr.cpp | 0x40d980 | 54 | - | - | client/src/clientmgr.cpp | lithtech/clientmgr2.cpp, clientmgr3.cpp, startload.cpp |
| clientshell.cpp | 0x40ff30 | 28 | - | - | client/src/clientshell.cpp | lithtech/clientshell.cpp |
| cmoveabstract.cpp | 0x4111f0 | 11 | - | - | client/src/cmoveabstract.cpp | lithtech/clientmgr2.cpp |
| collision.cpp | 0x411ad0 | 31 | 0x10001a2f | 36 | shared/src/collision.cpp | lithtech/csvis.cpp, server/worldsim.cpp |
| console.cpp | 0x414220 | 61 | 0x10003e38 | 22 | client/src/sys/win/winconsole_impl.cpp, shared/src/concommand.cpp | lithtech/clientconsole.cpp, server/console.cpp |
| consolecommands.cpp | 0x416240 | 39 | - | - | client/src/consolecommands.cpp | lithtech/ccclient.cpp |
| counter.cpp | 0x4170b0 | 6 | 0x100047b5 | 5 | (counter) | server/counter.cpp |
| csbase.cpp | 0x4171a0 | 35 | 0x10004847 | 32 | none (CSBase removed in 3.x) | server/csbase.cpp |
| de_file.cpp | 0x417bb0 | 31 | 0x100050ff | 35 | kernel/io/src/sys/win/de_file.cpp | server/fsstream.cpp |
| de_mainworld.cpp | 0x418920 | 30 | 0x10005b56 | 29 | world/src/world_shared_bsp.cpp | server/commonmodel.cpp |
| de_memory.cpp | 0x41b670 | 13 | 0x10007d84 | 9 | (de_memory) | server/dalloc.cpp |
| ?de_objects.cpp | 0x41b8e0 | 14 | 0x10007ee7 | 19 | shared/src/de_objects.cpp | server/objtypes.cpp (part) |
| ?de_smacker.cpp (Smacker loader) | 0x41bf00 | 8 | - | - | none | lithtech/smackvideo.cpp (other API) |
| ?debugging.cpp | 0x41cb00 | 1 | 0x100088bb | 1 | - | - |
| demomgr.cpp | 0x41cb40 | 12 | - | - | none | lithtech/demodtx.cpp |
| dplaydriver.cpp (DirectPlay) | 0x41d350 | 85 | 0x100088ed | 91 | none | none |
| dsys_interface.cpp | 0x4201b0 | 38 | 0x1000a713 | 11 | kernel/src/sys/win/dsys_interface.cpp | lithtech/clientdsi.cpp, server/dsi.cpp |
| dtxmgr.cpp | 0x421300 | 3 | - | - | shared/src/dtxmgr.cpp | lithtech/demodtx.cpp |
| ?dutil.cpp | 0x421820 | 13 | - | - | - | lithtech/clientdsi.cpp (part) |
| errorlog.cpp | 0x421e20 | 9 | - | - | client/src/errorlog.cpp | lithtech/clientdsi.cpp |
| ?ftclient.cpp + ftserv.cpp (file transfer) | 0x421f60 | 27 | 0x1000ada6 | 32 | (ftclient/ftserv) | lithtech/ftclient*, server/ftserv* |
| game_serialize.cpp | 0x422d80 | 61 | 0x1000b6d5 | 32 | server/src/game_serialize.cpp | server/saveio.cpp, savrest.cpp, lithtech/savobj.cpp |
| impl_common.cpp | 0x426a00 | 67 | 0x1000e1ab | 102 | shared/src/shared_iltcommon.cpp, shared_iltphysics.cpp | server/commonphysics.cpp, sharedcommon.cpp |
| input.cpp (DirectInput) | 0x42aae0 | 47 | - | - | kernel/src/sys/win/input.cpp | lithtech/clientinput.cpp |
| interface_helpers.cpp | 0x42e190 | 13 | - | - | kernel/src/sys/win/interface_helpers.cpp | lithtech/diblit.cpp, cissurf.cpp |
| ?lasm.cpp (LASM console scripts) | 0x42f530 | 51 | 0x10010fa3 | 50 | none | none |
| ltmessage.cpp | 0x4314f0 | 38 | 0x100128c5 | 17 | (lmessage) | lithtech/lmessage.cpp |
| localdriver.cpp | 0x433600 | 21 | 0x10012c4f | 35 | kernel/net/src/localdriver.cpp | server/localdriver.cpp |
| memorywatch.cpp | 0x433f01 | 8 | - | - | client/src/memorywatch.cpp | none |
| model.cpp | 0x434270 | 39 | 0x100135c3 | 37 | model/src/model.cpp | server/commonmodel.cpp, lithtech/modchunk.cpp |
| ?moveobject.cpp (physics) | 0x436b50 | 37 | 0x100151a5 | 34 | shared/src/moveobject.cpp | server/worldsim.cpp, lithtech/csvis.cpp |
| musicdriver.cpp | 0x43bd70 | 3 | - | - | kernel/src/sys/win/musicdriver.cpp | lithtech/wmrotate.cpp |
| netmgr.cpp | 0x43bea0 | 71 | 0x1001823f | 68 | kernel/net/src/netmgr.cpp | server/netmgr.cpp |
| objectmgr.cpp | 0x43ee10 | 34 | 0x1001a0f2 | 34 | shared/src/objectmgr.cpp | server/objtypes.cpp |
| ?parse_world_info.cpp | 0x43f724 | 37 | 0x1001aad9 | 28 | shared/src/parse_world_info.cpp | lithtech/cltrest.cpp |
| render.cpp | 0x440760 | 39 | - | - | kernel/src/sys/win/render.cpp | lithtech/clientrender.cpp |
| s_client.cpp | 0x442b00 | 55 | 0x1001b20c | 51 | server/src/s_client.cpp | server/smgr.cpp |
| s_concommand.cpp | 0x446530 | 37 | 0x1001d2ec | 41 | server/src/s_concommand.cpp | server/console.cpp |
| s_object.cpp | 0x4490e0 | 17 | 0x1001e91a | 21 | server/src/s_object.cpp | server/servermodel.cpp |
| ?serverdemo.cpp | 0x44a0b0 | 17 | 0x1001f5c9 | 17 | none | none |
| ?server_load.cpp (`se_LoadModel`) | 0x44a8f0 | 6 | 0x1001fc6e | 6 | server/src/server_extradata.cpp (part) | server/serverengine.cpp |
| server_extradata.cpp | 0x44ae30 | 4 | 0x100200d3 | 4 | server/src/server_extradata.cpp | server/servercommon.cpp |
| ?server_filemgr.cpp | 0x44af90 | 11 | 0x10020200 | 11 | server/src/server_filemgr.cpp | server/fsstream.cpp (part) |
| server_interface.cpp (server.dll only) | - | - | 0x100205eb | 43 | kernel/src/server_interface.cpp | server/servermgr.cpp |
| serverde_impl.cpp | 0x44b490 | 201 | 0x10020f1a | 207 | server/src/serverde_impl.cpp | server/servermessage.cpp, smgr.cpp |
| servermgr.cpp | 0x451a90 | 77 | 0x10025826 | 78 | server/src/servermgr.cpp | server/smgr.cpp, smgrnew.cpp, lithtech/cmodelload.cpp |
| setupobject.cpp | 0x455460 | 10 | - | - | client/src/setupobject.cpp | lithtech/cmodelload.cpp |
| ?shellbind.cpp (`Get%sFunctions`) | 0x455a40 | 6 | 0x100286d4 | 3 | none | server/counter.cpp |
| shellnet.cpp | 0x455be0 | 43 | - | - | client/src/shellnet.cpp | lithtech/cchandler.cpp, ccobj.cpp |
| smoveabstract.cpp | 0x459f60 | 10 | 0x100287c0 | 15 | server/src/smoveabstract.cpp | server/spritecontrol.cpp |
| ?sound.cpp (Miles) | 0x45a2f0 | 109 | - | - | sound/src/soundmgr.cpp | lithtech/clientsoundmgr.cpp, clientsoundinst.cpp |
| soundtrack.cpp | 0x45feb0 | 3 | 0x10028b14 | 10 | server/src/soundtrack.cpp | lithtech/clientstreams.cpp |
| sprite.cpp | 0x4601f0 | 2 | - | - | client/src/sprite.cpp | lithtech/sprite.cpp (AVP2) |
| ?spritecontrolimpl.cpp | 0x460440 | 18 | - | - | (spritecontrolimpl) | server/spritecontrol.cpp |
| stringmgr.cpp | 0x460b00 | 5 | 0x10029015 | 22 | kernel/src/sys/win/stringmgr.cpp | lithtech/clientstreams.cpp |
| tcpdriver.cpp (Winsock) | 0x460c80 | 52 | 0x100294a0 | 56 | kernel/net/src/sys/win/udpdriver.cpp | server/tcpdriver.cpp |
| text_mgr.cpp (GDI text) | 0x463830 | 17 | - | - | none | lithtech/fntdraw.cpp (other API) |
| timemgr.cpp | 0x4642f0 | 3 | 0x1002b526 | 3 | (timemgr) | - |
| ?visit_pvs.cpp | 0x464340 | 4 | 0x1002b55a | 7 | (visit_pvs) | - |

Totals:

- 42 files are in both binaries: 1,375 Client functions and 1,343 server
  functions.
- 25 files are only in Client.exe: 837 functions.
- 1 file is only in server.dll (`server_interface.cpp`): 43 functions.

### 3.4 Proposed directory layout

The binaries do not show the 1999 directory names (there are no
`__FILE__` paths). A useful layout for the decompilation:

- `src/engine/shared/`: the 42 files in both binaries. One source file
  makes both the Client.exe object (`/O2`) and the server.dll object
  (`/O1`).
- `src/engine/client/`: the 25 Client-only files.
- `src/engine/server/`: `server_interface.cpp`.

The differences between the two copies of a shared file (for example
`console.cpp`: 61 Client functions, 22 server functions;
`dsys_interface.cpp`: 38 and 11; `ltmessage.cpp`: 38 and 17;
`impl_common.cpp`: 67 and 102) show `#ifdef` blocks. The NOLF engine uses
the same method. Look for a `CLIENT`/`SERVER`-type define.

### 3.5 Files that NOLF does not have

No string of these files occurs in the NOLF sources:

- `lasm.cpp`: the LASM console script compiler (`Entering LASM mode`,
  `invalid jump label`).
- `dplaydriver.cpp`: the DirectPlay network driver (`dplay2`).
- `serverdemo.cpp`, `demomgr.cpp` (demo record and playback: `Couldn't
  load demo file`). NOLF has only small parts in `demodtx.cpp`.
- `de_smacker.cpp`: the Smacker loader (NOLF uses Bink).
- `?sound.cpp`: Miles sound (NOLF has its own sound manager files).
- `text_mgr.cpp`: GDI text output.
- `client_ticks.cpp`, `memorywatch.cpp` (Jupiter has them, NOLF does not).
- `csbase.cpp` exists in NOLF, but Jupiter does not have it.
- Net compression tables (`Net_G.tbl`) and the `c:\de_cache` file cache.
- `Get%sFunctions` shell binding (`shellbind.cpp`).

---------------------------------------------------------------------------

## 4. Interfaces

### 4.1 server.dll

- Exports: `CreateServer` (0x10020bf3) and `DeleteServer` (0x10020e51).
- Type: `SI_CREATESTATUS CreateServer(int version, DGUID &appGuid,
  ServerInterface **ppServer)` in `src/Shogo/Misc/server_interface.h`.
  `SI_VERSION` is 2. Return codes: 0 OK, 1 server exists, 2 bad version,
  3 init error, 4 cannot load resource module.
- `CreateServer` makes one `CServerMgr` (0x820 bytes) in
  `g_ServerInterface.m_pServerMgr` (0x1004e4ac), calls `Init`, and copies
  the GUID to `+0x2e0`.
- `ShogoSrv.exe` (the dedicated server) loads server.dll and calls the two
  exports. Client.exe does **not** load server.dll. Client.exe has its
  own copy of the server code (`CClientShell::CreateServerMgr`).
- `ServerInterface` has 31 virtual functions (`server_interface.h`).

### 4.2 DLLs that the engine loads

| DLL | Loaded by | Exports that the engine uses |
|---|---|---|
| object.lto (+ sres.dll) | both | `GetServerShellFunctions`, `GetServerShellVersion`, `ObjectDLLSetup`, `SetInstanceHandle` (via `Get%sFunctions`/`Get%sVersion` in shellbind) |
| cshell.dll (+ cres.dll) | Client | `GetClientShellFunctions`, `GetClientShellVersion`, `SetInstanceHandle` |
| d3d.ren, soft.ren | Client | `RenderDLLSetup`, `GetSupportedModes`, `FreeModeList` |
| cdaudio.dll, ima.dll | Client | `MusicDLLSetup` |
| SoftSnd.dll | (exports `SoundDLLSetup`; no reference in Client.exe was found) | - |
| launch.dll | Client | `GetLithTechCommandLine` |
| smackw32.dll | Client | `_SmackOpen@12` and six more |
| de_msg.dll | Client | resource strings |

### 4.3 Game interfaces (AppHeaders)

- `client_de.h`: `ClientDE : CSBase`, 232 function pointers and 21
  virtuals. Filled at Client 0x406c40 / 0x406f4b.
- `server_de.h`: `ServerDE : CSBase`, 168 function pointers and 38
  virtuals. Filled at Client 0x44cd60 and server 0x10022556.
- `CSBase.h` (32 virtuals), `common_de.h` (10), `physics_lt.h` (20),
  `lmessage.h` (33).
- `clientshell_de.h` (24 callbacks) and `servershell_de.h` (17
  callbacks): the engine calls these in the game DLLs.
- Fields found: `ClientDE::m_pMathLT` at 0x3a4, `ServerDE::m_pMathLT` at
  0x2a4; `LMessage` vtable `WriteByte` +0x3c, `WriteFloat` +0x48;
  `LTObject` `m_Velocity` +0x74, `m_Acceleration` +0x80,
  `m_InternalFlags` +0xdc.

---------------------------------------------------------------------------

## 5. Proposed work split

Rules for the split:

1. Each package has whole files only.
2. A package that has a shared file must match **both** binaries: the
   Client copy (`/O2`) and the server copy (`/O1`). The server copy gives
   a second check of each function. Do not give the two copies to two
   agents.
3. Packages follow the alphabetical link order. Thus each package is one
   address range in each binary (P1 has two Client ranges).

| Pkg | Client range(s) | C fns | S fns | Files |
|---|---|---|---|---|
| P1 | 0x401000 .. 0x404a70 and 0x40d980 .. 0x411ad0 | 195 | 32 | animtracker, bindmgr, ?b-c, classbind, classmgr, client, client_filemgr, client_ticks, clientmgr, clientshell, cmoveabstract |
| P2 | 0x404a70 .. 0x40d980 | 288 | 0 | clientde_impl |
| P3 | 0x411ad0 .. 0x4170b0 | 131 | 58 | collision, console, consolecommands |
| P4 | 0x4170b0 .. 0x4201b0 | 235 | 221 | counter, csbase, de_file, de_mainworld, de_memory, ?de_objects, ?de_smacker, ?debugging, demomgr, dplaydriver |
| P5 | 0x4201b0 .. 0x42aae0 | 218 | 177 | dsys_interface, dtxmgr, ?dutil, errorlog, ?ftclient/ftserv, game_serialize, impl_common |
| P6 | 0x42aae0 .. 0x436b50 | 217 | 139 | input, interface_helpers, ?lasm, ltmessage, localdriver, memorywatch, model |
| P7 | 0x436b50 .. 0x442b00 | 221 | 164 | ?moveobject, musicdriver, netmgr, objectmgr, ?parse_world_info, render |
| P8 | 0x442b00 .. 0x44b490 (+ server_interface) | 147 | 194 | s_client, s_concommand, s_object, ?serverdemo, ?server_load, server_extradata, ?server_filemgr, server_interface |
| P9 | 0x44b490 .. 0x451a90 | 201 | 207 | serverde_impl |
| P10 | 0x451a90 .. 0x45feb0 | 255 | 96 | servermgr, setupobject, ?shellbind, shellnet, smoveabstract, ?sound |
| P11 | 0x45feb0 .. 0x464b10 | 104 | 98 | soundtrack, sprite, ?spritecontrolimpl, stringmgr, tcpdriver, text_mgr, timemgr, ?visit_pvs |

Notes:

- P3 is small. It has the console code, which all other packages call.
  Start it first, or give it to the agent that also makes the common
  headers.
- P4 has the most server work (221). The agent can count it as a lighter
  Client load.
- Before the packages start, one agent must make the common headers
  (`LTObject`, `CServerMgr`, `CClientMgr`, `LMessage`, `CPacket`, net
  driver base). AppHeaders gives the public interfaces only.
- The libraries (StdLith, Lith, RezMgr) are separate work. The NOLF
  `lithshared` sources match part of them (21 StdLith functions, 13 Lith
  functions, 61 RezMgr functions). Use the hybrid compiler for them too.

---------------------------------------------------------------------------

## 6. Open questions

1. The name of the file at Client 0x401610 (36 functions,
   `suspiciously large internal dims`). Its alphabetical place is between
   `bindmgr` and `classbind` (a name that starts with `b` or `c`).
2. Unanchored small files: a `dhashtable`-type file can be inside
   `de_*`; `?debugging` has one function only.
3. Names with `?` in 3.3 need a confirmation from strings or from the
   object order of a matched build.
4. File boundaries: 33 twin pairs still disagree. The boundaries can move
   by a small number of functions. The first agent of each package must
   check the first and last functions of its range.
5. The `SoftSnd.dll` loader was not found in Client.exe.
6. The tree has no link 5.10.7287. The current builds use the link of the
   hybrid tree. A link 5.10 is necessary only for byte-identical headers.

---------------------------------------------------------------------------

## 7. Files in this directory

- `q1/`: compile tests (`run.sh`, `cc.sh`, test sources, objects).
- `py/`: scripts (`sdis.py`, `anchors_def.py`, `split.py`, `twins.py`,
  `b2match.py`, `xref.py`, `tables.py`).
- `client.dis`, `server.dis`, `b2client.dis`, `b2server.dis`: full
  disassemblies.
- `modules.csv`, `Client-files.json`, `server-files.json`,
  `Client-split.txt`, `server-split.txt`, `twins.json`, `xref.json`,
  `b2match.json`, `imports.txt`, `libscan-*.txt`.
