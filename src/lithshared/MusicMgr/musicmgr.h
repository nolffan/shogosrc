/****************************************************************************
;
;	 MODULE:		MUSICMGR (.H)
;
;	PURPOSE:		MIDI music manager class
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// No source is known for this library. We wrote it from the code in
// Shogo.exe (0x417f40 .. 0x418070). The names CMusicMgr and CMusicSong are
// ours: the image has no strings or symbols for them. The launcher calls
// the manager g_pMusicMgr.
//
// Shogo.exe keeps only Init, Term, RemoveAll, PlayCurSong and OnNotify.
// The functions that load and play the songs are not in the image (the
// launcher does not call them), thus CMusicSong is known only from the
// virtual calls and one data member.


#ifndef _MUSICMGR_H_
#define _MUSICMGR_H_

// A default library, as RegMgr (regmgr.h)

#ifndef NO_PRAGMA_LIBS
	#pragma comment (lib, "musicmgr.lib")
#endif


// Classes...

// ----------------------------------------------------------------------- //
//
//	CMusicSong - one song (a MIDI sequence, played through MCI)
//
//	The manager deletes the songs through the virtual destructor of
//	CObject (vtable slot 1). It calls slot 12 (+0x30) to stop a song and
//	slot 13 (+0x34) to play it. The functions in slots 5 .. 11 and the
//	data before m_bLoop (+0x14c) are not known.
//
// ----------------------------------------------------------------------- //

class CMusicSong : public CObject
{
public:
	virtual void			Unknown5() { }
	virtual void			Unknown6() { }
	virtual void			Unknown7() { }
	virtual void			Unknown8() { }
	virtual void			Unknown9() { }
	virtual void			Unknown10() { }
	virtual void			Unknown11() { }
	virtual BOOL			Stop() { return(FALSE); }			// +0x30
	virtual BOOL			Play() { return(FALSE); }			// +0x34

	BYTE					m_aUnknown[0x148];					// +0x004
	BOOL					m_bLoop;							// +0x14c
};


// ----------------------------------------------------------------------- //
//
//	CMusicMgr - the music manager (0x40 bytes)
//
// ----------------------------------------------------------------------- //

class CMusicMgr
{
public:
	CMusicMgr() { m_pCurSong = NULL; m_hWnd = NULL; }
	~CMusicMgr() { Term(); }

	BOOL					Init(HINSTANCE hInst, HWND hWnd, BOOL bDisable = FALSE);
	void					Term();

	void					RemoveAll();
	BOOL					PlayCurSong();

	void					OnNotify(WPARAM wParam, LPARAM lParam);

	BOOL					IsEnabled() { return(m_bEnabled); }

	static HINSTANCE		s_hInst;

private:
	CObArray				m_aSongs;							// +0x00
	CMapStringToOb			m_mapSongs;							// +0x14
	CMusicSong*				m_pCurSong;							// +0x30
	HWND					m_hWnd;								// +0x34
	HINSTANCE				m_hInst;							// +0x38
	BOOL					m_bEnabled;							// +0x3c
};


// EOF...

#endif
