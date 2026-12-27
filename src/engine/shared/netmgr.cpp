//------------------------------------------------------------------
//
//	FILE	  : netmgr.cpp
//
//	PURPOSE	  : CNetMgr, the network manager: the drivers, the
//              connections, guaranteed delivery (ids, acks, resends),
//              packet groups, the latency and drop simulation, and
//              the debug output of the net layer.
//
//	CREATED	  : Client.exe 0x43bea0..0x43ee10; server.dll
//              0x1001823f..0x1001a0f2.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (kernel/net/src/netmgr.cpp) where the code is the same,
//              otherwise ours. The guaranteed delivery code is not in
//              3.x (it is in the drivers there).
//
//              The internal packet (id 1) has a sub id byte:
//                0 an ack (and a ping request),
//                1 a forced disconnect,
//                2 a ping reply,
//                3 a group of packets (each with a D_WORD length).
//
//              A guaranteed packet (bit 0x80 of the id byte) has its
//              DDWORD packet id at the end of its data (and with
//              CONNFLAG_LONGHEADER a D_WORD checksum after it).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "netmgr.h"


// Defined in other files (to headers at integration)

	// engine_vars.cpp: the console variables.
	extern float	g_CV_AckTimeout;					// Client 0x482740, server 0x10046c20 "AckTimeout"
	extern long		g_CV_ConnTroubleCount2;				// Client 0x482754, server 0x10046c34
	extern long		g_CV_AllowTimeout;					// Client 0x48275c, server 0x10046c3c
	extern long		g_CV_SendBandwidth;					// Client 0x48b1d8, server 0x1004dde0
	extern long		g_CV_ShowConnStats;					// Client 0x48b1fc, server 0x1004de04
	extern float	g_CV_LatencySim;					// Client 0x48b208, server 0x1004de10
	extern float	g_CV_DropRate;						// Client 0x48b20c, server 0x1004de14
	extern long		g_CV_ShowThruput;					// Client 0x48b22c, server 0x1004de34
	extern long		g_bLocalDebug;						// Client 0x48b230, server 0x1004de38
	extern long		g_TransportDebug;					// Client 0x48b238, server 0x1004de40

	// debugging.cpp.
	void			DebugOut(char *pMsg, ...);			// Client 0x41cb00, server 0x100088bb

	// timemgr.cpp.
	float			time_GetTime();						// Client 0x464310, server 0x1002b537


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// The times and limits of the guaranteed delivery (names ours).
// Client 0x483c44..0x483c54 (.data).
static float	g_AckPiggybackTime = 0.125f;	// an ack goes with a sent packet after this time
static float	g_AckSendTime = 0.333333f;		// an ack goes by itself after this time
static float	g_AckForceTime = 2.0f;			// a packet that came too early forces an ack
static float	g_MaxDropRatio = 0.7f;			// SendBandwidth drops at most this part of the packets
static float	g_PingFrameScale = 0.75f;		// this part of a frame is not part of the ping

// The time of the debug output (Client 0x48bee0).
Counter			g_NMTimeCounter(CSTART_MILLI);


// The internal packet (names ours).
#define NETPACKET_INTERNAL		1

#define NETSUB_ACK				0
#define NETSUB_DISCONNECT		1
#define NETSUB_PINGREPLY		2
#define NETSUB_GROUP			3

// The most packets that one ack asks for again.
#define MAX_ACK_REQUESTS		8

// CPacket::m_Flags bits that only the net manager uses (names ours).
#define PACKETFLAG_DELAYSEND	8		// keep the guaranteed packet in the queue: a later group takes it
#define PACKETFLAG_SENDDELAYED	0x10	// put the delayed packets into this packet


// Puts the length and position of a guaranteed packet back when it goes
// out of scope (ReallySendPacket writes the packet id at the end).
// Name ours.
class CPacketRestorer
{
public:

					CPacketRestorer()
					{
						m_DataLen = 0;
						m_Pos = 0;
						m_pPacket = DNULL;
					}

					~CPacketRestorer()
					{
						if (m_pPacket)
						{
							m_pPacket->m_DataLen = (D_WORD)m_DataLen;
							m_pPacket->m_Pos = (D_WORD)m_Pos;
						}
					}

	CPacket			*m_pPacket;
	DDWORD			m_DataLen;
	DDWORD			m_Pos;
};


// ------------------------------------------------------------------ //
// Helpers.
// ------------------------------------------------------------------ //

// Client 0x43bec0, server 0x10018251. The checksum of a packet: the
// sum of its words, then of its last byte (a signed char).
D_WORD net_Checksum(DBYTE *pData, D_WORD len)
{
	D_WORD nWords, nBytes, sum;

	sum = 0;
	nWords = len >> 1;
	nBytes = len - nWords*2;

	while (nWords--)
	{
		sum += *((D_WORD*)pData);
		pData += 2;
	}

	while (nBytes--)
	{
		sum += *((char*)pData);
		pData++;
	}

	return sum;
}


// Client 0x43bf30, server 0x100182a8. TRUE if the packet is a group
// (name ours).
static BOOL net_IsGroupPacket(CPacket *pPacket)
{
	DBYTE *pData;

	pData = pPacket->m_Data.GetArray();
	if ((pData[0] & 0x3f) == NETPACKET_INTERNAL && pData[1] == NETSUB_GROUP)
		return TRUE;

	return FALSE;
}


// ------------------------------------------------------------------ //
// CBaseConn.
// ------------------------------------------------------------------ //

// Client 0x43bf50, server 0x100182c6.
CBaseConn::CBaseConn()
{
	m_Unknown58 = 0;
	m_Unknown54 = 0;
	m_ConnFlags = 0;
}


// Client 0x43bfb0, server 0x1001831b.
CBaseConn::~CBaseConn()
{
	m_pDriver->m_pNetMgr->TermQueue(&m_GuaranteedIn);
	m_pDriver->m_pNetMgr->TermQueue(&m_Queue34);
	m_pDriver->m_pNetMgr->TermQueue(&m_UnguaranteedIn);
	GDeleteAndRemoveElementsOB(m_Latent, m_pDriver->m_pNetMgr->m_LatentPacketBank);

	if (g_TransportDebug > 0)
	{
		dsi_ConsolePrint("Conn %p closing - total sent: %d, resent: %d, ratio: %.2f",
			this, m_nTotalSent, m_nResent, (float)m_nResent / (float)m_nTotalSent);
	}
}


// Client 0x43c0a0, server 0x100183ca.
BOOL CBaseConn::IsAckTimedOut()
{
	if (!(m_ConnFlags & CONNFLAG_LOCAL) && m_AckTimeout > g_CV_AckTimeout)
	{
		if (g_CV_ShowThruput > 0)
			dsi_ConsolePrint("Ack timeout (%.3f)", m_AckTimeout);

		return TRUE;
	}

	return FALSE;
}


// ------------------------------------------------------------------ //
// CNetMgr: start and end.
// ------------------------------------------------------------------ //

// Client 0x43c0f0, server 0x1001840b.
CNetMgr::CNetMgr()
{
	m_pMainDriver = DNULL;
	m_FrameTime = 0.0f;
	memset(&m_Guid, 0, sizeof(m_Guid));
	m_Flags = 0;
}


// Client 0x43c1a0, server 0x10018463.
CNetMgr::~CNetMgr()
{
	Term();
}


// Client 0x43c200, server 0x100184a2.
BOOL CNetMgr::Init(char *pName)
{
	m_nQueuedBytes = 0;
	m_Name[0] = 0;
	m_LatentPacketBank.SetCacheSize(256);
	m_UnknownB8 = 0;
	m_pTraceName = "";
	strncpy(m_Name, pName, 100);
	m_LastTime = time_GetTime();
	SetGuid(DNULL);
	m_pMainDriver = DNULL;
	return TRUE;
}


// Client 0x43c270, server 0x100184fa.
void CNetMgr::Term()
{
	TermDrivers();
	m_Name[0] = 0;
	m_pHandler = DNULL;
	m_nQueuedBytes = 0;
	TermQueue(&m_QueueA4);
}


// Client 0x43c2a0, server 0x10018523.
DRESULT CNetMgr::InitDrivers()
{
	TermDrivers();
	AddDriver("dplay2");
	AddDriver("internet");
	return LT_OK;
}


// Client 0x43c2d0, server 0x10018547.
void CNetMgr::TermDrivers()
{
	DDWORD prevSize;

	while (m_Drivers.GetSize() > 0)
	{
		prevSize = m_Drivers.GetSize();
		RemoveDriver(m_Drivers[0]);
		if (prevSize == m_Drivers.GetSize())
			break;
	}
}


// ------------------------------------------------------------------ //
// CNetMgr: services and sessions.
// ------------------------------------------------------------------ //

// Client 0x43c300, server 0x1001856a.
DRESULT CNetMgr::GetServiceList(NetService* &pListHead)
{
	DDWORD i;

	pListHead = DNULL;
	for (i=0; i < m_Drivers.GetSize(); i++)
	{
		m_Drivers[i]->GetServiceList(pListHead);
	}

	return LT_OK;
}


// Client 0x43c340, server 0x10018596.
DRESULT CNetMgr::FreeServiceList(NetService *pListHead)
{
	NetService *pCur, *pNext;

	for (pCur=pListHead; pCur; pCur=pNext)
	{
		pNext = pCur->m_pNext;
		delete pCur;
	}

	return LT_OK;
}


// Client 0x43c370, server 0x100185b8.
DRESULT CNetMgr::SelectService(HNETSERVICE hNetService)
{
	CBaseService *pService;

	pService = (CBaseService*)hNetService;
	if (m_Drivers.FindElement(pService->m_pDriver) == BAD_INDEX)
		return LT_NOTINITIALIZED;

	if (pService->m_pDriver->SelectService(hNetService) == LT_OK)
	{
		m_pMainDriver = pService->m_pDriver;
		return LT_OK;
	}
	else
	{
		return LT_ERROR;
	}
}


// Client 0x43c3e0 (not in server.dll).
DRESULT CNetMgr::GetSessionList(NetSession* &pListHead, char *pInfo)
{
	if (!m_pMainDriver)
		return LT_NOTINITIALIZED;

	return m_pMainDriver->GetSessionList(pListHead, pInfo);
}


// Client 0x43c410 (not in server.dll).
DRESULT CNetMgr::FreeSessionList(NetSession *pListHead)
{
	NetSession *pCur, *pNext;

	for (pCur=pListHead; pCur; pCur=pNext)
	{
		pNext = pCur->m_pNext;
		delete pCur;
	}

	return LT_OK;
}


// Client 0x43c440, server 0x10018607.
DRESULT CNetMgr::GetSessionName(char *pName, DDWORD bufferSize)
{
	if (!m_pMainDriver)
	{
		pName[0] = 0;
		return LT_NOTINITIALIZED;
	}

	return m_pMainDriver->GetSessionName(pName, bufferSize);
}


// Client 0x43c470, server 0x1001862c.
DRESULT CNetMgr::UpdateSessionName(char *pName)
{
	if (!m_pMainDriver)
		return LT_NOTINITIALIZED;

	return m_pMainDriver->UpdateSessionName(pName);
}


// Client 0x43c490, server 0x10018647.
DRESULT CNetMgr::GetTcpIpAddress(char *pAddress, DDWORD bufferSize, D_WORD &hostPort)
{
	if (!m_pMainDriver)
	{
		pAddress[0] = 0;
		return LT_NOTINITIALIZED;
	}

	return m_pMainDriver->GetTcpIpAddress(pAddress, bufferSize, hostPort);
}


// ------------------------------------------------------------------ //
// CNetMgr: the update.
// ------------------------------------------------------------------ //

// Client 0x43c4c0, server 0x10018670.
void CNetMgr::Update(char *pTraceName, float curTime, BOOL bAllowTimeout)
{
	DDWORD i;
	CBaseConn *pConn;
	LatentPacket *pLatent;
	GPOS pos;
	float timeDelta;
	CPacketRef cPacket;

	m_pTraceName = pTraceName;

	timeDelta = curTime - m_LastTime;
	if (timeDelta < 0.001f)
		timeDelta = 0.001f;
	else if (timeDelta > 0.3f)
		timeDelta = 0.3f;

	m_LastTime = curTime;
	m_FrameTime = timeDelta;

	cPacket = packet_Get();

	for (i=0; i < m_Connections; i++)
	{
		pConn = m_Connections[i];

		// Send the disconnect packet.
		if (pConn->m_ConnFlags & CONNFLAG_DISCONNECTING)
		{
			cPacket->Reset();
			cPacket->m_Data.GetArray()[0] = NETPACKET_INTERNAL;
			cPacket->WriteType((DBYTE)NETSUB_DISCONNECT);
			LagOrSend(cPacket, pConn, 0);
			LagOrSend(cPacket, pConn, 0);
			LagOrSend(cPacket, pConn, 0);
			Disconnect(pConn, 2);

			// The connection list changed: start again.
			i = (DDWORD)-1;
			continue;
		}

		// Send the latent packets that waited long enough.
		for (pos=pConn->m_Latent.GetHeadPosition(); pos; )
		{
			pLatent = pConn->m_Latent.GetNext(pos);

			pLatent->m_SendTimeCounter += timeDelta;
			if (pLatent->m_SendTimeCounter >= g_CV_LatencySim)
			{
				ReallySendPacket(&pLatent->m_Packet, pConn);

				pConn->m_Latent.RemoveAt(pLatent);
				m_LatentPacketBank.Free(pLatent);
			}
		}

		pConn->m_SendPackets.Update(timeDelta);
		pConn->m_SendBytes.Update(timeDelta);
		pConn->m_RecvPackets.Update(timeDelta);
		pConn->m_RecvBytes.Update(timeDelta);

		pConn->m_AckTimeout += timeDelta;
		pConn->m_AckTimer += timeDelta;
		pConn->m_PingTimer -= timeDelta;
		pConn->m_IdleTime += timeDelta;

		// Send an ack.
		if (!(pConn->m_ConnFlags & CONNFLAG_LOCAL) && pConn->m_AckTimer > g_AckSendTime)
		{
			NetDebugOut2(pConn, 2, "Sending ack on packet %d.", pConn->m_NextRecvID);

			cPacket = packet_Get();
			WriteAck(pConn, cPacket);
			LagOrSend(cPacket, pConn, 0);
		}

		// Time out the connection.
		if (bAllowTimeout && g_CV_AllowTimeout)
		{
			if (pConn->m_IdleTime > pConn->m_pDriver->m_Timeout)
			{
				i--;
				if (g_DebugLevel > 0)
					dsi_ConsolePrint("Connection dead (timed out).");

				pConn->m_pDriver->Disconnect(pConn, 3);
			}
		}
		else
		{
			pConn->m_IdleTime = 0.0f;
		}
	}

	// Output stats on stuff.
	if (g_CV_ShowConnStats)
	{
		for (i=0; i < m_Connections; i++)
		{
			pConn = m_Connections[i];

			NetDebugOut2(pConn, 0, "Conn %d Info - Ping: %.2f", i, pConn->m_Unknown8c);

			NetDebugOut2(pConn, 0, "Conn %d Recv - Wait: %.1f, Q Size: %d, PPS: %.1f, BPS: %.1f",
				i, pConn->m_IdleTime, pConn->m_GuaranteedIn.m_nElements,
				pConn->m_RecvPackets.GetRate(), pConn->m_RecvBytes.GetRate());

			NetDebugOut2(pConn, 0, "Conn %d Send - Wait: %.1f, Q Size: %d, PPS: %.1f, BPS: %.1f",
				i, pConn->m_SendWait, pConn->m_Queue34.m_nElements,
				pConn->m_SendPackets.GetRate(), pConn->m_SendBytes.GetRate());
		}
	}

	// Update the drivers.
	for (i=0; i < m_Drivers; i++)
		m_Drivers[i]->Update();
}


// NEAR (Client): the inline budget. Retail calls the out-of-line
// WriteType (0x401830, 0x4222a0, 0x422c30) for the first six writes and
// expands the last two; our Client.exe build calls five and expands
// three (the WriteType wrapper of packet.h gives the order). The server
// copy is identical. Tried (srv-near-5), Client object unchanged by
// each: one-call inline wrappers around rand, StartMS and GetNext; a
// two-statement helper for the two ping writes; NOLF's while form of
// the second loop; an inline helper with a return in each arm for the
// last received id; an inline accessor for GetArray()[0]; DoWriteType
// (the body) at the two loop sites. A two-statement helper for the
// two id writes: Client unchanged, server worse.
// Client 0x43c910, server 0x100189b4. Makes pPacket an ack: a ping
// request (when the ping timer is past), the last received id, the
// next id to send, then the ids that are missing (at most
// MAX_ACK_REQUESTS).
void CNetMgr::WriteAck(CBaseConn *pConn, CPacket *pPacket)
{
	DDWORD nWritten, curID, lastID;
	CNetQueueNode *pCur, *pNext;
	GPOS pos;

	pPacket->Reset();
	pPacket->m_Data.GetArray()[0] = NETPACKET_INTERNAL | MESSAGE_NOTHROTTLE;
	pPacket->WriteType((DBYTE)NETSUB_ACK);

	if (pConn->m_PingTimer < 0.0f)
	{
		pConn->m_PingID++;
		pConn->m_PingCounter.StartMS();
		pConn->m_PingTimer = ((float)rand() / RAND_MAX) * 3.0f;

		pPacket->WriteType((DBYTE)1);
		pPacket->WriteType(pConn->m_PingID);
	}
	else
	{
		pPacket->WriteType((DBYTE)0);
	}

	pPacket->WriteType((DDWORD)(pConn->m_NextRecvID ? pConn->m_NextRecvID - 1 : -1));

	pPacket->WriteType(pConn->m_nTotalSent);

	// The holes in the received packets.
	nWritten = 0;
	lastID = pConn->m_NextRecvID;
	for (pos=pConn->m_GuaranteedIn.GetHeadPosition(); pos; )
	{
		pCur = pConn->m_GuaranteedIn.GetNext(pos);
		if (pos)
		{
			pNext = (CNetQueueNode*)pos;
			for (curID=pCur->m_PacketID+1; curID < pNext->m_PacketID; curID++)
			{
				lastID = curID;
				pPacket->WriteType(curID);

				if (++nWritten >= MAX_ACK_REQUESTS)
					break;
			}
		}

		if (nWritten >= MAX_ACK_REQUESTS)
			break;
	}

	// The packets after the last one received.
	if (nWritten < MAX_ACK_REQUESTS)
	{
		for (curID=lastID; curID < pConn->m_RemoteRecvID; curID++)
		{
			pPacket->WriteType(curID);

			if (++nWritten >= MAX_ACK_REQUESTS)
				break;
		}
	}

	pConn->m_AckTimer = 0.0f;
}


// ------------------------------------------------------------------ //
// CNetMgr: drivers.
// ------------------------------------------------------------------ //

// Client 0x43cbe0, server 0x10018ae4.
CBaseDriver* CNetMgr::AddDriver(char *pDriverName)
{
	CBaseDriver *pDriver;

	pDriver = DNULL;
	if (strcmp(pDriverName, "local") == 0)
	{
		pDriver = CreateLocalDriver();
	}
	else if (strcmp(pDriverName, "internet") == 0)
	{
		pDriver = CreateTCPDriver();
	}
	else if (strcmp(pDriverName, "dplay2") == 0)
	{
		pDriver = CreateDPlayDriver();
	}

	if (pDriver)
	{
		pDriver->m_pNetMgr = this;

		if (!pDriver->Init())
		{
			delete pDriver;
			return DNULL;
		}

		m_Drivers.Append(pDriver);
	}

	return pDriver;
}


// Client 0x43cdb0, server 0x10018b7c.
void CNetMgr::RemoveDriver(CBaseDriver *pDriver)
{
	DDWORD index;

	index = m_Drivers.FindElement(pDriver);

	if (pDriver == m_pMainDriver)
		m_pMainDriver = DNULL;

	delete pDriver;
	m_Drivers.Remove(index);
}


// Client 0x43cee0, server 0x10018bd2.
void CNetMgr::Disconnect(CBaseConn *pConn, DDWORD reason)
{
	if (pConn)
	{
		NetDebugOut2(pConn, 1, "CNetMgr::Disconnect called.");
		pConn->m_pDriver->Disconnect(pConn, reason);
	}
}


// ------------------------------------------------------------------ //
// CNetMgr: packets.
// ------------------------------------------------------------------ //

// Client 0x43cf10, server 0x10018bfd.
BOOL CNetMgr::SendPacket(CPacket *pPacket, CBaseConn *pConn, DDWORD flags)
{
	DBYTE packetID;

	if (!pConn)
		return FALSE;

	flags &= (MESSAGE_GUARANTEED | MESSAGE_NOTHROTTLE);

	// Drop unguaranteed packets when the connection is in trouble.
	if (!(flags & MESSAGE_GUARANTEED) && !(pConn->m_ConnFlags & CONNFLAG_LOCAL))
	{
		if (pConn->m_GuaranteedIn.m_nElements > (DDWORD)g_CV_ConnTroubleCount2 ||
			pConn->m_Queue34.m_nElements > (DDWORD)g_CV_ConnTroubleCount2)
		{
			return TRUE;
		}
	}

	pConn->m_SendWait = 0.0f;

	packetID = pPacket->m_Data.GetArray()[0];
	pPacket->m_Data.GetArray()[0] = (packetID & 0x3f) | (DBYTE)flags;
	return LagOrSend(pPacket, pConn, packetID);
}


// Client 0x43cf90, server 0x10018c5b.
void CNetMgr::StartGettingPackets()
{
	m_Flags |= NETMGR_GETTINGPACKETS;
}


// Client 0x43cfa0, server 0x10018c5f.
void CNetMgr::EndGettingPackets()
{
	m_Flags &= ~NETMGR_GETTINGPACKETS;
}


// Client 0x43cfb0, server 0x10018c63.
int CNetMgr::GetPacket(CPacket *pPacket)
{
	DDWORD i;
	D_WORD headerSize;
	CBaseConn *pConn;
	CNetQueueNode *pNode;
	GPOS pos;
	BOOL bRet;

	// Check the drivers.
	for (i=0; i < m_Drivers; i++)
	{
		if (m_Drivers[i]->GetPacket(pPacket))
		{
#ifdef LITHTECH_MODERN
			// M-B35: a new message. An overrun of the one before must not
			// stay in the flags.
			pPacket->m_Flags &= ~(PACKETFLAG_READOVERFLOW | PACKETFLAG_WRITEOVERFLOW);
#endif
			IncRecvCounter(pPacket->m_pSender, pPacket->m_DataLen);

			pPacket->m_Pos = 1;
			if (HandleReceivedPacket(pPacket, pPacket->m_pSender, TRUE))
				return TRUE;

			// Again with this driver.
			i--;
		}
	}

	// Then the queues of the connections.
	for (i=0; i < m_Connections; i++)
	{
		pConn = m_Connections[i];

		// The subpackets of the groups.
		for (pos=pConn->m_UnguaranteedIn.GetHeadPosition(); pos; )
		{
			pNode = pConn->m_UnguaranteedIn.GetNext(pos);

			memcpy(pPacket->m_Data.GetArray(), pNode->m_pData, pNode->m_DataLen);
			pPacket->m_DataLen = (D_WORD)pNode->m_DataLen;
			pPacket->m_Pos = 1;
#ifdef LITHTECH_MODERN
			pPacket->m_pSender = pConn;
			pPacket->m_Flags &= ~(PACKETFLAG_READOVERFLOW | PACKETFLAG_WRITEOVERFLOW);

			// M-B36: the message can be a disconnect, which deletes the
			// connection. Thus the node goes first, and the connection
			// must still be in the list after it.
			pConn->m_UnguaranteedIn.RemoveAt(pNode);
			FreeQueueNode(pNode);

			bRet = HandleReceivedPacket(pPacket, pConn, FALSE);
			if (bRet)
				return TRUE;

			if (m_Connections.FindElement(pConn) == BAD_INDEX)
			{
				pConn = DNULL;
				break;
			}
#else
			pPacket->m_pSender = pConn;
			bRet = HandleReceivedPacket(pPacket, pConn, FALSE);

			pConn->m_UnguaranteedIn.RemoveAt(pNode);
			FreeQueueNode(pNode);

			if (bRet)
				return TRUE;
#endif
		}

#ifdef LITHTECH_MODERN
		// M-B36: the connection is gone, the next one has its index.
		if (!pConn)
		{
			i--;
			continue;
		}

#endif
		// The next guaranteed packet, when it came before its time.
		if (!(pConn->m_ConnFlags & CONNFLAG_LOCAL))
		{
			pNode = FindQueuedPacket(&pConn->m_GuaranteedIn, pConn->m_NextRecvID);
			if (pNode)
			{
				pPacket->m_pSender = pConn;

				headerSize = 4;
				if (pConn->m_ConnFlags & CONNFLAG_LONGHEADER)
					headerSize = 6;
				pPacket->m_DataLen = (D_WORD)(pNode->m_DataLen - headerSize);
				memcpy(pPacket->m_Data.GetArray(), pNode->m_pData, pPacket->m_DataLen);

				pConn->m_GuaranteedIn.RemoveAt(pNode);
				FreeQueueNode(pNode);

				NextRecvID(pConn);

#ifdef LITHTECH_MODERN
				pPacket->m_Flags &= ~(PACKETFLAG_READOVERFLOW | PACKETFLAG_WRITEOVERFLOW);
#endif
				pPacket->m_Pos = 1;
				if (!HandleSpecialPacket(pConn, pPacket))
					return TRUE;
			}
		}
	}

	return FALSE;
}


// Client 0x43d1e0, server 0x10018ddc. Sends all the packets that wait
// for an ack again (name ours).
void CNetMgr::ResendQueue(CBaseConn *pConn)
{
	CNetQueueNode *pNode;
	GPOS pos;

	if (!pConn)
		return;

	for (pos=pConn->m_Queue34.GetHeadPosition(); pos; )
	{
		pNode = pConn->m_Queue34.GetNext(pos);
		pConn->m_pDriver->SendPacket(pNode->m_pData, pNode->m_DataLen, pNode->m_AllocSize - pNode->m_DataLen, pConn);
	}
}


// Client 0x43d230, server 0x10018e21. With LatencySim, keeps a copy of
// the packet for later (Update sends it). packetID goes back into the
// first byte of the packet.
BOOL CNetMgr::LagOrSend(CPacket *pPacket, CBaseConn *pConn, DBYTE packetID)
{
	LatentPacket *pLatent;
	BOOL bRet;

	if (g_CV_LatencySim > 0.001f)
	{
		pLatent = m_LatentPacketBank.Allocate();
		pLatent->m_Packet.Init(pPacket->m_DataLen + 50, PACKET_DEFAULTSIZE);
		memcpy(pLatent->m_Packet.m_Data.GetArray(), pPacket->m_Data.GetArray(), pPacket->m_DataLen);
		pLatent->m_Packet.m_DataLen = pPacket->m_DataLen;
		pLatent->m_Packet.m_Pos = pPacket->m_Pos;
		pConn->m_Latent.AddTail(pLatent);
		pLatent->m_SendTimeCounter = 0.0f;

		pPacket->m_Data.GetArray()[0] = packetID;
		return TRUE;
	}

	bRet = ReallySendPacket(pPacket, pConn);
	if (bRet)
	{
		IncSendCounter(pConn, pPacket->m_DataLen);
	}

	pPacket->m_Data.GetArray()[0] = packetID;
	return bRet;
}


// Client 0x43d4b0, server 0x10018ed2.
void CNetMgr::IncRecvCounter(CBaseConn *pConn, DDWORD packetLen)
{
	if (pConn)
	{
		pConn->m_RecvPackets.Add(1.0f);
		pConn->m_RecvBytes.Add((float)packetLen);
	}
}


// Client 0x43d4f0, server 0x10018f01.
void CNetMgr::IncSendCounter(CBaseConn *pConn, DDWORD packetLen)
{
	if (pConn)
	{
		pConn->m_SendPackets.Add(1.0f);
		pConn->m_SendBytes.Add((float)packetLen);
	}
}


// Client 0x43d530, server 0x10018f2e. The packet m_NextRecvID came:
// free it and the ones before it (name ours).
void CNetMgr::NextRecvID(CBaseConn *pConn)
{
	if (pConn)
	{
		RemoveQueueUpTo(&pConn->m_GuaranteedIn, pConn->m_NextRecvID);
		pConn->m_NextRecvID++;
	}
}


// Client 0x43d550, server 0x10018f4a.
BOOL CNetMgr::NewConnectionNotify(CBaseConn *pConn)
{
	DebugOut("NewConnectionNotify\n");

	if (m_pHandler)
	{
		pConn->m_RemoteRecvID = 0;
		pConn->m_NextRecvID = 0;
		pConn->m_nTotalSent = 0;
		pConn->m_SendWait = 0.0f;
		pConn->m_IdleTime = 0.0f;
		pConn->m_Unknown5c = 0;
		pConn->m_PingTimer = 0.0f;
		pConn->m_Unknown8c = 0.0f;
		pConn->m_AckTimeout = 0.0f;
		pConn->m_AckTimer = 0.0f;
		pConn->m_nResent = 0;

		m_Connections.Append(pConn);

		if (m_pHandler->NewConnectionNotify(pConn, pConn->m_ConnFlags & CONNFLAG_LOCAL))
			return TRUE;

		m_Connections.Remove(m_Connections.LastI());
	}

	return FALSE;
}


// Client 0x43d770, server 0x1001900a.
void CNetMgr::DisconnectNotify(CBaseConn *pConn)
{
	DDWORD index;

	index = m_Connections.FindElement(pConn);

	DebugOut("DisconnectNotify\n");

	if (index != BAD_INDEX)
	{
		if (m_pHandler)
			m_pHandler->DisconnectNotify(pConn);

		m_Connections.Remove(index);
	}
}


// Client 0x43d8a0, server 0x1001906b. Gives the packet to the driver:
// the guaranteed packet id and the queue for the resends, the
// SendBandwidth limit, the delayed packets, and an ack in a group.
BOOL CNetMgr::ReallySendPacket(CPacket *pPacket, CBaseConn *pConn)
{
	CPacketRef cGroupPacket;
	CPacketRef cAckPacket;
	CPacketRestorer cRestorer;
	CNetQueueNode *pNode, *pCur;
	GPOS pos;
	float curRate, maxRate, dropRatio;
	BOOL bRet;

	// A guaranteed packet: put its id at the end.
	if (pPacket->m_Data.GetArray()[0] & MESSAGE_GUARANTEED)
	{
		cRestorer.m_DataLen = pPacket->m_DataLen;
		cRestorer.m_pPacket = pPacket;
		cRestorer.m_Pos = pPacket->m_Pos;
		pPacket->WriteType(pConn->m_nTotalSent);
	}

	if (pPacket->m_Flags & (PACKETFLAG_READOVERFLOW | PACKETFLAG_WRITEOVERFLOW))
	{
		if (pPacket->m_Flags & PACKETFLAG_READOVERFLOW)
			dsi_ConsolePrint("*** Packet read overflow, disconnecting ***");
		else
			dsi_ConsolePrint("*** Packet write overflow, disconnecting ***");

		pConn->m_ConnFlags |= CONNFLAG_DISCONNECTING;
		pPacket->m_Flags &= ~(PACKETFLAG_READOVERFLOW | PACKETFLAG_WRITEOVERFLOW);
		return FALSE;
	}

	// Keep a copy for the resends.
	pNode = DNULL;
	if (pPacket->m_Data.GetArray()[0] & MESSAGE_GUARANTEED)
	{
		if (!(pConn->m_ConnFlags & CONNFLAG_LOCAL))
		{
			pNode = AllocQueueNode(pPacket->m_DataLen);
			memcpy(pNode->m_pData, pPacket->m_Data.GetArray(), pPacket->m_DataLen);
			pNode->m_DataLen = pPacket->m_DataLen;
			pNode->m_PacketID = pConn->m_nTotalSent;
			pConn->m_Queue34.AddTail(pNode);
		}

		pConn->m_nTotalSent++;
	}

	if ((pPacket->m_Flags & PACKETFLAG_DELAYSEND) && pNode)
	{
		pNode->m_bDelayed = TRUE;
		return TRUE;
	}

	NetDebugOut2(pConn, 5, "Sent packet %d to connection %p (packet ID %d (%d), length %d).",
		pConn->m_nTotalSent, pConn, pPacket->m_Data.GetArray()[0] & 0x3f,
		pPacket->m_Data.GetArray()[0], pPacket->m_DataLen);

	// Drop packets when we send too fast.
	if (g_CV_SendBandwidth)
	{
		curRate = pConn->m_SendBytes.GetRate();
		maxRate = (float)g_CV_SendBandwidth;

		if (!(pPacket->m_Data.GetArray()[0] & MESSAGE_NOTHROTTLE) && curRate > maxRate)
		{
			dropRatio = (curRate - maxRate) / maxRate;
			if (dropRatio < 0.0f)
				dropRatio = 0.0f;
			else if (dropRatio > g_MaxDropRatio)
				dropRatio = g_MaxDropRatio;

			if (((float)rand() / RAND_MAX) < dropRatio ||
				!(pPacket->m_Data.GetArray()[0] & MESSAGE_GUARANTEED))
			{
				return FALSE;
			}
		}
	}

	// Put the delayed packets into this one.
	if (pPacket->m_Flags & PACKETFLAG_SENDDELAYED)
	{
		for (pos=pConn->m_Queue34.GetHeadPosition(); pos; )
		{
			pCur = pConn->m_Queue34.GetNext(pos);
			if (pCur->m_bDelayed)
			{
				// CalcSpaceLeft, not the wrapper: server.dll loads
				// m_DataLen before the call (packet.h).
				if (pCur->m_DataLen + 4 < pPacket->CalcSpaceLeft())
				{
					if (!net_IsGroupPacket(pPacket))
					{
						MakeGroupPacket(cGroupPacket);
						AddToGroup(cGroupPacket, pPacket);
						pPacket = cGroupPacket;
					}

					AddRawToGroup(pPacket, pCur->m_pData, pCur->m_DataLen);
				}
				else
				{
					pConn->m_pDriver->SendPacket(pCur->m_pData, pCur->m_DataLen, pCur->m_AllocSize - pCur->m_DataLen, pConn);
					pCur->m_bDelayed = FALSE;
				}
			}
		}
	}

	// Put an ack into a group with this packet.
	if (pConn->m_AckTimer > g_AckPiggybackTime &&
		!(m_Flags & NETMGR_GETTINGPACKETS) &&
		!(pConn->m_ConnFlags & CONNFLAG_LOCAL) &&
		pPacket->GetSpaceLeft() >= 44)
	{
		NetDebugOut2(pConn, 2, "Piggybacking ack on packet %d.", pConn->m_NextRecvID);

		cAckPacket = packet_Get();
		WriteAck(pConn, cAckPacket);

		if (net_IsGroupPacket(pPacket))
		{
			AddToGroup(pPacket, cAckPacket);
		}
		else
		{
			MakeGroupPacket(cGroupPacket);
			AddToGroup(cGroupPacket, pPacket);
			AddToGroup(cGroupPacket, cAckPacket);
			pPacket = cGroupPacket;
		}
	}

	bRet = pConn->m_pDriver->SendPacket(pPacket->m_Data.GetArray(), pPacket->m_DataLen,
		pPacket->m_Data.GetSize() - pPacket->m_DataLen, pConn);
	return bRet;
}


// Client 0x43dd20, server 0x100193f2. The checks of a received packet:
// DropRate, the checksum, the internal packets, the guaranteed id.
// FALSE if the packet is not for the caller.
BOOL CNetMgr::HandleReceivedPacket(CPacket *pPacket, CBaseConn *pConn, BOOL bMaybeDrop)
{
	DDWORD packetID;
	D_WORD headerSize, checksum;
	CNetQueueNode *pNode;

	if (g_CV_DropRate > 0.0001f && bMaybeDrop)
	{
		if (pConn->m_ConnFlags & CONNFLAG_LOCAL)
		{
			dsi_ConsolePrint("Warning: using DropRate on local connection");
			dsi_ConsolePrint("         MUST use ForceRemote in addition");
		}

		// Ok, maybe drop the packet.
		if (((float)rand() / RAND_MAX) * 100.0f < g_CV_DropRate)
		{
			++m_UnknownB8;

			packetID = (DDWORD)-1;
			if (pPacket->m_Data.GetArray()[0] & MESSAGE_GUARANTEED)
				packetID = *(DDWORD*)&pPacket->m_Data.GetArray()[pPacket->m_DataLen - 4];

			NetDebugOut2(pConn, 1, "Dropping packet %lu", packetID);
			return FALSE;
		}
	}

	pConn->m_IdleTime = 0.0f;

	// A local connection: no ids, no acks.
	if (pConn->m_ConnFlags & CONNFLAG_LOCAL)
	{
		pConn->m_nPacketsIn++;
		NetDebugOut2(pConn, 4, "Got packet %d from connection %p (packet ID %d, length %d).",
			pConn->m_nPacketsIn, pConn, pPacket->m_Data.GetArray()[0] & 0x3f, pPacket->m_DataLen);

		if (HandleSpecialPacket(pConn, pPacket) || HandleInternalPacket(pConn, pPacket))
			return FALSE;

#ifdef LITHTECH_MODERN
		if (pPacket->m_Data.GetArray()[0] & MESSAGE_GUARANTEED)
		{
			// M-B36.
			if (pPacket->m_DataLen < 5)
				return FALSE;

			pPacket->m_DataLen -= 4;
		}
#else
		if (pPacket->m_Data.GetArray()[0] & MESSAGE_GUARANTEED)
			pPacket->m_DataLen -= 4;
#endif

		return TRUE;
	}

	// The checksum.
	if (pConn->m_ConnFlags & CONNFLAG_LONGHEADER)
	{
		if (pPacket->m_DataLen < 2)
			return FALSE;

		checksum = *(D_WORD*)&pPacket->m_Data.GetArray()[pPacket->m_DataLen - 2];
		if (checksum != net_Checksum(pPacket->m_Data.GetArray(), pPacket->m_DataLen - 2))
		{
			NetDebugOut2(pConn, 1, "Bad CRC packet .. first byte %d.", (char)pPacket->m_Data.GetArray()[0]);
			return FALSE;
		}
	}

	if (HandleInternalPacket(pConn, pPacket))
		return FALSE;

	if (pPacket->m_Data.GetArray()[0] & MESSAGE_GUARANTEED)
	{
		headerSize = 4;
		if (pConn->m_ConnFlags & CONNFLAG_LONGHEADER)
			headerSize = 6;

#ifdef LITHTECH_MODERN
		// M-B36: at least the message id byte must stay.
		if (pPacket->m_DataLen <= headerSize)
			return FALSE;
#else
		if (pPacket->m_DataLen < headerSize)
			return FALSE;
#endif

		packetID = *(DDWORD*)&pPacket->m_Data.GetArray()[pPacket->m_DataLen - headerSize];
		if (packetID == pConn->m_NextRecvID)
		{
			NextRecvID(pConn);
		}
		else if (packetID < pConn->m_NextRecvID)
		{
			// We have it.
			return FALSE;
		}
		else if (packetID > pConn->m_NextRecvID)
		{
			// It came too early: keep it for GetPacket.
			if (!FindQueuedPacket(&pConn->m_GuaranteedIn, packetID))
			{
				pNode = AllocQueueNode(pPacket->m_DataLen);
				pNode->m_DataLen = pPacket->m_DataLen;
				memcpy(pNode->m_pData, pPacket->m_Data.GetArray(), pPacket->m_DataLen);
				pNode->m_PacketID = packetID;
				InsertQueueSorted(&pConn->m_GuaranteedIn, pNode);
			}

			pConn->m_AckTimer = g_AckForceTime + pConn->m_AckTimer;
			return FALSE;
		}

		NetDebugOut2(pConn, 4, "Got packet %d from %p (packet ID %d (%d), length %d).",
			pConn->m_NextRecvID, pConn, pPacket->m_Data.GetArray()[0] & 0x3f,
			pPacket->m_Data.GetArray()[0], pPacket->m_DataLen);

		if (HandleSpecialPacket(pConn, pPacket))
			return FALSE;

		headerSize = 4;
		if (pConn->m_ConnFlags & CONNFLAG_LONGHEADER)
			headerSize = 6;

		if (pPacket->m_DataLen < headerSize)
			return FALSE;
	}
	else
	{
		NetDebugOut2(pConn, 4, "Got packet from %p (packet ID %d, length %d).",
			pConn, pPacket->m_Data.GetArray()[0] & 0x3f, pPacket->m_DataLen);

		headerSize = 0;
		if (pConn->m_ConnFlags & CONNFLAG_LONGHEADER)
			headerSize = 2;

#ifdef LITHTECH_MODERN
		// M-B36.
		if (pPacket->m_DataLen <= headerSize)
			return FALSE;
#else
		if (pPacket->m_DataLen < headerSize)
			return FALSE;
#endif
	}

	pPacket->m_DataLen -= headerSize;
	pConn->m_nPacketsIn++;
	return TRUE;
}


// Client 0x43e050, server 0x1001968f. TRUE if the packet was an
// internal packet (the caller then drops it).
BOOL CNetMgr::HandleInternalPacket(CBaseConn *pConn, CPacket *pPacket)
{
	CPacketRef cReply;
	CPacketRef cResend;
	CNetQueueNode *pNode;
	DDWORD i, nRequests, ackID, requests[16];
	D_WORD pingID, subLen;
	DBYTE subID;

	if ((pPacket->m_Data.GetArray()[0] & 0x3f) != NETPACKET_INTERNAL)
		return FALSE;

	subID = pPacket->ReadType((DBYTE)0);
	if (subID == NETSUB_ACK)
	{
		pConn->m_AckTimeout = 0.0f;

		// A ping request.
		if (pPacket->ReadType((DBYTE)0))
		{
			pingID = pPacket->ReadType((D_WORD)0);

			cReply = packet_Get();
			cReply->Reset();
			cReply->m_Data.GetArray()[0] = NETPACKET_INTERNAL;
			cReply->WriteType((DBYTE)NETSUB_PINGREPLY);
			cReply->WriteType(pingID);
			SendPacket(cReply, pConn, 0);
		}

		ackID = pPacket->ReadType((DDWORD)0);
		pConn->m_RemoteRecvID = pPacket->ReadType((DDWORD)0);

		nRequests = 0;
		while ((DDWORD)(pPacket->m_DataLen - pPacket->m_Pos) >= sizeof(DDWORD))
		{
			requests[nRequests] = pPacket->ReadType((DDWORD)0);
			nRequests++;
			if (nRequests >= MAX_ACK_REQUESTS)
				break;
		}

		if (ackID != (DDWORD)-1)
		{
			RemoveQueueUpTo(&pConn->m_Queue34, ackID);
			NetDebugOut2(pConn, 2, "Got an ack on frame %d", ackID);
		}

		// Send the packets that the other side asks for.
		cResend = packet_Get();
		cResend->m_Data.GetArray()[0] = NETPACKET_INTERNAL;
		cResend->WriteType((DBYTE)NETSUB_GROUP);

		for (i=0; i < nRequests; i++)
		{
			pNode = FindQueuedPacket(&pConn->m_Queue34, requests[i]);
			if (pNode)
			{
				if (!(pNode->m_nResends & 1))
				{
					NetDebugOut2(pConn, 2, "Resending frame %d (%s)", requests[i],
						(i >= nRequests) ? "extra" : "requested");

					pConn->m_nResent++;

					if (cResend->GetSpaceLeft() <= pNode->m_DataLen + 2)
					{
						pConn->m_pDriver->SendPacket(cResend->m_Data.GetArray(), cResend->m_DataLen,
							cResend->GetSpaceLeft(), pConn);

						cResend->Reset();
						cResend->WriteType((DBYTE)NETSUB_GROUP);
					}

					if (cResend->GetSpaceLeft() >= pNode->m_DataLen + 2)
					{
						cResend->WriteType((D_WORD)pNode->m_DataLen);
						cResend->WriteRaw(pNode->m_pData, (D_WORD)pNode->m_DataLen);
					}
					else
					{
						pConn->m_pDriver->SendPacket(pNode->m_pData, pNode->m_DataLen,
							pNode->m_AllocSize - pNode->m_DataLen, pConn);
					}
				}

				pNode->m_nResends++;
			}
			else
			{
				NetDebugOut(2, "Error in SUB_ACK: missing requested packet %d", requests[i]);
			}
		}

		if (cResend->m_DataLen - 1 > 0)
		{
			pConn->m_pDriver->SendPacket(cResend->m_Data.GetArray(), cResend->m_DataLen,
				cResend->GetSpaceLeft(), pConn);
		}
	}
	else if (subID == NETSUB_DISCONNECT)
	{
		NetDebugOut2(pConn, 1, "Forced disconnect!");
		pConn->m_pDriver->Disconnect(pConn, 4);
	}
	else if (subID == NETSUB_PINGREPLY)
	{
		pingID = pPacket->ReadType((D_WORD)0);
		if (pingID == pConn->m_PingID)
		{
			pConn->m_Unknown8c = (float)pConn->m_PingCounter.EndMS() * 0.001f;
			pConn->m_Unknown8c -= g_PingFrameScale * m_FrameTime;
			if (pConn->m_Unknown8c < 0.0f)
				pConn->m_Unknown8c = 0.0f;
		}
	}
	else if (subID == NETSUB_GROUP)
	{
		// Put the subpackets in the queue for GetPacket.
		while ((DDWORD)(pPacket->m_DataLen - pPacket->m_Pos) >= sizeof(D_WORD))
		{
			subLen = pPacket->ReadType((D_WORD)0);
#ifdef LITHTECH_MODERN
			// M-B36: a subpacket without data has no message id.
			if (subLen == 0)
				continue;
#endif
			if ((int)subLen <= pPacket->m_DataLen - pPacket->m_Pos)
			{
				pNode = AllocQueueNode(subLen);
				pPacket->ReadRaw(pNode->m_pData, subLen);
				pNode->m_DataLen = subLen;
				pConn->m_UnguaranteedIn.AddTail(pNode);
			}
			else
			{
				NetDebugOut(0, "Invalid PACKETGROUP subpacket length");
			}
		}
	}
	else
	{
		NetDebugOut2(pConn, 2, "Got an invalid internal packet!");
	}

	return TRUE;
}


// Client 0x43e600, server 0x10019aac. Does nothing (name ours).
BOOL CNetMgr::HandleSpecialPacket(CBaseConn *pConn, CPacket *pPacket)
{
	return FALSE;
}


// ------------------------------------------------------------------ //
// CNetMgr: the queues.
// ------------------------------------------------------------------ //

// Client 0x43e610, server 0x10019ab1. Frees the packets with an id up to
// packetID.
void CNetMgr::RemoveQueueUpTo(CNetQueue *pQueue, DDWORD packetID)
{
	CNetQueueNode *pCur;
	GPOS pos;

	for (pos=pQueue->GetHeadPosition(); pos; )
	{
		pCur = pQueue->GetNext(pos);
		if (pCur->m_PacketID > packetID)
			break;

		pQueue->RemoveAt(pCur);
		FreeQueueNode(pCur);
	}
}


// Client 0x43e690, server 0x10019af7. Keeps the queue in id order.
void CNetMgr::InsertQueueSorted(CNetQueue *pQueue, CNetQueueNode *pNode)
{
	CNetQueueNode *pCur;
	GPOS pos;

	for (pos=pQueue->GetHeadPosition(); pos; )
	{
		pCur = pQueue->GetNext(pos);
		if (pNode->m_PacketID < pCur->m_PacketID)
		{
			pQueue->InsertBefore(pCur, pNode);
			return;
		}
	}

	pQueue->AddTail(pNode);
}


// Client 0x43e720, server 0x10019b4f. Puts the node in the free list,
// after the nodes with less memory.
void CNetMgr::FreeQueueNode(CNetQueueNode *pNode)
{
	CNetQueueNode *pCur, *pPrev;
	GPOS pos;

	pPrev = DNULL;
	pNode->m_DataLen = 0;

	for (pos=m_QueueA4.GetHeadPosition(); pos; )
	{
		pCur = m_QueueA4.GetNext(pos);
		if (pNode->m_AllocSize <= pCur->m_AllocSize)
			break;

		pPrev = pCur;
	}

	if (pPrev)
	{
		m_QueueA4.InsertAfter(pPrev, pNode);
	}
	else
	{
		// RETAIL BUG: the node with the least memory goes to the end of
		// the list, not to its start. The list is then not in order.
		// AllocQueueNode still finds a large enough node.
#ifdef LITHTECH_MODERN
		// M-B53: to the start. Then the list is in order.
		if ((CNetQueueNode*)m_QueueA4.GetHeadPosition())
			m_QueueA4.InsertBefore((CNetQueueNode*)m_QueueA4.GetHeadPosition(), pNode);
		else
			m_QueueA4.AddTail(pNode);
#else
		m_QueueA4.AddTail(pNode);
#endif
	}
}


// Client 0x43e7d0, server 0x10019bb4.
CNetQueueNode* CNetMgr::FindQueuedPacket(CNetQueue *pQueue, DDWORD packetID)
{
	CNetQueueNode *pCur;
	GPOS pos;

	for (pos=pQueue->GetHeadPosition(); pos; )
	{
		pCur = pQueue->GetNext(pos);
		if (pCur->m_PacketID == packetID)
			return pCur;

		if (pCur->m_PacketID > packetID)
			break;
	}

	return DNULL;
}


// Client 0x43e810, server 0x10019be2. A node with room for dataLen
// bytes (and 2 more): from the free list, or a new one.
CNetQueueNode* CNetMgr::AllocQueueNode(int dataLen)
{
	CNetQueueNode *pCur, *pNode;
	GPOS pos;

	dataLen += 2;

	for (pos=m_QueueA4.GetHeadPosition(); pos; )
	{
		pCur = m_QueueA4.GetNext(pos);
		if (pCur->m_AllocSize >= dataLen)
		{
			m_QueueA4.RemoveAt(pCur);
			pCur->m_nResends = 0;
			pCur->m_bDelayed = FALSE;
			return pCur;
		}
	}

	pNode = new CNetQueueNode;
	memset(pNode, 0, sizeof(CNetQueueNode));
	pNode->m_pData = new DBYTE[dataLen];
	pNode->m_AllocSize = dataLen;
	m_nQueuedBytes += dataLen;
	return pNode;
}


// Client 0x43e8d0, server 0x10019c53.
void CNetMgr::TermQueue(CNetQueue *pQueue)
{
	CNetQueueNode *pCur;
	GPOS pos;

	for (pos=pQueue->GetHeadPosition(); pos; )
	{
		pCur = pQueue->GetNext(pos);

		if (pCur->m_pData)
		{
			delete [] pCur->m_pData;
			m_nQueuedBytes -= pCur->m_AllocSize;
		}

		delete pCur;
	}

	pQueue->RemoveAll();
}


// ------------------------------------------------------------------ //
// CNetMgr: packet groups.
// ------------------------------------------------------------------ //

// Client 0x43e940, server 0x10019caa.
void CNetMgr::MakeGroupPacket(CPacketRef &groupPacket)
{
	groupPacket = packet_Get();
	groupPacket->m_Data.GetArray()[0] = NETPACKET_INTERNAL;
	groupPacket->WriteType((DBYTE)NETSUB_GROUP);
}


// Client 0x43eac0, server 0x10019ce6.
void CNetMgr::AddToGroup(CPacket *pGroup, CPacket *pPacket)
{
	AddRawToGroup(pGroup, pPacket->m_Data.GetArray(), pPacket->m_DataLen);
}


// A one-line inline wrapper around CPacket::WriteRaw (name ours). The
// call from inside an inline function uses the inline budget of the
// caller: Client.exe then expands WriteType<D_WORD> but calls
// CMoArray<DBYTE>::Insert (0x40fbb0), as retail (AddRawToGroup).
inline void nm_WriteRaw(CPacket *pPacket, void *pData, D_WORD len)
{
	pPacket->WriteRaw(pData, len);
}


// Client 0x43eae0, server 0x10019cfe.
void CNetMgr::AddRawToGroup(CPacket *pGroup, void *pData, DDWORD dataLen)
{
	pGroup->WriteType((D_WORD)dataLen);
	nm_WriteRaw(pGroup, pData, (D_WORD)dataLen);
}


// ------------------------------------------------------------------ //
// CNetMgr: other.
// ------------------------------------------------------------------ //

// Client 0x43eba0, server 0x10019d1e.
void CNetMgr::SetGuid(DGUID *pGuid)
{
	if (pGuid)
	{
		memcpy(&m_Guid, pGuid, sizeof(m_Guid));
	}
	else
	{
		memset(&m_Guid, 0, sizeof(m_Guid));
	}
}


// Client 0x43ebe0 (not in server.dll).
CBaseDriver* CNetMgr::GetDriver(char *pDriverName)
{
	DDWORD i;
	CBaseDriver *pDriver;

	for (i=0; i < m_Drivers.GetSize(); i++)
	{
		pDriver = m_Drivers[i];
		if (pDriver)
		{
			if (stricmp(pDriver->m_Name, pDriverName) == 0)
				return pDriver;
		}
	}

	return DNULL;
}


// Client 0x43ec30, server 0x10019d4d.
void CNetMgr::NetDebugOut(int debugLevel, char *pMsg, ...)
{
	char msg[500];
	va_list marker;

	if (debugLevel > g_TransportDebug)
		return;

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	dsi_ConsolePrint("(%d) %s%s", g_NMTimeCounter.CountMS(), m_pTraceName, msg);
}


// Client 0x43eca0, server 0x10019da1.
void CNetMgr::NetDebugOut2(CBaseConn *pConn, int debugLevel, char *pMsg, ...)
{
	char msg[500];
	va_list marker;

	if (debugLevel > g_TransportDebug)
		return;

	if (!g_bLocalDebug && (pConn->m_ConnFlags & CONNFLAG_LOCAL))
		return;

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	dsi_ConsolePrint("(%d) %s%s", g_NMTimeCounter.CountMS(), m_pTraceName, msg);
}
