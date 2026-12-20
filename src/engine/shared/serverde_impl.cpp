// serverde_impl.cpp -- package P9 (src/engine/SPLIT.md).
// Client.exe 0x44b4b0..0x451e38; server.dll 0x10020f1a..0x10025af4.
//------------------------------------------------------------------
//
//	FILE	  : serverde_impl.cpp
//
//	PURPOSE	  : The engine's implementation of ServerDE (the
//              interface that the object DLL and the server shell
//              get), of its CommonLT and of its PhysicsLT.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (server/src/serverde_impl.cpp: CLTServer, si_*;
//              server_iltcommon.cpp: CLTCommonServer;
//              server_iltphysics.cpp: CLTPhysicsServer) and from the
//              strings of the retail code. The function table that
//              the game sees is filled by si_SetupServerDE (server
//              0x10022540, Client 0x44cd60): the order of the
//              ServerDE function pointers gives each name.
//
//              Client.exe has a copy of this file: the server that
//              runs in the client for a single player game.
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
#include "ltmessage.h"
#include "packet.h"
#include "console.h"
#include "packetdefs.h"
#include "common_de.h"
#include "physics_lt.h"
#include "matrix_ops.h"
#include "filemgr.h"


// The game sees a Client as an HCLIENT (s_client.h).
#define HCLIENT_TO_CLIENT(hClient)	((Client*)(hClient))


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// "DebugMaxDims" (a console variable; 3000.0). Client 0x4827fc,
// server 0x10046cdc (.data, just before g_EngineVars). Name ours.
extern float g_DebugMaxDims;

class CMoveAbstract;

// The move state of moveobject.cpp (the 3.x name MoveState; the same
// as in clientde_impl.cpp). 0x64 bytes.
struct MoveState
{
	void Setup(WorldBsp *pWorldBsp, CMoveAbstract *pAbstract, LTObject *pObj, DDWORD blockingPriority)
	{
		m_pWorldBsp = pWorldBsp;
		m_pAbstract = pAbstract;
		m_pObj = pObj;
		m_BlockingPriority = blockingPriority;
		m_CustomTestObjects = DNULL;
		m_nCustomTestObjects = 0;
	}

	WorldBsp		*m_pWorldBsp;			// +0x00
	CMoveAbstract	*m_pAbstract;			// +0x04
	LTObject		*m_pObj;				// +0x08
	DDWORD			m_BlockingPriority;		// +0x0c
	LTObject		**m_CustomTestObjects;	// +0x10
	DDWORD			m_nCustomTestObjects;	// +0x14
	DBYTE			m_Unknown_0x18[0x64 - 0x18];
};

// moveobject.cpp. Client 0x43a880, server 0x1001775b.
BOOL ChangeObjectDimensions(MoveState *pState, DVector *pNewDims, BOOL bPushObjects, BOOL bUnknown);

// smoveabstract.cpp: MoveObject with a MoveState for the server
// (the 3.x name). Client 0x45a340, server 0x10028b37.
void FullMoveObject(CServerMgr *pServerMgr, LTObject *pObj, DVector *pNewPos, DDWORD flags);

// impl_common.cpp. Client 0x427570, server 0x1000f238: TRUE if the
// point is inside the world (the 3.x ic_IsPointInsideWorld).
BOOL ic_IsPointInsideWorld(Node *pRoot, DVector *pPoint);

// servermgr.cpp (cdecl; names ours).
void sm_SendPacketToClient(CServerMgr *pServerMgr, Client *pClient, int packetID, CPacket *pPacket, DDWORD flags);	// Client 0x445bxx, server 0x1001defd
void sm_SetObjectSpecialEffectMessage(CServerMgr *pServerMgr, LTObject *pObj, CPacket *pPacket);	// server 0x1001f536
void sm_SendToVisibleClients(CServerMgr *pServerMgr, int packetID, CPacket *pPacket, DBOOL bUnknown, DVector &pos, DDWORD flags);	// server 0x10028278


// impl_common.cpp: the functions that ClientDE and ServerDE share
// (the NOLF prefix ci_).
void		ci_StartCounter(struct DCounter_t *pCounter);		// Client 0x427c40, server 0x1000f7e0
DDWORD		ci_EndCounter(struct DCounter_t *pCounter);			// Client 0x427c50, server 0x1000f7eb
DFLOAT		ci_Random(DFLOAT min, DFLOAT max);					// Client 0x42a810, server 0x10010933
void		ci_FreeString(HSTRING hString);						// Client 0x42a5f0, server 0x100107ae
void		ci_GetRotationVectorsFromMatrix(DMatrix *pMat, DVector *pUp, DVector *pRight, DVector *pForward);	// Client 0x427f90, server 0x1000f927
DBOOL		ci_UpperStrcmp(char *pStr1, char *pStr2);			// Client 0x4285e0, server 0x1000fa42
void		ci_RotateAroundAxis(DRotation *pRotation, DVector *pAxis, float amount);	// Client 0x427fe0, server 0x1000f940
void		ci_EulerRotateX(DRotation *pRotation, float amount);	// Client 0x4283e0, server 0x1000f9a6
void		ci_EulerRotateY(DRotation *pRotation, float amount);	// Client 0x428480, server 0x1000f9da
void		ci_EulerRotateZ(DRotation *pRotation, float amount);	// Client 0x428530, server 0x1000fa0e
void		ci_AlignRotation(DRotation *pRotation, DVector *pVector, DVector *pUp);	// Client 0x42a050, server 0x100103fa
DRESULT		ci_InterpolateRotation(DRotation *pDest, DRotation *pRot1, DRotation *pRot2, float t);	// Client 0x427c60, server 0x1000f7f6
void		ci_SetupTransformationMatrix(DMatrix *pMat, DVector *pTranslation, DRotation *pRotation);	// Client 0x427ab0, server 0x1000f775
void		ci_SetupTranslationMatrix(DMatrix *pMat, DVector *pTranslation);	// Client 0x427ad0, server 0x1000f78c
void		ci_SetupRotationMatrix(DMatrix *pMat, DRotation *pRot);	// Client 0x427af0, server 0x1000f7a1
void		ci_SetupTranslationFromMatrix(DVector *pTranslation, DMatrix *pMat);	// Client 0x427b10, server 0x1000f7b6
void		ci_SetupRotationFromMatrix(DRotation *pRot, DMatrix *pMat);	// Client 0x427b30, server 0x1000f7d0
DRESULT		ci_GetNextModelNode(HOBJECT hObject, HMODELNODE hNode, HMODELNODE *pNext);	// Client 0x42a210, server 0x10010481
DRESULT		ci_GetModelNodeName(HOBJECT hObject, HMODELNODE hNode, char *pName, DDWORD maxLen);	// Client 0x42a290, server 0x100104e8
DRESULT		ci_GetModelNodeHideStatus(HOBJECT hObj, char *pNodeName, DBOOL *bHidden);	// Client 0x42a330, server 0x10010562
DBOOL		ci_GetModelNodeTransform(HOBJECT hObj, char *pNodeName, DVector *pPos, DRotation *pRot);	// Client 0x427990, server 0x1000f684
HMODELANIM	ci_GetAnimIndex(HOBJECT hObj, char *pAnimName);		// Client 0x42a5a0, server 0x10010776
void		ci_FreeFileList(FileEntry *pHead);					// Client 0x42a7f0, server 0x10010918

// debugging.cpp. Client 0x41cb00, server 0x100088bb (name ours).
void		dsi_DebugOut(char *pMsg, ...);

// The server's IntersectSegment (the NOLF name). Client 0x446bf0,
// server 0x1001d947.
DBOOL		si_IntersectSegment(IntersectQuery *pQuery, IntersectInfo *pInfo);

// stringmgr.cpp area: a DStream on a file (the 3.x name).
// Client 0x460500, server 0x10029015.
DStream*	streamsim_Open(char *pFilename, char *pMode);

// game_serialize.cpp (the 3.x names). Client 0x4243d0, server
// 0x1000cb5d; Client 0x424d20, server 0x1000d406.
DRESULT		sav_SaveObjects(CServerMgr *pServerMgr, DStream *pStream, ObjectList *pList, DDWORD dwParam, DDWORD flags);
DRESULT		sav_RestoreObjects(CServerMgr *pServerMgr, DStream *pStream, DDWORD dwParam, DDWORD flags);


// The box of the current animation frame of a model (name ours). The
// anim tracker keeps a pointer to it at +0x24 (de_objects.h:
// LTAnimTracker::m_Unknown_0x24). ServerDE::GetModelFrameBox, server
// 0x100222b1, Client 0x44ca76.
struct FrameBox
{
	DDWORD		m_Unknown_0x0;		// +0x00 not known
	DVector		m_Min;				// +0x04
	DVector		m_Max;				// +0x10
};
#define TRACKER_FRAMEBOX(pTracker)	(*(FrameBox**)&(pTracker)->m_Unknown_0x24)


// (ServerDE functions, server 0x10022b5e..0x100239d2)

// The hash table of the engine (the 3.x names, as in concommand.cpp).
HHashElement*	hs_FindElement(HHashTable *hTable, void *pKey, DDWORD keyLen);		// Client 0x41d7f0, server 0x10008ca5
HHashElement*	hs_FindNextElement(HHashTable *hTable, HHashElement *hElement, void *pKey, DDWORD keyLen);	// Client 0x41d870, server 0x10008d0f
void*			hs_GetElementUserData(HHashElement *hElement);						// Client 0x41d900, server 0x10008d83

// A portal of the world BSP (WorldBsp::m_Unknown_0x5c, 0x24 bytes each).
// Name ours.
struct WorldPortal
{
	char		*m_pName;			// +0x00 (server 0x10007d9b)
	D_WORD		m_Unknown_0x4;		// +0x04 not known
	D_WORD		m_PortalFlags;		// +0x06 (ServerDE::GetPortalFlags server 0x10022d34)
	DBYTE		m_Unknown_0x8[0x1c];// +0x08 not known
};

// The portal with this name, or 0 (de_mainworld.cpp; name ours).
// Client 0x41b670, server 0x10007d84.
WorldPortal* w_FindPortal(WorldBsp *pWorldBsp, char *pName);

// servermgr.cpp: sets the flags and sends them to the clients (name
// ours). Client 0x454e10, server 0x100280f8.
DRESULT sm_SetPortalFlags(CServerMgr *pServerMgr, char *pPortalName, DDWORD flags);

// s_intersect: ServerDE::IntersectSegment. Client 0x446bf0, server 0x1001d947.
DBOOL si_IntersectSegment(IntersectQuery *pQuery, IntersectInfo *pInfo);

// counter.cpp (as in collision.cpp).
class Counter
{
public:
					Counter(unsigned long startMode=0);	// Client 0x4170d0, server 0x100047b5
	unsigned long	m_Data[2];
};
void			cnt_StartCounter(Counter &cCounter);	// Client 0x4171a0, server 0x10004847
unsigned long	cnt_EndCounter(Counter &cCounter);		// Client 0x4171b0, server 0x10004850

// impl_common.cpp: three vectors at right angles from a direction and
// an up vector (the 3.x name). pForward gets the direction, normalized;
// pRight = pNewUp x pForward. Client 0x4273b0, server 0x1000f0a7.
void gr_BuildFrameOfReference(DVector *pVec, DVector *pUp, DVector *pRight, DVector *pNewUp, DVector *pForward);

// impl_common.cpp: a rotation from euler angles (name ours).
// Client 0x427d80, server 0x1000f903.
DRESULT ic_SetupEuler(DRotation *pRotation, float pitch, float yaw, float roll);

// Not zero if the two strings are the same; it does not look at the
// case (name ours). Client 0x421820, server 0x1000ada6.
BOOL str_UpperCompare(char *pStr1, char *pStr2);

// One property of the object that the server makes now (a list:
// CServerMgr::m_pCurProps; the NOLF name and layout).
// RETAIL BUG candidate for servermgr.h: m_pCurProps is a list of these,
// not of GenericProp.
class ObjectProp
{
public:
	DDWORD		m_Type;				// +0x00 PT_ (si_GetPropString server 0x10023626)
	char		m_Name[0x50];		// +0x04 (si_FindProp server 0x1002365c)
	ObjectProp	*m_pNext;			// +0x54 (si_FindProp server 0x1002366b)
	union								// +0x58
	{
		char	m_String[0x68];
		float	m_Float;
		DBOOL	m_Bool;
		float	m_Vec[3];			// also the euler angles of PT_ROTATION
	};
};

// servermgr.cpp: the statistics of FindObjectsTouchingSphere (the 3.x
// names). Client 0x48c694, 0x48c698; server 0x1004e53c, 0x1004e540.
extern DDWORD g_SphereFindTicks;
extern DDWORD g_SphereFindCount;

// The object is going away (the 3.x name). FindNamedObjects (server
// 0x10022e19) does not return these objects.
#ifndef IFLAG_OBJECTGOINGAWAY
#define IFLAG_OBJECTGOINGAWAY	(1<<0)
#endif


// (ServerDE functions, server 0x100239d2..0x10024276)

// The object is in the sky (LTObject::m_InternalFlags; server
// 0x10023ec8 AddObjectToSky). Name ours. To de_objects.h.
#define IFLAG_INSKY		(1<<8)


// classmgr.cpp: inline (server.dll keeps an out of line copy at
// 0x100019d6, its first user is classmgr.cpp; Client.exe expands it).
// A new object of the class from the object bank of the class, with
// the constructor of the class. Name ours.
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

// The opposite of sm_AllocateObjectOfClass: the destructor of the
// class, then the object back to the bank. Inline (server.dll keeps
// an out of line copy at 0x10023a45, here; Client.exe expands it).
// Name ours.
inline void sm_FreeObjectOfClass(CServerMgr *pServerMgr, ClassDef *pClass, LPBASECLASS pObject)
{
	CClassData *pClassData;

	pClassData = (CClassData*)pClass->m_pInternal[pServerMgr->m_ClassMgr.m_ClassIndex];
	pClass->m_DestructFn(pObject);
	sb_Free(&pClassData->m_ObjectBank, pObject);
}

// servermgr.cpp (names ours, from LithTech 2.x where known).
DRESULT sm_AddObjectToWorld(CServerMgr *pServerMgr, LPBASECLASS pObject, ClassDef *pClass,
	ObjectCreateStruct *pStruct, D_WORD objectID, float precreateType, LTObject **ppObject);	// server 0x100270ca, Client 0x453770
void	sm_RemoveObject(CServerMgr *pServerMgr, LTObject *pObject);		// server 0x1001f410, Client 0x449e00
DRESULT	sm_CacheFile(CServerMgr *pServerMgr, DDWORD fileType, char *pFilename);	// server 0x1002838b, Client 0x455200
void	sm_BroadcastPrint(char *pMsg);										// server 0x10027cb2, Client 0x4546b0
void	sm_MarkSkyChanged(CServerMgr *pServerMgr);							// server 0x1001d1da, Client 0x446070
DRESULT	sm_RemoveObjectFromSky(CServerMgr *pServerMgr, LTObject *pObject);	// server 0x1001d289, Client 0x446280
DRESULT	sm_AttachClient(CServerMgr *pServerMgr, Client *pParent, Client *pChild);	// server 0x1001be43, Client 0x443da0
DRESULT	sm_DetachClient(CServerMgr *pServerMgr, Client *pClient);			// server 0x1001bf32, Client 0x443f20
void	sm_KickClient(CServerMgr *pServerMgr, Client *pClient);				// server 0x1001bfc2, Client 0x4440a0

// stringmgr.cpp / bindmgr.cpp (names ours).
char*	bm_FormatString(void *hModule, int messageCode, va_list *pMarker, DDWORD *pLen);	// server 0x100293ff, Client 0x460bb0
void	bm_FreeString(char *pString);										// server 0x1002948e, Client 0x460c70
HSTRING	str_CreateStringAnsi(char *pString);								// server 0x100294a0, Client 0x460c80
HSTRING	str_CopyString(HSTRING hString);									// server 0x10029593, Client 0x460db0
HSTRING	str_CreateString(char *pString);									// server 0x1002951f, Client 0x460d10
DBOOL	str_CompareStrings(HSTRING hString1, HSTRING hString2);			// server 0x100295cb, Client 0x460df0
DBOOL	str_CompareStringsUpper(HSTRING hString1, HSTRING hString2);		// server 0x100295f3, Client 0x460e20
char*	str_GetStringData(HSTRING hString);								// server 0x1002961b, Client 0x460e50


// (ServerDE functions, server 0x10024276..0x10024d13)

// The command states of a client (s_client.h has them as bytes at
// +0x9c): two pages of MAX_CLIENTCOMMANDS bytes at +0xa0, the index of
// the current page at +0x2a0 (ServerDE::IsCommandOn, server 0x100242f4).
#define MAX_CLIENTCOMMANDS			0xff
#define CLIENT_COMMANDSTATES(pClient)	((DBYTE(*)[MAX_CLIENTCOMMANDS])&(pClient)->m_Unknown_0x9c[0x4])
#define CLIENT_CURCOMMANDS(pClient)		(*(DDWORD*)&(pClient)->m_Unknown_0x9c[0x204])

// A sound that the server plays (the NOLF name). 0x58 bytes: the bank
// CServerMgr::m_SoundTrackBank. HSOUNDDE is a SoundInstance*.
class SoundInstance
{
public:
	DBYTE		m_Unknown_0x0[0x10];	// +0x00 not known
	DDWORD		m_bKill;				// +0x10 (ServerDE::KillSound server 0x1002450d)
	DDWORD		m_Unknown_0x14;			// +0x14 not known
	void		*m_hSample;				// +0x18 (ServerDE::GetSoundDuration server 0x1002445f)
	DDWORD		m_Unknown_0x1c;			// +0x1c not known
	float		m_fTimer;				// +0x20 the time that is left (ServerDE::IsSoundDone 0x100244e3)
	float		m_fDuration;			// +0x24 (ServerDE::GetSoundDuration 0x10024465)
	DBYTE		m_Unknown_0x28[0xc];	// +0x28 not known
	DDWORD		m_PlaySoundFlags;		// +0x34 PLAYSOUND_ (ServerDE::KillSound 0x10024505)
	DBYTE		m_Unknown_0x38[0x20];	// +0x38 not known
};

// "AutoDeactivate" (a console variable). Client 0x48b270, server
// 0x1004de78. The NOLF name.
extern long g_bAutoDeactivate;

// The quaternion routines (the LithTech names, ltquatbase.cpp).
// Client 0x442020, server 0x100084dc.
void quat_ConvertToMatrix(DRotation *pRot, DMatrix *pMat);
// Client 0x4282d0, server 0x1000f54f.
void quat_ConvertFromMatrix(DRotation *pRot, DMatrix *pMat);

// The right, up and forward vectors of a rotation (name ours). Server
// 0x1000ea5e; Client.exe expands it in its callers.
inline void gr_GetRotationVectors(DRotation *pRot, DVector *pRight, DVector *pUp, DVector *pForward)
{
	DMatrix mat;

	quat_ConvertToMatrix(pRot, &mat);
	pRight->x = mat.m[0][0];
	pRight->y = mat.m[1][0];
	pRight->z = mat.m[2][0];
	pUp->x = mat.m[0][1];
	pUp->y = mat.m[1][1];
	pUp->z = mat.m[2][1];
	pForward->x = mat.m[0][2];
	pForward->y = mat.m[1][2];
	pForward->z = mat.m[2][2];
}

// Model nodes (impl_common.cpp; names ours).
// The index of a node of a model. Client 0x4275d0, server 0x1000f283.
BOOL model_FindNode(Model *pModel, char *pName, DDWORD *pIndex);
// The position and rotation of a node of a model object in the world.
// Client 0x427620, server 0x1000f2c6.
BOOL ic_GetModelNodeTransform(LTObject *pObj, DDWORD iNode, DVector *pPos, DRotation *pRot);
// The matrix of a node of a model object. Client 0x4279f0, server
// 0x1000f6d3.
void ic_GetModelNodeMatrix(LTObject *pObj, DVector *pPos, DRotation *pRot, DVector *pScale, DDWORD iNode, DMatrix *pMat);

// The hash table. Client 0x41d8e0, server 0x10008d68.
void* hs_GetElementKey(HHashElement *hElement, DDWORD *pKeyLen);

// The world tree. Client 0x41bdd0, server 0x1000823f.
void obj_LinkIntoWorld(WorldBsp *pWorldBsp, LTObject *pObj, DVector *pPos, float radius);

// The links between objects (the NOLF names). Client 0x42f6d0, server
// 0x1001111f; Client 0x42f530, server 0x10010fa3.
DRESULT sm_CreateInterObjectLink(CServerMgr *pServerMgr, LTObject *pOwner, LTObject *pLinked, DDWORD flags);
void sm_BreakInterObjectLink(CServerMgr *pServerMgr, LTObject *pOwner, LTObject *pLinked);

// The attachments (objectmgr.cpp; names ours). Client 0x43fa60, server
// 0x1001abe2; Client 0x43fb20, server 0x1001ac75.
DRESULT om_CreateAttachment(ObjectMgr *pMgr, LTObject *pParent, D_WORD childID, DDWORD iSocket,
	DVector *pOffset, DRotation *pRotOffset, Attachment **ppAttachment);
DRESULT om_RemoveAttachment(ObjectMgr *pMgr, LTObject *pParent, Attachment *pAttachment);

// s_object.cpp (the NOLF names). Client 0x449f00, server 0x1001f4bf.
LTObject* sm_FindObjectByID(CServerMgr *pServerMgr, D_WORD objectID);
// server_demo.cpp range (name from NOLF). Client 0x44a0b0, server 0x1001f5c9.
DRESULT sm_SetObjectState(CServerMgr *pServerMgr, LTObject *pObj, DDWORD state);

// s_object.cpp: marks a change of an object for the clients. Server
// 0x1001ee41. Client.exe expands it in its callers (Client 0x450280),
// so it is an inline function. The string names it.
inline DRESULT sm_SetObjectChangeFlags(CServerMgr *pServerMgr, LTObject *pObj, DDWORD flags)
{
	LTRecord *pRecord;

	if (!(pObj->m_InternalFlags & IFLAG_INWORLD))
		RETURN_ERROR_PARAM(1, SetObjectChangeFlags, DE_OBJECTNOTINWORLD, pObj->sd->m_pClass->m_ClassName);

	pRecord = &pServerMgr->m_ObjectMap[pObj->m_ObjectID];
	if (pRecord->m_nRecordType != 1 || !pRecord->m_pRecordData)
		RETURN_ERROR_PARAM(1, SetObjectChangeFlags, DE_ERROR, pObj->sd->m_pClass->m_ClassName);

	if (pObj->sd->m_ChangeFlags == 0 && pServerMgr->m_Unknown_0x1a0 && pServerMgr->m_pWorldData)
	{
		pObj->sd->m_pChangedNext = pServerMgr->m_ChangedObjectHead;
		pServerMgr->m_ChangedObjectHead = pObj;
	}

	pObj->sd->m_ChangeFlags |= flags;
	return DE_OK;
}


// (ServerDE functions, server 0x10024d13..0x10025af5)

// The server data of an object keeps its model and skin file as a
// UsedFile (filemgr.h).
#define SD_MODELFILE(pObj)	((UsedFile*)(pObj)->sd->m_pModelFile)
#define SD_SKINFILE(pObj)	((UsedFile*)(pObj)->sd->m_pSkinFile)

// The parts of Model (model.cpp) that ServerDE reads. There is no
// Model header yet.
#define MODEL_NODES(pModel)			(*(CMoArray<ModelNodeP9*>*)((DBYTE*)(pModel) + 0x80))	// (server 0x100257a6, 0x100257b2)
#define MODEL_COMMANDSTRING(pModel)	(*(char**)((DBYTE*)(pModel) + 0xd0))			// (server 0x10025329)
#define MODEL_ANIMS(pModel)			(*(DBYTE**)((DBYTE*)(pModel) + 0xf4))			// 0x74 bytes each (server 0x100253ff)
#define MODELANIM_SIZE				0x74

// A model node: the name is at +0x00 (server 0x100257bb).
struct ModelNodeP9
{
	char		*m_pName;
};

// The flags of LTAnimTracker are a word (server 0x100254ee: `mov ax`,
// 0x1002551b: `mov word`). de_objects.h has m_Flags as a byte.
#define TRK_FLAGS(pTracker)		(*(D_WORD*)&(pTracker)->m_Flags)
#define AT_LOOPING				(1<<1)	// (server 0x100254f9)

// The index of the current animation (the 3.x name; an inline).
inline DDWORD trk_GetCurAnimIndex(LTAnimTracker *pTracker)
{
	return (DDWORD)(((DBYTE*)pTracker->m_Unknown_0x30 - MODEL_ANIMS(pTracker->m_pModel)) / MODELANIM_SIZE);
}

// animtracker.cpp (the 3.x names).
DBOOL	trk_IsStopped(LTAnimTracker *pTracker);									// Client 0x401090, server 0x1000106f
DBOOL	trk_SetCurAnim(LTAnimTracker *pTracker, DDWORD iAnim, DBOOL bTransition);	// Client 0x401120, server 0x100010e1
void	trk_Reset(LTAnimTracker *pTracker);										// Client 0x4011c0, server 0x1000115f

// impl_common.cpp (names ours). The common part of
// SetModelNodeHideStatus: Client 0x42a3f0, server 0x1001060b.
DRESULT	ic_SetModelNodeHideStatus(HOBJECT hObj, char *pNodeName, DBOOL bHidden);

// servermgr.cpp and s_object.cpp (the NOLF names where they agree).
void	sm_PingObjects(CServerMgr *pServerMgr, LTObject *pObj);				// Client 0x454cd0, server 0x1002804c
void	sm_UpdateObjectBBox(CServerMgr *pServerMgr, LTObject *pObj);		// Client 0x4493b0, server 0x1001eadd
void	sm_SendToClient(CServerMgr *pServerMgr, Client *pClient, int packetID, CPacket *pPacket, DDWORD unknown, DDWORD flags);	// Client 0x447b40, server 0x1001de92

// The object state flags of SetObjectState (IFLAG_ of de_objects.h).
// moveobject.cpp: a world model that loses FLAG_BOXPHYSICS (the NOLF
// name). Client 0x437680, server 0x10015a46.
void	obj_RetransformWorldModel(LTObject *pObj);

// The server object change flags (the bits of SObjData::m_ChangeFlags).
// Names ours.
#define OCF_POSITION		(1<<0)
#define OCF_ROTATION		(1<<2)
#define OCF_FLAGS			(1<<3)
#define OCF_SCALE			(1<<4)
#define OCF_MODELINFO		(1<<5)	// also the sprite clipper poly
#define OCF_COLORINFO		(1<<6)
#define OCF_ATTACHMENTS		(1<<8)	// also the hidden nodes (the NOLF name CF_ATTACHMENTS)
#define OCF_ROTGUARANTEED	(1<<10)


// moveobject.cpp. Client 0x43ad80, server 0x10017b47.
void	RotateWorldModel(MoveState *pState, DRotation *pNewRot);

// server_extradata.cpp (the 3.x names). The data that each object type
// keeps (the model, the sprite): Client 0x44ae30..0x44af10, server
// 0x100200d3..0x1002018c.
struct ExtraDataBackup
{
	DBYTE		m_Tracker[0x44];	// +0x00 the LTAnimTracker of a model
	void		*m_pModelFile;		// +0x44 (server 0x10020138)
	void		*m_pSkinFile;		// +0x48 (server 0x10020140)
};
DRESULT	sm_InitExtraData(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct);	// Client 0x44ae30, server 0x100200d3
DRESULT	sm_TermExtraData(CServerMgr *pServerMgr, LTObject *pObj);								// Client 0x44ae60, server 0x100200f8
void	BackupExtraData(LTObject *pObj, ExtraDataBackup *pBackup);								// Client 0x44ae90, server 0x10020118
void	RestoreExtraData(LTObject *pObj, ExtraDataBackup *pBackup);								// Client 0x44af10, server 0x1002018c

// server_filemgr.cpp (name ours): the file name of a UsedFile, or "".
// Client 0x44b490, server 0x100205eb.
char*	sfm_GetUsedFilename(ServerFileMgr *pMgr, UsedFile *pFile);

// concommand.cpp. Client 0x415010, server 0x1000469d.
int		cp_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs);

// A message for the clients (name ours). 0x158 bytes: the bank
// CServerMgr::m_MessageBank (server 0x1001e039). Each client that gets
// it has a MessageNode in its m_Messages list; the message has a list
// of its nodes.
struct MessageNodeP9
{
	DLink		m_ClientLink;		// +0x00 in Client::m_Messages (server 0x1001e0bb)
	DLink		m_MessageLink;		// +0x0c in ServerMessageP9::m_Nodes; m_pData = this
};

struct ServerMessageP9
{
	void		Release();

	DBYTE		m_Unknown_0x0[0x138];	// +0x000 not known
	DList		m_Nodes;			// +0x138 (server 0x1001e05a)
	DDWORD		m_RefCount;			// +0x148 (server 0x1001e0e5)
	DBYTE		m_Unknown_0x14c[0xc];
};
typedef char __check_ServerMessageP9[(sizeof(ServerMessageP9) == 0x158) ? 1 : -1];


// ------------------------------------------------------------------ //
// The CommonLT of the server.
// ------------------------------------------------------------------ //

// The shared part (impl_common.cpp) implements Parse, GetObjectType,
// GetModelAnimUserDims, GetRotationVectors and SetupEuler.
class CLTCommonShared : public CommonLT
{
public:
	virtual DRESULT	Parse(ConParse *pParse);
	virtual DRESULT GetObjectType(HOBJECT hObj, DDWORD *type);
	virtual DRESULT	GetModelAnimUserDims(HOBJECT hObject, DVector *pDims, HMODELANIM hAnim);
	virtual DRESULT GetRotationVectors(DRotation &rot, DVector &up, DVector &right, DVector &forward);
	virtual DRESULT SetupEuler(DRotation &rot, float pitch, float yaw, float roll);
	virtual DRESULT	CreateMessage(LMessage* &pMsg);
};

// 8 bytes. Vtable server 0x10042694, Client 0x47bad0.
class CLTCommonServer : public CLTCommonShared
{
public:
					CLTCommonServer(CServerMgr *pServerMgr)	{m_pServerMgr = pServerMgr;}

	virtual DRESULT	CreateMessage(LMessage* &pMsg);
	virtual DRESULT GetPointStatus(DVector *pPoint);
	virtual DRESULT GetPointShade(DVector *pPoint, DVector *pColor);
	virtual DRESULT	GetPolyTextureFlags(HPOLY hPoly, DDWORD *pFlags);

public:
	CServerMgr		*m_pServerMgr;		// +0x04
};


// ------------------------------------------------------------------ //
// The PhysicsLT of the server.
// ------------------------------------------------------------------ //

// 12 bytes. Vtable server 0x10042650, Client 0x47ba8c. PhysicsLT
// (impl_common.cpp) implements the functions that are not here.
class CLTPhysicsServer : public PhysicsLT
{
public:
					CLTPhysicsServer(CServerMgr *pServerMgr)
					{
						m_pServerMgr = pServerMgr;
						m_ClientServerType = ServerType;
					}

	virtual DRESULT	SetVelocity(HOBJECT hObj, DVector *pVel);
	virtual DRESULT	SetAcceleration(HOBJECT hObj, DVector *pAccel);
	virtual DRESULT	SetObjectDims(HOBJECT hObj, DVector *pNewDims, DDWORD flags);
	virtual DRESULT MoveObject(HOBJECT hObj, DVector *pPos, DDWORD flags);
	virtual DRESULT GetWorldObject(HOBJECT *hObj);
	virtual DRESULT GetGlobalForce(DVector &vec);
	virtual DRESULT SetGlobalForce(DVector &vec);

public:
	CServerMgr		*m_pServerMgr;		// +0x08
};


// ------------------------------------------------------------------ //
// ServerDE.
// ------------------------------------------------------------------ //

// 0x2b0 bytes. Vtable server 0x100426bc, Client 0x47baf8: the 32
// CSBase functions (csbase.cpp; StartHMessageWrite is here), then the
// ServerDE virtuals.
class CLTServer : public ServerDE
{
public:
	friend ServerDE* si_CreateServerDE2(CServerMgr *pServerMgr);

	virtual			~CLTServer();

	virtual HMESSAGEWRITE	StartHMessageWrite();

	virtual HOBJECT GetWorldObject();
	virtual DRESULT GetGlobalForce(DVector *pVec);
	virtual DRESULT SetGlobalForce(DVector *pVec);
	virtual DRESULT	GetWorldBox(DVector &min, DVector &max);
	virtual HMESSAGEWRITE	StartSpecialEffectMessage(LPBASECLASS pObject);
	virtual HMESSAGEWRITE	StartInstantSpecialEffectMessage(DVector *pPos);
	virtual HMESSAGEWRITE	StartMessageToObject(LPBASECLASS pSender, HOBJECT hSendTo, DDWORD messageID);
	virtual DRESULT			StartMessageToServer(LPBASECLASS pSender, DDWORD messageID, HMESSAGEWRITE *hWrite);
	virtual HMESSAGEWRITE	StartMessage(HCLIENT hSendTo, DBYTE messageID);
	virtual DRESULT			EndMessage2(HMESSAGEWRITE hMessage, DDWORD flags);
	virtual DRESULT			EndMessage(HMESSAGEWRITE hMessage);
	virtual DRESULT	SetObjectSFXMessage(HOBJECT hObject, LMessage &msg);
	virtual DRESULT SendToObject(LMessage &msg, DDWORD msgID, HOBJECT hSender, HOBJECT hSendTo, DDWORD flags);
	virtual DRESULT SendToServer(LMessage &msg, DDWORD msgID, HOBJECT hSender, DDWORD flags);
	virtual DRESULT SendToClient(LMessage &msg, DBYTE msgID, HCLIENT hSendTo, DDWORD flags);
	virtual DRESULT	SendSFXMessage(LMessage &msg, DVector &pos, DDWORD flags);
	virtual DRESULT GetClientPing(HCLIENT hClient, float &ping);
	virtual DRESULT GetRotationVectors(DRotation *pRotation, DVector *pUp, DVector *pRight, DVector *pForward);
	virtual DRESULT	SetupEuler(DRotation *pRotation, float pitch, float yaw, float roll);
	virtual float	GetObjectMass(HOBJECT hObj);
	virtual void	SetObjectMass(HOBJECT hObj, float mass);
	virtual float	GetForceIgnoreLimit(HOBJECT hObj, float &limit);
	virtual void	SetForceIgnoreLimit(HOBJECT hObj, float limit);
	virtual DRESULT	SetFrictionCoefficient(HOBJECT hObj, float coeff);
	virtual DRESULT MoveObject(HOBJECT hObj, DVector *pNewPos);
	virtual DRESULT	GetStandingOn(HOBJECT hObj, CollisionInfo *pInfo);
	virtual DRESULT GetNetFlags(HOBJECT hObj, DDWORD &flags);
	virtual DRESULT SetNetFlags(HOBJECT hObj, DDWORD flags);
	virtual void	GetObjectDims(HOBJECT hObj, DVector *pNewDims);
	virtual DRESULT	SetObjectDims(HOBJECT hObj, DVector *pNewDims);
	virtual DRESULT	SetObjectDims2(HOBJECT hObj, DVector *pNewDims);
	virtual DRESULT	GetVelocity(HOBJECT hObj, DVector *pVel);
	virtual DRESULT	SetVelocity(HOBJECT hObj, DVector *pVel);
	virtual DRESULT	GetAcceleration(HOBJECT hObj, DVector *pAccel);
	virtual DRESULT	SetAcceleration(HOBJECT hObj, DVector *pAccel);
	virtual DRESULT	GetModelAnimUserDims(HOBJECT hObj, DVector *pDims, HMODELANIM hAnim);
	virtual DRESULT GetPolyTextureFlags(HPOLY hPoly, DDWORD *pFlags);

public:
	CServerMgr		*m_pServerMgr;		// +0x2ac
};


void si_SetupServerDE(ServerDE *pServerDE);


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// The globals of the object searches (names ours). Server .bss
// 0x1004e4b8..0x1004e537, Client 0x48c610..0x48c68f. The three
// DVector globals have the empty DVector constructor: the static
// initializers server 0x10020f1a, 0x10020f20, 0x10020f26 (Client
// 0x44b4b0, 0x44b4d0, 0x44b4f0) do nothing.
static float		g_ConeAngle;			// server 0x1004e4b8, Client 0x48c610
static DVector		*g_pConePos;			// server 0x1004e4bc, Client 0x48c614
static DVector		*g_pSpherePos;			// server 0x1004e4c0, Client 0x48c618
static ObjectList	*g_pFindList;			// server 0x1004e4c4, Client 0x48c61c
static DVector		g_ConeCenter;			// server 0x1004e4c8
static float		g_ConeCos;				// server 0x1004e4d4
static DVector		g_ConeDir;				// server 0x1004e4d8, Client 0x48c630
static DVector		g_ConePoints[5];		// server 0x1004e4e8
static float		g_ConeRadius;			// server 0x1004e524
static float		g_SphereRadius;			// server 0x1004e528, Client 0x48c680
static float		g_SphereRadius2;		// server 0x1004e52c, Client 0x48c684
static float		g_SphereRadiusSqr;		// server 0x1004e530, Client 0x48c688
static float		g_ConeRadius2;			// server 0x1004e534


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Server 0x10020f83. Client.exe has one copy for ClientDE and ServerDE
// (Client 0x405470, w_DoLightLookup of clientde_impl.cpp): the two files
// must have the same code (maybe an inline in a header in retail). The
// light of the world at a point: the eight cells of the light grid
// around it, blended along y, then x, then z. The shape is the NOLF
// shape (server/shade.cpp).
// NEAR: the same size and the same instructions in the two binaries.
// Only the stack slots are different: retail keeps iy and iz in locals,
// ours puts them in the dead parameter slots (NOLF has the same
// difference).
static void w_DoLightLookup(LightTable *pTable, DVector *pPos, DBYTE *pRGB)
{
	DVector vSample[8];
	DVector vNear, vFar;
	DVector vLeft, vRight;
	DVector vInv;
	DBYTE *pCell;
	int ix, iy, iz;

	DVector v;

	v.x = pPos->x - pTable->m_Origin.x;
	v.y = pPos->y - pTable->m_Origin.y;
	v.z = pPos->z - pTable->m_Origin.z;
	v.x *= pTable->m_InvCellSize.x;
	v.y *= pTable->m_InvCellSize.y;
	v.z *= pTable->m_InvCellSize.z;

	ix = (int)v.x;
	iy = (int)v.y;
	iz = (int)v.z;

	if (ix < 0)
		ix = 0;
	else if (ix > pTable->m_MaxX)
		ix = pTable->m_MaxX;

	if (iy < 0)
		iy = 0;
	else if (iy > pTable->m_MaxY)
		iy = pTable->m_MaxY;

	if (iz < 0)
		iz = 0;
	else if (iz > pTable->m_MaxZ)
		iz = pTable->m_MaxZ;

	v.x -= (float)floor(v.x);
	v.y -= (float)floor(v.y);
	v.z -= (float)floor(v.z);

	vInv.x = 1.0f - v.x;
	vInv.y = 1.0f - v.y;
	vInv.z = 1.0f - v.z;

	pCell = &pTable->m_pData[(ix + pTable->m_YStride*iy + pTable->m_ZStride*iz) * 4];

	vSample[0].x = pCell[pTable->m_YStride*4 + 2];
	vSample[0].y = pCell[pTable->m_YStride*4 + 1];
	vSample[0].z = pCell[pTable->m_YStride*4 + 0];
	vSample[1].x = pCell[(pTable->m_YStride + 1)*4 + 2];
	vSample[1].y = pCell[(pTable->m_YStride + 1)*4 + 1];
	vSample[1].z = pCell[(pTable->m_YStride + 1)*4 + 0];
	vSample[2].x = pCell[2];
	vSample[2].y = pCell[1];
	vSample[2].z = pCell[0];
	vSample[3].x = pCell[6];
	vSample[3].y = pCell[5];
	vSample[3].z = pCell[4];

	pCell += pTable->m_ZStride*4;

	vSample[4].x = pCell[pTable->m_YStride*4 + 2];
	vSample[4].y = pCell[pTable->m_YStride*4 + 1];
	vSample[4].z = pCell[pTable->m_YStride*4 + 0];
	vSample[5].x = pCell[(pTable->m_YStride + 1)*4 + 2];
	vSample[5].y = pCell[(pTable->m_YStride + 1)*4 + 1];
	vSample[5].z = pCell[(pTable->m_YStride + 1)*4 + 0];
	vSample[6].x = pCell[2];
	vSample[6].y = pCell[1];
	vSample[6].z = pCell[0];
	vSample[7].x = pCell[6];
	vSample[7].y = pCell[5];
	vSample[7].z = pCell[4];

	vLeft.x  = vInv.y * vSample[2].x;
	vLeft.y  = vInv.y * vSample[2].y;
	vLeft.z  = vInv.y * vSample[2].z;
	vLeft.x += v.y * vSample[0].x;
	vLeft.y += v.y * vSample[0].y;
	vLeft.z += v.y * vSample[0].z;

	vRight.x  = vInv.y * vSample[3].x;
	vRight.y  = vInv.y * vSample[3].y;
	vRight.z  = vInv.y * vSample[3].z;
	vRight.x += v.y * vSample[1].x;
	vRight.y += v.y * vSample[1].y;
	vRight.z += v.y * vSample[1].z;

	vNear.x  = vInv.x * vLeft.x;
	vNear.y  = vInv.x * vLeft.y;
	vNear.z  = vInv.x * vLeft.z;
	vNear.x += v.x * vRight.x;
	vNear.y += v.x * vRight.y;
	vNear.z += v.x * vRight.z;

	vLeft.x  = vInv.y * vSample[6].x;
	vLeft.y  = vInv.y * vSample[6].y;
	vLeft.z  = vInv.y * vSample[6].z;
	vLeft.x += v.y * vSample[4].x;
	vLeft.y += v.y * vSample[4].y;
	vLeft.z += v.y * vSample[4].z;

	vRight.x  = vInv.y * vSample[7].x;
	vRight.y  = vInv.y * vSample[7].y;
	vRight.z  = vInv.y * vSample[7].z;
	vRight.x += v.y * vSample[5].x;
	vRight.y += v.y * vSample[5].y;
	vRight.z += v.y * vSample[5].z;

	vFar.x  = vInv.x * vLeft.x;
	vFar.y  = vInv.x * vLeft.y;
	vFar.z  = vInv.x * vLeft.z;
	vFar.x += v.x * vRight.x;
	vFar.y += v.x * vRight.y;
	vFar.z += v.x * vRight.z;

	vRight.x  = vInv.z * vNear.x;
	vRight.y  = vInv.z * vNear.y;
	vRight.z  = vInv.z * vNear.z;
	vRight.x += v.z * vFar.x;
	vRight.y += v.z * vFar.y;
	vRight.z += v.z * vFar.z;

	pRGB[2] = (DBYTE)(int)vRight.x;
	pRGB[1] = (DBYTE)(int)vRight.y;
	pRGB[0] = (DBYTE)(int)vRight.z;
}


// Server 0x10020f2c, Client 0x44b510.
DBOOL si_GetPointShade(DVector *pPoint, DVector *pColor)
{
	DBYTE color[4];

	if (g_pServerMgr->m_pWorldData)
	{
		w_DoLightLookup(&g_pServerMgr->m_pWorldData->m_LightTable, pPoint, color);
		pColor->x = (float)color[2];
		pColor->y = (float)color[1];
		pColor->z = (float)color[0];
		return DTRUE;
	}

	return DFALSE;
}


// Server 0x10021382 (Client: the same function inlines si_CreateServerDE2,
// 0x44b590). CServerMgr::Init calls it (server 0x10025fc4).
static inline ServerDE* si_CreateServerDE2(CServerMgr *pServerMgr);

ServerDE* si_CreateServerDE(CServerMgr *pServerMgr)
{
	return si_CreateServerDE2(pServerMgr);
}


// Server 0x1002138d.
static inline ServerDE* si_CreateServerDE2(CServerMgr *pServerMgr)
{
	CLTServer *pServer;

	pServer = new CLTServer;
	if (pServer)
	{
		pServer->m_pServerMgr = pServerMgr;
		si_SetupServerDE(pServer);
		pServer->m_pCommonLT = new CLTCommonServer(pServerMgr);
		pServer->m_pPhysicsLT = new CLTPhysicsServer(pServerMgr);
	}

	return pServer;
}


// Server 0x10021409, Client 0x44b620.
DRESULT CLTPhysicsServer::SetVelocity(HOBJECT hObj, DVector *pVel)
{
	if (hObj && pVel)
	{
		// Not a real change: nothing to do.
		if (VEC_DISTSQR(hObj->m_Velocity, *pVel) < 0.001f)
			return DE_OK;

		hObj->m_InternalFlags |= IFLAG_APPLYPHYSICS;
		VEC_COPY(hObj->m_Velocity, *pVel);
		return DE_OK;
	}

	RETURN_ERROR(1, ServerDE::SetVelocity, DE_INVALIDPARAMS);
}


// Server 0x1002149b, Client 0x44b6d0.
DRESULT CLTPhysicsServer::SetAcceleration(HOBJECT hObj, DVector *pAccel)
{
	if (!hObj)
		RETURN_ERROR(1, ServerDE::SetAcceleration, DE_INVALIDPARAMS);

	if (VEC_DISTSQR(hObj->m_Acceleration, *pAccel) >= 0.001f)
	{
		hObj->m_InternalFlags |= IFLAG_APPLYPHYSICS;
		VEC_COPY(hObj->m_Acceleration, *pAccel);
	}

	return DE_OK;
}


// Server 0x1002153b, Client 0x44b780.
DRESULT CLTPhysicsServer::MoveObject(HOBJECT hObj, DVector *pPos, DDWORD flags)
{
	if (!hObj)
		RETURN_ERROR(1, ServerDE::MoveObject, DE_INVALIDPARAMS);

	FullMoveObject(m_pServerMgr, hObj, pPos, 7);
	return DE_OK;
}


// Server 0x1002158f, Client 0x44b7e0.
DRESULT CLTPhysicsServer::SetObjectDims(HOBJECT hObj, DVector *pNewDims, DDWORD flags)
{
	DVector newDims;
	MoveState moveState;

	newDims = *pNewDims;

	CHECK_PARAMS(hObj && pNewDims, SPhysicsLT::SetObjectDims);

	if (pNewDims->x > g_DebugMaxDims || pNewDims->y > g_DebugMaxDims || pNewDims->z > g_DebugMaxDims)
	{
		dsi_PrintToConsole("ServerDE::SetObjectDims: dims larger than 'DebugMaxDims'");
		dsi_PrintToConsole("Object class: %s, dims (%.2f, %.2f, %.2f)",
			hObj->sd->m_pClass->m_ClassName, pNewDims->x, pNewDims->y, pNewDims->z);
	}

	// Not allowed to change a WorldModel's dimensions!
	if (hObj->m_ObjectType != OT_CONTAINER && hObj->m_ObjectType != OT_WORLDMODEL)
	{
		moveState.Setup(g_pServerMgr->m_pWorldData->m_pWorldBsp, (CMoveAbstract*)g_pServerMgr->m_MoveAbstract, hObj, hObj->m_BPriority);
		if (ChangeObjectDimensions(&moveState, &newDims, flags & SETDIMS_PUSHOBJECTS, TRUE))
		{
			return DE_OK;
		}
		else
		{
			*pNewDims = newDims;
			return DE_ERROR;
		}
	}
	else
	{
		return DE_INVALIDPARAMS;
	}
}


// Server 0x100216bb, Client 0x44b960.
DRESULT CLTPhysicsServer::GetWorldObject(HOBJECT *hObj)
{
	*hObj = (HOBJECT)m_pServerMgr->m_Unknown_0x378;
	return DE_OK;
}


// Server 0x100216cf, Client 0x44b980.
DRESULT CLTPhysicsServer::GetGlobalForce(DVector &vec)
{
	vec = m_pServerMgr->m_MotionInfo.m_Force;
	return DE_OK;
}


// Server 0x100216e8, Client 0x44b9b0.
DRESULT CLTPhysicsServer::SetGlobalForce(DVector &vec)
{
	m_pServerMgr->m_MotionInfo.SetForce(&vec);
	return DE_OK;
}


// Server 0x100216ff, Client 0x44ba50.
DRESULT CLTCommonServer::GetPointStatus(DVector *pPoint)
{
	if (!m_pServerMgr->m_pWorldData)
		return DE_NOTINWORLD;

	return ic_IsPointInsideWorld(m_pServerMgr->m_pWorldData->m_pWorldBsp->m_RootNode, pPoint) ? DE_INSIDE : DE_OUTSIDE;
}


// Server 0x1002172c, Client 0x44ba90.
DRESULT CLTCommonServer::GetPointShade(DVector *pPoint, DVector *pColor)
{
	return si_GetPointShade(pPoint, pColor);
}


// Server 0x100217e1 (Client: inline in GetPolyTextureFlags; the
// server compiler does not expand it at /O1). The
// node of an HPOLY: the high word is the world model (0xFFFF: the main
// world), the low word the node index. Name ours.
static inline Node* w_GetNodeFromHPoly(MainWorld *pWorld, HPOLY hPoly)
{
	DDWORD		worldIndex, nodeIndex;
	WorldBsp	*pBsp;

	worldIndex = hPoly >> 16;
	nodeIndex = hPoly & 0xFFFF;

	if (worldIndex == 0xFFFF)
	{
		pBsp = pWorld->m_pWorldBsp;
	}
	else
	{
		if (worldIndex >= pWorld->m_nWorldModels)
			return DNULL;

		pBsp = pWorld->m_WorldModels[worldIndex]->m_pOriginalBsp;
	}

	if (nodeIndex >= pBsp->m_nNodes)
		return DNULL;

	return (Node*)pBsp->m_Nodes[nodeIndex].m_pPoly;
}


// Server 0x10021741, Client 0x44bab0.
DRESULT CLTCommonServer::GetPolyTextureFlags(HPOLY hPoly, DDWORD *pFlags)
{
	WorldPoly *pPoly;

	if (!m_pServerMgr->m_pWorldData)
		RETURN_ERROR(2, CommonLT::GetPolyTextureFlags, LT_NOTINITIALIZED);

	*pFlags = 0;
	pPoly = (WorldPoly*)w_GetNodeFromHPoly(m_pServerMgr->m_pWorldData, hPoly);
	if (pPoly)
	{
		*pFlags = pPoly->m_pSurface->m_Unknown_0x54;
		return DE_OK;
	}

	RETURN_ERROR(2, CommonLT::GetPolyTextureFlags, DE_ERROR);
}


// Server 0x10021828, Client 0x44bba0.
DRESULT CLTCommonServer::CreateMessage(LMessage* &pMsg)
{
	pMsg = &m_pServerMgr->CreatePacket()->m_Msg;
	return DE_OK;
}


// Server 0x1002185b, Client 0x44bbc0.
DRESULT CLTServer::GetClientPing(HCLIENT hClient, float &ping)
{
	CBaseConn *pConn;

	if (!hClient)
		RETURN_ERROR(2, ServerDE::GetClientPing, DE_INVALIDPARAMS);

	pConn = HCLIENT_TO_CLIENT(hClient)->m_ConnectionID;
	if (pConn)
	{
		ping = *(float*)&pConn->m_Unknown8c;	// the ping (name not known in netmgr.h)
		return DE_OK;
	}

	RETURN_ERROR(2, ServerDE::GetPing, LT_NOTINITIALIZED);
}


// Server 0x100218e3, Client 0x44bc60.
DRESULT CLTServer::GetNetFlags(HOBJECT hObj, DDWORD &flags)
{
	if (!hObj)
		RETURN_ERROR(2, GetNetFlags, DE_INVALIDPARAMS);

	flags = hObj->sd->m_NetFlags;
	return DE_OK;
}


// Server 0x10021933, Client 0x44bcc0.
DRESULT CLTServer::SetNetFlags(HOBJECT hObj, DDWORD flags)
{
	if (!hObj)
		RETURN_ERROR(2, SetNetFlags, DE_INVALIDPARAMS);

	// Only a model can have NETFLAG_POSUNGUARANTEED.
	if (hObj->m_ObjectType != OT_MODEL)
		flags &= ~1;

	hObj->sd->m_NetFlags = (D_WORD)flags;
	return DE_OK;
}


// Server 0x1002198d, Client 0x44bd20.
DRESULT CLTServer::GetWorldBox(DVector &min, DVector &max)
{
	if (m_pServerMgr->m_pWorldData && m_pServerMgr->m_pWorldData->m_pWorldBsp)
	{
		min = m_pServerMgr->m_pWorldData->m_pWorldBsp->m_MinBoxExpanded;
		max = m_pServerMgr->m_pWorldData->m_pWorldBsp->m_MaxBoxExpanded;
		return DE_OK;
	}

	RETURN_ERROR(2, ServerDE::GetWorldBox, LT_NOTINITIALIZED);
}


// Server 0x10021a09, Client 0x44bdc0.
// RETAIL BUG: the limit parameter is not set; only the return value
// has the limit.
float CLTServer::GetForceIgnoreLimit(HOBJECT hObj, float &limit)
{
	float ret = 0.0f;

	m_pPhysicsLT->GetForceIgnoreLimit(hObj, ret);
	return ret;
}


// Server 0x10021a2b, Client 0x44bdf0.
void CLTServer::SetForceIgnoreLimit(HOBJECT hObj, float limit)
{
	m_pPhysicsLT->SetForceIgnoreLimit(hObj, limit);
}


// Server 0x10021a45, Client 0x44be10.
DRESULT CLTServer::GetVelocity(HOBJECT hObj, DVector *pVel)
{
	return m_pPhysicsLT->GetVelocity(hObj, pVel);
}


// Server 0x10021a5b, Client 0x44be30.
DRESULT CLTServer::SetVelocity(HOBJECT hObj, DVector *pVel)
{
	return m_pPhysicsLT->SetVelocity(hObj, pVel);
}


// Server 0x10021a71, Client 0x44be50.
DRESULT CLTServer::GetAcceleration(HOBJECT hObj, DVector *pAccel)
{
	return m_pPhysicsLT->GetAcceleration(hObj, pAccel);
}


// Server 0x10021a87, Client 0x44be70.
DRESULT CLTServer::SetAcceleration(HOBJECT hObj, DVector *pAccel)
{
	return m_pPhysicsLT->SetAcceleration(hObj, pAccel);
}


// Server 0x10021a9d, Client 0x44be90.
float CLTServer::GetObjectMass(HOBJECT hObj)
{
	float mass;

	m_pPhysicsLT->GetObjectMass(hObj, mass);
	return mass;
}


// Server 0x10021ab9, Client 0x44beb0.
void CLTServer::SetObjectMass(HOBJECT hObj, float mass)
{
	m_pPhysicsLT->SetObjectMass(hObj, mass);
}


// Server 0x10021ad3, Client 0x44bed0.
DRESULT CLTServer::MoveObject(HOBJECT hObj, DVector *pNewPos)
{
	return m_pPhysicsLT->MoveObject(hObj, pNewPos, 0);
}


// Server 0x10021aeb, Client 0x44bef0.
DRESULT CLTServer::GetStandingOn(HOBJECT hObj, CollisionInfo *pInfo)
{
	return m_pPhysicsLT->GetStandingOn(hObj, pInfo);
}


// Server 0x10021b01, Client 0x44bf10.
void CLTServer::GetObjectDims(HOBJECT hObj, DVector *pNewDims)
{
	m_pPhysicsLT->GetObjectDims(hObj, pNewDims);
}


// Server 0x10021b17, Client 0x44bf30.
DRESULT CLTServer::SetObjectDims(HOBJECT hObj, DVector *pNewDims)
{
	return m_pPhysicsLT->SetObjectDims(hObj, pNewDims, 0);
}


// Server 0x10021b2f, Client 0x44bf50.
DRESULT CLTServer::SetObjectDims2(HOBJECT hObj, DVector *pNewDims)
{
	return m_pPhysicsLT->SetObjectDims(hObj, pNewDims, SETDIMS_PUSHOBJECTS);
}


// Server 0x10021b47, Client 0x44bf70.
HOBJECT CLTServer::GetWorldObject()
{
	HOBJECT hObj;

	if (m_pPhysicsLT->GetWorldObject(&hObj) == DE_OK)
		return hObj;

	return DNULL;
}


// Server 0x10021b65, Client 0x44bf90.
DRESULT CLTServer::GetGlobalForce(DVector *pVec)
{
	if (!pVec)
		RETURN_ERROR(2, ServerDE::GetGlobalForce, DE_INVALIDPARAMS);

	return m_pPhysicsLT->GetGlobalForce(*pVec);
}


// Server 0x10021bb1, Client 0x44bfe0.
DRESULT CLTServer::SetGlobalForce(DVector *pVec)
{
	if (!pVec)
		RETURN_ERROR(2, ServerDE::SetGlobalForce, DE_INVALIDPARAMS);

	return m_pPhysicsLT->SetGlobalForce(*pVec);
}


// Server 0x10021bfd, Client 0x44c030.
DRESULT CLTServer::SetFrictionCoefficient(HOBJECT hObj, float coeff)
{
	return m_pPhysicsLT->SetFrictionCoefficient(hObj, coeff);
}


// Server 0x10021c17, Client 0x44c050.
DRESULT CLTServer::GetPolyTextureFlags(HPOLY hPoly, DDWORD *pFlags)
{
	return m_pCommonLT->GetPolyTextureFlags(hPoly, pFlags);
}


// Server 0x10021c2d, Client 0x44c070.
DRESULT CLTServer::GetModelAnimUserDims(HOBJECT hObj, DVector *pDims, HMODELANIM hAnim)
{
	return m_pCommonLT->GetModelAnimUserDims(hObj, pDims, hAnim);
}


// Server 0x10021c47, Client 0x44c090.
DRESULT CLTServer::GetRotationVectors(DRotation *pRotation, DVector *pUp, DVector *pRight, DVector *pForward)
{
	if (pRotation && pUp && pRight && pForward)
		return m_pCommonLT->GetRotationVectors(*pRotation, *pUp, *pRight, *pForward);

	RETURN_ERROR(2, ServerDE::GetRotationVectors, DE_INVALIDPARAMS);
}


// Server 0x10021cae, Client 0x44c110.
DRESULT CLTServer::SetupEuler(DRotation *pRotation, float pitch, float yaw, float roll)
{
	if (!pRotation)
		RETURN_ERROR(2, ServerDE::SetupEuler, DE_INVALIDPARAMS);

	return m_pCommonLT->SetupEuler(*pRotation, pitch, yaw, roll);
}


// Server 0x10021d11, Client 0x44c180.
HMESSAGEWRITE CLTServer::StartMessageToObject(LPBASECLASS pSender, HOBJECT hSendTo, DDWORD messageID)
{
	LMessageImpl *pMsg;

	if (pSender && hSendTo)
	{
		pMsg = &m_pServerMgr->CreatePacket()->m_Msg;
		pMsg->m_Type = MT_TOOBJECT;
		pMsg->m_hSender = pSender->m_hObject;
		pMsg->m_hSendTo = hSendTo;
		pMsg->m_MessageID = messageID;
		return pMsg;
	}

	GENERATE_ERROR(2, ServerDE::StartMessageToObject, 0, "NULL");
	return DNULL;
}


// Server 0x10021d7c, Client 0x44c200.
HMESSAGEWRITE CLTServer::StartMessage(HCLIENT hSendTo, DBYTE messageID)
{
	LMessageImpl *pMsg;

	pMsg = &m_pServerMgr->CreatePacket()->m_Msg;
	pMsg->m_Type = MT_TOCLIENT;
	pMsg->m_hClient = hSendTo;
	pMsg->m_MessageID = messageID;
	return pMsg;
}


// Server 0x10021da3, Client 0x44c230.
DRESULT CLTServer::StartMessageToServer(LPBASECLASS pSender, DDWORD messageID, HMESSAGEWRITE *hWrite)
{
	LMessageImpl *pMsg;

	if (pSender && hWrite)
	{
		pMsg = &m_pServerMgr->CreatePacket()->m_Msg;
		pMsg->m_Type = MT_TOSERVER;
		pMsg->m_MessageID = messageID;
		pMsg->m_hSender = pSender->m_hObject;
		*hWrite = pMsg;
		return DE_OK;
	}

	RETURN_ERROR(2, ServerDE::StartMessageToServer, DE_INVALIDPARAMS);
}


// Server 0x10021e13, Client 0x44c2b0.
HMESSAGEWRITE CLTServer::StartInstantSpecialEffectMessage(DVector *pPos)
{
	LMessageImpl *pMsg;

	if (!pPos)
	{
		GENERATE_ERROR(2, ServerDE::StartInstantSpecialEffectMessage, 0, "NULL");
		return DNULL;
	}

	pMsg = &m_pServerMgr->CreatePacket()->m_Msg;
	pMsg->m_Type = MT_INSTANTSFX;
	pMsg->m_vPos = *pPos;
	return pMsg;
}


// Server 0x10021e6e, Client 0x44c320.
HMESSAGEWRITE CLTServer::StartSpecialEffectMessage(LPBASECLASS pObject)
{
	LMessageImpl *pMsg;

	if (!pObject)
	{
		GENERATE_ERROR(2, ServerDE::StartSpecialEffectMessage, 0, "NULL");
		return DNULL;
	}

	pMsg = &m_pServerMgr->CreatePacket()->m_Msg;
	pMsg->m_Type = MT_SFX;
	pMsg->m_hSendTo = pObject->m_hObject;
	return pMsg;
}


// Server 0x10021ec7, Client 0x44c380.
// NEAR: Client.exe (/O2) only: the inline CPacket::Init expands
// CMoArray::SetSize two times more than retail (retail calls
// _DeleteAndDestroyArray, Client 0x43edf0, and SetSize, Client
// 0x40ab90). CLTClient::StartHMessageWrite (clientde_impl.cpp) has the
// same difference. server.dll is the same as retail.
HMESSAGEWRITE CLTServer::StartHMessageWrite()
{
	CPacket *pPacket;

	pPacket = m_pServerMgr->CreatePacket();
	pPacket->Init(0x2000, PACKET_DEFAULTSIZE);
	return &pPacket->m_Msg;
}


// Server 0x10021eeb, Client 0x44c410.
DRESULT CLTServer::EndMessage2(HMESSAGEWRITE hMessage, DDWORD flags)
{
	LMessageImpl	*pMsg;
	DRESULT			dResult;

	pMsg = (LMessageImpl*)hMessage;
	if (!pMsg)
		RETURN_ERROR(2, ServerDE::EndMessage2, DE_INVALIDPARAMS);

	// The case order is the order of the Client.exe code. server.dll
	// (/O1) puts the cases in a different order, but its tail merge
	// follows the source: TOSERVER uses a break and the DE_OK after the
	// switch (as in NOLF, servermessage.cpp).
	switch (pMsg->m_Type)
	{
		default:
			RETURN_ERROR(1, EndMessage, LT_ERROR);

		case MT_TOCLIENT:
			dResult = SendToClient(*pMsg, (DBYTE)pMsg->m_MessageID, pMsg->m_hClient, flags);
			pMsg->Release();
			return dResult;

		case MT_TOOBJECT:
			dResult = SendToObject(*pMsg, pMsg->m_MessageID, pMsg->m_hSender, pMsg->m_hSendTo, flags);
			pMsg->Release();
			return dResult;

		case MT_SFX:
			dResult = SetObjectSFXMessage(pMsg->m_hSendTo, *pMsg);
			pMsg->Release();
			return dResult;

		case MT_INSTANTSFX:
			SendSFXMessage(*pMsg, pMsg->m_vPos, flags);
			dResult = DE_OK;
			pMsg->Release();
			return dResult;

		case MT_TOSERVER:
			SendToServer(*pMsg, pMsg->m_MessageID, pMsg->m_hSender, flags);
			pMsg->Release();
			break;
	}

	return DE_OK;
}


// Server 0x10021fe3, Client 0x44c570.
DRESULT CLTServer::EndMessage(HMESSAGEWRITE hMessage)
{
	return EndMessage2(hMessage, MESSAGE_GUARANTEED);
}


// Server 0x10021ff7, Client 0x44c590.
DRESULT CLTServer::SendToClient(LMessage &msg, DBYTE msgID, HCLIENT hSendTo, DDWORD flags)
{
	LMessageImpl	*pMsg;
	DLink			*pCur;

	pMsg = (LMessageImpl*)&msg;
	pMsg->m_pPacket->WriteType(msgID);

	if (hSendTo)
	{
		sm_SendPacketToClient(m_pServerMgr, HCLIENT_TO_CLIENT(hSendTo), SMSG_MESSAGE, pMsg->m_pPacket, flags);
	}
	else
	{
		for (pCur = m_pServerMgr->m_Clients.m_Head.m_pNext; pCur != &m_pServerMgr->m_Clients.m_Head; pCur = pCur->m_pNext)
		{
			sm_SendPacketToClient(m_pServerMgr, (Client*)pCur->m_pData, SMSG_MESSAGE, pMsg->m_pPacket, flags);
		}
	}

	return DE_OK;
}


// Server 0x1002206a, Client 0x44c760.
DRESULT CLTServer::SendToObject(LMessage &msg, DDWORD msgID, HOBJECT hSender, HOBJECT hSendTo, DDWORD flags)
{
	LMessageImpl *pMsg;

	if (!hSendTo)
		RETURN_ERROR(2, ServerDE::SendToObject, DE_INVALIDPARAMS);

	pMsg = (LMessageImpl*)&msg;
	pMsg->m_pPacket->m_Pos = 1;
	pMsg->m_MessageID = msgID;
	hSendTo->sd->m_pClass->m_ObjectMessageFn(hSendTo->sd->m_pObject, hSender, msgID, pMsg);
	return DE_OK;
}


// Server 0x100220d8, Client 0x44c7e0.
DRESULT CLTServer::SetObjectSFXMessage(HOBJECT hObject, LMessage &msg)
{
	sm_SetObjectSpecialEffectMessage(m_pServerMgr, hObject, ((LMessageImpl&)msg).m_pPacket);
	return DE_OK;
}


// Server 0x100220f6, Client 0x44c810.
DRESULT CLTServer::SendSFXMessage(LMessage &msg, DVector &pos, DDWORD flags)
{
	sm_SendToVisibleClients(m_pServerMgr, SMSG_INSTANTSPECIALEFFECT, ((LMessageImpl&)msg).m_pPacket, DFALSE, pos, flags);
	return DE_OK;
}


// Server 0x1002211c, Client 0x44c840.
DRESULT CLTServer::SendToServer(LMessage &msg, DDWORD msgID, HOBJECT hSender, DDWORD flags)
{
	LMessageImpl	*pMsg;
	ServerShellDE	*pShell;

	pShell = g_pServerMgr->m_ClassMgr.m_pServerShell;
	if (pShell)
	{
		pMsg = (LMessageImpl*)&msg;
		pMsg->m_pPacket->m_Pos = 1;
		pShell->OnObjectMessage(pShell, pMsg->m_hSender->sd->m_pObject, pMsg->m_MessageID, pMsg);
		return DE_OK;
	}

	RETURN_ERROR(2, ServerDE::SendToServer, LT_NOTINITIALIZED);
}


// Server 0x10022187 (the scalar deleting destructor) and 0x100221a3,
// Client 0x44c8c0.
inline CLTServer::~CLTServer()
{
	delete m_pPhysicsLT;
	delete m_pCommonLT;
}



// Server 0x100221ed, Client 0x44c930.
void si_RelinquishList(ObjectList *pList)
{
	ObjectLink *pCur, *pNext;

	pCur = pList->m_pFirstLink;
	while (pCur)
	{
		pNext = pCur->m_pNext;
		sb_Free(&g_pServerMgr->m_ObjectLinkBank, pCur);
		pCur = pNext;
	}

	sb_Free(&g_pServerMgr->m_ObjectListBank, pList);
}


// Server 0x10022227, Client 0x44c970.
ObjectList* si_CreateObjectList()
{
	ObjectList *pList;

	// RETAIL BUG: no test for a failed allocation. The next line
	// writes through a NULL pointer.
	pList = (ObjectList*)sb_Allocate(&g_pServerMgr->m_ObjectListBank);
	pList->m_pFirstLink = DNULL;
	pList->m_nInList = 0;
	return pList;
}


// Server 0x10022240, Client 0x44c9c0.
ObjectLink* si_AddObjectToList(ObjectList *pList, HOBJECT hObj)
{
	ObjectLink *pLink;

	// RETAIL BUG: no test for a failed allocation.
	pLink = (ObjectLink*)sb_Allocate(&g_pServerMgr->m_ObjectLinkBank);
	pLink->m_pNext = pList->m_pFirstLink;
	pList->m_pFirstLink = pLink;
	pLink->m_hObject = hObj;
	pList->m_nInList++;
	return pLink;
}


// Server 0x10022266, Client 0x44ca10.
void si_RemoveObjectFromList(ObjectList *pList, HOBJECT hObj)
{
	ObjectLink **ppPrev, *pCur;

	ppPrev = &pList->m_pFirstLink;
	pCur = pList->m_pFirstLink;
	while (pCur)
	{
		if (pCur->m_hObject == hObj)
		{
			*ppPrev = pCur->m_pNext;
			pList->m_nInList--;
			sb_Free(&g_pServerMgr->m_ObjectLinkBank, pCur);
			return;
		}

		ppPrev = &pCur->m_pNext;
		pCur = pCur->m_pNext;
	}
}


// Server 0x1002229f, Client 0x44ca60.
DRESULT si_GetModelFrameBox(HOBJECT hObj, DVector *pMin, DVector *pMax)
{
	FrameBox *pBox;

	if (!hObj || hObj->m_ObjectType != OT_MODEL)
		RETURN_ERROR(1, ServerDE::GetModelFrameBox, DE_INVALIDPARAMS);

	pBox = TRACKER_FRAMEBOX(&((ModelInstance*)hObj)->m_AnimTracker);
	if (pBox)
	{
		VEC_ADD(*pMin, pBox->m_Min, hObj->m_Pos);
		VEC_ADD(*pMax, pBox->m_Max, hObj->m_Pos);
		return DE_OK;
	}

	RETURN_ERROR(1, si_GetModelFrameBox, DE_ERROR);
}


// Server 0x1002235e, Client 0x44cb30.
DRESULT si_SaveObjects(char *pszSaveFileName, ObjectList *pList, DDWORD dwParam, DDWORD flags)
{
	DStream *pStream;

	pStream = streamsim_Open(pszSaveFileName, "wb");
	if (!pStream)
		RETURN_ERROR(2, ServerDE::SaveObjects, DE_ERROR);

	sav_SaveObjects(g_pServerMgr, pStream, pList, dwParam, flags);
	pStream->Release();
	return DE_OK;
}


// Server 0x100223ce, Client 0x44cbb0.
DRESULT si_RestoreObjects(char *pszRestoreFileName, DDWORD dwParam, DDWORD flags)
{
	DStream *pStream;
	DRESULT dResult;

	pStream = streamsim_Open(pszRestoreFileName, "rb");
	if (!pStream)
		RETURN_ERROR(2, ServerDE::RestoreObjects, DE_ERROR);

	dResult = sav_RestoreObjects(g_pServerMgr, pStream, dwParam, flags);
	pStream->Release();
	return dResult;
}


// Server 0x1002243e, Client 0x44cc30.
DRESULT si_LoadWorld(char *pszWorldFileName, DDWORD flags)
{
	return g_pServerMgr->DoStartWorld(pszWorldFileName, flags, g_pServerMgr->m_TrueLastTime);
}


// Server 0x1002245c, Client 0x44cc50.
DRESULT si_RunWorld()
{
	return g_pServerMgr->DoRunWorld();
}


// Server 0x10022467, Client 0x44cc60.
DRESULT si_UpdateSessionName(const char *sName)
{
	return g_pServerMgr->m_NetMgr.UpdateSessionName((char*)sName);
}


// Server 0x1002247c, Client 0x44cc80.
DRESULT si_GetSessionName(char *sName, DDWORD dwBufferSize)
{
	if (!sName)
		RETURN_ERROR(1, ServerDE::GetSessionName, DE_INVALIDPARAMS);

	return g_pServerMgr->m_NetMgr.GetSessionName(sName, dwBufferSize);
}


// Server 0x100224ce, Client 0x44cce0.
DRESULT si_GetTcpIpAddress(char *sAddress, DDWORD dwBufferSize, D_WORD &hostPort)
{
	if (!sAddress)
		RETURN_ERROR(1, ServerDE::GetTcpIpAddress, DE_INVALIDPARAMS);

	return g_pServerMgr->m_NetMgr.GetTcpIpAddress(sAddress, dwBufferSize, hostPort);
}


// Server 0x10022524, Client 0x44cd40.
DRESULT si_SendToServerApp(char *pMsg)
{
	if (g_pServerMgr->m_pServerAppHandler)
		return g_pServerMgr->m_pServerAppHandler->ShellMessageFn(pMsg);

	return DE_NOTFOUND;
}


// The functions of the ServerDE function table (below in this file).
DRESULT     si_GetGameInfo(void **ppData, DDWORD *pLen);
HCLASS      si_GetClass(char *pName);
DRESULT     si_GetStaticObject(HCLASS hClass, HOBJECT *obj);
HCLASS      si_GetObjectClass(HOBJECT hObject);
DBOOL       si_IsKindOf(HCLASS hClass, HCLASS hTest);
LPBASECLASS si_CreateObject(HCLASS hClass, struct ObjectCreateStruct_t *pStruct);
LPBASECLASS si_CreateObjectProps(HCLASS hClass, struct ObjectCreateStruct_t *pStruct, char *pszProps);
void        si_RemoveObject(HOBJECT hObject);
DFLOAT      si_GetTime();
DFLOAT      si_GetFrameTime();
DDWORD      si_GetServerFlags();
DDWORD      si_SetServerFlags(DDWORD flags);
DRESULT     si_CacheFile(DDWORD fileType, char *pFilename);
DRESULT     si_GetNextPoly(HPOLY *hPoly);
int         si_IntRandom(int min, int max);
DFLOAT      si_RandomScale(DFLOAT scale);
void        si_BPrint(char *pMsg, ...);
void        si_CPrint(char *pMsg, ...);
DRESULT     si_GetSkyDef(struct SkyDef_t *pDef);
DRESULT     si_SetSkyDef(struct SkyDef_t *pDef);
DRESULT     si_AddObjectToSky(HOBJECT hObj, DDWORD index);
DRESULT     si_RemoveObjectFromSky(HOBJECT hObj);
HSTRING     si_FormatString(int messageCode, ...);
HSTRING     si_CopyString(HSTRING hString);
HSTRING     si_CreateString(char *pString);
DBOOL       si_CompareStrings(HSTRING hString1, HSTRING hString2);
DBOOL       si_CompareStringsUpper(HSTRING hString1, HSTRING hString2);
char*       si_GetStringData(HSTRING hString);
DRESULT     si_GetPortalFlags(char *pPortalName, DDWORD *pFlags);
DRESULT     si_SetPortalFlags(char *pPortalName, DDWORD flags);
DBOOL       si_CastRay(IntersectQuery *pQuery, IntersectInfo *pInfo);
DBOOL       si_GetPointShade(DVector *pPoint, DVector *pColor);
ObjectList* si_FindNamedObjects(char *pName);
ObjectList* si_FindObjectsTouchingSphere(DVector *pPosition, float radius);
ObjectList* si_FindObjectsTouchingCone(DVector *pPos, DVector *pDir, float angle, float dist);
void        si_RelinquishList(ObjectList *pList);
HOBJECT     si_ObjectToHandle(LPBASECLASS pObject);
LPBASECLASS si_HandleToObject(HOBJECT hObject);
ObjectList* si_CreateObjectList();
ObjectLink* si_AddObjectToList(ObjectList *pList, HOBJECT hObj);
void        si_RemoveObjectFromList(ObjectList *pList, HOBJECT hObj);
DRESULT     si_GetPropString(char *pPropName, char *pRet, int maxLen);
DRESULT     si_GetPropVector(char *pPropName, DVector *pRet);
DRESULT     si_GetPropReal(char *pPropName, float *pRet);
DRESULT     si_GetPropFlags(char *pPropName, DDWORD *pRet);
DRESULT     si_GetPropBool(char *pPropName, DBOOL *pRet);
DRESULT     si_GetPropLongInt(char *pPropName, long *pRet);
DRESULT     si_GetPropRotation(char *pPropName, DRotation *pRet);
DRESULT     si_GetPropRotationEuler(char *pPropName, DVector *pAngles);
DRESULT     si_GetPropGeneric(char *pPropName, GenericProp *pProp);
DRESULT     si_DoesPropExist(char *pPropName, int *pPropType);
DRESULT     si_AttachClient(HCLIENT hParent, HCLIENT hChild);
DRESULT     si_DetachClient(HCLIENT hClient);
HCLIENT     si_GetNextClient(HCLIENT hPrev);
HCLIENTREF  si_GetNextClientRef(HCLIENTREF hRef);
DDWORD      si_GetClientRefInfoFlags(HCLIENTREF hClient);
DBOOL       si_GetClientRefName(HCLIENTREF hClient, char *pName, int maxLen);
HOBJECT     si_GetClientRefObject(HCLIENTREF hClient);
DDWORD      si_GetClientID(HCLIENT hClient);
DBOOL       si_GetClientName(HCLIENT hClient, char *pName, int maxLen);
void        si_SetClientInfoFlags(HCLIENT hClient, DDWORD dwClientFlags);
DDWORD      si_GetClientInfoFlags(HCLIENT hClient);
void        si_SetClientUserData(HCLIENT hClient, void *pData);
void*       si_GetClientUserData(HCLIENT hClient);
void        si_KickClient(HCLIENT hClient);
DRESULT     si_SetClientViewPos(HCLIENT hClient, DVector *pPos);
void        si_RunGameConString(char *pString);
void        si_SetGameConVar(char *pName, char *pVal);
HCONVAR     si_GetGameConVar(char *pName);
float       si_GetVarValueFloat(HCONVAR hVar);
char*       si_GetVarValueString(HCONVAR hVar);
DBOOL       si_IsCommandOn(HCLIENT hClient, int command);
DRESULT     si_GetLastCollision(CollisionInfo *pInfo);
void        si_SetupRotationAroundPoint(DMatrix *pMat, DRotation *pRot, DVector *pPoint);
DRESULT     si_PlaySound(PlaySoundInfo *pPlaySoundInfo);
DRESULT     si_IsSoundDone(HSOUNDDE hSound, DBOOL *bDone);
DRESULT     si_GetSoundDuration(HSOUNDDE hSound, DFLOAT *fDuration);
DRESULT     si_KillSound(HSOUNDDE hSound);
DRESULT     si_CreateInterObjectLink(HOBJECT hOwner, HOBJECT hLinked);
void        si_BreakInterObjectLink(HOBJECT hOwner, HOBJECT hLinked);
DRESULT     si_CreateAttachment(HOBJECT hParent, HOBJECT hChild, char *pNodeName, DVector *pOffset, DRotation *pRotationOffset, HATTACHMENT *pAttachment);
DRESULT     si_RemoveAttachment(HATTACHMENT hAttachment);
DRESULT     si_FindAttachment(HOBJECT hParent, HOBJECT hChild, HATTACHMENT *hAttachment);
DBOOL       si_GetObjectColor(HOBJECT hObject, float *r, float *g, float *b, float *a);
DBOOL       si_SetObjectColor(HOBJECT hObject, float r, float g, float b, float a);
DDWORD      si_GetObjectUserFlags(HOBJECT hObj);
DRESULT     si_SetObjectUserFlags(HOBJECT hObj, DDWORD flags);
HOBJECT     si_GetNextObject(HOBJECT hObj);
HOBJECT     si_GetNextInactiveObject(HOBJECT hObj);
char*       si_GetObjectName(HOBJECT hObject);
void        si_SetNextUpdate(HOBJECT hObj, DFLOAT nextUpdate);
void        si_SetDeactivationTime(HOBJECT hObj, DFLOAT fDeactivationTime);
void        si_PingObjects(HOBJECT hObj);
void        si_GetObjectPos(HOBJECT hObj, DVector *pos);
void        si_SetObjectPos(HOBJECT hObj, DVector *pos);
void        si_ScaleObject(HOBJECT hObj, DVector *pNewScale);
DRESULT     si_GetObjectScale(HOBJECT hObj, DVector *pScale);
DRESULT     si_TeleportObject(HOBJECT hObj, DVector *pNewPos);
DRESULT     si_GetObjectRotation(HOBJECT hObj, DRotation *pRotation);
DRESULT     si_SetObjectRotation(HOBJECT hObj, DRotation *pRotation);
DRESULT     si_RotateObject(HOBJECT hObj, DRotation *pRotation);
DBYTE       si_GetBlockingPriority(HOBJECT hObj);
void        si_SetBlockingPriority(HOBJECT hObj, DBYTE pri);
DRESULT     si_ClipSprite(HOBJECT hObj, HPOLY hPoly);
void        si_TiltToPlane(HOBJECT hObj, DVector *pNormal);
DDWORD      si_GetObjectFlags(HOBJECT hObj);
void        si_SetObjectFlags(HOBJECT hObj, DDWORD flags);
int         si_GetObjectState(HOBJECT hObj);
void        si_SetObjectState(HOBJECT hObj, int state);
void        si_GetLightColor(HOBJECT hObj, float *r, float *g, float *b);
void        si_SetLightColor(HOBJECT hObj, float r, float g, float b);
float       si_GetLightRadius(HOBJECT hObj);
void        si_SetLightRadius(HOBJECT hObj, float radius);
DRESULT     si_GetModelCommandString(HOBJECT hObj, char *pStr, DDWORD maxLen);
DRESULT     si_SetModelNodeHideStatus(HOBJECT hObj, char *pNodeName, DBOOL bHidden);
DRESULT     si_GetAttachedModelNodeTransform(HATTACHMENT hAttachment, char *pChildNodeName, DVector *pPos, DRotation *pRot);
void        si_SetModelAnimation(HOBJECT hObj, HMODELANIM hAnim);
HMODELANIM  si_GetModelAnimation(HOBJECT hObj);
DRESULT     si_ResetModelAnimation(HOBJECT hObj);
DDWORD      si_GetModelPlaybackState(HOBJECT hObj);
void        si_SetModelLooping(HOBJECT hObj, DBOOL bLoop);
DBOOL       si_GetModelLooping(HOBJECT hObj);
DBOOL       si_GetModelFilenames(HOBJECT hObj, char *pFilename, int fileBufLen, char *pSkinName, int skinBufLen);
DRESULT     si_SetObjectFilenames(HOBJECT hObj, char *pFilename, char *pSkinName);
DRESULT     si_GetModelFrameBox(HOBJECT hObj, DVector *pMin, DVector *pMax);
int         si_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs);
DBOOL       si_GetContainerCode(HOBJECT hObj, D_WORD *pCode);
DDWORD      si_GetObjectContainers(HOBJECT hObj, HOBJECT *pContainerList, DDWORD *pFlagList, DDWORD maxListSize);
DDWORD      si_GetContainedObjects(HOBJECT hContainer, HOBJECT *pObjectList, DDWORD *pFlagList, DDWORD maxListSize);
DDWORD      si_GetPointContainers(DVector *pPoint, HOBJECT *pList, DDWORD maxListSize);
DRESULT     si_SaveObjects(char *pszSaveFileName, ObjectList *pList, DDWORD dwParam, DDWORD flags);
DRESULT     si_RestoreObjects(char *pszRestoreFileName, DDWORD dwParam, DDWORD flags);
DRESULT     si_LoadWorld(char *pszWorldFileName, DDWORD flags);
DRESULT     si_RunWorld();
DRESULT     si_UpdateSessionName(const char* sName);
DRESULT     si_GetSessionName(char* sName, DDWORD dwBufferSize);
DRESULT     si_SendToServerApp(char *pMsg);
DRESULT     si_GetTcpIpAddress(char* sAddress, DDWORD dwBufferSize, D_WORD &hostPort);
FileEntry*  si_GetFileList(char *pDirName);


// Fills the function table of ServerDE. The order is the order of
// the retail stores. GetPropVector and GetPropColor use one function;
// SetModelFilenames and SetObjectFilenames use one function. Server
// 0x10022540, Client 0x44cd60.
void si_SetupServerDE(ServerDE *pServerDE)
{
	pServerDE->GetGameInfo                 = si_GetGameInfo;
	pServerDE->GetClass                    = si_GetClass;
	pServerDE->GetStaticObject             = si_GetStaticObject;
	pServerDE->GetObjectClass              = si_GetObjectClass;
	pServerDE->IsKindOf                    = si_IsKindOf;
	pServerDE->CreateObject                = si_CreateObject;
	pServerDE->CreateObjectProps           = si_CreateObjectProps;
	pServerDE->RemoveObject                = si_RemoveObject;
	pServerDE->GetTime                     = si_GetTime;
	pServerDE->GetFrameTime                = si_GetFrameTime;
	pServerDE->GetServerFlags              = si_GetServerFlags;
	pServerDE->SetServerFlags              = si_SetServerFlags;
	pServerDE->CacheFile                   = si_CacheFile;
	pServerDE->GetNextPoly                 = si_GetNextPoly;
	pServerDE->StartCounter                = ci_StartCounter;
	pServerDE->EndCounter                  = ci_EndCounter;
	pServerDE->Random                      = ci_Random;
	pServerDE->IntRandom                   = si_IntRandom;
	pServerDE->RandomScale                 = si_RandomScale;
	pServerDE->BPrint                      = si_BPrint;
	pServerDE->CPrint                      = si_CPrint;
	pServerDE->DebugOut                    = dsi_DebugOut;
	pServerDE->GetSkyDef                   = si_GetSkyDef;
	pServerDE->SetSkyDef                   = si_SetSkyDef;
	pServerDE->AddObjectToSky              = si_AddObjectToSky;
	pServerDE->RemoveObjectFromSky         = si_RemoveObjectFromSky;
	pServerDE->FormatString                = si_FormatString;
	pServerDE->CopyString                  = si_CopyString;
	pServerDE->CreateString                = si_CreateString;
	pServerDE->FreeString                  = ci_FreeString;
	pServerDE->CompareStrings              = si_CompareStrings;
	pServerDE->CompareStringsUpper         = si_CompareStringsUpper;
	pServerDE->GetStringData               = si_GetStringData;
	pServerDE->GetPortalFlags              = si_GetPortalFlags;
	pServerDE->SetPortalFlags              = si_SetPortalFlags;
	pServerDE->IntersectSegment            = si_IntersectSegment;
	pServerDE->CastRay                     = si_CastRay;
	pServerDE->GetPointShade               = si_GetPointShade;
	pServerDE->FindNamedObjects            = si_FindNamedObjects;
	pServerDE->FindObjectsTouchingSphere   = si_FindObjectsTouchingSphere;
	pServerDE->FindObjectsTouchingCone     = si_FindObjectsTouchingCone;
	pServerDE->RelinquishList              = si_RelinquishList;
	pServerDE->ObjectToHandle              = si_ObjectToHandle;
	pServerDE->HandleToObject              = si_HandleToObject;
	pServerDE->CreateObjectList            = si_CreateObjectList;
	pServerDE->AddObjectToList             = si_AddObjectToList;
	pServerDE->RemoveObjectFromList        = si_RemoveObjectFromList;
	pServerDE->GetPropString               = si_GetPropString;
	pServerDE->GetPropVector               = si_GetPropVector;
	pServerDE->GetPropColor                = si_GetPropVector;
	pServerDE->GetPropReal                 = si_GetPropReal;
	pServerDE->GetPropFlags                = si_GetPropFlags;
	pServerDE->GetPropBool                 = si_GetPropBool;
	pServerDE->GetPropLongInt              = si_GetPropLongInt;
	pServerDE->GetPropRotation             = si_GetPropRotation;
	pServerDE->GetPropRotationEuler        = si_GetPropRotationEuler;
	pServerDE->GetPropGeneric              = si_GetPropGeneric;
	pServerDE->DoesPropExist               = si_DoesPropExist;
	pServerDE->AttachClient                = si_AttachClient;
	pServerDE->DetachClient                = si_DetachClient;
	pServerDE->GetNextClient               = si_GetNextClient;
	pServerDE->GetNextClientRef            = si_GetNextClientRef;
	pServerDE->GetClientRefInfoFlags       = si_GetClientRefInfoFlags;
	pServerDE->GetClientRefName            = si_GetClientRefName;
	pServerDE->GetClientRefObject          = si_GetClientRefObject;
	pServerDE->GetClientID                 = si_GetClientID;
	pServerDE->GetClientName               = si_GetClientName;
	pServerDE->SetClientInfoFlags          = si_SetClientInfoFlags;
	pServerDE->GetClientInfoFlags          = si_GetClientInfoFlags;
	pServerDE->SetClientUserData           = si_SetClientUserData;
	pServerDE->GetClientUserData           = si_GetClientUserData;
	pServerDE->KickClient                  = si_KickClient;
	pServerDE->SetClientViewPos            = si_SetClientViewPos;
	pServerDE->RunGameConString            = si_RunGameConString;
	pServerDE->SetGameConVar               = si_SetGameConVar;
	pServerDE->GetGameConVar               = si_GetGameConVar;
	pServerDE->GetVarValueFloat            = si_GetVarValueFloat;
	pServerDE->GetVarValueString           = si_GetVarValueString;
	pServerDE->IsCommandOn                 = si_IsCommandOn;
	pServerDE->GetRotationVectorsFromMatrix= ci_GetRotationVectorsFromMatrix;
	pServerDE->UpperStrcmp                 = ci_UpperStrcmp;
	pServerDE->RotateAroundAxis            = ci_RotateAroundAxis;
	pServerDE->EulerRotateX                = ci_EulerRotateX;
	pServerDE->EulerRotateY                = ci_EulerRotateY;
	pServerDE->EulerRotateZ                = ci_EulerRotateZ;
	pServerDE->AlignRotation               = ci_AlignRotation;
	pServerDE->InterpolateRotation         = ci_InterpolateRotation;
	pServerDE->GetLastCollision            = si_GetLastCollision;
	pServerDE->SetupTransformationMatrix   = ci_SetupTransformationMatrix;
	pServerDE->SetupTranslationMatrix      = ci_SetupTranslationMatrix;
	pServerDE->SetupRotationMatrix         = ci_SetupRotationMatrix;
	pServerDE->SetupTranslationFromMatrix  = ci_SetupTranslationFromMatrix;
	pServerDE->SetupRotationFromMatrix     = ci_SetupRotationFromMatrix;
	pServerDE->SetupRotationAroundPoint    = si_SetupRotationAroundPoint;
	pServerDE->PlaySound                   = si_PlaySound;
	pServerDE->IsSoundDone                 = si_IsSoundDone;
	pServerDE->GetSoundDuration            = si_GetSoundDuration;
	pServerDE->KillSound                   = si_KillSound;
	pServerDE->CreateInterObjectLink       = si_CreateInterObjectLink;
	pServerDE->BreakInterObjectLink        = si_BreakInterObjectLink;
	pServerDE->CreateAttachment            = si_CreateAttachment;
	pServerDE->RemoveAttachment            = si_RemoveAttachment;
	pServerDE->FindAttachment              = si_FindAttachment;
	pServerDE->GetObjectColor              = si_GetObjectColor;
	pServerDE->SetObjectColor              = si_SetObjectColor;
	pServerDE->GetObjectUserFlags          = si_GetObjectUserFlags;
	pServerDE->SetObjectUserFlags          = si_SetObjectUserFlags;
	pServerDE->GetNextObject               = si_GetNextObject;
	pServerDE->GetNextInactiveObject       = si_GetNextInactiveObject;
	pServerDE->GetObjectName               = si_GetObjectName;
	pServerDE->SetNextUpdate               = si_SetNextUpdate;
	pServerDE->SetDeactivationTime         = si_SetDeactivationTime;
	pServerDE->PingObjects                 = si_PingObjects;
	pServerDE->GetObjectPos                = si_GetObjectPos;
	pServerDE->SetObjectPos                = si_SetObjectPos;
	pServerDE->ScaleObject                 = si_ScaleObject;
	pServerDE->GetObjectScale              = si_GetObjectScale;
	pServerDE->TeleportObject              = si_TeleportObject;
	pServerDE->GetObjectRotation           = si_GetObjectRotation;
	pServerDE->SetObjectRotation           = si_SetObjectRotation;
	pServerDE->RotateObject                = si_RotateObject;
	pServerDE->GetBlockingPriority         = si_GetBlockingPriority;
	pServerDE->SetBlockingPriority         = si_SetBlockingPriority;
	pServerDE->ClipSprite                  = si_ClipSprite;
	pServerDE->TiltToPlane                 = si_TiltToPlane;
	pServerDE->GetObjectFlags              = si_GetObjectFlags;
	pServerDE->SetObjectFlags              = si_SetObjectFlags;
	pServerDE->GetObjectState              = si_GetObjectState;
	pServerDE->SetObjectState              = si_SetObjectState;
	pServerDE->GetLightColor               = si_GetLightColor;
	pServerDE->SetLightColor               = si_SetLightColor;
	pServerDE->GetLightRadius              = si_GetLightRadius;
	pServerDE->SetLightRadius              = si_SetLightRadius;
	pServerDE->GetNextModelNode            = ci_GetNextModelNode;
	pServerDE->GetModelNodeName            = ci_GetModelNodeName;
	pServerDE->GetModelCommandString       = si_GetModelCommandString;
	pServerDE->GetModelNodeHideStatus      = ci_GetModelNodeHideStatus;
	pServerDE->SetModelNodeHideStatus      = si_SetModelNodeHideStatus;
	pServerDE->GetModelNodeTransform       = ci_GetModelNodeTransform;
	pServerDE->GetAttachedModelNodeTransform= si_GetAttachedModelNodeTransform;
	pServerDE->GetAnimIndex                = ci_GetAnimIndex;
	pServerDE->SetModelAnimation           = si_SetModelAnimation;
	pServerDE->GetModelAnimation           = si_GetModelAnimation;
	pServerDE->ResetModelAnimation         = si_ResetModelAnimation;
	pServerDE->GetModelPlaybackState       = si_GetModelPlaybackState;
	pServerDE->SetModelLooping             = si_SetModelLooping;
	pServerDE->GetModelLooping             = si_GetModelLooping;
	pServerDE->GetModelFilenames           = si_GetModelFilenames;
	pServerDE->SetModelFilenames           = si_SetObjectFilenames;
	pServerDE->SetObjectFilenames          = si_SetObjectFilenames;
	pServerDE->GetModelFrameBox            = si_GetModelFrameBox;
	pServerDE->Parse                       = si_Parse;
	pServerDE->GetContainerCode            = si_GetContainerCode;
	pServerDE->GetObjectContainers         = si_GetObjectContainers;
	pServerDE->GetContainedObjects         = si_GetContainedObjects;
	pServerDE->GetPointContainers          = si_GetPointContainers;
	pServerDE->SaveObjects                 = si_SaveObjects;
	pServerDE->RestoreObjects              = si_RestoreObjects;
	pServerDE->LoadWorld                   = si_LoadWorld;
	pServerDE->RunWorld                    = si_RunWorld;
	pServerDE->UpdateSessionName           = si_UpdateSessionName;
	pServerDE->GetSessionName              = si_GetSessionName;
	pServerDE->SendToServerApp             = si_SendToServerApp;
	pServerDE->GetTcpIpAddress             = si_GetTcpIpAddress;
	pServerDE->GetFileList                 = si_GetFileList;
	pServerDE->FreeFileList                = ci_FreeFileList;
}


// Server 0x10022b5e, Client 0x44d380.
DRESULT si_GetGameInfo(void **ppData, DDWORD *pLen)
{
	*ppData = g_pServerMgr->m_pGameInfo;
	*pLen = g_pServerMgr->m_GameInfoLen;
	return DE_OK;
}


// Server 0x10022b83, Client 0x44d3b0.
HCLASS si_GetClass(char *pName)
{
	HHashElement *hElement;

	hElement = hs_FindElement(g_pServerMgr->m_ClassMgr.m_hClassNameHash, pName, strlen(pName));
	if (hElement)
		return (HCLASS)hs_GetElementUserData(hElement);
	else
		return DNULL;
}


// Server 0x10022bb3, Client 0x44d3f0.
DRESULT si_GetStaticObject(HCLASS hClass, HOBJECT *obj)
{
	CClassData *pClassData;

	*obj = DNULL;

	pClassData = (CClassData*)hClass;
	if (!pClassData)
		RETURN_ERROR(1, ServerDE::GetStaticObject, DE_INVALIDPARAMS);

	if (pClassData->m_pStaticObject)
	{
		*obj = pClassData->m_pStaticObject;
		return DE_OK;
	}

	RETURN_ERROR(1, ServerDE::GetStaticObject, DE_ERROR);
}


// Server 0x10022c32, Client 0x44d480.
HCLASS si_GetObjectClass(HOBJECT hObject)
{
	if (!hObject)
		RETURN_ERROR(1, ServerDE::GetObjectClass, DNULL);

	return (HCLASS)hObject->sd->m_pClass->m_pInternal[g_pServerMgr->m_ClassMgr.m_ClassIndex];
}


// Server 0x10022c84, Client 0x44d4e0.
DBOOL si_IsKindOf(HCLASS hClass, HCLASS hTest)
{
	ClassDef *pClass;

	if (!hClass || !hTest)
		return FALSE;

	pClass = ((CClassData*)hClass)->m_pClass;
	while (pClass)
	{
		if (pClass == ((CClassData*)hTest)->m_pClass)
			return TRUE;

		pClass = pClass->m_ParentClass;
	}

	return FALSE;
}


// Server 0x10022caf, Client 0x44d510.
DRESULT si_GetPortalFlags(char *pPortalName, DDWORD *pFlags)
{
	WorldPortal *pPortal;

	if (!g_pServerMgr->m_pWorldData)
		RETURN_ERROR(1, ServerDE::GetPortalFlags, DE_NOTINWORLD);

	pPortal = w_FindPortal(g_pServerMgr->m_pWorldData->m_pWorldBsp, pPortalName);
	if (!pPortal)
		RETURN_ERROR(1, ServerDE::GetPortalFlags, DE_NOTFOUND);

	*pFlags = pPortal->m_PortalFlags;
	return DE_OK;
}


// Server 0x10022d41, Client 0x44d5c0.
DRESULT si_SetPortalFlags(char *pPortalName, DDWORD flags)
{
	return sm_SetPortalFlags(g_pServerMgr, pPortalName, flags);
}


// Server 0x10022d58, Client 0x44d5e0.
DBOOL si_CastRay(IntersectQuery *pQuery, IntersectInfo *pInfo)
{
	float mag;

	mag = VEC_MAG(pQuery->m_Direction);
	if (mag < 0.00001f)
		return FALSE;

	mag = 10000.0f / mag;
	VEC_ADDSCALED(pQuery->m_To, pQuery->m_From, pQuery->m_Direction, mag);
	return si_IntersectSegment(pQuery, pInfo);
}


// Server 0x10022dcb, Client 0x44d650.
ObjectList* si_FindNamedObjects(char *pName)
{
	ObjectList *pList;
	ObjectLink *pLink;
	HHashElement *hElement;
	LTObject *pObj;
	DDWORD keyLen;

	pList = (ObjectList*)sb_Allocate(&g_pServerMgr->m_ObjectListBank);
	pList->m_nInList = 0;
	pList->m_pFirstLink = DNULL;

	keyLen = strlen(pName) + 1;
	hElement = hs_FindElement(g_pServerMgr->m_hNameTable, pName, keyLen);
	while (hElement)
	{
		pObj = (LTObject*)hs_GetElementUserData(hElement);
		if (!(pObj->m_InternalFlags & IFLAG_OBJECTGOINGAWAY))
		{
			pLink = (ObjectLink*)sb_Allocate(&g_pServerMgr->m_ObjectLinkBank);
			pLink->m_hObject = pObj;
			pLink->m_pNext = pList->m_pFirstLink;
			pList->m_pFirstLink = pLink;
			pList->m_nInList++;
		}

		hElement = hs_FindNextElement(g_pServerMgr->m_hNameTable, hElement, pName, keyLen);
	}

	return pList;
}


static void si_SphereFindRecurse(ObjectTreeNode *pNode);

// Server 0x10022e67, Client 0x44d750.
ObjectList* si_FindObjectsTouchingSphere(DVector *pPosition, float radius)
{
	Counter cnt;

	g_pFindList = (ObjectList*)sb_Allocate(&g_pServerMgr->m_ObjectListBank);
	g_pFindList->m_nInList = 0;
	g_pFindList->m_pFirstLink = DNULL;

	g_pSpherePos = pPosition;
	g_SphereRadius = radius;
	g_SphereRadiusSqr = radius * radius;
	g_SphereRadius2 = radius + radius;

	cnt_StartCounter(cnt);
	si_SphereFindRecurse(g_pServerMgr->m_pWorldData->m_pWorldBsp->m_ObjRootNode);
	g_SphereFindTicks += cnt_EndCounter(cnt);
	g_SphereFindCount += g_pFindList->m_nInList;
	return g_pFindList;
}


// Server 0x10022eff, Client 0x44d830. The walk of the object tree for
// FindObjectsTouchingSphere, with a stack of the nodes to look at
// later. Name ours.
static void si_SphereFindRecurse(ObjectTreeNode *pNode)
{
	ObjectTreeNode *stack[600];
	ObjectTreeNode **pStack;
	DVector vTo;
	DLink *pCur;
	LTObject *pObj;
	ObjectLink *pLink;
	float dist;

	pStack = stack;
	for (;;)
	{
		// At an end node, go back to a node on the stack.
		while (pNode->m_pNode->m_Flags & (NF_IN|NF_OUT))
		{
			if (pStack == stack)
				return;

			--pStack;
			pNode = *pStack;
		}

		for (pCur = pNode->m_Objects.m_pNext; pCur != &pNode->m_Objects; pCur = pCur->m_pNext)
		{
			pObj = (LTObject*)pCur->m_pData;
			if (!pObj->sd)
				break;

			VEC_SUB(vTo, pObj->m_Pos, *g_pSpherePos);
			if (VEC_MAGSQR(vTo) < g_SphereRadius2*pObj->m_Radius + pObj->m_RadiusSqr + g_SphereRadiusSqr)
			{
				pLink = (ObjectLink*)sb_Allocate(&g_pServerMgr->m_ObjectLinkBank);
				pLink->m_hObject = pObj;
				pLink->m_pNext = g_pFindList->m_pFirstLink;
				g_pFindList->m_pFirstLink = pLink;
				g_pFindList->m_nInList++;
			}
		}

		dist = DIST_TO_PLANE(*g_pSpherePos, *pNode->m_pNode->m_pPlane);
		if (dist < -g_SphereRadius)
		{
			pNode = pNode->m_Sides[0];
		}
		else if (dist > g_SphereRadius)
		{
			pNode = pNode->m_Sides[1];
		}
		else
		{
			*pStack = pNode->m_Sides[0];
			pStack++;
			pNode = pNode->m_Sides[1];
		}
	}
}


ObjectProp* si_FindProp(char *pPropName);
static void si_ConeFindRecurse(ObjectTreeNode *pNode);

// Server 0x10023030, Client 0x44d9b0.
// NEAR: 830 of 897 bytes (server), 890 of 966 (Client). The code that
// makes the cone points has a different FPU register use. The retail code
// keeps the temporary values in the parameter slots.
ObjectList* si_FindObjectsTouchingCone(DVector *pPos, DVector *pDir, float angle, float dist)
{
	DVector vRight, vNewUp, vForward, vUp;
	DVector vEnd, vSide1, vSide2, vSum, vTemp;
	float t, distSqr;
	int i;

	g_pFindList = (ObjectList*)sb_Allocate(&g_pServerMgr->m_ObjectListBank);
	g_pFindList->m_nInList = 0;
	g_pFindList->m_pFirstLink = DNULL;

	g_pConePos = pPos;
	VEC_COPY(g_ConeDir, *pDir);
	VEC_NORM(g_ConeDir);
	g_ConeAngle = angle;
	g_ConeCos = (float)cos(angle);

	vUp.Init(0.0f, 1.0f, 0.0f);
	gr_BuildFrameOfReference(pDir, &vUp, &vRight, &vNewUp, &vForward);

	// Do not let the half angle be 90 degrees (the tangent).
	angle *= 0.5f;
	if (fabs(angle - MATH_HALFPI) < 0.0001)
		angle = MATH_HALFPI + 0.001f;

	// The end of the cone: a square around the point at 'dist'.
	// RETAIL BUG: the square uses vForward (the direction of the cone)
	// and not vRight. Thus two corners are in front of the end point,
	// two corners are behind it, and the points are on a line.
	t = (float)tan(angle) * dist;
	vSide1.x = t * vForward.x;
	vSide1.y = t * vForward.y;
	vSide1.z = t * vForward.z;
	vSide2.x = t * vNewUp.x;
	vSide2.y = t * vNewUp.y;
	vSide2.z = t * vNewUp.z;
	VEC_MULSCALAR(vEnd, g_ConeDir, dist);
	VEC_ADD(vEnd, vEnd, *pPos);

	VEC_COPY(g_ConePoints[0], *pPos);

	VEC_ADD(vTemp, vEnd, vSide1);
	VEC_COPY(g_ConePoints[1], vTemp);
	VEC_COPY(g_ConePoints[2], vTemp);
	VEC_ADD(g_ConePoints[1], g_ConePoints[1], vSide2);
	VEC_SUB(g_ConePoints[2], g_ConePoints[2], vSide2);

	VEC_SUB(vTemp, vEnd, vSide1);
	VEC_COPY(g_ConePoints[3], vTemp);
	VEC_COPY(g_ConePoints[4], vTemp);
	VEC_SUB(g_ConePoints[3], g_ConePoints[3], vSide2);
	VEC_ADD(g_ConePoints[4], g_ConePoints[4], vSide2);

	// The center and the radius of a sphere around the points.
	VEC_INIT(vSum);
	for (i=0; i < 5; i++)
	{
		VEC_ADD(vSum, vSum, g_ConePoints[i]);
	}

	VEC_MULSCALAR(g_ConeCenter, vSum, 0.2f);

	g_ConeRadius = 0.0f;
	for (i=0; i < 5; i++)
	{
		distSqr = VEC_DISTSQR(g_ConeCenter, g_ConePoints[i]);
		if (distSqr > g_ConeRadius)
			g_ConeRadius = distSqr;
	}

	g_ConeRadius = (float)sqrt(g_ConeRadius);
	g_ConeRadius2 = g_ConeRadius + g_ConeRadius;

	si_ConeFindRecurse(g_pServerMgr->m_pWorldData->m_pWorldBsp->m_ObjRootNode);
	return g_pFindList;
}


// Server 0x100233b1, Client 0x44dd80. The walk of the object tree for
// FindObjectsTouchingCone. Name ours.
static inline BOOL si_AnyPointInFront(DVector *pPoints, DDWORD nPoints, DPlane *pPlane);
static inline BOOL si_AnyPointBehind(DVector *pPoints, DDWORD nPoints, DPlane *pPlane);

// NEAR: the same size in the two binaries. The operand order of the dot
// products is different (server: x, z, y; Client: the inline point tests).
static void si_ConeFindRecurse(ObjectTreeNode *pNode)
{
	DLink *pCur;
	LTObject *pObj;
	ObjectLink *pLink;
	DPlane *pPlane;
	DVector vTo;
	float dist;

	while (!(pNode->m_pNode->m_Flags & (NF_IN|NF_OUT)))
	{
		for (pCur = pNode->m_Objects.m_pNext; pCur != &pNode->m_Objects; pCur = pCur->m_pNext)
		{
			pObj = (LTObject*)pCur->m_pData;
			if (!pObj->sd)
				break;

			// RETAIL BUG: the test adds g_ConeRadius, not its square.
			VEC_SUB(vTo, pObj->m_Pos, g_ConeCenter);
			if (VEC_MAGSQR(vTo) < g_ConeRadius2*pObj->m_Radius + pObj->m_RadiusSqr + g_ConeRadius)
			{
				pLink = (ObjectLink*)sb_Allocate(&g_pServerMgr->m_ObjectLinkBank);
				pLink->m_hObject = pObj;
				pLink->m_pNext = g_pFindList->m_pFirstLink;
				g_pFindList->m_pFirstLink = pLink;
				g_pFindList->m_nInList++;
			}
		}

		pPlane = pNode->m_pNode->m_pPlane;
		dist = VEC_DOT(pPlane->m_Normal, g_ConeCenter) - pPlane->m_Dist;
		if (dist < -g_ConeRadius)
		{
			if (-VEC_DOT(pPlane->m_Normal, g_ConeDir) > g_ConeCos && si_AnyPointBehind(g_ConePoints, 5, pPlane))
				pNode = pNode->m_Sides[0];
			else
				return;
		}
		else if (dist > g_ConeRadius)
		{
			if (VEC_DOT(pPlane->m_Normal, g_ConeDir) > g_ConeCos && si_AnyPointInFront(g_ConePoints, 5, pPlane))
				pNode = pNode->m_Sides[1];
			else
				return;
		}
		else
		{
			if (-VEC_DOT(pPlane->m_Normal, g_ConeDir) > g_ConeCos && si_AnyPointBehind(g_ConePoints, 5, pPlane))
				si_ConeFindRecurse(pNode->m_Sides[0]);

			if (VEC_DOT(pPlane->m_Normal, g_ConeDir) > g_ConeCos && si_AnyPointInFront(g_ConePoints, 5, pPlane))
				pNode = pNode->m_Sides[1];
			else
				return;
		}
	}
}


// Server 0x10023586 (Client: inline). TRUE if a point is in front of
// the plane. Name ours.
static BOOL si_AnyPointInFront(DVector *pPoints, DDWORD nPoints, DPlane *pPlane)
{
	while (nPoints--)
	{
		if (DIST_TO_PLANE(*pPoints, *pPlane) > 0.0f)
			return TRUE;

		pPoints++;
	}

	return FALSE;
}


// Server 0x100235cf (Client: inline). TRUE if a point is behind the
// plane. Name ours.
static BOOL si_AnyPointBehind(DVector *pPoints, DDWORD nPoints, DPlane *pPlane)
{
	while (nPoints--)
	{
		if (DIST_TO_PLANE(*pPoints, *pPlane) < 0.0f)
			return TRUE;

		pPoints++;
	}

	return FALSE;
}


// Server 0x10023618, Client 0x44e060.
DRESULT si_GetPropString(char *pPropName, char *pRet, int maxLen)
{
	ObjectProp *pProp;

	pProp = si_FindProp(pPropName);
	if (!pProp || pProp->m_Type != PT_STRING)
		return DE_NOTFOUND;

	strncpy(pRet, pProp->m_String, maxLen - 1);
	return DE_OK;
}


// Server 0x10023648, Client 0x44e0a0. The property with this name of the
// object that the server makes now (the NOLF name).
ObjectProp* si_FindProp(char *pPropName)
{
	ObjectProp *pProp;

	pProp = (ObjectProp*)g_pServerMgr->m_pCurProps;
	while (pProp)
	{
		if (strcmp(pProp->m_Name, pPropName) == 0)
			return pProp;

		pProp = pProp->m_pNext;
	}

	return DNULL;
}


// Server 0x10023678, Client 0x44e110. ServerDE::GetPropVector and
// ServerDE::GetPropColor both point to this function.
DRESULT si_GetPropVector(char *pPropName, DVector *pRet)
{
	ObjectProp *pProp;

	pProp = si_FindProp(pPropName);
	if (!pProp || (pProp->m_Type != PT_VECTOR && pProp->m_Type != PT_COLOR))
		return DE_NOTFOUND;

	VEC_COPY(*pRet, *(DVector*)pProp->m_Vec);
	return DE_OK;
}


// Server 0x100236ae, Client 0x44e150.
DRESULT si_GetPropReal(char *pPropName, float *pRet)
{
	ObjectProp *pProp;

	pProp = si_FindProp(pPropName);
	if (!pProp || pProp->m_Type != PT_REAL)
		return DE_NOTFOUND;

	*pRet = pProp->m_Float;
	return DE_OK;
}


// Server 0x100236d1, Client 0x44e180.
DRESULT si_GetPropFlags(char *pPropName, DDWORD *pRet)
{
	ObjectProp *pProp;

	pProp = si_FindProp(pPropName);
	if (!pProp || pProp->m_Type != PT_FLAGS)
		return DE_NOTFOUND;

	*pRet = (DDWORD)pProp->m_Float;
	return DE_OK;
}


// Server 0x100236f9, Client 0x44e1b0.
DRESULT si_GetPropBool(char *pPropName, DBOOL *pRet)
{
	ObjectProp *pProp;

	pProp = si_FindProp(pPropName);
	if (!pProp || pProp->m_Type != PT_BOOL)
		return DE_NOTFOUND;

	*pRet = pProp->m_Bool;
	return DE_OK;
}


// Server 0x1002371c, Client 0x44e1e0.
DRESULT si_GetPropLongInt(char *pPropName, long *pRet)
{
	ObjectProp *pProp;

	pProp = si_FindProp(pPropName);
	if (!pProp || pProp->m_Type != PT_LONGINT)
		return DE_NOTFOUND;

	*pRet = (long)pProp->m_Float;
	return DE_OK;
}


// Server 0x10023744, Client 0x44e210.
DRESULT si_GetPropRotation(char *pPropName, DRotation *pRet)
{
	ObjectProp *pProp;
	float v[4];

	pProp = si_FindProp(pPropName);
	if (!pProp || pProp->m_Type != PT_ROTATION)
		return DE_NOTFOUND;

	// The local array gives the retail code (all three angles on the
	// FPU stack; NOLF has the same code).
	v[0] = pProp->m_Vec[0];
	v[1] = pProp->m_Vec[1];
	v[2] = pProp->m_Vec[2];
	ic_SetupEuler(pRet, v[0], v[1], v[2]);
	return DE_OK;
}


// Server 0x1002377f, Client 0x44e270.
DRESULT si_GetPropRotationEuler(char *pPropName, DVector *pAngles)
{
	ObjectProp *pProp;

	pProp = si_FindProp(pPropName);
	if (!pProp || pProp->m_Type != PT_ROTATION)
		return DE_NOTFOUND;

	VEC_COPY(*pAngles, *(DVector*)pProp->m_Vec);
	return DE_OK;
}


static void gp_SetFloat(GenericProp *pProp, float val);

// Server 0x100237ae, Client 0x44e2b0.
DRESULT si_GetPropGeneric(char *pPropName, GenericProp *pProp)
{
	ObjectProp *pFound;
	DVector *pVec;
	float v[4];

	pFound = si_FindProp(pPropName);
	if (!pFound)
		return DE_NOTFOUND;

	VEC_INIT(pProp->m_Vec);
	ROT_INIT(pProp->m_Rotation);
	pProp->m_String[0] = 0;
	pProp->m_Long = 0;
	pProp->m_Float = 0.0f;
	pProp->m_Bool = 0;

	switch (pFound->m_Type)
	{
		case PT_STRING:
		{
			gp_SetFloat(pProp, (float)atof(pFound->m_String));
			sscanf(pFound->m_String, "%f %f %f", &pProp->m_Vec.x, &pProp->m_Vec.y, &pProp->m_Vec.z);

			if (str_UpperCompare(pFound->m_String, "true"))
				gp_SetFloat(pProp, 1.0f);
			else if (str_UpperCompare(pFound->m_String, "false"))
				gp_SetFloat(pProp, 0.0f);

			strncpy(pProp->m_String, pFound->m_String, MAX_GP_STRING_LEN);
		}
		break;

		case PT_VECTOR:
		case PT_COLOR:
		{
			pVec = (DVector*)pFound->m_Vec;
			sprintf(pProp->m_String, "%f %f %f", pVec->x, pVec->y, pVec->z);
			pProp->m_Vec = *pVec;
			pProp->m_Color = *pVec;
		}
		break;

		case PT_REAL:
		case PT_FLAGS:
		case PT_LONGINT:
		{
			gp_SetFloat(pProp, pFound->m_Float);
		}
		break;

		case PT_BOOL:
		{
			gp_SetFloat(pProp, (float)pFound->m_Bool);
		}
		break;

		case PT_ROTATION:
		{
			v[0] = pFound->m_Vec[0];
			v[1] = pFound->m_Vec[1];
			v[2] = pFound->m_Vec[2];
			pProp->m_Vec.x = v[0];
			pProp->m_Vec.y = v[1];
			pProp->m_Vec.z = v[2];
			ic_SetupEuler(&pProp->m_Rotation, v[0], v[1], v[2]);
		}
		break;

		default:
			return DE_NOTFOUND;
	}

	return DE_OK;
}


// Server 0x1002394d, Client 0x44e4a0. Puts a number into the string,
// long, float and bool fields (the NOLF name).
static void gp_SetFloat(GenericProp *pProp, float val)
{
	sprintf(pProp->m_String, "%f", val);
	pProp->m_Float = val;
	pProp->m_Long = (long)val;
	pProp->m_Bool = (DBOOL)val;
}


// Server 0x10023995, Client 0x44e4f0.
DRESULT si_DoesPropExist(char *pPropName, int *pPropType)
{
	ObjectProp *pProp;

	pProp = si_FindProp(pPropName);
	if (pProp)
	{
		*pPropType = pProp->m_Type;
		return DE_OK;
	}

	return DE_NOTFOUND;
}


// Server 0x100239b2, Client 0x44e520.
HOBJECT si_ObjectToHandle(LPBASECLASS pObject)
{
	if (!pObject)
		return DNULL;

	return pObject->m_hObject;
}


// Server 0x100239bf, Client 0x44e530.
LPBASECLASS si_HandleToObject(HOBJECT hObject)
{
	if (!hObject)
		return DNULL;

	return hObject->sd->m_pObject;
}


// Server 0x100239d2, Client 0x44e550. Not as in LithTech 2.x: no test
// of the parameters.
LPBASECLASS si_CreateObject(HCLASS hClass, struct ObjectCreateStruct_t *pStruct)
{
	LPBASECLASS pObject;
	LTObject *pNewObj;

	pObject = sm_AllocateObjectOfClass(g_pServerMgr, ((CClassData*)hClass)->m_pClass);

	((CClassData*)hClass)->m_pClass->m_EngineMessageFn(pObject, MID_PRECREATE, pStruct, PRECREATE_NORMAL);

	if (sm_AddObjectToWorld(g_pServerMgr, pObject, ((CClassData*)hClass)->m_pClass, pStruct,
		0xFFFF, PRECREATE_NORMAL, &pNewObj) == DE_OK)
	{
		return pObject;
	}

	sm_FreeObjectOfClass(g_pServerMgr, ((CClassData*)hClass)->m_pClass, pObject);
	return DNULL;
}


// Server 0x10023a6d, Client 0x44e600.
LPBASECLASS si_CreateObjectProps(HCLASS hClass, struct ObjectCreateStruct_t *pStruct, char *pszProps)
{
	ConParse parse;
	LPBASECLASS pObject;
	ObjectProp *pProp, *pNext;
	LTObject *pNewObj;
	int i, len;

	pObject = sm_AllocateObjectOfClass(g_pServerMgr, ((CClassData*)hClass)->m_pClass);
	g_pServerMgr->m_pCurProps = DNULL;

	// Make a property for each line of the string.
	if (pszProps)
	{
		parse.Init(pszProps);
		while (parse.Parse())
		{
			if (parse.m_nArgs > 0)
			{
				pProp = (ObjectProp*)sb_Allocate(&g_pServerMgr->m_PropBank);
				pProp->m_Type = PT_STRING;
				pProp->m_Name[0] = 0;
				pProp->m_String[0] = 0;

				strncpy(pProp->m_Name, parse.m_Args[0], sizeof(pProp->m_Name)-1);
				pProp->m_Name[sizeof(pProp->m_Name)-1] = 0;

				len = 0;
				for (i=1; i < parse.m_nArgs; i++)
				{
					len += strlen(parse.m_Args[i]);
					if (len > 100)
						break;

					if (i != 1)
						strcat(pProp->m_String, " ");

					strcat(pProp->m_String, parse.m_Args[i]);
				}

				pProp->m_pNext = (ObjectProp*)g_pServerMgr->m_pCurProps;
				g_pServerMgr->m_pCurProps = (GenericProp*)pProp;
			}
		}
	}

	((CClassData*)hClass)->m_pClass->m_EngineMessageFn(pObject, MID_PRECREATE, pStruct, PRECREATE_STRINGPROP);

	// Free the properties.
	pProp = (ObjectProp*)g_pServerMgr->m_pCurProps;
	while (pProp)
	{
		pNext = pProp->m_pNext;
		sb_Free(&g_pServerMgr->m_PropBank, pProp);
		pProp = pNext;
	}
	g_pServerMgr->m_pCurProps = DNULL;

	if (sm_AddObjectToWorld(g_pServerMgr, pObject, ((CClassData*)hClass)->m_pClass, pStruct,
		0xFFFF, PRECREATE_STRINGPROP, &pNewObj) == DE_OK)
	{
		return pObject;
	}

	sm_FreeObjectOfClass(g_pServerMgr, ((CClassData*)hClass)->m_pClass, pObject);
	return DNULL;
}


// Server 0x10023c22, Client 0x44e8b0.
void si_RemoveObject(HOBJECT hObject)
{
	if (hObject)
		sm_RemoveObject(g_pServerMgr, hObject);
}


// Server 0x10023c3b, Client 0x44e8d0.
DFLOAT si_GetTime()
{
	return g_pServerMgr->m_GameTime;
}


// Server 0x10023c47, Client 0x44e8e0.
DFLOAT si_GetFrameTime()
{
	return g_pServerMgr->m_FrameTime;
}


// Server 0x10023c53, Client 0x44e8f0.
DDWORD si_GetServerFlags()
{
	DDWORD flags;

	flags = g_pServerMgr->m_ServerFlags | ((g_pServerMgr->m_InternalFlags >> 1) & 2);
	if (g_pServerMgr->m_InternalFlags & 0x10)
		flags |= 4;

	return flags;
}


// Server 0x10023c74, Client 0x44e920.
DDWORD si_SetServerFlags(DDWORD flags)
{
	g_pServerMgr->m_ServerFlags = flags & 1;
	return g_pServerMgr->m_ServerFlags;
}


// Server 0x10023c93, Client 0x44e940.
DRESULT si_CacheFile(DDWORD fileType, char *pFilename)
{
	return sm_CacheFile(g_pServerMgr, fileType, pFilename);
}


// Server 0x10023caa, Client 0x44e960. The high word of an HPOLY is the
// world model (0xFFFF: the main world), the low word the node.
// NEAR: server.dll only. The tail merge of the three error returns
// has its `pop eax` at the first return (server 0x10023ce5), ours at
// the last (DE_FINISHED); 3 bytes longer in retail. Client.exe is the same.
DRESULT si_GetNextPoly(HPOLY *hPoly)
{
	MainWorld *pWorld;
	DDWORD iWorld, iPoly;

	if (!hPoly)
		RETURN_ERROR(1, ServerDE::GetNextPoly, DE_INVALIDPARAMS);

	pWorld = g_pServerMgr->m_pWorldData;
	if (!pWorld)
		RETURN_ERROR(1, ServerDE::GetNextPoly, LT_NOTINITIALIZED);

	if (*hPoly == INVALID_HPOLY)
	{
		*hPoly = 0xFFFF0000;
	}
	else
	{
		iWorld = *hPoly >> 16;
		iPoly = (*hPoly & 0xFFFF) + 1;

		if (iWorld == 0xFFFF)
		{
			if (iPoly >= pWorld->m_pWorldBsp->m_nNodes)
			{
				iWorld = 0;
				iPoly = 0;
			}
		}
		else
		{
			if (iPoly >= pWorld->m_WorldModels[iWorld]->m_pOriginalBsp->m_nNodes)
			{
				iWorld++;
				iPoly = 0;
			}
		}

		if (iWorld != 0xFFFF && iWorld >= pWorld->m_nWorldModels)
			return DE_FINISHED;

		*hPoly = (iWorld << 16) | (iPoly & 0xFFFF);
	}

	return DE_OK;
}


// Server 0x10023d8f, Client 0x44ea60.
int si_IntRandom(int min, int max)
{
	return (rand() % (max - min + 1)) + min;
}


// Server 0x10023da7, Client 0x44ea80.
DFLOAT si_RandomScale(DFLOAT scale)
{
	return ((float)rand() / RAND_MAX) * scale;
}


// Server 0x10023dc1, Client 0x44eaa0.
void si_BPrint(char *pMsg, ...)
{
	char msg[500];
	va_list marker;

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	sm_BroadcastPrint(msg);
}


// Server 0x10023dee, Client 0x44ead0.
void si_CPrint(char *pMsg, ...)
{
	char msg[500];
	va_list marker;

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	dsi_PrintToConsole(msg);
}


// Server 0x10023e1b, Client 0x44eb00.
DRESULT si_GetSkyDef(struct SkyDef_t *pDef)
{
	memcpy(pDef, &g_pServerMgr->m_SkyDef, sizeof(SkyDef));
	return DE_OK;
}


// Server 0x10023e37, Client 0x44eb20.
DRESULT si_SetSkyDef(struct SkyDef_t *pDef)
{
	memcpy(&g_pServerMgr->m_SkyDef, pDef, sizeof(SkyDef));
	sm_MarkSkyChanged(g_pServerMgr);
	return DE_OK;
}


// Server 0x10023e5e, Client 0x44eb50.
DRESULT si_AddObjectToSky(HOBJECT hObj, DDWORD index)
{
	if (!hObj)
		RETURN_ERROR_PARAM(1, ServerDE::AddObjectToSky, DE_ERROR, "object is NULL");

	if (index >= MAX_SKYOBJECTS)
		RETURN_ERROR_PARAM(1, ServerDE::AddObjectToSky, DE_ERROR, "invalid index");

	if (!(hObj->m_InternalFlags & IFLAG_INSKY))
	{
		hObj->m_InternalFlags |= IFLAG_INSKY;
		g_pServerMgr->m_SkyObjects[index] = hObj->m_ObjectID;
		sm_MarkSkyChanged(g_pServerMgr);
	}

	return DE_OK;
}


// Server 0x10023ef8, Client 0x44ec10.
DRESULT si_RemoveObjectFromSky(HOBJECT hObj)
{
	if (!hObj)
		RETURN_ERROR_PARAM(1, ServerDE::RemoveObjectFromSky, DE_ERROR, "object is NULL");

	return sm_RemoveObjectFromSky(g_pServerMgr, hObj);
}


// Server 0x10023f43, Client 0x44ec60. The string comes from the
// server resource module (sres.dll).
HSTRING si_FormatString(int messageCode, ...)
{
	va_list marker;
	DDWORD len;
	char *pString;
	HSTRING hRet;

	if (g_pServerMgr->m_ClassMgr.m_hServerResourceModule)
	{
		va_start(marker, messageCode);
		pString = bm_FormatString(g_pServerMgr->m_ClassMgr.m_hServerResourceModule, messageCode, &marker, &len);
		va_end(marker);

		if (pString)
		{
			hRet = str_CreateStringAnsi(pString);
			bm_FreeString(pString);
			return hRet;
		}
	}

	return DNULL;
}


// Server 0x10023f9b, Client 0x44ecd0.
HSTRING si_CopyString(HSTRING hString)
{
	return str_CopyString(hString);
}


// Server 0x10023fa6, Client 0x44ece0.
HSTRING si_CreateString(char *pString)
{
	return str_CreateString(pString);
}


// Server 0x10023fb1, Client 0x44ecf0.
DBOOL si_CompareStrings(HSTRING hString1, HSTRING hString2)
{
	return str_CompareStrings(hString1, hString2);
}


// Server 0x10023fc1, Client 0x44ed10.
DBOOL si_CompareStringsUpper(HSTRING hString1, HSTRING hString2)
{
	return str_CompareStringsUpper(hString1, hString2);
}


// Server 0x10023fd1, Client 0x44ed30.
char* si_GetStringData(HSTRING hString)
{
	return str_GetStringData(hString);
}


// Server 0x10023fdc, Client 0x44ed40.
DRESULT si_AttachClient(HCLIENT hParent, HCLIENT hChild)
{
	if (hParent && hChild)
		return sm_AttachClient(g_pServerMgr, HCLIENT_TO_CLIENT(hParent), HCLIENT_TO_CLIENT(hChild));

	RETURN_ERROR(1, ServerDE::AttachClient, DE_INVALIDPARAMS);
}


// Server 0x10024033, Client 0x44eda0.
DRESULT si_DetachClient(HCLIENT hClient)
{
	if (!hClient)
		RETURN_ERROR(1, ServerDE::DetachClient, DE_INVALIDPARAMS);

	return sm_DetachClient(g_pServerMgr, HCLIENT_TO_CLIENT(hClient));
}


// Server 0x1002407e, Client 0x44edf0.
HCLIENT si_GetNextClient(HCLIENT hPrev)
{
	DLink *pCur;

	if (hPrev)
	{
		pCur = HCLIENT_TO_CLIENT(hPrev)->m_Link.m_pNext;
		if (pCur == &g_pServerMgr->m_Clients.m_Head)
			return DNULL;

		return (HCLIENT)pCur->m_pData;
	}
	else
	{
		if (g_pServerMgr->m_Clients.m_nElements == 0)
			return DNULL;

		return (HCLIENT)g_pServerMgr->m_Clients.m_Head.m_pNext->m_pData;
	}
}


// Server 0x100240b4, Client 0x44ee30.
HCLIENTREF si_GetNextClientRef(HCLIENTREF hRef)
{
	DLink *pCur;

	pCur = (DLink*)hRef;
	if (!pCur)
		pCur = &g_pServerMgr->m_ClientReferences.m_Head;

	pCur = pCur->m_pNext;
	if (pCur == &g_pServerMgr->m_ClientReferences.m_Head)
		return DNULL;

	return (HCLIENTREF)pCur->m_pData;
}


// Server 0x100240da, Client 0x44ee60.
// NEAR: retail reads the flags as a byte with a zero extension
// (server `movzx eax,byte [eax+0xc]`, Client `mov eax,[eax+0xc];
// and eax,0xff`). Ours reads only the low byte (`mov al,[eax+0xc]`).
// The value is the same.
DDWORD si_GetClientRefInfoFlags(HCLIENTREF hClient)
{
	if (!hClient)
		return 0;

	return ((DBYTE)((ClientRef*)hClient)->m_ClientFlags >> 1) & 1;
}


// Server 0x100240ed, Client 0x44ee80.
DBOOL si_GetClientRefName(HCLIENTREF hClient, char *pName, int maxLen)
{
	if (!hClient)
	{
		pName[0] = 0;
		return FALSE;
	}

	strncpy(pName, ((ClientRef*)hClient)->m_ClientName, maxLen-1);
	return TRUE;
}


// Server 0x10024118, Client 0x44eeb0.
HOBJECT si_GetClientRefObject(HCLIENTREF hClient)
{
	if (!hClient)
		return DNULL;

	return sm_FindObjectByID(g_pServerMgr, ((ClientRef*)hClient)->m_ObjectID);
}


// Server 0x10024134, Client 0x44eed0.
DDWORD si_GetClientID(HCLIENT hClient)
{
	if (!hClient)
		return (DDWORD)-1;

	return HCLIENT_TO_CLIENT(hClient)->m_ClientID;
}


// Server 0x10024148, Client 0x44eef0.
DBOOL si_GetClientName(HCLIENT hClient, char *pName, int maxLen)
{
	if (!hClient)
		return FALSE;

	strncpy(pName, HCLIENT_TO_CLIENT(hClient)->m_pName, maxLen-1);
	return TRUE;
}


// Server 0x1002416e, Client 0x44ef20.
void si_SetClientInfoFlags(HCLIENT hClient, DDWORD dwClientFlags)
{
	Client *pClient;

	pClient = HCLIENT_TO_CLIENT(hClient);
	if (!pClient)
		return;

	pClient->m_ClientFlags &= ~(CFLAG_FULLRES|CFLAG_SENDCOBJROTATION|CFLAG_SENDSKYDEF);

	if (dwClientFlags & CIF_FULLRES)
		pClient->m_ClientFlags |= CFLAG_FULLRES;

	if (dwClientFlags & CIF_SENDCOBJROTATION)
		pClient->m_ClientFlags |= CFLAG_SENDCOBJROTATION;

	if (dwClientFlags & CIF_FORCENEXTUPDATE)
		pClient->m_ClientFlags |= CFLAG_SENDSKYDEF;
}


// Server 0x100241b0, Client 0x44ef70.
DDWORD si_GetClientInfoFlags(HCLIENT hClient)
{
	Client *pClient;
	DDWORD flags;

	pClient = HCLIENT_TO_CLIENT(hClient);
	if (!pClient)
		return 0;

	flags = 0;

	if (pClient->m_ClientFlags & CFLAG_LOCAL)
		flags = CIF_LOCAL;

	if (pClient->m_ClientFlags & CFLAG_TAGGED)
		flags |= CIF_PLAYBACK;

	if (pClient->m_ClientFlags & CFLAG_FULLRES)
		flags |= CIF_FULLRES;

	if (pClient->m_ClientFlags & CFLAG_SENDCOBJROTATION)
		flags |= CIF_SENDCOBJROTATION;

	if (pClient->m_ClientFlags & CFLAG_SENDSKYDEF)
		flags |= CIF_FORCENEXTUPDATE;

	return flags;
}


// Server 0x100241e8, Client 0x44efb0.
void si_SetClientUserData(HCLIENT hClient, void *pData)
{
	if (hClient)
		HCLIENT_TO_CLIENT(hClient)->m_pUserData = pData;
}


// Server 0x100241fb, Client 0x44efd0.
void* si_GetClientUserData(HCLIENT hClient)
{
	if (!hClient)
		return DNULL;

	return HCLIENT_TO_CLIENT(hClient)->m_pUserData;
}


// Server 0x1002420b, Client 0x44efe0.
void si_KickClient(HCLIENT hClient)
{
	if (hClient)
		sm_KickClient(g_pServerMgr, HCLIENT_TO_CLIENT(hClient));
}


// Server 0x10024224, Client 0x44f000.
DRESULT si_SetClientViewPos(HCLIENT hClient, DVector *pPos)
{
	if (!hClient)
		RETURN_ERROR(0, SetClientViewPos, DE_INVALIDPARAMS);

	VEC_COPY(HCLIENT_TO_CLIENT(hClient)->m_ViewPos, *pPos);
	return DE_OK;
}


// Server 0x10024276, Client 0x44f060.
void si_RunGameConString(char *pString)
{
	cc_HandleCommand(&g_pServerMgr->m_ConsoleState, pString);
}


// Server 0x1002428d, Client 0x44f080.
void si_SetGameConVar(char *pName, char *pVal)
{
	cc_SetConsoleVariable(&g_pServerMgr->m_ConsoleState, pName, pVal);
}


// Server 0x100242a9, Client 0x44f0a0.
HCONVAR si_GetGameConVar(char *pName)
{
	return (HCONVAR)cc_FindConsoleVar(&g_pServerMgr->m_ConsoleState, pName);
}


// Server 0x100242c0, Client 0x44f0c0.
float si_GetVarValueFloat(HCONVAR hVar)
{
	if (!hVar)
		return 0.0f;

	return ((LTCommandVar*)hVar)->floatVal;
}


// Server 0x100242d3, Client 0x44f0e0.
char* si_GetVarValueString(HCONVAR hVar)
{
	if (!hVar)
		return DNULL;

	return ((LTCommandVar*)hVar)->pStringVal;
}


// Server 0x100242e0, Client 0x44f0f0.
DBOOL si_IsCommandOn(HCLIENT hClient, int command)
{
	Client *pClient;

	pClient = (Client*)hClient;
	if (!pClient || command >= MAX_CLIENTCOMMANDS)
		return FALSE;

	return CLIENT_COMMANDSTATES(pClient)[CLIENT_CURCOMMANDS(pClient)][command];
}


// Server 0x1002430d, Client 0x44f120.
DRESULT si_GetLastCollision(CollisionInfo *pInfo)
{
	if (!pInfo)
		RETURN_ERROR(1, ServerDE::GetLastCollision, DE_INVALIDPARAMS);

	if (!g_pServerMgr->m_pCollisionInfo)
		return DE_ERROR;

	// Each store can change g_pServerMgr (as the compiler sees it), so
	// the code gets the pointer again for each field.
	pInfo->m_Plane.m_Normal.x = g_pServerMgr->m_pCollisionInfo->m_Plane.m_Normal.x;
	pInfo->m_Plane.m_Normal.y = g_pServerMgr->m_pCollisionInfo->m_Plane.m_Normal.y;
	pInfo->m_Plane.m_Normal.z = g_pServerMgr->m_pCollisionInfo->m_Plane.m_Normal.z;
	pInfo->m_Plane.m_Dist = g_pServerMgr->m_pCollisionInfo->m_Plane.m_Dist;
	pInfo->m_hObject = g_pServerMgr->m_pCollisionInfo->m_hObject;
	pInfo->m_hPoly = g_pServerMgr->m_pCollisionInfo->m_hPoly;
	pInfo->m_vStopVel.x = g_pServerMgr->m_pCollisionInfo->m_vStopVel.x;
	pInfo->m_vStopVel.y = g_pServerMgr->m_pCollisionInfo->m_vStopVel.y;
	pInfo->m_vStopVel.z = g_pServerMgr->m_pCollisionInfo->m_vStopVel.z;
	return DE_OK;
}


// Server 0x100243f2, Client 0x44f210.
void si_SetupRotationAroundPoint(DMatrix *pMat, DRotation *pRot, DVector *pPoint)
{
	DMatrix mTranslate, mTemp, mRotate, mBackTranslate;

	ci_SetupTranslationMatrix(&mTranslate, pPoint);
	ci_SetupRotationMatrix(&mRotate, pRot);
	MatMul(&mTemp, &mTranslate, &mRotate);
	// RETAIL BUG: nothing sets mBackTranslate (the translation back by
	// -pPoint). The result uses the stack data that is in it.
	MatMul(pMat, &mTemp, &mBackTranslate);
}


// Server 0x10024442, Client 0x44f280.
DRESULT si_PlaySound(PlaySoundInfo *pPlaySoundInfo)
{
	return g_pServerMgr->PlaySound(pPlaySoundInfo) ? DE_OK : DE_ERROR;
}


// The length of a sound (name ours). Client.exe copies the value
// through the FPU: a function that returns a float.
inline float si_GetSoundInstanceDuration(SoundInstance *pSound)
{
	return pSound->m_fDuration;
}


// Server 0x10024457, Client 0x44f2a0.
DRESULT si_GetSoundDuration(HSOUNDDE hSound, DFLOAT *fDuration)
{
	SoundInstance *pSound;

	pSound = (SoundInstance*)hSound;
	if (!pSound || !pSound->m_hSample)
		RETURN_ERROR(1, ServerDE::GetSoundDuration, DE_INVALIDPARAMS);

	*fDuration = si_GetSoundInstanceDuration(pSound);
	return DE_OK;
}


// TRUE if the sound does not play now (name ours).
inline BOOL si_IsSoundInstanceDone(SoundInstance *pSound)
{
	if (!pSound->m_hSample)
		return FALSE;
	if (pSound->m_fTimer > 0.0f)
		return FALSE;
	return TRUE;
}


// Server 0x100244a3, Client 0x44f300.
DRESULT si_IsSoundDone(HSOUNDDE hSound, DBOOL *bDone)
{
	SoundInstance *pSound;

	pSound = (SoundInstance*)hSound;
	// RETAIL BUG: the error names GetSoundDuration.
	if (!pSound)
		RETURN_ERROR(1, ServerDE::GetSoundDuration, DE_INVALIDPARAMS);

	*bDone = si_IsSoundInstanceDone(pSound);
	return DE_OK;
}


// Server 0x10024501, Client 0x44f380.
DRESULT si_KillSound(HSOUNDDE hSound)
{
	SoundInstance *pSound;

	pSound = (SoundInstance*)hSound;
	if (pSound->m_PlaySoundFlags & PLAYSOUND_GETHANDLE)
	{
		pSound->m_fTimer = 0.0f;
		pSound->m_bKill = TRUE;
	}

	return DE_OK;
}


// Server 0x1002451a, Client 0x44f3a0.
DRESULT si_CreateInterObjectLink(HOBJECT hOwner, HOBJECT hLinked)
{
	if (!hOwner || !hLinked)
		RETURN_ERROR(1, ServerDE::CreateInterObjectLink, DE_INVALIDPARAMS);

	return sm_CreateInterObjectLink(g_pServerMgr, hOwner, hLinked, 0);
}


// Server 0x10024572, Client 0x44f400.
void si_BreakInterObjectLink(HOBJECT hOwner, HOBJECT hLinked)
{
	if (!hOwner || !hLinked)
		return;

	sm_BreakInterObjectLink(g_pServerMgr, hOwner, hLinked);
}


// Server 0x10024597, Client 0x44f430.
DRESULT si_CreateAttachment(HOBJECT hParent, HOBJECT hChild, char *pNodeName,
	DVector *pOffset, DRotation *pRotationOffset, HATTACHMENT *pAttachment)
{
	DDWORD iNode;
	Attachment *pAttach;
	DRESULT dResult;

	if (!hParent || !hChild)
		RETURN_ERROR(1, ServerDE::CreateAttachment, DE_INVALIDPARAMS);

	iNode = (DDWORD)-1;
	if (hParent->m_ObjectType == OT_MODEL && pNodeName)
	{
		if (!model_FindNode(((ModelInstance*)hParent)->m_AnimTracker.m_pModel, pNodeName, &iNode))
			RETURN_ERROR(1, ServerDE::CreateAttachment, DE_NODENOTFOUND);
	}

	dResult = om_CreateAttachment(&g_pServerMgr->m_ObjectMgr, hParent, hChild->m_ObjectID,
		iNode, pOffset, pRotationOffset, &pAttach);
	if (dResult != DE_OK)
		return dResult;

	sm_SetObjectChangeFlags(g_pServerMgr, hParent, OCF_ATTACHMENTS);
	if (pAttachment)
		*pAttachment = (HATTACHMENT)pAttach;

	return DE_OK;
}


// Server 0x10024690, Client 0x44f620.
DRESULT si_RemoveAttachment(HATTACHMENT hAttachment)
{
	Attachment *pAttach;
	LTObject *pParent;

	pAttach = (Attachment*)hAttachment;
	if (!pAttach)
		RETURN_ERROR(1, ServerDE::RemoveAttachment, DE_INVALIDPARAMS);

	pParent = sm_FindObjectByID(g_pServerMgr, pAttach->m_nParentID);
	if (!pParent)
		RETURN_ERROR(1, ServerDE::RemoveAttachment, DE_ERROR);

	if (om_RemoveAttachment(&g_pServerMgr->m_ObjectMgr, pParent, pAttach) == DE_OK)
	{
		sm_SetObjectChangeFlags(g_pServerMgr, pParent, OCF_ATTACHMENTS);
		return DE_OK;
	}

	RETURN_ERROR(1, ServerDE::RemoveAttachment, DE_NOTFOUND);
}


// Server 0x1002477e, Client 0x44f800.
DRESULT si_FindAttachment(HOBJECT hParent, HOBJECT hChild, HATTACHMENT *hAttachment)
{
	Attachment *pCur;

	if (!hParent || !hChild || !hAttachment)
		RETURN_ERROR(1, ServerDE::FindAttachment, DE_INVALIDPARAMS);

	*hAttachment = DNULL;
	for (pCur = hParent->m_Attachments; pCur; pCur = pCur->m_pNext)
	{
		if (sm_FindObjectByID(g_pServerMgr, pCur->m_nChildID) == hChild)
		{
			*hAttachment = (HATTACHMENT)pCur;
			return DE_OK;
		}
	}

	return DE_NOTFOUND;
}


// Server 0x100247fc, Client 0x44f8a0.
// NEAR: server: same size; the scheduler puts the two argument pushes
// of the next quat_ConvertToMatrix call one FPU instruction later.
// Client: 1633 bytes, retail 2218. Retail expands quat_ConvertToMatrix
// and quat_ConvertFromMatrix here (they are inline functions in a
// header, as in ltquatbase.cpp) and does not expand MatMul.
DRESULT si_GetAttachedModelNodeTransform(HATTACHMENT hAttachment, char *pChildNodeName, DVector *pPos, DRotation *pRot)
{
	Attachment *pAttach;
	LTObject *pParent, *pChild;
	Model *pModel;
	DDWORD iNode;
	DVector vRight, vUp, vForward;
	DVector vChildPos;
	DRotation rChildRot;
	DMatrix mParent, mOffset, mChild, mFull;

	pAttach = (Attachment*)hAttachment;
	if (!pAttach)
		return DE_ERROR;

	pParent = sm_FindObjectByID(g_pServerMgr, pAttach->m_nParentID);
	if (!pParent)
		return DE_ERROR;

	pChild = sm_FindObjectByID(g_pServerMgr, pAttach->m_nChildID);
	if (!pChild)
		return DE_ERROR;

	pModel = ((ModelInstance*)pChild)->m_AnimTracker.m_pModel;
	if (!((ModelInstance*)pChild)->m_AnimTracker.m_Unknown_0x30)
		return DE_ERROR;

	if (!model_FindNode(pModel, pChildNodeName, &iNode))
		return DE_ERROR;

	// The transform of the parent's node, or of the parent's origin.
	if (pParent->m_ObjectType == OT_MODEL)
	{
		if (!((ModelInstance*)pParent)->m_AnimTracker.m_Unknown_0x30)
			return DE_ERROR;

		ic_GetModelNodeTransform(pParent, pAttach->m_iSocket, pPos, pRot);
	}
	else
	{
		VEC_INIT(*pPos);
		ROT_INIT(*pRot);
	}

	// Add the offset of the attachment.
	gr_GetRotationVectors(&pParent->m_Rotation, &vRight, &vUp, &vForward);
	VEC_ADDSCALED(*pPos, *pPos, vRight, pAttach->m_OffsetPos.x);
	VEC_ADDSCALED(*pPos, *pPos, vUp, pAttach->m_OffsetPos.y);
	VEC_ADDSCALED(*pPos, *pPos, vForward, pAttach->m_OffsetPos.z);

	quat_ConvertToMatrix(pRot, &mParent);
	quat_ConvertToMatrix(&pAttach->m_OffsetRot, &mOffset);
	MatMul(&mFull, &mOffset, &mParent);
	quat_ConvertFromMatrix(pRot, &mFull);

	// Add the transform of the child's node.
	ic_GetModelNodeMatrix(pChild, DNULL, DNULL, &pParent->m_Scale, iNode, &mChild);
	ci_SetupTranslationFromMatrix(&vChildPos, &mChild);
	ci_SetupRotationFromMatrix(&rChildRot, &mChild);

	gr_GetRotationVectors(pRot, &vRight, &vUp, &vForward);
	pPos->x += vChildPos.x*vRight.x + vChildPos.y*vUp.x + vChildPos.z*vForward.x;
	pPos->y += vChildPos.x*vRight.y + vChildPos.y*vUp.y + vChildPos.z*vForward.y;
	pPos->z += vChildPos.x*vRight.z + vChildPos.y*vUp.z + vChildPos.z*vForward.z;

	quat_ConvertToMatrix(&rChildRot, &mOffset);
	MatMul(&mParent, &mOffset, &mFull);
	quat_ConvertFromMatrix(pRot, &mParent);

	return DE_OK;
}


// Server 0x10024a6a, Client 0x450150.
DBOOL si_GetObjectColor(HOBJECT hObject, float *r, float *g, float *b, float *a)
{
	float fConv;

	if (!hObject)
		return FALSE;

	fConv = 1.0f / 255.0f;
	if (r)
		*r = hObject->m_ColorR * fConv;
	if (g)
		*g = hObject->m_ColorG * fConv;
	if (b)
		*b = hObject->m_ColorB * fConv;
	if (a)
		*a = hObject->m_ColorA * fConv;

	return TRUE;
}


// Server 0x10024b59, Client 0x450280. The change flag of the color
// (name ours).
void si_ObjectColorChanged(LTObject *pObj)
{
	sm_SetObjectChangeFlags(g_pServerMgr, pObj, OCF_COLORINFO);
}


// Server 0x10024ad8, Client 0x4501e0.
DBOOL si_SetObjectColor(HOBJECT hObject, float r, float g, float b, float a)
{
	DBYTE nColor[4];
	float fConv;

	if (!hObject)
		return FALSE;

	fConv = 255.0f;
	nColor[0] = (DBYTE)(r * fConv);
	nColor[1] = (DBYTE)(g * fConv);
	nColor[2] = (DBYTE)(b * fConv);
	nColor[3] = (DBYTE)(a * fConv);

	if (hObject->m_ColorR != nColor[0] || hObject->m_ColorG != nColor[1] ||
		hObject->m_ColorB != nColor[2] || hObject->m_ColorA != nColor[3])
	{
		hObject->m_ColorR = nColor[0];
		hObject->m_ColorG = nColor[1];
		hObject->m_ColorB = nColor[2];
		hObject->m_ColorA = nColor[3];
		si_ObjectColorChanged(hObject);
	}

	return TRUE;
}


// Server 0x10024b6e, Client 0x450350.
DDWORD si_GetObjectUserFlags(HOBJECT hObj)
{
	if (!hObj)
		return 0;

	return hObj->m_UserFlags;
}


// Server 0x10024b7b, Client 0x450360.
DRESULT si_SetObjectUserFlags(HOBJECT hObj, DDWORD flags)
{
	if (!hObj)
		RETURN_ERROR(1, ServerDE::SetObjectUserFlags, DE_ERROR);

	if (hObj->m_UserFlags != flags)
	{
		hObj->m_UserFlags = flags;
		sm_SetObjectChangeFlags(g_pServerMgr, hObj, OCF_FLAGS);
	}

	return DE_OK;
}


// Server 0x10024bd5, Client 0x4504a0.
HOBJECT si_GetNextObject(HOBJECT hObj)
{
	DLink *pLink;
	LTObject *pObj;

	if (hObj)
	{
		pLink = hObj->sd->m_ListLink.m_pNext;
		if (pLink == &g_pServerMgr->m_Objects.m_Head)
			return DNULL;
	}
	else
	{
		pLink = g_pServerMgr->m_Objects.m_Head.m_pNext;
		if (pLink == &g_pServerMgr->m_Objects.m_Head)
			return DNULL;
	}

	pObj = (LTObject*)pLink->m_pData;
	return (pObj->m_InternalFlags & IFLAG_INACTIVE_MASK) ? DNULL : pObj;
}


// Server 0x10024c1c, Client 0x4504f0.
HOBJECT si_GetNextInactiveObject(HOBJECT hObj)
{
	DLink *pLink;
	LTObject *pObj;

	if (hObj)
	{
		pLink = hObj->sd->m_ListLink.m_pPrev;
		if (pLink == &g_pServerMgr->m_Objects.m_Head)
			return DNULL;
	}
	else
	{
		pLink = g_pServerMgr->m_Objects.m_Head.m_pPrev;
		if (pLink == &g_pServerMgr->m_Objects.m_Head)
			return DNULL;
	}

	pObj = (LTObject*)pLink->m_pData;
	return (pObj->m_InternalFlags & IFLAG_INACTIVE_MASK) ? pObj : DNULL;
}


// Server 0x10024c66, Client 0x450540.
char* si_GetObjectName(HOBJECT hObject)
{
	if (hObject && hObject->sd->m_hName)
		return (char*)hs_GetElementKey((HHashElement*)hObject->sd->m_hName, DNULL);

	return "";
}


// Server 0x10024c8c, Client 0x450570.
void si_SetNextUpdate(HOBJECT hObj, DFLOAT nextUpdate)
{
	if (hObj)
		hObj->sd->m_NextUpdate = nextUpdate;
}


// Server 0x10024ca2, Client 0x450590.
void si_SetDeactivationTime(HOBJECT hObj, DFLOAT fDeactivationTime)
{
	if (!hObj)
		return;

	hObj->sd->m_DeactivationTime = fDeactivationTime;
	hObj->sd->m_DeactivationTimer = fDeactivationTime;

	if (hObj->m_InternalFlags & IFLAG_INACTIVE_UNKNOWN)
		sm_SetObjectState(g_pServerMgr, hObj, hObj->m_InternalFlags & (IFLAG_INACTIVE|IFLAG_INACTIVE_TOUCH));

	if (g_bAutoDeactivate && !hObj->m_pObjNode)
		obj_LinkIntoWorld(g_pServerMgr->m_pWorldData->m_pWorldBsp, hObj, &hObj->m_Pos, hObj->m_Radius);
}


// Server 0x10024d13, Client 0x450610.
void si_PingObjects(HOBJECT hObj)
{
	if (hObj)
		sm_PingObjects(g_pServerMgr, hObj);
}


// Server 0x10024d2c, Client 0x450630.
void si_GetObjectPos(HOBJECT hObj, DVector *pos)
{
	if (!hObj)
	{
		pos->x = pos->y = pos->z = 0.0f;
		return;
	}

	VEC_COPY(*pos, hObj->m_Pos);
}


// Server 0x10024d5d, Client 0x450660.
void si_SetObjectPos(HOBJECT hObj, DVector *pos)
{
	if (hObj)
		FullMoveObject(g_pServerMgr, hObj, pos, 0xf);
}


// Server 0x10024d7d, Client 0x450680.
DDWORD si_GetObjectFlags(HOBJECT hObj)
{
	if (hObj)
		return hObj->m_Flags;

	return 0;
}


// Server 0x10024d8c, Client 0x450690.
void si_SetObjectFlags(HOBJECT hObj, DDWORD flags)
{
	DDWORD oldFlags;
	char type;

	if (!hObj || hObj->m_Flags == flags)
		return;

	hObj->m_InternalFlags |= IFLAG_APPLYPHYSICS;

	if ((hObj->m_Flags ^ flags) & 0xFFFF)
		sm_SetObjectChangeFlags(g_pServerMgr, hObj, OCF_FLAGS);

	type = hObj->m_ObjectType;
	oldFlags = hObj->m_Flags;
	hObj->m_Flags = flags;

	// A world model that loses box physics gets its transform again.
	if ((type == OT_WORLDMODEL || type == OT_CONTAINER) &&
		(oldFlags & FLAG_BOXPHYSICS) && !(flags & FLAG_BOXPHYSICS))
	{
		obj_RetransformWorldModel(hObj);
	}

	sm_UpdateObjectBBox(g_pServerMgr, hObj);
}


// Server 0x10024df7, Client 0x4507d0.
void si_SetObjectState(HOBJECT hObj, int state)
{
	DDWORD stateFlags;

	if (!hObj)
		return;

	switch (state)
	{
		default:
			stateFlags = 0;
			break;

		case OBJSTATE_AUTODEACTIVATE_NOW:
			if (!g_bAutoDeactivate)
				return;
			stateFlags = IFLAG_INACTIVE_UNKNOWN;
			break;

		case OBJSTATE_INACTIVE_TOUCH:
			stateFlags = IFLAG_INACTIVE_TOUCH;
			break;

		case OBJSTATE_INACTIVE:
			stateFlags = IFLAG_INACTIVE;
			break;
	}

	sm_SetObjectState(g_pServerMgr, hObj, stateFlags);
}


// Server 0x10024e37, Client 0x450850.
int si_GetObjectState(HOBJECT hObj)
{
	DDWORD flags;

	if (!hObj)
		return OBJSTATE_INACTIVE;

	flags = hObj->m_InternalFlags;
	if (flags & IFLAG_INACTIVE)
		return OBJSTATE_INACTIVE;
	else if (flags & IFLAG_INACTIVE_TOUCH)
		return OBJSTATE_INACTIVE_TOUCH;
	else
		return OBJSTATE_ACTIVE;
}


// Server 0x10024e57, Client 0x450880.
DRESULT si_GetObjectRotation(HOBJECT hObj, DRotation *pRotation)
{
	if (!hObj)
	{
		ROT_INIT(*pRotation);
		RETURN_ERROR(1, ServerDE::GetObjectRotation, DE_ERROR);
	}

	ROT_COPY(*pRotation, hObj->m_Rotation);
	return DE_OK;
}


DRESULT sm_SetObjectRotation(HOBJECT hObj, DRotation *pRotation, int bGuaranteed);

// TRUE for a world model or a container (as in NOLF).
inline DBOOL sm_IsWorldModelType(LTObject *pObj)
{
	return pObj->m_ObjectType == OT_WORLDMODEL || pObj->m_ObjectType == OT_CONTAINER;
}

// Server 0x10024ec6, Client 0x450900.
DRESULT si_SetObjectRotation(HOBJECT hObj, DRotation *pRotation)
{
	return sm_SetObjectRotation(hObj, pRotation, TRUE);
}


// Server 0x10024ed9, Client 0x450920. The NOLF name.
DRESULT sm_SetObjectRotation(HOBJECT hObj, DRotation *pRotation, int bGuaranteed)
{
	MoveState moveState;

	if (!hObj)
		RETURN_ERROR(1, ServerDE::SetObjectRotation, DE_ERROR);

	if (hObj->m_Rotation.m_Vec.x == pRotation->m_Vec.x &&
		hObj->m_Rotation.m_Vec.y == pRotation->m_Vec.y &&
		hObj->m_Rotation.m_Vec.z == pRotation->m_Vec.z &&
		hObj->m_Rotation.m_Spin == pRotation->m_Spin)
	{
		return DE_OK;
	}

	if (sm_IsWorldModelType(hObj))
	{
		moveState.Setup(g_pServerMgr->m_pWorldData->m_pWorldBsp, (CMoveAbstract*)g_pServerMgr->m_MoveAbstract, hObj, hObj->m_BPriority);
		RotateWorldModel(&moveState, pRotation);
	}
	else
	{
		ROT_COPY(hObj->m_Rotation, *pRotation);
	}

	sm_SetObjectChangeFlags(g_pServerMgr, hObj, (bGuaranteed ? OCF_ROTGUARANTEED : 0) | OCF_ROTATION);
	return DE_OK;
}


// Server 0x10024fca, Client 0x450b00.
DRESULT si_RotateObject(HOBJECT hObj, DRotation *pRotation)
{
	return sm_SetObjectRotation(hObj, pRotation, FALSE);
}


// Server 0x10024fdd, Client 0x450b20.
// RETAIL BUG: there is no test for a NULL object.
void si_ScaleObject(HOBJECT hObj, DVector *pNewScale)
{
	VEC_COPY(hObj->m_Scale, *pNewScale);
	sm_SetObjectChangeFlags(g_pServerMgr, hObj, OCF_SCALE);
}


// Server 0x10025008, Client 0x450c20.
DRESULT si_GetObjectScale(HOBJECT hObj, DVector *pScale)
{
	if (hObj && pScale)
	{
		pScale->x = hObj->m_Scale.x;
		pScale->y = hObj->m_Scale.y;
		pScale->z = hObj->m_Scale.z;
		return DE_OK;
	}

	RETURN_ERROR(1, ServerDE::GetObjectScale, DE_ERROR);
}


// Server 0x1002505e, Client 0x450c80.
DRESULT si_TeleportObject(HOBJECT hObj, DVector *pNewPos)
{
	if (!hObj)
		RETURN_ERROR(1, ServerDE::TeleportObject, DE_INVALIDPARAMS);

	si_SetObjectPos(hObj, pNewPos);
	return DE_OK;
}


// Server 0x100250a9, Client 0x450cd0.
DBYTE si_GetBlockingPriority(HOBJECT hObj)
{
	if (hObj)
		return hObj->m_BPriority;

	return 0;
}


// Server 0x100250b8, Client 0x450ce0.
DRESULT si_ClipSprite(HOBJECT hObj, HPOLY hPoly)
{
	SpriteInstance *pSprite;

	// Two tests, not one `||`: Client.exe keeps the two returns apart.
	pSprite = (SpriteInstance*)hObj;
	if (!pSprite)
		return DE_ERROR;

	if (pSprite->m_ObjectType != OT_SPRITE)
		return DE_ERROR;

	if (pSprite->m_ClipperPoly != hPoly)
	{
		pSprite->m_ClipperPoly = hPoly;
		sm_SetObjectChangeFlags(g_pServerMgr, pSprite, OCF_MODELINFO);
	}

	return DE_OK;
}


// Server 0x100250ee, Client 0x450df0.
void si_SetBlockingPriority(HOBJECT hObj, DBYTE pri)
{
	if (hObj)
		hObj->m_BPriority = pri;
}


// Server 0x100250fe, Client 0x450e00. Turn the acceleration of the
// object so that it is in the plane.
// NEAR: Client.exe (/O2) only: 334 bytes, retail 320. Retail adds the
// squares of the magnitude in a different order (it keeps y*y + z*z
// for the next component). server.dll is the same as retail.
void si_TiltToPlane(HOBJECT hObj, DVector *pNormal)
{
	DVector vAxis, vNew;

	VEC_CROSS(vAxis, *pNormal, hObj->m_Acceleration);
	if (VEC_MAGSQR(vAxis) > 0.001f)
	{
		VEC_NORM(vAxis);
		VEC_CROSS(vNew, vAxis, *pNormal);
		VEC_MULSCALAR(hObj->m_Acceleration, vNew, VEC_MAG(hObj->m_Acceleration));
	}
}


DBOOL si_GetObjectColor(HOBJECT hObject, float *r, float *g, float *b, float *a);	// Server 0x10024a6a, Client 0x450150
DBOOL si_SetObjectColor(HOBJECT hObject, float r, float g, float b, float a);		// Server 0x10024ad8, Client 0x4501e0

// Server 0x10025271, Client 0x450f40.
void si_GetLightColor(HOBJECT hObj, float *r, float *g, float *b)
{
	if (hObj)
		si_GetObjectColor(hObj, r, g, b, DNULL);
}


// Server 0x10025292, Client 0x450f70.
void si_SetLightColor(HOBJECT hObj, float r, float g, float b)
{
	if (hObj)
		si_SetObjectColor(hObj, r, g, b, hObj->m_ColorA * (1.0f / 255.0f));
}


// Server 0x100252d0, Client 0x450fb0.
// RETAIL BUG: there is no test for a NULL object (also in
// SetLightRadius, SetModelAnimation, GetModelAnimation,
// GetModelPlaybackState, SetModelLooping and GetModelLooping).
float si_GetLightRadius(HOBJECT hObj)
{
	if (hObj->m_ObjectType == OT_LIGHT)
		return ((DynamicLight*)hObj)->m_LightRadius;

	return 1.0f;
}


// Server 0x100252e8, Client 0x450fd0.
void si_SetLightRadius(HOBJECT hObj, float radius)
{
	if (hObj->m_ObjectType == OT_LIGHT)
	{
		((DynamicLight*)hObj)->m_LightRadius = radius;
		sm_SetObjectChangeFlags(g_pServerMgr, hObj, OCF_COLORINFO);
	}
}


// Server 0x1002530e, Client 0x4510d0.
DRESULT si_GetModelCommandString(HOBJECT hObj, char *pStr, DDWORD maxLen)
{
	Model *pModel;

	if (!hObj || !pStr || hObj->m_ObjectType != OT_MODEL)
		RETURN_ERROR(1, ServerDE::GetModelCommandString, DE_INVALIDPARAMS);

	pModel = ((ModelInstance*)hObj)->m_AnimTracker.m_pModel;
	if (!MODEL_COMMANDSTRING(pModel))
		RETURN_ERROR(1, ServerDE::GetModelCommandString, DE_ERROR);

	// RETAIL BUG: strncpy with the full length does not write the
	// terminator when the string is maxLen characters or more.
	strncpy(pStr, MODEL_COMMANDSTRING(pModel), maxLen);
	return DE_OK;
}


// Server 0x100253ab, Client 0x451180.
DRESULT si_SetModelNodeHideStatus(HOBJECT hObj, char *pNodeName, DBOOL bHidden)
{
	DRESULT dResult;

	dResult = ic_SetModelNodeHideStatus(hObj, pNodeName, bHidden);
	if (dResult == DE_OK)
		sm_SetObjectChangeFlags(g_pServerMgr, hObj, OCF_ATTACHMENTS);

	return dResult;
}


// Server 0x100253e1, Client 0x451290.
void si_SetModelAnimation(HOBJECT hObj, HMODELANIM hAnim)
{
	ModelInstance *pInst;
	LTAnimTracker *pTracker;

	pInst = (ModelInstance*)hObj;
	if (pInst->m_ObjectType != OT_MODEL)
		return;

	pTracker = &pInst->m_AnimTracker;
	if (hAnim != trk_GetCurAnimIndex(pTracker))
	{
		trk_SetCurAnim(pTracker, hAnim, (DBOOL)((pInst->m_Flags & FLAG_ANIMTRANSITION) != 0));
		sm_SetObjectChangeFlags(g_pServerMgr, pInst, OCF_MODELINFO);
	}
}


// Server 0x10025438, Client 0x4513c0.
HMODELANIM si_GetModelAnimation(HOBJECT hObj)
{
	if (hObj->m_ObjectType == OT_MODEL)
		return trk_GetCurAnimIndex(&((ModelInstance*)hObj)->m_AnimTracker);

	return (HMODELANIM)-1;
}


// Server 0x1002545f, Client 0x451400.
DRESULT si_ResetModelAnimation(HOBJECT hObj)
{
	if (hObj && hObj->m_ObjectType == OT_MODEL)
	{
		trk_Reset(&((ModelInstance*)hObj)->m_AnimTracker);
		sm_SetObjectChangeFlags(g_pServerMgr, hObj, OCF_MODELINFO);
		return DE_OK;
	}

	RETURN_ERROR(1, ServerDE::ResetModelAnimation, DE_ERROR);
}


// Server 0x100254c2, Client 0x451550.
DDWORD si_GetModelPlaybackState(HOBJECT hObj)
{
	if (hObj->m_ObjectType == OT_MODEL && trk_IsStopped(&((ModelInstance*)hObj)->m_AnimTracker))
		return MS_PLAYDONE;

	return 0;
}


// Server 0x100254e3, Client 0x451580.
void si_SetModelLooping(HOBJECT hObj, DBOOL bLoop)
{
	ModelInstance *pInst;
	LTAnimTracker *pTracker;

	pInst = (ModelInstance*)hObj;
	if (pInst->m_ObjectType != OT_MODEL)
		return;

	pTracker = &pInst->m_AnimTracker;
	if (((TRK_FLAGS(pTracker) >> 1) & 1) == (bLoop != 0))
		return;

	if (bLoop)
		TRK_FLAGS(pTracker) |= AT_LOOPING;
	else
		TRK_FLAGS(pTracker) &= ~AT_LOOPING;

	sm_SetObjectChangeFlags(g_pServerMgr, pInst, OCF_MODELINFO);
}


// Server 0x10025532, Client 0x4516a0.
DBOOL si_GetModelLooping(HOBJECT hObj)
{
	if (hObj->m_ObjectType == OT_MODEL)
		return (DBOOL)((TRK_FLAGS(&((ModelInstance*)hObj)->m_AnimTracker) >> 1) & 1);

	return FALSE;
}


// Server 0x1002554b, Client 0x4516c0.
DBOOL si_GetModelFilenames(HOBJECT hObj, char *pFilename, int fileBufLen, char *pSkinName, int skinBufLen)
{
	if (!hObj)
		return FALSE;

	if (hObj->m_ObjectType != OT_MODEL)
		return FALSE;

	if (SD_MODELFILE(hObj))
		strncpy(pFilename, sfm_GetUsedFilename(&g_pServerMgr->m_FileMgr, SD_MODELFILE(hObj)), fileBufLen - 1);
	else
		pFilename[0] = 0;

	if (SD_SKINFILE(hObj))
		strncpy(pSkinName, sfm_GetUsedFilename(&g_pServerMgr->m_FileMgr, SD_SKINFILE(hObj)), skinBufLen - 1);
	else
		pSkinName[0] = 0;

	return TRUE;
}


// Server 0x100255d7, Client 0x451760. ServerDE::SetModelFilenames and
// ServerDE::SetObjectFilenames both point here.
// NEAR: server 593 bytes, retail 591: ours keeps the constant 1 in ebx
// and 0 in edi; retail keeps 0 in ebx and uses the immediate 1. Client
// 1108 bytes, retail 807: retail expands only the third
// CPacket::WriteType and calls the first two (Client 0x4222a0).
DRESULT si_SetObjectFilenames(HOBJECT hObj, char *pFilename, char *pSkinName)
{
	CPacketRef packet;
	ExtraDataBackup backup;
	ObjectCreateStruct ocs;
	Model *pOldModel, *pNewModel;
	Attachment *pAttachment;
	DLink *pCur;
	Client *pClient;
	DRESULT dResult;
	DDWORD index;
	D_WORD fileID;
	char type;

	// The debug level of this error is 0: it always goes to the console.
	if (!hObj || ((type = hObj->m_ObjectType) != OT_MODEL && type != OT_SPRITE) || !pFilename)
		RETURN_ERROR(0, SetObjectFilenames, DE_INVALIDPARAMS);

	pOldModel = DNULL;
	if (type == OT_MODEL)
		pOldModel = ((ModelInstance*)hObj)->m_AnimTracker.m_pModel;

	packet = packet_Get();

	INIT_OBJECTCREATESTRUCT(ocs);
	strncpy(ocs.m_Filename, pFilename, MAX_CS_FILENAME_LEN);
	strncpy(ocs.m_SkinName, pSkinName ? pSkinName : "", MAX_CS_FILENAME_LEN);

	BackupExtraData(hObj, &backup);
	sm_TermExtraData(g_pServerMgr, hObj);
	dResult = sm_InitExtraData(g_pServerMgr, hObj, &ocs);
	if (dResult != DE_OK)
	{
		RestoreExtraData(hObj, &backup);
		return dResult;
	}

	// Tell the clients.
	packet->m_Pos = 1;
	packet->m_DataLen = 1;
	packet->WriteType(hObj->m_ObjectID);
	packet->WriteType((D_WORD)SD_MODELFILE(hObj)->m_FileID);
	fileID = SD_SKINFILE(hObj) ? (D_WORD)SD_SKINFILE(hObj)->m_FileID : (D_WORD)0xFFFF;
	packet->WriteType(fileID);

	for (pCur = g_pServerMgr->m_Clients.m_Head.m_pNext; pCur != &g_pServerMgr->m_Clients.m_Head; pCur = pCur->m_pNext)
	{
		pClient = (Client*)pCur->m_pData;
		if (pClient->m_ObjInfos[hObj->m_ObjectID].m_ChangeFlags & 0x1000)
			sm_SendToClient(g_pServerMgr, pClient, SMSG_CHANGEOBJECTFILENAMES, packet, 0, MESSAGE_GUARANTEED);
	}

	// Find the node of each attachment in the new model.
	if (pOldModel)
	{
		pNewModel = ((ModelInstance*)hObj)->m_AnimTracker.m_pModel;
		for (pAttachment = hObj->m_Attachments; pAttachment; pAttachment = pAttachment->m_pNext)
		{
			if (pAttachment->m_iSocket != (DDWORD)-1 && pAttachment->m_iSocket < MODEL_NODES(pOldModel).GetSize())
			{
				if (model_FindNode(pNewModel, MODEL_NODES(pOldModel)[pAttachment->m_iSocket]->m_pName, &index))
					pAttachment->m_iSocket = index;
			}
		}
	}

	return DE_OK;
}


// Server 0x10025826, Client 0x40ab50 (the linker folds it with the
// ClientDE copy).
int si_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs)
{
	return cp_Parse(pCommand, pNewCommandPos, argBuffer, argPointers, nArgs);
}


// Server 0x10025842, Client 0x451a90.
DBOOL si_GetContainerCode(HOBJECT hObj, D_WORD *pCode)
{
	if (!hObj)
		return FALSE;

	if (hObj->m_ObjectType != OT_CONTAINER)
		return FALSE;

	*pCode = ((ContainerInstance*)hObj)->m_ContainerCode;
	return TRUE;
}


// The type of an inter-object link (name ours). The link is
// m_pData of SObjData::m_Links (server 0x1002588e).
struct InterLinkP9
{
	DDWORD		m_Type;				// +0x00 1 = a container link
	LTObject	*m_pOwner;			// +0x04
	LTObject	*m_pLinked;			// +0x08
};
#define LINKTYPE_CONTAINER	1

// Server 0x10025864, Client 0x451ac0.
DDWORD si_GetObjectContainers(HOBJECT hObj, HOBJECT *pContainerList, DDWORD *pFlagList, DDWORD maxListSize)
{
	DLink *pHead, *pCur;
	InterLinkP9 *pLink;
	DDWORD nFound;

	if (!hObj)
		return 0;

	pHead = &hObj->sd->m_Links;
	nFound = 0;
	for (pCur = pHead->m_pNext; pCur != pHead; pCur = pCur->m_pNext)
	{
		pLink = (InterLinkP9*)pCur->m_pData;
		if (pLink->m_Type != LINKTYPE_CONTAINER)
			continue;

		if (hObj == pLink->m_pOwner)
			continue;

		if (nFound >= maxListSize)
			return nFound;

		pContainerList[nFound] = pLink->m_pOwner;
		pFlagList[nFound] = 0;
		nFound++;
	}

	return nFound;
}


// Server 0x100258bf, Client 0x451b20.
DDWORD si_GetContainedObjects(HOBJECT hContainer, HOBJECT *pObjectList, DDWORD *pFlagList, DDWORD maxListSize)
{
	DLink *pHead, *pCur;
	InterLinkP9 *pLink;
	DDWORD nFound;

	if (!hContainer)
		return 0;

	pHead = &hContainer->sd->m_Links;
	nFound = 0;
	for (pCur = pHead->m_pNext; pCur != pHead; pCur = pCur->m_pNext)
	{
		pLink = (InterLinkP9*)pCur->m_pData;
		if (pLink->m_Type != LINKTYPE_CONTAINER)
			continue;

		if (hContainer != pLink->m_pOwner)
			continue;

		if (nFound >= maxListSize)
			return nFound;

		pObjectList[nFound] = pLink->m_pLinked;
		pFlagList[nFound] = 0;
		nFound++;
	}

	return nFound;
}


DDWORD sm_GetPointContainers(ObjectTreeNode *pNode, DVector *pPoint, HOBJECT *pList, DDWORD maxListSize);

// Server 0x1002591d, Client 0x451b80.
DDWORD si_GetPointContainers(DVector *pPoint, HOBJECT *pList, DDWORD maxListSize)
{
	return sm_GetPointContainers(g_pServerMgr->m_pWorldData->m_pWorldBsp->m_ObjRootNode, pPoint, pList, maxListSize);
}


// Server 0x10025943, Client 0x451bb0 (name ours). The containers that
// hold the point: walk down the object tree on the side of the point.
// NEAR: server 322 bytes, retail 307; Client 502, retail 499. The
// floating point code is the same. The registers are different: retail
// keeps pPoint in edi, pCur in ebx and pNode in memory.
DDWORD sm_GetPointContainers(ObjectTreeNode *pNode, DVector *pPoint, HOBJECT *pList, DDWORD maxListSize)
{
	DLink *pCur;
	LTObject *pObj;
	WorldModelInstance *pWorldModel;
	DVector localPt;
	DPlane *pPlane;
	float radius;
	DDWORD nFound;

	nFound = 0;
	while (!(pNode->m_pNode->m_Flags & 3))
	{
		for (pCur = pNode->m_Objects.m_pNext; pCur != &pNode->m_Objects; pCur = pCur->m_pNext)
		{
			pObj = (LTObject*)pCur->m_pData;

			// RETAIL BUG: an object without server data stops the walk
			// of this node: the next objects of the node are not tested
			// (a `continue` was probably the intention).
			if (!pObj->sd)
				break;

			pWorldModel = (WorldModelInstance*)pObj;
			if (pObj->m_ObjectType != OT_CONTAINER || !pWorldModel->m_pWorldData)
				continue;

			radius = pWorldModel->m_pWorldData->m_pOriginalBsp->m_RootNode->m_Radius;
			if (VEC_DISTSQR(*pPoint, pObj->m_Pos) >= radius * radius)
				continue;

			MatVMul_H(&localPt, &pWorldModel->m_BackTransform, pPoint);
			if (!ic_IsPointInsideWorld(pWorldModel->m_pWorldData->m_pWorldBsp->m_RootNode, &localPt))
			{
				pList[nFound] = pObj;
				pObj->m_Flags |= FLAG_INTERNAL2;
				nFound++;
				if (nFound >= maxListSize)
					return nFound;
			}
		}

		pPlane = pNode->m_pNode->m_pPlane;
		pNode = pNode->m_Sides[(VEC_DOT(pPlane->m_Normal, *pPoint) - pPlane->m_Dist) > 0.0f];
	}

	return nFound;
}


// Server 0x10025a76, Client 0x451db0.
FileEntry* si_GetFileList(char *pDirName)
{
	if (!pDirName)
		return DNULL;

	return sfm_GetFileList(&g_pServerMgr->m_FileMgr, pDirName);
}


// Server 0x10025a97, Client 0x451dd0. The last Release gives the
// nodes and the message back to their banks.
void ServerMessageP9::Release()
{
	DLink *pCur, *pNext;

	--m_RefCount;
	if (m_RefCount == 0)
	{
		pCur = m_Nodes.m_Head.m_pNext;
		while (pCur != &m_Nodes.m_Head)
		{
			pNext = pCur->m_pNext;
			sb_Free(&g_pServerMgr->m_MessageNodeBank, pCur->m_pData);
			pCur = pNext;
		}

		dl_InitList(&m_Nodes);
		sb_Free(&g_pServerMgr->m_MessageBank, this);
	}
}
