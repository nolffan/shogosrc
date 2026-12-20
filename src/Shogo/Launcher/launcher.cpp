/****************************************************************************
;
;	 MODULE:		LAUNCHER (.CPP)
;
;	PURPOSE:		Shogo.exe - the Shogo: Mobile Armor Division launcher
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Shogo.exe 0x404a10 .. 0x405340. The static objects of this file are at
// 0x404a10 (theApp) and 0x404a50 (g_csCommands). WinMain is at 0x404a90.
// RunProgram is at 0x405270. This file is the earlier form of NOLF's
// launcher.cpp. Differences from NOLF:
//  - The caption, the game name and the rez names are literals. There are
//    no string-table globals.
//  - The launcher writes "Version" = "2.2" to the registry.
//  - The settings are the Shogo ones (Disable LightMap, Enable TripBuf ...).
//  - There is a music manager (g_pMusicMgr) and an uninstall result (3).
//  - RunProgram is in this file (NOLF has it in cdcheck.cpp).


// Includes...

#include "StdAfx.h"
#include "RezFind.h"
#include "Utils.h"


// Defined in other files (to headers at integration)...

class CRegMgr										// library code (RegMgr)
{
public:
	CRegMgr() { m_bInitialized = FALSE; };
	~CRegMgr() { Term(); };
	BOOL	Init(const char* sCompany, const char* sApp, const char* sVersion, const char* sSubKey = NULL, HANDLE hRootKey = HKEY_LOCAL_MACHINE, char* sRoot2 = NULL);	// 0x4161f0
	void	Term();																													// 0x416310
	BOOL	Set(const char* sKey, const char* sValue);																				// 0x416390
	BOOL	Set(const char* sKey, DWORD nValue);																					// 0x4163f0
	DWORD	Get(const char* sKey, DWORD nDef = 0);																					// 0x4164d0

private:
	BOOL	m_bInitialized;
	HKEY	m_hRootKey;
	HKEY	m_hSoftwareKey;
	HKEY	m_hCompanyKey;
	HKEY	m_hAppKey;
	HKEY	m_hVersionKey;
	HKEY	m_hSubKey;
	char	m_sApp[256];
	char	m_sSubKey[256];
};

class CDibMgr										// library code (DibMgr)
{
public:
	~CDibMgr() { Term(); }
	void		Term();								// 0x4168d0

	HINSTANCE	m_hInst;							// +0x00
	HWND		m_hWnd;								// +0x04
	DWORD		m_dwFlags;							// +0x08
	HPALETTE	m_hOldPal;							// +0x0c
	CPtrList	m_collDibs;							// +0x10
	CPtrList	m_collPals;							// +0x2c
	void*		m_pCurPal;							// +0x48
};

class CDib;
class CDibPal;

class CMusicMgr										// library code (MIDI music, 0x417f40 ..)
{
public:
	~CMusicMgr() { Term(); }
	void		Term();								// 0x417f90

	CObArray	m_aSongs;							// +0x00
	CMapPtrToPtr	m_map;							// +0x14
	int			m_n30;								// +0x30
	int			m_n34;								// +0x34
	int			m_n38;								// +0x38
	int			m_n3c;								// +0x3c
};

class CPreviewList									// preview.cpp
{
public:
	~CPreviewList() { Term(); }
	void		Term();								// 0x404460

	CString		m_csName;							// +0
	CString		m_csDir;							// +4
	CPtrList	m_list;								// +8
};

class CDisplayModes									// dlgdisplay.cpp
{
public:
	~CDisplayModes() { Term(); }
	void		Term();								// 0x402a70

	CString		m_csRenderDll;						// +0x00
	CPtrList	m_renderers;						// +0x04
	void*		m_pCurRenderer;						// +0x20
	POSITION	m_pos;								// +0x24
};

BOOL	CheckCd(HWND hWnd);							// 0x401000 cdcheck.cpp
char	FindCdRom();								// 0x4011f0 cdcheck.cpp
BOOL	LoadRezFiles();								// 0x401cd0 dlgcustom.cpp
BOOL	CALLBACK GameDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);	// 0x405340 gamedlg.cpp
BOOL	RunUninstall();								// 0x405b10 gamedlg.cpp
BOOL	RunSetup();									// 0x405c90 gamedlg.cpp
int		ErrorMsg(HWND hWnd, int nStringID, const char* sCaption, UINT nType);	// 0x4060c0 gamedlg.cpp
BOOL	LaunchGame(char* sCmdLine, BOOL bMultiplayer);	// 0x406160 gamedlg.cpp
BOOL	ParseAutoexec(const char* sFile);			// 0x406f70 dlgconfig.cpp
BOOL	LoadCommands();								// 0x407250 dlgconfig.cpp
void	LoadSoundSettings(CRegMgr* pRegMgr);		// 0x407d80 dlgsound.cpp


// Globals...

CWinApp		theApp("Shogo");					// 0x436b50

CString		g_csCommands;						// 0x436c10

char		g_sDir[256];						// 0x436c18
char		g_sCdRomPath[64];					// 0x436d28

HINSTANCE	g_hInst;							// 0x436d78

CDibMgr*	g_pDibMgr;							// 0x436d7c
CDibPal*	g_pPal;								// 0x436d80
CDib*		g_pDib;								// 0x436d84
CMusicMgr*	g_pMusicMgr;						// 0x436d88
CRegMgr*	g_pRegMgr;							// 0x436d8c
CPreviewList*	g_pMovies;						// 0x436d90
CPreviewList*	g_pDemos;						// 0x436d94
CDisplayModes*	g_pDisplayModes;				// 0x436d98

HCURSOR		g_hCursorHand;						// 0x436d9c
HCURSOR		g_hCursorClick;						// 0x436da0
HCURSOR		g_hCursorArrow;						// 0x436da4

int			g_bDisplayWarned;					// 0x436db4
int			g_nNumRuns;							// 0x436db8
int			g_bDisableSound;					// 0x436dc4
int			g_bDisableMusic;					// 0x436dc8
int			g_bDisableMovies;					// 0x436dcc
int			g_bDisableLightMap;					// 0x436dd0
int			g_bDisableDx6Cmds;					// 0x436dd4
int			g_bDisableFog;						// 0x436dd8
int			g_bDisableLines;					// 0x436ddc
int			g_bDisableModelFB;					// 0x436de0
int			g_bDisableJoystick;					// 0x436de4
int			g_bEnableOptSurf;					// 0x436de8
int			g_bEnableTjuncs;					// 0x436dec
int			g_bEnableTripBuf;					// 0x436df0
int			g_bEnableMipSharp;					// 0x436df4
int			g_bEnablePixDub;					// 0x436df8
int			g_bEnableMultiTex;					// 0x436dfc


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	WinMain   [0x404a90]
//
//	PURPOSE:	Application entry point
//
// ----------------------------------------------------------------------- //

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	theApp.m_hInstance = hInstance;

	AfxWinInit(hInstance, NULL, lpCmdLine, 0);


	// Make sure we aren't already running...

	if (ExistProcess("SHOGO.EXE", 2, NULL))
	{
		return(FALSE);
	}

	g_hInst = hInstance;


	// Get the current directory...

	g_sDir[0] = '\0';
	GetCurrentDirectory(254, g_sDir);

	int nLen = strlen(g_sDir);
	if (nLen > 0)
	{
		if (g_sDir[nLen-1] == '\\') g_sDir[nLen-1] = '\0';
	}


	// Find the CD-ROM drive...

	sprintf(g_sCdRomPath, "%c:\\", FindCdRom());


	// Init the registry manager...

	g_pRegMgr = new CRegMgr;
	if (!g_pRegMgr->Init("Monolith Productions", "Shogo", "1.0", NULL, HKEY_LOCAL_MACHINE, NULL))
	{
		return(FALSE);
	}

	g_pRegMgr->Set("Version", "2.2");


	// Read the settings from the registry...

	g_bDisplayWarned   = g_pRegMgr->Get("Display Warned", 0);
	g_nNumRuns         = g_pRegMgr->Get("Num Launcher Runs", 0);
	g_bDisableSound    = g_pRegMgr->Get("Disable Sound", 0);
	g_bDisableMusic    = g_pRegMgr->Get("Disable Music", 0);
	g_bDisableMovies   = g_pRegMgr->Get("Disable Movies", 0);
	g_bDisableLightMap = g_pRegMgr->Get("Disable LightMap", 0);
	g_bDisableDx6Cmds  = g_pRegMgr->Get("Disable Dx6Cmds", 0);
	g_bDisableFog      = g_pRegMgr->Get("Disable Fog", 0);
	g_bDisableLines    = g_pRegMgr->Get("Disable Lines", 0);
	g_bDisableModelFB  = g_pRegMgr->Get("Disable ModelFB", 0);
	g_bDisableJoystick = g_pRegMgr->Get("Disable Joystick", 0);
	g_bEnableOptSurf   = g_pRegMgr->Get("Enable OptSurf", 0);
	g_bEnableTripBuf   = g_pRegMgr->Get("Enable TripBuf", 0);
	g_bEnableTjuncs    = g_pRegMgr->Get("Enable Tjuncs", 0);
	g_bEnableMipSharp  = g_pRegMgr->Get("Enable MipSharp", 0);
	g_bEnablePixDub    = g_pRegMgr->Get("Enable PixDub", 0);
	g_bEnableMultiTex  = g_pRegMgr->Get("Enable MultiTex", 0);

	LoadSoundSettings(g_pRegMgr);


	// Load the cursors...

	g_hCursorHand  = LoadCursor(g_hInst, "WEBHAND");
	g_hCursorClick = LoadCursor(g_hInst, "WEBCLICK");
	g_hCursorArrow = LoadCursor(NULL, IDC_ARROW);


	// Load the other settings...

	LoadCommands();
	LoadRezFiles();
	ParseAutoexec("autoexec.cfg");


	// Find the rez files...

	FindRezFiles(FindCdRom());


	// Check the command line...

	char sCmdLine[256];
	strcpy(sCmdLine, lpCmdLine);
	_strupr(sCmdLine);

	BOOL bGoMulti = FALSE;
	BOOL bGoGame  = FALSE;

	if (strstr(sCmdLine, "-GOGAME")) bGoGame = TRUE;
	if (strstr(sCmdLine, "-GOMULTI")) bGoMulti = TRUE;
	if (strstr(sCmdLine, "NETHOST")) bGoMulti = TRUE;
	if (strstr(sCmdLine, "CONNECT")) bGoMulti = TRUE;


	// Do the main dialog loop...

	while (1)
	{
		int nRet;

		if (bGoMulti)
		{
			nRet = 5;
		}
		else if (bGoGame)
		{
			nRet = 1;
		}
		else
		{
			nRet = DialogBoxParam(hInstance, "SHOGO", NULL, (DLGPROC)GameDlgProc, 0);
		}

		bGoMulti = FALSE;
		bGoGame  = FALSE;

		switch (nRet)
		{
			case 1:
			{
				if (CheckCd(NULL))
				{
					if (LaunchGame(lpCmdLine, FALSE)) goto Done;
				}
				break;
			}

			case 5:
			{
				if (LaunchGame(lpCmdLine, TRUE)) goto Done;
				break;
			}

			case 2:
			{
				if (RunSetup()) goto Done;
				ErrorMsg(NULL, 4, "Shogo", MB_ICONHAND);
				break;
			}

			case 3:
			{
				// The launcher stops after the uninstall, also when it fails...

				if (!RunUninstall())
				{
					ErrorMsg(NULL, 7, "Shogo", MB_ICONHAND);
				}
				goto Done;
			}

			default:
			{
				goto Done;
			}
		}
	}

Done:


	// Save the settings to the registry...

	g_nNumRuns++;

	g_pRegMgr->Set("Display Warned", g_bDisplayWarned);
	g_pRegMgr->Set("Num Launcher Runs", g_nNumRuns);
	g_pRegMgr->Set("Disable Sound", g_bDisableSound);
	g_pRegMgr->Set("Disable Music", g_bDisableMusic);
	g_pRegMgr->Set("Disable Movies", g_bDisableMovies);
	g_pRegMgr->Set("Disable LightMap", g_bDisableLightMap);
	g_pRegMgr->Set("Disable Dx6Cmds", g_bDisableDx6Cmds);
	g_pRegMgr->Set("Disable Fog", g_bDisableFog);
	g_pRegMgr->Set("Disable Lines", g_bDisableLines);
	g_pRegMgr->Set("Disable ModelFB", g_bDisableModelFB);
	g_pRegMgr->Set("Disable Joystick", g_bDisableJoystick);
	g_pRegMgr->Set("Enable OptSurf", g_bEnableOptSurf);
	g_pRegMgr->Set("Enable TripBuf", g_bEnableTripBuf);
	g_pRegMgr->Set("Enable Tjuncs", g_bEnableTjuncs);
	g_pRegMgr->Set("Enable MipSharp", g_bEnableMipSharp);
	g_pRegMgr->Set("Enable PixDub", g_bEnablePixDub);
	g_pRegMgr->Set("Enable MultiTex", g_bEnableMultiTex);


	// Clean up...

	if (g_pDibMgr)
	{
		delete g_pDibMgr;
		g_pDibMgr = NULL;
	}

	if (g_pMusicMgr)
	{
		delete g_pMusicMgr;
		g_pMusicMgr = NULL;
	}

	if (g_pRegMgr)
	{
		delete g_pRegMgr;
		g_pRegMgr = NULL;
	}

	if (g_pMovies)
	{
		delete g_pMovies;
		g_pMovies = NULL;
	}

	if (g_pDemos)
	{
		delete g_pDemos;
		g_pDemos = NULL;
	}

	if (g_pDisplayModes)
	{
		delete g_pDisplayModes;
		g_pDisplayModes = NULL;
	}

	g_pDib = NULL;
	g_pPal = NULL;

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	RunProgram   [0x405270]
//
//	PURPOSE:	Launches sFile out of sDir, with sDir as the working
//				directory when there is one
//
// ----------------------------------------------------------------------- //

BOOL RunProgram(const char* sDir, const char* sFile)
{
	char				sCmd[256];
	STARTUPINFO			si;
	PROCESS_INFORMATION	pi;

	memset(&si, 0, sizeof(si));
	si.cb = sizeof(si);

	if (sDir[0])
	{
		int nLen = strlen(sDir);
		if (nLen <= 0 || sDir[nLen - 1] == '\\')
		{
			wsprintf(sCmd, "%s%s", sDir, sFile);
		}
		else
		{
			wsprintf(sCmd, "%s\\%s", sDir, sFile);
		}
	}
	else
	{
		wsprintf(sCmd, "%s", sFile);
	}

	if (!sDir[0])
	{
		sDir = NULL;
	}

	return(CreateProcess(NULL, sCmd, NULL, NULL, FALSE, 0, NULL, sDir, &si, &pi));
}


// EOF...
