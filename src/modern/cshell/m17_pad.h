// ----------------------------------------------------------------------- //
//
// MODULE  : m17_pad.h
//
// PURPOSE : M-17 (docs/MODERN.md): the controller in the client shell.
//
//           The engine gives the XInput pad to the bindings as the device
//           ##gamepad (src/engine/client/m17_gamepad.h). Thus its buttons,
//           and the left stick, operate the game's commands through
//           bindings, which the Joystick menu shows and changes. This file
//           adds what the bindings cannot do:
//
//           * The default bindings of the pad (M17Pad_DefaultBindings),
//             one time: when the console variable PadLayout is not 1.
//             Then PadLayout is 1 (autoexec.cfg keeps it), thus the
//             changes of the player stay. "PadLayout 0" in the console
//             gives the defaults again at the next start.
//           * The look with the right stick (M17Pad_AddLook): a turn rate,
//             not a position. It has a radial dead zone (PadLookDeadZone,
//             default 0.2), a curve (PadLookCurve, default 2) and a speed
//             (PadLookSpeed, default 1: 3 radians a second across and 2
//             up and down). JoyInvertY (the Joystick menu's "invert y
//             axis") inverts it; MouseInvertY does not.
//           * The menus with the pad (M17Pad_Update): out of play, the
//             d-pad or the left stick gives the arrow keys (they repeat
//             after 0.4 s, each 0.12 s), A gives Enter, B and Start give
//             Escape. In a yes/no box, A is yes and B is no. In play,
//             Start gives Escape (the menu).
//
//           The client shell reads the pad itself (m17_padread.h, its
//           own copy of the state), thus the menus do not depend on the
//           bindings. LITHTECH_PADTEST (a test pad from a file) applies
//           here too.
//
//           RiotSettings.cpp defines M17_PAD_IMPLEMENTATION before it
//           includes this file, and so holds the code (it is a file of the
//           client shell that includes windows.h). RiotClientShell.cpp
//           and RiotMenu.cpp include it for the declarations.
//
//           Modern build only (SHOGOSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#ifndef __M17_PAD_H__
#define __M17_PAD_H__

// The name of the engine's pad device.
#define M17_PAD_DEVICE			"##gamepad"

// The console variables.
#define M17_VAR_LAYOUT			"PadLayout"			// 1: the defaults are set
#define M17_VAR_LOOKSPEED		"PadLookSpeed"		// default 1
#define M17_VAR_LOOKDEADZONE	"PadLookDeadZone"	// default 0.2 (0..0.9)
#define M17_VAR_LOOKCURVE		"PadLookCurve"		// default 2 (1..4)

// The turn of the right stick at full travel and PadLookSpeed 1, in
// radians a second.
#define M17_YAW_RATE			3.0f
#define M17_PITCH_RATE			2.0f

// What the pad does in M17Pad_Update.
enum
{
	M17PAD_MODE_PLAY,		// Start gives Escape
	M17PAD_MODE_MENU,		// the arrow keys, Enter and Escape
	M17PAD_MODE_YESNO,		// A is yes, B is no
	M17PAD_MODE_SKIP		// a movie or a cutscene (M-23): A gives Space, Start gives Escape
};

// A key that the pad gives: the client shell sends it to its OnKeyDown
// (bDown) or OnKeyUp.
struct M17PadKey
{
	int		nCode;		// the virtual key
	int		bDown;
	int		nRepeat;	// 1 for a repeat of a held key
};

#define M17_MAX_KEYS			16

void M17Pad_DefaultBindings(CClientDE* pClientDE, const char* pDeviceName);
int  M17Pad_Update(CClientDE* pClientDE, int nMode, int nYesKey, int nNoKey, M17PadKey* pKeys);	// a maximum of M17_MAX_KEYS
void M17Pad_AddLook(CClientDE* pClientDE, float* pOffsets, DBOOL bMouseInvertY, DBOOL bJoyInvertY);

#ifdef M17_PAD_IMPLEMENTATION

#include <math.h>
#include "..\..\engine\client\m17_padread.h"
void M25_Refresh(CClientDE* pClientDE);		// m25_move.h

namespace
{
	// The default bindings: the left stick moves, the right stick looks
	// (M17Pad_AddLook), and the buttons as in the shooters of today. The
	// stick ranges are those that the Joystick menu makes
	// (CJoystickMenu::ReBindAxis: 32 percent of the travel from the
	// middle), thus the menu reads them back.
	const char* const c_M17Bindings[] =
	{
		"rangebind \"##gamepad\" \"Left Stick X\" -1000 -320 \"StrafeLeft\" 320 1000 \"StrafeRight\"",
		"rangebind \"##gamepad\" \"Left Stick Y\" -1000 -320 \"Forward\" 320 1000 \"Backward\"",
		"rangebind \"##gamepad\" \"Right Trigger\" 0 0 \"Fire\"",
		"rangebind \"##gamepad\" \"Left Trigger\" 0 0 \"DoubleJump\"",
		"rangebind \"##gamepad\" \"A Button\" 0 0 \"Jump\"",
		"rangebind \"##gamepad\" \"B Button\" 0 0 \"Duck\"",
		"rangebind \"##gamepad\" \"X Button\" 0 0 \"TractorBeam\"",
		"rangebind \"##gamepad\" \"Y Button\" 0 0 \"VehicleModeToggle\"",
		"rangebind \"##gamepad\" \"Left Bumper\" 0 0 \"PrevWeapon\"",
		"rangebind \"##gamepad\" \"Right Bumper\" 0 0 \"NextWeapon\"",
		"rangebind \"##gamepad\" \"Back\" 0 0 \"ShowOrdinance\"",
		"rangebind \"##gamepad\" \"Left Stick Click\" 0 0 \"RunLock\"",
		"rangebind \"##gamepad\" \"Right Stick Click\" 0 0 \"CenterView\"",
		"rangebind \"##gamepad\" \"D-Pad Up\" 0 0 \"ChaseView\"",
		"rangebind \"##gamepad\" \"D-Pad Down\" 0 0 \"TurnAround\"",
		"rangebind \"##gamepad\" \"D-Pad Left\" 0 0 \"FragCount\"",
		NULL
	};

	// The menu keys, in the order of the bits of g_dwM17Held.
	enum
	{
		M17KEY_UP,
		M17KEY_DOWN,
		M17KEY_LEFT,
		M17KEY_RIGHT,
		M17KEY_A,
		M17KEY_B,
		M17KEY_START,
		M17KEY_COUNT
	};

	const DWORD	M17_REPEAT_FIRST = 400;		// ms
	const DWORD	M17_REPEAT_NEXT	 = 120;
	const SHORT	M17_MENU_STICK	 = 16384;	// half of the travel

	DWORD		g_dwM17Held = 0;				// the keys held at the last update
	DWORD		g_dwM17Repeat[M17KEY_COUNT];	// the time of the next repeat
	M17PadState	g_M17Pad;						// the state of this frame
	bool		g_bM17Pad = false;				// a pad is connected

	float M17GetVar(CClientDE* pClientDE, const char* pName, float fDefault, float fMin, float fMax)
	{
		HCONSOLEVAR hVar = pClientDE->GetConsoleVar((char*)pName);
		float fValue;

		if (!hVar)
			return fDefault;

		fValue = pClientDE->GetVarValueFloat(hVar);
		if (!(fValue >= fMin && fValue <= fMax))
			return fDefault;

		return fValue;
	}

	// The menu keys that the pad holds now.
	DWORD M17HeldKeys()
	{
		DWORD dwHeld = 0;
		WORD  wB = g_M17Pad.wButtons;

		if ((wB & M17PAD_DPAD_UP) || g_M17Pad.sThumbLY > M17_MENU_STICK)		dwHeld |= 1 << M17KEY_UP;
		if ((wB & M17PAD_DPAD_DOWN) || g_M17Pad.sThumbLY < -M17_MENU_STICK)	dwHeld |= 1 << M17KEY_DOWN;
		if ((wB & M17PAD_DPAD_LEFT) || g_M17Pad.sThumbLX < -M17_MENU_STICK)	dwHeld |= 1 << M17KEY_LEFT;
		if ((wB & M17PAD_DPAD_RIGHT) || g_M17Pad.sThumbLX > M17_MENU_STICK)	dwHeld |= 1 << M17KEY_RIGHT;
		if (wB & M17PAD_A)		dwHeld |= 1 << M17KEY_A;
		if (wB & M17PAD_B)		dwHeld |= 1 << M17KEY_B;
		if (wB & M17PAD_START)	dwHeld |= 1 << M17KEY_START;

		return dwHeld;
	}

	// The virtual key that a menu key gives in the mode (0: none).
	int M17KeyCode(int nKey, int nMode, int nYesKey, int nNoKey)
	{
		if (nMode == M17PAD_MODE_PLAY)
			return nKey == M17KEY_START ? VK_ESCAPE : 0;

		if (nMode == M17PAD_MODE_SKIP)
		{
			if (nKey == M17KEY_A) return VK_SPACE;
			return nKey == M17KEY_START ? VK_ESCAPE : 0;
		}

		if (nMode == M17PAD_MODE_YESNO)
		{
			if (nKey == M17KEY_A) return nYesKey;
			if (nKey == M17KEY_B) return nNoKey;
			return 0;
		}

		switch (nKey)
		{
			case M17KEY_UP:		return VK_UP;
			case M17KEY_DOWN:	return VK_DOWN;
			case M17KEY_LEFT:	return VK_LEFT;
			case M17KEY_RIGHT:	return VK_RIGHT;
			case M17KEY_A:		return VK_RETURN;
			case M17KEY_B:		return VK_ESCAPE;
			case M17KEY_START:	return VK_ESCAPE;
		}

		return 0;
	}

	void M17AddKey(M17PadKey* pKeys, int* pnKeys, int nCode, int bDown, int nRepeat)
	{
		if (*pnKeys >= M17_MAX_KEYS)
			return;

		pKeys[*pnKeys].nCode   = nCode;
		pKeys[*pnKeys].bDown   = bDown;
		pKeys[*pnKeys].nRepeat = nRepeat;
		(*pnKeys)++;
	}

	int g_nM17Mode = -1;	// the mode of the last update

	// Only the arrow keys repeat.
	bool M17Repeats(int nKey)
	{
		return nKey <= M17KEY_RIGHT;
	}
}

void M17Pad_DefaultBindings(CClientDE* pClientDE, const char* pDeviceName)
{
	char szCmd[64];
	int  i;

	if (!pClientDE || !pDeviceName || stricmp(pDeviceName, M17_PAD_DEVICE) != 0)
		return;

	if (M17GetVar(pClientDE, M17_VAR_LAYOUT, 0.0f, 0.0f, 1.0f) == 1.0f)
		return;

	for (i = 0; c_M17Bindings[i]; i++)
		pClientDE->RunConsoleString((char*)c_M17Bindings[i]);

	// "+": the engine writes the variable to autoexec.cfg.
	sprintf(szCmd, "\"+%s\" \"1\"", M17_VAR_LAYOUT);
	pClientDE->RunConsoleString(szCmd);
}

int M17Pad_Update(CClientDE* pClientDE, int nMode, int nYesKey, int nNoKey, M17PadKey* pKeys)
{
	DWORD dwHeld, dwNow;
	int   i, nCode, nKeys = 0;

	g_bM17Pad = M17PadRead_State(&g_M17Pad);

	// M-25: the play starts, or continues after a menu, where the bindings
	// and the dead zone can change.
	if (nMode == M17PAD_MODE_PLAY && g_nM17Mode != M17PAD_MODE_PLAY)
		M25_Refresh(pClientDE);
	g_nM17Mode = nMode;

	dwHeld = M17HeldKeys();
	dwNow  = GetTickCount();

	for (i = 0; i < M17KEY_COUNT; i++)
	{
		DWORD dwBit = 1 << i;

		nCode = M17KeyCode(i, nMode, nYesKey, nNoKey);

		if ((dwHeld & dwBit) && !(g_dwM17Held & dwBit))
		{
			// Pushed now.
			g_dwM17Repeat[i] = dwNow + M17_REPEAT_FIRST;
			if (nCode)
				M17AddKey(pKeys, &nKeys, nCode, 1, 0);
		}
		else if ((dwHeld & dwBit) && M17Repeats(i) && (long)(dwNow - g_dwM17Repeat[i]) >= 0)
		{
			// Held: the arrow keys repeat.
			g_dwM17Repeat[i] = dwNow + M17_REPEAT_NEXT;
			if (nCode)
				M17AddKey(pKeys, &nKeys, nCode, 1, 1);
		}
		else if (!(dwHeld & dwBit) && (g_dwM17Held & dwBit))
		{
			// Released now.
			if (nCode)
				M17AddKey(pKeys, &nKeys, nCode, 0, 0);
		}
	}

	g_dwM17Held = dwHeld;
	return nKeys;
}

void M17Pad_AddLook(CClientDE* pClientDE, float* pOffsets, DBOOL bMouseInvertY, DBOOL bJoyInvertY)
{
	float fX, fY, fMag, fDeadZone, fCurve, fSpeed, fScale, fFrameTime;

	if (!g_bM17Pad || !pClientDE)
		return;

	fX = (float)g_M17Pad.sThumbRX / 32767.0f;
	fY = (float)g_M17Pad.sThumbRY / 32767.0f;
	if (fX < -1.0f) fX = -1.0f;
	if (fY < -1.0f) fY = -1.0f;

	// The radial dead zone, and the rest of the travel to 0..1.
	fMag = (float)sqrt(fX * fX + fY * fY);
	fDeadZone = M17GetVar(pClientDE, M17_VAR_LOOKDEADZONE, 0.2f, 0.0f, 0.9f);
	if (fMag <= fDeadZone)
		return;

	fCurve = M17GetVar(pClientDE, M17_VAR_LOOKCURVE, 2.0f, 1.0f, 4.0f);
	fSpeed = M17GetVar(pClientDE, M17_VAR_LOOKSPEED, 1.0f, 0.1f, 5.0f);

	fScale = (fMag > 1.0f ? 1.0f : fMag);
	fScale = (fScale - fDeadZone) / (1.0f - fDeadZone);
	fScale = (float)pow(fScale, fCurve) / fMag;

	// Limit a long frame (a load), as CMoveMgr does.
	fFrameTime = pClientDE->GetFrameTime();
	if (fFrameTime < 0.0f) fFrameTime = 0.0f;
	if (fFrameTime > 0.1f) fFrameTime = 0.1f;

	// Across: right is a positive yaw. Up and down: a positive pitch is
	// down, and the stick's Y is positive up. The caller inverts the
	// pitch for MouseInvertY: here that is undone, and JoyInvertY is
	// applied.
	pOffsets[0] += fX * fScale * M17_YAW_RATE * fSpeed * fFrameTime;

	fY = -fY * fScale * M17_PITCH_RATE * fSpeed * fFrameTime;
	if (bMouseInvertY)
		fY = -fY;
	if (bJoyInvertY)
		fY = -fY;

	pOffsets[1] += fY;
}

#endif // M17_PAD_IMPLEMENTATION

#endif // __M17_PAD_H__
