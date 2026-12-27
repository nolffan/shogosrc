// drawoverlays.cpp -- the global pan texture on the world.
//
// d3d.ren 0x10020d10 .. 0x10021860: 4 functions, 2896 bytes.
//
// The world polygons with the global pan texture (a texture that is
// mapped on the world in X and Z, for example cloud shadows).
// d3d_QueueTexturedPoly puts the polygons in a list (.bss 0x100466a0).
// d3d_DrawOverlays binds the pan texture and draws the list: each
// polygon is drawn with the pan texture, then it goes to the texture
// pass of the lightmapped world (as in lmsurfaces.cpp).
//
// Evidence: The .bss 0x100466a0 .. 0x100466b3 is used only here. The
// file name is not certain.
//
// Related source: lmsurfaces.cpp (the texture pass), drawgouraud.cpp
// (the same vertex and light code)
//
// Functions (retail address, size, name):
//   0x10020d10   384  d3d_DrawOverlays
//   0x10020e90  2336  d3d_DrawPanPoly (static: eax only)
//   0x100217b0    96  d3d_QueueTexturedPoly
//   0x10021810    80  d3d_SetupPanCoords

//
// Compiler flags: /Qip (not /Ot: retail pushes the arguments; per-file
// flags in d3d.dsp). The status of each function is in its ROUTINE
// comment (NEAR), or it is identical.

// Includes...

#include <math.h>
#include <string.h>
#include "d3d_state.h"
#ifndef ASSERT
	#define ASSERT(x)
#endif
#include "../lib/StdLith/struct_bank.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The vectors are the SDK's DVector (its assignment copies x, y, z).

#ifdef BLOOD2
// Blood II: the inline clippers and the types that they use. The other
// files with inline clippers have the same code.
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
	BYTE			m_Pad0C[0x18 - 0x0c];
	struct PolyGroup	*m_pGroup;		// +0x18 (the texture pass)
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
struct PolyRef
{
	WorldPoly		*m_pPoly;			// +0x00
	DWORD			m_iVert;			// +0x04: the first vertex in g_TLVertPool
	DWORD			m_nVerts;			// +0x08
	DWORD			m_bTransform;		// +0x0c: 0: the vertices in g_TLVertPool are good
	DWORD			m_ClipFlags;		// +0x10
	PolyRef			*m_pNext;			// +0x14
};

// The polygons of one texture (bank g_PolyGroupBank, 0x0c bytes).
struct PolyGroup
{
	SharedTexture	*m_pTexture;		// +0x00
	PolyRef			*m_pPolies;			// +0x04
	PolyGroup		*m_pNext;			// +0x08
};

// The global pan texture (RenderStruct +0xe0 (?)): a texture that is
// mapped on the world in the X and Z directions.
struct PanInfo
{
	SharedTexture	*m_pTexture;		// +0x00
	float			m_OffsetX;			// +0x04
	float			m_OffsetZ;			// +0x08
	float			m_ScaleX;			// +0x0c
	float			m_ScaleZ;			// +0x10
};

// common_draw.cpp


// d3d_draw.cpp
extern PolyGroup	*g_pPolyGroups;			// 0x10045fb8: the texture groups of the texture pass
extern StructBank	g_PolyGroupBank;			// 0x10045fbc: the PolyGroup bank
extern StructBank	g_DeferredPolyBank;			// 0x10045fd8: the PolyRef bank
extern BYTE			g_LightTableB[256];			// 0x10045eb0
extern BYTE			g_LightTableG[256];			// 0x10045db0
extern BYTE			g_LightTableR[256];			// 0x10045cb0
extern DWORD		g_nTLVertPool;				// 0x10046010
extern DWORD		g_nTLVertPool14;			// 0x10046014: the vertices used in g_TLVertPool
extern ClipVert		*g_TLVertPool;				// 0x10046018

BOOL	d3d_GrowTLVertPool(DWORD nWanted);		// 0x10010890 (d3d_draw.cpp)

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

#ifdef BLOOD2
#ifdef LITHTECH_MODERN
	#define MAX_PANPOLY_VERTS	CLIP_MAXVERTS
#else
	#define MAX_PANPOLY_VERTS	30		// 0x100095b7: the count of the array constructor
#endif
#else
#ifdef LITHTECH_MODERN
	#define MAX_PANPOLY_VERTS	CLIP_MAXVERTS
#else
	#define MAX_PANPOLY_VERTS	32
#endif
#endif
#define TLPOOL_GROWBY		1500


// Inlines...

// Puts a polygon on the texture group of its texture, for the texture
// pass (as lmsurfaces.cpp).
#ifdef BLOOD2
inline PolyRef* d3d_QueueTexturePass(WorldPoly *pPoly)		// (the caller sets m_nVerts)
#else
inline PolyRef* d3d_QueueTexturePass(WorldPoly *pPoly, int nVerts)
#endif
{
	SharedTexture *pTexture;
	PolyGroup *pGroup;
	PolyRef *pRef;

	pTexture = pPoly->m_pSurface->m_pTexture;
	pGroup = pTexture->m_pGroup;
	if(!pGroup)
	{
		pGroup = (PolyGroup*)sb_Allocate(&g_PolyGroupBank);
#ifdef LITHTECH_MODERN
		if(!pGroup)
			return(NULL);
#endif
		pGroup->m_pTexture = pTexture;
		pTexture->m_pGroup = pGroup;
		pGroup->m_pPolies = NULL;
		pGroup->m_pNext = g_pPolyGroups;
		g_pPolyGroups = pGroup;
	}

	pRef = (PolyRef*)sb_Allocate(&g_DeferredPolyBank);
#ifdef LITHTECH_MODERN
	if(!pRef)
		return(NULL);
#endif
	pRef->m_pNext = pGroup->m_pPolies;
	pGroup->m_pPolies = pRef;
	pRef->m_pPoly = pPoly;
	pRef->m_iVert = g_nTLVertPool14;
#ifndef BLOOD2
	pRef->m_nVerts = nVerts;
#endif
	return(pRef);
}

#ifdef BLOOD2
// Blood II calls the functions, and it has the inline clippers of
// b2_lmclip.h (d3d_XFormClipTL).
struct LMWorldPoly;
struct GouraudVert;
void	d3d_GetPolyVertices(WorldPoly *pPoly, SPolyVertex **ppVerts, DWORD *pnVerts);		// 0x10008f20 (drawworldmodel.cpp)
void	d3d_LightGouraudPoly(LMWorldPoly *pPoly, GouraudVert *pVerts, int nVerts);			// 0x10009000 (drawgouraud_new.cpp)

#else
// Gives the vertices of a polygon to draw (as d3d_GetPolyVertices,
// drawworldmodel 0x10027640).
inline void d3d_GetPanPolyVertices(WorldPoly *pPoly, SPolyVertex **ppVerts, DWORD *pnVerts)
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

// Adds the dynamic lights that touch a polygon to the colors of its
// vertices.
//
// RETAIL BUG: the loop uses m_nVertices, not the vertex count of
// d3d_GetPanPolyVertices. With FixTJunc the two counts are different.
inline void d3d_LightPanPoly(WorldPoly *pPoly, ClipVert *pVerts)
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

// Clips a polygon against the planes in nClipFlags, into the clip scratch
// buffer. FALSE when nothing is left.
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
#endif

// Copies nCount DWORDs from pSrc to pDest with inline assembly, as
// d3d_CopyDWords in lmsurfaces.cpp. Retail has the "repnz movsd" here
// (0x10021789), not a memcpy call.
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

// The copy of a texture for a texture stage, or NULL.
inline RTexture* d3d_FindStageTexture(RTexture *pTexture, DWORD iStage)
{
	while(pTexture)
	{
		if(pTexture->m_Stage == (BYTE)iStage)
			return pTexture;

		pTexture = pTexture->m_pNext;
	}

	return NULL;
}

// Puts a texture on its stage (as d3d_SetTextureDirect, texstage.cpp
// 0x10007c60, but the scale is set through a pointer).
inline void d3d_SetPolyTextureDirect(RTexture *pTexture)
{
	float *pScale;
	float fInvWidth, fInvHeight;

	g_pCurTexture[pTexture->m_Stage] = pTexture;
	if(pTexture->m_FrameCode != g_CurFrameCode)
	{
		dl_Remove(&pTexture->m_Link);
		dl_Insert(g_TextureList.m_pPrev, &pTexture->m_Link);
		g_pStruct->m_nTrisDrawn += pTexture->m_MemoryUse;
		pTexture->m_FrameCode = g_CurFrameCode;
	}

	g_pD3DDevice->SetTexture(pTexture->m_Stage, pTexture->m_pD3DTexture);

	fInvWidth = pTexture->m_fInvWidth;
	pScale = g_TextureScale[pTexture->m_Stage];
	fInvHeight = pTexture->m_fInvHeight;
	pScale[0] = fInvWidth;
	pScale[1] = fInvHeight;
	g_nTextureBinds++;
}

// Binds a texture to a texture stage (as d3d_SetTextureStage, texstage.cpp
// 0x10007d10). It gives FALSE when the texture cannot be loaded.
inline BOOL d3d_SetPolyTexture(SharedTexture *pTexture, DWORD iStage)
{
	RTexture *pRenderData, *pCur, *pNew;

	pRenderData = pTexture->m_pRenderData;
	if(pRenderData && (pCur = d3d_FindStageTexture(pRenderData, iStage)))
	{
		if(pCur == g_pCurTexture[iStage])
			return(TRUE);
	}
	else if(pRenderData = pTexture->m_pRenderData)
	{
		pNew = (RTexture*)d3d_SetTexture(pTexture, iStage, TRUE);
		if(!pNew)
			return(FALSE);

		pNew->m_pNext = pRenderData->m_pNext;
		pRenderData->m_pNext = pNew;
		pCur = pNew;
	}
	else
	{
		pCur = (RTexture*)d3d_SetTexture(pTexture, iStage, FALSE);
		if(!pCur)
			return(FALSE);
	}

	d3d_SetPolyTextureDirect(pCur);
	return(TRUE);
}


// Globals...
//
// .bss 0x100466a0 .. 0x100466b3. icl puts .bss in the reverse order of
// definition: the first global here has the highest address.

float		g_fPanOffsetZ;					// 0x100466b0
float		g_fPanOffsetX;					// 0x100466ac
float		g_fPanScaleZ;					// 0x100466a8
float		g_fPanScaleX;					// 0x100466a4
PolyRef		*g_pPanPolies;					// 0x100466a0


// Functions...

void d3d_SetupPanCoords();
static void d3d_DrawPanPoly(WorldPoly *pPoly);

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawOverlays   [0x10020d10]
//
//	PURPOSE:	Draws the polygons that d3d_QueueTexturedPoly put in the
//				list, with the global pan texture.
//
// ----------------------------------------------------------------------- //

void d3d_DrawOverlays()
{
	PolyRef *pRef, *pNext;

	if(g_pPanPolies)
	{
		d3d_SetPolyTexture(g_pGlobalPan->m_pTexture, g_CurTextureStage);
		d3d_SetupPanCoords();

		for(pRef=g_pPanPolies; pRef; pRef=pNext)
		{
			pNext = pRef->m_pNext;
			g_ClipFlags = pRef->m_ClipFlags;
			d3d_DrawPanPoly(pRef->m_pPoly);
			sb_Free(&g_DeferredPolyBank, pRef);
		}

		g_pPanPolies = NULL;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawPanPoly   [0x10020e90]
//
//	PURPOSE:	Draws one world polygon with the global pan texture, and
//				queues it for the texture pass.
//
//	NEAR:		2368 bytes, retail 2336. The vertex copy loop is near. The
//				light part is different: retail keeps the temporaries as
//				doubles, puts _ftol inline, and adds the distance terms in
//				another order (the same differences as
//				d3d_DrawGouraudPoly).
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
// Blood II 0x100095a0 (5,456 bytes, identical): the same work as Shogo's
// function, but the clippers, the bank code and the transform are inline,
// the light code is the function d3d_LightGouraudPoly, and the array of
// the vertices has 30 entries.

// Sets the texture coordinates of a vertex.
inline void d3d_SetPanUV(ClipVert *pVert, float u, float v)
{
	pVert->m_fU = u;
	pVert->m_fV = v;
}

static void d3d_DrawPanPoly(WorldPoly *pPoly)
{
	ClipVert verts[MAX_PANPOLY_VERTS], *pVerts, *pOut;
	SPolyVertex *pSrc;
	DVector *pVec;
	DWORD nVerts;
	int i;
	PolyRef *pRef;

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
		d3d_SetPanUV(pOut, (pVec->x + g_fPanOffsetX) * g_fPanScaleX, (pVec->z + g_fPanOffsetZ) * g_fPanScaleZ);
		pOut++;
		pSrc++;
	}

	pVerts = verts;
	d3d_LightGouraudPoly((LMWorldPoly*)pPoly, (GouraudVert*)pVerts, nVerts);
	if(d3d_XFormClipTL(&pVerts, (int*)&nVerts))
	{
		g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
			D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);

		pRef = d3d_QueueTexturePass(pPoly);
		pRef->m_nVerts = nVerts;
		if(pVerts != verts)
			pRef->m_bTransform = TRUE;
		else
			pRef->m_bTransform = FALSE;
		pRef->m_ClipFlags = g_ClipFlags;

		if(g_nTLVertPool14 + nVerts > g_nTLVertPool)
		{
			if(!d3d_GrowTLVertPool(g_nTLVertPool + nVerts + TLPOOL_GROWBY))
				return;
		}

		d3d_CopyDWords(&g_TLVertPool[g_nTLVertPool14], pVerts, nVerts * (sizeof(ClipVert) / 4));
		g_nTLVertPool14 += nVerts;
		g_nWorldPoliesDrawn += 1;
	}
}
#else
static void d3d_DrawPanPoly(WorldPoly *pPoly)
{
	ClipVert verts[MAX_PANPOLY_VERTS], *pVerts, *pOut, *pStart;
	SPolyVertex *pSrc;
	DVector *pVec;
	DWORD nPolyVerts;
	int nVerts, i;
	PolyRef *pRef;

	pStart = verts;
	d3d_GetPanPolyVertices(pPoly, &pSrc, &nPolyVerts);
	nVerts = nPolyVerts;
#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(nVerts > CLIP_MAXVERTS)
		return;
#endif

	pOut = verts;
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
		pOut->m_fV = (g_fPanOffsetZ + pVec->z) * g_fPanScaleZ;
		pOut->m_fU = (g_fPanOffsetX + pVec->x) * g_fPanScaleX;
		pOut++;
		pSrc++;
	}

	pVerts = pStart;

	d3d_LightPanPoly(pPoly, verts);

	if(!d3d_XFormClip(&pVerts, &nVerts))
		return;

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
		D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);

	pRef = d3d_QueueTexturePass(pPoly, nVerts);
#ifdef LITHTECH_MODERN
	if(!pRef)
		return;
#endif
	if(pVerts == verts)
		pRef->m_bTransform = FALSE;
	else
		pRef->m_bTransform = TRUE;
	pRef->m_ClipFlags = g_ClipFlags;

	if(g_nTLVertPool14 + nVerts > g_nTLVertPool)
	{
		if(!d3d_GrowTLVertPool(g_nTLVertPool + nVerts + TLPOOL_GROWBY))
			return;
	}

	d3d_CopyDWords(&g_TLVertPool[g_nTLVertPool14], pVerts, nVerts * (sizeof(ClipVert) / 4));
	g_nTLVertPool14 += nVerts;
	g_nWorldPoliesDrawn += 1;
}
#endif

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_QueueTexturedPoly   [0x100217b0]
//
//	PURPOSE:	Puts a world polygon in the list of d3d_DrawOverlays.
//
// ----------------------------------------------------------------------- //

void d3d_QueueTexturedPoly(WorldPoly *pPoly)
{
	PolyRef *pRef, *pOld;

	pRef = (PolyRef*)sb_Allocate(&g_DeferredPolyBank);
	if(pRef)
	{
		pOld = g_pPanPolies;
		pRef->m_ClipFlags = g_ClipFlags;
		g_pPanPolies = pRef;
		pRef->m_pPoly = pPoly;
		pRef->m_pNext = pOld;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetupPanCoords   [0x10021810]
//
//	PURPOSE:	Sets the scale and the offset of the pan texture
//				coordinates.
// ----------------------------------------------------------------------- //

void d3d_SetupPanCoords()
{
	if(g_pGlobalPan)
	{
		g_fPanScaleX = g_TextureScale[g_b1PassLightmaps][0] / g_pGlobalPan->m_ScaleX;
		g_fPanScaleZ = g_TextureScale[g_b1PassLightmaps][1] / g_pGlobalPan->m_ScaleZ;
		g_fPanOffsetX = g_pGlobalPan->m_OffsetX;
		g_fPanOffsetZ = g_pGlobalPan->m_OffsetZ;
	}
}
