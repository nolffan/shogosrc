//------------------------------------------------------------------
//
//	FILE	  : objectmgr.cpp
//
//	PURPOSE	  : The object manager: the struct banks and the lists of
//              the objects of each type, the functions of each object
//              type (Init, Term, GetCenter, GetRadius), the creation and
//              the destruction of objects, the attachments, and the
//              frame codes.
//
//	CREATED	  : Client.exe 0x43ee10..0x43fc34; server.dll
//              0x1001a0f2..0x1001ad5e.
//
//	NOTE	  : Names from the LithTech 3.x engine
//              (shared/src/objectmgr.cpp) where it has the function;
//              the others are ours. The file starts with the model
//              reference type (its callback, the bank) and ends with
//              om_ClearSerializeIDs. The next file (packet.cpp) starts
//              with its static constructor (Client 0x43fc40, server
//              0x1001ad5f).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "de_objects.h"
#include "objectmgr.h"
#include "model.h"


// Defined in other files (to headers at integration)

	// animtracker.cpp. Client 0x401000, server 0x10001000.

	// de_objects.cpp. Client 0x41bec0, server 0x10008313.
	void	obj_UnlinkFromWorld(LTObject *pObj);


// ------------------------------------------------------------------ //
// The model references.
//
// A ModelRef is a link in the user list of a model (Model::m_ObjectRefs).
// Each type has a callback; the types make a list (m_pNext).
// om_NotifyObjectRefs calls the callbacks of each link of a list.
// clientmgr.cpp's type (Client 0x481000) points to the type of this
// file (Client 0x484090). Names ours.
// ------------------------------------------------------------------ //

struct ModelRef;

typedef DRESULT (*ModelRefFn)(DLink *pListHead, ModelRef *pRef, DDWORD a1, void *a2);

struct ModelRefType
{
	ModelRefFn		m_Fn;			// +0x00
	ModelRefType	*m_pNext;		// +0x04 (Client 0x481004 = 0x484090)
};

struct ModelRef
{
	ModelRefType	*m_pType;		// +0x00
	void			*m_pUser;		// +0x04
	DLink			m_Link;			// +0x08 m_pData = this
};


// Client 0x43ee10, server 0x1001a0f2. With a1 = 0 the reference goes
// away: it leaves the list and goes back to the bank.
DRESULT om_ModelRefFn(DLink *pListHead, ModelRef *pRef, DDWORD a1, void *a2);

// Client 0x484090: {om_ModelRefFn, NULL}.
ModelRefType g_ObjectMgrModelRefType = {om_ModelRefFn, DNULL};

// Client 0x484098, server 0x10048070.
unsigned short g_CurFrameCode = 1;

// Client 0x4840a0, server 0x10048078.
DECLARE_DLINK(g_ObjectMgrs);


// ------------------------------------------------------------------ //
// The object types.
// ------------------------------------------------------------------ //

static void			obj_NormalInit(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);
static void			obj_NormalTerm(ObjectMgr *pMgr, LTObject *pObject);
static DVector*		obj_NormalGetCenter(LTObject *pObject);
static float		obj_NormalGetRadius(LTObject *pObject);

static void			model_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);
static void			model_Term(ObjectMgr *pMgr, LTObject *pObject);
static float		model_GetRadius(LTObject *pObject);

static void			wm_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);
static DVector*		wm_GetCenter(LTObject *pObject);
static float		wm_GetRadius(LTObject *pObject);

static void			sprite_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);
static float		sprite_GetRadius(LTObject *pObject);

static void			light_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);
static float		light_GetRadius(LTObject *pObject);

static void			camera_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);

static void			ps_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);
static void			ps_Term(ObjectMgr *pMgr, LTObject *pObject);
static DVector*		ps_GetCenter(LTObject *pObject);
static float		ps_GetRadius(LTObject *pObject);

static void			pg_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);
static void			pg_Term(ObjectMgr *pMgr, LTObject *pObject);
static float		pg_GetRadius(LTObject *pObject);

static void			ls_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);
static void			ls_Term(ObjectMgr *pMgr, LTObject *pObject);
static DVector*		ls_GetCenter(LTObject *pObject);
static float		ls_GetRadius(LTObject *pObject);

static void			container_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);


// Client 0x4840b0, server 0x10048088. OT_WORLDMODEL takes obj_NormalGetCenter
// (retail entry 2: Client 0x43ef00); only OT_CONTAINER takes wm_GetCenter. With
// wm_GetCenter (the BSP root in model space) a world model went into the wrong
// node of the object tree and was not drawn (found by blood2src).
ObjectTypeFns g_ObjectTypeFns[NUM_OBJECTTYPES] =
{
	{obj_NormalInit,	obj_NormalTerm,	obj_NormalGetCenter,	obj_NormalGetRadius},	// OT_NORMAL
	{model_Init,		model_Term,		obj_NormalGetCenter,	model_GetRadius},		// OT_MODEL
	{wm_Init,			obj_NormalTerm,	obj_NormalGetCenter,	wm_GetRadius},			// OT_WORLDMODEL
	{sprite_Init,		obj_NormalTerm,	obj_NormalGetCenter,	sprite_GetRadius},		// OT_SPRITE
	{light_Init,		obj_NormalTerm,	obj_NormalGetCenter,	light_GetRadius},		// OT_LIGHT
	{camera_Init,		obj_NormalTerm,	obj_NormalGetCenter,	obj_NormalGetRadius},	// OT_CAMERA
	{ps_Init,			ps_Term,		ps_GetCenter,			ps_GetRadius},			// OT_PARTICLESYSTEM
	{pg_Init,			pg_Term,		obj_NormalGetCenter,	pg_GetRadius},			// OT_POLYGRID
	{ls_Init,			ls_Term,		ls_GetCenter,			ls_GetRadius},			// OT_LINESYSTEM
	{container_Init,	obj_NormalTerm,	wm_GetCenter,			wm_GetRadius},			// OT_CONTAINER
};


// Client 0x48bee8, server 0x1004e058. The ModelRef nodes.
StructBank g_ModelRefBank;


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x43ee10, server 0x1001a0f2.
DRESULT om_ModelRefFn(DLink *pListHead, ModelRef *pRef, DDWORD a1, void *a2)
{
	if (!a1)
	{
		dl_Remove(&pRef->m_Link);
		sb_Free(&g_ModelRefBank, pRef);
	}

	return LT_OK;
}


// Client 0x43ee40, server 0x1001a11e.
DRESULT om_InitModelRefBank()
{
	sb_Init2(&g_ModelRefBank, 0x18, 0x20, 0x20);
	return LT_OK;
}


// Client 0x43ee60, server 0x1001a134.
DRESULT om_TermModelRefBank()
{
	sb_Term(&g_ModelRefBank);
	return LT_OK;
}


// Client 0x43ee70, server 0x1001a142. Calls the callbacks of each
// reference of the list.
DRESULT om_NotifyObjectRefs(DLink *pListHead, DDWORD a1, void *a2)
{
	DLink *pCur, *pNext;
	ModelRef *pRef;
	ModelRefType *pType;

	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pNext)
	{
		pNext = pCur->m_pNext;
		pRef = (ModelRef*)pCur->m_pData;

		for (pType=pRef->m_pType; pType; pType=pType->m_pNext)
		{
			pType->m_Fn(pListHead, pRef, a1, a2);
		}
	}

	return LT_OK;
}


// Server 0x1001a190 (Client.exe expands it in obj_NormalTerm). The
// attachments of the object go back to the bank.
inline static void om_FreeAttachments(ObjectMgr *pMgr, LTObject *pObject)
{
	Attachment *pCur, *pNext;

	pCur = pObject->m_Attachments;
	while (pCur)
	{
		pNext = pCur->m_pNext;
		sb_Free(&pMgr->m_AttachmentBank, pCur);
		pCur = pNext;
	}

	pObject->m_Attachments = DNULL;
}


// Client 0x402a70 (the linker shares an empty function of another
// file), server: the same.
static void obj_NormalInit(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject)
{
}


// Client 0x43eec0, server 0x1001a180.
static void obj_NormalTerm(ObjectMgr *pMgr, LTObject *pObject)
{
	om_FreeAttachments(pMgr, pObject);
}


// Client 0x43ef00, server 0x1001a1b9.
static DVector* obj_NormalGetCenter(LTObject *pObject)
{
	return &pObject->m_Pos;
}


// Client 0x43ef10, server 0x1001a1c1.
static float obj_NormalGetRadius(LTObject *pObject)
{
	return 1.0f;
}


// Client 0x43ef20, server 0x1001a1c8.
static void model_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject)
{
	ModelInstance *pInstance = (ModelInstance*)pObject;

	pInstance->m_Unknown_0x170 = 0.0f;
	pInstance->m_Unknown_0x174 = -0.707f;
	pInstance->m_Unknown_0x178 = 0.707f;
	pInstance->m_Unknown_0x128 = DNULL;
	trk_Init(&pInstance->m_AnimTracker, DNULL, 0);
	pInstance->m_pHiddenNodes = DNULL;
}


// Client 0x43ef70, server 0x1001a20c.
static void model_Term(ObjectMgr *pMgr, LTObject *pObject)
{
	ModelInstance *pInstance = (ModelInstance*)pObject;

	if (pInstance->m_pHiddenNodes)
		dfree(pInstance->m_pHiddenNodes);

	obj_NormalTerm(pMgr, pObject);
}


// Client 0x43efa0, server 0x1001a230.
static float model_GetRadius(LTObject *pObject)
{
	ModelInstance *pInstance = (ModelInstance*)pObject;

	return DMAX(pObject->m_Scale.x, DMAX(pObject->m_Scale.y, pObject->m_Scale.z)) *
		pInstance->m_AnimTracker.m_pModel->m_Radius;
}


// Client 0x43f000, server 0x1001a279.
static void wm_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject)
{
	((WorldModelInstance*)pObject)->m_pWorldData = DNULL;
}


// Client 0x43f010, server 0x1001a285.
static DVector* wm_GetCenter(LTObject *pObject)
{
	return &((WorldModelInstance*)pObject)->m_pWorldData->m_pOriginalBsp->m_RootNode->m_Center;
}


// Client 0x43f030, server 0x1001a298.
static float wm_GetRadius(LTObject *pObject)
{
	return ((WorldModelInstance*)pObject)->m_pWorldData->m_pOriginalBsp->m_RootNode->m_Radius;
}


// Client 0x43f050, server 0x1001a2ab.
static void sprite_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject)
{
	SpriteInstance *pSprite = (SpriteInstance*)pObject;

	pSprite->m_ColorR = pSprite->m_ColorG = pSprite->m_ColorB = 255;
	memset(&pSprite->m_SpriteTracker, 0, sizeof(pSprite->m_SpriteTracker));
	pSprite->m_ClipperPoly = INVALID_HPOLY;
	pSprite->m_SpriteControl_pSprite = pSprite;
}


// Client 0x43f090, server 0x1001a2de.
static float sprite_GetRadius(LTObject *pObject)
{
	float dist;

	dist = (float)sqrt(131072.0);
	return dist * DMAX(pObject->m_Scale.x, pObject->m_Scale.y);
}


// Client 0x43f0c0, server 0x1001a30c.
static void light_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject)
{
	((DynamicLight*)pObject)->m_LightRadius = 100.0f;
}


// Client 0x43f0d0, server 0x1001a31d.
static float light_GetRadius(LTObject *pObject)
{
	return ((DynamicLight*)pObject)->m_LightRadius;
}


// Client 0x43f0e0, server 0x1001a328.
static void camera_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject)
{
	CameraInstance *pCamera = (CameraInstance*)pObject;

	pCamera->m_bFullScreen = 1;
	pCamera->m_xFov = pCamera->m_yFov = (float)(3.14159265 / 2.0);
	VEC_SET(pCamera->m_LightAdd, 0, 0, 0);
}


// Client 0x43f120, server 0x1001a361.
static void ps_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject)
{
	LTParticleSystem *pSystem = (LTParticleSystem*)pObject;

	pSystem->m_pCurTexture = DNULL;

	VEC_INIT(pSystem->m_MinPos);
	VEC_INIT(pSystem->m_MaxPos);

	VEC_INIT(pSystem->m_SystemCenter);
	pSystem->m_SystemRadius = 1.0f;

	VEC_INIT(pSystem->m_OldCenter);
	pSystem->m_OldRadius = 1.0f;

	pSystem->m_ParticleRadius = 300.0f;
	pSystem->m_GravityAccel = -500.0f;
	pSystem->m_psFlags = 0;
	pSystem->m_pParticleBank = &pMgr->m_ParticleBank;
	pSystem->m_pSprite = DNULL;

	pSystem->m_ColorR = pSystem->m_ColorG = pSystem->m_ColorB = 255;
	pSystem->m_SoftwareR = pSystem->m_SoftwareG = pSystem->m_SoftwareB = 255;

	pSystem->m_ParticleHead.m_pNext = pSystem->m_ParticleHead.m_pPrev = &pSystem->m_ParticleHead;

	pSystem->m_nParticles = 0;
	pSystem->m_nChangedParticles = 0;
}


// Client 0x43f1f0, server 0x1001a446.
static void ps_Term(ObjectMgr *pMgr, LTObject *pObject)
{
	LTParticleSystem *pSystem = (LTParticleSystem*)pObject;
	PSParticle *pCur, *pNext;

	VEC_SET(pSystem->m_MinPos, 1e37f, 1e37f, 1e37f);
	VEC_SET(pSystem->m_MaxPos, -1e37f, -1e37f, -1e37f);
	pSystem->m_pCurTexture = DNULL;

	pCur = pSystem->m_ParticleHead.m_pNext;
	while (pCur != &pSystem->m_ParticleHead)
	{
		pNext = pCur->m_pNext;
		sb_Free(&pMgr->m_ParticleBank, pCur);
		pCur = pNext;
	}

	pSystem->m_ParticleHead.m_pNext = pSystem->m_ParticleHead.m_pPrev = &pSystem->m_ParticleHead;
	pSystem->m_nParticles = 0;

	obj_NormalTerm(pMgr, pObject);
}


// Client 0x43f280, server 0x1001a4cb.
static DVector* ps_GetCenter(LTObject *pObject)
{
	return &((LTParticleSystem*)pObject)->m_SystemCenter;
}


// Client 0x43f290, server 0x1001a4d5.
static float ps_GetRadius(LTObject *pObject)
{
	return ((LTParticleSystem*)pObject)->m_SystemRadius;
}


// Client 0x43f2a0, server 0x1001a4e0.
static void pg_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject)
{
	LTPolyGrid *pGrid = (LTPolyGrid*)pObject;

	dl_TieOff(&pGrid->m_LeafLinks);
	pGrid->m_Data = DNULL;
	pGrid->m_Indices = DNULL;
	pGrid->m_SpriteTracker.m_Unknown_0x0[0] = 0;
	pGrid->m_xPan = pGrid->m_yPan = 0.0f;
	pGrid->m_xScale = pGrid->m_yScale = 1.0f;
	pGrid->m_pEnvMap = DNULL;
	pGrid->m_nTris = 0;
	pGrid->m_nIndices = 0;
	pGrid->m_Width = pGrid->m_Height = 0;
}


// Client 0x43f300, server 0x1001a542.
static void pg_Term(ObjectMgr *pMgr, LTObject *pObject)
{
	LTPolyGrid *pGrid = (LTPolyGrid*)pObject;

	if (pGrid->m_Data)
	{
		dfree(pGrid->m_Data);
		pGrid->m_Data = DNULL;
	}

	if (pGrid->m_Indices)
	{
		dfree(pGrid->m_Indices);
		pGrid->m_Indices = DNULL;
	}

	obj_NormalTerm(pMgr, pObject);
}


// Client 0x43f350, server 0x1001a58b.
static float pg_GetRadius(LTObject *pObject)
{
	LTPolyGrid *pGrid = (LTPolyGrid*)pObject;
	DVector halfDims;

	halfDims.x = (float)(pGrid->m_Width >> 1) * pObject->m_Scale.x;
	halfDims.y = pObject->m_Scale.y * 128.0f;
	halfDims.z = (float)(pGrid->m_Height >> 1) * pObject->m_Scale.z;
	return VEC_MAG(halfDims) + 1.0f;
}


// Client 0x43f3c0, server 0x1001a5f0.
static void ls_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject)
{
	LineSystem *pSystem = (LineSystem*)pObject;

	pSystem->m_LineHead.m_pNext = pSystem->m_LineHead.m_pPrev = &pSystem->m_LineHead;
	pSystem->m_pLineBank = &pMgr->m_LineBank;

	pSystem->m_SystemRadius = 0.0f;
	pSystem->m_bChanged = 0;

	VEC_INIT(pSystem->m_SystemCenter);
	VEC_INIT(pSystem->m_MinPos);
	VEC_INIT(pSystem->m_MaxPos);
}


// Client 0x43f430, server 0x1001a66b.
static void ls_Term(ObjectMgr *pMgr, LTObject *pObject)
{
	LineSystem *pSystem = (LineSystem*)pObject;
	LSLine *pCur, *pNext;

	pCur = pSystem->m_LineHead.m_pNext;
	while (pCur != &pSystem->m_LineHead)
	{
		pNext = pCur->m_pNext;
		sb_Free(pSystem->m_pLineBank, pCur);
		pCur = pNext;
	}

	pSystem->m_LineHead.m_pNext = pSystem->m_LineHead.m_pPrev = &pSystem->m_LineHead;
	pSystem->m_pLineBank = DNULL;

	obj_NormalTerm(pMgr, pObject);
}


// Client 0x43f490, server 0x1001a6bc.
static DVector* ls_GetCenter(LTObject *pObject)
{
	return &((LineSystem*)pObject)->m_SystemCenter;
}


// Client 0x43f4a0, server 0x1001a6c6.
static float ls_GetRadius(LTObject *pObject)
{
	return ((LineSystem*)pObject)->m_SystemRadius;
}


// Client 0x43f4b0, server 0x1001a6d1.
static void container_Init(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject)
{
	ContainerInstance *pContainer = (ContainerInstance*)pObject;

	pContainer->m_pWorldData = DNULL;
	pContainer->m_ContainerCode = pStruct->m_ContainerCode;
}


// Client 0x43f4d0, server 0x1001a6ec.
DRESULT om_Init(ObjectMgr *pMgr, BOOL bClient)
{
	DDWORD i;

	sb_Init2(&pMgr->m_ObjectBankList[OT_NORMAL], sizeof(LTObject), 0x20, 0x20);
	sb_Init2(&pMgr->m_ObjectBankList[OT_MODEL], sizeof(ModelInstance), 0x20, 0x100);
	sb_Init2(&pMgr->m_ObjectBankList[OT_WORLDMODEL], sizeof(WorldModelInstance), 0x20, 0x20);
	sb_Init2(&pMgr->m_ObjectBankList[OT_SPRITE], sizeof(SpriteInstance), 0x20, 0x80);
	sb_Init2(&pMgr->m_ObjectBankList[OT_LIGHT], sizeof(DynamicLight), 0x20, 0x20);
	sb_Init2(&pMgr->m_ObjectBankList[OT_CAMERA], sizeof(CameraInstance), 0x20, 0x20);
	sb_Init2(&pMgr->m_ObjectBankList[OT_PARTICLESYSTEM], sizeof(LTParticleSystem), 0x20, 0x20);
	sb_Init2(&pMgr->m_ObjectBankList[OT_POLYGRID], sizeof(LTPolyGrid), 0x20, 0x20);
	sb_Init2(&pMgr->m_ObjectBankList[OT_LINESYSTEM], sizeof(LineSystem), 0x20, 0x20);
	sb_Init2(&pMgr->m_ObjectBankList[OT_CONTAINER], sizeof(ContainerInstance), 0x20, 0x20);

	if (bClient)
	{
		sb_Init2(&pMgr->m_ParticleBank, sizeof(PSParticle), 0x400, 0x400);
		sb_Init2(&pMgr->m_LineBank, sizeof(LSLine), 0x40, 0x40);
	}
	else
	{
		sb_Init(&pMgr->m_ParticleBank, sizeof(PSParticle), 0x40);
		sb_Init(&pMgr->m_LineBank, sizeof(LSLine), 0x40);
	}

	sb_Init2(&pMgr->m_AttachmentBank, sizeof(Attachment), 0x10, 0x20);

	for (i=0; i < NUM_OBJECTTYPES; i++)
	{
		dl_InitList(&pMgr->m_ObjectLists[i]);
	}

	pMgr->m_Link.m_pData = pMgr;
	dl_Insert(&g_ObjectMgrs, &pMgr->m_Link);
	return LT_OK;
}


// Client 0x43f650, server 0x1001a84e.
DRESULT om_Term(ObjectMgr *pMgr)
{
	DDWORD i;
	DLink *pCur;

	for (i=0; i < NUM_OBJECTTYPES; i++)
	{
		sb_Term(&pMgr->m_ObjectBankList[i]);
	}

	sb_Term(&pMgr->m_ParticleBank);
	sb_Term(&pMgr->m_LineBank);
	sb_Term(&pMgr->m_AttachmentBank);

	for (pCur=g_ObjectMgrs.m_pNext; pCur != &g_ObjectMgrs; pCur=pCur->m_pNext)
	{
		if (pCur->m_pData == pMgr)
		{
			dl_Remove(pCur);
			break;
		}
	}

	return LT_OK;
}


// Client 0x43f6d0 (the row 0x43f724 is inside it), server 0x1001a8b3.
DRESULT om_CreateObject(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject **ppObject)
{
	LTObject *pObject;
	unsigned short objectType;

	*ppObject = DNULL;

	objectType = pStruct->m_ObjectType;
	if (objectType >= NUM_OBJECTTYPES)
	{
		RETURN_ERROR_PARAM(1, om_CreateObject, DE_ERROR, pStruct->m_Filename);
	}

	pObject = (LTObject*)sb_Allocate(&pMgr->m_ObjectBankList[objectType]);

	dl_TieOff(&pObject->m_Link);
	dl_TieOff(&pObject->m_WorldLink);
	pObject->m_pObjNode = DNULL;
	pObject->m_WorldLink.m_pData = pObject;
	dl_TieOff(&pObject->m_Link);

	pObject->m_Flags = pStruct->m_Flags;
	pObject->m_UserFlags = 0;
	pObject->m_ColorR = pObject->m_ColorG = pObject->m_ColorB = 0;
	pObject->m_ColorA = 255;
	pObject->m_Attachments = DNULL;
	VEC_COPY(pObject->m_Pos, pStruct->m_Pos);
	ROT_COPY(pObject->m_Rotation, pStruct->m_Rotation);
	VEC_COPY(pObject->m_Scale, pStruct->m_Scale);
	pObject->m_Radius = 0.0f;
	pObject->m_ObjectID = INVALID_OBJECTID;
	pObject->m_FrameCode = g_CurFrameCode - 1;
	pObject->m_ObjectType = (char)objectType;
	pObject->m_pUserData = DNULL;
	VEC_INIT(pObject->m_Velocity);
	VEC_INIT(pObject->m_Acceleration);
	pObject->m_FrictionCoefficient = 5.0f;
	pObject->m_Mass = 30.0f;
	pObject->m_pStandingOn = DNULL;
	pObject->m_pNodeStandingOn = DNULL;
	VEC_INIT(pObject->m_MinBox);
	VEC_INIT(pObject->m_MaxBox);
	VEC_SET(pObject->m_Dims, 1.0f, 1.0f, 1.0f);
	dl_TieOff(&pObject->m_ObjectsStandingOn);
	pObject->m_StandingOnLink.m_pData = pObject;
	pObject->sd = DNULL;
	pObject->m_BPriority = 0;
	pObject->m_ForceIgnoreLimitSqr = 1000000.0f;
	pObject->m_InternalFlags = 0;
	pObject->cd.m_ClientFlags = 0;

	pObject->cd.m_fMoveTime = 0.0f;
	pObject->cd.m_MovingLink.m_pData = pObject;
	dl_TieOff(&pObject->cd.m_MovingLink);
	pObject->cd.m_fRotTime = 0.0f;
	pObject->cd.m_RotatingLink.m_pData = pObject;
	dl_TieOff(&pObject->cd.m_RotatingLink);

	dl_AddHead(&pMgr->m_ObjectLists[objectType], &pObject->m_ListLink, pObject);

	g_ObjectTypeFns[objectType].m_InitFn(pMgr, pStruct, pObject);

	*ppObject = pObject;
	return LT_OK;
}


// Client 0x43f920, server 0x1001aad9.
DRESULT om_DestroyObject(ObjectMgr *pMgr, LTObject *pObject)
{
	if (pObject->cd.m_fMoveTime != 0.0f)
		dl_Remove(&pObject->cd.m_MovingLink);

	if (pObject->cd.m_fRotTime != 0.0f)
		dl_Remove(&pObject->cd.m_RotatingLink);

	obj_UnlinkFromWorld(pObject);

	dl_RemoveAt(&pMgr->m_ObjectLists[pObject->m_ObjectType], &pObject->m_ListLink);

	if (pObject->m_ObjectType < NUM_OBJECTTYPES)
		g_ObjectTypeFns[pObject->m_ObjectType].m_TermFn(pMgr, pObject);

	sb_Free(&pMgr->m_ObjectBankList[pObject->m_ObjectType], pObject);
	return LT_OK;
}


// Client 0x43f9f0, server 0x1001ab95. The number of nodes in the list
// of hidden nodes.
DDWORD obj_GetNumHiddenNodes(ModelInstance *pInstance)
{
	DBYTE *pCur;

	if (!pInstance->m_pHiddenNodes)
		return 0;

	pCur = pInstance->m_pHiddenNodes;
	while (*pCur != 0xFF)
		pCur++;

	return pCur - pInstance->m_pHiddenNodes;
}


// Client 0x43fa20, server 0x1001abb3. TRUE if the node is in the list
// of hidden nodes; *pIndex is its position in the list.
BOOL obj_IsNodeHidden(ModelInstance *pInstance, DDWORD iNode, DDWORD *pIndex)
{
	DBYTE *pCur;

	if (pInstance->m_pHiddenNodes)
	{
		for (pCur=pInstance->m_pHiddenNodes; *pCur != 0xFF; pCur++)
		{
			if (*pCur == (DBYTE)iNode)
			{
				*pIndex = pCur - pInstance->m_pHiddenNodes;
				return TRUE;
			}
		}
	}

	return FALSE;
}


// Client 0x43fa60, server 0x1001abe2.
DRESULT om_CreateAttachment(ObjectMgr *pMgr, LTObject *pParent, D_WORD childID, DDWORD iSocket,
	DVector *pOffset, DRotation *pRotOffset, Attachment **ppAttachment)
{
	Attachment *pAttachment;

	pAttachment = (Attachment*)sb_Allocate(&pMgr->m_AttachmentBank);
	if (!pAttachment)
		return DE_ERROR;

	pAttachment->m_pNext = pParent->m_Attachments;
	pParent->m_Attachments = pAttachment;
	pAttachment->m_nParentID = pParent->m_ObjectID;
	pAttachment->m_nChildID = childID;
	pAttachment->m_iSocket = iSocket;

	if (pOffset)
	{
		VEC_COPY(pAttachment->m_OffsetPos, *pOffset);
	}

	if (pRotOffset)
	{
		ROT_COPY(pAttachment->m_OffsetRot, *pRotOffset);
	}
	else
	{
		ROT_INIT(pAttachment->m_OffsetRot);
	}

	if (ppAttachment)
		*ppAttachment = pAttachment;

	return LT_OK;
}


// Client 0x43fb20, server 0x1001ac75.
DRESULT om_RemoveAttachment(ObjectMgr *pMgr, LTObject *pParent, Attachment *pAttachment)
{
	Attachment **ppPrev, *pCur;

	ppPrev = &pParent->m_Attachments;
	pCur = *ppPrev;
	while (pCur)
	{
		if (pCur == pAttachment)
		{
			*ppPrev = pCur->m_pNext;
			sb_Free(&pMgr->m_AttachmentBank, pAttachment);
			return LT_OK;
		}

		ppPrev = &pCur->m_pNext;
		pCur = *ppPrev;
	}

	RETURN_ERROR(1, ServerDE::RemoveAttachment, DE_ERROR);
}


// Client 0x43fb90, server 0x1001acda. At the wrap of the code, the code
// of all the objects goes back to 0.
D_WORD om_GetNextFrameCode(ObjectMgr *pMgr)
{
	DLink *pMgrLink, *pCur, *pListHead;
	ObjectMgr *pCurMgr;
	DDWORD i;

	if (++g_CurFrameCode == 0)
	{
		g_CurFrameCode = 1;

		for (pMgrLink=g_ObjectMgrs.m_pNext; pMgrLink != &g_ObjectMgrs; pMgrLink=pMgrLink->m_pNext)
		{
			pCurMgr = (ObjectMgr*)pMgrLink->m_pData;

			for (i=0; i < NUM_OBJECTTYPES; i++)
			{
				pListHead = &pCurMgr->m_ObjectLists[i].m_Head;
				for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
				{
					((LTObject*)pCur->m_pData)->m_FrameCode = 0;
				}
			}
		}
	}

	return g_CurFrameCode;
}


// Client 0x43fc00, server 0x1001ad34.
void om_ClearSerializeIDs(ObjectMgr *pMgr)
{
	DLink *pCur, *pListHead;
	DDWORD i;

	for (i=0; i < NUM_OBJECTTYPES; i++)
	{
		pListHead = &pMgr->m_ObjectLists[i].m_Head;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			((LTObject*)pCur->m_pData)->m_SerializeID = INVALID_SERIALIZEID;
		}
	}
}

