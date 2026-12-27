//------------------------------------------------------------------
//
//	FILE	  : c_net.cpp
//
//	PURPOSE	  : The net functions of the client manager: the update
//              packet that the client sends to the server.
//
//	CREATED	  : Client.exe 0x401610..0x401976 (SendUpdate, then the
//              COMDAT of CPacket::WriteType<DBYTE> at 0x401830).
//
//	NOTE	  : The name is from the LithTech 3.x engine
//              (client/src/cnet.cpp, "C_Net.cpp" in its header). 3.x
//              has CClientMgr::SendUpdate alone in this file. The file
//              sorts between bindmgr.cpp and classbind.cpp, as the
//              link order needs.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "clientmgr.h"
#include "netmgr.h"
#include "packet.h"
#include "packetdefs.h"


// Defined in other files (to headers at integration)

	// The console variables (consolecommands.cpp's engine variable
	// table, Client 0x482800).
	extern int	g_CV_UpdateRate;			// Client 0x48274c "UpdateRate"
	extern long	g_CV_ConnTroubleCount3;		// Client 0x482758 "ConnTroubleCount3"
	extern long	g_CV_SendBandwidth;			// Client 0x48b1d8 "SendBandwidth"


// ------------------------------------------------------------------ //
// Definitions.
// ------------------------------------------------------------------ //

// The client sends an update at least this often (in seconds).
#define UPDATE_HEARTBEAT		0.2f

// The most commands that the client manager remembers.
#define MAX_UPDATE_COMMANDS		64

// The update rate (the "UpdateRate" console variable) is clamped to
// this range.
#define MIN_UPDATERATE			2
#define MAX_UPDATERATE			60

// The sound update packet of the sound manager (CSoundMgr +0x5bc,
// client/soundmgr.h m_SoundUpdatePacket).
#define CM_SOUNDUPDATEPACKET(pMgr)	(*(CPacket*)&(pMgr)->m_SoundMgr[0x5bc])


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// TRUE if the connection has too much data that waits (the 3.x name).
inline DBOOL IsConnectionBad(CBaseConn *pConn)
{
	if (pConn)
	{
		if (pConn->m_GuaranteedIn.m_nElements > (DDWORD)g_CV_ConnTroubleCount3 ||
			pConn->m_Queue34.m_nElements > (DDWORD)g_CV_ConnTroubleCount3)
		{
			return TRUE;
		}

		if (g_CV_SendBandwidth && (pConn->m_SendBytes.m_Total / pConn->m_SendBytes.m_Time) > (float)g_CV_SendBandwidth)
			return TRUE;

		if (pConn->IsAckTimedOut())
			return TRUE;
	}

	return FALSE;
}


// Client 0x401610. Sends CMSG_UPDATE: the update rate and the
// commands that are on. When nothing changed, it sends nothing
// until UPDATE_HEARTBEAT seconds go by, and nothing while the
// connection is in trouble.
// Retail calls CPacket::WriteType<DBYTE> out of line (COMDAT 0x401830):
// the inline IsConnectionBad (the 3.x helper) uses the inline budget
// before the DoWriteType bodies. The one send block (no early return)
// gives the one exit of retail.
void CClientMgr::SendUpdate(CNetMgr *pNetMgr, CBaseConn *pConn, int *pCommandsOn, int nCommandsOn)
{
	DBYTE updateRate;
	int bChanged;
	int i, nToCompare;
	DBYTE commandBytes[256];

	m_fUpdateTimer += m_FrameTime;

	CPacketRef cPacket = (CPacket*)packet_Get();

	updateRate = (DBYTE)g_CV_UpdateRate;
	updateRate = updateRate < MIN_UPDATERATE ? MIN_UPDATERATE : (updateRate > MAX_UPDATERATE ? MAX_UPDATERATE : updateRate);
	cPacket->WriteType(updateRate);
	bChanged = updateRate != m_LastUpdateRate;
	m_LastUpdateRate = updateRate;

	cPacket->WriteType((DBYTE)nCommandsOn);
	for (i=0; i < nCommandsOn; i++)
	{
		cPacket->WriteType((DBYTE)pCommandsOn[i]);
		commandBytes[i] = (DBYTE)pCommandsOn[i];
	}

	nToCompare = MIN(nCommandsOn, MAX_UPDATE_COMMANDS);

	// RETAIL BUG: the compare and the copy use pCommandsOn (an int
	// array), not commandBytes. Thus only the first bytes of the first
	// ints are compared, and the client sends an update when nothing
	// changed (or misses a change of the command list).
#ifdef LITHTECH_MODERN
	// M-B24 (docs/MODERN.md): the bytes of the packet. Retail finds a
	// change of the second command or a later one only at the next
	// heartbeat (0.2 s).
	pCommandsOn = (int*)commandBytes;
#endif
	if (bChanged || nCommandsOn > MAX_UPDATE_COMMANDS || m_nLastCommands != nToCompare ||
		CM_SOUNDUPDATEPACKET(this).m_DataLen - 1 > 0 ||
		memcmp(m_LastCommands, pCommandsOn, nToCompare) != 0 ||
		(m_fUpdateTimer > UPDATE_HEARTBEAT && !IsConnectionBad(pConn)))
	{
		cPacket->m_Data.GetArray()[0] = CMSG_UPDATE;
		if (!cPacket->AddPacket(&CM_SOUNDUPDATEPACKET(this)))
		{
			// It does not fit: send the sound update alone.
			CM_SOUNDUPDATEPACKET(this).m_Data.GetArray()[0] = CMSG_SOUNDUPDATE;
			pNetMgr->SendPacketFlags(&CM_SOUNDUPDATEPACKET(this), pConn, 0);
		}

		pNetMgr->SendPacketFlags(cPacket, pConn, 0);

		memcpy(m_LastCommands, pCommandsOn, nToCompare);
		m_fUpdateTimer = 0.0f;
		m_nLastCommands = nToCompare;
	}
}
