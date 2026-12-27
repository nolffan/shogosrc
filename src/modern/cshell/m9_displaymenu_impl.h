// ----------------------------------------------------------------------- //
//
// MODULE  : m9_displaymenu_impl.h
//
// PURPOSE : The functions of CM9DisplayMenu (m9_displaymenu.h). Only
//           OptionsMenu.cpp includes this file.
//
//           Modern build only (SHOGOSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#ifndef __M9_DISPLAYMENU_IMPL_H__
#define __M9_DISPLAYMENU_IMPL_H__

#include <stdio.h>
#include <stdlib.h>
#include "m9_displaymenu.h"
#include "m9_widescreen.h"
#include "TextHelper.h"
#include "RiotMenu.h"
#include "RiotClientShell.h"

#define M9_THIS_MENU_SPACING	4

// The value index of the window mode: 0 full screen, 1 window,
// 2 borderless window ("windowed" and "WindowMode", M-6).
#define M9_SETTING_WINDOW		0
#define M9_SETTING_GAMMA		10

static void M9_AddSetting (M9_SETTING* pSetting, char* pLabel, char* pVar, int nDefault, DBOOL bResetRenderer)
{
	pSetting->pLabel = pLabel;
	pSetting->pVar = pVar;
	pSetting->nValues = 0;
	pSetting->nDefault = nDefault;
	pSetting->bResetRenderer = bResetRenderer;
	pSetting->nUnit = 1;
}

static void M9_AddValue (M9_SETTING* pSetting, int nValue, char* pName)
{
	if (pSetting->nValues >= M9_MAX_VALUES) return;

	pSetting->aValues[pSetting->nValues] = nValue;
	pSetting->aNames[pSetting->nValues] = pName;
	pSetting->nValues++;
}

CM9DisplayMenu::CM9DisplayMenu() : CBaseMenu()
{
	m_nSecondColumn = 0;
	m_nSettings = 0;
	memset (m_Settings, 0, sizeof (m_Settings));
}

DBOOL CM9DisplayMenu::Init (CClientDE* pClientDE, CRiotMenu* pRiotMenu, CBaseMenu* pParent, int nScreenWidth, int nScreenHeight)
{
	m_nSecondColumn = 190;
	MakeSettings();

	return CBaseMenu::Init (pClientDE, pRiotMenu, pParent, nScreenWidth, nScreenHeight);
}

void CM9DisplayMenu::MakeSettings()
{
	M9_SETTING* pSetting;

	// M-6: the kind of window.
	pSetting = &m_Settings[M9_SETTING_WINDOW];
	M9_AddSetting (pSetting, "window mode", DNULL, 0, DTRUE);
	M9_AddValue (pSetting, 0, "full screen");
	M9_AddValue (pSetting, 1, "window");
	M9_AddValue (pSetting, 2, "borderless window");

	// M-11: the field of view of the player at 4:3.
	pSetting = &m_Settings[1];
	M9_AddSetting (pSetting, "field of view", "FieldOfView", 90, DFALSE);
	M9_AddValue (pSetting, 75, "75");
	M9_AddValue (pSetting, 80, "80");
	M9_AddValue (pSetting, 85, "85");
	M9_AddValue (pSetting, 90, "90");
	M9_AddValue (pSetting, 95, "95");
	M9_AddValue (pSetting, 100, "100");
	M9_AddValue (pSetting, 105, "105");
	M9_AddValue (pSetting, 110, "110");
	M9_AddValue (pSetting, 115, "115");
	M9_AddValue (pSetting, 120, "120");

	// M-12: cinematics.
	pSetting = &m_Settings[2];
	M9_AddSetting (pSetting, "cinematics", "RestrictCinematicsTo4x3", 0, DFALSE);
	M9_AddValue (pSetting, 0, "widescreen");
	M9_AddValue (pSetting, 1, "4:3");

	// M-8: texture filters.
	pSetting = &m_Settings[3];
	M9_AddSetting (pSetting, "anisotropic filter", "Anisotropic", 0, DFALSE);
	M9_AddValue (pSetting, 0, "off");
	M9_AddValue (pSetting, 2, "2x");
	M9_AddValue (pSetting, 4, "4x");
	M9_AddValue (pSetting, 8, "8x");
	M9_AddValue (pSetting, 16, "16x");

	pSetting = &m_Settings[4];
	M9_AddSetting (pSetting, "trilinear filter", "Trilinear", 0, DFALSE);
	M9_AddValue (pSetting, 0, "off");
	M9_AddValue (pSetting, 1, "on");

	// M-10: the frame rate limit (0: no limit).
	pSetting = &m_Settings[5];
	M9_AddSetting (pSetting, "frame rate limit", "FramerateLimit", 240, DFALSE);
	M9_AddValue (pSetting, 0, "none");
	M9_AddValue (pSetting, 60, "60");
	M9_AddValue (pSetting, 120, "120");
	M9_AddValue (pSetting, 144, "144");
	M9_AddValue (pSetting, 240, "240");

	// M-20: vertical sync (full screen). Off: the frame rate is not held
	// to the refresh rate of the display.
	pSetting = &m_Settings[6];
	M9_AddSetting (pSetting, "vertical sync", "VSync", 0, DFALSE);
	M9_AddValue (pSetting, 0, "off");
	M9_AddValue (pSetting, 1, "on");

	// M-22: the size of the HUD and of the menus. 0 is automatic (the
	// height of the screen / 480), 1 the retail size; the values are
	// tenths of the variable.
	pSetting = &m_Settings[7];
	M9_AddSetting (pSetting, "HUD scale", "HUDScale", 0, DFALSE);
	pSetting->nUnit = 10;
	M9_AddValue (pSetting, 0, "auto");
	M9_AddValue (pSetting, 10, "1 (retail)");
	M9_AddValue (pSetting, 15, "1.5");
	M9_AddValue (pSetting, 20, "2");
	M9_AddValue (pSetting, 25, "2.5");
	M9_AddValue (pSetting, 30, "3");
	M9_AddValue (pSetting, 40, "4");

	pSetting = &m_Settings[8];
	M9_AddSetting (pSetting, "menu scale", "MenuScale", 0, DFALSE);
	pSetting->nUnit = 10;
	M9_AddValue (pSetting, 0, "auto");
	M9_AddValue (pSetting, 10, "1 (retail)");
	M9_AddValue (pSetting, 15, "1.5");
	M9_AddValue (pSetting, 20, "2");
	M9_AddValue (pSetting, 25, "2.5");
	M9_AddValue (pSetting, 30, "3");
	M9_AddValue (pSetting, 40, "4");

	// M-21: multisample antialiasing (d3d9.ren). The renderer reads it
	// when it starts: a change starts it again.
	pSetting = &m_Settings[9];
	M9_AddSetting (pSetting, "antialiasing", "Antialiasing", 0, DTRUE);
	M9_AddValue (pSetting, 0, "off");
	M9_AddValue (pSetting, 2, "2x");
	M9_AddValue (pSetting, 4, "4x");
	M9_AddValue (pSetting, 8, "8x");

	// M-26: the gamma of d3d9.ren. 100 is no change (retail).
	pSetting = &m_Settings[M9_SETTING_GAMMA];
	M9_AddSetting (pSetting, "gamma", "Gamma", 100, DFALSE);
	M9_AddValue (pSetting, 60, "60");
	M9_AddValue (pSetting, 80, "80");
	M9_AddValue (pSetting, 90, "90");
	M9_AddValue (pSetting, 100, "100 (normal)");
	M9_AddValue (pSetting, 110, "110");
	M9_AddValue (pSetting, 120, "120");
	M9_AddValue (pSetting, 130, "130");
	M9_AddValue (pSetting, 140, "140");
	M9_AddValue (pSetting, 160, "160");
	M9_AddValue (pSetting, 180, "180");
	M9_AddValue (pSetting, 200, "200");
	M9_AddValue (pSetting, 250, "250");

	m_nSettings = 11;
}

int CM9DisplayMenu::GetValueIndex (int nSetting)
{
	M9_SETTING* pSetting = &m_Settings[nSetting];
	int nValue = pSetting->nDefault;

	if (!pSetting->pVar)	// M9_SETTING_WINDOW
	{
		nValue = 0;
		if ((int)M9_GetConsoleFloat (m_pClientDE, "windowed", 0.0f) == 1)
		{
			nValue = ((int)M9_GetConsoleFloat (m_pClientDE, "WindowMode", 1.0f) == 2) ? 2 : 1;
		}
	}
	else if (pSetting->nUnit > 1)
	{
		float fValue = M9_GetConsoleFloat (m_pClientDE, pSetting->pVar, (float)pSetting->nDefault / (float)pSetting->nUnit);
		nValue = (int)(fValue * (float)pSetting->nUnit + 0.5f);
	}
	else
	{
		float fValue = M9_GetConsoleFloat (m_pClientDE, pSetting->pVar, (float)pSetting->nDefault);
		// The renderer reads a gamma below 10 as a factor (retail's
		// autoexec.cfg has 1.0).
		if (nSetting == M9_SETTING_GAMMA && fValue < 10.0f) fValue = fValue > 0.0f ? fValue * 100.0f : 100.0f;
		nValue = (int)fValue;
	}

	// The value in the list, or the nearest one below it.
	int nIndex = 0;
	for (int i = 0; i < pSetting->nValues; i++)
	{
		if (pSetting->aValues[i] <= nValue) nIndex = i;
	}

	return nIndex;
}

void CM9DisplayMenu::SetValueIndex (int nSetting, int nIndex)
{
	M9_SETTING* pSetting = &m_Settings[nSetting];
	int nValue = pSetting->aValues[nIndex];
	char str[128];

	if (!pSetting->pVar)	// M9_SETTING_WINDOW
	{
		sprintf (str, "+windowed %d", nValue ? 1 : 0);
		m_pClientDE->RunConsoleString (str);
		sprintf (str, "+WindowMode %d", nValue == 2 ? 2 : 1);
		m_pClientDE->RunConsoleString (str);
	}
	else if (pSetting->nUnit > 1)
	{
		sprintf (str, "+%s %g", pSetting->pVar, (double)nValue / (double)pSetting->nUnit);
		m_pClientDE->RunConsoleString (str);
	}
	else
	{
		sprintf (str, "+%s %d", pSetting->pVar, nValue);
		m_pClientDE->RunConsoleString (str);
	}

	if (pSetting->bResetRenderer && m_pRiotMenu)
	{
		// The renderer reads the setting when it starts: start it again
		// in the same mode.
		CRiotClientShell* pClientShell = m_pRiotMenu->GetClientShell();
		RMode mode;
		memset (&mode, 0, sizeof (RMode));
		if (pClientShell && m_pClientDE->GetRenderMode (&mode) == DE_OK)
		{
			pClientShell->m_bSwitchingModes = DTRUE;
			m_pClientDE->SetRenderMode (&mode);
			pClientShell->m_bSwitchingModes = DFALSE;
		}
	}
}

void CM9DisplayMenu::MakeValueSurfaces (int nSetting)
{
	if (!m_pClientDE || !m_pRiotMenu) return;

	GENERIC_ITEM* pItem = &m_Values[nSetting];
	if (pItem->hMenuItem) m_pClientDE->DeleteSurface (pItem->hMenuItem);
	if (pItem->hMenuItemSelected) m_pClientDE->DeleteSurface (pItem->hMenuItemSelected);
	pItem->hMenuItem = DNULL;
	pItem->hMenuItemSelected = DNULL;
	if (!m_Settings[nSetting].nValues) return;

	CBitmapFont* pFontNormal = m_pRiotMenu->GetFont12n();
	CBitmapFont* pFontSelected = m_pRiotMenu->GetFont12s();
	if (m_szScreen.cy < 400)
	{
		pFontNormal = m_pRiotMenu->GetFont08n();
		pFontSelected = m_pRiotMenu->GetFont08s();
	}

	char* pName = m_Settings[nSetting].aNames[GetValueIndex (nSetting)];
	pItem->hMenuItem = CTextHelper::CreateSurfaceFromString (m_pClientDE, pFontNormal, pName);
	pItem->hMenuItemSelected = CTextHelper::CreateSurfaceFromString (m_pClientDE, pFontSelected, pName);
}

void CM9DisplayMenu::Change (int nDelta)
{
	if (!m_pClientDE || m_nSelection < 0 || m_nSelection >= m_nSettings) return;

	M9_SETTING* pSetting = &m_Settings[m_nSelection];
	if (!pSetting->nValues) return;

	int nIndex = GetValueIndex (m_nSelection) + nDelta;
	if (nIndex < 0) nIndex = pSetting->nValues - 1;
	if (nIndex >= pSetting->nValues) nIndex = 0;

	SetValueIndex (m_nSelection, nIndex);
	MakeValueSurfaces (m_nSelection);
}

void CM9DisplayMenu::Left()
{
	Change (-1);
	CBaseMenu::Left();
}

void CM9DisplayMenu::Right()
{
	Change (1);
	CBaseMenu::Right();
}

void CM9DisplayMenu::Return()
{
	if (!m_pRiotMenu) return;

	if (m_nSelection == m_nSettings)
	{
		m_pRiotMenu->SetCurrentMenu (m_pParent);
		CBaseMenu::Return();
		return;
	}

	if (m_nSelection >= 0 && m_nSelection < m_nSettings && !m_Settings[m_nSelection].nValues)
		Action (m_nSelection);
	else
		Change (1);
	CBaseMenu::Return();
}

void CM9DisplayMenu::Draw (HSURFACE hScreen, int nScreenWidth, int nScreenHeight, int nTextOffset)
{
	CBaseMenu::Draw (hScreen, nScreenWidth, nScreenHeight, nTextOffset);

	if (!m_pClientDE) return;

	int y = m_nMenuY + m_szMenuTitle.cy + m_nMenuTitleSpacing;
	for (int i = 0; i < m_nSettings; i++)
	{
		HSURFACE hValue = (i == m_nSelection) ? m_Values[i].hMenuItemSelected : m_Values[i].hMenuItem;
		if (hValue)
		{
			m_pClientDE->DrawSurfaceToSurfaceTransparent (hScreen, hValue, DNULL, m_nMenuX + m_nSecondColumn, y, DNULL);
		}
		y += m_GenericItem[i].szMenuItem.cy + m_nMenuSpacing;
	}
}

DBOOL CM9DisplayMenu::LoadSurfaces()
{
	if (!m_pClientDE || !m_pRiotMenu) return DFALSE;

	CBitmapFont* pFontNormal = m_pRiotMenu->GetFont12n();
	CBitmapFont* pFontSelected = m_pRiotMenu->GetFont12s();
	if (m_szScreen.cy < 400)
	{
		pFontNormal = m_pRiotMenu->GetFont08n();
		pFontSelected = m_pRiotMenu->GetFont08s();
	}

	int i;
	for (i = 0; i < m_nSettings; i++)
	{
		m_GenericItem[i].hMenuItem = CTextHelper::CreateSurfaceFromString (m_pClientDE, pFontNormal, m_Settings[i].pLabel);
		m_GenericItem[i].hMenuItemSelected = CTextHelper::CreateSurfaceFromString (m_pClientDE, pFontSelected, m_Settings[i].pLabel);
		MakeValueSurfaces (i);
	}

	m_GenericItem[m_nSettings].hMenuItem = CTextHelper::CreateSurfaceFromString (m_pClientDE, pFontNormal, IDS_BACK);
	m_GenericItem[m_nSettings].hMenuItemSelected = CTextHelper::CreateSurfaceFromString (m_pClientDE, pFontSelected, IDS_BACK);

	m_hMenuTitle = CTextHelper::CreateSurfaceFromString (m_pClientDE, m_pRiotMenu->GetFont12n(), GetTitle());
	if (m_hMenuTitle) m_pClientDE->GetSurfaceDims (m_hMenuTitle, &m_szMenuTitle.cx, &m_szMenuTitle.cy);

	for (i = 0; i <= m_nSettings; i++)
	{
		if (!m_GenericItem[i].hMenuItem || !m_GenericItem[i].hMenuItemSelected ||
			(i < m_nSettings && m_Settings[i].nValues && (!m_Values[i].hMenuItem || !m_Values[i].hMenuItemSelected)))
		{
			UnloadSurfaces();
			return DFALSE;
		}

		m_pClientDE->GetSurfaceDims (m_GenericItem[i].hMenuItem, &m_GenericItem[i].szMenuItem.cx, &m_GenericItem[i].szMenuItem.cy);
	}

	return CBaseMenu::LoadSurfaces();
}

void CM9DisplayMenu::UnloadSurfaces()
{
	if (!m_pClientDE) return;

	for (int i = 0; i < MAX_GENERIC_ITEMS; i++)
	{
		if (m_GenericItem[i].hMenuItem) m_pClientDE->DeleteSurface (m_GenericItem[i].hMenuItem);
		if (m_GenericItem[i].hMenuItemSelected) m_pClientDE->DeleteSurface (m_GenericItem[i].hMenuItemSelected);
		m_GenericItem[i].hMenuItem = DNULL;
		m_GenericItem[i].hMenuItemSelected = DNULL;
		m_GenericItem[i].szMenuItem.cx = m_GenericItem[i].szMenuItem.cy = 0;

		if (i < M9_MAX_SETTINGS)
		{
			if (m_Values[i].hMenuItem) m_pClientDE->DeleteSurface (m_Values[i].hMenuItem);
			if (m_Values[i].hMenuItemSelected) m_pClientDE->DeleteSurface (m_Values[i].hMenuItemSelected);
			m_Values[i].hMenuItem = DNULL;
			m_Values[i].hMenuItemSelected = DNULL;
		}
	}

	if (m_hMenuTitle) m_pClientDE->DeleteSurface (m_hMenuTitle);
	m_hMenuTitle = DNULL;

	CBaseMenu::UnloadSurfaces();
}

void CM9DisplayMenu::PostCalculateMenuDims()
{
	if (!m_pClientDE) return;

	// The width of the two columns.
	int nMenuMaxWidth = 0;
	for (int i = 0; i < m_nSettings; i++)
	{
		DDWORD nWidth = 0, nHeight = 0;
		if (m_Values[i].hMenuItem) m_pClientDE->GetSurfaceDims (m_Values[i].hMenuItem, &nWidth, &nHeight);
		if (m_nSecondColumn + (int)nWidth > nMenuMaxWidth) nMenuMaxWidth = m_nSecondColumn + (int)nWidth;
	}

	m_nMenuX = GetMenuAreaLeft() + ((int)m_szMenuArea.cx - nMenuMaxWidth) / 2;
	m_nMenuSpacing = M9_THIS_MENU_SPACING;
}

#endif // __M9_DISPLAYMENU_IMPL_H__
