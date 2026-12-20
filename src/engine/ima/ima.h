// ----------------------------------------------------------------------- //
//
// MODULE  : IMA.H
//
// PURPOSE : The play lists of ima.dll, and what the driver includes
//
// NOTES   : The play lists are the same code as those of cdaudio.dll,
//           with the name in a char array in place of a CString.
//
// ----------------------------------------------------------------------- //

#ifndef __IMA_H__
#define __IMA_H__


// Includes...

#include <windows.h>
#include <objbase.h>
#include <stdio.h>
#include <string.h>
// Nothing here uses math.h. But with it, VC5 puts the inline CIMAMgr
// constructor and destructor after ima_OnSongEnd (0x10001a50, 0x10001a90),
// as in retail, with or without an old ima.pch. Without it, VC5 puts them
// after ima_PlayMotif and ima_StopMotif. (mmsystem.h first has the same
// effect; WIN32_LEAN_AND_MEAN moves them earlier.)
#include <math.h>

#include "dynarray.h"
#include "musicmgr.h"
#include "imamgr.h"


// ----------------------------------------------------------------------- //
//  The doubly linked lists of the engine (AppHeaders/dlink.h).
// ----------------------------------------------------------------------- //

class DLink
{
public:
	DLink *m_pPrev, *m_pNext;
	void *m_pData;
};

__inline void dl_TieOff(DLink *pLink)
{
	pLink->m_pNext = pLink->m_pPrev = pLink;
}

__inline void dl_Insert(DLink *pAfter, DLink *pLink)
{
	pLink->m_pPrev = pAfter;
	pLink->m_pNext = pAfter->m_pNext;
	pLink->m_pPrev->m_pNext = pLink->m_pNext->m_pPrev = pLink;
}

__inline void dl_Remove(DLink *pLink)
{
	pLink->m_pPrev->m_pNext = pLink->m_pNext;
	pLink->m_pNext->m_pPrev = pLink->m_pPrev;
}


// ----------------------------------------------------------------------- //
//  A play list: a named list of songs (CSong*). 0x124 bytes.
// ----------------------------------------------------------------------- //

class CPlayList
{
public:

	CPlayList()
	{
		m_Link.m_pData = this;
		m_iCurSong = (DWORD)-1;
		m_bLoop = FALSE;
		m_dwUnknown120 = 0;
	}

	~CPlayList();

	void Term()
	{
		m_szName[0] = 0;
		m_iCurSong = 0;
		m_Songs.Term();
	}

	void SetCurSong(DWORD iSong)
	{
		if (iSong < m_Songs.GetSize()) m_iCurSong = iSong;
	}

	DLink				m_Link;				// 0x00
	char				m_szName[256];		// 0x0c
	CMoArray<void*>		m_Songs;			// 0x10c: CSong*
	DWORD				m_iCurSong;			// 0x118: index into m_Songs
	BOOL				m_bLoop;			// 0x11c
	DWORD				m_dwUnknown120;		// 0x120: cleared, never read
};


// ----------------------------------------------------------------------- //
//  The play lists, and the one that plays.
// ----------------------------------------------------------------------- //

class CPlayListMgr
{
public:

	CPlayListMgr()
	{
		m_pCurPlayList = NULL;
		dl_TieOff(&m_Head);
	}

	~CPlayListMgr() { Term(); }

	void Term()
	{
		DLink *pCur, *pNext;

		pCur = m_Head.m_pNext;
		while (pCur != &m_Head)
		{
			pNext = pCur->m_pNext;
			dl_Remove(pCur);
			delete (CPlayList*)pCur->m_pData;
			pCur = pNext;
		}

		dl_TieOff(&m_Head);
		m_pCurPlayList = NULL;
	}

	// 0x10001af0
	// NEAR: same size. In the second inline SetSize(0) of the m_Songs
	// constructor, retail pushes the argument before the four stores of
	// _InitArray; VC5 here pushes it after them. The same NEAR is in
	// cdaudio.dll. Tried: the full Blood II Dynarray.h.
	CPlayList* CreatePlayList(char *pName)
	{
		if (!pName) return(NULL);

		CPlayList *pPlayList = new CPlayList;
		if (!pPlayList) return(NULL);

		strcpy(pPlayList->m_szName, pName);
		pPlayList->m_iCurSong = 0;
		pPlayList->m_Songs.Term();
		pPlayList->m_bLoop = FALSE;
		pPlayList->m_dwUnknown120 = 0;
		dl_Insert(&m_Head, &pPlayList->m_Link);

		return(pPlayList);
	}

	// 0x10001440 (in ima_GetPlayList)
	// NEAR: retail loads m_Head.m_pNext into eax, compares, and then
	// copies it to edi; VC5 here loads it into edi. Tried: for, while,
	// do-while, a second pointer, a head pointer, inline helpers, a
	// result variable.
	CPlayList* GetPlayList(char *pName)
	{
		for (DLink *pCur = m_Head.m_pNext; pCur != &m_Head; pCur = pCur->m_pNext)
		{
			CPlayList *pPlayList = (CPlayList*)pCur->m_pData;
			if (strcmp(pPlayList->m_szName, pName) == 0) return(pPlayList);
		}

		return(NULL);
	}

	DLink		m_Head;
	CPlayList*	m_pCurPlayList;
};


// The destructor is after CPlayListMgr: VC5 puts the inline functions of
// the precompiled headers in the order of their definitions.
inline CPlayList::~CPlayList()
{
	Term();
}


#endif // __IMA_H__
