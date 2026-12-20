//------------------------------------------------------------------
//
//	FILE	  : localdriver.cpp
//
//	PURPOSE	  : CLocalDriver, the net driver that connects the client
//              and the server of one process. Two local drivers hold
//              a pointer to each other: a send on one end is a
//              receive on the other end.
//
//	CREATED	  : Client.exe 0x4337d0..0x43402b; server.dll
//              0x10012eb1..0x100135c3.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (kernel/net/src/localdriver.cpp), and the code is the
//              same as NOLF's (server/localdriver.cpp). The retail
//              code of this file has no optimization in both binaries
//              (ebp frames, each value through memory). Client.exe
//              keeps the intrinsics of /O2 (strcpy, memset, memcpy).
//              The function list of Client.exe has a row at 0x433f01:
//              it is the inside of RecvPacket (0x433e80).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "netmgr.h"


// Defined in other files (to headers at integration)

	// engine_vars.cpp. The "ForceRemote" console variable.
	extern long	g_bForceRemote;							// Client 0x48b214, server 0x1004de1c

	// debugging.cpp.
	void		DebugOut(char *pMsg, ...);				// Client 0x41cb00, server 0x100088bb


// The retail code of this file is not optimized. Client.exe has the
// code of /Od. server.dll keeps the size forms of /O1 (`and [x],0`,
// `or [x],-1`, `leave`): there only g, t and y go off.
#ifdef LT_CLIENT_BUILD
	#pragma optimize("", off)
#else
	#pragma optimize("gty", off)
#endif



// ------------------------------------------------------------------ //
// CLocalPacket: one packet of the driver (name ours). 0x1c bytes.
//
// The driver keeps all its packets in a list that starts at
// m_PacketHead (by m_pNext, the largest data buffer first). The
// packets that wait for GetPacket are also in a second list that
// starts at m_WaitingHead (by m_pWaitPrev and m_pWaitNext).
// ------------------------------------------------------------------ //

#define LPFLAG_WAITING	1	// In the waiting list (names ours).
#define LPFLAG_HEAD		2	// The list head: not a packet.

class CLocalPacket
{
public:

					CLocalPacket();			// Client 0x433810, server 0x10012ee0
					~CLocalPacket();		// Client 0x433840, server 0x10012f00

	DDWORD			m_Flags;				// +0x00 LPFLAG_
	int				m_BufferSize;			// +0x04 the size of m_pData
	DDWORD			m_DataLen;				// +0x08 the size of the packet in m_pData
	DBYTE			*m_pData;				// +0x0c
	CLocalPacket	*m_pWaitPrev;			// +0x10
	CLocalPacket	*m_pWaitNext;			// +0x14
	CLocalPacket	*m_pNext;				// +0x18
};


// ------------------------------------------------------------------ //
// CLocalDriver.
//
// Vtable Client 0x47b910, server 0x1004243c. After the 26 slots of
// CBaseDriver it has four of its own. The other end calls them: they
// must be virtual, so that the code of the correct module runs.
// ------------------------------------------------------------------ //

class CLocalDriver : public CBaseDriver
{
public:

						CLocalDriver();
	virtual				~CLocalDriver();

	virtual BOOL		Init();
	virtual void		Term();
	virtual void		Update();
	virtual void		ConnectLocal(CBaseDriver *pDriver);
	virtual void		Disconnect(CBaseConn *pConn, DDWORD reason);
	virtual BOOL		SendPacket(void *pData, DDWORD dataLen, DDWORD extraSpace, CBaseConn *pConn);
	virtual BOOL		GetPacket(CPacket *pPacket);

	// The functions that the other local driver calls.
	virtual void		ConnectToMe(CLocalDriver *pDriver);		// slot 26
	virtual void		DisconnectFromMe();						// slot 27
	virtual void		DoConnection(CLocalDriver *pDriver);	// slot 28
	virtual void		RecvPacket(void *pData, int dataLen);	// slot 29

public:

	DDWORD				m_bPendingConnection;	// +0x50 Update tells the net manager
	CLocalDriver		*m_pConnection;			// +0x54 the other end
	CBaseConn			*m_pBaseConn;			// +0x58
	CLocalPacket		m_PacketHead;			// +0x5c all the packets
	CLocalPacket		m_WaitingHead;			// +0x78 the packets that wait for GetPacket
	DDWORD				m_nBufferBytes;			// +0x94 the bytes of all the packet buffers
	DDWORD				m_nWaiting;				// +0x98
	DDWORD				m_nPackets;				// +0x9c
};

typedef char __check_CLocalDriver[(sizeof(CLocalDriver) == 0xa0) ? 1 : -1];



// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x4337d0, server 0x10012eb1.
CBaseDriver* CreateLocalDriver()
{
	return new CLocalDriver;
}


// Client 0x433810, server 0x10012ee0.
CLocalPacket::CLocalPacket()
{
	m_pNext = DNULL;
	m_Flags = 0;
	m_pData = DNULL;
}


// Client 0x433840, server 0x10012f00.
CLocalPacket::~CLocalPacket()
{
	if(m_pData)
	{
		delete m_pData;
		m_pData = DNULL;
	}
}


// Client 0x433880, server 0x10012f2c. A local connection does not
// time out (1000000 seconds).
CLocalDriver::CLocalDriver()
{
	m_WaitingHead.m_pWaitNext = &m_WaitingHead;
	m_WaitingHead.m_pWaitPrev = m_WaitingHead.m_pWaitNext;

	memset(&m_PacketHead, 0, sizeof(m_PacketHead));

	m_PacketHead.m_pNext = &m_PacketHead;
	m_PacketHead.m_DataLen = (DDWORD)-1;
	m_PacketHead.m_BufferSize = -1;
	m_PacketHead.m_Flags = LPFLAG_HEAD;

	m_nPackets = 0;
	m_nWaiting = 0;
	m_nBufferBytes = 0;

	m_pConnection = DNULL;
	m_pBaseConn = DNULL;

	m_Timeout = 1000000.0f;
	m_bPendingConnection = FALSE;
}


// Client 0x4339b0, server 0x10013033 (the deleting destructor: Client
// 0x433980, server 0x1001300a).
CLocalDriver::~CLocalDriver()
{
	Term();
}


// Client 0x4339f0, server 0x1001306c.
BOOL CLocalDriver::Init()
{
	strcpy(m_Name, "local");
	return TRUE;
}


// Client 0x433a30, server 0x1001308b.
void CLocalDriver::Term()
{
	CLocalPacket *pCur = m_PacketHead.m_pNext;

	while(pCur != &m_PacketHead)
	{
		CLocalPacket *pPacket = pCur;
		pCur = pCur->m_pNext;

		m_nBufferBytes -= pPacket->m_BufferSize;

		delete pPacket;
	}

	m_PacketHead.m_pNext = &m_PacketHead;
	m_WaitingHead.m_pWaitNext = &m_WaitingHead;
	m_WaitingHead.m_pWaitPrev = m_WaitingHead.m_pWaitNext;

	m_nPackets = 0;
	m_nWaiting = 0;

	// Disconnect from the other end. m_pConnection must be NULL before
	// the call, or it comes back here.
	if(m_pConnection)
	{
		CLocalDriver *pConn = m_pConnection;
		m_pConnection = DNULL;

		pConn->DisconnectFromMe();
	}

	if(m_pBaseConn)
	{
		delete m_pBaseConn;
		m_pBaseConn = DNULL;
	}
}


// Client 0x433b80, server 0x100131bd. The connection waits for this
// update before the net manager hears about it.
void CLocalDriver::Update()
{
	if(m_bPendingConnection)
	{
		m_bPendingConnection = FALSE;

		if(!g_bForceRemote)
			m_pBaseConn->m_ConnFlags = CONNFLAG_LOCAL;

		if(m_pNetMgr->NewConnectionNotify(m_pBaseConn))
			return;

		delete m_pBaseConn;

		m_pBaseConn = DNULL;
		m_pConnection = DNULL;
	}
}


// Client 0x433c30, server 0x1001324f.
void CLocalDriver::ConnectLocal(CBaseDriver *pDriver)
{
	CLocalDriver *pConn = (CLocalDriver*)pDriver;

	pConn->ConnectToMe(this);
	DoConnection(pConn);
}


// Client 0x433c70, server 0x1001327d.
void CLocalDriver::Disconnect(CBaseConn *pConn, DDWORD reason)
{
	DebugOut("CLocalDriver::Disconnect\n");

	m_pNetMgr->DisconnectNotify(pConn);
	Term();
}


// Client 0x433cb0, server 0x100132ac.
BOOL CLocalDriver::SendPacket(void *pData, DDWORD dataLen, DDWORD extraSpace, CBaseConn *pConn)
{
	if(m_pConnection)
	{
		m_pConnection->RecvPacket(pData, dataLen);
		return TRUE;
	}

	return FALSE;
}


// Client 0x433cf0, server 0x100132de.
BOOL CLocalDriver::GetPacket(CPacket *pPacket)
{
	CLocalPacket *pWaiting = m_WaitingHead.m_pWaitNext;

	if(!m_pBaseConn || pWaiting == &m_WaitingHead || m_bPendingConnection)
		return FALSE;

	{
		DBYTE *pData = pPacket->m_Data.GetArray();
		memcpy(pData, pWaiting->m_pData, pWaiting->m_DataLen);
	}

	pPacket->m_DataLen = (D_WORD)pWaiting->m_DataLen;
	pPacket->m_pSender = m_pBaseConn;

	pWaiting->m_pWaitPrev->m_pWaitNext = pWaiting->m_pWaitNext;
	pWaiting->m_pWaitNext->m_pWaitPrev = pWaiting->m_pWaitPrev;

	pWaiting->m_Flags &= ~LPFLAG_WAITING;

	m_nWaiting--;
	return TRUE;
}


// Client 0x433dc0, server 0x10013392.
void CLocalDriver::ConnectToMe(CLocalDriver *pDriver)
{
	DoConnection(pDriver);
}


// Client 0x433de0, server 0x100133ab.
void CLocalDriver::DisconnectFromMe()
{
	if(m_pBaseConn)
		Disconnect(m_pBaseConn, 1);
}


// Client 0x433e10, server 0x100133d0.
void CLocalDriver::DoConnection(CLocalDriver *pDriver)
{
	if(!m_pConnection)
	{
		m_pBaseConn = new CBaseConn;
		m_pBaseConn->m_pDriver = this;

		m_pConnection = pDriver;
		m_bPendingConnection = TRUE;
	}
}


// Client 0x433e80, server 0x10013433. The other end's SendPacket. Use
// a free packet with a large enough buffer, or make a new one, then
// put the packet in the waiting list.
void CLocalDriver::RecvPacket(void *pData, int dataLen)
{
	CLocalPacket *pHolder;
	CLocalPacket *pCur = m_PacketHead.m_pNext;
	CLocalPacket *pTail;

	pHolder = DNULL;

	while(pCur != &m_PacketHead)
	{
		if(!(pCur->m_Flags & (LPFLAG_WAITING|LPFLAG_HEAD)))
		{
			if(pCur->m_BufferSize >= dataLen)
			{
				pHolder = pCur;
				break;
			}
		}

		pCur = pCur->m_pNext;
	}

	if(!pHolder)
	{
		pHolder = new CLocalPacket;

		memset(pHolder, 0, sizeof(CLocalPacket));

		pHolder->m_BufferSize = dataLen;
		pHolder->m_pData = new DBYTE[dataLen];

		m_nPackets++;
		m_nBufferBytes += dataLen;

		// The list stays in order of buffer size.
		pCur = &m_PacketHead;
		while(1)
		{
			if(dataLen <= pCur->m_pNext->m_BufferSize || pCur->m_pNext == &m_PacketHead)
			{
				pHolder->m_pNext = pCur->m_pNext;
				pCur->m_pNext = pHolder;
				break;
			}

			pCur = pCur->m_pNext;
		}
	}

	memcpy(pHolder->m_pData, pData, dataLen);
	pHolder->m_DataLen = dataLen;

	pTail = m_WaitingHead.m_pWaitPrev;

	pHolder->m_pWaitNext = pTail->m_pWaitNext;
	pHolder->m_pWaitPrev = pTail;
	pTail->m_pWaitNext = pHolder;
	pHolder->m_pWaitNext->m_pWaitPrev = pHolder;

	pHolder->m_Flags |= LPFLAG_WAITING;

	m_nWaiting++;
}
