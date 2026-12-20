/****************************************************************************
;
;	 MODULE:		LAUNCHER (.H)
;
;	PURPOSE:		Shogo.exe launcher - the shared declarations
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// This header has the globals and the functions that more than one file
// uses. The classes of a file are in the header of that file
// (dlgdisplay.h, dlgsound.h, preview.h). The library classes are in
// src/lithshared/ (RegMgr and RegMgr32 through StdAfx.h; DibMgr and
// MusicMgr in launcher.cpp). The retail address of each item is in its comment.
//
// The control ids and the string ids are numbers in the code (as in the
// retail source). No two files use the same id for a different purpose.

#ifndef _LAUNCHER_H_
#define _LAUNCHER_H_


// Forward declarations...

class CRegMgr;
class CDibMgr;
class CDib;
class CDibPal;
class CMusicMgr;
class CPreviewList;
class CDisplayModes;


// Globals (launcher.cpp)...

extern	CWinApp			theApp;						// 0x436b50
extern	CString			g_csCommands;				// 0x436c10
extern	char			g_sDir[256];				// 0x436c18
extern	char			g_sCdRomPath[64];			// 0x436d28
extern	HINSTANCE		g_hInst;					// 0x436d78
extern	CDibMgr*		g_pDibMgr;					// 0x436d7c
extern	CDibPal*		g_pPal;						// 0x436d80
extern	CDib*			g_pDib;						// 0x436d84
extern	CMusicMgr*		g_pMusicMgr;				// 0x436d88
extern	CRegMgr*		g_pRegMgr;					// 0x436d8c
extern	CPreviewList*	g_pMovies;					// 0x436d90
extern	CPreviewList*	g_pDemos;					// 0x436d94
extern	CDisplayModes*	g_pDisplayModes;			// 0x436d98
extern	HCURSOR			g_hCursorHand;				// 0x436d9c
extern	HCURSOR			g_hCursorClick;				// 0x436da0
extern	HCURSOR			g_hCursorArrow;				// 0x436da4


// Prototypes (cdcheck.cpp)...

BOOL	CheckCd(HWND hWnd);																	// 0x401000
BOOL	ExistFile(const char* sFile);														// 0x4011a0
char	FindCdRom();																		// 0x4011f0


// Prototypes (dlgcustom.cpp)...

BOOL	CALLBACK CustomizeDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);		// 0x4013f0
void	LoadRezFiles();																		// 0x401cd0
CString	GetCustomRezCommands();																// 0x401e50


// Prototypes (dlghelp.cpp)...

BOOL	CALLBACK AdvHelpDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);		// 0x403ad0
BOOL	CALLBACK Adv3DDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);			// 0x403ba0


// Prototypes (launcher.cpp)...

BOOL	RunProgram(const char* sDir, const char* sFile);									// 0x405270
int		ErrorMsg(HWND hWnd, int nStringID, const char* sCaption, UINT nType);				// 0x4060c0
int		ErrorMsg(HWND hWnd, int nStringID, UINT nType);										// 0x406140


// EOF...

#endif
