//------------------------------------------------------------------
//
//	FILE	  : m16_rawmouse.h
//
//	PURPOSE	  : The modern build's mouse (shogosrc docs/MODERN.md, M-16):
//              raw input (WM_INPUT) in place of the X and Y axes of the
//              DirectInput mouse. input.cpp includes this file one time,
//              in its LITHTECH_MODERN blocks.
//
//              Retail reads the mouse one buffered DirectInput event at
//              a time (input_ReadInput, nEvents 1 for the system mouse),
//              and spreads the change of each event over InputRate
//              milliseconds or more. Thus the view moves some frames
//              after the mouse, by an amount that changes with the frame
//              rate and with how the motion is divided into events.
//
//              Here the engine registers the mouse for raw input on its
//              main window and adds the motion of each WM_INPUT. Then
//              input_ReadInput gives all of the motion of the frame to
//              the X and Y axis triggers of the mouse in one step, with
//              no spread. The bindings, the scale (MouseSensitivity) and
//              the axis offsets of the game do not change: a count gives
//              the same turn as the total of a retail count, at all
//              frame rates. DirectInput still gives the buttons of the
//              mouse. M-19: the wheel comes from raw input too, after
//              the first step that raw input gives (before it, from
//              DirectInput). Wine's DirectInput gives the position of the
//              wheel, not its change.
//
//              The engine gets WM_INPUT through a subclass of its main
//              window (SetWindowLong, GWL_WNDPROC), which input_Init
//              makes and input_Term removes. Thus the window procedure
//              of the engine (client.cpp) does not change.
//
//                OldMouseLook 1   the retail mouse (the DirectInput axes,
//                                 spread over InputRate). The engine reads
//                                 the console variable on each frame.
//
//              If raw input is not available (no RegisterRawInputDevices
//              in user32.dll, or it fails), the engine uses the retail
//              mouse.
//
//              The headers of Visual C++ 5 are older than raw input:
//              its types are declared here, and its two functions are
//              found in user32.dll at run time. From avp2src's m6_mouse.h
//              (its M-6, after nolfsrc's M-P1-03).
//
//              Modern build only (LITHTECH_MODERN).
//
//------------------------------------------------------------------

#ifndef __M16_RAWMOUSE_H__
#define __M16_RAWMOUSE_H__

#include <windows.h>

// The console variable (default 0) that selects the retail mouse.
#define M16_VAR_OLDMOUSELOOK			"OldMouseLook"

namespace
{
	// -------------------------------------------------------------- //
	// Raw input, as winuser.h (Windows XP and later) declares it.

	#define M16_WM_INPUT					0x00FF
	#define M16_RID_INPUT				0x10000003
	#define M16_RIM_TYPEMOUSE			0
	#define M16_RIDEV_REMOVE				0x00000001
	#define M16_MOUSE_MOVE_ABSOLUTE		0x01
	#define M16_MOUSE_VIRTUAL_DESKTOP	0x02
	#define M16_RI_MOUSE_WHEEL			0x0400	// usButtonFlags; usButtonData is the step
	#define M16_HID_USAGE_PAGE_GENERIC	0x01
	#define M16_HID_USAGE_GENERIC_MOUSE	0x02
	#define M16_SM_CXVIRTUALSCREEN		78
	#define M16_SM_CYVIRTUALSCREEN		79

	struct M16RawInputDevice				// RAWINPUTDEVICE
	{
		USHORT	usUsagePage;
		USHORT	usUsage;
		DWORD	dwFlags;
		HWND	hwndTarget;
	};

	struct M16RawInputHeader				// RAWINPUTHEADER
	{
		DWORD	dwType;
		DWORD	dwSize;
		HANDLE	hDevice;
		WPARAM	wParam;
	};

	struct M16RawMouse					// RAWMOUSE
	{
		USHORT	usFlags;
		USHORT	usPad;					// the union after it is 4-aligned
		ULONG	ulButtons;				// usButtonFlags, usButtonData
		ULONG	ulRawButtons;
		LONG	lLastX;
		LONG	lLastY;
		ULONG	ulExtraInformation;
	};

	struct M16RawInputMouse				// RAWINPUT, its mouse part
	{
		M16RawInputHeader	header;
		M16RawMouse			mouse;
	};

	typedef BOOL (WINAPI *M16PFNREGISTERRAWINPUTDEVICES)(const M16RawInputDevice* pDevices, UINT nDevices, UINT cbSize);
	typedef UINT (WINAPI *M16PFNGETRAWINPUTDATA)(HANDLE hRawInput, UINT uiCommand, LPVOID pData, UINT* pcbSize, UINT cbSizeHeader);

	M16PFNREGISTERRAWINPUTDEVICES	g_pfnM16Register = NULL;
	M16PFNGETRAWINPUTDATA			g_pfnM16GetData = NULL;

	HWND		g_hM16Wnd = NULL;			// the window that is registered and subclassed
	WNDPROC		g_pfnM16OldProc = NULL;		// its window procedure before the subclass
	LONG		g_nM16DX = 0;				// the counts since the last read
	LONG		g_nM16DY = 0;
	LONG		g_nM16DZ = 0;				// M-19: the wheel since the last read
	bool		g_bM16Wheel = false;		// M-19: raw input has given the wheel
	bool		g_bM16HaveAbs = false;		// an absolute device (a tablet, a remote
	LONG		g_nM16AbsX = 0;				// desktop): its last position, to make
	LONG		g_nM16AbsY = 0;				// motion from

	// Add the motion of one WM_INPUT.
	void M16OnRawInput(LPARAM lParam)
	{
		union
		{
			M16RawInputMouse	raw;
			BYTE			ab[64];
		} buf;
		UINT nSize = sizeof(buf);

		if (g_pfnM16GetData((HANDLE)lParam, M16_RID_INPUT, &buf, &nSize, sizeof(M16RawInputHeader)) == (UINT)-1)
			return;

		if (nSize < sizeof(M16RawInputMouse) || buf.raw.header.dwType != M16_RIM_TYPEMOUSE)
			return;

		// M-19: the wheel. ulButtons holds usButtonFlags (low word) and
		// usButtonData (high word, signed: 120 for each step, up is
		// positive).
		if (LOWORD(buf.raw.mouse.ulButtons) & M16_RI_MOUSE_WHEEL)
		{
			g_nM16DZ += (SHORT)HIWORD(buf.raw.mouse.ulButtons);
			g_bM16Wheel = true;
		}

		if (buf.raw.mouse.usFlags & M16_MOUSE_MOVE_ABSOLUTE)
		{
			BOOL bVirtual = (buf.raw.mouse.usFlags & M16_MOUSE_VIRTUAL_DESKTOP) != 0;
			int  nW = GetSystemMetrics(bVirtual ? M16_SM_CXVIRTUALSCREEN : SM_CXSCREEN);
			int  nH = GetSystemMetrics(bVirtual ? M16_SM_CYVIRTUALSCREEN : SM_CYSCREEN);
			LONG nX = MulDiv(buf.raw.mouse.lLastX, nW, 65535);
			LONG nY = MulDiv(buf.raw.mouse.lLastY, nH, 65535);

			if (g_bM16HaveAbs)
			{
				g_nM16DX += nX - g_nM16AbsX;
				g_nM16DY += nY - g_nM16AbsY;
			}

			g_nM16AbsX    = nX;
			g_nM16AbsY    = nY;
			g_bM16HaveAbs = true;
		}
		else
		{
			g_nM16DX += buf.raw.mouse.lLastX;
			g_nM16DY += buf.raw.mouse.lLastY;
		}
	}

	LRESULT CALLBACK M16WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
		if (uMsg == M16_WM_INPUT && g_pfnM16GetData)
			M16OnRawInput(lParam);

		// WM_INPUT also goes on: DefWindowProc releases its data. (Without
		// STRICT, the old headers declare the procedure a FARPROC.)
#ifdef STRICT
		return CallWindowProc(g_pfnM16OldProc, hWnd, uMsg, wParam, lParam);
#else
		return CallWindowProc((FARPROC)g_pfnM16OldProc, hWnd, uMsg, wParam, lParam);
#endif
	}
}

// Register the mouse for raw input on the window, and subclass the
// window. FALSE if raw input is not available (the retail mouse is then
// used).
inline BOOL M16Raw_Start(HWND hWnd)
{
	HMODULE				hUser;
	M16RawInputDevice	rid;

	if (g_hM16Wnd || !hWnd)
		return g_hM16Wnd != NULL;

	hUser = GetModuleHandle("user32.dll");
	if (!hUser)
		return FALSE;

	g_pfnM16Register = (M16PFNREGISTERRAWINPUTDEVICES)GetProcAddress(hUser, "RegisterRawInputDevices");
	g_pfnM16GetData = (M16PFNGETRAWINPUTDATA)GetProcAddress(hUser, "GetRawInputData");
	if (!g_pfnM16Register || !g_pfnM16GetData)
		return FALSE;

	// Flags 0: no RIDEV_NOLEGACY, thus DirectInput and the window
	// messages still get the mouse; WM_INPUT comes only while the
	// window is in the foreground.
	rid.usUsagePage	= M16_HID_USAGE_PAGE_GENERIC;
	rid.usUsage		= M16_HID_USAGE_GENERIC_MOUSE;
	rid.dwFlags		= 0;
	rid.hwndTarget	= hWnd;

	if (!g_pfnM16Register(&rid, 1, sizeof(rid)))
		return FALSE;

	g_pfnM16OldProc = (WNDPROC)SetWindowLong(hWnd, GWL_WNDPROC, (LONG)M16WndProc);
	if (!g_pfnM16OldProc)
	{
		rid.dwFlags		= M16_RIDEV_REMOVE;
		rid.hwndTarget	= NULL;
		g_pfnM16Register(&rid, 1, sizeof(rid));
		return FALSE;
	}

	g_hM16Wnd = hWnd;
	g_nM16DX = g_nM16DY = g_nM16DZ = 0;
	g_bM16HaveAbs = false;
	OutputDebugString("M-16: raw mouse input is on\n");
	return TRUE;
}

// Remove the registration and the subclass.
inline void M16Raw_Stop()
{
	M16RawInputDevice rid;

	if (!g_hM16Wnd)
		return;

	rid.usUsagePage	= M16_HID_USAGE_PAGE_GENERIC;
	rid.usUsage		= M16_HID_USAGE_GENERIC_MOUSE;
	rid.dwFlags		= M16_RIDEV_REMOVE;
	rid.hwndTarget	= NULL;
	g_pfnM16Register(&rid, 1, sizeof(rid));

	// Put the old procedure back only if no other subclass came after
	// ours.
	if (IsWindow(g_hM16Wnd) && (WNDPROC)GetWindowLong(g_hM16Wnd, GWL_WNDPROC) == (WNDPROC)M16WndProc)
		SetWindowLong(g_hM16Wnd, GWL_WNDPROC, (LONG)g_pfnM16OldProc);

	g_hM16Wnd = NULL;
}

// Remove the motion that is not read yet (focus changes, ClearInput).
inline void M16Raw_Reset()
{
	g_nM16DX = g_nM16DY = g_nM16DZ = 0;
	g_bM16HaveAbs = false;
}

// Get the motion since the last read, and start again from zero.
inline void M16Raw_Take(LONG* pDX, LONG* pDY)
{
	*pDX = g_nM16DX;
	*pDY = g_nM16DY;
	g_nM16DX = g_nM16DY = 0;
}

// M-19: get the steps of the wheel since the last read (120 a step, up
// is positive), and start again from zero. FALSE while raw input has not
// given the wheel yet: then DirectInput gives it, as in retail.
inline BOOL M16Raw_TakeWheel(LONG* pDZ)
{
	*pDZ = g_nM16DZ;
	g_nM16DZ = 0;
	return g_bM16Wheel;
}

// Give back motion that was taken but not used (the mouse could not be
// read in this frame): the next frame uses it.
inline void M16Raw_PutBack(LONG nDX, LONG nDY)
{
	g_nM16DX += nDX;
	g_nM16DY += nDY;
}

// M-19: give back steps of the wheel that were taken but not used.
inline void M16Raw_PutBackWheel(LONG nDZ)
{
	g_nM16DZ += nDZ;
}

// Is raw input in use: registered, and OldMouseLook is not set.
inline BOOL M16Raw_IsActive(ConsoleState* pState)
{
	LTCommandVar* pVar;

	if (!g_hM16Wnd)
		return FALSE;

	if (pState)
	{
		pVar = cc_FindConsoleVar(pState, M16_VAR_OLDMOUSELOOK);
		if (pVar && pVar->floatVal != 0.0f)
			return FALSE;
	}

	return TRUE;
}

#endif // __M16_RAWMOUSE_H__
