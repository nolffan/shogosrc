/****************************************************************************
;
;	 MODULE:		LAUNCHER (.CPP)
;
;	PURPOSE:		Shogo.exe - the Shogo: Mobile Armor Division launcher
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Shogo.exe 0x404a10 .. 0x407b30. This file is the earlier form of NOLF's
// launcher.cpp. The order of the functions is the retail order:
//
//	0x404a10	the static objects (theApp, g_csCommands)
//	0x404a90	WinMain
//	0x405270	RunProgram
//	0x405340	GameDlgProc (InitGameDlg is in its WM_INITDIALOG case)
//	0x405b10	RunUninstall
//	0x405c90	RunSetup
//	0x405cc0	ExistFileInDir
//	0x405df0	PlayMusic
//	0x405e20	DoDisplayDialog
//	0x405f60	DoCustomizeDialog
//	0x405f80	PaintSplash
//	0x4060c0	ErrorMsg (with a caption)
//	0x406140	ErrorMsg (without a caption)
//	0x406160	LaunchGame
//	0x4066b0	DoPreviewDialog
//	0x406bb0	PreviewDlgProc
//	0x406d40	DisplayDlgProc
//	0x406ea0	HitTest
//	0x406f70	ParseAutoexec
//	0x4071c0	DoDetailDialog
//	0x4071e0	DoAdvancedDialog
//	0x407250	LoadCommands
//	0x4072c0	InitCommandControls
//	0x407350	SaveCommandControls
//	0x4073e0	DetailDlgProc
//	0x4074c0	AdvancedDlgProc
//	0x407900	GetAdvancedCommands
//	0x407ae0	CRegMgr32::~CRegMgr32 (the compiler writes it, see below)
//
// The retail object is one file. This is the evidence:
//  - The compiler writes the out-of-line destructor of CRegMgr32
//    (0x407ae0) at the end of the object. Only RunUninstall (0x405b10)
//    uses it, but it is after GetAdvancedCommands. (regmgr32.h is in
//    the precompiled header: the compiler writes the copies of its
//    inline functions at the end of the object. See StdAfx.h.)
//  - The uninitialised globals of this file make one contiguous .bss
//    block (0x436b50 .. 0x436e08).
//  - NOLF's launcher has these functions together in launcher.cpp too.
//
// Differences from NOLF:
//  - The caption, the game name and the rez names are literals. There are
//    no string-table globals.
//  - The launcher writes "Version" = "2.2" to the registry.
//  - The settings are the Shogo ones (Disable LightMap, Enable TripBuf ...).
//  - There is a music manager (g_pMusicMgr) and an uninstall result (3).
//  - RunProgram is in this file (NOLF has it in cdcheck.cpp).


// Includes...

#include "StdAfx.h"
#include "stdio.h"
#include "mmsystem.h"
#include "shellapi.h"
#include "launcher.h"
#include "RezFind.h"
#include "Utils.h"
#include "preview.h"
#include "dlgdisplay.h"
#include "dlgsound.h"
#ifdef SHOGOSRC_MODERN
#include "..\..\modern\launcher\m1_launch.h"
#endif

// The library headers name their libraries (#pragma comment). The linker
// searches the libraries in that order: DibMgr before MusicMgr, as in
// the retail image (0x4168b0, 0x417f40). dib.h defines DWORD, WORD and
// BYTE as macros, thus dibmgr.h comes after the other headers.

#include "..\..\lithshared\DibMgr\dibmgr.h"
#include "..\..\lithshared\MusicMgr\musicmgr.h"


// Globals...

// The order of the definitions gives the retail .bss addresses. VC5 puts
// the variables without an initialiser first in .bss, and the variables
// with one after them, in the order of the definitions. Thus the zero
// initialisers are necessary.

CWinApp			theApp("Shogo");					// 0x436b50
CString			g_csCommands;						// 0x436c10

char			g_sDir[256] = { "" };				// 0x436c18
RECT			g_rcWebShogo = { 0, 0, 0, 0 };		// 0x436d18 - www.shogo-mad.com
char			g_sCdRomPath[64] = { "" };			// 0x436d28
RECT			g_rcWebLith = { 0, 0, 0, 0 };		// 0x436d68 - www.lith.com

HINSTANCE		g_hInst = NULL;						// 0x436d78

CDibMgr*		g_pDibMgr = NULL;					// 0x436d7c
CDibPal*		g_pPal = NULL;						// 0x436d80
CDib*			g_pDib = NULL;						// 0x436d84
CMusicMgr*		g_pMusicMgr = NULL;					// 0x436d88
CRegMgr*		g_pRegMgr = NULL;					// 0x436d8c
CPreviewList*	g_pMovies = NULL;					// 0x436d90
CPreviewList*	g_pDemos = NULL;					// 0x436d94
CDisplayModes*	g_pDisplayModes = NULL;				// 0x436d98

HCURSOR			g_hCursorHand = NULL;				// 0x436d9c
HCURSOR			g_hCursorClick = NULL;				// 0x436da0
HCURSOR			g_hCursorArrow = NULL;				// 0x436da4

int				g_bDisplaySet = 0;					// 0x436da8
int				g_bPerformanceSet = 0;				// 0x436dac
int				g_bSaveCommands = 0;				// 0x436db0
int				g_bDisplayWarned = 0;				// 0x436db4
int				g_nNumRuns = 0;						// 0x436db8
int				g_nNumRunsCfg = 0;					// 0x436dbc - NumRuns of autoexec.cfg
int				g_nPerformanceLevel = 0;			// 0x436dc0

int				g_bDisableSound = 0;				// 0x436dc4
int				g_bDisableMusic = 0;				// 0x436dc8
int				g_bDisableMovies = 0;				// 0x436dcc
int				g_bDisableLightMap = 0;				// 0x436dd0
int				g_bDisableDx6Cmds = 0;				// 0x436dd4
int				g_bDisableFog = 0;					// 0x436dd8
int				g_bDisableLines = 0;				// 0x436ddc
int				g_bDisableModelFB = 0;				// 0x436de0
int				g_bDisableJoystick = 0;				// 0x436de4
int				g_bEnableOptSurf = 0;				// 0x436de8
int				g_bEnableTjuncs = 0;				// 0x436dec
int				g_bEnableTripBuf = 0;				// 0x436df0
int				g_bEnableMipSharp = 0;				// 0x436df4
int				g_bEnablePixDub = 0;				// 0x436df8
int				g_bEnableMultiTex = 0;				// 0x436dfc
int				g_bRestoreDefaults = 0;				// 0x436e00

int				g_bActive = 0;						// 0x436e04
#ifdef SHOGOSRC_MODERN

// M-1: which program this is (TRUE in Shogo.exe, the direct start), and
// the game's exit code, which the direct start returns. dib.h defines
// DWORD as "unsigned int"; GetExitCodeProcess takes the DWORD of windef.h
// ("unsigned long").
static BOOL				s_bDirectLaunch = FALSE;
static unsigned long	s_nGameExitCode = ERROR_GEN_FAILURE;
#endif


// Prototypes...

BOOL	CALLBACK GameDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL	RunUninstall();
BOOL	RunSetup();
BOOL	ExistFileInDir(const char* sDir, const char* sFile);
BOOL	PlayMusic(const char* sSound);
int		DoDisplayDialog(HWND hWnd);
int		DoCustomizeDialog(HWND hWnd);
void	PaintSplash(HWND hWnd, BOOL bBackPal);
BOOL	LaunchGame(char* sCmdLine, BOOL bMultiplayer);
BOOL	DoPreviewDialog(HINSTANCE hInst, HWND hWnd);
BOOL	CALLBACK PreviewDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL	CALLBACK DisplayDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
int		HitTest(HWND hWnd, UINT nFlags, int x, int y);
BOOL	ParseAutoexec(const char* sFile);
int		DoDetailDialog(HWND hWnd);
int		DoAdvancedDialog(HWND hWnd);
void	LoadCommands();
void	InitCommandControls(HWND hWnd);
void	SaveCommandControls(HWND hWnd);
BOOL	CALLBACK DetailDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL	CALLBACK AdvancedDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
CString	GetAdvancedCommands();


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	WinMain   [0x404a90]
//
//	PURPOSE:	Application entry point
//
// ----------------------------------------------------------------------- //

#ifdef SHOGOSRC_MODERN
// M-1: the body of both modern programs. src/modern/launcher/m1_entry.cpp
// has their WinMain: ShogoLauncher.exe (bDirectLaunch FALSE) and Shogo.exe
// (bDirectLaunch TRUE, as if Launch had been clicked).
int ModernLauncherMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow, BOOL bDirectLaunch)
#else
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
#endif
{
#ifdef SHOGOSRC_MODERN
	s_bDirectLaunch = bDirectLaunch;

	// M-1: the game directory is the directory of the program, also when
	// a shortcut or Steam starts it from another directory. The
	// settings, the archives and autoexec.cfg are found there.
	if (!M1SetProgramDir()) return(ERROR_PATH_NOT_FOUND);
#endif
	theApp.m_hInstance = hInstance;

	AfxWinInit(hInstance, NULL, lpCmdLine, 0);


	// Make sure we aren't already running...

#ifdef SHOGOSRC_MODERN
	// M-1: the name of this program (ShogoLauncher.exe or Shogo.exe),
	// not SHOGO.EXE in both
	char sModule[MAX_PATH];
	if (!M1ProgramName(sModule, sizeof(sModule)) || ExistProcess(sModule, 2, NULL))
	{
		return(FALSE);
	}
#else
	if (ExistProcess("SHOGO.EXE", 2, NULL))
	{
		return(FALSE);
	}
#endif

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

#ifdef SHOGOSRC_MODERN
	// M-B20: retail copies the command line into 256 bytes with no test
	// of its length.
	CString csCmdLine = lpCmdLine;
	csCmdLine.MakeUpper();
	const char* sCmdLine = csCmdLine;
#else
	char sCmdLine[256];
	strcpy(sCmdLine, lpCmdLine);
	strupr(sCmdLine);							// OLDNAMES: see dlgcustom.cpp
#endif

	BOOL bGoMulti = FALSE;
	BOOL bGoGame  = FALSE;

#ifdef SHOGOSRC_MODERN
	bGoGame = s_bDirectLaunch;	// M-1
#endif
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
#ifdef SHOGOSRC_MODERN
				// M-2: no disc check
				if (LaunchGame(lpCmdLine, FALSE)) goto Done;
#else
				if (CheckCd(NULL))
				{
					if (LaunchGame(lpCmdLine, FALSE)) goto Done;
				}
#endif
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
#ifdef SHOGOSRC_MODERN
		// M-1: a direct start that fails shows its error and stops. It
		// does not open the launcher.
		if (s_bDirectLaunch) goto Done;
#endif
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

#ifdef SHOGOSRC_MODERN
	if (s_bDirectLaunch) return((int)s_nGameExitCode);	// M-1
#endif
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


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	GameDlgProc   [0x405340]
//
//	PURPOSE:	Dialog procedure for the main SHOGO dialog
//
// ----------------------------------------------------------------------- //

BOOL CALLBACK GameDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
		case WM_ACTIVATEAPP:
		{
			g_bActive = wParam;
			PaintSplash(hWnd, wParam == 0);
			return(FALSE);
		}

		case WM_PAINT:
		{
			PaintSplash(hWnd, g_bActive == 0);
			return(FALSE);
		}

		case WM_INITDIALOG:
		{
			HICON hIcon = LoadIcon(g_hInst, "ICON");
			if (hIcon)
			{
				SendMessage(hWnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
			}


			// Load the splash screen...

			if (g_pDibMgr)
			{
				delete g_pDibMgr;
			}

			g_pDibMgr = new CDibMgr;

			if (g_pDibMgr)
			{
				if (g_pDibMgr->Init(g_hInst, hWnd, 0))
				{
					g_pPal = g_pDibMgr->AddPal("SHOGO", 1);
					g_pDibMgr->SetCurPal(g_pPal);

					g_pDib = g_pDibMgr->AddDib("SHOGO", 0);
				}
			}


			// Start the music...

			if (g_pMusicMgr)
			{
				delete g_pMusicMgr;
			}

			g_pMusicMgr = new CMusicMgr;

			if (!g_pMusicMgr->Init(g_hInst, hWnd, 0))
			{
				delete g_pMusicMgr;
				g_pMusicMgr = NULL;
			}

			PlayMusic("SHOGO");


			// Get the rectangles of the web links...

			HWND hCtrl = GetDlgItem(hWnd, 1011);
			if (hCtrl)
			{
				POINT pt;

				GetWindowRect(hCtrl, &g_rcWebLith);

				pt.x = g_rcWebLith.left;
				pt.y = g_rcWebLith.top;
				ScreenToClient(hWnd, &pt);
				g_rcWebLith.left = pt.x;
				g_rcWebLith.top  = pt.y;

				pt.x = g_rcWebLith.right;
				pt.y = g_rcWebLith.bottom;
				ScreenToClient(hWnd, &pt);
				g_rcWebLith.right  = pt.x;
				g_rcWebLith.bottom = pt.y;
			}
			else
			{
				g_rcWebLith.left = -999;
			}

			hCtrl = GetDlgItem(hWnd, 1013);
			if (hCtrl)
			{
				POINT pt;

				GetWindowRect(hCtrl, &g_rcWebShogo);

				pt.x = g_rcWebShogo.left;
				pt.y = g_rcWebShogo.top;
				ScreenToClient(hWnd, &pt);
				g_rcWebShogo.left = pt.x;
				g_rcWebShogo.top  = pt.y;

				pt.x = g_rcWebShogo.right;
				pt.y = g_rcWebShogo.bottom;
				ScreenToClient(hWnd, &pt);
				g_rcWebShogo.right  = pt.x;
				g_rcWebShogo.bottom = pt.y;
			}
			else
			{
				g_rcWebShogo.left = -999;
			}

#ifdef SHOGOSRC_MODERN
			// M-3: the modern build is not installed by the retail setup
			// and has no uninstall record in the registry
			hCtrl = GetDlgItem(hWnd, 1001);
			if (hCtrl) ShowWindow(hCtrl, SW_HIDE);
#endif
			return(TRUE);
		}

		case WM_COMMAND:
		{
			if (wParam == 1 || wParam == 1000)
			{
				EndDialog(hWnd, 1);
				return(TRUE);
			}
			else if (wParam == 8)
			{
				EndDialog(hWnd, 5);
				return(TRUE);
			}
			else if (wParam == 2)
			{
				EndDialog(hWnd, 0);
				return(TRUE);
			}
			else if (wParam == 1001)
			{
				EndDialog(hWnd, 3);
				return(TRUE);
			}
			else if (wParam == 1005 || wParam == 3)
			{
				EndDialog(hWnd, 2);
				return(TRUE);
			}
			else if (wParam == 1007)
			{
				DoAdvancedDialog(hWnd);
				return(TRUE);
			}
			else if (wParam == 9)
			{
				DoDisplayDialog(hWnd);
				InvalidateRect(hWnd, NULL, FALSE);
				return(TRUE);
			}
			else if (wParam == 4)
			{
				DoCustomizeDialog(hWnd);
				InvalidateRect(hWnd, NULL, FALSE);
				return(TRUE);
			}
			else if (wParam == 10)
			{
				if (ShellExecute(hWnd, NULL, "Shogo.hlp", NULL, NULL, SW_SHOWNORMAL) <= (HINSTANCE)32)
				{
					ErrorMsg(hWnd, 12, "Shogo", MB_ICONEXCLAMATION);
				}
				return(TRUE);
			}
			else if (wParam == 6)
			{
				if (ShellExecute(hWnd, NULL, "http://www.shogo-mad.com", NULL, NULL, SW_SHOWNORMAL) <= (HINSTANCE)32)
				{
					ErrorMsg(hWnd, 13, "Shogo", MB_ICONEXCLAMATION);
				}
				return(TRUE);
			}
			else if (wParam == 5)
			{
				DoPreviewDialog(g_hInst, hWnd);
				return(TRUE);
			}

			return(FALSE);
		}

		// WM_MOUSEMOVE and WM_LBUTTONDOWN are two cases with the same body
		// (the compiler merges the bodies). With the two labels on one
		// body, the compiler makes a range test (cmp 0x201; ja; cmp 0x200;
		// jae), which retail does not have. WM_LBUTTONDBLCLK and
		// WM_SETCURSOR are also two cases for the same reason (0x4053cf).

		case WM_MOUSEMOVE:
		{
			HitTest(hWnd, wParam, LOWORD(lParam), HIWORD(lParam));
			return(TRUE);
		}

		case WM_LBUTTONDOWN:
		{
			HitTest(hWnd, wParam, LOWORD(lParam), HIWORD(lParam));
			return(TRUE);
		}

		case WM_LBUTTONUP:
		{
			int nHit = HitTest(hWnd, wParam, LOWORD(lParam), HIWORD(lParam));

			if (nHit == 1)
			{
				char sUrl[256];

				if (!LoadString(g_hInst, 19, sUrl, 250))
				{
					strcpy(sUrl, "http://www.lith.com");
				}

				if (ShellExecute(hWnd, NULL, sUrl, NULL, NULL, SW_SHOWNORMAL) <= (HINSTANCE)32)
				{
					ErrorMsg(hWnd, 14, "Shogo", MB_ICONEXCLAMATION);
				}
			}
			else if (nHit == 2)
			{
				char sUrl[256];

				if (!LoadString(g_hInst, 20, sUrl, 250))
				{
					strcpy(sUrl, "http://www.shogo-mad.com");
				}

				if (ShellExecute(hWnd, NULL, sUrl, NULL, NULL, SW_SHOWNORMAL) <= (HINSTANCE)32)
				{
					ErrorMsg(hWnd, 15, "Shogo", MB_ICONEXCLAMATION);
				}
			}

			return(TRUE);
		}

		case WM_LBUTTONDBLCLK:
		{
			return(TRUE);
		}

		case WM_SETCURSOR:
		{
			return(TRUE);
		}

		case WM_PALETTECHANGED:
		{
			if ((HWND)wParam != hWnd)
			{
				PaintSplash(hWnd, g_bActive == 0);
			}
			return(FALSE);
		}

		case MM_MCINOTIFY:
		{
			if (g_pMusicMgr)
			{
				g_pMusicMgr->OnNotify(wParam, lParam);
			}
			return(TRUE);
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	RunUninstall   [0x405b10]
//
//	PURPOSE:	Runs the uninstall program that the installer put in the
//				registry
//
// ----------------------------------------------------------------------- //

BOOL RunUninstall()
{
#ifdef SHOGOSRC_MODERN
	// M-3: no registry, thus no uninstall record (the button is hidden)
	return(FALSE);
#else
	char sCmd[255];
	memset(sCmd, 0, 255);

	// dib.h defines DWORD as "unsigned int". GetField takes the
	// DWORD of windef.h ("unsigned long") by reference.

	unsigned long dwSize = 250;

	CRegMgr32 reg;

	if (!reg.Init())
	{
		return(FALSE);
	}

	if (!reg.OpenKey(HKEY_LOCAL_MACHINE, "SOFTWARE", "Microsoft", "Windows", "CurrentVersion", "Uninstall", "Shogo", NULL, NULL, NULL))
	{
		return(FALSE);
	}

	if (!reg.GetField("UninstallString", sCmd, dwSize))
	{
		return(FALSE);
	}

	// The last return cannot be reached. Retail has it: its EH unwind
	// map has a seventh state (no action) for the inline destructor of
	// reg there. The code is the same with or without it.

	if ((sCmd[0] != '\0') && RunProgram("", sCmd))
	{
		return(TRUE);
	}
	else
	{
		return(FALSE);
	}

	return(FALSE);
#endif
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	RunSetup   [0x405c90]
//
//	PURPOSE:	Runs SETUP.EXE from the CD-ROM
//
// ----------------------------------------------------------------------- //

BOOL RunSetup()
{
	if (!ExistFileInDir(g_sCdRomPath, "SETUP.EXE"))
	{
		return(FALSE);
	}

	return(RunProgram(g_sCdRomPath, "SETUP.EXE"));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	ExistFileInDir   [0x405cc0]
//
//	PURPOSE:	Determines if sFile exists in sDir
//
// ----------------------------------------------------------------------- //

BOOL ExistFileInDir(const char* sDir, const char* sFile)
{
	if (!sDir) return(FALSE);
	if (!sFile) return(FALSE);
	if (!sFile[0]) return(FALSE);

	if (!sDir[0])
	{
		return(ExistFile(sFile));
	}

	char sPath[256];
	strcpy(sPath, sDir);

	int nLen = strlen(sPath);
	if (nLen > 0 && sPath[nLen - 1] == '\\')
	{
		sPath[nLen - 1] = '\0';
	}

	strcat(sPath, "\\");
	strcat(sPath, sFile);

	OFSTRUCT of;
	return(OpenFile(sPath, &of, OF_EXIST) != HFILE_ERROR);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	PlayMusic   [0x405df0]
//
//	PURPOSE:	Plays the SHOGO wave resource
//
// ----------------------------------------------------------------------- //

BOOL PlayMusic(const char* sSound)
{
	if (!sSound) return(FALSE);

	HMODULE hMod = GetModuleHandle(NULL);
	if (!hMod) return(FALSE);

	// RETAIL BUG: The function tests sSound, but it always plays the
	// "SHOGO" resource. It ignores the name that it gets. The only caller
	// (GameDlgProc) gives "SHOGO", thus the result is the same.

	return(PlaySound("SHOGO", hMod, SND_RESOURCE | SND_ASYNC | SND_NODEFAULT));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	DoDisplayDialog   [0x405e20]
//
//	PURPOSE:	Warns one time, makes the display modes, and runs the
//				DISPLAY dialog
//
// ----------------------------------------------------------------------- //

int DoDisplayDialog(HWND hWnd)
{
	if (!g_bDisplayWarned)
	{
		if (ErrorMsg(hWnd, 18, "Shogo", MB_OKCANCEL) != IDOK)
		{
			return(FALSE);
		}

		g_bDisplayWarned = 1;
	}

	if (!g_pDisplayModes)
	{
		g_pDisplayModes = new CDisplayModes;

		if (!g_pDisplayModes->Init("", "autoexec.cfg"))
		{
			return(FALSE);
		}
	}

	if (g_pDisplayModes->m_renderers.GetCount() <= 0)
	{
		ErrorMsg(hWnd, 55, "Shogo", MB_ICONEXCLAMATION);
		return(FALSE);
	}

	g_bDisplaySet = DialogBoxParam(g_hInst, "DISPLAY", hWnd, (DLGPROC)DisplayDlgProc, 0);

	return(g_bDisplaySet);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	DoCustomizeDialog   [0x405f60]
//
//	PURPOSE:	Runs the CUSTOMIZE dialog
//
// ----------------------------------------------------------------------- //

int DoCustomizeDialog(HWND hWnd)
{
	return(DialogBoxParam(g_hInst, "CUSTOMIZE", hWnd, (DLGPROC)CustomizeDlgProc, 0));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	PaintSplash   [0x405f80]
//
//	PURPOSE:	Stretches the splash DIB over the placeholder control
//
// ----------------------------------------------------------------------- //

void PaintSplash(HWND hWnd, BOOL bBackPal)
{
	HWND hCtrl = GetDlgItem(hWnd, 1003);

	if (!g_pDibMgr || !g_pDib || !hCtrl) return;

	RECT rc;
	GetWindowRect(hCtrl, &rc);

	POINT pt;
	pt.x = rc.left;
	pt.y = rc.top;
	ScreenToClient(hWnd, &pt);

	int nX = pt.x;
	int nY = pt.y;
	int nWidth  = rc.right - rc.left - 1;
	int nHeight = rc.bottom - rc.top - 1;

	HDC hDC = g_pDibMgr->GetDC(TRUE, bBackPal);

	SetStretchBltMode(hDC, COLORONCOLOR);

	g_pDib->Blt(hDC, nX, nY, nWidth, nHeight);

	g_pDibMgr->ReleaseDC(hDC);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	ErrorMsg   [0x4060c0]
//
//	PURPOSE:	Displays an error message from the string table
//
// ----------------------------------------------------------------------- //

int ErrorMsg(HWND hWnd, int nStringID, const char* sCaption, UINT nType)
{
	char sText[256];
	strcpy(sText, "Error.");

	LoadString(g_hInst, nStringID, sText, 250);

	return(MessageBox(hWnd, sText, sCaption, nType));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	ErrorMsg   [0x406140]
//
// ----------------------------------------------------------------------- //

int ErrorMsg(HWND hWnd, int nStringID, UINT nType)
{
	return(ErrorMsg(hWnd, nStringID, "Shogo", nType));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	LaunchGame   [0x406160]
//
//	PURPOSE:	Builds the command line and starts CLIENT.EXE
//
// ----------------------------------------------------------------------- //

BOOL LaunchGame(char* sCmdLine, BOOL bMultiplayer)
{
	// Make sure the performance settings have been chosen...

	// RETAIL BUG: The result of the DETAIL dialog is not used. If the
	// user cancels the dialog, the game starts all the same. (NOLF
	// returns FALSE here.)

	if (g_nNumRunsCfg <= 0 || g_nNumRuns <= 0 || g_bRestoreDefaults)
	{
#ifdef SHOGOSRC_MODERN
		// M-1: the direct start keeps the detail settings of
		// autoexec.cfg. The launcher still shows the DETAIL dialog.
		if (!s_bDirectLaunch) DoDetailDialog(NULL);
#else
		DoDetailDialog(NULL);
#endif
	}


	// Make sure we have the game rez file...

	char* sGameRez  = GetGameRezFile();
	char* sSoundRez = GetSoundRezFile();

	if (!sGameRez || sGameRez[0] == '\0')
	{
		ErrorMsg(NULL, 17, "Shogo", MB_ICONEXCLAMATION);
		return(FALSE);
	}


	// Build the command line...

	CString csCmd;
	csCmd = "CLIENT.EXE";
	csCmd += " -windowtitle Shogo";
	csCmd += " -rez ";
	csCmd += sGameRez;

	if (sSoundRez && sSoundRez[0] != '\0')
	{
		csCmd += " -rez ";
		csCmd += sSoundRez;
	}

	csCmd += " -rez Custom";


	// Add the patch rez files...

	if (ExistFile("shogop.rez"))  csCmd += " -rez ShogoP.rez";
	if (ExistFile("shogop2.rez")) csCmd += " -rez ShogoP2.rez";
	if (ExistFile("shogop3.rez")) csCmd += " -rez ShogoP3.rez";
	if (ExistFile("shogop4.rez")) csCmd += " -rez ShogoP4.rez";
	if (ExistFile("shogop5.rez")) csCmd += " -rez ShogoP5.rez";
	if (ExistFile("shogop6.rez")) csCmd += " -rez ShogoP6.rez";
	if (ExistFile("shogop7.rez")) csCmd += " -rez ShogoP7.rez";
	if (ExistFile("shogop8.rez")) csCmd += " -rez ShogoP8.rez";
	if (ExistFile("shogop9.rez")) csCmd += " -rez ShogoP9.rez";
	if (ExistFile("shogot.rez"))  csCmd += " -rez ShogoT.rez";
	if (ExistFile("shogol.rez"))  csCmd += " -rez ShogoL.rez";

	if (bMultiplayer)
	{
		csCmd += " +multiplayer 1";
	}
	else
	{
		csCmd += " +multiplayer 0";
	}

	CString csAdv = GetAdvancedCommands();
	if (csAdv.GetLength() != 0)
	{
		csCmd += " ";
		csCmd += csAdv;
	}

	if (g_bDisplaySet && g_pDisplayModes)
	{
		CString csDisplay = g_pDisplayModes->GetCommands();
		if (csDisplay.GetLength() != 0)
		{
			csCmd += " ";
			csCmd += csDisplay;
		}
	}

	CString csSound = Get3DSoundCommands();
	if (csSound.GetLength() != 0)
	{
		csCmd += " ";
		csCmd += csSound;
	}

	CString csRez = GetCustomRezCommands();
	if (csRez.GetLength() != 0)
	{
		csCmd += csRez;
	}

	if (g_bPerformanceSet)
	{
		CString csPerf;
		csPerf.Format(" ++globaldetail %i", g_nPerformanceLevel);
		csCmd += csPerf;

		if (g_nPerformanceLevel == 0)
		{
			csPerf = " ++Sound16Bit 0";
		}
		else
		{
			csPerf = " ++Sound16Bit 1";
		}
		csCmd += csPerf;
#ifdef SHOGOSRC_MODERN
		// M-24: the game keeps this level, also low.
		csCmd += " ++DetailLayout 1";
#endif
	}

	csCmd += " ";
	csCmd += sCmdLine;
	csCmd += " ";
	csCmd += g_csCommands;


	// Holding SHIFT shows the command line...

	if (GetAsyncKeyState(VK_SHIFT) & 0x80000000)
	{
		if (MessageBox(NULL, csCmd, "Command Line String", MB_OKCANCEL) == IDCANCEL)
		{
			return(FALSE);
		}
	}


	// Start the game...

	STARTUPINFO si;
	GetStartupInfo(&si);

#ifdef SHOGOSRC_MODERN
	// M-B20: retail copies the command line into 1024 bytes with no test
	// of its length. Many custom archives make it longer.
	char* sCmds = csCmd.GetBuffer(0);
#else
	char sCmds[1024];
	strcpy(sCmds, csCmd);
#endif

	PROCESS_INFORMATION pi;

#ifdef SHOGOSRC_MODERN
	// M-1: Client.exe by its full path beside the launcher, from a clean
	// STARTUPINFO (the launcher's own one has what Explorer, a shortcut
	// or Steam started it with). Then stay until the game stops: Steam's
	// overlay and Remote Play think that the game stopped when the
	// program that Steam started stops.
	if (!M1StartGame(sCmds, &si, &pi))
	{
		ErrorMsg(NULL, 6, "Shogo", MB_ICONEXCLAMATION);
		return(FALSE);
	}

	// the launcher's sound stops when the game starts, as in retail,
	// where the launcher stopped
	PlaySound(NULL, NULL, 0);
	if (g_pMusicMgr)
	{
		delete g_pMusicMgr;
		g_pMusicMgr = NULL;
	}

	M1WaitForGame(&pi, s_bDirectLaunch ? &s_nGameExitCode : NULL);
#else
	if (!CreateProcess(NULL, sCmds, NULL, NULL, FALSE, CREATE_DEFAULT_ERROR_MODE | CREATE_NEW_PROCESS_GROUP, NULL, NULL, &si, &pi))
	{
		ErrorMsg(NULL, 6, "Shogo", MB_ICONEXCLAMATION);
		return(FALSE);
	}
#endif

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	DoPreviewDialog   [0x4066b0]
//
//	PURPOSE:	Makes the movie and demo lists from the CD-ROM and runs
//				the applicable preview dialog
//
// ----------------------------------------------------------------------- //

BOOL DoPreviewDialog(HINSTANCE hInst, HWND hWnd)
{
	if (!hInst) return(FALSE);

	char chCdRom;

	{
		CWaitCursor wait;

		chCdRom = FindCdRom();

		if (!chCdRom)
		{
			ErrorMsg(hWnd, 10, "Shogo", MB_ICONEXCLAMATION);
			return(FALSE);
		}
	}

	// CString::operator=(char), not +=: retail calls the strex.obj
	// function (AssignCopy). The two calls have the same bytes here.

	CString csMovies;
	csMovies = chCdRom;
	csMovies += ":\\Previews\\Movies";

	CString csDemos;
	csDemos = chCdRom;
	csDemos += ":\\Previews\\Demos";

	{
		CWaitCursor wait;

		if (g_pMovies)
		{
			delete g_pMovies;
			g_pMovies = NULL;
		}

		g_pMovies = new CPreviewList;

		if (!g_pMovies->Init("Movies.ini", csMovies))
		{
			if (g_pMovies)
			{
				delete g_pMovies;
				g_pMovies = NULL;
			}
		}

		if (g_pDemos)
		{
			delete g_pDemos;
			g_pDemos = NULL;
		}

		g_pDemos = new CPreviewList;

		if (!g_pDemos->Init("Demos.ini", csDemos))
		{
			if (g_pDemos)
			{
				delete g_pDemos;
				g_pDemos = NULL;
			}
		}
	}

	if (!g_pDemos && !g_pMovies)
	{
		ErrorMsg(hWnd, 11, "Shogo", MB_ICONINFORMATION);
		return(FALSE);
	}

	CString csDialog = "PREVIEWS";

	// Two tests in each condition: retail loads both pointers first, and
	// the "MOVIES" test is reached from the "DEMOS" test (0x406a83).

	if (g_pDemos && !g_pMovies)
	{
		csDialog = "DEMOS";
	}
	else if (g_pMovies && !g_pDemos)
	{
		csDialog = "MOVIES";
	}

	DialogBoxParam(hInst, csDialog, hWnd, (DLGPROC)PreviewDlgProc, 0);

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

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	PreviewDlgProc   [0x406bb0]
//
//	PURPOSE:	Dialog procedure for the PREVIEWS, MOVIES and DEMOS dialogs
//
// ----------------------------------------------------------------------- //

BOOL CALLBACK PreviewDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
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

			HWND hList = GetDlgItem(hWnd, 1006);
			if (hList && g_pMovies)
			{
				g_pMovies->FillListBox(hList);
			}

			hList = GetDlgItem(hWnd, 1008);
			if (hList && g_pDemos)
			{
				g_pDemos->FillListBox(hList);
			}

			return(TRUE);
		}

		case WM_COMMAND:
		{
			if (wParam == 1)
			{
				EndDialog(hWnd, 0);
				return(TRUE);
			}

			if (wParam == 2)
			{
				EndDialog(hWnd, 0);
				return(TRUE);
			}

			if (wParam == 1002)
			{
				if (!g_pMovies) break;

				g_pMovies->RunSelected(GetDlgItem(hWnd, 1006));
				break;
			}

			if (wParam == 1004)
			{
				if (!g_pDemos) break;

				g_pDemos->RunSelected(GetDlgItem(hWnd, 1008));
				break;
			}

			UINT nCode = HIWORD(wParam);
			if (nCode == LBN_DBLCLK)
			{
				if ((wParam & 0xffff) == 1006)
				{
					SendMessage(hWnd, WM_COMMAND, 1002, 0);
				}
				else if ((wParam & 0xffff) == 1008)
				{
					SendMessage(hWnd, WM_COMMAND, 1004, 0);
				}
			}

			break;
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	DisplayDlgProc   [0x406d40]
//
//	PURPOSE:	Dialog procedure for the DISPLAY dialog
//
// ----------------------------------------------------------------------- //

BOOL CALLBACK DisplayDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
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

			if (g_pDisplayModes)
			{
				g_pDisplayModes->FillLists(GetDlgItem(hWnd, 1034),
					GetDlgItem(hWnd, 1032), GetDlgItem(hWnd, 1033));

				g_pDisplayModes->UpdateLists(GetDlgItem(hWnd, 1034),
					GetDlgItem(hWnd, 1032), GetDlgItem(hWnd, 1033));
			}

			return(TRUE);
		}

		case WM_COMMAND:
		{
			if (wParam == 1)
			{
				if (g_pDisplayModes)
				{
					g_pDisplayModes->UpdateLists(GetDlgItem(hWnd, 1034),
						GetDlgItem(hWnd, 1032), GetDlgItem(hWnd, 1033));
				}

				EndDialog(hWnd, 1);
				return(TRUE);
			}

			if (wParam == 2)
			{
				if (g_pDisplayModes)
				{
					g_pDisplayModes->m_pCurRenderer = NULL;
				}

				EndDialog(hWnd, 0);
				return(TRUE);
			}

			if (HIWORD(wParam) == LBN_SELCHANGE)
			{
				if (g_pDisplayModes)
				{
					g_pDisplayModes->UpdateLists(GetDlgItem(hWnd, 1034),
						GetDlgItem(hWnd, 1032), GetDlgItem(hWnd, 1033));
				}
			}

			return(TRUE);
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	HitTest   [0x406ea0]
//
//	PURPOSE:	Finds the web link under the mouse, and sets the cursor
//
// ----------------------------------------------------------------------- //

int HitTest(HWND hWnd, UINT nFlags, int x, int y)
{
	if (!hWnd) return(0);

	if (x >= g_rcWebLith.left && x <= g_rcWebLith.right &&
		y >= g_rcWebLith.top && y <= g_rcWebLith.bottom)
	{
		if (nFlags & 1)
		{
			if (g_hCursorClick) SetCursor(g_hCursorClick);
		}
		else
		{
			if (g_hCursorHand) SetCursor(g_hCursorHand);
		}

		return(1);
	}

	if (x >= g_rcWebShogo.left && x <= g_rcWebShogo.right &&
		y >= g_rcWebShogo.top && y <= g_rcWebShogo.bottom)
	{
		if (nFlags & 1)
		{
			if (g_hCursorClick) SetCursor(g_hCursorClick);
		}
		else
		{
			if (g_hCursorHand) SetCursor(g_hCursorHand);
		}

		return(2);
	}

	SetCursor(g_hCursorArrow);

	return(0);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	ParseAutoexec   [0x406f70]
//
//	PURPOSE:	Pulls the UseDx6Commands and NumRuns settings back out of
//				autoexec.cfg
//
// ----------------------------------------------------------------------- //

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

#ifdef SHOGOSRC_MODERN
			CopyConfigValue(sDx6, sizeof(sDx6), pPos);	// M-B20
#else
			strcpy(sDx6, pPos);

			char* pEnd = &sDx6[strlen(sDx6) - 1];
			while ((*pEnd == '"' || *pEnd == '\n') && pEnd > sDx6)
			{
				pEnd--;
			}

			pEnd[1] = '\0';
#endif

			bDx6 = TRUE;
		}
		else if (strnicmp(pPos, "NumRuns", 7) == 0)
		{
			pPos += 7;
			while (*pPos == '"' || *pPos == ' ')
			{
				pPos++;
			}

#ifdef SHOGOSRC_MODERN
			CopyConfigValue(sNumRuns, sizeof(sNumRuns), pPos);	// M-B20
#else
			strcpy(sNumRuns, pPos);

			char* pEnd = &sNumRuns[strlen(sNumRuns) - 1];
			while ((*pEnd == '"' || *pEnd == '\n') && pEnd > sNumRuns)
			{
				pEnd--;
			}

			pEnd[1] = '\0';
#endif

			bNumRuns = TRUE;
		}

		if (bDx6 && bNumRuns) break;
	}

	// RETAIL BUG: the UseDx6Commands value (sDx6) is read but not used.

	g_nNumRunsCfg = atoi(sNumRuns);

	fclose(pFile);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	DoDetailDialog   [0x4071c0]
//
//	PURPOSE:	Runs the performance/detail settings dialog
//
// ----------------------------------------------------------------------- //

int DoDetailDialog(HWND hWnd)
{
	return(DialogBoxParam(g_hInst, "DETAIL", hWnd, (DLGPROC)DetailDlgProc, 0));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	DoAdvancedDialog   [0x4071e0]
//
//	PURPOSE:	Runs the advanced options dialog, warning the user the
//				first time
//
// ----------------------------------------------------------------------- //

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


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	LoadCommands   [0x407250]
//
//	PURPOSE:	Loads the persisted extra command-line string
//
// ----------------------------------------------------------------------- //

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


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	InitCommandControls   [0x4072c0]
//
//	PURPOSE:	Seeds the advanced dialog's command-line controls from the
//				registry
//
// ----------------------------------------------------------------------- //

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


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	SaveCommandControls   [0x407350]
//
//	PURPOSE:	Persists the advanced dialog's command-line settings
//
// ----------------------------------------------------------------------- //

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


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	DetailDlgProc   [0x4073e0]
//
//	PURPOSE:	Dialog procedure for the performance/detail settings dialog
//
// ----------------------------------------------------------------------- //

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


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	AdvancedDlgProc   [0x4074c0]
//
//	PURPOSE:	Dialog procedure for the advanced options dialog
//
// ----------------------------------------------------------------------- //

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
			CheckDlgButton(hWnd, 1060, g_bEnableTjuncs != 0);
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
				g_bEnableTjuncs     = IsDlgButtonChecked(hWnd, 1060) == 1;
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


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	GetAdvancedCommands   [0x407900]
//
//	PURPOSE:	Builds the console-variable command line implied by the
//				advanced options check boxes
//
// ----------------------------------------------------------------------- //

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

	if (g_bEnableTjuncs)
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



// EOF...
