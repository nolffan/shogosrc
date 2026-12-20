// lmworld.cpp -- the world with lightmaps.
//
// d3d.ren 0x1002cb70 .. 0x10030840: 16 functions, 15568 bytes.
//
// The world with lightmaps: 0x1002cb70, 0x1002cf60, 0x1002d440,
// 0x1002d460, six polygon clippers 0x1002e000 .. 0x1002f080, 0x1002f3c0,
// 0x1002f7b0, 0x10030070, 0x10030640, 0x10030700, 0x10030800.
//
// Evidence: The call graph and the .bss order. The end (0x10030840) is
// not certain.
//
// Related source: PH drawlightmaps.cpp, drawworld.cpp
//
// Functions (retail address, size, probable name):
//   0x1002cb70  1008  ?
//   0x1002cf60  1248  ?
//   0x1002d440    32  ?
//   0x1002d460  2976  ?
//   0x1002e000   832  ClipLMNear
//   0x1002e340   848  ?
//   0x1002e690   848  ?
//   0x1002e9e0   848  ?
//   0x1002ed30   848  ?
//   0x1002f080   832  ?
//   0x1002f3c0  1008  ?
//   0x1002f7b0  2240  ?
//   0x10030070  1488  d3d_DrawMultiPassPolies (not written; stub)
//   0x10030640   192  ?
//   0x10030700   256  ?
//   0x10030800    64  ?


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
	void			*m_pLightmapData;		// +0x18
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


// Binds a texture to the current texture stage. The same code is in
// other files: it is an inline function of a header (d3d_texture.h (?)).
inline BOOL d3d_BindTexture(SharedTexture *pTexture, DWORD stage)
{
	TextureData *pData, *pFirst;

	if (pTexture->m_pRenderData)
	{
		for (pData=pTexture->m_pRenderData; pData; pData=pData->m_pNext)
		{
			if (pData->m_Stage == (BYTE)stage)
				break;
		}

		if (pData)
		{
			if (pData == (TextureData*)g_pCurTexture[stage])
				return(TRUE);

			goto Bind;
		}
	}

	pFirst = pTexture->m_pRenderData;
	if (!pFirst)
	{
		pData = (TextureData*)d3d_SetTexture(pTexture, stage, FALSE);
		if (!pData)
			return(FALSE);
	}
	else
	{
		pData = (TextureData*)d3d_SetTexture(pTexture, stage, TRUE);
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
	g_TextureScale[pData->m_Stage][0] = pData->m_UScale;
	g_TextureScale[pData->m_Stage][1] = pData->m_VScale;
	++g_nTextureBinds;
	return(TRUE);
}


// Globals...

D3DTLVERTEX		*g_pLMClipBuffer;		// 0x10047f10: the clip output of the lightmapped polygons (?)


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


// Functions...

static void d3d_DrawLMTexGroup(PolyGroup *pGroup);
int ClipLMNear(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);
int ClipLMLeft(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);
int ClipLMTop(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);
int ClipLMRight(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);
int ClipLMBottom(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);
int ClipLMFar(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut);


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


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawLMTexGroups   [0x1002cb70]
//
//	PURPOSE:	Draws the queued polygons of one-pass lightmaps, one
//				texture at a time. The translucent textures are drawn last.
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
	for (pGroup = g_pPolyGroups; pGroup; pGroup = pNext)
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
				continue;
			}
			else
			{
				d3d_DrawLMTexGroup(pGroup);
			}
		}

		pGroup->m_pTexture->m_pGroup = NULL;
		sb_Free(&g_PolyGroupBank, pGroup);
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

// Transforms a polygon to the screen. With clip planes, it transforms it
// to the view, clips it and projects it. FALSE: the polygon is clipped
// away. The same code is in d3d_DrawLMPoly with the 0x24-byte vertices.
inline BOOL d3d_XFormClipTL(D3DTLVERTEX **ppVerts, DWORD *pnVerts)
{
	D3DTLVERTEX *pVert, *pClipVerts, *pClipBuf;
	DWORD i, nClipVerts;

	pVert = *ppVerts;
	if (!g_ClipFlags)
	{
		for (i=*pnVerts; i; i--)
		{
			pVert->rhw = MatVMul_InPlace_H(&g_ViewParams.m_FullTransform, (DVector*)&pVert->sx);
			pVert++;
		}
	}
	else
	{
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

		pClipVerts = *ppVerts;
		nClipVerts = *pnVerts;
		pClipBuf = (D3DTLVERTEX*)g_pClipScratch;
		if (g_ClipFlags & 1)
		{
			DWORD unused;
			if (!ClipNear(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}
		if (g_ClipFlags & 4)
		{
			DWORD unused;
			if (!ClipLeft(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}
		if (g_ClipFlags & 8)
		{
			DWORD unused;
			if (!ClipTop(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}
		if (g_ClipFlags & 0x10)
		{
			DWORD unused;
			if (!ClipRight(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}
		if (g_ClipFlags & 0x20)
		{
			DWORD unused;
			if (!ClipBottom(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}
		if (g_ClipFlags & 2)
		{
			DWORD unused;
			if (!ClipFar(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}

		*pnVerts = nClipVerts;
		*ppVerts = pClipVerts;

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
// ----------------------------------------------------------------------- //

static void d3d_DrawLMTexGroup(PolyGroup *pGroup)
{
	D3DTLVERTEX verts[80];
	D3DTLVERTEX *pBase, *pVerts, *pOut, *pWorld;
	DeferredPoly *pRef, *pNext;
	LMWorldPoly *pPoly;
	LMPolyVert *pVert;
	DWORD nVerts, i;

	pBase = verts;
	for (pRef = pGroup->m_pPolies; pRef; pRef = pNext)
	{
		pNext = pRef->m_pNext;
		pPoly = pRef->m_pPoly;

		d3d_GetPolyVerts(pPoly, &pVert, &nVerts);

		if (pRef->m_bTransform)
		{
			pVerts = pBase;
			i = nVerts;
			while (i--)
			{
				pVerts->sx = pVert->m_pVec[0];
				pVerts->sy = pVert->m_pVec[1];
				pVerts->sz = pVert->m_pVec[2];
				pVerts->tv = g_TextureScale[0][1] * pVert->m_TexV;
				pVerts->tu = pVert->m_TexU * g_TextureScale[0][0];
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
				pOut->color = 0xFFFFFFFF;
				pOut->tv = g_TextureScale[0][1] * pVert->m_TexV;
				pOut->tu = pVert->m_TexU * g_TextureScale[0][0];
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

// The same as d3d_XFormClipTL, for the 0x24-byte vertices.
inline BOOL d3d_XFormClipLM(LMVert **ppVerts, DWORD *pnVerts)
{
	LMVert *pVert, *pClipVerts, *pClipBuf;
	DWORD i, nClipVerts, flags;

	pVert = *ppVerts;
	if (!g_ClipFlags)
	{
		for (i=*pnVerts; i; i--)
		{
			pVert->rhw = MatVMul_InPlace_H(&g_ViewParams.m_FullTransform, (DVector*)&pVert->x);
			pVert++;
		}
	}
	else
	{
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

		flags = g_ClipFlags;
		pClipBuf = g_pLMClipBuffer;
		pClipVerts = *ppVerts;
		nClipVerts = *pnVerts;
		if (flags & 1)
		{
			DWORD unused;
			if (!ClipLMNear(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}
		if (flags & 4)
		{
			DWORD unused;
			if (!ClipLMLeft(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}
		if (flags & 8)
		{
			DWORD unused;
			if (!ClipLMTop(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}
		if (flags & 0x10)
		{
			DWORD unused;
			if (!ClipLMRight(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}
		if (flags & 0x20)
		{
			DWORD unused;
			if (!ClipLMBottom(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}
		if (flags & 2)
		{
			DWORD unused;
			if (!ClipLMFar(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
				return(FALSE);
		}

		*pnVerts = nClipVerts;
		*ppVerts = pClipVerts;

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
	if (!pTexture)
	{
		d3d_DeferPoly((WorldPoly*)pPoly);
		return(FALSE);
	}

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


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawLMPoly   [0x1002d460]
//
//	PURPOSE:	Draws a world polygon with its lightmap in one pass (two
//				texture stages). FALSE: the polygon is not drawn.
// ----------------------------------------------------------------------- //

BOOL d3d_DrawLMPoly(LMWorldPoly *pPoly)
{
	LMVert verts[64];
	LMVert *pBase, *pOut;
	LMPolyVert *pPolyVerts, *pVert;
	DWORD nVerts;
	LMVert *pVerts;
	DWORD i;
	int j;

	pBase = verts;
	pPolyVerts = &pPoly->m_Vertices[0];

	pOut = pBase;
	pVert = pPolyVerts;
	for (i=pPoly->m_nVertices; i; i--)
	{
		float *pVec = pVert->m_pVec;

		pOut->x = pVec[0];
		pOut->y = pVec[1];
		pOut->z = pVec[2];
		pOut->color = g_LMColor;
		pOut->v1 = pVert->m_TexV;
		pOut->u1 = pVert->m_TexU;
		pOut->u2 = pVert->m_LMU;
		pOut->v2 = pVert->m_LMV;
		pOut++;
		pVert++;
	}

	pVerts = pBase;
	nVerts = pPoly->m_nVertices;
	if (!d3d_XFormClipLM(&pVerts, &nVerts))
		return(FALSE);

	if (!pPoly->m_pLightmapData)
	{
		if (!d3d_SetPolyLMTexture(pPoly))
			return(FALSE);
	}
	else if (!d3d_UpdateLightmap(pPoly))
	{
		if (!d3d_SetPolyLMTexture(pPoly))
			return(FALSE);
	}
	else if (pVerts == pBase)
	{
		// Not clipped: set the lightmap coordinates.
		pOut = pVerts;
		pVert = pPolyVerts;
		for (j=nVerts; j > 0; j--)
		{
			DVector d;

			d.x = pVert->m_pVec[0] - pPoly->m_LMOrigin.x;
			d.y = pVert->m_pVec[1] - pPoly->m_LMOrigin.y;
			d.z = pVert->m_pVec[2] - pPoly->m_LMOrigin.z;
			pOut->u2 = ((d.y*pPoly->m_pSurface->m_LMP.y + d.x*pPoly->m_pSurface->m_LMP.x + d.z*pPoly->m_pSurface->m_LMP.z) * 0.05f + 0.5f) * g_TextureScale[1][0];
			pOut->v2 = g_TextureScale[1][1] * ((pPoly->m_pSurface->m_LMQ.z*d.z + pPoly->m_pSurface->m_LMQ.y*d.y + d.x*pPoly->m_pSurface->m_LMQ.x) * 0.05f + 0.5f);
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
		pVert = pPolyVerts;
		for (j=nVerts; j > 0; j--)
		{
			DVector d;

			pOut->x = pVert->m_pVec[0];
			pOut->y = pVert->m_pVec[1];
			pOut->z = pVert->m_pVec[2];
			pOut->color = g_LMColor;
			pOut->u1 = pVert->m_TexU;
			pOut->v1 = pVert->m_TexV;
			d.x = pVert->m_pVec[0] - pPoly->m_LMOrigin.x;
			d.y = pVert->m_pVec[1] - pPoly->m_LMOrigin.y;
			d.z = pVert->m_pVec[2] - pPoly->m_LMOrigin.z;
			pOut->u2 = ((d.y*pPoly->m_pSurface->m_LMP.y + d.x*pPoly->m_pSurface->m_LMP.x + d.z*pPoly->m_pSurface->m_LMP.z) * 0.05f + 0.5f) * g_TextureScale[1][0];
			pOut->v2 = g_TextureScale[1][1] * ((pPoly->m_pSurface->m_LMQ.z*d.z + pPoly->m_pSurface->m_LMQ.y*d.y + d.x*pPoly->m_pSurface->m_LMQ.x) * 0.05f + 0.5f);
			pOut++;
			pVert++;
		}

		if (!d3d_XFormClipLM(&pVerts, &nVerts))
			return(FALSE);
	}

	d3d_BindTexture(pPoly->m_pSurface->m_pTexture, g_CurTextureStage);

	pOut = pVerts;
	i = nVerts;
	while (i--)
	{
		pOut->u1 = g_TextureScale[0][0] * pOut->u1;
		pOut->v1 = pOut->v1 * g_TextureScale[0][1];
		pOut++;
	}

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX2,
		pVerts, nVerts, D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
	++g_nWorldPoliesDrawn;
	return(TRUE);
}

// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMNear   [0x1002e000]
//
//	PURPOSE:	Clips a polygon to the near plane.
// ----------------------------------------------------------------------- //

int ClipLMNear(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[50];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (pV->z >= g_ViewParams.m_NearZ);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = (g_ViewParams.m_NearZ - pPrev->z) / (pCur->z - pPrev->z);
				pDest = *ppOut;
				pDest->x = (pCur->x - pPrev->x) * t + pPrev->x;
				pDest->y = (pCur->y - pPrev->y) * t + pPrev->y;
				pDest->z = g_ViewParams.m_NearZ;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMLeft   [0x1002e340]
//
//	PURPOSE:	Clips a polygon to the left plane (x = -z).
// ----------------------------------------------------------------------- //

int ClipLMLeft(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[50];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (-pV->z < pV->x);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = -(pPrev->z + pPrev->x) / ((pCur->x - pPrev->x) + pCur->z - pPrev->z);
				pDest = *ppOut;
				pDest->y = (pCur->y - pPrev->y) * t + pPrev->y;
				pDest->z = (pCur->z - pPrev->z) * t + pPrev->z;
				pDest->x = -pDest->z;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMTop   [0x1002e690]
//
//	PURPOSE:	Clips a polygon to the plane y = z.
// ----------------------------------------------------------------------- //

int ClipLMTop(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[50];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (pV->y < pV->z);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = -(pPrev->y - pPrev->z) / ((pCur->y - pPrev->y) - pCur->z + pPrev->z);
				pDest = *ppOut;
				pDest->x = (pCur->x - pPrev->x) * t + pPrev->x;
				pDest->z = (pCur->z - pPrev->z) * t + pPrev->z;
				pDest->y = pDest->z;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMRight   [0x1002e9e0]
//
//	PURPOSE:	Clips a polygon to the plane x = z.
// ----------------------------------------------------------------------- //

int ClipLMRight(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[50];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (pV->x < pV->z);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = -(pPrev->x - pPrev->z) / ((pCur->x - pPrev->x) - pCur->z + pPrev->z);
				pDest = *ppOut;
				pDest->y = (pCur->y - pPrev->y) * t + pPrev->y;
				pDest->z = (pCur->z - pPrev->z) * t + pPrev->z;
				pDest->x = pDest->z;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMBottom   [0x1002ed30]
//
//	PURPOSE:	Clips a polygon to the plane y = -z.
// ----------------------------------------------------------------------- //

int ClipLMBottom(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[50];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (-pV->z < pV->y);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = -(pPrev->z + pPrev->y) / ((pCur->y - pPrev->y) + pCur->z - pPrev->z);
				pDest = *ppOut;
				pDest->x = (pCur->x - pPrev->x) * t + pPrev->x;
				pDest->z = (pCur->z - pPrev->z) * t + pPrev->z;
				pDest->y = -pDest->z;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMFar   [0x1002f080]
//
//	PURPOSE:	Clips a polygon to the far plane.
// ----------------------------------------------------------------------- //

int ClipLMFar(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[50];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (pV->z <= g_ViewParams.m_FarZ);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = (g_ViewParams.m_FarZ - pPrev->z) / (pCur->z - pPrev->z);
				pDest = *ppOut;
				pDest->x = (pCur->x - pPrev->x) * t + pPrev->x;
				pDest->y = (pCur->y - pPrev->y) * t + pPrev->y;
				pDest->z = g_ViewParams.m_FarZ;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// STUBS for the link test only. Remove each one when its function is
// written. The multi-pass draw: 0x10030070 calls 0x1002f7b0, which calls
// 0x1002f3c0. d3d_DrawWorldPolies (d3d_draw.cpp, 0x10011a5f) calls
// 0x10030070.

void d3d_DrawMultiPassPolies() {}		// 0x10030070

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


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_QueueLMPoly   [0x10030640]
//
//	PURPOSE:	The world polygon callback for one-pass lightmaps: adds
//				the polygon to the list of its texture.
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
		pGroup->m_pTexture = pTexture;
		pTexture->m_pGroup = pGroup;
		pGroup->m_pPolies = NULL;
		pGroup->m_pNext = g_pPolyGroups;
		g_pPolyGroups = pGroup;
	}

	pRef = (DeferredPoly*)sb_Allocate(&g_DeferredPolyBank);
	pRef->m_pNext = pGroup->m_pPolies;
	pGroup->m_pPolies = pRef;
	pRef->m_pPoly = pPoly;
	pRef->m_ClipFlags = g_ClipFlags;
}
