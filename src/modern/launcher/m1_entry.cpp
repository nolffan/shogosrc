// M-1 (docs/MODERN.md): which of the modern build's two programs this is.
// The launcher's objects are the same in both programs. This one file,
// compiled two times, makes the difference (build/build.mk):
//
//   M1_DIRECT 1   Shogo.exe: starts the game directly, as if Launch had
//                 been clicked, and waits for it.
//   M1_DIRECT 0   ShogoLauncher.exe: the launcher. It also waits for the
//                 game that it starts.
//
// The body of both programs is ModernLauncherMain (src/Shogo/Launcher/
// launcher.cpp, the retail WinMain in a SHOGOSRC_MODERN block).

// MFC (the launcher) compiles with STRICT: HINSTANCE must be the same
// type here, or the name of ModernLauncherMain is not the same
#define STRICT
#include <windows.h>

#ifndef M1_DIRECT
#error M1_DIRECT must be 0 or 1 (build/build.mk)
#endif

int ModernLauncherMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow, BOOL bDirectLaunch);

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	return ModernLauncherMain(hInstance, hPrevInstance, lpCmdLine, nCmdShow, M1_DIRECT);
}
