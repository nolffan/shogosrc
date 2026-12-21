# The retail data we commit

This directory holds two sets of files: `art/`, the retail art that one of
our programs is compiled with, and `update/`, the files of Monolith's 2.2
patch that the game needs and that we do not build. These files are retail
data. They are unchanged (but for the zeros in the archives of `update/`,
below): `.gitattributes` keeps git from changing their bytes.

With these files, the repository holds this retail data, and no other:

- `assets/art/` (below);
- `assets/update/` (below);
- the resources that `src/` already holds: Monolith's source release has
  the resources of the game DLLs and of the dedicated server
  (`docs/LICENSE_NOTES.md`).

All other game data comes only from the player's own disc. The modern
build changes no retail data file.

## art/: the retail art of the launcher

`art/launcher/` holds the art of the launcher, `Shogo.exe`: its icon, its
two cursors, its bitmap with its palette, and its sound (6 files). The
resource script `src/Shogo/Launcher/Shogo.rc` includes them from
`src/Shogo/Launcher/res/`, which is not in git: `build/build.mk` copies
them there. Thus every build has them, with or without the retail game
(`NODISCS=1`), and the launcher is the same in both builds.

The files are what `ext/tools/rsrc2rc.py --order=image` reads out of the
retail `Shogo.exe` of the 2.2 patch. `make art` (`build/art.py write`)
writes them again from the retail game; `make art-check` (`build/art.py
check`), and every build with the retail game, checks them.

## update/: the files of the 2.2 patch

Monolith's last patch for Shogo, 2.2 (build 2.2.14, 9 March 1999), was
released free to the public: `shogo_2214_full.zip`, 9,588,227 bytes,
SHA-256 `d5a131c00b4ff69f5fac7e0684fdedee22797ea4949adf119300cffde02b1b8d`
(`isos/SHA256SUMS`; the 7-Zip repack `Shogo-MAD_v2.2-FULL.7z` holds the
same 55 files). The release ships the files of the patch that the game
needs at run time and that we do not build, so that the public archive
installs the game from the disc alone.

`update/` holds each file at its path in the game directory. The files
are (`build/assets.py list`; `build/retail.py` gives the rule):

- the archives `ShogoP.rez`, `SHOGOP2.REZ`, `SHOGOP3.REZ` and
  `SHOGOP4.REZ`, which go over the disc's `SHOGO.REZ` and `SOUND.REZ`;
- the joystick configurations, `Joystick/` (19 files);
- the Miles Sound System that the 2.2 engine uses: `mss32.dll`,
  `mss16.dll`, `mssb16.tsk` and the six 3D providers `*.M3D`. This is
  licensed middleware with no source (third-party runtime). The disc has
  no Miles: only the patch has it. Only the legacy builds take it: the
  modern builds have OpenMiles in its place (`docs/MODERN.md`), and
  `build/assets.py install` does not copy these files into them;
- `DE_Msg.dll`, the engine's message strings (resources only). It has no
  project yet, thus every build uses the patch's;
- `console.pcx`, the console's background, which `Client.exe` reads from
  its directory.

What `update/` does not hold:

| File of the patch | Why |
|---|---|
| `Client.exe`, `server.dll`, `d3d.ren`, `soft.ren`, `SoftSnd.dll`, `cdaudio.dll`, `ima.dll`, `Shogo.exe`, `ShogoSrv.exe` | the engine, the launcher and the dedicated server: built from source |
| `Readme.txt`, `READTHIS.txt`, `shogo.hlp`, `shogo.CNT`, `ShogoSrv.txt` | documents, which the game does not read |
| `ShogoSrv.cfg`, `srv_send.txt` | the dedicated server's sample settings and its empty list of master servers; `linux-server.sh` writes a configuration |

### The archives

The 2.0 and 2.2 game DLLs are inside `ShogoP.rez` and `SHOGOP3.REZ`. In
`update/` these entries are zeros, as in every game directory that the
build makes (`ext/tools/retailextract.py resources`): no retail game code
is committed, and the game loads our game DLLs from `ShogoL.rez`. Every
other byte is the patch's. `SHOGOP2.REZ` and `SHOGOP4.REZ` hold no
binary and are the patch's files unchanged.

| File | Size | SHA-256 in the patch | SHA-256 here | Zeroed entries |
|---|---|---|---|---|
| `ShogoP.rez` | 4,447,459 | `ddbde4d731bb656f6f59a1e93adacf703d87e166cc6a9974b31437d182cf217d` | `9434b600307b0f365124d4a9b2729f0b43e754c67a0103a73bdf0ef29f54c157` | `CRES.dll`, `CSHELL.dll`, `OBJECT.lto` |
| `SHOGOP2.REZ` | 14,002,871 | `3dce7d8eb3e3a9e75dd5391ad8ea80f8e89854d54f5f7f7b49d728b8bfa98586` | the same | none |
| `SHOGOP3.REZ` | 1,761,076 | `2a54a6ca82cd041d95fcb540a91f817fca3246c1a1d40ff35c4ab4b8d8fdbe87` | `1c8839523c0939ccd12129783f72160b1b2524cd675b8046eec992041be77676` | `SRES.dll`, `CRES.dll`, `CSHELL.dll`, `OBJECT.lto` |
| `SHOGOP4.REZ` | 1,169,125 | `ef9129d38a996e62fa9b89da76272de3109827c1fd9d1a6a5b8469011118f2f4` | the same | none |

### The other files

Each is the patch's file, byte for byte.

| File | Size | SHA-256 |
|---|---|---|
| `console.pcx` | 27,342 | `95400ad07ccb71c781cc33c0980507b53dc123320efbc875abadb8d5ac0bfe54` |
| `DE_Msg.dll` | 32,768 | `9e3635d7320d1e732d741658a3eb6e6d11facedc42c2a255623f69c602a684a5` |
| `mss16.dll` | 279,552 | `7a91831cdc35ba39d2f8c3c8b52f582db82adc53b9b71628c49a0a46ff588650` |
| `mss32.dll` | 331,776 | `9ee8fbfdf7b17e9844953fb607f30414272cc475ce2470603173345aef05db34` |
| `mssb16.tsk` | 4,640 | `9e610c299313f5a95d31e779b0b846f7006758ae416a27a62fa2e2fb13884b7e` |
| `MSSA3D.M3D` | 49,152 | `3355019b306ac90dd3e7c4e5f81e8b93c5d46eba315271941ef38e9aaf6299ce` |
| `MSSDS3DH.M3D` | 49,152 | `ff8ce48322ef57ddd72c4dbe421db2716ed4e0dcf8f9763d3ad1a987a4c797bb` |
| `MSSDS3DS.M3D` | 49,152 | `7d4f04fd125b0a6ffa4e7d1220f86862de08dba468a4652f796701d85069f34d` |
| `MSSEAX.M3D` | 49,152 | `2e81d46e8ac8912d30d5f22344a8989f5f7008c2fd4bf53fe5bbd6df096edcd9` |
| `MSSFAST.M3D` | 57,344 | `01e2440309ab56b1705a08641ae2a37f64a3118f8873581cfed7b4fb358ae42b` |
| `MSSRSX.M3D` | 372,736 | `7b1a7d0f883a4751494fcef3a0e8085329717380c9e5d60b0a047c24f152fb4e` |

`Joystick/` has the 19 files of the patch's `Joystick/` folder (their
sizes and SHA-256 are in `build/retail-files.txt`).

### How the build uses them

`build/all.sh` (step 1b, `build/assets.py install`) copies `update/` into
every game directory, with or without the retail game (into a modern
build, all but Miles). Their rows in
`MANIFEST.txt` start with `asset assets/update/` (`THIRD-PARTY
assets/update/` for Miles, `INTERIM assets/update/` for `DE_Msg.dll`).
The public archive (`build/package.sh`) holds these files; its install
scripts copy only the disc's files.

`build/assets.py write <retaildir>` writes `update/` again from the
installed retail game (`out/retail/shogo-eu-2.2`); `make art-check`
(`build/assets.py check`), and every build with the retail game, checks
that each file is the retail file of the same path (an archive with its
game DLLs zeroed), that the patch gives it, and that no file is missing or
extra.
