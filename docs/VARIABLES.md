# Console variables

This file lists the console variables of Shogo: Mobile Armor Division
2.2: the engine's variables, the renderer's variables, and the variables
that the game, the launcher and the dedicated server read and write.
Commands, the cheat codes and the command line are in
[`CONSOLE.md`](CONSOLE.md).

The source of each table is our source tree: `src/engine/` (the engine)
and `src/Shogo/` (Monolith's source release of the game code:
`ClientShellDLL/`, `ObjectDLL/`, `Launcher/` and `ShogoServ/`). "No code
reads it" means that no code in our source reads the value.

## How variables work

- **Setting one.** Type `Name value` in the console, put the same line in
  `autoexec.cfg` (in the game directory), or give `+Name value` on the
  command line of `Client.exe`. `Name` alone in the console shows the
  value. `Set` shows all the client's variables.
- **Names are not case-sensitive.** `MaxFPS` and `maxfps` are the same
  variable.
- **Any name makes a variable.** The console makes a new variable for each
  name that it does not know. Thus a spelling error makes a new variable,
  and there is no error message.
- **Values are text.** The engine keeps each value as text and as a
  number. A program that reads the variable as a number gets 0 for text.
- **The engine's variables.** The engine has a table of 70 names
  (`g_EngineVars`, `src/engine/shared/engine_vars.cpp`). When a line sets
  one of these names, the engine also copies the value into its own global
  variable (section 1). The client and the server use the same table.
- **Saving.** When the game stops, the engine writes `autoexec.cfg` again.
  It writes each variable that has the save mark. Each variable in
  `autoexec.cfg` gets the save mark. `+Name value` in the console (or
  `++Name value` on the command line) also gives the mark. `-Name value`
  removes it. The game uses `+Name` for most of its settings. The game
  writes its menu settings again when its menus close
  (`src/Shogo/ClientShellDLL/RiotSettings.cpp`).
- **The menus and the launcher.** The game's options menus and the
  launcher (`Shogo.exe`) set many of these variables. The tables name the
  menu or the launcher dialog where there is one. The launcher starts
  `Client.exe` with a command line that has these settings
  (`src/Shogo/Launcher/launcher.cpp`).
- **Defaults.** The Default column gives the value that the code uses when
  the variable does not exist. "(none)" means that the variable does not
  exist until a file, the command line, a menu or the launcher sets it.
  "(off)" means that the game then uses off. The retail game also has a
  `defaults.cfg` (and a first `autoexec.cfg` with the same values). The
  launcher's "Restore factory default settings" gives
  `-config defaults.cfg`. Where `defaults.cfg` sets a variable, the table
  gives its value as "cfg: value".
- **Server variables.** The server has its own variables. In single player
  or as the host, type `serv Name value`. The server sends each changed
  variable to the clients. The game reads them as server variables
  (sections 4 and 5). The dedicated server `ShogoSrv.exe` has its own
  configuration file (section 6).

## 1. Engine variables

These are the 70 names of the table `g_EngineVars` (Client 0x482800,
server.dll 0x10046ce0). The default is the value in `engine_vars.cpp`
before a configuration file sets it.

### Display and rendering

| Variable | Default | What it does |
|---|---|---|
| `ScreenWidth`, `ScreenHeight` | 640, 480 | The resolution that the renderer starts with. The engine sets them each time a renderer starts (thus also after a change in the Display Mode menu). The launcher's Display Settings dialog gives them. cfg: 640, 480. |
| `BitDepth` | 16 | No code reads it. The engine always asks the renderer for 16 bits. |
| `Software` | 0 | No code reads it. |
| `FarZ` | 10000 | The far clip distance of the scene. The game sets `+FarZ 100000` at the start of each level. It does not use the level's value (section 5). cfg: 100000. |
| `LODScale` | 1 | No engine code reads this copy. The renderer reads its own variable `LodScale` (the same name: section 2). The game sets it (Model LOD, section 3, and the zoom view). |
| `LightTableRes` | 350 | The cell size of a world's light table. |
| `MasterPaletteMode` | 2 | How the engine sets the master palette when a world loads (2: the engine clears it). The renderer also reads this name. The game's Display Mode menu sets 1 (8-bit textures) or 2 (16-bit textures). A value that is not 1 or 2 becomes 2. cfg: 1. |
| `FullLightScale` | 0 | 1: the global light scale is always 1, 1, 1. |
| `ForceClear` | 0 | 1: each screen clear of the game also clears the screen. |
| `ModelTransitionMS` | 200 | The time of the blend between two model animations, in milliseconds. |
| `MaxFPS` | 0 | The maximum frames each second (10 to 200); 0 is no limit. The multiplayer set-up sets it from `NetLimitFps` and `NetFpsLimit` (section 3). |
| `NullRender` | 0 | 1: the engine does not draw, and the renderer does not start. For tests. |

### Sound and music

| Variable | Default | What it does |
|---|---|---|
| `SoundEnable` | 1 | 0: no sound. The Sound menu sets it ("sound fx"). The game sets 1 when it starts, if the variable does not exist. cfg: 1. |
| `MusicEnable` | 1 | 0: no music. The Sound menu sets it ("interactive music"). The game sets 1 when it starts, if the variable does not exist. cfg: 1. |
| `DebugNumSounds` | 0 | 1: shows the number of sounds that play and that you hear, each frame. |
| `DebugSound` | 0 | No code reads it. |

### Input

| Variable | Default | What it does |
|---|---|---|
| `JoystickDisable` | 0 | 1: the engine ignores the joystick devices. The game sets 1 when the launcher gives `DisableJoystick` (section 3). |
| `InputRate` | 0 | A time value of the input code (in the calculation of the rate of an input trigger). The Mouse menu sets it ("smoothness"). cfg: 30. |
| `InputDebug` | 0 | 1: the input code writes debug messages. |

### Console and logs

| Variable | Default | What it does |
|---|---|---|
| `NumConsoleLines` | 6 | The lines of console text that show when the console is closed (0 to 90). When the variable exists, the game sets 0 when it starts. cfg: 0. |
| `ForceConsole` | 0 | 1: the engine draws the full console on each frame. |
| `TraceConsole` | 0 | 1: the engine also sends each console line to the debugger. |
| `ErrorLog` | 0 | 1: the engine writes each console line to `error.log` (`ErrorLogFile` sets a different name: section 2). Set it in `autoexec.cfg` or on the command line: the engine opens the file when it starts. |
| `AlwaysFlushLog` | 0 | 1: the engine writes the log to disk after each line. |
| `ShowFrameRate` | 0 | 1: shows the frames each second. |
| `ShowRunningTime` | 0 | 1: shows the time since the engine started, each frame. |
| `ShowTickCounts` | 0 | Shows timing counters (values 1 to 5 show more). |
| `ShowMemStats` | 0 | 1: shows the memory use each frame. 2 shows more. |
| `ShowFileAccess` | 0 | Shows the files that the engine opens (values 1 to 4 show more). |
| `DebugLevel` | 0 | The level of the engine's debug messages (1, 2, 3; more than 10 for input). `ShogoSrv.exe` sets 0 when it starts a game. cfg: 0. |
| `DebugStrings` | 0 | 1: the string manager writes debug messages. |

### Network

| Variable | Default | What it does |
|---|---|---|
| `IP` | (empty) | The address that the TCP/IP driver gives as its own address. |
| `BindIP` | (empty) | The address that the TCP/IP driver binds its socket to. |
| `UpdateRate` | 10 | The network update rate, in updates each second. The first time that the game starts, it sets `+UpdateRate 6` (and `UpdateRateInitted`, section 3). The multiplayer dialog sets it (the connection type). |
| `SendBandwidth` | 0 | The maximum send rate, in bytes each second; 0 is no limit. |
| `Prediction` | 0 | 1: client-side prediction. No game code sets it. cfg: 1. |
| `AllowTimeout` | 1 | 1: a connection can time out. |
| `AckTimeout` | 1.5 | The time-out of an acknowledgement, in seconds. |
| `ConnTroubleCount`, `ConnTroubleCount2`, `ConnTroubleCount3` | 50, 70, 50 | The number of queued packets after which the server, the network manager and the client find a connection in trouble. |
| `SCompressPackets` | 1 | 1: the server compresses its packets. |
| `DelimitPackets` | 1 | A packet option of the server. |
| `CacheFiles` | 1 | 0: the server does not cache the files that the game asks it to cache. |
| `LatencySim` | 0 | Adds this delay to the packets, to test lag. |
| `DropRate` | 0 | Drops this percent of the packets, to test packet loss. |
| `ForceRemote` | 0 | 1: the local connection acts as a remote connection. For tests. |
| `ShowConnStats` | 0 | 1: shows the statistics of the connections. |
| `ShowThruput` | 0 | 1: shows network throughput messages. |
| `ShowPing` | 0 | No code reads it. |
| `ShowCompression` | 0 | 1: the server shows its compression ratios. |
| `MeasurePackets`, `STracePackets` | 0 | Packet measurement and packet trace of the server. For tests. |
| `DebugPackets` | 0 | The client's packet debug messages (1, 2, more than 3). |
| `IPDebug` | 0 | The TCP/IP driver's debug messages (2 shows more). |
| `TransportDebug` | 0 | The level of the transport's debug messages. |
| `LocalDebug` | 0 | 1: the transport's debug messages also for the local connection. |
| `IPDevice` | 0 | No code reads it. |

### Server and game world

| Variable | Default | What it does |
|---|---|---|
| `TimeScale` | 1 | The speed of the server's time. 0.5 is half speed. |
| `AutoDeactivate` | 0 | 1: the server stops objects that no player can see. The game sets it to 1 each time the server makes the game's server shell (`autodeactivate 1.0`, `src/Shogo/ObjectDLL/RiotServerShell.cpp`). |
| `ShowGameTime` | 0 | 1: the server shows its game time. |
| `ShowClassTicks`, `ShowSphereFindTicks` | 0 | The server shows timing of the object classes and of the sphere finds. |
| `DebugMaxDims` | 3000 | The server writes a message when an object gets dimensions larger than this. |
| `DebugMaxPos` | 0 | When more than 0: the server checks the positions of moving objects against this distance. |
| `DoExtraObjectStuff` | 0 | No code reads it. |

### Process

| Variable | Default | What it does |
|---|---|---|
| `HighPriority` | 0 | 1: the engine gives the game process high priority. |
| `ClientSleepMS` | 0 | The client sleeps this many milliseconds each frame. |
| `Name` | (none) | The engine keeps a pointer to this variable. No code reads it. The game uses `NetPlayerName` for the player name (section 3). |

## 2. Other engine variables

The engine and the renderers also read these names. They are not in the
table of section 1.

| Variable | Default | What it does |
|---|---|---|
| `RenderDLL` | `d3d.ren` | The renderer DLL. The engine sets it when a renderer starts. The launcher's Display Settings dialog gives it. cfg: `d3d.ren`. |
| `CardDesc` | (empty) | The name of the video device that the renderer uses. The engine sets it when a renderer starts. The launcher's Display Settings dialog gives it. |
| `Version` | `27.1` | The engine sets it when it starts. |
| `AlwaysFocused` | (none) | 1: the local server updates as usual also when the window does not have the focus. |
| `ConsoleFont` | (none) | The resource number of the console's font in the executable. |
| `ErrorLogFile` | `error.log` | The file name for `ErrorLog`. |
| `Windowed` | (none) | Both renderers read it when they start. |
| `SysMem` | (none) | Both renderers read it when they start. |
| `PixelDouble`, `D3DMMX`, `D3DRGB` | (none) | The software renderer (`soft.ren`) reads them when it starts. |

**The renderer's table.** `d3d.ren` has a table of 95 variables
(`g_ConVars`, `src/engine/d3d/common_stuff.cpp`). The software renderer
has its own table with the same 95 names
(`src/engine/soft/common_stuff.cpp`). When the renderer starts, it makes
each variable that does not exist yet, with its default. This file does
not describe them one by one. The names are:

`DrawGuns`, `ColorScale`, `TintModels`, `SoftBrightScale`, `Saturate`,
`Bilinear`, `EnvMapEnable`, `Texture4444`, `FixTJunc`, `ModelDist1`,
`ModelDist2`, `ModelDist3`, `LightSaturate`, `FilterOptimized`, `ShowPVS`,
`OptimizeSurfaces`, `BrightRamps`, `MasterPaletteMode`, `ShowSkySplits`,
`WarbleSpeed`, `WarbleScale`, `EnvMapAll`, `EnvPanSpeed`, `EnvScale`,
`DrawWorld`, `ShadowZRange`, `CloudMapLight`, `SkyScale`, `Gamma`,
`GroupOffset0` to `GroupOffset9`, `TripleBuffer`, `MipmapDist`,
`UseDX6Commands`, `ClearScreen`, `InvertHack`, `Force1Pass`,
`LightAddPoly`, `ModelWarble`, `CoolFog`, `MMXRast`, `RGBRast`, `RefRast`,
`Force2Pass`, `FogEnable`, `FogR`, `FogG`, `FogB`, `FogNearZ`, `FogFarZ`,
`SkyFogNearZ`, `SkyFogFarZ`, `MipmapOffset`, `LockPVS`, `DrawEnable`,
`ShowFullbriteModels`, `ShowTextureUpload`, `BumpMap`, `DrawSky`,
`TextureModels`, `ShowFillInfo`, `DrawAll`, `DrawSprites`,
`DrawPolyGrids`, `DrawParticles`, `DrawModels`, `DrawLineSystems`,
`ShowSplits`, `ShadowLight`, `DynamicLight`, `FastLight`, `LightModels`,
`ModelFullbrite`, `ShowTextureCounts`, `ShadowLodOffset`,
`MaxModelShadows`, `LodScale`, `LodOffset`, `Wireframe`, `ModelBoxes`,
`MipmapBias`, `RenderDebug`, `ShowPolyCounts`, `LightMap`, `DrawFlat`,
`LightmapsOnly`, `Dither`.

The game sets some of them:

- the fog variables and `FogEnable` from the level and from volumes with
  fog (section 5);
- `ModelWarble` (1 under water, 0 out of water), and `WarbleSpeed 15` and
  `WarbleScale .95` at the start of each level;
- the variables of the Advanced Display menu (section 3): `LodScale`,
  `LodOffset`, `MaxModelShadows`, `GroupOffset0` to `GroupOffset5`,
  `DynamicLight`, `FastLight`, `LightMap`, `EnvMapEnable`,
  `ModelFullbrite` and `CloudMapLight`;
- the variables of the launcher's advanced options (section 3).

The retail `defaults.cfg` also sets `EnvPanSpeed`, `Gamma`, `ModelDist1`
to `ModelDist3`, `MipmapDist`, `ShadowZRange`, `ShadowLodOffset`,
`LightSaturate`, `WarbleSpeed` and `WarbleScale`.

## 3. Game variables

The game's client shell (`src/Shogo/ClientShellDLL/`) reads and writes
these variables. Most settings of the options menus are in
`RiotSettings.cpp`.

### Sound

| Variable | Default | What it does |
|---|---|---|
| `SoundVolume` | (none) | The sound volume (0 to 90). The game uses 90 for a value more than 90. The Sound menu sets it ("sound fx volume"). cfg: 70. |
| `MusicVolume` | (none) | The music volume (0 to 100). The Sound menu sets it ("music volume"). cfg: 50. While the game runs, the console can show 0: the game writes the value with the wrong format (`+MusicVolume %d` with a float). The menus write the correct value when they close. |
| `Sound16Bit` | (none) | 0: the engine converts 16-bit sounds to 8 bits. The Sound menu sets it ("sound fx quality"). The launcher's Detail Settings dialog gives 0 for low detail and 1 for the other levels. cfg: 1. |
| `SoundChannels` | (none) | The game saves it. No code reads the value. |
| `MusicType` | (none) | `cdaudio`: music from the CD (`cdaudio.dll`). Other values, or no value: the IMA music (`ima.dll`). The game writes the type that it uses. cfg: `ima`. |
| `3DSoundProvider` | (none) | The number of the 3D sound provider. The launcher's 3D sound dialog gives it. |
| `3DSoundProviderName` | (none) | The name of the 3D sound provider, when the number is not known. The launcher's 3D sound dialog gives it. |
| `Max3DVoices` | 16 | The maximum 3D sound voices. Only with a 3D sound provider. The launcher's 3D sound dialog gives it. |
| `MaxSWVoices` | 32 | The maximum software sound voices. The launcher's 3D sound dialog gives it. |
| `ReverbLevel` | 1 | The volume of the reverb. The launcher's 3D sound dialog gives it. |
| `MinStreamTime` | 0.5 | The sound stream time, in seconds (0.2 to 1.5). |

### Controls

| Variable | Default | What it does |
|---|---|---|
| `MouseSensitivity` | (none) | The mouse sensitivity. The game sets the `Scale` of the mouse axes to 0.00125 + value × 0.001125. The Mouse menu sets it. cfg: 3. |
| `MouseInvertY` | (off) | 1: the mouse's up looks down. The Mouse menu sets it ("invert y axis"). cfg: 0. |
| `MouseLook` | (off) | 1: mouse look. The Mouse menu sets it. cfg: 1. |
| `LookSpring` | (off) | 1: look spring. The Mouse menu sets it. cfg: 0. |
| `RunLock` | (off) | 1: always run. The game also sends it to the server. cfg: 1. |
| `NormalTurnRate`, `FastTurnRate` | 1.5, 2.3 | The turn speed of the turn keys: without run and with run. cfg: 1.5, 2.3. |
| `AutoWeaponSwitch` | (off) | Multiplayer only: 1: when the server changes the weapon automatically (for example, when you pick up a weapon), the client changes it. In single player, the client always changes it. |
| `JoyLook` | (off) | The Joystick menu sets it ("joylook") and changes the bindings of the joystick's X and Y axes from it. cfg: 0. |
| `JoyInvertY` | (off) | The Joystick menu sets it ("invert y axis"). No other code reads it. cfg: 0. |
| `JoystickMenuDisabled` | (none) | 1: the Joystick menu does not change the joystick bindings. |
| `AxisYaw`, `AxisPitch`, `AxisLeftRight`, `AxisForwardBackward` | (none) | The joystick axes. The joystick bindings set them. The game reads them only when a joystick device is enabled. |
| `AxisYawDeadZone`, `AxisPitchDeadZone`, `AxisLeftRightDeadZone`, `AxisForwardBackwardDeadZone` | 0.10 | The dead zones of the joystick axes. |
| `FixedAxisPitch` | (none) | 1: the pitch axis sets the view angle, not the turn rate. The Joystick menu sets 0 when there is no `AxisPitch` binding. |

The retail `defaults.cfg` also has `MouseInvertYAxis` and
`JoyInvertYAxis`. No code reads them. The game uses `MouseInvertY` and
`JoyInvertY`.

### Display

| Variable | Default | What it does |
|---|---|---|
| `GlobalDetail` | (none) | 0 low, 1 medium, 2 high, 3 the values of the Advanced Display menu. For 0, 1 and 2, the game uses the values of `DetailLo.cfg`, `DetailMd.cfg` or `DetailHi.cfg` (the next table). The Display Options menu ("detail setting") and the launcher's Detail Settings dialog set it. The game sets 3 when the launcher gives `DisableLightMap` or `DisableModelFB`. |
| `Gore` | (off) | 1: gore. The Display Options menu sets it ("gore setting"). The game string `IDS_ALLOW_NO_GORE` can lock it off. cfg: 1. |
| `ScreenFlash` | (off) | 1: the screen tints with colour (for example, when you take damage). 0: only the tints that the game forces. The Display Options menu sets it ("screen flash"). cfg: 1. |
| `ScreenDepth` | (none) | The launcher's Display Settings dialog gives it and reads it from `autoexec.cfg`. No code in the game reads it. cfg: 16. |
| `Renderer` | (none) | The description of the video device. The launcher's Display Settings dialog gives it and reads it from `autoexec.cfg`. No code in the game reads it. |
| `EnableRetailLevels` | (none) | 1: the Custom Levels menu also lists the game's own levels (`Worlds` and `Worlds\Multi`). |
| `FontWidthHeightRatio` | 0.5 | The width of a replacement font, as a ratio of its height. The game uses a replacement font only when a bitmap font does not load. cfg: 0.5. |
| `VehicleMode` | (off) | The game keeps the vehicle mode of the mecha in it. The server sets the value. Do not change it. |

### The Advanced Display menu

The Advanced Display menu (`DetailSettingsMenu.cpp`) sets these
variables. The columns Low, Medium and High give the values of
`DetailLo.cfg`, `DetailMd.cfg` and `DetailHi.cfg`.

| Variable | Low | Medium | High | What it does |
|---|---|---|---|---|
| `ModelLOD` | 0 | 1 | 2 | The model detail. 0: `LODOffset 0`, `LODScale 0.9`. 1: `LODOffset 0`, `LODScale 1`. 2: `LODOffset -200`, `LODScale 2`. |
| `MaxModelShadows` | 0 | 0 | 1 | The renderer's variable: 1 is model shadows. |
| `BulletHoles` | 10 | 150 | 300 | The maximum number of bullet holes and other marks is this value + 1. |
| `TextureDetail` | 0 | 1 | 2 | The texture detail. It sets `GroupOffset0` to `GroupOffset5`. 0: all 1. 1: 1, 0, 0, 1, 1, 0. 2: all 0. |
| `DynamicLightSetting` | 0 | 2 | 2 | 0: `DynamicLight 0`, `FastLight 0`. 1: `DynamicLight 1`, `FastLight 1`. 2: `DynamicLight 1`, `FastLight 0`. |
| `LightMap` | 0 | 1 | 1 | The renderer's variable: 1 is light maps. |
| `SpecialFX` | 0 | 1 | 2 | The detail of the debris, gibs, particle trails, projectile and weapon effects, and poly grids. |
| `EnvMapEnable` | 0 | 0 | 1 | The renderer's variable: 1 is environment maps. |
| `ModelFullbrite` | 0 | 0 | 1 | The renderer's variable: 1 is model fullbrights. |
| `CloudMapLight` | 0 | 0 | 1 | The renderer's variable: 1 is cloud map model lighting. |
| `PVWeapons` | 1 | 0 | 0 | 1: the player-view weapon uses its second position and muzzle offset (`GetWeaponOffset2`). |
| `PolyGrids` | 0 | 1 | 1 | 0, or `SpecialFX` 0: the poly grids have their smallest size. `SpecialFX` 1: half size. |

When the Advanced Display menu changes `TextureDetail`, and when the
Display Options menu changes `GlobalDetail`, the game runs
`rebindtextures`.

### The launcher's advanced options

The launcher's Advanced Options dialog gives these on the command line.
The game reads them when it starts, and then sets the renderer's variable
or the engine's variable.

| Variable | The game then sets |
|---|---|
| `DisableSound` | `SoundEnable 0`. The game does not start the sound. |
| `DisableMusic` | `MusicEnable 0` |
| `DisableMovies` | No movies. |
| `DisableJoystick` | `JoystickDisable 1` |
| `DisableLightMap` | `LightMap 0`, and `GlobalDetail 3` |
| `DisableFog` | `FogEnable 0`, also at the start of each level |
| `DisableLines` | `DrawLineSystems 0` |
| `DisableModelFB` | `ModelFullbrite 0`, and `GlobalDetail 3` |
| `DisableDx6Cmds` | `UseDX6Commands 0` |
| `EnableOptSurf` | `OptimizeSurfaces 1` |
| `EnableTripBuf` | `TripleBuffer 1` |
| `EnableTJuncs` | `FixTJunc 1` |
| `EnablePixDub` | `PixelDouble 1` |
| `EnableMultiTex` | `Force1Pass 1` |
| `EnableMipSharp` | Nothing: the game does not read it. |

When the game stops, it sets `SoundEnable 1` and `MusicEnable 1` again if
they were 1 before `DisableSound` or `DisableMusic`. It also sets
`ModelFullbrite 1` and `LightMap 1` if they were 1 when it started.

"Restore factory default settings" in the same dialog gives
`-config defaults.cfg`. The launcher keeps these options in the registry,
not in console variables.

### Start-up and multiplayer

| Variable | Default | What it does |
|---|---|---|
| `runworld` | (none) | Starts a game on this world at once, without the menus and the logo movies. |
| `playdemo` | (none) | Plays this demo file when the game starts. |
| `Multiplayer` | (none) | 1: the multiplayer set-up starts at once. The launcher gives `+multiplayer 1` or `+multiplayer 0`. The game sets `+Multiplayer 0` after it reads the value. |
| `Connect` | (none) | Joins a game at this TCP/IP address (`*`: the local network). `0` or empty: no effect. |
| `ConnectPlr` | (none) | As `Connect`, but the player set-up comes first. |
| `NetHost` | (none) | 1: hosts a TCP/IP game at once. |
| `NetPort` | (none) | The port for `NetHost` (0 to 65534). |
| `LastHostPort` | (none) | The port of the last hosted game. The host dialog shows it again. |
| `NetPlayerName` | `Sanjuro` | The player name. |
| `NetPlayerColor` | 5 (blue) | The player colour: 1 black, 2 white, 3 red, 4 green, 5 blue, 6 cyan, 7 yellow, 8 purple. |
| `NetMech` | 1 (Ordog) | The player's mecha: 1 Ordog, 2 Enforcer, 3 Predator, 4 Akuma. |
| `NetSessionName` | `Multiplayer Shogo` | The name of the hosted game. |
| `NetGameType` | 1 | The game type: 1 deathmatch, 2 capture the flag, 3 cooperative. |
| `NetGameEnd`, `NetEndFrags`, `NetEndTime` | 1, 25, 15 | The end of the game: 1 frags, 2 time, 3 frags and time, 4 never. The frag limit and the time limit (minutes). |
| `NetMaxPlayers` | 16 | The maximum number of players. |
| `NetLimitFps`, `NetFpsLimit` | 0, 30 | The frame limit of a multiplayer game. The game sets `MaxFps` to `NetFpsLimit` when `NetLimitFps` is 1, and to 0 when it is 0. |
| `NetService`, `NetJoinHost`, `NetJoinRetry` | 0 | Other settings of the multiplayer dialogs. |
| `NetSaveLevels`, `NetNumLevels`, `NetLevel0`, `NetLevel1`, ... | 1, 0 | The level list of the host. |
| `NetTractorBeam`, `NetDoubleJump`, `NetRammingDamage` | 1 | The host's options. The game gives them to the server as `TractorBeam`, `DoubleJump` and `RammingDamage` (section 4). |
| `NetRunSpeed`, `NetMissileSpeed`, `NetRespawnScale`, `NetHealScale`, `NetWorldTimeSpeed` | 1.3, 1, 1, 1, -1 | The host's options. The game gives them to the server as `RunSpeed`, `MissileSpeed`, `RespawnScale`, `HealScale` and `WorldTimeSpeed` (section 4). |
| `NetWorldNightColor` | `0.5 0.5 0.5` | The host's night colour. The game gives it to the server as `WorldNightColor`, but the server reads `WorldColorNight` (section 4). Thus the option has no effect. |
| `NetLatency` | (none) | The game writes it in a lobby launch. No code reads it. |
| `DontDisplayNoSessions`, `DontDisplaySettingsDialog`, `HaveSettingInfo` | 0 | The dialogs that the multiplayer set-up does not show again. |
| `IpCount`, `Ip0`, `Ip1`, ... | 0 | The list of TCP/IP addresses that the multiplayer set-up keeps. |
| `UpdateRateInitted` | (none) | The game sets 1 when it sets `UpdateRate 6` for the first time. |
| `CSendRate` | 7 | Multiplayer: the number of times each second that the client sends its player update to the server. In single player, the client sends it each frame. |
| `NumRuns` | 0 | The game adds 1 each time it starts. cfg: 0. |

### Development

| Variable | Default | What it does |
|---|---|---|
| `PlayerDims` | (none) | More than 0: the game shows the bounding box of the player. |
| `AnimeNumLines`, `AnimeScale`, `AnimeAngleSpeed`, `AnimeColor`, `AnimeVariance` | 6, 45, 15, `.2 .2 .8`, 1.2 | The tuning values of the anime line effect (`AnimeLineFX.cpp`). |

## 4. Server variables of the game

The game's server code (`src/Shogo/ObjectDLL/`) reads these server
variables. Set them on the server's console, or with `serv Name value`.

Some variables work only in a multiplayer game: the server shell
(`RiotServerShell.cpp`) reads them only when the game type is not single
player. The table marks them "Multiplayer".

| Variable | Default | What it does |
|---|---|---|
| `Say` | (empty) | Multiplayer. Each text that you put in it goes to all players as "HOST: text". Then the server clears it. |
| `SwitchWorld` | (empty) | Multiplayer. The server goes to this world. Then the server clears it. |
| `WorldTimeSpeed` | -1 | Multiplayer. The speed of the time of day. -1: no time of day (the full light). |
| `WorldTime` | -1 | Multiplayer. Sets the time of day to this hour (0 to 24) one time. Then the server sets -1. |
| `WorldColorDay`, `WorldColorNight` | `1 1 1`, `.3 .3 .3` | Multiplayer. The light colours of midday and of midnight. |
| `ShowTime` | 0 | Multiplayer. Not 0: the server shows the time of day and the colour. |
| `RammingDamage` | 1 | Multiplayer. Less than 1: a mecha in vehicle mode has its usual mass. 1 or more: 1.5 times the mass. |
| `TractorBeam` | 0 | Multiplayer. 1: the player can use the tractor beam. The server makes the variable with 0 when it does not exist. |
| `TractorBeamSpeed` | 1000 | The speed of the tractor beam. The server sends it to the client. |
| `BodyLifetime` | 10 | Multiplayer. The time in seconds before the server removes a body. In single player, bodies stay. |
| `RespawnScale` | 1 | The respawn time of the pick-ups is divided by this value. |
| `MissileSpeed` | 1 | The speed of the missiles of the TOW weapon (`GUN_TOW_ID`) is multiplied by this value. |
| `DamageScale` | 1 | The damage is multiplied by this value. |
| `HealScale` | 1 | The healing is multiplied by this value. |
| `RunSpeed` | 1 | The player's movement speed is multiplied by this value. The server makes the variable with 1 when it does not exist. |
| `PlayerJumpVelMult` | 1 | The player's jump speed is multiplied by this value. The server makes the variable with 1 when it does not exist. |
| `SwimVel`, `LadderVel` | (the player's value) | The player's speed in liquid and on a ladder. The server makes each variable with the player's own value when it does not exist. |
| `LeashLen` | 450 | The player's leash length. The server sends it to the client. |
| `BigGuns` | (none) | Not 0: the hand-held weapons of the characters are larger. The big guns cheat sets it. |
| `BigGunsScale` | 3 | The scale of `BigGuns`. |
| `ShowDims` | (none) | Not 0: the characters show their bounding boxes. Development. |
| `DebugAI` | (none) | The AI writes debug information: `SIZE`, `DIFFICULTY`, `ALL`, or the name of an AI object. Development. |
| `SetDamage` | (none) | `0`: no object takes damage. Development. |
| `DoubleJump` | (none) | The host's option (section 3). No code reads it. |

**Activation conditions.** An object's activation condition can name any
server variable and a value (`Activation.cpp`). The object is active only
when the variable has this value.

## 5. Level variables

Each level has a `WorldProperties` object
(`src/Shogo/ObjectDLL/WorldProperties.cpp`). When the level loads, it
writes the level's values into server variables. The client reads them
at the start of the level and sets the engine's and the renderer's
variables:

| Server variable | The client sets |
|---|---|
| `EnableFog`, `FogNearZ`, `FogFarZ`, `FogR`, `FogG`, `FogB` | `FogEnable`, `FogNearZ`, `FogFarZ`, and `FogR`, `FogG`, `FogB` multiplied by the time-of-day scale |
| `SkyFog`, `SkyFogNearZ`, `SkyFogFarZ` | The same names. No engine code reads `SkyFog`. |
| `EnvironmentMap` | The command `EnvMap` (`Textures\Chrome.dtx` when the value starts with `0`) |
| `PanSky`, `PanSkyTexture`, `PanSkyOffsetX`, `PanSkyOffsetZ`, `PanSkyScaleX`, `PanSkyScaleZ` | The panning sky shadow. The client reads `PanSkyOffsetX` for the Z offset too, thus `PanSkyOffsetZ` has no effect. |
| `SoftSky` | The command `SoftSky` (the default is `textures\environmentmaps\clouds\clouds`) |
| `WindX`, `WindY`, `WindZ` | The wind of the level |
| `LightScaleR`, `LightScaleG`, `LightScaleB` | The light scale of the level (value / 255) |
| `MusicDirectory`, `InstrumentFiles`, `AmbientList`, `CruisingList`, `HarddrivingList`, `CDTrack` | The music of the level |
| `FarZ` | Nothing: the client always sets `+FarZ 100000`. |

Also when you go into a volume with fog, the client sets `FogEnable`,
`FogNearZ`, `FogFarZ`, `FogR`, `FogG` and `FogB` from the volume. The
`WorldProperties` object writes all the level variables again each time
a level loads.

## 6. Dedicated server variables

The dedicated server `ShogoSrv.exe` (`src/Shogo/ShogoServ/`) keeps its
settings in server variables. It reads them from `shogosrv.cfg` when it
starts (`-config` gives a different file), and writes them to the file
when it stops.

| Variable | Default | What it does |
|---|---|---|
| `ServerName`, `ServiceName` | (empty) | The name of the game and of the network service. |
| `GameType` | 1 | The game type (as `NetGameType`, section 3). |
| `EndType`, `EndFrags`, `EndTime` | 1, 25, 10 | The end of the game (as `NetGameEnd`, section 3). |
| `MaxPlayers` | 16 | The maximum number of players. |
| `Port` | 0 | The TCP/IP port. |
| `NetService` | 0 | The network service. |
| `UpdateInfo`, `ServerReg`, `UseGameSpy`, `DashGoInfo` | 1, 1, 1, 0 | Other settings of the server's dialogs. |
| `SaveGameLevels`, `NumLevels`, `Level0`, `Level1`, ... | | The level list. |
| `NumRezFiles` | | The number of the game's extra archives. |
| `TractorBeam`, `DoubleJump`, `RammingDamage` | 1 | The game options. The server also runs them as server variables (section 4). |
| `RunSpeed`, `MissileSpeed`, `RespawnScale`, `HealScale`, `WorldTimeSpeed` | 1, 1, 1, 1, -1 | The game options (section 4). The retail `ShogoSrv.cfg` sets `RunSpeed 1.3`. |
| `WorldColorNight` | `0.5 0.5 0.5` | The night colour (section 4). |
| `WebRegUpdate` | 400 | The time between two updates of the web registration, in seconds. Only values more than 1. |
| `EmptyExit` | (off) | 1 or more: the server stops when the last player goes. The command-line option `-emptyexit` does the same. |
| `EmptyExitDelay` | 60 | The time in seconds before an empty server stops. |
| `SpyGameType`, `SpyGameMode` | `deathmatch`, `openplaying` | The game type and the game mode that the server gives to GameSpy. |

## Modern build

The variables that only the modern build reads. This list is not
complete yet: [`MODERN.md`](MODERN.md) gives each item's variables.

| Variable | Default | What |
|---|---|---|
| `MasterServer` (game) | (empty: `master.333networks.com`) | The master servers that the TCP/IP join dialog asks for the list of Internet servers: one host or more (`host` or `host:port`, port 28900 if none), separated by spaces or commas. `none`: no request. MODERN.md M-18. |
| `MasterServer` (dedicated server, configuration file) | `master.333networks.com` | The master servers that get the heartbeat (`host` or `host:port`, port 27900 if none). `none`: no heartbeat; the server still answers queries. `-MasterServer <hosts>` on the server's command line comes first, and the server saves the value in its configuration file. Only with `UseGameSpy 1`. MODERN.md M-18. |
| `FramerateLimit` | 240 | The most frames a second; 0: no limit. MODERN.md M-10. |
| `DetailLayout` | (none) | 1: the game has set its default detail level (`GlobalDetail 2`, high). `DetailLayout 0` in `autoexec.cfg` lets the game change a low level to high again at the next start. MODERN.md M-24. |
| `FastForward` | 0 | The extra game ticks (0.03 s each, 50 at most) of the local server in the next frame. The game sets it while it skips a cutscene. MODERN.md M-23. |
| `VSync` | 0 | 1: in full screen the flip waits for the vertical blank (retail). 0: it does not, and `FramerateLimit` sets the frame rate. MODERN.md M-20. |
| `HUDScale` | 0 | The scale of the HUD. 0: automatic (the height of the screen / 480). 1: the retail size. More than 1: that factor. Held to 1 .. min(width / 640, height / 480). MODERN.md M-22. |
| `MenuScale` | 0 | The scale of the menus and the loading screens, with the same values as `HUDScale`. MODERN.md M-22. |
| `ServerReg` (dedicated server) | (no effect) | The modern build does not register with the Shogo web site. MODERN.md M-18. |
