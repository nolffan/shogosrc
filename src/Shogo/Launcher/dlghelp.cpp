/****************************************************************************
;
;	 MODULE:		DLGHELP (.CPP)
;
;	PURPOSE:		The advanced options help dialog (ADV_HELP) and the
;					3D card notes dialog (ADV_3D)
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Shogo.exe 0x403ad0 .. 0x4040c2. The two dialogs use one list box (1072)
// and one edit box (1070). The item data of each list entry is the string
// table id of its help text. NOLF's dlghelp.cpp is a descendant of this
// file. Differences from NOLF: AddHelpItem has no name string id, and the
// lists have other entries.


// Includes...

#include "StdAfx.h"
#include "launcher.h"


// Defines...

#define IDC_HELPTEXT	1070
#define IDC_HELPLIST	1072


// Globals...

// The retail .bss has 20000 bytes at 0x431c28, between "" of
// dlgdisplay.obj (0x431c20) and g_nHelpSel. No code in the image uses
// them. Possibly they are a buffer of a function that the linker
// removed. They are in dlgdisplay.obj or in dlghelp.obj: the evidence
// does not tell which. This array keeps the retail layout (the compiler
// aligns it on 8 bytes, thus 0x431c28). VC5 puts the variables without
// an initialiser before the variables with one, thus it comes first.

char	g_aUnknownBss[20000];							// 0x431c28 - not used

int		g_nHelpSel = 0;									// 0x436a48


// Prototypes...

BOOL	Init3DCardList(HWND hWnd);
BOOL	InitAdvOptList(HWND hWnd);
BOOL	AddHelpItem(HWND hList, const char* sName, int nHelpID);
BOOL	UpdateHelpText(HWND hWnd);


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	AdvHelpDlgProc
//
//	PURPOSE:	Dialog procedure for the advanced options help dialog
//				(0x403ad0)
//
// ----------------------------------------------------------------------- //

BOOL CALLBACK AdvHelpDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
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

			InitAdvOptList(hWnd);

			return(TRUE);
		}

		case WM_COMMAND:
		{
			if (wParam == IDOK)
			{
				if (g_pRegMgr)
				{
					g_pRegMgr->Set("AdvOptSel", g_nHelpSel);
				}

				EndDialog(hWnd, 1);
				return(TRUE);
			}
			else if (wParam == IDCANCEL)
			{
				EndDialog(hWnd, 0);
				return(TRUE);
			}
			else if (HIWORD(wParam) == LBN_SELCHANGE)
			{
				UpdateHelpText(hWnd);
				return(TRUE);
			}

			return(TRUE);
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	Adv3DDlgProc
//
//	PURPOSE:	Dialog procedure for the 3D card notes dialog (0x403ba0)
//
// ----------------------------------------------------------------------- //

BOOL CALLBACK Adv3DDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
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

			Init3DCardList(hWnd);

			return(TRUE);
		}

		case WM_COMMAND:
		{
			if (wParam == IDOK)
			{
				if (g_pRegMgr)
				{
					g_pRegMgr->Set("3DCardSel", g_nHelpSel);
				}

				EndDialog(hWnd, 1);
				return(TRUE);
			}
			else if (wParam == IDCANCEL)
			{
				EndDialog(hWnd, 0);
				return(TRUE);
			}
			else if (HIWORD(wParam) == LBN_SELCHANGE)
			{
				UpdateHelpText(hWnd);
				return(TRUE);
			}

			return(TRUE);
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	Init3DCardList
//
//	PURPOSE:	Fills the 3D card list (0x403c70)
//
// ----------------------------------------------------------------------- //

BOOL Init3DCardList(HWND hWnd)
{
	if (!hWnd) return(FALSE);

	HWND hList = GetDlgItem(hWnd, IDC_HELPLIST);
	if (!hList) return(FALSE);

	SendMessage(hList, LB_RESETCONTENT, 0, 0);

	AddHelpItem(hList, "3DFX Voodoo1", 21);
	AddHelpItem(hList, "3DFX Voodoo2", 22);
	AddHelpItem(hList, "3DFX Banshee", 23);
	AddHelpItem(hList, "Intel i740", 24);
	AddHelpItem(hList, "Matrox G200", 25);
	AddHelpItem(hList, "Matrox M3D", 35);
	AddHelpItem(hList, "Matrox MGA", 36);
	AddHelpItem(hList, "nVidia Riva TNT", 26);
	AddHelpItem(hList, "nVidia Riva 128", 27);
	AddHelpItem(hList, "ATI Rage Pro", 28);
	AddHelpItem(hList, "ATI Rage 128", 56);
	AddHelpItem(hList, "3DLabs Permedia2", 29);
	AddHelpItem(hList, "Rendition V1000", 37);
	AddHelpItem(hList, "Rendition V2x00", 31);
	AddHelpItem(hList, "S3 Savage", 32);
	AddHelpItem(hList, "S3 Virge", 34);

	DWORD dwSel = 0;
	if (g_pRegMgr)
	{
		dwSel = g_pRegMgr->Get("3DCardSel", dwSel);
	}

	SendMessage(hList, LB_SETCURSEL, dwSel, 0);

	UpdateHelpText(hWnd);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	InitAdvOptList
//
//	PURPOSE:	Fills the advanced options list (0x403de0)
//
// ----------------------------------------------------------------------- //

BOOL InitAdvOptList(HWND hWnd)
{
	if (!hWnd) return(FALSE);

	HWND hList = GetDlgItem(hWnd, IDC_HELPLIST);
	if (!hList) return(FALSE);

	SendMessage(hList, LB_RESETCONTENT, 0, 0);

	AddHelpItem(hList, "Disable sound", 38);
	AddHelpItem(hList, "Disable music", 39);
	AddHelpItem(hList, "Disable movies ", 40);
	AddHelpItem(hList, "Disable light mapping", 41);
	AddHelpItem(hList, "Disable fog", 42);
	AddHelpItem(hList, "Disable line systems", 43);
	AddHelpItem(hList, "Disable model full brights", 44);
	AddHelpItem(hList, "Disable DirectX6 commands", 45);
	AddHelpItem(hList, "Disable joysticks", 46);
	AddHelpItem(hList, "Enable optimized surfaces", 47);
	AddHelpItem(hList, "Enable poly gap fixing", 48);
	AddHelpItem(hList, "Enable triple buffering", 49);
	AddHelpItem(hList, "Enable mipmap sharpening", 50);
	AddHelpItem(hList, "Enable software pixel doubling", 51);
	AddHelpItem(hList, "Enable single-pass multi-texturing", 71);
	AddHelpItem(hList, "Restore factory defaults", 52);
	AddHelpItem(hList, "Command-line", 53);

	DWORD dwSel = 0;
	if (g_pRegMgr)
	{
		dwSel = g_pRegMgr->Get("AdvOptSel", dwSel);
	}

	SendMessage(hList, LB_SETCURSEL, dwSel, 0);

	UpdateHelpText(hWnd);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	AddHelpItem
//
//	PURPOSE:	Adds one list entry. The item data is the string table id
//				of its help text (0x403f60)
//
// ----------------------------------------------------------------------- //

BOOL AddHelpItem(HWND hList, const char* sName, int nHelpID)
{
	if (!hList) return(FALSE);

	int nIndex = SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)sName);
	if (nIndex == LB_ERR) return(FALSE);

	SendMessage(hList, LB_SETITEMDATA, nIndex, nHelpID);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	UpdateHelpText
//
//	PURPOSE:	Puts the help text of the selected entry in the edit box.
//				The string table has bare newlines, so this function
//				changes each one to CR LF (0x403fb0)
//
// ----------------------------------------------------------------------- //

BOOL UpdateHelpText(HWND hWnd)
{
	char sText[2048];
	char sBuf[2048];

	if (!hWnd) return(FALSE);

	HWND hList = GetDlgItem(hWnd, IDC_HELPLIST);
	if (!hList) return(FALSE);

	int nIndex = SendMessage(hList, LB_GETCURSEL, 0, 0);
	if (nIndex == LB_ERR) return(FALSE);

	int nHelpID = SendMessage(hList, LB_GETITEMDATA, nIndex, 0);
	if (nHelpID == LB_ERR) return(FALSE);

	g_nHelpSel = nIndex;

	if (!LoadString(g_hInst, nHelpID, sBuf, 2000)) return(FALSE);

	int nLen = strlen(sBuf);
	int nPos = 0;

	for (int i = 0; i < nLen; i++)
	{
		if (sBuf[i] == '\n')
		{
			sText[nPos] = '\r';
			nPos++;
		}

		sText[nPos] = sBuf[i];
		nPos++;
	}

	sText[nPos] = '\0';

	SetDlgItemText(hWnd, IDC_HELPTEXT, sText);

	return(TRUE);
}


// EOF...
