// drawworldmodel.cpp -- world models (the BSP objects that move).
//
// soft.ren 0x10021a20 .. 0x10023ea0: 8 functions, 9344 bytes.
//
// The module table types 2 and 9 (0x10021a20) put each visible world
// model in one list. After the world, the frame draw (soft_frame.cpp)
// draws the list (0x10021a80) and frees it (0x10022740). Each polygon of
// a world model is copied, lit by the dynamic lights, transformed,
// clipped, projected and given to the polygon draw of soft_context.cpp.
//
// Evidence: Register entries 0x100227b8 and 0x1002282c are called from
// 0x10022a10; 0x10022a1c from 0x10023e70 (external functions under
// /Qip). .bss 0x1005c1f0 .. 0x1005c1fb (the list) is used only here.
// The pool .data1 0x100642d0 .. 0x10064343 is continuous.
//
// FLAGS: This file needs /Qip (the register entries) and
// /Qoption,0,-mIPOPT_inline_max_total_stats=2200. With the default
// budget (2000) MatVMul_InPlace_H does not go in line in soft_DrawWMPoly
// (the clippers use the budget first). Each value from 2190 to 2360 gives
// retail's set: MatVMul_InPlace_H in line, soft_LightWMPoly not in line
// (at 2361 and more it goes in line). soft_GetPolyMipmap stays out of
// line with all values. See the d3d.ren files with a raised budget.
//
// Related source: d3d.ren drawworldmodel.cpp; PH drawworldmodel.cpp
//
// Functions (retail address, size, name):
//   0x10021a20    96  soft_ProcessWorldModel (module table types 2 and 9)
//   0x10021a80  3264  soft_DrawWorldModels
//   0x10022740    96  soft_FreeWorldModelList
//   0x100227a0    16  soft_InitWorldModelList
//   0x100227b0   112  soft_GetPolyMipmap (register entry 0x100227b8)
//   0x10022820   496  soft_LightWMPoly (register entry 0x1002282c)
//   0x10022a10  5216  soft_DrawWMPoly (register entry 0x10022a1c)
//   0x10023e70    48  soft_DrawWorldModelPoly


// Includes...

#include <math.h>
#include "common_stuff.h"


// Defined in other files (to headers at integration)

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

int sb_AllocateNewStructPage(StructBank *pBank, unsigned long nAllocations);	// 0x100285d0 (StdLith)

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


// A vertex of the polygon draw (0x20 bytes, the layout of D3DTLVERTEX).
struct ClipVert
{
					ClipVert() {}

	float			x, y, z;			// +0x00
	float			rhw;				// +0x0c
	BYTE			b, g, r, a;			// +0x10 (r is the light value)
	DWORD			m_Unused;			// +0x14
	float			u, v;				// +0x18
};



// The engine's world (de_world.h), as this file reads it.
struct Vertex
{
	DVector			m_Vec;				// +0x00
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
	void			*m_pTexture;		// +0x48
	DPlane			*m_pPlane;			// +0x4c
	DWORD			m_Flags;			// +0x50
};

// The engine's object (de_objects.h), as this file reads it.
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

// A dynamic light that touches a polygon (a singly linked list).
struct LightLink
{
	LightLink		*m_pNext;			// +0x00
	LTObject		*m_pLight;			// +0x04
};

struct WorldPoly
{
	BYTE			m_Pad00[0x10];
	Surface			*m_pSurface;		// +0x10
	BYTE			m_Pad14[0x18 - 0x14];
	LightLink		*m_pLights;			// +0x18
	BYTE			m_Pad1C[0x40 - 0x1c];
	WORD			m_nVertices;		// +0x40
	WORD			m_nExtraVertices;	// +0x42
	SPolyVertex		m_Vertices[1];		// +0x44
};

struct WorldBsp
{
	BYTE			m_Pad00[0x4c];
	WorldPoly		**m_Polies;			// +0x4c
	DWORD			m_nPolies;			// +0x50
};

struct WorldData
{
	WorldBsp		*m_pOriginalBsp;	// +0x00
	WorldBsp		*m_pWorldBsp;		// +0x04
};

struct WorldModelInstance
{
	BYTE			m_Pad00[0x128];
	WorldData		*m_pWorldData;		// +0x128
	DMatrix			m_Transform;		// +0x12c
	DMatrix			m_BackTransform;	// +0x16c
};

// The view state (common_draw.cpp, g_ViewParams), as this file reads it.
struct ViewParams
{
	BYTE			m_Pad000[0x88];
	float			m_NearZ;					// +0x088
	float			m_FarZ;						// +0x08c
	float			m_FarZ2;					// +0x090
	BYTE			m_Pad094[0x11c - 0x94];
	DMatrix			m_mWorldToCamera;			// +0x11c
	DMatrix			m_DeviceTimesProjection;	// +0x15c
	DMatrix			m_mUnknown19C;				// +0x19c
	DMatrix			m_mFullTransform;			// +0x1dc
	BYTE			m_Pad21C[0x3b4 - 0x21c];
	DVector			m_Pos;						// +0x3b4
	BYTE			m_Pad3C0[0x3cc - 0x3c0];
};

struct SpanEdge;
struct SpanGradients;
#include "soft_context.h"

#include "common_draw.h"

extern float		g_CV_MipmapDist;		// 0x10037108 (common_stuff.cpp)
extern long			g_CV_ShowSplits;		// 0x1003ba2c (common_stuff.cpp)
extern long			g_CV_DrawFlat;			// 0x1003ba00 (common_stuff.cpp)

#include "soft_texture.h"

void	soft_ProjectVert(ClipVert *pVert, ViewParams *pParams);	// 0x10012a30 (tagnodes.cpp)
void	soft_TransformVert(ClipVert *pVert, ViewParams *pParams);		// 0x10012aa0 (tagnodes.cpp)
void	soft_DrawSolidSpans(SpanEdge *pSpans, int yMin, int yMax, WORD id, BYTE alpha, int bAlpha, SpanGradients *pGrad);	// 0x10014f50 (soft_frame.cpp)
void	soft_DrawTexturedSpans(SpanEdge *pSpans, int yMin, int yMax, WORD id, BYTE alpha, int bAlpha, SpanGradients *pGrad);	// 0x10015050 (soft_frame.cpp)


// Defines...

#define SURF_INVISIBLE		4
#define SURF_TRANSLUCENT	8

#define CLIP_NEAR			1
#define CLIP_FAR			2
#define CLIP_LEFT			4
#define CLIP_TOP			8
#define CLIP_RIGHT			0x10
#define CLIP_BOTTOM			0x20
#define CLIP_ALL			0x3f

#define MAX_WMPOLY_VERTS	30
#define MAX_CLIP_VERTS		50


// Globals...

// static: with a global, our icl puts it after the statics of
// soft_DrawWMPoly. Retail: g_WorldModels 0x1005c1f0, verts 0x1005c200,
// the guard byte of verts 0x1005c5c0. Ours: g_WorldModels +0x0, the
// guard +0xc, verts +0x10 (the guard is not at the end).
static DLink	g_WorldModels;		// 0x1005c1f0


// Functions...

// The float to integer conversion of the clipper (it rounds with the
// FPU mode).
inline long soft_FtoL(float f)
{
	long ret;

	__asm
	{
		fld f
		fistp ret
	}

	return ret;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ProcessWorldModel   [0x10021a20]
//
//	PURPOSE:	Puts a visible world model in the list.
// ----------------------------------------------------------------------- //

void soft_ProcessWorldModel(LTObject *pObject)
{
	DLink *pLink;

	pLink = (DLink*)sb_Allocate(&g_WorldBank12);
	if(!pLink)
		return;

	pLink->m_pData = pObject;
	dl_Insert(&g_WorldModels, pLink);
}


// Retail calls 0x10023e70 with its stack entry, and 0x10023e70 has no
// register entry. A call through this constant pointer gives that: a
// direct call with the arguments on the stack, not in line.
void soft_DrawWorldModelPoly(WorldPoly *pPoly, BOOL bTranslucent, BOOL bReverse);
static void (* const g_pDrawWorldModelPoly)(WorldPoly*, BOOL, BOOL) = soft_DrawWorldModelPoly;


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawWorldModels   [0x10021a80]
//
//	PURPOSE:	Draws the polygons of the world models in the list. The
//				surface of the first polygon tells if a world model is
//				translucent: its polygons are drawn from the two sides.
//
//	NEAR:		3312 bytes, retail 3264. The calls to soft_DrawWorldModelPoly
//				go through g_pDrawWorldModelPoly, as in retail (the stack
//				entry). The order of the matrix copies and the loads of
//				the globals is different. Not examined more.
// ----------------------------------------------------------------------- //

void soft_DrawWorldModels()
{
	DLink *pCur;
	WorldModelInstance *pObj;
	WorldBsp *pBsp;
	WorldPoly *pPoly;
	DPlane *pPlane;
	DMatrix mSavedView, mSavedFull;
	DVector vCamPos;
	BOOL bTranslucent;
	DWORD i;

	g_ClipFlags = CLIP_ALL;
	for(pCur=g_WorldModels.m_pNext; pCur != &g_WorldModels; pCur=pCur->m_pNext)
	{
		pObj = (WorldModelInstance*)pCur->m_pData;
		pBsp = pObj->m_pWorldData->m_pWorldBsp;
		bTranslucent = FALSE;

		mSavedView = g_ViewParams.m_mWorldToCamera;
		mSavedFull = g_ViewParams.m_mFullTransform;
		MatMul(&g_ViewParams.m_mWorldToCamera, &mSavedView, &pObj->m_Transform);
		MatMul(&g_ViewParams.m_mFullTransform, &g_ViewParams.m_DeviceTimesProjection, &g_ViewParams.m_mWorldToCamera);

		// The camera position in the space of the world model.
		MatVMul_H(&vCamPos, &pObj->m_BackTransform, &g_ViewParams.m_Pos);

		if(pBsp->m_nPolies > 0 && (pBsp->m_Polies[0]->m_pSurface->m_Flags & SURF_TRANSLUCENT))
			bTranslucent = TRUE;

		for(i=0; i < pBsp->m_nPolies; i++)
		{
			pPoly = pBsp->m_Polies[i];
			if(pPoly->m_pSurface->m_Flags & SURF_INVISIBLE)
				continue;

			if(bTranslucent)
			{
				pPlane = pPoly->m_pSurface->m_pPlane;
				if(VEC_DOT(vCamPos, pPlane->m_Normal) - pPlane->m_Dist > 0.001f)
					g_pDrawWorldModelPoly(pPoly, bTranslucent, FALSE);
				else
					g_pDrawWorldModelPoly(pPoly, bTranslucent, TRUE);
			}
			else
			{
				pPlane = pPoly->m_pSurface->m_pPlane;
				if(VEC_DOT(vCamPos, pPlane->m_Normal) - pPlane->m_Dist > 0.0001f)
					g_pDrawWorldModelPoly(pPoly, bTranslucent, FALSE);
			}
		}

		g_ViewParams.m_mWorldToCamera = mSavedView;
		g_ViewParams.m_mFullTransform = mSavedFull;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_FreeWorldModelList   [0x10022740]
//
//	PURPOSE:	Gives the links of the list back to the bank and empties
//				the list.
// ----------------------------------------------------------------------- //

void soft_FreeWorldModelList()
{
	DLink *pCur, *pNext;

	pCur = g_WorldModels.m_pNext;
	while(pCur != &g_WorldModels)
	{
		pNext = pCur->m_pNext;
		sb_Free(&g_WorldBank12, pCur);
		pCur = pNext;
	}

	// Not dl_TieOff (m_pNext = m_pPrev = ...): retail writes m_pPrev
	// first here (the data-table check, 2026-12-22). The result is the
	// same.
	g_WorldModels.m_pPrev = g_WorldModels.m_pNext = &g_WorldModels;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_InitWorldModelList   [0x100227a0]
// ----------------------------------------------------------------------- //

void soft_InitWorldModelList()
{
	dl_TieOff(&g_WorldModels);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetPolyMipmap   [0x100227b0]
//
//	PURPOSE:	Gives the mipmap of a projected polygon: 1 when its
//				nearest vertex is farther than MipmapDist, else 0.
//
//				tagnodes.cpp (0x1001283b) also calls it (the stack entry).
//
//				The loop is in the inline soft_GetMaxRHW. This gives the
//				retail code: the register entry with its register copies,
//				and soft_DrawWMPoly calls it (it does not go in line).
// ----------------------------------------------------------------------- //

inline float soft_GetMaxRHW(ClipVert *pVerts, DWORD nVerts)
{
	float maxRHW;

	maxRHW = pVerts->rhw;
	while(nVerts--)
	{
		if(pVerts->rhw > maxRHW)
			maxRHW = pVerts->rhw;

		pVerts++;
	}

	return maxRHW;
}

DWORD soft_GetPolyMipmap(ClipVert *pVerts, DWORD nVerts)
{
	return (1.0f / soft_GetMaxRHW(pVerts, nVerts)) > g_CV_MipmapDist;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_LightWMPoly   [0x10022820]
//
//	PURPOSE:	Adds the dynamic lights that touch a polygon to the light
//				value of its vertices.
//
//	RETAIL BUG: the vertex loop uses m_nVertices, not nVerts.
//
//				tagnodes.cpp (0x1001153c) also calls it (the stack entry).
//
//	NEAR:		Same size. Only the abs of dist is different: our icl
//				keeps one more copy of dist on the x87 stack (fld st(0),
//				fxch, fstp). Tried: the Dot form, 0.0f - dist, dist *=
//				-1.0f. delta.MagSqr() keeps delta in memory as retail.
// ----------------------------------------------------------------------- //

void soft_LightWMPoly(WorldPoly *pPoly, ClipVert *pVerts, DWORD nVerts)
{
	LightLink *pLink;
	LTObject *pLight;
	DPlane *pPlane;
	ClipVert *pVert;
	DVector lightPos, delta;
	BYTE intensity;
	float fIntensity, dist, radius, oneOverRadius, radiusSqr, distSqr;
	long val;
	DWORD i;

	for(pLink=pPoly->m_pLights; pLink; pLink=pLink->m_pNext)
	{
		pLight = pLink->m_pLight;
		lightPos = pLight->m_Pos;
		intensity = (BYTE)(long)((float)pLight->m_ColorR*0.2968 + (float)pLight->m_ColorG*0.585 + (float)pLight->m_ColorB*0.109);
		g_nLightTests++;

		pPlane = pPoly->m_pSurface->m_pPlane;
		dist = lightPos.x*pPlane->m_Normal.x + lightPos.y*pPlane->m_Normal.y + lightPos.z*pPlane->m_Normal.z - pPlane->m_Dist;
		fIntensity = (float)intensity - (255.0f - (float)intensity);
		if(dist < 0.0f)
			dist = -dist;

		radius = pLight->m_LightRadius;
		if(dist < radius)
		{
			radiusSqr = radius * radius;
			oneOverRadius = 1.0f / radius;

			pVert = pVerts;
#ifdef LITHTECH_MODERN
			for(i=nVerts; i > 0; i--)
#else
			for(i=pPoly->m_nVertices; i > 0; i--)
#endif
			{
				delta.x = pVert->x - lightPos.x;
				delta.y = pVert->y - lightPos.y;
				delta.z = pVert->z - lightPos.z;
				distSqr = delta.MagSqr();
				if(distSqr < radiusSqr)
				{
					val = pVert->r + (long)((1.0f - (float)sqrt(distSqr) * oneOverRadius) * fIntensity);
					if(val > 255)
						val = 255;
					else if(val < 0)
						val = 0;

					pVert->r = (BYTE)val;
				}

				pVert++;
			}
		}
	}
}


// The clip helpers below (LerpClipVert, ClipEdge*, the CLIP_PLANE
// clippers) give the retail code of the clip in soft_DrawWMPoly: the
// same registers and stack slots. The clip written in one function body
// gives other registers.

// The lerp of the u, v and color values of a new vertex of the clip.
inline void LerpClipVert(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch, float t)
{
	pScratch->u = pPrev->u + (pCur->u - pPrev->u) * t;
	pScratch->v = pPrev->v + (pCur->v - pPrev->v) * t;
	pScratch->r = (BYTE)soft_FtoL(pPrev->r + (int)(pCur->r - pPrev->r) * t);
	pScratch->g = (BYTE)soft_FtoL(pPrev->g + (int)(pCur->g - pPrev->g) * t);
	pScratch->b = (BYTE)soft_FtoL(pPrev->b + (int)(pCur->b - pPrev->b) * t);
	pScratch->a = (BYTE)soft_FtoL(pPrev->a + (int)(pCur->a - pPrev->a) * t);
}


// The new vertex on the edge pPrev, pCur of each plane.
inline float ClipEdgeNear(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = (g_ViewParams.m_NearZ - pPrev->z) / (pCur->z - pPrev->z);
	pScratch->x = pPrev->x + (pCur->x - pPrev->x) * t;
	pScratch->y = pPrev->y + (pCur->y - pPrev->y) * t;
	pScratch->z = g_ViewParams.m_NearZ;
	return t;
}

inline float ClipEdgeLeft(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = -(pPrev->z + pPrev->x) / (pCur->x - pPrev->x + pCur->z - pPrev->z);
	pScratch->y = pPrev->y + (pCur->y - pPrev->y) * t;
	pScratch->z = pPrev->z + (pCur->z - pPrev->z) * t;
	pScratch->x = -pScratch->z;
	return t;
}

inline float ClipEdgeTop(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = -(pPrev->y - pPrev->z) / (pCur->y - pPrev->y - pCur->z + pPrev->z);
	pScratch->x = pPrev->x + (pCur->x - pPrev->x) * t;
	pScratch->y = pScratch->z = pPrev->z + (pCur->z - pPrev->z) * t;
	return t;
}

inline float ClipEdgeRight(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = -(pPrev->x - pPrev->z) / (pCur->x - pPrev->x - pCur->z + pPrev->z);
	pScratch->y = pPrev->y + (pCur->y - pPrev->y) * t;
	pScratch->x = pScratch->z = pPrev->z + (pCur->z - pPrev->z) * t;
	return t;
}

inline float ClipEdgeBottom(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = -(pPrev->z + pPrev->y) / (pCur->y - pPrev->y + pCur->z - pPrev->z);
	pScratch->x = pPrev->x + (pCur->x - pPrev->x) * t;
	pScratch->z = pPrev->z + (pCur->z - pPrev->z) * t;
	pScratch->y = -pScratch->z;
	return t;
}

inline float ClipEdgeFar(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = (g_ViewParams.m_FarZ2 - pPrev->z) / (pCur->z - pPrev->z);
	pScratch->x = pPrev->x + (pCur->x - pPrev->x) * t;
	pScratch->y = pPrev->y + (pCur->y - pPrev->y) * t;
	pScratch->z = g_ViewParams.m_FarZ2;
	return t;
}


// A clipper: clips the polygon *ppVerts (*pnVerts vertices) against one
// plane into *ppOut. FALSE when nothing is left (the form of d3d.ren's
// clippers).
#ifdef LITHTECH_MODERN
	// The new vertices moved the pointer already. RETAIL BUG: retail moves
	// it past them one time more.
	#define CLIP_ADVANCE(pOut, n)
#else
	#define CLIP_ADVANCE(pOut, n)	pOut += n;
#endif

#define CLIP_PLANE(NAME, INSIDE, EDGE) \
inline BOOL NAME(ClipVert **ppVerts, DWORD *pnVerts, ClipVert **ppOut) \
{ \
	DWORD bInside[MAX_CLIP_VERTS]; \
	ClipVert *pV, *pEnd, *pPrev, *pCur, *pOutStart; \
	DWORD *pFlag; \
	int nInside, i, iPrev; \
	float t; \
 \
	++g_nClipTests; \
 \
	nInside = 0; \
	pV = *ppVerts; \
	pEnd = pV + *pnVerts; \
	pFlag = bInside; \
	for(; pV != pEnd; ++pV) \
	{ \
		DWORD bIn = INSIDE; \
 \
		*pFlag = bIn; \
		nInside += bIn; \
		pFlag++; \
	} \
 \
	if(nInside == 0) \
		return FALSE; \
 \
	if(nInside != (int)*pnVerts) \
	{ \
		pOutStart = *ppOut; \
		iPrev = *pnVerts - 1; \
		pPrev = &(*ppVerts)[iPrev]; \
		for(i=0; i < (int)*pnVerts; i++) \
		{ \
			pCur = &(*ppVerts)[i]; \
 \
			if(bInside[iPrev]) \
			{ \
				*(*ppOut)++ = *pPrev; \
			} \
 \
			if(bInside[iPrev] != bInside[i]) \
			{ \
				t = EDGE(pPrev, pCur, *ppOut); \
				LerpClipVert(pPrev, pCur, *ppOut, t); \
				++(*ppOut); \
			} \
 \
			iPrev = i; \
			pPrev = pCur; \
		} \
 \
		*pnVerts = *ppOut - pOutStart; \
		*ppVerts = pOutStart; \
		CLIP_ADVANCE(*ppOut, *pnVerts) \
	} \
 \
	return TRUE; \
}

CLIP_PLANE(ClipNear,	(pV->z >= g_ViewParams.m_NearZ),	ClipEdgeNear)
CLIP_PLANE(ClipLeft,	(-pV->z < pV->x),					ClipEdgeLeft)
CLIP_PLANE(ClipTop,		(pV->y < pV->z),					ClipEdgeTop)
CLIP_PLANE(ClipRight,	(pV->x < pV->z),					ClipEdgeRight)
CLIP_PLANE(ClipBottom,	(-pV->z < pV->y),					ClipEdgeBottom)
CLIP_PLANE(ClipFar,		(pV->z <= g_ViewParams.m_FarZ2),	ClipEdgeFar)


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ClipWMPoly
//
//	PURPOSE:	Clips a polygon (in camera space) to the planes of
//				g_ClipFlags. It gives FALSE when nothing is left. (Inline:
//				0x10022a10 has the only copy.)
//
//				The store of nVerts goes through its address. Retail has
//				nVerts in the lowest of the three stack slots, but loads
//				it last. The slots follow the first use, and the loads
//				follow the statements.
//
//	RETAIL BUG: each plane moves the scratch pointer two times past the
//				new vertices, so the clip uses two times the scratch
//				memory that it needs.
// ----------------------------------------------------------------------- //

inline BOOL soft_ClipWMPoly(DWORD nClipFlags, ClipVert **ppVerts, DWORD *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	DWORD nVerts;
	DWORD *pnClipVerts;

	pnClipVerts = &nVerts;
	pOut = g_pClipScratch;
	pVerts = *ppVerts;
	*pnClipVerts = *pnVerts;

	if(nClipFlags & CLIP_NEAR)
	{
		if(!ClipNear(&pVerts, &nVerts, &pOut))
			return FALSE;
	}
	if(nClipFlags & CLIP_LEFT)
	{
		if(!ClipLeft(&pVerts, &nVerts, &pOut))
			return FALSE;
	}
	if(nClipFlags & CLIP_TOP)
	{
		if(!ClipTop(&pVerts, &nVerts, &pOut))
			return FALSE;
	}
	if(nClipFlags & CLIP_RIGHT)
	{
		if(!ClipRight(&pVerts, &nVerts, &pOut))
			return FALSE;
	}
	if(nClipFlags & CLIP_BOTTOM)
	{
		if(!ClipBottom(&pVerts, &nVerts, &pOut))
			return FALSE;
	}
	if(nClipFlags & CLIP_FAR)
	{
		if(!ClipFar(&pVerts, &nVerts, &pOut))
			return FALSE;
	}

	*ppVerts = pVerts;
	*pnVerts = nVerts;
	return TRUE;
}


// Transforms, clips and projects a polygon. It gives FALSE when nothing
// is left. (Inline: 0x10022a10 has the only copy. d3d.ren has the same
// function: d3d_XFormClipTL.)
inline BOOL soft_XFormClip(ClipVert **ppVerts, DWORD *pnVerts, ViewParams *pParams)
{
	ClipVert *pVert;
	DWORD i;

	if(!g_ClipFlags)
	{
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			pVert->rhw = MatVMul_InPlace_H(&pParams->m_mFullTransform, (DVector*)&pVert->x);
			pVert++;
		}
	}
	else
	{
		// The transform, the clip and the projection.
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			soft_TransformVert(pVert, pParams);
			pVert++;
		}

		if(!soft_ClipWMPoly(g_ClipFlags, ppVerts, pnVerts))
			return FALSE;

		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			soft_ProjectVert(pVert, pParams);
			pVert++;
		}
	}

	return TRUE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawWMPoly   [0x10022a10]
//
//	PURPOSE:	Draws one polygon of a world model: it copies the
//				vertices (in the reverse order for the back side), adds
//				the dynamic lights, transforms, clips and projects the
//				vertices, and gives them to the polygon draw.
//
//				The goto Done gives the one exit of retail (a return
//				gives a second exit). The clippers are inline functions
//				(our obj also has unused copies of them: "unlinked").
// ----------------------------------------------------------------------- //

void soft_DrawWMPoly(WorldPoly *pPoly, ViewParams *pParams, BOOL bTranslucent, BOOL bReverse, PolyFillFn fn)
{
	static ClipVert verts[MAX_WMPOLY_VERTS];
	ClipVert *pOut, *pVerts, *pVert;
	SPolyVertex *pSrc;
	DWORD nVerts, i, iMipmap, id;
	int dir;

#ifdef LITHTECH_MODERN
	// RETAIL BUG: no test of the vertex count against verts.
	if(pPoly->m_nVertices > MAX_WMPOLY_VERTS)
		return;
#endif

	// The vertices.
	pOut = verts;
	if(bReverse)
	{
		dir = -1;
		pSrc = &pPoly->m_Vertices[pPoly->m_nVertices] - 1;
	}
	else
	{
		dir = 1;
		pSrc = pPoly->m_Vertices;
	}

	for(i=pPoly->m_nVertices; i > 0; i--)
	{
		*((DVector*)&pOut->x) = pSrc->m_Vertex->m_Vec;
		pOut->r = pSrc->m_ColorR;
		pOut->g = pSrc->m_ColorG;
		pOut->b = pSrc->m_ColorB;
		pOut->u = pSrc->m_U;
		pOut->v = pSrc->m_V;
		pSrc += dir;
		pOut++;
	}

	pVerts = verts;
	nVerts = pPoly->m_nVertices;
	soft_LightWMPoly(pPoly, verts, nVerts);

	if(!soft_XFormClip(&pVerts, &nVerts, pParams))
		goto Done;

	iMipmap = soft_GetPolyMipmap(pVerts, nVerts);

	if(g_CV_ShowSplits)
		id = (WORD)(DWORD)pPoly;
	else
		id = (WORD)(DWORD)pPoly->m_pSurface;

	soft_SetTexture(pPoly->m_pSurface->m_pTexture, 0, iMipmap);

	if(g_CV_DrawFlat || !g_pCurTexture)
		soft_DrawPoly(pVerts, nVerts, id, 0xff, bTranslucent, soft_DrawSolidSpans);
	else
		soft_DrawPoly(pVerts, nVerts, id, 0xff, bTranslucent, fn);

Done:;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawWorldModelPoly   [0x10023e70]
// ----------------------------------------------------------------------- //

void soft_DrawWorldModelPoly(WorldPoly *pPoly, BOOL bTranslucent, BOOL bReverse)
{
	soft_DrawWMPoly(pPoly, &g_ViewParams, bTranslucent, bReverse, soft_DrawTexturedSpans);
}
