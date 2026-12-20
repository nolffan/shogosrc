// setupobject.cpp -- package P10 (src/engine/SPLIT.md).
// Client.exe 0x4554c0..0x455a6b (8 functions).
//------------------------------------------------------------------
//
//	FILE	  : setupobject.cpp
//
//	PURPOSE	  : The client loads the files of a new object (the
//              model, the sprite, the world model) and sets up the
//              parts of the object that are special to its type.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (client/src/setupobject.cpp) where the code is the
//              same. The RETURN_ERROR strings give the Shogo names
//              ("LoadSprite", "LoadModel", "WorldModelExtraInit").
//              The file starts at Client 0x4554c0: Client 0x455460 and
//              0x4554b0 are servermgr.cpp code. Client 0x455a40
//              (so_ExtraInit) is the last function of this file: its
//              table (Client 0x485178) is the first data of this file.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "de_objects.h"
#include "de_world.h"
#include "filemgr.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// The setup of a new client object (the 3.x InternalObjectSetup).
// 0x1c bytes (ClientDE::CreateObject, Client 0x409360). clientde_impl.cpp
// has the same definition.
struct InternalObjectSetup
{
	FileRef				m_Filename;			// +0x00
	FileRef				m_SkinName;			// +0x0c
	ObjectCreateStruct	*m_pSetup;			// +0x18
};

// The record that the client file manager keeps for each file
// (FileIdentifier::m_pData, a 0x20-byte record). Its first dword is the
// loaded model or sprite (Client 0x455505, 0x4556a1).
struct FileData
{
	void		*m_pData;				// +0x00
};

// A sprite (sprite.cpp). Only the start is known here.
struct Sprite
{
	// In CClientMgr::m_Sprites. m_pData = this (Client 0x4555dd).
	DLink		m_Link;					// +0x00
};

// A model (model.cpp). Only the fields that this file uses.
class Model
{
public:
	// In CClientMgr::m_Models (Client 0x455784).
	DLink		m_Link;					// +0x00
	// The file name, in the string list of the model (Client 0x45579c).
	char		*m_Filename;			// +0x0c
	DBYTE		m_Unknown_0x10[0x34 - 0x10];	// +0x10 not known
	// The references to the model (ModelRef; Client 0x4557e5).
	DLink		m_Refs;					// +0x34
};

// A reference from the file data of a model to the model (names ours).
// clientshell.cpp (Client 0x410fab) makes them for the world models too,
// objectmgr.cpp (Client 0x43ee2d) frees them. 0x14 bytes: the bank is at
// Client 0x48bee8.
struct ModelRef;
struct ModelRefType
{
	DRESULT		(*m_Fn)(void *pUnknown, ModelRef *pRef);	// Client 0x40fa40 (clientmgr.cpp)
};

struct ModelRef
{
	ModelRef(ModelRefType *pType, void *pUser)
	{
		m_pType = pType;
		m_pUser = pUser;
	}

	ModelRefType	*m_pType;			// +0x00
	void			*m_pUser;			// +0x04 the FileData
	DLink			m_Link;				// +0x08 m_pData = this
};

inline void* operator new(size_t size, StructBank *pBank)
{
	return sb_Allocate(pBank);
}

extern StructBank	g_ModelRefBank;		// Client 0x48bee8
extern ModelRefType	g_ModelRefType;		// Client 0x481000 (= {0x40fa40})

// client_filemgr.cpp (names ours). Client 0x404430, 0x4044e0, 0x404700.
// cfm_GetFileIdentifier gives the FileData of the file, or NULL.
void*		cfm_GetFileIdentifier(ClientFileMgr *pMgr, FileRef *pRef, int typeCode);
DStream*	cfm_OpenFile(ClientFileMgr *pMgr, FileRef *pFileRef);

// c_unknown.cpp (names ours). Client 0x401da0: keeps the error code and
// its string in CClientMgr (+0x12c, +0x130).
void		cm_SetupError(CClientMgr *pClientMgr, DRESULT theError, ...);
// Client 0x401fa0.
SharedTexture*	cm_GetSharedTexture(CClientMgr *pClientMgr, FileRef *pRef);

// animtracker.cpp (the 3.x name). Client 0x401000.
void		trk_Init(LTAnimTracker *pTracker, Model *pModel, HMODELANIM hAnim);

// sprite.cpp (names ours). Client 0x4601f0.
Sprite*		spr_Create(CClientMgr *pClientMgr, DStream *pStream);
// spritecontrolimpl.cpp. Client 0x460440.
void		spr_InitTracker(void *pTracker, Sprite *pSprite);

// model.cpp (names ours). Client 0x434370: loads a model from the
// stream. Client 0x436890: adds a string to the string list of the
// model.
Model*		model_Load(DStream *pStream);
char*		model_AddString(Model *pModel, char *pString);

// de_mainworld.cpp (name ours). Client 0x41b330: finds a world model
// of the world by name.
WorldData*	w_FindWorldModel(DLink *pListHead, char *pName);


// ------------------------------------------------------------------ //
// Typedefs.
// ------------------------------------------------------------------ //

typedef DRESULT (*ExtraInitFn)(CClientMgr *pClientMgr, LTObject *pObject,
	InternalObjectSetup *pSetup, BOOL bLocalFromServer);


// ------------------------------------------------------------------ //
// Interface functions.
// ------------------------------------------------------------------ //

// Client 0x4554c0 (LoadSprite).
DRESULT spr_Load(CClientMgr *pClientMgr, FileRef *pFilename, Sprite **ppSprite)
{
	Sprite *pSprite;
	DStream *pStream;
	FileData *pFileData;
	char *pFilenameString;

	*ppSprite = DNULL;

	pFilenameString = cfm_GetFilename(pClientMgr->m_hFileMgr, pFilename);

	// Get the sprite.
	pFileData = (FileData*)cfm_GetFileIdentifier(pClientMgr->m_hFileMgr, pFilename, 2);
	if (pFileData)
	{
		if (pFileData->m_pData)
		{
			pSprite = (Sprite*)pFileData->m_pData;
		}
		else
		{
			// Create the sprite.
			pStream = cfm_OpenFile(pClientMgr->m_hFileMgr, pFilename);
			if (!pStream)
			{
				cm_SetupError(pClientMgr, DE_MISSINGSPRITEFILE, pFilenameString);
				RETURN_ERROR_PARAM(1, LoadSprite, DE_MISSINGSPRITEFILE, pFilenameString);
			}

			if (g_DebugLevel >= 2)
			{
				dsi_ConsolePrint("Loading sprite: %s\n", cfm_GetFilename(pClientMgr->m_hFileMgr, pFilename));
			}

			pSprite = spr_Create(pClientMgr, pStream);
			if (!pSprite)
			{
				cm_SetupError(pClientMgr, DE_INVALIDSPRITEFILE, pFilenameString);
				RETURN_ERROR_PARAM(1, LoadSprite, DE_INVALIDSPRITEFILE, pFilenameString);
			}

			// Successfully created...
			pFileData->m_pData = pSprite;
			dl_AddHead(&pClientMgr->m_Sprites, &pSprite->m_Link, pSprite);
			pStream->Release();
		}
	}
	else
	{
		cm_SetupError(pClientMgr, DE_MISSINGSPRITEFILE, pFilenameString);
		RETURN_ERROR_PARAM(1, LoadSprite, DE_MISSINGSPRITEFILE, pFilenameString);
	}

	*ppSprite = pSprite;
	return DE_OK;
}


// Client 0x455660 (LoadModel).
// NEAR: retail keeps the result of the new expression in a second register
// and tests it again before the dl_Insert; it also reads the list head
// through pClientMgr. The same pattern is at Client 0x410fab. Tried: a
// class operator new, an inline helper, sb_Allocate with placement new.
DRESULT LoadModel(CClientMgr *pClientMgr, FileRef *pFilename, Model **ppModel)
{
	Model *pModel;
	DStream *pStream;
	FileData *pFileData;
	char *pFilenameString;
	ModelRef *pRef;

	*ppModel = DNULL;

	pFilenameString = cfm_GetFilename(pClientMgr->m_hFileMgr, pFilename);

	// Get the model.
	pFileData = (FileData*)cfm_GetFileIdentifier(pClientMgr->m_hFileMgr, pFilename, 1);
	if (pFileData)
	{
		if (pFileData->m_pData)
		{
			pModel = (Model*)pFileData->m_pData;
		}
		else
		{
			pStream = cfm_OpenFile(pClientMgr->m_hFileMgr, pFilename);
			if (!pStream)
			{
				cm_SetupError(pClientMgr, DE_MISSINGMODELFILE, pFilenameString);
				RETURN_ERROR_PARAM(1, LoadModel, DE_MISSINGMODELFILE, pFilenameString);
			}

			if (g_DebugLevel >= 2)
			{
				dsi_ConsolePrint("(Client) loading model: %s", pFilenameString);
			}

			pModel = model_Load(pStream);
			if (!pModel)
			{
				cm_SetupError(pClientMgr, DE_INVALIDMODELFILE, pFilenameString);
				RETURN_ERROR_PARAM(1, LoadModel, DE_INVALIDMODELFILE, pFilenameString);
			}

			dl_Insert(&pClientMgr->m_Models, &pModel->m_Link);
			pModel->m_Filename = model_AddString(pModel, pFilenameString);

			// The file data forgets the model when the model goes away.
			pRef = new(&g_ModelRefBank) ModelRef(&g_ModelRefType, pFileData);
			if (pRef)
			{
				dl_Insert(&pModel->m_Refs, &pRef->m_Link);
				pRef->m_Link.m_pData = pRef;
			}

			pFileData->m_pData = pModel;
			pStream->Release();
		}
	}
	else
	{
		cm_SetupError(pClientMgr, DE_MISSINGMODELFILE, pFilenameString);
		RETURN_ERROR_PARAM(1, LoadModel, DE_MISSINGMODELFILE, pFilenameString);
	}

	*ppModel = pModel;
	return DE_OK;
}


// ------------------------------------------------------------------ //
// Static functions to implement the table functions.
// ------------------------------------------------------------------ //

// Client 0x455860.
static DRESULT ModelExtraInit(CClientMgr *pClientMgr, LTObject *pObject,
	InternalObjectSetup *pSetup, BOOL bLocalFromServer)
{
	ModelInstance *pInstance;
	Model *pModel;
	DRESULT dResult;

	pInstance = (ModelInstance*)pObject;
	if (!bLocalFromServer)
	{
		dResult = LoadModel(pClientMgr, &pSetup->m_Filename, &pModel);
		if (dResult != DE_OK)
			return dResult;

		trk_Init(&pInstance->m_AnimTracker, pModel, 0);
	}

	pInstance->m_Unknown_0x128 = cm_GetSharedTexture(pClientMgr, &pSetup->m_SkinName);
	return DE_OK;
}


// Client 0x4558c0.
static DRESULT WorldModelExtraInit(CClientMgr *pClientMgr, LTObject *pObject,
	InternalObjectSetup *pSetup, BOOL bLocalFromServer)
{
	WorldModelInstance *pInstance;
	MainWorld *pWorld;
	WorldData *pData;

	if (!bLocalFromServer)
	{
		pInstance = (WorldModelInstance*)pObject;

		pWorld = pClientMgr->m_pCurShell->m_pWorld;
		if (!pWorld)
		{
			cm_SetupError(pClientMgr, DE_MISSINGWORLDMODEL, pSetup->m_pSetup->m_Filename);
			RETURN_ERROR_PARAM(1, WorldModelExtraInit, DE_MISSINGWORLDMODEL, pSetup->m_pSetup->m_Filename);
		}

		pData = w_FindWorldModel(&pWorld->m_WorldDataList.m_Head, pSetup->m_pSetup->m_Filename);
		if (!pData)
		{
			cm_SetupError(pClientMgr, DE_MISSINGWORLDMODEL, pSetup->m_pSetup->m_Filename);
			RETURN_ERROR_PARAM(1, WorldModelExtraInit, DE_MISSINGWORLDMODEL, pSetup->m_pSetup->m_Filename);
		}

		pInstance->m_pWorldData = pData;
	}

	return DE_OK;
}


// Client 0x4559b0.
static DRESULT SpriteExtraInit(CClientMgr *pClientMgr, LTObject *pObject,
	InternalObjectSetup *pSetup, BOOL bLocalFromServer)
{
	Sprite *pSprite;
	DRESULT dResult;

	pObject->m_ColorR = pObject->m_ColorG = pObject->m_ColorB = 255;

	dResult = spr_Load(pClientMgr, &pSetup->m_Filename, &pSprite);
	if (dResult != DE_OK)
		return dResult;

	spr_InitTracker(&((SpriteInstance*)pObject)->m_SpriteTracker, pSprite);
	return DE_OK;
}


// Client 0x455a00.
static DRESULT ContainerExtraInit(CClientMgr *pClientMgr, LTObject *pObject,
	InternalObjectSetup *pSetup, BOOL bLocalFromServer)
{
	DRESULT dResult;

	if (!bLocalFromServer)
	{
		dResult = WorldModelExtraInit(pClientMgr, pObject, pSetup, FALSE);
		if (dResult != DE_OK)
			return dResult;

		((ContainerInstance*)pObject)->m_ContainerCode = pSetup->m_pSetup->m_ContainerCode;
	}

	return DE_OK;
}


// ------------------------------------------------------------------ //
// Interface functions.
// ------------------------------------------------------------------ //

// The extra init function of each object type. Client 0x485178.
ExtraInitFn g_ExtraInitFns[NUM_OBJECTTYPES] =
{
	DNULL,					// OT_NORMAL
	ModelExtraInit,			// OT_MODEL
	WorldModelExtraInit,	// OT_WORLDMODEL
	SpriteExtraInit,		// OT_SPRITE
	DNULL,					// OT_LIGHT
	DNULL,					// OT_CAMERA
	DNULL,					// OT_PARTICLESYSTEM
	DNULL,					// OT_POLYGRID
	DNULL,					// OT_LINESYSTEM
	ContainerExtraInit		// OT_CONTAINER
};


// Client 0x455a40.
DRESULT so_ExtraInit(CClientMgr *pClientMgr, LTObject *pObject,
	InternalObjectSetup *pSetup, BOOL bLocalFromServer)
{
	ExtraInitFn fn;

	fn = g_ExtraInitFns[pObject->m_ObjectType];
	if (fn)
		return fn(pClientMgr, pObject, pSetup, bLocalFromServer);

	return DE_OK;
}
