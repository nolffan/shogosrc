// dsndmgr.h -- library code: moves to src/lithshared/ later.
//
// The DSndMgr library (D:\proj\DSndMgr\DSNDMGR.CPP): a thin layer over
// DirectSound 3. SoftSnd.dll links it at 0x1000ebf0 .. 0x10010cf0. There
// is no source of it in the NOLF or AVP2 releases: the names here are
// ours, from the strings of the library ("CDirectSoundMgrStreamThread",
// "DirectSoundMgr") and from what each function does.
//
// The linked list and the debug output that the library uses are in
// dslist.cpp (0x10012380 .. 0x10012840).

#ifndef __DSNDMGR_H__
#define __DSNDMGR_H__

	#include <windows.h>
	#include <mmsystem.h>
	#include <dsound.h>


	class CDirectSoundMgr;
	class CDirectSoundBuffer;
	class CDirectSoundDupBuffer;


	// A node of a linked list. The objects in a list have the node as a
	// base class or as a member.
	class CDSLinkedListNode
	{
	public:
		CDSLinkedListNode	*m_pNext;
		CDSLinkedListNode	*m_pPrev;
	};

	// A node that also points to the object that holds it.
	class CDSLinkedListItem : public CDSLinkedListNode
	{
	public:
		void				*m_pData;
	};

	// A linked list (the functions are in dslist.cpp). The destructor is
	// empty, but the compiler calls it (0x10010270) in the unwind code.
	class CDSLinkedList
	{
	public:
							CDSLinkedList() {m_pHead = NULL; m_pTail = NULL;}
							~CDSLinkedList() {}

		void				AddHead(CDSLinkedListNode *pNode);	// 0x10012380
		void				AddTail(CDSLinkedListNode *pNode);	// 0x100123b0
		void				Remove(CDSLinkedListNode *pNode);	// 0x100123e0

		CDSLinkedListNode	*m_pHead;
		CDSLinkedListNode	*m_pTail;
	};


	// A position notification on a buffer (0x14 bytes). Nothing in
	// SoftSnd.dll makes one: only the manager's cleanup code is linked.
	class CDSNotify : public CDSLinkedListNode
	{
	public:
							~CDSNotify() {}

		virtual BOOL		OnNotify(DWORD dwID)=0;
		virtual void		OnRemove()=0;

	public:
		DWORD				m_dwID;			// +0x0c
		CDirectSoundBuffer	*m_pBuffer;		// +0x10
	};

	// The manager's list of notifications.
	class CDSNotifyList : public CDSLinkedList
	{
	public:
		void				RemoveNotifies(CDirectSoundBuffer *pBuffer, DWORD dwID);	// 0x1000ffb0
	};


	// The callback that restores a lost buffer.
	typedef BOOL (*DSRestoreFn)(CDirectSoundBuffer *pBuffer, void *pUser);

	// The callback that restores all the buffers.
	typedef BOOL (*DSRestoreAllFn)();


	// One DirectSound buffer (0x44 bytes). The node (+0x04) puts it in
	// the manager's list of buffers.
	class CDirectSoundBuffer : public CDSLinkedListNode
	{
	public:
							CDirectSoundBuffer(LPDIRECTSOUNDBUFFER pDSBuffer, CDirectSoundMgr *pMgr);	// 0x1000ed10
		virtual				~CDirectSoundBuffer();					// 0x1000ee40

		BOOL				Restore();								// 0x1000ee50
		BOOL				Stop();									// 0x1000ee90
		BOOL				IsPlaying();							// 0x1000ef00
		void				SetLooping(BOOL bLoop);					// 0x1000ef50
		BOOL				IsLooping();							// 0x1000ef80
		BOOL				SetVolumeDB(LONG lVolume);				// 0x1000efa0
		BOOL				SetVolume(int nPercent);				// 0x1000f000
		LONG				GetVolumeDB();							// 0x1000f030
		int					GetVolume();							// 0x1000f080
		BOOL				SetPanDB(LONG lPan);					// 0x1000f0a0
		BOOL				SetPan(int nPan);						// 0x1000f100
		LONG				GetPanDB();								// 0x1000f150
		int					GetPan();								// 0x1000f1a0
		BOOL				SetFrequency(DWORD dwFreq);				// 0x1000f1e0
		DWORD				GetFrequency();							// 0x1000f240
		DWORD				GetOriginalFrequency();					// 0x1000f260
		BOOL				SetPitch(int nPercent);					// 0x1000f280
		void				CalcDuration();							// 0x1000f300
		BOOL				Unlock(void *p1, DWORD n1, void *p2, DWORD n2);	// 0x1000f320
		BOOL				GetCurrentPosition(DWORD *pPlay, DWORD *pWrite);	// 0x1000f380
		BOOL				SetCurrentPosition(DWORD dwPos);		// 0x1000f3d0

		// Play and Lock use the source buffer of a duplicate (+0x54) to
		// restore a lost buffer. The library makes only duplicates and
		// sources (a source is a duplicate of itself), thus the code casts
		// the buffer to CDirectSoundDupBuffer.
		BOOL				Play();									// 0x1000f970
		BOOL				Lock(DWORD dwPos, DWORD dwBytes, void **p1, DWORD *n1,
								void **p2, DWORD *n2, DWORD dwFlags);	// 0x1000fa00

	public:
		LPDIRECTSOUNDBUFFER	m_pDSBuffer;	// +0x0c
		CDirectSoundMgr		*m_pMgr;		// +0x10
		DWORD				m_dwPlayFlags;	// +0x14
		DWORD				m_dwOrigFreq;	// +0x18
		LONG				m_lPan;			// +0x1c
		LONG				m_lVolume;		// +0x20
		DWORD				m_dwFreq;		// +0x24
		DWORD				m_dwDuration;	// +0x28 (ms)
		DWORD				m_dwBufferSize;	// +0x2c (bytes)
		DSRestoreFn			m_pRestoreFn;	// +0x30
		void				*m_pRestoreUser;// +0x34
		DWORD				m_dwOrigAvgBytes;// +0x38
		DWORD				m_dwAvgBytes;	// +0x3c
		DWORD				m_dwCaps;		// +0x40 (DSBCAPS dwFlags)
	};


	// A buffer that plays a copy of a source buffer's data (0x58 bytes).
	class CDirectSoundDupBuffer : public CDirectSoundBuffer
	{
	public:
							CDirectSoundDupBuffer(LPDIRECTSOUNDBUFFER pDSBuffer, CDirectSoundMgr *pMgr,
								CDirectSoundBuffer *pSource);		// 0x1000f880
							CDirectSoundDupBuffer(LPDIRECTSOUNDBUFFER pDSBuffer, CDirectSoundMgr *pMgr);	// 0x1000f930
		virtual				~CDirectSoundDupBuffer();				// 0x1000f960

	public:
		CDSLinkedListItem	m_DupLink;		// +0x44 (in the source's list; m_pData at +0x4c)
		BOOL				m_bAvailable;	// +0x50
		CDirectSoundBuffer	*m_pSource;		// +0x54
	};


	// A buffer with its data, and the duplicates that play it (0x60 bytes).
	class CDirectSoundSourceBuffer : public CDirectSoundDupBuffer
	{
	public:
							CDirectSoundSourceBuffer(LPDIRECTSOUNDBUFFER pDSBuffer, CDirectSoundMgr *pMgr);	// 0x1000f420
		virtual				~CDirectSoundSourceBuffer();			// 0x1000f4b0

		CDirectSoundDupBuffer*	CreateDuplicate(BOOL bAvailable);	// 0x1000f520
		void				DestroyDuplicate(CDirectSoundDupBuffer *pDup);	// 0x1000f620
		CDirectSoundDupBuffer*	GetDuplicate();						// 0x1000f670
		BOOL				Fill(void *pData, DWORD dwBytes, BOOL b16To8);	// 0x1000f710

	public:
		CDSLinkedList		m_Duplicates;	// +0x58
	};


	// The manager: the DirectSound object, the primary buffer and the
	// list of buffers (0x94 bytes).
	class CDirectSoundMgr
	{
	public:
							CDirectSoundMgr();						// 0x1000fad0
		virtual				~CDirectSoundMgr();						// 0x1000fb70

		BOOL				Init(HWND hWnd, DWORD dwCoopLevel, DWORD dwPrimaryFlags);	// 0x1000fbc0
		BOOL				RestoreAll();							// 0x1000fc50
		void				Term();									// 0x1000fc60
		CDirectSoundSourceBuffer*	CreateBuffer(WAVEFORMATEX *pFormat, DWORD dwBytes, DWORD dwFlags);	// 0x1000fcc0
		CDirectSoundSourceBuffer*	CreateBufferFromWave(void *pWave, DWORD dwFlags, DWORD dwOptions);	// 0x1000fe30
		void				DestroyBuffer(CDirectSoundBuffer *pBuffer);	// 0x1000ff50
		BOOL				SetPrimaryFormat(WAVEFORMATEX *pFormat);	// 0x100100c0
		BOOL				PlayPrimary();							// 0x10010120
		BOOL				CreatePrimary();						// 0x10010180

	public:
		CDSLinkedList		m_Buffers;		// +0x04
		CDSNotifyList		m_Notifies;		// +0x0c
		LPDIRECTSOUND		m_pDS;			// +0x14
		DSCAPS				m_DSCaps;		// +0x18 (not filled in this version)
		BOOL				m_bInitialized;	// +0x78
		DWORD				m_dwUnknown7C;	// +0x7c (Init sets it to 0)
		DSRestoreAllFn		m_pRestoreAllFn;// +0x80
		LPDIRECTSOUNDBUFFER	m_pPrimary;		// +0x84
		DWORD				m_dwCoopLevel;	// +0x88
		DWORD				m_dwPrimaryFlags;	// +0x8c (DSBCAPS flags of the primary buffer)
		BOOL				m_bForce8Bit;	// +0x90
	};


	// A buffer that a background thread fills from a stream (0x38 bytes).
	// The class under it gives FillBuffer.
	class CDirectSoundMgrStreamThread
	{
	public:
							CDirectSoundMgrStreamThread();			// 0x10010560
							~CDirectSoundMgrStreamThread();			// 0x10010580

		static BOOL			InitThreading(DWORD dwSleep, DWORD dwStackSize, DWORD dwTermWait, int nPriority);	// 0x10010290
		static void			TermThreading();						// 0x10010330

		BOOL				Init(CDirectSoundMgr *pMgr, WAVEFORMATEX *pFormat, DWORD dwBufferSize,
								DWORD dwFillSize, CDirectSoundBuffer *pBuffer, DWORD dwTime);	// 0x100103f0
		void				Term(BOOL bDestroyBuffer);				// 0x10010480
		static DWORD WINAPI	ThreadProc(LPVOID pParam);				// 0x100104e0
		BOOL				InitStream(CDirectSoundMgr *pMgr, WAVEFORMATEX *pFormat, DWORD dwBufferSize,
								DWORD dwFillSize, CDirectSoundBuffer *pBuffer, DWORD dwTime);	// 0x100105a0
		void				TermStream(BOOL bDestroyBuffer);		// 0x10010650
		BOOL				Update(DWORD dwTime);					// 0x100106b0
		BOOL				Play();									// 0x10010750
		BOOL				Stop();									// 0x10010780
		BOOL				FillChunk(DWORD dwPos, DWORD dwBytes);	// 0x100107b0
		BOOL				Reset(DWORD dwTime);					// 0x10010950

		// Fills the two parts of a locked part of the buffer.
		virtual BOOL		FillBuffer(void *p1, DWORD n1, DWORD *pWritten1,
								void *p2, DWORD n2, DWORD *pWritten2)=0;
		virtual BOOL		OnInit();								// 0x100106a0
		virtual void		OnTerm() {}

	public:
		CDirectSoundMgr		*m_pMgr;		// +0x04
		CDirectSoundBuffer	*m_pBuffer;		// +0x08
		DWORD				m_dwWritePos;	// +0x0c
		DWORD				m_dwBufferSize;	// +0x10
		DWORD				m_dwFillSize;	// +0x14
		BOOL				m_bInitialized;	// +0x18
		BOOL				m_bPlaying;		// +0x1c
		DWORD				m_dwSilence;	// +0x20 (bytes of silence written)
		BYTE				m_bySilence;	// +0x24
		DWORD				m_dwLastTime;	// +0x28
		CDSLinkedListItem	m_Link;			// +0x2c (in m_Streams; m_pData at +0x34)

	public:
		static CDSLinkedList	m_Streams;		// 0x10019700
		static DWORD			m_dwThreadID;	// 0x10019708
		static HANDLE			m_hThread;		// 0x1001970c
		static CRITICAL_SECTION	m_CS;			// 0x10019710
		static BOOL				m_bQuit;		// 0x10019728
		static DWORD			m_dwTermWait;	// 0x1001972c
		static DWORD			m_dwSleep;		// 0x10019734
		static BOOL				m_bThreading;	// 0x10019738
	};

#endif
