//------------------------------------------------------------------
//
//	FILE	  : demomgr.cpp
//
//	PURPOSE	  : The demo manager of the client: it records the time and
//              the input of each frame into a demo file, and plays them
//              back.
//
//	CREATED	  : Client.exe 0x41cb40..0x41d347.
//
//	NOTE	  : The names are ours.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "netmgr.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "clientshell_de.h"


// Defined in other files (to headers at integration)

	// stringmgr.cpp area (the 3.x names). Client 0x460500, 0x4609c0,
	// 0x460720.
	DStream*	streamsim_Open(char *pFilename, char *pMode);
	DStream*	streamsim_OpenFile(char *pFilename);
	DStream*	streamsim_MemStream();

	// timemgr.cpp. Client 0x464310.
	float		time_GetTime();

	// dsys_interface.cpp (names ours). The state of the console (the
	// global Client 0x48a448). Client 0x4211c0, 0x4211d0.
	BOOL		dsi_IsConsoleUp();
	void		dsi_SetConsoleUp(BOOL bUp);

	// input.cpp: the table of functions of the input manager (the first
	// part; consolecommands.cpp has all of it).
	struct InputMgr
	{
		DBOOL	(*Init)(InputMgr *pMgr, ConsoleState *pState);		// +0x00
		void	(*Term)(InputMgr *pMgr);							// +0x04
		DBOOL	(*IsInitted)(InputMgr *pMgr);						// +0x08
		void	(*ListDevices)(InputMgr *pMgr);						// +0x0c
		long	(*PlayJoystickEffect)(InputMgr *pMgr, char *pEffectName, float x, float y);	// +0x10
		void	(*ReadInput)(InputMgr *pMgr, DBYTE *pActionsOn, float axisOffsets[3]);	// +0x14
	};


// ------------------------------------------------------------------ //
// Definitions.
// ------------------------------------------------------------------ //

// The states of the demo manager (CDemoMgr::m_State).
#define DEMO_NONE			0
#define DEMO_RECORDING		1
#define DEMO_PLAYING		2

// The first dword of a demo file.
#define DEMO_VERSION		0xF0F0AABC

// The demo file has this many dwords after the version (not used).
#define DEMO_HEADER_DWORDS	16

// The sync byte before the data of each frame.
#define DEMO_SYNC_TIME		0	// The time of the frame follows.
#define DEMO_SYNC_INPUT		1	// The input of the frame follows.
#define DEMO_SYNC_END		2	// The end of the demo.

// The input axes of the client manager (CClientMgr has no name for
// them yet).
#define MGR_AXIS(pMgr)		((float*)&(pMgr)->m_Unknown_0xff0)		// +0xff0, 3 floats


// ------------------------------------------------------------------ //
// CDemoMgr. 0x1c bytes, in CClientMgr at +0x109c (clientmgr.h:
// m_DemoMgr, m_pSelf and m_Unknown_0x10ac are its parts).
// ------------------------------------------------------------------ //

class CDemoMgr
{
public:

				CDemoMgr();
				~CDemoMgr();

	BOOL		IsConsoleUp();
	void		SRand();
	void		DemoSerialize(DStream *pStream, DBOOL bLoad);

	DRESULT		StartRecording(char *pWorldName, char *pFilename);
	DRESULT		StartPlayback(char *pFilename, char *pWorldName, DDWORD maxWorldNameLen);
	void		Term();

	DRESULT		ProcessInput(DDWORD *pChanged, DDWORD *pnChanged, DDWORD *pOn, DDWORD *pnOn,
					BOOL bClear);
	DRESULT		Update();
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


// Client 0x41cb40.
CDemoMgr::CDemoMgr()
{
	m_pClientMgr = 0;
	m_pStream = 0;
	m_State = DEMO_NONE;
	m_TimeOffset = 0.0f;
	m_pInputState = 0;
}


// Client 0x41cb60.
CDemoMgr::~CDemoMgr()
{
	Term();
}


// Client 0x41cb70. The console is never up in a demo.
BOOL CDemoMgr::IsConsoleUp()
{
	if (m_State == DEMO_RECORDING || m_State == DEMO_PLAYING)
		return FALSE;

	return dsi_IsConsoleUp();
}


// Client 0x41cb90. Gives the same random numbers in each run of a demo.
void CDemoMgr::SRand()
{
	srand(123);

	if (m_pClientMgr && m_pClientMgr->m_pClientShell)
		m_pClientMgr->m_pClientShell->SRand(m_pClientMgr->m_pClientShell);
}


// Client 0x41cbc0.
void CDemoMgr::DemoSerialize(DStream *pStream, DBOOL bLoad)
{
	if (m_pClientMgr && m_pClientMgr->m_pClientShell)
		m_pClientMgr->m_pClientShell->DemoSerialize(m_pClientMgr->m_pClientShell, pStream, bLoad);
}


// Client 0x41cbf0.
DRESULT CDemoMgr::StartRecording(char *pWorldName, char *pFilename)
{
	DDWORD i;

	Term();

	m_pStream = streamsim_Open(pFilename, "wb");
	if (m_pStream)
	{
		*m_pStream << (DDWORD)DEMO_VERSION;
		for (i=0; i < DEMO_HEADER_DWORDS; i++)
			*m_pStream << (DDWORD)0;

		m_pStream->WriteString(pWorldName);

		m_pClientMgr->m_LastTime = m_pClientMgr->m_CurTime;
		m_pStream->Write(&m_pClientMgr->m_CurTime, sizeof(float));
		m_pStream->Write(&m_pClientMgr->m_LastTime, sizeof(float));
		m_pClientMgr->m_FrameTime = 0.0f;
		m_pClientMgr->m_Unknown_0xfe8 = 0;

		m_State = DEMO_RECORDING;
		DemoSerialize(m_pStream, FALSE);
		SRand();
		return DE_OK;
	}

	return DE_ERROR;
}


// Client 0x41ccd0.
DRESULT CDemoMgr::StartPlayback(char *pFilename, char *pWorldName, DDWORD maxWorldNameLen)
{
	DDWORD i, version, dummy;

	Term();

	m_pStream = streamsim_OpenFile(pFilename);
	if (!m_pStream)
		return DE_ERROR;

	m_pStream->Read(&version, sizeof(version));
	if (version != DEMO_VERSION)
	{
		dsi_PrintToConsole("Invalid version (%d, wanted %d)", version, DEMO_VERSION);
		return DE_INVALIDVERSION;
	}

	for (i=0; i < DEMO_HEADER_DWORDS; i++)
		m_pStream->Read(&dummy, sizeof(dummy));

	if (m_pStream->ReadString(pWorldName, maxWorldNameLen) != DE_OK)
	{
		// RETAIL BUG: m_pStream keeps the pointer to the released
		// stream. The next Term releases it again.
		m_pStream->Release();
		return DE_ERROR;
	}

	m_pStream->Read(&m_pClientMgr->m_CurTime, sizeof(float));
	m_pStream->Read(&m_pClientMgr->m_LastTime, sizeof(float));
	m_pClientMgr->m_FrameTime = 0.0f;
	m_pClientMgr->m_iCurInputSlot = 0;
	memset(m_pClientMgr->m_Commands[0], 0, MAX_CLIENT_COMMANDS);

	m_State = DEMO_PLAYING;
	m_StartTime = -1.0f;
	m_nFrames = 0;
	m_pClientMgr->m_Unknown_0xfe8 = 0;

	// Keep the state of the client shell. Term puts it back.
	m_pInputState = streamsim_MemStream();
	if (!m_pInputState)
	{
		Term();
		return DE_ERROR;
	}

	DemoSerialize(m_pInputState, FALSE);
	DemoSerialize(m_pStream, TRUE);
	SRand();
	return DE_OK;
}


// Client 0x41ce40.
void CDemoMgr::Term()
{
	if (m_pStream)
	{
		if (m_State == DEMO_RECORDING)
		{
			*m_pStream << (DBYTE)DEMO_SYNC_END;
		}
		else if (m_State == DEMO_PLAYING)
		{
			if (m_pInputState)
			{
				m_pInputState->SeekTo(0);
				DemoSerialize(m_pInputState, TRUE);
			}
		}

		m_pStream->Release();
		m_pStream = 0;
	}

	if (m_pInputState)
	{
		m_pInputState->Release();
		m_pInputState = 0;
	}

	m_State = DEMO_NONE;
}


// Client 0x41ceb0. Gives the commands that changed (pChanged) and the
// commands that are on (pOn) in this frame. In a playback, they come from
// the demo file. Otherwise they come from the input manager, and a
// recording writes them into the demo file.
DRESULT CDemoMgr::ProcessInput(DDWORD *pChanged, DDWORD *pnChanged, DDWORD *pOn, DDWORD *pnOn,
	BOOL bClear)
{
	DRESULT dResult;
	DBYTE nChanges, change, *pOld, *pNew;
	int i;

	*pnChanged = 0;
	*pnOn = 0;

	if (m_State == DEMO_PLAYING)
	{
		dResult = CheckSyncByte(DEMO_SYNC_INPUT);
		if (dResult != 2)
		{
			if (dResult != DE_OK)
				return dResult;

			for (i=0; i < 3; i++)
				m_pStream->Read(&MGR_AXIS(m_pClientMgr)[i], sizeof(float));

			m_pStream->Read(&nChanges, sizeof(nChanges));
			if (nChanges >= MAX_CLIENT_COMMANDS)
			{
				dsi_PrintToConsole("DemoMgr: Invalid number of changes");
				return DE_ERROR;
			}

			for (i=0; i < nChanges; i++)
			{
				m_pStream->Read(&change, sizeof(change));
				if (change >= MAX_CLIENT_COMMANDS)
				{
					dsi_PrintToConsole("DemoMgr: Invalid change");
					return DE_ERROR;
				}

				pChanged[i] = change;
			}

			*pnChanged = nChanges;
			for (i=0; i < (int)*pnChanged; i++)
			{
				m_pClientMgr->m_Commands[0][pChanged[i]] = !m_pClientMgr->m_Commands[0][pChanged[i]];
			}

			for (i=0; i < MAX_CLIENT_COMMANDS; i++)
			{
				if (m_pClientMgr->m_Commands[0][i])
				{
					pOn[*pnOn] = i;
					++(*pnOn);
				}
			}

			return DE_OK;
		}
	}

	pOld = m_pClientMgr->m_Commands[m_pClientMgr->m_iCurInputSlot];
	pNew = m_pClientMgr->m_Commands[!m_pClientMgr->m_iCurInputSlot];
	memset(pNew, 0, MAX_CLIENT_COMMANDS);

	if (!m_pClientMgr->m_Unknown_0x1014)
		m_pClientMgr->m_InputMgr->ReadInput(m_pClientMgr->m_InputMgr, pNew, MGR_AXIS(m_pClientMgr));

	if (!m_pClientMgr->m_Unknown_0x1010 || bClear)
	{
		memset(pNew, 0, MAX_CLIENT_COMMANDS);
		memset(MGR_AXIS(m_pClientMgr), 0, sizeof(float)*3);
	}

	for (i=0; i < MAX_CLIENT_COMMANDS; i++)
	{
		if (pNew[i])
		{
			pOn[*pnOn] = i;
			++(*pnOn);
		}

		if (pNew[i] != pOld[i])
		{
			pChanged[*pnChanged] = i;
			++(*pnChanged);
		}
	}

	m_pClientMgr->m_iCurInputSlot = !m_pClientMgr->m_iCurInputSlot;

	if (m_State == DEMO_RECORDING)
	{
		*m_pStream << (DBYTE)DEMO_SYNC_INPUT;

		for (i=0; i < 3; i++)
			*m_pStream << MGR_AXIS(m_pClientMgr)[i];

		*m_pStream << (DBYTE)*pnChanged;
		for (i=0; i < (int)*pnChanged; i++)
			*m_pStream << (DBYTE)pChanged[i];
	}

	return DE_OK;
}


// Client 0x41d1a0. Sets the time of the frame.
DRESULT CDemoMgr::Update()
{
	DRESULT dResult;

	if (m_State == DEMO_PLAYING)
	{
		// The playback starts at the first frame with a world.
		if (m_StartTime == -1.0f)
		{
			if (m_pClientMgr->m_pCurShell && m_pClientMgr->m_pCurShell->m_pWorld)
				m_StartTime = time_GetTime();
		}

		dResult = CheckSyncByte(DEMO_SYNC_TIME);
		if (dResult != DE_OK)
			return dResult;

		m_pStream->Read(&m_pClientMgr->m_CurTime, sizeof(float));
	}
	else
	{
		m_pClientMgr->m_CurTime = time_GetTime() + m_TimeOffset;

		if (m_State == DEMO_RECORDING)
		{
			*m_pStream << (DBYTE)DEMO_SYNC_TIME;
			m_pStream->Write(&m_pClientMgr->m_CurTime, sizeof(float));
		}
	}

	m_pClientMgr->m_FrameTime = m_pClientMgr->m_CurTime - m_pClientMgr->m_LastTime;
	m_pClientMgr->m_LastTime = m_pClientMgr->m_CurTime;
	m_pClientMgr->UpdateFrameRate();
	return DE_OK;
}


// Client 0x41d270. Reads the sync byte of the next part of a playback.
// It returns 2 at the end of the demo or when the byte is wrong (the
// playback stops).
DRESULT CDemoMgr::CheckSyncByte(int wanted)
{
	DBYTE sync;
	float playTime;

	if (m_pStream && m_State == DEMO_PLAYING)
	{
		m_pStream->Read(&sync, sizeof(sync));
		if (sync == DEMO_SYNC_END)
		{
			playTime = time_GetTime() - m_StartTime;
			dsi_PrintToConsole("Demo played in %.3f seconds", playTime);
			dsi_PrintToConsole("%d frames drawn, average %.3f fps", m_nFrames, (float)m_nFrames / playTime);
			dsi_SetConsoleUp(TRUE);
			Term();

			m_TimeOffset = m_pClientMgr->m_CurTime - time_GetTime();
			return 2;
		}

		if (sync != wanted)
		{
			dsi_PrintToConsole("DemoMgr: Sync byte wrong (wanted %d, got %d)", wanted, sync);
			Term();
			return 2;
		}
	}

	return DE_OK;
}
