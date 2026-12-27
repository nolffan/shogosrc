/****************************************************************************
;
;	 MODULE:		DSNDMGR (.CPP)
;
;	PURPOSE:		The DSndMgr library: the DirectSound object, the
;					buffers, their duplicates and the streams that a
;					background thread fills
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// SoftSnd.dll 0x1000ebf0 .. 0x10010cf0 (VC5 /O2). The library reports a
// DirectSound error with the file name and the line (__LINE__). The line
// numbers are immediates in the code, thus a #line directive before each
// function gives the retail line numbers.
//
// Most of the library reports an error with "if (hr = Call() != DS_OK)":
// hr gets the result of the comparison (0 or 1), not the error code. This
// is a retail bug, see each function.


// Includes...

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "dsndmgr.h"


// Defined in other files (to headers at integration)

void		dprintf(char *pFormat, ...);					// 0x10012600 (dslist.cpp)


// Defines...

#define DSMGR_DBTABLESIZE		101			// 0 .. 100 percent
#define DSMGR_16TO8				(1<<0)		// CreateBufferFromWave dwOptions: 16 bit to 8 bit

// The error check of a DirectSound call. M-B84: hr gets the error code; in
// retail it gets the result of the comparison.
#ifdef LITHTECH_MODERN
#define DS_FAILS(call)			((hr = (call)) != DS_OK)
#else
#define DS_FAILS(call)			(hr = call != DS_OK)
#endif

// The 16 bit data of the second part, after n samples (Fill). M-B85: retail
// takes n as a count of bytes. (A macro: Fill reports its line numbers.)
#ifdef LITHTECH_MODERN
#define DSMGR_SECONDPART(p, n)	((short*)(p) + (n))
#else
#define DSMGR_SECONDPART(p, n)	((short*)((BYTE*)(p) + (n)))
#endif


// Prototypes...

static BOOL	ParseWave(void *pWave, WAVEFORMATEX **ppFormat, void **ppData, DWORD *pdwSize);	// 0x10010030
static void	DSMgrError(char *pFile, int nLine, HRESULT hr);	// 0x100109a0


// Globals...

// Monolith compiled this file with its full path, thus retail __FILE__
// is "D:\proj\DSndMgr\DSNDMGR.CPP" (DSMgrError shows it). The #line
// directive gives __FILE__ the same name here and keeps the line numbers.
// VC5 reads escape sequences in the name of #line: thus the backslashes
// are double.
#line 56 "D:\\proj\\DSndMgr\\DSNDMGR.CPP"
static char	THIS_FILE[] = __FILE__;

LONG		g_PercentToDB[DSMGR_DBTABLESIZE];		// 0x10019568

BOOL		g_bDSMgrDebugOutput;					// 0x1001973c
BOOL		g_bDSMgrMessageBox;						// 0x10019740
BOOL		g_bDSMgrBeep;							// 0x10019744
BOOL		g_bDSMgrLog;							// 0x10019748
char		g_szDSMgrLog[12];						// 0x1001974c


// Functions...

// The two dB functions are not optimized: they have a stack frame, int3
// padding and a call to _CIlog. Thus the source turns optimization off
// for them.

#pragma optimize("", off)

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	PercentToDB   [0x1000ebf0]
//
//	PURPOSE:	Changes a volume in percent (0 .. 100) to hundredths of
//				a decibel
//
// ----------------------------------------------------------------------- //

LONG PercentToDB(int nPercent)
{
	double fDB;

	if (nPercent == 100)
		return(0);

	if (nPercent == 0)
		return(DSBVOLUME_MIN);

	fDB = log(pow(1.0 / (nPercent / 100.0), 10.0)) / log(2.0);
	return((LONG)-(fDB * 100.0));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	DBToPercent   [0x1000ec50]
//
//	PURPOSE:	Changes hundredths of a decibel to a volume in percent
//
// ----------------------------------------------------------------------- //

int DBToPercent(LONG lDB)
{
	double fDB, fRet;

	if (lDB == 0)
		return(100);

	if (lDB < 0)
		fDB = -lDB / 100;
	else
		fDB = lDB / 100;

	fRet = 100.0 - (1.0 - pow(2.0, -fDB / 10.0)) * 100.0;

	if (lDB < 0)
		return((int)fRet);
	else
		return((int)-fRet);
}

#pragma optimize("", on)


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	InitDBTables   [0x1000ece0]
//
//	PURPOSE:	Fills the table of PercentToDB values
//
// ----------------------------------------------------------------------- //

void InitDBTables()
{
	int i;

	for (i=0; i <= 100; i++)
		g_PercentToDB[i] = PercentToDB(i);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::CDirectSoundBuffer   [0x1000ed10]
//
//	PURPOSE:	Gets the capabilities, the frequency, the pan and the
//				volume of the DirectSound buffer
//
// ----------------------------------------------------------------------- //

#line 62
CDirectSoundBuffer::CDirectSoundBuffer(LPDIRECTSOUNDBUFFER pDSBuffer, CDirectSoundMgr *pMgr)
{
	DSBCAPS caps;
	HRESULT hr;

	m_pDSBuffer = pDSBuffer;
	m_pMgr = pMgr;
	m_dwPlayFlags = 0;
	m_dwDuration = 0;
	m_pRestoreFn = NULL;
	m_pRestoreUser = NULL;
	m_dwOrigAvgBytes = 0;
	m_dwAvgBytes = 0;

	if (pDSBuffer)
	{
		caps.dwSize = sizeof(DSBCAPS);
		if (pDSBuffer->GetCaps(&caps) == DS_OK)
			m_dwCaps = caps.dwFlags;
		else
			m_dwCaps = 0;

		// RETAIL BUG: hr gets the comparison, not the error code.
		if ((m_dwCaps & DSBCAPS_CTRLFREQUENCY) == DSBCAPS_CTRLFREQUENCY)
		{
			if (DS_FAILS(pDSBuffer->GetFrequency(&m_dwOrigFreq)))
				DSMgrError(THIS_FILE, __LINE__, hr);
		}

		m_dwFreq = m_dwOrigFreq;

		if ((m_dwCaps & DSBCAPS_CTRLPAN) == DSBCAPS_CTRLPAN)
		{
			if (DS_FAILS(pDSBuffer->GetPan(&m_lPan)))
				DSMgrError(THIS_FILE, __LINE__, hr);
		}
		else
			m_lPan = 0;

		if ((m_dwCaps & DSBCAPS_CTRLVOLUME) == DSBCAPS_CTRLVOLUME)
		{
			if (DS_FAILS(pDSBuffer->GetVolume(&m_lVolume)))
				DSMgrError(THIS_FILE, __LINE__, hr);
		}
		else
			m_lVolume = 0;
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::~CDirectSoundBuffer   [0x1000ee40]
//
// ----------------------------------------------------------------------- //

CDirectSoundBuffer::~CDirectSoundBuffer()
{
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::Restore   [0x1000ee50]
//
//	PURPOSE:	Restores a lost buffer: with the buffer's callback, or
//				with the manager's
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundBuffer::Restore()
{
	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if (m_pRestoreFn)
	{
		if (m_pRestoreFn(this, m_pRestoreUser))
			return(TRUE);
	}

	return(m_pMgr->RestoreAll());
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::Stop   [0x1000ee90]
//
//	PURPOSE:	Stops the buffer and moves to its start
//
// ----------------------------------------------------------------------- //

#line 144
BOOL CDirectSoundBuffer::Stop()
{
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if (DS_FAILS(m_pDSBuffer->Stop()))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}
	if (DS_FAILS(m_pDSBuffer->SetCurrentPosition(0)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::IsPlaying   [0x1000ef00]
//
// ----------------------------------------------------------------------- //

#line 162
BOOL CDirectSoundBuffer::IsPlaying()
{
	DWORD dwStatus;
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if (DS_FAILS(m_pDSBuffer->GetStatus(&dwStatus)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	if ((dwStatus & DSBSTATUS_PLAYING) == DSBSTATUS_PLAYING)
		return(TRUE);

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::SetLooping   [0x1000ef50]
//
// ----------------------------------------------------------------------- //

void CDirectSoundBuffer::SetLooping(BOOL bLoop)
{
	if (!m_pMgr->m_bInitialized)
		return;

	if (bLoop)
		m_dwPlayFlags |= DSBPLAY_LOOPING;
	else
		m_dwPlayFlags &= ~DSBPLAY_LOOPING;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::IsLooping   [0x1000ef80]
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundBuffer::IsLooping()
{
	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if ((m_dwPlayFlags & DSBPLAY_LOOPING) == DSBPLAY_LOOPING)
		return(TRUE);

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::SetVolumeDB   [0x1000efa0]
//
//	PURPOSE:	Sets the volume in hundredths of a decibel
//
// ----------------------------------------------------------------------- //

#line 234
BOOL CDirectSoundBuffer::SetVolumeDB(LONG lVolume)
{
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if ((m_dwCaps & DSBCAPS_CTRLVOLUME) != DSBCAPS_CTRLVOLUME)
		return(FALSE);

	if (DS_FAILS(m_pDSBuffer->SetVolume(lVolume)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::SetVolume   [0x1000f000]
//
//	PURPOSE:	Sets the volume in percent (0 .. 100). There is no range
//				check.
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundBuffer::SetVolume(int nPercent)
{
	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	return(SetVolumeDB(g_PercentToDB[nPercent]));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::GetVolumeDB   [0x1000f030]
//
// ----------------------------------------------------------------------- //

#line 260
LONG CDirectSoundBuffer::GetVolumeDB()
{
	LONG lVolume;
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(0);

	if (DS_FAILS(m_pDSBuffer->GetVolume(&lVolume)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(0);
	}

	return(lVolume);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::GetVolume   [0x1000f080]
//
// ----------------------------------------------------------------------- //

int CDirectSoundBuffer::GetVolume()
{
	if (!m_pMgr->m_bInitialized)
		return(0);

	return(DBToPercent(GetVolumeDB()));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::SetPanDB   [0x1000f0a0]
//
//	PURPOSE:	Sets the pan in hundredths of a decibel
//
// ----------------------------------------------------------------------- //

#line 309
BOOL CDirectSoundBuffer::SetPanDB(LONG lPan)
{
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if ((m_dwCaps & DSBCAPS_CTRLPAN) != DSBCAPS_CTRLPAN)
		return(FALSE);

	if (DS_FAILS(m_pDSBuffer->SetPan(lPan)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::SetPan   [0x1000f100]
//
//	PURPOSE:	Sets the pan in percent (-100 left .. 100 right)
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundBuffer::SetPan(int nPan)
{
	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if (nPan >= 0)
		return(SetPanDB(-g_PercentToDB[100 - nPan]));
	else
		return(SetPanDB(g_PercentToDB[100 + nPan]));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::GetPanDB   [0x1000f150]
//
// ----------------------------------------------------------------------- //

#line 340
LONG CDirectSoundBuffer::GetPanDB()
{
	LONG lPan;
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(0);

	if (DS_FAILS(m_pDSBuffer->GetPan(&lPan)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(0);
	}

	return(lPan);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::GetPan   [0x1000f1a0]
//
// ----------------------------------------------------------------------- //

int CDirectSoundBuffer::GetPan()
{
	LONG lPan;

	if (!m_pMgr->m_bInitialized)
		return(0);

	lPan = GetPanDB();
	if (lPan == 0)
		return(0);

	if (lPan > 0)
		return(100 - DBToPercent(-lPan));
	else
		return(DBToPercent(lPan) - 100);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::SetFrequency   [0x1000f1e0]
//
// ----------------------------------------------------------------------- //

#line 371
BOOL CDirectSoundBuffer::SetFrequency(DWORD dwFreq)
{
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if ((m_dwCaps & DSBCAPS_CTRLFREQUENCY) != DSBCAPS_CTRLFREQUENCY)
		return(FALSE);

	hr = m_pDSBuffer->SetFrequency(dwFreq);
	if (hr != DS_OK)
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	m_dwFreq = dwFreq;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::GetFrequency   [0x1000f240]
//
// ----------------------------------------------------------------------- //

DWORD CDirectSoundBuffer::GetFrequency()
{
	if (!m_pMgr->m_bInitialized)
		return(0);

	return(m_dwFreq);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::GetOriginalFrequency   [0x1000f260]
//
// ----------------------------------------------------------------------- //

DWORD CDirectSoundBuffer::GetOriginalFrequency()
{
	if (!m_pMgr->m_bInitialized)
		return(0);

	return(m_dwOrigFreq);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::SetPitch   [0x1000f280]
//
//	PURPOSE:	Changes the frequency by a percentage of the original
//				frequency, and the duration with it
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundBuffer::SetPitch(int nPercent)
{
	DWORD dwFreq;
	BOOL bRet;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	dwFreq = (nPercent * (int)m_dwOrigFreq) / 100 + m_dwOrigFreq;
	if (dwFreq >= DSBFREQUENCY_MAX)
		dwFreq = DSBFREQUENCY_MAX - 1;
	if (dwFreq <= DSBFREQUENCY_MIN)
		dwFreq = DSBFREQUENCY_MIN + 1;

	bRet = SetFrequency(dwFreq);

	m_dwAvgBytes = (nPercent * (int)m_dwOrigAvgBytes) / 100 + m_dwOrigAvgBytes;
	CalcDuration();

	return(bRet);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::CalcDuration   [0x1000f300]
//
//	PURPOSE:	Sets the duration in milliseconds
//
// ----------------------------------------------------------------------- //

void CDirectSoundBuffer::CalcDuration()
{
	m_dwDuration = (m_dwBufferSize * 1000) / m_dwAvgBytes;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::Unlock   [0x1000f320]
//
// ----------------------------------------------------------------------- //

#line 434
BOOL CDirectSoundBuffer::Unlock(void *p1, DWORD n1, void *p2, DWORD n2)
{
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if (DS_FAILS(m_pDSBuffer->Unlock(p1, n1, p2, n2)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::GetCurrentPosition   [0x1000f380]
//
// ----------------------------------------------------------------------- //

#line 447
BOOL CDirectSoundBuffer::GetCurrentPosition(DWORD *pPlay, DWORD *pWrite)
{
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if (DS_FAILS(m_pDSBuffer->GetCurrentPosition(pPlay, pWrite)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::SetCurrentPosition   [0x1000f3d0]
//
// ----------------------------------------------------------------------- //

#line 460
BOOL CDirectSoundBuffer::SetCurrentPosition(DWORD dwPos)
{
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if (DS_FAILS(m_pDSBuffer->SetCurrentPosition(dwPos)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundSourceBuffer::CDirectSoundSourceBuffer   [0x1000f420]
//
//	PURPOSE:	A source is the first of its own duplicates
//
// ----------------------------------------------------------------------- //

CDirectSoundSourceBuffer::CDirectSoundSourceBuffer(LPDIRECTSOUNDBUFFER pDSBuffer, CDirectSoundMgr *pMgr)
	: CDirectSoundDupBuffer(pDSBuffer, pMgr)
{
	m_Duplicates.AddHead(&m_DupLink);
	m_bAvailable = TRUE;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundSourceBuffer::~CDirectSoundSourceBuffer   [0x1000f4b0]
//
// ----------------------------------------------------------------------- //

CDirectSoundSourceBuffer::~CDirectSoundSourceBuffer()
{
	while (m_Duplicates.m_pHead)
		DestroyDuplicate((CDirectSoundDupBuffer*)((CDSLinkedListItem*)m_Duplicates.m_pHead)->m_pData);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundSourceBuffer::CreateDuplicate   [0x1000f520]
//
//	PURPOSE:	Makes a buffer that plays the data of this buffer
//
// ----------------------------------------------------------------------- //

#line 520
CDirectSoundDupBuffer* CDirectSoundSourceBuffer::CreateDuplicate(BOOL bAvailable)
{
	CDirectSoundDupBuffer *pDup;
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(NULL);

	pDup = new CDirectSoundDupBuffer(m_pDSBuffer, m_pMgr, this);
	if (!pDup)
		return(NULL);

	// RETAIL BUG: if the duplicate fails, pDup is not deleted (a leak).
	if (DS_FAILS(m_pMgr->m_pDS->DuplicateSoundBuffer(m_pDSBuffer, &pDup->m_pDSBuffer)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
#ifdef LITHTECH_MODERN
		delete pDup;		// M-B85
#endif
		return(NULL);
	}

	m_Duplicates.AddHead(&pDup->m_DupLink);
	pDup->m_bAvailable = bAvailable;
	return(pDup);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundSourceBuffer::DestroyDuplicate   [0x1000f620]
//
// ----------------------------------------------------------------------- //

void CDirectSoundSourceBuffer::DestroyDuplicate(CDirectSoundDupBuffer *pDup)
{
	if (!m_pMgr->m_bInitialized)
		return;

	if (pDup != this)
	{
		pDup->m_pDSBuffer->Release();
		pDup->m_pDSBuffer = NULL;
	}

	m_Duplicates.Remove(&pDup->m_DupLink);

	if (pDup != this)
		delete pDup;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundSourceBuffer::GetDuplicate   [0x1000f670]
//
//	PURPOSE:	Gets an available duplicate that does not play, or makes
//				one. The duplicate moves to the end of the list.
//
// ----------------------------------------------------------------------- //

CDirectSoundDupBuffer* CDirectSoundSourceBuffer::GetDuplicate()
{
	CDSLinkedListNode *pNode;
	CDirectSoundDupBuffer *pDup;

	if (!m_pMgr->m_bInitialized)
		return(NULL);

	for (pNode=m_Duplicates.m_pHead; pNode; pNode=pNode->m_pNext)
	{
		pDup = (CDirectSoundDupBuffer*)((CDSLinkedListItem*)pNode)->m_pData;
		if (pDup->m_bAvailable && !pDup->IsPlaying())
			break;
	}

	if (!pNode)
		pDup = NULL;
	else
		pDup = (CDirectSoundDupBuffer*)((CDSLinkedListItem*)pNode)->m_pData;

	if (pDup)
	{
		pDup->SetVolumeDB(m_lVolume);
		pDup->SetPanDB(m_lPan);
		pDup->SetFrequency(m_dwOrigFreq);
	}

	if (!pDup)
		pDup = CreateDuplicate(TRUE);

	if (pDup)
	{
		m_Duplicates.Remove(&pDup->m_DupLink);
		m_Duplicates.AddTail(&pDup->m_DupLink);
	}

	return(pDup);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundSourceBuffer::Fill   [0x1000f710]
//
//	PURPOSE:	Copies the data into the buffer. With b16To8, the data is
//				16 bit and the buffer 8 bit.
//
// ----------------------------------------------------------------------- //

#line 688
BOOL CDirectSoundSourceBuffer::Fill(void *pData, DWORD dwBytes, BOOL b16To8)
{
	void *p1, *p2;
	DWORD n1, n2;
	BYTE *pDst, *pEnd;
	short *pSrc;
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	if (DS_FAILS(m_pDSBuffer->Lock(0, dwBytes, &p1, &n1, &p2, &n2, DSBLOCK_ENTIREBUFFER)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	if (!b16To8)
	{
		if (n1 > 0)
			memcpy(p1, pData, n1);
		if (n2 > 0)
			memcpy(p2, (BYTE*)pData + n1, n2);
	}
	else
	{
		if (n1 > 0)
		{
			pDst = (BYTE*)p1;
			pSrc = (short*)pData;
			pEnd = pDst + n1;
			while (pDst < pEnd)
				*pDst++ = (BYTE)((DWORD)(*pSrc++ + 0x8000) >> 8);
		}

		// RETAIL BUG: the second part starts n1 bytes into the data, but
		// n1 is a count of samples (n1 * 2 bytes of 16 bit data).
		if (n2 > 0)
		{
			pDst = (BYTE*)p2;
			pSrc = DSMGR_SECONDPART(pData, n1);
			pEnd = pDst + n2;
			while (pDst < pEnd)
				*pDst++ = (BYTE)((DWORD)(*pSrc++ + 0x8000) >> 8);
		}
	}

	if (DS_FAILS(m_pDSBuffer->Unlock(p1, n1, p2, n2)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundDupBuffer::CDirectSoundDupBuffer   [0x1000f880]
//
//	PURPOSE:	A duplicate of pSource. The caller duplicates the
//				DirectSound buffer.
//
// ----------------------------------------------------------------------- //

CDirectSoundDupBuffer::CDirectSoundDupBuffer(LPDIRECTSOUNDBUFFER pDSBuffer, CDirectSoundMgr *pMgr,
	CDirectSoundBuffer *pSource) : CDirectSoundBuffer(pDSBuffer, pMgr)
{
	m_DupLink.m_pData = this;
	m_pSource = pSource;
	m_bAvailable = TRUE;

	m_dwBufferSize = pSource->m_dwBufferSize;
	m_pRestoreFn = pSource->m_pRestoreFn;
	m_pRestoreUser = pSource->m_pRestoreUser;
	m_dwAvgBytes = pSource->m_dwAvgBytes;
	m_dwOrigAvgBytes = pSource->m_dwOrigAvgBytes;
	CalcDuration();
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundDupBuffer::CDirectSoundDupBuffer   [0x1000f930]
//
//	PURPOSE:	A buffer that is its own source
//
// ----------------------------------------------------------------------- //

CDirectSoundDupBuffer::CDirectSoundDupBuffer(LPDIRECTSOUNDBUFFER pDSBuffer, CDirectSoundMgr *pMgr)
	: CDirectSoundBuffer(pDSBuffer, pMgr)
{
	m_DupLink.m_pData = this;
	m_pSource = this;
	m_bAvailable = TRUE;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundDupBuffer::~CDirectSoundDupBuffer   [0x1000f960]
//
// ----------------------------------------------------------------------- //

CDirectSoundDupBuffer::~CDirectSoundDupBuffer()
{
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::Play   [0x1000f970]
//
//	PURPOSE:	Plays the buffer. If the buffer is lost, it restores the
//				source and tries again.
//
// ----------------------------------------------------------------------- //

#line 827
BOOL CDirectSoundBuffer::Play()
{
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	// RETAIL BUG: hr is 0 or 1, thus it is never DSERR_BUFFERLOST and the
	// code never restores a lost buffer.
	if (DS_FAILS(m_pDSBuffer->Play(0, 0, m_dwPlayFlags)))
	{
		if (hr == DSERR_BUFFERLOST)
		{
			if (((CDirectSoundDupBuffer*)this)->m_pSource->Restore())
			{
				if (DS_FAILS(m_pDSBuffer->Play(0, 0, m_dwPlayFlags)))
				{
					DSMgrError(THIS_FILE, __LINE__, hr);
					return(FALSE);
				}

				return(TRUE);
			}
		}
		else
		{
			// Another error: report it.
			DSMgrError(THIS_FILE, __LINE__, hr);
		}

		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundBuffer::Lock   [0x1000fa00]
//
//	PURPOSE:	Locks a part of the buffer. If the buffer is lost, it
//				restores the source and tries again.
//
// ----------------------------------------------------------------------- //

#line 875
BOOL CDirectSoundBuffer::Lock(DWORD dwPos, DWORD dwBytes, void **p1, DWORD *n1,
	void **p2, DWORD *n2, DWORD dwFlags)
{
	HRESULT hr;

	if (!m_pMgr->m_bInitialized)
		return(FALSE);

	// RETAIL BUG: as in Play, the code never restores a lost buffer.
	if (DS_FAILS(m_pDSBuffer->Lock(dwPos, dwBytes, p1, n1, p2, n2, dwFlags)))
	{
		if (hr == DSERR_BUFFERLOST)
		{
			if (((CDirectSoundDupBuffer*)this)->m_pSource->Restore())
			{
				if (DS_FAILS(m_pDSBuffer->Lock(dwPos, dwBytes, p1, n1, p2, n2, dwFlags)))
				{
					DSMgrError(THIS_FILE, __LINE__, hr);
					return(FALSE);
				}

				return(TRUE);
			}
		}
		else
		{
			// Another error: report it.
			DSMgrError(THIS_FILE, __LINE__, hr);
		}

		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::CDirectSoundMgr   [0x1000fad0]
//
// ----------------------------------------------------------------------- //

CDirectSoundMgr::CDirectSoundMgr()
{
	m_bInitialized = FALSE;
	InitDBTables();
	m_pRestoreAllFn = NULL;
	m_pPrimary = NULL;
	m_dwCoopLevel = 0;
	m_dwPrimaryFlags = 0;
	m_bForce8Bit = FALSE;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::~CDirectSoundMgr   [0x1000fb70]
//
// ----------------------------------------------------------------------- //

CDirectSoundMgr::~CDirectSoundMgr()
{
	if (m_bInitialized)
		Term();
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::Init   [0x1000fbc0]
//
//	PURPOSE:	Makes the DirectSound object
//
// ----------------------------------------------------------------------- //

#line 935
BOOL CDirectSoundMgr::Init(HWND hWnd, DWORD dwCoopLevel, DWORD dwPrimaryFlags)
{
	HRESULT hr;

	if (DS_FAILS(DirectSoundCreate(NULL, &m_pDS, NULL)))
		return(FALSE);

	if (DS_FAILS(m_pDS->SetCooperativeLevel(hWnd, dwCoopLevel)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		m_pDS->Release();
		return(FALSE);
	}

	m_dwCoopLevel = dwCoopLevel;
	m_dwPrimaryFlags = dwPrimaryFlags;
	m_dwUnknown7C = 0;
	m_bInitialized = TRUE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::RestoreAll   [0x1000fc50]
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundMgr::RestoreAll()
{
	if (m_pRestoreAllFn)
		return(m_pRestoreAllFn());

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::Term   [0x1000fc60]
//
// ----------------------------------------------------------------------- //

void CDirectSoundMgr::Term()
{
	CDirectSoundBuffer *pBuffer;

	// RETAIL BUG: m_pPrimary is not set to NULL. After a new Init,
	// CreatePrimary uses the released primary buffer.
	if (m_bInitialized)
	{
		pBuffer = (CDirectSoundBuffer*)m_Buffers.m_pHead;
		while (pBuffer)
		{
			DestroyBuffer(pBuffer);
			pBuffer = (CDirectSoundBuffer*)m_Buffers.m_pHead;
		}

		if (m_pPrimary)
			m_pPrimary->Release();
#ifdef LITHTECH_MODERN
		m_pPrimary = NULL;	// M-B85
#endif

		m_pDS->Release();
	}

	m_bInitialized = FALSE;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::CreateBuffer   [0x1000fcc0]
//
//	PURPOSE:	Makes a PCM buffer of dwBytes bytes
//
// ----------------------------------------------------------------------- //

#line 1027
CDirectSoundSourceBuffer* CDirectSoundMgr::CreateBuffer(WAVEFORMATEX *pFormat, DWORD dwBytes, DWORD dwFlags)
{
	WAVEFORMATEX wfx;
	DSBUFFERDESC dsbd;
	LPDIRECTSOUNDBUFFER pDSBuffer;
	CDirectSoundSourceBuffer *pBuffer;
	HRESULT hr;

	if (!m_bInitialized)
		return(NULL);

	if (!dwBytes)
		return(NULL);

	if (!pFormat)
		return(NULL);

	if (pFormat->wFormatTag != WAVE_FORMAT_PCM)
		return(NULL);

	wfx = *pFormat;
	wfx.cbSize = 0;

	memset(&dsbd, 0, sizeof(dsbd));
	dsbd.dwSize = sizeof(dsbd);
	dsbd.dwFlags = dwFlags;
	dsbd.dwBufferBytes = dwBytes;
	dsbd.lpwfxFormat = &wfx;

	if (DS_FAILS(m_pDS->CreateSoundBuffer(&dsbd, &pDSBuffer, NULL)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(NULL);
	}

	if (!pDSBuffer)
		return(NULL);

	pBuffer = new CDirectSoundSourceBuffer(pDSBuffer, this);
	pBuffer->m_dwOrigFreq = wfx.nSamplesPerSec;
	m_Buffers.AddHead(pBuffer);

	pBuffer->m_dwOrigAvgBytes = pFormat->nAvgBytesPerSec;
	pBuffer->m_dwAvgBytes = pFormat->nAvgBytesPerSec;
	pBuffer->m_dwBufferSize = dwBytes;
	pBuffer->CalcDuration();

	return(pBuffer);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::CreateBufferFromWave   [0x1000fe30]
//
//	PURPOSE:	Makes a buffer from a wave file in memory
//
// ----------------------------------------------------------------------- //

CDirectSoundSourceBuffer* CDirectSoundMgr::CreateBufferFromWave(void *pWave, DWORD dwFlags, DWORD dwOptions)
{
	WAVEFORMATEX *pFormat;
	void *pData;
	DWORD dwSize;
	BOOL b16To8;
	CDirectSoundSourceBuffer *pBuffer;

	if (!m_bInitialized)
		return(NULL);

	if (!pWave)
		return(NULL);

	pFormat = NULL;
	pData = NULL;
	dwSize = 0;
	if (!ParseWave(pWave, &pFormat, &pData, &dwSize))
		return(NULL);

	b16To8 = FALSE;
	if (m_bForce8Bit || (dwOptions & DSMGR_16TO8) == DSMGR_16TO8)
		b16To8 = TRUE;

	if (pFormat->wBitsPerSample != 16 || pFormat->wFormatTag != WAVE_FORMAT_PCM)
		b16To8 = FALSE;

	if (b16To8)
	{
		dwSize /= 2;
		pFormat->wBitsPerSample = 8;
		pFormat->nAvgBytesPerSec /= 2;
		pFormat->nBlockAlign /= 2;
	}

	pBuffer = CreateBuffer(pFormat, dwSize, dwFlags);
	if (!pBuffer)
		return(NULL);

	if (!pBuffer->Fill(pData, dwSize, b16To8))
	{
		DestroyBuffer(pBuffer);
		return(NULL);
	}

	return(pBuffer);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::DestroyBuffer   [0x1000ff50]
//
// ----------------------------------------------------------------------- //

void CDirectSoundMgr::DestroyBuffer(CDirectSoundBuffer *pBuffer)
{
	if (!m_bInitialized)
		return;

	m_Notifies.RemoveNotifies(pBuffer, 0xFFFF);

	if (pBuffer->m_pDSBuffer)
	{
		pBuffer->m_pDSBuffer->Release();
		pBuffer->m_pDSBuffer = NULL;
	}

	m_Buffers.Remove(pBuffer);
	delete pBuffer;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDSNotifyList::RemoveNotifies   [0x1000ffb0]
//
//	PURPOSE:	Removes and deletes the notifications of a buffer. An ID
//				of 0xFFFF removes all of them.
//
// ----------------------------------------------------------------------- //

void CDSNotifyList::RemoveNotifies(CDirectSoundBuffer *pBuffer, DWORD dwID)
{
	CDSNotify *pNotify, *pNext;

	pNotify = (CDSNotify*)m_pHead;
	while (pNotify)
	{
		pNext = (CDSNotify*)pNotify->m_pNext;

		// RETAIL BUG: "continue" does not move to pNext. With an ID other
		// than 0xFFFF, a notification of another ID makes an endless loop.
#ifdef LITHTECH_MODERN
		if (dwID != 0xFFFF && pNotify->m_dwID != dwID)
		{
			pNotify = pNext;	// M-B85
			continue;
		}
#else
		if (dwID != 0xFFFF && pNotify->m_dwID != dwID)
			continue;
#endif

		if (pNotify->m_pBuffer == pBuffer)
		{
			Remove(pNotify);
			delete pNotify;
		}

		pNotify = pNext;
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	ParseWave   [0x10010030]
//
//	PURPOSE:	Finds the format and the data of a wave file in memory
//
// ----------------------------------------------------------------------- //

static BOOL ParseWave(void *pWave, WAVEFORMATEX **ppFormat, void **ppData, DWORD *pdwSize)
{
	DWORD *pdw, *pdwEnd;
	DWORD dwRiff, dwType, dwLength;

	pdw = (DWORD*)pWave;
	dwRiff = *pdw++;
	dwLength = *pdw++;
	dwType = *pdw++;
	pdwEnd = (DWORD*)((BYTE*)pdw + dwLength - 4);

	if (dwRiff != mmioFOURCC('R', 'I', 'F', 'F'))
		return(FALSE);

	if (dwType != mmioFOURCC('W', 'A', 'V', 'E'))
		return(FALSE);

	*ppFormat = NULL;
	*ppData = NULL;

	while (pdw < pdwEnd)
	{
		dwType = *pdw++;
		dwLength = *pdw++;

		if (dwType == mmioFOURCC('f', 'm', 't', ' '))
		{
			*ppFormat = (WAVEFORMATEX*)pdw;
		}
		else if (dwType == mmioFOURCC('d', 'a', 't', 'a'))
		{
			*ppData = pdw;
			*pdwSize = dwLength;
			return(*ppFormat != NULL);
		}

		pdw = (DWORD*)((BYTE*)pdw + ((dwLength + 1) & ~1));
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::SetPrimaryFormat   [0x100100c0]
//
// ----------------------------------------------------------------------- //

#line 1644
BOOL CDirectSoundMgr::SetPrimaryFormat(WAVEFORMATEX *pFormat)
{
	HRESULT hr;

	if (!m_bInitialized)
		return(FALSE);

	if (!CreatePrimary())
		return(FALSE);

	if (DS_FAILS(m_pPrimary->SetFormat(pFormat)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::PlayPrimary   [0x10010120]
//
//	PURPOSE:	Plays the primary buffer all the time (this makes the
//				mixer cheaper when no sound plays)
//
// ----------------------------------------------------------------------- //

#line 1663
BOOL CDirectSoundMgr::PlayPrimary()
{
	HRESULT hr;

	if (!m_bInitialized)
		return(FALSE);

	if (!CreatePrimary())
		return(FALSE);

	if (DS_FAILS(m_pPrimary->Play(0, 0, DSBPLAY_LOOPING)))
	{
		DSMgrError(THIS_FILE, __LINE__, hr);
		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgr::CreatePrimary   [0x10010180]
//
//	PURPOSE:	Makes the primary buffer, if there is none. This needs a
//				cooperative level over DSSCL_NORMAL.
//
// ----------------------------------------------------------------------- //

#line 1688
BOOL CDirectSoundMgr::CreatePrimary()
{
	DSBUFFERDESC dsbd;
	HRESULT hr;

	if (!m_bInitialized)
		return(FALSE);

	if (m_dwCoopLevel == DSSCL_NORMAL)
		return(FALSE);

	if (!m_pPrimary)
	{
		memset(&dsbd, 0, sizeof(dsbd));
		dsbd.dwSize = sizeof(dsbd);
		dsbd.dwFlags = m_dwPrimaryFlags | DSBCAPS_PRIMARYBUFFER;

		if (DS_FAILS(m_pDS->CreateSoundBuffer(&dsbd, &m_pPrimary, NULL)))
		{
			DSMgrError(THIS_FILE, __LINE__, hr);
			return(FALSE);
		}
	}

	return(TRUE);
}


// The statics of the stream thread. The constructor and the destructor
// of m_Streams are at 0x10010220 .. 0x10010280.

// The static initializer calls the list constructor (0x10010280) and the
// list destructor (0x10010270) with a jmp: it does not expand them inline.
// inline_depth(0) gives this code.
#pragma inline_depth(0)
CDSLinkedList		CDirectSoundMgrStreamThread::m_Streams;		// 0x10019700
#pragma inline_depth()
DWORD				CDirectSoundMgrStreamThread::m_dwThreadID;	// 0x10019708
HANDLE				CDirectSoundMgrStreamThread::m_hThread;		// 0x1001970c
CRITICAL_SECTION	CDirectSoundMgrStreamThread::m_CS;			// 0x10019710
BOOL				CDirectSoundMgrStreamThread::m_bQuit;		// 0x10019728
DWORD				CDirectSoundMgrStreamThread::m_dwTermWait;	// 0x1001972c
DWORD				CDirectSoundMgrStreamThread::m_dwSleep;		// 0x10019734
BOOL				CDirectSoundMgrStreamThread::m_bThreading;	// 0x10019738


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::InitThreading   [0x10010290]
//
//	PURPOSE:	Starts the thread that updates all the streams. It sleeps
//				dwSleep ms between two updates.
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundMgrStreamThread::InitThreading(DWORD dwSleep, DWORD dwStackSize, DWORD dwTermWait, int nPriority)
{
	if (m_bThreading)
		return(TRUE);

	// RETAIL BUG: if CreateThread fails, m_bThreading stays TRUE.
	m_bThreading = TRUE;
	m_dwSleep = dwSleep;
	m_bQuit = FALSE;
	m_dwTermWait = dwTermWait;

	InitializeCriticalSection(&m_CS);

	m_hThread = CreateThread(NULL, dwStackSize, ThreadProc, &m_Streams, 0, &m_dwThreadID);
	if (!m_hThread)
	{
#ifdef LITHTECH_MODERN
		m_bThreading = FALSE;	// M-B86
#endif
		DeleteCriticalSection(&m_CS);
		return(FALSE);
	}

	if (nPriority)
		SetThreadPriority(m_hThread, nPriority);

	dprintf("CDirectSoundMgrStreamThread::InitThreading Succeeded!\n");
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::TermThreading   [0x10010330]
//
//	PURPOSE:	Stops the thread. It waits for the thread at most
//				dwTermWait ms.
//
// ----------------------------------------------------------------------- //

void CDirectSoundMgrStreamThread::TermThreading()
{
	DWORD dwExitCode;
	CDSLinkedListNode *pNode;

	if (!m_bThreading)
		return;

	m_bThreading = FALSE;

	EnterCriticalSection(&m_CS);
	m_bQuit = TRUE;
	LeaveCriticalSection(&m_CS);

	while (m_dwTermWait > 0)
	{
		GetExitCodeThread(m_hThread, &dwExitCode);
		if (dwExitCode != STILL_ACTIVE)
			break;

		Sleep(1);
		m_dwTermWait--;
	}

	CloseHandle(m_hThread);
	DeleteCriticalSection(&m_CS);

	do
	{
		pNode = m_Streams.m_pHead;
		if (pNode)
			m_Streams.Remove(pNode);
	}
	while (pNode);

	dprintf("CDirectSoundMgrStreamThread::TermThreading\n");
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::Init   [0x100103f0]
//
//	PURPOSE:	Starts the stream and adds it to the thread's list
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundMgrStreamThread::Init(CDirectSoundMgr *pMgr, WAVEFORMATEX *pFormat, DWORD dwBufferSize,
	DWORD dwFillSize, CDirectSoundBuffer *pBuffer, DWORD dwTime)
{
	if (!m_bThreading)
		return(FALSE);

	// RETAIL BUG: the code leaves the critical section, but it did not
	// enter it.
	if (!InitStream(pMgr, pFormat, dwBufferSize, dwFillSize, pBuffer, dwTime))
	{
#ifndef LITHTECH_MODERN		// M-B86
		LeaveCriticalSection(&m_CS);
#endif
		return(FALSE);
	}

	EnterCriticalSection(&m_CS);
	m_Link.m_pData = this;
	m_Streams.AddHead(&m_Link);
	LeaveCriticalSection(&m_CS);

	dprintf("CDirectSoundMgrStreamThread::Init Succeeded!\n");
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::Term   [0x10010480]
//
// ----------------------------------------------------------------------- //

void CDirectSoundMgrStreamThread::Term(BOOL bDestroyBuffer)
{
	if (!m_bInitialized)
		return;

	if (m_bThreading)
	{
		EnterCriticalSection(&m_CS);
		m_Streams.Remove(&m_Link);
		LeaveCriticalSection(&m_CS);
	}

	TermStream(bDestroyBuffer);
	dprintf("CDirectSoundMgrStreamThread::Term\n");
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::ThreadProc   [0x100104e0]
//
//	PURPOSE:	The thread: updates the streams of the list in pParam
//				until m_bQuit is TRUE
//
// ----------------------------------------------------------------------- //

DWORD WINAPI CDirectSoundMgrStreamThread::ThreadProc(LPVOID pParam)
{
	CDSLinkedListNode *pNode;

	EnterCriticalSection(&m_CS);

	while (m_bQuit != TRUE)
	{
		for (pNode=((CDSLinkedList*)pParam)->m_pHead; pNode; pNode=pNode->m_pNext)
			((CDirectSoundMgrStreamThread*)((CDSLinkedListItem*)pNode)->m_pData)->Update((DWORD)-1);

		LeaveCriticalSection(&m_CS);
		Sleep(m_dwSleep);
		EnterCriticalSection(&m_CS);
	}

	LeaveCriticalSection(&m_CS);
	return(0);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::CDirectSoundMgrStreamThread   [0x10010560]
//
// ----------------------------------------------------------------------- //

CDirectSoundMgrStreamThread::CDirectSoundMgrStreamThread()
{
	m_pBuffer = NULL;
	m_bInitialized = FALSE;
	m_dwWritePos = 0;
	m_bPlaying = FALSE;
	m_dwLastTime = 0;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::~CDirectSoundMgrStreamThread   [0x10010580]
//
// ----------------------------------------------------------------------- //

CDirectSoundMgrStreamThread::~CDirectSoundMgrStreamThread()
{
	// RETAIL BUG: TermStream does not remove the stream from m_Streams.
	// If the stream is still in the list, the thread uses a deleted
	// object.
#ifdef LITHTECH_MODERN
	Term(TRUE);				// M-B86
#else
	if (m_bInitialized)
		TermStream(TRUE);
#endif

	m_pBuffer = NULL;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::InitStream   [0x100105a0]
//
//	PURPOSE:	Gets a buffer (or makes one) and fills it from the start
//
// ----------------------------------------------------------------------- //

// The order of the first three assignments sets the registers (VC5
// stores them in another order): with m_dwFillSize first, the vtable,
// dwFillSize and dwTime get other registers.

BOOL CDirectSoundMgrStreamThread::InitStream(CDirectSoundMgr *pMgr, WAVEFORMATEX *pFormat, DWORD dwBufferSize,
	DWORD dwFillSize, CDirectSoundBuffer *pBuffer, DWORD dwTime)
{
	m_pMgr = pMgr;
	m_dwBufferSize = dwBufferSize;
	m_dwFillSize = dwFillSize;
	m_bPlaying = FALSE;

	if (pFormat->wBitsPerSample > 8)
		m_bySilence = 0;
	else
		m_bySilence = 0x80;

	if (!pBuffer)
		m_pBuffer = pMgr->CreateBuffer(pFormat, dwBufferSize, DSBCAPS_GETCURRENTPOSITION2 |
			DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME);
	else
		m_pBuffer = pBuffer;

	if (!m_pBuffer)
		return(FALSE);

	m_bInitialized = TRUE;

	if (!OnInit())
	{
		TermStream(TRUE);
		return(FALSE);
	}

	if (!Reset(dwTime))
	{
		TermStream(TRUE);
		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::TermStream   [0x10010650]
//
// ----------------------------------------------------------------------- //

void CDirectSoundMgrStreamThread::TermStream(BOOL bDestroyBuffer)
{
	if (!m_bInitialized)
		return;

	if (m_bPlaying)
		Stop();

	OnTerm();

	if (bDestroyBuffer)
		m_pMgr->DestroyBuffer(m_pBuffer);

	m_pBuffer = NULL;
	m_bInitialized = FALSE;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::OnInit   [0x100106a0]
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundMgrStreamThread::OnInit()
{
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::OnTerm   [folded]
//
//	PURPOSE:	Does nothing. In retail the two vtables point to libcmt's
//				_fpclear (0x10003f20): the linker folded OnTerm into it.
//				Thus OnTerm is not inline. The linker folds an inline
//				body (a "pick any" COMDAT) only into the other inline
//				empty functions, the destructors at 0x10010270.
//				Our link puts OnTerm in the correct group, but it keeps
//				Lith's DPrintfOutput, not _fpclear, as the one copy.
//
// ----------------------------------------------------------------------- //

void CDirectSoundMgrStreamThread::OnTerm()
{
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::Update   [0x100106b0]
//
//	PURPOSE:	Fills the free part of the buffer, at most each 100 ms.
//				A dwTime of -1 uses the current time.
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundMgrStreamThread::Update(DWORD dwTime)
{
	DWORD dwPlay, dwWrite, dwFree;

	if (!m_bPlaying)
		return(TRUE);

	if (dwTime == (DWORD)-1)
		dwTime = timeGetTime();

	if (dwTime <= m_dwLastTime + 100)
		return(TRUE);

	m_dwLastTime = dwTime;

	if (!m_pBuffer->GetCurrentPosition(&dwPlay, &dwWrite))
		return(FALSE);

	if (dwPlay >= m_dwWritePos)
	{
		if (dwPlay == m_dwWritePos)
			dwFree = m_dwBufferSize;
		else
			dwFree = dwPlay - m_dwWritePos;
	}
	else
	{
		dwFree = m_dwBufferSize + dwPlay - m_dwWritePos;
	}

	if (dwFree < m_dwFillSize)
		return(TRUE);

	return(FillChunk(m_dwWritePos, dwFree) != FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::Play   [0x10010750]
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundMgrStreamThread::Play()
{
	BOOL bRet;

	if (m_bPlaying)
		return(TRUE);

	m_pBuffer->SetLooping(TRUE);
	bRet = m_pBuffer->Play();
	if (bRet)
		m_bPlaying = TRUE;

	return(bRet);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::Stop   [0x10010780]
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundMgrStreamThread::Stop()
{
	BOOL bRet;

	if (!m_bPlaying)
		return(TRUE);

	bRet = m_pBuffer->Stop();
	if (bRet)
		m_bPlaying = FALSE;

	return(bRet);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::FillChunk   [0x100107b0]
//
//	PURPOSE:	Fills dwBytes bytes from dwPos with FillBuffer. After the
//				end of the stream, it writes silence. When a full buffer
//				of silence is written, the stream stops.
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundMgrStreamThread::FillChunk(DWORD dwPos, DWORD dwBytes)
{
	void *p1, *p2;
	DWORD n1, n2;
	DWORD dwWritten1, dwWritten2;

	if (!m_pBuffer->Lock(dwPos, dwBytes, &p1, &n1, &p2, &n2, 0))
		return(FALSE);

	dwWritten1 = 0;
	dwWritten2 = 0;

	if (m_dwSilence == 0)
	{
		if (!FillBuffer(p1, n1, &dwWritten1, p2, n2, &dwWritten2))
		{
			m_pBuffer->Unlock(p1, n1, p2, n2);
			return(FALSE);
		}
	}
	else
	{
		dwWritten1 = 0;
		dwWritten2 = 0;
	}

	if (dwWritten1 < n1)
	{
		m_dwSilence += n1 - dwWritten1;
		memset((BYTE*)p1 + dwWritten1, m_bySilence, n1 - dwWritten1);
	}

	if (dwWritten2 < n2)
	{
		m_dwSilence += n2 - dwWritten2;
		memset((BYTE*)p2 + dwWritten2, m_bySilence, n2 - dwWritten2);
	}

	if (m_dwSilence >= m_dwBufferSize)
		Stop();

	if (!n2)
		m_dwWritePos = dwPos + n1;
	else
		m_dwWritePos = n2;

	if (m_dwWritePos >= m_dwBufferSize)
		m_dwWritePos = 0;

	m_pBuffer->Unlock(p1, n1, p2, n2);
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDirectSoundMgrStreamThread::Reset   [0x10010950]
//
//	PURPOSE:	Moves to the start of the buffer and fills all of it
//
// ----------------------------------------------------------------------- //

BOOL CDirectSoundMgrStreamThread::Reset(DWORD dwTime)
{
	if (dwTime == (DWORD)-1)
		dwTime = timeGetTime();

	m_dwLastTime = dwTime;
	m_dwWritePos = 0;

	if (!m_pBuffer->SetCurrentPosition(0))
		return(FALSE);

	m_dwSilence = 0;
	return(FillChunk(m_dwWritePos, m_dwBufferSize) != FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	DSMgrError   [0x100109a0]
//
//	PURPOSE:	Reports a DirectSound error: a beep, a debug string, a
//				message box. All the switches are off by default.
//
// ----------------------------------------------------------------------- //

static void DSMgrError(char *pFile, int nLine, HRESULT hr)
{
	char szCode[64];
	char szMessage[256];
	char szOut[512];
	int nCode;

	if (g_bDSMgrBeep)
		MessageBeep(MB_ICONEXCLAMATION);

	if (!g_bDSMgrDebugOutput && !g_bDSMgrMessageBox && !g_bDSMgrLog)
		return;

	nCode = HRESULT_CODE(hr);

	strcpy(szMessage, "Unknown Error Message");
	sprintf(szCode, "Unknown Error Code");
	strcpy(szOut, g_szDSMgrLog);

	switch (hr)
	{
		case DSERR_UNSUPPORTED:
		{
			strcpy(szCode, "DSERR_UNSUPPORTED");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_GENERIC:
		{
			strcpy(szCode, "DSERR_GENERIC");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_NOAGGREGATION:
		{
			strcpy(szCode, "DSERR_NOAGGREGATION");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_OUTOFMEMORY:
		{
			strcpy(szCode, "DSERR_OUTOFMEMORY");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_INVALIDPARAM:
		{
			strcpy(szCode, "DSERR_INVALIDPARAM");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_ALLOCATED:
		{
			strcpy(szCode, "DSERR_ALLOCATED");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_CONTROLUNAVAIL:
		{
			strcpy(szCode, "DSERR_CONTROLUNAVAIL");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_INVALIDCALL:
		{
			strcpy(szCode, "DSERR_INVALIDCALL");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_PRIOLEVELNEEDED:
		{
			strcpy(szCode, "DSERR_PRIOLEVELNEEDED");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_BADFORMAT:
		{
			strcpy(szCode, "DSERR_BADFORMAT");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_NODRIVER:
		{
			strcpy(szCode, "DSERR_NODRIVER");
			strcpy(szMessage, "No message");
			break;
		}

		case DSERR_BUFFERLOST:
		{
			strcpy(szCode, "DSERR_BUFFERLOST");
			strcpy(szMessage, "No message");
			break;
		}

		case DS_OK:
		{
			strcpy(szCode, "DS_OK");
			strcpy(szMessage, "No error");
			break;
		}

		case DSERR_OTHERAPPHASPRIO:
		{
			strcpy(szCode, "DSERR_OTHERAPPHASPRIO");
			strcpy(szMessage, "No message");
			break;
		}
	}

	if (g_bDSMgrDebugOutput)
	{
		if (pFile && nLine > 0)
			sprintf(szOut, "%s, line %i: %s (%i) - %s\n", pFile, nLine, szCode, nCode, szMessage);
		else
			sprintf(szOut, "%s (%i) - %s\n", szCode, nCode, szMessage);

		OutputDebugString(szOut);
	}

	if (g_bDSMgrMessageBox)
	{
		if (pFile && nLine > 0)
			sprintf(szOut, "%s, line %i\n\n%s (%i)\n\n%s", pFile, nLine, szCode, nCode, szMessage);
		else
			sprintf(szOut, "%s (%i)\n\n%s", szCode, nCode, szMessage);

		MessageBox(NULL, szOut, "DirectSoundMgr", MB_ICONEXCLAMATION);
	}
}



