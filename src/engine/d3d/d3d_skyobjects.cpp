// d3d_skyobjects.cpp -- the objects of the sky (the sky world models, the
// sky sprites and the sky polygrids).
//
// d3d.ren 0x100126a0 .. 0x10013240: 2 functions, 2976 bytes.
//
// The engine gives a list of the objects of the sky in the scene
// description (+0xa0, +0xa4). 0x10012f00 draws them with the sky view
// (0x10046730) and the sky fog. The sky world models are drawn here as
// gouraud polygons (0x100126a0); the sprites and the polygrids are drawn
// with the functions of drawsprite and drawpolygrid.
//
// Evidence: Register entry 0x100126a8 is called from 0x10012f00. A new
// pool starts at 0x100126a0. 0x10012f00 is called from drawsky
// (0x10024210).
//
// Related source: PH d3d_skyobjects.cpp
//
// Functions (retail address, size, name):
//   0x100126a0  2144  d3d_DrawSkyPoly (?) (register entry 0x100126a8)
//   0x10012f00   832  d3d_DrawSkyObjects (?)


// Includes...

#include <math.h>
#include "d3d_state.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

#ifdef BLOOD2
// Blood II: the inline clippers and the types that they use.
#define B2_LMCLIP_OWN_TEXTURE
#include "../../engine-blood2/d3d/b2_lmclip.h"
#endif

// The engine's world (src/engine/inc/de_world.h), as this file uses it.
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
	BYTE			m_Pad00[0x28];
	DWORD			m_Flags;			// +0x28
	BYTE			m_Pad2C[0x30 - 0x2c];
	BYTE			m_ColorR;			// +0x30
	BYTE			m_ColorG;			// +0x31
	BYTE			m_ColorB;			// +0x32
	BYTE			m_ColorA;			// +0x33
	BYTE			m_Pad34[0x38 - 0x34];
	DVector			m_Pos;				// +0x38
	BYTE			m_Pad44[0x6e - 0x44];
#ifdef BLOOD2
	char			m_ObjectType;		// +0x6e
#else
	BYTE			m_ObjectType;		// +0x6e
#endif
	BYTE			m_Pad6F[0x128 - 0x6f];
	float			m_LightRadius;		// +0x128 (DynamicLight)
};

struct WorldModelInstance
{
	BYTE			m_Pad00[0x128];
	WorldData		*m_pWorldData;		// +0x128
	DMatrix			m_Transform;		// +0x12c
};

// The engine's SharedTexture, as this file uses it.
struct SharedTexture
{
	BYTE			m_Pad00[0x08];
	RTexture		*m_pRenderData;		// +0x08
};

// The scene description of the engine, as this file uses it.
struct SceneDesc
{
	BYTE			m_Pad00[0xa0];
	LTObject		**m_SkyObjects;		// +0xa0
	long			m_nSkyObjects;		// +0xa4
};

#ifndef BLOOD2	// (b2_lmclip.h)
// The view state (common_draw.cpp, 0x3cc bytes).
struct ViewParams
{
	BYTE			m_Pad000[0x11c];
	DMatrix			m_mView;			// +0x11c
	BYTE			m_Pad15C[0x21c - 0x15c];
	float			m_ProjXScale;		// +0x21c
	float			m_ProjXAdd;			// +0x220
	float			m_ProjYScale;		// +0x224
	float			m_ProjYAdd;			// +0x228
	float			m_ProjZScale;		// +0x22c
	float			m_ProjZAdd;			// +0x230
	BYTE			m_Pad234[0x3b4 - 0x234];
	DVector			m_Pos;				// +0x3b4
	DVector			m_SkyViewPos;		// +0x3c0
};
#endif

extern ViewParams	g_SkyViewParams;		// 0x10046730 (drawsky.cpp (?)) the sky view
extern BYTE			g_LightTableR[256];		// 0x10045cb0 (d3d_draw.cpp (?))
extern BYTE			g_LightTableG[256];		// 0x10045db0 (d3d_draw.cpp (?))
extern BYTE			g_LightTableB[256];		// 0x10045eb0 (d3d_draw.cpp (?))

void	d3d_SetTranslucentStates();				// 0x100107a0 (d3d_draw.cpp)
void	d3d_UnsetTranslucentStates(int bZWrite);	// 0x10010830 (d3d_draw.cpp)
void	d3d_DrawPolyGrid(LTObject *pObject, ViewParams *pParams, DWORD flags);	// 0x10021d50 (drawpolygrid.cpp)
void	d3d_DrawSprite(ViewParams *pParams, LTObject *pObject);	// 0x100260a0 (drawsprite.cpp)

#ifdef BLOOD2
#include "../../engine-blood2/d3d/b2_bindtexture.h"

struct LMWorldPoly;
struct GouraudVert;
void	d3d_GetPolyVertices(WorldPoly *pPoly, SPolyVertex **ppVerts, DWORD *pnVerts);		// 0x10008f20 (drawworldmodel.cpp)
void	d3d_LightGouraudPoly(LMWorldPoly *pPoly, GouraudVert *pVerts, int nVerts);			// 0x10009000 (drawgouraud_new.cpp)
#else
// The six clippers (drawmodel_tri.cpp). The first argument is not used.
struct ClipVert;
int		ClipNear(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppBuf);	// 0x10005f20
int		ClipLeft(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppBuf);	// 0x100061f0
int		ClipTop(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppBuf);		// 0x100064c0
int		ClipRight(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppBuf);	// 0x10006780
int		ClipBottom(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppBuf);	// 0x10006a40
int		ClipFar(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppBuf);		// 0x10006d10
#endif


// Defines...

#define NF_IN				1
#define NF_OUT				2

#define OT_WORLDMODEL		2
#define OT_SPRITE			3
#define OT_POLYGRID			7

#define SURF_INVISIBLE		4
#define SURF_TRANSLUCENT	8

#ifdef LITHTECH_MODERN
#define MAX_SKYPOLY_VERTS	CLIP_MAXVERTS
#else
#define MAX_SKYPOLY_VERTS	40
#endif
#define SKY_NODESTACK_SIZE	500


// Functions...

#ifndef BLOOD2
// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetSkyPolyVertices
//
//	PURPOSE:	Gives the vertices of a polygon to draw (an inline copy of
//				d3d_GetPolyVertices, drawworldmodel 0x10027640).
// ----------------------------------------------------------------------- //

inline void d3d_GetSkyPolyVertices(WorldPoly *pPoly, SPolyVertex **ppVerts, DWORD *pnVerts)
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
#endif


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DisableSkyTexture
//
//	PURPOSE:	Takes the texture off the current texture stage.
// ----------------------------------------------------------------------- //

inline void d3d_DisableSkyTexture()
{
	if (g_pCurTexture[g_CurTextureStage])
	{
		g_pD3DDevice->SetTexture(0, NULL);
		g_pCurTexture[g_CurTextureStage] = NULL;
	}
}


#ifdef BLOOD2
// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawSkyPoly   [Blood II 0x1001a440]
//
//	PURPOSE:	Draws one polygon of a sky world model as a gouraud
//				polygon: the transform of the object, the dynamic lights,
//				the sky view, the clip and the projection. Blood II has the
//				inline clippers and the inline texture bind of the other
//				world drawers. The light code is the function
//				d3d_LightGouraudPoly.
// ----------------------------------------------------------------------- //

// Sets the texture coordinates of a vertex.
inline void d3d_SetSkyUV(ClipVert *pVert, float u, float v)
{
	pVert->m_fU = u;
	pVert->m_fV = v;
}

// Sets the scaled texture coordinates of a vertex.
inline void d3d_ScaleSkyUV(ClipVert *pVert, float v, float u)
{
	pVert->m_fV = v;
	pVert->m_fU = u;
}

void d3d_DrawSkyPoly(WorldPoly *pPoly, DMatrix *pTransform)
{
	ClipVert verts[MAX_SKYPOLY_VERTS], *pVerts, *pOut;
	SPolyVertex *pSrc;
	DWORD nVerts, i;
	float rhw, x, y, z;

	// The vertices, in the space of the sky.
	pOut = verts;
	d3d_GetPolyVertices(pPoly, &pSrc, &nVerts);
#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(nVerts > CLIP_MAXVERTS)
		return;
#endif

	for(i=nVerts; i > 0; i--)
	{
		MatVMul_H((DVector*)&pOut->m_vPos, pTransform, &pSrc->m_Vertex->m_Vec);
		pOut->m_Color[2] = g_LightTableR[pSrc->m_ColorR];
		pOut->m_Color[1] = g_LightTableG[pSrc->m_ColorG];
		pOut->m_Color[0] = g_LightTableB[pSrc->m_ColorB];
		pOut->m_Color[3] = g_CurObjectAlpha;
		d3d_SetSkyUV(pOut, pSrc->m_U, pSrc->m_V);
		pOut++;
		pSrc++;
	}

	// The dynamic lights.
	pVerts = verts;
	d3d_LightGouraudPoly((LMWorldPoly*)pPoly, (GouraudVert*)pVerts, nVerts);

	// The sky view.
	i = nVerts;
	pOut = pVerts;
	while(i--)
	{
		x = g_SkyViewParams.m_mWorldToCamera.m[0][0]*pOut->m_vPos.x + g_SkyViewParams.m_mWorldToCamera.m[0][1]*pOut->m_vPos.y + g_SkyViewParams.m_mWorldToCamera.m[0][2]*pOut->m_vPos.z + g_SkyViewParams.m_mWorldToCamera.m[0][3];
		y = g_SkyViewParams.m_mWorldToCamera.m[1][0]*pOut->m_vPos.x + g_SkyViewParams.m_mWorldToCamera.m[1][1]*pOut->m_vPos.y + g_SkyViewParams.m_mWorldToCamera.m[1][2]*pOut->m_vPos.z + g_SkyViewParams.m_mWorldToCamera.m[1][3];
		z = g_SkyViewParams.m_mWorldToCamera.m[2][0]*pOut->m_vPos.x + g_SkyViewParams.m_mWorldToCamera.m[2][1]*pOut->m_vPos.y + g_SkyViewParams.m_mWorldToCamera.m[2][2]*pOut->m_vPos.z + g_SkyViewParams.m_mWorldToCamera.m[2][3];
		pOut->m_vPos.x = x;
		pOut->m_vPos.y = y;
		pOut->m_vPos.z = z;
		pOut++;
	}

	// The clip (all the planes).
	if(!LMClipPoly(CPLANE_NEAR|CPLANE_FAR|CPLANE_LEFT|CPLANE_TOP|CPLANE_RIGHT|CPLANE_BOTTOM, &pVerts, (int*)&nVerts))
		return;

	// The texture.
	if(g_CV_ShowSkySplits || !pPoly->m_pSurface->m_pTexture)
		d3d_DisableSkyTexture();
	else if(!d3d_BindTexture((SharedTexture*)pPoly->m_pSurface->m_pTexture, g_CurTextureStage))
		d3d_DisableSkyTexture();

	// The projection.
	pOut = pVerts;
	i = nVerts;
	while(i)
	{
		i--;
		rhw = 1.0f / pOut->m_vPos.z;
		pOut->m_fRHW = rhw;
		pOut->m_vPos.x = (pOut->m_vPos.x*g_SkyViewParams.m_fProjScaleX + pOut->m_vPos.z*g_SkyViewParams.m_fProjCenterX) * rhw;
		pOut->m_vPos.y = (pOut->m_vPos.y*g_SkyViewParams.m_fProjScaleY + pOut->m_vPos.z*g_SkyViewParams.m_fProjCenterY) * rhw;
		pOut->m_vPos.z = (pOut->m_vPos.z*g_SkyViewParams.m_fProjScaleZ + g_SkyViewParams.m_fProjOffsetZ) * rhw;
		d3d_ScaleSkyUV(pOut, pOut->m_fV * g_TextureScale[0][1], pOut->m_fU * g_TextureScale[0][0]);
		pOut++;
	}

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
		D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
}
#else
// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetSkyPolyTexture
//
//	PURPOSE:	Binds a texture to the current texture stage. It gives
//				FALSE when the texture cannot be loaded.
// ----------------------------------------------------------------------- //

inline BOOL d3d_SetSkyPolyTexture(SharedTexture *pTexture)
{
	DWORD stage;
	RTexture *pData, *pFirst;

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


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_LightSkyPoly
//
//	PURPOSE:	Adds the dynamic lights that touch a polygon to the colors
//				of its vertices.
//
//	NOTE:		RETAIL BUG: the loop uses m_nVertices, not the vertex count
//				of d3d_GetSkyPolyVertices. With FixTJunc the two counts are
//				different.
// ----------------------------------------------------------------------- //

inline void d3d_LightSkyPoly(WorldPoly *pPoly, D3DTLVERTEX *pVerts)
{
	D3DTLVERTEX *pOut;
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

			pOut = pVerts;
#ifdef LITHTECH_MODERN
			for (i=g_CV_FixTJunc ? pPoly->m_nExtraVertices : pPoly->m_nVertices; i; i--)
#else
			for (i=pPoly->m_nVertices; i; i--)
#endif
			{
				vDelta.x = pOut->sx - vLightPos.x;
				vDelta.y = pOut->sy - vLightPos.y;
				vDelta.z = pOut->sz - vLightPos.z;
				distSqr = vDelta.x*vDelta.x + vDelta.y*vDelta.y + vDelta.z*vDelta.z;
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
					((BYTE*)&pOut->color)[2] = (BYTE)newR;
					((BYTE*)&pOut->color)[0] = (BYTE)newB;
				}

				pOut++;
			}
		}
	}

}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawSkyPoly   [0x100126a0]
//
//	PURPOSE:	Draws one polygon of a sky world model as a gouraud
//				polygon: the transform of the object, the dynamic lights,
//				the sky view, the clip and the projection.
//
// NEAR: 2152 bytes, retail 2136. The structure and the order of the code
// are the same. The registers and the frame are not: retail keeps the
// vertex count in esi and pOut in edi in the first loop (ours keeps them
// in the frame, because ours keeps the address of verts in ebx for the
// light loop), and the x87 order of the light code is not the same.
// Tried: the light code inline or not, the loop forms (i=0..n, n..0),
// the compare forms (dist < 0, 0 > dist), the order of the declarations.
// ----------------------------------------------------------------------- //

void d3d_DrawSkyPoly(WorldPoly *pPoly, DMatrix *pTransform)
{
	D3DTLVERTEX verts[MAX_SKYPOLY_VERTS], *pVerts, *pOut;
	DWORD nVerts, i;
	SPolyVertex *pSrc;
	DVector *pVec;
	float rhw, x, y, z;
	D3DTLVERTEX *pClipVerts, *pClipBuf;
	DWORD nClipVerts;

	// The vertices, in the space of the sky.
	d3d_GetSkyPolyVertices(pPoly, &pSrc, &nVerts);
#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(nVerts > CLIP_MAXVERTS)
		return;
#endif

	pOut = verts;
	for (i=nVerts; i > 0; i--)
	{
		pVec = &pSrc->m_Vertex->m_Vec;
		rhw = 1.0f / (pTransform->m[3][0]*pVec->x + pTransform->m[3][1]*pVec->y + pTransform->m[3][2]*pVec->z + pTransform->m[3][3]);
		pOut->sx = (pTransform->m[0][0]*pVec->x + pTransform->m[0][1]*pVec->y + pTransform->m[0][2]*pVec->z + pTransform->m[0][3]) * rhw;
		pOut->sy = (pTransform->m[1][0]*pVec->x + pTransform->m[1][1]*pVec->y + pTransform->m[1][2]*pVec->z + pTransform->m[1][3]) * rhw;
		pOut->sz = (pTransform->m[2][0]*pVec->x + pTransform->m[2][1]*pVec->y + pTransform->m[2][2]*pVec->z + pTransform->m[2][3]) * rhw;
		((BYTE*)&pOut->color)[2] = g_LightTableR[pSrc->m_ColorR];
		((BYTE*)&pOut->color)[1] = g_LightTableG[pSrc->m_ColorG];
		((BYTE*)&pOut->color)[0] = g_LightTableB[pSrc->m_ColorB];
		((BYTE*)&pOut->color)[3] = g_CurObjectAlpha;
		pOut->tv = pSrc->m_V;
		pOut->tu = pSrc->m_U;
		pOut++;
		pSrc++;
	}

	pVerts = verts;

	// The dynamic lights.
	d3d_LightSkyPoly(pPoly, verts);

	// The sky view.
	pOut = pVerts;
	for (i=nVerts; i; i--)
	{
		x = pOut->sx;
		y = pOut->sy;
		z = pOut->sz;
		pOut->sz = g_SkyViewParams.m_mView.m[2][0]*x + g_SkyViewParams.m_mView.m[2][1]*y + g_SkyViewParams.m_mView.m[2][2]*z + g_SkyViewParams.m_mView.m[2][3];
		pOut->sy = g_SkyViewParams.m_mView.m[1][0]*x + g_SkyViewParams.m_mView.m[1][1]*y + g_SkyViewParams.m_mView.m[1][2]*z + g_SkyViewParams.m_mView.m[1][3];
		pOut->sx = g_SkyViewParams.m_mView.m[0][0]*x + g_SkyViewParams.m_mView.m[0][1]*y + g_SkyViewParams.m_mView.m[0][2]*z + g_SkyViewParams.m_mView.m[0][3];
		pOut++;
	}

	// The clip (all the planes).
	pClipBuf = (D3DTLVERTEX*)g_pClipScratch;
	pClipVerts = pVerts;
	nClipVerts = nVerts;
	{
		DWORD unused;
		if (!ClipNear(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
			return;
	}
	{
		DWORD unused;
		if (!ClipLeft(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
			return;
	}
	{
		DWORD unused;
		if (!ClipTop(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
			return;
	}
	{
		DWORD unused;
		if (!ClipRight(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
			return;
	}
	{
		DWORD unused;
		if (!ClipBottom(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
			return;
	}
	{
		DWORD unused;
		if (!ClipFar(&unused, (ClipVert**)&pClipVerts, (int*)&nClipVerts, (ClipVert**)&pClipBuf))
			return;
	}

	nVerts = nClipVerts;
	pVerts = pClipVerts;

	// The texture.
	if (!g_CV_ShowSkySplits && pPoly->m_pSurface->m_pTexture)
	{
		if (!d3d_SetSkyPolyTexture((SharedTexture*)pPoly->m_pSurface->m_pTexture))
			d3d_DisableSkyTexture();
	}
	else
	{
		d3d_DisableSkyTexture();
	}

	// The projection.
	pOut = pVerts;
	for (i=nVerts; i; i--)
	{
		rhw = 1.0f / pOut->sz;
		pOut->rhw = rhw;
		pOut->sx = (pOut->sx*g_SkyViewParams.m_ProjXScale + pOut->sz*g_SkyViewParams.m_ProjXAdd) * rhw;
		pOut->sy = (pOut->sy*g_SkyViewParams.m_ProjYScale + pOut->sz*g_SkyViewParams.m_ProjYAdd) * rhw;
		pOut->sz = (pOut->sz*g_SkyViewParams.m_ProjZScale + g_SkyViewParams.m_ProjZAdd) * rhw;
		pOut->tv *= g_TextureScale[0][1];
		pOut->tu *= g_TextureScale[0][0];
		pOut++;
	}

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
		D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
}
#endif


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_IsTranslucentBsp
//
//	PURPOSE:	Tells if a world model is translucent: the surface of its
//				first polygon tells it.
// ----------------------------------------------------------------------- //

inline BOOL d3d_IsTranslucentBsp(WorldBsp *pBsp)
{
	if (pBsp->m_nPolies > 0)
		return((pBsp->m_Polies[0]->m_pSurface->m_Flags & SURF_TRANSLUCENT) != 0);

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawSkyObjects   [0x10012f00]
//
//	PURPOSE:	Draws the objects of the sky with the sky view, without
//				the Z buffer and with the sky fog.
//
// NEAR: the same 832 bytes. Only the last call is not the same: retail
// loads the SetTextureStageState pointer into ecx and calls ecx; ours
// calls through memory (call *0xa0(%ecx)).
// ----------------------------------------------------------------------- //

void d3d_DrawSkyObjects()
{
	Node *stack[SKY_NODESTACK_SIZE], **pStack;
	Node *pNode;
	DWORD oldColorOp;
	LTObject *pObj;
	WorldBsp *pBsp;
	long side;
	char bTranslucent;
	long i;

	bTranslucent = FALSE;

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, FALSE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGTABLESTART, *((DWORD*)&g_CV_SkyFogNearZ));
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGTABLEEND, *((DWORD*)&g_CV_SkyFogFarZ));
	g_pD3DDevice->GetTextureStageState(1, D3DTSS_COLOROP, &oldColorOp);
	g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

	for (i=0; i < g_pSceneDesc->m_nSkyObjects; i++)
	{
		pObj = g_pSceneDesc->m_SkyObjects[i];
		if (!(pObj->m_Flags & FLAG_VISIBLE))
			continue;

		if (pObj->m_ObjectType == OT_WORLDMODEL)
		{
			{
				if (d3d_IsTranslucentBsp(((WorldModelInstance*)pObj)->m_pWorldData->m_pOriginalBsp))
				{
					if (!bTranslucent)
					{
						d3d_SetTranslucentStates();
						bTranslucent = TRUE;
					}
				}
				else
				{
					if (bTranslucent)
					{
						g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);
						g_pD3DDevice->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ONE);
						d3d_UnsetTranslucentStates(FALSE);
						bTranslucent = FALSE;
					}
				}

				pBsp = ((WorldModelInstance*)pObj)->m_pWorldData->m_pWorldBsp;
				if (pBsp->m_nPolies > 0)
				{
					pStack = stack;
					pNode = pBsp->m_RootNode;
					for (;;)
					{
						if (pNode->m_Flags & (NF_IN|NF_OUT))
						{
							do
							{
								if (pStack == stack)
									goto Done;

								pNode = *--pStack;
							}
							while (pNode->m_Flags & (NF_IN|NF_OUT));
						}

						if (pNode->m_pPlane->m_Normal.x*g_SkyViewParams.m_Pos.x + pNode->m_pPlane->m_Normal.y*g_SkyViewParams.m_Pos.y +
							pNode->m_pPlane->m_Normal.z*g_SkyViewParams.m_Pos.z - pNode->m_pPlane->m_Dist > 0.0f)
						{
							side = 1;
							if (!(pNode->m_pPoly->m_pSurface->m_Flags & SURF_INVISIBLE))
								d3d_DrawSkyPoly(pNode->m_pPoly, &((WorldModelInstance*)pObj)->m_Transform);
						}
						else
						{
							side = 0;
						}

						*pStack++ = pNode->m_Sides[side];
						pNode = pNode->m_Sides[!side];
					}
Done:;
				}
			}
		}
		else if (pObj->m_ObjectType == OT_POLYGRID)
		{
			{
				if (pObj->m_ColorA != 255)
				{
					if (!bTranslucent)
					{
						d3d_SetTranslucentStates();
						bTranslucent = TRUE;
					}
				}
				else
				{
					if (bTranslucent)
					{
						d3d_UnsetTranslucentStates(FALSE);
						bTranslucent = FALSE;
					}
				}

				d3d_DrawPolyGrid(pObj, &g_SkyViewParams, 1);
			}
		}
		else if (pObj->m_ObjectType == OT_SPRITE)
		{
			{
				if (!bTranslucent)
				{
					d3d_SetTranslucentStates();
					bTranslucent = TRUE;
				}

				d3d_DrawSprite(&g_SkyViewParams, pObj);
			}
		}
	}

	if (bTranslucent)
		d3d_UnsetTranslucentStates(FALSE);

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, g_bZBufferEnable);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGTABLESTART, *((DWORD*)&g_CV_FogNearZ));
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGTABLEEND, *((DWORD*)&g_CV_FogFarZ));
	g_pD3DDevice->SetTextureStageState(1, D3DTSS_COLOROP, oldColorOp);
}
