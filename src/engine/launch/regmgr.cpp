/****************************************************************************
;
;	 MODULE:		REGMGR (.CPP)
;
;	PURPOSE:		The registry manager (Launch.dll 0x10001cf0..0x10001fc0)
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Retail links the regmgr library here, after RezFind.obj. The linker
// keeps only the functions that the DLL uses: Init, Term, SetSubKey,
// Get (string), Get (DWORD) and CreateKey. The source is the shared one
// in src/lithshared/RegMgr. launch.h defines NO_PRAGMA_LIBS.

#include "launch.h"
#include "..\..\lithshared\RegMgr\regmgr.cpp"
