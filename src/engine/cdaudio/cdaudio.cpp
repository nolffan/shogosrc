// ----------------------------------------------------------------------- //
//
// MODULE  : CDAUDIO.CPP
//
// PURPOSE : cdaudio.dll, the CD audio music driver of the engine
//
// NOTES   : The one export, MusicDLLSetup, fills the SMusicMgr of the
//           engine (musicmgr.h) with the functions below. They play Red
//           Book tracks through the CRedMgr of lithshared (MCI). A "song"
//           is a track number, and a play list is a list of them. A
//           hidden window receives MM_MCINOTIFY from MCI, and then the
//           next track of the current list starts.
//           Retail range 0x10001000..0x10001cdc. AVP2's cdaudio.cpp is a
//           later form of the same file.
//
// ----------------------------------------------------------------------- //


// Includes...

#include "cdaudio.h"


// Globals...

static char		s_szWndClass[] = "CDAudio";		// 0x10019090
static char		s_szWndCaption[] = "Caption";	// 0x10019098
DWORD			g_dwUnknown100190a0 = 100;		// 0x100190a0: no reference

CRedMgr			g_RedMgr;						// 0x1001ca78
CPlayListMgr	g_PlayLists;					// 0x1001ca68

DWORD			g_nCurTrack = 0;				// 0x1001cad0: the track that plays
DBOOL			g_bRepeatTrack = DFALSE;		// 0x1001cad4: never set
DBOOL			g_bPaused = DFALSE;				// 0x1001cad8
DWORD			g_dwPausePos = 0;				// 0x1001cadc: TMSF where Pause stopped
DWORD			g_dwUnknown1001cae0 = 0;		// 0x1001cae0: no reference
DWORD			g_dwUnknown1001cae4 = 0;		// 0x1001cae4: no reference
SMusicMgr*		g_pMusicMgr = NULL;				// 0x1001cae8
HWND			g_hWnd = NULL;					// 0x1001caec: the window of the driver
HWND			g_hWndApp = NULL;				// 0x1001caf0: the window of the engine
HINSTANCE		g_hInstance = NULL;				// 0x1001caf4


// Prototypes...

void			cdaudio_Term();
DBOOL			cdaudio_Init(SMusicMgr *pMusicMgr);
BOOL			cdaudio_CreateWindow();
LRESULT CALLBACK cdaudio_WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
DBOOL			cdaudio_SetDataDirectory(char *szDataDir);
DBOOL			cdaudio_InitInstruments(char *szDLSFile, char *szStyleFile);
void*			cdaudio_CreateSong(char *pFileName);
void*			cdaudio_GetSong(char *pFileName);
void			cdaudio_DestroySong(void *pSong);
DBOOL			cdaudio_PlayBreak(void *pSong, DDWORD dwPlayBoundaryFlags);
void*			cdaudio_CreatePlayList(char *szPlayListName);
void*			cdaudio_GetPlayList(char *szPlayListName);
DBOOL			cdaudio_AddSongToList(void *pPlayList, void *pSong);
void*			cdaudio_GetSongFromList(void *pPlayList, DDWORD dwIndex);
void			cdaudio_RemoveList(void *pPlayList);
DBOOL			cdaudio_PlayList(void *pPlayList, void *pTransition, DBOOL bLoop, DDWORD dwPlayBoundaryFlags);
DBOOL			cdaudio_PlayMotif(char *szMotifName, DBOOL bLoop);
DBOOL			cdaudio_StopMotif(char *szMotifName);
void			cdaudio_DestroyAllSongs();
void			cdaudio_Stop(DDWORD dwPlayBoundaryFlags);
DBOOL			cdaudio_Pause(DDWORD dwPlayBoundaryFlags);
DBOOL			cdaudio_Resume();
unsigned short	cdaudio_GetVolume();
void			cdaudio_SetVolume(unsigned short vol);
void			cdaudio_OnMCINotify();


// ----------------------------------------------------------------------- //
// 0x100010e0

extern "C" __declspec(dllexport) void MusicDLLSetup(SMusicMgr *pMusicMgr)
{
	pMusicMgr->Init				= cdaudio_Init;
	pMusicMgr->Term				= cdaudio_Term;
	pMusicMgr->SetDataDirectory	= cdaudio_SetDataDirectory;
	pMusicMgr->InitInstruments	= cdaudio_InitInstruments;
	pMusicMgr->CreateSong		= cdaudio_CreateSong;
	pMusicMgr->GetSong			= cdaudio_GetSong;
	pMusicMgr->DestroySong		= cdaudio_DestroySong;
	pMusicMgr->PlayBreak		= cdaudio_PlayBreak;
	pMusicMgr->CreatePlayList	= cdaudio_CreatePlayList;
	pMusicMgr->GetPlayList		= cdaudio_GetPlayList;
	pMusicMgr->AddSongToList	= cdaudio_AddSongToList;
	pMusicMgr->GetSongFromList	= cdaudio_GetSongFromList;
	pMusicMgr->RemoveList		= cdaudio_RemoveList;
	pMusicMgr->PlayList			= cdaudio_PlayList;
	pMusicMgr->PlayMotif		= cdaudio_PlayMotif;
	pMusicMgr->StopMotif		= cdaudio_StopMotif;
	pMusicMgr->DestroyAllSongs	= cdaudio_DestroyAllSongs;
	pMusicMgr->Stop				= cdaudio_Stop;
	pMusicMgr->Pause			= cdaudio_Pause;
	pMusicMgr->Resume			= cdaudio_Resume;
	pMusicMgr->GetVolume		= cdaudio_GetVolume;
	pMusicMgr->SetVolume		= cdaudio_SetVolume;
}


// ----------------------------------------------------------------------- //
// 0x10001180

void cdaudio_Term()
{
	g_RedMgr.Term();

	g_PlayLists.Term();

	if (g_hWnd)
	{
		DestroyWindow(g_hWnd);
		g_hWnd = NULL;
	}

	g_hWndApp = NULL;
	g_hInstance = NULL;
	g_pMusicMgr = NULL;
}


// ----------------------------------------------------------------------- //
// 0x10001220

DBOOL cdaudio_Init(SMusicMgr *pMusicMgr)
{
	if (pMusicMgr && pMusicMgr->m_hWnd && pMusicMgr->m_hInstance)
	{
		cdaudio_Term();

		pMusicMgr->m_bValid = DFALSE;
		g_hInstance = (HINSTANCE)pMusicMgr->m_hInstance;
		g_hWndApp = (HWND)pMusicMgr->m_hWnd;

		if (cdaudio_CreateWindow())
		{
			if (!g_RedMgr.Init(g_hWnd))
			{
				DestroyWindow(g_hWnd);
				g_hWnd = NULL;
				return(DFALSE);
			}

			if (g_RedMgr.IsVolumeControl())
				pMusicMgr->m_ulCaps = MUSIC_VOLUMECONTROL;
			else
				pMusicMgr->m_ulCaps = 0;

			g_pMusicMgr = pMusicMgr;
			pMusicMgr->m_bValid = DTRUE;

			g_bPaused = DFALSE;
			g_dwPausePos = 0;
			g_pMusicMgr->m_bEnabled = DTRUE;

			return(DTRUE);
		}
	}

	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x100012d0. The hidden child window that MCI notifies.

BOOL cdaudio_CreateWindow()
{
	WNDCLASS wc;

	if (!GetClassInfo(g_hInstance, s_szWndClass, &wc))
	{
		wc.style         = 0;
		wc.lpfnWndProc   = cdaudio_WndProc;
		wc.cbClsExtra    = 0;
		wc.cbWndExtra    = 0;
		wc.hInstance     = g_hInstance;
		wc.hIcon         = NULL;
		wc.hCursor       = NULL;
		wc.hbrBackground = NULL;
		wc.lpszMenuName  = NULL;
		wc.lpszClassName = s_szWndClass;

		if (!RegisterClass(&wc)) return(FALSE);
	}

	g_hWnd = CreateWindow(s_szWndClass, s_szWndCaption, WS_CHILD,
		CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
		g_hWndApp, NULL, g_hInstance, NULL);

	return(g_hWnd != NULL);
}


// ----------------------------------------------------------------------- //
// 0x10001390
// RETAIL BUG: each MM_MCINOTIFY counts as "the track is done", whatever
// wParam is. MCI also notifies a play that a new play supersedes
// (MCI_NOTIFY_SUPERSEDED) or that stops (MCI_NOTIFY_ABORTED). Thus a new
// play list can skip to its second track.

LRESULT CALLBACK cdaudio_WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (uMsg == MM_MCINOTIFY && g_RedMgr.IsValid())
	{
#ifdef LITHTECH_MODERN
		// M-B77: a play that a new play supersedes, or that stops, is not
		// the end of the track.
		if (wParam == MCI_NOTIFY_SUPERSEDED || wParam == MCI_NOTIFY_ABORTED) return(0);
#endif
		cdaudio_OnMCINotify();
		return(0);
	}

	return(DefWindowProc(hWnd, uMsg, wParam, lParam));
}


// ----------------------------------------------------------------------- //
// 0x100013d0 (the linker folds InitInstruments into it)

DBOOL cdaudio_SetDataDirectory(char *szDataDir)
{
	return(DTRUE);
}

DBOOL cdaudio_InitInstruments(char *szDLSFile, char *szStyleFile)
{
	return(DTRUE);
}


// ----------------------------------------------------------------------- //
// 0x100013e0. A song is a track number: its "file name" is the number.

void* cdaudio_CreateSong(char *pFileName)
{
	if (!pFileName) return(NULL);
	if (!g_pMusicMgr) return(NULL);

	return((void*)atoi(pFileName));
}


// ----------------------------------------------------------------------- //
// 0x10001400

void* cdaudio_GetSong(char *pFileName)
{
	if (!g_pMusicMgr) return(NULL);

	return(cdaudio_CreateSong(pFileName));
}


// ----------------------------------------------------------------------- //
// 0x10001420

void cdaudio_DestroySong(void *pSong)
{
}


// ----------------------------------------------------------------------- //
// 0x10001430

void* cdaudio_CreatePlayList(char *szPlayListName)
{
	if (!szPlayListName) return(NULL);
	if (!g_pMusicMgr) return(NULL);

	return(g_PlayLists.CreatePlayList(szPlayListName));
}


// ----------------------------------------------------------------------- //
// 0x10001460

void* cdaudio_GetPlayList(char *szPlayListName)
{
	if (!szPlayListName) return(NULL);
	if (!g_pMusicMgr) return(NULL);

	return(g_PlayLists.GetPlayList(szPlayListName));
}


// ----------------------------------------------------------------------- //
// 0x100014e0

DBOOL cdaudio_AddSongToList(void *pPlayList, void *pSong)
{
	if (pPlayList && pSong && g_pMusicMgr)
	{
		CPlayList *pList = (CPlayList*)pPlayList;
		return(pList->m_Songs.Append((DWORD)pSong));
	}

	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x100015e0
// RETAIL BUG: it never gives a song. It returns NULL for each list and
// index.

void* cdaudio_GetSongFromList(void *pPlayList, DDWORD dwIndex)
{
	if (!pPlayList || !g_pMusicMgr) return(NULL);

#ifdef LITHTECH_MODERN
	// M-B76
	CPlayList *pList = (CPlayList*)pPlayList;
	if (dwIndex < pList->m_Songs.GetSize()) return((void*)pList->m_Songs[dwIndex]);
#endif
	return(NULL);
}


// ----------------------------------------------------------------------- //
// 0x100015f0
// RETAIL BUG: when the list plays, g_PlayLists.m_pCurPlayList keeps the
// address of the deleted list. The next MM_MCINOTIFY and Resume read it.

void cdaudio_RemoveList(void *pPlayList)
{
	if (!pPlayList) return;
	if (!g_pMusicMgr) return;

	CPlayList *pList = (CPlayList*)pPlayList;
#ifdef LITHTECH_MODERN
	// M-B75
	if (g_PlayLists.m_pCurPlayList == pList) g_PlayLists.m_pCurPlayList = NULL;
#endif
	dl_Remove(&pList->m_Link);
	delete pList;
}


// ----------------------------------------------------------------------- //
// 0x10001630

DBOOL cdaudio_PlayList(void *pPlayList, void *pTransition, DBOOL bLoop, DDWORD dwPlayBoundaryFlags)
{
	if (g_RedMgr.IsValid() && pPlayList && g_pMusicMgr)
	{
		CPlayList *pList = (CPlayList*)pPlayList;
		g_PlayLists.m_pCurPlayList = pList;

		if (pList->m_Songs.GetSize() != 0)
		{
			if (pList->m_Songs.GetSize() > 0) pList->m_iCurSong = 0;

			pList->m_bLoop = bLoop;

			DWORD nTrack = pList->m_Songs[pList->m_iCurSong];
			if (nTrack)
			{
				g_dwPausePos = 0;
				g_nCurTrack = nTrack;
				g_bRepeatTrack = DFALSE;

				if (g_pMusicMgr->m_bEnabled && !g_bPaused)
				{
					return(g_RedMgr.PlayTrack(nTrack));
				}
			}
		}
	}

	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x100016b0

void cdaudio_Stop(DDWORD dwPlayBoundaryFlags)
{
	if (!g_RedMgr.IsValid()) return;
	if (!g_pMusicMgr) return;

	g_bPaused = DFALSE;
	g_dwPausePos = 0;
	g_PlayLists.m_pCurPlayList = NULL;

	g_RedMgr.Stop();
}


// ----------------------------------------------------------------------- //
// 0x100016e0

DBOOL cdaudio_Pause(DDWORD dwPlayBoundaryFlags)
{
	if (!g_RedMgr.IsValid()) return(DFALSE);
	if (!g_pMusicMgr) return(DFALSE);

	DBOOL bRet = g_RedMgr.Pause();
	g_dwPausePos = g_RedMgr.GetPosition();
	g_bPaused = DTRUE;

	return(bRet);
}


// ----------------------------------------------------------------------- //
// 0x10001730

DBOOL cdaudio_Resume()
{
	if (g_RedMgr.IsValid() && g_pMusicMgr && g_pMusicMgr->m_bEnabled)
	{
		CPlayList *pList = g_PlayLists.m_pCurPlayList;
		if (pList)
		{
			DWORD nTrack = pList->m_Songs[pList->m_iCurSong];
			if (!nTrack)
			{
				g_PlayLists.m_pCurPlayList = NULL;
				return(DFALSE);
			}

			g_bPaused = DFALSE;

			if (!g_dwPausePos)
			{
				g_nCurTrack = nTrack;
				g_bRepeatTrack = DFALSE;

				if (g_pMusicMgr->m_bEnabled) return(g_RedMgr.PlayTrack(nTrack));
				return(DTRUE);
			}

			DWORD nPauseTrack = MCI_TMSF_TRACK(g_dwPausePos);
			if (nPauseTrack)
			{
				UINT32 nLen = g_RedMgr.GetTrackLen(nPauseTrack);

				g_bRepeatTrack = DFALSE;
				g_nCurTrack = nPauseTrack;

				DBOOL bRet = g_RedMgr.Play(nPauseTrack, MCI_TMSF_MINUTE(g_dwPausePos), MCI_TMSF_SECOND(g_dwPausePos), MCI_TMSF_FRAME(g_dwPausePos),
					nPauseTrack, MCI_MSF_MINUTE(nLen), MCI_MSF_SECOND(nLen), MCI_MSF_FRAME(nLen));
				g_dwPausePos = 0;

				return(bRet);
			}
		}
	}

	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x10001830 (the linker folds PlayMotif and StopMotif into it)

DBOOL cdaudio_PlayBreak(void *pSong, DDWORD dwPlayBoundaryFlags)
{
	return(DFALSE);
}

DBOOL cdaudio_PlayMotif(char *szMotifName, DBOOL bLoop)
{
	return(DFALSE);
}

DBOOL cdaudio_StopMotif(char *szMotifName)
{
	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x10001840

void cdaudio_DestroyAllSongs()
{
	g_PlayLists.Term();

	cdaudio_Stop(0);
}


// ----------------------------------------------------------------------- //
// 0x100018b0

unsigned short cdaudio_GetVolume()
{
	if (!g_pMusicMgr) return(0);

	return((unsigned short)g_RedMgr.GetVolume());
}


// ----------------------------------------------------------------------- //
// 0x100018d0

void cdaudio_SetVolume(unsigned short vol)
{
	if (!g_pMusicMgr) return;

	g_RedMgr.SetVolume(vol);
}


// ----------------------------------------------------------------------- //
// 0x100018f0. MM_MCINOTIFY: a track is done. Start the next track of the
// current list, or the list again when it loops. When there is no next
// track, forget the list.
// NEAR: 8 bytes more. Retail has one copy of the block that clears
// m_pCurPlayList: the path with no next track (no loop) jumps into the
// copy after the track test. VC5 gives two copies here. The zero register
// and all other code are the same. Tried: the AVP2 shape (one nTrack for
// the two paths, at each place of its declaration), goto, if/else and
// early-return forms. The AVP2 shape gives the retail block order, but
// it keeps g_pMusicMgr in esi and loses the zero register in edx. With
// "if (!bLoop) { clear; return; }" in the else branch, VC5 keeps two
// copies of the clear block (175 bytes).

void cdaudio_OnMCINotify()
{
	if (!g_pMusicMgr) return;
	if (!g_pMusicMgr->m_bEnabled) return;

	if (g_nCurTrack && g_bRepeatTrack)
	{
		g_RedMgr.PlayTrack(g_nCurTrack);
		return;
	}

	CPlayList *pList = g_PlayLists.m_pCurPlayList;
	if (!pList) return;
	if (g_bPaused) return;
	if (g_dwPausePos) return;

	DWORD iNext = pList->m_iCurSong + 1;
	if (iNext < pList->m_Songs.GetSize())
	{
		pList->m_iCurSong = iNext;
		DWORD nTrack = pList->m_Songs[iNext];
		if (!nTrack)
		{
			g_PlayLists.m_pCurPlayList = NULL;
			return;
		}

		g_nCurTrack = nTrack;
		g_bRepeatTrack = DFALSE;

		if (g_pMusicMgr->m_bEnabled) g_RedMgr.PlayTrack(nTrack);
	}
	else
	{
		if (pList->m_bLoop)
		{
			cdaudio_PlayList(pList, NULL, DTRUE, 0);
			return;
		}

		g_PlayLists.m_pCurPlayList = NULL;
	}
}
