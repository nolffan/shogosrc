// s_object.cpp -- package P8 (src/engine/SPLIT.md).
// Client.exe 0x4492c0..0x44a250; server.dll 0x1001ea07..0x1001f72c.
//------------------------------------------------------------------
//
//	FILE	  : s_object.cpp
//
//	PURPOSE	  : The server's objects: the world object, the update of
//              each object (its model, its next update and its
//              physics), the load of the objects of a world file, the
//              objects to remove, the object IDs, the active/inactive
//              state and the client references.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (server/src/s_object.cpp) where the function is the
//              same; the other names are ours. Client.exe has a copy
//              of this file (the server of a single player game).
//
//              The ranges of SPLIT.md are not correct at the two ends:
//              Client 0x4490e0..0x4492b4 and server 0x1001e91a..
//              0x1001ea07 are CMSG_ handlers and CPacket::ReadType
//              (s_net.cpp). server_demo.cpp starts at Client 0x44a250,
//              server 0x1001f72c (not at sm_SetObjectStateFlags).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "s_client.h"
#include "s_object.h"
#include "de_objects.h"
#include "de_world.h"
#include "classmgr.h"
#include "classbind.h"
#include "packet.h"
#include "dhashtable.h"
#include "smoveabstract.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// servermgr.cpp. Client 0x453770, server 0x100270ca.
DRESULT sm_AddObjectToWorld(CServerMgr *pServerMgr, LPBASECLASS pObject, ClassDef *pClass,
	ObjectCreateStruct *pStruct, D_WORD objectID, float precreateType, LTObject **ppObject);

// servermgr.cpp: removes the object from the world. Client 0x453a50,
// server 0x10027275.
DRESULT sm_RemoveObjectFromWorld(CServerMgr *pServerMgr, LPBASECLASS pObject);

// de_objects.cpp. Client 0x41bdd0, server 0x1000823f; Client 0x41be90,
// server 0x10008313.
ObjectTreeNode* obj_LinkIntoWorld(WorldBsp *pWorldBsp, LTObject *pObj, DVector *pPos, float radius);
void obj_UnlinkFromWorld(LTObject *pObj);

// model.cpp (name ours). Server 0x10014475.
void model_Delete(Model *pModel);

// moveobject.cpp: the move of one physics step (the 3.x name; the
// result is TRUE if the object moves). Client 0x436b50, server 0x100151a5.
BOOL CalcMotion(MotionInfo *pInfo);

// classbind.cpp: the class or a parent class with the flag, or 0 (the
// 3.x name). Server 0x100015a2.
ClassDef* cb_IsClassFlagSet(ClassBindModule *hModule, ClassDef *pClass, DDWORD flag);

// s_object.cpp (below).
void sm_RemoveObject(CServerMgr *pServerMgr, LTObject *pObj);

// animtracker.cpp: moves the animation on (name ours). Server 0x10001055.
void trk_Update(LTAnimTracker *pTracker, DDWORD msDelta);

// The bank of DLinks (the 3.x name). Server 0x1004e550 (servermgr.cpp),
// Client 0x48a878.
extern ObjectBank<DLink> g_DLinkBank;

// classmgr.cpp: inline (server.dll calls its out of line copy at
// 0x100019d6; Client.exe expands it). The same as in serverde_impl.cpp.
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
// Structures.
// ------------------------------------------------------------------ //

// One property of the object that the server makes now (a list:
// CServerMgr::m_pCurProps). The same as ObjectProp in serverde_impl.cpp.
class ObjectProp
{
public:
	DDWORD		m_Type;				// +0x00 PT_
	char		m_Name[0x50];		// +0x04
	ObjectProp	*m_pNext;			// +0x54
	union							// +0x58
	{
		char	m_String[0x68];
		float	m_Float;
		DBOOL	m_Bool;
		float	m_Vec[3];
	};
};

// A link between two objects (lasm.cpp; the 3.x name). The same as in
// servermgr.cpp.
struct InterLink
{
	DDWORD		m_Type;			// +0x00 LINKTYPE_
	LTObject	*m_pOwner;		// +0x04
	void		*m_pOther;		// +0x08
	DLink		*m_pOwnerLink;	// +0x0c
	DLink		*m_pOtherLink;	// +0x10
};

#define LINKTYPE_CONTAINER	1

// A key frame of a model animation (model.cpp). Only the string is used
// here.
struct AnimKeyFrame
{
	DBYTE		m_Unknown_0x0[0x1c];
	char		*m_pString;		// +0x1c (server 0x1001f09d)
};

// The change flags of an object (the same as in serverde_impl.cpp).
#define OCF_POSITION		(1<<0)
#define OCF_NEWOBJECT		(1<<0)
#define OCF_FLAGS			(1<<3)
#define OCF_SCALE			(1<<4)
#define OCF_MODELINFO		(1<<5)
#define OCF_COLORINFO		(1<<6)
#define OCF_ATTACHMENTS		(1<<8)
#define OCF_TELEPORT		(1<<9)
#define OCF_SNAPROTATION	(1<<10)

// The object is outside the box of the world.
#define IS_OUTSIDE_BOX(pos, minBox, maxBox) \
	((pos).x < (minBox).x || (pos).y < (minBox).y || (pos).z < (minBox).z || \
	 (pos).x > (maxBox).x || (pos).y > (maxBox).y || (pos).z > (maxBox).z)


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Makes the world object (an object of the World class). Server
// 0x1001ea07, Client 0x4492c0. Name ours.
DRESULT sm_PostLoadWorld(CServerMgr *pServerMgr)
{
	ObjectCreateStruct theStruct;
	LPBASECLASS pObject;
	ClassDef *pClass;
	DRESULT dResult;

	INIT_OBJECTCREATESTRUCT(theStruct);
	theStruct.m_ObjectType = OT_NORMAL;
	theStruct.m_Flags = 0;
	VEC_INIT(theStruct.m_Pos);
	ROT_INIT(theStruct.m_Rotation);

	pClass = pServerMgr->m_ClassMgr.m_pWorldClass;
	pObject = sm_AllocateObjectOfClass(pServerMgr, pClass);
	dResult = sm_AddObjectToWorld(pServerMgr, pObject, pClass, &theStruct, INVALID_OBJECTID,
		PRECREATE_NORMAL, (LTObject**)&pServerMgr->m_Unknown_0x378);

	pServerMgr->m_pWorldData->m_pWorldBsp->m_WorldModels[1] = (LTObject*)pServerMgr->m_Unknown_0x378;
	return dResult;
}


// Server 0x1001ead1, Client 0x4493a0. Name ours.
void sm_ClearWorldUnknown(CServerMgr *pServerMgr)
{
	pServerMgr->m_Unknown_0x378 = 0;
}


// Puts the object in the world tree, or takes it out if the server
// need not send it. Server 0x1001eadd, Client 0x4493b0 (3.x:
// sm_UpdateInBspStatus).
DRESULT sm_UpdateObjectBBox(CServerMgr *pServerMgr, LTObject *pObject)
{
	if (pServerMgr->m_pWorldData && !CanOptimizeObject(pObject))
	{
		if (!pObject->m_pObjNode)
		{
			obj_LinkIntoWorld(pServerMgr->m_pWorldData->m_pWorldBsp, pObject,
				&pObject->m_Pos, pObject->m_Radius);
		}
	}
	else
	{
		obj_UnlinkFromWorld(pObject);
	}

	return DE_OK;
}


// The change flags of a new object. Server 0x1001eb53, Client 0x449410.
DDWORD sm_GetNewObjectChangeFlags(CServerMgr *pServerMgr, LTObject *pObject)
{
	DDWORD changeFlags;

	changeFlags = OCF_NEWOBJECT | OCF_TELEPORT;

	if (pObject->m_Rotation.m_Vec.x != 0.0f || pObject->m_Rotation.m_Vec.y != 0.0f ||
		pObject->m_Rotation.m_Vec.z != 0.0f || pObject->m_Rotation.m_Spin != 1.0f)
	{
		changeFlags |= OCF_SNAPROTATION;
	}

	if ((pObject->m_Flags & CLIENT_FLAGMASK) || pObject->m_UserFlags != 0)
	{
		changeFlags |= OCF_FLAGS;
	}

	if (pObject->m_Scale.x != 1.0f || pObject->m_Scale.y != 1.0f || pObject->m_Scale.z != 1.0f)
	{
		changeFlags |= OCF_SCALE;
	}

	// Sprites default to 255:255:255:255, the others to 0:0:0:255.
	if (pObject->m_ObjectType == OT_SPRITE)
	{
		if (pObject->m_ColorR != 255 || pObject->m_ColorG != 255 || pObject->m_ColorB != 255 || pObject->m_ColorA != 255)
			changeFlags |= OCF_COLORINFO;
	}
	else
	{
		if (pObject->m_ColorR != 0 || pObject->m_ColorG != 0 || pObject->m_ColorB != 0 || pObject->m_ColorA != 255)
			changeFlags |= OCF_COLORINFO;
	}

	if (pObject->m_ObjectType == OT_MODEL)
	{
		changeFlags |= OCF_MODELINFO;
	}

	if (pObject->m_Attachments ||
		(pObject->m_ObjectType == OT_MODEL && ((ModelInstance*)pObject)->m_pHiddenNodes))
	{
		changeFlags |= OCF_ATTACHMENTS;
	}

	return changeFlags;
}


// Frees the models of the table at CServerMgr+0x454. Server 0x1001ec1e,
// Client 0x4494f0. Name ours.
void sm_TermObjects(CServerMgr *pServerMgr)
{
	HHashIterator *hIterator;
	HHashElement *hElement;

	hIterator = hs_GetFirstElement(pServerMgr->m_hUnknownTable);
	while (hIterator)
	{
		hElement = hs_GetNextElement(hIterator);
		model_Delete((Model*)hs_GetElementUserData(hElement));
		hs_RemoveElement(pServerMgr->m_hUnknownTable, hElement);
	}
}


// ----------------------------------------------------------------------- //
// Updates any server structures for the object (like its LTAnimTracker).
// ----------------------------------------------------------------------- //

// The physics of one frame: the move of the object. Server 0x1001ef20,
// Client 0x449800.
inline BOOL GetPhysicsVector(CServerMgr *pServerMgr, LTObject *pObj, float dt, DVector *pDR)
{
	MotionInfo *pInfo;
	ContainerPhysics cPhysics;
	DLink *pCur, *pListHead;
	InterLink *pLink;
	LTObject *pContainer;
	int nContainers;
	BOOL bRet;

	if (!(pObj->m_InternalFlags & IFLAG_APPLYPHYSICS))
		return FALSE;

	pInfo = &pServerMgr->m_MotionInfo;
	pInfo->m_Unknown_0x04 = *(DDWORD*)&dt;
	pInfo->m_pObject = pObj;

	// Let each container modify the physics.
	if (pObj->m_ObjectType != OT_CONTAINER &&
		pObj->sd->m_Links.m_pNext != &pObj->sd->m_Links)
	{
		VEC_COPY(cPhysics.m_Acceleration, pObj->m_Acceleration);
		VEC_COPY(cPhysics.m_Velocity, pObj->m_Velocity);
		cPhysics.m_Flags = pObj->m_Flags;
		cPhysics.m_hObject = pObj;

		nContainers = 0;
		pListHead = &pObj->sd->m_Links;
		for (pCur=pListHead->m_pNext; pCur != pListHead; )
		{
			pLink = (InterLink*)pCur->m_pData;
			pCur = pCur->m_pNext;

			if (pLink->m_Type == LINKTYPE_CONTAINER && pLink->m_pOwner->m_ObjectType == OT_CONTAINER)
			{
				pContainer = pLink->m_pOwner;
				pContainer->sd->m_pClass->m_EngineMessageFn(pContainer->sd->m_pObject,
					MID_AFFECTPHYSICS, &cPhysics, 0.0f);
				nContainers++;
			}
		}

		pInfo->m_Unknown_0x08[1] = (DDWORD)&cPhysics.m_Velocity;
		pInfo->m_Unknown_0x08[2] = (DDWORD)&cPhysics.m_Acceleration;
		pInfo->m_Unknown_0x08[0] = cPhysics.m_Flags;
		bRet = CalcMotion(pInfo);
		*pDR = *(DVector*)pInfo->m_Unknown_0x34;

		// Don't let this flag clear when in a container.
		if (nContainers)
			pObj->m_InternalFlags |= IFLAG_APPLYPHYSICS;
	}
	else
	{
		pInfo->m_Unknown_0x08[1] = (DDWORD)&pObj->m_Velocity;
		pInfo->m_Unknown_0x08[2] = (DDWORD)&pObj->m_Acceleration;
		pInfo->m_Unknown_0x08[0] = pObj->m_Flags;
		bRet = CalcMotion(pInfo);
		*pDR = *(DVector*)pInfo->m_Unknown_0x34;
	}

	return bRet;
}


// Server 0x1001ecdb, Client 0x449540 (expanded into FullObjectUpdate).
inline void PhysicsUpdateObject(CServerMgr *pServerMgr, LTObject *pObj)
{
	DVector P0, P1, dr, v;
	WorldBsp *pWorldBsp;

	VEC_COPY(P0, pObj->m_Pos);

	// Apply physics stuff.
	if (!GetPhysicsVector(pServerMgr, pObj, pServerMgr->m_FrameTime, &dr))
		return;

	// Reset the acceleration.
	VEC_SET(pObj->m_Acceleration, 0.0f, 0.0f, 0.0f);

	// Call MoveObject() for it automatically if tried to move at all.
	if (VEC_MAGSQR(dr) > 0.001f)
	{
		VEC_ADD(P1, pObj->m_Pos, dr);
		FullMoveObject(pServerMgr, pObj, &P1, 5);

		// Remove it if it's outside.
		if ((pObj->m_Flags & FLAG_REMOVEIFOUTSIDE) && pServerMgr->m_pWorldData)
		{
			pWorldBsp = pServerMgr->m_pWorldData->m_pWorldBsp;
			if (IS_OUTSIDE_BOX(pObj->m_Pos, pWorldBsp->m_MinBoxExpanded, pWorldBsp->m_MaxBoxExpanded))
			{
				sm_RemoveObject(pServerMgr, pObj);
				return;
			}
		}

		// If it's still in the world, set its change flags.
		if (pObj->m_InternalFlags & IFLAG_INWORLD)
		{
			v.z = pObj->m_Pos.z - P0.z;
			v.y = pObj->m_Pos.y - P0.y;
			v.x = pObj->m_Pos.x - P0.x;
			if (VEC_MAGSQR(v) > 0.001f)
			{
				SetObjectChangeFlags(pServerMgr, pObj, OCF_POSITION << 1);
			}
		}
	}
}


// Server 0x1001f075, Client 0x449960.
inline void ServerStringKeyCallback(LTAnimTracker *pTracker, AnimKeyFrame *pFrame)
{
	LTObject *pObj;
	ArgList argList;
	ConParse parse;

	// Make sure we have a server object for it.
	pObj = (LTObject*)pTracker->m_pUser1;
	if (pObj)
	{
		// Does this object care?
		if (pObj->m_Flags & FLAG_MODELKEYS)
		{
			parse.Init(pFrame->m_pString);
			argList.argv = parse.m_Args;

			while (parse.Parse())
			{
				if (parse.m_nArgs > 0)
				{
					argList.argc = parse.m_nArgs;
					pObj->sd->m_pClass->m_EngineMessageFn(pObj->sd->m_pObject, MID_MODELSTRINGKEY, &argList, 0.0f);
				}
			}
		}
	}
}


// Server 0x1001f03f (Client.exe expands it). Name ours.
inline void sm_UpdateModel(CServerMgr *pServerMgr, LTObject *pObj)
{
	DDWORD msDelta;
	LTAnimTracker *pTracker;

	msDelta = (DDWORD)(pServerMgr->m_FrameTime * 1000.0f);
	if (pObj->m_ObjectType == OT_MODEL)
	{
		pTracker = &((ModelInstance*)pObj)->m_AnimTracker;
		pTracker->m_StringKeyCallback = ServerStringKeyCallback;
		trk_Update(pTracker, msDelta);
	}
}


// ----------------------------------------------------------------------- //
// Fully updates the object (called once per frame).
// Server 0x1001ec69, Client 0x449540.
// ----------------------------------------------------------------------- //
void FullObjectUpdate(CServerMgr *pServerMgr, LTObject *pObj)
{
	sm_UpdateModel(pServerMgr, pObj);

	// Update the object (if the m_NextUpdate countdown has gone past zero).
	if (pObj->sd->m_NextUpdate > 0.0f)
	{
		pObj->sd->m_NextUpdate -= pServerMgr->m_FrameTime;
		if (pObj->sd->m_NextUpdate <= 0.0f)
		{
			// Call the update.
			pObj->sd->m_pClass->m_EngineMessageFn(pObj->sd->m_pObject, MID_UPDATE, DNULL, 0.0f);

			// Don't do anything else if it was removed.
			if (!(pObj->m_InternalFlags & IFLAG_INWORLD))
				return;
		}
	}

	// Update the object's physics.
	PhysicsUpdateObject(pServerMgr, pObj);
}


// ----------------------------------------------------------------------- //
// Loads and instantiates objects from the given world file.
// Server 0x1001f0ee, Client 0x449a00.
// ----------------------------------------------------------------------- //
DRESULT sm_LoadObjects(CServerMgr *pServerMgr, DStream *pStream, char *pWorldName, DBYTE bAllObjects)
{
	DDWORD i, k, nObjects, nProperties, objStartPos, version, objectDataPos, dummyPropFlags;
	D_WORD propLen, objDataLen;
	DBYTE propCode;
	char typeName[256], propName[256], tempString[600];
	ClassDef *pClass;
	LPBASECLASS pObject;
	LTObject *pObj;
	ObjectCreateStruct createStruct;
	ObjectProp *pProp, *pNext;

	pStream->SeekTo(0);
	pStream->Read(&version, 4);
	pStream->Read(&objectDataPos, 4);
	pStream->SeekTo(objectDataPos);

	// For each object....
	pStream->Read(&nObjects, 4);
	for (i=0; i < nObjects; i++)
	{
		pStream->Read(&objDataLen, 2);
		pStream->GetPos(&objStartPos);

		pStream->ReadString(typeName, sizeof(typeName));
		if (pStream->ErrorStatus() != DE_OK)
		{
			sm_SetupError(pServerMgr, DE_INVALIDWORLDFILE, pWorldName);
			RETURN_ERROR(1, LoadObjects, DE_INVALIDWORLDFILE);
		}

		// Get the class.
		pClass = cb_FindClass(pServerMgr->m_ClassMgr.m_pClassModule, typeName);
		if (pClass)
		{
			// If it's not supposed to be created at runtime, ignore it.
			if (pClass->m_ClassFlags & CF_NORUNTIME)
				pClass = DNULL;
			// If only loading ALWAYSLOAD objects, then skip the ones without the flag set...
			else if (!bAllObjects && !cb_IsClassFlagSet(pServerMgr->m_ClassMgr.m_pClassModule, pClass, CF_ALWAYSLOAD))
				pClass = DNULL;
		}
		else
		{
			dsi_ConsolePrint("Server is missing class %s", typeName);
		}

		// Create and construct an instance of it.
		if (pClass)
			pObject = sm_AllocateObjectOfClass(pServerMgr, pClass);

		INIT_OBJECTCREATESTRUCT(createStruct);
		createStruct.m_Flags = 0;
		createStruct.m_ObjectType = OT_NORMAL;
		createStruct.m_Filename[0] = 0;
		createStruct.m_SkinName[0] = 0;
		VEC_SET(createStruct.m_Pos, 0.0f, 0.0f, 0.0f);

		// Read in all the properties.
		pStream->Read(&nProperties, 4);
		for (k=0; k < nProperties; k++)
		{
			// Name.
			pStream->ReadString(propName, sizeof(propName));

			// Property length.
			pStream->Read(&propCode, 1);
			pStream->Read(&dummyPropFlags, 4);
			pStream->Read(&propLen, 2);

			pProp = (ObjectProp*)dalloc(sizeof(ObjectProp) - sizeof(pProp->m_String) + propLen + 3);
			pProp->m_Type = propCode;
			strncpy(pProp->m_Name, propName, sizeof(pProp->m_Name)-1);

			if (propCode == PT_STRING)
			{
				pStream->ReadString(tempString, sizeof(tempString));
				strncpy(pProp->m_String, tempString, propLen-1);
			}
			else
			{
				pStream->Read(pProp->m_String, propLen);
			}

			pProp->m_pNext = (ObjectProp*)g_pServerMgr->m_pCurProps;
			g_pServerMgr->m_pCurProps = (GenericProp*)pProp;
		}

		// Send it the precreate message so it can read in its properties.
		if (pClass)
		{
			pClass->m_EngineMessageFn(pObject, MID_PRECREATE, &createStruct, PRECREATE_WORLDFILE);
			sm_AddObjectToWorld(pServerMgr, pObject, pClass, &createStruct,
				INVALID_OBJECTID, PRECREATE_WORLDFILE, &pObj);
		}

		// Free the properties.
		pProp = (ObjectProp*)g_pServerMgr->m_pCurProps;
		while (pProp)
		{
			pNext = pProp->m_pNext;
			dfree(pProp);
			pProp = pNext;
		}
		g_pServerMgr->m_pCurProps = DNULL;
	}

	if (pStream->ErrorStatus() != DE_OK)
	{
		sm_SetupError(pServerMgr, DE_INVALIDWORLDFILE, pWorldName);
		RETURN_ERROR(1, LoadObjects, DE_INVALIDWORLDFILE);
	}

	return DE_OK;
}


// Puts the object in the list of objects to remove at the end of the
// frame. Server 0x1001f410, Client 0x449e00 (3.x: AddObjectToRemoveList).
void sm_RemoveObject(CServerMgr *pServerMgr, LTObject *pObj)
{
	DLink *pLink;

	if (~pServerMgr->m_InternalFlags & 1)
	{
		if (~pObj->m_InternalFlags & 1)
		{
			pLink = g_DLinkBank.Allocate();
			pLink->m_pData = pObj;
			dl_Insert(&pServerMgr->m_RemovedObjectHead, pLink);
			pObj->m_InternalFlags |= 1;

			obj_UnlinkFromWorld(pObj);
			pObj->m_InternalFlags &= ~IFLAG_INWORLD;
		}
	}
}


// Server 0x1001f46d, Client 0x449ea0.
void sm_RemoveObjectsThatNeedToGetRemoved(CServerMgr *pServerMgr)
{
	DLink *pLink, *pNext;

	pLink = pServerMgr->m_RemovedObjectHead.m_pNext;
	while (pLink != &pServerMgr->m_RemovedObjectHead)
	{
		sm_RemoveObjectFromWorld(pServerMgr, ((LTObject*)pLink->m_pData)->sd->m_pObject);

		pNext = pLink->m_pNext;
		dl_Remove(pLink);
		g_DLinkBank.Free(pLink);
		pLink = pNext;
	}
}


// Server 0x1001f4bf, Client 0x449f00.
LTObject* sm_FindObject(CServerMgr *pServerMgr, D_WORD objectID)
{
	if (objectID < pServerMgr->m_ObjectMap.GetSize())
	{
		if (pServerMgr->m_ObjectMap[objectID].m_nRecordType == 1)
			return (LTObject*)pServerMgr->m_ObjectMap[objectID].m_pRecordData;
	}

	return DNULL;
}


// Server 0x1001f4e6, Client 0x449f30.
LTRecord* sm_FindRecord(CServerMgr *pServerMgr, D_WORD objectID)
{
	if (objectID < pServerMgr->m_ObjectMap.GetSize())
		return &pServerMgr->m_ObjectMap[objectID];

	return DNULL;
}


// Server 0x1001f504, Client 0x449f60.
DLink* sm_FindInFreeList(CServerMgr *pServerMgr, D_WORD objectID)
{
	DLink *pListHead, *pCur;

	// Look for one with this ID in the free list.
	pListHead = &pServerMgr->m_FreeIDs;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		if (((DDWORD)pCur->m_pData & ~0x40000000) == objectID)
			return pCur;
	}

	return DNULL;
}


// Server 0x1001f536, Client 0x449fa0.
// NEAR (Client only): in the expanded CPacket::Init, our compiler expands
// CMoArray::_InitArray (a template member that is not inline); retail
// calls it (Client 0x4269e0). The registers esi/edi are exchanged too.
void sm_SetObjectSpecialEffectMessage(CServerMgr *pServerMgr, LTObject *pObj, CPacket *pPacket)
{
	CPacket *pMsg;

	if (!pObj->sd->m_cSpecialEffectMsg.m_pPacket)
		pObj->sd->m_cSpecialEffectMsg = packet_Get();

	pMsg = pObj->sd->m_cSpecialEffectMsg.m_pPacket;
	pMsg->Init(pPacket->m_DataLen, 0x400);
	memcpy(pObj->sd->m_cSpecialEffectMsg.m_pPacket->m_Data.GetArray(),
		pPacket->m_Data.GetArray() + 1, pPacket->m_DataLen - 1);
	pObj->sd->m_cSpecialEffectMsg.m_pPacket->m_DataLen = pPacket->m_DataLen - 1;

	sm_UpdateObjectBBox(pServerMgr, pObj);
}


// Sets the IFLAG_INACTIVE flags of the object and moves it in the
// object list (the inactive objects are at the end). Server 0x1001f5c9,
// Client 0x44a0b0.
void sm_SetObjectStateFlags(CServerMgr *pServerMgr, LTObject *pObj, DDWORD flags)
{
	DDWORD oldFlags;

	oldFlags = pObj->m_InternalFlags & IFLAG_INACTIVE_MASK;
	if (flags != oldFlags)
	{
		// Set the flags.
		pObj->m_InternalFlags = (pObj->m_InternalFlags & ~IFLAG_INACTIVE_MASK) | flags;

		// Replace it in the list.
		dl_RemoveAt(&g_pServerMgr->m_Objects, &pObj->sd->m_ListLink);
		if (flags)
			dl_AddTail(&g_pServerMgr->m_Objects, &pObj->sd->m_ListLink, pObj);
		else
			dl_AddHead(&g_pServerMgr->m_Objects, &pObj->sd->m_ListLink, pObj);
	}
}


// Server 0x1001f65d, Client 0x44a150.
void sm_ClearClientReferenceList(CServerMgr *pServerMgr)
{
	DLink *pCur, *pNext, *pListHead;

	pListHead = &pServerMgr->m_ClientReferences.m_Head;
	pCur = pListHead->m_pNext;
	while (pCur != pListHead)
	{
		pNext = pCur->m_pNext;
		dfree(pCur->m_pData);
		pCur = pNext;
	}

	dl_InitList(&pServerMgr->m_ClientReferences);
}


// Server 0x1001f69b, Client 0x44a1a0.
ClientRef* sm_FindClientRefFromObject(CServerMgr *pServerMgr, LTObject *pObj)
{
	DLink *pCur, *pListHead;
	ClientRef *pClientRef;

	pListHead = &pServerMgr->m_ClientReferences.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pClientRef = (ClientRef*)pCur->m_pData;
		if (pClientRef->m_ObjectID == pObj->m_ObjectID)
			return pClientRef;
	}

	return DNULL;
}


// Releases the stream at CServerMgr+0x43c. Server 0x1001f6cc, Client
// 0x44a1e0. Name ours (servermgr.cpp's name; the stream is not the demo
// stream).
void sm_StopDemoRecording(CServerMgr *pServerMgr)
{
	if (pServerMgr->m_Unknown_0x43c)
	{
		((DStream*)pServerMgr->m_Unknown_0x43c)->Release();
		pServerMgr->m_Unknown_0x43c = 0;
	}
}


// Server 0x1001f6eb, Client 0x44a200.
void sm_RemoveOldClientRefObjects(CServerMgr *pServerMgr)
{
	DLink *pListHead, *pCur, *pNext;
	LTObject *pObj;

	pListHead = &pServerMgr->m_Objects.m_Head;
	pCur = pListHead->m_pNext;
	while (pCur != pListHead)
	{
		pNext = pCur->m_pNext;

		pObj = (LTObject*)pCur->m_pData;
		if (pObj->m_InternalFlags & 0x80)
			sm_RemoveObjectFromWorld(pServerMgr, pObj->sd->m_pObject);

		pCur = pNext;
	}
}
