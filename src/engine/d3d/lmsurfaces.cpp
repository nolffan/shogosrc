// lmsurfaces.cpp -- the lightmap pass of the two-pass lightmapped world.
//
// d3d.ren 0x1002b9f0 .. 0x1002cb70: 2 functions, 4480 bytes.
//
// A world polygon with a lightmap is drawn in two passes when the device
// cannot do the lightmap in one pass. This file draws the lightmap pass
// at once (0x1002bc20) and queues the polygon on the texture group of its
// texture. lmworld.cpp (d3d_DrawLMTexGroups) draws the texture pass later.
// 0x1002b9f0 transforms and clips the vertices with the view that it gets.
//
// Evidence: A new pool starts at 0x1002b9f0 (0x1004c100 .. 0x1004c10f).
// Only 0x1002bc20 calls 0x1002b9f0. d3d_SetDrawFunctions (d3d_draw.cpp)
// gives 0x1002bc20 as the draw function of the lightmapped polygons.
// 0x1002b900 is a function of lmpaging.cpp (the stand-in had it here).
// 0x1002bcdc (in the function list) is a label in 0x1002bc20.
//
// Related source: none (PH lmsurfaces.cpp is another module).
//
// Functions (retail address, size, name):
//   0x1002b9f0   560  d3d_XFormClipView
//   0x1002bc20  3920  d3d_QueueLightmapPoly


// Includes...

#include <string.h>
#include "d3d_state.h"
#ifndef ASSERT
	#define ASSERT(x)
#endif
#include "../lib/StdLith/struct_bank.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

struct TLVec
{
	float	x, y, z;
};

// The 32-byte TL vertex (D3DTLVERTEX, FVF 0x1c4) as the clippers see it
// (d3d_draw.cpp).
// This file keeps its own copy of ClipVert (clipvert.h has the shared
// one). With clipvert.h (the SDK DVector, which has a constructor)
// d3d_XFormClipView is not identical. The layout is the same.
struct ClipVert
{
	TLVec			m_vPos;				// +0x00
	float			m_fRHW;				// +0x0c
	DWORD			m_Diffuse;			// +0x10
	DWORD			m_Specular;			// +0x14
	float			m_fU;				// +0x18
	float			m_fV;				// +0x1c
};

struct TLMatrix
{
	float	m[4][4];
};

// The view of the frame (common_draw.cpp). Only the fields that this file
// uses.
struct ViewParams
{
	char		m_Pad00[0x11c];
	TLMatrix	m_mWorldToCamera;		// +0x11c (0x10045638)
	TLMatrix	m_m15C;					// +0x15c
	TLMatrix	m_m19C;					// +0x19c
	TLMatrix	m_mFullTransform;		// +0x1dc (0x100456f8)
	float		m_fProjScaleX;			// +0x21c (0x10045738)
	float		m_fProjCenterX;			// +0x220
	float		m_fProjScaleY;			// +0x224
	float		m_fProjCenterY;			// +0x228
	float		m_fProjScaleZ;			// +0x22c
	float		m_fProjOffsetZ;			// +0x230
};

struct PolyGroup;

// The render data of a texture (only the group of the two-pass draw).
struct SharedTexture
{
	BYTE			m_Pad00[0x18];
	PolyGroup		*m_pGroup;				// +0x18
};

// A surface of the world.
struct WorldSurface
{
	BYTE			m_Pad00[0x24];
	DVector			m_LMP;					// +0x24: the lightmap U vector
	DVector			m_LMQ;					// +0x30: the lightmap V vector
	BYTE			m_Pad3C[0x48 - 0x3c];
	SharedTexture	*m_pTexture;			// +0x48
};

// The lightmap texture of a polygon (d3d_texture.cpp).
struct LMTexture
{
	BYTE			m_Pad00[0x08];
	DWORD			m_MemoryUse;			// +0x08
	DWORD			m_FrameCode;			// +0x0c
	BYTE			m_Pad10[0x14 - 0x10];
	LPDIRECT3DTEXTURE2	m_pD3DTexture;		// +0x14
};

// The vertex of a world polygon (0x18 bytes).
struct SPolyVertex
{
	float			*m_pVec;				// +0x00 (x, y, z)
	float			m_TexU, m_TexV;			// +0x04: the texture coordinates
	float			m_LMU, m_LMV;			// +0x0c: the lightmap coordinates
	float			m_Unknown14;			// +0x14
};

struct WorldPoly
{
	BYTE			m_Pad00[0x10];
	WorldSurface	*m_pSurface;			// +0x10
	BYTE			m_Pad14[0x18 - 0x14];
	void			*m_pLightmapData;		// +0x18
	BYTE			m_Pad1C[0x20 - 0x1c];
	DVector			m_LMOrigin;				// +0x20
	LMTexture		*m_pLMTexture;			// +0x2c
	BYTE			m_Pad30[0x40 - 0x30];
	WORD			m_nVertices;			// +0x40
	WORD			m_nExtraVertices;		// +0x42
	SPolyVertex		m_Vertices[1];			// +0x44
};

// A polygon of the texture pass (bank g_DeferredPolyBank, 0x18 bytes).
struct DeferredPoly
{
	WorldPoly		*m_pPoly;				// +0x00
	DWORD			m_iVert;				// +0x04: the first vertex in g_TLVertPool
	DWORD			m_nVerts;				// +0x08
	DWORD			m_bTransform;			// +0x0c: 0: the vertices in g_TLVertPool are good
	DWORD			m_ClipFlags;			// +0x10
	DeferredPoly		*m_pNext;				// +0x14
};

// The polygons of one texture (bank g_PolyGroupBank, 0x0c bytes).
struct PolyGroup
{
	SharedTexture	*m_pTexture;			// +0x00
	DeferredPoly		*m_pPolies;				// +0x04
	PolyGroup		*m_pNext;				// +0x08
};

// common_draw.cpp

// d3d_draw.cpp (lmworld.cpp has other names for the group list and the
// banks: g_pPolyGroups, g_PolyGroupBank, g_DeferredPolyBank)
extern PolyGroup	*g_pPolyGroups;			// 0x10045fb8: the texture groups of the texture pass
extern StructBank	g_PolyGroupBank;			// 0x10045fbc: the PolyGroup bank
extern StructBank	g_DeferredPolyBank;			// 0x10045fd8: the DeferredPoly bank
extern DWORD		g_nTLVertPool;				// 0x10046010
extern DWORD		g_nTLVertPool14;			// 0x10046014: the vertices used in g_TLVertPool
extern ClipVert		*g_TLVertPool;				// 0x10046018

BOOL	d3d_ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts);	// 0x100104b0 (d3d_draw.cpp)
BOOL	d3d_GrowTLVertPool(DWORD nWanted);								// 0x10010890 (d3d_draw.cpp)
void	d3d_DeferPoly(WorldPoly *pPoly);								// 0x10010900 (d3d_draw.cpp)
struct LMWorldPoly;
int		d3d_UpdateLightmap(LMWorldPoly *pPoly);						// 0x10019730 (d3d_texture.cpp)
void	d3d_GetPolyVertices(WorldPoly *pPoly, SPolyVertex **ppVerts, DWORD *pnVerts);	// 0x10027640 (drawworldmodel.cpp)

// drawmodel_tri.cpp: the six clippers.
int ClipNear(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10005f20
int ClipLeft(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100061f0
int ClipTop(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100064c0
int ClipRight(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006780
int ClipBottom(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006a40
int ClipFar(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006d10


// Defines...

#define CPLANE_NEAR		0x01
#define CPLANE_FAR		0x02
#define CPLANE_LEFT		0x04
#define CPLANE_TOP		0x08
#define CPLANE_RIGHT	0x10
#define CPLANE_BOTTOM	0x20

#define MAX_LMPOLY_VERTS	80
#define TLPOOL_GROWBY		1500


// Inlines...

// Non-homogenous matrix multiply (matrix_ops.h MatVMul_InPlace).
inline void TL_MatVMul_InPlace(TLMatrix *pMat, TLVec *pSrc)
{
	TLVec temp;

	temp.x = pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3];
	temp.y = pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3];
	temp.z = pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3];
	pSrc->x = temp.x; pSrc->y = temp.y; pSrc->z = temp.z;
}

// Matrix multiply with the homogenous divide (MatVMul_InPlace_H). The
// temp is a DVector (a class): icl keeps it in the frame, and copies y
// and z with integer moves, as the retail code does.
inline float TL_MatVMul_InPlace_H(TLMatrix *pMat, TLVec *pSrc)
{
	float one_over_w = 1.0f / (pMat->m[3][0]*pSrc->x + pMat->m[3][1]*pSrc->y + pMat->m[3][2]*pSrc->z + pMat->m[3][3]);
	DVector temp;

	temp.x = one_over_w * (pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3]);
	temp.y = one_over_w * (pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3]);
	temp.z = one_over_w * (pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3]);

	pSrc->x = temp.x; pSrc->y = temp.y; pSrc->z = temp.z;
	return(one_over_w);
}

// Projects a camera-space vertex to the screen.
inline void d3d_ProjectView(ViewParams *pParams, ClipVert *pVert)
{
	float rhw;

	rhw = 1.0f / pVert->m_vPos.z;
	pVert->m_fRHW = rhw;
	pVert->m_vPos.x = (pVert->m_vPos.x*pParams->m_fProjScaleX + pVert->m_vPos.z*pParams->m_fProjCenterX) * rhw;
	pVert->m_vPos.y = (pVert->m_vPos.y*pParams->m_fProjScaleY + pVert->m_vPos.z*pParams->m_fProjCenterY) * rhw;
	pVert->m_vPos.z = (pVert->m_vPos.z*pParams->m_fProjScaleZ + pParams->m_fProjOffsetZ) * rhw;
}

// Clips a polygon against the planes in nClipFlags, into the clip scratch
// buffer (the inline ClipPoly of d3d_draw.cpp). FALSE: nothing is left.
inline BOOL ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	int nVerts;
	DWORD cNear, cLeft, cTop, cRight, cBottom, cFar;

	pOut = (ClipVert*)g_pClipScratch;
	nVerts = *pnVerts;
	pVerts = *ppVerts;

	if (nClipFlags & CPLANE_NEAR)
	{
		if (!ClipNear(&cNear, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if (nClipFlags & CPLANE_LEFT)
	{
		if (!ClipLeft(&cLeft, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if (nClipFlags & CPLANE_TOP)
	{
		if (!ClipTop(&cTop, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if (nClipFlags & CPLANE_RIGHT)
	{
		if (!ClipRight(&cRight, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if (nClipFlags & CPLANE_BOTTOM)
	{
		if (!ClipBottom(&cBottom, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if (nClipFlags & CPLANE_FAR)
	{
		if (!ClipFar(&cFar, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}

	*pnVerts = nVerts;
	*ppVerts = pVerts;
	return(TRUE);
}

// Transforms a polygon to the screen (the inline copy of
// d3d_XFormClipView with g_ViewParams). FALSE: the polygon is clipped
// away.
inline BOOL d3d_XFormClipTL(ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pVert;
	int i;

	if (!g_ClipFlags)
	{
		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			pVert->m_fRHW = TL_MatVMul_InPlace_H(&g_ViewParams.m_mFullTransform, &pVert->m_vPos);
			pVert++;
		}
	}
	else
	{
		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			TL_MatVMul_InPlace(&g_ViewParams.m_mWorldToCamera, &pVert->m_vPos);
			pVert++;
		}

		if (!ClipPoly(g_ClipFlags, ppVerts, pnVerts))
			return(FALSE);

		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			d3d_ProjectView(&g_ViewParams, pVert);
			pVert++;
		}
	}

	return(TRUE);
}

// Sets the lightmap texture of a polygon on the lightmap texture stage.
// FALSE: the polygon has no lightmap texture (then it is deferred and
// drawn flat).
inline BOOL d3d_SetPolyLMTexture(WorldPoly *pPoly)
{
	LMTexture *pTexture;

	pTexture = pPoly->m_pLMTexture;
	if (!pTexture)
	{
		d3d_DeferPoly(pPoly);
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
		g_pCurTexture[g_b1PassLightmaps] = (RTexture*)pTexture;
	}

	return(TRUE);
}

// Sets the lightmap texture coordinates of a vertex from the lightmap
// vectors of the surface.
inline void d3d_SetLMCoords(WorldPoly *pPoly, SPolyVertex *pVert, ClipVert *pOut)
{
	DVector d;
	float u, v;

	d.x = pVert->m_pVec[0] - pPoly->m_LMOrigin.x;
	d.y = pVert->m_pVec[1] - pPoly->m_LMOrigin.y;
	d.z = pVert->m_pVec[2] - pPoly->m_LMOrigin.z;
	u = pPoly->m_pSurface->m_LMP.x*d.x + pPoly->m_pSurface->m_LMP.y*d.y + pPoly->m_pSurface->m_LMP.z*d.z;
	v = pPoly->m_pSurface->m_LMQ.x*d.x + pPoly->m_pSurface->m_LMQ.y*d.y + pPoly->m_pSurface->m_LMQ.z*d.z;
	// Calculate u and v before the stores: the retail code reads both
	// texture scales before it writes pOut.
	u = (u * 0.05f + 0.5f) * g_TextureScale[0][0];
	v = (v * 0.05f + 0.5f) * g_TextureScale[0][1];
	pOut->m_fU = u;
	pOut->m_fV = v;
}

// Copies nCount DWORDs from pSrc to pDest. The retail code has the
// inline assembly (with the "repnz" prefix, as d3d_FillDWords in
// drawmodel.cpp). It is not memcpy: icl calls memcpy at /O1.
__inline void d3d_CopyDWords(void *pDest, void *pSrc, DWORD nCount)
{
	__asm
	{
		mov		ecx, nCount
		mov		edi, pDest
		mov		esi, pSrc
		repnz movsd
	}
}

// Puts a polygon on the texture group of its texture, for the texture
// pass.
inline DeferredPoly* d3d_QueueTexturePass(WorldPoly *pPoly)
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
			return(NULL);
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
		return(NULL);
#endif
	pRef->m_pNext = pGroup->m_pPolies;
	pGroup->m_pPolies = pRef;
	pRef->m_pPoly = pPoly;
	pRef->m_iVert = g_nTLVertPool14;
	return(pRef);
}


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_XFormClipView   [0x1002b9f0]
//
//	PURPOSE:	Transforms a polygon to the screen with the view pParams.
//				With clip planes, it transforms it to the view, clips it
//				and projects it. FALSE: the polygon is clipped away.
// ----------------------------------------------------------------------- //

BOOL d3d_XFormClipView(ClipVert **ppVerts, int *pnVerts, ViewParams *pParams, DWORD unused)
{
	ClipVert *pVert;
	int i;

	if (!g_ClipFlags)
	{
		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			pVert->m_fRHW = TL_MatVMul_InPlace_H(&pParams->m_mFullTransform, &pVert->m_vPos);
			pVert++;
		}
	}
	else
	{
		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			TL_MatVMul_InPlace(&pParams->m_mWorldToCamera, &pVert->m_vPos);
			pVert++;
		}

		if (!d3d_ClipPoly(g_ClipFlags, ppVerts, pnVerts))
			return(FALSE);

		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			d3d_ProjectView(pParams, pVert);
			pVert++;
		}
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_QueueLightmapPoly   [0x1002bc20]
//
//	PURPOSE:	Draws the lightmap pass of a world polygon, and queues the
//				polygon for the texture pass. The vertices of the texture
//				pass go into the TL vertex pool.
//
//	NEAR:		3872 bytes, retail 3920. Register allocation only: retail
//				keeps pBase in esi (it saves esi to the frame in the first
//				copy loop, and keeps the texture of the texture pass in the
//				frame). Our build keeps pBase in the frame. Because of this,
//				the two lightmap coordinate loops of the clip path have a
//				different FPU schedule. The statements and the frame size
//				(0xac0) are the same.
// ----------------------------------------------------------------------- //

void d3d_QueueLightmapPoly(WorldPoly *pPoly)
{
	ClipVert verts[MAX_LMPOLY_VERTS];
	ClipVert *pBase, *pVerts, *pOut;
	DWORD nPolyVerts;
	SPolyVertex *pPolyVerts, *pVert;
	int nVerts, i;
	float u, v;
	DeferredPoly *pRef;

	d3d_GetPolyVertices(pPoly, &pPolyVerts, &nPolyVerts);
	nVerts = nPolyVerts;
#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(nVerts > CLIP_MAXVERTS)
		return;
#endif

	if (g_ClipFlags)
	{
		// Clipped: the vertices are made here. The texture pass uses
		// them again only when the clip did not change them.
		pBase = verts;
		pVerts = pBase;
		pOut = verts;
		pVert = pPolyVerts;
		for (i=nVerts; i > 0; i--)
		{
			pOut->m_vPos.x = pVert->m_pVec[0];
			pOut->m_vPos.y = pVert->m_pVec[1];
			pOut->m_vPos.z = pVert->m_pVec[2];
			pOut->m_Diffuse = g_LMColor;
			u = pVert->m_LMU;
			v = pVert->m_LMV;
			pOut->m_fU = u;
			pOut->m_fV = v;
			pVert++;
			pOut++;
		}

		if (!d3d_XFormClipView(&pVerts, &nVerts, &g_ViewParams, 0))
			return;

		if (pPoly->m_pLightmapData)
		{
		if (d3d_UpdateLightmap((LMWorldPoly*)pPoly))
		{
		if (pVerts == pBase)
		{
			pOut = pVerts;
			pVert = pPolyVerts;
			for (i=nVerts; i > 0; i--)
			{
				d3d_SetLMCoords(pPoly, pVert, pOut);
				pVert++;
				pOut++;
			}
		}
		else
		{
			// Clipped: make the vertices again with the lightmap
			// coordinates, and clip them again.
			nVerts = nPolyVerts;
			pVerts = pBase;
			pOut = verts;
			pVert = pPolyVerts;
			for (i=nVerts; i > 0; i--)
			{
				pOut->m_vPos.x = pVert->m_pVec[0];
				pOut->m_vPos.y = pVert->m_pVec[1];
				pOut->m_vPos.z = pVert->m_pVec[2];
				pOut->m_Diffuse = g_LMColor;
				d3d_SetLMCoords(pPoly, pVert, pOut);
				pVert++;
				pOut++;
			}

			if (!d3d_XFormClipTL(&pVerts, &nVerts))
				return;
		}
		}
		else
		{
			if (!d3d_SetPolyLMTexture(pPoly))
				return;
		}
		}
		else
		{
			if (!d3d_SetPolyLMTexture(pPoly))
				return;
		}

		g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
			D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);

		pRef = d3d_QueueTexturePass(pPoly);
#ifdef LITHTECH_MODERN
		if (!pRef)
			return;
#endif
		pRef->m_nVerts = nVerts;
		if (pVerts == pBase)
			pRef->m_bTransform = FALSE;
		else
			pRef->m_bTransform = TRUE;
		pRef->m_ClipFlags = g_ClipFlags;

		if (g_nTLVertPool14 + nVerts > g_nTLVertPool)
		{
			if (!d3d_GrowTLVertPool(g_nTLVertPool + nVerts + TLPOOL_GROWBY))
				return;
		}

		d3d_CopyDWords(&g_TLVertPool[g_nTLVertPool14], pVerts, nVerts * (sizeof(ClipVert) / 4));
		g_nTLVertPool14 += nVerts;
		g_nWorldPoliesDrawn += 1;
	}
	else
	{
		// Not clipped: the vertices go into the TL vertex pool, and the
		// texture pass uses them again.
		if (g_nTLVertPool14 + nVerts > g_nTLVertPool)
		{
			if (!d3d_GrowTLVertPool(g_nTLVertPool + nVerts + TLPOOL_GROWBY))
				return;
		}

		pVerts = &g_TLVertPool[g_nTLVertPool14];
		pOut = pVerts;
		pVert = pPolyVerts;
		for (i=nVerts; i > 0; i--)
		{
			pOut->m_vPos.x = pVert->m_pVec[0];
			pOut->m_vPos.y = pVert->m_pVec[1];
			pOut->m_vPos.z = pVert->m_pVec[2];
			pOut->m_Diffuse = g_LMColor;
			u = pVert->m_LMU;
			v = pVert->m_LMV;
			pOut->m_fU = u;
			pOut->m_fV = v;
			pVert++;
			pOut++;
		}

		if (pPoly->m_pLightmapData)
		{
			if (d3d_UpdateLightmap((LMWorldPoly*)pPoly))
			{
				pOut = pVerts;
				pVert = pPolyVerts;
				for (i=nVerts; i > 0; i--)
				{
					d3d_SetLMCoords(pPoly, pVert, pOut);
					pVert++;
					pOut++;
				}
			}
			else
			{
				if (!d3d_SetPolyLMTexture(pPoly))
					return;
			}
		}
		else
		{
			if (!d3d_SetPolyLMTexture(pPoly))
				return;
		}

		d3d_XFormClipTL(&pVerts, &nVerts);

		g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
			D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);

		pRef = d3d_QueueTexturePass(pPoly);
#ifdef LITHTECH_MODERN
		if (!pRef)
			return;
#endif
		pRef->m_nVerts = nVerts;
		pRef->m_bTransform = FALSE;
		pRef->m_ClipFlags = g_ClipFlags;

		g_nTLVertPool14 += nVerts;
		g_nWorldPoliesDrawn++;
	}
}
