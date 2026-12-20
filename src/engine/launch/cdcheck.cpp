/****************************************************************************
;
;	 MODULE:		CDCHECK (.CPP)
;
;	PURPOSE:		CD-ROM detection for Launch.dll
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Launch.dll 0x10001000 .. 0x100012d0. The game CD is the disc that has
// \GAME\SHOGO.EXE on it. This is the launcher's cdcheck.cpp
// (src/Shogo/Launcher/cdcheck.cpp) without MFC: CheckCd has no wait
// cursor and no string resources, and the strings are made with
// wsprintf. The function at 0x100012c0 is the compiler's unwind funclet
// for the CRegMgr object of FindCdRom.
//
// Blood II's LAUNCH.DLL has the same functions with its own names.


// Includes...

#include "launch.h"
#include "..\..\lithshared\RegMgr\regmgr.h"


// Globals...

char	g_chCdRom;									// 0x1000f750 (bss)


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CheckCd   [0x10001000]
//
//	PURPOSE:	Makes sure the game CD is in a drive. Asks the user to
//				insert it until it is found or the user cancels.
//
// ----------------------------------------------------------------------- //

BOOL CheckCd(HWND hWnd)
{
	if (FindCd()) return(TRUE);

	BOOL bLoop = TRUE;

	while (bLoop)
	{
		char sTitle[64];
		char sMsg[128];

		strcpy(sMsg, "Please insert the game CD-ROM into the drive.");
		strcpy(sTitle, "Shogo");

		int nRet = MessageBox(hWnd, sMsg, sTitle, MB_OKCANCEL | MB_ICONEXCLAMATION);

		if (nRet == IDOK)
		{
			if (FindCd()) return(TRUE);

			Sleep(1000);

			if (FindCd()) return(TRUE);
		}
		else
		{
			return(FALSE);
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	FindCd   [0x100010d0]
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
//	ROUTINE:	ExistFile   [0x100010e0]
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
//	ROUTINE:	FindCdRom   [0x10001130]
//
//	PURPOSE:	Finds the CD-ROM drive that has the game CD in it
//
// ----------------------------------------------------------------------- //

char FindCdRom()
{
	// Use the cached value if we have one...

	if (g_chCdRom) return(g_chCdRom);


	// Check the drive stored in the registry first...

	UINT32 dwSize;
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

				wsprintf(sDrive, "%c:\\", chDrive);

				if (GetDriveType(sDrive) == DRIVE_CDROM)
				{
					wsprintf(sFile, "%c:\\GAME\\SHOGO.EXE", chDrive);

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
		wsprintf(sRoot, "%c:\\", ch);

		if (GetDriveType(sRoot) == DRIVE_CDROM)
		{
			wsprintf(sFile, "%c:\\GAME\\SHOGO.EXE", ch);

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
