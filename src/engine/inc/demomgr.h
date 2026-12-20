//------------------------------------------------------------------
//
//	FILE	  : demomgr.h
//
//	PURPOSE	  : The demo manager of the client (client/demomgr.cpp,
//              Client.exe only). It records and plays back the input.
//
//	NOTE	  : The names are from the 3.x CClientMgr demo functions
//              where it has them.
//
//------------------------------------------------------------------

#ifndef __DEMOMGR_H__
#define __DEMOMGR_H__


	class CClientMgr;


	// The states of the demo manager (CDemoMgr::m_State).
	#define DEMO_NONE			0
	#define DEMO_RECORDING		1
	#define DEMO_PLAYING		2


	// 0x1c bytes, in CClientMgr at +0x109c (clientmgr.h: m_DemoMgr,
	// m_pSelf and m_Unknown_0x10ac are its parts).
	class CDemoMgr
	{
	public:

					CDemoMgr();						// Client 0x41cb40
					~CDemoMgr();					// Client 0x41cb60

		// The console is never up in a demo. Client 0x41cb70.
		BOOL		IsConsoleUp();

		// Gives the same random numbers in each run of a demo. Client
		// 0x41cb90.
		void		SRand();
		void		DemoSerialize(DStream *pStream, DBOOL bLoad);	// Client 0x41cbc0

		DRESULT		StartRecording(char *pWorldName, char *pFilename);	// Client 0x41cbf0
		DRESULT		StartPlayback(char *pFilename, char *pWorldName, DDWORD maxWorldNameLen);	// Client 0x41ccd0
		void		Term();							// Client 0x41ce40

		// Gives the commands that changed and the commands that are on.
		// Client 0x41ceb0.
		DRESULT		ProcessInput(DDWORD *pChanged, DDWORD *pnChanged, DDWORD *pOn, DDWORD *pnOn,
						BOOL bClear);

		// Sets the time of the frame. Client 0x41d1a0.
		DRESULT		Update();

		// Reads the sync byte of the next part of a playback. Client
		// 0x41d270.
		DRESULT		CheckSyncByte(int wanted);

	public:

		DDWORD		m_nFrames;			// +0x00 the frames of the playback
		float		m_TimeOffset;		// +0x04 added to the time after a playback
		float		m_StartTime;		// +0x08 the start of the playback (-1 = not yet)
		CClientMgr	*m_pClientMgr;		// +0x0c
		DStream		*m_pStream;			// +0x10 the demo file
		DStream		*m_pInputState;		// +0x14 the state of the client shell before the playback
		DDWORD		m_State;			// +0x18 DEMO_
	};

	typedef char __check_CDemoMgr[(sizeof(CDemoMgr) == 0x1c) ? 1 : -1];


#endif  // __DEMOMGR_H__
