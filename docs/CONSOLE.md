# Console commands

This file lists the console commands of Shogo: Mobile Armor Division
(version 2.2) that are useful to a player: the engine's commands, the
game's commands, the cheat codes, and the command line. The console
variables are in [`VARIABLES.md`](VARIABLES.md). The planned changes of
the modern build are in [`MODERN.md`](MODERN.md).

Command names and variable names are not case-sensitive. Spaces separate
the arguments. Put quotes around an argument that has spaces. A semicolon
(`;`) separates two commands on one line. Cheat codes are different: they
are not console commands. Type them in the message line (section 6).

The source of each table is our source tree: `src/engine/` (the engine)
and `src/Shogo/` (Monolith's source release of the game code).

## Opening the console

| Build | How |
|---|---|
| Retail and legacy | The key to the left of `1` (virtual key 0xC0: the backquote and tilde key on a US keyboard) opens and closes the console. The engine does this in its window procedure (`src/engine/client/client.cpp`, `MainWndProc`), thus it works in the menus and in play. |
| Modern | There is no modern build yet. [`MODERN.md`](MODERN.md) lists what is planned. |

**The console key with Shift and Ctrl** (all builds). When the console is
closed, the engine can show the last lines of the console's text at the
top of the screen. `NumConsoleLines` sets the number of lines.

| Key | What it does |
|---|---|
| Console key | Opens or closes the console. When it closes, the engine clears the input buffers. |
| Shift + console key | Shows one more line of text when the console is closed (90 lines at most). |
| Ctrl + console key | Shows one line less. |
| Ctrl + Shift + console key | Shows no lines. |

The game sets `NumConsoleLines 0` when it starts
(`src/Shogo/ClientShellDLL/RiotClientShell.cpp`,
`CRiotClientShell::OnEngineInitialized`). It does not do this when it
starts directly into a multiplayer game. Thus, usually, no text shows
when the console is closed.

**In the console** you can type each line that the engine's console
accepts: an engine command (section 1), a variable (`Name value`; `Name`
alone shows its value), `serv` and a server command (section 2), and a
game command (section 3: they exist after the game has started).

| Key | What it does |
|---|---|
| Enter | Writes the line to the console's text, adds it to the history, and runs it. |
| Up, Down | The lines that you typed before. |
| F8 | Makes a screenshot (also when the console is closed). `SSFile` sets the first part of the file name. |

While the console is open, the engine does not send keys or input to the
game.

**Special lines.** These come from the engine's parser
(`src/engine/shared/concommand.cpp`, `cc_HandleCommand3`):

- A line that starts with `$` starts or stops "LASM mode". In LASM mode,
  each line goes to the engine's LASM script machine, not to the parser.
  A line that starts with `#` runs as a usual line in LASM mode.
- `Name !` sets a number variable to the opposite (0 becomes 1, other
  values become 0). A variable that has no value becomes 1.
- `+Name value` sets the variable and marks it to save in `autoexec.cfg`.
  `-Name value` sets the variable and removes the mark.

**Other ways to give commands** (all builds):

- **The command line.** `+Name value` on the command line of `Client.exe`
  (or of `Shogo.exe`, the launcher, which gives its command line to
  `Client.exe`). Each `+Name` takes one argument: the next word.
  `++Name value` also keeps the variable in `autoexec.cfg`. Section 7
  gives examples.
- **`autoexec.cfg`**, in the game directory. One command or variable on
  each line. `-config <file>` on the command line reads a different file.
- **The launcher's Advanced dialog** has a box for more command-line text.
  The launcher's "Shogo Command-Line Parameters" dialog uses the same text.

The engine reads the configuration file and the command line two times
when it starts: first the variables only, then the commands only. This is
before the game DLL registers its commands. Thus only the engine's
commands (section 1) and the variables work there. The game's commands do
not exist yet.

When the game stops, the engine writes `autoexec.cfg` again (always this
name, also with `-config`). It writes only the variables that have the
save mark, the key bindings, and `ModelAdd` and `ModelDirAdd`. Thus it
removes commands that you write into it.

## 1. Engine client commands

The table `g_ClientConsoleCommands` (`src/engine/client/consolecommands.cpp`,
Client 0x4815f0) has 30 entries. `RenderCommand` and `RCom` are the same
command.

| Command | Arguments | What it does |
|---|---|---|
| `quit` | | Stops the game. |
| `World` | `<name>` | Starts a world through the engine, without the game's menus. The engine tries `<name>.dat`, then `worlds\<name>.dat`. Use `+runworld` (section 7) to start a level as the game does. |
| `TimeDemo` | `<name>` | Plays the demo file `<name>.rec` on the server and measures the time. Without a running game, the engine first starts a local server. |
| `serv` | `<command ...>` | Sends the rest of the line to the server's console (section 2). |
| `Set` | | Shows each console variable of the client and its value. |
| `ListCommands` | | Shows the engine's own commands. It does not show the game's commands. |
| `Bind` | `<device> <trigger> <action> [...]` | Binds a key or a button to one or more actions. It removes the old bindings of the trigger first. |
| `RangeBind` | `<device> <trigger> <low> <high> <action> [...]` | Binds ranges of an axis to actions. It removes the old bindings of the trigger first. |
| `Scale` | `<device> <trigger> <scale>` | Sets the scale of an axis. |
| `RangeScale` | `<device> <trigger> <scale> <min> <max> <precenter>` | Sets the scale and the range of an axis. Give all six arguments: the engine reads the sixth argument also when you give only five. |
| `AddAction` | `<name> <number>` | Makes an input action. |
| `EnableDevice` | `<device>` | Starts an input device. |
| `ListInputDevices` | | Lists the input devices. |
| `ShowInputDevices` | | Shows the input devices. |
| `ShowDeviceObjects` | `<device>` | Shows the objects (keys, buttons, axes) of an input device. |
| `SSFile` | `<name>` | The first part of the screenshots' file names (`Screenshot` at the start). F8 writes `<name><n>.bmp`. |
| `UpdateServer` | `0\|1` | `0` stops the update of the local server: the game world stops. |
| `RenderCommand`, `RCom` | `<args ...>` | Gives a command to the renderer. |
| `RestartRender` | `[renderer]` | Starts the renderer again. With an argument, it first sets `RenderDLL` to it. |
| `ResizeScreen` | `<width> <height>` | Changes the resolution. If the new resolution fails, the engine goes back to the old one. |
| `RestartConsole` | | Starts the console again. |
| `RebindTextures` | | Releases the textures. The engine loads them again. |
| `EnvMap` | `<texture>` | Sets the texture of the environment map. |
| `MasterPalette` | `[file]` | Sets the master palette. Without an argument, it clears it. |
| `SoftSky` | `[name]` | Sets the six sky textures of the software renderer: `<name>_lf.dtx`, `_rt`, `_dn`, `_up`, `_bk`, `_fr`. Without an argument, it clears them. |
| `ModelAdd` | `<r> <g> <b>` | Light that the engine adds to each model, each value 0 to 250. `autoexec.cfg` keeps it. |
| `ModelDirAdd` | `<r> <g> <b>` | Directional light that the engine adds to each model, each value 0 to 250. `autoexec.cfg` keeps it. |
| `HeapCompact` | | Compacts the memory heap. |
| `BlastServer` | | Does nothing. |

The game itself runs some of these commands. At the start of each level,
it sets `EnvMap` and `SoftSky` from the level's values
(`src/Shogo/ClientShellDLL/RiotClientShell.cpp`; the level variables are
in [`VARIABLES.md`](VARIABLES.md)). A level without an environment map
gets `Textures\Chrome.dtx`.

## 2. Engine server commands

These commands run on the server. In single player, or when you are the
host, type `serv <command>` in the console. The dedicated server
(`ShogoSrv.exe`, `src/Shogo/ShogoServ/`) runs each line of its console
box on its console.

The table `g_ServerConsoleCommands` (`src/engine/shared/s_concommand.cpp`)
has 10 entries.

| Command | Arguments | What it does |
|---|---|---|
| `world` | `<name> [0]` | Starts a world on the server. `0` as the second argument changes the start flags (3 becomes 2). |
| `PlayDemo` | `<name>` | Plays the demo file `<name>.rec`. |
| `timedemo` | `<name>` | Plays the demo file `<name>.rec` and measures the time. |
| `SpawnObject` | `<class> ["props"]` | Makes an object of the class 200 units above the first player. |
| `objectinfo` | | Counts the objects of each class, the active objects, and their memory. |
| `ShowGameVars` | | Shows each console variable of the server. |
| `ShowUsedFiles` | | Lists each file that the server opened. |
| `Portal` | `<name> <flags>` | Sets the flags of a named portal. |
| `DisableWMPhysics` | | Gives box physics to each object. |
| `ExhaustMemory` | | Does nothing. |

A line on the server's console that is not a command sets or shows a
server variable (the server variables are in
[`VARIABLES.md`](VARIABLES.md)). The server sends each changed variable
to the clients.

## 3. Game commands

The game's client shell registers these console programs when the engine
has started (`src/Shogo/ClientShellDLL/RiotClientShell.cpp`,
`CRiotClientShell::OnEngineInitialized`, `RegisterConsoleProgram`). There
are six commands.

| Command | Arguments | What it does |
|---|---|---|
| `Record` | `<world> <file>` | Starts a new game on the world and records a demo to the file. The game does not add an extension to the file name. |
| `PlayDemo` | `<file>` | Plays a demo file that `Record` made. The engine gets the world from the demo file. This command is the game's command. `serv PlayDemo` is the server command of section 2. |
| `FragSelf` | | Kills your player (a message to the server). |
| `Connect` | `<address>` | Joins a multiplayer game at a TCP/IP address. `*` searches the local network. |
| `InitSound` | | Starts the sound again. |
| `LeakFile` | `<file>` | Development: reads a file of lines (six numbers on each line) and shows them as a line system. Give a file name. |

## 4. Modern-build commands

There is no modern build yet, thus there are no modern-build commands.
[`MODERN.md`](MODERN.md) lists what is planned.

## 5. Console variables

[`VARIABLES.md`](VARIABLES.md) lists the engine's variables and the game's
variables.

## 6. Cheat codes

Type a cheat code in the message line. The "say" control of the keyboard
controls opens the message line in play. Push Enter. The cheat manager
(`src/Shogo/ClientShellDLL/MessageMgr.cpp`, `CCheatMgr::Check`) compares
the text as you type it, so the case is important. Type each code in
lower case: the message line gives lower-case letters when you do not
hold Shift. Each code starts with `mp`. A known code plays a sound, and
it does not go to the other players as a message. You cannot type a
cheat code in the console. The demo build (`_DEMO`) has no cheat codes.

The game keeps the codes encrypted in `s_CheatInfo`. For each character
`c` at position `i` (the first position is 0), the table has
`((c XOR 38) + i) XOR 7`. `CCheatMgr::Check` encrypts the text that you
type in the same way and compares the two. The table below gives the
decrypted codes. Monolith's source gives each decrypted code in a comment.

Shogo has 43 codes. Most cheats go to the server as a message. The
server does these cheats only in single player
(`src/Shogo/ObjectDLL/RiotServerShell.cpp`, `MID_PLAYER_CHEAT`). Some
cheats work only on the client. They also work in a multiplayer game.

Column: **Multiplayer** tells if the code does something in a
multiplayer game.

| Code | What it does | Multiplayer |
|---|---|---|
| `mpgod` | God mode on and off. | no |
| `mpammo` | Full ammunition for each weapon. | no |
| `mparmor` | Full armor. | no |
| `mphealth` | Full health. It does nothing when you are dead. | no |
| `mpkfa` | All the weapons of the current mode (as `mpmimimi`), full health, full armor and full ammunition. | no |
| `mpmimimi` | All the weapons of the current mode: the on-foot weapons when you are on foot, the mech weapons when you are in a mech. | no |
| `mptears` | Infinite ammunition on and off. When it comes on, it also gives all the weapons and full ammunition. | no |
| `mpclip` | Spectator mode on and off. The client stops this cheat in a multiplayer game. | no |
| `mpteleport` | Respawns your player at the start point of the level. | no |
| `mponfoot` | Changes from the mech to on foot, and back to the mech that you had before. It does nothing in spectator mode. | no |
| `mpvehicle` | Changes the mech between walking mode and vehicle mode. Only in a mech. | no |
| `mpmech` | The next mode. In a mech: Andra Predator, UCA Enforcer, Armacham Ordog, Shogo Akuma, then Predator again. On foot: on foot and "kid mode". | no |
| `mppos` | Shows your position on the screen, on and off. | yes |
| `mpboyisuck` | Kills each AI (the `BaseAI` class) in the level. | no |
| `mpbigguns` | Big hand-held weapons on and off, for each character. The server variable `BigGunsScale` sets the scale (3 if it has no value). | no |
| `mptriggers` | Shows and hides the boxes of the trigger objects. | no |
| `mprobert` | Each AI plays a different death sound, on and off. | no |
| `mpanime` | "Anime" weapon effects on and off: some explosions show a line ball. | yes |
| `mpwpos` | Development: adjust the position of the weapon in the player view, on and off. You cannot move while it is on. It does nothing in spectator mode. | yes |
| `mpwmpos` | Development: adjust the position of the weapon's muzzle, on and off. You cannot move while it is on. It does nothing in spectator mode. | yes |
| `mpcamera` | Development: adjust the camera offset on the server, on and off. | no |
| `mplightscale` | Development: adjust the light scale, on and off. The game input stops while it is on. | yes |
| `mppm` | Development: shows "Adjust player movement: ON" or "OFF" only. Neither the client nor the server does more. | yes |
| `mppa` | Development: shows "Adjust player acceleration: ON" or "OFF" only. Neither the client nor the server does more. | yes |
| `mpchrishedberg`, `mpsamson`, `mpmechaman`, `mpeverylittlething`, `mpdavidneil`, `mpmilitant`, `mpado`, `mpthejoker`, `mpmagixnight`, `mpbabarajajuju`, `mptyrian`, `mppaleface`, `mpthehand`, `mpdarylsurat`, `mpkarel`, `mpethanbutterfield`, `mpkaji`, `mpkaoul`, `mpshinhikaru` | "Special thanks" codes: show "Thank you from the Shogo Team!" (and more text for some codes) only. | yes |

## 7. The command line

`Shogo.exe` is the launcher (`src/Shogo/Launcher/`). It starts
`Client.exe` with the resource files (`-rez`), the launcher's settings
(as `+Name value` and `++Name value`), and its own command line. Hold
Shift when the launcher starts the game: the launcher then shows the full
command line first. Push Cancel to stop the start.

The launcher changes its command line to upper case before it gives it
to `Client.exe`. The names are not case-sensitive, thus this is usually
not a problem.

**Options of `Shogo.exe`** (`src/Shogo/Launcher/launcher.cpp`):

| Option | What it does |
|---|---|
| `-gogame` | Starts the game without the launcher's window. The launcher first does its CD check. |
| `-gomulti` | Starts a multiplayer game without the launcher's window. A command line with `NETHOST` or `CONNECT` in it (any case) does the same. |

**Options of `ShogoSrv.exe` in the modern build**: `-MasterServer
<hosts>` sets the master servers that get the heartbeat (`VARIABLES.md`,
"Modern build"; MODERN.md M-18).

The launcher always adds `+multiplayer 0` or `+multiplayer 1`. It adds
`-rez Custom`, and `-rez` for each patch resource file that it finds
(`ShogoP.rez`, `ShogoP2.rez` to `ShogoP9.rez`, `ShogoT.rez`,
`ShogoL.rez`). "Restore factory default settings" in the Advanced dialog
adds `-config defaults.cfg`.

**Options of `Client.exe`** (`src/engine/client/client.cpp`):

| Option | What it does |
|---|---|
| `-rez <file or folder>` | Adds a resource file or a folder. Give it more than one time for more resources. |
| `-config <file>` | Reads this file in place of `autoexec.cfg`. |
| `-workingdir <folder>` | Changes the current folder first. |
| `-windowtitle <text>` | The title of the window. |
| `-noinput` | Starts the engine without input. |
| `+Name value` | Sets a variable or runs an engine command (one argument). |
| `++Name value` | Sets a variable and keeps it in `autoexec.cfg`. |

Examples:

```sh
Shogo.exe -gogame +runworld <world>           # start a level directly
Shogo.exe -gogame +DisableMovies 1 +DisableMusic 1
Shogo.exe -gogame ++ErrorLog 1                # write the console's text to error.log
Shogo.exe -gogame +playdemo <file>            # play a demo that Record made
Shogo.exe -gomulti +Connect <address>         # join a multiplayer game
```

`+runworld <world>` starts the world directly, without the intro movies
and without the menus. `+playdemo <file>` plays a demo file when the game
has started. `+Multiplayer 1`, `+Connect <address>` and
`+ConnectPlr <address>` go to the multiplayer set-up at the start. In the
multiplayer set-up, `+NetHost 1` hosts a TCP/IP game (the
start-up and multiplayer variables are in [`VARIABLES.md`](VARIABLES.md)).
