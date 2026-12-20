/****************************************************************************
;
;	 MODULE:		GAMEDLG (.CPP)
;
;	PURPOSE:		The main SHOGO dialog, the installer and the game launch
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Shogo.exe 0x405340 .. 0x406f70. The order of the functions is the
// retail order:
//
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
//
// NOLF's launcher has these functions in the same order, between its
// RunProgram and ParseAutoexec. Thus the retail source was probably one
// file, launcher.cpp, from 0x404a10 to the end of ParseAutoexec
// (0x406f70 ..). NOLF's reconstruction divides it into gamedlg.cpp,
// gamehelp.cpp, cdcheck.cpp, dlgconfig.cpp, dlgdisplay.cpp and
// preview.cpp. We keep the name gamedlg.cpp for this part.


// Includes...

#include "StdAfx.h"
#include "mmsystem.h"
#include "shellapi.h"
#include "RezFind.h"
#include "preview.h"


// Defined in other files (to headers at integration)...

class CDibPal										// library code (DibMgr)
{
public:
	HPALETTE	GetHandle() { return(m_hPal); }

private:
	HPALETTE	m_hPal;								// +0x00
};

typedef struct DIB_BMI256_struct
{
	BITMAPINFOHEADER	hdr;
	RGBQUAD				colors[256];

} DIB_BMI256;

class CDib											// library code (DibMgr)
{
public:
	int			Blt(HDC hDC, int xDst, int yDst, int cxWidth, int cyHeight);

private:
	DIB_BMI256	m_bmi;								// +0x000
	HBITMAP		m_hBmp;								// +0x428
	BYTE*		m_pBytes;							// +0x42c
	DWORD*		m_pLines;							// +0x430
	DWORD		m_dwFlags;							// +0x434
	int			m_nWidth;							// +0x438
	int			m_nHeight;							// +0x43c
	int			m_nDepth;							// +0x440
};

inline int CDib::Blt(HDC hDC, int xDst, int yDst, int cxWidth, int cyHeight)
{
	if (m_nDepth == 8)
	{
		return(StretchDIBits(hDC,
				 xDst, yDst, cxWidth, cyHeight,
				 0, 0, m_nWidth, m_nHeight,
				 m_pBytes, (BITMAPINFO*)&m_bmi, DIB_PAL_COLORS, SRCCOPY));
	}
	else
	{
		return(StretchDIBits(hDC,
				 xDst, yDst, cxWidth, cyHeight,
				 0, 0, m_nWidth, m_nHeight,
				 m_pBytes, (BITMAPINFO*)&m_bmi, DIB_RGB_COLORS, SRCCOPY));
	}
}

class CDibMgr										// library code (DibMgr)
{
public:
	CDibMgr();
	~CDibMgr() { Term(); }

	BOOL		Init(HINSTANCE hInst, HWND hWnd, DWORD flags = 0);	// 0x4168b0
	void		Term();												// 0x4168d0

	void		SetCurPal(CDibPal* pPal) { m_pCurPal = pPal; }

	CDib*		AddDib(const char* sFile, DWORD flags = 0);			// 0x416970
	CDibPal*	AddPal(const char* sFile, DWORD flags = 0);			// 0x416a70

	HDC			GetDC(BOOL bPrep = TRUE, BOOL bBackPal = FALSE);
	void		ReleaseDC(HDC hDC);

private:
	HINSTANCE	m_hInst;							// +0x00
	HWND		m_hWnd;								// +0x04
	DWORD		m_dwFlags;							// +0x08
	HPALETTE	m_hOldPal;							// +0x0c
	CPtrList	m_collDibs;							// +0x10
	CPtrList	m_collPals;							// +0x2c
	CDibPal*	m_pCurPal;							// +0x48
};

inline CDibMgr::CDibMgr()
{
	m_hInst   = NULL;
	m_hWnd    = NULL;
	m_dwFlags = 0;
	m_pCurPal = NULL;
	m_hOldPal = NULL;
}

inline HDC CDibMgr::GetDC(BOOL bPrep, BOOL bBackPal)
{
	HDC hDC = ::GetDC(m_hWnd);
	if (bPrep && hDC && m_pCurPal)
	{
		m_hOldPal = SelectPalette(hDC, m_pCurPal->GetHandle(), bBackPal);
		RealizePalette(hDC);
	}
	return(hDC);
}

inline void CDibMgr::ReleaseDC(HDC hDC)
{
	if (m_hOldPal)
	{
		SelectPalette(hDC, m_hOldPal, FALSE);
		m_hOldPal = NULL;
	}
	::ReleaseDC(m_hWnd, hDC);
}

class CMusicMgr										// library code (MIDI music, 0x417f40 ..)
{
public:
	CMusicMgr() { m_n30 = 0; m_n34 = 0; }
	~CMusicMgr() { Term(); }

	BOOL		Init(HINSTANCE hInst, HWND hWnd, DWORD dwFlags);	// 0x417f40
	void		Term();												// 0x417f90
	void		OnNotify(WPARAM wParam, LPARAM lParam);				// 0x418050

	CObArray	m_aSongs;							// +0x00
	CMapPtrToPtr	m_map;							// +0x14
	int			m_n30;								// +0x30
	int			m_n34;								// +0x34
	int			m_n38;								// +0x38
	int			m_n3c;								// +0x3c
};

class CRegistry										// library code (0x416560 ..)
{
public:
	CRegistry() { m_bInitialized = FALSE; }
	~CRegistry() { Term(); }

	BOOL		Init();																// 0x416560
	void		Term();																// 0x416580
	BOOL		OpenKey(HKEY hRootKey, const char* sKey1, const char* sKey2 = NULL,
					const char* sKey3 = NULL, const char* sKey4 = NULL, const char* sKey5 = NULL,
					const char* sKey6 = NULL, const char* sKey7 = NULL, const char* sKey8 = NULL,
					const char* sKey9 = NULL);										// 0x416650
	BOOL		GetString(const char* sValue, char* sBuf, DWORD* pBufSize);			// 0x4165e0

private:
	BOOL		m_bInitialized;						// +0x00
	HKEY		m_hKey;								// +0x04
	CString		m_csKey;							// +0x08
};

class CDisplayModes									// dlgdisplay.cpp
{
public:
	CDisplayModes() { m_pCurRenderer = NULL; }
	~CDisplayModes() { Term(); }

	BOOL		Init(const char* sDir, const char* sFile);					// 0x4029c0
	void		Term();														// 0x402a70
	BOOL		UpdateLists(HWND hRenderer, HWND hCard, HWND hMode);		// 0x403460
	BOOL		FillLists(HWND hRenderer, HWND hCard, HWND hMode);			// 0x403580
	CString		GetCommands();												// 0x403610

	CString		m_csRenderDll;						// +0x00
	CPtrList	m_renderers;						// +0x04
	void*		m_pCurRenderer;						// +0x20
	POSITION	m_pos;								// +0x24
};

BOOL	ExistFile(const char* sFile);				// 0x4011a0 cdcheck.cpp
char	FindCdRom();								// 0x4011f0 cdcheck.cpp
BOOL	CALLBACK CustomizeDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);	// 0x4013f0 dlgcustom.cpp
CString	GetCustomRezCommands();						// 0x401e50 dlgcustom.cpp
BOOL	RunProgram(const char* sDir, const char* sFile);	// 0x405270 launcher.cpp
int		DoDetailDialog(HWND hWnd);					// 0x4071c0 dlgconfig.cpp
int		DoAdvancedDialog(HWND hWnd);				// 0x4071e0 dlgconfig.cpp
CString	GetAdvancedCommands();						// 0x407900 dlgconfig.cpp
CString	Get3DSoundCommands();						// 0x408120 dlgsound.cpp

extern	CString			g_csCommands;				// 0x436c10 launcher.cpp
extern	char			g_sCdRomPath[64];			// 0x436d28 launcher.cpp
extern	HINSTANCE		g_hInst;					// 0x436d78 launcher.cpp
extern	CDibMgr*		g_pDibMgr;					// 0x436d7c launcher.cpp
extern	CDibPal*		g_pPal;						// 0x436d80 launcher.cpp
extern	CDib*			g_pDib;						// 0x436d84 launcher.cpp
extern	CMusicMgr*		g_pMusicMgr;				// 0x436d88 launcher.cpp
extern	CPreviewList*	g_pMovies;					// 0x436d90 launcher.cpp
extern	CPreviewList*	g_pDemos;					// 0x436d94 launcher.cpp
extern	CDisplayModes*	g_pDisplayModes;			// 0x436d98 launcher.cpp
extern	HCURSOR			g_hCursorHand;				// 0x436d9c launcher.cpp
extern	HCURSOR			g_hCursorClick;				// 0x436da0 launcher.cpp
extern	HCURSOR			g_hCursorArrow;				// 0x436da4 launcher.cpp
extern	int				g_bPerformanceSet;			// 0x436dac dlgconfig.cpp
extern	int				g_bDisplayWarned;			// 0x436db4 launcher.cpp
extern	int				g_nNumRuns;					// 0x436db8 launcher.cpp
extern	int				g_nNumRunsCfg;				// 0x436dbc dlgconfig.cpp
extern	int				g_nPerformanceLevel;		// 0x436dc0 dlgconfig.cpp
extern	int				g_bRestoreDefaults;			// 0x436e00 dlgconfig.cpp


// Globals...

RECT	g_rcWebShogo;								// 0x436d18 - www.shogo-mad.com
RECT	g_rcWebLith;								// 0x436d68 - www.lith.com
int		g_bDisplaySet;								// 0x436da8
int		g_bActive;									// 0x436e04


// Prototypes...

BOOL	RunUninstall();
BOOL	RunSetup();
BOOL	ExistFileInDir(const char* sDir, const char* sFile);
BOOL	PlayMusic(const char* sSound);
int		DoDisplayDialog(HWND hWnd);
int		DoCustomizeDialog(HWND hWnd);
void	PaintSplash(HWND hWnd, BOOL bBackPal);
int		ErrorMsg(HWND hWnd, int nStringID, const char* sCaption, UINT nType);
int		ErrorMsg(HWND hWnd, int nStringID, UINT nType);
BOOL	LaunchGame(char* sCmdLine, BOOL bMultiplayer);
BOOL	DoPreviewDialog(HINSTANCE hInst, HWND hWnd);
BOOL	CALLBACK PreviewDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL	CALLBACK DisplayDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
int		HitTest(HWND hWnd, UINT nFlags, int x, int y);


// Functions...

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
	char sCmd[255];
	memset(sCmd, 0, 255);

	DWORD dwSize = 250;

	CRegistry reg;

	if (!reg.Init())
	{
		return(FALSE);
	}

	if (!reg.OpenKey(HKEY_LOCAL_MACHINE, "SOFTWARE", "Microsoft", "Windows", "CurrentVersion", "Uninstall", "Shogo", NULL, NULL, NULL))
	{
		return(FALSE);
	}

	if (!reg.GetString("UninstallString", sCmd, &dwSize))
	{
		return(FALSE);
	}

	if (sCmd[0] != '\0')
	{
		if (RunProgram("", sCmd))
		{
			return(TRUE);
		}
	}

	return(FALSE);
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
		DoDetailDialog(NULL);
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

	char sCmds[1024];
	strcpy(sCmds, csCmd);

	PROCESS_INFORMATION pi;

	if (!CreateProcess(NULL, sCmds, NULL, NULL, FALSE, CREATE_DEFAULT_ERROR_MODE | CREATE_NEW_PROCESS_GROUP, NULL, NULL, &si, &pi))
	{
		ErrorMsg(NULL, 6, "Shogo", MB_ICONEXCLAMATION);
		return(FALSE);
	}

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

	CString csMovies;
	csMovies += chCdRom;
	csMovies += ":\\Previews\\Movies";

	CString csDemos;
	csDemos += chCdRom;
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


// EOF...
