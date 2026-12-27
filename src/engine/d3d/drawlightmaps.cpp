// drawlightmaps.cpp -- the world with lightmaps in more than one pass.
//
// d3d.ren 0x1002f7b0 .. 0x10030840: 5 functions, 4240 bytes.
//
// The multi-pass draw of the lightmapped world (0x10030070): each texture
// group is drawn with its lightmaps (lmworld.cpp d3d_DrawLMPoly). The
// polygons of a surface with flag 0x8000 go to a second list, and they
// are drawn with the global pan texture on the second stage (0x1002f7b0).
// The groups of a fullbrite texture are drawn again with the texture
// only, blended (lmclip.cpp 0x1002f3c0). Then: the queue of the one-pass
// lightmaps (0x10030640) and the texture stages (0x10030700,
// 0x10030800).
//
// Evidence: 0x10030070 calls 0x1002f7b0 and 0x1002f3c0 through the
// stack, and these two have no register entry: the file is not /Qip.
// The pool of 0x1002f7b0 (1.0, 0.0, 255.0, 0.0, 1.0) is at retail .data1
// 0x1004c1a4 .. 0x1004c1b7; modelanim.cpp starts a new pool at
// 0x1004c1c0. The start (0x1002f7b0) comes from the pool of lmclip.cpp.
// The end (0x10030840) is not certain.
//
// Related source: PH drawlightmaps.cpp (d3d_MultiPassFlush,
// d3d_DrawScreenLMPoly, d3d_FlushPolyQueue, d3d_QueueLightmapPoly,
// d3d_SetLightmapStages, d3d_ResetLightmapStages), drawoverlays.cpp (the
// pan texture), drawgouraud.cpp (the dynamic lights of the vertices)
//
// Functions (retail address, size, name):
//   0x1002f7b0  2240  d3d_DrawPanLMPoly
//   0x10030070  1488  d3d_DrawMultiPassPolies
//   0x10030640   192  d3d_QueueLMPoly
//   0x10030700   256  d3d_SetLightmapTextureStages
//   0x10030800    64  d3d_ResetTextureStages
//
// Compiler flags: the defaults (/O1). The status of each function is in
// its ROUTINE comment (NEAR), or it is identical.


// Includes...

#include <math.h>
#include "d3d_state.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The view state (common_draw.cpp, 0x3c0 bytes). Only the fields that
// this file uses.
struct ViewParams
{
	BYTE			m_Pad000[0x11c];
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
	BYTE			m_Pad234[0x3c0 - 0x234];
};

extern DLink		g_TextureList;			// 0x10041958 (d3d_texture.cpp (?)): the textures, the most recently used last

// StdLith struct_bank.h (the inline functions).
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
	if (!pRet)
	{
		sb_AllocateNewStructPage(pBank, pBank->m_CacheSize);
		pRet = pBank->m_FreeListHead;
		if (!pRet)
			return 0;
	}

	pBank->m_FreeListHead = pRet->m_pSLNext;
	return pRet;
}

inline void sb_Free(StructBank *pBank, void *pObj)
{
	StructLink *pLink = (StructLink*)pObj;

	pLink->m_pSLNext = pBank->m_FreeListHead;
	pBank->m_FreeListHead = pLink;
}

// The engine's world and texture types (only the fields that this file
// uses).
struct PolyGroup;
struct SharedTexture;

// The render data of a texture on one texture stage (d3d_texture.cpp).
struct TextureData
{
	float			m_UScale;				// +0x00
	float			m_VScale;				// +0x04
	LPDIRECT3DTEXTURE2	m_pD3DTexture;		// +0x08
	DWORD			m_Unknown0C;			// +0x0c
	DWORD			m_MemoryUse;			// +0x10
	WORD			m_FrameCode;			// +0x14
	WORD			m_Unknown16;			// +0x16
	SharedTexture	*m_pSharedTexture;		// +0x18
	DLink			m_Link;					// +0x1c (in g_TextureList)
	BYTE			m_Unknown28[0x31 - 0x28];
	BYTE			m_Stage;				// +0x31
	BYTE			m_Unknown32[0x38 - 0x32];
	TextureData		*m_pNext;				// +0x38 (the data of the other stages)
};

struct SharedTexture
{
	BYTE			m_Pad00[0x08];
	TextureData		*m_pRenderData;			// +0x08
	BYTE			m_Pad0C[0x18 - 0x0c];
	PolyGroup		*m_pGroup;				// +0x18
};

// An object of the engine (de_objects.h): a dynamic light.
struct LTObject
{
	BYTE			m_Pad00[0x30];
	BYTE			m_ColorR;				// +0x30
	BYTE			m_ColorG;				// +0x31
	BYTE			m_ColorB;				// +0x32
	BYTE			m_ColorA;				// +0x33
	BYTE			m_Pad34[0x38 - 0x34];
	DVector			m_Pos;					// +0x38
	BYTE			m_Pad44[0x128 - 0x44];
	float			m_LightRadius;			// +0x128 (DynamicLight)
};

// A dynamic light that touches a polygon (a singly linked list).
struct LightLink
{
	LightLink		*m_pNext;				// +0x00
	LTObject		*m_pLight;				// +0x04
};

struct LMSurface
{
	BYTE			m_Pad00[0x48];
	SharedTexture	*m_pTexture;			// +0x48
	DPlane			*m_pPlane;				// +0x4c
	DWORD			m_Flags;				// +0x50
};

// Surface flag: draw the polygon with the pan texture (?), not with a
// lightmap.
#define SURF_PANTEXTURE		0x8000

// The vertex of a world polygon (0x18 bytes).
struct LMPolyVert
{
	float			*m_pVec;				// +0x00 (x, y, z)
	float			m_TexU, m_TexV;			// +0x04: the texture coordinates
	float			m_LMU, m_LMV;			// +0x0c: the lightmap coordinates (?)
	BYTE			m_ColorB;				// +0x14
	BYTE			m_ColorG;				// +0x15
	BYTE			m_ColorR;				// +0x16
	BYTE			m_ColorA;				// +0x17
};

struct LMWorldPoly
{
	BYTE			m_Pad00[0x10];
	LMSurface		*m_pSurface;			// +0x10
	BYTE			m_Pad14[0x18 - 0x14];
	LightLink		*m_pLights;				// +0x18
	BYTE			m_Pad1C[0x40 - 0x1c];
	WORD			m_nVertices;			// +0x40
	WORD			m_nExtraVertices;		// +0x42
	LMPolyVert		m_Vertices[1];			// +0x44
};

// A polygon in a list (bank g_DeferredPolyBank, 0x18 bytes).
struct DeferredPoly
{
	LMWorldPoly		*m_pPoly;				// +0x00
	DWORD			m_iVert;				// +0x04: the first vertex in g_TLVertPool
	DWORD			m_nVerts;				// +0x08
	DWORD			m_bTransform;			// +0x0c: 0: the vertices are in g_TLVertPool
	DWORD			m_ClipFlags;			// +0x10
	DeferredPoly	*m_pNext;				// +0x14
};

// The polygons of one texture (bank g_PolyGroupBank).
struct PolyGroup
{
	SharedTexture	*m_pTexture;			// +0x00
	DeferredPoly	*m_pPolies;				// +0x04
	PolyGroup		*m_pNext;				// +0x08
};

// The global pan texture (common_draw.cpp).
struct PanInfo
{
	SharedTexture	*m_pTexture;			// +0x00
};

// The vertex of the lightmapped world (D3DFVF_XYZRHW | D3DFVF_DIFFUSE |
// D3DFVF_TEX2, 0x24 bytes).
struct LMVert
{
	float			x, y, z;			// +0x00
	float			rhw;				// +0x0c
	union
	{
		struct
		{
			unsigned char	b, g, r, a;
		};
		DWORD		color;
	};									// +0x10
	float			u1, v1;				// +0x14
	float			u2, v2;				// +0x1c
};

// Sets the coordinates of the first texture of a vertex.
inline void d3d_SetUV1(LMVert *pVert, float u, float v)
{
	pVert->u1 = u;
	pVert->v1 = v;
}

#define LMVERT_FVF		(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX2)

extern PolyGroup	*g_pPolyGroups;			// 0x10045fb8 (d3d_draw.cpp (?))
extern StructBank	g_PolyGroupBank;		// 0x10045fbc (d3d_draw.cpp (?))
extern StructBank	g_DeferredPolyBank;		// 0x10045fd8 (d3d_draw.cpp (?))
extern LMVert		*g_pLMClipBuffer;		// 0x10047f10 (lmworld.cpp)
extern float		g_fPanOffsetZ;			// 0x100466b0 (drawoverlays.cpp)
extern float		g_fPanOffsetX;			// 0x100466ac (drawoverlays.cpp)
extern float		g_fPanScaleZ;			// 0x100466a8 (drawoverlays.cpp)
extern float		g_fPanScaleX;			// 0x100466a4 (drawoverlays.cpp)

void	d3d_FreeDeferredPolies(DeferredPoly *pRef);					// 0x100113b0 (d3d_draw.cpp)
void	d3d_SetupPanCoords();										// 0x10021810 (drawoverlays.cpp)
BOOL	d3d_DrawLMOnlyPoly(LMWorldPoly *pPoly);						// 0x1002f3c0 (lmclip.cpp)
BOOL	d3d_DrawLMPoly(LMWorldPoly *pPoly);							// 0x1002d460 (lmworld.cpp)

// The clippers of the 0x24-byte vertices (lmclip.cpp).
int		ClipLMNear(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);		// 0x1002e000
int		ClipLMLeft(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);		// 0x1002e340
int		ClipLMTop(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);		// 0x1002e690
int		ClipLMRight(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);		// 0x1002e9e0
int		ClipLMBottom(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);	// 0x1002ed30
int		ClipLMFar(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);		// 0x1002f080


// Finds the render data of a texture for a texture stage. The same code
// is in other files: these are inline functions of a header
// (d3d_texture.h (?)).
inline TextureData* d3d_FindTextureData(TextureData *pData, DWORD stage)
{
	while (pData)
	{
		if (pData->m_Stage == (BYTE)stage)
			return(pData);

		pData = pData->m_pNext;
	}

	return(NULL);
}

// Binds a texture to a texture stage (with d3d_FindTextureData). FALSE:
// the texture cannot be loaded.
inline BOOL d3d_BindTexture(SharedTexture *pTexture, DWORD stage)
{
	TextureData *pList, *pData, *pNew;
	float *pScale;
	float fUScale, fVScale;

	pList = pTexture->m_pRenderData;
	pData = pList ? d3d_FindTextureData(pList, stage) : NULL;

	if (pData)
	{
		if (pData == (TextureData*)g_pCurTexture[stage])
			return(TRUE);
	}
	else if (pData = pTexture->m_pRenderData)
	{
		pNew = (TextureData*)d3d_SetTexture(pTexture, stage, TRUE);
		if (!pNew)
			return(FALSE);

		pNew->m_pNext = pData->m_pNext;
		pData->m_pNext = pNew;
		pData = pNew;
	}
	else
	{
		pData = (TextureData*)d3d_SetTexture(pTexture, stage, FALSE);
		if (!pData)
			return(FALSE);
	}

	g_pCurTexture[pData->m_Stage] = (RTexture*)pData;
	if (pData->m_FrameCode != g_CurFrameCode)
	{
		dl_Remove(&pData->m_Link);
		dl_Insert(g_TextureList.m_pPrev, &pData->m_Link);
		g_pStruct->m_nTrisDrawn += pData->m_MemoryUse;
		pData->m_FrameCode = g_CurFrameCode;
	}

	g_pD3DDevice->SetTexture(pData->m_Stage, pData->m_pD3DTexture);
	fUScale = pData->m_UScale;
	pScale = g_TextureScale[pData->m_Stage];
	fVScale = pData->m_VScale;
	pScale[0] = fUScale;
	pScale[1] = fVScale;
	++g_nTextureBinds;
	return(TRUE);
}


// Types...

typedef BOOL (*DrawPolyFn)(LMWorldPoly *pPoly);


// Functions...

BOOL d3d_DrawPanLMPoly(LMWorldPoly *pPoly);


// Clips a polygon (0x24-byte vertices) to the planes in flags, into
// g_pLMClipBuffer. FALSE: nothing is left.
inline BOOL d3d_ClipLM(DWORD flags, LMVert **ppVerts, DWORD *pnVerts)
{
	DWORD nVerts;
	LMVert *pVerts, *pOut;

	pOut = g_pLMClipBuffer;
	pVerts = *ppVerts;
	nVerts = *pnVerts;
	if (flags & 1)
	{
		DWORD unused;
		if (!ClipLMNear(&unused, &pVerts, (int*)&nVerts, &pOut))
			return(FALSE);
	}
	if (flags & 4)
	{
		DWORD unused;
		if (!ClipLMLeft(&unused, &pVerts, (int*)&nVerts, &pOut))
			return(FALSE);
	}
	if (flags & 8)
	{
		DWORD unused;
		if (!ClipLMTop(&unused, &pVerts, (int*)&nVerts, &pOut))
			return(FALSE);
	}
	if (flags & 0x10)
	{
		DWORD unused;
		if (!ClipLMRight(&unused, &pVerts, (int*)&nVerts, &pOut))
			return(FALSE);
	}
	if (flags & 0x20)
	{
		DWORD unused;
		if (!ClipLMBottom(&unused, &pVerts, (int*)&nVerts, &pOut))
			return(FALSE);
	}
	if (flags & 2)
	{
		DWORD unused;
		if (!ClipLMFar(&unused, &pVerts, (int*)&nVerts, &pOut))
			return(FALSE);
	}

	*ppVerts = pVerts;
	*pnVerts = nVerts;
	return(TRUE);
}

// Transforms a polygon (0x24-byte vertices) to the screen, as
// d3d_XFormClipTL in lmclip.cpp does for the 32-byte vertices.
inline BOOL d3d_XFormClipLM(LMVert **ppVerts, DWORD *pnVerts)
{
	LMVert *pVert;
	DWORD i;

	if (!g_ClipFlags)
	{
		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			pVert->rhw = MatVMul_InPlace_H(&g_ViewParams.m_FullTransform, (DVector*)&pVert->x);
			pVert++;
		}
	}
	else
	{
		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			float tx, ty, tz;

			tx = g_ViewParams.m_mView.m[0][0]*pVert->x + g_ViewParams.m_mView.m[0][1]*pVert->y + g_ViewParams.m_mView.m[0][2]*pVert->z + g_ViewParams.m_mView.m[0][3];
			ty = g_ViewParams.m_mView.m[1][0]*pVert->x + g_ViewParams.m_mView.m[1][1]*pVert->y + g_ViewParams.m_mView.m[1][2]*pVert->z + g_ViewParams.m_mView.m[1][3];
			tz = g_ViewParams.m_mView.m[2][0]*pVert->x + g_ViewParams.m_mView.m[2][1]*pVert->y + g_ViewParams.m_mView.m[2][2]*pVert->z + g_ViewParams.m_mView.m[2][3];
			pVert->x = tx;
			pVert->y = ty;
			pVert->z = tz;
			pVert++;
		}

		if (!d3d_ClipLM(g_ClipFlags, ppVerts, pnVerts))
			return(FALSE);

		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			float rhw;

			rhw = 1.0f / pVert->z;
			pVert->rhw = rhw;
			pVert->x = (pVert->x*g_ViewParams.m_ProjXScale + pVert->z*g_ViewParams.m_ProjXAdd) * rhw;
			pVert->y = (pVert->y*g_ViewParams.m_ProjYScale + pVert->z*g_ViewParams.m_ProjYAdd) * rhw;
			pVert->z = (pVert->z*g_ViewParams.m_ProjZScale + g_ViewParams.m_ProjZAdd) * rhw;
			pVert++;
		}
	}

	return(TRUE);
}

// Adds the dynamic lights that touch a polygon to the colors of its
// vertices (the same code as d3d_LightGouraudPoly in drawgouraud.cpp).
inline void d3d_LightLMPoly(LMWorldPoly *pPoly, LMVert *pVerts)
{
	LMVert *pOut;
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
		vLightPos.x = pLight->m_Pos.x;
		vLightPos.y = pLight->m_Pos.y;
		vLightPos.z = pLight->m_Pos.z;
		b = pLight->m_ColorB;
		g = pLight->m_ColorG;
		r = pLight->m_ColorR;
		g_nLightTests++;

		pPlane = pPoly->m_pSurface->m_pPlane;
		dist = vLightPos.x*pPlane->m_Normal.x + vLightPos.y*pPlane->m_Normal.y + vLightPos.z*pPlane->m_Normal.z - pPlane->m_Dist;
		fR = (float)r - (255.0f - (float)r);
		fG = (float)g - (255.0f - (float)g);
		fB = (float)b - (255.0f - (float)b);
		if (0.0f > dist)
			dist = -dist;

		radius = pLight->m_LightRadius;
		if (dist < radius)
		{
			oneOverRadius = 1.0f / radius;
			radiusSqr = radius * radius;

			pOut = pVerts;
			for (i=pPoly->m_nVertices; i; i--)
			{
				vDelta.x = pOut->x - vLightPos.x;
				vDelta.y = pOut->y - vLightPos.y;
				vDelta.z = pOut->z - vLightPos.z;
				distSqr = vDelta.x*vDelta.x + vDelta.y*vDelta.y + vDelta.z*vDelta.z;
				if (radiusSqr > distSqr)
				{
					scale = 1.0f - (float)sqrt(distSqr) * oneOverRadius;
					newR = pOut->r + (long)(fR * scale);
					newG = pOut->g + (long)(fG * scale);
					newB = pOut->b + (long)(fB * scale);

					if (newR > 255) newR = 255; else if (newR < 0) newR = 0;
					if (newG > 255) newG = 255; else if (newG < 0) newG = 0;
					if (newB > 255) newB = 255; else if (newB < 0) newB = 0;

					pOut->g = (BYTE)newG;
					pOut->r = (BYTE)newR;
					pOut->b = (BYTE)newB;
				}

				pOut++;
			}
		}
	}
}

// Calls fn for each polygon of a list. With ppDeferred (not -1), the
// polygons of a surface with SURF_PANTEXTURE go to the list *ppDeferred
// and fn does not draw them. With bFree, it frees the list. TRUE: fn
// gave TRUE for a polygon, or a polygon went to *ppDeferred.
inline BOOL d3d_FlushPolyQueue(DeferredPoly *pList, DrawPolyFn fn, BOOL bFree, DeferredPoly **ppDeferred)
{
	DeferredPoly *pCur, *pNext, *pNew;
	BOOL bRet;

	bRet = FALSE;
	for (pCur=pList; pCur; pCur=pNext)
	{
		pNext = pCur->m_pNext;

		if ((pCur->m_pPoly->m_pSurface->m_Flags & SURF_PANTEXTURE) && ppDeferred != (DeferredPoly**)-1)
		{
			if ((pNew = (DeferredPoly*)sb_Allocate(&g_DeferredPolyBank)) != NULL)
			{
				bRet |= TRUE;
				pNew->m_pPoly = pCur->m_pPoly;
				pNew->m_ClipFlags = pCur->m_ClipFlags;
				pNew->m_pNext = *ppDeferred;
				*ppDeferred = pNew;
			}
		}
		else
		{
			g_ClipFlags = pCur->m_ClipFlags;
			bRet |= fn(pCur->m_pPoly);
		}

		if (bFree)
			sb_Free(&g_DeferredPolyBank, pCur);
	}

	return(bRet);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawPanLMPoly   [0x1002f7b0]
//
//	PURPOSE:	Draws a world polygon with its texture on the current
//				stage and the global pan texture on the other stage. The
//				vertex colors come from the light tables and the dynamic
//				lights.
//
//	RETAIL BUG:	The vertices go to a 64-entry local array without a test
//				of the vertex count.
//
//	NEAR:		2239 bytes, retail 2240. The x87 order of the dynamic light
//				loop (d3d_LightLMPoly) is different: retail loads the light
//				position and 0.0 first and compares with fcomp; ours
//				compares 0.0 from memory (d3d_BindTexture has the pList
//				form, which is the retail code). The
//				spellings that were tried are: the dot product with
//				vLightPos or pLight->m_Pos, each operand order, and the
//				order of the color terms and the sign test.
// ----------------------------------------------------------------------- //

BOOL d3d_DrawPanLMPoly(LMWorldPoly *pPoly)
{
	LMVert verts[64], *pVerts, *pOut;
	LMPolyVert *pVert;
	DWORD i, nVerts;

#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h): no test of the vertex count.
	if (pPoly->m_nVertices > CLIP_MAXVERTS)
		return(FALSE);
#endif

	pVert = pPoly->m_Vertices;
	pOut = verts;
	for (i=pPoly->m_nVertices; i; i--)
	{
		float *pVec = pVert->m_pVec;

		pOut->x = pVec[0];
		pOut->y = pVec[1];
		pOut->z = pVec[2];
		pOut->r = g_LightTableR[pVert->m_ColorR];
		pOut->g = g_LightTableG[pVert->m_ColorG];
		pOut->b = g_LightTableB[pVert->m_ColorB];
		pOut->a = g_CurObjectAlpha;
		d3d_SetUV1(pOut, pVert->m_TexU, pVert->m_TexV);
		pOut->u2 = (g_fPanOffsetX + pVec[0]) * g_fPanScaleX;
		pOut->v2 = (g_fPanOffsetZ + pVec[2]) * g_fPanScaleZ;
		pVert++;
		pOut++;
	}

	pVerts = verts;
	nVerts = pPoly->m_nVertices;
	d3d_LightLMPoly(pPoly, verts);
	if (!d3d_XFormClipLM(&pVerts, &nVerts))
		return(FALSE);

	d3d_BindTexture(pPoly->m_pSurface->m_pTexture, g_CurTextureStage);

	pOut = pVerts;
	i = nVerts;
	while (i--)
	{
		pOut->v1 = pOut->v1 * g_TextureScale[0][1];
		pOut->u1 = g_TextureScale[0][0] * pOut->u1;
		pOut++;
	}

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, LMVERT_FVF, pVerts, nVerts,
		D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawMultiPassPolies   [0x10030070]
//
//	PURPOSE:	Draws the queued texture groups with their lightmaps
//				(d3d_DrawLMPoly). The polygons of a SURF_PANTEXTURE
//				surface are drawn after, with the pan texture. The groups
//				of a fullbrite texture are drawn a second time with only
//				the texture, blended.
//
//	NEAR:		1488 bytes, the same size as retail. With the pList form
//				of d3d_BindTexture (found in Blood II) only one call is
//				different: at SetRenderState(ALPHABLENDENABLE, TRUE)
//				retail loads the method to edx and does "call edx", ours
//				does "call [edx+0x58]".
// ----------------------------------------------------------------------- //

void d3d_DrawMultiPassPolies()
{
	LMVert clipBuffer[LMCLIP_BUFFER];
	PolyGroup *pCur, *pNext, *pDrawn;
	DeferredPoly *pDeferred;
	SharedTexture *pTexture;
	DWORD oldColorOp;

	g_pLMClipBuffer = clipBuffer;
	pDrawn = NULL;
	pDeferred = NULL;

	pCur = g_pPolyGroups;
	while (pCur)
	{
		pNext = pCur->m_pNext;

		if (pCur->m_pPolies)
		{
			if (d3d_GetTextureFullbrite(pCur->m_pPolies->m_pPoly->m_pSurface->m_pTexture, g_CurTextureStage))
			{
				if (d3d_FlushPolyQueue(pCur->m_pPolies, d3d_DrawLMPoly, FALSE, &pDeferred))
				{
					pCur->m_pNext = pDrawn;
					pDrawn = pCur;
					pCur->m_pTexture->m_pGroup = NULL;
					pCur = pNext;
					continue;
				}

				d3d_FreeDeferredPolies(pCur->m_pPolies);
			}
			else
			{
				d3d_FlushPolyQueue(pCur->m_pPolies, d3d_DrawLMPoly, TRUE, &pDeferred);
			}
		}

		pCur->m_pTexture->m_pGroup = NULL;
		sb_Free(&g_PolyGroupBank, pCur);
		pCur = pNext;
	}

	if (pDeferred)
	{
		if (g_pGlobalPan && g_pGlobalPan->m_pTexture)
			d3d_BindTexture(g_pGlobalPan->m_pTexture, g_b1PassLightmaps);

		d3d_SetupPanCoords();
		d3d_FlushPolyQueue(pDeferred, d3d_DrawPanLMPoly, TRUE, (DeferredPoly**)-1);
	}

	if (pDrawn)
	{
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
		g_pD3DDevice->GetTextureStageState(1, D3DTSS_COLOROP, &oldColorOp);
		g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

		for (pCur=pDrawn; pCur; pCur=pNext)
		{
			pNext = pCur->m_pNext;

			if (pCur->m_pPolies && (pTexture = pCur->m_pPolies->m_pPoly->m_pSurface->m_pTexture))
			{
				d3d_BindTexture(pTexture, g_CurTextureStage);
				d3d_FlushPolyQueue(pCur->m_pPolies, d3d_DrawLMOnlyPoly, TRUE, (DeferredPoly**)-1);
			}

			sb_Free(&g_PolyGroupBank, pCur);
		}

		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
		g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLOROP, oldColorOp);
	}

	g_pPolyGroups = NULL;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_QueueLMPoly   [0x10030640]
//
//	PURPOSE:	The world polygon callback for one-pass lightmaps: adds
//				the polygon to the list of its texture.
//
//	RETAIL BUG:	The two sb_Allocate results are not tested for NULL.
// ----------------------------------------------------------------------- //

void d3d_QueueLMPoly(LMWorldPoly *pPoly)
{
	SharedTexture *pTexture;
	PolyGroup *pGroup;
	DeferredPoly *pRef;

	pTexture = pPoly->m_pSurface->m_pTexture;
	pGroup = pTexture->m_pGroup;
	if (!pGroup)
	{
		pGroup = (PolyGroup*)sb_Allocate(&g_PolyGroupBank);
#ifdef LITHTECH_MODERN
		if (!pGroup)
			return;
#endif
		pGroup->m_pTexture = pTexture;
		pTexture->m_pGroup = pGroup;
		pGroup->m_pPolies = NULL;
		pGroup->m_pNext = g_pPolyGroups;
		g_pPolyGroups = pGroup;
	}

	pRef = (DeferredPoly*)sb_Allocate(&g_DeferredPolyBank);
#ifdef LITHTECH_MODERN
	if (!pRef)
		return;
#endif
	pRef->m_pNext = pGroup->m_pPolies;
	pGroup->m_pPolies = pRef;
	pRef->m_pPoly = pPoly;
	pRef->m_ClipFlags = g_ClipFlags;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetLightmapTextureStages   [0x10030700]
//
//	PURPOSE:	Sets the texture stages for one-pass lightmaps: stage 0
//				modulates the texture with the diffuse color, stage 1
//				adds the lightmap (or shows only the lightmap).
// ----------------------------------------------------------------------- //

void d3d_SetLightmapTextureStages()
{
	g_pD3DDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	g_pD3DDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	g_pD3DDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);

	if (g_CV_LightmapsOnly)
	{
		g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
		g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
	}
	else
	{
		g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE);
		g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ResetTextureStages   [0x10030800]
//
//	PURPOSE:	Turns off texture stage 1.
// ----------------------------------------------------------------------- //

void d3d_ResetTextureStages()
{
	g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	g_pD3DDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
}
