//------------------------------------------------------------------
//
//	FILE	  : server_extload.cpp
//
//	PURPOSE	  : The server loads the "extra data" of an object: the
//              model of a model, the world model of a world model or a
//              container, the sprite of a sprite. g_ExtraDataStructs
//              has the functions for each object type
//              (server_extradata.cpp calls them).
//
//	RANGES	  : Client.exe 0x44a8f0..0x44ae28 (6 functions),
//              server.dll 0x1001fc6e..0x100200d3 (6 functions).
//              g_ExtraDataStructs: Client 0x484608, server 0x10048560
//              (.data, before the strings of this file).
//
//	NOTE	  : The survey's name for this file is ?server_load.cpp.
//              Our name keeps the link order (between server_demo.cpp
//              and server_extradata.cpp). The function names are from
//              the strings ("se_LoadModel", "se_InitModel",
//              "se_InitSprite", "se_InitWorldModel"), from 3.x
//              (g_ExtraDataStructs, se_InitContainer), or ours
//              (sm_GetModel).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "de_objects.h"
#include "de_world.h"
#include "filemgr.h"
#include "moveobject.h"
#include "smoveabstract.h"

#ifdef LT_CLIENT_BUILD
	#include "clientshell.h"
#endif


// Defined in other files (to headers at integration)

// model.cpp (names ours). Loads a model from a stream: Client 0x434370,
// server 0x1001371c. Adds a string to the string list of a model:
// Client 0x436890, server 0x10014fa0.
Model*	model_Load(DStream *pStream);
char*	model_AddString(Model *pModel, char *pString);

// animtracker.cpp. Client 0x401000, server 0x10001000.
void	trk_Init(LTAnimTracker *pTracker, Model *pModel, DDWORD iAnim);

// de_mainworld.cpp. Client 0x41b330, server 0x10007ae4.
WorldData* w_FindWorldModel(DLink *pListHead, char *pName);

// moveobject.cpp. Client 0x43a880, server 0x1001775b.
BOOL	ChangeObjectDimensions(MoveState *pState, DVector *pNewDims, BOOL bPushObjects, BOOL bUnknown);


// The model fields that this file sets (model.cpp has the class).
#define MODEL_FILENAME(pModel)	(*(char**)((DBYTE*)(pModel) + 0xc))		// (server 0x1001fd77)
#define MODEL_FILEID(pModel)	(*(DDWORD*)((DBYTE*)(pModel) + 0x40))	// (server 0x1001fd83)


// The functions of one object type (the 3.x name). 8 bytes.
struct ExtraDataStruct
{
	DRESULT	(*Init)(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct);
	DRESULT	(*Term)(CServerMgr *pServerMgr, LTObject *pObj);
};


static DRESULT se_InitModel(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct);
static DRESULT se_InitSprite(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct);
static DRESULT se_InitWorldModel(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct);
static DRESULT se_InitContainer(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct);


// Client 0x484608, server 0x10048560. Index: LTObject::m_ObjectType.
ExtraDataStruct g_ExtraDataStructs[NUM_OBJECTTYPES] =
{
	DNULL, DNULL,					// OT_NORMAL
	se_InitModel, DNULL,			// OT_MODEL
	se_InitWorldModel, DNULL,		// OT_WORLDMODEL
	se_InitSprite, DNULL,			// OT_SPRITE
	DNULL, DNULL,					// OT_LIGHT
	DNULL, DNULL,					// OT_CAMERA
	DNULL, DNULL,					// OT_PARTICLESYSTEM
	DNULL, DNULL,					// OT_POLYGRID
	DNULL, DNULL,					// OT_LINESYSTEM
	se_InitContainer, DNULL			// OT_CONTAINER
};


// Loads a model file and puts the model in the model table of the
// server. Client 0x44a8f0, server 0x1001fc6e.
DRESULT se_LoadModel(CServerMgr *pServerMgr, char *pFilename, Model **ppModel)
{
	UsedFile *pFile;
	DStream *pStream;
	Model *pModel;
	HHashElement *hElement;

	*ppModel = DNULL;

	if (!sfm_AddUsedFile(&pServerMgr->m_FileMgr, pFilename, 0, &pFile))
	{
		RETURN_ERROR_PARAM(1, se_LoadModel, DE_MISSINGFILE, pFilename);
	}

	if (g_DebugLevel >= 2)
	{
		dsi_PrintToConsole("(Server) loading model: %s", pFilename);
	}

	pStream = sfm_OpenFile(&pServerMgr->m_FileMgr, pFilename);
	if (!pStream)
	{
		if (g_DebugLevel >= 1)
		{
			dsi_PrintToConsole("Couldn't open model file %s", pFilename);
		}

		RETURN_ERROR_PARAM(1, se_LoadModel, DE_MISSINGFILE, pFilename);
	}

	pModel = model_Load(pStream);
	if (!pModel)
	{
		pStream->Release();
		RETURN_ERROR_PARAM(1, se_LoadModel, DE_INVALIDMODELFILE, pFilename);
	}

	pStream->Release();

	hElement = hs_AddElement(pServerMgr->m_hUnknownTable, pFilename, strlen(pFilename));
	hs_SetElementUserData(hElement, pModel);
	MODEL_FILENAME(pModel) = model_AddString(pModel, pFilename);
	MODEL_FILEID(pModel) = pFile->m_FileID;

#ifdef LT_CLIENT_BUILD
	// The client uses the models of the local server.
	clienthack_InheritModel(pModel);
#endif

	*ppModel = pModel;
	return DE_OK;
}


// The model from the model table, or loaded.
// Client 0x44aa80, server 0x1001fd8f.
DRESULT sm_GetModel(CServerMgr *pServerMgr, char *pFilename, Model **ppModel)
{
	HHashElement *hElement;

	hElement = hs_FindElement(pServerMgr->m_hUnknownTable, pFilename, strlen(pFilename));
	if (hElement)
	{
		*ppModel = (Model*)hs_GetElementUserData(hElement);
		return DE_OK;
	}

	return se_LoadModel(pServerMgr, pFilename, ppModel);
}


// OT_MODEL. Client 0x44aae0, server 0x1001fdd6.
static DRESULT se_InitModel(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct)
{
	ModelInstance *pInstance = (ModelInstance*)pObj;
	char *pFilename;
	char *pSkinName;
	Model *pModel;
	DRESULT dResult;

	pFilename = pStruct->m_Filename;
	pSkinName = pStruct->m_SkinName;

	if (!sfm_AddUsedFile(&pServerMgr->m_FileMgr, pFilename, 0, (UsedFile**)&pObj->sd->m_pModelFile))
	{
		if (g_DebugLevel >= 1)
		{
			dsi_PrintToConsole("Couldn't find model file %s.  Trying models/default.abc", pFilename);
		}

		if (!sfm_AddUsedFile(&pServerMgr->m_FileMgr, "models\\default.abc", 0, (UsedFile**)&pObj->sd->m_pModelFile))
		{
			RETURN_ERROR_PARAM(1, se_InitModel, DE_MISSINGFILE, pFilename);
		}

		pFilename = "models\\default.abc";
	}

	if (pSkinName[0] != 0)
	{
		if (!sfm_AddUsedFile(&pServerMgr->m_FileMgr, pSkinName, 0, (UsedFile**)&pObj->sd->m_pSkinFile))
		{
			dsi_PrintToConsole("Couldn't find model skin %s.", pSkinName);
			sfm_AddUsedFile(&pServerMgr->m_FileMgr, "skins\\default.dtx", 0, (UsedFile**)&pObj->sd->m_pSkinFile);
		}
	}

	dResult = sm_GetModel(pServerMgr, pFilename, &pModel);
	if (dResult != DE_OK)
		return dResult;

	trk_Init(&pInstance->m_AnimTracker, pModel, 0);
	*(D_WORD*)&pInstance->m_AnimTracker.m_Flags |= AT_DOCALLBACKS;	// a word (see de_objects.h)
	pInstance->m_AnimTracker.m_pUser1 = pInstance;
	return DE_OK;
}


// OT_SPRITE. Client 0x44ac10, server 0x1001ff03.
static DRESULT se_InitSprite(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct)
{
	ServerFileMgr *pFileMgr;
	char *pFilename;

	pFilename = pStruct->m_Filename;
	((SpriteInstance*)pObj)->m_ClipperPoly = INVALID_HPOLY;
	pFileMgr = &pServerMgr->m_FileMgr;

	if (!sfm_AddUsedFile(pFileMgr, pFilename, 0, (UsedFile**)&pObj->sd->m_pModelFile))
	{
		if (g_DebugLevel >= 1)
		{
			dsi_PrintToConsole("Couldn't find sprite file %s, using sprites/default.spr.", pFilename);
		}

		if (!sfm_AddUsedFile(pFileMgr, "sprites\\default.spr", 0, (UsedFile**)&pObj->sd->m_pModelFile))
		{
			RETURN_ERROR_PARAM(1, se_InitSprite, DE_MISSINGFILE, "sprites\\default.spr");
		}
	}

	return DE_OK;
}


// OT_WORLDMODEL: the world model of the world with the name of the
// object. Client 0x44acd0, server 0x1001ffa6.
static DRESULT se_InitWorldModel(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct)
{
	WorldData *pData;
	WorldBsp *pBsp;
	DVector newDims;
	MoveState moveState;

	pData = w_FindWorldModel(&pServerMgr->m_pWorldData->m_WorldDataList.m_Head, pStruct->m_Filename);
	if (pData)
	{
		pBsp = pData->m_pOriginalBsp;
		((WorldModelInstance*)pObj)->m_pWorldData = pData;
		pData->m_pOriginalBsp->m_WorldModels[1] = pObj;

		VEC_COPY(pObj->m_Pos, pBsp->m_WorldTranslation);

		VEC_SUB(newDims, pBsp->m_MaxBox, pBsp->m_MinBox);
		VEC_MULSCALAR(newDims, newDims, 0.5f);

		moveState.Setup(pServerMgr->m_pWorldData->m_pWorldBsp, pServerMgr->m_MoveAbstract, pObj, pObj->m_BPriority);
		ChangeObjectDimensions(&moveState, &newDims, FALSE, TRUE);
		return DE_OK;
	}

	RETURN_ERROR(1, se_InitWorldModel, DE_MISSINGWORLDMODEL);
}


// OT_CONTAINER. Client 0x44ae10, server 0x100200be.
static DRESULT se_InitContainer(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct)
{
	return se_InitWorldModel(pServerMgr, pObj, pStruct);
}
