// drawobjects.cpp -- the object queues and the object module table.
//
// d3d.ren 0x10020a00 .. 0x10020d10: 7 functions, 784 bytes.
//
// The object queues and the object module table (.data 0x100419a0, 11 x 5
// functions by object type): the model queue 0x10020a00, 0x10020bd0,
// 0x10020c10, 0x10020cb0, 0x10020cd0.
//
// Evidence: The functions that index the module table. d3d-vtables.csv
// calls 0x10041a24 a vtable: it is this table.
//
// Related source: PH drawobjects.cpp
//
// Functions (retail address, size, name):
//   0x10020a00   160  d3d_ProcessModel (module table type 1)
//   0x10020aa0   192  d3d_DrawOpaqueModels
//   0x10020b60   112  d3d_DrawTranslucentModels
//   0x10020bd0    64  d3d_TermObjectModules
//   0x10020c10   160  d3d_DrawObjects
//   0x10020cb0    32  d3d_ObjectsPreFrame
//   0x10020cd0    64  d3d_InitObjectModules

//
// Compiler flags: /Ot (per-file flags in d3d.dsp). The status of
// each function is in its ROUTINE comment (NEAR), or it is identical.

// Includes...

#include "d3d_state.h"


// Defined in other files (to headers at integration)

// The engine types (src/engine/inc/de_objects.h), as d3d.ren uses them.
// DLink, dl_TieOff and dl_Insert are in the SDK's dlink.h.

struct LTObject
{
	BYTE		m_Pad00[0x33];
	BYTE		m_ColorA;			// +0x33
	BYTE		m_Pad34[0x128 - 0x34];
};

struct ModelInstance : public LTObject
{
	BYTE		m_Pad128[0x140 - 0x128];
	void		*m_pModel;			// +0x140 (m_AnimTracker.m_pModel)
};

// StdLith struct_bank.h.
typedef struct StructLink_t
{
	struct StructLink_t *m_pSLNext;
} StructLink;

typedef struct StructBank_t
{
	unsigned long	m_StructSize;
	unsigned long	m_AlignedStructSize;
	unsigned long	m_CacheSize;
	unsigned long	m_nPages;
	unsigned long	m_nTotalObjects;
	void			*m_PageHead;
	StructLink		*m_FreeListHead;
} StructBank;

int sb_AllocateNewStructPage(StructBank *pBank, unsigned long nAllocations);	// 0x100339b0 (StdLith)

inline void* sb_Allocate(StructBank *pBank)
{
	StructLink *pRet;

	pRet = pBank->m_FreeListHead;
	if(!pRet)
	{
		sb_AllocateNewStructPage(pBank, pBank->m_CacheSize);
		pRet = pBank->m_FreeListHead;
		if(!pRet)
			return 0;
	}

	pBank->m_FreeListHead = pRet->m_pSLNext;
	return pRet;
}

inline void sb_Free(StructBank *pBank, void *pObj)
{
	((StructLink*)pObj)->m_pSLNext = pBank->m_FreeListHead;
	pBank->m_FreeListHead = (StructLink*)pObj;
}

// A link of an object queue (0x10 bytes, from g_ObjectLinkBank).
struct ObjectLink
{
	DLink		m_Link;
	LTObject	*m_pObject;
};

extern long			g_CV_DrawModels;			// 0x10041180 (common_stuff.cpp)
extern StructBank	g_ObjectLinkBank;			// 0x10045a98 (common_init.cpp (?))
extern DLink		g_TranslucentModels;		// 0x100453a4 (drawmodel.cpp)
extern DLink		g_OpaqueModels;				// 0x100453b0 (drawmodel.cpp)

struct ModelInstance;
void	d3d_DrawModel(ModelInstance *pInstance);	// 0x1000c260 (drawmodel.cpp)
void	d3d_InitModels();						// 0x1000c7c0 (drawmodel.cpp)
void	d3d_TermModels();						// 0x1000c6c0 (drawmodel.cpp)
void	d3d_InitModelLightDirs();				// 0x1000c3f0 (drawmodel.cpp: the model PreFrame)
void	d3d_WorldModelPreFrame();				// 0x10027690 (drawworldmodel.cpp)
void	d3d_ProcessWorldModel(LTObject *pObject);	// 0x100276c0 (drawworldmodel.cpp)
void	d3d_SpritePreFrame();					// 0x10025e70 (drawsprite.cpp)
void	d3d_ProcessSprite(LTObject *pObject);	// 0x10025ea0 (drawsprite.cpp)
void	d3d_ProcessLight(LTObject *pObject);	// 0x1001ac60 (drawlight.cpp)
void	d3d_ParticlePreFrame();					// 0x10021860 (drawparticles.cpp)
void	d3d_ProcessParticles(LTObject *pObject);	// 0x100218e0 (drawparticles.cpp)
void	d3d_PolyGridModuleInit();				// 0x10023c30 (drawpolygrid.cpp)
void	d3d_PolyGridModuleTerm();				// 0x10023bf0 (drawpolygrid.cpp)
void	d3d_PolyGridPreFrame();					// 0x10021c30 (drawpolygrid.cpp)
void	d3d_ProcessPolyGrid(LTObject *pObject);	// 0x10021c60 (drawpolygrid.cpp)
void	d3d_LineSystemPreFrame();				// 0x1001b2b0 (drawlinesystem.cpp)
void	d3d_ProcessLineSystem(LTObject *pObject);	// 0x1001b2c0 (drawlinesystem.cpp)

void	d3d_DrawWorldModels();					// 0x10028f40 (drawworldmodel.cpp)
void	d3d_DrawPolyGrids();					// 0x10021cf0 (drawpolygrid.cpp)
void	d3d_SetTranslucentStates();				// 0x100107a0 (d3d_common.cpp) (?)
void	d3d_DrawParticleSystems();				// 0x10021a30 (drawparticles.cpp)
void	d3d_DrawTranslucentPolyGrids();			// 0x10023b90 (drawpolygrid.cpp)
void	d3d_DrawLineSystems();					// 0x1001b330 (drawlinesystem.cpp)
void	d3d_DrawTranslucentWorldModels();		// 0x10029e30 (drawworldmodel.cpp)
void	d3d_DrawSprites();						// 0x10025f30 (drawsprite.cpp)
void	d3d_UnsetTranslucentStates(int bZWrite);	// 0x10010830 (d3d_common.cpp) (?)


// Defines...

#define NUM_OBJECTTYPES		10


// Structures...

struct ObjectHandler
{
	// One-time module init and term.
	void		(*m_ModuleInit)();
	void		(*m_ModuleTerm)();
	DWORD		m_bModuleInitted;

	// This is called before each frame.
	void		(*m_PreFrameFn)();

	// This is called as objects are tagged visible.
	void		(*m_ProcessObjectFn)(LTObject *pObject);
};


// Globals...

void d3d_ProcessModel(LTObject *pObject);

// 0x100419a0: one entry for each object type (10; retail has no more:
// g_SpriteFrontOrder starts at 0x10041a70).
ObjectHandler g_ObjectHandlers[NUM_OBJECTTYPES] =
{
	// OT_NORMAL
	NULL, NULL, 0, NULL, NULL,
	// OT_MODEL
	d3d_InitModels, d3d_TermModels, 0, d3d_InitModelLightDirs, d3d_ProcessModel,
	// OT_WORLDMODEL
	NULL, NULL, 0, d3d_WorldModelPreFrame, d3d_ProcessWorldModel,
	// OT_SPRITE
	NULL, NULL, 0, d3d_SpritePreFrame, d3d_ProcessSprite,
	// OT_LIGHT
	NULL, NULL, 0, NULL, d3d_ProcessLight,
	// OT_CAMERA
	NULL, NULL, 0, NULL, NULL,
	// OT_PARTICLESYSTEM
	NULL, NULL, 0, d3d_ParticlePreFrame, d3d_ProcessParticles,
	// OT_POLYGRID
	d3d_PolyGridModuleInit, d3d_PolyGridModuleTerm, 0, d3d_PolyGridPreFrame, d3d_ProcessPolyGrid,
	// OT_LINESYSTEM
	NULL, NULL, 0, d3d_LineSystemPreFrame, d3d_ProcessLineSystem,
	// OT_CONTAINER
	NULL, NULL, 0, NULL, d3d_ProcessWorldModel
};


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProcessModel   [0x10020a00]
//
//	PURPOSE:	Puts a visible model in one of the two model queues.
// ----------------------------------------------------------------------- //

void d3d_ProcessModel(LTObject *pObject)
{
	DLink *pList;
	ObjectLink *pLink;

	if(g_CV_DrawModels && ((ModelInstance*)pObject)->m_pModel)
	{
		if(pObject->m_ColorA == 255)
			pList = &g_OpaqueModels;
		else
			pList = &g_TranslucentModels;

		pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
		pLink->m_pObject = pObject;
		pLink->m_Link.m_pData = pLink;
		dl_Insert(pList, &pLink->m_Link);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawOpaqueModels   [0x10020aa0]
// ----------------------------------------------------------------------- //

void d3d_DrawOpaqueModels()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;

	if(g_OpaqueModels.m_pNext == &g_OpaqueModels)
		return;

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA);

	pCur = g_OpaqueModels.m_pNext;
	while(pCur != &g_OpaqueModels)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		d3d_DrawModel((ModelInstance*)pLink->m_pObject);
		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(&g_OpaqueModels);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawTranslucentModels   [0x10020b60]
// ----------------------------------------------------------------------- //

void d3d_DrawTranslucentModels()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;

	if(g_TranslucentModels.m_pNext == &g_TranslucentModels)
		return;

	pCur = g_TranslucentModels.m_pNext;
	while(pCur != &g_TranslucentModels)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		d3d_DrawModel((ModelInstance*)pLink->m_pObject);
		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(&g_TranslucentModels);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TermObjectModules   [0x10020bd0]
// ----------------------------------------------------------------------- //

void d3d_TermObjectModules()
{
	unsigned long i;

	for(i=0; i < NUM_OBJECTTYPES; i++)
	{
		if(g_ObjectHandlers[i].m_ModuleTerm && g_ObjectHandlers[i].m_bModuleInitted)
		{
			g_ObjectHandlers[i].m_ModuleTerm();
		}

		g_ObjectHandlers[i].m_bModuleInitted = 0;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawObjects   [0x10020c10]
//
//	PURPOSE:	Draws the queued objects. The engine function at
//				RenderStruct 0x30 is called between the object types.
// ----------------------------------------------------------------------- //

void d3d_DrawObjects()
{
	g_pStruct->Unused30();
	d3d_DrawOpaqueModels();

	g_pStruct->Unused30();
	d3d_DrawWorldModels();

	g_pStruct->Unused30();
	d3d_DrawPolyGrids();

	g_pStruct->Unused30();
	d3d_SetTranslucentStates();
	d3d_DrawTranslucentModels();

	g_pStruct->Unused30();
	d3d_DrawParticleSystems();

	g_pStruct->Unused30();
	d3d_DrawTranslucentPolyGrids();

	g_pStruct->Unused30();
	d3d_DrawLineSystems();

	g_pStruct->Unused30();
	d3d_DrawTranslucentWorldModels();

	g_pStruct->Unused30();
	d3d_DrawSprites();

	d3d_UnsetTranslucentStates(1);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ObjectsPreFrame   [0x10020cb0]
// ----------------------------------------------------------------------- //

void d3d_ObjectsPreFrame()
{
	int i;

	for(i=0; i < NUM_OBJECTTYPES; i++)
	{
		if(g_ObjectHandlers[i].m_PreFrameFn)
			g_ObjectHandlers[i].m_PreFrameFn();
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitObjectModules   [0x10020cd0]
// ----------------------------------------------------------------------- //

void d3d_InitObjectModules()
{
	unsigned long i;

	for(i=0; i < NUM_OBJECTTYPES; i++)
	{
		if(g_ObjectHandlers[i].m_ModuleInit)
			g_ObjectHandlers[i].m_ModuleInit();

		g_ObjectHandlers[i].m_bModuleInitted = 1;
	}
}
