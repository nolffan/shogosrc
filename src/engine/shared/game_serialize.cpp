//------------------------------------------------------------------
//
//	FILE	  : game_serialize.cpp
//
//	PURPOSE	  : Saves the objects of the world to a stream and restores
//              them (ServerDE::SaveObjects and RestoreObjects).
//
//	CREATED	  : For the Shogo engine decompilation.
//
//	NOTE	  : In both binaries. Client.exe 0x4243d0..0x425efa,
//              server.dll 0x1000cb5d..0x1000e20f. The names are from
//              LithTech 3.x (server/src/game_serialize.cpp) where they
//              are known (sm_CreateNextObject, sm_RestoreNextObject,
//              RestoreAttachments and RestoreInterlinks are in the
//              error strings). The layout of the stream is the NOLF
//              layout (version 1113).
//
//              The out of line CPacket and CMoArray<DBYTE> functions
//              at server 0x1000d25c and 0x1000e10c..0x1000e1a8 are
//              COMDATs of the headers (this file is their first user).
//              Client.exe has one: CMoArray<DBYTE>::Init (0x425df0).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "s_client.h"
#include "de_objects.h"
#include "de_world.h"
#include "objectmgr.h"
#include "classmgr.h"
#include "classbind.h"
#include "packet.h"
#include "console.h"
#include "dhashtable.h"
#include "filemgr.h"
#include "interlink.h"
#include "moveobject.h"
#include "smoveabstract.h"
#include "model.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// The internal flags that servermgr.cpp and s_client.cpp also define.
#ifndef IFLAG_HASCLIENTREF
	#define IFLAG_HASCLIENTREF	(1<<7)
#endif
#ifndef IFLAG_INSKY
	#define IFLAG_INSKY			(1<<8)
#endif

// A portal of the world BSP (WorldBsp::m_Unknown_0x5c, 0x24 bytes
// each). The same as in serverde_impl.cpp. Name ours.
struct WorldPortal
{
	char		*m_pName;			// +0x00
	D_WORD		m_Unknown_0x4;		// +0x04 not known
	D_WORD		m_PortalFlags;		// +0x06
	DBYTE		m_Unknown_0x8[0x1c];// +0x08 not known
};

// g_EmptyString: bdefs.h (classmgr.cpp).

// objectmgr.cpp: sets m_SerializeID of all the objects to
// INVALID_SERIALIZEID (name ours). Client 0x43fc00, server 0x1001ad34.
void om_ClearSerializeIDs(ObjectMgr *pMgr);

// om_CreateAttachment: objectmgr.h.

// netmgr.cpp: net_Checksum (netmgr.h). It returns D_WORD, but this
// file uses the return value as a DDWORD: retail does not zero-extend
// it (server 0x1000d20d stores eax as a dword; the load compares the
// low word). Thus the retail declaration in this file returned a
// DDWORD. The cast gives the same call with that return type.
#define gs_Checksum(pData, len)	(((DDWORD (*)(DBYTE*, D_WORD))net_Checksum)((pData), (len)))

// s_object.cpp (the NOLF name). Client 0x449f00, server 0x1001f4bf.
LTObject* sm_FindObject(CServerMgr *pServerMgr, D_WORD objectID);

// s_object.cpp (name from NOLF). Client 0x44a0b0, server 0x1001f5c9.
void sm_SetObjectStateFlags(CServerMgr *pServerMgr, LTObject *pObject, DDWORD flags);

// servermgr.cpp. Client 0x454a00, server 0x10027e09.
DRESULT sm_CheckObjectIntegrity(CServerMgr *pServerMgr);

// servermgr.cpp. Client 0x453770, server 0x100270ca.
DRESULT sm_AddObjectToWorld(CServerMgr *pServerMgr, LPBASECLASS pBaseClass, ClassDef *pClass,
	ObjectCreateStruct *pStruct, D_WORD objectID, float initialUpdateReason, LTObject **ppOut);

// The sky objects changed (name ours). Client 0x446070, server 0x1001d1da.
void sm_MarkSkyChanged(CServerMgr *pServerMgr);

// de_memory.cpp. Client 0x41b880, server 0x10007ea5.
void* dalloc_z(unsigned long size);

// timemgr.cpp. Client 0x464310, server 0x1002b537.
float time_GetTime();

// animtracker.cpp. Client 0x401120, server 0x100010e1; Client
// 0x4010d0, server 0x10001099.

// moveobject.cpp. Client 0x43a880, server 0x1001775b.
BOOL ChangeObjectDimensions(MoveState *pState, DVector *pNewDims, BOOL bPushObjects, BOOL bUnknown);

// classmgr.cpp: inline (server.dll keeps an out of line copy at
// 0x100019d6, its first user is classmgr.cpp; Client.exe expands it).
// The same as in classmgr.cpp and serverde_impl.cpp (to a header at
// integration). Name ours.
inline LPBASECLASS sm_AllocateObjectOfClass(CServerMgr *pServerMgr, ClassDef *pClass)
{
	CClassData *pClassData;
	LPBASECLASS pObject;

	pClassData = (CClassData*)pClass->m_pInternal[pServerMgr->m_ClassMgr.m_ClassIndex];
	pObject = (LPBASECLASS)sb_Allocate(&pClassData->m_ObjectBank);
	pObject->m_hObject = DNULL;
	pObject->m_pFirstAggregate = DNULL;
	pClass->m_ConstructFn(pObject);
	return pObject;
}


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// The version of the save data. Client 0x483190, server 0x100476ac.
DDWORD g_SaveFileVersion = 1113;


// The four results of the object functions.
#define SAV_MORE	0		// The next object follows.
#define SAV_DONE	2		// The list of objects is at its end.


// ------------------------------------------------------------------ //
// Internal helpers.
// ------------------------------------------------------------------ //

static void sm_SaveObjectData(CServerMgr *pServerMgr, LTObject *pObj, DStream *pStream, DDWORD dwParam);
static void sm_SaveAttachments(CServerMgr *pServerMgr, LTObject *pObj, DStream *pStream);
static void sm_SaveInterlinks(CServerMgr *pServerMgr, LTObject *pObj, DStream *pStream);
static DRESULT sm_CreateNextObject(CServerMgr *pServerMgr, DStream *pStream, LTObject **ppObj, DDWORD dwParam);
static DRESULT sm_RestoreNextObject(CServerMgr *pServerMgr, DStream *pStream, LTObject *pObj, DDWORD dwParam);
static DRESULT RestoreAttachments(CServerMgr *pServerMgr, LTObject *pObj, DStream *pStream,
	LTObject **pObjects, int nObjects);
static DRESULT RestoreInterlinks(CServerMgr *pServerMgr, LTObject *pObj, DStream *pStream,
	LTObject **pObjects, int nObjects);


// ------------------------------------------------------------------ //
// Saving.
// ------------------------------------------------------------------ //

// Saves the objects of the list. The objects of the classes with
// CF_ALWAYSLOAD are not saved (the world file loads them). Each saved
// object gets its index as its m_SerializeID; the attachments and the
// links use it. Client 0x4243d0, server 0x1000cb5d.
// No return value: the code does not set eax on either exit.
void sav_SaveObjects(CServerMgr *pServerMgr, DStream *pStream, ObjectList *pList, DDWORD dwParam, DDWORD flags)
{
	LTObject **pObjects;
	int nObjects, i;
	ObjectLink *pLink;
	LTObject *pObj;
	DDWORD nPortals, iPortal, endMarker;
	WorldBsp *pBsp;
	HHashIterator *hIterator;
	LTCommandVar *pVar;
	char bAnyMore;
	char tempStr[204];

	pObjects = (LTObject**)operator new(pList->m_nInList * sizeof(LTObject*));
	if (!pObjects)
		return;

	// Get the objects that are saved.
	nObjects = 0;
	for (pLink=pList->m_pFirstLink; pLink; pLink=pLink->m_pNext)
	{
		pObj = (LTObject*)pLink->m_hObject;

		if (!cb_IsClassFlagSet(pServerMgr->m_ClassMgr.m_pClassModule, pObj->sd->m_pClass, CF_ALWAYSLOAD))
		{
			pObjects[nObjects] = pObj;
			++nObjects;
		}
	}

	// Number them.
	om_ClearSerializeIDs(&pServerMgr->m_ObjectMgr);
	for (i=0; i < nObjects; i++)
		pObjects[i]->m_SerializeID = (D_WORD)i;

	pStream->Write(&g_SaveFileVersion, 4);
	pStream->Write(&nObjects, 4);

	// The time.
	pStream->Write(&pServerMgr->m_nTargetTimeSteps, 4);
	pStream->Write(&pServerMgr->m_TargetTimeBase, 4);
	pStream->Write(&pServerMgr->m_TargetTime, 4);
	pStream->Write(&pServerMgr->m_FrameCode, 4);
	pStream->Write(&pServerMgr->m_GameTimeBase, 4);
	pStream->Write(&pServerMgr->m_GameTime, 4);
	pStream->Write(&pServerMgr->m_TimeOffset, 4);

	// The portal flags.
	if ((flags & 2) && pServerMgr->m_pWorldData)
	{
		pBsp = pServerMgr->m_pWorldData->m_pWorldBsp;

		nPortals = pBsp->m_nUnknown_0x60;
		pStream->Write(&nPortals, 4);

		for (iPortal=0; iPortal < nPortals; iPortal++)
		{
			pStream->Write(&((WorldPortal*)pBsp->m_Unknown_0x5c)[iPortal].m_PortalFlags, 2);
		}
	}
	else
	{
		nPortals = (DDWORD)-1;
		pStream->Write(&nPortals, 4);
	}

	// The console variables.
	if (flags & 1)
	{
		bAnyMore = 1;

		hIterator = hs_GetFirstElement(pServerMgr->m_ConsoleState.m_VarHash);
		while (hIterator)
		{
			pVar = (LTCommandVar*)hs_GetElementUserData(hs_GetNextElement(hIterator));

			pStream->Write(&bAnyMore, 1);

			strncpy(tempStr, pVar->pVarName, 200);
			pStream->WriteString(tempStr);

			strncpy(tempStr, pVar->pStringVal, 200);
			pStream->WriteString(tempStr);
		}
	}

	bAnyMore = 0;
	pStream->Write(&bAnyMore, 1);

	// The objects.
	for (i=0; i < nObjects; i++)
		sm_SaveObjectData(pServerMgr, pObjects[i], pStream, dwParam);

	endMarker = (DDWORD)-1;
	pStream->Write(&endMarker, 4);

	// The attachments and the links.
	for (i=0; i < nObjects; i++)
	{
		sm_SaveAttachments(pServerMgr, pObjects[i], pStream);
		sm_SaveInterlinks(pServerMgr, pObjects[i], pStream);
	}

	bAnyMore = 0;
	pStream->Write(&bAnyMore, 1);

	operator delete(pObjects);
}


// Saves one object: two offsets (the end of the data and the start
// of the game data), the class name, the engine data, then the data
// of the object (MID_SAVEOBJECT) with its size and checksum.
// Client 0x4246d0, server 0x1000ce29.
// NEAR: (Client) one block. Retail expands CPacket::Init but calls
// each CMoArray::SetSize and _InitArray (0x4269e0). Here _InitArray is
// expanded. The CPacketRef operators (CPacket* and ->) at the four
// uses of the special effect packet spend inline budget: with them
// the first SetSize is a call, as in retail. sfm_GetUsedFilename is
// called directly (an inline wrapper around it, used before, gave
// other registers for its arguments). The server copy is identical.
// Tried with no change (srv-near-5, with this form): pPacket->GetMsg()
// for the MID_SAVEOBJECT message; one-call inline wrappers around
// net_Checksum (other registers), hs_GetElementKey and the
// EngineMessageFn call; a two-statement helper for the two packet
// flag stores; an inline helper for the animation index;
// &m_Data[0] (operator[]) in place of GetArray(); a helper for the
// end-offset patch (server worse). Tried before: inline wrappers
// around CPacket::Init, GetPos into dummy, and the header forms listed
// at CPacket::Init (packet.h).

static void sm_SaveObjectData(CServerMgr *pServerMgr, LTObject *pObj, DStream *pStream, DDWORD dwParam)
{
	CPacket *pPacket;
	DDWORD dummy, endFieldPos, i;
	DDWORD skyIndex, animIndex, checksum;
	DBYTE bHasSpecialEffect, bHasClient;
	ModelInstance *pModel;
	char *pStr;

	dummy = 0;

	pPacket = pServerMgr->CreatePacket();
	pPacket->Init(0x2000, 0x400);
	pPacket->m_Flags |= PACKETFLAG_NOREWIND;
	pPacket->m_Unknown3a = 0;

	pStream->GetPos(&endFieldPos);
	pStream->Write(&dummy, 4);

	// The start of the block: the position of the start of the game
	// data (the frame slots need the blocks).
	{
	DDWORD startFieldPos;

	pStream->GetPos(&startFieldPos);
	pStream->Write(&dummy, 4);

	pStream->WriteString(pObj->sd->m_pClass->m_ClassName);

	pStream->Write(&pObj->m_ObjectType, 1);
	pStream->Write(&pObj->m_Flags, 4);
	pStream->Write(&pObj->m_Pos, sizeof(DVector));
	pStream->Write(&pObj->m_Scale, sizeof(DVector));
	pStream->Write(&pObj->m_Rotation, sizeof(DRotation));
	pStream->Write(&pObj->m_UserFlags, 4);

	if (pObj->sd->m_hName)
		pStr = (char*)hs_GetElementKey((HHashElement*)pObj->sd->m_hName, DNULL);
	else
		pStr = g_EmptyString;
	pStream->WriteString(pStr);

	if (pObj->m_ObjectType == OT_WORLDMODEL)
	{
		pStream->WriteString(((WorldModelInstance*)pObj)->m_pWorldData->m_pOriginalBsp->m_WorldName);
	}
	else
	{
		pStr = sfm_GetUsedFilename(&pServerMgr->m_FileMgr, (UsedFile*)pObj->sd->m_pModelFile);
		pStream->WriteString(pStr);
	}

	pStr = sfm_GetUsedFilename(&pServerMgr->m_FileMgr, (UsedFile*)pObj->sd->m_pSkinFile);
	pStream->WriteString(pStr);

	if (pObj->m_ObjectType == OT_LIGHT)
		pStream->Write(&((DynamicLight*)pObj)->m_LightRadius, 4);

	if (pObj->m_ObjectType == OT_CONTAINER)
		pStream->Write(&((ContainerInstance*)pObj)->m_ContainerCode, 2);

	pStream->Write(&pObj->sd->m_NextUpdate, 4);
	pStream->Write(&pObj->m_BPriority, 1);

	// The special effect message.
	bHasSpecialEffect = !!(CPacket*)pObj->sd->m_cSpecialEffectMsg;
	pStream->Write(&bHasSpecialEffect, 1);
	if (bHasSpecialEffect)
	{
		pStream->Write(&pObj->sd->m_cSpecialEffectMsg->m_DataLen, 2);
		pStream->Write(pObj->sd->m_cSpecialEffectMsg->m_Data.GetArray(),
			pObj->sd->m_cSpecialEffectMsg->m_DataLen);
	}

	pStream->Write(&pObj->m_ColorR, 1);
	pStream->Write(&pObj->m_ColorG, 1);
	pStream->Write(&pObj->m_ColorB, 1);
	pStream->Write(&pObj->m_ColorA, 1);

	pStream->Write(&pObj->m_Velocity, sizeof(DVector));
	pStream->Write(&pObj->m_Acceleration, sizeof(DVector));
	pStream->Write(&pObj->m_FrictionCoefficient, 4);
	pStream->Write(&pObj->m_Mass, 4);
	pStream->Write(&pObj->m_ForceIgnoreLimitSqr, 4);
	pStream->Write(&pObj->m_Dims, sizeof(DVector));
	pStream->Write(&pObj->m_InternalFlags, 4);

	// The sky index. The loop does not stop at the first match.
	if (pObj->m_InternalFlags & IFLAG_INSKY)
	{
		skyIndex = 0;
		for (i=0; (D_WORD)i < MAX_SKYOBJECTS; i++)
		{
			if (pServerMgr->m_SkyObjects[i] == pObj->m_ObjectID)
				skyIndex = i;
		}

		pStream->Write(&skyIndex, 2);
	}

	// The animation of a model.
	if (pObj->m_ObjectType == OT_MODEL)
	{
		pModel = (ModelInstance*)pObj;

		animIndex = (ModelAnim*)pModel->m_AnimTracker.m_Cur.m_pAnim - pModel->m_AnimTracker.m_pModel->m_Anims;
		pStream->Write(&animIndex, 4);
		pStream->Write(&pModel->m_AnimTracker.m_Cur.m_Time, 4);
		pStream->Write(&pModel->m_AnimTracker.m_Flags, 2);
	}

	// The client of a player object.
	bHasClient = !!pObj->sd->m_pClient;
	pStream->Write(&bHasClient, 1);
	if (bHasClient)
	{
		pStream->Write(&pObj->sd->m_pClient->m_ClientFlags, 4);
		pStream->WriteString(pObj->sd->m_pClient->m_pName);
	}

	// Write the start of the game data.
	{
		DDWORD curPos;

		pStream->GetPos(&curPos);
		dummy = curPos;
		pStream->SeekTo(startFieldPos);
		pStream->Write(&dummy, 4);
		pStream->SeekTo(dummy);
	}
	}

	// The game data.
	{
	DDWORD curPos;

	pObj->sd->m_pClass->m_EngineMessageFn(pObj->sd->m_pObject, MID_SAVEOBJECT,
		&pPacket->m_Msg, (float)dwParam);

	pStream->Write(&pPacket->m_DataLen, 2);
	pStream->Write(pPacket->m_Data.GetArray(), pPacket->m_DataLen);

	checksum = gs_Checksum(pPacket->m_Data.GetArray(), pPacket->m_DataLen);
	pStream->Write(&checksum, 2);

	// Write the end of the data.
	pStream->GetPos(&curPos);
	dummy = curPos;
	pStream->SeekTo(endFieldPos);
	pStream->Write(&dummy, 4);
	pStream->SeekTo(dummy);
	}

	pPacket->Release();
}


// Saves the attachments of the object to saved objects. The count
// first. Client 0x424ba0, server 0x1000d2b0.
static void sm_SaveAttachments(CServerMgr *pServerMgr, LTObject *pObj, DStream *pStream)
{
	Attachment *pCur;
	LTObject *pAttachedObj;
	DDWORD nAttachments;

	nAttachments = 0;
	for (pCur=pObj->m_Attachments; pCur; pCur=pCur->m_pNext)
	{
		pAttachedObj = sm_FindObject(pServerMgr, pCur->m_nChildID);
		if (pAttachedObj && pAttachedObj->m_SerializeID != INVALID_SERIALIZEID)
			++nAttachments;
	}

	pStream->Write(&nAttachments, 2);

	for (pCur=pObj->m_Attachments; pCur; pCur=pCur->m_pNext)
	{
		pAttachedObj = sm_FindObject(pServerMgr, pCur->m_nChildID);
		if (pAttachedObj && pAttachedObj->m_SerializeID != INVALID_SERIALIZEID)
		{
			pStream->Write(&pCur->m_OffsetPos, sizeof(DVector));
			pStream->Write(&pCur->m_OffsetRot, sizeof(DRotation));
			pStream->Write(&pAttachedObj->m_SerializeID, 2);
			pStream->Write(&pCur->m_iSocket, 4);
		}
	}
}


// Saves the links that the object owns to saved objects (only
// LINKTYPE_INTERLINK and LINKTYPE_CONTAINER). The count first.
// Client 0x424c60, server 0x1000d357.
static void sm_SaveInterlinks(CServerMgr *pServerMgr, LTObject *pObj, DStream *pStream)
{
	DLink *pCur;
	InterLink *pLink;
	DDWORD nLinks;
	D_WORD *pID;
	DBYTE linkType;

	nLinks = 0;
	for (pCur=pObj->sd->m_Links.m_pNext; pCur != &pObj->sd->m_Links; pCur=pCur->m_pNext)
	{
		pLink = (InterLink*)pCur->m_pData;

		if (pLink->m_pOwner != pObj)
			continue;

		if (pLink->m_Type != LINKTYPE_INTERLINK && pLink->m_Type != LINKTYPE_CONTAINER)
			continue;

		if (((LTObject*)pLink->m_pOther)->m_SerializeID != INVALID_SERIALIZEID)
			++nLinks;
	}

	pStream->Write(&nLinks, 2);

	for (pCur=pObj->sd->m_Links.m_pNext; pCur != &pObj->sd->m_Links; pCur=pCur->m_pNext)
	{
		pLink = (InterLink*)pCur->m_pData;

		if (pLink->m_pOwner != pObj)
			continue;

		if (pLink->m_Type != LINKTYPE_INTERLINK && pLink->m_Type != LINKTYPE_CONTAINER)
			continue;

		if (((LTObject*)pLink->m_pOther)->m_SerializeID == INVALID_SERIALIZEID)
			continue;

		pID = &((LTObject*)pLink->m_pOther)->m_SerializeID;
		linkType = (DBYTE)pLink->m_Type;

		pStream->Write(&linkType, 1);
		pStream->Write(pID, 2);
	}
}


// ------------------------------------------------------------------ //
// Restoring.
// ------------------------------------------------------------------ //

// The first object of the list (name ours). As an inline function it
// changes the server code of sav_RestoreObjects.
inline LTObject* gs_GetFirstObject(LTObject **pObjects)
{
	return pObjects[0];
}


// Restores the objects that sav_SaveObjects saved. First it makes all
// the objects (sm_CreateNextObject), then it gives the game data to
// each object (sm_RestoreNextObject), then it makes the attachments
// and the links. Client 0x424d20, server 0x1000d406.
// The named loop test (bMore) stops the rotation of the loop of the
// console variables, as in retail.
// The first object of the second pass comes from an inline accessor
// (gs_GetFirstObject): with it, the server copy loads pObjects before it
// pushes dwParam, as retail (srv-near-5). The block-scoped locals are
// NOLF's form (sm_RestoreObjects, saveio.cpp).
// NEAR (Client only): the same instructions; the frame slots of
// nPortals, streamPos and ppCur differ (10 instructions). Retail puts
// streamPos in the slot of pBsp and i (0x14), ppCur at 0x20, nPortals at
// 0x24. Tried (srv-near-5): the 16 combinations of block scope for
// pBsp/iPortal, streamPos, i and ppCur (24, 14 or 10 differences); the
// order of the function-scope declarations (no change). Tried before
// (srv-near-4): *pObjects; ppCur = pObjects then *ppCur or ppCur[0]; a
// second pointer for the restore loop; ppCur = &pObjects[1]; *ppCur++
// in the first call (worse); a while loop with the call in its test
// (worse).
DRESULT sav_RestoreObjects(CServerMgr *pServerMgr, DStream *pStream, DDWORD dwParam, DDWORD flags)
{
	DDWORD version, nPortals;
	int nObjects;
	float dummy1, dummy2, dummy3, dummy4, dummy5, dummy6, dummy7;
	LTObject **pObjects;
	DRESULT dResult;
	char bAnyMore, bMore;
	char varName[201], varValue[201];
	char command[500];

	pStream->Read(&version, 4);
	pStream->Read(&nObjects, 4);

	// The time.
	if (flags & 1)
	{
		pStream->Read(&pServerMgr->m_nTargetTimeSteps, 4);
		pStream->Read(&pServerMgr->m_TargetTimeBase, 4);
		pStream->Read(&pServerMgr->m_TargetTime, 4);
		pStream->Read(&pServerMgr->m_FrameCode, 4);
		pStream->Read(&pServerMgr->m_GameTimeBase, 4);
		pStream->Read(&pServerMgr->m_GameTime, 4);
		pStream->Read(&pServerMgr->m_TimeOffset, 4);
	}
	else
	{
		pStream->Read(&dummy1, 4);
		pStream->Read(&dummy2, 4);
		pStream->Read(&dummy3, 4);
		pStream->Read(&dummy4, 4);
		pStream->Read(&dummy5, 4);
		pStream->Read(&dummy6, 4);
		pStream->Read(&dummy7, 4);
	}

	// The portal flags.
	pStream->Read(&nPortals, 4);
	if (nPortals != (DDWORD)-1)
	{
		WorldBsp *pBsp;
		DDWORD iPortal;

		if (!pServerMgr->m_pWorldData ||
			nPortals != (pBsp = pServerMgr->m_pWorldData->m_pWorldBsp)->m_nUnknown_0x60)
		{
			RETURN_ERROR(1, sm_RestoreObjects, LT_NOTINITIALIZED);
		}

		for (iPortal=0; iPortal < nPortals; iPortal++)
		{
			pStream->Read(&((WorldPortal*)pBsp->m_Unknown_0x5c)[iPortal].m_PortalFlags, 2);
		}
	}

	pServerMgr->m_TimeOffset = pServerMgr->m_TargetTime - (time_GetTime() + pServerMgr->m_TimeOffset);

	if (version != g_SaveFileVersion)
	{
		RETURN_ERROR(1, sm_RestoreObjects, DE_INVALIDVERSION);
	}

	sm_CheckObjectIntegrity(pServerMgr);

	// The console variables.
	while (TRUE)
	{
		pStream->Read(&bAnyMore, 1);
		bMore = bAnyMore;
		if (!bMore)
			break;

		pStream->ReadString(varName, sizeof(varName));
		pStream->ReadString(varValue, sizeof(varValue));

		if (pStream->ErrorStatus() != LT_OK)
		{
			RETURN_ERROR(1, RestoreObjects, LT_INVALIDFILE);
		}

		sprintf(command, "%s %s", varName, varValue);
		cc_HandleCommand2(&pServerMgr->m_ConsoleState, command, 2);
	}

	// Make the objects.
	{
	DDWORD streamPos;

	pStream->GetPos(&streamPos);
	pObjects = (LTObject**)dalloc_z(nObjects * sizeof(LTObject*));
	pStream->SeekTo(streamPos);

	dResult = sm_CreateNextObject(pServerMgr, pStream, pObjects, dwParam);
	if (dResult == SAV_MORE)
	{
		LTObject **ppCur;

		ppCur = pObjects + 1;
		do
		{
			dResult = sm_CreateNextObject(pServerMgr, pStream, ppCur++, dwParam);
		}
		while (dResult == SAV_MORE);
	}

	if (dResult == SAV_DONE)
	{
		int i;

		om_ClearSerializeIDs(&pServerMgr->m_ObjectMgr);
		for (i=0; i < nObjects; i++)
			pObjects[i]->m_SerializeID = (D_WORD)i;

		sm_CheckObjectIntegrity(pServerMgr);

		// Give the data to the objects.
		pStream->SeekTo(streamPos);

		dResult = sm_RestoreNextObject(pServerMgr, pStream, gs_GetFirstObject(pObjects), dwParam);
		if (dResult == SAV_MORE)
		{
			LTObject **ppCur;

			ppCur = pObjects + 1;
			do
			{
				dResult = sm_RestoreNextObject(pServerMgr, pStream, *ppCur++, dwParam);
			}
			while (dResult == SAV_MORE);
		}

		if (dResult == SAV_DONE)
		{
			for (i=0; i < nObjects; i++)
			{
				dResult = RestoreAttachments(pServerMgr, pObjects[i], pStream, pObjects, nObjects);
				if (dResult != LT_OK)
					break;

				dResult = RestoreInterlinks(pServerMgr, pObjects[i], pStream, pObjects, nObjects);
				if (dResult != LT_OK)
					break;
			}
		}
	}

	}

	dfree(pObjects);

	if (dResult != LT_OK && dResult != SAV_DONE)
		return dResult;

	sm_CheckObjectIntegrity(pServerMgr);
	return LT_OK;
}


// Makes the next object of the stream (the engine data only) and
// goes to the next object. SAV_DONE at the end of the list.
// Client 0x4251b0..0x4259d9, server 0x1000d7ec. (The Client function
// list has three false rows in it: 0x425246, 0x425345 and 0x425450 are
// text in the C runtime's language table; see
// progress/Client-screen-exclude.csv.)
static DRESULT sm_CreateNextObject(CServerMgr *pServerMgr, DStream *pStream, LTObject **ppObj, DDWORD dwParam)
{
	// The saved fields are read into a temporary object and a temporary
	// server part, as in LithTech 1.5 (savrest.cpp). The destructor of
	// sData's packet reference runs at each return (Client 0x4251df).
	SObjData sData;
	LTObject tempObject;
	MoveState moveState;
	ObjectCreateStruct createStruct;
	ClassDef *pClass;
	LPBASECLASS pBaseClass;
	LTObject *pObj;
	ModelInstance *pModel;
	ClientRef *pRef;
	DRESULT dResult;
	DDWORD nextObjectPos, dataPos, internalFlags, clientFlags;
	DDWORD animIndex, animTime;
	D_WORD skyIndex, specialEffectLen;
	float lightRadius;
	DBYTE bHasSpecialEffect, bHasClient;
	char className[201];
	char clientName[301];

	pStream->Read(&nextObjectPos, 4);
	if (nextObjectPos == (DDWORD)-1)
		return SAV_DONE;

	pStream->Read(&dataPos, 4);

	INIT_OBJECTCREATESTRUCT(createStruct);

	pStream->ReadString(className, sizeof(className));
	pClass = cb_FindClass(pServerMgr->m_ClassMgr.m_pClassModule, className);
	if (!pClass)
	{
		sm_SetupError(pServerMgr, DE_CANTRESTOREOBJECT, className);
		RETURN_ERROR_PARAM(1, sm_CreateNextObject, DE_CANTRESTOREOBJECT, className);
	}

	pStream->Read(&tempObject.m_ObjectType, 1);
	pStream->Read(&tempObject.m_Flags, 4);
	pStream->Read(&tempObject.m_Pos, sizeof(DVector));
	pStream->Read(&tempObject.m_Scale, sizeof(DVector));
	pStream->Read(&tempObject.m_Rotation, sizeof(DRotation));
	pStream->Read(&tempObject.m_UserFlags, 4);

	createStruct.m_ObjectType = tempObject.m_ObjectType;
	createStruct.m_Flags = tempObject.m_Flags;
	// Copies of each component: the server copy moves ten dwords
	// (server 0x1000d916). A struct copy gives movsd.
	VEC_COPY(createStruct.m_Pos, tempObject.m_Pos);
	VEC_COPY(createStruct.m_Scale, tempObject.m_Scale);
	ROT_COPY(createStruct.m_Rotation, tempObject.m_Rotation);

	pStream->ReadString(createStruct.m_Name, MAX_CS_FILENAME_LEN);
	pStream->ReadString(createStruct.m_Filename, MAX_CS_FILENAME_LEN);
	pStream->ReadString(createStruct.m_SkinName, MAX_CS_FILENAME_LEN);

	if (tempObject.m_ObjectType == OT_LIGHT)
		pStream->Read(&lightRadius, 4);

	if (tempObject.m_ObjectType == OT_CONTAINER)
		pStream->Read(&createStruct.m_ContainerCode, 2);

	pStream->Read(&sData.m_NextUpdate, 4);
	createStruct.m_NextUpdate = sData.m_NextUpdate;

	// Make the object.
	pBaseClass = sm_AllocateObjectOfClass(pServerMgr, pClass);
	pClass->m_EngineMessageFn(pBaseClass, MID_PRECREATE, &createStruct, PRECREATE_SAVEGAME);

	dResult = sm_AddObjectToWorld(g_pServerMgr, pBaseClass, pClass, &createStruct,
		INVALID_OBJECTID, INITIALUPDATE_SAVEGAME, &pObj);
	if (dResult != LT_OK)
		return dResult;

	pObj->m_UserFlags = tempObject.m_UserFlags;
	if (pObj->m_ObjectType == OT_LIGHT)
		((DynamicLight*)pObj)->m_LightRadius = lightRadius;

	pStream->Read(&pObj->m_BPriority, 1);

	// The special effect message.
	pStream->Read(&bHasSpecialEffect, 1);
	if (bHasSpecialEffect)
	{
		pStream->Read(&specialEffectLen, 2);

		pObj->sd->m_cSpecialEffectMsg = packet_Get();
		pObj->sd->m_cSpecialEffectMsg->Init(specialEffectLen, 0x400);
		pObj->sd->m_cSpecialEffectMsg->m_DataLen = specialEffectLen;

		pStream->Read(pObj->sd->m_cSpecialEffectMsg->m_Data.GetArray(),
			pObj->sd->m_cSpecialEffectMsg->m_DataLen);
	}

	pStream->Read(&pObj->m_ColorR, 1);
	pStream->Read(&pObj->m_ColorG, 1);
	pStream->Read(&pObj->m_ColorB, 1);
	pStream->Read(&pObj->m_ColorA, 1);

	pStream->Read(&pObj->m_Velocity, sizeof(DVector));
	pStream->Read(&pObj->m_Acceleration, sizeof(DVector));
	pStream->Read(&pObj->m_FrictionCoefficient, 4);
	pStream->Read(&pObj->m_Mass, 4);
	pStream->Read(&pObj->m_ForceIgnoreLimitSqr, 4);
	pStream->Read(&pObj->m_Dims, sizeof(DVector));

	pStream->Read(&internalFlags, 4);
	if (internalFlags & IFLAG_INSKY)
	{
		pStream->Read(&skyIndex, 2);
		if (skyIndex >= MAX_SKYOBJECTS)
		{
			sm_SetupError(pServerMgr, DE_CANTRESTOREOBJECT, className);
			RETURN_ERROR_PARAM(1, sm_CreateNextObject, DE_CANTRESTOREOBJECT, className);
		}
	}

	// The animation of a model.
	if (pObj->m_ObjectType == OT_MODEL)
	{
		pModel = (ModelInstance*)pObj;

		pStream->Read(&animIndex, 4);
		// RETAIL BUG: this writes the animation time to the stream (it
		// does not read it). The time is not set, and the stream data
		// after it is not correct.
#ifdef LITHTECH_MODERN
		pStream->Read(&animTime, 4);	// M-B49
#else
		pStream->Write(&animTime, 4);
#endif

		trk_SetCurAnim(&pModel->m_AnimTracker, animIndex, FALSE);
		trk_SetCurTime(&pModel->m_AnimTracker, animTime, FALSE);

		pStream->Read(&pModel->m_AnimTracker.m_Flags, 2);
	}

	moveState.Setup(pServerMgr->m_pWorldData->m_pWorldBsp, (MoveAbstract*)pServerMgr->m_MoveAbstract,
		pObj, pObj->m_BPriority);
	ChangeObjectDimensions(&moveState, &pObj->m_Dims, FALSE, FALSE);

	sm_SetObjectStateFlags(pServerMgr, pObj, internalFlags & IFLAG_INACTIVE_MASK);
	pObj->m_InternalFlags = internalFlags;

	FullMoveObject(pServerMgr, pObj, &createStruct.m_Pos, 10);

	if (internalFlags & IFLAG_INSKY)
	{
		pServerMgr->m_SkyObjects[skyIndex] = pObj->m_ObjectID;
		sm_MarkSkyChanged(g_pServerMgr);
	}

	// The client reference of a player object.
	pStream->Read(&bHasClient, 1);
	if (bHasClient)
	{
		pStream->Read(&clientFlags, 4);
		pStream->ReadString(clientName, sizeof(clientName));

		pRef = (ClientRef*)dalloc(sizeof(ClientRef) + strlen(clientName));
		pRef->m_ClientFlags = clientFlags;
		strcpy(pRef->m_ClientName, clientName);
		pRef->m_ObjectID = pObj->m_ObjectID;

		pObj->m_InternalFlags |= IFLAG_HASCLIENTREF;
		dl_AddHead(&pServerMgr->m_ClientReferences, &pRef->m_Link, pRef);
	}

	*ppObj = pObj;
	pStream->SeekTo(nextObjectPos);
	return LT_OK;
}


// Sets the NOREWIND flag of a packet (name ours).
inline void gs_SetNoRewind(CPacket *pPacket)
{
	pPacket->m_Flags |= PACKETFLAG_NOREWIND;
}


// Gives the game data of the next object to the object
// (MID_LOADOBJECT). The checksum and the size of the data must be
// correct. Client 0x4259e0, server 0x1000de25.
// The NOREWIND flag is set through an inline helper (gs_SetNoRewind):
// with it, Client.exe stores m_Unknown3a before m_Flags, as retail
// (srv-near-5). With the store written in the caller, or with both
// stores in the helper (server worse), or with the helper given
// cPacket.m_pPacket (Client worse), the code is different.
static DRESULT sm_RestoreNextObject(CServerMgr *pServerMgr, DStream *pStream, LTObject *pObj, DDWORD dwParam)
{
	CPacketRef cPacket;
	DDWORD nextObjectPos, dataPos;
	D_WORD checksum;
	char className[256];

	pStream->Read(&nextObjectPos, 4);
	if (nextObjectPos == (DDWORD)-1)
		return SAV_DONE;

	cPacket = pServerMgr->CreatePacket();
	cPacket->Release();
	cPacket->Init(0x2000, 0x400);
	gs_SetNoRewind(cPacket);
	cPacket->m_Unknown3a = 0;

	pStream->Read(&dataPos, 4);
	pStream->ReadString(className, sizeof(className));
	pStream->SeekTo(dataPos);

	pStream->Read(&cPacket->m_DataLen, 2);
	pStream->Read(cPacket->m_Data.GetArray(), cPacket->m_DataLen);

	pStream->Read(&checksum, 2);
	if (checksum != (D_WORD)gs_Checksum(cPacket->m_Data.GetArray(), cPacket->m_DataLen))
		RETURN_ERROR(1, sm_RestoreNextObject, LT_INVALIDFILE);

	pObj->sd->m_pClass->m_EngineMessageFn(pObj->sd->m_pObject, MID_LOADOBJECT,
		&cPacket->m_Msg, (float)dwParam);

	// The object must read all of its data.
	if (cPacket->BytesLeft() != 0)
		RETURN_ERROR(1, sm_RestoreNextObject, LT_INVALIDFILE);

	sm_CheckObjectIntegrity(pServerMgr);
	pStream->SeekTo(nextObjectPos);
	return LT_OK;
}


// Restores the attachments of one object. Client 0x425c20,
// server 0x1000dfa9.
static DRESULT RestoreAttachments(CServerMgr *pServerMgr, LTObject *pObj, DStream *pStream,
	LTObject **pObjects, int nObjects)
{
	D_WORD nAttachments, i, objectIndex;
	DVector offset;
	DRotation rotOffset;
	DDWORD iSocket;

	pStream->Read(&nAttachments, 2);

	for (i=0; i < nAttachments; i++)
	{
		pStream->Read(&offset, sizeof(DVector));
		pStream->Read(&rotOffset, sizeof(DRotation));
		pStream->Read(&objectIndex, 2);
		pStream->Read(&iSocket, 4);

		if (objectIndex >= nObjects)
		{
			RETURN_ERROR(1, RestoreAttachments, LT_ERROR);
		}

		om_CreateAttachment(&pServerMgr->m_ObjectMgr, pObj, pObjects[objectIndex]->m_ObjectID,
			iSocket, &offset, &rotOffset, DNULL);
	}

	return LT_OK;
}


// Restores the links of one object. Client 0x425d20, server 0x1000e072.
static DRESULT RestoreInterlinks(CServerMgr *pServerMgr, LTObject *pObj, DStream *pStream,
	LTObject **pObjects, int nObjects)
{
	D_WORD nLinks, i, objectIndex;
	DBYTE linkType;

	pStream->Read(&nLinks, 2);

	for (i=0; i < nLinks; i++)
	{
		pStream->Read(&linkType, 1);
		pStream->Read(&objectIndex, 2);

		if (objectIndex >= nObjects)
		{
			RETURN_ERROR(1, RestoreInterlinks, LT_ERROR);
		}

		sm_CreateInterObjectLink(pServerMgr, pObj, pObjects[objectIndex], linkType);
	}

	return LT_OK;
}


// ------------------------------------------------------------------ //
// The translation table.
// ------------------------------------------------------------------ //

// One static object with a constructor that fills a table of 8
// bytes. Nothing reads the table (NOLF has the same object, in the
// same place). The destructor is empty and out of line (the atexit
// thunk jumps to a shared `ret`: Client 0x446920, server 0x1001d6f4).
// Object: Client 0x48b308, server 0x1004df08. Names ours.
static DBYTE g_SaveXlat[8];		// Client 0x48b30c, server 0x1004df0c

class CSaveXlatInit
{
public:
	CSaveXlatInit();
	~CSaveXlatInit();
};

// Client 0x425ec0, server 0x1000e1d5.
CSaveXlatInit::CSaveXlatInit()
{
	g_SaveXlat[7] = 0;
	g_SaveXlat[6] = 1;
	g_SaveXlat[2] = 2;
	g_SaveXlat[3] = 3;
	g_SaveXlat[1] = 4;
	g_SaveXlat[0] = 5;
	g_SaveXlat[4] = 6;
	g_SaveXlat[5] = 7;
}

CSaveXlatInit::~CSaveXlatInit()
{
}

static CSaveXlatInit g_SaveXlatInit;
