// *********************************************************************** //
//
//	MODULE:		DLGCONFIG (.CPP)
//
//	PURPOSE:	The configuration sub-dialogs reachable from the main
//				launcher window - performance/detail, advanced options -
//				plus the persisted command-line settings.
//
// *********************************************************************** //

// Shogo.exe 0x406f70 .. 0x407b30. ParseAutoexec (0x406f70) is the first
// function. In NOLF it is in launcher.cpp; in Shogo its strings are in the
// same string block as the strings of DoDetailDialog, so we keep it here.
// The function at 0x407ae0 is not in this file: see the note at the end.


// Includes...

#include "stdafx.h"
#include "stdio.h"
#include "dlgconfig.h"
#include "dlgsound.h"


// Defined in other files (to headers at integration)...

class CRegMgr
{
public:
	BOOL	Set(const char* sKey, const char* sValue);			// 0x416390
	BOOL	Set(const char* sKey, DWORD nValue);				// 0x4163f0
	char*	Get(const char* sKey, char* sBuf, UINT& nBufSize, const char* sDef = NULL);	// 0x416430
	DWORD	Get(const char* sKey, DWORD nDef = 0);				// 0x4164d0
};

extern	HINSTANCE	g_hInst;					// 0x436d78
extern	CRegMgr*	g_pRegMgr;					// 0x436d8c
extern	CString		g_csCommands;				// 0x436c10

extern	int			g_bPerformanceSet;			// 0x436dac
extern	int			g_bSaveCommands;			// 0x436db0
extern	int			g_nNumRunsCfg;				// 0x436dbc
extern	int			g_nPerformanceLevel;		// 0x436dc0

extern	int			g_bDisableSound;			// 0x436dc4
extern	int			g_bDisableMusic;			// 0x436dc8
extern	int			g_bDisableMovies;			// 0x436dcc
extern	int			g_bDisableLightMap;			// 0x436dd0
extern	int			g_bDisableDx6Cmds;			// 0x436dd4
extern	int			g_bDisableFog;				// 0x436dd8
extern	int			g_bDisableLines;			// 0x436ddc
extern	int			g_bDisableModelFB;			// 0x436de0
extern	int			g_bDisableJoystick;			// 0x436de4
extern	int			g_bEnableOptSurf;			// 0x436de8
extern	int			g_bEnableTJuncs;			// 0x436dec
extern	int			g_bEnableTripBuf;			// 0x436df0
extern	int			g_bEnableMipSharp;			// 0x436df4
extern	int			g_bEnablePixDub;			// 0x436df8
extern	int			g_bEnableMultiTex;			// 0x436dfc
extern	int			g_bRestoreDefaults;			// 0x436e00

int		ErrorMsg(HWND hWnd, int nStringID, const char* sCaption, UINT nType);	// 0x4060c0
BOOL	CALLBACK AdvHelpDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);	// 0x403ad0
BOOL	CALLBACK Adv3DDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);	// 0x403ba0


// Prototypes...

BOOL	CALLBACK DetailDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL	CALLBACK AdvancedDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
void	InitCommandControls(HWND hWnd);
void	SaveCommandControls(HWND hWnd);


// *********************************************************************** //
//
//	ROUTINE:	ParseAutoexec (0x406f70)
//
//	PURPOSE:	Pulls the UseDx6Commands and NumRuns settings back out of
//				autoexec.cfg
//
// *********************************************************************** //

BOOL ParseAutoexec(const char* sFile)
{
	if (!sFile) return(FALSE);

	OFSTRUCT of;
	if (OpenFile(sFile, &of, OF_EXIST) == HFILE_ERROR) return(FALSE);

	FILE* pFile = fopen(sFile, "r");
	if (!pFile) return(FALSE);

	char sLine[512];
	char sDx6[64];
	char sNumRuns[64];

	BOOL bDx6     = FALSE;
	BOOL bNumRuns = FALSE;

	strcpy(sDx6, "1");
	strcpy(sNumRuns, "0");

	while (fgets(sLine, 512, pFile))
	{
		char* pPos = sLine;
		if (sLine[0] == '"')
		{
			pPos = &sLine[1];
		}

		if (strnicmp(pPos, "UseDx6Commands", 14) == 0)
		{
			pPos += 14;
			while (*pPos == '"' || *pPos == ' ')
			{
				pPos++;
			}

			strcpy(sDx6, pPos);

			char* pEnd = &sDx6[strlen(sDx6) - 1];
			while ((*pEnd == '"' || *pEnd == '\n') && pEnd > sDx6)
			{
				pEnd--;
			}

			pEnd[1] = '\0';

			bDx6 = TRUE;
		}
		else if (strnicmp(pPos, "NumRuns", 7) == 0)
		{
			pPos += 7;
			while (*pPos == '"' || *pPos == ' ')
			{
				pPos++;
			}

			strcpy(sNumRuns, pPos);

			char* pEnd = &sNumRuns[strlen(sNumRuns) - 1];
			while ((*pEnd == '"' || *pEnd == '\n') && pEnd > sNumRuns)
			{
				pEnd--;
			}

			pEnd[1] = '\0';

			bNumRuns = TRUE;
		}

		if (bDx6 && bNumRuns) break;
	}

	// RETAIL BUG: the UseDx6Commands value (sDx6) is read but not used.

	g_nNumRunsCfg = atoi(sNumRuns);

	fclose(pFile);

	return(TRUE);
}


// *********************************************************************** //
//
//	ROUTINE:	DoDetailDialog (0x4071c0)
//
//	PURPOSE:	Runs the performance/detail settings dialog
//
// *********************************************************************** //

int DoDetailDialog(HWND hWnd)
{
	return(DialogBoxParam(g_hInst, "DETAIL", hWnd, (DLGPROC)DetailDlgProc, 0));
}


// *********************************************************************** //
//
//	ROUTINE:	DoAdvancedDialog (0x4071e0)
//
//	PURPOSE:	Runs the advanced options dialog, warning the user the
//				first time
//
// *********************************************************************** //

int DoAdvancedDialog(HWND hWnd)
{
	if (!g_pRegMgr->Get("AdvWarning", 0))
	{
		if (ErrorMsg(hWnd, 54, "Advanced Options", MB_OKCANCEL) != IDOK)
		{
			return(0);
		}
	}

	int nResult = DialogBoxParam(g_hInst, "ADVANCED", hWnd, (DLGPROC)AdvancedDlgProc, 0);

	g_pRegMgr->Set("AdvWarning", 1);

	return(nResult);
}


// *********************************************************************** //
//
//	ROUTINE:	LoadCommands (0x407250)
//
//	PURPOSE:	Loads the persisted extra command-line string
//
// *********************************************************************** //

void LoadCommands()
{
	if (!g_pRegMgr) return;

	g_bSaveCommands = g_pRegMgr->Get("Save Commands", 0);
	if (!g_bSaveCommands) return;

	char sBuf[254];
	UINT dwSize = 254;
	sBuf[0] = '\0';

	g_pRegMgr->Get("Commands", sBuf, dwSize, NULL);

	g_csCommands = sBuf;
}


// *********************************************************************** //
//
//	ROUTINE:	InitCommandControls (0x4072c0)
//
//	PURPOSE:	Seeds the advanced dialog's command-line controls from the
//				registry
//
// *********************************************************************** //

void InitCommandControls(HWND hWnd)
{
	if (!hWnd) return;
	if (!g_pRegMgr) return;

	g_bSaveCommands = g_pRegMgr->Get("Save Commands", 0);

	CheckDlgButton(hWnd, 1043, g_bSaveCommands != 0);

	if (!g_bSaveCommands) return;

	char sBuf[254];
	UINT dwSize = 254;
	sBuf[0] = '\0';

	g_pRegMgr->Get("Commands", sBuf, dwSize, NULL);

	g_csCommands = sBuf;
}


// *********************************************************************** //
//
//	ROUTINE:	SaveCommandControls (0x407350)
//
//	PURPOSE:	Persists the advanced dialog's command-line settings
//
// *********************************************************************** //

void SaveCommandControls(HWND hWnd)
{
	if (!hWnd) return;
	if (!g_pRegMgr) return;

	g_bSaveCommands = (IsDlgButtonChecked(hWnd, 1043) == BST_CHECKED);
	g_pRegMgr->Set("Save Commands", g_bSaveCommands);

	if (!g_bSaveCommands) return;

	char sBuf[256];
	strcpy(sBuf, g_csCommands);

	g_pRegMgr->Set("Commands", sBuf);
}


// *********************************************************************** //
//
//	ROUTINE:	DetailDlgProc (0x4073e0)
//
//	PURPOSE:	Dialog procedure for the performance/detail settings dialog
//
// *********************************************************************** //

BOOL CALLBACK DetailDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
		case WM_INITDIALOG:
		{
			HICON hIcon = LoadIcon(g_hInst, "ICON");
			if (hIcon)
			{
				SendMessage(hWnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
			}
			return(TRUE);
		}

		case WM_COMMAND:
		{
			if (wParam == 1045)
			{
				g_bPerformanceSet = 1;
				g_nPerformanceLevel = 0;
				EndDialog(hWnd, 1);
				return(TRUE);
			}
			else if (wParam == 1047)
			{
				g_bPerformanceSet = 1;
				g_nPerformanceLevel = 1;
				EndDialog(hWnd, 1);
				return(TRUE);
			}
			else if (wParam == 1048)
			{
				g_bPerformanceSet = 1;
				g_nPerformanceLevel = 2;
				EndDialog(hWnd, 1);
				return(TRUE);
			}

			return(TRUE);
		}
	}

	return(FALSE);
}


// *********************************************************************** //
//
//	ROUTINE:	AdvancedDlgProc (0x4074c0)
//
//	PURPOSE:	Dialog procedure for the advanced options dialog
//
// *********************************************************************** //

BOOL CALLBACK AdvancedDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
		case WM_INITDIALOG:
		{
			HICON hIcon = LoadIcon(g_hInst, "ICON");
			if (hIcon)
			{
				SendMessage(hWnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
			}

			InitCommandControls(hWnd);

			CheckDlgButton(hWnd, 1051, g_bDisableMusic != 0);
			CheckDlgButton(hWnd, 1050, g_bDisableSound != 0);
			CheckDlgButton(hWnd, 1055, g_bDisableMovies != 0);
			CheckDlgButton(hWnd, 1056, g_bDisableLightMap != 0);
			CheckDlgButton(hWnd, 1059, g_bDisableDx6Cmds != 0);
			CheckDlgButton(hWnd, 1057, g_bDisableFog != 0);
			CheckDlgButton(hWnd, 1061, g_bDisableLines != 0);
			CheckDlgButton(hWnd, 1063, g_bDisableModelFB != 0);
			CheckDlgButton(hWnd, 1065, g_bDisableJoystick != 0);
			CheckDlgButton(hWnd, 1052, g_bEnableOptSurf != 0);
			CheckDlgButton(hWnd, 1054, g_bRestoreDefaults != 0);
			CheckDlgButton(hWnd, 1058, g_bEnableTripBuf != 0);
			CheckDlgButton(hWnd, 1060, g_bEnableTJuncs != 0);
			CheckDlgButton(hWnd, 1062, g_bEnableMipSharp != 0);
			CheckDlgButton(hWnd, 1064, g_bEnablePixDub != 0);
			CheckDlgButton(hWnd, 1068, g_bEnableMultiTex != 0);

			SetDlgItemText(hWnd, 1042, g_csCommands);

			return(TRUE);
		}

		case WM_COMMAND:
		{
			if (wParam == 1)
			{
				char sBuf[255];
				GetDlgItemText(hWnd, 1042, sBuf, 255);
				g_csCommands = sBuf;

				SaveCommandControls(hWnd);

				g_bDisableMusic     = IsDlgButtonChecked(hWnd, 1051) == 1;
				g_bDisableSound     = IsDlgButtonChecked(hWnd, 1050) == 1;
				g_bDisableMovies    = IsDlgButtonChecked(hWnd, 1055) == 1;
				g_bDisableLightMap  = IsDlgButtonChecked(hWnd, 1056) == 1;
				g_bDisableDx6Cmds   = IsDlgButtonChecked(hWnd, 1059) == 1;
				g_bDisableFog       = IsDlgButtonChecked(hWnd, 1057) == 1;
				g_bDisableLines     = IsDlgButtonChecked(hWnd, 1061) == 1;
				g_bDisableModelFB   = IsDlgButtonChecked(hWnd, 1063) == 1;
				g_bDisableJoystick  = IsDlgButtonChecked(hWnd, 1065) == 1;
				g_bEnableOptSurf    = IsDlgButtonChecked(hWnd, 1052) == 1;
				g_bRestoreDefaults  = IsDlgButtonChecked(hWnd, 1054) == 1;
				g_bEnableTripBuf    = IsDlgButtonChecked(hWnd, 1058) == 1;
				g_bEnableMipSharp   = IsDlgButtonChecked(hWnd, 1062) == 1;
				g_bEnableTJuncs     = IsDlgButtonChecked(hWnd, 1060) == 1;
				g_bEnablePixDub     = IsDlgButtonChecked(hWnd, 1064) == 1;
				g_bEnableMultiTex   = IsDlgButtonChecked(hWnd, 1068) == 1;

				EndDialog(hWnd, 1);
				return(TRUE);
			}
			else if (wParam == 2)
			{
				EndDialog(hWnd, 0);
				return(TRUE);
			}
			else if (wParam == 1069)
			{
				DialogBoxParam(g_hInst, "ADV_HELP", hWnd, (DLGPROC)AdvHelpDlgProc, 0);
				return(TRUE);
			}
			else if (wParam == 1066)
			{
				DialogBoxParam(g_hInst, "ADV_3D", hWnd, (DLGPROC)Adv3DDlgProc, 0);
				return(TRUE);
			}
			else if (wParam == 1067)
			{
				Do3DSoundSetup(g_hInst, hWnd, 1);
				return(TRUE);
			}

			return(TRUE);
		}
	}

	return(FALSE);
}


// *********************************************************************** //
//
//	ROUTINE:	GetAdvancedCommands (0x407900)
//
//	PURPOSE:	Builds the console-variable command line implied by the
//				advanced options check boxes
//
// *********************************************************************** //

CString GetAdvancedCommands()
{
	CString csCommands;

	if (g_bDisableMusic)
		csCommands += " +DisableMusic 1";

	if (g_bDisableSound)
		csCommands += " +DisableSound 1";

	if (g_bDisableMovies)
		csCommands += " +DisableMovies 1";

	if (g_bDisableLightMap)
		csCommands += " +DisableLightMap 1";

	if (g_bDisableModelFB)
		csCommands += " +DisableModelFB 1";

	if (g_bDisableJoystick)
		csCommands += " +DisableJoystick 1";

	if (g_bDisableDx6Cmds)
		csCommands += " +DisableDx6Cmds 1";

	if (g_bDisableFog)
		csCommands += " +DisableFog 1";

	if (g_bDisableLines)
		csCommands += " +DisableLines 1";

	if (g_bEnableOptSurf)
		csCommands += " +EnableOptSurf 1";

	if (g_bEnableTripBuf)
		csCommands += " +EnableTripBuf 1";

	if (g_bEnableTJuncs)
		csCommands += " +EnableTjuncs 1";

	if (g_bEnableMipSharp)
		csCommands += " +EnableMipSharp 1";

	if (g_bEnablePixDub)
		csCommands += " +EnablePixDub 1";

	if (g_bEnableMultiTex)
		csCommands += " +EnableMultiTex 1";

	if (g_bRestoreDefaults)
		csCommands += " -config defaults.cfg";

	return csCommands;
}


// The function at 0x407ae0 (74 bytes) is not in this file. It is the
// out-of-line inline destructor of a registry class from the library
// region (Term at 0x416580, a CString member at +8). Only the unwind
// funclet at 0x424870 calls it; that funclet belongs to the function at
// 0x405b10 (the UninstallString check, gamedlg range).


// EOF...
