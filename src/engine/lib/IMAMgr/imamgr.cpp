// ----------------------------------------------------------------------- //
//
// MODULE  : IMAMGR.CPP
//
// PURPOSE : CIMAMgr, the music manager of ima.dll over the Interactive
//           Music Architecture
//
// NOTES   : Retail range 0x10001d50..0x100029b0. The engine object comes
//           from IMUSIC25.DLL, the real-time objects from IMRT25.DLL and
//           the synthesizer from MSYNTH25.DLL.
//
// ----------------------------------------------------------------------- //


// Includes...

#include <windows.h>
#include <objbase.h>
#include <stdio.h>
#include <string.h>

#include "imamgr.h"


// Globals...

HINSTANCE		g_hIMRT = NULL;				// 0x100106f4: IMRT25.DLL
IAAEngine		*g_pEngine = NULL;			// 0x100106f8
IAASynth		*g_pSynth = NULL;			// 0x100106fc

static HINSTANCE s_hIMRT = NULL;			// 0x10010700: IMRT25.DLL, loaded once

#ifdef LITHTECH_MODERN
// M-B92 (docs/MODERN.md): the timer thread of the music runtime can be in
// the engine object when Term releases it. There is no call that waits for
// the thread. Thus Term does not release the engine and the synthesizer:
// they stay here, and the next Init uses them again.
static IAAEngine	*s_pKeptEngine = NULL;
static IAASynth		*s_pKeptSynth = NULL;

// The code of the runtime must stay in memory too. This DLL imports
// IMUSIC25.DLL and MSYNTH25.DLL (which loads AM18.DLL), so it is sufficient
// to keep this DLL.
static void ima_KeepLoaded()
{
	MEMORY_BASIC_INFORMATION info;
	char szPath[MAX_PATH];

	if (!VirtualQuery(&s_pKeptEngine, &info, sizeof(info))) return;
	if (!GetModuleFileName((HINSTANCE)info.AllocationBase, szPath, sizeof(szPath))) return;
	LoadLibrary(szPath);
}


// M-B92: the scheduler thread of IMUSIC25.DLL plays and releases the events
// of a section. Play, Stop and Release change the same lists in the thread
// of the caller, and the runtime has no lock for this: a list can break,
// and the game crashes or hangs. But the scheduler thread keeps a critical
// section of the engine object (0x35442c99..0x35442efb) from the time when
// it wakes to the time when it waits again. Thus we enter it too. The
// position in the object is that of the version of 1997-05-08, which is the
// one of the game. With a different version, there is no lock.
#define IMUSIC_TIMESTAMP	0x3371340c
#define IMUSIC_SIZEOFIMAGE	0x25000
#define IMUSIC_LOCK			0xdc

static BOOL ima_IsKnownRuntime()
{
	static int s_nKnown = -1;

	if (s_nKnown < 0)
	{
		BYTE *pBase = (BYTE*)GetModuleHandle("IMUSIC25");
		if (!pBase) return(FALSE);

		IMAGE_NT_HEADERS *pNT = (IMAGE_NT_HEADERS*)(pBase + ((IMAGE_DOS_HEADER*)pBase)->e_lfanew);
		s_nKnown = (pNT->FileHeader.TimeDateStamp == IMUSIC_TIMESTAMP &&
			pNT->OptionalHeader.SizeOfImage == IMUSIC_SIZEOFIMAGE);
	}

	return(s_nKnown);
}

CEngineLock::CEngineLock()
{
	m_pLock = NULL;
	if (!s_pKeptEngine || !ima_IsKnownRuntime()) return;

	m_pLock = (CRITICAL_SECTION*)((BYTE*)s_pKeptEngine + IMUSIC_LOCK);
	EnterCriticalSection(m_pLock);
}

CEngineLock::~CEngineLock()
{
	if (m_pLock) LeaveCriticalSection(m_pLock);
}
#endif


// ----------------------------------------------------------------------- //
// 0x10001d50. Make the engine (when *ppEngine is NULL) and attach the
// real-time objects of IMRT25.DLL to it.

static HRESULT __stdcall ima_CreateEngine(IAAEngine **ppEngine, IAANotifySink *pSink, DWORD dwFlags)
{
	IAARealTime			*pRealTime;
	IAAClock			*pClock;
	IUnknown			*pPart;
	IUnknown			*pUnknown;
	AllocAARealTimeFn	pfnAllocRealTime;
	AllocAAClockFn		pfnAllocClock;
	AllocAAMIDIOutFn	pfnAllocMIDIOut;
	HRESULT				hr;

	if (!ppEngine) return(E_POINTER);

	g_hIMRT = s_hIMRT;
	if (!g_hIMRT)
	{
		g_hIMRT = LoadLibrary("IMRT25");
		s_hIMRT = g_hIMRT;
		if (!g_hIMRT) return(E_FAIL);

#ifdef LITHTECH_MODERN
		ima_KeepLoaded();	// M-B92
#endif
	}

	pfnAllocRealTime = (AllocAARealTimeFn)GetProcAddress(g_hIMRT, "_AllocAARealTime@4");
	pfnAllocClock = (AllocAAClockFn)GetProcAddress(g_hIMRT, "_AllocAAClock@4");
	pfnAllocMIDIOut = (AllocAAMIDIOutFn)GetProcAddress(g_hIMRT, "_AllocAAMIDIOut@4");
	if (!pfnAllocRealTime || !pfnAllocClock || !pfnAllocMIDIOut) return(E_FAIL);

	if (!*ppEngine)
	{
		hr = _AllocAAEngine2(ppEngine, dwFlags);
		if (FAILED(hr)) return(hr);
	}

	hr = pfnAllocRealTime(&pRealTime);
	if (FAILED(hr))
	{
		(*ppEngine)->Release();
		return(hr);
	}

	hr = pfnAllocClock(&pClock);
	if (FAILED(hr))
	{
		(*ppEngine)->Release();
		pRealTime->Release();
		return(hr);
	}

	pRealTime->SetClock(pClock);
	pClock->Release();

	(*ppEngine)->SetRealTime(pRealTime);

	pRealTime->QueryInterface(IID_IMA_43, (void**)&pPart);
	(*ppEngine)->SetRealTimePart(pPart);
	pPart->Release();

	pRealTime->QueryInterface(IID_IMA_44, (void**)&pUnknown);
	pUnknown->Release();

	if (pSink) (*ppEngine)->SetNotifySink(pSink);

	pRealTime->Release();

	return(S_OK);
}


// ----------------------------------------------------------------------- //
// 0x10001ef0. A loop clears m_pPersonalities: VC5 makes it "rep stosd"
// with "lea edi" first, as retail. memset puts "lea edi" last.
// RETAIL BUG: it does not examine the result of new before it calls
// QueryInterface on the sink.

BOOL CIMAMgr::Init(HWND hWnd, BOOL bInitSynth, IMACallbackFn pfnSongEnd, IMACallbackFn pfnMotifEnd)
{
	IAANotifySink *pSink;

	Term();

#ifdef LITHTECH_MODERN
	// M-B92: the engine of the Init before, if there was one.
	if (!s_pKeptEngine)
	{
		if (FAILED(ima_CreateEngine(&g_pEngine, NULL, 0)))
		{
			g_pEngine = NULL;
			return(FALSE);
		}
		s_pKeptEngine = g_pEngine;
	}
	g_pEngine = s_pKeptEngine;

	if (bInitSynth && !s_pKeptSynth) SynthesizerSimpleInit(g_pEngine, &s_pKeptSynth, hWnd);
	g_pSynth = s_pKeptSynth;
#else
	if (FAILED(ima_CreateEngine(&g_pEngine, NULL, 0))) return(FALSE);

	if (bInitSynth) SynthesizerSimpleInit(g_pEngine, &g_pSynth, hWnd);
#endif

	for (int i = 0; i < 8; i++) m_pPersonalities[i] = NULL;

	m_pNotifySink = new CNotifySink(this);
#ifdef LITHTECH_MODERN
	// M-B78: without the sink, no song could follow another.
	if (!m_pNotifySink)
	{
		Term();
		return(FALSE);
	}
#endif
	m_pNotifySink->QueryInterface(IID_IMA_45, (void**)&pSink);
	if (pSink)
	{
		g_pEngine->SetNotifySink(pSink);
		pSink->Release();
	}

	m_hWnd = hWnd;
	m_pfnSongEnd = pfnSongEnd;
	m_pfnMotifEnd = pfnMotifEnd;

	return(TRUE);
}


#ifdef LITHTECH_MODERN
// M-B90: do the directory and the file name fit in a path buffer (256)?
static BOOL PathFits(const char *szDir, const char *szFile)
{
	return(szFile && strlen(szDir) + strlen(szFile) < 256);
}
#endif


// ----------------------------------------------------------------------- //
// 0x10002000. The loader of the engine finds the files in this directory.

BOOL CIMAMgr::SetDataDirectory(char *szDir)
{
	if (!g_pEngine) return(FALSE);

#ifdef LITHTECH_MODERN
	// M-B90: the name comes from the server (its variable MusicDirectory).
	// It must have room for a backslash.
	if (szDir && strlen(szDir) + 2 > sizeof(m_szDataDir)) return(FALSE);
#endif

	if (szDir)
	{
		if (strlen(szDir) == 0)
		{
			strcpy(m_szDataDir, ".\\");
		}
		else
		{
			strcpy(m_szDataDir, szDir);
			if (m_szDataDir[strlen(m_szDataDir) - 1] != '\\')
			{
				sprintf(m_szDataDir, "%s\\", m_szDataDir);
			}
		}

		IAALoader *pLoader = g_pEngine->GetLoader();
		if (pLoader)
		{
			pLoader->SetSearchDirectory(m_szDataDir, 0x10000);
			g_pEngine->SetLoader(pLoader);
			pLoader->Release();
		}
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
// 0x100020d0

void CIMAMgr::Term()
{
	if (g_pEngine)
	{
		DestroyAllSongs();
		DestroyAllMotifs();
	}

	for (int i = 0; i < 8; i++)
	{
		if (!m_pPersonalities[i]) break;

		m_pPersonalities[i]->Unload();
		m_pPersonalities[i]->Release();
		m_pPersonalities[i] = NULL;
	}

	if (m_hInstruments)
	{
		g_pSynth->UnloadInstruments(m_hInstruments);
		m_hInstruments = 0;
	}

	if (m_pNotifySink)
	{
		m_pNotifySink->Release();
		m_pNotifySink = NULL;
	}

#ifdef LITHTECH_MODERN
	// M-B92: s_pKeptSynth and s_pKeptEngine keep them.
	g_pSynth = NULL;
	g_pEngine = NULL;
#else
	if (g_pSynth)
	{
		g_pSynth->Release();
		g_pSynth = NULL;
	}

	if (g_pEngine)
	{
		g_pEngine->Release();
		g_pEngine = NULL;
	}
#endif

	m_hWnd = NULL;
	m_pCurSong = NULL;
}


// ----------------------------------------------------------------------- //
// 0x10002170

void CIMAMgr::DestroyAllSongs()
{
#ifdef LITHTECH_MODERN
	CEngineLock lock;	// M-B92
#endif
	g_pEngine->Stop(3);

	CIMALink *pCur = m_Songs.m_pHead;
	while (pCur)
	{
		CSong *pSong = (CSong*)pCur;
		pCur = m_Songs.GetNext(pCur);
		delete pSong;
	}

	m_Songs.m_pHead = NULL;
	m_Songs.m_nCount = 0;
	m_pCurSong = NULL;
}


// ----------------------------------------------------------------------- //
// 0x100021d0

void CIMAMgr::DestroyAllMotifs()
{
#ifdef LITHTECH_MODERN
	CEngineLock lock;	// M-B92
#endif
	g_pEngine->Stop(3);

	CIMALink *pCur = m_Motifs.m_pHead;
	while (pCur)
	{
		CMotif *pMotif = (CMotif*)pCur;
		pCur = m_Motifs.GetNext(pCur);
		delete pMotif;
	}

	m_Motifs.m_pHead = NULL;
	m_Motifs.m_nCount = 0;
	m_pCurMotif = NULL;
}


// ----------------------------------------------------------------------- //
// 0x10002230. Each file loads one time only.

CSong* CIMAMgr::CreateSong(char *szFile)
{
	char szPath[256];

	if (!szFile) return(NULL);
#ifdef LITHTECH_MODERN
	if (!PathFits(m_szDataDir, szFile)) return(NULL);	// M-B90
#endif

	sprintf(szPath, "%s%s", m_szDataDir, szFile);

	CSong *pSong = GetSong(szFile);
	if (pSong) return(pSong);

	pSong = new CSong;
	if (!pSong->Load(szPath))
	{
		delete pSong;
		return(NULL);
	}

	AddSong(pSong);

	return(pSong);
}


// ----------------------------------------------------------------------- //
// 0x100022f0
// NEAR: same size. Retail increments m_nCount with edx before it reads
// m_pCurSong. Here the compiler puts the increment between other
// instructions.

void CIMAMgr::AddSong(CSong *pSong)
{
	m_Songs.AddTail(pSong);

	if (!m_pCurSong) m_pCurSong = pSong;
}


// ----------------------------------------------------------------------- //
// 0x10002390

CSong* CIMAMgr::GetSong(char *szFile)
{
	char szPath[256];

	if (!szFile) return(NULL);
#ifdef LITHTECH_MODERN
	if (!PathFits(m_szDataDir, szFile)) return(NULL);	// M-B90
#endif

	sprintf(szPath, "%s%s", m_szDataDir, szFile);

	CIMALink *pCur = m_Songs.m_pHead;
	while (pCur)
	{
		CSong *pSong = (CSong*)pCur;
		pCur = m_Songs.GetNext(pCur);
		if (stricmp(pSong->m_szName, szPath) == 0) return(pSong);
	}

	return(NULL);
}


// ----------------------------------------------------------------------- //
// 0x10002420. With a file name, the song of the file becomes the current
// song first.

BOOL CIMAMgr::PlaySong(char *szFile, BOOL bLoop, DWORD dwBoundary)
{
	if (szFile) m_pCurSong = CreateSong(szFile);

	if (!m_pCurSong) return(FALSE);

	return(m_pCurSong->Play(bLoop, dwBoundary));
}


// ----------------------------------------------------------------------- //
// 0x10002460

BOOL CIMAMgr::Stop(DWORD dwBoundary)
{
#ifdef LITHTECH_MODERN
	CEngineLock lock;	// M-B92
#endif
	DWORD dwFlags;

	if (!m_pCurSong) return(FALSE);
	if (!g_pEngine) return(FALSE);

	switch (dwBoundary)
	{
		case IMA_NEXTSONG:	dwFlags = 4; break;
		default:			dwFlags = 3; break;
	}

	return(SUCCEEDED(g_pEngine->Stop(dwFlags)));
}


// ----------------------------------------------------------------------- //
// 0x100024b0. Load the DLS collection, and the personalities of the style
// file (8 at most).
// RETAIL BUG: when the style has more than 8 personalities, the loop
// writes the ninth into m_pfnSongEnd, after the array.

BOOL CIMAMgr::InitInstruments(char *szDLSFile, char *szStyleFile)
{
	char szPath[256];
	IAAStyle *pStyle;

	if (!g_pSynth) return(FALSE);

	for (int i = 0; i < 8; i++)
	{
		if (!m_pPersonalities[i]) break;

		m_pPersonalities[i]->Unload();
		m_pPersonalities[i]->Release();
		m_pPersonalities[i] = NULL;
	}

	if (m_hInstruments)
	{
		g_pSynth->UnloadInstruments(m_hInstruments);
		m_hInstruments = 0;
	}

#ifdef LITHTECH_MODERN
	if (!PathFits(m_szDataDir, szDLSFile) || !PathFits(m_szDataDir, szStyleFile)) return(FALSE);	// M-B90
#endif
	sprintf(szPath, "%s%s", m_szDataDir, szDLSFile);
	if (FAILED(g_pSynth->LoadInstruments(szPath, &m_hInstruments))) return(FALSE);

	sprintf(szPath, "%s%s", m_szDataDir, szStyleFile);
	if (FAILED(_LoadStyleFile(g_pEngine, szPath, &pStyle))) return(FALSE);
	if (!pStyle) return(FALSE);

	m_pPersonalities[0] = pStyle->GetFirstPersonality();
	if (!m_pPersonalities[0])
	{
		pStyle->Release();
		return(FALSE);
	}

	int iPersonality = 0;
	BOOL bRet = TRUE;
	while (m_pPersonalities[iPersonality] && bRet && iPersonality < 8)
	{
		HRESULT hr = m_pPersonalities[iPersonality]->Load(0);
		if (FAILED(hr)) bRet = FALSE;

		if (bRet)
		{
			IAAPersonality *pPrev = m_pPersonalities[iPersonality];
			iPersonality++;
#ifdef LITHTECH_MODERN
			// M-B79: the array is full. (Retail writes one entry more,
			// NULL or a ninth personality, into m_pfnSongEnd.)
			if (iPersonality >= 8) break;
#endif
			m_pPersonalities[iPersonality] = pStyle->GetNextPersonality(pPrev);
		}
	}

	pStyle->Release();

	return(bRet);
}


// ----------------------------------------------------------------------- //
// 0x10002640. A looped song plays again; for the others, tell ima.cpp.

BOOL CIMAMgr::OnSectionEnd(IAASection *pSection)
{
	CIMALink *pCur = m_Songs.m_pHead;
	while (pCur)
	{
		CSong *pSong = static_cast<CSong*>(pCur);
		pCur = m_Songs.GetNext(pCur);

		if (pSong->m_pSection == pSection)
		{
			if (pSong->m_bLoop) return(pSong->Play(TRUE, IMA_NEXTSONG));

			if (m_pfnSongEnd) m_pfnSongEnd(pSong);
		}
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
// 0x100026c0

BOOL CIMAMgr::OnSectionStart(IAASection *pSection)
{
	return(TRUE);
}


// ----------------------------------------------------------------------- //
// 0x100026d0

BOOL CIMAMgr::OnMotifEnd(IAAMotif *pMotif)
{
	CIMALink *pCur = m_Motifs.m_pHead;
	while (pCur)
	{
		CMotif *pCurMotif = (CMotif*)pCur;
		pCur = m_Motifs.GetNext(pCur);

		if (pCurMotif->m_pMotif == pMotif)
		{
			if (pCurMotif->m_bLoop) return(SUCCEEDED(pCurMotif->m_pMotif->Play(1, 0)));

			if (m_pfnMotifEnd) m_pfnMotifEnd(pCurMotif);
		}
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
// 0x10002750

WORD CIMAMgr::GetVolume()
{
	return(g_pEngine->GetMasterVolume());
}


// ----------------------------------------------------------------------- //
// 0x10002760

BOOL CIMAMgr::SetVolume(WORD wVolume)
{
	return(SUCCEEDED(g_pEngine->SetMasterVolume(wVolume)));
}


// ----------------------------------------------------------------------- //
// 0x10002780. Find the motif in the list, or else in the style of the
// current song.
// RETAIL BUG: when the style has no motif of this name, it does not
// return NULL: it returns the last motif of the list, or an undefined
// value when the list is empty.
// NEAR: 284 of 322 bytes. Retail keeps zero in edi for all of the
// function, keeps the loop motif in the argument slot, and gives each
// "return(NULL)" its own epilogue. More than 20 forms were tried.

CMotif* CIMAMgr::GetMotif(char *szName)
{
	CMotif *pMotif;

	if (!g_pEngine) return(NULL);

	CIMALink *pCur = m_Motifs.m_pHead;
	while (pCur)
	{
		pMotif = (CMotif*)pCur;
		pCur = m_Motifs.GetNext(pCur);

		if (stricmp(pMotif->m_pMotif->GetName(), szName) == 0) return(pMotif);
	}

	if (!m_pCurSong) return(NULL);

	IAAStyle *pStyle = m_pCurSong->m_pSection->GetStyle();
	if (!pStyle) return(NULL);

	IAAMotif *pAAMotif = pStyle->FindMotif(szName);
	pStyle->Release();
#ifdef LITHTECH_MODERN
	if (!pAAMotif) return(NULL);	// M-B80
#else
	if (!pAAMotif) return(pMotif);
#endif

	CMotif *pNew = new CMotif;
	if (pNew && pNew->Init(pAAMotif))
	{
		m_Motifs.AddTail(pNew);
		return(pNew);
	}

	pAAMotif->Release();
	if (pNew) delete pNew;

	return(NULL);
}


// ----------------------------------------------------------------------- //
// 0x100028d0. A motif plays only over a song that plays. Without a name,
// the current motif plays again.
// RETAIL BUG: it does not use bLoop. Nothing sets CMotif::m_bLoop, thus a
// motif never loops.

BOOL CIMAMgr::PlayMotif(char *szName, BOOL bLoop)
{
#ifdef LITHTECH_MODERN
	CEngineLock lock;	// M-B92
#endif
	if (!g_pEngine) return(FALSE);
	if (!m_pCurSong) return(FALSE);
	if (!m_pCurSong->IsPlaying()) return(FALSE);

	if (szName) m_pCurMotif = GetMotif(szName);

	if (!m_pCurMotif) return(FALSE);

	return(SUCCEEDED(m_pCurMotif->m_pMotif->Play(1, 0)));
}


// ----------------------------------------------------------------------- //
// 0x10002940. Without a name, stop the current motif.

BOOL CIMAMgr::StopMotif(char *szName)
{
#ifdef LITHTECH_MODERN
	CEngineLock lock;	// M-B92
#endif
	if (!g_pEngine) return(FALSE);

	CMotif *pMotif;
	if (szName)
		pMotif = GetMotif(szName);
	else
		pMotif = m_pCurMotif;

	if (!pMotif) return(FALSE);

	pMotif->m_pMotif->Stop(0);

	return(TRUE);
}
