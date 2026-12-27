// drawworldmodel.cpp -- world models (the BSP objects that move).
//
// d3d.ren 0x10027640 .. 0x10029e50: 7 functions, 10256 bytes.
//
// The world models: the module table types 2 and 9 (0x10027690,
// 0x100276c0) put each visible world model in one of two lists. The
// opaque list is drawn with the lightmap polygon drawers of d3d_draw
// (0x10028f40). The translucent list is drawn with gouraud polygons, lit
// by the dynamic lights, clipped and projected here (0x10027770,
// 0x100282f0).
//
// Evidence: The module table; .bss 0x100477b0 .. 0x100477c8 (the two
// lists) is used only here. 0x10027770 and 0x100282f0 have only a
// register entry (static functions under /Qip).
//
// Flags: this file needs "/Qip /O2" (not the /O1 of the .dsp). /O1 gives
// an ebp frame to the loops with double spills, calls _sqrt (retail has
// an inline fsqrt) and copies a DMatrix with "rep movs" (retail copies it
// with mov pairs). Without /Qip, 0x10027770 and 0x100282f0 get no
// register entry.
//
// Related source: PH drawworldmodel.cpp
//
// Functions (retail address, size, name):
//   0x10027640    80  d3d_GetPolyVertices
//   0x10027690    48  d3d_WorldModelPreFrame (module table type 2)
//   0x100276c0   176  d3d_ProcessWorldModel (module table types 2 and 9)
//   0x10027770  2944  d3d_DrawTranslucentWMList (static, register entry)
//   0x100282f0  3152  d3d_DrawGouraudWMTree (static, register entry)
//   0x10028f40  3824  d3d_DrawWorldModels (the csv row 0x10029bcc is a
//                     label in it)
//   0x10029e30    32  d3d_DrawTranslucentWorldModels


// Includes...

#include <math.h>
#include "d3d_state.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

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


// The engine's world (src/engine/inc/de_world.h), as d3d.ren uses it.

struct Vertex
{
	DVector			m_Vec;				// +0x00
	DWORD			m_Unknown0C;		// +0x0c
};

struct SPolyVertex
{
	Vertex			*m_Vertex;			// +0x00
	float			m_U;				// +0x04
	float			m_V;				// +0x08
	BYTE			m_Pad0C[8];			// +0x0c
	BYTE			m_ColorB;			// +0x14
	BYTE			m_ColorG;			// +0x15
	BYTE			m_ColorR;			// +0x16
	BYTE			m_ColorA;			// +0x17
};

struct Surface
{
	BYTE			m_Pad00[0x48];
	void			*m_pTexture;		// +0x48 (the engine's SharedTexture)
	DPlane			*m_pPlane;			// +0x4c
	DWORD			m_Flags;			// +0x50
};

// A dynamic light that touches a polygon (a singly linked list).
struct LightLink
{
	LightLink		*m_pNext;			// +0x00
	struct LTObject	*m_pLight;			// +0x04
};

struct WorldPoly
{
	BYTE			m_Pad00[0x10];
	Surface			*m_pSurface;		// +0x10
	BYTE			m_Pad14[0x18 - 0x14];
	LightLink		*m_pLights;			// +0x18
	BYTE			m_Pad1C[0x40 - 0x1c];
	WORD			m_nVertices;		// +0x40
	WORD			m_nExtraVertices;	// +0x42 (the T-junction fixed vertices)
	SPolyVertex		m_Vertices[1];		// +0x44
};

struct Node
{
	DWORD			m_Flags;			// +0x00 (NF_IN, NF_OUT)
	WorldPoly		*m_pPoly;			// +0x04
	DPlane			*m_pPlane;			// +0x08
	BYTE			m_Pad0C[0x2c - 0x0c];
	Node			*m_Sides[2];		// +0x2c
};

struct WorldBsp
{
	BYTE			m_Pad00[0x44];
	Node			*m_RootNode;		// +0x44
	BYTE			m_Pad48[0x4c - 0x48];
	WorldPoly		**m_Polies;			// +0x4c
	DWORD			m_nPolies;			// +0x50
};

struct WorldData
{
	WorldBsp		*m_pOriginalBsp;	// +0x00
	WorldBsp		*m_pWorldBsp;		// +0x04
};

// An object of the engine (de_objects.h), as this file uses it.
struct LTObject
{
	BYTE			m_Pad00[0x30];
	BYTE			m_ColorR;			// +0x30
	BYTE			m_ColorG;			// +0x31
	BYTE			m_ColorB;			// +0x32
	BYTE			m_ColorA;			// +0x33
	BYTE			m_Pad34[0x38 - 0x34];
	DVector			m_Pos;				// +0x38
	BYTE			m_Pad44[0x128 - 0x44];
	float			m_LightRadius;		// +0x128 (DynamicLight)
};

struct WorldModelInstance
{
	BYTE			m_Pad00[0x128];
	WorldData		*m_pWorldData;		// +0x128
	DMatrix			m_Transform;		// +0x12c
	DMatrix			m_BackTransform;	// +0x16c
};

// A link of an object queue (0x10 bytes, from g_ObjectLinkBank).
struct ObjectLink
{
	DLink			m_Link;
	LTObject		*m_pObject;
};

// The engine's SharedTexture, as this file uses it.
struct SharedTexture
{
	BYTE			m_Pad00[0x08];
	RTexture		*m_pRenderData;		// +0x08
};

// The view state (common_draw.cpp, 0x3c0 bytes).
struct ViewParams
{
	BYTE			m_Pad000[0x88];
	float			m_NearZ;			// +0x88
	BYTE			m_Pad08C[0x90 - 0x8c];
	float			m_FarZ;				// +0x90
	BYTE			m_Pad094[0x11c - 0x94];
	DMatrix			m_mView;			// +0x11c (0x10045638)
	DMatrix			m_mProjection;		// +0x15c (0x10045678)
	BYTE			m_Pad19C[0x1dc - 0x19c];
	DMatrix			m_FullTransform;	// +0x1dc (0x100456f8)
	float			m_ProjXScale;		// +0x21c (0x10045738)
	float			m_ProjXAdd;			// +0x220
	float			m_ProjYScale;		// +0x224
	float			m_ProjYAdd;			// +0x228
	float			m_ProjZScale;		// +0x22c
	float			m_ProjZAdd;			// +0x230
	BYTE			m_Pad234[0x3b4 - 0x234];
	DVector			m_Pos;				// +0x3b4 (0x100458d0)
	BYTE			m_Pad3C0[0x3c0 - 0x3c0];
};

typedef void (*DrawPolyFn)(WorldPoly *pPoly);

extern StructBank	g_ObjectLinkBank;		// 0x10045a98 (common_init.cpp (?))
extern BYTE			g_LightTableR[256];		// 0x10045cb0 (d3d_draw.cpp)
extern BYTE			g_LightTableG[256];		// 0x10045db0 (d3d_draw.cpp)
extern BYTE			g_LightTableB[256];		// 0x10045eb0 (d3d_draw.cpp)
extern DrawPolyFn	g_pfnDrawGouraudPoly;	// 0x10045c9c (d3d_draw.cpp)
extern DrawPolyFn	g_pfnDrawDeferredPoly;	// 0x10045ca0 (d3d_draw.cpp)
extern DrawPolyFn	g_pfnDrawLightmapPoly;	// 0x10045ca4 (d3d_draw.cpp) (surface flag 0x80)
extern DrawPolyFn	g_pfnDrawTexturedPoly;	// 0x10045ca8 (d3d_draw.cpp) (surface flag 0x8000)

// d3d_SetDrawMode (0x100119c0) and d3d_DrawWorldPolies (0x10011a40) are in d3d_state.h.
void	d3d_DrawPolyFlat(WorldPoly *pPoly);	// 0x10010e20 (d3d_draw.cpp)

#ifdef BLOOD2

// Blood II: the clippers are inline functions.
#include "clipvert.h"
#include "clippoly.h"

int		d3d_SetTextureStage(SharedTexture *pTexture, DWORD iStage);		// 0x1000ae40 (texstage.cpp)
void	d3d_TransformToView(struct TLVec *pVec, ViewParams *pParams);	// 0x1003b010
void	d3d_ProjectTLVert(struct TLVertex *pVert, ViewParams *pParams);	// 0x1000aaf0 (drawlinesystem.cpp)

#else

// The six clippers (drawmodel_tri.cpp). The first argument is not used.
int		ClipNear(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10005f20
int		ClipLeft(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x100061f0
int		ClipTop(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100064c0
int		ClipRight(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006780
int		ClipBottom(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006a40
int		ClipFar(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006d10

#endif


// Defines...

#define NF_IN				1
#define NF_OUT				2

#define SURF_INVISIBLE		4
#define SURF_TRANSLUCENT	8

#define CLIP_NEAR			1
#define CLIP_FAR			2
#define CLIP_LEFT			4
#define CLIP_TOP			8
#define CLIP_RIGHT			0x10
#define CLIP_BOTTOM			0x20
#define CLIP_ALL			0x3f

#define NODESTACK_SIZE		1000
#ifdef LITHTECH_MODERN
#define MAX_WMPOLY_VERTS	CLIP_MAXVERTS
#else
#define MAX_WMPOLY_VERTS	40
#endif


// Globals... (static: .bss is in the order of definition)

static DLink	g_WorldModels;					// 0x100477b0
static DLink	g_TranslucentWorldModels;		// 0x100477bc


// Functions...

static void d3d_DrawGouraudWMTree(Node *pRoot, DWORD clipFlags);


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetPolyVertices   [0x10027640]
//
//	PURPOSE:	Gives the vertices of a polygon to draw: the T-junction
//				fixed vertices when FixTJunc is set.
// ----------------------------------------------------------------------- //

void d3d_GetPolyVertices(WorldPoly *pPoly, SPolyVertex **ppVerts, DWORD *pnVerts)
{
	if (g_CV_FixTJunc)
	{
		*ppVerts = &pPoly->m_Vertices[pPoly->m_nVertices];
		*pnVerts = pPoly->m_nExtraVertices;
	}
	else
	{
		*ppVerts = pPoly->m_Vertices;
		*pnVerts = pPoly->m_nVertices;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_WorldModelPreFrame   [0x10027690]
// ----------------------------------------------------------------------- //

void d3d_WorldModelPreFrame()
{
	dl_TieOff(&g_WorldModels);
	dl_TieOff(&g_TranslucentWorldModels);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProcessWorldModel   [0x100276c0]
//
//	PURPOSE:	Puts a visible world model in one of the two lists. The
//				surface of the first polygon tells if it is translucent.
// ----------------------------------------------------------------------- //

void d3d_ProcessWorldModel(LTObject *pObject)
{
	WorldBsp *pBsp;
	ObjectLink *pLink;

	pBsp = ((WorldModelInstance*)pObject)->m_pWorldData->m_pOriginalBsp;
	if (pBsp->m_nPolies)
	{
		pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
		pLink->m_pObject = pObject;
		pLink->m_Link.m_pData = pLink;

		if (pBsp->m_Polies[0]->m_pSurface->m_Flags & SURF_TRANSLUCENT)
			dl_Insert(&g_TranslucentWorldModels, &pLink->m_Link);
		else
			dl_Insert(&g_WorldModels, &pLink->m_Link);
	}
}


#ifdef BLOOD2

void d3d_UnsetTexture();	// 0x10016700

// Transforms, clips and projects a polygon. FALSE when nothing is left.
// (Inline, as in drawsprite.cpp.)
inline BOOL d3d_XFormClip(ClipVert **ppVerts, int *pnVerts, ViewParams *pParams)
{
	ClipVert *pVert;
	int i;

	if(!g_ClipFlags)
	{
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			pVert->m_fRHW = MatVMul_InPlace_H(&pParams->m_FullTransform, &pVert->m_vPos);
			pVert++;
		}
	}
	else
	{
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			d3d_TransformToView((TLVec*)pVert, pParams);
			pVert++;
		}

		if(!ClipPoly(g_ClipFlags, ppVerts, pnVerts))
			return FALSE;

		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			d3d_ProjectTLVert((TLVertex*)pVert, pParams);
			pVert++;
		}
	}

	return TRUE;
}

#else

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TransformClipProject
//
//	PURPOSE:	Transforms the vertices to the view, clips them and
//				projects them to the screen. It gives FALSE when nothing is
//				left. (Inline: 0x100282f0 has the only copy.)
// ----------------------------------------------------------------------- //

inline BOOL d3d_TransformClipProject(D3DTLVERTEX **ppVerts, DWORD *pnVerts, DWORD clipFlags)
{
	D3DTLVERTEX *pOut, *pVerts, *pBuf;
	DWORD i, nVerts, flags;
	float x, y, z, rhw;

	g_ClipFlags = clipFlags;

	// The transform.
	pOut = *ppVerts;
	for (i=*pnVerts; i; i--)
	{
		x = pOut->sx;
		y = pOut->sy;
		z = pOut->sz;
		pOut->sz = g_ViewParams.m_mView.m[2][0]*x + g_ViewParams.m_mView.m[2][1]*y + g_ViewParams.m_mView.m[2][2]*z + g_ViewParams.m_mView.m[2][3];
		pOut->sy = g_ViewParams.m_mView.m[1][0]*x + g_ViewParams.m_mView.m[1][1]*y + g_ViewParams.m_mView.m[1][2]*z + g_ViewParams.m_mView.m[1][3];
		pOut->sx = g_ViewParams.m_mView.m[0][0]*x + g_ViewParams.m_mView.m[0][1]*y + g_ViewParams.m_mView.m[0][2]*z + g_ViewParams.m_mView.m[0][3];
		pOut++;
	}

	// The clip.
	pBuf = (D3DTLVERTEX*)g_pClipScratch;
	pVerts = *ppVerts;
	nVerts = *pnVerts;
	flags = g_ClipFlags;
	if (flags & CLIP_NEAR)
	{
		DWORD unused;
		if (!ClipNear(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pBuf))
			return(FALSE);
	}
	if (flags & CLIP_LEFT)
	{
		DWORD unused;
		if (!ClipLeft(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pBuf))
			return(FALSE);
	}
	if (flags & CLIP_TOP)
	{
		DWORD unused;
		if (!ClipTop(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pBuf))
			return(FALSE);
	}
	if (flags & CLIP_RIGHT)
	{
		DWORD unused;
		if (!ClipRight(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pBuf))
			return(FALSE);
	}
	if (flags & CLIP_BOTTOM)
	{
		DWORD unused;
		if (!ClipBottom(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pBuf))
			return(FALSE);
	}
	if (flags & CLIP_FAR)
	{
		DWORD unused;
		if (!ClipFar(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pBuf))
			return(FALSE);
	}

	*pnVerts = nVerts;
	*ppVerts = pVerts;

	// The projection.
	pOut = *ppVerts;
	for (i=*pnVerts; i; i--)
	{
		rhw = 1.0f / pOut->sz;
		pOut->rhw = rhw;
		pOut->sx = (pOut->sx*g_ViewParams.m_ProjXScale + pOut->sz*g_ViewParams.m_ProjXAdd) * rhw;
		pOut->sy = (pOut->sy*g_ViewParams.m_ProjYScale + pOut->sz*g_ViewParams.m_ProjYAdd) * rhw;
		pOut->sz = (pOut->sz*g_ViewParams.m_ProjZScale + g_ViewParams.m_ProjZAdd) * rhw;
		pOut++;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetPolyTexture
//
//	PURPOSE:	Binds a texture to the current texture stage. It gives
//				FALSE when the texture cannot be loaded. (Inline: 0x100282f0
//				has the only copy.)
// ----------------------------------------------------------------------- //

inline BOOL d3d_SetPolyTexture(SharedTexture *pTexture)
{
	DWORD stage;
	RTexture *pData, *pFirst;

	if (!pTexture)
	{
		if (g_pCurTexture[g_CurTextureStage])
		{
			// RETAIL BUG: this clears stage 0, not g_CurTextureStage.
#ifdef LITHTECH_MODERN
			g_pD3DDevice->SetTexture(g_CurTextureStage, NULL);
#else
			g_pD3DDevice->SetTexture(0, NULL);
#endif
			g_pCurTexture[g_CurTextureStage] = NULL;
		}

		return(TRUE);
	}

	stage = g_CurTextureStage;
	if (pTexture->m_pRenderData)
	{
		for (pData=pTexture->m_pRenderData; pData; pData=pData->m_pNext)
		{
			if (pData->m_Stage == (BYTE)stage)
				break;
		}

		if (pData)
		{
			if (pData == g_pCurTexture[stage])
				return(TRUE);

			goto Bind;
		}
	}

	pFirst = pTexture->m_pRenderData;
	if (!pFirst)
	{
		pData = (RTexture*)d3d_SetTexture(pTexture, stage, 0);
		if (!pData)
			return(FALSE);
	}
	else
	{
		pData = (RTexture*)d3d_SetTexture(pTexture, stage, 1);
		if (!pData)
			return(FALSE);

		pData->m_pNext = pFirst->m_pNext;
		pFirst->m_pNext = pData;
	}

Bind:
	g_pCurTexture[pData->m_Stage] = pData;
	if (pData->m_FrameCode != g_CurFrameCode)
	{
		dl_Remove(&pData->m_Link);
		dl_Insert(g_TextureList.m_pPrev, &pData->m_Link);
		g_pStruct->m_nTrisDrawn += pData->m_MemoryUse;
		pData->m_FrameCode = g_CurFrameCode;
	}

	g_pD3DDevice->SetTexture(pData->m_Stage, pData->m_pD3DTexture);
	g_nTextureBinds++;
	g_TextureScale[pData->m_Stage][0] = pData->m_fInvWidth;
	g_TextureScale[pData->m_Stage][1] = pData->m_fInvHeight;
	return(TRUE);
}

#endif  // BLOOD2


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_RestoreViewTransforms
//
//	PURPOSE:	Gives the view its transforms again after a world model.
// ----------------------------------------------------------------------- //

inline void d3d_RestoreViewTransforms(DMatrix &mView, DMatrix &mFull)
{
	g_ViewParams.m_mView = mView;
	g_ViewParams.m_FullTransform = mFull;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawTranslucentWMList   [0x10027770]
//
//	PURPOSE:	Draws the world models of a list with gouraud polygons,
//				and empties the list.
//
// Blood II (D3D.REN 0x10032d40): identical. The pointer to the view
// parameters (for the save and the MatMuls) and the inline function for
// the restore are necessary: without them the copies use four registers.
// ----------------------------------------------------------------------- //

static void d3d_DrawTranslucentWMList(DLink *pList, BOOL bTranslucent)
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;
	ViewParams *pParams;
	WorldModelInstance *pObj;
	DMatrix mSavedView, mSavedFull;

	pCur = pList->m_pNext;
	while (pCur != pList)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		pObj = (WorldModelInstance*)pLink->m_pObject;

		g_CurObjectAlpha = pLink->m_pObject->m_ColorA;

		pParams = &g_ViewParams;
		mSavedView = pParams->m_mView;
		mSavedFull = pParams->m_FullTransform;
		MatMul(&pParams->m_mView, &mSavedView, &pObj->m_Transform);
		MatMul(&pParams->m_FullTransform, &pParams->m_mProjection, &pParams->m_mView);

		d3d_DrawGouraudWMTree(pObj->m_pWorldData->m_pWorldBsp->m_RootNode, CLIP_ALL);

		d3d_RestoreViewTransforms(mSavedView, mSavedFull);

		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(pList);
}


#ifdef BLOOD2

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_BindWMTexture
//
//	PURPOSE:	Sets the texture of a polygon. FALSE when it cannot be
//				loaded. (Inline.)
// ----------------------------------------------------------------------- //

inline BOOL d3d_BindWMTexture(SharedTexture *pTexture)
{
	if (pTexture)
		return d3d_SetTextureStage(pTexture, g_CurTextureStage);

	d3d_UnsetTexture();
	return TRUE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetWMPolyVertices
//
//	PURPOSE:	The inline copy of d3d_GetPolyVertices.
// ----------------------------------------------------------------------- //

inline void d3d_GetWMPolyVertices(WorldPoly *pPoly, SPolyVertex **ppVerts, DWORD *pnVerts)
{
	if (g_CV_FixTJunc)
	{
		*ppVerts = &pPoly->m_Vertices[pPoly->m_nVertices];
		*pnVerts = pPoly->m_nExtraVertices;
	}
	else
	{
		*ppVerts = pPoly->m_Vertices;
		*pnVerts = pPoly->m_nVertices;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_LightWMPoly
//
//	PURPOSE:	Adds the dynamic lights that touch a polygon to the colors
//				of its vertices. (Inline; as d3d_LightGouraudPoly.)
//
//				RETAIL BUG: the loop uses m_nVertices, not the vertex count of
//				d3d_GetWMPolyVertices. With FixTJunc the two counts are different.
// ----------------------------------------------------------------------- //

inline void d3d_LightWMPoly(WorldPoly *pPoly, ClipVert *pVerts)
{
	ClipVert *pOut;
	DWORD i;
	LightLink *pLightLink;
	LTObject *pLight;
	DPlane *pPlane;
	DVector vLightPos, vDelta;
	float dist, radius, distSqr, scale, oneOverRadius, radiusSqr;
	float fR, fG, fB;
	DWORD r, g, b;
	long newR, newG, newB;

	for (pLightLink=pPoly->m_pLights; pLightLink; pLightLink=pLightLink->m_pNext)
	{
		pLight = pLightLink->m_pLight;
		vLightPos = pLight->m_Pos;
		r = pLight->m_ColorR;
		g = pLight->m_ColorG;
		b = pLight->m_ColorB;
		g_nLightTests++;

		pPlane = pPoly->m_pSurface->m_pPlane;
		dist = vLightPos.x*pPlane->m_Normal.x + vLightPos.y*pPlane->m_Normal.y + vLightPos.z*pPlane->m_Normal.z - pPlane->m_Dist;
		fR = (float)r - (255.0f - (float)r);
		fG = (float)g - (255.0f - (float)g);
		fB = (float)b - (255.0f - (float)b);
		dist = (dist < 0.0f) ? -dist : dist;

		radius = pLight->m_LightRadius;
		if (dist < radius)
		{
			radiusSqr = radius * radius;
			oneOverRadius = 1.0f / radius;

			pOut = pVerts;
#ifdef LITHTECH_MODERN
			for (i=g_CV_FixTJunc ? pPoly->m_nExtraVertices : pPoly->m_nVertices; i > 0; i--)
#else
			for (i=pPoly->m_nVertices; i > 0; i--)
#endif
			{
				vDelta.x = pOut->m_vPos.x - vLightPos.x;
				vDelta.y = pOut->m_vPos.y - vLightPos.y;
				vDelta.z = pOut->m_vPos.z - vLightPos.z;
				distSqr = vDelta.x*vDelta.x + vDelta.y*vDelta.y + vDelta.z*vDelta.z;
				if (distSqr < radiusSqr)
				{
					scale = 1.0f - (float)sqrt(distSqr) * oneOverRadius;
					newR = pOut->m_Color[2] + (long)(fR * scale);
					newG = pOut->m_Color[1] + (long)(fG * scale);
					newB = pOut->m_Color[0] + (long)(fB * scale);

					if (newR > 255) newR = 255; else if (newR < 0) newR = 0;
					if (newG > 255) newG = 255; else if (newG < 0) newG = 0;
					if (newB > 255) newB = 255; else if (newB < 0) newB = 0;

					pOut->m_Color[2] = (BYTE)newR;
					pOut->m_Color[1] = (BYTE)newG;
					pOut->m_Color[0] = (BYTE)newB;
				}

				pOut++;
			}
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawGouraudWMPoly
//
//	PURPOSE:	Draws one gouraud polygon of a world model: the vertex colors,
//				the dynamic lights, the transform, the clip and the projection.
//				(Inline.)
// ----------------------------------------------------------------------- //

inline void d3d_DrawGouraudWMPoly(WorldPoly *pPoly)
{
	ClipVert verts[MAX_WMPOLY_VERTS], *pVerts, *pOut;
	SPolyVertex *pSrc;
	DWORD nVerts, i;
	float u, v;

	pOut = verts;
	d3d_GetWMPolyVertices(pPoly, &pSrc, &nVerts);
#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(nVerts > CLIP_MAXVERTS)
		return;
#endif
	for (i=nVerts; i > 0; i--)
	{
		pOut->m_vPos = pSrc->m_Vertex->m_Vec;
		pOut->m_Color[2] = g_LightTableR[pSrc->m_ColorR];
		pOut->m_Color[1] = g_LightTableG[pSrc->m_ColorG];
		pOut->m_Color[0] = g_LightTableB[pSrc->m_ColorB];
		pOut->m_Color[3] = g_CurObjectAlpha;
		u = pSrc->m_U;
		v = pSrc->m_V;
		pOut->m_fU = u;
		pOut->m_fV = v;
		pOut++;
		pSrc++;
	}

	pVerts = verts;
	d3d_LightWMPoly(pPoly, pVerts);

	g_ClipFlags = CLIP_ALL;
	if (!d3d_XFormClip(&pVerts, (int*)&nVerts, &g_ViewParams))
		return;

	if (!d3d_BindWMTexture((SharedTexture*)pPoly->m_pSurface->m_pTexture))
	{
		d3d_DrawPolyFlat(pPoly);
	}
	else
	{
		pOut = pVerts;
		i = nVerts;
		while (i--)
		{
			v = pOut->m_fV;
			v *= g_TextureScale[0][1];
			u = pOut->m_fU * g_TextureScale[0][0];
			pOut->m_fV = v;
			pOut->m_fU = u;
			pOut++;
		}

		g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
			D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawGouraudWMTree   [D3D.REN 0x100337a0]
//
//	PURPOSE:	Draws the polygons of a world model BSP as gouraud
//				polygons. All callers give CLIP_ALL, and retail has it as
//				a constant.
//
// NEAR: each instruction is the same (6511 bytes). Only the order of the
// arrays and of the local variables in the stack frame is different.
// ----------------------------------------------------------------------- //

static void d3d_DrawGouraudWMTree(Node *pRoot, DWORD clipFlags)
{
	Node *stack[NODESTACK_SIZE], **pStack;
	Node *pNode;
	WorldPoly *pPoly;

	g_ClipFlags = CLIP_ALL;
	pStack = stack;
	pNode = pRoot;

	for (;;)
	{
		while (pNode->m_Flags & (NF_IN|NF_OUT))
		{
			if (pStack == stack)
				return;

			pNode = *--pStack;
		}

		pPoly = pNode->m_pPoly;
		if (pPoly && !(pPoly->m_pSurface->m_Flags & SURF_INVISIBLE))
		{
			d3d_DrawGouraudWMPoly(pPoly);
		}

		if (!(pNode->m_Sides[0]->m_Flags & (NF_IN|NF_OUT)))
			*pStack++ = pNode->m_Sides[0];

		pNode = pNode->m_Sides[1];
	}
}

#else

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawGouraudWMTree   [0x100282f0]
//
//	PURPOSE:	Draws the polygons of a world model BSP as gouraud
//				polygons: the vertex colors, the dynamic lights, the
//				transform, the clip and the projection.
//
// NEAR: 3056 of 3152 bytes. The flow is the same. The register and
// slot allocation differs: retail keeps pPoly, the light position and
// the light colors (as doubles) in stack slots, and its vertex loop
// counts down in ebp. The transform, clip and projection are an inline
// function with pointers to pVerts and nVerts (retail uses esi and edi
// for these pointers).
// ----------------------------------------------------------------------- //

static void d3d_DrawGouraudWMTree(Node *pRoot, DWORD clipFlags)
{
	Node *stack[NODESTACK_SIZE], **pStack;
	Node *pNode;
	WorldPoly *pPoly;
	D3DTLVERTEX verts[MAX_WMPOLY_VERTS], *pVerts, *pOut;
	SPolyVertex *pSrc;
	DWORD nVerts, i;
	LightLink *pLightLink;
	LTObject *pLight;
	DPlane *pPlane;
	float dist, radius, distSqr, scale, oneOverRadius, radiusSqr;
	float lx, ly, lz, dx, dy, dz;
	float fR, fG, fB;
	DWORD r, g, b;
	long newR, newG, newB;

	g_ClipFlags = clipFlags;
	pStack = stack;
	pNode = pRoot;

	for (;;)
	{
		while (pNode->m_Flags & (NF_IN|NF_OUT))
		{
			if (pStack == stack)
				return;

			pNode = *--pStack;
		}

		pPoly = pNode->m_pPoly;
		if (pPoly && !(pPoly->m_pSurface->m_Flags & SURF_INVISIBLE))
		{
			// The vertices.
			pOut = verts;
			d3d_GetPolyVertices(pPoly, &pSrc, &nVerts);
#ifdef LITHTECH_MODERN
			// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
			if (nVerts > CLIP_MAXVERTS)
				goto NextNode;
#endif
			for (i=nVerts; i > 0; i--)
			{
				pOut->sx = pSrc->m_Vertex->m_Vec.x;
				pOut->sy = pSrc->m_Vertex->m_Vec.y;
				pOut->sz = pSrc->m_Vertex->m_Vec.z;
				((BYTE*)&pOut->color)[2] = g_LightTableR[pSrc->m_ColorR];
				((BYTE*)&pOut->color)[1] = g_LightTableG[pSrc->m_ColorG];
				((BYTE*)&pOut->color)[0] = g_LightTableB[pSrc->m_ColorB];
				((BYTE*)&pOut->color)[3] = g_CurObjectAlpha;
				pOut->tu = pSrc->m_U;
				pOut->tv = pSrc->m_V;
				pOut++;
				pSrc++;
			}

			pVerts = verts;

			// The dynamic lights.
			for (pLightLink=pPoly->m_pLights; pLightLink; pLightLink=pLightLink->m_pNext)
			{
				pLight = pLightLink->m_pLight;
				lx = pLight->m_Pos.x;
				ly = pLight->m_Pos.y;
				lz = pLight->m_Pos.z;
				b = pLight->m_ColorB;
				g = pLight->m_ColorG;
				r = pLight->m_ColorR;
				g_nLightTests++;

				pPlane = pPoly->m_pSurface->m_pPlane;
				dist = pPlane->m_Normal.x*pLight->m_Pos.x + pPlane->m_Normal.y*pLight->m_Pos.y + pPlane->m_Normal.z*pLight->m_Pos.z - pPlane->m_Dist;
				fR = (float)r - (255.0f - (float)r);
				fG = (float)g - (255.0f - (float)g);
				fB = (float)b - (255.0f - (float)b);
				if (dist < 0.0f)
					dist = -dist;

				radius = pLight->m_LightRadius;
				if (dist < radius)
				{
					oneOverRadius = 1.0f / radius;
					radiusSqr = radius * radius;

					// RETAIL BUG: this loop uses m_nVertices, not the vertex
					// count that d3d_GetPolyVertices gave. With FixTJunc the
					// two counts are different.
					pOut = verts;
#ifdef LITHTECH_MODERN
					for (i=nVerts; i; i--)
#else
					for (i=pPoly->m_nVertices; i; i--)
#endif
					{
						dx = pOut->sx - lx;
						dy = pOut->sy - ly;
						dz = pOut->sz - lz;
						distSqr = dz*dz + dy*dy + dx*dx;
						if (distSqr < radiusSqr)
						{
							scale = 1.0f - (float)sqrt(distSqr) * oneOverRadius;
							newR = ((BYTE*)&pOut->color)[2] + (long)(fR * scale);
							newG = ((BYTE*)&pOut->color)[1] + (long)(fG * scale);
							newB = ((BYTE*)&pOut->color)[0] + (long)(fB * scale);

							if (newR > 255) newR = 255; else if (newR < 0) newR = 0;
							if (newG > 255) newG = 255; else if (newG < 0) newG = 0;
							if (newB > 255) newB = 255; else if (newB < 0) newB = 0;

							((BYTE*)&pOut->color)[1] = (BYTE)newG;
							((BYTE*)&pOut->color)[0] = (BYTE)newB;
							((BYTE*)&pOut->color)[2] = (BYTE)newR;
						}

						pOut++;
					}
				}
			}

			// The transform, the clip and the projection.
			if (!d3d_TransformClipProject(&pVerts, &nVerts, clipFlags))
				goto NextNode;

			// The texture.
			if (!d3d_SetPolyTexture((SharedTexture*)pPoly->m_pSurface->m_pTexture))
			{
				d3d_DrawPolyFlat(pPoly);
				goto NextNode;
			}

			pOut = pVerts;
			i = nVerts;
			while (i--)
			{
				pOut->tv *= g_TextureScale[0][1];
				pOut->tu = g_TextureScale[0][0] * pOut->tu;
				pOut++;
			}

			g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
				D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
		}

NextNode:
		if (!(pNode->m_Sides[0]->m_Flags & (NF_IN|NF_OUT)))
			*pStack++ = pNode->m_Sides[0];

		pNode = pNode->m_Sides[1];
	}
}

#endif  // BLOOD2


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawWMTree
//
//	PURPOSE:	Draws the polygons of a world model that face the camera,
//				with the polygon drawers of the world. (Inline.)
// ----------------------------------------------------------------------- //

inline void d3d_DrawWMTree(WorldBsp *pBsp, DVector *pCamPos)
{
	Node *stack[NODESTACK_SIZE], **pStack;
	Node *pNode;
	DPlane *pPlane;
	WorldPoly *pPoly;
	DWORD flags;

	g_ClipFlags = CLIP_ALL;
	pStack = stack;
	pNode = pBsp->m_RootNode;
	for (;;)
	{
		while (pNode->m_Flags & (NF_IN|NF_OUT))
		{
			if (pStack == stack)
				return;

			pNode = *--pStack;
		}

		pPlane = pNode->m_pPlane;
		if (pPlane->m_Normal.x*pCamPos->x + pPlane->m_Normal.y*pCamPos->y + pPlane->m_Normal.z*pCamPos->z - pPlane->m_Dist > 0.0001f)
		{
			pPoly = pNode->m_pPoly;
			if (pPoly)
			{
				g_nWorldPoliesProcessed++;
				flags = pPoly->m_pSurface->m_Flags;
				if (!(flags & SURF_INVISIBLE))
				{
					if (pPoly->m_pSurface->m_pTexture)
					{
						if (flags & 0x80)
							g_pfnDrawLightmapPoly(pPoly);
						else if (flags & 0x8000)
							g_pfnDrawTexturedPoly(pPoly);
						else
							g_pfnDrawGouraudPoly(pPoly);
					}
					else
					{
						g_pfnDrawDeferredPoly(pPoly);
					}
				}
			}
		}

		if (!(pNode->m_Sides[0]->m_Flags & (NF_IN|NF_OUT)))
			*pStack++ = pNode->m_Sides[0];

		pNode = pNode->m_Sides[1];
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawWorldModels   [0x10028f40]
//
//	PURPOSE:	Draws the opaque world models with the polygon drawers of
//				the world, and empties the list.
//
// NEAR: size-exact (3824 bytes). Retail keeps pLink in a stack slot
// (esp+0x1034) and materializes &vCamPos after d3d_SetDrawMode; ours
// keeps pLink in a register. One alignment pad before the stack-pop loop
// is missing. The FPU schedule of the MatMuls differs a little.
// ----------------------------------------------------------------------- //

void d3d_DrawWorldModels()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;
	ViewParams *pParams;
	WorldModelInstance *pObj;
	DMatrix mSavedView, mSavedFull;
	DVector vCamPos;

	pCur = g_WorldModels.m_pNext;
	while (pCur != &g_WorldModels)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		pObj = (WorldModelInstance*)pLink->m_pObject;

		pParams = &g_ViewParams;
		mSavedView = pParams->m_mView;
		mSavedFull = pParams->m_FullTransform;
		MatMul(&pParams->m_mView, &mSavedView, &pObj->m_Transform);
		MatMul(&pParams->m_FullTransform, &pParams->m_mProjection, &pParams->m_mView);

		d3d_SetDrawMode(0);

		// The camera position in the space of the world model.
		MatVMul_H(&vCamPos, &pObj->m_BackTransform, &g_ViewParams.m_Pos);

		d3d_DrawWMTree(pObj->m_pWorldData->m_pWorldBsp, &vCamPos);

		d3d_DrawWorldPolies(0);

		d3d_RestoreViewTransforms(mSavedView, mSavedFull);

		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(&g_WorldModels);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawTranslucentWorldModels   [0x10029e30]
// ----------------------------------------------------------------------- //

void d3d_DrawTranslucentWorldModels()
{
	d3d_DrawTranslucentWMList(&g_TranslucentWorldModels, TRUE);
}
