/****************************************************************************
;
;	 MODULE:		MUSICMGR (.CPP)
;
;	PURPOSE:		MIDI music manager class
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// No source is known for this library. We wrote it from the code in
// Shogo.exe 0x417f40 .. 0x418070 (see musicmgr.h).


// Includes...

#include "stdafx.h"
#include "musicmgr.h"
#include "mmsystem.h"


// Statics...

HINSTANCE CMusicMgr::s_hInst = NULL;					// 0x439394


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CMusicMgr::Init   [0x417f40]
//
//	PURPOSE:	Initialization
//
// ----------------------------------------------------------------------- //

BOOL CMusicMgr::Init(HINSTANCE hInst, HWND hWnd, BOOL bDisable)
{
	m_hInst    = hInst;
	m_hWnd     = hWnd;
	m_pCurSong = NULL;
	s_hInst    = hInst;

	if (midiOutGetNumDevs() == 0)
	{
		m_bEnabled = FALSE;
	}
	else
	{
		m_bEnabled = TRUE;
	}

	if (bDisable)
	{
		m_bEnabled = FALSE;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CMusicMgr::Term   [0x417f90]
//
//	PURPOSE:	Termination
//
// ----------------------------------------------------------------------- //

void CMusicMgr::Term()
{
	RemoveAll();

	if (m_pCurSong)
	{
		m_pCurSong->Stop();
	}

	for (int i = 0; i < m_aSongs.GetSize(); i++)
	{
		CMusicSong* pSong = (CMusicSong*)m_aSongs.GetAt(i);
		if (pSong) delete pSong;
	}

	m_aSongs.RemoveAll();
	m_mapSongs.RemoveAll();

	m_hWnd     = NULL;
	m_pCurSong = NULL;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CMusicMgr::RemoveAll   [0x417ff0]
//
//	PURPOSE:	Stops the current song and deletes all of the songs
//
// ----------------------------------------------------------------------- //

void CMusicMgr::RemoveAll()
{
	if (m_pCurSong)
	{
		m_pCurSong->Stop();
	}

	for (int i = 0; i < m_aSongs.GetSize(); i++)
	{
		CMusicSong* pSong = (CMusicSong*)m_aSongs.GetAt(i);
		if (pSong) delete pSong;
	}

	m_aSongs.RemoveAll();
	m_mapSongs.RemoveAll();

	m_pCurSong = NULL;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CMusicMgr::PlayCurSong   [0x418040]
//
//	PURPOSE:	Plays the current song again
//
// ----------------------------------------------------------------------- //

BOOL CMusicMgr::PlayCurSong()
{
	if (!m_pCurSong) return(FALSE);

	return(m_pCurSong->Play());
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CMusicMgr::OnNotify   [0x418050]
//
//	PURPOSE:	Handles MM_MCINOTIFY: plays a looped song again when it
//				gets to its end
//
// ----------------------------------------------------------------------- //

void CMusicMgr::OnNotify(WPARAM wParam, LPARAM lParam)
{
	if (wParam == MCI_NOTIFY_SUCCESSFUL)
	{
		if (m_pCurSong && m_pCurSong->m_bLoop)
		{
			PlayCurSong();
		}
	}
}
