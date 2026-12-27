// ----------------------------------------------------------------------- //
//
// MODULE  : IMA.CPP
//
// PURPOSE : ima.dll, the music driver of the engine for the Interactive
//           Music Architecture
//
// NOTES   : The one export, MusicDLLSetup, fills the SMusicMgr of the
//           engine (musicmgr.h) with the functions below. A song is a
//           section file of IMA (CIMAMgr, imamgr.cpp). A play list is a
//           list of songs; when a song ends, the engine notifies the
//           manager, and ima_OnSongEnd queues the next song of the list.
//           Retail range 0x10001000..0x10001d50. The same file is in
//           Blood II (IMA.DLL is byte for byte the same).
//
// ----------------------------------------------------------------------- //


// Includes...

#include "ima.h"


// Globals...

CIMAMgr			g_IMAMgr;						// 0x100105a0
CPlayListMgr	g_PlayLists;					// 0x10010590

SMusicMgr*		g_pMusicMgr = NULL;				// 0x100106ec
DBOOL			g_bPaused = DFALSE;				// 0x100106f0


// Prototypes...

void			ima_Term();
DBOOL			ima_Init(SMusicMgr *pMusicMgr);
DBOOL			ima_SetDataDirectory(char *szDataDir);
DBOOL			ima_InitInstruments(char *szDLSFile, char *szStyleFile);
void*			ima_CreateSong(char *pFileName);
void*			ima_GetSong(char *pFileName);
void			ima_DestroySong(void *pSong);
DBOOL			ima_PlayBreak(void *pSong, DDWORD dwPlayBoundaryFlags);
DWORD			ima_ConvertBoundary(DDWORD dwPlayBoundaryFlags);
void*			ima_CreatePlayList(char *szPlayListName);
void*			ima_GetPlayList(char *szPlayListName);
DBOOL			ima_AddSongToList(void *pPlayList, void *pSong);
void*			ima_GetSongFromList(void *pPlayList, DDWORD dwIndex);
void			ima_RemoveList(void *pPlayList);
DBOOL			ima_PlayList(void *pPlayList, void *pTransition, DBOOL bLoop, DDWORD dwPlayBoundaryFlags);
DBOOL			ima_PlayMotif(char *szMotifName, DBOOL bLoop);
DBOOL			ima_StopMotif(char *szMotifName);
void			ima_DestroyAllSongs();
void			ima_Stop(DDWORD dwPlayBoundaryFlags);
DBOOL			ima_Pause(DDWORD dwPlayBoundaryFlags);
DBOOL			ima_Resume();
unsigned short	ima_GetVolume();
void			ima_SetVolume(unsigned short vol);
void			ima_OnSongEnd(void *pSong);


// ----------------------------------------------------------------------- //
// 0x100010e0

extern "C" __declspec(dllexport) void MusicDLLSetup(SMusicMgr *pMusicMgr)
{
	pMusicMgr->Init				= ima_Init;
	pMusicMgr->Term				= ima_Term;
	pMusicMgr->SetDataDirectory	= ima_SetDataDirectory;
	pMusicMgr->InitInstruments	= ima_InitInstruments;
	pMusicMgr->CreateSong		= ima_CreateSong;
	pMusicMgr->GetSong			= ima_GetSong;
	pMusicMgr->DestroySong		= ima_DestroySong;
	pMusicMgr->PlayBreak		= ima_PlayBreak;
	pMusicMgr->CreatePlayList	= ima_CreatePlayList;
	pMusicMgr->GetPlayList		= ima_GetPlayList;
	pMusicMgr->AddSongToList	= ima_AddSongToList;
	pMusicMgr->GetSongFromList	= ima_GetSongFromList;
	pMusicMgr->RemoveList		= ima_RemoveList;
	pMusicMgr->PlayList			= ima_PlayList;
	pMusicMgr->PlayMotif		= ima_PlayMotif;
	pMusicMgr->StopMotif		= ima_StopMotif;
	pMusicMgr->DestroyAllSongs	= ima_DestroyAllSongs;
	pMusicMgr->Stop				= ima_Stop;
	pMusicMgr->Pause			= ima_Pause;
	pMusicMgr->Resume			= ima_Resume;
	pMusicMgr->GetVolume		= ima_GetVolume;
	pMusicMgr->SetVolume		= ima_SetVolume;
}


// ----------------------------------------------------------------------- //
// 0x10001180

void ima_Term()
{
	g_pMusicMgr = NULL;

	g_IMAMgr.Term();

	g_PlayLists.Term();
}


// ----------------------------------------------------------------------- //
// 0x10001200

DBOOL ima_Init(SMusicMgr *pMusicMgr)
{
	if (pMusicMgr && pMusicMgr->m_hWnd)
	{
		ima_Term();

		pMusicMgr->m_bValid = DFALSE;

		if (!g_IMAMgr.Init((HWND)pMusicMgr->m_hWnd, TRUE, ima_OnSongEnd, ima_DestroySong))
		{
			pMusicMgr->ConsolePrint("IMA:  Unable to initialize.");
			return(DFALSE);
		}

		g_pMusicMgr = pMusicMgr;
		pMusicMgr->m_ulCaps = MUSIC_VOLUMECONTROL | MUSIC_INSTRUMENTSET | MUSIC_MOTIFSAVAIL;
		g_pMusicMgr->m_bValid = DTRUE;
		g_pMusicMgr->m_bEnabled = DTRUE;
		g_bPaused = DFALSE;

		return(DTRUE);
	}

	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x10001280

DBOOL ima_SetDataDirectory(char *szDataDir)
{
	if (!g_pMusicMgr) return(DFALSE);

	return(g_IMAMgr.SetDataDirectory(szDataDir));
}


// ----------------------------------------------------------------------- //
// 0x100012a0

DBOOL ima_InitInstruments(char *szDLSFile, char *szStyleFile)
{
	if (szDLSFile && szStyleFile && g_pMusicMgr)
	{
		if (!g_IMAMgr.InitInstruments(szDLSFile, szStyleFile))
		{
			g_pMusicMgr->ConsolePrint("IMA:  Invalid instrument files.");
			return(DFALSE);
		}

		return(DTRUE);
	}

	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x100012f0

void* ima_CreateSong(char *pFileName)
{
	if (!pFileName) return(NULL);
	if (!g_pMusicMgr) return(NULL);

	CSong *pSong = g_IMAMgr.CreateSong(pFileName);
	if (!pSong)
	{
		g_pMusicMgr->ConsolePrint("IMA:  Could not load song, %s", pFileName);
	}

	return(pSong);
}


// ----------------------------------------------------------------------- //
// 0x10001340

void* ima_GetSong(char *pFileName)
{
	if (!pFileName) return(NULL);
	if (!g_pMusicMgr) return(NULL);

	return(g_IMAMgr.GetSong(pFileName));
}


// ----------------------------------------------------------------------- //
// 0x10001370

void ima_DestroySong(void *pSong)
{
}


// ----------------------------------------------------------------------- //
// 0x10001380

DBOOL ima_PlayBreak(void *pSong, DDWORD dwPlayBoundaryFlags)
{
	if (g_pEngine && pSong && g_pMusicMgr)
	{
		if (!g_pMusicMgr->m_bEnabled) return(DTRUE);

		g_IMAMgr.m_pCurSong = (CSong*)pSong;
		return(g_IMAMgr.PlaySong(NULL, FALSE, ima_ConvertBoundary(dwPlayBoundaryFlags)));
	}

	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x100013d0. The MUSIC_ boundaries of the engine to those of CIMAMgr.

DWORD ima_ConvertBoundary(DDWORD dwPlayBoundaryFlags)
{
	switch (dwPlayBoundaryFlags)
	{
		case MUSIC_IMMEDIATE:	return(IMA_IMMEDIATE);
		case MUSIC_NEXTMEASURE:	return(IMA_NEXTMEASURE);
		case MUSIC_NEXTSONG:	return(IMA_NEXTSONG);
		case MUSIC_QUEUE:		return(IMA_QUEUE);
		default:				return(IMA_IMMEDIATE);
	}
}


// ----------------------------------------------------------------------- //
// 0x10001410

void* ima_CreatePlayList(char *szPlayListName)
{
	if (!szPlayListName) return(NULL);
	if (!g_pMusicMgr) return(NULL);

	return(g_PlayLists.CreatePlayList(szPlayListName));
}


// ----------------------------------------------------------------------- //
// 0x10001440

void* ima_GetPlayList(char *szPlayListName)
{
	if (!szPlayListName) return(NULL);
	if (!g_pMusicMgr) return(NULL);

	return(g_PlayLists.GetPlayList(szPlayListName));
}


// ----------------------------------------------------------------------- //
// 0x100014c0

DBOOL ima_AddSongToList(void *pPlayList, void *pSong)
{
	if (pPlayList && pSong && g_pMusicMgr)
	{
		CPlayList *pList = (CPlayList*)pPlayList;
		return(pList->m_Songs.Append(pSong));
	}

	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x100015f0
// RETAIL BUG: it never gives a song. It returns NULL for each list and
// index.

void* ima_GetSongFromList(void *pPlayList, DDWORD dwIndex)
{
	if (!pPlayList || !g_pMusicMgr) return(NULL);

#ifdef LITHTECH_MODERN
	// M-B76
	CPlayList *pList = (CPlayList*)pPlayList;
	if (dwIndex < pList->m_Songs.GetSize()) return(pList->m_Songs[dwIndex]);
#endif
	return(NULL);
}


// ----------------------------------------------------------------------- //
// 0x10001600
// RETAIL BUG: when the list plays, g_PlayLists.m_pCurPlayList keeps the
// address of the deleted list. The next song end reads it.

void ima_RemoveList(void *pPlayList)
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
// 0x10001640. With a transition song, the transition plays first, and the
// list starts with its first song after it.

DBOOL ima_PlayList(void *pPlayList, void *pTransition, DBOOL bLoop, DDWORD dwPlayBoundaryFlags)
{
	if (!g_pEngine) return(DFALSE);
	if (!pPlayList) return(DFALSE);
	if (!g_pMusicMgr) return(DFALSE);

	CPlayList *pList = (CPlayList*)pPlayList;
	if (pList->m_Songs.GetSize() == 0) return(DFALSE);

	pList->SetCurSong(0);
	pList->m_bLoop = bLoop;

	void *pSong = pList->m_Songs[pList->m_iCurSong];
	if (!pSong) return(DFALSE);

	DBOOL bRet = DFALSE;
	g_PlayLists.m_pCurPlayList = pList;

	if (pTransition)
	{
		pList->SetCurSong(pList->m_Songs.GetSize() - 1);
		g_IMAMgr.m_pCurSong = (CSong*)pTransition;

		if (g_pMusicMgr->m_bEnabled && !g_bPaused)
		{
			bRet = g_IMAMgr.PlaySong(NULL, FALSE, ima_ConvertBoundary(dwPlayBoundaryFlags));
		}
	}
	else
	{
		g_IMAMgr.m_pCurSong = (CSong*)pSong;

		if (g_pMusicMgr->m_bEnabled && !g_bPaused)
		{
			bRet = g_IMAMgr.PlaySong(NULL, FALSE, ima_ConvertBoundary(dwPlayBoundaryFlags));
		}
	}

	return(bRet);
}


// ----------------------------------------------------------------------- //
// 0x10001730

void ima_Stop(DDWORD dwPlayBoundaryFlags)
{
	if (g_pEngine && g_pMusicMgr)
	{
		g_IMAMgr.Stop(ima_ConvertBoundary(dwPlayBoundaryFlags));

		g_PlayLists.m_pCurPlayList = NULL;
		g_IMAMgr.m_pCurSong = NULL;
		g_bPaused = DFALSE;
	}
}


// ----------------------------------------------------------------------- //
// 0x10001780

DBOOL ima_Pause(DDWORD dwPlayBoundaryFlags)
{
	if (!g_pEngine) return(DFALSE);
	if (!g_pMusicMgr) return(DFALSE);

	g_bPaused = DTRUE;
	return(g_IMAMgr.Stop(ima_ConvertBoundary(dwPlayBoundaryFlags)));
}


// ----------------------------------------------------------------------- //
// 0x100017c0

DBOOL ima_Resume()
{
	if (g_pEngine && g_pMusicMgr && g_pMusicMgr->m_bEnabled && g_IMAMgr.m_pCurSong)
	{
		g_bPaused = DFALSE;
		return(g_IMAMgr.PlaySong(NULL, FALSE, IMA_IMMEDIATE));
	}

	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x10001800. A motif plays only over a song that plays.

DBOOL ima_PlayMotif(char *szMotifName, DBOOL bLoop)
{
	if (g_pEngine && g_pMusicMgr && szMotifName)
	{
		if (g_IMAMgr.IsPlaying() && !g_bPaused)
		{
			if (g_pMusicMgr->m_bEnabled)
			{
				if (!g_IMAMgr.PlayMotif(szMotifName, bLoop))
				{
					g_pMusicMgr->ConsolePrint("IMA:  Could not play motif, %s", szMotifName);
					return(DFALSE);
				}
			}

			return(DTRUE);
		}
	}

	return(DFALSE);
}


// ----------------------------------------------------------------------- //
// 0x10001890

DBOOL ima_StopMotif(char *szMotifName)
{
	if (!g_pEngine) return(DFALSE);
	if (!g_pMusicMgr) return(DFALSE);
	if (!szMotifName) return(DFALSE);

	return(g_IMAMgr.StopMotif(szMotifName));
}


// ----------------------------------------------------------------------- //
// 0x100018c0

void ima_DestroyAllSongs()
{
	if (g_pEngine && g_pMusicMgr)
	{
		ima_Stop(MUSIC_IMMEDIATE);

		g_PlayLists.Term();

		g_IMAMgr.DestroyAllMotifs();
		g_IMAMgr.DestroyAllSongs();
	}
}


// ----------------------------------------------------------------------- //
// 0x10001960

unsigned short ima_GetVolume()
{
	if (!g_pEngine) return(0);
	if (!g_pMusicMgr) return(0);

	return(g_IMAMgr.GetVolume());
}


// ----------------------------------------------------------------------- //
// 0x10001990

void ima_SetVolume(unsigned short vol)
{
	if (g_pEngine && g_pMusicMgr)
	{
		g_IMAMgr.SetVolume(vol);
	}
}


// ----------------------------------------------------------------------- //
// 0x100019c0. CIMAMgr calls it when a song ends: queue the next song of
// the current list, or the list again when it loops. When there is no
// next song, forget the list.
// NEAR: retail keeps &pList->m_iCurSong in edx (lea before the compare)
// and the size in esi (push esi), 4 bytes more. Tried: an inline
// SetCurSong or NextSong of CPlayList, a reference, a pointer, an index
// variable, if and else in other orders (11 forms). Also tried: a goto
// to one clear block (from either branch); a DWORD pointer. The AVP2
// form (pNext = NULL, one "if (!pNext)" after the if and else) gives
// the retail block order (the clear block after the song test, the loop
// branch at the end), but it keeps zero in edx and the loop branch
// jumps to the test, not to the clear block.

void ima_OnSongEnd(void *pSong)
{
	if (!g_pMusicMgr) return;

	CPlayList *pList = g_PlayLists.m_pCurPlayList;
	if (!pList) return;
	if (g_bPaused) return;

	DWORD iNext = pList->m_iCurSong + 1;
	if (iNext < pList->m_Songs.GetSize())
	{
		pList->m_iCurSong = iNext;

		void *pNext = pList->m_Songs[iNext];
		if (pNext)
		{
			g_IMAMgr.m_pCurSong = (CSong*)pNext;

			if (g_pMusicMgr->m_bEnabled) g_IMAMgr.PlaySong(NULL, FALSE, IMA_QUEUE);
			return;
		}
	}
	else if (pList->m_bLoop)
	{
		ima_PlayList(pList, NULL, DTRUE, MUSIC_QUEUE);
		return;
	}

	g_PlayLists.m_pCurPlayList = NULL;
}
