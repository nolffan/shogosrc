/****************************************************************************
;
;	 MODULE:		CDCHECK (.CPP)
;
;	PURPOSE:		CD-ROM detection for the Shogo launcher
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Shogo.exe 0x401000 .. 0x4013b0. The game CD is the disc that has
// \GAME\SHOGO.EXE on it. The CD-ROM drive letter can come from the
// registry ("CdRom Drive"); if it does not, all the drives from A to Z
// are examined. This is the earlier form of NOLF's cdcheck.cpp: there is
// no "other CD", and the registry is a local CRegMgr object.
//
// The two small functions at 0x401390 and 0x4013a0 are the compiler's
// unwind funclets for the CWaitCursor objects of CheckCd and the CRegMgr
// object of FindCdRom.


// Includes...

#include "StdAfx.h"


// Defined in other files (to headers at integration)...

extern HINSTANCE	g_hInst;						// 0x436d78 (bss)

class CRegMgr										// library code (RegMgr)
{
public:
	CRegMgr() { m_bInitialized = FALSE; };
	~CRegMgr() { Term(); };
	BOOL	Init(const char* sCompany, const char* sApp, const char* sVersion, const char* sSubKey = NULL, HANDLE hRootKey = HKEY_LOCAL_MACHINE, char* sRoot2 = NULL);	// 0x4161f0
	void	Term();																													// 0x416310
	char*	Get(const char* sKey, char* sBuf, UINT& nBufSize, const char* sDef = NULL);											// 0x416430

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

char	g_chCdRom;									// 0x431bf8 (bss)


// Prototypes...

BOOL	FindCd();
BOOL	ExistFile(const char* sFile);
char	FindCdRom();


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CheckCd   [0x401000]
//
//	PURPOSE:	Makes sure the game CD is in a drive. Asks the user to
//				insert it until it is found or the user cancels.
//
// ----------------------------------------------------------------------- //

BOOL CheckCd(HWND hWnd)
{
	{
		CWaitCursor wait;
		if (FindCd()) return(TRUE);
	}

	while (1)
	{
		char sTitle[64];
		char sMsg[128];

		if (!LoadString(g_hInst, 8, sMsg, 124))
		{
			strcpy(sMsg, "Please insert the game CD-ROM into the drive.");
		}

		if (!LoadString(g_hInst, 9, sTitle, 62))
		{
			strcpy(sTitle, "Shogo");
		}

		if (MessageBox(hWnd, sMsg, sTitle, MB_OKCANCEL | MB_ICONEXCLAMATION) != IDOK)
		{
			break;
		}

		CWaitCursor wait;

		if (FindCd()) return(TRUE);

		Sleep(1000);

		if (FindCd()) return(TRUE);
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	FindCd   [0x401190]
//
//	PURPOSE:	Looks for the game CD
//
// ----------------------------------------------------------------------- //

BOOL FindCd()
{
	char chCdRom = FindCdRom();
	if (!chCdRom) return(FALSE);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	ExistFile   [0x4011a0]
//
//	PURPOSE:	Determines if the given file exists
//
// ----------------------------------------------------------------------- //

BOOL ExistFile(const char* sFile)
{
	if (!sFile) return(FALSE);
	if (sFile[0] == '\0') return(FALSE);

	OFSTRUCT ofs;

	return(OpenFile(sFile, &ofs, OF_EXIST) != HFILE_ERROR);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	FindCdRom   [0x4011f0]
//
//	PURPOSE:	Finds the CD-ROM drive that has the game CD in it
//
// ----------------------------------------------------------------------- //

char FindCdRom()
{
	// Use the cached value if we have one...

	if (g_chCdRom) return(g_chCdRom);


	// Check the drive stored in the registry first...

	UINT dwSize;
	char   sBuf[32];
	char   sDrive[32];
	char   sFile[256];

	CRegMgr regMgr;

	if (regMgr.Init("Monolith Productions", "Shogo", "1.0"))
	{
		dwSize  = 30;
		sBuf[0] = '\0';

		if (regMgr.Get("CdRom Drive", sBuf, dwSize))
		{
			if (sBuf[0] > 20)
			{
				char chDrive = sBuf[0];

				sprintf(sDrive, "%c:\\", chDrive);

				if (GetDriveType(sDrive) == DRIVE_CDROM)
				{
					sprintf(sFile, "%c:\\GAME\\SHOGO.EXE", chDrive);

					if (ExistFile(sFile))
					{
						g_chCdRom = chDrive;
						return(chDrive);
					}
				}
			}
		}
	}


	// Check all of the drives...

	for (char ch = 'A'; ch <= 'Z'; ch++)
	{
		char sRoot[256];
		sprintf(sRoot, "%c:\\", ch);

		if (GetDriveType(sRoot) == DRIVE_CDROM)
		{
			sprintf(sFile, "%c:\\GAME\\SHOGO.EXE", ch);

			if (ExistFile(sFile))
			{
				g_chCdRom = ch;
				return(ch);
			}
		}
	}


	// All done...

	return(0);
}
