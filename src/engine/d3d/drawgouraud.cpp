// drawgouraud.cpp -- gouraud-shaded world polygons.
//
// d3d.ren 0x1001a0c0 .. 0x1001ac60: 5 functions, 2976 bytes.
//
// The world polygons without a lightmap: d3d_QueueGouraudPoly puts them
// in lists, one list for each texture. d3d_FlushGouraudPolies draws the lists with
// d3d_DrawGouraudPoly: the vertex colors, the dynamic lights, the
// transform, the clip, the texture and the projection.
//
// Evidence: Register entry 0x1001a184 is called in the range (0x1001a180
// .. 0x1001abf0 is one TU). A new pool starts at 0x1001a180
// (0x1004bc5c .. 0x1004bc6c).
//
// Related source: PH drawgouraud.cpp, d3d_skyobjects.cpp (0x100126a0 has
// the same light code)
//
// Functions (retail address, size, name):
//   0x1001a0c0   192  d3d_QueueGouraudPoly (after the initializer of
//                     d3d_texture.cpp, thus the first function here)
//   0x1001a180  2544  d3d_DrawGouraudPoly (register entry 0x1001a184)
//   0x1001ab70    80  d3d_SetGouraudBlend
//   0x1001abc0    48  d3d_UnsetGouraudBlend
//   0x1001abf0   112  d3d_FlushGouraudPolies

//
// Compiler flags: /Qip (not /Ot: retail pushes the arguments) (per-file flags in d3d.dsp). The status of
// each function is in its ROUTINE comment (NEAR), or it is identical.

// Includes...

#include <math.h>
#include "d3d_state.h"
#ifndef ASSERT
	#define ASSERT(x)
#endif
#include "../lib/StdLith/struct_bank.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The vectors are the SDK's DVector (its assignment copies x, y, z).

#ifdef BLOOD2
// Blood II: the inline clippers and the types that they use.
#define B2_LMCLIP_OWN_TEXTURE
#include "../../engine-blood2/d3d/b2_lmclip.h"
#else
// The 32-byte TL vertex (D3DTLVERTEX, FVF 0x1c4) as the clippers see it.
#include "clipvert.h"

struct TLMatrix
{
	float	m[4][4];
};

// The view of the frame (common_draw.cpp), as this file uses it.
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
#endif

// The engine's world (src/engine/inc/de_world.h), as this file uses it.
struct SPolyVertex
{
	DVector			*m_pVert;			// +0x00
	float			m_U;				// +0x04
	float			m_V;				// +0x08
	BYTE			m_Pad0C[8];			// +0x0c
	BYTE			m_ColorB;			// +0x14
	BYTE			m_ColorG;			// +0x15
	BYTE			m_ColorR;			// +0x16
	BYTE			m_ColorA;			// +0x17
};

// The engine's SharedTexture, as this file uses it.
struct SharedTexture
{
	BYTE			m_Pad00[0x08];
	RTexture		*m_pRenderData;		// +0x08
	BYTE			m_Pad0C[0x1c - 0x0c];
	struct GouraudGroup	*m_pGouraudGroup;	// +0x1c (d3d_QueueGouraudPoly)
};

struct Surface
{
	BYTE			m_Pad00[0x48];
	SharedTexture	*m_pTexture;		// +0x48
	DPlane			*m_pPlane;			// +0x4c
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
	WORD			m_nExtraVertices;	// +0x42 (the T-junction fixed vertices)
	SPolyVertex		m_Vertices[1];		// +0x44
};

// A polygon in a list (bank g_DeferredPolyBank, 0x18 bytes).
struct GouraudPolyRef
{
	WorldPoly		*m_pPoly;			// +0x00
	DWORD			m_Reserved[3];
	DWORD			m_ClipFlags;		// +0x10
	GouraudPolyRef	*m_pNext;			// +0x14
};

// The polygons of one texture (bank g_PolyGroupBank, 0x0c bytes).
struct GouraudGroup
{
	SharedTexture	*m_pTexture;		// +0x00
	GouraudPolyRef	*m_pPolies;			// +0x04
	GouraudGroup	*m_pNext;			// +0x08
};

// common_draw.cpp

// d3d_draw.cpp
extern GouraudGroup	*g_pGouraudPolies;			// 0x10045fb4
extern StructBank	g_PolyGroupBank;			// 0x10045fbc: the GouraudGroup bank
extern StructBank	g_DeferredPolyBank;			// 0x10045fd8: the GouraudPolyRef bank
extern BYTE			g_LightTableB[256];			// 0x10045eb0
extern BYTE			g_LightTableG[256];			// 0x10045db0
extern BYTE			g_LightTableR[256];			// 0x10045cb0
extern DWORD		g_bDrawGouraudFullbrites;	// 0x10045cac

void	d3d_DrawPolyFlat(WorldPoly *pPoly);		// 0x10010e20 (d3d_draw.cpp)

#ifndef BLOOD2
// drawmodel_tri.cpp: the six clippers.
int ClipNear(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10005f20
int ClipLeft(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100061f0
int ClipTop(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100064c0
int ClipRight(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006780
int ClipBottom(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006a40
int ClipFar(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006d10
#endif


// Defines...

#define CPLANE_NEAR		0x01
#define CPLANE_FAR		0x02
#define CPLANE_LEFT		0x04
#define CPLANE_TOP		0x08
#define CPLANE_RIGHT	0x10
#define CPLANE_BOTTOM	0x20

#ifdef LITHTECH_MODERN
	#define MAX_GOURAUD_VERTS	CLIP_MAXVERTS
#endif
#ifndef MAX_GOURAUD_VERTS
	#define MAX_GOURAUD_VERTS	40
#endif


// Inlines...

#ifdef BLOOD2
// Blood II calls the functions, and it has the inline clippers and the
// inline texture bind of the other world drawers.
#include "../../engine-blood2/d3d/b2_bindtexture.h"

struct LMWorldPoly;
struct GouraudVert;
void	d3d_GetPolyVertices(WorldPoly *pPoly, SPolyVertex **ppVerts, DWORD *pnVerts);		// 0x10008f20 (drawworldmodel.cpp)
void	d3d_LightGouraudPoly(LMWorldPoly *pPoly, GouraudVert *pVerts, int nVerts);			// 0x10009000 (drawgouraud_new.cpp)
#else
// Gives the vertices of a polygon to draw (as d3d_GetPolyVertices,
// drawworldmodel 0x10027640).
inline void d3d_GetGouraudPolyVertices(WorldPoly *pPoly, SPolyVertex **ppVerts, DWORD *pnVerts)
{
	if(g_CV_FixTJunc)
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
// Adds the dynamic lights that touch a polygon to the colors of its vertices.
//
// RETAIL BUG: the loop uses m_nVertices, not the vertex count of d3d_GetGouraudPolyVertices. With FixTJunc the two counts are different.
inline void d3d_LightGouraudPoly(WorldPoly *pPoly, ClipVert *pVerts)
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

	for(pLightLink=pPoly->m_pLights; pLightLink; pLightLink=pLightLink->m_pNext)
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
		dist = pPlane->m_Normal.x*pLight->m_Pos.x + pPlane->m_Normal.y*pLight->m_Pos.y + pPlane->m_Normal.z*pLight->m_Pos.z - pPlane->m_Dist;
		fR = (float)r - (255.0f - (float)r);
		fG = (float)g - (255.0f - (float)g);
		fB = (float)b - (255.0f - (float)b);
		if(0.0f > dist)
			dist = -dist;

		radius = pLight->m_LightRadius;
		if(dist < radius)
		{
			oneOverRadius = 1.0f / radius;
			radiusSqr = radius * radius;

			pOut = pVerts;
#ifdef LITHTECH_MODERN
			for(i=g_CV_FixTJunc ? pPoly->m_nExtraVertices : pPoly->m_nVertices; i; i--)
#else
			for(i=pPoly->m_nVertices; i; i--)
#endif
			{
				vDelta.x = pOut->m_vPos.x - vLightPos.x;
				vDelta.y = pOut->m_vPos.y - vLightPos.y;
				vDelta.z = pOut->m_vPos.z - vLightPos.z;
				distSqr = vDelta.x*vDelta.x + vDelta.y*vDelta.y + vDelta.z*vDelta.z;
				if(radiusSqr > distSqr)
				{
					scale = 1.0f - (float)sqrt(distSqr) * oneOverRadius;
					newR = pOut->m_Color[2] + (long)(fR * scale);
					newG = pOut->m_Color[1] + (long)(fG * scale);
					newB = pOut->m_Color[0] + (long)(fB * scale);

					if(newR > 255) newR = 255; else if(newR < 0) newR = 0;
					if(newG > 255) newG = 255; else if(newG < 0) newG = 0;
					if(newB > 255) newB = 255; else if(newB < 0) newB = 0;

					pOut->m_Color[1] = (BYTE)newG;
					pOut->m_Color[2] = (BYTE)newR;
					pOut->m_Color[0] = (BYTE)newB;
				}

				pOut++;
			}
		}
	}
}
// Clips a polygon against the planes in nClipFlags, into the clip scratch buffer. FALSE when nothing is left.
inline BOOL ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	int nVerts;
	BYTE cNear, cLeft, cTop, cRight, cBottom, cFar;

	pOut = (ClipVert*)g_pClipScratch;
	pVerts = *ppVerts;
	nVerts = *pnVerts;

	if(nClipFlags & CPLANE_NEAR)
	{
		if(!ClipNear(&cNear, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_LEFT)
	{
		if(!ClipLeft(&cLeft, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_TOP)
	{
		if(!ClipTop(&cTop, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_RIGHT)
	{
		if(!ClipRight(&cRight, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_BOTTOM)
	{
		if(!ClipBottom(&cBottom, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(!(nClipFlags & CPLANE_FAR) ||
		ClipFar(&cFar, &pVerts, &nVerts, &pOut))
	{
		*ppVerts = pVerts;
		*pnVerts = nVerts;
		return(TRUE);
	}

	return(FALSE);
}

// Non-homogenous matrix multiply (matrix_ops.h MatVMul_InPlace).
inline void TL_MatVMul_InPlace(TLMatrix *pMat, DVector *pSrc)
{
	DVector temp;

	temp.x = pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3];
	temp.y = pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3];
	temp.z = pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3];
	pSrc->x = temp.x; pSrc->y = temp.y; pSrc->z = temp.z;
}

// Matrix multiply with the homogenous divide (MatVMul_InPlace_H).
inline float TL_MatVMul_InPlace_H(TLMatrix *pMat, DVector *pSrc)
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
inline void d3d_ProjectTLVert(ClipVert *pVert)
{
	float rhw;

	rhw = 1.0f / pVert->m_vPos.z;
	pVert->m_fRHW = rhw;
	pVert->m_vPos.x = (pVert->m_vPos.x*g_ViewParams.m_fProjScaleX + pVert->m_vPos.z*g_ViewParams.m_fProjCenterX) * rhw;
	pVert->m_vPos.y = (pVert->m_vPos.y*g_ViewParams.m_fProjScaleY + pVert->m_vPos.z*g_ViewParams.m_fProjCenterY) * rhw;
	pVert->m_vPos.z = (pVert->m_vPos.z*g_ViewParams.m_fProjScaleZ + g_ViewParams.m_fProjOffsetZ) * rhw;
}

// Transforms the vertices to the screen. Clips them first if g_ClipFlags
// says so. FALSE when nothing is left.
inline BOOL d3d_XFormClip(ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pVert;
	int i;

	if(g_ClipFlags)
	{
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			TL_MatVMul_InPlace(&g_ViewParams.m_mWorldToCamera, &pVert->m_vPos);
			pVert++;
		}

		if(!ClipPoly(g_ClipFlags, ppVerts, pnVerts))
			return(FALSE);

		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			d3d_ProjectTLVert(pVert);
			pVert++;
		}
	}
	else
	{
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			pVert->m_fRHW = TL_MatVMul_InPlace_H(&g_ViewParams.m_mFullTransform, &pVert->m_vPos);
			pVert++;
		}
	}

	return(TRUE);
}

// Binds a texture to the current texture stage. It gives FALSE when the
// texture cannot be loaded.
inline BOOL d3d_SetPolyTexture(SharedTexture *pTexture)
{
	DWORD stage;
	RTexture *pData, *pFirst;

	stage = g_CurTextureStage;
	if(pTexture->m_pRenderData)
	{
		for(pData=pTexture->m_pRenderData; pData; pData=pData->m_pNext)
		{
			if(pData->m_Stage == (BYTE)stage)
				break;
		}

		if(pData)
		{
			if(pData == g_pCurTexture[stage])
				return(TRUE);

			goto Bind;
		}
	}

	pFirst = pTexture->m_pRenderData;
	if(!pFirst)
	{
		pData = (RTexture*)d3d_SetTexture(pTexture, stage, 0);
		if(!pData)
			return(FALSE);
	}
	else
	{
		pData = (RTexture*)d3d_SetTexture(pTexture, stage, 1);
		if(!pData)
			return(FALSE);

		pData->m_pNext = pFirst->m_pNext;
		pFirst->m_pNext = pData;
	}

Bind:
	g_pCurTexture[pData->m_Stage] = pData;
	if(pData->m_FrameCode != g_CurFrameCode)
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
#endif


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_QueueGouraudPoly   [0x1001a0c0]
//
//	PURPOSE:	Puts a polygon in the list of its texture.
//				d3d_FlushGouraudPolies draws the lists.
// ----------------------------------------------------------------------- //

void d3d_QueueGouraudPoly(WorldPoly *pPoly)
{
	SharedTexture *pTexture;
	GouraudGroup *pGroup;
	GouraudPolyRef *pRef;

	pTexture = pPoly->m_pSurface->m_pTexture;
	pGroup = pTexture->m_pGouraudGroup;
	if(!pGroup)
	{
		pGroup = (GouraudGroup*)sb_Allocate(&g_PolyGroupBank);
#ifdef LITHTECH_MODERN
		if(!pGroup)
			return;
#endif
		pGroup->m_pTexture = pTexture;
		pTexture->m_pGouraudGroup = pGroup;
		pGroup->m_pPolies = NULL;
		pGroup->m_pNext = g_pGouraudPolies;
		g_pGouraudPolies = pGroup;
	}

	pRef = (GouraudPolyRef*)sb_Allocate(&g_DeferredPolyBank);
#ifdef LITHTECH_MODERN
	if(!pRef)
		return;
#endif
	pRef->m_pNext = pGroup->m_pPolies;
	pGroup->m_pPolies = pRef;
	pRef->m_pPoly = pPoly;
	pRef->m_ClipFlags = g_ClipFlags;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawGouraudPoly   [0x1001a180]
//
//	PURPOSE:	Draws one world polygon with the vertex colors and the
//				dynamic lights. With g_bDrawGouraudFullbrites, it draws
//				a fullbrite texture a second time in white, with alpha
//				blend.
//
//	NEAR:		(/Qip) 2780 bytes, retail 2540 (register entry 0x1001a184).
//				The vertex copy loop is the same as retail: the inline
//				d3d_CopyVec copies the position with three integer moves
//				through one pointer (a struct copy gives rep movsd). The
//				light part (the inline d3d_LightGouraudPoly) is different:
//				retail compares with "fcomp st(1)" and has another x87
//				order. With /Qip, icl puts this function after
//				d3d_FlushGouraudPolies; retail has it first.
// ----------------------------------------------------------------------- //

// Copies a vector member by member through the two pointers.
inline void d3d_CopyVec(DVector *pDest, DVector *pSrc)
{
	pDest->x = pSrc->x;
	pDest->y = pSrc->y;
	pDest->z = pSrc->z;
}

#ifdef BLOOD2
// Blood II 0x10022ae0 (5,632 bytes, identical): the same work as Shogo's
// function, but the clippers and the texture bind are inline
// (b2_lmclip.h, b2_bindtexture.h) and the light code is the function
// d3d_LightGouraudPoly.

// Sets the texture coordinates of a vertex.
inline void d3d_SetGouraudUV(ClipVert *pVert, float u, float v)
{
	pVert->m_fU = u;
	pVert->m_fV = v;
}

// Sets the scaled texture coordinates of a vertex.
inline void d3d_ScaleGouraudUV(ClipVert *pVert, float v, float u)
{
	pVert->m_fV = v;
	pVert->m_fU = u;
}

void d3d_DrawGouraudPoly(WorldPoly *pPoly)
{
	ClipVert verts[MAX_GOURAUD_VERTS], *pVerts, *pOut;
	SPolyVertex *pSrc;
	DVector *pVec;
	float *pScale;
	DWORD nVerts, i;

	pOut = verts;
	d3d_GetPolyVertices(pPoly, &pSrc, &nVerts);
#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(nVerts > CLIP_MAXVERTS)
		return;
#endif

	for(i=nVerts; i > 0; i--)
	{
		pVec = pSrc->m_pVert;
		pOut->m_vPos.x = pVec->x;
		pOut->m_vPos.y = pVec->y;
		pOut->m_vPos.z = pVec->z;
		pOut->m_Color[2] = g_LightTableR[pSrc->m_ColorR];
		pOut->m_Color[1] = g_LightTableG[pSrc->m_ColorG];
		pOut->m_Color[0] = g_LightTableB[pSrc->m_ColorB];
		pOut->m_Color[3] = g_CurObjectAlpha;
		d3d_SetGouraudUV(pOut, pSrc->m_U, pSrc->m_V);
		pOut++;
		pSrc++;
	}

	pVerts = verts;
	d3d_LightGouraudPoly((LMWorldPoly*)pPoly, (GouraudVert*)pVerts, nVerts);
	if(d3d_XFormClipTL(&pVerts, (int*)&nVerts))
	{
		if(!d3d_BindTexture(pPoly->m_pSurface->m_pTexture, g_CurTextureStage))
		{
			d3d_DrawPolyFlat(pPoly);
			return;
		}

		pScale = g_TextureScale[0];
		pOut = pVerts;
		i = nVerts;
		while(i--)
		{
			d3d_ScaleGouraudUV(pOut, pOut->m_fV * pScale[1], pScale[0] * pOut->m_fU);
			pOut++;
		}

		if(g_pCurTexture[g_CurTextureStage]->m_pSelf->m_bFullbrite && g_bDrawGouraudFullbrites)
		{
			g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
				D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);

			if(g_CV_FogEnable)
				g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);

			pOut = pVerts;
			for(i=nVerts; i; i--)
			{
				pOut->m_Diffuse = 0xFFFFFFFF;
				pOut++;
			}

			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
			g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
				D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);

			if(g_CV_FogEnable)
				g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
		}
		else
		{
			g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
				D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
		}

		g_nWorldPoliesDrawn++;
	}
}
#else
void d3d_DrawGouraudPoly(WorldPoly *pPoly)
{
	ClipVert verts[MAX_GOURAUD_VERTS], *pVerts, *pOut;
	SPolyVertex *pSrc;
	DWORD nVerts, i;
	int nClipVerts;

	d3d_GetGouraudPolyVertices(pPoly, &pSrc, &nVerts);
#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(nVerts > CLIP_MAXVERTS)
		return;
#endif

	pOut = verts;
	for(i=nVerts; i > 0; i--)
	{
		d3d_CopyVec(&pOut->m_vPos, pSrc->m_pVert);
		pOut->m_Color[2] = g_LightTableR[pSrc->m_ColorR];
		pOut->m_Color[1] = g_LightTableG[pSrc->m_ColorG];
		pOut->m_Color[0] = g_LightTableB[pSrc->m_ColorB];
		pOut->m_Color[3] = g_CurObjectAlpha;
		pOut->m_fV = pSrc->m_V;
		pOut->m_fU = pSrc->m_U;
		pOut++;
		pSrc++;
	}

	pVerts = verts;

	d3d_LightGouraudPoly(pPoly, verts);

	nClipVerts = nVerts;
	if(!d3d_XFormClip(&pVerts, &nClipVerts))
		return;
	nVerts = nClipVerts;

	if(!d3d_SetPolyTexture(pPoly->m_pSurface->m_pTexture))
	{
		d3d_DrawPolyFlat(pPoly);
		return;
	}

	pOut = pVerts;
	i = nVerts;
	while(i--)
	{
		pOut->m_fV *= g_TextureScale[0][1];
		pOut->m_fU *= g_TextureScale[0][0];
		pOut++;
	}

	if(!g_pCurTexture[g_CurTextureStage]->m_pSelf->m_bFullbrite || !g_bDrawGouraudFullbrites)
	{
		g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
			D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
	}
	else
	{
		g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
			D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);

		if(g_CV_FogEnable)
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);

		pOut = pVerts;
		i = nVerts;
		while(i--)
		{
			*((DWORD*)pOut->m_Color) = 0xFFFFFFFF;
			pOut++;
		}

		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
		g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
			D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);

		if(g_CV_FogEnable)
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
	}

	g_nWorldPoliesDrawn++;
}
#endif


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetGouraudBlend   [0x1001ab70]
// ----------------------------------------------------------------------- //

void d3d_SetGouraudBlend(int bNoBlend)
{
	if(!bNoBlend)
	{
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ONE);
	}

	if(g_CV_InvertHack)
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATEALPHA_ADDCOLOR);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_UnsetGouraudBlend   [0x1001abc0]
// ----------------------------------------------------------------------- //

void d3d_UnsetGouraudBlend()
{
	if(g_CV_InvertHack)
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FlushGouraudPolies   [0x1001abf0]
//
//	PURPOSE:	Draws all the polygons that d3d_QueueGouraudPoly put in
//				the lists, and frees the lists.
// ----------------------------------------------------------------------- //

void d3d_FlushGouraudPolies()
{
	GouraudGroup *pGroup, *pNextGroup;
	GouraudPolyRef *pRef, *pNextRef;

	for(pGroup=g_pGouraudPolies; pGroup; pGroup=pNextGroup)
	{
		pRef = pGroup->m_pPolies;
		pNextGroup = pGroup->m_pNext;
		while(pRef)
		{
			pNextRef = pRef->m_pNext;
			g_ClipFlags = pRef->m_ClipFlags;
			d3d_DrawGouraudPoly(pRef->m_pPoly);
			sb_Free(&g_DeferredPolyBank, pRef);
			pRef = pNextRef;
		}

		pGroup->m_pTexture->m_pGouraudGroup = NULL;
		sb_Free(&g_PolyGroupBank, pGroup);
	}

	g_pGouraudPolies = NULL;
}
