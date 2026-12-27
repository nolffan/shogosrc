// ----------------------------------------------------------------------- //
//
// MODULE  : IMASONG.CPP
//
// PURPOSE : CSong, one section file of the Interactive Music Architecture
//
// NOTES   : Retail range 0x10002b40..0x10002cb0.
//
// ----------------------------------------------------------------------- //


// Includes...

#include <windows.h>
#include <objbase.h>
#include <string.h>

#include "imamgr.h"


// ----------------------------------------------------------------------- //
// 0x10002b40

BOOL CSong::Load(char *szFile)
{
	if (!szFile) return(FALSE);

	m_bLoop = FALSE;
	strcpy(m_szName, szFile);

	return(SUCCEEDED(_LoadSectionFile(g_pEngine, szFile, &m_pSection)));
}


// ----------------------------------------------------------------------- //
// 0x10002bb0

void CSong::Term()
{
#ifdef LITHTECH_MODERN
	CEngineLock lock;	// M-B92
#endif
	Stop(IMA_IMMEDIATE);

	if (m_pSection)
	{
		m_pSection->Release();
		m_pSection = NULL;
	}

	m_szName[0] = 0;
}


// ----------------------------------------------------------------------- //
// 0x10002be0

BOOL CSong::Play(BOOL bLoop, DWORD dwBoundary)
{
#ifdef LITHTECH_MODERN
	CEngineLock lock;	// M-B92
#endif
	DWORD dwFlags;

	if (!m_pSection) return(FALSE);

	m_bLoop = bLoop;

	switch (dwBoundary)
	{
		case IMA_NEXTMEASURE:	dwFlags = 0; break;
		case IMA_QUEUE:			dwFlags = 5; break;
		case IMA_NEXTSONG:		dwFlags = 4; break;
		case IMA_IMMEDIATE:		dwFlags = 3; break;
		default:				dwFlags = 3; break;
	}

	return(SUCCEEDED(m_pSection->Play(dwFlags, 0)));
}


// ----------------------------------------------------------------------- //
// 0x10002c50

BOOL CSong::Stop(DWORD dwBoundary)
{
#ifdef LITHTECH_MODERN
	CEngineLock lock;	// M-B92
#endif
	DWORD dwFlags;

	if (!m_pSection) return(FALSE);

	switch (dwBoundary)
	{
		case IMA_IMMEDIATE:		dwFlags = 3; break;
		case IMA_NEXTMEASURE:	dwFlags = 0; break;
		case IMA_NEXTSONG:		dwFlags = 4; break;
		default:				dwFlags = 3; break;
	}

	HRESULT hr = m_pSection->Stop(dwFlags);
	return(SUCCEEDED(hr));
}
