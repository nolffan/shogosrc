# Bugs in the retail game

Bugs in *Shogo: Mobile Armor Division* 2.2 (build 2.2.14) as it shipped,
found while it is rebuilt. Each is a mistake in the code that a source
change can fix. This is a living list: add a bug when it is found, in the
format below, whether or not it is fixed yet.

The legacy build reproduces every one of them, on purpose: to compile to
the retail machine code is to compile its mistakes too. They are fixed in
the **modern build** (the `SHOGOSRC_MODERN` define; `MODERN.md`): each fix
goes behind `#ifdef SHOGOSRC_MODERN`, with the retail code kept in the
`#else`, so the legacy build does not change and still matches (`make
progress`).

An entry that is fixed says so under its heading, with the file the fix
is in and its `MODERN.md` id. An entry that is not fixed says why, or
which part of the tree it waits for.

The game code is Monolith's source release (2.2); the engine is a
reconstruction (`docs/PLAN.md`). An entry is listed only where our
function is byte-identical to the retail one at the address it names, or
where the source release's code is the code that shipped: it tells what
the retail code does, not a guess. Addresses are those of the retail
images (`build/reference.sh` extracts them into `out/reference/`).

Blood II has the same engine generation (`../blood2src`): check its bugs
against Shogo's binaries before listing them here.

**Fixed so far** (in the modern build): RangeScale reads an argument
that it did not check (M-B01); the settings are lost for a user without
administrator rights, and CRegMgr::Init leaks registry keys (M-3); the
frame-rate bugs (the world above 100 frames a second, the animations,
the duck, the movements for each frame, whole particles or pixels each
frame; M-10); the music is silent on Windows NT and later (M-15);
LeakFile with no file name (M-B02); the Z speed of the sky shadows
(M-B03); the fade of the screen tint (M-B04); the night colour and the
"Double jump" option of a hosted game (M-B05, M-B06); the window
position of the renderers (M-6, M-B07); the times of the screen tint
(M-B08); the two GameSpy bugs of the dedicated server (M-18); a warp
on a screen higher than 1000 lines (M-B09); the input in a cutscene
(M-B11); and all the other entries (M-B20 to M-B92), except those whose
entry gives the reason why they are not fixed.

The engine and Monolith's libraries (`src/engine/`, `src/lithshared/`)
are shared with blood2src. Their fixes go behind `#ifdef
LITHTECH_MODERN`, not `SHOGOSRC_MODERN` (`MODERN.md`).

## Format

```
### <What goes wrong, as a player or a programmer would say it>

<binary> <address> (<function>, <source file>). What the code does, and
what it should do; how it shows in the game, if it does.

Fixed in the modern build: <file>, MODERN.md <id>. (Or: not fixed, because ...)
```

## The bugs

### A long custom archive name in the registry overflows a stack buffer

`Shogo.exe` 0x401cd0 (`LoadRezFiles`, `src/Shogo/Launcher/dlgcustom.cpp`).
The launcher reads the value "Rez Files" from the registry. It copies
each name in it, character by character, into `sRez[128]` on the
stack. The index has no limit. A name of more than 127 characters
writes past the end of the buffer. The code must stop at the size of
the buffer.

Fixed in the modern build: `dlgcustom.cpp`, MODERN.md M-B20. The
buffer has room for the full value. A name of more than 255 characters
is not used.

### Many custom archives overflow a stack buffer when the launcher saves them

`Shogo.exe` 0x401b50 (`SaveRezFiles`, `src/Shogo/Launcher/dlgcustom.cpp`).
The launcher joins the names of the selected archives into
`sRezFiles[2048]` on the stack with `strcat`, and does not check the
length. Many archives, or long names, write past the end of the buffer.
The code must check the length before each `strcat`.

Fixed in the modern build: `dlgcustom.cpp`, MODERN.md M-B20. The
launcher saves the archives that fit in the 2045 characters that
`LoadRezFiles` reads.

### Cancel in the DETAIL dialog does not stop the game from starting

`Shogo.exe` 0x406160 (`LaunchGame`, `src/Shogo/Launcher/launcher.cpp`).
On the first run, the launcher shows the DETAIL dialog. It does not
look at the result of `DoDetailDialog`. If the dialog could be
cancelled, the game would start all the same. NOLF's launcher returns
FALSE here.

Not fixed, because the player cannot cancel the dialog. The retail
dialog has only the buttons "Low", "Medium" and "High", and no close
box. `DetailDlgProc` (0x4073e0) does not close the dialog for `IDCANCEL`
(the Escape key). Thus the dialog always gives a detail level.

### PlayMusic plays "SHOGO", whatever its argument is

`Shogo.exe` 0x405df0 (`PlayMusic`, `src/Shogo/Launcher/launcher.cpp`).
The function checks its argument, but then plays the resource
"SHOGO". The only caller gives "SHOGO", so the player sees no
difference.

Not fixed: it has no effect.

### A long value in autoexec.cfg overflows a stack buffer in the launcher

`Shogo.exe` 0x402f20 (`CDisplayModes::ReadDisplayConfig`,
`src/Shogo/Launcher/dlgdisplay.cpp`). The launcher reads lines of up to
511 characters from autoexec.cfg. It copies the values of RenderDll,
Renderer and CardDesc into 128-byte buffers, and the values of
ScreenWidth, ScreenHeight and ScreenDepth into 64-byte buffers, all
with `strcpy`. A longer value writes past the end of the buffer, on the
stack. When a value is empty, the code that removes the trailing
characters starts one byte before the buffer.

`ParseAutoexec` (0x406f70, `launcher.cpp`) does the same with the values
of UseDx6Commands and NumRuns, in 64-byte buffers.

Fixed in the modern build: `Utils.h` (`CopyConfigValue`),
`dlgdisplay.cpp`, `launcher.cpp`, MODERN.md M-B20. A value that is too
long is cut.

### A long command line overflows two stack buffers in the launcher

`Shogo.exe` 0x404a90 (`WinMain`) and 0x406160 (`LaunchGame`,
`src/Shogo/Launcher/launcher.cpp`). `WinMain` copies the arguments of
the launcher into `sCmdLine[256]` with `strcpy`. `LaunchGame` copies the
command line of `CLIENT.EXE` into `sCmds[1024]` with `strcpy`. Long
arguments, or many custom archives (each adds " -rez custom\<name>"),
write past the end of the buffers.

Fixed in the modern build: `launcher.cpp`, MODERN.md M-B20.

### The launcher leaks a snapshot handle when it finds the game running

`Shogo.exe` 0x408590 (`ExistProcess`, `src/Shogo/Launcher/Utils.cpp`).
The function makes a Toolhelp snapshot and counts the processes with
the given name. When the count reaches the limit, it returns TRUE and
does not close the snapshot handle. The handle leaks once for each
call. The function must close the handle on every return.

Fixed in the modern build: `Utils.cpp`, MODERN.md M-B21.

### UseDx6Commands in autoexec.cfg is read and then ignored

`Shogo.exe` 0x406f70 (`ParseAutoexec`, `src/Shogo/Launcher/launcher.cpp`).
The launcher reads the value UseDx6Commands from autoexec.cfg into a
buffer, but it does not use the value. It keeps only NumRuns.

Not fixed: the launcher keeps this setting in the registry
("Disable Dx6Cmds"), so the player sees no difference.

### The settings are lost for a user without administrator rights

`Shogo.exe` 0x416520 (`CRegMgr::CreateKey`, `src/lithshared/RegMgr/regmgr.cpp`)
and 0x416650 (`CRegMgr32::OpenKey`, `src/lithshared/RegMgr32/regmgr32.cpp`).
Both open their keys under HKEY_LOCAL_MACHINE with `KEY_ALL_ACCESS`. On
Windows NT and later, a user without administrator rights cannot get
this access. Then `Init` fails, and the launcher reads and keeps no
settings. The code must ask only for the access it needs, and keep the
settings where the user can write.

Fixed in the modern build: `src/lithshared/RegMgr/regmgrfile.cpp`,
MODERN.md M-3. `CRegMgr` keeps the settings in `launcher.ini` beside the
program, not in the registry. The modern launcher does not use
`CRegMgr32` (the uninstall record is not read).

### CRegMgr::Init leaks registry keys when it fails partway

`Shogo.exe` 0x4161f0 (`CRegMgr::Init`, `src/lithshared/RegMgr/regmgr.cpp`).
When one `CreateKey` fails, the keys that are already open stay open:
`m_bInitialized` stays FALSE, so `Term` does not close them.

Fixed in the modern build: `src/lithshared/RegMgr/regmgrfile.cpp`,
MODERN.md M-3. The modern `CRegMgr` opens no registry key.

### CDib::InitBmp takes the pixels at a fixed offset

`Shogo.exe` 0x416e80 (`CDib::InitBmp`, `src/lithshared/DibMgr/dib.cpp`).
The function always takes the pixels at `biSize + 1024`. This is wrong
for a bitmap with fewer than 256 palette colours or with more than 8
bits for each pixel. Shogo's own bitmaps have 8 bits and 256 colours,
so the game is not affected.

Not fixed: it has no effect on the game.

### "Disable fog" never reaches the engine

`Launch.dll` 0x100012d0 (`GetLithTechCommandLine`, `src/engine/launch/launch.cpp`).
For the registry option "Disable Fog", the DLL adds `+DisableFox 1` to
the engine's command line, not `+DisableFog 1`. The engine does not
know the variable, so the option has no effect. Client.exe loads
Launch.dll ("Unable to load launch.dll.") only when it starts with the
argument `launch` or `-launch`. The launcher Shogo.exe writes its own
command line, with `+DisableFog 1` correctly. So the bug shows only when
Client.exe starts with that argument. Blood II's LAUNCH.DLL has the same typo and the same
behaviour (blood2src, docs/RETAIL_BUGS.md).

Fixed in the modern build: `launch.cpp`, MODERN.md M-B22 (`LITHTECH_MODERN`).

### Launch.dll can leave a long argument without its terminator

`Launch.dll` 0x100012d0 (`GetLithTechCommandLine`, `src/engine/launch/launch.cpp`).
Each argument is copied with `strncpy(pArgs[n], s, nMaxArgLen)`. An
argument of `nMaxArgLen` characters or more has no terminating zero.

Fixed in the modern build: `launch.cpp`, MODERN.md M-B22 (`LITHTECH_MODERN`).

### More than 150 arguments overflow a stack buffer in Client.exe

`Client.exe` 0x403bf0 (`BuildCommandLine`, `src/engine/client/client.cpp`).
The function copies each argument of the command line into
`args[150][200]` on the stack, and does not test the number of
arguments. The code after it reads the same number of pointers from
`pArgPtrs[150]`. The launcher gives two arguments for each custom
archive, so approximately 60 archives are sufficient.

Fixed in the modern build: `client.cpp`, MODERN.md M-B23
(`LITHTECH_MODERN`). The arguments after the first 150 are not used.

### A long "+name value" argument overflows a stack buffer in Client.exe

`Client.exe` 0x40f340 (`cm_RunCommandLine`,
`src/engine/client/clientmgr.cpp`; the name is ours). The function joins
the name and the value of each `+name value` pair of the command line in
`tempStr[256]` on the stack with `sprintf`, and does not test the length.
A value of approximately 300 characters stops the game at the start.

Fixed in the modern build: `clientmgr.cpp`, MODERN.md M-B23
(`LITHTECH_MODERN`). A pair that is too long is not used.

### A long debug message overflows a stack buffer in the Direct3D renderer

`d3d.ren` 0x10010200 (`AddDebugMessage`, `src/engine/d3d/common_stuff.cpp`).
The function formats its message with `vsprintf` into a 256-byte buffer
on the stack, with no limit. A longer message writes past the end of
the buffer.

The software renderer has the same bug: `soft.ren` 0x10004be0 (`src/engine/soft/common_stuff.cpp`).

Fixed in the modern build: `src/engine/d3d/common_stuff.cpp` and
`src/engine/soft/common_stuff.cpp`, MODERN.md M-B55. A message longer
than 255 characters is cut.

### A packet read past the end gives a random value

`Client.exe` 0x4221a0 and the other copies of `CPacket::ReadType`
(`src/engine/inc/packet.h`; also in `server.dll`). When the packet does
not have enough data left, the function does not set its result and
returns the uninitialized local variable. A short or damaged network
packet thus gives random values to the caller, not zero.

Fixed in the modern build: `src/engine/inc/packet.h`, `src/engine/shared/packet.cpp`, `src/engine/shared/lmessage.cpp`, MODERN.md M-B35 (`LITHTECH_MODERN`). The result is 0, and the position goes to the end of the packet. The strings and the messages in a message stop at the end of the packet too. In retail, a loop that reads "while there is data left" never ends when one byte is left: a client can stop a server with a `CTS_FILESTATUS` or a `CMSG_SOUNDUPDATE` packet of an odd length (tested: the legacy server hangs, the modern server does not).

### CD audio: each MCI notification counts as the end of the track

`cdaudio.dll` 0x100018f0 (`cdaudio_OnMCINotify`, `src/engine/cdaudio/cdaudio.cpp`).
The function treats every `MM_MCINOTIFY` as "the track is done", also
`MCI_NOTIFY_SUPERSEDED` and `MCI_NOTIFY_ABORTED`. A stop or a new play
command can thus start the next track.

Fixed in the modern build: `src/engine/cdaudio/cdaudio.cpp`,
MODERN.md M-B77. `MCI_NOTIFY_FAILURE` still starts the next track, as in retail.

### Music: GetSongFromList always returns NULL

`cdaudio.dll` and `ima.dll` (`GetSongFromList`, `src/engine/cdaudio/cdaudio.cpp`,
`src/engine/ima/ima.cpp`). The function never returns the song that it
finds.

Fixed in the modern build: `src/engine/cdaudio/cdaudio.cpp`,
`src/engine/ima/ima.cpp`, MODERN.md M-B76. The engine and the game do not
call this function.

### Music: RemoveList keeps the address of the deleted list

`cdaudio.dll` and `ima.dll` (`RemoveList`). When the current play list
is removed, `m_pCurPlayList` keeps its address. A later use reads freed
memory.

Fixed in the modern build: `src/engine/cdaudio/cdaudio.cpp`,
`src/engine/ima/ima.cpp`, MODERN.md M-B75.

### IMA music: no null check after new CNotifySink

`ima.dll` 0x10001ef0 (`CIMAMgr::Init`, `src/engine/lib/IMAMgr/imamgr.cpp`). The
function calls `QueryInterface` on the result of `new CNotifySink`
without a check for NULL.

Fixed in the modern build: `src/engine/lib/IMAMgr/imamgr.cpp`,
MODERN.md M-B78.

### IMA music: a ninth personality overwrites the song-end callback

`ima.dll` (`CIMAMgr::InitInstruments`, `src/engine/lib/IMAMgr/imamgr.cpp`). The
personality array has eight entries. A ninth writes over
`m_pfnSongEnd`.

A style with exactly eight is sufficient: the loop then writes the NULL
that ends the list into `m_pfnSongEnd`, and no song follows another.

Fixed in the modern build: `src/engine/lib/IMAMgr/imamgr.cpp`,
MODERN.md M-B79.

### IMA music: GetMotif returns a wrong motif when it finds none

`ima.dll` 0x10002780 (`CIMAMgr::GetMotif`, `src/engine/lib/IMAMgr/imamgr.cpp`).
When `FindMotif` fails, the function returns the last motif in the
list, or, when the list is empty, the value in the `szName` argument
slot.

Fixed in the modern build: `src/engine/lib/IMAMgr/imamgr.cpp`,
MODERN.md M-B80.

### IMA music: a long music directory from the server overflows a buffer

`ima.dll` 0x10002000 (`CIMAMgr::SetDataDirectory`,
`src/engine/lib/IMAMgr/imamgr.cpp`). The function copies the name of the
directory into `m_szDataDir[256]` with `strcpy`. `CreateSong`, `GetSong`
and `InitInstruments` then join the directory and a file name into
`szPath[256]` on the stack with `sprintf`. No length is tested. The names
come from the server variables `MusicDirectory`, `InstrumentFiles` and the
play lists (`CMusic::InitPlayLists`), thus a server can write past the
buffers of a player who joins it. Also, `CMusic::HandleMusicMessage`
(`src/Shogo/ClientShellDLL/Music.cpp`) copies a string of the server into
`msg[51]` with `strncpy` and does not end a string of 50 characters or more.

Fixed in the modern build: the same files, MODERN.md M-B90. A name that is
too long is an error, and there is no music.

### IMA music: a motif never loops

`ima.dll` 0x100028d0 (`CIMAMgr::PlayMotif`, `src/engine/lib/IMAMgr/imamgr.cpp`).
The function does not use `bLoop`, and nothing sets `m_bLoop`.

Not fixed, because no path in the game plays a motif: `CMusic::PlayMotif` of
the client (`src/Shogo/ClientShellDLL/Music.cpp`) does nothing (Blood II has
the same code). Thus no data shows how a loop must sound. A loop that only
sets `m_bLoop` is also wrong: `OnMotifEnd` plays the motif again also after
`StopMotif` or the stop of the music, if the runtime reports the end then.

### SoftSnd: the WAVE parser does not skip other chunks

`SoftSnd.dll` 0x10001350.. (`sd_ParseWave`, `src/engine/softsnd/softsnd.cpp`).
The parser knows only the "fmt " and "data" chunks. It does not skip other chunks, so a WAVE file with a LIST or fact chunk does not load correctly.

Fixed in the modern build: `src/engine/softsnd/softsnd.cpp`,
MODERN.md M-B81. The game does not load `SoftSnd.dll`: `Client.exe` 2.2 uses
Miles.

### SoftSnd: sd_LoadSound does not check for NULL

`SoftSnd.dll` (`sd_LoadSound`, `src/engine/softsnd/softsnd.cpp`).
The function does not check the stream and the memory allocations for NULL.

Fixed in the modern build: `src/engine/softsnd/softsnd.cpp`,
MODERN.md M-B82.

### SoftSnd: the typed-channel search sets the wrong pointer

`SoftSnd.dll` 0x10003790 (`CSoundMgr::Update`, `src/engine/softsnd/softsnd.cpp`).
When it searches a channel of a type, the loop sets `pLowest`, not `pFound`.

Fixed in the modern build: `src/engine/softsnd/softsnd.cpp`,
MODERN.md M-B83.

### DSndMgr: every error code becomes 1

`SoftSnd.dll` (`src/lithshared/DSndMgr/dsndmgr.cpp`, all error checks).
The checks are written `if(hr = X() != DS_OK)`. This puts 0 or 1 in `hr`, so `DSMgrError` gets 1, not the error code. In `Play` and `Lock`, `hr` is thus never `DSERR_BUFFERLOST`, and a lost buffer is never restored.

Fixed in the modern build: `src/lithshared/DSndMgr/dsndmgr.cpp`,
MODERN.md M-B84. `Play` and `Lock` now call `Restore` for a lost buffer. But
`Restore` only calls the callbacks of the program, and SoftSnd sets none:
SoftSnd still does not get a lost buffer back.

### DSndMgr: CreateDuplicate leaks on failure

`SoftSnd.dll` (`CDirectSoundSourceBuffer::CreateDuplicate`, `src/lithshared/DSndMgr/dsndmgr.cpp`).
When `DuplicateSoundBuffer` fails, the duplicate object is not deleted.

Fixed in the modern build: `src/lithshared/DSndMgr/dsndmgr.cpp`,
MODERN.md M-B85.

### DSndMgr: 16-to-8-bit fill uses a byte count as a sample count

`SoftSnd.dll` (`CDirectSoundSourceBuffer::Fill`, `src/lithshared/DSndMgr/dsndmgr.cpp`).
In 16-to-8-bit mode, the second part starts n1 bytes into the source, not n1 samples.

Fixed in the modern build: `src/lithshared/DSndMgr/dsndmgr.cpp`,
MODERN.md M-B85.

### DSndMgr: Term keeps the released primary buffer

`SoftSnd.dll` (`CDirectSoundMgr::Term`, `src/lithshared/DSndMgr/dsndmgr.cpp`).
The function does not set `m_pPrimary` to NULL. A later `Init` uses the released pointer.

Fixed in the modern build: `src/lithshared/DSndMgr/dsndmgr.cpp`,
MODERN.md M-B85.

### DSndMgr: RemoveNotifies can loop without end

`SoftSnd.dll` (`CDSNotifyList::RemoveNotifies`, `src/lithshared/DSndMgr/dsndmgr.cpp`).
A `continue` does not go to the next node.

Fixed in the modern build: `src/lithshared/DSndMgr/dsndmgr.cpp`,
MODERN.md M-B85.

### DSndMgr: stream threading errors

`SoftSnd.dll` (`CDirectSoundMgrStreamThread`, `src/lithshared/DSndMgr/dsndmgr.cpp`).
`InitThreading` keeps `m_bThreading` TRUE when `CreateThread` fails. When `InitStream` fails, `Init` calls `LeaveCriticalSection` without `EnterCriticalSection`. The destructor does not remove the stream from `m_Streams`.

When `Init` fails, it also destroys the buffer that it got, but `si_GetBuffer`
(`src/engine/softsnd/softsnd.cpp`) does not look at the result and keeps the
address of the buffer.

Fixed in the modern build: `src/lithshared/DSndMgr/dsndmgr.cpp`,
`src/engine/softsnd/softsnd.cpp`, MODERN.md M-B86.

### dprintf: the filter uses 15 of its 16 ranges, and LPT2 selects LPT1

`SoftSnd.dll` (`CDPrintfFilter::AddRange`, `CDPrintfInit`, `src/lithshared/Lith/dslist.cpp`).
The test `m_nRanges + 1 < 16` keeps one range unused. "LPT2" selects the LPT1 mode, and at the end the mode is always set to MONO, which overwrites the DPRINTF setting.

Not fixed, because it has no effect: the output function (`DPrintfOutput`) of the shipped library is empty. If DPRINTF could select a file, the destructor would also close a file that nothing opened.

### A changed console variable never calls VarChange

`Client.exe` 0x414a90 and `server.dll` 0x100042c8
(`cc_SetConsoleVariable`, `src/engine/shared/concommand.cpp`). The
function never sets `bChanged` when the value changes, so the
`VarChange` callback is never called.

Fixed in the modern build: `src/engine/shared/concommand.cpp`, MODERN.md M-B46 (`LITHTECH_MODERN`). The server then sends `SMSG_CONSOLEVAR` for a variable that changed, as the code intended. A retail client accepts this message.

### RangeScale reads an argument that it did not check

`Client.exe` 0x416940 (`con_RangeScale`, `src/engine/client/consolecommands.cpp`).
The command accepts 5 arguments but reads `argv[5]`, which needs 6.
Retail starts with `cmp eax,5; jl` and then reads `[esi+0x14]`
(`argv[5]`). With 5 arguments, `atof` gets the array entry after the
last argument.

Fixed in the modern build: `src/engine/client/consolecommands.cpp`,
MODERN.md M-B01 (`LITHTECH_MODERN`). The command needs 6 arguments.

### Collision: ClipPolyIntoBox has no limit tests

`Client.exe` 0x4111f0 and `server.dll` (`ClipPolyIntoBox`,
`src/engine/shared/collision.cpp`). A polygon with more than 40
vertices, or with many cut points, writes past the 40- and 200-entry
arrays on the stack.

Fixed in the modern build: `src/engine/shared/collision.cpp`, MODERN.md M-B44 (`LITHTECH_MODERN`). The arrays are larger and have limit tests. A polygon that is still too large counts as in the box. For all polygons that fitted in the retail arrays, the result is the same.

### Direct3D: the projection uses the old far Z

`d3d.ren` 0x1000daf0 (`d3d_InitViewParams`, `src/engine/d3d/common_draw.cpp`).
The projection uses `g_ViewParams.m_FarZ`, the value of the last frame, not the far Z of the `pParams` argument.

The software renderer has the same bug (`soft_InitViewParams`, `src/engine/soft/common_draw.cpp`).

The main view sets `g_ViewParams.m_FarZ` immediately before, so it is
correct. Only the sky view (`g_SkyViewParams`) can get a different value.

Fixed in the modern build: `src/engine/d3d/common_draw.cpp` and
`src/engine/soft/common_draw.cpp`, MODERN.md M-B56.

### Direct3D: the particle shadow pass draws nothing

`d3d.ren` 0x10008ce0 (`d3d_DrawParticleBatch`, `src/engine/d3d/drawpsys_tri.cpp`).
The function returns at once when `drawMode` is not 1, but the shadow pass gives mode 2. Particle systems thus have no shadows.

Not fixed, because the game never asks for a particle shadow. The game
code does not use the flag `PS_SHADOWS`, and no `ParticleFlags` value in
`SHOGO.REZ` contains it (64 values: 63 are 0, one is 1). A repair could
not be compared with a level.

### Direct3D: the warble table mixes clamped and unclamped scales

`d3d.ren` 0x1000c610 (`d3d_InitWarbleTable`, `src/engine/d3d/drawmodel.cpp`).
The wave size uses the clamped warble scale, but the base value uses the unclamped scale.

Fixed in the modern build: `src/engine/d3d/drawmodel.cpp` and
`src/engine/soft/soft_model.cpp`, MODERN.md M-B57. The default scale
(0.92) gives the same table as before.

### Direct3D: the light loop of Gouraud and overlay polygons uses the wrong count

`d3d.ren` (`d3d_DrawGouraudPoly` 0x1001a180, `d3d_DrawOverlays` 0x10020d10; `src/engine/d3d/drawgouraud.cpp`, `drawoverlays.cpp`).
The light loop uses `m_nVertices`, not the vertex count after `FixTJunc`. The sky objects code has the same error.

The two counts are different only when `FixTJunc` is on (the launcher
option for T-junctions, off by default).

Fixed in the modern build: `src/engine/d3d/drawgouraud.cpp`,
`drawoverlays.cpp`, MODERN.md M-B58.

### Direct3D: light indices mixed up in the model shadows

`d3d.ren` 0x1001f130 (`d3d_DrawModelShadows`, `src/engine/d3d/drawmodelshadows.cpp`).
The function uses the wrong light index in two places.

The error has an effect only when `MaxModelShadows` is 2 or 3. The menus
of the game set 0 or 1.

Fixed in the modern build: `src/engine/d3d/drawmodelshadows.cpp`,
MODERN.md M-B59.

### Direct3D: poly grid errors

`d3d.ren` 0x10021d50 (`d3d_DrawPolyGrid`, `src/engine/d3d/drawpolygrid.cpp`).
The index buffer leaks when it grows. The environment-map coordinates use sums where differences are necessary. The clip path possibly uses `g_ViewParams` where it must use `pParams`.

Fixed in the modern build: `src/engine/d3d/drawpolygrid.cpp`, MODERN.md
M-B60, for the index buffer and for the clip path (it projects with
`pParams`; a poly grid in the sky is the only different case). The
environment-map coordinates are not fixed, because the game never calls
`SetPolyGridEnvMap`: no level can show the result.

### Direct3D: the window rectangle uses the desktop width for its top

`d3d.ren` 0x1000fd10 (`d3d_Init`, `src/engine/d3d/common_init.cpp`).
`rect.top` is calculated from the width of the desktop, not from its height.

The software renderer has the same bug (`soft_Init`, `soft.ren` 0x10004580,
`src/engine/soft/common_init.cpp`; retail calculates `(right - left - width) / 2`
at 0x100049c1 and stores it in `rect.left` and in `rect.top`). In a
window, the top of the window is at the distance of the left side from
the top of the desktop. On a 1920x1080 desktop a 640x480 window starts
640 pixels from the top, and its bottom is below the screen.

Fixed in the modern build: `d3d.ren` in `src/engine/d3d/d3d_modern.cpp`,
MODERN.md M-6 (`d3dm_PlaceWindow`); `soft.ren` in
`src/engine/soft/common_init.cpp`, MODERN.md M-B07 (`LITHTECH_MODERN`).
The top uses the heights.

### Direct3D: the sky polygon light loop uses the wrong count

`d3d.ren` 0x100126a0 (`d3d_DrawSkyPoly`, `src/engine/d3d/d3d_skyobjects.cpp`).
The loop uses `m_nVertices`, not the vertex count after clipping.

The correct count is the count of `d3d_GetSkyPolyVertices` (before the
clip). It is different only when `FixTJunc` is on.

Fixed in the modern build: `src/engine/d3d/d3d_skyobjects.cpp`, MODERN.md
M-B58.

### Direct3D: GetTileSize uses < where <= is necessary

`d3d.ren` (`GetTileSize`, `src/engine/d3d/d3d_optimizedsurface.cpp`).
A size that is equal to the tile size gets the next larger tile.

Fixed in the modern build: `src/engine/d3d/d3d_optimizedsurface.cpp`,
MODERN.md M-B61.

### Direct3D: texture management errors

`d3d.ren` (`src/engine/d3d/d3d_texture.cpp`).
`FreePaletteData` does not decrement `g_PaletteList.m_nElements`. `GetPaletteData` leaks the data when `CreatePalette` fails. `CreateLMTextures` leaks, and sets `g_LMCounts` in its loop. `SelectTextureFormats` writes past the end of `g_SizeIndex`. `UploadTexture` uses 16-bit pixels for 8-bit formats.

Two parts are different from the text above. `GetPaletteData` does not
leak: the data stays in the list and the next call uses it again. The
error in `SelectTextureFormats` comes from the compiler: it does not set
the destination of the `memset` again on each pass.

Fixed in the modern build: `src/engine/d3d/d3d_texture.cpp`, MODERN.md
M-B62 (all but `GetPaletteData`, which needs no change).

### Direct3D: drawing errors

`d3d.ren` (`src/engine/d3d/d3d_draw.cpp`).
`DrawLightAddPoly` does not set z and rhw. `DeferPoly` can write through NULL. `RenderScene` sets the table sizes when the table is NULL.

The table sizes of `RenderScene` have no effect: the reader tests the
table pointer first.

Fixed in the modern build: `src/engine/d3d/d3d_draw.cpp`, MODERN.md M-B63
(all but `RenderScene`, which needs no change).

### ServerDE: GetForceIgnoreLimit does not set its result

`server.dll` and `Client.exe` (`CLTServer::GetForceIgnoreLimit`), `src/engine/shared/serverde_impl.cpp`.
The function does not write its `limit` out-parameter.

Fixed in the modern build: `src/engine/shared/serverde_impl.cpp`, MODERN.md M-B47 (`LITHTECH_MODERN`).

### ServerDE: the cone search finds the wrong objects

`server.dll` and `Client.exe` server 0x10023030, Client 0x44d9b0 (`si_FindObjectsTouchingCone`), `src/engine/shared/serverde_impl.cpp`.
The end square of the cone uses `vForward` where `vRight` is necessary, so its corners lie on a line. The object test adds `g_ConeRadius`, not its square.

Fixed in the modern build: `src/engine/shared/serverde_impl.cpp`, MODERN.md M-B47 (`LITHTECH_MODERN`). The game code does not use this search.

### ServerDE: the tree searches stop at the first object without server data

`server.dll` and `Client.exe` (the sphere and cone walks, `sm_GetPointContainers` 0x10025943), `src/engine/shared/serverde_impl.cpp`.
The loops `break` at an object with no `sd`; a `continue` was probably intended. The other objects in the node are not tested.

Not fixed, because it is not a bug. `obj_LinkIntoWorld` puts the server objects at the head of the list of a node and the client objects at its tail. Thus there is no server object after the first object without `sd`.

### ServerDE: SetupRotationAroundPoint uses a matrix that is not set

`server.dll` and `Client.exe` (`si_SetupRotationAroundPoint`), `src/engine/shared/serverde_impl.cpp`.
The function multiplies by a local matrix that it never initializes.

Fixed in the modern build: `src/engine/shared/serverde_impl.cpp`, MODERN.md M-B47 (`LITHTECH_MODERN`). The game code does not use this function.

### ServerDE: no NULL checks on object functions

`server.dll` and `Client.exe` (ScaleObject, GetLightRadius, SetLightRadius, SetModelAnimation, GetModelAnimation, GetModelPlaybackState, SetModelLooping, GetModelLooping; also `si_CreateObjectList` and `si_AddObjectToList` on a failed allocation), `src/engine/shared/serverde_impl.cpp`.
These functions do not test their object (or allocation) for NULL.

Fixed in the modern build: `src/engine/shared/serverde_impl.cpp`, MODERN.md M-B45 (`LITHTECH_MODERN`).

### ServerDE: GetModelCommandString can leave a string without its terminator

`server.dll` and `Client.exe` (`si_GetModelCommandString`), `src/engine/shared/serverde_impl.cpp`.
It calls `strncpy` with the full buffer length. `si_IsSoundDone`'s error message also names the wrong function ("ServerDE::GetSoundDuration").

Fixed in the modern build: `src/engine/shared/serverde_impl.cpp`, MODERN.md M-B45 (`LITHTECH_MODERN`).

### ClientDE: UpdateMovement does not set the offset without physics

`Client.exe` 0x404d00 (`CLTPhysicsClient::UpdateMovement`), `src/engine/client/clientde_impl.cpp`.
When the object has no physics, the function returns without a value in
`m_Offset`. The callers (`CMoveMgr::MoveLocalSolidObject`,
`CProjectileFX::Update`) do not set it before the call. Thus they can move
the object by a random value.

Fixed in the modern build: `clientde_impl.cpp`, MODERN.md M-B26
(`LITHTECH_MODERN`).
The offset is zero.

### ClientDE: GetObjectColor returns values up to 65025

`Client.exe` (`GetObjectColor`), `src/engine/client/clientde_impl.cpp`.
The function multiplies the color by 255 and does not divide, so the results
are in 0..65025, not 0..1 (the range in `client_de.h`). The game does not show this: it only gives the
values back to `SetObjectColor`, which multiplies by 255 again and keeps the
low byte. This is the initial byte, because 255 * 255 = 1 (modulo 256).

Fixed in the modern build: `clientde_impl.cpp`, MODERN.md M-B26
(`LITHTECH_MODERN`).
The results are 0..1. All 256 values come back as the same byte from
`SetObjectColor`, so the picture does not change.

### ClientDE: missing NULL checks

`Client.exe` (`SetLightRadius`; `cis_DrawBitmapToSurface` 0x40adc0; `GetSurfaceDims`), `src/engine/client/clientde_impl.cpp`.
`SetLightRadius` does not test `hObj`. `cis_DrawBitmapToSurface` does not test the result of `cr_ClipRect`. `GetSurfaceDims` writes through `pWidth` and `pHeight` when the surface is NULL.

Fixed in the modern build: `clientde_impl.cpp`, MODERN.md M-B26
(`LITHTECH_MODERN`).

### ClientDE: wrong function names in error messages

`Client.exe` (SetObjectDims, RotatePushObjects, GetPointShade, FreeServiceList, RenderObjects, SetPixel, WarpSurfaceToSurface), `src/engine/client/clientde_impl.cpp`.
The error messages name another function, for example "ClientDE::OpenFile" in GetPointShade.

Fixed in the modern build: `clientde_impl.cpp`, MODERN.md M-B26
(`LITHTECH_MODERN`).

### Direct3D: lightmap clamp off by one

`d3d.ren` 0x1002a3d0 (`lm_AddDynamicLights`, `src/engine/d3d/lightmap.cpp`).
It reads `g_ClampTable[out + 255]`, so each clamped value is 1 too low.

Fixed in the modern build: `src/engine/d3d/lightmap.cpp`, MODERN.md
M-B64.

### Direct3D: a new lightmap page is never used

`d3d.ren` 0x1002b280 (`d3d_PageInPolyLM`, `src/engine/d3d/lmpaging.cpp`).
The function compares the lightmap size with the page's used count, not with its free space.

Fixed in the modern build: `src/engine/d3d/lmpaging.cpp`, MODERN.md
M-B65.

### Direct3D: lightmap polygon overflows

`d3d.ren` (`d3d_QueueLMPoly` 0x10030640, `d3d_DrawLMPoly` 0x1002d460, `src/engine/d3d/lmworld.cpp`).
`d3d_QueueLMPoly` does not test the two `sb_Allocate` results for NULL. `d3d_DrawLMPoly` copies into a 64-entry local vertex array without a limit test, so a large polygon overruns the stack.

The same overflow is in `src/engine/d3d/drawlightmaps.cpp`: `d3d_DrawLMOnlyPoly` (0x1002f3c0) and `d3d_DrawPanLMPoly` (0x1002f7b0) copy vertices into a 64-entry local array and do not check the count.

Fixed in the modern build: the vertex arrays of `lmworld.cpp` and
`drawlightmaps.cpp` by MODERN.md M-B10; the `sb_Allocate` tests in
`src/engine/d3d/drawlightmaps.cpp`, `drawgouraud.cpp`, `drawoverlays.cpp`
and `lmsurfaces.cpp`, and the same vertex count test in the other
functions that draw polygons, by M-B66.

### Direct3D: world model light loop and texture state

`d3d.ren` 0x100282f0 (`src/engine/d3d/drawworldmodel.cpp`).
The dynamic-light loop uses `m_nVertices`, not the count from `d3d_GetPolyVertices` (they differ when FixTJunc is on). The inline texture bind clears stage 0 for a NULL texture, but marks `g_pCurTexture[g_CurTextureStage]` as NULL.

`g_CurTextureStage` is always 0, so the texture state error has no
effect.

Fixed in the modern build: `src/engine/d3d/drawworldmodel.cpp`, MODERN.md
M-B58.

### Direct3D: the world tree list test

`d3d.ren` 0x10032fb0 (`wt_AddNodeObjects`, `src/engine/d3d/worldtree.cpp`).
The end-of-list test uses only `*pppList`, not the next free entry.

The software renderer has the same bug: `soft.ren` 0x10027b90 (`src/engine/soft/worldtree.cpp`).

The list functions `d3d_AddNodeObjects` (`src/engine/d3d/tagnodes.cpp`)
and `soft_AddNodeObjects` (`src/engine/soft/soft_display.cpp`) have no
test.

Fixed in the modern build: the two `worldtree.cpp` files, `tagnodes.cpp`
and `soft_display.cpp`, MODERN.md M-B67.

### Server: RemoveAllObjectsFromWorld can loop without end

`server.dll` and `Client.exe` (`sm_RemoveAllObjectsFromWorld`, `src/engine/shared/servermgr.cpp`).
The loop does not stop if the first object is CF_STATIC and `bRemoveStatic` is FALSE.

Fixed in the modern build: `src/engine/shared/servermgr.cpp`, MODERN.md M-B44 (`LITHTECH_MODERN`).

### Server: AddClientObjects does not test for the end of the list

`server.dll` and `Client.exe` (`sm_AddClientObjects`, `src/engine/shared/servermgr.cpp`).
The loop does not test for the end of the list.

Fixed in the modern build: `src/engine/shared/servermgr.cpp`, `src/engine/shared/s_client.cpp`, `src/engine/shared/visit_pvs.cpp`, MODERN.md M-B44 (`LITHTECH_MODERN`). The missing test is the one for the end of the buffer of the visit (5000 entries). `sm_VisListFn` did not have it either.

### Server: BPrint uses the message as a format string

`server.dll` and `Client.exe` (`si_BPrint`, `sm_BroadcastPrint` server 0x10027cb2, `src/engine/shared/servermgr.cpp`).
The formatted text is given to `sm_BroadcastPrint` as a format string again. A '%' in a message reads arguments that are not there.

Fixed in the modern build: `src/engine/shared/serverde_impl.cpp`, `src/engine/shared/servermgr.cpp`, MODERN.md M-B42 (`LITHTECH_MODERN`). `si_CPrint` had the same bug. The print functions of the console (`dsys_interface.cpp`, `concommand.cpp`, `debugging.cpp`) also do not write past their buffers now.

### Sound: the wave parsers skip only the fmt chunk correctly

`server.dll` and `Client.exe` (Client 0x45aa10, 0x45b310; server 0x10028c09; `src/engine/client/soundbuffer.cpp`, `src/engine/shared/sounddata.cpp`).
Other chunks are not skipped correctly. SoftSnd.dll's parser has the same error.

Eight of the 2102 sounds of the game have a "fact" chunk before the data
(`BUMP1.WAV` and `BUMP2.WAV` of the four major characters), and retail cannot
load them. We found no reference to them in the game code or the archives.

A sound that streams and that the parser cannot read crashes the game:
`CStreamingSoundBuffer::Init` and `Reload` release the file and keep its
address in `m_pStream`, and the destructor then releases it again. A damaged
file, or a valid file with a chunk that retail cannot skip, is sufficient. We
saw the crash with files in `Custom`.

Fixed in the modern build: `src/engine/client/soundbuffer.cpp`,
`src/engine/shared/sounddata.cpp`, MODERN.md M-B81.

### Sound: CSoundMgr::Term can loop without end

`server.dll` and `Client.exe` (Client 0x45dbd0, `src/engine/client/soundmgr.cpp`).
In the buffer-list loop, a link with no data does not go to the next link. In practice the list has no such links.

Fixed in the modern build: `src/engine/client/soundmgr.cpp`,
MODERN.md M-B87.

### Client: SendUpdate compares and copies the wrong buffer

`Client.exe` 0x401610 (`CClientMgr::SendUpdate`, `src/engine/client/c_net.cpp`).
The `memcmp` and `memcpy` use the wrong buffer, so the change test does not work as intended.
The two buffers are arrays of `int` and of bytes. With two or more
commands on, a change of a command that does not change their number (one
command goes off and a different one comes on in the same frame) can be
missed. It then goes to the server only with the next heartbeat, 0.2
seconds later.

Fixed in the modern build: `c_net.cpp`, MODERN.md M-B24 (`LITHTECH_MODERN`).
The packet does not change.

### Client: GetSharedTexture does not test its allocation

`Client.exe` 0x401fa0 (`cm_GetSharedTexture`).
The function does a `memset` on the `sb_Allocate` result without a NULL test.

Fixed in the modern build: `c_util.cpp`, MODERN.md M-B25 (`LITHTECH_MODERN`).

### Client: c_ProcessError gives OnEvent the disconnect bit

`Client.exe` (`c_ProcessError`).
The error code goes to the shell's `OnEvent` with the disconnect bit still set.
Shogo's `CRiotClientShell::OnEvent` removes the bit itself, so the player
sees no difference.

Fixed in the modern build: `c_util.cpp`, MODERN.md M-B25 (`LITHTECH_MODERN`).

### Client: cfm_GetFileIdentifier can read an uninitialized name

`Client.exe` 0x4044e0 (`cfm_GetFileIdentifier`, `src/engine/client/client_filemgr.cpp`).
On one path `pFilename` is used without a value.

Fixed in the modern build: `client_filemgr.cpp`, MODERN.md M-B25
(`LITHTECH_MODERN`).

### Client: GetClientFileIDInfo frees struct-bank memory with dfree

`Client.exe` (`GetClientFileIDInfo`).
The memory comes from a struct bank but is freed with `dfree`.

Fixed in the modern build: `clientshell.cpp`, MODERN.md M-B25
(`LITHTECH_MODERN`).

### Engine: InitExtraClassData returns an error on success

`Client.exe` (`InitExtraClassData`, `src/engine/shared/classmgr.cpp`).
The function returns DE_ERROR on success too. The caller ignores the result. `bm_GetInstanceHandle` also prints the name "bm_SetInstanceHandle" in its error message.

Fixed in the modern build: `src/engine/shared/classmgr.cpp`, `src/engine/shared/bindmgr.cpp`, MODERN.md M-B51 (`LITHTECH_MODERN`).

### World loading: light table and memory accounting errors

`Client.exe` and `server.dll` (`src/engine/shared/de_mainworld.cpp`).
`w_InitLightTable` does not set the alpha byte, and adds a sample count to `g_WorldMemory` where `DeleteWorldBsp` subtracts bytes. `w_LoadStaticLights` continues with stale data after a property that is too long. The client loads the light maps into +4 but frees the ones at +0. The memory total leaves out the portal array.

Fixed in the modern build: `src/engine/shared/de_mainworld.cpp`, MODERN.md M-B50 (`LITHTECH_MODERN`). The size of the light maps also goes into `g_WorldMemory`.

### Smacker video: double free and no clipping of large videos

`Client.exe` and `server.dll` (`smk_StartVideo`, `src/engine/client/de_smacker.cpp`).
It frees an invalid smackw32.dll but keeps the handle, so `StopVideo` frees it again. For a video larger than the screen, an unsigned subtraction gives a very large offset, so the clipping never runs.

Fixed in the modern build: `de_smacker.cpp`, MODERN.md M-B27
(`LITHTECH_MODERN`). When a video does not open, the library is also
freed.

### Demo playback: a failed read leaves a released stream

`Client.exe` and `server.dll` (`CDemoMgr::StartPlayback`, `src/engine/client/demomgr.cpp`).
After a failed read it releases the stream but keeps the pointer, so `Term` releases it again.

Fixed in the modern build: `demomgr.cpp`, MODERN.md M-B28 (`LITHTECH_MODERN`).

### DirectPlay driver errors

`Client.exe` and `server.dll` (`src/engine/shared/dplaydriver.cpp`).
`HostGetPacket` and `ClientGetPacket` set the receive size only once, so a later large message can fail, and after that error the size can be more than the 1024-byte buffer. `ClientGetPacket` prints "DPSYS_DESTROYPLAYERORGROUP" for every system message. `HostLobbyLaunchSession` returns LT_OK when `QueryInterface` fails. `ConnectTCP` tests a DRESULT as a BOOL, so a successful join gives LT_CANTBINDTOPORT and a failed join gives LT_OK.

Fixed in the modern build: `src/engine/shared/dplaydriver.cpp`, MODERN.md M-B43 (`LITHTECH_MODERN`).

### File and message errors

`Client.exe` and `server.dll` (`src/engine/shared/csbase.cpp`, `de_file.cpp`).
`CSBase::ReadFromMessageString`'s error message names "CSBase::ReadFromMessageWord". `RezFileStream::Read` prints "%u" with no argument.

Fixed in the modern build: `src/engine/shared/csbase.cpp`, `src/engine/shared/de_file.cpp`, MODERN.md M-B51 (`LITHTECH_MODERN`).

### File transfer: files larger than 984 bytes never finish

`Client.exe` and `server.dll` (`fts_MaybeSendDataBlock`, `src/engine/shared/ftserv.cpp`).
The function never decreases `m_nBytesLeft`. Also `fts_Init` sets `m_ServerFlags` to 0 after it stores the caller's flags, so the flags have no effect, and `fts_Update` with TODO_REMOVEFILE does not decrement `m_nTotalFiles` and `m_nNeededFiles`. Also `CServerMgr::Update` (`src/engine/shared/servermgr.cpp`) sets `m_TrueFrameTime` to 0 at each step, and the file transfers use this time after the step. Thus their clock does not move while a level runs, and the server sends no block.

Fixed in the modern build: `src/engine/shared/ftserv.cpp`, `src/engine/shared/servermgr.cpp`, MODERN.md M-B38 (`LITHTECH_MODERN`). The flags are not fixed, because `FTSFLAG_LOCAL` would start a second notification of each file (`clienthack_OnNewFile`) for the local client, which already gets the file descriptions, and no caller gives the other flags. A client that says "I have it" about the file that is in transfer does not free this file now (in retail the transfer then uses freed memory).

### Intersection: the bounding box test uses the X axis for every face

`Client.exe` and `server.dll` (`i_BoundingBoxTest`, `src/engine/shared/fullintersectline.cpp`).
Every face plane normal is set to the X axis.

Fixed in the modern build: `src/engine/shared/fullintersectline.cpp`, MODERN.md M-B47 (`LITHTECH_MODERN`). Only the plane changes, not the hit and not its point. The game uses this plane for the effects of an impact, the sprites on a surface, the bounce of debris and the position of the camera. The physics of the players and the AI do not use it.

### Save games: the animation time is written where it must be read

`Client.exe` and `server.dll` (`sm_CreateNextObject`, `src/engine/shared/game_serialize.cpp`).
On restore the function writes the uninitialized animation time to the stream instead of reading it. The time is never set, and the stream data after it is read from the wrong place.

Fixed in the modern build: `src/engine/shared/game_serialize.cpp`, MODERN.md M-B49 (`LITHTECH_MODERN`). The format of the file does not change: the save already has these 4 bytes.

### Common interface: model node 0 cannot be named; compression scale errors

`Client.exe` and `server.dll` (`src/engine/shared/impl_common.cpp`).
`ci_GetModelNodeName` tests `hNode`, not `pName`, so node 0 can never be named; its error message says "GetNextModelNode". `ic_ReadCompVector` divides by 2^18, but the writer scales by 2^18-1. `ic_CompressPos` scales by 65536, so a position on the maximum side of the world box becomes 0; the overflow bit is only in `m_Extra`, which is never sent. `SetForceIgnoreLimit` and `SetObjectMass` report their errors with the Get names.

Fixed in the modern build: `src/engine/shared/impl_common.cpp`, MODERN.md M-B48 (`LITHTECH_MODERN`). The wire format does not change: the decoder uses the scale of the encoder, and a position on the maximum side (or past a side) of the world box gets the nearest value in the box.

### Render modes: _findclose is never called

`Client.exe` and `server.dll` (`dsi_GetRenderModes`, `src/engine/shared/dsys_interface.cpp`).
The function never calls `_findclose` after `_findfirst("*.ren")`.

Fixed in the modern build: `src/engine/shared/dsys_interface.cpp`, MODERN.md M-B51 (`LITHTECH_MODERN`).

### Server: DetachClient writes through a NULL packet

`server.dll` and `Client.exe` Client 0x443f20, server 0x1001bf32 (`sm_DetachClient`, `src/engine/shared/s_client.cpp`).
A detach crashes when the client has an object. `sm_GetClientFileIDInfo` (server 0x1001d2ec) also frees a struct-bank item with `dfree` on its error path.

Fixed in the modern build: `src/engine/shared/s_client.cpp`, MODERN.md M-B41 (`LITHTECH_MODERN`).

### Server: network messages that a client can use to stop the server

`server.dll` and `Client.exe` (`src/engine/shared/s_net.cpp`, `netmgr.cpp`).
`OnClientUpdatePacket` uses the command 255, which is past the end of its array of 255 commands. `OnCommandStringPacket`, `OnConnectStagePacket` and `OnHelloPacket` do not test for a NULL client. `OnHelloPacket` leaks the data of the hello before it, and it uses the length in the packet without a test. `CNetMgr::GetPacket` uses a connection that a disconnect message in a packet group deleted. A message that has only its header gives a length of 0 to its handler.

Fixed in the modern build: `src/engine/shared/s_net.cpp`, MODERN.md M-B40, and `src/engine/shared/netmgr.cpp`, MODERN.md M-B36 (`LITHTECH_MODERN`).

### IMA music: a crash when the game stops

`ima.dll` and `AM18.DLL` (`music_TermDriver`, `src/engine/client/musicdriver.cpp`).
The engine frees `ima.dll` when the game stops. This also takes `MSYNTH25.DLL` and `AM18.DLL` out of memory. A timer thread of `AM18.DLL` can still be in its callback, and then it uses code that is not there. The settings are already saved.

`IMUSIC25.DLL` has a second bug, which is in Microsoft's runtime. Its scheduler thread (0x35442c72) plays and releases the events of a section, and `Stop` (0x354439e5) releases the same events in the thread of the game. There is no lock for these lists (0x35457c46). A list can break when the music stops or changes: the game crashes, or it hangs in a list that has no end.

Fixed in the modern build: `src/engine/lib/IMAMgr/imamgr.cpp`, MODERN.md M-B92 (`LITHTECH_MODERN`).

### Client: a damaged object update from a server is not tested

`Client.exe` (`src/engine/client/shellnet.cpp`, `UnpackObjectChange` and `ReadNewObjectInfo`).
The list of the attachments stops only at its end mark: if the message ends before the mark, the loop does not stop correctly. The length of the special effect data comes from the message (a maximum of 65535), but the packet for it has 1024 bytes. A file name of 100 characters or more has no terminator.

Fixed in the modern build: `src/engine/client/shellnet.cpp`, MODERN.md M-B91 (`LITHTECH_MODERN`).

### Server: a large packet is sent with the packet-group ID

`server.dll` and `Client.exe` (`sm_SendPacketToClient`, `src/engine/shared/s_net.cpp`).
A packet that is too large for a packet group is sent with the ID `SMSG_PACKETGROUP`, not with its own ID.

Fixed in the modern build: `src/engine/shared/s_net.cpp`, MODERN.md M-B39 (`LITHTECH_MODERN`). A retail client already knows the packet with its own ID.

### Demos with packets cannot be recorded or played

`server.dll` and `Client.exe` (`sm_DemoRecordPacket`, `sm_ReadDemoRecord`, `sm_ReadDemoFrame`, `src/engine/shared/server_demo.cpp`).
`sm_DemoRecordPacket` writes the 8-byte local record with the length `m_DataLen - 0x3f8`, so it writes stack memory and never the packet data. `sm_ReadDemoRecord` refuses records longer than 8 bytes. `sm_ReadDemoFrame` uses 4 bytes from the file as a `CPacket*` and releases it.

Not fixed, because nothing in the engine can start a record (no code opens `m_pDemoStream`), thus there are no demos to play. The memory errors are fixed: `src/engine/shared/server_demo.cpp`, MODERN.md M-B54 (`LITHTECH_MODERN`). The record function writes no packet record, and the playback refuses such a record, a negative length and a client that does not exist.

### ServerInterface: no check of the server manager

`server.dll` and `Client.exe` (`src/engine/server/server_interface.cpp`).
`GetServiceList`, `FreeServiceList`, `SelectService`, `UpdateSessionName` and `SendTo` do not check `m_pServerMgr`.

Fixed in the modern build: `src/engine/server/server_interface.cpp`, MODERN.md M-B45 (`LITHTECH_MODERN`).

### Sprites: a division by the frame rate without a test

`Client.exe` and `server.dll` (`spr_Create`, `src/engine/client/sprite.cpp`).
A short or empty sprite file gives a frame rate of 0, and the function divides by it.
When `spr_Create` fails, `spr_Load` (`setupobject.cpp`, 0x4554c0) does not
release the stream.

Fixed in the modern build: `sprite.cpp`, `setupobject.cpp`, MODERN.md M-B29
(`LITHTECH_MODERN`). A frame rate of 0 becomes 1. A short file, or a
number of frames that the file cannot have, is not a sprite.

### Stream and font allocation is not tested

`Client.exe` and `server.dll` (`streamsim_Open`, `streamsim_OpenFile`, `src/engine/shared/streamsim.cpp`; `cf_CreateFont`, `src/engine/client/text_mgr.cpp`).
`streamsim_Open` leaves the file open when `new` fails. `streamsim_OpenFile` does not test the result of `new`, and `cf_CreateFont` does not test the result of `malloc`.

Fixed in the modern build (`LITHTECH_MODERN`): `src/engine/client/text_mgr.cpp`, MODERN.md M-B25, and `src/engine/shared/streamsim.cpp`, MODERN.md M-B51.

### PVS visit can write past its 5000 entries

`Client.exe` and `server.dll` (`vis_AddObjects`, `vis_AddServerObjects`, `src/engine/shared/visit_pvs.cpp`).
The test compares the start of the list with the end of the buffer, not the current position.

Fixed in the modern build: `src/engine/shared/visit_pvs.cpp`, MODERN.md M-B44 (`LITHTECH_MODERN`).

### TCP/IP driver errors

`Client.exe` and `server.dll` (`src/engine/shared/tcpdriver.cpp`).
`SendDisconnect` sends 3 bytes but sets only 2. `JoinSession` prints a format with 6 numbers but gives 5 values, and leaves the socket open when it times out. A host ignores every driver message from an address that is already connected, the disconnect message too.

Fixed in the modern build: `src/engine/shared/tcpdriver.cpp`, MODERN.md M-B37 (`LITHTECH_MODERN`). Also: `tcp_BuildSockaddrFromString` tests the length of the host name, and an empty or too large datagram does not stop the reads of the datagrams after it.

### Input: memset after new, device leaks, NULL use

`Client.exe` and `server.dll` (`src/engine/client/input.cpp`).
`DeviceEnumCallback` and `input_AddTrigger` run `memset` after `new`: this
clears what the constructor set, and writes through NULL if `new` fails.
`input_EnableDevice` leaks one DirectInput device for each device.
`input_ListDevices` uses a NULL `g_pDirectInput` after it prints "Input not
initialized". `input_AddBinding` can write through NULL and discards a
`stricmp` result. `input_GetDeviceBindings` and `input_ShowDeviceObjects`
leak. `input_EndDeviceTrack` (0x42dc10) frees the object list only of a device that was off before the track.

Fixed in the modern build: `input.cpp`, MODERN.md M-B30 (`LITHTECH_MODERN`).
The `memset` of the triggers stays: the constructor sets
`m_bJustWentDown`, and a new binding would run its console command at
once. The `stricmp` result has no use, and stays.

### Input: an axis can jump at a high frame rate

`Client.exe` 0x42b380 (`input_ReadInput`, `src/engine/client/input.cpp`).
The function spreads each axis event over a time, and divides the change
by it. The time is a minimum of `InputRate` only when the time left is
less than two times the frame time (`jae` at 0x42b615). `GetTickCount`
changes only each 10 to 16 ms, so above approximately 60 to 100 frames a
second the frame time is 0 in many frames. Then the minimum does not
apply. When the event has the same time stamp as the last read, the time
is 0, and the function divides by 0 (`fidiv` at 0x42b672 and 0x42b6b3).
The state of the axis then gets a value that is not correct. Also, the time is
unsigned but `fidiv` reads it as signed: an event with a time stamp
before the last read moves the axis in the opposite direction.

In the modern build this applies to the pad, to `OldMouseLook 1`, and to
the wheel when raw input does not give it (raw input does not use this
code).

Fixed in the modern build: `input.cpp`, MODERN.md M-B31
(`LITHTECH_MODERN`). The time is always 1 ms or more.

### Input: a long binding or a '%' in a binding breaks the saved configuration

`Client.exe` 0x42cfa0 (`input_SaveBindings`, `src/engine/client/input.cpp`).
The function joins all the actions of a trigger in `str[1024]` on the
stack with `sprintf` and `strcat`, and does not test the length. Then it
gives `str` to `fprintf` as the format string. A '%' in a console command
that is bound to a key reads arguments that are not there: `%s` writes
other memory into `autoexec.cfg`, and can stop the game.

The engine reads at most 499 characters of a line of `autoexec.cfg`, but
the saved line is longer: each action gets two numbers. One `bind` line
with 27 short console commands gives 1031 characters. The game then
stops when it saves the file, and the rest of the configuration is lost.

Fixed in the modern build: `input.cpp`, MODERN.md M-B34
(`LITHTECH_MODERN`). The function writes each part to the file.

### LASM: leaks, and a value used as a format string

`Client.exe` and `server.dll` (`src/engine/shared/lasm.cpp`).
`lasm_ClearFunction` leaks the names of the local variables. `lasm_DestroyMachine` does not free the hash table, the stack or the machine, so the error paths of `lasm_CreateMachine` leak too. `lasm_RunFunction` does not restore the caller's state on a bad opcode. `fn_Printf` gives its output to ConsolePrint as the format string, so a '%' in a value is formatted again.

Fixed in the modern build: `src/engine/shared/lasm.cpp`, MODERN.md M-B52 (`LITHTECH_MODERN`). Also: a string token has a length limit now (retail writes past its 100 characters), and the buffer of `printf` is large enough for all its values.

### Models: memory statistics leave out two arrays

`Client.exe` and `server.dll` (`model_LoadGeometry`, `model_LoadNode`, `src/engine/shared/model.cpp`).
The statistics do not count `m_TriUVs` and `m_DefVertices`.

Fixed in the modern build: `src/engine/shared/model.cpp`, MODERN.md M-B50 (`LITHTECH_MODERN`).

### PCX loading: tests that cannot work

`Client.exe` and `server.dll` Client 0x433640 (`pcx_Create`, `src/engine/client/load_pcx.cpp`).
Its NULL test of `&pBitmap->m_Data` is always false, and it does not test
`dalloc`. (The header test is before the allocation, so a bad header leaks nothing.)
The function also does not test the size of the picture, or a line in the
file that is longer than its width. A bad file writes past the bitmap, on
the heap.

Fixed in the modern build: `load_pcx.cpp`, MODERN.md M-B32 (`LITHTECH_MODERN`).

### Huffman: SaveTree never frees the tree nodes

`Client.exe` 0x4266a0 and `server.dll` 0x1000e65d (`CHuffCounter::SaveTree`, `src/engine/shared/huffman.cpp`).
Each table that the function saves leaks its tree.

Fixed in the modern build: `src/engine/shared/huffman.cpp`, MODERN.md M-B51 (`LITHTECH_MODERN`).

### Net manager: freed small nodes break the free list order

`Client.exe` and `server.dll` (`FreeQueueNode`, `src/engine/shared/netmgr.cpp`).
A small node goes to the tail of the free list, so the list loses its size order.

Fixed in the modern build: `src/engine/shared/netmgr.cpp`, MODERN.md M-B53 (`LITHTECH_MODERN`).

### Packets: ReadRaw can read data that nobody wrote

`Client.exe` and `server.dll` (`CPacket::ReadRaw`, `src/engine/shared/packet.cpp`).
The read is clipped at `m_MaxDataLen`, not `m_DataLen`. Also `ct_UncompressPacket` ignores the result of `Uncompress`.

Fixed in the modern build: `src/engine/shared/packet.cpp`, `src/engine/shared/huffman.cpp`, MODERN.md M-B35 and M-B36 (`LITHTECH_MODERN`). `Uncompress` also tests the end of its output and a damaged tree.

### Render: the palette count does not decrease

`Client.exe` and `server.dll` (`r_RemovePalette`,
`src/engine/shared/parse_world_info.cpp`).
The palette count at +0x168 is not decremented.
No code reads the count, so this has no effect.

Fixed in the modern build: `parse_world_info.cpp`, MODERN.md M-B33
(`LITHTECH_MODERN`).

### Movement: standing-object overflow and a wrong radius

`Client.exe` and `server.dll` (`src/engine/shared/moveobject.cpp`).
`MoveObject` and `RotateWorldModel` write a 33rd standing object past the end of `StartPosInfo[32]`. `ChangeObjectDimensions` sets `m_RadiusSqr` to `Dims·Dims`, not to the square of `m_Radius`. The push loop of `MaybeCollideWorldModel` has no upper limit.

Fixed in the modern build: `src/engine/shared/moveobject.cpp`, MODERN.md M-B44 (`LITHTECH_MODERN`). `m_RadiusSqr` is not fixed, because `Dims·Dims` is the exact square of the radius of the box; `m_Radius` has a margin of 0.5 in addition. The sphere search (the range of explosions) uses `m_RadiusSqr`, thus a change would make the explosions larger. The push loop stops after 20000 units, which is more than the size of a world.

### Software renderer: particle dither and surface allocation errors

`soft.ren` (`src/engine/soft/drawparticles.cpp`, `tagnodes.cpp`).
`DrawParticleBatch` (0x10019a80) takes the X position in the dither
mask from the pixel count of the particle, not the screen X, so the
pattern moves on each line. `AddPoly` (0x100114a0) gives a NULL surface
to `soft_InitSurf` when `sb_Allocate` fails. `SetupSurf` calculates a
normal that it never uses.

Fixed in the modern build: `src/engine/soft/drawparticles.cpp` and
`tagnodes.cpp`, MODERN.md M-B68. The unused normal has no effect and
stays.

### Software renderer: texture, world model, sky and sprite errors

`soft.ren` (`src/engine/soft/`). `MakePaletteLookup` (0x10025900) takes
green from the blue byte when BrightRamps is on. `BindTexture`
(0x10024fd0) swaps pitch and width in the small-mip copy.
`SetModelTexture` reads `m_nMips` before its NULL check.
`soft_LightWMPoly` ignores its `nVerts` argument, and the clip in
`DrawWMPoly` advances the scratch pointer twice for each plane.
`DrawPolyGrid` leaks the old index buffer when it grows. `DrawSkyBox`
always uses the view position's x as the plane distance, and the
fallback path of `DrawSkyObjects` draws nothing. `g_bChromakeySprites`
is written but never read.

Fixed in the modern build: `src/engine/soft/soft_texture.cpp`,
`drawworldmodel.cpp`, `tagnodes.cpp`, `drawpolygrid.cpp` and
`drawskyobjects.cpp`, MODERN.md M-B69. Not fixed: the fallback of
`DrawSkyObjects`, because the software renderer has no code to draw sky
world models (a missing feature), and `g_bChromakeySprites`, because it
has no effect.

### Software renderer: small errors in the rasterizer and the setup

`soft.ren` (`src/engine/soft/`). The remainder loop of the perspective
span compares and stores `(z >> 16) & 0xffff` in the z-buffer, where
the main loop uses the full 16.16 z; nothing calls `DrawPerspTriangle`,
so this has no effect. The out-of-memory message names
"d3drender.dll". `soft_EnumDDrawCallback` copies 100 characters with
`strncpy` into a 100-byte name, so there can be no terminating zero.
`soft_InitFrame` resets the node frame codes twice (as `d3d.ren` does).

Fixed in the modern build: `src/engine/soft/common_stuff.cpp`,
`common_draw.cpp`, `common_init.cpp` and `gdenum.cpp`, and the same files
of `src/engine/d3d`, MODERN.md M-B70. `DrawPerspTriangle` is not fixed,
because nothing calls it.

### Direct3D: model shadows use the wrong animation

`d3d.ren` 0x1001f134 (`d3d_DrawModelShadows`, `src/engine/d3d/drawmodelshadows.cpp`).
The function gives the from-animation (tracker +0x20) as the
to-animation too, so shadows do not blend between animations.

Fixed in the modern build: `src/engine/d3d/drawmodelshadows.cpp`,
MODERN.md M-B59.

### Sound: the listener's up vector goes in as the right vector

`Client.exe` 0x4086df (`ci_SetListener`, `src/engine/client/clientde_impl.cpp`).
The function gives forward, then up, to `CSoundMgr::SetListener`, which
takes forward, then right. `m_vListenerUp` thus becomes up x forward
(the right vector), and the Miles listener is turned 90 degrees.

The right vector of the listener (`m_vListenerRight`) thus gets the up
vector. Without a 3D provider (the default) the engine pans the 3D sounds
with it: the pan follows the height of a sound, not its side. This occurs
only while a camera is the listener (its `IsListener` property: 17 cameras
in 8 worlds of `SHOGO.REZ`, for example `01_AMBUSH` and `04_SHUTTLEBAY`).
A second error hides behind it: `CSoundMgr::SetListener` calculates right x
forward, which points down when it gets the correct right vector.

Fixed in the modern build: `src/engine/client/clientde_impl.cpp`,
`src/engine/client/soundmgr.cpp`, MODERN.md M-B88.

### Sound: GetReverbProperties copies damping for the decay time flag

`Client.exe` 0x45fde0 (`CSoundMgr::GetReverbProperties`,
`src/engine/client/soundmgr.cpp`). When `REVERBPARAM_DECAYTIME` is set,
the function copies the damping value.

The decay time itself is correct; the caller gets the damping with the wrong
flag. No caller reads the damping, so nothing changes in the sound.

Fixed in the modern build: `src/engine/client/soundmgr.cpp`,
MODERN.md M-B89.

### The world goes faster than real time above 100 frames a second

`Client.exe` 0x452ef0 and `server.dll` 0x100269b7 (`CServerMgr::Update`,
`src/engine/shared/servermgr.cpp`). The client calls the server once
each frame. Each call is one tick, and the tick time is the time since
the previous call, held between 0.01 and 0.2 s. Above 100 frames a
second each tick takes more game time than the real time: at 200 frames
a second the AI, the doors and the projectiles go 2 times as fast.

Fixed in the modern build: `src/engine/shared/servermgr.cpp`, MODERN.md
M-10 (`LITHTECH_MODERN`). A tick runs only when 10 ms have passed.

### The animations lose a fraction of a millisecond each frame

`Client.exe` 0x4019b0, 0x401ac0, 0x401bf0, 0x401c50
(`cm_UpdateParticleSystems`, `cm_UpdateAnimations`,
`cm_UpdateSurfaceSprites`, `cm_UpdatePolyGrids`,
`src/engine/client/c_util.cpp`) and `server.dll` 0x1001f03f
(`sm_UpdateModel`, `src/engine/shared/s_object.cpp`; `Client.exe`
expands it in `FullObjectUpdate`, 0x449540). The trackers get
`(int)(frame time * 1000)`. The fraction is lost each frame. A frame
time such as 0.004999 (a float difference of two times) becomes 4 ms.
The animations, and the weapons that fire at the rate of their
animations, are slower at high frame rates.

Fixed in the modern build: the same files, MODERN.md M-10
(`LITHTECH_MODERN`). The fraction stays for the next frame.

### The rise after a duck is faster at a high frame rate

`CShell.dll` 0x10036a70 (`CRiotClientShell::UpdateDuck`,
`src/Shogo/ClientShellDLL/RiotClientShell.cpp`). Each frame of the rise
adds `m_fDuckUpV * (fTime - m_fStartDuckTime)`: the speed times all the
time since the start of the rise, not the time of the frame. The sum
grows with the number of frames: at 60 frames a second the view rises
2 times as fast as at 30.

Fixed in the modern build: `RiotClientShell.cpp`, MODERN.md M-10. The
rise is that of 30 frames a second at all frame rates.

### Some movements of the client are for each frame, not for each second

`CShell.dll` 0x10032750 (`CRiotClientShell::CalculateCameraRotation`:
the look up and look down keys and the look spring, 0.075 radians each
frame), 0x10036950 (`UpdateHeadCant`: the head tilt while the player
strafes), 0x10013710 (`CMoveMgr::UpdatePushers`: the push of an
explosion is added each frame), 0x10012ac0 (`CMoveMgr::UpdateMotion`:
the spectator's velocity starts at zero each frame, so the speed is
proportional to the frame time) and 0x10013c20
(`CMoveMgr::MoveLocalSolidObject`: a move of 0.1 or less in a frame is
not made), `src/Shogo/ClientShellDLL/`. Thus these movements change
with the frame rate.

Fixed in the modern build: `RiotClientShell.cpp`, `CMoveMgr.cpp`,
MODERN.md M-10. Each amount is for each frame of 30 frames a second.

### Whole particles or pixels each frame

`CShell.dll` 0x1000fed0 (`CBulletTrailFX::Update`,
`src/Shogo/ClientShellDLL/BulletTrailFX.cpp`): the bubble trail of a
bullet under water makes `(int)` particles each frame; at a high frame
rate that is 0, and the trail has no particles. 0x1001cb20
(`CMissionObjectives::Draw`, `MissionObjectives.cpp`): the objectives
screen opens and closes by `(int)(frame time * 1000)` pixels each frame;
above 1000 frames a second it does not move and does not stop.

Fixed in the modern build: the same files, MODERN.md M-10. The fraction
stays for the next frame.

### The music is silent on Windows NT and later

The game ships Microsoft's Interactive Music Architecture 2.5 runtime
without `dslite.dll`. Its mixer, `AM18.dll`, calls `GetVersionExA`. On
Windows 95 and 98 it loads `dsound.dll`; on an NT system (Windows NT,
2000, XP and later, and Wine) it loads only `dslite.dll` (`AM18.dll`
0x353e466d, 0x353e40c0, 0x353e4040). That file is not in the game and
not in Windows. The load fails, the synthesizer is released, and the
music plays to no device. No error shows. This is a packaging bug, not a
code bug: Shogo's own code (`ima.dll`) is correct.

Fixed in the modern build: `src/modern/dslite/`, MODERN.md M-15. The
game directory has our `dslite.dll`, which forwards `DirectSoundCreate`
to the system's `dsound.dll`.

### LeakFile with no file name uses a pointer that is not set

`CShell.dll` 0x1002e730 (`LeakFileFn`,
`src/Shogo/ClientShellDLL/RiotClientShell.cpp`). The console command
tests `argc < 0`, which is never true (retail: `test eax,eax; jge`).
When the command has no file name, it gives `argv[0]` to `fopen`. The
engine's argument array is on the stack and is not cleared, so this
pointer is not set. The game can stop with an error, or it can open a
different file. The test must be `argc < 1`.

Fixed in the modern build: `RiotClientShell.cpp`, MODERN.md M-B02. With
no file name, the command shows its usage.

### The Z speed of the sky shadows is the X speed

`CShell.dll` 0x10039680 (`CRiotClientShell::FirstUpdate`,
`src/Shogo/ClientShellDLL/RiotClientShell.cpp`). The function reads the
server variable `PanSkyOffsetX` into `m_fPanSkyOffsetX` and also into
`m_fPanSkyOffsetZ` (retail pushes the string "PanSkyOffsetX" at
0x100396ed and at 0x10039702). The `WorldProperties` object of the
level sets `PanSkyOffsetZ` correctly, but the client does not read it.
Thus the moving shadow texture of the sky goes along Z at the X speed.
Two retail levels have different values: `Worlds/04_SHUTTLEBAY.dat`
(X 100, Z 10; the shadows go along Z 10 times too fast) and
`Worlds/29_AIRSHIP.dat` (X 0, Z 128; the shadows do not move).

Fixed in the modern build: `RiotClientShell.cpp`, MODERN.md M-B03. The
function reads `PanSkyOffsetZ`.

### The screen tint fades out in the ramp-up time

`CShell.dll` 0x10033210 (`CRiotClientShell::UpdateScreenTint`,
`src/Shogo/ClientShellDLL/RiotClientShell.cpp`). In the ramp-down part,
the function divides by `m_fTintRampUp`, not by `m_fTintRampDown`
(retail: `fdiv DWORD PTR [esi+0x70]` at 0x1003332f, 0x1003333e and
0x10033350; `+0x70` is `m_fTintRampUp`, `+0x74` is `m_fTintRampDown`).
All the callers give a ramp-up of 0.1 or 0.2 seconds (0.1 in most
calls, because of the next bug) and a ramp-down of 0.2 to 2.5 seconds.
Thus the tint goes to zero 0.1 or 0.2 seconds after the hold time, and
then stays at zero until the ramp-down time ends. The red
flash when the player is hit (ramp-down 0.5 to 2.5 seconds, more for
more damage) and the flashes of the weapons and the critical hits
(0.6 seconds) are shorter than their design.

Fixed in the modern build: `RiotClientShell.cpp`, MODERN.md M-B04. The
ramp-down divides by `m_fTintRampDown`.

### The screen tint swaps its ramp-up time and its hold time

`CShell.dll` 0x10015680 (`CCriticalHitFX::CreateObject`,
`src/Shogo/ClientShellDLL/CriticalHitFX.cpp`), 0x10037df0
(`CRiotClientShell::HandlePlayerDamage`), 0x1003c130
(`CRiotClientShell::DoPickupItemScreenTint`, both
`RiotClientShell.cpp`) and 0x10048350 (`CWeaponFX::TintScreen`,
`WeaponFX.cpp`). `CRiotClientShell::TintScreen` (0x10036300) takes
`fTime, fRampUp, fRampDown`. Each of the four callers gives
`fRampUp, fTintTime, fRampDown`: the ramp-up time as the hold time, and
the hold time as the ramp-up time. The callers set a ramp-up of 0.2
seconds and a hold of 0.1 seconds (one weapon case: 0.2 and 0.2). Thus
the tint rises in 0.1 seconds and holds for 0.2 seconds, not the
reverse. The total time does not change.

Fixed in the modern build: the same files, MODERN.md M-B08. The callers
give the times in the order of the parameters.

### The night colour of a game hosted from the game has no effect

`CShell.dll` 0x10023560 (`NetStart_RunServerOptions`,
`src/Shogo/ClientShellDLL/NetStart.cpp`). The host's options go to the
server with the console command `serv`. For the night colour, the
function sends `serv WorldNightColor %s` (string at 0x10075ed0). The
server reads `WorldColorNight` (`CRiotServerShell::Update`, `Object.lto`
0x1004df40). Also, the colour ("0.5 0.5 0.5") has no quotes. Thus the
server gets four words, and the console sets no variable. The server
always uses its default night colour, ".3 .3 .3". The player sees this
only when the host also sets a time speed (the day and night cycle).
The dedicated server (`ShogoSrv.exe` 0x407670) sends
`WorldColorNight "%s"` correctly.

Fixed in the modern build: `NetStart.cpp`, MODERN.md M-B05. The function
sends `serv WorldColorNight "<colour>"`.

### The "Double jump" option of a multiplayer game has no effect

`ShogoSrv.exe` 0x407670 and `CShell.dll` 0x10023560
(`NetStart_RunServerOptions`, `src/Shogo/ShogoServ/NetStart.cpp`,
`src/Shogo/ClientShellDLL/NetStart.cpp`). The host dialogs have a
"Double jump" check box. Its value goes into the server variable
`DoubleJump`, and GameSpy shows it ("doublejump"). But no code reads
the variable: `Object.lto` has no "DoubleJump" string, and `CShell.dll`
does not ask the server for it. `CPlayerObj::UpdateControlFlags`
(`Object.lto` 0x1003d4c0, `src/Shogo/ObjectDLL/PlayerObj.cpp`) and
`CMoveMgr::UpdateControlFlags` (`CShell.dll` 0x100122e0,
`src/Shogo/ClientShellDLL/CMoveMgr.cpp`) always permit the double jump.
When the host clears the box, the players can double jump all the same.

Fixed in the modern build: `PlayerObj.cpp`, `CMoveMgr.cpp`, MODERN.md
M-B06. In a multiplayer game with `DoubleJump 0`, the double jump
command makes a normal jump. The client reads the variable from the
server's console variables, which the engine sends to each client when
it loads a world. A server that does not set the variable gives the
retail behaviour. A retail client on a modern server with
`DoubleJump 0` can still double jump, because the client moves the
player.

### A long GameSpy "secure" challenge overflows the dedicated server's stack

`ShogoSrv.exe` 0x41bd50 (`CGameSpyMgr::OnSecureQuery`, from
`GameSpyMgr.lib`, which the source release has as a binary only; the
bytes at this address are the library's `GameSpyMgr.obj`, the same file
as Blood II's). The server gives each UDP packet that starts with a
backslash and comes to its game port (and each packet to its query port,
the game port + 149) to `CGameSpyMgr::OnQuery`, when "Communicate with
GameSpy" is on (the default). For `\secure\<value>`, `OnSecureQuery`
copies the value with an inline `strcpy` into a buffer of 64 bytes on
the stack (`[esp+0x4c]` in a frame of 0x80 bytes), then encrypts its
first 6 bytes. A value of 64 characters or more writes past the buffer,
onto the saved registers and the return address. Any computer that can
send a UDP packet to the server can do this. The function must copy at
most the bytes that it uses. blood2src found the same bug in Blood II's
servers.

Fixed in the modern build: `src/modern/gamespy/m18_gamespymgr.cpp`
(`CGameSpyMgr::OnQuery`, `OnSecureQuery`), MODERN.md M-18. The modern
build does not link `GameSpyMgr.lib`.

### The frag limit goes to GameSpy as a second time limit

`ShogoSrv.exe`, `CMyGameSpyMgr::OnRulesQuery`
(`src/Shogo/ShogoServ/MyGameSpyMgr.cpp`, the source release's code).
The function sends `timelimit` with the time limit, then `timelimit`
again with the frag limit. A server browser shows one of the two values
as the time limit, and no frag limit. The second key must be
`fraglimit`. Blood II has the same code.

Fixed in the modern build: `src/Shogo/ShogoServ/MyGameSpyMgr.cpp`
(`SHOGOSRC_MODERN`), MODERN.md M-18.

### A warp on a high screen writes past its edge tables

`Client.exe` 0x40ca60 (`cis_WarpSurfaceToSurface`,
`src/engine/client/clientde_impl.cpp`). The function has two edge tables
on the stack, `DDWORD leftEdges[1500][2]` and `rightEdges[1500][2]`:
12000 bytes each (retail: a frame of 0x5dd8 bytes, `mov eax, 0x5dd8;
call __chkstk`). `cr_SetupWarp` (`interface_helpers.cpp`) writes one
`WarpCoords` of 12 bytes (a `short` and two `long`s) for each line of
the warp, so a table holds 1000 lines. The warp is clipped to the height
of the destination surface. On a screen higher than 1000 lines, a warp
writes into the other table; on a screen higher than 2000 lines (2160,
3840x2160) it writes past the stack frame, and the game stops with an
access violation in `cr_SetupWarp` (for example when the client shell
warps the loading screen). Retail did not list such modes; the modern
build does (M-5). blood2src found the bug in Blood II's `CLIENT.EXE`
(0x40cf80, the same code).

Fixed in the modern build: `clientde_impl.cpp`, MODERN.md M-B09
(`LITHTECH_MODERN`). The tables are static, with room for 8192 lines of
12 bytes, and the warp is clipped to 8192 lines.

### The light-map clippers do not test the vertex count

`d3d.ren` (`src/engine/d3d/lmclip.cpp`, `drawmodel_tri.cpp`,
`lmworld.cpp`, `drawlightmaps.cpp`). No function tests the vertex count
of a polygon against the arrays that it writes:

- The six light-map clippers in `lmclip.cpp`, and the `CLIP_PLANE` macro
  in `drawmodel_tri.cpp`, keep a flag for each vertex in `inside[50]`.
- `d3d_DrawLMPoly` (`lmworld.cpp`), `d3d_DrawPanLMPoly`
  (`drawlightmaps.cpp`) and `d3d_DrawLMOnlyPoly` (`lmclip.cpp`) copy the
  vertices to `verts[64]`.
- `d3d_DrawMultiPassPolies` (`drawlightmaps.cpp`) gives the clippers
  `clipBuffer[512]`. Each clipper keeps its output there and moves the
  pointer two times its vertex count.
- The clippers `ClipNear` to `ClipFar` (`drawmodel_tri.cpp`, 0x10005f20
  to 0x10006d10) put their output in the clip scratch buffer of the
  frame, `g_pClipScratch` (0x10045518). This is `FrameInfo`
  (`d3d_draw.cpp`), 0x2580 bytes (300 vertices of 0x20 bytes) on the
  stack of `d3d_RenderScene` (0x10011c50: `mov eax, 0x25dc` for its
  frame). Each clipper moves the pointer two times its vertex count, and
  a clipper adds one vertex at most. All the callers (`ClipPoly`,
  `d3d_ClipPoly`, `d3d_ClipTL`, `d3d_TransformClipProject`, the sky,
  the sprites, the poly grids, the models) use the same buffer. When the
  6 planes cut a polygon of n vertices, the clippers use up to
  2 * ((n + 1) + ... + (n + 6)) = 12 * n + 42 vertices: more than 300
  for n = 22. In retail, `ClipNear` (0x10005f20) goes into its loop
  with no compare of the count. Nothing else tests it.

A polygon with more vertices writes past the array, on the stack. The
retail levels do not have such polygons, but a level from an editor can.

Fixed in the modern build: `common_draw.h`, MODERN.md M-B10
(`LITHTECH_MODERN`). The renderer skips a polygon of more than 64
vertices, and the arrays have room for one (a clipper adds one vertex at
most). The clippers `ClipNear` to `ClipFar` skip a polygon of more than
`CLIP_INSIDE` (70) vertices, and `FrameInfo` has room for
`CLIP_SCRATCH` = 2 * 6 * 71 = 852 vertices (`d3d_draw.cpp`, a test at
compile time). This is in `d3d6.ren` and `d3d9.ren`.

## Known from the 2.2 release notes

Monolith's notes (`READTHIS.txt` in the patch) name known problems of
2.2. They are leads, not entries: each becomes an entry when the code
that causes it is found.

(none examined yet)

### The player can turn and fire in a cutscene

`CShell.dll`, `CRiotClientShell::PauseGame`, `UpdatePlayerInfo`,
`CalculateCameraRotation` and `UpdateWeaponModel`
(`src/Shogo/ClientShellDLL/RiotClientShell.cpp`). A camera object with
`AllowPlayerMovement` 0 (all the cameras of the levels) must lock the
input of the player. `UpdatePlayerInfo` calls `SetInputState(DFALSE)` only
in the frame in which the lock changes. `PauseGame(DFALSE)` calls
`SetInputState(DTRUE)` at the end of each pause, and does not test for
the lock. Thus, when the loading screen, the menu or a message box
closes in a cutscene, the input comes on again and stays on until the
camera goes off. The mouse then turns the player, and the fire key
fires the weapon. The server refuses only the movement
(`CPlayerObj::m_bAllowInput`).

Many levels start with a live camera behind the loading screen, so this
occurs in normal play.

Fixed in the modern build: `RiotClientShell.cpp`, MODERN.md M-B11. No
code can turn the input on while a camera locks it. The turn and the
fire also test the lock.
