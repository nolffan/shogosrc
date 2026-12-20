/****************************************************************************
;
;	 MODULE:		REZFIND (.CPP)
;
;	PURPOSE:		Routines to find the rez files
;
;	HISTORY:		08/11/98 [blg] This file was created
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Launch.dll 0x10001a80 .. 0x10001cf0. The same file as the launcher's
// (src/Shogo/Launcher/RezFind.cpp, Shogo.exe 0x4047a0), byte for byte.


// Includes...

#include "launch.h"
#include <io.h>


// Globals...

char	g_sGameRez[128] = { "" };
char	g_sSoundRez[128] = { "" };


// Prototypes...

BOOL ExistRezFile(const char* sFile);
BOOL ExistRezDir(const char* sDir);


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	FindRezFiles   [0x10001a80]
//
//	PURPOSE:	Looks for game and sound rez files
//
// ----------------------------------------------------------------------- //

BOOL FindRezFiles(char cCdDrive)
{
	// Clear the strings...

	g_sGameRez[0] = '\0';
	g_sSoundRez[0] = '\0';


	// Look for shogo.rez in the current directory...

	if (ExistRezFile("shogo.rez"))
	{
		strcpy(g_sGameRez, "shogo.rez");
	}


	// If necessary, look for a rez directory in the current directory...

	if (g_sGameRez[0] == '\0')
	{
		if (ExistRezDir("shogo"))
		{
			strcpy(g_sGameRez, "shogo");
		}


		// If necessary, look for shogo.rez on the CD...

		if (g_sGameRez[0] == '\0' && cCdDrive > 0)
		{
			char sRez[256];
			wsprintf(sRez, "%c:\\data\\shogo.rez", cCdDrive);

			if (ExistRezFile(sRez))
			{
				strcpy(g_sGameRez, sRez);
			}
		}
	}


	// Look for sound.rez in the current directory...

	if (ExistRezFile("sound.rez"))
	{
		strcpy(g_sSoundRez, "sound.rez");
	}


	// If necessary, look for a sound directory...

	if (g_sSoundRez[0] == '\0')
	{
		if (ExistRezDir("sound"))
		{
			strcpy(g_sSoundRez, "sound");
		}
	}


	// Determine if we have enough rez info...

	if (g_sGameRez[0] == '\0' || g_sSoundRez[0] == '\0')
	{
		return(FALSE);
	}


	// All done...

	return(TRUE);
}

// [0x10001c10]
char* GetGameRezFile()
{
	return(g_sGameRez);
}

// [0x10001c20]
char* GetSoundRezFile()
{
	return(g_sSoundRez);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	ExistRezFile   [0x10001c30]
//
//	PURPOSE:	Determines if the given file exists
//
// ----------------------------------------------------------------------- //

BOOL ExistRezFile(const char* sFile)
{
	// Sanity checks...

	if (!sFile) return(FALSE);
	if (sFile[0] == '\0') return(FALSE);


	// Check if this file exists...

    struct _finddata_t c_file;
    long   hFile;

    hFile = _findfirst(sFile, &c_file);
	if (hFile == -1L) return(FALSE);

	if (c_file.attrib & _A_SUBDIR)
	{
		return(FALSE);
	}


	// All done...

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	ExistRezDir   [0x10001c90]
//
//	PURPOSE:	Determines if the given directory exists
//
// ----------------------------------------------------------------------- //

BOOL ExistRezDir(const char* sDir)
{
	// Sanity checks...

	if (!sDir) return(FALSE);
	if (sDir[0] == '\0') return(FALSE);


	// Check if this directory exists...

    struct _finddata_t c_file;
    long   hFile;

    hFile = _findfirst(sDir, &c_file);
	if (hFile == -1L) return(FALSE);

	if (!(c_file.attrib & _A_SUBDIR))
	{
		return(FALSE);
	}


	// All done...

	return(TRUE);
}



