// lmworld.cpp -- the world with lightmaps in one pass.
//
// d3d.ren 0x1002cb70 .. 0x1002e000: 4 functions, 5264 bytes.
//
// The world polygons with their lightmaps: the texture groups of the
// one-pass lightmaps (0x1002cb70, 0x1002cf60, 0x1002d440), and one
// polygon with its lightmap on the second texture stage (0x1002d460).
//
// Evidence: 0x1002cf60 has only a register entry (eax), and 0x1002cb70
// calls it there: the file is /Qip and the two functions are in it. The
// clippers that follow (lmclip.cpp) and 0x10030070 (drawlightmaps.cpp)
// call 0x1002d460 through the stack, thus 0x1002d460 has no caller in a
// /Qip file of its own. The pool (.data1 0x1004c130 ..) has the 0.05 and
// 0.5 of 0x1002d460. The end (0x1002e000) is not certain from the pool
// only; the call forms show it.
//
// Related source: PH drawlightmaps.cpp (d3d_DrawLightmapPoly), PH
// drawworld.cpp
//
// Functions (retail address, size, name):
//   0x1002cb70  1008  d3d_DrawLMTexGroups
//   0x1002cf60  1248  d3d_DrawLMTexGroup (static: eax only)
//   0x1002d440    32  d3d_FlushLMTexGroups
//   0x1002d460  2976  d3d_DrawLMPoly
//
// Compiler flags: /Qip (per-file flags in d3d.dsp).


// Includes...

#include "d3d_state.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The view state (common_draw.cpp, 0x3c0 bytes). Only the fields that
// this file uses.
struct ViewParams
{
	BYTE			m_Pad000[0x88];
	float			m_NearZ;			// +0x88 (0x100455a4)
	float			m_Unknown8C;		// +0x8c
	float			m_FarZ;				// +0x90 (0x100455ac)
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
	BYTE			m_Pad234[0x3c0 - 0x234];
};

struct ClipVert;
extern ClipVert		*g_TLVertPool;			// 0x10046018 (d3d_draw.cpp): the transformed world vertices (32 bytes each)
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
	BYTE			m_Pad1C[0x30 - 0x1c];
	char			m_bTranslucent;			// +0x30 (?): draw in the second pass
};

struct LMSurface
{
	BYTE			m_Pad00[0x24];
	DVector			m_LMP;					// +0x24: the lightmap U vector (?)
	DVector			m_LMQ;					// +0x30: the lightmap V vector (?)
	BYTE			m_Pad3C[0x48 - 0x3c];
	SharedTexture	*m_pTexture;			// +0x48
};

// The lightmap texture of a polygon (d3d_texture.cpp (?)).
struct LMTexture
{
	BYTE			m_Pad00[0x08];
	DWORD			m_MemoryUse;			// +0x08
	DWORD			m_FrameCode;			// +0x0c
	BYTE			m_Pad10[0x14 - 0x10];
	LPDIRECT3DTEXTURE2	m_pD3DTexture;		// +0x14
};

// The vertex of a world polygon (0x18 bytes).
struct LMPolyVert
{
	float			*m_pVec;				// +0x00 (x, y, z)
	float			m_TexU, m_TexV;			// +0x04: the texture coordinates
	float			m_LMU, m_LMV;			// +0x0c: the lightmap coordinates (?)
	float			m_Unknown14;			// +0x14
};

struct LMWorldPoly
{
	BYTE			m_Pad00[0x10];
	LMSurface		*m_pSurface;			// +0x10
	BYTE			m_Pad14[0x18 - 0x14];
	void			*m_pLights;				// +0x18: the dynamic lights that touch the polygon
	BYTE			m_Pad1C[0x20 - 0x1c];
	DVector			m_LMOrigin;				// +0x20 (?)
	LMTexture		*m_pLMTexture;			// +0x2c
	BYTE			m_Pad30[0x40 - 0x30];
	WORD			m_nVertices;			// +0x40
	WORD			m_nExtraVertices;		// +0x42
	LMPolyVert		m_Vertices[1];			// +0x44
};

// A polygon to draw (bank g_DeferredPolyBank, 0x18 bytes).
struct DeferredPoly
{
	LMWorldPoly		*m_pPoly;				// +0x00
	DWORD			m_iVert;				// +0x04: the first vertex in g_TLVertPool
	DWORD			m_nVerts;				// +0x08
	DWORD			m_bTransform;			// +0x0c: 0: the vertices are in g_TLVertPool
	DWORD			m_ClipFlags;			// +0x10
	DeferredPoly		*m_pNext;				// +0x14
};

// The polygons of one texture (bank g_PolyGroupBank).
struct PolyGroup
{
	SharedTexture	*m_pTexture;			// +0x00
	DeferredPoly		*m_pPolies;				// +0x04
	PolyGroup		*m_pNext;				// +0x08
};

extern PolyGroup	*g_pPolyGroups;		// 0x10045fb8 (d3d_draw.cpp (?))
extern StructBank	g_PolyGroupBank;		// 0x10045fbc (d3d_draw.cpp (?))
extern StructBank	g_DeferredPolyBank;		// 0x10045fd8 (d3d_draw.cpp (?))
extern DWORD		g_nTLVertPool14;				// 0x10046014 (d3d_draw.cpp (?))

void	d3d_FreeDeferredPolies(DeferredPoly *pRef);					// 0x100113b0 (d3d_draw.cpp)
struct WorldPoly;
void	d3d_DeferPoly(WorldPoly *pPoly);							// 0x10010900 (d3d_draw.cpp): the draw without the lightmap
int		d3d_UpdateLightmap(LMWorldPoly *pPoly);						// 0x10019730 (d3d_texture.cpp)

// The model clippers (drawmodel_tri.cpp): 32-byte vertices.
int		ClipNear(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10005f20
int		ClipLeft(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x100061f0
int		ClipTop(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x100064c0
int		ClipRight(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006780
int		ClipBottom(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006a40
int		ClipFar(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006d10


// Finds the render data of a texture for a texture stage. The same code
// is in other files: these are inline functions of a header
// (d3d_texture.h (?)). drawsprite.cpp has the same shape.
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


// Globals...

LMVert			*g_pLMClipBuffer;		// 0x10047f10: the clip output of the lightmapped polygons


// Inline functions...

// Sets the coordinates of the first texture of a vertex.
inline void d3d_SetUV1(LMVert *pVert, float u, float v)
{
	pVert->u1 = u;
	pVert->v1 = v;
}

// Sets the scaled texture coordinates of a vertex (the last loop of
// d3d_DrawLMPoly).
inline void d3d_ScaleUV1(LMVert *pVert, float v, float u)
{
	pVert->u1 = u;
	pVert->v1 = v;
}


// The clippers of the 0x24-byte vertices (lmclip.cpp).
int ClipLMNear(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);		// 0x1002e000
int ClipLMLeft(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);		// 0x1002e340
int ClipLMTop(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);		// 0x1002e690
int ClipLMRight(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);		// 0x1002e9e0
int ClipLMBottom(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);	// 0x1002ed30
int ClipLMFar(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);		// 0x1002f080


// Functions...

static void d3d_DrawLMTexGroup(PolyGroup *pGroup);


// Gives the vertices of a polygon to draw: with g_CV_FixTJunc, the extra
// vertices (that fix the T-junctions) (?).
inline void d3d_GetPolyVerts(LMWorldPoly *pPoly, LMPolyVert **ppVert, DWORD *pnVerts)
{
	if (g_CV_FixTJunc)
	{
		*ppVert = &pPoly->m_Vertices[pPoly->m_nVertices];
		*pnVerts = pPoly->m_nExtraVertices;
	}
	else
	{
		*ppVert = pPoly->m_Vertices;
		*pnVerts = pPoly->m_nVertices;
	}
}


// Sets the texture coordinates of a TL vertex.
inline void d3d_SetTLVertUV(D3DTLVERTEX *pVert, float tu, float tv)
{
	pVert->tu = tu;
	pVert->tv = tv;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawLMTexGroups   [0x1002cb70]
//
//	PURPOSE:	Draws the queued polygons of one-pass lightmaps, one
//				texture at a time. The translucent textures are drawn last.
//
//	NEAR:		1024 bytes, retail 1008 (the same instruction count).
//				Retail puts a d3d_FreeDeferredPolies call after each
//				d3d_BindTexture block. Ours merges these calls into one
//				block. Some registers are different (esi and ebx).
// Also tried: the bind test as "if (d3d_BindTexture()) {...} else free".
// ----------------------------------------------------------------------- //

void d3d_DrawLMTexGroups()
{
	DWORD oldAlphaBlend;
	PolyGroup *pGroup, *pNext, *pPass2;

	g_pD3DDevice->GetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, &oldAlphaBlend);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
	if (g_CV_Saturate)
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_DESTCOLOR);
	else
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_ZERO);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_SRCCOLOR);

	pPass2 = NULL;
	pGroup = g_pPolyGroups;
	while (pGroup)
	{
		pNext = pGroup->m_pNext;

		if (g_CV_LightmapsOnly)
		{
			d3d_FreeDeferredPolies(pGroup->m_pPolies);
		}
		else if (pGroup->m_pPolies)
		{
			if (!d3d_BindTexture(pGroup->m_pPolies->m_pPoly->m_pSurface->m_pTexture, g_CurTextureStage))
			{
				d3d_FreeDeferredPolies(pGroup->m_pPolies);
			}
			else if (((TextureData*)g_pCurTexture[g_CurTextureStage])->m_pSharedTexture->m_bTranslucent)
			{
				pGroup->m_pNext = pPass2;
				pPass2 = pGroup;
				pGroup = pNext;
				continue;
			}
			else
			{
				d3d_DrawLMTexGroup(pGroup);
			}
		}

		pGroup->m_pTexture->m_pGroup = NULL;
		sb_Free(&g_PolyGroupBank, pGroup);
		pGroup = pNext;
	}

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);

	for (pGroup = pPass2; pGroup; pGroup = pNext)
	{
		pNext = pGroup->m_pNext;

		if (!d3d_BindTexture(pGroup->m_pPolies->m_pPoly->m_pSurface->m_pTexture, g_CurTextureStage))
			d3d_FreeDeferredPolies(pGroup->m_pPolies);
		else
			d3d_DrawLMTexGroup(pGroup);

		pGroup->m_pTexture->m_pGroup = NULL;
		sb_Free(&g_PolyGroupBank, pGroup);
	}

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, oldAlphaBlend);
	g_nTLVertPool14 = 0;
	g_pPolyGroups = NULL;
}

// Clips a polygon (32-byte vertices) to the planes in flags, into the
// clip scratch buffer. FALSE: nothing is left.
inline BOOL d3d_ClipTL(DWORD flags, D3DTLVERTEX **ppVerts, DWORD *pnVerts)
{
	DWORD nVerts;
	D3DTLVERTEX *pVerts, *pOut;

	pOut = (D3DTLVERTEX*)g_pClipScratch;
	pVerts = *ppVerts;
	nVerts = *pnVerts;
	if (flags & 1)
	{
		DWORD unused;
		if (!ClipNear(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}
	if (flags & 4)
	{
		DWORD unused;
		if (!ClipLeft(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}
	if (flags & 8)
	{
		DWORD unused;
		if (!ClipTop(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}
	if (flags & 0x10)
	{
		DWORD unused;
		if (!ClipRight(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}
	if (flags & 0x20)
	{
		DWORD unused;
		if (!ClipBottom(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}
	if (flags & 2)
	{
		DWORD unused;
		if (!ClipFar(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}

	*ppVerts = pVerts;
	*pnVerts = nVerts;
	return(TRUE);
}

// Transforms a polygon (32-byte vertices) to the screen. With clip
// planes, it transforms it to the view, clips it and projects it. FALSE:
// the polygon is clipped away.
inline BOOL d3d_XFormClipTL(D3DTLVERTEX **ppVerts, DWORD *pnVerts)
{
	D3DTLVERTEX *pVert;
	DWORD i;

	if (!g_ClipFlags)
	{
		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			pVert->rhw = MatVMul_InPlace_H(&g_ViewParams.m_FullTransform, (DVector*)&pVert->sx);
			pVert++;
		}
	}
	else
	{
		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			float tx, ty, tz;

			tx = g_ViewParams.m_mView.m[0][0]*pVert->sx + g_ViewParams.m_mView.m[0][1]*pVert->sy + g_ViewParams.m_mView.m[0][2]*pVert->sz + g_ViewParams.m_mView.m[0][3];
			ty = g_ViewParams.m_mView.m[1][0]*pVert->sx + g_ViewParams.m_mView.m[1][1]*pVert->sy + g_ViewParams.m_mView.m[1][2]*pVert->sz + g_ViewParams.m_mView.m[1][3];
			tz = g_ViewParams.m_mView.m[2][0]*pVert->sx + g_ViewParams.m_mView.m[2][1]*pVert->sy + g_ViewParams.m_mView.m[2][2]*pVert->sz + g_ViewParams.m_mView.m[2][3];
			pVert->sx = tx;
			pVert->sy = ty;
			pVert->sz = tz;
			pVert++;
		}

		if (!d3d_ClipTL(g_ClipFlags, ppVerts, pnVerts))
			return(FALSE);

		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			float rhw;

			rhw = 1.0f / pVert->sz;
			pVert->rhw = rhw;
			pVert->sx = (pVert->sx*g_ViewParams.m_ProjXScale + pVert->sz*g_ViewParams.m_ProjXAdd) * rhw;
			pVert->sy = (pVert->sy*g_ViewParams.m_ProjYScale + pVert->sz*g_ViewParams.m_ProjYAdd) * rhw;
			pVert->sz = (pVert->sz*g_ViewParams.m_ProjZScale + g_ViewParams.m_ProjZAdd) * rhw;
			pVert++;
		}
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawLMTexGroup   [0x1002cf60]
//
//	PURPOSE:	Draws the polygons of one texture group and frees their
//				references. The vertices get the lightmap coordinates.
//
//	d3d_SetTLVertUV keeps the vertex pointer in a register for the
//	two stores (retail does not load pVerts again between them).
// ----------------------------------------------------------------------- //

static void d3d_DrawLMTexGroup(PolyGroup *pGroup)
{
	D3DTLVERTEX verts[80];
	D3DTLVERTEX *pBase, *pVerts, *pOut, *pWorld;
	DeferredPoly *pRef, *pNext;
	LMWorldPoly *pPoly;
	LMPolyVert *pVert;
	DWORD nVerts, i;
	float tu, tv;

	pBase = verts;
	for (pRef = pGroup->m_pPolies; pRef; pRef = pNext)
	{
		pNext = pRef->m_pNext;
		pPoly = pRef->m_pPoly;

		d3d_GetPolyVerts(pPoly, &pVert, &nVerts);
#ifdef LITHTECH_MODERN
		// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
		if (nVerts > CLIP_MAXVERTS)
			continue;
#endif

		if (pRef->m_bTransform)
		{
			pVerts = pBase;
			i = nVerts;
			while (i--)
			{
				pVerts->sx = pVert->m_pVec[0];
				pVerts->sy = pVert->m_pVec[1];
				pVerts->sz = pVert->m_pVec[2];
				tv = g_TextureScale[0][1] * pVert->m_TexV;
				tu = pVert->m_TexU * g_TextureScale[0][0];
				d3d_SetTLVertUV(pVerts, tu, tv);
				pVerts->color = 0xFFFFFFFF;
				pVert++;
				pVerts++;
			}

			pVerts = pBase;
			g_ClipFlags = pRef->m_ClipFlags;
			if (d3d_XFormClipTL(&pVerts, &nVerts))
			{
				g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
					D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
			}
		}
		else
		{
			pWorld = (D3DTLVERTEX*)&((BYTE*)g_TLVertPool)[pRef->m_iVert << 5];
			pOut = pWorld;
			i = pRef->m_nVerts;
			while (i--)
			{
				tv = g_TextureScale[0][1] * pVert->m_TexV;
				tu = pVert->m_TexU * g_TextureScale[0][0];
				pOut->color = 0xFFFFFFFF;
				d3d_SetTLVertUV(pOut, tu, tv);
				pVert++;
				pOut++;
			}

			g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pWorld,
				pRef->m_nVerts, D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
		}

		sb_Free(&g_DeferredPolyBank, pRef);
	}
}

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FlushLMTexGroups   [0x1002d440]
// ----------------------------------------------------------------------- //

void d3d_FlushLMTexGroups()
{
	if (g_pPolyGroups)
		d3d_DrawLMTexGroups();
}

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
// d3d_XFormClipTL does for the 32-byte vertices.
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


// Sets the lightmap texture of a polygon on the lightmap texture stage.
// FALSE: the polygon has no lightmap texture (then it draws the polygon
// without the lightmap).
inline BOOL d3d_SetPolyLMTexture(LMWorldPoly *pPoly)
{
	LMTexture *pTexture;

	pTexture = pPoly->m_pLMTexture;
	if (pTexture)
	{
		if (pTexture != (LMTexture*)g_pCurTexture[g_b1PassLightmaps])
		{
			if (pTexture->m_FrameCode != g_CurFrameCode)
			{
				g_pStruct->m_nPolysDrawn += pTexture->m_MemoryUse;
				pTexture->m_FrameCode = g_CurFrameCode;
			}

			g_pD3DDevice->SetTexture(g_b1PassLightmaps, pTexture->m_pD3DTexture);
			g_pCurTexture[g_b1PassLightmaps] = pTexture;
		}

		return(TRUE);
	}

	d3d_DeferPoly((WorldPoly*)pPoly);
	return(FALSE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawLMPoly   [0x1002d460]
//
//	PURPOSE:	Draws a world polygon with its lightmap in one pass (two
//				texture stages). FALSE: the polygon is not drawn.
//
//	RETAIL BUG:	The vertices go to a 64-entry local array without a test
//				of the vertex count.
//
//	NEAR:		2976 bytes, the same as retail, and the same instructions.
//				Only the stack places of pVerts and nVerts are exchanged
//				(retail: pVerts at ebp-0x88, nVerts at ebp-0x84). Tried:
//				the order of the declarations, the order of the two
//				assignments, int nVerts, the load order in
//				d3d_XFormClipLM. The forms that made the rest the same:
//				the local pScale for the scale loop, the pList form of
//				d3d_BindTexture, the u2 dot product in x, y, z order, and
//				u before v in d3d_SetUV1 (icl stores v first, as retail).
// ----------------------------------------------------------------------- //

BOOL d3d_DrawLMPoly(LMWorldPoly *pPoly)
{
	LMVert verts[64];
	float *pScale;
	LMVert *pBase, *pOut;
	LMPolyVert *pVert;
	LMVert *pVerts;
	DWORD nVerts;
	DWORD i;
	int j;

#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h): no test of the vertex count.
	if (pPoly->m_nVertices > CLIP_MAXVERTS)
		return(FALSE);
#endif

	pBase = verts;
	pOut = pBase;
	pVert = pPoly->m_Vertices;
	for (i=pPoly->m_nVertices; i; i--)
	{
		float *pVec = pVert->m_pVec;

		pOut->x = pVec[0];
		pOut->y = pVec[1];
		pOut->z = pVec[2];
		pOut->color = g_LMColor;
		d3d_SetUV1(pOut, pVert->m_TexU, pVert->m_TexV);
		pOut->u2 = pVert->m_LMU;
		pOut->v2 = pVert->m_LMV;
		pOut++;
		pVert++;
	}

	pVerts = pBase;
	nVerts = pPoly->m_nVertices;
	if (!d3d_XFormClipLM(&pVerts, &nVerts))
		return(FALSE);

	if (pPoly->m_pLights)
	{
		if (d3d_UpdateLightmap(pPoly))
		{
			if (pVerts == pBase)
			{
				// Not clipped: set the lightmap coordinates.
				pOut = pVerts;
				pVert = pPoly->m_Vertices;
				for (j=nVerts; j > 0; j--)
				{
					DVector d;

					d.x = pVert->m_pVec[0] - pPoly->m_LMOrigin.x;
					d.y = pVert->m_pVec[1] - pPoly->m_LMOrigin.y;
					d.z = pVert->m_pVec[2] - pPoly->m_LMOrigin.z;
					pOut->u2 = ((d.x*pPoly->m_pSurface->m_LMP.x + d.y*pPoly->m_pSurface->m_LMP.y + d.z*pPoly->m_pSurface->m_LMP.z) * 0.05f + 0.5f) * g_TextureScale[1][0];
					pOut->v2 = ((pPoly->m_pSurface->m_LMQ.z*d.z + pPoly->m_pSurface->m_LMQ.y*d.y + d.x*pPoly->m_pSurface->m_LMQ.x) * 0.05f + 0.5f) * g_TextureScale[1][1];
					pOut++;
					pVert++;
				}
			}
			else
			{
				// Clipped: make the vertices again with the lightmap
				// coordinates, and clip them again.
				pVerts = pBase;
				nVerts = pPoly->m_nVertices;
				pOut = verts;
				pVert = pPoly->m_Vertices;
				for (j=nVerts; j > 0; j--)
				{
					DVector d;

					pOut->x = pVert->m_pVec[0];
					pOut->y = pVert->m_pVec[1];
					pOut->z = pVert->m_pVec[2];
					pOut->color = g_LMColor;
					d3d_SetUV1(pOut, pVert->m_TexU, pVert->m_TexV);
					d.x = pVert->m_pVec[0] - pPoly->m_LMOrigin.x;
					d.y = pVert->m_pVec[1] - pPoly->m_LMOrigin.y;
					d.z = pVert->m_pVec[2] - pPoly->m_LMOrigin.z;
					pOut->u2 = ((d.x*pPoly->m_pSurface->m_LMP.x + d.y*pPoly->m_pSurface->m_LMP.y + d.z*pPoly->m_pSurface->m_LMP.z) * 0.05f + 0.5f) * g_TextureScale[1][0];
					pOut->v2 = ((pPoly->m_pSurface->m_LMQ.z*d.z + pPoly->m_pSurface->m_LMQ.y*d.y + d.x*pPoly->m_pSurface->m_LMQ.x) * 0.05f + 0.5f) * g_TextureScale[1][1];
					pOut++;
					pVert++;
				}

				if (!d3d_XFormClipLM(&pVerts, &nVerts))
					return(FALSE);
			}
		}
		else if (!d3d_SetPolyLMTexture(pPoly))
		{
			return(FALSE);
		}
	}
	else if (!d3d_SetPolyLMTexture(pPoly))
	{
		return(FALSE);
	}

	d3d_BindTexture(pPoly->m_pSurface->m_pTexture, g_CurTextureStage);

	pScale = g_TextureScale[0];
	pOut = pVerts;
	i = nVerts;
	while (i--)
	{
		d3d_ScaleUV1(pOut, pOut->v1 * pScale[1], pScale[0] * pOut->u1);
		pOut++;
	}

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX2,
		pVerts, nVerts, D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
	++g_nWorldPoliesDrawn;
	return(TRUE);
}
