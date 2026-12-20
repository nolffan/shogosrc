/****************************************************************************
;
;	 MODULE:		DLGCUSTOM (.CPP)
;
;	PURPOSE:		The CUSTOMIZE dialog: the custom .rez files
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Shogo.exe 0x4013b0 .. 0x401f30. The user selects .rez files from the
// Custom directory. The launcher gives them to the game with "-rez".
// The selection is kept in the registry ("Save Rez Files", "Rez Files").
// This is the earlier form of NOLF's dlgcustom.cpp: SaveRezFiles and
// LoadRezFiles use a local CRegMgr object, not the global pointer.
//
// 0x4013b0 .. 0x4013e0 are the compiler's static object functions for
// g_lstRezFiles (constructor, atexit registration, destructor).


// Includes...

#include "StdAfx.h"
#include "direct.h"
#include "io.h"


// Defined in other files (to headers at integration)...

extern HINSTANCE	g_hInst;						// 0x436d78 (bss)

int		ErrorMsg(HWND hWnd, int nStringID, UINT nType);	// 0x406140

class CRegMgr										// library code (RegMgr)
{
public:
	CRegMgr() { m_bInitialized = FALSE; };
	~CRegMgr() { Term(); };
	BOOL	Init(const char* sCompany, const char* sApp, const char* sVersion, const char* sSubKey = NULL, HANDLE hRootKey = HKEY_LOCAL_MACHINE, char* sRoot2 = NULL);	// 0x4161f0
	void	Term();																													// 0x416310
	BOOL	Set(const char* sKey, const char* sValue);																				// 0x416390
	BOOL	Set(const char* sKey, DWORD nValue);																					// 0x4163f0
	char*	Get(const char* sKey, char* sBuf, UINT& nBufSize, const char* sDef = NULL);												// 0x416430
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


// Globals...

CStringList	g_lstRezFiles;							// 0x431c00 (bss)
int			g_bSaveRezFiles;						// 0x431c1c (bss)


// Prototypes...

int		FillAvailableRezList(HWND hList);
int		FillSelectedRezList(HWND hList);
BOOL	AddSelectedRez(HWND hAvail, HWND hSel);
BOOL	RemoveSelectedRez(HWND hAvail, HWND hSel);
BOOL	IsRezInList(HWND hList, const char* sRez);
BOOL	CanAddRez(HWND hAvail, HWND hSel);
BOOL	CanRemoveRez(HWND hAvail, HWND hSel);
void	UpdateRezButtons(HWND hWnd);
int		SaveRezList(HWND hList);
void	SaveRezFiles(HWND hWnd);
void	LoadRezFiles();


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CustomizeDlgProc   [0x4013f0]
//
//	PURPOSE:	Dialog proc for the CUSTOMIZE dialog
//
// ----------------------------------------------------------------------- //

BOOL CALLBACK CustomizeDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
		case WM_INITDIALOG:
		{
			LoadRezFiles();

			HICON hIcon = LoadIcon(g_hInst, "ICON");
			if (hIcon) SendMessage(hWnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);

			if (FillAvailableRezList(GetDlgItem(hWnd, 1039)) <= 0)
			{
				ErrorMsg(hWnd, 16, 0);
				EndDialog(hWnd, 0);
			}
			else
			{
				FillSelectedRezList(GetDlgItem(hWnd, 1040));
				UpdateRezButtons(hWnd);
			}

			CheckDlgButton(hWnd, 1043, g_bSaveRezFiles != 0);
			return(TRUE);
		}

		case WM_COMMAND:
		{
			if (wParam == IDOK)
			{
				SaveRezList(GetDlgItem(hWnd, 1040));
				SaveRezFiles(hWnd);
				EndDialog(hWnd, 1);
				return(TRUE);
			}

			if (wParam == IDCANCEL)
			{
				EndDialog(hWnd, 0);
				return(TRUE);
			}

			if (wParam == 1037) goto AddRez;
			if (wParam == 1038) goto RemoveRez;

			if (HIWORD(wParam) == LBN_SELCHANGE)
			{
				UpdateRezButtons(hWnd);
				return(TRUE);
			}

			if (HIWORD(wParam) == LBN_DBLCLK)
			{
				if (LOWORD(wParam) == 1039)
				{
AddRez:
					AddSelectedRez(GetDlgItem(hWnd, 1039), GetDlgItem(hWnd, 1040));
					UpdateRezButtons(hWnd);
					return(TRUE);
				}

				if (LOWORD(wParam) == 1040)
				{
RemoveRez:
					RemoveSelectedRez(GetDlgItem(hWnd, 1039), GetDlgItem(hWnd, 1040));
					UpdateRezButtons(hWnd);
					return(TRUE);
				}
			}

			return(TRUE);
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	FillAvailableRezList   [0x4015c0]
//
//	PURPOSE:	Adds each .rez file in the Custom directory to the list.
//				Returns the number of files.
//
// ----------------------------------------------------------------------- //

int FillAvailableRezList(HWND hList)
{
	if (!hList) return(0);

	SendMessage(hList, LB_RESETCONTENT, 0, 0);

	if (_chdir("Custom") != 0) return(0);

	long hFind;
	struct _finddata_t fileinfo;

	hFind = _findfirst("*.rez", &fileinfo);
	if (hFind == -1)
	{
		_chdir("..");
		return(0);
	}

	SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)fileinfo.name);
	int  nCount = 1;
	BOOL bLoop  = TRUE;

	while (bLoop)
	{
		if (_findnext(hFind, &fileinfo) != 0)
		{
			bLoop = FALSE;
		}
		else
		{
			SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)fileinfo.name);
			nCount++;
		}
	}

	_chdir("..");

	return(nCount);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	FillSelectedRezList   [0x4016b0]
//
//	PURPOSE:	Adds each file of g_lstRezFiles to the list
//
// ----------------------------------------------------------------------- //

int FillSelectedRezList(HWND hList)
{
	if (!hList) return(0);

	SendMessage(hList, LB_RESETCONTENT, 0, 0);

	int nCount = 0;
	POSITION pos = g_lstRezFiles.GetHeadPosition();

	while (pos)
	{
		CString csRez = g_lstRezFiles.GetNext(pos);
		SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)(const char*)csRez);
		nCount++;
	}

	return(nCount);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	AddSelectedRez   [0x401760]
//
//	PURPOSE:	Adds the selected file of hAvail to hSel
//
// ----------------------------------------------------------------------- //

BOOL AddSelectedRez(HWND hAvail, HWND hSel)
{
	if (!hAvail) return(FALSE);
	if (!hSel) return(FALSE);

	int nIndex = SendMessage(hAvail, LB_GETCURSEL, 0, 0);
	if (nIndex == LB_ERR) return(FALSE);

	char sRez[256];
	if (SendMessage(hAvail, LB_GETTEXT, nIndex, (LPARAM)sRez) == LB_ERR) return(FALSE);

	if (IsRezInList(hSel, sRez)) return(TRUE);

	return(SendMessage(hSel, LB_ADDSTRING, 0, (LPARAM)sRez) != LB_ERR);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	RemoveSelectedRez   [0x401820]
//
//	PURPOSE:	Removes the selected file from hSel
//
// ----------------------------------------------------------------------- //

BOOL RemoveSelectedRez(HWND hAvail, HWND hSel)
{
	if (!hAvail) return(FALSE);
	if (!hSel) return(FALSE);

	int nIndex = SendMessage(hSel, LB_GETCURSEL, 0, 0);
	if (nIndex == LB_ERR) return(FALSE);

	if (SendMessage(hSel, LB_DELETESTRING, nIndex, 0) == LB_ERR) return(FALSE);

	if (SendMessage(hSel, LB_SETCURSEL, nIndex, 0) == LB_ERR)
	{
		if (nIndex > 0)
		{
			SendMessage(hSel, LB_SETCURSEL, nIndex - 1, 0);
		}
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	IsRezInList   [0x4018a0]
//
//	PURPOSE:	Determines if the given file is in the list
//
// ----------------------------------------------------------------------- //

BOOL IsRezInList(HWND hList, const char* sRez)
{
	if (!hList) return(FALSE);
	if (!sRez) return(FALSE);

	int nCount = SendMessage(hList, LB_GETCOUNT, 0, 0);
	if (nCount == LB_ERR) return(FALSE);

	char sText[256];

	for (int i = 0; i < nCount; i++)
	{
		if (SendMessage(hList, LB_GETTEXT, i, (LPARAM)sText) != LB_ERR)
		{
			if (strcmp(sRez, sText) == 0) return(TRUE);
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CanAddRez   [0x401970]
//
//	PURPOSE:	Determines if the "Add" button can be used
//
// ----------------------------------------------------------------------- //

BOOL CanAddRez(HWND hAvail, HWND hSel)
{
	if (!hAvail) return(FALSE);
	if (!hSel) return(FALSE);

	int nIndex = SendMessage(hAvail, LB_GETCURSEL, 0, 0);
	if (nIndex == LB_ERR) return(FALSE);

	char sRez[256];
	if (SendMessage(hAvail, LB_GETTEXT, nIndex, (LPARAM)sRez) == LB_ERR) return(FALSE);

	return(!IsRezInList(hSel, sRez));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CanRemoveRez   [0x401a10]
//
//	PURPOSE:	Determines if the "Remove" button can be used
//
// ----------------------------------------------------------------------- //

BOOL CanRemoveRez(HWND hAvail, HWND hSel)
{
	if (!hAvail) return(FALSE);
	if (!hSel) return(FALSE);

	return(SendMessage(hSel, LB_GETCURSEL, 0, 0) != LB_ERR);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	UpdateRezButtons   [0x401a40]
//
//	PURPOSE:	Enables or disables the "Add" and "Remove" buttons
//
// ----------------------------------------------------------------------- //

void UpdateRezButtons(HWND hWnd)
{
	if (!hWnd) return;

	EnableWindow(GetDlgItem(hWnd, 1037), CanAddRez(GetDlgItem(hWnd, 1039), GetDlgItem(hWnd, 1040)));
	EnableWindow(GetDlgItem(hWnd, 1038), CanRemoveRez(GetDlgItem(hWnd, 1039), GetDlgItem(hWnd, 1040)));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	SaveRezList   [0x401ab0]
//
//	PURPOSE:	Copies the files of the list to g_lstRezFiles
//
// ----------------------------------------------------------------------- //

int SaveRezList(HWND hList)
{
	if (!hList) return(0);

	g_lstRezFiles.RemoveAll();

	int nCount = SendMessage(hList, LB_GETCOUNT, 0, 0);
	if (nCount == LB_ERR) return(0);

	int  nAdded = 0;
	char sRez[256];

	for (int i = 0; i < nCount; i++)
	{
		if (SendMessage(hList, LB_GETTEXT, i, (LPARAM)sRez) != LB_ERR)
		{
			g_lstRezFiles.AddTail(sRez);
			nAdded++;
		}
	}

	return(nAdded);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	SaveRezFiles   [0x401b50]
//
//	PURPOSE:	Writes the check box and the file list to the registry
//
// ----------------------------------------------------------------------- //

void SaveRezFiles(HWND hWnd)
{
	BOOL bSave = (IsDlgButtonChecked(hWnd, 1043) == BST_CHECKED);

	CRegMgr regMgr;
	if (!regMgr.Init("Monolith Productions", "Shogo", "1.0")) return;

	regMgr.Set("Save Rez Files", (DWORD)bSave);

	if (!bSave) return;

	char sRezFiles[2048];
	sRezFiles[0] = '\0';

	POSITION pos = g_lstRezFiles.GetHeadPosition();

	while (pos)
	{
		CString csRez = g_lstRezFiles.GetNext(pos);

		if (!csRez.IsEmpty())
		{
			// RETAIL BUG: there is no length check. Many files, or long
			// names, write past the end of sRezFiles (2048 bytes, on the
			// stack).

			if (sRezFiles[0]) strcat(sRezFiles, "|");
			strcat(sRezFiles, csRez);
		}
	}

	regMgr.Set("Rez Files", sRezFiles);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	LoadRezFiles   [0x401cd0]
//
//	PURPOSE:	Reads the file list from the registry to g_lstRezFiles
//
// ----------------------------------------------------------------------- //

void LoadRezFiles()
{
	g_lstRezFiles.RemoveAll();

	CRegMgr regMgr;
	if (!regMgr.Init("Monolith Productions", "Shogo", "1.0")) return;

	DWORD dwSave = regMgr.Get("Save Rez Files", (DWORD)0);

	if (!dwSave)
	{
		g_bSaveRezFiles = 0;
		return;
	}

	g_bSaveRezFiles = 1;

	UINT nSize = 2046;
	char sRez[128];
	char sRezFiles[2048];
	sRezFiles[0] = '\0';

	regMgr.Get("Rez Files", sRezFiles, nSize, NULL);

	if (strlen(sRezFiles) == 0) return;

	int nIndex = 0;
	sRez[0] = '\0';

	if (sRezFiles[0])
	{
		char* pPos = sRezFiles;

		do
		{
			if (*pPos == '|')
			{
				sRez[nIndex] = '\0';

				if (strlen(sRez) > 0)
				{
					g_lstRezFiles.AddTail(sRez);
					sRez[0] = '\0';
				}

				nIndex = 0;
			}
			else
			{
				// RETAIL BUG: nIndex has no limit. A name of more than
				// 127 characters in "Rez Files" writes past the end of
				// sRez (128 bytes, on the stack).

				sRez[nIndex] = *pPos;
				nIndex++;
			}

			pPos++;
		}
		while (*pPos);
	}

	sRez[nIndex] = '\0';

	if (strlen(sRez) > 0)
	{
		g_lstRezFiles.AddTail(sRez);
		sRez[0] = '\0';
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	GetCustomRezCommands   [0x401e50]
//
//	PURPOSE:	Makes the " -rez custom\<file>" command line options
//
// ----------------------------------------------------------------------- //

CString GetCustomRezCommands()
{
	CString csCommands;

	POSITION pos = g_lstRezFiles.GetHeadPosition();

	while (pos)
	{
		CString csRez = g_lstRezFiles.GetNext(pos);

		if (!csRez.IsEmpty())
		{
			csCommands += " -rez ";
			csCommands += "custom\\";
			csCommands += csRez;
		}
	}

	return(csCommands);
}
