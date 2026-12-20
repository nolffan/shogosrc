/****************************************************************************
;
;	 MODULE:		LAUNCH (.H)
;
;	PURPOSE:		Launch.dll: the engine loads it for its one export,
;					GetLithTechCommandLine. It gives the engine the command
;					line that the Shogo launcher would make.
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

#ifndef _LAUNCH_H_
#define _LAUNCH_H_


// Includes...

#include <windows.h>
#include <string.h>


// Retail links the regmgr library (\proj\libs\release\regmgr.lib). We
// compile its source in this project (regmgr.cpp), so regmgr.h must not
// ask for the library.

#define NO_PRAGMA_LIBS


// Prototypes...

// cdcheck.cpp
BOOL	CheckCd(HWND hWnd);
BOOL	FindCd();
BOOL	ExistFile(const char* sFile);
char	FindCdRom();

// launch.cpp
BOOL	ReadSettings();

// RezFind.cpp
BOOL	FindRezFiles(char cCdDrive);
char*	GetGameRezFile();
char*	GetSoundRezFile();


// EOF

#endif
