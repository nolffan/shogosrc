// *********************************************************************** //
//
//	MODULE:		UTILS (.H)
//
//	PURPOSE:	Gernal purpose utilities
//
//	HISTORY:	02/15/95 [blg] This file was created
//
//	NOTICE:		Copyright (c) 1995, Monolith Productions, Inc.
//
// *********************************************************************** //

#ifndef _UTILS_H_
#define _UTILS_H_


// Prototypes...

BOOL	ExistProcess(const char* sExe, int thresh = 0, HANDLE* phProcess = NULL);

#ifdef SHOGOSRC_MODERN
// M-B20 (docs/MODERN.md): the value of a line of autoexec.cfg, without the
// quote and the newline at its end. A value that is too long is cut.
static inline void CopyConfigValue(char* sDest, int nSize, const char* sValue)
{
	int nLen = strlen(sValue);
	while (nLen > 0 && (sValue[nLen - 1] == '"' || sValue[nLen - 1] == '\n')) nLen--;
	if (nLen > nSize - 1) nLen = nSize - 1;
	memcpy(sDest, sValue, nLen);
	sDest[nLen] = '\0';
}
#endif


// EOF...

#endif
