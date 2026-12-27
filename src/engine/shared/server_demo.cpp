// server_demo.cpp -- package P8 (src/engine/SPLIT.md).
// Client.exe 0x44a250..0x44a8f0; server.dll 0x1001f72c..0x1001fc6e.
// The survey's name for this file: ?serverdemo.cpp.
//------------------------------------------------------------------
//
//	FILE	  : server_demo.cpp
//
//	PURPOSE	  : The demos of the server: the record of the clients
//              and of their packets in a file, and the playback of
//              such a file (the console commands RecordDemo,
//              PlayDemo and TimeDemo of s_concommand.cpp).
//
//	NOTE	  : There is no file like this in LithTech 1.5 or 3.x. All
//              the names are ours.
//
//              A demo file is the length of the world name (4 bytes),
//              the world name, then records. A record is a type (1
//              byte), a length (2 bytes) and the data:
//                0 DEMO_NEWCLIENT     the client ID (2 bytes)
//                1 DEMO_REMOVECLIENT  the client ID (2 bytes)
//                2 DEMO_FRAME         the number of updates (2 bytes)
//                3 DEMO_PACKET        a packet of a client
//                4 DEMO_END
//
//              The demo starts at Client 0x44a250, server 0x1001f72c,
//              not at sm_SetObjectStateFlags (that is s_object.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "s_client.h"
#include "packet.h"
#include "packetdefs.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// timemgr.cpp. Client 0x464310, server 0x1002b537.
float time_GetTime();

// s_client.cpp. Client 0x4434f0, server 0x1001b8b3.
Client* sm_OnNewConnection(CServerMgr *pServerMgr, CBaseConn *connID, int bIsLocal);

// s_client.cpp: the client with this demo ID (Client::m_Unknown_0x2ae),
// or 0 (name ours). Client 0x4462f0?, server 0x1001d1ab.
Client* sm_FindDemoClient(CServerMgr *pServerMgr, D_WORD demoID);

// s_client.cpp. Client 0x4440a0, server 0x1001bfc2.
void sm_KickClient(CServerMgr *pServerMgr, Client *pClient);


// ------------------------------------------------------------------ //
// Defines.
// ------------------------------------------------------------------ //

// The demo fields of CServerMgr (+0x808..+0x814). servermgr.h gives
// them as DStream* and DDWORD; the retail code uses them as a FILE*
// (fwrite, fclose) and as byte pointers (dalloc, dfree, memcpy). To the
// header at integration: FILE *m_pDemoStream; DBYTE *m_Unknown_0x80c,
// *m_Unknown_0x810, *m_Unknown_0x814.
#define DEMO_FP(pMgr)		(*(FILE**)&(pMgr)->m_pDemoStream)
#define DEMO_DATA(pMgr)		(*(DBYTE**)&(pMgr)->m_Unknown_0x80c)
#define DEMO_POS(pMgr)		(*(DBYTE**)&(pMgr)->m_Unknown_0x810)
#define DEMO_LIMIT(pMgr)		(*(DBYTE**)&(pMgr)->m_Unknown_0x814)

#define DEMO_NEWCLIENT		0
#define DEMO_REMOVECLIENT	1
#define DEMO_FRAME			2
#define DEMO_PACKET			3
#define DEMO_END			4

// The longest record that the playback reads.
#define DEMO_MAXRECORDLEN	8

// The longest world name of a demo file.
#define DEMO_MAXWORLDNAME	250

// CServerMgr::m_InternalFlags.
#define SIFLAG_PLAYINGDEMO	4
#define SIFLAG_TIMEDEMO		8

// Client::m_ClientFlags: a client of a demo that plays.
#define CFLAG_DEMOCLIENT	0x40

// The DoStartWorld flags of a demo.
#define DEMO_STARTWORLDFLAGS	3


// ------------------------------------------------------------------ //
// Structures.
// ------------------------------------------------------------------ //

// The data of a record as the record and the playback keep it: an ID
// (a client ID or a number of updates) and a packet. 8 bytes, the
// longest record that the playback reads (DEMO_MAXRECORDLEN). The
// CPacketRef in it is the proof: Client 0x44a3c0 and 0x44a770 have it
// next to the ID and release it.
struct DemoRecord
{
	D_WORD		m_ID;			// +0x00
	CPacketRef	m_cPacket;		// +0x04
};


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Reads from the demo that plays. Returns 1 at the end of the data.
// Server 0x1001f72c, Client 0x44a250.
int sm_ReadDemoData(CServerMgr *pServerMgr, void *pData, int len)
{
#ifdef LITHTECH_MODERN
	if (len < 0 || DEMO_LIMIT(pServerMgr) - DEMO_POS(pServerMgr) < len)	// M-B54
		return 1;
#else
	if (DEMO_LIMIT(pServerMgr) - DEMO_POS(pServerMgr) < len)
		return 1;
#endif

	memcpy(pData, DEMO_POS(pServerMgr), len);
	DEMO_POS(pServerMgr) += len;
	return 0;
}


// Writes a record to the demo that is recorded. Server 0x1001f766,
// Client 0x44a2a0.
DRESULT sm_WriteDemoRecord(CServerMgr *pServerMgr, DBYTE type, void *pData, D_WORD len)
{
	if (DEMO_FP(pServerMgr))
	{
		fwrite(&type, 1, 1, DEMO_FP(pServerMgr));
		fwrite(&len, 2, 1, DEMO_FP(pServerMgr));
		fwrite(pData, len, 1, DEMO_FP(pServerMgr));
	}

	return DE_OK;
}


// Stops the record. Server 0x1001f7b5, Client 0x44a300.
DRESULT sm_DemoEndWorld1(CServerMgr *pServerMgr)
{
	if (DEMO_FP(pServerMgr))
	{
		sm_WriteDemoRecord(pServerMgr, DEMO_END, DNULL, 0);
		fclose(DEMO_FP(pServerMgr));
		DEMO_FP(pServerMgr) = DNULL;
	}

	return DE_OK;
}


// Server 0x1001f7e8, Client 0x44a340.
DRESULT sm_DemoAddClient(CServerMgr *pServerMgr, Client *pClient)
{
	D_WORD data[1];

	if (DEMO_FP(pServerMgr))
	{
		data[0] = pClient->m_ClientID;
		sm_WriteDemoRecord(pServerMgr, DEMO_NEWCLIENT, data, sizeof(data));
	}

	return DE_OK;
}


// Server 0x1001f81a, Client 0x44a380.
DRESULT sm_DemoRemoveClient(CServerMgr *pServerMgr, Client *pClient)
{
	D_WORD data[1];

	if (DEMO_FP(pServerMgr))
	{
		data[0] = pClient->m_ClientID;
		sm_WriteDemoRecord(pServerMgr, DEMO_REMOVECLIENT, data, sizeof(data));
	}

	return DE_OK;
}


// Records a packet of a client. Server 0x1001f84c, Client 0x44a3c0.
DRESULT sm_DemoRecordPacket(CServerMgr *pServerMgr, Client *pClient, CPacket *pPacket)
{
	DemoRecord rec;

	if (DEMO_FP(pServerMgr))
	{
		rec.m_cPacket = packet_Get();
		rec.m_ID = pClient->m_ClientID;
		rec.m_cPacket->m_DataLen = pPacket->m_DataLen;
		memcpy(rec.m_cPacket->m_Data.GetArray(), pPacket->m_Data.GetArray(), pPacket->m_DataLen);

		// RETAIL BUG: this writes the 8 bytes of rec (the ID and a
		// pointer), not the data of the packet, with a length of
		// m_DataLen - 0x3f8 (a wrapped D_WORD for each normal packet,
		// thus it writes memory after rec). The playback
		// (sm_ReadDemoRecord) refuses a record that is longer than 8
		// bytes, thus a demo with packets cannot play.
#ifdef LITHTECH_MODERN
		// M-B54: no record. The playback does not accept it.
#else
		sm_WriteDemoRecord(pServerMgr, DEMO_PACKET, &rec, pPacket->m_DataLen - 0x3f8);
#endif
	}

	return DE_OK;
}


// Records the number of updates of a frame. Server 0x1001f8db,
// Client 0x44a490.
DRESULT sm_WriteDemoFrame(CServerMgr *pServerMgr, int nSteps)
{
	D_WORD data[1];

	if (DEMO_FP(pServerMgr))
	{
		data[0] = (D_WORD)nSteps;
		sm_WriteDemoRecord(pServerMgr, DEMO_FRAME, data, sizeof(data));
	}

	return DE_OK;
}


// Plays a demo file: reads all of it, then starts its world.
// Server 0x1001f907, Client 0x44a4c0.
DRESULT sm_PlayDemo(CServerMgr *pServerMgr, char *pFilename, BOOL bTimeDemo)
{
	FILE *fp;
	DDWORD fileSize;
	char worldName[256];
	int worldNameLen;

	pServerMgr->DoEndWorld(FALSE);

	fp = fopen(pFilename, "rb");
	if (!fp)
	{
		dsi_ConsolePrint("Couldn't load demo file: %s.", pFilename);
		return 1;
	}

	fseek(fp, 0, SEEK_END);
	fileSize = ftell(fp);
	fseek(fp, 0, SEEK_SET);

	DEMO_DATA(pServerMgr) = (DBYTE*)dalloc(fileSize);
	if (DEMO_DATA(pServerMgr))
	{
		DEMO_LIMIT(pServerMgr) = DEMO_DATA(pServerMgr) + fileSize;
		DEMO_POS(pServerMgr) = DEMO_DATA(pServerMgr);
		fread(DEMO_DATA(pServerMgr), fileSize, 1, fp);
	}

	fclose(fp);

	if (sm_ReadDemoData(pServerMgr, &worldNameLen, 4) != 0 ||
		worldNameLen > DEMO_MAXWORLDNAME ||
		sm_ReadDemoData(pServerMgr, worldName, worldNameLen) != 0)
	{
		dsi_ConsolePrint("%s is an invalid demo file.", pFilename);
		return 1;
	}

	worldName[worldNameLen] = 0;

	pServerMgr->m_Unknown_0x818 = time_GetTime();
	pServerMgr->m_InternalFlags |= SIFLAG_PLAYINGDEMO;
	pServerMgr->m_Unknown_0x21c = 0;
	if (bTimeDemo)
		pServerMgr->m_InternalFlags |= SIFLAG_TIMEDEMO;

	return pServerMgr->DoStartWorld(worldName, DEMO_STARTWORLDFLAGS, time_GetTime());
}


// Frees the demo that plays. Server 0x1001fa32, Client 0x44a610.
void sm_FreeDemoPlayback(CServerMgr *pServerMgr)
{
	pServerMgr->m_InternalFlags &= ~SIFLAG_PLAYINGDEMO;
	if (DEMO_DATA(pServerMgr))
	{
		dfree(DEMO_DATA(pServerMgr));
		DEMO_LIMIT(pServerMgr) = DNULL;
		DEMO_POS(pServerMgr) = DNULL;
		DEMO_DATA(pServerMgr) = DNULL;
	}
}


// The end of the playback: removes the clients of the demo.
// Server 0x1001fa6a, Client 0x44a660.
DRESULT sm_DemoEndWorld2(CServerMgr *pServerMgr)
{
	DLink *pCur, *pNext;
	Client *pClient;

	if (DEMO_DATA(pServerMgr))
		dsi_ConsolePrint("Played back in %.2f seconds.", time_GetTime() - pServerMgr->m_Unknown_0x818);

	pCur = pServerMgr->m_Clients.m_Head.m_pNext;
	while (pCur != &pServerMgr->m_Clients.m_Head)
	{
		pNext = pCur->m_pNext;

		pClient = (Client*)pCur->m_pData;
		if (pClient->m_ClientFlags & CFLAG_DEMOCLIENT)
			sm_KickClient(pServerMgr, pClient);

		pCur = pNext;
	}

	sm_FreeDemoPlayback(pServerMgr);
	return DE_OK;
}


// Reads one record of the demo that plays. On an error, the playback
// stops. Server 0x1001fad2, Client 0x44a6d0.
DRESULT sm_ReadDemoRecord(CServerMgr *pServerMgr, void *pData, DBYTE *pType, D_WORD *pLen)
{
	DBYTE type;
	D_WORD len;

#ifdef LITHTECH_MODERN
	// M-B54: a record is not longer than its ID. The rest of DemoRecord is
	// a pointer, which must not come from the file. Thus a packet record
	// is not valid (nothing can write a correct one).
	if (sm_ReadDemoData(pServerMgr, &type, 1) == 0 &&
		sm_ReadDemoData(pServerMgr, &len, 2) == 0 &&
		len <= sizeof(D_WORD) &&
		type != DEMO_PACKET &&
#else
	if (sm_ReadDemoData(pServerMgr, &type, 1) == 0 &&
		sm_ReadDemoData(pServerMgr, &len, 2) == 0 &&
		len <= DEMO_MAXRECORDLEN &&
#endif
		type <= DEMO_END &&
		(DDWORD)(DEMO_LIMIT(pServerMgr) - DEMO_POS(pServerMgr)) >= len &&
		sm_ReadDemoData(pServerMgr, pData, len) == 0)
	{
		*pType = type;
		*pLen = len;
		return DE_OK;
	}

	sm_FreeDemoPlayback(pServerMgr);
	return 1;
}


// Plays the records of the demo up to the next frame record. *pSteps
// gets the number of updates of the frame. Returns 2 at the end of the
// demo. Server 0x1001fb55, Client 0x44a770.
// NEAR: server: the registers of dResult/pClient and of the zero
// constant are exchanged (ebx/edi). Client: in DEMO_FRAME the load of
// rec.m_ID and of pSteps use other registers.
DRESULT sm_ReadDemoFrame(CServerMgr *pServerMgr, int *pSteps)
{
	DemoRecord rec;
	DBYTE type;
	D_WORD len;
	DRESULT dResult;
	Client *pClient;
	ServerPacketHandler fn;

	*pSteps = 0;

	if (!DEMO_DATA(pServerMgr))
		return DE_OK;

	for (;;)
	{
		dResult = sm_ReadDemoRecord(pServerMgr, &rec, &type, &len);
		if (dResult != DE_OK)
			return dResult;

		switch (type)
		{
			case DEMO_NEWCLIENT:
			{
				pClient = sm_OnNewConnection(pServerMgr, DNULL, FALSE);
				pClient->m_Unknown_0x2ae = rec.m_ID;
				pClient->m_ClientFlags |= CFLAG_DEMOCLIENT;
			}
			break;

			case DEMO_REMOVECLIENT:
			{
#ifdef LITHTECH_MODERN
				// M-B54: an ID that is not a client of the demo.
				pClient = sm_FindDemoClient(pServerMgr, rec.m_ID);
				if (pClient && (pClient->m_ClientFlags & CFLAG_DEMOCLIENT))
					sm_KickClient(pServerMgr, pClient);
#else
				sm_KickClient(pServerMgr, sm_FindDemoClient(pServerMgr, rec.m_ID));
#endif
			}
			break;

			case DEMO_FRAME:
			{
				*pSteps = rec.m_ID;
				return DE_OK;
			}

			case DEMO_PACKET:
			{
				// RETAIL BUG: the packet pointer of rec is the 4 bytes of
				// the file after the ID (see sm_DemoRecordPacket), not a
				// packet. The CPacketRef also releases it.
				pClient = sm_FindDemoClient(pServerMgr, rec.m_ID);
				if (pClient)
				{
					rec.m_cPacket->m_pSender = DNULL;
					rec.m_cPacket->m_Pos = 1;

					fn = g_ServerHandlers[rec.m_cPacket->m_Data.GetArray()[0] & PACKETID_MASK];
					if (fn)
						fn(pServerMgr, rec.m_cPacket, pClient);
				}
			}
			break;

			case DEMO_END:
			{
				sm_DemoEndWorld2(pServerMgr);
				return 2;
			}
		}
	}
}
