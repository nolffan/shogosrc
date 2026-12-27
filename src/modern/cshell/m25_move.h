// ----------------------------------------------------------------------- //
//
// MODULE  : m25_move.h
//
// PURPOSE : M-25 (docs/MODERN.md): analog movement with the left stick of
//           the controller (M-17).
//
//           The bindings of the engine give only "on" or "off". Thus the
//           stick moved the player with the speed of the keys. Now the
//           client shell reads the stick itself, and CMoveMgr moves the
//           player in the direction of the stick, with the speed of the
//           keys times the travel of the stick.
//
//           * The bindings stay, and they tell which half of an axis of
//             the left stick is which movement command (M25_Refresh).
//             A half with a different command (Joystick menu, "joy look")
//             is not analog: it operates as before.
//           * The server gets the commands and the position, as in
//             retail. The commands select the animations. Thus the
//             player moves only while the binding gives a command.
//             M25_Refresh puts the start of the range of each movement
//             half at the dead zone (retail's menu: 32 percent).
//           * PadMoveDeadZone (default 0.2, 0 to 0.9) is a radial dead
//             zone. The speed starts at 0 there.
//           * In the modern engine, IsCommandOn gives two bits: a key or
//             a button has the command on (M25_CMD_KEY), or an axis of
//             the pad has it on (M25_CMD_STICK) (input.cpp). Thus a key
//             always has its full effect.
//
//           With the environment variable LITHTECH_MOVELOG set (any
//           value), the game writes move.log: for each frame the time,
//           the position, the speed, the travel of the stick (-1: a key
//           moves the player) and the animation of the player.
//           build/movelog.py reads it.
//
//           RiotSettings.cpp holds the code (M17_PAD_IMPLEMENTATION), as
//           for m17_pad.h.
//
//           Modern build only (SHOGOSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#ifndef __M25_MOVE_H__
#define __M25_MOVE_H__

// The console variable.
#define M25_VAR_MOVEDEADZONE	"PadMoveDeadZone"	// default 0.2 (0..0.9)

// The bits of IsCommandOn in the modern engine (input.cpp).
#define M25_CMD_KEY				1
#define M25_CMD_STICK			2

// Below this part of the speed the player walks (the animation), above
// the second one it runs. The walk of the keys is about half of the run.
#define M25_WALK_BELOW			0.5f
#define M25_RUN_ABOVE			0.6f

// CMoveMgr: no limit from the stick.
#define M25_NO_LIMIT			1000000.0f

// Reads the bindings of the left stick, and sets their ranges to the dead
// zone. Called when the play starts or continues.
void M25_Refresh(CClientDE* pClientDE);

// The movement of the stick in this frame: forward and right, a vector of
// length 0 to 1. The return value has a bit (1 << command) for each
// movement command that only the stick has on: the caller does not use
// these commands as keys. 0: the stick does not move the player.
DDWORD M25_StickMove(CClientDE* pClientDE, float* pfForward, float* pfRight);

// move.log.
void M25_LogMove(CClientDE* pClientDE, DVector* pPos, DVector* pVel, float fStick);

#ifdef M17_PAD_IMPLEMENTATION

#include "RiotCommandIDs.h"

namespace
{
	// The movement command of each half of the axes of the left stick:
	// [0] X, [1] Y (down is positive); [0] negative, [1] positive. -1: no
	// movement command.
	int g_nM25Command[2][2] = { { -1, -1 }, { -1, -1 } };

	const char* const c_M25Axis[2] = { "Left Stick X", "Left Stick Y" };

	bool M25IsMovement(int nCommand)
	{
		return nCommand == COMMAND_ID_FORWARD || nCommand == COMMAND_ID_REVERSE ||
			   nCommand == COMMAND_ID_STRAFE_LEFT || nCommand == COMMAND_ID_STRAFE_RIGHT;
	}

	float M25DeadZone(CClientDE* pClientDE)
	{
		return M17GetVar(pClientDE, M25_VAR_MOVEDEADZONE, 0.2f, 0.0f, 0.9f);
	}
}

void M25_Refresh(CClientDE* pClientDE)
{
	DeviceBinding* pBindings;
	DeviceBinding* pBinding;
	GameAction*    pAction;
	GameAction     half[2][2];
	bool           bBind[2];
	char           szCmd[256];
	long           nStart;
	int            i, j;

	bBind[0] = bBind[1] = false;
	memset(half, 0, sizeof(half));
	for (i = 0; i < 2; i++)
		g_nM25Command[i][0] = g_nM25Command[i][1] = -1;

	// The start of the range, in the units of ##gamepad (-1000..1000).
	nStart = (long)(M25DeadZone(pClientDE) * 1000.0f + 0.5f);
	if (nStart < 20) nStart = 20;

	pBindings = pClientDE->GetDeviceBindings(DEVICETYPE_JOYSTICK);
	for (pBinding = pBindings; pBinding; pBinding = pBinding->pNext)
	{
		if (stricmp(pBinding->strDeviceName, M17_PAD_DEVICE) != 0)
			continue;

		for (i = 0; i < 2; i++)
		{
			int  nActions = 0;
			bool bChange = false;

			if (stricmp(pBinding->strTriggerName, c_M25Axis[i]) != 0)
				continue;

			for (pAction = pBinding->pActionHead; pAction; pAction = pAction->pNext)
			{
				nActions++;

				// One side of the axis?
				if (pAction->nActionCode < 0)
					continue;
				if (pAction->nRangeLow < 0.0f && pAction->nRangeHigh < 0.0f)
					j = 0;
				else if (pAction->nRangeLow > 0.0f && pAction->nRangeHigh > 0.0f)
					j = 1;
				else
					continue;

				half[i][j] = *pAction;
				if (!M25IsMovement(pAction->nActionCode))
					continue;

				g_nM25Command[i][j] = pAction->nActionCode;

				if (j == 0 && pAction->nRangeHigh != (float)-nStart)
				{
					half[i][j].nRangeHigh = (float)-nStart;
					bChange = true;
				}
				if (j == 1 && pAction->nRangeLow != (float)nStart)
				{
					half[i][j].nRangeLow = (float)nStart;
					bChange = true;
				}
			}

			// Only the usual form (one command for each side) is bound again.
			if (bChange && nActions == (half[i][0].strActionName[0] ? 1 : 0) + (half[i][1].strActionName[0] ? 1 : 0))
				bBind[i] = true;
		}
	}
	if (pBindings)
		pClientDE->FreeDeviceBindings(pBindings);

	// The player's own configuration (joystick.cfg) stays as it is.
	if (M17GetVar(pClientDE, "JoystickMenuDisabled", 0.0f, 0.0f, 1.0f) == 1.0f)
		return;

	for (i = 0; i < 2; i++)
	{
		if (!bBind[i])
			continue;

		sprintf(szCmd, "rangebind \"%s\" \"%s\" 0 0 \"\"", M17_PAD_DEVICE, c_M25Axis[i]);
		pClientDE->RunConsoleString(szCmd);

		sprintf(szCmd, "rangebind \"%s\" \"%s\"", M17_PAD_DEVICE, c_M25Axis[i]);
		for (j = 0; j < 2; j++)
		{
			if (half[i][j].strActionName[0])
			{
				sprintf(szCmd + strlen(szCmd), " %ld %ld \"%s\"", (long)half[i][j].nRangeLow,
						(long)half[i][j].nRangeHigh, half[i][j].strActionName);
			}
		}
		pClientDE->RunConsoleString(szCmd);
	}
}

DDWORD M25_StickMove(CClientDE* pClientDE, float* pfForward, float* pfRight)
{
	float  fAxis[2], fMag, fDeadZone, fScale, fValue;
	DDWORD dwCommands = 0;
	int    i, nCommand;

	*pfForward = *pfRight = 0.0f;

	if (!g_bM17Pad || !pClientDE)
		return 0;

	// As ##gamepad gives them: Y down is positive.
	fAxis[0] = (float)g_M17Pad.sThumbLX / 32767.0f;
	fAxis[1] = -(float)g_M17Pad.sThumbLY / 32767.0f;

	// An axis that does not move the player on this side does not count
	// for the dead zone.
	for (i = 0; i < 2; i++)
	{
		nCommand = g_nM25Command[i][fAxis[i] > 0.0f ? 1 : 0];
		if (nCommand < 0)
		{
			fAxis[i] = 0.0f;
			continue;
		}

		if (pClientDE->IsCommandOn(nCommand) == M25_CMD_STICK)
			dwCommands |= 1 << nCommand;
	}

	// No command: the stick is in the middle, or the input is off (a menu,
	// a cutscene).
	if (!dwCommands)
		return 0;

	fMag = (float)sqrt(fAxis[0] * fAxis[0] + fAxis[1] * fAxis[1]);
	fDeadZone = M25DeadZone(pClientDE);
	if (fMag <= fDeadZone)
		return dwCommands;

	fScale = (fMag > 1.0f ? 1.0f : fMag);
	fScale = (fScale - fDeadZone) / (1.0f - fDeadZone) / fMag;

	for (i = 0; i < 2; i++)
	{
		if (fAxis[i] == 0.0f)
			continue;

		fValue = (float)fabs(fAxis[i]) * fScale;
		switch (g_nM25Command[i][fAxis[i] > 0.0f ? 1 : 0])
		{
			case COMMAND_ID_FORWARD:		*pfForward += fValue;	break;
			case COMMAND_ID_REVERSE:		*pfForward -= fValue;	break;
			case COMMAND_ID_STRAFE_RIGHT:	*pfRight   += fValue;	break;
			case COMMAND_ID_STRAFE_LEFT:	*pfRight   -= fValue;	break;
		}
	}

	// The same command on both axes can give more than 1.
	fMag = (float)sqrt(*pfForward * *pfForward + *pfRight * *pfRight);
	if (fMag > 1.0f)
	{
		*pfForward /= fMag;
		*pfRight   /= fMag;
	}

	return dwCommands;
}

void M25_LogMove(CClientDE* pClientDE, DVector* pPos, DVector* pVel, float fStick)
{
	static int   s_nLog = -1;
	static FILE* s_pFile = NULL;
	HLOCALOBJ    hObj;

	if (s_nLog < 0)
	{
		s_nLog = getenv("LITHTECH_MOVELOG") ? 1 : 0;
		if (s_nLog)
			s_pFile = fopen("move.log", "w");
	}

	if (!s_pFile)
		return;

	hObj = pClientDE->GetClientObject();
	fprintf(s_pFile, "%.4f %.5f %.2f %.2f %.2f %.1f %.3f %d\n", pClientDE->GetTime(), pClientDE->GetFrameTime(),
			pPos->x, pPos->y, pPos->z, (float)sqrt(pVel->x * pVel->x + pVel->z * pVel->z), fStick,
			hObj ? (int)pClientDE->GetModelAnimation(hObj) : -1);
	fflush(s_pFile);
}

#endif // M17_PAD_IMPLEMENTATION

#endif // __M25_MOVE_H__
