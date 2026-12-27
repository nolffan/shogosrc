// s_client.cpp -- package P8 (src/engine/SPLIT.md).
// Client.exe 0x442b20..0x44652c; server.dll 0x1001b266..0x1001d39b.
//------------------------------------------------------------------
//
//	FILE	  : s_client.cpp
//
//	PURPOSE	  : The server's clients: a new connection, the steps
//              that put a client in the world, the attachments of
//              clients, and the update packets that the server sends
//              to each client in the world.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (server/src/s_client.cpp). The code is older than
//              3.x: one update has a guaranteed packet and an
//              unguaranteed packet.
//
//              The file boundaries (not the ones of SPLIT.md):
//              server.dll 0x1001b20c..0x1001b266 is the CRateTracker
//              code of netmgr.h (an earlier file). Client 0x442b00 is
//              render.cpp code (it uses render.cpp's global 0x48c1e4).
//              sm_GetClientFileIDInfo (server 0x1001d2ec) and the
//              struct bank copy (server 0x1001d361) are the last code
//              of this file in server.dll; s_concommand.cpp starts at
//              0x1001d39b.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "s_client.h"
#include "de_objects.h"
#include "de_world.h"
#include "packet.h"
#include "packetdefs.h"
#include "dhashtable.h"
#include "soundtrack.h"
#include "counter.h"
#include "visit_pvs.h"
#include "ftserv.h"
#include "model.h"
#ifdef LT_CLIENT_BUILD
	#include "clientshell.h"	// g_pServerMainWorld.
#endif


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// CServerMgr::m_InternalFlags (servermgr.cpp's SIF_LOCALCLIENT).
#ifndef SIF_LOCALCLIENT
	#define SIF_LOCALCLIENT		(1<<1)
#endif

// CServerMgr::m_State (servermgr.cpp).
#ifndef SERV_RUNNINGWORLD
	#define SERV_RUNNINGWORLD	0
#endif

// LTObject::m_InternalFlags: the object of a ClientRef (3.x name).
#ifndef IFLAG_HASCLIENTREF
	#define IFLAG_HASCLIENTREF	(1<<7)
#endif

// LTObject::m_InternalFlags: the object is a sky object
// (serverde_impl.cpp's define).
#ifndef IFLAG_INSKY
	#define IFLAG_INSKY			(1<<8)
#endif

// The engine variables (dsys_interface.cpp; the 3.x names).
extern long	g_CV_STracePackets;		// Client 0x48b1c8, server 0x1004ddcc "STracePackets"
extern long	g_CV_DelimitPackets;	// Client 0x48271c, server 0x10046c1c "DelimitPackets"
extern long	g_CV_MeasurePackets;	// Client 0x48b1cc, server 0x1004ddd0 "MeasurePackets"
extern long	g_CV_SCompressPackets;	// Client 0x482724, server 0x10046c24 "SCompressPackets"
extern long	g_CV_SendBandwidth;		// Client 0x48b1dc, server 0x1004dde0 "SendBandwidth"
extern long	g_CV_ConnTroubleCount;	// Client 0x482730, server 0x10046c30 "ConnTroubleCount"
extern long	g_bForceRemote;			// Client 0x48b218, server 0x1004de1c "ForceRemote"

// The server shell's ServerShellDE (classmgr.h: m_ClassMgr.m_pServerShell).
#define SERVERSHELL(pServerMgr)		((pServerMgr)->m_ClassMgr.m_pServerShell)

// s_net.cpp: sends a packet to one client (names ours). packetID is a
// DBYTE: the function reads one byte (server 0x1001de95), and
// sm_FlushUpdate pushes it with no extension (0x1001c5f1).
void	sm_SendToClient(CServerMgr *pServerMgr, Client *pClient, DBYTE packetID, CPacket *pPacket, DDWORD bGuaranteed, DDWORD flags);	// Client 0x447b40, server 0x1001de92

// s_net.cpp: writes the change information of an object (name ours).
BOOL	sm_WriteObjectChangeInfo(CServerMgr *pServerMgr, Client *pClient, LTObject *pObject, ObjInfo *pInfo, CPacket *pPacket);	// Client 0x446ca0, server 0x1001d9d3
// s_net.cpp: writes the change information of a sound track (name ours).
void	sm_WriteSoundTrackChangeInfo(CServerMgr *pServerMgr, CSoundTrack *pSoundTrack, ObjInfo *pInfo, Client *pClient, CPacket *pPacket);	// Client 0x447f10, server 0x1001e0fd
// s_net.cpp: writes a sound message (name ours).
void	sm_WriteSoundMessage(CServerMgr *pServerMgr, SMessage *pMsg, Client *pClient, CPacket *pPacket);	// Client 0x4484f0, server 0x1001e3ae

// s_object.cpp.
DDWORD		sm_GetNewObjectChangeFlags(CServerMgr *pServerMgr, LTObject *pObject);	// Client 0x449410, server 0x1001eb53
LTObject*	sm_FindObject(CServerMgr *pServerMgr, D_WORD objectID);					// Client 0x449f00, server 0x1001f4bf
LTRecord*	sm_FindRecord(CServerMgr *pServerMgr, D_WORD objectID);					// Client 0x449f30, server 0x1001f4e6 (name ours)

// server_demo.cpp (names ours).
DRESULT	sm_DemoAddClient(CServerMgr *pServerMgr, Client *pClient);			// Client 0x44a340, server 0x1001f7e8
DRESULT	sm_DemoRemoveClient(CServerMgr *pServerMgr, Client *pClient);		// Client 0x44a380, server 0x1001f81a

// server_filemgr.cpp (the 3.x names).
DStream*	sfm_OpenFile(ServerFileMgr *pMgr, char *pFilename);				// Client 0x44b0f0, server 0x10020310
void		sfm_CloseFile(ServerFileMgr *pMgr, DStream *pStream);			// Client 0x44b1b0, server 0x100203ac

// filetransfer.cpp: the file transfer server: ftserv.h.

// stringmgr.cpp's range: a DStream on a file (the 3.x name).
DStream*	streamsim_Open(char *pFilename, char *pMode);		// Client 0x460500, server 0x10029015

// netmgr.cpp: CBaseConn::IsAckTimedOut (netmgr.h), Client 0x43c0a0,
// server 0x100183ca.

// intcompress.cpp: the compressed position and rotation (s_net.cpp's
// declarations; the Y rotation name is ours, after ic_ReadYRotation).
void	ic_WriteCompPosition(CPacket *pPacket, DVector *pPos, MainWorld *pWorld);	// server 0x1000fd4d
void	ic_WriteCompRotation(CPacket *pPacket, DRotation *pRot);			// server 0x10010095
void	ic_WriteYRotation(CPacket *pPacket, DRotation *pRot);				// server 0x1001039f

// model.cpp: the animations of a model: model.h.

// The packet measure and the packet compression (names ours; the
// code before netmgr.h's CRateTracker, server 0x1001affc..0x1001b20c).
class CPacketMeasure
{
public:
					CPacketMeasure(char *pFilename);		// Client 0x440200, server 0x1001affc
					~CPacketMeasure();						// Client 0x4402a0, server 0x1001b00b
	void			MeasurePacket(CPacket *pPacket);		// Client 0x440220, server 0x1001b020
	void			Init();									// Client 0x440270, server 0x1001b056
	void			Save();									// Client 0x4402c0, server 0x1001b078

	void			*m_pTable;		// +0x00
	char			*m_pFilename;	// +0x04
};
BOOL	ct_CompressPacket(CCompressTable *pTable, CPacket *pPacket);	// Client 0x440300, server 0x1001b0a8

// servermgr.cpp: the leaf of a point and the visit of the PVS (P10's
// declarations).
Leaf*	FindLeaf(Node *pRoot, DVector *pPos);	// this file
DRESULT	sm_IterateVisList(CServerMgr *pServerMgr, VisitPVSRequest *pRequest);	// Client 0x454fb0, server 0x1002820b
// VisitPVSRequest: visit_pvs.h.

// A portal of the world (servermgr.cpp's declaration).
struct WorldPortal
{
	char		*m_pName;			// +0x00
	D_WORD		m_Unknown_0x4;		// +0x04
	D_WORD		m_Flags;			// +0x06
	D_WORD		m_Index;			// +0x08
	D_WORD		m_Unknown_0xa;		// +0x0a
	DVector		m_Unknown_0xc[2];	// +0x0c
};

// A file the client knows (3.x name; 0xa bytes: the bank at
// CServerMgr::m_FileIDInfoBank).
struct FileIDInfo
{
	DBYTE		m_ChangeFlags;		// +0x00 7 at the start (server 0x1001d33d)
	DBYTE		m_Unknown_0x1[9];	// +0x01 not known
};


// ------------------------------------------------------------------ //
// The update of one client.
// ------------------------------------------------------------------ //

// What sm_UpdateClientInWorld gives to its helpers (3.x name). The
// constructor (server 0x1001d131) and the destructor (server
// 0x1001d145) are the compiler's.
struct UpdateInfo
{
	CServerMgr		*m_pServerMgr;		// +0x00
	Client			*m_pClient;			// +0x04
	CPacketRef		m_pGPacket;			// +0x08 the guaranteed update (SMSG_UPDATE)
	CPacketRef		m_pUPacket;			// +0x0c the unguaranteed update (SMSG_UNGUARANTEEDUPDATE)
	CPacketRef		m_pPackets[2];		// +0x10 [0] = m_pUPacket, [1] = m_pGPacket
	DDWORD			m_nPacketsSent;		// +0x18 (server 0x1001c613)
	CPacketMeasure	*m_pMeasures[2];	// +0x1c [0] guaranteed, [1] unguaranteed
};


// The list of object IDs that the current update sends (server
// 0x1004e094, Client 0x48c1fc).
SentList *g_pCurSentList;


// ------------------------------------------------------------------ //
// Putting a client in the world.
// ------------------------------------------------------------------ //

// Server 0x1001b266, Client 0x442b20.
DRESULT sm_UpdatePuttingInWorld(CServerMgr *pServerMgr, Client *pClient);
// Server 0x1001b4e9, Client 0x442e90.
void sm_TellClientAboutGlobalLights(CServerMgr *pServerMgr, Client *pClient);
// Server 0x1001b5b4, Client 0x4430b0.
DRESULT sm_TellClientToPreloadStuff(CServerMgr *pServerMgr, Client *pClient);
// Server 0x1001bc75, Client 0x443a90.
void sm_SendCompressionTables(CServerMgr *pServerMgr, Client *pClient);
// Server 0x1001d17e, Client 0x446000.
Client* sm_FindClient(CServerMgr *pServerMgr, CBaseConn *connID);
// Server 0x1001d1fe, Client 0x4460a0.
void sm_TellClientAboutSky(CServerMgr *pServerMgr, Client *pClient);


// Server 0x1001b266, Client 0x442b20.
DRESULT sm_UpdatePuttingInWorld(CServerMgr *pServerMgr, Client *pClient)
{
	CPacketRef packet;
	WorldBsp *pWorldBsp;
	DDWORD i;
	LPBASECLASS pObject;
	DLink *pCur, *pListHead;
	ClientRef *pRef;
	LTObject *pObj;
	CSoundTrack *pSoundTrack;
	ObjInfo *pInfo;

	if (pClient->m_PuttingIntoWorldStage == PUTTINGINTOWORLD_LOADEDWORLD ||
		(pClient->m_ClientFlags & CFLAG_LOCAL))
	{
		packet = packet_Get();

		// Tell them the portal states.
		if (pServerMgr->m_pWorldData)
		{
			pWorldBsp = pServerMgr->m_pWorldData->m_pWorldBsp;
			for (i=0; i < pWorldBsp->m_nUnknown_0x60; i++)
			{
				if (((WorldPortal*)pWorldBsp->m_Unknown_0x5c)[i].m_Flags)
				{
					packet->Reset();
					packet->WriteType((D_WORD)i);
					packet->WriteType((DBYTE)((WorldPortal*)pWorldBsp->m_Unknown_0x5c)[i].m_Flags);
					sm_SendToClient(pServerMgr, pClient, SMSG_PORTALFLAGS, packet, FALSE, MESSAGE_GUARANTEED);
				}
			}
		}

		sm_TellClientToPreloadStuff(pServerMgr, pClient);
		sm_TellClientAboutGlobalLights(pServerMgr, pClient);
		sm_TellClientAboutSky(pServerMgr, pClient);

		pClient->m_PuttingIntoWorldStage = PUTTINGINTOWORLD_PRELOADING;
	}

	if (pClient->m_PuttingIntoWorldStage == PUTTINGINTOWORLD_PRELOADED ||
		(pClient->m_ClientFlags & CFLAG_LOCAL))
	{
		packet = packet_Get();

		// Call OnClientEnterWorld and set up the client's object.
		pObject = SERVERSHELL(pServerMgr)->OnClientEnterWorld(SERVERSHELL(pServerMgr),
			(HCLIENT)pClient, pClient->m_pClientData, pClient->m_ClientDataLen);
		if (!pObject)
		{
			dsi_PrintToConsole("Error: ServerShell::OnClientEnterWorld returned NULL!");
			return DE_ERROR;
		}

		pClient->m_pObject = (LTObject*)pObject->m_hObject;
		pClient->m_pObject->sd->m_pClient = pClient;

		// If they used a ClientRef's object, remove the ClientRef.
		pListHead = &pServerMgr->m_ClientReferences.m_Head;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			pRef = (ClientRef*)pCur->m_pData;
			if (pRef->m_ObjectID == pClient->m_pObject->m_ObjectID)
			{
				pClient->m_pObject->m_InternalFlags &= ~IFLAG_HASCLIENTREF;
				dl_RemoveAt(&pServerMgr->m_ClientReferences, &pRef->m_Link);
				dfree(pRef);
				break;
			}
		}

		// Tell this client to use the object ID if it doesn't have an
		// attachment parent.
		if (!pClient->m_pAttachmentParent)
		{
			packet->Reset();
			packet->WriteType((D_WORD)pClient->m_pObject->m_ObjectID);
			sm_SendToClient(pServerMgr, pClient, SMSG_CLIENTOBJECTID, packet, TRUE, MESSAGE_GUARANTEED);
		}

		// Reset their sent lists.
		pClient->m_SentLists[0].m_nObjectIDs = pClient->m_SentLists[1].m_nObjectIDs = 0;

		// Mark all the objects as new.
		pListHead = &pServerMgr->m_Objects.m_Head;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			pObj = (LTObject*)pCur->m_pData;
			pInfo = &pClient->m_ObjInfos[pObj->m_ObjectID];
			pInfo->m_ChangeFlags = (D_WORD)sm_GetNewObjectChangeFlags(pServerMgr, pObj);
		}

		// Mark all the sound tracks as new.
		for (pCur=pServerMgr->m_SoundTrackList.m_Head.m_pNext; pCur != &pServerMgr->m_SoundTrackList.m_Head; pCur=pCur->m_pNext)
		{
			pSoundTrack = (CSoundTrack*)pCur->m_pData;
			pInfo = &pClient->m_ObjInfos[(DDWORD)pSoundTrack->m_pIDLink->m_pData];
			pInfo->m_ChangeFlags = 3;
			pInfo->m_nSoundFlags = 0;
		}

		pClient->m_State = CLIENT_INWORLD;
	}

	return DE_OK;
}


// Tells the client about the fog lights (name ours; SMSG_UNKNOWN20:
// the position and the radius). Server 0x1001b4e9, Client 0x442e90.
// Client: two of the four writes call WriteType<float> (0x4463c0) and
// two are expanded (the inline order, packet.h).
void sm_TellClientAboutGlobalLights(CServerMgr *pServerMgr, Client *pClient)
{
	CPacketRef packet;
	DLink *pCur, *pListHead;
	DynamicLight *pLight;

	packet = packet_Get();

	pListHead = &pServerMgr->m_ObjectMgr.m_ObjectLists[OT_LIGHT].m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pLight = (DynamicLight*)pCur->m_pData;
		if (pLight->m_Flags & FLAG_FOGLIGHT)
		{
			packet->Reset();
			packet->WriteType(pLight->m_Pos.x);
			packet->WriteType(pLight->m_Pos.y);
			packet->WriteType(pLight->m_Pos.z);
			packet->WriteType(pLight->m_LightRadius);
			sm_SendToClient(pServerMgr, pClient, SMSG_UNKNOWN20, packet, FALSE, MESSAGE_GUARANTEED);
		}
	}
}


// The preload list types (3.x names).
#define PRELOADTYPE_START		0
#define PRELOADTYPE_END			1
#define PRELOADTYPE_MODEL		2
#define PRELOADTYPE_SPRITE		3
#define PRELOADTYPE_TEXTURE		4
#define PRELOADTYPE_SOUND		5

// The cache list (CServerMgr::m_CacheList; 3.x name). 4 bytes.
struct CachedFile
{
	D_WORD		m_FileType;			// +0x00 FT_
	D_WORD		m_FileID;			// +0x02
};

// The file types of the cache list (3.x values).
#define FT_MODEL	0
#define FT_SPRITE	1
#define FT_TEXTURE	2
#define FT_SOUND	3

// A model of the model list (CServerMgr::m_hUnknownTable; the file
// ID is at +0x40).
struct ServerModel
{
	DBYTE		m_Unknown_0x0[0x40];
	D_WORD		m_FileID;			// +0x40 (server 0x1001b64a)
};

// A sound data (CServerMgr::m_SoundDataList; name ours).
struct SoundDataInfo
{
	DBYTE		m_Unknown_0x0[0xc];
	UsedFile	*m_pFile;			// +0x0c (server 0x1001b812)
	DBYTE		m_Unknown_0x10[4];
	DDWORD		m_Flags;			// +0x14 bit 0: touched (server 0x1001b80d)
};


// Goes through the current level and tells the client about everything
// it should preload. Server 0x1001b5b4, Client 0x4430b0.
// Client: some GetSpaceLeft (0x4434d0) and WriteType sites are calls,
// the others are expanded (the inline order, packet.h).
DRESULT sm_TellClientToPreloadStuff(CServerMgr *pServerMgr, Client *pClient)
{
	CPacketRef packet;
	HHashIterator *hIterator;
	HHashElement *hElement;
	ServerModel *pModel;
	DDWORD i;
	DLink *pCur;
	SoundDataInfo *pSoundData;

	if (!pServerMgr->m_pWorldData)
		return DE_OK;

	packet = packet_Get();

	packet->WriteType((DBYTE)PRELOADTYPE_START);
	sm_SendToClient(pServerMgr, pClient, SMSG_PRELOADLIST, packet, FALSE, MESSAGE_GUARANTEED);

	// The models.
	packet->Reset();
	packet->WriteType((DBYTE)PRELOADTYPE_MODEL);
	hIterator = hs_GetFirstElement(pServerMgr->m_hUnknownTable);
	while (hIterator)
	{
		hElement = hs_GetNextElement(hIterator);
		pModel = (ServerModel*)hs_GetElementUserData(hElement);
		packet->WriteType((D_WORD)pModel->m_FileID);

		if (packet->GetSpaceLeft() < 50)
		{
			sm_SendToClient(pServerMgr, pClient, SMSG_PRELOADLIST, packet, FALSE, MESSAGE_GUARANTEED);
			packet->Reset();
			packet->WriteType((DBYTE)PRELOADTYPE_MODEL);
		}
	}
	sm_SendToClient(pServerMgr, pClient, SMSG_PRELOADLIST, packet, FALSE, MESSAGE_GUARANTEED);

	// The textures.
	packet->Reset();
	packet->WriteType((DBYTE)PRELOADTYPE_TEXTURE);
	for (i=0; i < pServerMgr->m_CacheListSize; i++)
	{
		if (((CachedFile*)pServerMgr->m_CacheList)[i].m_FileType == FT_SPRITE)
		{
			packet->WriteType((D_WORD)((CachedFile*)pServerMgr->m_CacheList)[i].m_FileID);

			if (packet->GetSpaceLeft() < 50)
			{
				sm_SendToClient(pServerMgr, pClient, SMSG_PRELOADLIST, packet, FALSE, MESSAGE_GUARANTEED);
				packet->Reset();
				packet->WriteType((DBYTE)PRELOADTYPE_TEXTURE);
			}
		}
	}
	sm_SendToClient(pServerMgr, pClient, SMSG_PRELOADLIST, packet, FALSE, MESSAGE_GUARANTEED);

	// The sprites.
	packet->Reset();
	packet->WriteType((DBYTE)PRELOADTYPE_SPRITE);
	for (i=0; i < pServerMgr->m_CacheListSize; i++)
	{
		if (((CachedFile*)pServerMgr->m_CacheList)[i].m_FileType == FT_TEXTURE)
		{
			packet->WriteType((D_WORD)((CachedFile*)pServerMgr->m_CacheList)[i].m_FileID);

			if (packet->GetSpaceLeft() < 50)
			{
				sm_SendToClient(pServerMgr, pClient, SMSG_PRELOADLIST, packet, FALSE, MESSAGE_GUARANTEED);
				packet->Reset();
				packet->WriteType((DBYTE)PRELOADTYPE_SPRITE);
			}
		}
	}
	sm_SendToClient(pServerMgr, pClient, SMSG_PRELOADLIST, packet, FALSE, MESSAGE_GUARANTEED);

	// The sounds.
	packet->Reset();
	packet->WriteType((DBYTE)PRELOADTYPE_SOUND);
	pCur = pServerMgr->m_SoundDataList.m_Head.m_pNext;
	while (pCur != &pServerMgr->m_SoundDataList.m_Head)
	{
		pSoundData = (SoundDataInfo*)pCur->m_pData;
		pCur = pCur->m_pNext;

		if (!pSoundData)
			continue;

		if ((pSoundData->m_Flags & 1) && pSoundData->m_pFile)
			packet->WriteType((D_WORD)pSoundData->m_pFile->m_FileID);

		if (packet->GetSpaceLeft() < 50)
		{
			sm_SendToClient(pServerMgr, pClient, SMSG_PRELOADLIST, packet, FALSE, MESSAGE_GUARANTEED);
			packet->Reset();
			packet->WriteType((DBYTE)PRELOADTYPE_SOUND);
		}
	}
	sm_SendToClient(pServerMgr, pClient, SMSG_PRELOADLIST, packet, FALSE, MESSAGE_GUARANTEED);

	// Mark the end and send away.
	packet->Reset();
	packet->WriteType((DBYTE)PRELOADTYPE_END);
	sm_SendToClient(pServerMgr, pClient, SMSG_PRELOADLIST, packet, FALSE, MESSAGE_GUARANTEED);

	return DE_OK;
}


// ------------------------------------------------------------------ //
// New connections.
// ------------------------------------------------------------------ //

DStream* sm_FTOpenFn(FTServ *hServ, char *pFilename);
void sm_FTCloseFn(FTServ *hServ, DStream *pStream);
static int sm_FTCantOpenFileFn(FTServ *hServ, char *pFilename);


// A new client. Server 0x1001b8b3, Client 0x4434f0.
Client* sm_OnNewConnection(CServerMgr *pServerMgr, CBaseConn *connID, int bIsLocal)
{
	CPacketRef packet;
	Client *pClient;
	DDWORD i;
	int j;
	DDWORD flags;
	ClientPacketSlot *pSlot;
	FTSInitStruct initStruct;
	D_WORD testID;
	BOOL bUnique;
	DLink *pCur, *pListHead;
	HHashIterator *hIterator;
	HHashElement *hElement;
	UsedFile *pUsedFile;

	packet = packet_Get();

	// Clear the local flag if remote is forced.
	if (g_bForceRemote)
		bIsLocal = FALSE;

	pClient = new Client;
	memset(pClient, 0, sizeof(Client));

	if (bIsLocal)
	{
		pClient->m_ClientFlags |= CFLAG_LOCAL;
		pServerMgr->m_InternalFlags |= SIF_LOCALCLIENT;
	}

	pClient->m_UpdateTimer.SetUpdateRate(10.0f);
	pClient->m_ClientFlags |= CFLAG_SENDCOBJROTATION;
	pClient->m_State = CLIENT_WAITINGTOENTERWORLD;
	pClient->m_pName = (char*)dalloc(1);
	pClient->m_pName[0] = 0;
	pClient->m_AttachmentLink.m_pData = pClient;
	dl_TieOff(&pClient->m_Attachments);
	dl_InitList(&pClient->m_Messages);

	// The packet slots: the guaranteed ones are the second pair.
	for (j=0; j < 2; j++)
	{
		for (i=0; i < 2; i++)
		{
			pSlot = &pClient->m_PacketSlots[j][i];
			pSlot->m_pPacket = packet_Get();
			pSlot->m_Flags = (j == 1) ? MESSAGE_GUARANTEED : 0;
			pSlot->m_Time = (i == 0) ? 5.0f : 15.0f;
		}
	}

	// Set up their file transfer.
	flags = 0;
	if (bIsLocal)
		flags |= FTSFLAG_LOCAL;

	initStruct.m_OpenFn = sm_FTOpenFn;
	initStruct.m_CloseFn = sm_FTCloseFn;
	initStruct.m_CantOpenFileFn = sm_FTCantOpenFileFn;
	initStruct.m_pNetMgr = &pServerMgr->m_NetMgr;
	initStruct.m_ConnID = connID;
	pClient->m_hFTServ = fts_Init(&initStruct, flags);
	fts_SetUserData((FTServ*)pClient->m_hFTServ, pServerMgr);

	// Add us to the list of clients.
	dl_AddHead(&pServerMgr->m_Clients, &pClient->m_Link, pClient);

	pClient->m_ObjInfos = (ObjInfo*)dalloc(sizeof(ObjInfo) * pServerMgr->m_nObjInfos);
	memset(pClient->m_ObjInfos, 0, sizeof(ObjInfo) * pServerMgr->m_nObjInfos);

	pClient->m_ConnectionID = connID;
	pClient->m_pObject = DNULL;
	pClient->m_Unknown_0x2ae = 0xFFFF;
	pClient->m_Unknown_0x24 = 35.0f;

	// Find a free ID. The client is in the list already with the ID 0,
	// so the first ID is 1.
	pClient->m_ClientID = 0;
	for (testID=0; testID < 30000; testID++)
	{
		bUnique = TRUE;

		pListHead = &pServerMgr->m_Clients.m_Head;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			if (((Client*)pCur->m_pData)->m_ClientID == testID)
			{
				bUnique = FALSE;
				break;
			}
		}

		if (bUnique)
			break;
	}
	pClient->m_ClientID = testID;

	pClient->m_hFileIDTable = hs_CreateHashTable(500, HASH_2BYTENUMBER);

	dsi_PrintToConsole("New client, id %d, for a total of %d.", pClient->m_ClientID, pServerMgr->m_Clients.m_nElements);

	// Tell the server shell they're in.
	SERVERSHELL(pServerMgr)->OnAddClient(SERVERSHELL(pServerMgr), (HCLIENT)pClient);

	// MUST BE FIRST. Send them the protocol version.
	packet->Reset();
	packet->WriteType((DDWORD)5);
	sm_SendToClient(pServerMgr, pClient, SMSG_NETPROTOCOLVERSION, packet, FALSE, MESSAGE_GUARANTEED);

	// Send them their ID.
	packet->Reset();
	packet->WriteType((D_WORD)pClient->m_ClientID);
	packet->WriteType((DBYTE)bIsLocal);
	sm_SendToClient(pServerMgr, pClient, SMSG_YOURID, packet, FALSE, MESSAGE_GUARANTEED);

	// Tell the file transfer about the files.
	hIterator = hs_GetFirstElement(pServerMgr->m_FileMgr.m_hFileTable);
	while (hIterator)
	{
		hElement = hs_GetNextElement(hIterator);
		pUsedFile = (UsedFile*)hs_GetElementUserData(hElement);

		fts_AddFile((FTServ*)pClient->m_hFTServ, pUsedFile->GetFilename(),
			pUsedFile->m_FileSize, pUsedFile->m_FileID, (short)(pUsedFile->m_Flags | 2));
	}
	fts_FlushAddedFiles((FTServ*)pClient->m_hFTServ);

	sm_SendCompressionTables(pServerMgr, pClient);

	// A local client uses the models of the server. In server.dll the
	// walk does nothing.
	if (pClient->m_ClientFlags & CFLAG_LOCAL)
	{
		hIterator = hs_GetFirstElement(pServerMgr->m_hUnknownTable);
		while (hIterator)
		{
			hElement = hs_GetNextElement(hIterator);
#ifdef LT_CLIENT_BUILD
			clienthack_InheritModel((Model*)hs_GetElementUserData(hElement));
#else
			hs_GetElementUserData(hElement);
#endif
		}
	}

	// Now set them up to try to get into the world.
	sm_SetClientState(pServerMgr, pClient, CLIENT_WAITINGTOENTERWORLD);

	sm_DemoAddClient(pServerMgr, pClient);
	return pClient;
}


// The file transfer callbacks (the 3.x names). Server 0x1001bc39,
// Client 0x443a40.
DStream* sm_FTOpenFn(FTServ *hServ, char *pFilename)
{
	CServerMgr *pServerMgr;

	pServerMgr = (CServerMgr*)fts_GetUserData(hServ);
	return sfm_OpenFile(&pServerMgr->m_FileMgr, pFilename);
}

// Server 0x1001bc55, Client 0x443a60.
void sm_FTCloseFn(FTServ *hServ, DStream *pStream)
{
	CServerMgr *pServerMgr;

	pServerMgr = (CServerMgr*)fts_GetUserData(hServ);
	sfm_CloseFile(&pServerMgr->m_FileMgr, pStream);
}

// Server 0x1001bc71, Client 0x443a80. It is static: both binaries
// keep this copy. The linker folds a static function only with other
// static functions, thus it is not one of the external `return 1`
// functions (Client 0x402940, server 0x10028b14).
static int sm_FTCantOpenFileFn(FTServ *hServ, char *pFilename)
{
	return 1;
}


// Sends the packet compression tables to the client in pieces of 0x300
// bytes (name ours). Server 0x1001bc75, Client 0x443a90.
void sm_SendCompressionTables(CServerMgr *pServerMgr, Client *pClient)
{
	CPacketRef packet;
	DDWORD i, j, len, pos, size, nPackets;
	DStream *pStream;
	char buf[0x300];

	packet = packet_Get();

	for (i=0; i < 2; i++)
	{
		if (!pServerMgr->m_pCompressTables[i])
			continue;

		pStream = pServerMgr->m_pCompressStreams[i];
		if (!pStream)
			continue;

		packet->Reset();
		packet->WriteType((DBYTE)0);
		packet->WriteType((DBYTE)i);
		sm_SendToClient(pServerMgr, pClient, SMSG_CTABLE, packet, FALSE, MESSAGE_GUARANTEED);

		pStream->GetLen(&len);
		pos = 0;
		nPackets = (len / 0x300) + 1;
		pStream->SeekTo(0);

		for (j=0; j < nPackets; j++)
		{
			size = len - pos;
			if (size > 0x300)
				size = 0x300;

			pStream->Read(buf, size);

			packet->Reset();
			packet->WriteType((DBYTE)1);
			packet->WriteType((DBYTE)i);
			packet->WriteRaw(buf, (D_WORD)size);
			sm_SendToClient(pServerMgr, pClient, SMSG_CTABLE, packet, FALSE, MESSAGE_GUARANTEED);

			pos += size;
		}

		packet->Reset();
		packet->WriteType((DBYTE)2);
		packet->WriteType((DBYTE)i);
		sm_SendToClient(pServerMgr, pClient, SMSG_CTABLE, packet, FALSE, MESSAGE_GUARANTEED);
	}
}


// A broken connection (the 3.x name). Server 0x1001be23, Client 0x443d70.
void sm_KickClient(CServerMgr *pServerMgr, Client *pClient);
void sm_OnBrokenConnection(CServerMgr *pServerMgr, CBaseConn *connID)
{
	Client *pClient;

	pClient = sm_FindClient(pServerMgr, connID);
	if (pClient)
		sm_KickClient(pServerMgr, pClient);
}


// ------------------------------------------------------------------ //
// Attachments.
// ------------------------------------------------------------------ //

// Server 0x1001bf32, Client 0x443f20.
DRESULT sm_DetachClient(CServerMgr *pServerMgr, Client *pClient);

// Server 0x1001be43, Client 0x443da0.
DRESULT sm_AttachClient(CServerMgr *pServerMgr, Client *pParent, Client *pChild)
{
	CPacketRef packet;

	if (pParent == pChild)
	{
		RETURN_ERROR(1, sm_AttachClient, DE_INVALIDPARAMS);
	}

	packet = packet_Get();

	sm_DetachClient(pServerMgr, pChild);

	pChild->m_pAttachmentParent = pParent;
	dl_Insert(&pParent->m_Attachments, &pChild->m_AttachmentLink);

	// Tell the client to use the new object ID.
	if (pParent->m_pObject)
	{
		packet->Reset();
		packet->WriteType((D_WORD)pParent->m_pObject->m_ObjectID);
		sm_SendToClient(pServerMgr, pChild, SMSG_CLIENTOBJECTID, packet, TRUE, MESSAGE_GUARANTEED);
	}

	return DE_OK;
}


// Server 0x1001bf32, Client 0x443f20.
// The packet is a CPacketRef, as in sm_AttachClient: its operator->
// makes Client.exe read m_Pos back after the store, as retail.
DRESULT sm_DetachClient(CServerMgr *pServerMgr, Client *pClient)
{
	CPacketRef packet;

	if (pClient->m_pAttachmentParent)
	{
		dl_Remove(&pClient->m_AttachmentLink);
		pClient->m_pAttachmentParent = DNULL;

		// Tell the client to use its normal object.
		if (pClient->m_pObject)
		{
			// RETAIL BUG: the packet is never allocated (sm_AttachClient
			// has packet = packet_Get()). The writes go to address
			// 0x34..0x3a and the game crashes when a client that has an
			// object is detached.
#ifdef LITHTECH_MODERN
			packet = packet_Get();	// M-B41
#endif
			packet->Reset();
			packet->WriteType((D_WORD)pClient->m_pObject->m_ObjectID);
			sm_SendToClient(pServerMgr, pClient, SMSG_CLIENTOBJECTID, packet, TRUE, MESSAGE_GUARANTEED);
		}
	}

	return DE_OK;
}


// Server 0x1001bf96, Client 0x444060.
DRESULT sm_DetachClientChildren(CServerMgr *pServerMgr, Client *pClient)
{
	DLink *pCur, *pNext;

	pCur = pClient->m_Attachments.m_pNext;
	while (pCur != &pClient->m_Attachments)
	{
		pNext = pCur->m_pNext;
		sm_DetachClient(pServerMgr, (Client*)pCur->m_pData);
		pCur = pNext;
	}

	return DE_OK;
}


// ------------------------------------------------------------------ //
// Removing a client.
// ------------------------------------------------------------------ //

// Server 0x1001c0a4, Client 0x4441a0.
void sm_FreeClient(CServerMgr *pServerMgr, Client *pClient);

// The 3.x sm_RemoveClient (the name of serverde_impl.cpp). Server
// 0x1001bfc2, Client 0x4440a0.
void sm_KickClient(CServerMgr *pServerMgr, Client *pClient)
{
	DLink *pCur;
	CSoundTrack *pSoundTrack;
	ObjInfo *pObjInfo;

	dsi_PrintToConsole("Removing client, id %d, leaving %d.",
		pClient->m_ClientID, pServerMgr->m_Clients.m_nElements-1);

	// Undo all attachments.
	sm_DetachClient(pServerMgr, pClient);
	sm_DetachClientChildren(pServerMgr, pClient);

	// Remove the client reference in any sound tracks.
	for (pCur=pServerMgr->m_SoundTrackList.m_Head.m_pNext; pCur != &pServerMgr->m_SoundTrackList.m_Head; pCur=pCur->m_pNext)
	{
		pSoundTrack = (CSoundTrack*)pCur->m_pData;
		pObjInfo = &pClient->m_ObjInfos[(DDWORD)pSoundTrack->m_pIDLink->m_pData];
		if (!(pObjInfo->m_nSoundFlags & OBJINFOSOUNDF_CLIENTDONE))
			pSoundTrack->Release(&pObjInfo->m_nSoundFlags);
	}

	sm_DemoRemoveClient(pServerMgr, pClient);

	// If they had a local connection, clear the server's local flag.
	if (pClient->m_ClientFlags & CFLAG_LOCAL)
		pServerMgr->m_InternalFlags &= ~SIF_LOCALCLIENT;

	// Get them out of the world.
	sm_SetClientState(pServerMgr, pClient, CLIENT_CONNECTED);

	// Notify the shell.
	SERVERSHELL(pServerMgr)->OnRemoveClient(SERVERSHELL(pServerMgr), (HCLIENT)pClient);

	dl_RemoveAt(&pServerMgr->m_Clients, &pClient->m_Link);
	sm_FreeClient(pServerMgr, pClient);
}


// Frees a client and the data it has (the 3.x Client::~Client). Server
// 0x1001c0a4, Client 0x4441a0.
void sm_FreeClient(CServerMgr *pServerMgr, Client *pClient)
{
	DLink *pCur, *pNext;
	HHashIterator *hIterator;
	HHashElement *hElement;

	fts_Term((FTServ*)pClient->m_hFTServ);

	pCur = pClient->m_Messages.m_Head.m_pNext;
	while (pCur != &pClient->m_Messages.m_Head)
	{
		pNext = pCur->m_pNext;
		((SMessage*)pCur->m_pData)->Release();
		pCur = pNext;
	}

	dfree(pClient->m_ObjInfos);
	dfree(pClient->m_SentLists[0].m_ObjectIDs);
	dfree(pClient->m_SentLists[1].m_ObjectIDs);
	dfree(pClient->m_pName);

	// Free the file ID info structures.
	hIterator = hs_GetFirstElement(pClient->m_hFileIDTable);
	while (hIterator)
	{
		hElement = hs_GetNextElement(hIterator);
		if (hElement)
			sb_Free(&g_pServerMgr->m_FileIDInfoBank, hs_GetElementUserData(hElement));
	}
	hs_DestroyHashTable(pClient->m_hFileIDTable);

	delete pClient;
}


// ------------------------------------------------------------------ //
// The client states.
// ------------------------------------------------------------------ //

// Server 0x1001c1df, Client 0x444300.
BOOL sm_CanClientEnterWorld(CServerMgr *pServerMgr, Client *pClient);
// Server 0x1001c251, Client 0x444390.
DRESULT sm_ConnectClientToWorld(CServerMgr *pServerMgr, Client *pClient);
// Server 0x1001c399, Client 0x444630.
void sm_GetClientOutOfWorld(CServerMgr *pServerMgr, Client *pClient);

// Server 0x1001c188, Client 0x444290.
BOOL sm_SetClientState(CServerMgr *pServerMgr, Client *pClient, int state)
{
	if (pClient->m_State == (DDWORD)state)
		return TRUE;

	if (state == CLIENT_INWORLD)
	{
		if (sm_CanClientEnterWorld(pServerMgr, pClient))
		{
			sm_ConnectClientToWorld(pServerMgr, pClient);
			return TRUE;
		}
		else
		{
			return FALSE;
		}
	}
	else
	{
		// If they're in the world, remove them from the world.
		if (pClient->m_State == CLIENT_INWORLD)
			sm_GetClientOutOfWorld(pServerMgr, pClient);
	}

	pClient->m_State = state;
	return TRUE;
}


// Server 0x1001c1df, Client 0x444300.
BOOL sm_CanClientEnterWorld(CServerMgr *pServerMgr, Client *pClient)
{
	if (pServerMgr->m_State != SERV_RUNNINGWORLD)
		return FALSE;

	if (pClient->m_Unknown_0x2ae != 0xFFFF)
		return TRUE;

	if (!(pClient->m_ClientFlags & CFLAG_GOT_HELLO))
		return FALSE;

	if (pClient->m_ClientFlags & CFLAG_LOCAL)
	{
		return TRUE;
	}
	else
	{
		if (pClient->m_ClientFlags & CFLAG_WANTALLFILES)
		{
			return (fts_GetNumNeededFiles((FTServ*)pClient->m_hFTServ) == 0) &&
				(fts_GetNumTotalFiles((FTServ*)pClient->m_hFTServ) == 0);
		}
		else
		{
			return fts_GetNumNeededFiles((FTServ*)pClient->m_hFTServ) == 0;
		}
	}
}


// Server 0x1001c251, Client 0x444390.
DRESULT sm_ConnectClientToWorld(CServerMgr *pServerMgr, Client *pClient)
{
	CPacketRef packet;
	HHashIterator *hIterator;
	HHashElement *hElement;
	LTCommandVar *pCurVar;

	packet = packet_Get();

	if (pServerMgr->m_State == SERV_RUNNINGWORLD)
	{
		packet->Reset();
		sm_SendToClient(pServerMgr, pClient, SMSG_UNLOADWORLD, packet, FALSE, MESSAGE_GUARANTEED);

#ifdef LT_CLIENT_BUILD
		// A local client takes over the world of the server
		// (clientshell.cpp). Client 0x4443f2; server.dll does not have it.
		if (pClient->m_ClientFlags & CFLAG_LOCAL)
			g_pServerMainWorld = pServerMgr->m_pWorldData;
#endif

		// Send the client the console state.
		hIterator = hs_GetFirstElement(pServerMgr->m_ConsoleState.m_VarHash);
		while (hIterator)
		{
			hElement = hs_GetNextElement(hIterator);
			if (!hElement)
				continue;

			pCurVar = (LTCommandVar*)hs_GetElementUserData(hElement);

			packet->Reset();
			packet->WriteString(pCurVar->pVarName);
			packet->WriteString(pCurVar->pStringVal);
			sm_SendToClient(pServerMgr, pClient, SMSG_CONSOLEVAR, packet, FALSE, MESSAGE_GUARANTEED);
		}

		packet->Reset();
		packet->WriteType(pServerMgr->m_GameTime);
		packet->WriteType((D_WORD)((UsedFile*)pServerMgr->m_Unknown_0x1a4)->m_FileID);
		sm_SendToClient(pServerMgr, pClient, SMSG_LOADWORLD, packet, FALSE, MESSAGE_GUARANTEED);

		// Wait till we get the acknowledgement back.
		pClient->m_PuttingIntoWorldStage = PUTTINGINTOWORLD_LOADINGWORLD;
		pClient->m_State = CLIENT_PUTTINGINWORLD;

		// Get them in right away if they're local.
		if (pClient->m_ClientFlags & CFLAG_LOCAL)
			sm_UpdatePuttingInWorld(pServerMgr, pClient);
	}

	return DE_OK;
}


// Server 0x1001c399, Client 0x444630.
// The Client copy unloads the world of the local client
// (clienthack_UnloadWorld, Client 0x4446bf).
void sm_GetClientOutOfWorld(CServerMgr *pServerMgr, Client *pClient)
{
	CPacketRef packet;

	packet = packet_Get();

	SERVERSHELL(pServerMgr)->OnClientExitWorld(SERVERSHELL(pServerMgr), (HCLIENT)pClient);

	if (pClient->m_pObject)
		pClient->m_pObject->sd->m_pClient = DNULL;

	pClient->m_pObject = DNULL;

	// Send them an UNLOADWORLD packet.
	packet->Reset();
	sm_SendToClient(pServerMgr, pClient, SMSG_UNLOADWORLD, packet, FALSE, MESSAGE_GUARANTEED);

#ifdef LT_CLIENT_BUILD
	if (pClient->m_ClientFlags & CFLAG_LOCAL)
		clienthack_UnloadWorld();
#endif
}


// Server 0x1001c464, Client 0x444730.
void sm_UpdateClientFileTransfer(CServerMgr *pServerMgr, Client *pClient);

// Server 0x1001c424, Client 0x4446e0.
void sm_UpdateClientState(CServerMgr *pServerMgr, Client *pClient)
{
	// Try to put them in the world.
	if (pClient->m_State == CLIENT_WAITINGTOENTERWORLD)
	{
		sm_SetClientState(pServerMgr, pClient, CLIENT_INWORLD);
	}
	else if (pClient->m_State == CLIENT_PUTTINGINWORLD)
	{
		sm_UpdatePuttingInWorld(pServerMgr, pClient);
	}

	// Update any files they're transferring.
	sm_UpdateClientFileTransfer(pServerMgr, pClient);
}


// Server 0x1001c464, Client 0x444730.
void sm_UpdateClientFileTransfer(CServerMgr *pServerMgr, Client *pClient)
{
	fts_Update((FTServ*)pClient->m_hFTServ, pServerMgr->m_TrueFrameTime);
}


// ------------------------------------------------------------------ //
// The update packets.
// ------------------------------------------------------------------ //

// ObjInfo::m_ChangeFlags: the object is in this update (3.x name).
#define CF_SENTINFO			0x1000

// The flags in the object ID of an unguaranteed update (3.x names).
#define UUF_ANIMINFO		0x1000
#define UUF_ROT				0x2000
#define UUF_POS				0x4000
#define UUF_YROTATION		0x8000


// Writes the packet to the trace file (STracePackets). Server
// 0x1001c484, Client 0x444750.
void sm_TracePacket(CServerMgr *pServerMgr, CPacket *pPacket)
{
	DDWORD i;
	DStream *pStream;

	if (!g_CV_STracePackets)
		return;

	if (!pServerMgr->m_pUnknownStream)
	{
		pServerMgr->m_pUnknownStream = streamsim_Open("packet.trc", "wb");
		if (!pServerMgr->m_pUnknownStream)
			return;
	}

	for (i=0; i < pPacket->m_DataLen; i++)
	{
		*pServerMgr->m_pUnknownStream << pPacket->m_Data[i];
	}

	if (g_CV_DelimitPackets)
	{
		pStream = pServerMgr->m_pUnknownStream;
		*pStream << (char)'*' << (char)'E' << (char)'N' << (char)'D' << (char)'*';
	}
}


inline void sm_MeasurePacket(CPacketMeasure *pMeasure, CPacket *pPacket);

// Sends the packet if it has less than roomNeeded bytes free (-1: send
// it now). Returns TRUE if it sent the packet. Server 0x1001c557,
// Client 0x444840.
// NEAR: Client: retail expands CMoArray::Insert in the WriteType at the
// end (WriteType, Append, Insert: operator new and the copy loops,
// Client 0x44498d). Here Insert is a call: the inline budget is spent.
// Tried with no change: DoWriteType and CalcSpaceLeft called directly.
// Server is identical. Tried (srv-near-5), no change: Reset() written
// as two stores (also with DoWriteType); one-call inline wrappers
// around sm_MeasurePacket and Reset; sm_MeasurePacket defined before
// this function. A finding: with the body of sm_MeasurePacket written
// in this function (not an inline call), Client.exe expands Insert and
// is 587 bytes as retail, with only the order of the iMeasure and
// compressedID stores different. So the inline call of
// sm_MeasurePacket (its five calls) spends the budget that Insert
// needs. But server.dll calls sm_MeasurePacket (0x1001c61e), so the
// body cannot be in this function in both builds.
BOOL sm_FlushUpdate(UpdateInfo *pInfo, CPacket *pPacket, DBYTE packetID, int roomNeeded)
{
	BOOL bCompressed;
	DWORD iMeasure;
	DBYTE compressedID;

	if (roomNeeded != -1 && pPacket->GetSpaceLeft() >= roomNeeded)
		return FALSE;

	iMeasure = 0;
	bCompressed = FALSE;
	if (packetID == SMSG_UPDATE)
	{
		compressedID = SMSG_UPDATE_C;
		if (pInfo->m_pServerMgr->m_pCompressTables[0] &&
			!(pInfo->m_pClient->m_ClientFlags & CFLAG_LOCAL) &&
			g_CV_SCompressPackets)
		{
			if (ct_CompressPacket(pInfo->m_pServerMgr->m_pCompressTables[0], pPacket))
				bCompressed = TRUE;
		}
	}
	else
	{
		compressedID = SMSG_UNGUARANTEEDUPDATE_C;
		iMeasure = 1;
	}

	sm_MeasurePacket(pInfo->m_pMeasures[iMeasure], pPacket);
	sm_TracePacket(pInfo->m_pServerMgr, pPacket);

	sm_SendToClient(pInfo->m_pServerMgr, pInfo->m_pClient, bCompressed ? compressedID : packetID,
		pPacket, FALSE, MESSAGE_GUARANTEED);

	pPacket->Reset();
	pPacket->WriteType((DBYTE)0);
	pInfo->m_nPacketsSent++;
	return TRUE;
}


// Adds the packet to the compression table (MeasurePackets). When
// MeasurePackets is set to 0, saves the table (name ours). Server
// 0x1001c61e, Client: inline.
inline void sm_MeasurePacket(CPacketMeasure *pMeasure, CPacket *pPacket)
{
	if (g_CV_MeasurePackets && !pMeasure->m_pTable)
		pMeasure->Init();

	if (pMeasure->m_pTable)
	{
		pMeasure->MeasurePacket(pPacket);

		if (!g_CV_MeasurePackets)
		{
			dsi_PrintToConsole("Saving compression tables in %s", pMeasure->m_pFilename);
			pMeasure->Save();
			pMeasure->~CPacketMeasure();
		}
	}
}


// Adds an ID to the list of the current update (name ours). A macro:
// retail has the code twice, and VC5 /O1 does not expand an inline
// function here.
#define ADD_TO_SENT_LIST(objectID) \
	{ \
		D_WORD *pNewIDs; \
		if (g_pCurSentList->m_nObjectIDs >= g_pCurSentList->m_nObjectIDsAlloced) \
		{ \
			pNewIDs = (D_WORD*)dalloc(sizeof(D_WORD) * (g_pCurSentList->m_nObjectIDsAlloced + 200)); \
			memcpy(pNewIDs, g_pCurSentList->m_ObjectIDs, sizeof(D_WORD) * g_pCurSentList->m_nObjectIDs); \
			dfree(g_pCurSentList->m_ObjectIDs); \
			g_pCurSentList->m_ObjectIDs = pNewIDs; \
			g_pCurSentList->m_nObjectIDsAlloced += 200; \
		} \
		g_pCurSentList->m_ObjectIDs[g_pCurSentList->m_nObjectIDs] = (objectID); \
		g_pCurSentList->m_nObjectIDs++; \
	}


inline void sm_AddObjectChangeInfo(UpdateInfo *pInfo, LTObject *pObject, ObjInfo *pObjInfo);
inline BOOL ShouldSendToClient(LTObject *pObject);

// The object callback of the PVS visit: the object and its attachments
// (name ours). Server 0x1001c670, Client 0x444a90.
void sm_VisObjectFn(LTObject *pObject, void *pUser)
{
	UpdateInfo *pInfo;
	Attachment *pAttachment;
	LTObject *pChild;

	pInfo = (UpdateInfo*)pUser;
	sm_AddObjectChangeInfo(pInfo, pObject, &pInfo->m_pClient->m_ObjInfos[pObject->m_ObjectID]);

	for (pAttachment=pObject->m_Attachments; pAttachment; pAttachment=pAttachment->m_pNext)
	{
		pChild = sm_FindObject(pInfo->m_pServerMgr, pAttachment->m_nChildID);
		if (pChild && ShouldSendToClient(pChild))
		{
			sm_AddObjectChangeInfo(pInfo, pChild, &pInfo->m_pClient->m_ObjInfos[pChild->m_ObjectID]);
		}
	}
}


void sm_WriteUnguaranteedInfo(UpdateInfo *pInfo, LTObject *pObject, ObjInfo *pObjInfo);

// Writes the changes of an object to the guaranteed packet (3.x name).
// Server 0x1001c6e2, Client: inline.
inline void sm_AddObjectChangeInfo(UpdateInfo *pInfo, LTObject *pObject, ObjInfo *pObjInfo)
{
	D_WORD roomNeeded;
	Attachment *pAttachment;
	CPacket *pSpecialEffect;

	if (pObjInfo->m_ChangeFlags & CF_SENTINFO)
		return;

	ADD_TO_SENT_LIST(pObject->m_ObjectID);

	roomNeeded = 100;
	if (pObjInfo->m_ChangeFlags & 1)
	{
		pSpecialEffect = pObject->sd->m_cSpecialEffectMsg;
		if (pSpecialEffect)
			roomNeeded = pSpecialEffect->m_DataLen + 100;
	}

	if (pObjInfo->m_ChangeFlags & 0x100)
	{
		for (pAttachment=pObject->m_Attachments; pAttachment; pAttachment=pAttachment->m_pNext)
			roomNeeded += 25;
	}

	sm_FlushUpdate(pInfo, pInfo->m_pGPacket, SMSG_UPDATE, roomNeeded);
	sm_WriteObjectChangeInfo(pInfo->m_pServerMgr, pInfo->m_pClient, pObject, pObjInfo, pInfo->m_pGPacket);
	sm_WriteUnguaranteedInfo(pInfo, pObject, pObjInfo);
	pObjInfo->m_ChangeFlags = CF_SENTINFO;
}


// Writes the unguaranteed position, rotation and animation of an object
// (3.x name). Server 0x1001c7d3, Client 0x444d70.
void sm_WriteUnguaranteedInfo(UpdateInfo *pInfo, LTObject *pObject, ObjInfo *pObjInfo)
{
	D_WORD netFlags, flags;
	LTAnimTracker *pTracker;
	DBYTE animInfo;

	netFlags = pObject->sd->m_NetFlags;
	if (!(netFlags & (NETFLAG_ANIMUNGUARANTEED|NETFLAG_POSUNGUARANTEED|NETFLAG_ROTUNGUARANTEED)))
		return;

	flags = 0;
	if (netFlags & NETFLAG_POSUNGUARANTEED)
		flags = UUF_POS;

	if (netFlags & NETFLAG_ROTUNGUARANTEED)
	{
		if (pObject->m_Flags & FLAG_YROTATION)
			flags |= UUF_YROTATION;
		else
			flags |= UUF_ROT;
	}

	if (netFlags & NETFLAG_ANIMUNGUARANTEED)
		flags |= UUF_ANIMINFO;

	sm_FlushUpdate(pInfo, pInfo->m_pUPacket, SMSG_UNGUARANTEEDUPDATE, 17);
	pInfo->m_pUPacket->WriteType((D_WORD)(pObject->m_ObjectID | flags));

	if (flags & UUF_POS)
		ic_WriteCompPosition(pInfo->m_pUPacket, &pObject->m_Pos, pInfo->m_pServerMgr->m_pWorldData);

	if (flags & UUF_YROTATION)
		ic_WriteYRotation(pInfo->m_pUPacket, &pObject->m_Rotation);
	else if (flags & UUF_ROT)
		ic_WriteCompRotation(pInfo->m_pUPacket, &pObject->m_Rotation);

	if (flags & UUF_ANIMINFO)
	{
		pTracker = &((ModelInstance*)pObject)->m_AnimTracker;
		animInfo = (DBYTE)(((DBYTE*)pTracker->m_Unknown_0x30 - (DBYTE*)pTracker->m_pModel->m_Anims) / (int)sizeof(ModelAnim));
		if (pTracker->m_Flags & AT_LOOPING)
			animInfo |= 0x80;

		pInfo->m_pUPacket->WriteType(animInfo);
	}
}


// TRUE if the client must know about the object (3.x name). Server
// 0x1001c8b7, Client: inline.
inline BOOL ShouldSendToClient(LTObject *pObject)
{
	if (!((pObject->m_Flags & FLAG_FORCECLIENTUPDATE) ||
		((pObject->m_Flags & FLAG_VISIBLE) &&
			(pObject->m_ObjectType != OT_NORMAL || pObject->sd->m_cSpecialEffectMsg.m_pPacket))) ||
		!(pObject->m_InternalFlags & IFLAG_INWORLD))
	{
		return FALSE;
	}

	return pObject->m_FrameCode != g_pVisitRequest->m_FrameCode;
}


// Writes the end of an update: 0xFFFF and the game time (name ours).
// Server 0x1001c8ff, Client 0x444fb0.
void sm_WriteEndUpdateInfo(CServerMgr *pServerMgr, Client *pClient, CPacket *pPacket)
{
	pPacket->WriteType((D_WORD)0xFFFF);
	pPacket->WriteType(pServerMgr->m_GameTime);
}


// Puts the messages of the client's packet slots into the update
// packets, or sends them as a packet group if they are too large (name
// ours). Server 0x1001c925, Client 0x4451b0.
// Client: the function list has a wrong row at 0x445345 (inside this
// function; the function runs to 0x4453b6).
void sm_FlushClientPacketSlots(CServerMgr *pServerMgr, UpdateInfo *pInfo, Client *pClient)
{
	DDWORD i, j;
	ClientPacketSlot *pSlot;
	CPacket *pPacket;

	for (j=0; j < 2; j++)
	{
		pPacket = pInfo->m_pPackets[j];

		for (i=0; i < 2; i++)
		{
			pSlot = &pClient->m_PacketSlots[j][i];
			if ((int)(pSlot->m_pPacket->m_DataLen - 1) > 0)
			{
				if ((int)(pSlot->m_pPacket->m_DataLen - 1) < pPacket->GetSpaceLeft())
				{
					pPacket->WriteRaw(&pSlot->m_pPacket->m_Data[1], (D_WORD)(pSlot->m_pPacket->m_DataLen - 1));
				}
				else
				{
					sm_SendToClient(pServerMgr, pClient, SMSG_PACKETGROUP, pSlot->m_pPacket, TRUE, pSlot->m_Flags);
				}

				pSlot->m_pPacket->Reset();
			}
		}

		pPacket->WriteType((DBYTE)0);
	}
}


// Writes the removes of the objects that were in the previous update
// and are not in this one (name ours). Server 0x1001c9c4, Client
// 0x4453c0.
// NEAR: Client: WriteType expansion. Server is identical.
void sm_WriteObjectRemoves(UpdateInfo *pInfo, SentList *pPrevList)
{
	DDWORD i, nWritten;
	D_WORD *pID;
	LTRecord *pRecord;
	DBYTE *pSoundFlags;

	nWritten = 0;
	i = pPrevList->m_nObjectIDs;
	pID = pPrevList->m_ObjectIDs;
	while (i--)
	{
		if (!(pInfo->m_pClient->m_ObjInfos[*pID].m_ChangeFlags & CF_SENTINFO))
		{
			if (sm_FlushUpdate(pInfo, pInfo->m_pGPacket, SMSG_UPDATE, 16))
				nWritten = 0;

			if (nWritten == 0)
			{
				pInfo->m_pGPacket->WriteType((DBYTE)0);
				pInfo->m_pGPacket->WriteType((DBYTE)3);
			}

			pInfo->m_pGPacket->WriteType(*pID);
			nWritten++;

			pRecord = sm_FindRecord(pInfo->m_pServerMgr, *pID);
			if (pRecord && pRecord->m_pRecordData)
			{
				if (pRecord->m_nRecordType == 1)
				{
					pInfo->m_pClient->m_ObjInfos[*pID].m_ChangeFlags =
						(D_WORD)sm_GetNewObjectChangeFlags(pInfo->m_pServerMgr, (LTObject*)pRecord->m_pRecordData);
				}
				else
				{
					pSoundFlags = &pInfo->m_pClient->m_ObjInfos[*pID].m_nSoundFlags;
					if (!(*pSoundFlags & OBJINFOSOUNDF_CLIENTDONE))
						((CSoundTrack*)pRecord->m_pRecordData)->Release(pSoundFlags);

					pInfo->m_pClient->m_ObjInfos[*pID].m_ChangeFlags = 3;
				}
			}
		}

		pID++;
	}
}


inline void sm_VisListFn(DLink *pListHead, LTObject ***pppList, DDWORD *pCount);
void sm_SendSoundTracks(UpdateInfo *pInfo, CPacket *pPacket);
inline BOOL sm_IsClientInTrouble(Client *pClient);
void sm_TellClientAboutSky(CServerMgr *pServerMgr, Client *pClient);

// Server 0x1001cab1, Client 0x445660.
// NEAR: Client: the destructor of updateInfo at the return for a missing
// world is expanded less than retail (retail: the vector destructor
// iterator for m_pPackets and one ~CPacketRef in line); the x term of the
// FindLeaf plane distance has its operands swapped; the two default
// callbacks of VisitPVSRequest go through eax (see visit_pvs.h: retail has
// two different functions that the linker folds).
void sm_UpdateClientInWorld(CServerMgr *pServerMgr, Client *pClient)
{
	UpdateInfo updateInfo;
	Counter cCounter;
	VisitPVSRequest request;
	static CPacketMeasure gMeasure("Net_G.tbl");		// server 0x1004e088
	static CPacketMeasure ugMeasure("Net_UG.tbl");		// server 0x1004e098
	Leaf *pLeaf;
	SentList *pPrevList, *pCurList;
	DDWORD i, iSent;
	LTObject *pViewObject, *pObject;
	LTObject *forceObjects[MAX_FORCEUPDATE_OBJECTS];
	ForceUpdate forceUpdate;
	D_WORD *pSkyID;
	DLink *pCur, *pNext;
	SMessage *pMsg;

	if (sm_IsClientInTrouble(pClient))
		return;

	if (pClient->m_State != CLIENT_INWORLD)
		return;

	if (!(pClient->m_ClientFlags & (CFLAG_LOCAL|CFLAG_SENDSKYDEF)))
	{
		if (!pClient->m_UpdateTimer.Update())
			return;
	}

	pClient->m_ClientFlags &= ~CFLAG_SENDSKYDEF;

	updateInfo.m_pServerMgr = pServerMgr;
	updateInfo.m_pClient = pClient;
	updateInfo.m_pPackets[1] = updateInfo.m_pGPacket = packet_Get();
	updateInfo.m_pPackets[0] = updateInfo.m_pUPacket = packet_Get();
	updateInfo.m_nPacketsSent = 0;
	updateInfo.m_pMeasures[0] = &gMeasure;
	updateInfo.m_pMeasures[1] = &ugMeasure;

	if (!pServerMgr->m_pWorldData)
		return;

	sm_FlushClientPacketSlots(pServerMgr, &updateInfo, pClient);

	pLeaf = FindLeaf(pServerMgr->m_pWorldData->m_pWorldBsp->m_RootNode, &pClient->m_ViewPos);
	cnt_StartCounter(cCounter);

	// Swap the sent lists.
	pPrevList = &pClient->m_SentLists[pClient->m_iPrevSentList];
	pCurList = &pClient->m_SentLists[pClient->m_iPrevSentList == 0];
	g_pCurSentList = pCurList;
	for (iSent=0; iSent < pPrevList->m_nObjectIDs; iSent++)
	{
		pClient->m_ObjInfos[pPrevList->m_ObjectIDs[iSent]].m_ChangeFlags &= ~CF_SENTINFO;
	}
	pCurList->m_nObjectIDs = 0;

	// The objects that the client can see.
	if (pLeaf)
	{
		request.m_pLeaf = pLeaf;
		request.m_ListCB = sm_VisListFn;
		request.m_ObjectCB = sm_VisObjectFn;
		request.m_pUser = &updateInfo;
		sm_IterateVisList(pServerMgr, &request);
	}

	// The objects that the client always gets.
	forceUpdate.m_nObjects = 0;
	forceUpdate.m_Objects = (HOBJECT*)forceObjects;

	if (pClient->m_pAttachmentParent)
		pViewObject = pClient->m_pAttachmentParent->m_pObject;
	else
		pViewObject = pClient->m_pObject;

	if (pViewObject)
	{
		forceObjects[0] = pViewObject;
		forceUpdate.m_nObjects = 1;
	}

	pSkyID = pServerMgr->m_SkyObjects;
	for (i=0; i < MAX_SKYOBJECTS; i++)
	{
		if (*pSkyID != 0xFFFF)
		{
			pObject = sm_FindObject(pServerMgr, *pSkyID);
			if (pObject)
			{
				forceUpdate.m_Objects[forceUpdate.m_nObjects] = (HOBJECT)pObject;
				forceUpdate.m_nObjects++;
			}
		}

		pSkyID++;
	}

	if (pViewObject)
	{
		pViewObject->sd->m_pClass->m_EngineMessageFn(pViewObject->sd->m_pObject,
			MID_GETFORCEUPDATEOBJECTS, &forceUpdate, 0.0f);
	}

	for (i=0; i < forceUpdate.m_nObjects; i++)
	{
		pObject = (LTObject*)forceUpdate.m_Objects[i];
		if (pObject)
		{
			if (!(pClient->m_ObjInfos[pObject->m_ObjectID].m_ChangeFlags & CF_SENTINFO))
				sm_AddObjectChangeInfo(&updateInfo, pObject, &pClient->m_ObjInfos[pObject->m_ObjectID]);
		}
	}

	// The sound messages.
	pCur = pClient->m_Messages.m_Head.m_pNext;
	while (pCur != &pClient->m_Messages.m_Head)
	{
		pNext = pCur->m_pNext;
		pMsg = (SMessage*)pCur->m_pData;

		sm_FlushUpdate(&updateInfo, updateInfo.m_pGPacket, SMSG_UPDATE, 35);
		sm_WriteSoundMessage(pServerMgr, pMsg, pClient, updateInfo.m_pGPacket);

		dl_RemoveAt(&pClient->m_Messages, pCur);
		pMsg->Release();

		pCur = pNext;
	}

	sm_SendSoundTracks(&updateInfo, updateInfo.m_pGPacket);

	sm_FlushUpdate(&updateInfo, updateInfo.m_pGPacket, SMSG_UPDATE, 16);
	sm_WriteObjectRemoves(&updateInfo, pPrevList);
	sm_WriteEndUpdateInfo(pServerMgr, pClient, updateInfo.m_pUPacket);

	updateInfo.m_pGPacket->m_Flags |= 8;
	updateInfo.m_pUPacket->m_Flags |= 0x10;

	if ((int)(updateInfo.m_pGPacket->m_DataLen - 1) > 1)
		sm_FlushUpdate(&updateInfo, updateInfo.m_pGPacket, SMSG_UPDATE, -1);

	sm_FlushUpdate(&updateInfo, updateInfo.m_pUPacket, SMSG_UNGUARANTEEDUPDATE, -1);

	pClient->m_iPrevSentList = (pClient->m_iPrevSentList == 0);

	if (pClient->m_ClientFlags & CFLAG_SKYCHANGED)
	{
		pClient->m_ClientFlags &= ~CFLAG_SKYCHANGED;
		sm_TellClientAboutSky(pServerMgr, pClient);
	}
}


// The leaf of a point: the last leaf on the way down the tree (3.x
// name). Server 0x1001ce6f. It is inline: Client.exe has no copy (each
// caller has it in line; servermgr.cpp has the same body).
// The loop test is a break at the top: retail does not rotate the loop.
inline Leaf* FindLeaf(Node *pRoot, DVector *pPos)
{
	Leaf *pRet;

	pRet = DNULL;
	while (TRUE)
	{
		if (pRoot->m_Flags & (NF_IN|NF_OUT))
			break;

		if (pRoot->m_pLeaf)
			pRet = pRoot->m_pLeaf;

		pRoot = pRoot->m_Sides[DIST_TO_PLANE(*pPos, *pRoot->m_pPlane) >= -0.0001f];
	}

	return pRet;
}


// The list callback of the PVS visit: adds the objects that the client
// must know about (name ours). Server 0x1001cee7, Client: inline?
inline void sm_VisListFn(DLink *pListHead, LTObject ***pppList, DDWORD *pCount)
{
	DLink *pCur;
	LTObject *pObject;

	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pObject = (LTObject*)pCur->m_pData;
		if (!pObject->sd)
			return;

#ifdef LITHTECH_MODERN
		if (vis_IsListFull(&(*pppList)[*pCount]))	// M-B44
			return;

#endif
		if (ShouldSendToClient(pObject))
		{
			(*pppList)[*pCount] = pObject;
			(*pCount)++;
		}
	}
}


// The ID of an object link (the 3.x GetLinkID).
inline DDWORD sm_GetLinkID(DLink *pLink) {return (DDWORD)pLink->m_pData;}

// Writes the sound tracks that the client can hear (name ours). Server
// 0x1001cf2a, Client 0x445e00.
// The ID goes through the inline sm_GetLinkID (3.x GetLinkID): retail
// loads it as a DWORD.
void sm_SendSoundTracks(UpdateInfo *pInfo, CPacket *pPacket)
{
	DLink *pCur;
	CSoundTrack *pSoundTrack;
	float radiusSqr;
	ObjInfo *pObjInfo;

	for (pCur=pInfo->m_pServerMgr->m_SoundTrackList.m_Head.m_pNext; pCur != &pInfo->m_pServerMgr->m_SoundTrackList.m_Head; pCur=pCur->m_pNext)
	{
		pSoundTrack = (CSoundTrack*)pCur->m_pData;

		if (pSoundTrack->m_Unknown_0x10)
			continue;

		if (pSoundTrack->m_Unknown_0x18 && !(pSoundTrack->m_Unknown_0x20 > 0.0f))
			continue;

		// Is the client near enough to hear it?
		if (pSoundTrack->m_dwFlags & (PLAYSOUND_AMBIENT|PLAYSOUND_3D))
		{
			radiusSqr = pSoundTrack->m_fOuterRadius * pSoundTrack->m_fOuterRadius * 4.0f;
			if (VEC_DISTSQR(pSoundTrack->m_vPosition, pInfo->m_pClient->m_pObject->m_Pos) >= radiusSqr &&
				VEC_DISTSQR(pSoundTrack->m_vPosition, pInfo->m_pClient->m_ViewPos) >= radiusSqr)
			{
				continue;
			}
		}

		sm_FlushUpdate(pInfo, pPacket, SMSG_UPDATE, 45);

		pObjInfo = &pInfo->m_pClient->m_ObjInfos[(DDWORD)pSoundTrack->m_pIDLink->m_pData];
		ADD_TO_SENT_LIST((D_WORD)sm_GetLinkID(pSoundTrack->m_pIDLink));

		if (pObjInfo->m_ChangeFlags && !(pObjInfo->m_nSoundFlags & OBJINFOSOUNDF_CLIENTDONE))
			sm_WriteSoundTrackChangeInfo(pInfo->m_pServerMgr, pSoundTrack, pObjInfo, pInfo->m_pClient, pPacket);

		pObjInfo->m_ChangeFlags = CF_SENTINFO;
	}
}


// TRUE if the connection of the client has too much data that waits
// (name ours). Server 0x1001d0d5, Client: inline.
inline BOOL sm_IsClientInTrouble(Client *pClient)
{
	CBaseConn *pConn;

	pConn = pClient->m_ConnectionID;
	if (pConn &&
		(pConn->m_GuaranteedIn.m_nElements > (DDWORD)g_CV_ConnTroubleCount ||
		pConn->m_Queue34.m_nElements > (DDWORD)g_CV_ConnTroubleCount ||
		(g_CV_SendBandwidth && (pConn->m_SendBytes.m_Total / pConn->m_SendBytes.m_Time) > (float)g_CV_SendBandwidth) ||
		pConn->IsAckTimedOut()))
	{
		return TRUE;
	}

	return FALSE;
}


// ------------------------------------------------------------------ //
// Finding clients, and the sky.
// ------------------------------------------------------------------ //

// Server 0x1001d17e, Client 0x446000.
Client* sm_FindClient(CServerMgr *pServerMgr, CBaseConn *connID)
{
	DLink *pCur;
	Client *pClient;

	pCur = pServerMgr->m_Clients.m_Head.m_pNext;
	while (pCur != &pServerMgr->m_Clients.m_Head)
	{
		pClient = (Client*)pCur->m_pData;
		if (pClient->m_ConnectionID == connID)
			return pClient;

		pCur = pCur->m_pNext;
	}

	return DNULL;
}


// The client with this demo ID (Client::m_Unknown_0x2ae), or 0 (name
// ours, server_demo.cpp's). Server 0x1001d1ab, Client 0x446030.
Client* sm_FindDemoClient(CServerMgr *pServerMgr, D_WORD demoID)
{
	DLink *pCur;
	Client *pClient;

	pCur = pServerMgr->m_Clients.m_Head.m_pNext;
	while (pCur != &pServerMgr->m_Clients.m_Head)
	{
		pClient = (Client*)pCur->m_pData;
		if (pClient->m_Unknown_0x2ae == demoID)
			return pClient;

		pCur = pCur->m_pNext;
	}

	return DNULL;
}


// Server 0x1001d1da, Client 0x446070.
void sm_MarkSkyChanged(CServerMgr *pServerMgr)
{
	DLink *pCur;

	for (pCur=pServerMgr->m_Clients.m_Head.m_pNext; pCur != &pServerMgr->m_Clients.m_Head; pCur=pCur->m_pNext)
	{
		((Client*)pCur->m_pData)->m_ClientFlags |= CFLAG_SKYCHANGED;
	}
}


// Sends the sky definition and the sky objects (3.x name). Server
// 0x1001d1fe, Client 0x4460a0.
void sm_TellClientAboutSky(CServerMgr *pServerMgr, Client *pClient)
{
	CPacketRef packet;
	DDWORD i;

	packet = packet_Get();

	packet->WriteRaw(&pServerMgr->m_SkyDef, sizeof(SkyDef));
	packet->WriteType((D_WORD)MAX_SKYOBJECTS);
	for (i=0; i < MAX_SKYOBJECTS; i++)
	{
		packet->WriteType(pServerMgr->m_SkyObjects[i]);
	}

	sm_SendToClient(pServerMgr, pClient, SMSG_SKYDEF, packet, FALSE, MESSAGE_GUARANTEED);
}


// Server 0x1001d289, Client 0x446280. The form of 3.x: an early
// return, and a return in the loop.
DRESULT sm_RemoveObjectFromSky(CServerMgr *pServerMgr, LTObject *pObject)
{
	DDWORD i;

	// Is it in the sky?
	if (~pObject->m_InternalFlags & IFLAG_INSKY)
	{
		return DE_OK;
	}

	pObject->m_InternalFlags &= ~IFLAG_INSKY;

	sm_MarkSkyChanged(pServerMgr);
	for (i=0; i < MAX_SKYOBJECTS; i++)
	{
		if (g_pServerMgr->m_SkyObjects[i] == pObject->m_ObjectID)
		{
			pServerMgr->m_SkyObjects[i] = 0xFFFF;
			sm_MarkSkyChanged(g_pServerMgr);
			return DE_OK;
		}
	}

	return DE_OK;
}


// The client's information about a file; it makes a new one if there
// is none (3.x name). Server 0x1001d2ec, Client 0x4462f0.
FileIDInfo* sm_GetClientFileIDInfo(Client *pClient, D_WORD wFileID)
{
	HHashElement *hElement;
	FileIDInfo *pInfo;

	hElement = hs_FindElement(pClient->m_hFileIDTable, &wFileID, 2);
	if (hElement)
	{
		pInfo = (FileIDInfo*)hs_GetElementUserData(hElement);
		if (pInfo)
			return pInfo;
	}

	pInfo = (FileIDInfo*)sb_Allocate_z(&g_pServerMgr->m_FileIDInfoBank);
	if (!pInfo)
		return DNULL;

	pInfo->m_ChangeFlags = 7;

	hElement = hs_AddElement(pClient->m_hFileIDTable, &wFileID, 2);
	if (!hElement)
	{
		// RETAIL BUG: the struct comes from a struct bank, but dfree
		// frees it. It must be sb_Free.
#ifdef LITHTECH_MODERN
		sb_Free(&g_pServerMgr->m_FileIDInfoBank, pInfo);	// M-B41
		return DNULL;
#else
		dfree(pInfo);
		return DNULL;
#endif
	}

	hs_SetElementUserData(hElement, pInfo);
	return pInfo;
}



#ifdef LT_CLIENT_BUILD
// ------------------------------------------------------------------ //
// The memory operators of Client.exe. server.dll uses the operators
// of the C library.
//
// /OPT:ICF folds the operators and s_concommand.cpp's sm_ConsoleAlloc
// and sm_ConsoleFree (the same code) into one copy each, and keeps
// s_concommand.cpp's copies: Client 0x446510 and 0x446520. With the
// operators in de_memory.cpp (where Blood II's CLIENT.EXE has its
// operator new, 0x41c720), the linker keeps de_memory.cpp's copy of
// operator new, and the layout is not retail's.
// ------------------------------------------------------------------ //

void* operator new(size_t size)
{
	return dalloc(size);
}

void operator delete(void *ptr)
{
	dfree(ptr);
}
#endif
