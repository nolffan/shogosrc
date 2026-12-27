// ----------------------------------------------------------------------- //
//
// MODULE  : IMAMGR.H
//
// PURPOSE : The music manager of ima.dll over the Interactive Music
//           Architecture: songs (sections), motifs, the instruments and
//           the notifications of the engine
//
// ----------------------------------------------------------------------- //

#ifndef __IMAMGR_H__
#define __IMAMGR_H__


// Includes...

#include "imusic.h"


// The boundaries (ima.cpp converts the MUSIC_ values of the engine).

#define IMA_IMMEDIATE		0
#define IMA_NEXTMEASURE		1
#define IMA_NEXTSONG		2
#define IMA_QUEUE			3


#ifdef LITHTECH_MODERN
// M-B92 (docs/MODERN.md): keeps the scheduler thread of the music runtime
// out of its event lists while an object of this class exists.
class CEngineLock
{
public:
	CEngineLock();
	~CEngineLock();

private:
	CRITICAL_SECTION	*m_pLock;
};
#endif


// ----------------------------------------------------------------------- //
//  A circular list, doubly linked, of objects that derive from CIMALink.
// ----------------------------------------------------------------------- //

class CIMALink
{
public:
	CIMALink	*m_pPrev;
	CIMALink	*m_pNext;
};

// T derives from CIMALink.
template<class T>
class CIMALinkList
{
public:

	CIMALinkList()	{ m_nCount = 0; m_pHead = NULL; }
	~CIMALinkList()	{ m_pHead = NULL; m_nCount = 0; }

	// Each use of p is a new conversion to CIMALink*. Each branch
	// increments m_nCount: with one increment after the branches, VC5
	// moves the next load of the caller between its load and its store
	// (CIMAMgr::AddSong, 0x100022f0).
	void AddTail(T *p)
	{
		if (m_pHead)
		{
			CIMALink *pTail = m_pHead->m_pPrev;
			pTail->m_pNext->m_pPrev = p;
			((CIMALink*)p)->m_pNext = pTail->m_pNext;
			((CIMALink*)p)->m_pPrev = pTail;
			pTail->m_pNext = p;
			m_nCount++;
		}
		else
		{
			CIMALink *pLink = p;
			pLink->m_pNext = p;
			pLink->m_pPrev = p;
			m_pHead = p;
			m_nCount++;
		}
	}

	CIMALink* GetNext(CIMALink *pLink)
	{
		return((pLink->m_pNext == m_pHead) ? NULL : pLink->m_pNext);
	}

	DWORD		m_nCount;
	CIMALink	*m_pHead;
};


// ----------------------------------------------------------------------- //
//  A song: one section file (imasong.cpp). 0x11c bytes.
// ----------------------------------------------------------------------- //

class CSong : public CIMALink
{
public:

	CSong()
	{
		m_szName[0] = 0;
		m_bLoop = FALSE;
		m_dwUnknown118 = 0;
		m_pSection = NULL;
	}

	virtual ~CSong() { Term(); }

	BOOL	Load(char *szFile);
	void	Term();
	BOOL	Play(BOOL bLoop, DWORD dwBoundary);
	BOOL	Stop(DWORD dwBoundary);

	BOOL	IsPlaying()
	{
		if (!m_pSection) return(FALSE);
		return(m_pSection->IsPlaying());
	}

	IAASection	*m_pSection;		// 0x0c
	char		m_szName[256];		// 0x10
	DWORD		m_dwUnknown110;		// 0x110: never used
	BOOL		m_bLoop;			// 0x114
	DWORD		m_dwUnknown118;		// 0x118: cleared, never read
};


// ----------------------------------------------------------------------- //
//  A motif of the style of the current song. 0x10 bytes.
// ----------------------------------------------------------------------- //

class CMotif : public CIMALink
{
public:

	CMotif()
	{
		m_pMotif = NULL;
		m_bLoop = FALSE;
	}

	~CMotif()
	{
		if (m_pMotif) m_pMotif->Release();
		m_pMotif = NULL;
	}

	BOOL Init(IAAMotif *pMotif)
	{
		m_pMotif = pMotif;
		return(pMotif != NULL);
	}

	IAAMotif	*m_pMotif;			// 0x08
	BOOL		m_bLoop;			// 0x0c: nothing sets it
};


typedef void (*IMACallbackFn)(void *pObj);

class CNotifySink;


// ----------------------------------------------------------------------- //
//  The manager. One object, 0x14c bytes (ima.cpp: g_IMAMgr).
// ----------------------------------------------------------------------- //

class CIMAMgr
{
public:

	// 0x10001a50 and 0x10001a90 (in ima.obj). Where VC5 puts these two
	// inline functions in ima.obj depends on the headers that ima.cpp
	// includes (see the math.h note in ima.h).
	CIMAMgr()
	{
		m_pCurSong = NULL;
		m_hWnd = NULL;
		m_hInstruments = 0;
		m_pNotifySink = NULL;
		m_pfnSongEnd = NULL;
		m_pfnMotifEnd = NULL;
		memset(m_pPersonalities, 0, sizeof(m_pPersonalities));
	}

	~CIMAMgr() { Term(); }

	BOOL	Init(HWND hWnd, BOOL bInitSynth, IMACallbackFn pfnSongEnd, IMACallbackFn pfnMotifEnd);
	BOOL	SetDataDirectory(char *szDir);
	void	Term();
	void	DestroyAllSongs();
	void	DestroyAllMotifs();
	CSong*	CreateSong(char *szFile);
	void	AddSong(CSong *pSong);
	CSong*	GetSong(char *szFile);
	BOOL	PlaySong(char *szFile, BOOL bLoop, DWORD dwBoundary);
	BOOL	Stop(DWORD dwBoundary);
	BOOL	InitInstruments(char *szDLSFile, char *szStyleFile);
	BOOL	OnSectionEnd(IAASection *pSection);
	BOOL	OnSectionStart(IAASection *pSection);
	BOOL	OnMotifEnd(IAAMotif *pMotif);
	WORD	GetVolume();
	BOOL	SetVolume(WORD wVolume);
	CMotif*	GetMotif(char *szName);
	BOOL	PlayMotif(char *szName, BOOL bLoop);
	BOOL	StopMotif(char *szName);

	BOOL	IsPlaying()
	{
		if (m_pCurSong) return(m_pCurSong->IsPlaying());
		return(FALSE);
	}

	CIMALinkList<CSong>		m_Songs;					// 0x00
	CSong					*m_pCurSong;				// 0x08
	CIMALinkList<CMotif>	m_Motifs;					// 0x0c
	CMotif					*m_pCurMotif;				// 0x14: the constructor does not clear it
	HWND					m_hWnd;						// 0x18
	DWORD					m_hInstruments;				// 0x1c: the DLS collection of g_pSynth
	CNotifySink				*m_pNotifySink;				// 0x20
	char					m_szDataDir[256];			// 0x24: ends with a backslash
	IAAPersonality			*m_pPersonalities[8];		// 0x124
	IMACallbackFn			m_pfnSongEnd;				// 0x144
	IMACallbackFn			m_pfnMotifEnd;				// 0x148
};


// ----------------------------------------------------------------------- //
//  The notification sink that the engine calls (imasink.cpp).
// ----------------------------------------------------------------------- //

class CNotifySink : public IAANotifySink
{
public:

	CNotifySink(CIMAMgr *pMgr);
	~CNotifySink();

	virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv);
	virtual ULONG STDMETHODCALLTYPE AddRef();
	virtual ULONG STDMETHODCALLTYPE Release();

	virtual HRESULT STDMETHODCALLTYPE OnNotify03(DWORD a, DWORD b, DWORD c);
	virtual HRESULT STDMETHODCALLTYPE OnNotify04(DWORD a, DWORD b, DWORD c);
	virtual HRESULT STDMETHODCALLTYPE OnNotify05(DWORD a, DWORD b, DWORD c);
	virtual HRESULT STDMETHODCALLTYPE OnMotifEnd(DWORD a, IAAMotif *pMotif, DWORD c);
	virtual HRESULT STDMETHODCALLTYPE OnNotify07(DWORD a, DWORD b, DWORD c);
	virtual HRESULT STDMETHODCALLTYPE OnNotify08(DWORD a);
	virtual HRESULT STDMETHODCALLTYPE OnSectionEnd(DWORD a, IAASection *pSection, DWORD c);
	virtual HRESULT STDMETHODCALLTYPE OnNotify10(DWORD a, DWORD b, DWORD c, DWORD d);
	virtual HRESULT STDMETHODCALLTYPE OnNotify11(DWORD a, DWORD b, DWORD c);
	virtual HRESULT STDMETHODCALLTYPE OnSectionStart(DWORD a, IAASection *pSection, DWORD c);
	virtual HRESULT STDMETHODCALLTYPE OnNotify13(DWORD a, DWORD b, DWORD c, DWORD d);
	virtual HRESULT STDMETHODCALLTYPE OnNotify14(DWORD a, DWORD b, DWORD c);
	virtual HRESULT STDMETHODCALLTYPE OnNotify15(DWORD a, DWORD b, DWORD c);
	virtual HRESULT STDMETHODCALLTYPE OnNotify16(DWORD a, DWORD b);
	virtual HRESULT STDMETHODCALLTYPE OnNotify17(DWORD a);

	ULONG		m_cRef;			// 0x04
	CIMAMgr		*m_pMgr;		// 0x08
};


// Globals... (imamgr.cpp)

extern HINSTANCE	g_hIMRT;			// 0x100106f4
extern IAAEngine	*g_pEngine;			// 0x100106f8
extern IAASynth		*g_pSynth;			// 0x100106fc


#endif // __IMAMGR_H__
