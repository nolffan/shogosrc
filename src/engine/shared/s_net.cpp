//------------------------------------------------------------------
//
//	FILE	  : s_net.cpp
//
//	PURPOSE	  : The server's network code: the CNetHandler functions of
//              CServerMgr, the update information of objects and sounds
//              in the packets to the clients, the functions that send
//              packets to the clients, and the handlers of the packets
//              from the clients (CMSG_).
//
//	NOTE	  : In both binaries. Client.exe 0x446c20..0x4492b4,
//              server.dll 0x1001d973..0x1001ea07. The name is from the
//              LithTech 3.x engine (server/src/s_net.cpp). The packet
//              handlers are at the end of the file here (in 3.x they
//              are at the start). The function names are ours where
//              3.x has no such function.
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
#include "soundtrack.h"
#include "ftserv.h"


// Defined in other files (to headers at integration)

	// s_client.cpp (the 3.x names).
	Client*		sm_OnNewConnection(CServerMgr *pServerMgr, CBaseConn *connID, int bIsLocal);	// Client 0x4434f0, server 0x1001b8b3
	void		sm_OnBrokenConnection(CServerMgr *pServerMgr, CBaseConn *connID);			// Client 0x443d70, server 0x1001be23
	Client*		sm_FindClient(CServerMgr *pServerMgr, CBaseConn *connID);					// Client 0x446000, server 0x1001d17e
	struct FileIDInfo*	sm_GetClientFileIDInfo(Client *pClient, D_WORD wFileID);			// server 0x1001d2ec (Client: inline)

	// s_concommand.cpp. Client 0x446bc0, server 0x1001d92b.
	DRESULT		sm_HandleCommand(ConsoleState *pState, char *pCommand);

	// s_object.cpp. Client 0x449f30, server 0x1001f4e6 (name ours).
	LTRecord*	sm_FindRecord(CServerMgr *pServerMgr, D_WORD objectID);

	// server_demo.cpp: the demo recording gets the packets of the
	// clients (name ours). Client 0x44a3c0, server 0x1001f84c.
	DRESULT		sm_DemoRecordPacket(CServerMgr *pServerMgr, Client *pClient, CPacket *pPacket);

	// filetransfer.cpp: fts_ProcessPacket (ftserv.h).

	// soundtrack.cpp: the client is done with the sound (name ours).
	// Client 0x444210, server 0x1001c077.
	// CSoundTrack::Release(DBYTE *pSoundFlags) (soundtrack.h).

	// The compressed position and rotation (impl_common.cpp's range in
	// server.dll; names ours; the same as impl_common.cpp's). A
	// compressed position is 3 words and a byte with the bits above 16
	// (only the words go into a packet), a compressed rotation 6 bytes
	// (server 0x1000fd1d, 0x10010042).
	struct CompPos
	{
		D_WORD		m_Pos[3];
		DBYTE		m_Extra;
	};

	struct CompRot
	{
		char		m_Bytes[6];
	};

	void		ic_CompressPos(CompPos *pOut, DVector *pPos, MainWorld *pWorld);	// server 0x1000fca2
	void		ic_WriteCompPos(CPacket *pPacket, CompPos *pPos);					// server 0x1000fd1d
	void		ic_WriteCompPosition(CPacket *pPacket, DVector *pPos, MainWorld *pWorld);	// server 0x1000fd4d
	void		ic_CompressRotation(DRotation *pRot, CompRot *pOut);				// server 0x1000fe3e
	void		ic_WriteCompRot(CPacket *pPacket, CompRot *pRot);					// server 0x10010042
	void		ic_WriteCompRotation(CPacket *pPacket, DRotation *pRot);			// server 0x10010095

	// objectmgr.cpp: the count of the hidden nodes of a model (name
	// ours). Server 0x1001ab95.
	DDWORD		obj_GetNumHiddenNodes(ModelInstance *pInstance);


// The change flags of an object (ObjInfo::m_ChangeFlags; the 3.x names
// and values).
#define CF_NEWOBJECT		(1<<0)
#define CF_POSITION			(1<<1)
#define CF_ROTATION			(1<<2)
#define CF_FLAGS			(1<<3)
#define CF_SCALE			(1<<4)
#define CF_MODELINFO		(1<<5)
#define CF_RENDERINFO		(1<<6)
#define CF_OTHER			(1<<7)	// Not a flag: the header has a second byte.
#define CF_ATTACHMENTS		(1<<8)
#define CF_TELEPORT			(1<<9)
#define CF_SNAPROTATION		(1<<10)
#define CF_OTHERFLAGMASK	(CF_ATTACHMENTS|CF_TELEPORT|CF_SNAPROTATION)

// The object type byte of a new object.
#define SFXMESSAGE_FLAG		(1<<6)	// A special effect message follows.
#define LONGSFXMESSAGE_FLAG	(1<<7)	// Its length is a word.

// The record of a sound (LTRecord::m_nRecordType).
#define RECORDTYPE_SOUND	2

// Client::m_ClientFlags: the client sent CMSG_HELLO (name ours).
#define CFLAG_GOTHELLO		(1<<8)

// FileIDInfo::m_ChangeFlags (the 3.x names).
#define FILEIDINFOF_SOUNDPLAYSOUNDFLAGS	(1<<0)
#define FILEIDINFOF_SOUNDPRIORITY		(1<<1)
#define FILEIDINFOF_RADIUS				(1<<2)
#define FILEIDINFOF_NEWMASK				(FILEIDINFOF_SOUNDPLAYSOUNDFLAGS|FILEIDINFOF_SOUNDPRIORITY|FILEIDINFOF_RADIUS)

// The subpacket ids of an update (3.x: UPDATESUB_).
#define UPDATESUB_PLAYSOUND		0
#define UPDATESUB_SOUNDTRACK	1

// SMessage::m_pUnknown_0x0: the event type (3.x: EVENT_).
#define EVENT_PLAYSOUND			0


// What one client knows about one file (the 3.x name; 0xa bytes: the
// bank at CServerMgr::m_FileIDInfoBank).
struct FileIDInfo
{
	DBYTE		m_nChangeFlags;				// +0x00 FILEIDINFOF_
	DBYTE		m_Unknown_0x1;				// +0x01 not known
	D_WORD		m_wSoundPlaySoundFlags;		// +0x02
	DBYTE		m_nSoundPriority;			// +0x04
	DBYTE		m_Unknown_0x5;				// +0x05 not known
	D_WORD		m_nSoundOuterRadius;		// +0x06
	DBYTE		m_nSoundInnerRadius;		// +0x08
	DBYTE		m_Unknown_0x9;				// +0x09 not known
};


// The parts of a model (model.cpp) that this file reads (names ours).
#define MODELANIM_SIZE		0x74	// sizeof(ModelAnim)

struct ModelView
{
	DBYTE		m_Unknown_0x0[0xf4];
	DBYTE		*m_pAnims;			// +0xf4 the ModelAnims
};

struct ModelAnimView
{
	DDWORD		m_Unknown_0x0;
	DDWORD		m_AnimLength;		// +0x04 in ms
};


// Prototypes...

static void GetSoundFileIDInfoFlags(FileIDInfo *pFileIDInfo, FileIDInfo *pCurrent);
static void FillInPlaysoundMessage(SMessage *pEvent, Client *pClient, CPacket *pPacket);
static DRESULT OnSoundUpdatePacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient);
static DRESULT OnClientUpdatePacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient);
static DRESULT OnClientDisconnectPacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient);
static DRESULT OnCommandStringPacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient);
static DRESULT OnMessagePacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient);
static DRESULT OnConnectStagePacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient);
static DRESULT OnHelloPacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient);


// The handlers of the client packets (packetdefs.h). Client 0x48c20c,
// server 0x1004e0a4.
ServerPacketHandler g_ServerHandlers[256];


// ------------------------------------------------------------------ //
// CNetHandler.
// ------------------------------------------------------------------ //

// Client 0x446c20, server 0x1001d973.
int CServerMgr::NewConnectionNotify(CBaseConn *id, int bIsLocal)
{
	SetupGlobals();
	sm_OnNewConnection(this, id, bIsLocal);
	return TRUE;
}

// Client 0x446c50, server 0x1001d993.
void CServerMgr::DisconnectNotify(CBaseConn *id)
{
	SetupGlobals();
	sm_OnBrokenConnection(this, id);
}

// Client 0x446c70, server 0x1001d9ab.
void CServerMgr::HandleUnknownPacket(CPacket *pPacket, DBYTE senderAddr[4], D_WORD senderPort)
{
	if (m_pServerAppHandler)
	{
		m_pServerAppHandler->ProcessPacket((char*)pPacket->m_Data.GetArray(), pPacket->m_DataLen,
			senderAddr, senderPort);
	}
}


// ------------------------------------------------------------------ //
// The update information.
// ------------------------------------------------------------------ //

// Inline wrappers of the compressed writes of impl_common.cpp (names
// ours; 3.x has CLTMessage_Write_Server::WriteCompPos and
// CLTMessage_Write::WriteCompLTRotation). In Client.exe each call out
// of an inline function takes one part of the inline budget of the
// caller (packet.h, the inline order). With these two,
// sm_WriteObjectChangeInfo calls and expands WriteType at the same sites
// as retail. The CompPos stays a local of the caller: with a local in
// the wrapper the frame is 8 bytes smaller than retail.
inline void sm_WriteCompPos(CPacket *pPacket, CompPos *pCompPos, DVector *pPos, MainWorld *pWorld)
{
	ic_CompressPos(pCompPos, pPos, pWorld);
	ic_WriteCompPos(pPacket, pCompPos);
}

inline void sm_WriteCompRotation(CPacket *pPacket, DRotation *pRot)
{
	ic_WriteCompRotation(pPacket, pRot);
}


// Writes what changed in the object. FALSE if there is nothing to
// write. Client 0x446ca0, server 0x1001d9d3.
// Both copies are identical with sm_WriteCompPos and
// sm_WriteCompRotation (see above); the skin test is `p ? id : 0xFFFF`
// (Client: retail's branch order).
BOOL sm_WriteObjectChangeInfo(CServerMgr *pServerMgr, Client *pClient, LTObject *pObj, ObjInfo *pInfo, CPacket *pPacket)
{
	DDWORD changeFlags;
	DBYTE objectType, animInfo;
	DDWORD animTime, nHiddenNodes, i;
	D_WORD netFlags;
	CPacket *pSFXMsg;
	Attachment *pCur;
	ModelInstance *pInstance;
	ModelAnimView *pAnim;
	DBYTE colors[2];
	CompRot theRot;
	CompPos thePos;
	float fRadius;

	// Does the client's object want its rotations sent?
	changeFlags = pInfo->m_ChangeFlags;
	if (!(pClient->m_ClientFlags & CFLAG_SENDCOBJROTATION) && pClient->m_pObject == pObj)
		changeFlags &= ~(CF_ROTATION|CF_SNAPROTATION);

	// Clear certain flags if we'll be sending that stuff unguaranteed.
	netFlags = pObj->sd->m_NetFlags;
	if (netFlags & NETFLAG_POSUNGUARANTEED)
		changeFlags &= ~CF_POSITION;

	if (netFlags & NETFLAG_ROTUNGUARANTEED)
		changeFlags &= ~CF_ROTATION;

	if (pObj->m_ObjectType == OT_MODEL && (netFlags & NETFLAG_ANIMUNGUARANTEED))
		changeFlags &= ~CF_MODELINFO;

	// If it's a new object the client will teleport it automatically.
	if (changeFlags & CF_NEWOBJECT)
	{
		changeFlags |= CF_POSITION;
		changeFlags &= ~CF_TELEPORT;
	}

	// Only send color info for objects that will use it.
	if (changeFlags & CF_RENDERINFO)
	{
		if (pObj->m_ObjectType == OT_NORMAL || pObj->m_ObjectType == OT_WORLDMODEL ||
			pObj->m_ObjectType == OT_CONTAINER || pObj->m_ObjectType == OT_CAMERA)
		{
			changeFlags &= ~CF_RENDERINFO;
		}
	}

	if (!changeFlags)
		return FALSE;

	// Write the header.
	if (changeFlags & CF_OTHERFLAGMASK)
	{
		pPacket->WriteType((DBYTE)(changeFlags | CF_OTHER));
		pPacket->WriteType((DBYTE)(changeFlags >> 8));
	}
	else
	{
		pPacket->WriteType((DBYTE)changeFlags);
	}

	// Write the object ID.
	pPacket->WriteType(pObj->m_ObjectID);

	// Add some extra info if it's a new object.
	if (changeFlags & CF_NEWOBJECT)
	{
		objectType = pObj->m_ObjectType;

		pSFXMsg = pObj->sd->m_cSpecialEffectMsg;
		if (pSFXMsg)
		{
			objectType |= SFXMESSAGE_FLAG;
			if (pSFXMsg->m_DataLen >= 256)
				objectType |= LONGSFXMESSAGE_FLAG;
		}

		pPacket->WriteType(objectType);

		// Write its special effect info.
		pSFXMsg = pObj->sd->m_cSpecialEffectMsg;
		if (pSFXMsg)
		{
			if (objectType & LONGSFXMESSAGE_FLAG)
				pPacket->WriteType(pSFXMsg->m_DataLen);
			else
				pPacket->WriteType((DBYTE)pSFXMsg->m_DataLen);

			pPacket->WriteRaw(pObj->sd->m_cSpecialEffectMsg->m_Data.GetArray(),
				pObj->sd->m_cSpecialEffectMsg->m_DataLen);
		}

		// Write the WorldModel name or the filename.
		if (pObj->m_ObjectType == OT_WORLDMODEL)
		{
			pPacket->WriteString(((WorldModelInstance*)pObj)->m_pWorldData->m_pOriginalBsp->m_WorldName);
		}
		else if (pObj->m_ObjectType == OT_CONTAINER)
		{
			pPacket->WriteString(((ContainerInstance*)pObj)->m_pWorldData->m_pOriginalBsp->m_WorldName);
			pPacket->WriteType(((ContainerInstance*)pObj)->m_ContainerCode);
		}
		else if (pObj->m_ObjectType == OT_MODEL)
		{
			pPacket->WriteType((D_WORD)((UsedFile*)pObj->sd->m_pModelFile)->m_FileID);

			pPacket->WriteType(pObj->sd->m_pSkinFile ? (D_WORD)((UsedFile*)pObj->sd->m_pSkinFile)->m_FileID : (D_WORD)0xFFFF);
		}
		else if (pObj->m_ObjectType == OT_SPRITE)
		{
			pPacket->WriteType((D_WORD)((UsedFile*)pObj->sd->m_pModelFile)->m_FileID);
		}
	}

	// Write the model info?
	if (changeFlags & CF_MODELINFO)
	{
		if (pObj->m_ObjectType == OT_MODEL)
		{
			pInstance = (ModelInstance*)pObj;
			pAnim = (ModelAnimView*)pInstance->m_AnimTracker.m_Cur.m_pAnim;

			animInfo = (DBYTE)(((DBYTE*)pAnim - ((ModelView*)pInstance->m_AnimTracker.m_pModel)->m_pAnims) / MODELANIM_SIZE);
			if (pInstance->m_AnimTracker.m_Flags & AT_LOOPING)
				animInfo |= 0x80;

			animTime = 0;
			if (pAnim && pAnim->m_AnimLength)
				animTime = (pInstance->m_AnimTracker.m_Cur.m_Time * 255) / pAnim->m_AnimLength;

			pPacket->WriteType(animInfo);
			pPacket->WriteType((DBYTE)animTime);
		}
		else if (pObj->m_ObjectType == OT_SPRITE)
		{
			pPacket->WriteType((DDWORD)((SpriteInstance*)pObj)->m_ClipperPoly);
		}
	}

	// Write which things have changed.
	if (changeFlags & CF_FLAGS)
	{
		pPacket->WriteType((D_WORD)pObj->m_Flags);
		pPacket->WriteType(pObj->m_UserFlags);
	}

	if (changeFlags & CF_RENDERINFO)
	{
		colors[0] = (pObj->m_ColorG & 0xF0) | (pObj->m_ColorR >> 4);
		colors[1] = (pObj->m_ColorA & 0xF0) | (pObj->m_ColorB >> 4);
		pPacket->WriteType(colors[0]);
		pPacket->WriteType(colors[1]);

		if (pObj->m_ObjectType == OT_LIGHT)
		{
			fRadius = ((DynamicLight*)pObj)->m_LightRadius;
			if (fRadius < 0.0f)
				pPacket->WriteType((D_WORD)0);
			else
				pPacket->WriteType((D_WORD)fRadius);
		}
	}

	if (changeFlags & CF_SCALE)
	{
		pPacket->WriteType(pObj->m_Scale.x);
		pPacket->WriteType(pObj->m_Scale.y);

		if (pObj->m_ObjectType != OT_SPRITE)
		{
			pPacket->WriteType(pObj->m_Scale.z);
		}
	}

	if (changeFlags & (CF_POSITION|CF_TELEPORT))
	{
		if (pObj->m_Flags & FLAG_FULLPOSITIONRES)
		{
			pPacket->WriteType(pObj->m_Pos.x);
			pPacket->WriteType(pObj->m_Pos.y);
			pPacket->WriteType(pObj->m_Pos.z);
		}
		else
		{
			sm_WriteCompPos(pPacket, &thePos, &pObj->m_Pos, pServerMgr->m_pWorldData);
		}
	}

	if (changeFlags & (CF_ROTATION|CF_SNAPROTATION))
	{
		if (pObj->m_Flags & FLAG_FULLPOSITIONRES)
		{
			pPacket->WriteType(pObj->m_Rotation.m_Vec.x);
			pPacket->WriteType(pObj->m_Rotation.m_Vec.y);
			pPacket->WriteType(pObj->m_Rotation.m_Vec.z);
			pPacket->WriteType(pObj->m_Rotation.m_Spin);
		}
		else
		{
			ic_CompressRotation(&pObj->m_Rotation, &theRot);
			ic_WriteCompRot(pPacket, &theRot);
		}
	}

	if (changeFlags & CF_ATTACHMENTS)
	{
		// Write the attachments.
		for (pCur=pObj->m_Attachments; pCur; pCur=pCur->m_pNext)
		{
			if (pPacket->GetSpaceLeft() >= 30)
			{
				pPacket->WriteType(pCur->m_nChildID);
				pPacket->WriteType(pCur->m_iSocket);
				pPacket->WriteType(pCur->m_OffsetPos.x);
				pPacket->WriteType(pCur->m_OffsetPos.y);
				pPacket->WriteType(pCur->m_OffsetPos.z);
				sm_WriteCompRotation(pPacket, &pCur->m_OffsetRot);
			}
		}

		pPacket->WriteType((D_WORD)0xFFFF);

		// Write the hidden node list.
		if (pObj->m_ObjectType == OT_MODEL)
		{
			nHiddenNodes = obj_GetNumHiddenNodes((ModelInstance*)pObj);
			pPacket->WriteType((DBYTE)nHiddenNodes);
			for (i=0; i < nHiddenNodes; i++)
			{
				pPacket->WriteType(((ModelInstance*)pObj)->m_pHiddenNodes[i]);
			}
		}
	}

	return TRUE;
}


// ------------------------------------------------------------------ //
// Sending packets.
// ------------------------------------------------------------------ //

// Sends the packet to all the clients. Client 0x447af0, server
// 0x1001de48.
void sm_SendToAllClients(CServerMgr *pServerMgr, DBYTE packetID, CPacket *pPacket, DDWORD flags)
{
	DLink *pCur, *pListHead;
	Client *pClient;

	pPacket->m_Data.GetArray()[0] = packetID;

	pListHead = &pServerMgr->m_Clients.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pClient = (Client*)pCur->m_pData;

		if (pClient->m_ConnectionID)
		{
			pServerMgr->m_NetMgr.SendPacket(pPacket, pClient->m_ConnectionID, flags);
		}
	}
}

// Sends the packet to the client (and its attachments). Client
// 0x447b40, server 0x1001de92.
void sm_SendToClient(CServerMgr *pServerMgr, Client *pClient, DBYTE packetID, CPacket *pPacket, DDWORD bSendToAttachments, DDWORD flags)
{
	DLink *pCur;
	Client *pAttachment;

	pPacket->m_Data.GetArray()[0] = (DBYTE)packetID;

	// Send to the client.
	if (pClient->m_ConnectionID)
	{
		pServerMgr->m_NetMgr.SendPacket(pPacket, pClient->m_ConnectionID, flags);
	}

	// Send to attachments.
	if (bSendToAttachments)
	{
		for (pCur=pClient->m_Attachments.m_pNext; pCur != &pClient->m_Attachments; pCur=pCur->m_pNext)
		{
			pAttachment = (Client*)pCur->m_pData;

			if (pAttachment->m_ConnectionID)
			{
				pServerMgr->m_NetMgr.SendPacket(pPacket, pAttachment->m_ConnectionID, flags);
			}
		}
	}
}

// Puts a small packet into a packet group of the client, or sends it.
// Client 0x447bc0, server 0x1001defd.
DRESULT sm_SendPacketToClient(CServerMgr *pServerMgr, Client *pClient, DBYTE packetID, CPacket *pPacket, DDWORD flags)
{
	ClientPacketSlot *pSlot;
	CPacket *pGroup;

	if (!(pClient->m_ClientFlags & CFLAG_LOCAL) && (flags & 3) && pPacket->m_DataLen <= 255)
	{
		pSlot = &pClient->m_PacketSlots[(flags >> 7) & 1][(flags >> 1) & 1];

		// Send the group if the packet does not fit.
		if ((int)(pPacket->m_DataLen + 1) > pSlot->m_pPacket->GetSpaceLeft())
		{
			sm_SendToClient(g_pServerMgr, pClient, SMSG_PACKETGROUP, pSlot->m_pPacket, TRUE, pSlot->m_Flags);
			pGroup = pSlot->m_pPacket;
			pGroup->m_DataLen = pGroup->m_Pos = 1;
		}

		if ((int)(pPacket->m_DataLen + 1) > pSlot->m_pPacket->GetSpaceLeft())
		{
			// RETAIL BUG: the packet goes alone, but with the id of a
			// packet group (SMSG_PACKETGROUP), not with packetID. The
			// client reads its data as a packet group.
#ifdef LITHTECH_MODERN
			sm_SendToClient(g_pServerMgr, pClient, packetID, pPacket, TRUE, flags);	// M-B39
#else
			sm_SendToClient(g_pServerMgr, pClient, SMSG_PACKETGROUP, pPacket, TRUE, flags);
#endif
		}
		else
		{
			pPacket->m_Data.GetArray()[0] = (DBYTE)packetID;
			pSlot->m_pPacket->WriteType((DBYTE)pPacket->m_DataLen);
			pSlot->m_pPacket->WriteRaw(pPacket->m_Data.GetArray(), pPacket->m_DataLen);
		}
	}
	else
	{
		sm_SendToClient(g_pServerMgr, pClient, packetID, pPacket, TRUE, flags);
	}

	return LT_OK;
}

// Sends the packet to the clients that are in the world. Client
// 0x447d80, server 0x1001dfdc.
void sm_SendToClientsInWorld(CServerMgr *pServerMgr, DBYTE packetID, CPacket *pPacket)
{
	DLink *pCur, *pListHead;
	Client *pClient;

	pPacket->m_Data.GetArray()[0] = packetID;

	pListHead = &pServerMgr->m_Clients.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pClient = (Client*)pCur->m_pData;

		if (pClient->m_ConnectionID && pClient->m_State == CLIENT_INWORLD)
		{
			pServerMgr->m_NetMgr.SendPacket(pPacket, pClient->m_ConnectionID, MESSAGE_GUARANTEED);
		}
	}
}


// ------------------------------------------------------------------ //
// Messages (events) for the clients.
// ------------------------------------------------------------------ //

// Makes a message and adds it to each client in the world (3.x:
// CreateServerEvent). Client 0x447de0, server 0x1001e031.
SMessage* sm_AllocateMessage(CServerMgr *pServerMgr, void *pType)
{
	SMessage *pRet;
	DLink *pCur, *pListHead;
	Client *pClient;
	SMessageNode *pNode;

	pRet = (SMessage*)sb_Allocate(&pServerMgr->m_MessageBank);
	memset(pRet, 0, sizeof(*pRet));
	dl_InitList(&pRet->m_Clients);

	// Add the message to the clients.
	pListHead = &pServerMgr->m_Clients.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pClient = (Client*)pCur->m_pData;
		if (pClient->m_State != CLIENT_INWORLD)
			continue;

		pNode = (SMessageNode*)sb_Allocate(&pServerMgr->m_MessageNodeBank);
		dl_AddHead(&pRet->m_Clients, &pNode->m_MessageLink, pNode);
		dl_AddHead(&pClient->m_Messages, &pNode->m_ClientLink, pRet);
		pRet->m_RefCount++;
	}

	pRet->m_pUnknown_0x0 = pType;
	return pRet;
}


// Writes what changed in the sound track (3.x:
// FillSoundTrackPacketFromInfo_Internal). Client 0x447f10, server
// 0x1001e0fd.
// Client: the first writes call the out-of-line WriteType and the 5
// last ones are expanded (the inline order, packet.h).
void sm_WriteSoundTrackChangeInfo(CServerMgr *pServerMgr, CSoundTrack *pSoundTrack, ObjInfo *pInfo, Client *pClient, CPacket *pPacket)
{
	D_WORD wFlags;
	DDWORD nOuter, nInner, dwOffsetTime;
	FileIDInfo *pFileIDInfo, fileIDInfoCurrent;

	if (!pPacket || !g_pServerMgr->m_pWorldData)
		return;

	wFlags = (D_WORD)pSoundTrack->m_dwFlags;

	// If the sound is attached to this client's object, the client
	// knows the position.
	if (wFlags & (PLAYSOUND_ATTACHED | PLAYSOUND_CLIENTLOCAL))
	{
		if (pSoundTrack->GetObject() == pClient->m_pObject)
		{
			wFlags |= PLAYSOUND_CLIENTLOCAL;
			pInfo->m_ChangeFlags &= ~CF_POSITION;
		}
		else
		{
			wFlags &= ~PLAYSOUND_CLIENTLOCAL;
		}
	}

	pPacket->WriteType((DBYTE)0);
	pPacket->WriteType((DBYTE)UPDATESUB_SOUNDTRACK);

	// Send the change flags.
	pPacket->WriteType((DBYTE)pInfo->m_ChangeFlags);

	// Send the id for this sound.
	pPacket->WriteType((D_WORD)pSoundTrack->GetID());

	// Handle the new sound info.
	if (pInfo->m_ChangeFlags & CF_NEWOBJECT)
	{
		pSoundTrack->AddRef();
		pPacket->WriteType((D_WORD)pSoundTrack->m_pFile->m_FileID);

		nOuter = (DDWORD)MIN(pSoundTrack->m_fOuterRadius, 65535.0f);
		nInner = MIN((DBYTE)(pSoundTrack->m_fInnerRadius * 255.0f / nOuter), 255);

		// The server remembers what it sent to the client for a file
		// and sends only the changes.
		pFileIDInfo = sm_GetClientFileIDInfo(pClient, (D_WORD)pSoundTrack->m_pFile->m_FileID);
		if (!pFileIDInfo)
		{
			fileIDInfoCurrent.m_nChangeFlags = FILEIDINFOF_NEWMASK;
			pFileIDInfo = &fileIDInfoCurrent;
		}
		else
		{
			fileIDInfoCurrent.m_wSoundPlaySoundFlags = wFlags;
			fileIDInfoCurrent.m_nSoundPriority = pSoundTrack->m_nPriority;
			fileIDInfoCurrent.m_nSoundOuterRadius = (D_WORD)nOuter;
			fileIDInfoCurrent.m_nSoundInnerRadius = (DBYTE)nInner;
			GetSoundFileIDInfoFlags(pFileIDInfo, &fileIDInfoCurrent);
		}

		// Write the change flags for the file dependent info.
		pPacket->WriteType(pFileIDInfo->m_nChangeFlags);

		if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_SOUNDPLAYSOUNDFLAGS)
		{
			pFileIDInfo->m_nChangeFlags &= ~FILEIDINFOF_SOUNDPLAYSOUNDFLAGS;
			pPacket->WriteType(wFlags);
		}

		if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_SOUNDPRIORITY)
		{
			pFileIDInfo->m_nChangeFlags &= ~FILEIDINFOF_SOUNDPRIORITY;
			pPacket->WriteType(pSoundTrack->m_nPriority);
		}

		if (wFlags & (PLAYSOUND_AMBIENT | PLAYSOUND_3D))
		{
			if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_RADIUS)
			{
				pFileIDInfo->m_nChangeFlags &= ~FILEIDINFOF_RADIUS;
				pPacket->WriteType((D_WORD)nOuter);
				pPacket->WriteType((DBYTE)nInner);
			}
		}

		if (wFlags & PLAYSOUND_CTRL_VOL)
		{
			pPacket->WriteType(pSoundTrack->m_nVolume);
		}

		if (wFlags & PLAYSOUND_TIMESYNC)
		{
			dwOffsetTime = (DDWORD)((1000.0 * (pServerMgr->m_GameTime - pSoundTrack->GetStartTime())) + 0.5);
			if (dwOffsetTime < 255)
			{
				pPacket->WriteType((DBYTE)dwOffsetTime);
			}
			else
			{
				pPacket->WriteType((DBYTE)0xFF);
				pPacket->WriteType(dwOffsetTime);
			}
		}
	}

	// Position info.
	if (pInfo->m_ChangeFlags & CF_POSITION)
	{
		ic_WriteCompPosition(pPacket, &pSoundTrack->m_vPosition, pServerMgr->m_pWorldData);
	}
}


// Sets the change flags from the differences (3.x). Client 0x448450,
// server 0x1001e33d.
static void GetSoundFileIDInfoFlags(FileIDInfo *pFileIDInfo, FileIDInfo *pCurrent)
{
	if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_SOUNDPLAYSOUNDFLAGS || pFileIDInfo->m_wSoundPlaySoundFlags != pCurrent->m_wSoundPlaySoundFlags)
	{
		pFileIDInfo->m_nChangeFlags |= FILEIDINFOF_SOUNDPLAYSOUNDFLAGS;
		pFileIDInfo->m_wSoundPlaySoundFlags = pCurrent->m_wSoundPlaySoundFlags;
	}
	if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_SOUNDPRIORITY || pFileIDInfo->m_nSoundPriority != pCurrent->m_nSoundPriority)
	{
		pFileIDInfo->m_nChangeFlags |= FILEIDINFOF_SOUNDPRIORITY;
		pFileIDInfo->m_nSoundPriority = pCurrent->m_nSoundPriority;
	}
	if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_RADIUS || pFileIDInfo->m_nSoundOuterRadius != pCurrent->m_nSoundOuterRadius || pFileIDInfo->m_nSoundInnerRadius != pCurrent->m_nSoundInnerRadius)
	{
		pFileIDInfo->m_nChangeFlags |= FILEIDINFOF_RADIUS;
		pFileIDInfo->m_nSoundOuterRadius = pCurrent->m_nSoundOuterRadius;
		pFileIDInfo->m_nSoundInnerRadius = pCurrent->m_nSoundInnerRadius;
	}
}


// Writes a message for the client (3.x: WriteEventToPacket). Client
// 0x4484d0, server 0x1001e3ae.
void sm_WriteSoundMessage(CServerMgr *pServerMgr, SMessage *pMsg, Client *pClient, CPacket *pPacket)
{
	if ((DDWORD)pMsg->m_pUnknown_0x0 == EVENT_PLAYSOUND)
	{
		FillInPlaysoundMessage(pMsg, pClient, pPacket);
	}
}


// Writes a sound for the client (3.x). Client 0x4484f0, server
// 0x1001e3c9.
// As 3.x: the PLAYSOUND_3D|PLAYSOUND_AMBIENT test is written three
// times (the compiler keeps it in a DWORD temporary), and nInner is a
// MIN.
// Client: the inline order of sm_WriteSoundTrackChangeInfo.
static void FillInPlaysoundMessage(SMessage *pEvent, Client *pClient, CPacket *pPacket)
{
	PlaySoundInfo *pPlaySoundInfo;
	D_WORD wFlags;
	BOOL bLocalOverride;
	DDWORD nOuter, nInner;
	FileIDInfo *pFileIDInfo, fileIDInfoCurrent;

	if (!pEvent || !pPacket || !pEvent->m_pFile || !g_pServerMgr->m_pWorldData)
		return;

	pPlaySoundInfo = &pEvent->m_PlaySoundInfo;
	wFlags = (D_WORD)pPlaySoundInfo->m_dwFlags;

	// Check if the sound is supposed to be played locally to a client
	// object.
	bLocalOverride = FALSE;
	if (wFlags & PLAYSOUND_CLIENTLOCAL)
	{
		if ((LTObject*)pPlaySoundInfo->m_hObject == pClient->m_pObject)
			bLocalOverride = TRUE;
		else
			wFlags &= ~PLAYSOUND_CLIENTLOCAL;
	}

	// Check if sound is in range.
	if (wFlags & (PLAYSOUND_3D | PLAYSOUND_AMBIENT))
	{
		if (VEC_DISTSQR(pPlaySoundInfo->m_vPosition, pClient->m_pObject->m_Pos) > pPlaySoundInfo->m_fOuterRadius * pPlaySoundInfo->m_fOuterRadius * 4.0f)
			return;
	}

	// Signal the event subpacket.
	pPacket->WriteType((DBYTE)0);
	pPacket->WriteType((DBYTE)UPDATESUB_PLAYSOUND);
	pPacket->WriteType((D_WORD)pEvent->m_pFile->m_FileID);

	nOuter = (DDWORD)MIN(pPlaySoundInfo->m_fOuterRadius, 65535.0f);
	nInner = MIN((DDWORD)(pPlaySoundInfo->m_fInnerRadius * 255.0f / nOuter), 255);

	pFileIDInfo = sm_GetClientFileIDInfo(pClient, (D_WORD)pEvent->m_pFile->m_FileID);
	if (!pFileIDInfo)
	{
		fileIDInfoCurrent.m_nChangeFlags = FILEIDINFOF_NEWMASK;
		pFileIDInfo = &fileIDInfoCurrent;
	}
	else
	{
		fileIDInfoCurrent.m_wSoundPlaySoundFlags = wFlags;
		fileIDInfoCurrent.m_nSoundPriority = pPlaySoundInfo->m_nPriority;
		fileIDInfoCurrent.m_nSoundOuterRadius = (D_WORD)nOuter;
		fileIDInfoCurrent.m_nSoundInnerRadius = (DBYTE)nInner;
		GetSoundFileIDInfoFlags(pFileIDInfo, &fileIDInfoCurrent);
	}

	// Write the change flags for the file dependent info.
	pPacket->WriteType(pFileIDInfo->m_nChangeFlags);

	if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_SOUNDPLAYSOUNDFLAGS)
	{
		pFileIDInfo->m_nChangeFlags &= ~FILEIDINFOF_SOUNDPLAYSOUNDFLAGS;
		pPacket->WriteType(wFlags);
	}

	if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_SOUNDPRIORITY)
	{
		pFileIDInfo->m_nChangeFlags &= ~FILEIDINFOF_SOUNDPRIORITY;
		pPacket->WriteType(pPlaySoundInfo->m_nPriority);
	}

	if (wFlags & (PLAYSOUND_AMBIENT | PLAYSOUND_3D))
	{
		if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_RADIUS)
		{
			pFileIDInfo->m_nChangeFlags &= ~FILEIDINFOF_RADIUS;
			pPacket->WriteType((D_WORD)nOuter);
			pPacket->WriteType((DBYTE)nInner);
		}
	}

	if (wFlags & PLAYSOUND_CTRL_VOL)
		pPacket->WriteType(pPlaySoundInfo->m_nVolume);

	if (!bLocalOverride && (wFlags & (PLAYSOUND_AMBIENT | PLAYSOUND_3D)))
	{
		ic_WriteCompPosition(pPacket, &pPlaySoundInfo->m_vPosition, g_pServerMgr->m_pWorldData);
	}
}


// ------------------------------------------------------------------ //
// The packets from the clients.
// ------------------------------------------------------------------ //

// Gives each packet from the net manager to its handler. Client
// 0x448b80, server 0x1001e5ef.
// NEAR (Client, 2 bytes): retail loads pClient->m_hFTServ into eax,
//       ours into ecx. server.dll is identical. Tried (srv-near-4): an
//       FTServ local; an inline helper for the test and the call (no
//       change); an inline helper with sm_FindClient in it (server
//       worse). Tried (srv-near-5), no change: cPacket.m_pPacket or
//       (CPacket*)cPacket as the fts_ProcessPacket argument; the
//       assignment in the if test; m_pSender through m_pPacket; ?: for
//       the handler's client; an inline accessor for m_hFTServ; a
//       separate Client local in the file-transfer arm; the result of
//       fts_ProcessPacket kept in dResult.
DRESULT ProcessIncomingPackets(CServerMgr *pServerMgr)
{
	CPacketRef cPacket;
	ServerPacketHandler *pHandler;
	Client *pClient;
	DRESULT dResult;

	cPacket = packet_Get();

	pServerMgr->m_NetMgr.StartGettingPackets();
	while (pServerMgr->m_NetMgr.GetPacket(cPacket))
	{
		pHandler = &g_ServerHandlers[cPacket->m_Data.GetArray()[0] & PACKETID_MASK];
		if (*pHandler)
		{
			if (cPacket->m_pSender)
				pClient = sm_FindClient(pServerMgr, cPacket->m_pSender);
			else
				pClient = DNULL;

			dResult = (*pHandler)(pServerMgr, cPacket, pClient);
			if (dResult != LT_OK)
			{
				pServerMgr->m_NetMgr.EndGettingPackets();
				return dResult;
			}
		}
		else
		{
			// A packet for the file transfer.
			pClient = sm_FindClient(pServerMgr, cPacket->m_pSender);
			if (pClient)
			{
				fts_ProcessPacket((FTServ*)pClient->m_hFTServ, cPacket);
			}
		}
	}

	pServerMgr->m_NetMgr.EndGettingPackets();
	return LT_OK;
}


// Client 0x448c70, server 0x1001e6cd.
void InitServerNetHandlers()
{
	memset(g_ServerHandlers, 0, sizeof(g_ServerHandlers));

	g_ServerHandlers[CMSG_GOODBYE] = OnClientDisconnectPacket;
	g_ServerHandlers[CMSG_UPDATE] = OnClientUpdatePacket;
	g_ServerHandlers[CMSG_SOUNDUPDATE] = OnSoundUpdatePacket;
	g_ServerHandlers[CMSG_COMMANDSTRING] = OnCommandStringPacket;
	g_ServerHandlers[CMSG_MESSAGE] = OnMessagePacket;
	g_ServerHandlers[CMSG_CONNECTSTAGE] = OnConnectStagePacket;
	g_ServerHandlers[CMSG_HELLO] = OnHelloPacket;
}


// The client sent the sounds that it has finished playing. Client
// 0x448cd0, server 0x1001e728.
static DRESULT OnSoundUpdatePacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient)
{
	D_WORD objectID;
	LTRecord *pRecord;
	CSoundTrack *pSoundTrack;

	if (!pClient)
		return LT_OK;

	while (pPacket->m_DataLen - pPacket->m_Pos)
	{
		// Pull the sound track info out of the message.
		objectID = pPacket->ReadType((D_WORD)0);
		pRecord = sm_FindRecord(pServerMgr, objectID);
		if (!pRecord || pRecord->m_nRecordType != RECORDTYPE_SOUND)
			continue;

		pSoundTrack = (CSoundTrack*)pRecord->m_pRecordData;
		if (!pSoundTrack)
			continue;

		// Skip it if the client is done with it.
		if (pClient->m_ObjInfos[objectID].m_nSoundFlags & OBJINFOSOUNDF_CLIENTDONE)
			continue;

		pSoundTrack->Release(&pClient->m_ObjInfos[objectID].m_nSoundFlags);
	}

	return LT_OK;
}


// The commands of the client, then its sounds. Client 0x448df0,
// server 0x1001e79c.
static DRESULT OnClientUpdatePacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient)
{
	DBYTE changed[255];
	DBYTE *pOld, *pNew;
	float rate;
	DDWORD nCommands, nChanged, i;

	if (!pClient)
		return LT_OK;

	sm_DemoRecordPacket(pServerMgr, pClient, pPacket);

	// The commands: two buffers, the old and the new one.
	pOld = pClient->m_Commands[pClient->m_iCurCommands];
	pNew = pClient->m_Commands[pClient->m_iCurCommands == 0];
	memset(pNew, 0, sizeof(pClient->m_Commands[0]));
	pClient->m_iCurCommands = (pClient->m_iCurCommands == 0);

	// The update rate.
	rate = (float)pPacket->ReadType((DBYTE)0);
	if (pClient->m_UpdateTimer.GetUpdateRate() != rate)
		pClient->m_UpdateTimer.SetUpdateRate(rate);

	// The commands that are on.
	nCommands = pPacket->ReadType((DBYTE)0);
	for (i=0; i < nCommands; i++)
	{
#ifdef LITHTECH_MODERN
		// M-B40: 255 is past the end of the array.
		DBYTE iCommand;

		iCommand = pPacket->ReadType((DBYTE)0);
		if (iCommand < sizeof(pClient->m_Commands[0]))
			pNew[iCommand] = 1;
#else
		pNew[pPacket->ReadType((DBYTE)0)] = 1;
#endif
	}

	// The commands that changed.
	nChanged = 0;
	for (i=0; i < 255; i++)
	{
		if (pNew[i] != pOld[i])
			changed[nChanged++] = (DBYTE)i;
	}

	pServerMgr->SendCommandChanges(pClient, changed, nChanged);

	if (pPacket->BytesLeft() > 0)
		return OnSoundUpdatePacket(pServerMgr, pPacket, pClient);

	return LT_OK;
}


// Client 0x449090, server 0x1001e8ce.
static DRESULT OnClientDisconnectPacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient)
{
	if (pPacket->m_pSender)
	{
		// This will in turn call DisconnectNotify().
		pServerMgr->m_NetMgr.Disconnect(pPacket->m_pSender, 5);
	}

	return LT_OK;
}


// A console command from the local client. Client 0x4490b0, server
// 0x1001e8ee.
static DRESULT OnCommandStringPacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient)
{
#ifdef LITHTECH_MODERN
	// M-B40: a message of a connection that has no client.
	if (!pClient)
		return LT_OK;

#endif
	if (pClient->m_ClientFlags & CFLAG_LOCAL)
		return sm_HandleCommand(&pServerMgr->m_ConsoleState, pPacket->ReadStringPtr());

	return LT_OK;
}


// The last byte of a packet (the message id), for the Client.exe copy
// of OnMessagePacket. Client.exe expands it; this form (NOLF's
// ReadByteFromEnd, with a return in each arm) puts the id in eax as
// retail does. The template CPacket::ReadTypeFromEnd puts it in ecx.
// server.dll calls the out-of-line ReadTypeFromEnd<DBYTE> (0x1001e9dc).
// The name is ours.
#ifdef LT_CLIENT_BUILD
inline DBYTE sn_ReadByteFromEnd(CPacket *pPacket)
{
	if ((DDWORD)(pPacket->m_DataLen - pPacket->m_Pos) >= 1)
	{
		DBYTE val = pPacket->m_Data.GetArray()[pPacket->m_DataLen - 1];

		pPacket->m_DataLen--;

		return val;
	}

	return 0;
}
#endif

// A message for the server shell. The message id is the last byte.
// Client 0x4490e0, server 0x1001e91a.
static DRESULT OnMessagePacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient)
{
	DBYTE messageID;

	if (pClient)
	{
		sm_DemoRecordPacket(pServerMgr, pClient, pPacket);

		if (pServerMgr->m_ClassMgr.m_pServerShell)
		{
			pServerMgr->SetPacketObjectIO(pPacket);
#ifdef LT_CLIENT_BUILD
			messageID = sn_ReadByteFromEnd(pPacket);
#else
			messageID = pPacket->ReadTypeFromEnd((DBYTE)0);
#endif

			pServerMgr->m_ClassMgr.m_pServerShell->OnMessage(pServerMgr->m_ClassMgr.m_pServerShell, (HCLIENT)pClient, messageID, (HMESSAGEREAD)&pPacket->m_Msg);
		}
	}

	return LT_OK;
}


// Client 0x449160, server 0x1001e972.
static DRESULT OnConnectStagePacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient)
{
#ifdef LITHTECH_MODERN
	// M-B40: a message of a connection that has no client.
	if (!pClient)
		return LT_OK;

#endif
	if (pPacket->ReadType((DBYTE)0) == 0)
		pClient->m_PuttingIntoWorldStage = PUTTINGINTOWORLD_LOADEDWORLD;
	else
		pClient->m_PuttingIntoWorldStage = PUTTINGINTOWORLD_PRELOADED;

	return LT_OK;
}


// The client data for OnClientEnterWorld. Client 0x449200, server
// 0x1001e99e.
static DRESULT OnHelloPacket(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient)
{
#ifdef LITHTECH_MODERN
	// M-B40: a message of a connection that has no client.
	if (!pClient)
		return LT_OK;

	// M-B40: free the data of a hello that came before. The length must
	// not be more than the message has.
	if ((pClient->m_ClientFlags & CFLAG_GOTHELLO) && pClient->m_ClientDataLen)
	{
		delete [] (char*)pClient->m_pClientData;
		pClient->m_pClientData = DNULL;
	}

	pClient->m_ClientDataLen = pPacket->ReadType((D_WORD)0);
	if ((int)pClient->m_ClientDataLen > pPacket->BytesLeft())
		pClient->m_ClientDataLen = (pPacket->BytesLeft() > 0) ? pPacket->BytesLeft() : 0;

	if (pClient->m_ClientDataLen)
#else
	pClient->m_ClientDataLen = pPacket->ReadType((D_WORD)0);
	if (pClient->m_ClientDataLen)
#endif
	{
		pClient->m_pClientData = new char[pClient->m_ClientDataLen];
		pPacket->ReadRaw(pClient->m_pClientData, (D_WORD)pClient->m_ClientDataLen);
	}

	pClient->m_ClientFlags |= CFLAG_GOTHELLO;
	return LT_OK;
}
