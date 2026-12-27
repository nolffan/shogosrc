// ----------------------------------------------------------------------- //
//
// MODULE  : m27_padmenu_impl.h
//
// PURPOSE : The functions of CM27PadMenu (m27_padmenu.h). Only
//           OptionsMenu.cpp includes this file, after
//           m9_displaymenu_impl.h.
//
//           Modern build only (SHOGOSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#ifndef __M27_PADMENU_IMPL_H__
#define __M27_PADMENU_IMPL_H__

#include "m27_padmenu.h"
#include "m17_pad.h"
#include "m25_move.h"

// The lines of the page.
enum
{
	M27_LOOKSPEED,
	M27_LOOKCURVE,
	M27_LOOKDEADZONE,
	M27_MOVEDEADZONE,
	M27_INVERTLOOK,		// CRiotSettings has the value (JoyInvertY)
	M27_DEFAULTS,		// an action
	M27_LINES
};

static void M27_AddDeadZone (M9_SETTING* pSetting, char* pLabel, char* pVar)
{
	// The values are hundredths of the variable.
	M9_AddSetting (pSetting, pLabel, pVar, 20, DFALSE);
	pSetting->nUnit = 100;
	M9_AddValue (pSetting, 0, "none");
	M9_AddValue (pSetting, 5, "5%");
	M9_AddValue (pSetting, 10, "10%");
	M9_AddValue (pSetting, 15, "15%");
	M9_AddValue (pSetting, 20, "20%");
	M9_AddValue (pSetting, 25, "25%");
	M9_AddValue (pSetting, 30, "30%");
	M9_AddValue (pSetting, 40, "40%");
	M9_AddValue (pSetting, 50, "50%");
}

void CM27PadMenu::MakeSettings()
{
	M9_SETTING* pSetting;

	pSetting = &m_Settings[M27_LOOKSPEED];
	M9_AddSetting (pSetting, "look speed", M17_VAR_LOOKSPEED, 100, DFALSE);
	pSetting->nUnit = 100;
	M9_AddValue (pSetting, 25, "25%");
	M9_AddValue (pSetting, 50, "50%");
	M9_AddValue (pSetting, 75, "75%");
	M9_AddValue (pSetting, 100, "100%");
	M9_AddValue (pSetting, 125, "125%");
	M9_AddValue (pSetting, 150, "150%");
	M9_AddValue (pSetting, 175, "175%");
	M9_AddValue (pSetting, 200, "200%");
	M9_AddValue (pSetting, 250, "250%");
	M9_AddValue (pSetting, 300, "300%");

	pSetting = &m_Settings[M27_LOOKCURVE];
	M9_AddSetting (pSetting, "look curve", M17_VAR_LOOKCURVE, 20, DFALSE);
	pSetting->nUnit = 10;
	M9_AddValue (pSetting, 10, "1 (linear)");
	M9_AddValue (pSetting, 15, "1.5");
	M9_AddValue (pSetting, 20, "2");
	M9_AddValue (pSetting, 25, "2.5");
	M9_AddValue (pSetting, 30, "3");
	M9_AddValue (pSetting, 40, "4");

	M27_AddDeadZone (&m_Settings[M27_LOOKDEADZONE], "look dead zone", M17_VAR_LOOKDEADZONE);
	M27_AddDeadZone (&m_Settings[M27_MOVEDEADZONE], "move dead zone", M25_VAR_MOVEDEADZONE);

	pSetting = &m_Settings[M27_INVERTLOOK];
	M9_AddSetting (pSetting, "invert look", DNULL, 0, DFALSE);
	M9_AddValue (pSetting, 0, "no");
	M9_AddValue (pSetting, 1, "yes");

	M9_AddSetting (&m_Settings[M27_DEFAULTS], "restore defaults", DNULL, 0, DFALSE);

	m_nSettings = M27_LINES;
}

void CM27PadMenu::Reset()
{
	CM9DisplayMenu::Reset();

	// The Joystick menu and the console can change the values too.
	if (!m_GenericItem[0].hMenuItem) return;
	for (int i = 0; i < m_nSettings; i++)
	{
		MakeValueSurfaces (i);
	}
}

int CM27PadMenu::GetValueIndex (int nSetting)
{
	if (nSetting == M27_INVERTLOOK)
	{
		CRiotSettings* pSettings = m_pRiotMenu ? m_pRiotMenu->GetSettings() : DNULL;
		return (pSettings && pSettings->JoyInvertY()) ? 1 : 0;
	}

	return CM9DisplayMenu::GetValueIndex (nSetting);
}

void CM27PadMenu::SetValueIndex (int nSetting, int nIndex)
{
	if (nSetting == M27_INVERTLOOK)
	{
		// The settings are written to autoexec.cfg when the game stops, as
		// for the Joystick menu.
		CRiotSettings* pSettings = m_pRiotMenu ? m_pRiotMenu->GetSettings() : DNULL;
		if (pSettings) pSettings->Control[RS_CTRL_JOYINVERTY].nValue = nIndex ? 1.0f : 0.0f;
		return;
	}

	CM9DisplayMenu::SetValueIndex (nSetting, nIndex);
}

void CM27PadMenu::Action (int nSetting)
{
	if (nSetting != M27_DEFAULTS) return;

	for (int i = 0; i < M27_DEFAULTS; i++)
	{
		for (int j = 0; j < m_Settings[i].nValues; j++)
		{
			if (m_Settings[i].aValues[j] == m_Settings[i].nDefault)
			{
				SetValueIndex (i, j);
				break;
			}
		}
		MakeValueSurfaces (i);
	}
}

#endif // __M27_PADMENU_IMPL_H__
