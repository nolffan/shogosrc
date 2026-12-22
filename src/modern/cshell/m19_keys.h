// ----------------------------------------------------------------------- //
//
// MODULE  : m19_keys.h
//
// PURPOSE : M-19 (docs/MODERN.md): the default keys and mouse buttons of
//           the modern build (W, A, S, D).
//
//           Retail binds the keyboard from autoexec.cfg (at the first
//           start, a copy of defaults.cfg) and from defkeybd.cfg (the
//           Keyboard menu's "restore defaults"). These files come from
//           the disc: the arrow keys move and turn. The modern build
//           does not change them. The client shell sets its own defaults:
//
//           * M19Keys_DefaultBindings: one time, when the console
//             variable KeyLayout is not 1. It removes all of the bindings
//             of the keyboard, binds the keys of c_M19Keys, and binds the
//             mouse buttons and the wheel (c_M19Mouse). Then KeyLayout is
//             1 (autoexec.cfg keeps it), thus the changes of the player
//             stay. "KeyLayout 0" in the console gives the defaults again
//             at the next start; so does the launcher's "restore
//             defaults" (defaults.cfg has no KeyLayout).
//           * M19Keys_BindKeyboard: the keys of c_M19Keys alone. The
//             Keyboard menu's "restore defaults" calls it in place of
//             reading defkeybd.cfg.
//
//           The keys are DirectInput scan codes ("##17"), thus they are
//           positions on the keyboard, not letters: on an AZERTY keyboard,
//           Z Q S D move.
//
//           RiotSettings.cpp defines M19_KEYS_IMPLEMENTATION before it
//           includes this file, and so holds the code. RiotMenu.cpp and
//           KeyboardMenu.cpp include it for the declarations.
//
//           Modern build only (SHOGOSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#ifndef __M19_KEYS_H__
#define __M19_KEYS_H__

// The console variable: 1 when the defaults are set.
#define M19_VAR_LAYOUT			"KeyLayout"

void M19Keys_DefaultBindings(CClientDE* pClientDE);
void M19Keys_ClearKeyboard(CClientDE* pClientDE);
void M19Keys_BindKeyboard(CClientDE* pClientDE);

#ifdef M19_KEYS_IMPLEMENTATION

namespace
{
	// The keys. One key for each action of the Keyboard menu: the menu
	// shows one key for an action, and the order of two keys of one
	// action changes each time autoexec.cfg is saved and read. Only
	// ScreenShot (not in the menu) has two keys.
	const char* const c_M19Keys[] =
	{
		// Movement: W, S, A, D (retail: the arrow keys, ",", ".").
		"rangebind \"##keyboard\" \"##17\" 0 0 \"Forward\"",			// W
		"rangebind \"##keyboard\" \"##31\" 0 0 \"Backward\"",			// S (retail: TractorBeam)
		"rangebind \"##keyboard\" \"##30\" 0 0 \"StrafeLeft\"",		// A
		"rangebind \"##keyboard\" \"##32\" 0 0 \"StrafeRight\"",		// D
		"rangebind \"##keyboard\" \"##203\" 0 0 \"Left\"",				// Left arrow (retail)
		"rangebind \"##keyboard\" \"##205\" 0 0 \"Right\"",			// Right arrow (retail)
		"rangebind \"##keyboard\" \"##56\" 0 0 \"Strafe\"",			// Left Alt (retail)
		"rangebind \"##keyboard\" \"##42\" 0 0 \"Speed\"",				// Left Shift (retail)
		"rangebind \"##keyboard\" \"##58\" 0 0 \"RunLock\"",			// Caps Lock (retail)
		"rangebind \"##keyboard\" \"##57\" 0 0 \"Jump\"",				// Space (retail)
		"rangebind \"##keyboard\" \"##44\" 0 0 \"DoubleJump\"",		// Z (retail)
		"rangebind \"##keyboard\" \"##46\" 0 0 \"Duck\"",				// C (retail)
		"rangebind \"##keyboard\" \"##14\" 0 0 \"TurnAround\"",		// Backspace (retail)
		"rangebind \"##keyboard\" \"##201\" 0 0 \"LookUp\"",			// Page Up (retail)
		"rangebind \"##keyboard\" \"##209\" 0 0 \"LookDown\"",			// Page Down (retail)
		"rangebind \"##keyboard\" \"##207\" 0 0 \"CenterView\"",		// End (retail)

		// Fire and the weapons.
		"rangebind \"##keyboard\" \"##29\" 0 0 \"Fire\"",				// Left Ctrl (retail)
		"rangebind \"##keyboard\" \"##18\" 0 0 \"TractorBeam\"",		// E (retail: S)
		"rangebind \"##keyboard\" \"##16\" 0 0 \"NextWeapon\"",		// Q (retail: ])
		"rangebind \"##keyboard\" \"##26\" 0 0 \"PrevWeapon\"",		// [ (retail)
		"rangebind \"##keyboard\" \"##2\" 0 0 \"Weapon_0\"",			// 1 .. 0 (retail)
		"rangebind \"##keyboard\" \"##3\" 0 0 \"Weapon_1\"",
		"rangebind \"##keyboard\" \"##4\" 0 0 \"Weapon_2\"",
		"rangebind \"##keyboard\" \"##5\" 0 0 \"Weapon_3\"",
		"rangebind \"##keyboard\" \"##6\" 0 0 \"Weapon_4\"",
		"rangebind \"##keyboard\" \"##7\" 0 0 \"Weapon_5\"",
		"rangebind \"##keyboard\" \"##8\" 0 0 \"Weapon_6\"",
		"rangebind \"##keyboard\" \"##9\" 0 0 \"Weapon_7\"",
		"rangebind \"##keyboard\" \"##10\" 0 0 \"Weapon_8\"",
		"rangebind \"##keyboard\" \"##11\" 0 0 \"Weapon_9\"",

		// The rest, all as in retail.
		"rangebind \"##keyboard\" \"##47\" 0 0 \"VehicleModeToggle\"",	// V
		"rangebind \"##keyboard\" \"##48\" 0 0 \"ChaseView\"",			// B
		"rangebind \"##keyboard\" \"##53\" 0 0 \"MouseAim\"",			// /
		"rangebind \"##keyboard\" \"##45\" 0 0 \"CursorTog\"",			// X
		"rangebind \"##keyboard\" \"##20\" 0 0 \"SendMessage\"",		// T
		"rangebind \"##keyboard\" \"##15\" 0 0 \"FragCount\"",			// Tab
		"rangebind \"##keyboard\" \"##23\" 0 0 \"ShowOrdinance\"",		// I
		"rangebind \"##keyboard\" \"##24\" 0 0 \"InterfaceToggle\"",	// O
		"rangebind \"##keyboard\" \"##64\" 0 0 \"QuickSave\"",			// F6
		"rangebind \"##keyboard\" \"##65\" 0 0 \"QuickLoad\"",			// F7
		"rangebind \"##keyboard\" \"##66\" 0 0 \"ScreenShot\"",		// F8 (defkeybd.cfg)
		"rangebind \"##keyboard\" \"##183\" 0 0 \"ScreenShot\"",		// Print Screen (defaults.cfg)
		"rangebind \"##keyboard\" \"##12\" 0 0 \"DecScreenRect\"",		// -
		"rangebind \"##keyboard\" \"##13\" 0 0 \"IncScreenRect\"",		// =
		NULL
	};

	// The mouse buttons and the wheel. The axes stay as the game sets
	// them (CRiotMenu::InitControls). Retail: the left button fires, the
	// right button moves forward, the middle button is Strafe. The wheel
	// gives about 120 for each step, down is negative (DirectInput); the
	// engine spreads it over InputRate, thus a step is one command.
	const char* const c_M19Mouse[] =
	{
		"rangebind \"##mouse\" \"##button 0\" 0 0 \"Fire\"",
		"rangebind \"##mouse\" \"##button 1\" 0 0 \"DoubleJump\"",
		"rangebind \"##mouse\" \"##button 2\" 0 0 \"TractorBeam\"",
		"rangebind \"##mouse\" \"##z-axis\" -1000000 -1 \"NextWeapon\" 1 1000000 \"PrevWeapon\"",
		NULL
	};

	void M19Run(CClientDE* pClientDE, const char* const* ppCommands)
	{
		for (; *ppCommands; ppCommands++)
			pClientDE->RunConsoleString((char*)*ppCommands);
	}
}

void M19Keys_ClearKeyboard(CClientDE* pClientDE)
{
	DeviceBinding* pBindings;
	DeviceBinding* ptr;
	char szCmd[256];

	if (!pClientDE)
		return;

	pBindings = pClientDE->GetDeviceBindings(DEVICETYPE_KEYBOARD);
	if (!pBindings)
		return;

	for (ptr = pBindings; ptr; ptr = ptr->pNext)
	{
		sprintf(szCmd, "rangebind \"%s\" \"%s\" 0 0 \"\"", ptr->strDeviceName, ptr->strTriggerName);
		pClientDE->RunConsoleString(szCmd);
	}

	pClientDE->FreeDeviceBindings(pBindings);
}

void M19Keys_BindKeyboard(CClientDE* pClientDE)
{
	if (pClientDE)
		M19Run(pClientDE, c_M19Keys);
}

void M19Keys_DefaultBindings(CClientDE* pClientDE)
{
	HCONSOLEVAR hVar;
	char szCmd[64];

	if (!pClientDE)
		return;

	hVar = pClientDE->GetConsoleVar((char*)M19_VAR_LAYOUT);
	if (hVar && pClientDE->GetVarValueFloat(hVar) == 1.0f)
		return;

	M19Keys_ClearKeyboard(pClientDE);
	M19Run(pClientDE, c_M19Keys);
	M19Run(pClientDE, c_M19Mouse);

	// "+": the engine writes the variable to autoexec.cfg.
	sprintf(szCmd, "\"+%s\" \"1\"", M19_VAR_LAYOUT);
	pClientDE->RunConsoleString(szCmd);
}

#endif // M19_KEYS_IMPLEMENTATION

#endif // __M19_KEYS_H__
