@echo off
rem windows-run.bat -- start Shogo: Mobile Armor Division (built from
rem source) straight away, as its launcher would.
rem
rem   windows-run.bat [window options] [engine args...]
rem
rem In the modern build this starts Shogo.exe, which starts the game
rem directly, as if Launch had been clicked, and gives your arguments to
rem the engine; the launcher is ShogoLauncher.exe (docs/MODERN.md, M-1). In
rem the legacy build it starts the engine, Client.exe, with the launcher's
rem command line (the window title, then the rez stack: SHOGO.REZ,
rem SOUND.REZ, Custom\, ShogoP.rez to ShogoP9.rez, ShogoT.rez and ShogoL.rez -- the
rem game DLLs built from source) and your arguments. The legacy launcher,
rem Shogo.exe, is the other way in; it wants the registry values of the
rem retail setup and the disc in a CD-ROM drive.
rem
rem The game starts as it was last left (autoexec.cfg). The window options
rem set it for this run and the later ones:
rem   --fullscreen   full screen at the resolution
rem   --windowed     a window with a title bar, the resolution's size
rem   --res WxH      the resolution, e.g. --res 1024x768
setlocal
set "MODERN=@MODERN@"
cd /d "%~dp0" || exit /b 1
if not exist SHOGO.REZ (echo The game's data is not here yet: run windows-install.bat first. & exit /b 1)
if not exist SOUND.REZ (echo The game's data is not here yet: run windows-install.bat first. & exit /b 1)
if not exist autoexec.cfg copy autoexec.cfg.retail autoexec.cfg >nul
if not exist Custom mkdir Custom
if not exist Save mkdir Save
set "ARGS="
:opts
if /i "%~1"=="--fullscreen" (set "ARGS=%ARGS% ++windowed 0" & shift & goto opts)
if /i "%~1"=="--windowed" (set "ARGS=%ARGS% ++windowed 1" & shift & goto opts)
if /i not "%~1"=="--res" goto args
for /f "tokens=1,2 delims=x" %%a in ("%~2") do set "ARGS=%ARGS% ++screenwidth %%a ++screenheight %%b"
shift
shift
goto opts
:args
if "%~1"=="" goto run
set "ARGS=%ARGS% %1"
shift
goto args
:run
if "%MODERN%"=="1" (
    start "" Shogo.exe%ARGS%
    exit /b 0
)
set "REZ=-rez SHOGO.REZ -rez SOUND.REZ -rez Custom"
for %%r in (ShogoP.rez ShogoP2.rez ShogoP3.rez ShogoP4.rez ShogoP5.rez ShogoP6.rez ShogoP7.rez ShogoP8.rez ShogoP9.rez ShogoT.rez ShogoL.rez) do if exist %%r call set "REZ=%%REZ%% -rez %%r"
start "" Client.exe -windowtitle Shogo %REZ%%ARGS%
