// ----------------------------------------------------------------------- //
//
// MODULE  : CDAUDIO.H
//
// PURPOSE : The play lists of cdaudio.dll, and what the driver includes
//
// ----------------------------------------------------------------------- //

#ifndef __CDAUDIO_H__
#define __CDAUDIO_H__


// Includes...

#include <afxwin.h>
#include <mmsystem.h>
#include <stdlib.h>
#include <string.h>

#include "redmgr.h"
#include "dynarray.h"
#include "musicmgr.h"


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
//  A play list: a named list of track numbers. m_Link links it into the
//  list of the driver (m_Link.m_pData is the play list). 0x28 bytes.
// ----------------------------------------------------------------------- //

class CPlayList
{
public:

	CPlayList()
	{
		m_Link.m_pData = this;
		m_iCurSong = (DWORD)-1;
		m_bLoop = FALSE;
		m_dwUnknown24 = 0;
	}

	~CPlayList();

	void Term()
	{
		m_sName.Empty();
		m_iCurSong = 0;
		m_Songs.Term();
	}

	DLink				m_Link;			// 0x00
	CString				m_sName;		// 0x0c
	CMoArray<DWORD>		m_Songs;		// 0x10: track numbers
	DWORD				m_iCurSong;		// 0x1c: index into m_Songs
	BOOL				m_bLoop;		// 0x20
	DWORD				m_dwUnknown24;	// 0x24: cleared, never read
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

	// 0x10001a70
	// NEAR: same size. In the second inline SetSize(0) of the m_Songs
	// constructor (from Init), retail pushes the argument before the four
	// stores of _InitArray; VC5 here pushes it after them. Tried: Init in
	// the class, DWORD cache sizes.
	CPlayList* CreatePlayList(char *pName)
	{
		if (!pName) return(NULL);

		CPlayList *pPlayList = new CPlayList;
		if (!pPlayList) return(NULL);

		pPlayList->m_sName = pName;
		pPlayList->m_iCurSong = 0;
		pPlayList->m_Songs.Term();
		pPlayList->m_bLoop = FALSE;
		pPlayList->m_dwUnknown24 = 0;
		dl_Insert(&m_Head, &pPlayList->m_Link);

		return(pPlayList);
	}

	CPlayList* GetPlayList(char *pName)
	{
		for (DLink *pCur = m_Head.m_pNext; pCur != &m_Head; pCur = pCur->m_pNext)
		{
			CPlayList *pPlayList = (CPlayList*)pCur->m_pData;
			if (strcmp(pPlayList->m_sName, pName) == 0) return(pPlayList);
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


#endif // __CDAUDIO_H__
