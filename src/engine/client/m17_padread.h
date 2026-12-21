//------------------------------------------------------------------
//
//	FILE	  : m17_padread.h
//
//	PURPOSE	  : The modern build's controller (shogosrc docs/MODERN.md,
//              M-17): the read of the pad, for the two modules that read
//              it. Client.exe's ##gamepad device (m17_gamepad.h) gives
//              the buttons and the axes to the bindings. The client
//              shell reads the right stick (the look) and the buttons of
//              the menus. Each module includes this file one time and
//              has its own copy of the state.
//
//              The pad is the first connected XInput pad (slots 0..3).
//              A query of an empty slot is slow: while no pad is
//              connected, the slots are examined a maximum of one time
//              each second. XInput comes from the first of
//              xinput1_4.dll, xinput1_3.dll and xinput9_1_0.dll that
//              loads (Wine has all three). The headers of Visual C++ 5
//              are older than XInput, thus its two structures are
//              declared here.
//
//              The test pad: when the environment variable
//              LITHTECH_PADTEST names a file, XInput is not used. The
//              state of the pad is the one line of that file,
//              "<buttons> <lx> <ly> <rx> <ry> <lt> <rt>", in the units of
//              XInput (the wButtons bits of XINPUT_GAMEPAD; the sticks
//              -32768..32767, Y up is positive; the triggers 0..255).
//              The file is read again each 15 ms. No file, or a file
//              that does not read, is "no pad connected". The playtest's
//              `pad` and `tap` commands write it (build/playtest.sh).
//
//              From avp2src's m7_padread.h (its M-7), with the names of
//              this engine. Modern build only (LITHTECH_MODERN in the
//              engine, SHOGOSRC_MODERN in the game).
//
//------------------------------------------------------------------

#ifndef __M17_PADREAD_H__
#define __M17_PADREAD_H__

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// XINPUT_GAMEPAD
struct M17PadState
{
	WORD	wButtons;
	BYTE	bLeftTrigger;
	BYTE	bRightTrigger;
	SHORT	sThumbLX;
	SHORT	sThumbLY;
	SHORT	sThumbRX;
	SHORT	sThumbRY;
};

// The button bits of XINPUT_GAMEPAD, and the trigger threshold of XInput.
enum
{
	M17PAD_DPAD_UP			= 0x0001,
	M17PAD_DPAD_DOWN			= 0x0002,
	M17PAD_DPAD_LEFT			= 0x0004,
	M17PAD_DPAD_RIGHT		= 0x0008,
	M17PAD_START				= 0x0010,
	M17PAD_BACK				= 0x0020,
	M17PAD_LEFT_THUMB		= 0x0040,
	M17PAD_RIGHT_THUMB		= 0x0080,
	M17PAD_LEFT_SHOULDER		= 0x0100,
	M17PAD_RIGHT_SHOULDER	= 0x0200,
	M17PAD_A					= 0x1000,
	M17PAD_B					= 0x2000,
	M17PAD_X					= 0x4000,
	M17PAD_Y					= 0x8000,
	M17PAD_TRIGGER_THRESHOLD	= 30
};

// The name of the environment variable of the test pad.
#define M17PAD_TEST_VARIABLE		"LITHTECH_PADTEST"

namespace
{
	struct M17XInputState				// XINPUT_STATE
	{
		DWORD		dwPacketNumber;
		M17PadState	Gamepad;
	};

	typedef DWORD (WINAPI* M17XInputGetState)(DWORD dwUserIndex, M17XInputState* pState);

	int					g_nM17PadAvailable = -1;	// -1: not decided yet
	M17XInputGetState	g_pM17GetState = NULL;
	int					g_nM17PadSlot = -1;		// the slot that is read, -1: none connected
	DWORD				g_dwM17LastScan = 0;
	bool				g_bM17Scanned = false;

	const char*			g_pM17TestFile = NULL;	// LITHTECH_PADTEST
	bool				g_bM17TestRead = false;
	DWORD				g_dwM17TestRead = 0;
	bool				g_bM17TestPad = false;
	M17PadState			g_M17TestState;

	// Can there be a pad: XInput loads, or the test pad is on. Decided
	// one time.
	bool M17PadRead_Available()
	{
		static const char* const s_Dlls[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
		int i;

		if (g_nM17PadAvailable >= 0)
			return g_nM17PadAvailable != 0;

		g_pM17TestFile = getenv(M17PAD_TEST_VARIABLE);
		if (g_pM17TestFile && !*g_pM17TestFile)
			g_pM17TestFile = NULL;

		if (g_pM17TestFile)
		{
			memset(&g_M17TestState, 0, sizeof(g_M17TestState));
			g_nM17PadAvailable = 1;
			return true;
		}

		for (i = 0; i < 3 && !g_pM17GetState; i++)
		{
			HMODULE hXInput = LoadLibrary(s_Dlls[i]);

			if (hXInput)
			{
				g_pM17GetState = (M17XInputGetState)GetProcAddress(hXInput, "XInputGetState");
				if (!g_pM17GetState)
					FreeLibrary(hXInput);
			}
		}

		g_nM17PadAvailable = g_pM17GetState ? 1 : 0;
		return g_nM17PadAvailable != 0;
	}

	// The file of the test pad, read a maximum of one time each 15 ms.
	bool M17PadRead_Test(M17PadState* pPad)
	{
		DWORD dwNow = GetTickCount();

		if (!g_bM17TestRead || dwNow - g_dwM17TestRead >= 15)
		{
			FILE* pFile = fopen(g_pM17TestFile, "r");
			int   n[7];

			g_bM17TestRead  = true;
			g_dwM17TestRead = dwNow;
			g_bM17TestPad   = false;

			if (pFile)
			{
				if (fscanf(pFile, "%i %i %i %i %i %i %i",
				           &n[0], &n[1], &n[2], &n[3], &n[4], &n[5], &n[6]) == 7)
				{
					g_M17TestState.wButtons      = (WORD)n[0];
					g_M17TestState.sThumbLX      = (SHORT)n[1];
					g_M17TestState.sThumbLY      = (SHORT)n[2];
					g_M17TestState.sThumbRX      = (SHORT)n[3];
					g_M17TestState.sThumbRY      = (SHORT)n[4];
					g_M17TestState.bLeftTrigger  = (BYTE)n[5];
					g_M17TestState.bRightTrigger = (BYTE)n[6];
					g_bM17TestPad = true;
				}

				fclose(pFile);
			}
		}

		*pPad = g_M17TestState;
		return g_bM17TestPad;
	}

	// The state of the pad. False, and all released, when no pad is
	// connected.
	bool M17PadRead_State(M17PadState* pPad)
	{
		M17XInputState state;
		DWORD         dwNow;
		int           i;

		memset(pPad, 0, sizeof(*pPad));

		if (!M17PadRead_Available())
			return false;

		if (g_pM17TestFile)
			return M17PadRead_Test(pPad);

		if (g_nM17PadSlot >= 0)
		{
			if (g_pM17GetState(g_nM17PadSlot, &state) == ERROR_SUCCESS)
			{
				*pPad = state.Gamepad;
				return true;
			}

			g_nM17PadSlot = -1;
		}

		dwNow = GetTickCount();
		if (g_bM17Scanned && dwNow - g_dwM17LastScan < 1000)
			return false;

		g_bM17Scanned   = true;
		g_dwM17LastScan = dwNow;

		for (i = 0; i < 4; i++)
		{
			if (g_pM17GetState(i, &state) == ERROR_SUCCESS)
			{
				g_nM17PadSlot = i;
				*pPad        = state.Gamepad;
				return true;
			}
		}

		return false;
	}
}

#endif // __M17_PADREAD_H__
