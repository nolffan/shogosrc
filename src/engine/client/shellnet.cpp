// shellnet.cpp -- package P10 (src/engine/SPLIT.md).
// Client.exe 0x455bf0..0x45992f (39 functions and 3 COMDATs).
//------------------------------------------------------------------
//
//	FILE	  : shellnet.cpp
//
//	PURPOSE	  : The packets from the server to the client: the
//              handler table and the handlers, and the CClientShell
//              functions of the connection (CNetHandler).
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (client/src/shellnet.cpp) where the code is the same.
//              The RETURN_ERROR strings give the Shogo names. The file
//              starts at Client 0x455bf0 (0x455be0 is shellbind.cpp)
//              and ends at 0x45992f (0x459940 is the message object
//              helper of smoveabstract.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "de_objects.h"
#include "de_world.h"
#include "console.h"
#include "filemgr.h"
#include "packet.h"
#include "packetdefs.h"
#include "netmgr.h"
#include "objectmgr.h"
#include "clientshell_de.h"
#include "huffman.h"
#include "soundmgr.h"
#include "sprite.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// The setup of a new client object (the 3.x InternalObjectSetup).
// clientde_impl.cpp and setupobject.cpp have the same definition.
struct InternalObjectSetup
{
	FileRef				m_Filename;			// +0x00
	FileRef				m_SkinName;			// +0x0c
	ObjectCreateStruct	*m_pSetup;			// +0x18
};

// ClientRecord: clientmgr.h.

// What the client keeps for each sound file ID (the 3.x FileIDInfo).
// 10 bytes (the bank of the server, servermgr.h m_FileIDInfoBank).
struct FileIDInfo
{
	DBYTE			m_nChangeFlags;			// +0x00
	DBYTE			m_Unknown_0x1;
	D_WORD			m_wSoundPlaySoundFlags;	// +0x02
	DBYTE			m_nSoundPriority;		// +0x04
	DBYTE			m_Unknown_0x5;
	D_WORD			m_nSoundOuterRadius;	// +0x06
	DBYTE			m_nSoundInnerRadius;	// +0x08
};

#define FILEIDINFOF_SOUNDPLAYSOUNDFLAGS	1
#define FILEIDINFOF_SOUNDPRIORITY		2
#define FILEIDINFOF_RADIUS				4

// The light grid of the main world (MainWorld +0x08; name ours). One
// byte for each cell, LIGHTGRID_CELLSIZE units a side.
struct LightGrid
{
	DBYTE			*m_pData;				// +0x00
	DDWORD			m_Unknown_0x4;			// +0x04 not known
	DDWORD			m_XSize;				// +0x08 (also the Y stride)
	DDWORD			m_YSize;				// +0x0c
	DDWORD			m_ZSize;				// +0x10
	DDWORD			m_ZStride;				// +0x14
	DVector			m_Origin;				// +0x18
};

#define LIGHTGRID_CELLSIZE		400.0f

// A portal of the world BSP (WorldBsp +0x5c; 0x24 bytes; name ours).
struct WorldPortal
{
	DBYTE			m_Unknown_0x0[6];
	D_WORD			m_Flags;				// +0x06
	DBYTE			m_Unknown_0x8[0x24 - 8];
};

// A model (model.cpp). Only the fields that this file uses.
struct ModelAnimView
{
	DDWORD			m_Unknown_0x0;
	DDWORD			m_AnimTime;				// +0x04 the length of the animation
	DBYTE			m_Unknown_0x8[0x74 - 8];
};

struct ModelView
{
	DBYTE			m_Unknown_0x0[0x44];
	DDWORD			m_Flags;				// +0x44 bit 0: used (the preload list)
	DBYTE			m_Unknown_0x48[0xf4 - 0x48];
	ModelAnimView	*m_Anims;				// +0xf4
	DDWORD			m_nAnims;				// +0xf8
};

// A shared texture (the flags are the first field).
struct SharedTextureView
{
	DDWORD			m_Flags;				// +0x00 bit 0: used (the preload list)
};

// The sound manager and its sound instances (soundmgr.cpp): soundmgr.h.

// clientmgr.cpp, c_unknown.cpp (cdecl; names ours).
DRESULT		cm_AddObjectToClientWorld(CClientMgr *pClientMgr, D_WORD objectID, InternalObjectSetup *pSetup, LTObject **ppObject, BOOL bMove, BOOL bRotate);	// Client 0x40f7a0
DRESULT		cm_RemoveObject(CClientMgr *pClientMgr, LTObject *pObject);	// Client 0x40f930

// clientshell.cpp (cdecl; name ours). Client 0x410ce0.
void		cs_UnloadWorld(CClientShell *pShell);

// client_filemgr.cpp (names ours). Client 0x4044e0, 0x404050.
void*		cfm_GetFileIdentifier(ClientFileMgr *pMgr, FileRef *pRef, int typeCode);

// setupobject.cpp. Client 0x455660, 0x455a40 (spr_Load 0x4554c0: sprite.h).
DRESULT		LoadModel(CClientMgr *pClientMgr, FileRef *pFilename, Model **ppModel);
DRESULT		so_ExtraInit(CClientMgr *pClientMgr, LTObject *pObject, InternalObjectSetup *pSetup, BOOL bLocalFromServer);

// animtracker.cpp: animtracker.h.

// model.cpp (the 3.x name). Client 0x4353b0.
void		model_Delete(Model *pModel);

// impl_common.cpp: the compressed vectors and rotations (names ours).
void		ic_ReadCompPos(CPacket *pPacket, DVector *pPos, MainWorld *pWorld);	// Client 0x428f20
void		ic_ReadCompRotation(CPacket *pPacket, DRotation *pRot);			// Client 0x429750
void		ic_ReadYRotation(CPacket *pPacket, DRotation *pRot);				// Client 0x429fa0

// om_CreateAttachment: objectmgr.h.

// parse_world_info.cpp (name ours). Client 0x440390: uncompresses
// the packet with the table.
BOOL		ct_UncompressPacket(CCompressTable *pTable, CPacket *pPacket);

// render.cpp (the 3.x predict.cpp names). Client 0x4412b0, 0x441420.
void		pd_OnObjectMove(CClientShell *pShell, LTObject *pObject, DVector *pNewPos, BOOL bNew, BOOL bTeleport);
void		pd_OnObjectRotate(CClientShell *pShell, LTObject *pObject, DRotation *pNewRot, BOOL bNew, BOOL bSnap);

// console.cpp (a memory stream; Client 0x460720).
DStream*	streamsim_MemStream();

// The console variables (consolecommands.cpp).
extern int	g_CV_DebugPackets;			// Client 0x48b24c "DebugPackets"
extern int	g_CV_UpdateRate;			// Client 0x48274c "UpdateRate"

#define CLIENT_NETMGR(pMgr)		((CNetMgr*)(pMgr)->m_NetMgr)
#define CLIENT_OBJMGR(pMgr)		((ObjectMgr*)(pMgr)->m_ObjectMgr)

// The client shell of the game (the C view).
#define CLIENT_SHELLDE(pMgr)	((ClientShellDE*)(pMgr)->m_pClientShell)


// ------------------------------------------------------------------ //
// Defines.
// ------------------------------------------------------------------ //

// The change flags of an object in the update packet.
#define CF_NEWOBJECT		(1<<0)
#define CF_POSITION			(1<<1)
#define CF_ROTATION			(1<<2)
#define CF_FLAGS			(1<<3)
#define CF_SCALE			(1<<4)
#define CF_MODELINFO		(1<<5)
#define CF_COLORINFO		(1<<6)
#define CF_ATTACHMENTS		(1<<8)
#define CF_TELEPORT			(1<<9)
#define CF_SNAPROTATION		(1<<10)

// The unguaranteed update: the flags in the object ID.
#define UUF_POS				0x4000
#define UUF_ROT				0x8000
#define UUF_COMPROT			0x2000
#define UUF_ANIMINFO		0x1000
#define UUF_IDMASK			0x0FFF

// The sub packets of the update packet without object flags.
#define UPDATESUB_PLAYSOUND		0
#define UPDATESUB_SOUNDOBJECT	1
#define UPDATESUB_OBJECTREMOVES	3

// The preload list packet.
#define PRELOADTYPE_START		0
#define PRELOADTYPE_END			1
#define PRELOADTYPE_MODEL		2
#define PRELOADTYPE_TEXTURE		3
#define PRELOADTYPE_SPRITE		4
#define PRELOADTYPE_SOUND		5

// The compression table packet.
#define CTABLE_START			0
#define CTABLE_UPDATE			1
#define CTABLE_END				2
#define NUM_CTABLES				2

// The version of the net protocol.
#define LT_NETVERSION			5

// The color of the connection messages.
#define NETMSG_COLOR			CONRGB(100, 100, 250)

#define FILE_SERVERFILE			2

// Retail writes only the low word of FileRef::m_FileID (16-bit stores,
// Client 0x458367). The original field was probably a D_WORD.
#define FILEREF_ID(ref)			(*(D_WORD*)&(ref).m_FileID)

#define MAX_SKYOBJECTS			30


// ------------------------------------------------------------------ //
// The handlers.
// ------------------------------------------------------------------ //

static DRESULT OnYourIDPacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnLoadWorldPacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnUnloadWorldPacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnMessageGroupPacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnUpdatePacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnUpdatePacket_C(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnUnguaranteedUpdatePacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnUnguaranteedUpdatePacket_C(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnMessagePacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnChangeObjectFilenamesPacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnConsoleVar(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnSkyDef(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnInstantSpecialEffect(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnClientObjectID(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnPortalFlagsPacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnLightGridPacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnPreloadListPacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnNetProtocolVersionPacket(CClientShell *pShell, CPacket *pPacket);
static DRESULT OnCTablePacket(CClientShell *pShell, CPacket *pPacket);

static DRESULT UnpackObjectChange(CClientShell *pShell, D_WORD changeFlags, LTObject *pObject, CPacket *pPacket);
static DRESULT SwitchModelAnim(CClientShell *pShell, LTObject *pObject, DDWORD animIndex, DDWORD animTime, BOOL bAllowTransition, BOOL bAllowReset);
static void PrintPacketDebugInfo(LTObject *pObject, DDWORD flags);
static DRESULT ReadNewObjectInfo(CPacket *pPacket, InternalObjectSetup *pStruct, CPacket *pSFXData);
static DRESULT ReadPlaySound(CClientShell *pShell, CPacket *pPacket);
static DRESULT ReadSoundSubPacket(CClientShell *pShell, CPacket *pPacket, D_WORD objectID, D_WORD flags);
static DRESULT ReadNewSoundInfo(CClientShell *pShell, CPacket *pPacket, PlaySoundInfo *pPlaySoundInfo, FileRef *pFileRef, float *pfOffsetTime);
static DRESULT ReadObjectRemoves(CClientShell *pShell, CPacket *pPacket);
static DRESULT ReadEndPacket(CClientShell *pShell, CPacket *pPacket);
static void RelightWorld(WorldBsp *pBsp, LightGrid *pGrid);


// The server to client handler table. Client 0x48c6b0.
ShellPacketHandler g_ShellHandlers[256];


// ------------------------------------------------------------------ //
// CClientShell: the CNetHandler functions.
// ------------------------------------------------------------------ //

// Client 0x455bf0.
int CClientShell::NewConnectionNotify(CBaseConn *id, int bIsLocal)
{
	if (m_pServerConn)
		return FALSE;

	m_pServerConn = id;
	m_Unknown_0x7c = TRUE;
	return TRUE;
}


// Client 0x455c10.
void CClientShell::DisconnectNotify(CBaseConn *id)
{
	ClientShellDE *pShell;

	con_Printf(NETMSG_COLOR, 1, "Disconnected from server");
	m_pServerConn = DNULL;

	pShell = CLIENT_SHELLDE(m_pClientMgr);
	if (pShell)
		pShell->OnEvent(pShell, LTEVENT_DISCONNECT, 0);
}


// Client 0x455c50.
void CClientShell::HandleUnknownPacket(CPacket *pPacket, DBYTE senderAddr[4], D_WORD senderPort)
{
}


// Client 0x455c60.
void InitShellNetHandlers()
{
	memset(g_ShellHandlers, 0, sizeof(g_ShellHandlers));

	g_ShellHandlers[SMSG_YOURID] = OnYourIDPacket;
	g_ShellHandlers[SMSG_LOADWORLD] = OnLoadWorldPacket;
	g_ShellHandlers[SMSG_UNLOADWORLD] = OnUnloadWorldPacket;
	g_ShellHandlers[SMSG_UPDATE] = OnUpdatePacket;
	g_ShellHandlers[SMSG_UPDATE_C] = OnUpdatePacket_C;
	g_ShellHandlers[SMSG_UNGUARANTEEDUPDATE] = OnUnguaranteedUpdatePacket;
	g_ShellHandlers[SMSG_UNGUARANTEEDUPDATE_C] = OnUnguaranteedUpdatePacket_C;
	g_ShellHandlers[SMSG_MESSAGE] = OnMessagePacket;
	g_ShellHandlers[SMSG_PACKETGROUP] = OnMessageGroupPacket;
	g_ShellHandlers[SMSG_CHANGEOBJECTFILENAMES] = OnChangeObjectFilenamesPacket;
	g_ShellHandlers[SMSG_CONSOLEVAR] = OnConsoleVar;
	g_ShellHandlers[SMSG_SKYDEF] = OnSkyDef;
	g_ShellHandlers[SMSG_INSTANTSPECIALEFFECT] = OnInstantSpecialEffect;
	g_ShellHandlers[SMSG_CLIENTOBJECTID] = OnClientObjectID;
	g_ShellHandlers[SMSG_PORTALFLAGS] = OnPortalFlagsPacket;
	g_ShellHandlers[SMSG_UNKNOWN20] = OnLightGridPacket;
	g_ShellHandlers[SMSG_PRELOADLIST] = OnPreloadListPacket;
	g_ShellHandlers[SMSG_NETPROTOCOLVERSION] = OnNetProtocolVersionPacket;
	g_ShellHandlers[SMSG_CTABLE] = OnCTablePacket;
}


// ------------------------------------------------------------------ //
// The packet handlers.
// ------------------------------------------------------------------ //

// Client 0x455d30.
static DRESULT OnYourIDPacket(CClientShell *pShell, CPacket *pPacket)
{
	pShell->m_ClientID = pPacket->ReadType((D_WORD)0);
	pShell->m_bLocal = pPacket->ReadType((DBYTE)0);
	con_Printf(NETMSG_COLOR, 1, "Got ID packet (%d)", pShell->m_ClientID);
	return DE_OK;
}


// Client 0x455e50.
// NEAR: register order only (eax/edx swap in the inline WriteType).
// Tried: DoWriteType, m_Data.GetArray()[0], the WriteType before the
// message ID store, a cast of the written value, the 3.x early return
// (8 bytes shorter), and in packet.h `m_MaxDataLen > m_Pos + sizeof(T)`
// (the registers stay; the jump becomes jbe). Also (cs-near-7): the
// operator CPacket* for the store, the WriteType or both, an inline
// helper for the ID store, a DBYTE local for the written value, the
// DoWriteType body written out, `CPacketRef pOut; pOut = packet_Get();`
// (also with the CPacket* cast), packet_Get().m_pPacket.
// CClientMgr::StartShell (Client 0x40de50) has the same swap.
static DRESULT OnLoadWorldPacket(CClientShell *pShell, CPacket *pPacket)
{
	DRESULT dResult;

	pShell->m_Unknown_0x8c = 0xFFFF;
	dResult = pShell->DoLoadWorld(pPacket, FALSE);
	if (dResult == DE_OK)
	{
		CPacketRef pOut = (CPacket*)packet_Get();

		pOut->m_Data[0] = CMSG_CONNECTSTAGE;
		pOut->WriteType((DBYTE)0);
		CLIENT_NETMGR(pShell->m_pClientMgr)->SendPacket(pOut, pShell->m_pServerConn, 0x80);
	}

	return dResult;
}


// Client 0x455f70.
static DRESULT OnUnloadWorldPacket(CClientShell *pShell, CPacket *pPacket)
{
	pShell->m_Unknown_0x8c = 0xFFFF;
	cs_UnloadWorld(pShell);
	return DE_OK;
}


// Client 0x455f90.
static DRESULT OnMessageGroupPacket(CClientShell *pShell, CPacket *pPacket)
{
	D_WORD subLen;
	DBYTE packetID;
	DRESULT dResult;
	CPacketRef pSubPacket = (CPacket*)packet_Get();

	while ((int)pPacket->m_DataLen - pPacket->m_Pos > 0)
	{
		subLen = pPacket->ReadType((DBYTE)0);
		if ((int)subLen > (int)pPacket->m_DataLen - pPacket->m_Pos)
		{
			cm_SetupError(pShell->m_pClientMgr, DE_INVALIDSERVERPACKET);
			RETURN_ERROR_PARAM(1, OnMessageGroupPacket, DE_INVALIDSERVERPACKET, "invalid packet");
		}

		if (subLen == 0)
			return DE_OK;

		pSubPacket->Init(subLen, PACKET_DEFAULTSIZE);
		pPacket->ReadRaw(pSubPacket->m_Data.GetArray(), subLen);
		pSubPacket->m_DataLen = subLen;
		pSubPacket->m_Pos = 1;

		packetID = pSubPacket->m_Data[0] & PACKETID_MASK;
		if (g_ShellHandlers[packetID])
		{
			dResult = g_ShellHandlers[packetID](pShell, pSubPacket);
			if (dResult != DE_OK)
				return dResult;
		}
	}

	return DE_OK;
}


// The object part of an update packet (the 3.x name; inline in
// OnUpdatePacket).
inline DRESULT ReadObjectSubPacket(CClientShell *pShell, CPacket *pPacket, D_WORD objectID, D_WORD flags)
{
	DRESULT dResult;
	LTObject *pObject;
	ClientRecord *pRecord;
	ClientShellDE *pClientShell;

	ObjectCreateStruct createStruct;
	CPacketRef pSFXData;
	InternalObjectSetup objectSetup;
	D_WORD bNewObject;

	pSFXData = packet_Get();
	objectSetup.m_pSetup = &createStruct;
	pObject = DNULL;

	bNewObject = flags & CF_NEWOBJECT;
	if (bNewObject)
	{
		// Get rid of a previous object, if there is one.
		if (objectID == 0xFFFF)
		{
			pObject = DNULL;
		}
		else
		{
			pRecord = cm_FindRecord(pShell->m_pClientMgr, objectID);
			if (pRecord && pRecord->m_pRecordData)
			{
				if (pRecord->m_nRecordType == RECORDTYPE_LTOBJECT)
					cm_RemoveObject(pShell->m_pClientMgr, (LTObject*)pRecord->m_pRecordData);
				else
					GetSoundMgr()->KillSound((CSoundInstance*)pRecord->m_pRecordData);
			}
		}

		INIT_OBJECTCREATESTRUCT(createStruct);
		ReadNewObjectInfo(pPacket, &objectSetup, pSFXData);

		dResult = cm_AddObjectToClientWorld(pShell->m_pClientMgr, objectID, &objectSetup, &pObject,
			!(flags & CF_POSITION), !(flags & CF_ROTATION));
		if (dResult != DE_OK)
			return dResult;
	}
	else
	{
		pObject = cm_FindObject(pShell->m_pClientMgr, objectID);
		if (!pObject)
		{
			cm_SetupError(pShell->m_pClientMgr, DE_INVALIDSERVERPACKET);
			RETURN_ERROR(1, ReadObjectSubPacket, DE_INVALIDSERVERPACKET);
		}
	}

	if (pObject)
	{
		dResult = UnpackObjectChange(pShell, flags, pObject, pPacket);
		if (dResult != DE_OK)
			return dResult;

		// A new object with special effect data: tell the client shell.
		if (bNewObject)
		{
			if (pSFXData->m_DataLen > 0)
			{
				pClientShell = CLIENT_SHELLDE(pShell->m_pClientMgr);
				if (pClientShell)
				{
					pSFXData->m_Pos = 1;
					pShell->m_pClientMgr->SetupPacketIO(pSFXData);
					pClientShell->SpecialEffectNotify(pClientShell, (HLOCALOBJ)pObject, (HMESSAGEREAD)&pSFXData->m_Msg);
				}
			}
		}
	}

	return DE_OK;
}


// Client 0x456170.
// NEAR: the inline budget: retail expands only the ReadType<D_WORD> of
//       the object id and calls the other ReadType sites; our build
//       also expands the second ReadType of the flags (1293 bytes,
//       retail 1038). The inline ReadObjectSubPacket (the 3.x form)
//       gives the out-of-line ObjectCreateStruct constructor
//       (0x4577f0), CPacketRef::operator= (0x459860) and ~CPacketRef
//       (0x4463b0) of retail. Tried: the object id read in
//       ReadObjectSubPacket, as an argument, the 3.x reads of the
//       sound sub-packet, flags & CF_NEWOBJECT tested two times,
//       BytesLeft() for the loop test. DoReadType for the object id
//       expands more, not less. Tried (cs-near-7): an inline
//       pShell->m_pClientMgr accessor in the cm_SetupError call of this
//       function (1204 bytes, but the ObjectCreateStruct constructor
//       and the temporary's Release are then expanded, not called), the
//       same accessor at all uses, the first use, the last use or the
//       error use in ReadObjectSubPacket (no change or worse),
//       pSFXData->GetMsg(), BytesLeft() for the pSFXData test, an inline
//       m_GameTime accessor (no change).
static DRESULT OnUpdatePacket(CClientShell *pShell, CPacket *pPacket)
{
	D_WORD flags, objectID;
	DRESULT dResult;
	DBYTE subType, b;
	LTObject *pObject;
	ClientRecord *pRecord;
	ClientShellDE *pClientShell;

	if (g_CV_DebugPackets > 3)
	{
		con_WhitePrintf("Update packet with game time %f", pShell->m_GameTime);
		con_WhitePrintf("");
	}

	dResult = OnMessageGroupPacket(pShell, pPacket);
	if (dResult != DE_OK)
		return dResult;

	while ((int)pPacket->m_DataLen - pPacket->m_Pos > 0)
	{
		flags = pPacket->ReadType((DBYTE)0);
		if (flags & 0x80)
			flags |= pPacket->ReadType((DBYTE)0) << 8;

		if (flags)
		{
			dResult = ReadObjectSubPacket(pShell, pPacket, pPacket->ReadType((D_WORD)0), flags);
			if (dResult != DE_OK)
				return dResult;
		}
		else
		{
			subType = pPacket->ReadType((DBYTE)0);
			if (subType == UPDATESUB_PLAYSOUND)
			{
				dResult = ReadPlaySound(pShell, pPacket);
				if (dResult != DE_OK)
					return dResult;
			}
			else if (subType == UPDATESUB_SOUNDOBJECT)
			{
				b = pPacket->ReadType((DBYTE)0);
				dResult = ReadSoundSubPacket(pShell, pPacket, pPacket->ReadType((D_WORD)0), b);
				if (dResult != DE_OK)
					return dResult;
			}
			else if (subType == UPDATESUB_OBJECTREMOVES)
			{
				dResult = ReadObjectRemoves(pShell, pPacket);
				if (dResult != DE_OK)
					return dResult;
			}
			else
			{
				cm_SetupError(pShell->m_pClientMgr, DE_INVALIDSERVERPACKET);
				RETURN_ERROR(1, OnUpdatePacket, DE_INVALIDSERVERPACKET);
			}
		}
	}

	return DE_OK;
}


// Inline wrappers of the compressed reads of impl_common.cpp (names
// ours; 3.x has CLTMessage_Read_Client::ReadCompPos and
// CLTMessage_Read::ReadCompLTRotation). In Client.exe the call out of
// an inline function takes one expansion of the inline budget of the
// caller (packet.h, the inline order). With these wrappers,
// UnpackObjectChange and ReadPlaySound call and expand ReadType at the
// same sites as retail.
inline void shell_ReadCompPos(CPacket *pPacket, DVector *pPos, MainWorld *pWorld)
{
	ic_ReadCompPos(pPacket, pPos, pWorld);
}

inline void shell_ReadCompRotation(CPacket *pPacket, DRotation *pRot)
{
	ic_ReadCompRotation(pPacket, pRot);
}


// Client 0x456580. The rotation of the object is read through
// shell_ReadCompRotation, the rotation of an attachment is not.
// The calls and the expanded ReadType copies are as retail (13 and 12).
// nNodes and i are DDWORDs (DBYTEs keep nNodes in bl and a stack slot),
// and animTime is a DDWORD (a DBYTE goes to a stack slot). Identical
// from 0x456580 to 0x456e3e (the function list also has a row at
// 0x45658a, `push ebp` in the prologue; nothing refers to it).
static DRESULT UnpackObjectChange(CClientShell *pShell, D_WORD changeFlags, LTObject *pObject, CPacket *pPacket)
{
	DVector newPos, newScale;
	DRotation newRot;
	DVector offset;
	DRotation rotationOffset;
	DDWORD nodeIndex;
	DRESULT dResult;
	D_WORD childID;
	DBYTE colorInfo[2];
	DBYTE animIndex;
	DDWORD animTime;
	DDWORD nNodes, i;
	ModelInstance *pInst;
	Attachment *pAttachment, *pNext;
	ObjectMgr *pObjMgr;

	// Do some debug output.
	PrintPacketDebugInfo(pObject, changeFlags);

	// Automatically teleport new objects.
	if (changeFlags & CF_NEWOBJECT)
		changeFlags |= CF_TELEPORT;

	if (changeFlags & CF_MODELINFO)
	{
		if (pObject->m_ObjectType == OT_MODEL)
		{
			animIndex = pPacket->ReadType((DBYTE)0);
			animTime = pPacket->ReadType((DBYTE)0);
			dResult = SwitchModelAnim(pShell, pObject, animIndex, animTime, !(changeFlags & CF_NEWOBJECT), TRUE);
			if (dResult != DE_OK)
				return dResult;
		}
		else if (pObject->m_ObjectType == OT_SPRITE)
		{
			((SpriteInstance*)pObject)->m_ClipperPoly = pPacket->ReadType((DDWORD)0);
		}
	}

	if (changeFlags & CF_FLAGS)
	{
		pObject->m_Flags = pPacket->ReadType((D_WORD)0) | (pObject->m_Flags & 0xFFFF0000);
		pObject->m_UserFlags = pPacket->ReadType((DDWORD)0);
	}

	if (changeFlags & CF_COLORINFO)
	{
		colorInfo[0] = pPacket->ReadType((DBYTE)0);
		colorInfo[1] = pPacket->ReadType((DBYTE)0);
		pObject->m_ColorR = pShell->m_Unknown_0x04[colorInfo[0] & 0xF];
		pObject->m_ColorG = pShell->m_Unknown_0x04[colorInfo[0] >> 4];
		pObject->m_ColorB = pShell->m_Unknown_0x04[colorInfo[1] & 0xF];
		pObject->m_ColorA = pShell->m_Unknown_0x04[colorInfo[1] >> 4];

		if (pObject->m_ObjectType == OT_LIGHT)
		{
			((DynamicLight*)pObject)->m_LightRadius = (float)pPacket->ReadType((D_WORD)0);

			// Relocate the light (if the scale does not do it).
			if (!(changeFlags & CF_SCALE))
				cm_RelinkLight(pShell->m_pClientMgr, pObject);
		}
	}

	if (changeFlags & CF_SCALE)
	{
		newScale.x = pPacket->ReadType(0.0f);
		newScale.y = pPacket->ReadType(0.0f);

		if (pObject->m_ObjectType == OT_SPRITE)
			newScale.z = 1.0f;
		else
			newScale.z = pPacket->ReadType(0.0f);

		cm_ScaleObject(pShell->m_pClientMgr, pObject, &newScale);
	}

	if (changeFlags & (CF_POSITION|CF_TELEPORT))
	{
		if (pObject->m_Flags & FLAG_FULLPOSITIONRES)
		{
			newPos.x = pPacket->ReadType(0.0f);
			newPos.y = pPacket->ReadType(0.0f);
			newPos.z = pPacket->ReadType(0.0f);
		}
		else
		{
			shell_ReadCompPos(pPacket, &newPos, pShell->m_pWorld);
		}

		pd_OnObjectMove(pShell, pObject, &newPos, changeFlags & CF_NEWOBJECT, changeFlags & CF_TELEPORT);
	}

	if (changeFlags & (CF_ROTATION|CF_SNAPROTATION))
	{
		if (pObject->m_Flags & FLAG_FULLPOSITIONRES)
		{
			newRot.m_Vec.x = pPacket->ReadType(0.0f);
			newRot.m_Vec.y = pPacket->ReadType(0.0f);
			newRot.m_Vec.z = pPacket->ReadType(0.0f);
			newRot.m_Spin = pPacket->ReadType(0.0f);
		}
		else
		{
			shell_ReadCompRotation(pPacket, &newRot);
		}

		pd_OnObjectRotate(pShell, pObject, &newRot, changeFlags & CF_NEWOBJECT, changeFlags & (CF_TELEPORT|CF_SNAPROTATION));
	}

	if (changeFlags & CF_ATTACHMENTS)
	{
		// Remove its attachments.
		pObjMgr = CLIENT_OBJMGR(pShell->m_pClientMgr);
		pAttachment = pObject->m_Attachments;
		while (pAttachment)
		{
			pNext = pAttachment->m_pNext;
			sb_Free(&pObjMgr->m_AttachmentBank, pAttachment);
			pAttachment = pNext;
		}
		pObject->m_Attachments = DNULL;

		while ((childID = pPacket->ReadType((D_WORD)0)) != 0xFFFF)
		{
#ifdef LITHTECH_MODERN
			// M-B91 (docs/MODERN.md): the message ends before the end mark.
			// Without this test the loop does not stop.
			if (pPacket->BytesLeft() <= 0)
			{
				cm_SetupError(pShell->m_pClientMgr, DE_INVALIDSERVERPACKET);
				RETURN_ERROR(1, UnpackObjectChange, DE_INVALIDSERVERPACKET);
			}

#endif
			nodeIndex = pPacket->ReadType((DDWORD)0);
			offset.x = pPacket->ReadType(0.0f);
			offset.y = pPacket->ReadType(0.0f);
			offset.z = pPacket->ReadType(0.0f);
			ic_ReadCompRotation(pPacket, &rotationOffset);

			om_CreateAttachment(CLIENT_OBJMGR(pShell->m_pClientMgr), pObject, childID,
				nodeIndex, &offset, &rotationOffset, DNULL);
		}

		if (pObject->m_ObjectType == OT_MODEL)
		{
			pInst = (ModelInstance*)pObject;

			if (pInst->m_pHiddenNodes)
			{
				dfree(pInst->m_pHiddenNodes);
				pInst->m_pHiddenNodes = DNULL;
			}

			nNodes = pPacket->ReadType((DBYTE)0);
			if (nNodes > 0)
			{
				pInst->m_pHiddenNodes = (DBYTE*)dalloc(nNodes + 1);
				for (i=0; i < nNodes; i++)
				{
					pInst->m_pHiddenNodes[i] = pPacket->ReadType((DBYTE)0);
				}
				pInst->m_pHiddenNodes[nNodes] = 0xFF;
			}
		}
	}

	return DE_OK;
}


// Client 0x456e40. Bit 7 of animIndex is the loop flag. `& ~0x80`
// gives the `and cl,0x7f` of retail (Blood II has the same code); the
// DBYTE cast keeps the shift of the loop test.
static DRESULT SwitchModelAnim(CClientShell *pShell, LTObject *pObject, DDWORD animIndex, DDWORD animTime, BOOL bAllowTransition, BOOL bAllowReset)
{
	LTAnimTracker *pTracker;
	ModelView *pModel;
	ModelAnimView *pAnim;
	BOOL bTransition;

	DDWORD iAnim;

	pTracker = &((ModelInstance*)pObject)->m_AnimTracker;

	bTransition = (pObject->m_Flags & FLAG_ANIMTRANSITION) && bAllowTransition;

	pModel = (ModelView*)pTracker->m_pModel;
	iAnim = animIndex & ~0x80;
	if (iAnim >= pModel->m_nAnims)
	{
		cm_SetupError(pShell->m_pClientMgr, DE_INVALIDSERVERPACKET);
		RETURN_ERROR_PARAM(1, SwitchModelAnim, DE_INVALIDSERVERPACKET, "Invalid animation index");
	}

	pAnim = &pModel->m_Anims[iAnim];

	// Don't reset if they don't want.
	if (!bAllowReset && iAnim == (DDWORD)((ModelAnimView*)pTracker->m_Unknown_0x30 - pModel->m_Anims))
		return DE_OK;

	if ((DBYTE)(animIndex >> 7) & 1)
		pTracker->m_wFlags |= 2;
	else
		pTracker->m_wFlags &= ~2;

	trk_SetCurAnim(pTracker, iAnim, bTransition);
	cm_OnModelAnimChange(pShell->m_pClientMgr, pObject);
	trk_SetCurTime(pTracker, (pAnim->m_AnimTime * animTime) / 255, bTransition);

	return DE_OK;
}


// Client 0x456f60.
static void PrintPacketDebugInfo(LTObject *pObject, DDWORD flags)
{
	if (g_CV_DebugPackets == 2)
	{
		con_WhitePrintf("");
		con_WhitePrintf("ObjectID: %d, type %d, flags %d", pObject->m_ObjectID, pObject->m_ObjectType, flags);

		if (flags & CF_NEWOBJECT)
			con_WhitePrintf("CF_NEWOBJECT");

		if (flags & CF_POSITION)
			con_WhitePrintf("CF_POSITION");

		if (flags & CF_ROTATION)
			con_WhitePrintf("CF_ROTATION");

		if (flags & CF_FLAGS)
			con_WhitePrintf("CF_FLAGS");

		if (flags & CF_SCALE)
			con_WhitePrintf("CF_SCALE");

		if (flags & CF_MODELINFO)
			con_WhitePrintf("CF_MODELINFO");

		if (flags & CF_COLORINFO)
			con_WhitePrintf("CF_COLORINFO");

		if (flags & CF_ATTACHMENTS)
			con_WhitePrintf("CF_ATTACHMENTS");
	}
	else if (g_CV_DebugPackets == 1)
	{
		if (flags & CF_NEWOBJECT)
		{
			con_WhitePrintf("");
			con_WhitePrintf("ObjectID: %d, type: %d, flags %d", pObject->m_ObjectID, pObject->m_ObjectType, flags);
			con_WhitePrintf("CF_NEWOBJECT");
		}
	}
}


// Client 0x457070. bSFXMessage is a DDWORD (retail tests it as a dword).
static DRESULT ReadNewObjectInfo(CPacket *pPacket, InternalObjectSetup *pStruct, CPacket *pSFXData)
{
	DBYTE objectType, longSFXMark;
	DDWORD bSFXMessage;

	objectType = pPacket->ReadType((DBYTE)0);
	bSFXMessage = objectType & 0x40;
	longSFXMark = objectType & 0x80;
	objectType &= 0x3F;

	if (bSFXMessage)
	{
		if (longSFXMark)
			pSFXData->m_DataLen = pPacket->ReadType((D_WORD)0);
		else
			pSFXData->m_DataLen = pPacket->ReadType((DBYTE)0);
	}
	else
	{
		pSFXData->m_DataLen = 0;
	}

#ifdef LITHTECH_MODERN
	// M-B91: not more than the message has. pSFXData has the size of one
	// packet.
	if ((int)pSFXData->m_DataLen > (int)pPacket->BytesLeft())
		pSFXData->m_DataLen = ((int)pPacket->BytesLeft() > 0) ? (D_WORD)pPacket->BytesLeft() : 0;

#endif
	if (pSFXData->m_DataLen)
	{
		pPacket->ReadRaw(&pSFXData->m_Data.GetArray()[1], pSFXData->m_DataLen);
		pSFXData->m_DataLen++;
	}

	pStruct->m_Filename.m_FileType = FILE_SERVERFILE;
	if (objectType == OT_WORLDMODEL)
	{
		strncpy(pStruct->m_pSetup->m_Filename, pPacket->ReadStringPtr(), MAX_CS_FILENAME_LEN);
#ifdef LITHTECH_MODERN
		pStruct->m_pSetup->m_Filename[MAX_CS_FILENAME_LEN] = 0;	// M-B91
#endif
	}
	else if (objectType == OT_CONTAINER)
	{
		strncpy(pStruct->m_pSetup->m_Filename, pPacket->ReadStringPtr(), MAX_CS_FILENAME_LEN);
#ifdef LITHTECH_MODERN
		pStruct->m_pSetup->m_Filename[MAX_CS_FILENAME_LEN] = 0;	// M-B91
#endif
		pStruct->m_pSetup->m_ContainerCode = pPacket->ReadType((D_WORD)0);
	}
	else if (objectType == OT_MODEL)
	{
		FILEREF_ID(pStruct->m_Filename) = pPacket->ReadType((D_WORD)0);
		FILEREF_ID(pStruct->m_SkinName) = pPacket->ReadType((D_WORD)0);
		pStruct->m_Filename.m_FileType = FILE_SERVERFILE;
		pStruct->m_SkinName.m_FileType = FILE_SERVERFILE;
	}
	else if (objectType == OT_SPRITE)
	{
		FILEREF_ID(pStruct->m_Filename) = pPacket->ReadType((D_WORD)0);
		pStruct->m_Filename.m_FileType = FILE_SERVERFILE;
	}

	pStruct->m_pSetup->m_ObjectType = objectType;
	return DE_OK;
}


// Client 0x457410.
// The calls and the expanded ReadType copies are as retail
// (shell_ReadCompPos). bLocalOverride is a DDWORD (retail keeps it in a
// stack slot; a DBOOL gets a byte register), and the position copy is
// VEC_COPY (the struct copy adds the offset to the pointer first).
static DRESULT ReadPlaySound(CClientShell *pShell, CPacket *pPacket)
{
	PlaySoundInfo playSoundInfo;
	FileRef playSoundFileRef;
	DDWORD bLocalOverride;
	FileIDInfo *pFileIDInfo, fileIDInfoNew;
	LTObject *pClientObject;

	PLAYSOUNDINFO_INIT(playSoundInfo);

	playSoundFileRef.m_FileType = FILE_SERVERFILE;
	FILEREF_ID(playSoundFileRef) = pPacket->ReadType((D_WORD)0);

	// Get the saved fileid info structure...
	pFileIDInfo = pShell->GetClientFileIDInfo(playSoundFileRef.m_FileID);
	if (!pFileIDInfo)
		pFileIDInfo = &fileIDInfoNew;

	pFileIDInfo->m_nChangeFlags = pPacket->ReadType((DBYTE)0);

	if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_SOUNDPLAYSOUNDFLAGS)
		pFileIDInfo->m_wSoundPlaySoundFlags = pPacket->ReadType((D_WORD)0);

	playSoundInfo.m_dwFlags = pFileIDInfo->m_wSoundPlaySoundFlags | PLAYSOUND_CLIENT;
	bLocalOverride = (playSoundInfo.m_dwFlags >> 11) & 1;

	if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_SOUNDPRIORITY)
		pFileIDInfo->m_nSoundPriority = pPacket->ReadType((DBYTE)0);

	playSoundInfo.m_nPriority = pFileIDInfo->m_nSoundPriority;

	if (playSoundInfo.m_dwFlags & (PLAYSOUND_AMBIENT|PLAYSOUND_3D))
	{
		if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_RADIUS)
		{
			pFileIDInfo->m_nSoundOuterRadius = pPacket->ReadType((D_WORD)0);
			pFileIDInfo->m_nSoundInnerRadius = pPacket->ReadType((DBYTE)0);
		}

		playSoundInfo.m_fOuterRadius = (float)pFileIDInfo->m_nSoundOuterRadius;
		playSoundInfo.m_fInnerRadius = (float)pFileIDInfo->m_nSoundInnerRadius * playSoundInfo.m_fOuterRadius / 255.0f;
	}

	if (playSoundInfo.m_dwFlags & PLAYSOUND_CTRL_VOL)
		playSoundInfo.m_nVolume = pPacket->ReadType((DBYTE)0);
	else
		playSoundInfo.m_nVolume = 100;

	if (playSoundInfo.m_dwFlags & (PLAYSOUND_AMBIENT|PLAYSOUND_3D))
	{
		if (!bLocalOverride)
		{
			shell_ReadCompPos(pPacket, &playSoundInfo.m_vPosition, pShell->m_pWorld);
		}
		else
		{
			pClientObject = (LTObject*)pShell->m_Unknown_0xac;
			if (pClientObject)
			{
				VEC_COPY(playSoundInfo.m_vPosition, pClientObject->m_Pos);
			}
			else
			{
				VEC_INIT(playSoundInfo.m_vPosition);
			}
		}
	}

	pShell->m_pClientMgr->PlaySound(&playSoundInfo, &playSoundFileRef, 0.0f);
	return DE_OK;
}


// Client 0x457800.
static DRESULT ReadSoundSubPacket(CClientShell *pShell, CPacket *pPacket, D_WORD objectID, D_WORD flags)
{
	CSoundInstance *pSoundInst;
	ClientRecord *pRecord;
	FileRef fileRef;
	float fOffsetTime;
	PlaySoundInfo playSoundInfo;

	pSoundInst = DNULL;

	if (flags & CF_NEWOBJECT)
	{
		// Get rid of a previous sound, if there is one.
		if (objectID != 0xFFFF)
		{
			pRecord = cm_FindRecord(pShell->m_pClientMgr, objectID);
			if (pRecord && pRecord->m_pRecordData)
			{
				if (pRecord->m_nRecordType == RECORDTYPE_LTOBJECT)
					cm_RemoveObject(pShell->m_pClientMgr, (LTObject*)pRecord->m_pRecordData);
				else
					GetSoundMgr()->KillSound((CSoundInstance*)pRecord->m_pRecordData);
			}
		}

		ReadNewSoundInfo(pShell, pPacket, &playSoundInfo, &fileRef, &fOffsetTime);
		playSoundInfo.m_hSound = (HSOUNDDE)objectID;
	}
	else
	{
		pRecord = cm_FindRecord(pShell->m_pClientMgr, objectID);
		if (pRecord && pRecord->m_pRecordData && pRecord->m_nRecordType == RECORDTYPE_SOUND)
			pSoundInst = (CSoundInstance*)pRecord->m_pRecordData;
	}

	// The object of the sound moved.
	if (flags & CF_POSITION)
	{
		ic_ReadCompPos(pPacket, &playSoundInfo.m_vPosition, pShell->m_pWorld);
		if (pSoundInst)
			pSoundInst->SetPosition(&playSoundInfo.m_vPosition, FALSE);
	}

	if (flags & CF_NEWOBJECT)
		g_pClientMgr->PlaySound(&playSoundInfo, &fileRef, fOffsetTime);

	return DE_OK;
}


// Client 0x457940.
// The ReadType calls and copies are at the retail sites. As in
// ReadPlaySound, bLocalOverride is a DDWORD. The frame object is read
// from the shell for each part of the position (the 3.x form, no local):
// then pShell gets ebx and bLocalOverride a stack slot, as in retail.
static DRESULT ReadNewSoundInfo(CClientShell *pShell, CPacket *pPacket, PlaySoundInfo *pPlaySoundInfo, FileRef *pFileRef, float *pfOffsetTime)
{
	DDWORD bLocalOverride;
	FileIDInfo *pFileIDInfo, fileIDInfoNew;
	DDWORD dwOffsetTime;

	PLAYSOUNDINFO_INIT(*pPlaySoundInfo);

	pFileRef->m_FileType = FILE_SERVERFILE;
	FILEREF_ID(*pFileRef) = pPacket->ReadType((D_WORD)0);

	// Get the saved fileid info structure...
	pFileIDInfo = pShell->GetClientFileIDInfo(pFileRef->m_FileID);
	if (!pFileIDInfo)
		pFileIDInfo = &fileIDInfoNew;

	pFileIDInfo->m_nChangeFlags = pPacket->ReadType((DBYTE)0);

	if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_SOUNDPLAYSOUNDFLAGS)
		pFileIDInfo->m_wSoundPlaySoundFlags = pPacket->ReadType((D_WORD)0);

	pPlaySoundInfo->m_dwFlags = pFileIDInfo->m_wSoundPlaySoundFlags;
	bLocalOverride = (pPlaySoundInfo->m_dwFlags >> 11) & 1;

	if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_SOUNDPRIORITY)
		pFileIDInfo->m_nSoundPriority = pPacket->ReadType((DBYTE)0);

	pPlaySoundInfo->m_nPriority = pFileIDInfo->m_nSoundPriority;

	if (pPlaySoundInfo->m_dwFlags & (PLAYSOUND_AMBIENT|PLAYSOUND_3D))
	{
		if (pFileIDInfo->m_nChangeFlags & FILEIDINFOF_RADIUS)
		{
			pFileIDInfo->m_nSoundOuterRadius = pPacket->ReadType((D_WORD)0);
			pFileIDInfo->m_nSoundInnerRadius = pPacket->ReadType((DBYTE)0);
		}

		pPlaySoundInfo->m_fOuterRadius = (float)pFileIDInfo->m_nSoundOuterRadius;
		pPlaySoundInfo->m_fInnerRadius = (float)pFileIDInfo->m_nSoundInnerRadius * pPlaySoundInfo->m_fOuterRadius / 255.0f;
	}

	if (pPlaySoundInfo->m_dwFlags & PLAYSOUND_CTRL_VOL)
		pPlaySoundInfo->m_nVolume = pPacket->ReadType((DBYTE)0);
	else
		pPlaySoundInfo->m_nVolume = 100;

	if (pPlaySoundInfo->m_dwFlags & PLAYSOUND_TIMESYNC)
	{
		dwOffsetTime = pPacket->ReadType((DBYTE)0);
		if (dwOffsetTime == 0xFF)
			dwOffsetTime = pPacket->ReadType((DDWORD)0);

		*pfOffsetTime = dwOffsetTime * 0.001f;
	}
	else
	{
		*pfOffsetTime = 0.0f;
	}

	if (bLocalOverride)
	{
		if (pShell->m_Unknown_0xac)
		{
			VEC_COPY(pPlaySoundInfo->m_vPosition, ((LTObject*)pShell->m_Unknown_0xac)->m_Pos);
		}
		else
		{
			VEC_INIT(pPlaySoundInfo->m_vPosition);
		}
	}

	return DE_OK;
}


// Client 0x457d80.
static DRESULT ReadObjectRemoves(CClientShell *pShell, CPacket *pPacket)
{
	CClientMgr *pClientMgr;
	D_WORD id;
	ClientRecord *pRecord;

	pClientMgr = pShell->m_pClientMgr;

	// Remove all the objects listed here.
	while (pPacket->BytesLeft() > 0)
	{
		id = pPacket->ReadType((D_WORD)0);

		if (g_CV_DebugPackets == 1)
			con_WhitePrintf("Remove id %d", id);

		pRecord = cm_FindRecord(pClientMgr, id);
		if (pRecord && pRecord->m_pRecordData)
		{
			if (pRecord->m_nRecordType == RECORDTYPE_LTOBJECT)
				cm_RemoveObject(pClientMgr, (LTObject*)pRecord->m_pRecordData);
			else
				GetSoundMgr()->KillSound((CSoundInstance*)pRecord->m_pRecordData);
		}
	}

	return DE_OK;
}


// Client 0x457e90.
static DRESULT OnUpdatePacket_C(CClientShell *pShell, CPacket *pPacket)
{
	if (!pShell->m_Unknown_0x5c[0])
	{
		RETURN_ERROR_PARAM(1, OnUpdatePacket_C, DE_INVALIDSERVERPACKET, "Missing compression table");
	}

	if (ct_UncompressPacket((CCompressTable*)pShell->m_Unknown_0x5c[0], pPacket))
		return OnUpdatePacket(pShell, pPacket);

	RETURN_ERROR_PARAM(1, OnUpdatePacket_C, DE_INVALIDSERVERPACKET, "No room to uncompress");
}


// Client 0x457f30.
static DRESULT OnUnguaranteedUpdatePacket(CClientShell *pShell, CPacket *pPacket)
{
	D_WORD id;
	DRESULT dResult;
	LTObject *pObject;
	DVector pos;
	DRotation rot;
	DBYTE animIndex;

	if (pShell->m_pWorld)
	{
		dResult = OnMessageGroupPacket(pShell, pPacket);
		if (dResult != DE_OK)
			return dResult;

		while (pPacket->BytesLeft() > 0)
		{
			id = pPacket->ReadType((D_WORD)0);
			if (id == 0xFFFF)
			{
				dResult = ReadEndPacket(pShell, pPacket);
				if (dResult != DE_OK)
					return dResult;
			}
			else
			{
				pObject = cm_FindObject(pShell->m_pClientMgr, id & UUF_IDMASK);

				if (id & UUF_POS)
				{
					ic_ReadCompPos(pPacket, &pos, pShell->m_pWorld);
					if (pObject)
						pd_OnObjectMove(pShell, pObject, &pos, FALSE, FALSE);
				}

				if (id & UUF_ROT)
				{
					ic_ReadYRotation(pPacket, &rot);
					if (pObject)
						pd_OnObjectRotate(pShell, pObject, &rot, FALSE, FALSE);
				}
				else if (id & UUF_COMPROT)
				{
					ic_ReadCompRotation(pPacket, &rot);
					if (pObject)
						pd_OnObjectRotate(pShell, pObject, &rot, FALSE, FALSE);
				}

				if (id & UUF_ANIMINFO)
				{
					animIndex = pPacket->ReadType((DBYTE)0);
					if (pObject && pObject->m_ObjectType == OT_MODEL)
						SwitchModelAnim(pShell, pObject, animIndex, 0, TRUE, FALSE);
				}
			}
		}
	}

	return DE_OK;
}


// Client 0x458160.
static DRESULT ReadEndPacket(CClientShell *pShell, CPacket *pPacket)
{
	float newTime;

	newTime = pPacket->ReadType(0.0f);
	if (newTime > pShell->m_GameTime)
		pShell->m_GameTime = newTime;

	// The server period: the console variable (frame time deltas are
	// too jittery).
	*((float*)&pShell->m_Unknown_0x30[1]) = 1.0f / g_CV_UpdateRate;
	return DE_OK;
}


// Client 0x458200.
static DRESULT OnUnguaranteedUpdatePacket_C(CClientShell *pShell, CPacket *pPacket)
{
	if (!pShell->m_Unknown_0x5c[1])
	{
		RETURN_ERROR_PARAM(1, OnUnguaranteedUpdatePacket_C, DE_INVALIDSERVERPACKET, "Missing compression table");
	}

	if (ct_UncompressPacket((CCompressTable*)pShell->m_Unknown_0x5c[1], pPacket))
		return OnUnguaranteedUpdatePacket(pShell, pPacket);

	RETURN_ERROR_PARAM(1, OnUnguaranteedUpdatePacket_C, DE_INVALIDSERVERPACKET, "No room to uncompress");
}


// The last byte of a packet (the message id), as NOLF's
// ReadByteFromEnd, with a return in each arm (name ours). The template
// CPacket::ReadTypeFromEnd puts the id in another register. s_net.cpp
// has the same helper for the server's OnMessagePacket.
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

// Client 0x4582a0.
// The helper above stores the id in the dead slot of pPacket and lets
// the compiler load the client manager two times, as retail. Earlier
// forms with a CClientMgr local (needed with ReadTypeFromEnd) kept the
// client manager in edi.
static DRESULT OnMessagePacket(CClientShell *pShell, CPacket *pPacket)
{
	DBYTE msgID;

	// The message ID is the last byte.
	msgID = sn_ReadByteFromEnd(pPacket);

	pShell->m_pClientMgr->SetupPacketIO(pPacket);
	CLIENT_SHELLDE(pShell->m_pClientMgr)->OnMessage(CLIENT_SHELLDE(pShell->m_pClientMgr), msgID, (HMESSAGEREAD)&pPacket->m_Msg);
	return DE_OK;
}


// Client 0x458310.
static DRESULT OnChangeObjectFilenamesPacket(CClientShell *pShell, CPacket *pPacket)
{
	ObjectCreateStruct createStruct;
	InternalObjectSetup objectSetup;
	D_WORD objectID;
	LTObject *pObject;

	INIT_OBJECTCREATESTRUCT(createStruct);
	objectSetup.m_pSetup = &createStruct;

	objectID = pPacket->ReadType((D_WORD)0);
	FILEREF_ID(objectSetup.m_Filename) = pPacket->ReadType((D_WORD)0);
	objectSetup.m_Filename.m_FileType = FILE_SERVERFILE;
	FILEREF_ID(objectSetup.m_SkinName) = pPacket->ReadType((D_WORD)0);
	objectSetup.m_SkinName.m_FileType = FILE_SERVERFILE;

	pObject = cm_FindObject(pShell->m_pClientMgr, objectID);
	if (pObject)
		return so_ExtraInit(pShell->m_pClientMgr, pObject, &objectSetup, FALSE);

	return DE_OK;
}


// Client 0x458510.
static DRESULT OnConsoleVar(CClientShell *pShell, CPacket *pPacket)
{
	char *pName, *pValue;

	pName = pPacket->ReadStringPtr();
	pValue = pPacket->ReadStringPtr();
	cc_SetConsoleVariable(&pShell->m_pClientMgr->m_ServerConsoleMirror, pName, pValue);
	return DE_OK;
}


// Client 0x458550.
static DRESULT OnSkyDef(CClientShell *pShell, CPacket *pPacket)
{
	D_WORD nSkyObjects, i;

	pPacket->ReadRaw(pShell->m_pClientMgr->m_ShellNet_0xcf4, sizeof(SkyDef));

	nSkyObjects = pPacket->ReadType((D_WORD)0);
	if (nSkyObjects > MAX_SKYOBJECTS)
	{
		cm_SetupError(pShell->m_pClientMgr, DE_INVALIDSERVERPACKET);
		RETURN_ERROR_PARAM(1, OnSkyDef, DE_ERROR, "invalid packet");
	}

	memset(pShell->m_pClientMgr->m_Unknown_0xcb4, 0xFF, sizeof(D_WORD) * MAX_SKYOBJECTS);
	for (i=0; i < nSkyObjects; i++)
	{
		((D_WORD*)pShell->m_pClientMgr->m_Unknown_0xcb4)[i] = pPacket->ReadType((D_WORD)0);
	}

	return DE_OK;
}


// Client 0x4586f0.
static DRESULT OnInstantSpecialEffect(CClientShell *pShell, CPacket *pPacket)
{
	ClientShellDE *pClientShell;

	pClientShell = CLIENT_SHELLDE(pShell->m_pClientMgr);
	if (pClientShell)
	{
		pShell->m_pClientMgr->SetupPacketIO(pPacket);
		pClientShell->SpecialEffectNotify(pClientShell, DNULL, (HMESSAGEREAD)&pPacket->m_Msg);
	}

	return DE_OK;
}


// Client 0x458730.
static DRESULT OnClientObjectID(CClientShell *pShell, CPacket *pPacket)
{
	pShell->m_Unknown_0x8c = pPacket->ReadType((D_WORD)0);
	return DE_OK;
}


// Client 0x4587e0.
static DRESULT OnPortalFlagsPacket(CClientShell *pShell, CPacket *pPacket)
{
	D_WORD index;
	DBYTE flags;
	WorldBsp *pBsp;

	if (pShell->m_pWorld)
	{
		index = pPacket->ReadType((D_WORD)0);

		pBsp = pShell->m_pWorld->m_pWorldBsp;
		if (index < pBsp->m_nUnknown_0x60)
		{
			flags = pPacket->ReadType((DBYTE)0);
			((WorldPortal*)pShell->m_pWorld->m_pWorldBsp->m_Unknown_0x5c)[index].m_Flags = flags;
		}
		else
		{
			cm_SetupError(pShell->m_pClientMgr, DE_INVALIDSERVERPACKET);
			RETURN_ERROR(1, OnPortalFlagsPacket, DE_INVALIDSERVERPACKET);
		}
	}

	return DE_OK;
}


// The world of the client shell (name ours). This inline accessor
// replaces pShell->m_pWorld at each use in OnLightGridPacket and spends
// inline budget, so that the first ReadType<float> stays a call.
inline MainWorld* sn_GetWorld(CClientShell *pShell) {return pShell->m_pWorld;}

// Client 0x458960. The server changes the light of the world in a
// sphere (the light grid and the vertex colors; names ours).
// The cell position in a DVector gives the retail frame (0x38 bytes);
// the cell index written out three times gives the retail registers.
// NEAR: (649 bytes, the same size; 3 instructions) in the y loop retail
//       stores the integer-to-float temporary before it loads
//       m_ZSize; ours loads m_ZSize first. Tried (cs-near-7): scalar fy
//       or fz with the DVector, a float array for the position, a cast
//       on y, m_Origin.y first in the sum, `(DDWORD)m_ZSize`, a
//       z-first test, separate declarations of x, y and z, a DDWORD
//       amount, a pCell local in other forms.
//       Before (cs-near-6 and earlier): an inline wrapper of
//       RelightWorld, an inline helper that reads the position, the sum
//       in z, y, x order, an accessor for the grid only, a no-call
//       inline member (CPacket::GetMsg) after the reads, no fx, fy, fz
//       locals.
static DRESULT OnLightGridPacket(CClientShell *pShell, CPacket *pPacket)
{
	DVector pos;
	float radius, dist;
	DVector cellPos;
	LightGrid *pGrid;
	DDWORD x, y, z;
	DBYTE amount;

	pos.x = pPacket->ReadType(0.0f);
	pos.y = pPacket->ReadType(0.0f);
	pos.z = pPacket->ReadType(0.0f);
	radius = pPacket->ReadType(0.0f);

	if (sn_GetWorld(pShell))
	{
		pGrid = (LightGrid*)sn_GetWorld(pShell)->m_Unknown_0x8;

		for (x=0; x < pGrid->m_XSize; x++)
		{
			cellPos.x = x * LIGHTGRID_CELLSIZE + pGrid->m_Origin.x;
			for (y=0; y < pGrid->m_YSize; y++)
			{
				cellPos.y = y * LIGHTGRID_CELLSIZE + pGrid->m_Origin.y;
				for (z=0; z < pGrid->m_ZSize; z++)
				{
					cellPos.z = z * LIGHTGRID_CELLSIZE + pGrid->m_Origin.z;

					dist = (float)sqrt((cellPos.x - pos.x) * (cellPos.x - pos.x) + (cellPos.y - pos.y) * (cellPos.y - pos.y) + (cellPos.z - pos.z) * (cellPos.z - pos.z));
					if (dist < radius)
					{
						amount = (DBYTE)(dist / radius * 255.0f);
						if (amount >= pGrid->m_pData[z * pGrid->m_ZStride + y * pGrid->m_XSize + x])
							pGrid->m_pData[z * pGrid->m_ZStride + y * pGrid->m_XSize + x] = 0;
						else
							pGrid->m_pData[z * pGrid->m_ZStride + y * pGrid->m_XSize + x] -= amount;
					}
				}
			}
		}

		RelightWorld(sn_GetWorld(pShell)->m_pWorldBsp, pGrid);
	}

	return DE_OK;
}


// Client 0x458bf0. Sets the light of each vertex of the world from the
// light grid (trilinear; names ours).
// The form of w_DoLightLookup (clientde_impl.cpp, Client 0x405470):
// the eight grid values in a float array first, then the blend in the
// order y, x, z through a[] and b[].
// The three cell indexes in an array (the srv-near-4 form) give the
// retail frame: ix no longer shares the slot of the int-to-float
// temporary.
// NEAR: (595 bytes, the same size; 3 instructions) retail keeps the
//       vertex pointer at the color byte (`add edi,0x5b`, m_Vertex at
//       [edi-0x17]); ours keeps it at m_Vertex. Tried: the index
//       expression in the other order (no change), a vertex pointer
//       that moves with j (worse), fz for the z fraction as in
//       w_DoLightLookup (worse), DDWORD ix, iy, iz (no change).
//       Tried (cs-near-7, with the array): the color store through
//       pPoly->m_Vertices[j], also the m_Vertex read, pVert set again
//       before the store, a DBYTE pointer to the color.
static void RelightWorld(WorldBsp *pBsp, LightGrid *pGrid)
{
	DDWORD i, j;
	WorldPoly *pPoly;
	SPolyVertex *pVert;
	DVector pos, vInv;
	int ii[3];
	DBYTE *pData;
	float s[8], a[2], b[2];

	for (i=0; i < pBsp->m_nPolies; i++)
	{
		pPoly = pBsp->m_Polies[i];
		for (j=0; j < pPoly->m_nVertices; j++)
		{
			pVert = &pPoly->m_Vertices[j];

			VEC_SUB(pos, pVert->m_Vertex->m_Vec, pGrid->m_Origin);
			VEC_MULSCALAR(pos, pos, (1.0f / LIGHTGRID_CELLSIZE));

			ii[0] = (int)pos.x;
			ii[1] = (int)pos.y;
			ii[2] = (int)pos.z;

			pos.x -= (float)floor(pos.x);
			pos.y -= (float)floor(pos.y);
			pos.z -= (float)floor(pos.z);
			vInv.x = 1.0f - pos.x;
			vInv.y = 1.0f - pos.y;
			vInv.z = 1.0f - pos.z;

			pData = &pGrid->m_pData[ii[2] * pGrid->m_ZStride + ii[1] * pGrid->m_XSize + ii[0]];
			s[0] = pData[pGrid->m_XSize];
			s[1] = pData[pGrid->m_XSize + 1];
			s[2] = pData[0];
			s[3] = pData[1];
			pData += pGrid->m_ZStride;
			s[4] = pData[pGrid->m_XSize];
			s[5] = pData[pGrid->m_XSize + 1];
			s[6] = pData[0];
			s[7] = pData[1];

			a[0] = s[2] * vInv.y;
			a[0] = a[0] + s[0] * pos.y;
			a[1] = s[3] * vInv.y;
			a[1] = a[1] + s[1] * pos.y;
			b[0] = a[0] * vInv.x;
			b[0] = b[0] + a[1] * pos.x;
			a[0] = s[6] * vInv.y;
			a[0] = a[0] + s[4] * pos.y;
			a[1] = s[7] * vInv.y;
			a[1] = a[1] + s[5] * pos.y;
			b[1] = a[0] * vInv.x;
			b[1] = b[1] + a[1] * pos.x;
			pVert->m_Color[3] = (DBYTE)(b[0] * vInv.z + b[1] * pos.z);
		}
	}
}


// Client 0x458e50.
// NEAR: the ReadType calls and copies are at the retail sites. One
//       virtual call uses eax where retail uses edx (the AddRef of
//       pOut). `CPacketRef pOut(packet_Get())` removes the temporary.
static DRESULT OnPreloadListPacket(CClientShell *pShell, CPacket *pPacket)
{
	DBYTE type;
	FileRef fileRef;
	DLink *pCur, *pNext, *pHead;
	ModelView *pModel;
	LTObject *pObject;
	Sprite *pSprite;
	SharedTextureView *pTexture;
	void *pIdent;

	fileRef.m_FileType = FILE_SERVERFILE;
	type = pPacket->ReadType((DBYTE)0);
	switch (type)
	{
		case PRELOADTYPE_START:
		{
			// Untag everything.
			pHead = &pShell->m_pClientMgr->m_Models;
			for (pCur=pHead->m_pNext; pCur != pHead; pCur=pCur->m_pNext)
			{
				((ModelView*)pCur->m_pData)->m_Flags &= ~1;
			}

			cm_UntagAllTextures(pShell->m_pClientMgr);
			GetSoundMgr()->ClearSoundBufferFlags();
		}
		break;

		case PRELOADTYPE_END:
		{
			GetSoundMgr()->RemoveServerSounds();

			// Tag the models of the objects of the server.
			pHead = &CLIENT_OBJMGR(pShell->m_pClientMgr)->m_ObjectLists[OT_MODEL].m_Head;
			for (pCur=pHead->m_pNext; pCur != pHead; pCur=pCur->m_pNext)
			{
				pObject = (LTObject*)pCur->m_pData;
				if (pObject->m_ObjectID == INVALID_OBJECTID)
					((ModelView*)((ModelInstance*)pObject)->m_AnimTracker.m_pModel)->m_Flags |= 1;
			}

			// Free the models that are not tagged.
			pHead = &pShell->m_pClientMgr->m_Models;
			pCur = pHead->m_pNext;
			while (pCur != pHead)
			{
				pNext = pCur->m_pNext;
				pModel = (ModelView*)pCur->m_pData;
				if (!(pModel->m_Flags & 1))
				{
					dl_Remove((DLink*)pModel);
					model_Delete((Model*)pModel);
				}
				pCur = pNext;
			}

			CPacketRef pOut = (CPacket*)packet_Get();
			pOut->m_Data[0] = CMSG_CONNECTSTAGE;
			pOut->WriteType((DBYTE)1);
			CLIENT_NETMGR(pShell->m_pClientMgr)->SendPacket(pOut, pShell->m_pServerConn, 0x80);
		}
		break;

		case PRELOADTYPE_MODEL:
		{
			while (pPacket->BytesLeft() > 0)
			{
				FILEREF_ID(fileRef) = pPacket->ReadType((D_WORD)0);
				if (LoadModel(pShell->m_pClientMgr, &fileRef, (Model**)&pModel) == DE_OK)
					pModel->m_Flags |= 1;
			}
		}
		break;

		case PRELOADTYPE_TEXTURE:
		{
			while (pPacket->BytesLeft() > 0)
			{
				FILEREF_ID(fileRef) = pPacket->ReadType((D_WORD)0);
				pTexture = (SharedTextureView*)cm_GetSharedTexture(pShell->m_pClientMgr, &fileRef);
				if (pTexture)
					pTexture->m_Flags |= 1;
			}
		}
		break;

		case PRELOADTYPE_SPRITE:
		{
			while (pPacket->BytesLeft() > 0)
			{
				FILEREF_ID(fileRef) = pPacket->ReadType((D_WORD)0);
				spr_Load(pShell->m_pClientMgr, &fileRef, &pSprite);
			}
		}
		break;

		case PRELOADTYPE_SOUND:
		{
			while (pPacket->BytesLeft() > 0)
			{
				FILEREF_ID(fileRef) = pPacket->ReadType((D_WORD)0);
				pIdent = cfm_GetFileIdentifier(pShell->m_pClientMgr->m_hFileMgr, &fileRef, 4);
				if (pIdent)
					GetSoundMgr()->GetSoundBuffer((ClientFileIdent*)pIdent, FALSE);
			}
		}
		break;
	}

	return DE_OK;
}


// Client 0x459310.
static DRESULT OnNetProtocolVersionPacket(CClientShell *pShell, CPacket *pPacket)
{
	DDWORD version;

	version = pPacket->ReadType((DDWORD)0);
	if (version == LT_NETVERSION)
		return DE_OK;

	cm_SetupError(pShell->m_pClientMgr, LT_INVALIDNETVERSION, LT_NETVERSION, version);
	RETURN_ERROR(1, OnNetProtocolVersionPacket, LT_INVALIDNETVERSION);
}


// Client 0x4593e0.
static DRESULT OnCTablePacket(CClientShell *pShell, CPacket *pPacket)
{
	DBYTE type, index;
	DBYTE buf[1024];
	DDWORD len;

	type = pPacket->ReadType((DBYTE)0);
	index = pPacket->ReadType((DBYTE)0);
	if (index >= NUM_CTABLES)
	{
		RETURN_ERROR_PARAM(1, OnCTablePacket, DE_INVALIDSERVERPACKET, "invalid index");
	}

	if (type == CTABLE_START)
	{
		if (pShell->m_Unknown_0x5c[index])
		{
			RETURN_ERROR_PARAM(1, OnCTablePacket, DE_INVALIDSERVERPACKET, "duplicate CTABLE_START");
		}

		pShell->m_Unknown_0x5c[index] = new CCompressTable;
		pShell->m_Unknown_0x54[index] = streamsim_MemStream();
		if (!pShell->m_Unknown_0x5c[index] || !pShell->m_Unknown_0x54[index])
		{
			RETURN_ERROR(1, OnCTablePacket, DE_OUTOFMEMORY);
		}
	}
	else if (type == CTABLE_UPDATE)
	{
		if (!pShell->m_Unknown_0x5c[index] || !pShell->m_Unknown_0x54[index])
		{
			RETURN_ERROR_PARAM(1, OnCTablePacket, DE_INVALIDSERVERPACKET, "invalid CTABLE_UPDATE");
		}

		len = pPacket->m_DataLen - pPacket->m_Pos;
		pPacket->ReadRaw(buf, (D_WORD)len);
		((DStream*)pShell->m_Unknown_0x54[index])->Write(buf, len);
	}
	else if (type == CTABLE_END)
	{
		if (!pShell->m_Unknown_0x5c[index] || !pShell->m_Unknown_0x54[index])
		{
			RETURN_ERROR_PARAM(1, OnCTablePacket, DE_INVALIDSERVERPACKET, "invalid CTABLE_END");
		}

		((DStream*)pShell->m_Unknown_0x54[index])->SeekTo(0);
		if (!((CCompressTable*)pShell->m_Unknown_0x5c[index])->Load((DStream*)pShell->m_Unknown_0x54[index]))
		{
			RETURN_ERROR_PARAM(1, OnCTablePacket, DE_INVALIDSERVERPACKET, "invalid table in CTABLE_END");
		}
	}
	else
	{
		RETURN_ERROR_PARAM(1, OnCTablePacket, DE_INVALIDSERVERPACKET, "invalid type");
	}

	return DE_OK;
}


// ------------------------------------------------------------------ //
// CClientShell functions.
// ------------------------------------------------------------------ //

// Client 0x459710. The handler comes from the table twice (no local):
// then the compiler keeps packetID in a stack slot, as retail.
DRESULT CClientShell::ProcessPackets()
{
	DBYTE packetID;
	DRESULT dResult;
	CPacketRef pPacket = (CPacket*)packet_Get();

	CLIENT_NETMGR(m_pClientMgr)->StartGettingPackets();
	while (CLIENT_NETMGR(m_pClientMgr)->GetPacket(pPacket))
	{
		packetID = pPacket->m_Data[0] & PACKETID_MASK;
		if (g_ShellHandlers[packetID])
		{
			dResult = g_ShellHandlers[packetID](this, pPacket);
			if (dResult != DE_OK)
			{
				CLIENT_NETMGR(m_pClientMgr)->EndGettingPackets();
				return dResult;
			}
		}
		else
		{
			// The file transfer packets.
			cfm_ProcessPacket(m_pClientMgr->m_hFileMgr, pPacket);
		}
	}

	CLIENT_NETMGR(m_pClientMgr)->EndGettingPackets();
	return DE_OK;
}


// Client 0x459800.
void CClientShell::SendGoodbye()
{
	CPacketRef pPacket = (CPacket*)packet_Get();

	if (m_pServerConn)
	{
		pPacket->m_Data[0] = CMSG_GOODBYE;
		CLIENT_NETMGR(m_pClientMgr)->SendPacket(pPacket, m_pServerConn, 0x80);
	}
}


// Client 0x459910.
LTObject* CClientShell::GetClientObject()
{
	if (m_Unknown_0x8c == 0xFFFF)
		return DNULL;

	return cm_FindObject(m_pClientMgr, m_Unknown_0x8c);
}


// Client 0x4577f0 (the linker folds it with the other empty
// constructors). The sky definition of the client manager (clientmgr.h).
CSkyDef::CSkyDef()
{
}
