//------------------------------------------------------------------
//
//	FILE	  : m28_dpi.h
//
//	PURPOSE	  : The modern build (shogosrc docs/MODERN.md, M-28): tells
//              Windows that the program knows about the DPI of the
//              display. Without this, on a display with a scale of more
//              than 100 percent, Windows gives the program a smaller
//              desktop and stretches its window: the picture is blurred.
//
//              It asks for per-monitor awareness version 2 (Windows 10
//              1703), else per-monitor (Windows 8.1), else system
//              (Windows Vista). The functions are looked up at run
//              time, thus the program also starts on older systems,
//              which do not scale. Call it before the first window.
//
//              Client.exe (client.cpp) and Shogo.exe (m1_entry.cpp) call
//              it. Modern build only.
//
//------------------------------------------------------------------

#ifndef __M28_DPI_H__
#define __M28_DPI_H__

#include <windows.h>

inline void M28_SetDpiAware()
{
	typedef BOOL (WINAPI *SetContextFn)(HANDLE);
	typedef HRESULT (WINAPI *SetAwarenessFn)(int);
	typedef BOOL (WINAPI *SetAwareFn)(void);

	HMODULE hUser, hShcore;
	SetContextFn pSetContext;
	SetAwarenessFn pSetAwareness;
	SetAwareFn pSetAware;
	BOOL bDone = FALSE;

	hUser = GetModuleHandle("user32.dll");
	pSetContext = hUser ? (SetContextFn)GetProcAddress(hUser, "SetProcessDpiAwarenessContext") : NULL;
	if (pSetContext && pSetContext((HANDLE)-4))		// ..._PER_MONITOR_AWARE_V2
		return;

	hShcore = LoadLibrary("shcore.dll");
	if (hShcore)
	{
		pSetAwareness = (SetAwarenessFn)GetProcAddress(hShcore, "SetProcessDpiAwareness");
		if (pSetAwareness && SUCCEEDED(pSetAwareness(2)))	// PROCESS_PER_MONITOR_DPI_AWARE
			bDone = TRUE;
		FreeLibrary(hShcore);
	}
	if (bDone)
		return;

	pSetAware = hUser ? (SetAwareFn)GetProcAddress(hUser, "SetProcessDPIAware") : NULL;
	if (pSetAware)
		pSetAware();
}

#endif // __M28_DPI_H__
