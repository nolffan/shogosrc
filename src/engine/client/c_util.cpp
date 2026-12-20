//------------------------------------------------------------------
//
//	FILE	  : c_util.cpp
//
//	PURPOSE	  : The utility functions of the client manager: the
//              update of the client objects, the error messages, the
//              input to the client shell, the shared textures, the
//              object map, and the moves of the client objects.
//
//	CREATED	  : Client.exe 0x401980..0x402939.
//
//	NOTE	  : The name is from the LithTech 3.x engine
//              (client/src/cutil.cpp, "C_Util.cpp" in its header).
//              3.x has most of these functions in the same order, as
//              CClientMgr members. In Shogo most of them are cdecl
//              functions with the client manager as the first argument
//              (the names with cm_ are ours, the rest are the 3.x
//              names). The update functions are in the 3.x clientmgr.cpp.
//              The file sorts between bindmgr.cpp and classbind.cpp, as
//              the link order needs.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "clientshell_de.h"
#include "de_objects.h"
#include "de_world.h"
#include "objectmgr.h"
#include "netmgr.h"
#include "moveobject.h"
#include "../d3d/renderstruct.h"


// Defined in other files (to headers at integration)

	// animtracker.cpp. Plays the animation of the tracker forward.
	void	trk_Update(LTAnimTracker *pTracker, DDWORD msDelta);			// Client 0x401070

	// client_filemgr.cpp. Gives the FileData of the file, or NULL.
	void*	cfm_GetFileIdentifier(ClientFileMgr *pMgr, FileRef *pRef, int typeCode);	// Client 0x4044e0

	// dsys_interface.cpp.
	DRESULT	dsi_SetupMessage(char *pMsg, int maxMsgLen, DRESULT dResult, va_list marker);	// Client 0x4202f0
	D_WORD	dsi_NumKeyDowns();												// Client 0x4210e0
	D_WORD	dsi_NumKeyUps();												// Client 0x4210f0
	DDWORD	dsi_GetKeyDown(DDWORD i);										// Client 0x421100
	DDWORD	dsi_GetKeyDownRep(DDWORD i);									// Client 0x421110
	DDWORD	dsi_GetKeyUp(DDWORD i);											// Client 0x421120
	void	dsi_ClearKeyDowns();											// Client 0x421130
	void	dsi_ClearKeyUps();												// Client 0x421140
	void	dsi_OnClientShutdown(char *pMsg);								// Client 0x4211f0
	DRESULT	dsi_DoErrorMessage(char *pMessage);								// Client 0x4212a0

	// de_objects.cpp.
	ObjectTreeNode*	obj_LinkIntoWorld(WorldBsp *pWorldBsp, LTObject *pObj, DVector *pPos, float radius);	// Client 0x41bdd0
	void	obj_SetupWorldModelTransform(WorldModelInstance *pWorldModel);	// Client 0x41bf00

	// moveobject.cpp.
	void	obj_RetransformWorldModel(LTObject *pObj);						// Client 0x437680
	BOOL	ChangeObjectDimensions(MoveState *pState, DVector *pNewDims, BOOL bPushObjects, BOOL bUnknown);	// Client 0x43a880

	// render.cpp (the 3.x names).
	void	ps_StartUpdatingPositions(LTParticleSystem *pSystem);			// Client 0x440f00
	void	ps_UpdateParticles(LTParticleSystem *pSystem, float frameTime);	// Client 0x440b40
	int		ps_EndUpdatingPositions(LTParticleSystem *pSystem);			// Client 0x440f40
	void	r_TermRender(CClientMgr *pClientMgr, int bFull);				// Client 0x442910
	void	r_BindTexture(SharedTexture *pTexture);							// Client 0x442a40
	void	r_UnbindTexture(SharedTexture *pTexture);						// Client 0x442a60

	// An empty function (the linker folds it with the other empty
	// functions, Client 0x446920). Where it is defined is not known.
	void	cm_OnTextureBound(CClientMgr *pClientMgr);						// Client 0x446920 (name ours)

	// sprite.cpp (the 3.x name).
	void	spr_UpdateTracker(SpriteTracker *pTracker, DDWORD msDelta);	// Client 0x460480

	// The render struct (render.cpp). Client 0x48c0d8.
	extern RenderStruct g_RenderStruct;

	// The current client manager (Client 0x48a898).
	extern CClientMgr *g_pClientMgr;


// ------------------------------------------------------------------ //
// Structures.
// ------------------------------------------------------------------ //

// A texture that the engine shares between its users (the 3.x name).
// 0x24 bytes: the bank at CClientMgr+0xc94 (Client 0x40eca2).
class SharedTexture
{
public:
	DDWORD			m_Flags;			// +0x00 ST_ flags (Client 0x402108)
	DDWORD			m_Unknown_0x4;		// +0x04 not known
	void			*m_pRenderData;		// +0x08 the renderer's texture (Client 0x401fce)
	DLink			m_Link;				// +0x0c in CClientMgr::m_List_0xa50 (Client 0x402020)
	DDWORD			m_Unknown_0x18[2];	// +0x18 not known
	struct FileData	*m_pFile;			// +0x20 (Client 0x402048)
};

// SharedTexture::m_Flags.
#define ST_TAGGED			1

// The record that the client file manager keeps for each file (the
// first dword of FileIdentifier::m_pData; setupobject.cpp).
struct FileData
{
	void			*m_pData;			// +0x00 the SharedTexture (Client 0x401fc7)
};

// One frame of a sprite animation (sprite.cpp).
struct SpriteEntry
{
	SharedTexture	*m_pTex;			// +0x00
};

// One animation of a sprite (sprite.cpp). 0x3c bytes (Client 0x40214f).
struct SpriteAnim
{
	DBYTE			m_Unknown_0x0[0x20];	// +0x00 not known
	SpriteEntry		*m_Frames;			// +0x20 (Client 0x402131)
	DDWORD			m_nFrames;			// +0x24 (Client 0x40212a)
	DBYTE			m_Unknown_0x28[0x14];	// +0x28 not known
};

// A sprite (sprite.cpp).
struct Sprite
{
	DLink			m_Link;				// +0x00 in CClientMgr::m_Sprites
	SpriteAnim		*m_Anims;			// +0x0c (Client 0x402123)
	DDWORD			m_nAnims;			// +0x10 (Client 0x402118)
};

// A record of the object map of the client. m_nRecordType: 1 = an
// object, 2 = a sound. 8 bytes (Client 0x40239c). shellnet.cpp has
// the same structure.
struct ClientRecord
{
	DBYTE			m_nRecordType;		// +0x00
	DBYTE			m_Unknown_0x01[3];	// +0x01
	void			*m_pRecordData;		// +0x04
};

#define RECORDTYPE_LTOBJECT		1

// A surface effect that the client shell adds (de_mainworld.cpp has
// the same structure). The name follows the structure.
struct SurfaceEffect
{
	void*			(*InitEffect)(SurfaceData *pSurfaceData, int argc, char **argv);	// +0x00
	int				(*UpdateEffect)(SurfaceData *pSurfaceData, void *pData);		// +0x04
	void			(*TermEffect)(void *pData);										// +0x08
	SurfaceEffect	*m_pNext;			// +0x0c
	char			m_Name[1];			// +0x10
};

// A sprite on a surface of the world (name ours). The list is at
// CClientMgr+0xd50. Its texture follows the game time (Client 0x401c00).
struct SurfaceSprite
{
	Surface			*m_pSurface;		// +0x00 (Client 0x401c32)
	SurfaceSprite	*m_pNext;			// +0x04 (Client 0x401c39)
	DDWORD			m_Unknown_0x8;		// +0x08 not known
	SpriteTracker	m_SpriteTracker;	// +0x0c (Client 0x401c1e)
};


// A global pan texture of the renderer (clientde_impl.cpp has the
// same structure). The array of 2 is at g_RenderStruct+0xe0.
struct GlobalPanInfo
{
	SharedTexture	*m_pTexture;		// +0x00
	float			m_xOffset;			// +0x04
	float			m_zOffset;			// +0x08
	float			m_xScale;			// +0x0c
	float			m_zScale;			// +0x10
};
#define NUM_GLOBALPANS			2


// ------------------------------------------------------------------ //
// Definitions.
// ------------------------------------------------------------------ //

// The parts of CClientMgr that clientmgr.h does not name yet.
#define CM_OBJECTMGR(pMgr)			((ObjectMgr*)(pMgr)->m_ObjectMgr)
#define CM_ERRORSTRING(pMgr)		((char*)&(pMgr)->m_Unknown_0x130)
#define CM_ERRORSTRINGLEN			0x12d
#define CM_SURFACEEFFECTS(pMgr)		(*(SurfaceEffect**)&(pMgr)->m_Unknown_0xd28)
#define CM_SURFACESPRITES(pMgr)		(*(SurfaceSprite**)&(pMgr)->m_Unknown_0xd50)
#define CM_OBJECTMAP(pMgr)			(*(ClientRecord**)&(pMgr)->m_Unknown_0xd2c)
#define CM_OBJECTMAPSIZE(pMgr)		((pMgr)->m_Unknown_0xd30)
#define CM_SHAREDTEXTURES(pMgr)		((pMgr)->m_List_0xa50)
#define CM_SHAREDTEXTUREBANK(pMgr)	((pMgr)->m_Bank_0xc94)
#define CM_FRAMERATETRACKER(pMgr)	((CRateTracker*)(pMgr)->m_Render_0xd34)

// The texture of a surface (Surface +0x48).
#define SURF_TEXTURE(pSurface)		(*(SharedTexture**)&(pSurface)->m_Unknown_0x48)

// The texture of the current frame of a sprite tracker (+0x08).
#define TRACKER_CURFRAME(pTracker)	(*(SpriteEntry**)&(pTracker)->m_Unknown_0x0[2])

// The sprite of a poly grid (+0x130). de_objects.h puts the tracker
// at +0x130, but the retail code proves the sprite pointer at +0x130
// and the tracker at +0x134 (Client 0x401ca0, 0x401caa; ClientDE
// SetPolyGridTexture 0x40a232).
#define PG_SPRITE(pGrid)			(*(Sprite**)&(pGrid)->m_SpriteTracker)
#define PG_SPRITETRACKER(pGrid)		((SpriteTracker*)&(pGrid)->m_SpriteTracker.m_Unknown_0x0[1])

// An object with internal dims bigger than this gets a warning.
// Copies a vector (one float at a time).
#define VEC_COPY(dest, src) \
	{\
		(dest).x = (src).x;\
		(dest).y = (src).y;\
		(dest).z = (src).z;\
	}

// Copies a rotation (one float at a time).
#define ROT_COPY(dest, src) \
	{\
		(dest).m_Vec.x = (src).m_Vec.x;\
		(dest).m_Vec.y = (src).m_Vec.y;\
		(dest).m_Vec.z = (src).m_Vec.z;\
		(dest).m_Spin = (src).m_Spin;\
	}

#define MAX_REASONABLE_RADIUS		2000.0f

// The textures that the client manager keeps (+0x1018, +0x101c).
#define CM_NUMEXTRATEXTURES			6

// Forward declarations.
static void cm_UpdateParticleSystems(CClientMgr *pClientMgr);
static void cm_UpdateAnimations(CClientMgr *pClientMgr);
static void cm_ModelStringKeyCallback(LTAnimTracker *pTracker, AnimKeyFrame *pFrame);
static void cm_UpdateSurfaceSprites(CClientMgr *pClientMgr);
static void cm_UpdatePolyGrids(CClientMgr *pClientMgr);
static void cm_UpdateLineSystems(CClientMgr *pClientMgr);
static void _TagWorldBspTextures(WorldBsp *pBsp);

void	cm_MoveObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pNewPos, BOOL bForce);
void	cm_OnModelAnimChange(CClientMgr *pClientMgr, LTObject *pObj);


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// The model that cm_UpdateAnimations updates. The string key callback
// gets only the tracker. Client 0x489d14.
static ModelInstance *g_pCurKeyModel;


// ------------------------------------------------------------------ //
// The update of the client objects.
// ------------------------------------------------------------------ //

// Client 0x401980. The 3.x CClientMgr::UpdateObjects.
void CClientMgr::UpdateObjects()
{
	cm_UpdateSurfaceSprites(this);
	cm_UpdateAnimations(this);
	cm_UpdateParticleSystems(this);
	cm_UpdatePolyGrids(this);
	cm_UpdateLineSystems(this);
}


// Client 0x4019b0. The 3.x CClientMgr::UpdateParticleSystems.
static void cm_UpdateParticleSystems(CClientMgr *pClientMgr)
{
	LTParticleSystem *pSystem;
	int nNewParticles, msFrameTime;
	DLink *pCur, *pListHead;
	DDWORD flags;
	int bChanged;

	msFrameTime = (int)(pClientMgr->m_FrameTime * 1000.0f);
	if (msFrameTime > 0)
	{
		pListHead = &CM_OBJECTMGR(pClientMgr)->m_ObjectLists[OT_PARTICLESYSTEM].m_Head;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			pSystem = (LTParticleSystem*)pCur->m_pData;

			// Set its FLAG_WASDRAWN and do not update it if possible.
			flags = pSystem->m_Flags;
			pSystem->m_Flags &= ~(FLAG_WASDRAWN | FLAG_INTERNAL1);
			if (!(flags & FLAG_UPDATEUNSEEN) && !(flags & FLAG_INTERNAL1) && pSystem->m_nChangedParticles == 0)
				continue;

			pSystem->m_Flags |= FLAG_WASDRAWN;

			if (pSystem->m_pSprite)
			{
				spr_UpdateTracker(&pSystem->m_SpriteTracker, msFrameTime);
				if (TRACKER_CURFRAME(&pSystem->m_SpriteTracker))
					pSystem->m_pCurTexture = TRACKER_CURFRAME(&pSystem->m_SpriteTracker)->m_pTex;
				else
					pSystem->m_pCurTexture = DNULL;
			}

			nNewParticles = pSystem->m_nChangedParticles;

			ps_StartUpdatingPositions(pSystem);
			ps_UpdateParticles(pSystem, pClientMgr->m_FrameTime);
			bChanged = ps_EndUpdatingPositions(pSystem);

			// Move it to get it into the correct node.
			if (nNewParticles > 0 || bChanged)
				cm_MoveObject(pClientMgr, pSystem, &pSystem->m_Pos, TRUE);

			pSystem->m_nChangedParticles = 0;
		}
	}
}


// Client 0x401ac0. The 3.x CClientMgr::UpdateAnimations and the model
// part of CClientMgr::UpdateModels.
static void cm_UpdateAnimations(CClientMgr *pClientMgr)
{
	DLink *pCur, *pListHead;
	LTAnimTracker *pTracker;
	int msFrameTime;

	msFrameTime = (int)(pClientMgr->m_FrameTime * 1000.0f);
	if (msFrameTime > 0)
	{
		// The models.
		pListHead = &CM_OBJECTMGR(pClientMgr)->m_ObjectLists[OT_MODEL].m_Head;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			g_pCurKeyModel = (ModelInstance*)pCur->m_pData;
			pTracker = &g_pCurKeyModel->m_AnimTracker;
			pTracker->m_StringKeyCallback = cm_ModelStringKeyCallback;
			trk_Update(pTracker, msFrameTime);
		}

		// The sprites.
		pListHead = &CM_OBJECTMGR(pClientMgr)->m_ObjectLists[OT_SPRITE].m_Head;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			spr_UpdateTracker(&((SpriteInstance*)pCur->m_pData)->m_SpriteTracker, msFrameTime);
		}
	}
}


// Client 0x401b50. The 3.x ClientStringKeyCallback: gives the string
// keys of a model animation to the client shell.
static void cm_ModelStringKeyCallback(LTAnimTracker *pTracker, AnimKeyFrame *pFrame)
{
	ArgList argList;
	ConParse parse;
	CClientMgr *pClientMgr;

	if (!(g_pCurKeyModel->cd.m_ClientFlags & CF_NOTIFYMODELKEYS))
		return;

	pClientMgr = g_pClientMgr;
	if (!pClientMgr->m_pClientShell)
		return;

	parse.Init(*(char**)((DBYTE*)pFrame + 0x1c));
	argList.argv = parse.m_Args;

	while (parse.Parse())
	{
		if (parse.m_nArgs > 0)
		{
			argList.argc = parse.m_nArgs;
			pClientMgr->m_pClientShell->OnModelKey(pClientMgr->m_pClientShell, (HLOCALOBJ)g_pCurKeyModel, &argList);
		}
	}
}


// Client 0x401bf0. The sprites on the surfaces of the world follow the
// game time (name ours).
static void cm_UpdateSurfaceSprites(CClientMgr *pClientMgr)
{
	SurfaceSprite *pSprite;
	DDWORD msFrameTime;

	if (pClientMgr->m_pCurShell)
	{
		msFrameTime = (DDWORD)(pClientMgr->m_pCurShell->m_FrameTime * 1000.0f);
		if (msFrameTime > 0)
		{
			for (pSprite=CM_SURFACESPRITES(pClientMgr); pSprite; pSprite=pSprite->m_pNext)
			{
				spr_UpdateTracker(&pSprite->m_SpriteTracker, msFrameTime);
				if (TRACKER_CURFRAME(&pSprite->m_SpriteTracker))
					SURF_TEXTURE(pSprite->m_pSurface) = TRACKER_CURFRAME(&pSprite->m_SpriteTracker)->m_pTex;
			}
		}
	}
}


// Client 0x401c50. The 3.x CClientMgr::UpdatePolyGrids.
static void cm_UpdatePolyGrids(CClientMgr *pClientMgr)
{
	DLink *pListHead, *pCur;
	LTPolyGrid *pGrid;
	DDWORD flags, msFrameTime;

	msFrameTime = (DDWORD)(pClientMgr->m_FrameTime * 1000.0f);
	if (msFrameTime)
	{
		pListHead = &CM_OBJECTMGR(pClientMgr)->m_ObjectLists[OT_POLYGRID].m_Head;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			pGrid = (LTPolyGrid*)pCur->m_pData;

			// Set its FLAG_WASDRAWN and do not update it if possible.
			flags = pGrid->m_Flags;
			pGrid->m_Flags &= ~(FLAG_WASDRAWN | FLAG_INTERNAL1);
			if (!(flags & FLAG_UPDATEUNSEEN) && !(flags & FLAG_INTERNAL1))
				continue;

			pGrid->m_Flags |= FLAG_WASDRAWN;

			if (PG_SPRITE(pGrid))
				spr_UpdateTracker(PG_SPRITETRACKER(pGrid), msFrameTime);
		}
	}
}


// Client 0x401cd0. The 3.x CClientMgr::UpdateLineSystems.
static void cm_UpdateLineSystems(CClientMgr *pClientMgr)
{
	DLink *pListHead, *pCur;
	LineSystem *pSystem;

	pListHead = &CM_OBJECTMGR(pClientMgr)->m_ObjectLists[OT_LINESYSTEM].m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pSystem = (LineSystem*)pCur->m_pData;

		// Move it to get it into the correct node.
		if (pSystem->m_bChanged)
			cm_MoveObject(pClientMgr, pSystem, &pSystem->m_Pos, TRUE);

		pSystem->m_bChanged = FALSE;
	}
}


// ------------------------------------------------------------------ //
// Errors and input.
// ------------------------------------------------------------------ //

// Client 0x401d20. Adds a surface effect of the client shell
// (ClientDE::AddSurfaceEffect).
DRESULT cm_AddSurfaceEffect(CClientMgr *pClientMgr, SurfaceEffectDesc *pDesc)
{
	SurfaceEffect *pEffect;

	pEffect = (SurfaceEffect*)dalloc(sizeof(SurfaceEffect) + strlen(pDesc->m_pName));
	if (pEffect)
	{
		pEffect->InitEffect = pDesc->InitEffect;
		pEffect->UpdateEffect = pDesc->UpdateEffect;
		pEffect->TermEffect = pDesc->TermEffect;
		strcpy(pEffect->m_Name, pDesc->m_pName);

		pEffect->m_pNext = CM_SURFACEEFFECTS(pClientMgr);
		CM_SURFACEEFFECTS(pClientMgr) = pEffect;
	}

	return DE_OK;
}


// Client 0x401da0. The 3.x CClientMgr::SetupError: makes the error
// string of the client manager.
void cm_SetupError(CClientMgr *pClientMgr, DRESULT theError, ...)
{
	va_list marker;

	va_start(marker, theError);
	dsi_SetupMessage(CM_ERRORSTRING(pClientMgr), CM_ERRORSTRINGLEN-1, theError, marker);
	va_end(marker);
}


// Client 0x401dd0. The 3.x CClientMgr::ProcessError.
DRESULT c_ProcessError(CClientMgr *pClientMgr, DRESULT theError)
{
	if (theError & ERROR_DISCONNECT)
	{
		// RETAIL BUG: unlike the ERROR_SHUTDOWN case, the client shell
		// gets the code with the ERROR_DISCONNECT bit (3.x removes it).
		if (pClientMgr->m_pClientShell)
			pClientMgr->m_pClientShell->OnEvent(pClientMgr->m_pClientShell, LTEVENT_DISCONNECT, theError);

		if (pClientMgr->m_pCurShell)
		{
			delete pClientMgr->m_pCurShell;
			pClientMgr->m_pCurShell = DNULL;
		}

		dsi_DoErrorMessage(CM_ERRORSTRING(pClientMgr));
		return DE_OK;
	}
	else if (theError & ERROR_SHUTDOWN)
	{
		if (pClientMgr->m_pClientShell)
			pClientMgr->m_pClientShell->OnEvent(pClientMgr->m_pClientShell, LTEVENT_DISCONNECT, theError & ~(ERROR_DISCONNECT | ERROR_SHUTDOWN));

		r_TermRender(pClientMgr, 2);
		dsi_OnClientShutdown(CM_ERRORSTRING(pClientMgr));
		return DE_ERROR;
	}
	else
	{
		return DE_OK;
	}
}


// Client 0x401e70. The 3.x CClientMgr::ForwardMessagesToScript: gives
// the keys of this frame to the client shell.
void CClientMgr::ForwardMessagesToScript()
{
	int i;

	if (m_pClientShell)
	{
		for (i=0; i < dsi_NumKeyDowns(); i++)
			m_pClientShell->OnKeyDown(m_pClientShell, dsi_GetKeyDown(i), dsi_GetKeyDownRep(i));

		for (i=0; i < dsi_NumKeyUps(); i++)
			m_pClientShell->OnKeyUp(m_pClientShell, dsi_GetKeyUp(i));

		dsi_ClearKeyDowns();
		dsi_ClearKeyUps();
	}
}


// Client 0x401f10. The 3.x CClientMgr::ForwardCommandChanges.
void CClientMgr::ForwardCommandChanges(int *pChanges, int nChanges)
{
	int i;

	if (m_pClientShell)
	{
		for (i=0; i < nChanges; i++)
		{
			if (m_Commands[m_iCurInputSlot][pChanges[i]])
				m_pClientShell->OnCommandOn(m_pClientShell, pChanges[i]);
			else
				m_pClientShell->OnCommandOff(m_pClientShell, pChanges[i]);
		}
	}
}


// Client 0x401f70. The 3.x CClientMgr::UpdateFrameRate.
void CClientMgr::UpdateFrameRate()
{
	CRateTracker *pTracker;

	pTracker = CM_FRAMERATETRACKER(this);
	pTracker->m_Total += 1.0f;
	pTracker->Update(m_FrameTime);
}


// ------------------------------------------------------------------ //
// The shared textures.
// ------------------------------------------------------------------ //

// Client 0x401fa0. The 3.x CClientMgr::AddSharedTexture: the shared
// texture of a file, bound to the renderer.
SharedTexture* cm_GetSharedTexture(CClientMgr *pClientMgr, FileRef *pRef)
{
	FileData *pData;
	SharedTexture *pTexture;

	pData = (FileData*)cfm_GetFileIdentifier(pClientMgr->m_hFileMgr, pRef, 3);
	if (pData)
	{
		pTexture = (SharedTexture*)pData->m_pData;
		if (pTexture)
		{
			if (!pTexture->m_pRenderData)
			{
				r_BindTexture(pTexture);
				cm_OnTextureBound(pClientMgr);
			}

			return pTexture;
		}

		// RETAIL BUG: no test for a failed allocation (memset on NULL).
		pTexture = (SharedTexture*)sb_Allocate(&CM_SHAREDTEXTUREBANK(pClientMgr));
		memset(pTexture, 0, sizeof(*pTexture));
		dl_AddHead(&CM_SHAREDTEXTURES(pClientMgr), &pTexture->m_Link, pTexture);
		pTexture->m_pFile = pData;
		pData->m_pData = pTexture;

		r_BindTexture(pTexture);
		cm_OnTextureBound(pClientMgr);
		return pTexture;
	}

	return DNULL;
}


// Client 0x402070. The 3.x CClientMgr::FreeSharedTexture.
void cm_FreeSharedTexture(CClientMgr *pClientMgr, SharedTexture *pTexture)
{
	dl_RemoveAt(&CM_SHAREDTEXTURES(pClientMgr), &pTexture->m_Link);

	if (pTexture->m_pFile)
		pTexture->m_pFile->m_pData = DNULL;

	r_UnbindTexture(pTexture);
	sb_Free(&CM_SHAREDTEXTUREBANK(pClientMgr), pTexture);
}


// Client 0x4020c0. The 3.x CClientMgr::FreeSharedTextures.
void cm_FreeSharedTextures(CClientMgr *pClientMgr)
{
	DLink *pCur, *pNext, *pListHead;

	pListHead = &CM_SHAREDTEXTURES(pClientMgr).m_Head;
	pCur = pListHead->m_pNext;
	while (pCur != pListHead)
	{
		pNext = pCur->m_pNext;
		cm_FreeSharedTexture(pClientMgr, (SharedTexture*)pCur->m_pData);
		pCur = pNext;
	}
}


// Client 0x402100. The 3.x TagTexture.
void TagTexture(SharedTexture *pTexture)
{
	if (pTexture)
		pTexture->m_Flags |= ST_TAGGED;
}


// Client 0x402110. The 3.x _TagSpriteTextures.
void _TagSpriteTextures(Sprite *pSprite)
{
	DDWORD i, j;

	for (i=0; i < pSprite->m_nAnims; i++)
	{
		for (j=0; j < pSprite->m_Anims[i].m_nFrames; j++)
		{
			TagTexture(pSprite->m_Anims[i].m_Frames[j].m_pTex);
		}
	}
}


// Client 0x402160. The 3.x CClientMgr::UntagAllTextures.
void cm_UntagAllTextures(CClientMgr *pClientMgr)
{
	DLink *pListHead, *pCur;
	SharedTexture *pTexture;

	pListHead = &CM_SHAREDTEXTURES(pClientMgr).m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pTexture = (SharedTexture*)pCur->m_pData;
		pTexture->m_Flags &= ~ST_TAGGED;
	}
}


// Client 0x402190. The 3.x CClientMgr::TagUsedTextures.
void cm_TagUsedTextures(CClientMgr *pClientMgr)
{
	DLink *pCur, *pListHead;
	MainWorld *pWorld;
	DDWORD i;
	int j;

	// The textures of the world.
	if (pClientMgr->m_pCurShell && (pWorld = pClientMgr->m_pCurShell->m_pWorld))
	{
		_TagWorldBspTextures(pWorld->m_pWorldBsp);
		for (i=0; i < pWorld->m_nWorldModels; i++)
		{
			_TagWorldBspTextures(*(WorldBsp**)pWorld->m_WorldModels[i]);
		}
	}

	// The skins of the models.
	pListHead = &CM_OBJECTMGR(pClientMgr)->m_ObjectLists[OT_MODEL].m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		TagTexture((SharedTexture*)((ModelInstance*)pCur->m_pData)->m_Unknown_0x128);
	}

	// The sprites.
	pListHead = &pClientMgr->m_Sprites.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		_TagSpriteTextures((Sprite*)pCur->m_pData);
	}

	// The particle systems.
	pListHead = &CM_OBJECTMGR(pClientMgr)->m_ObjectLists[OT_PARTICLESYSTEM].m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		TagTexture(((LTParticleSystem*)pCur->m_pData)->m_pCurTexture);
	}

	// The textures of the client manager.
	TagTexture((SharedTexture*)pClientMgr->m_Unknown_0x1018);
	for (i=0; i < CM_NUMEXTRATEXTURES; i++)
	{
		TagTexture((SharedTexture*)pClientMgr->m_Unknown_0x101c[i]);
	}

	// The textures of the renderer.
	if (g_RenderStruct.m_Data3C)
	{
		TagTexture((SharedTexture*)g_RenderStruct.m_DataDC);
		for (j=0; j < NUM_GLOBALPANS; j++)
		{
			TagTexture(((GlobalPanInfo*)&g_RenderStruct.m_pWorld)[j].m_pTexture);
		}
	}
}


// Client 0x4022c0. The 3.x _TagWorldBspTextures.
static void _TagWorldBspTextures(WorldBsp *pBsp)
{
	DDWORD i;
	Surface *pSurface;

	for (i=0; i < pBsp->m_nSurfaces; i++)
	{
		pSurface = &pBsp->m_Surfaces[i];
		TagTexture(SURF_TEXTURE(pSurface));
	}
}


// Client 0x402300. The 3.x CClientMgr::BindUnboundTextures.
void cm_BindUnboundTextures(CClientMgr *pClientMgr)
{
	DLink *pCur;
	SharedTexture *pTexture;

	for (pCur=CM_SHAREDTEXTURES(pClientMgr).m_Head.m_pNext; pCur != &CM_SHAREDTEXTURES(pClientMgr).m_Head; pCur=pCur->m_pNext)
	{
		pTexture = (SharedTexture*)pCur->m_pData;

		if (!pTexture->m_pRenderData)
		{
			r_BindTexture(pTexture);
			cm_OnTextureBound(pClientMgr);
		}
	}
}


// Client 0x402340. The 3.x CClientMgr::FreeUnusedSharedTextures.
void cm_FreeUnusedSharedTextures(CClientMgr *pClientMgr)
{
	DLink *pCur, *pNext, *pListHead;
	SharedTexture *pTexture;

	// Get rid of the textures that are not tagged.
	pListHead = &CM_SHAREDTEXTURES(pClientMgr).m_Head;
	pCur = pListHead->m_pNext;
	while (pCur != pListHead)
	{
		pNext = pCur->m_pNext;

		pTexture = (SharedTexture*)pCur->m_pData;
		if (!(pTexture->m_Flags & ST_TAGGED))
			cm_FreeSharedTexture(pClientMgr, pTexture);

		pCur = pNext;
	}
}


// ------------------------------------------------------------------ //
// The object map.
// ------------------------------------------------------------------ //

// Client 0x402380. The 3.x CClientMgr::AddToObjectMap: makes the map
// big enough for the ID.
void cm_AddToObjectMap(CClientMgr *pClientMgr, D_WORD id)
{
	ClientRecord *pNewMap;
	DDWORD newSize;

	if (CM_OBJECTMAPSIZE(pClientMgr) <= id)
	{
		newSize = id + 100;
		pNewMap = (ClientRecord*)dalloc(sizeof(ClientRecord) * newSize);
		memset(pNewMap, 0, sizeof(ClientRecord) * newSize);

		memcpy(pNewMap, CM_OBJECTMAP(pClientMgr), sizeof(ClientRecord) * CM_OBJECTMAPSIZE(pClientMgr));
		dfree(CM_OBJECTMAP(pClientMgr));
		CM_OBJECTMAP(pClientMgr) = pNewMap;
		CM_OBJECTMAPSIZE(pClientMgr) = newSize;
	}
}


// Client 0x402410. The 3.x CClientMgr::ClearObjectMapEntry.
void cm_ClearObjectMapEntry(CClientMgr *pClientMgr, D_WORD id)
{
	if (id < CM_OBJECTMAPSIZE(pClientMgr))
	{
		CM_OBJECTMAP(pClientMgr)[id].m_nRecordType = 0;
		CM_OBJECTMAP(pClientMgr)[id].m_pRecordData = DNULL;
	}
}


// Client 0x402440. The 3.x CClientMgr::FindObject.
LTObject* cm_FindObject(CClientMgr *pClientMgr, D_WORD id)
{
	if (id < CM_OBJECTMAPSIZE(pClientMgr) && CM_OBJECTMAP(pClientMgr)[id].m_nRecordType == RECORDTYPE_LTOBJECT)
		return (LTObject*)CM_OBJECTMAP(pClientMgr)[id].m_pRecordData;

	return DNULL;
}


// Client 0x402470. The 3.x CClientMgr::FindRecord.
ClientRecord* cm_FindRecord(CClientMgr *pClientMgr, D_WORD id)
{
	if (id < CM_OBJECTMAPSIZE(pClientMgr))
		return &CM_OBJECTMAP(pClientMgr)[id];

	return DNULL;
}


// ------------------------------------------------------------------ //
// The moves of the client objects.
// ------------------------------------------------------------------ //

// Client 0x4024a0. The 3.x CClientMgr::ScaleObject.
void cm_ScaleObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pNewScale)
{
	int bDifferent;
	MainWorld *pWorld;
	DVector *pCenter;
	float radius;

	bDifferent = !(pNewScale->x == pObj->m_Scale.x && pNewScale->y == pObj->m_Scale.y && pNewScale->z == pObj->m_Scale.z);

	pObj->m_Scale = *pNewScale;

	if (pClientMgr->m_pCurShell && (pWorld = pClientMgr->m_pCurShell->m_pWorld))
	{
		radius = g_ObjectTypeFns[pObj->m_ObjectType].m_GetRadiusFn(pObj);
		pCenter = g_ObjectTypeFns[pObj->m_ObjectType].m_GetCenterFn(pObj);
		obj_LinkIntoWorld(pWorld->m_pWorldBsp, pObj, pCenter, radius);
	}

	// Set the dims again if it is a model.
	if (bDifferent && pObj->m_ObjectType == OT_MODEL)
		cm_OnModelAnimChange(pClientMgr, pObj);
}


// Client 0x402550. Prints a warning for an object that is too big.
static void obj_WarnLargeDims(LTObject *pObj, float radius)
{
	if (g_DebugLevel >= 1)
	{
		if (pObj->m_ObjectType == OT_MODEL && ((ModelInstance*)pObj)->m_AnimTracker.m_pModel)
		{
			dsi_PrintToConsole("Model %s has suspiciously large internal dims (%f).",
				*(char**)((DBYTE*)((ModelInstance*)pObj)->m_AnimTracker.m_pModel + 0xc), radius);
		}
		else
		{
			dsi_PrintToConsole("An object (type %d) has suspiciously large internal dims (%f).",
				pObj->m_ObjectType, radius);
		}
	}
}


// Client 0x4025b0. The 3.x CClientMgr::RelocateObject.
void cm_RelinkLight(CClientMgr *pClientMgr, LTObject *pObj)
{
	cm_MoveObject(pClientMgr, pObj, &pObj->m_Pos, TRUE);
}


// Client 0x4025d0. The 3.x CClientMgr::UpdateModelDims: sets the dims
// of a model from its animation.
void cm_OnModelAnimChange(CClientMgr *pClientMgr, LTObject *pObj)
{
	ModelInstance *pInstance;
	MainWorld *pWorld;
	MoveState moveState;
	DVector theDims;
	void *pAnim;

	pInstance = (ModelInstance*)pObj;

	if (pInstance->cd.m_ClientFlags & CF_DONTSETDIMS)
		return;

	pAnim = pInstance->m_AnimTracker.m_Cur.m_pAnim;
	if (pAnim && pClientMgr->m_pCurShell && (pWorld = pClientMgr->m_pCurShell->m_pWorld))
	{
		moveState.Setup(pWorld->m_pWorldBsp, (MoveAbstract*)pClientMgr->m_MoveAbstract, pObj, pObj->m_BPriority);

		theDims = *(DVector*)((DBYTE*)pAnim + 8);
		theDims.x *= pObj->m_Scale.x;
		theDims.y *= pObj->m_Scale.y;
		theDims.z *= pObj->m_Scale.z;

		ChangeObjectDimensions(&moveState, &theDims, FALSE, TRUE);
	}
}


// Client 0x402690. The 3.x CClientMgr::MoveObject.
void cm_MoveObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pNewPos, BOOL bForce)
{
	MainWorld *pWorld;
	float radius;
	DVector vDiff, *pCenter;

	if (!bForce)
	{
		vDiff.x = pObj->m_Pos.x - pNewPos->x;
		vDiff.y = pObj->m_Pos.y - pNewPos->y;
		vDiff.z = pObj->m_Pos.z - pNewPos->z;
		if (vDiff.MagSqr() < 0.001f)
			return;
	}

	VEC_COPY(pObj->m_Pos, *pNewPos);
	pObj->m_MinBox = pObj->m_Pos - pObj->m_Dims;
	pObj->m_MaxBox = pObj->m_Pos + pObj->m_Dims;

	if (pClientMgr->m_pCurShell && (pWorld = pClientMgr->m_pCurShell->m_pWorld))
	{
		// Do special stuff if it is a world model.
		if ((pObj->m_ObjectType == OT_WORLDMODEL || pObj->m_ObjectType == OT_CONTAINER) &&
			((WorldModelInstance*)pObj)->m_pWorldData)
		{
			obj_RetransformWorldModel(pObj);
		}

		radius = pObj->m_Radius = g_ObjectTypeFns[pObj->m_ObjectType].m_GetRadiusFn(pObj);
		if (radius > MAX_REASONABLE_RADIUS)
			obj_WarnLargeDims(pObj, radius);

		pCenter = g_ObjectTypeFns[pObj->m_ObjectType].m_GetCenterFn(pObj);
		obj_LinkIntoWorld(pWorld->m_pWorldBsp, pObj, pCenter, pObj->m_Radius);
	}
}


// Client 0x402830. The 3.x CClientMgr::RotateObject.
void cm_RotateObject(CClientMgr *pClientMgr, LTObject *pObj, DRotation *pNewRot)
{
	ROT_COPY(pObj->m_Rotation, *pNewRot);

	if (!pClientMgr->m_pCurShell || !pClientMgr->m_pCurShell->m_pWorld)
		return;

	// Do special stuff if it is a world model.
	if ((pObj->m_ObjectType == OT_WORLDMODEL || pObj->m_ObjectType == OT_CONTAINER) &&
		((WorldModelInstance*)pObj)->m_pWorldData)
	{
		obj_SetupWorldModelTransform((WorldModelInstance*)pObj);
	}
}


// Client 0x402890. The 3.x CClientMgr::MoveAndRotateObject.
void cm_MoveAndRotateObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pNewPos, DRotation *pNewRot)
{
	MainWorld *pWorld;
	DVector *pCenter;
	float radius;

	VEC_COPY(pObj->m_Pos, *pNewPos);
	ROT_COPY(pObj->m_Rotation, *pNewRot);

	if (pClientMgr->m_pCurShell && (pWorld = pClientMgr->m_pCurShell->m_pWorld))
	{
		// Do special stuff if it is a world model.
		if ((pObj->m_ObjectType == OT_WORLDMODEL || pObj->m_ObjectType == OT_CONTAINER) &&
			((WorldModelInstance*)pObj)->m_pWorldData)
		{
			obj_SetupWorldModelTransform((WorldModelInstance*)pObj);
		}

		pCenter = g_ObjectTypeFns[pObj->m_ObjectType].m_GetCenterFn(pObj);
		pObj->m_Radius = radius = g_ObjectTypeFns[pObj->m_ObjectType].m_GetRadiusFn(pObj);
		obj_LinkIntoWorld(pWorld->m_pWorldBsp, pObj, pCenter, radius);
	}
}


// Client 0x402940. WinMain calls it with the instance (client.cpp,
// Client 0x403ddc). It only returns TRUE: the linker gives the same
// code to other functions that return 1 (s_client.cpp and servermgr.cpp
// take its address). The real name is not known (the name is from
// client.cpp).
int cl_InitInstance(HINSTANCE hInstance)
{
	return TRUE;
}
