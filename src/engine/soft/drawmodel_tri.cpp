// drawmodel_tri.cpp -- the model triangles.
//
// soft.ren 0x10015f70 .. 0x100199b0: 4 functions, 14912 bytes.
//
// Three model draw functions 0x10015f70 (7744 bytes), 0x10018130 (5888
// bytes) and 0x10019830 (drawmodel.cpp calls them) with the triangle clip
// test 0x10017db0 (also called from drawpolygrid.cpp).
//
// Evidence: The pool .data1 0x100640e0 .. 0x10064113 is continuous and
// only these functions use it. The .bss 0x1005becc .. 0x1005bedf (the
// texture of the triangles) is used only by the three draw functions.
// Retail calls soft_ClipTriangle and the draw functions with stack
// arguments: this object does not have /Qip (drawmodel.cpp has it).
//
// Flags: no /Qip.
//
// Related source: d3d.ren drawmodel_tri.cpp
//
// Functions (retail address, size, name, status):
//   0x10015f70  7744  soft_DrawModelZBias                                 NEAR
//   0x10017db0   896  soft_ClipTriangle                                   identical
//   0x10018130  5888  soft_DrawModelClipped                               NEAR
//   0x10019830   384  soft_DrawModelSimple                                identical


// Includes...

#include "common_stuff.h"
#include "fixedarray.h"



// Defined in other files (to headers at integration)

// rast_draw.h (range A) does not compile yet: these are its declarations.

// The 32-byte vertex of the triangles (view space before the projection,
// screen space after it).
struct RastVert
{
	float			x, y, z;			// 0x00
	float			rhw;				// 0x0c
	union
	{
		DWORD		color;				// 0x10
		BYTE		rgba[4];			// 0x10 (b, g, r, a)
	};
	DWORD			specular;			// 0x14
	float			u, v;				// 0x18
};

// The texture coordinates of a vertex.
struct UVPair
{
	float			u, v;
};

// The texture coordinates of the three vertices of a triangle.
struct RastUV
{
	UVPair			m_Verts[3];
};

class CRasterizer
{
public:
	void			SetTexture(void *pTexture);							// 0x1000a230
	void			SetAlpha(BYTE alpha);								// 0x1000a290
	void			DrawTriangle(RastVert **ppVerts, RastUV *pUVs);		// 0x1000a2d0
};

// The engine object (de_objects.h), as this file reads it.
struct LTObject
{
	BYTE			m_Pad00[0x33];
	BYTE			m_ColorA;			// 0x33
	BYTE			m_Pad34[0x128 - 0x34];
};

struct ModelInstance : public LTObject
{
	void			*m_pSkin;			// 0x128 (a texture)
	BYTE			m_Pad12C[0x140 - 0x12c];
	void			*m_pModel;			// 0x140
};


// A model triangle (10 bytes).
struct ModelTri
{
	WORD			m_Indices[3];		// 0x00
	BYTE			m_Pad06[3];
	BYTE			m_iNode;			// 0x09
};

// The model (ModelInstance::m_pModel), as this file reads it.
struct Model
{
	BYTE			m_Pad00[0xa0];
	DWORD			m_nTris;			// 0xa0
	ModelTri		*m_Tris;			// 0xa4
	UVPair			*m_UVs;				// 0xa8 (3 for each triangle)
	BYTE			m_PadAC[0xc0 - 0xac];
	float			m_MipmapOffset;		// 0xc0
};

// A mipmap description (12 bytes) of the texture data.
struct TextureMip
{
	int				m_Width;
	int				m_Height;
	BYTE			*m_pData;
};

struct TextureData
{
	BYTE			m_Pad00[0x14];
	TextureMip		m_Mipmaps[4];		// 0x14
};

// The texture that soft_texture.cpp selected (.data 0x10037b20).
struct SoftTexture
{
	TextureData		*m_pData;			// 0x00
	DWORD			m_iMipmap;			// 0x04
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

// A link of an object queue (0x10 bytes, from g_ObjectLinkBank).
struct ObjectLink
{
	DLink		m_Link;
	LTObject	*m_pObject;
};

// The view state (common_draw.cpp), as this file reads it.
struct ViewParams
{
	BYTE			m_Pad000[0x88];
	float			m_NearZ;					// +0x088
	float			m_FarZ;						// +0x08c
	float			m_FarZ2;					// +0x090
	BYTE			m_Pad094[0x15c - 0x94];
	float			m_DeviceTimesProjection[4][4];	// +0x15c
	BYTE			m_Pad19C[0x21c - 0x19c];
	float			m_fProjX;					// +0x21c
	float			m_fProjXZ;					// +0x220
	float			m_fProjY;					// +0x224
	float			m_fProjYZ;					// +0x228
	float			m_fProjZ;					// +0x22c
	float			m_fProjZW;					// +0x230
};

struct ClipVert;

extern StructBank		g_ObjectLinkBank;			// 0x1003b978
extern DLink			g_OpaqueModels;				// 0x1003cfd0 (soft_model.cpp)
extern float			g_fModelDist;				// 0x1003cfec (soft_model.cpp)
extern long				g_iModelLOD;				// 0x1003cff0 (soft_model.cpp)
extern ModelInstance	*g_pInstance;				// 0x1003cff8 (soft_model.cpp)
extern Model			*g_pModel;					// 0x1003cffc (soft_model.cpp)
extern RastVert			**g_ppModelVerts;			// 0x1003cf54 (soft_model.cpp)
extern void				*g_pModelTriBuf;			// 0x1003cf84 (soft_model.cpp: a visible flag for each node)
extern ModelHookData	g_ModelHookData;			// 0x10037970 (soft_model.cpp)
#include "soft_context.h"

#include "common_draw.h"

#include "soft_texture.h"
extern CRasterizer		g_Rasterizer;				// 0x1005be20 (soft_frame.cpp)

float	soft_MatVMul_H(_CVector<float> *pDest, DMatrix *pMat, _CVector<float> *pSrc);	// 0x10014700 (soft_context.cpp): returns the rhw
void	soft_DrawModel(ModelInstance *pInstance);	// 0x10010c60 (soft_model.cpp: the model queue)



// Defines...

#define CLIP_NEAR		0x01
#define CLIP_FAR		0x02
#define CLIP_LEFT		0x04
#define CLIP_TOP		0x08
#define CLIP_RIGHT		0x10
#define CLIP_BOTTOM		0x20


// ----------------------------------------------------------------------- //
// The polygon clipper (the shared clip header of the renderer (?)). It is
// the clipper of d3d.ren drawmodel_tri.cpp: here icl puts all of it
// inline.
// ----------------------------------------------------------------------- //

// The constructor of the fixed array (fixedarray.h). This file has no
// /Qip: icl does not put it inline, and the linker folds it into
// 0x10005e50 (drawsky.cpp).
FIXEDARRAY_DEFINE_CTOR()


// Rounds f to the nearest integer (n) in the mode of the FPU.
#define ROUND_F(f, n) \
{ \
	float fRound = (f); \
	__asm fld fRound \
	__asm fistp n \
}

// The color channel i of a clipped vertex.
#define LERP_CLIP_COLOR(pA, pB, pDest, t, i) \
{ \
	DWORD a = (pA)->rgba[i], b = (pB)->rgba[i]; \
	long n; \
	ROUND_F(a + (int)(b - a) * (t), n) \
	(pDest)->rgba[i] = (BYTE)n; \
}

// The texture coordinates and the color of a clipped vertex.
#define LERP_CLIP_VERT(pA, pB, pDestIn, t) \
{ \
	RastVert *pDest = (pDestIn); \
	(pDest)->u = ((pB)->u - (pA)->u) * (t) + (pA)->u; \
	(pDest)->v = ((pB)->v - (pA)->v) * (t) + (pA)->v; \
	LERP_CLIP_COLOR(pA, pB, pDest, t, 2) \
	LERP_CLIP_COLOR(pA, pB, pDest, t, 1) \
	LERP_CLIP_COLOR(pA, pB, pDest, t, 0) \
	LERP_CLIP_COLOR(pA, pB, pDest, t, 3) \
}

// The clipped vertex of an edge for each plane: t gets the position of
// the plane on the edge a .. b.
#define CLIP_EDGE_NEAR(a, b, dstIn, t) \
{ \
	RastVert *dst = (dstIn); \
	t = (g_ViewParams.m_NearZ - (a)->z) / ((b)->z - (a)->z); \
	(dst)->x = ((b)->x - (a)->x) * t + (a)->x; \
	(dst)->y = ((b)->y - (a)->y) * t + (a)->y; \
	(dst)->z = g_ViewParams.m_NearZ; \
}

#define CLIP_EDGE_LEFT(a, b, dstIn, t) \
{ \
	RastVert *dst = (dstIn); \
	float fZ; \
	t = -((a)->x + (a)->z) / ((b)->x - (a)->x + (b)->z - (a)->z); \
	(dst)->y = ((b)->y - (a)->y) * t + (a)->y; \
	fZ = ((b)->z - (a)->z) * t + (a)->z; \
	(dst)->z = fZ; \
	(dst)->x = -fZ; \
}

#define CLIP_EDGE_TOP(a, b, dstIn, t) \
{ \
	RastVert *dst = (dstIn); \
	float fZ; \
	t = -((a)->y - (a)->z) / (((b)->y - (a)->y) - (b)->z + (a)->z); \
	(dst)->x = ((b)->x - (a)->x) * t + (a)->x; \
	fZ = ((b)->z - (a)->z) * t + (a)->z; \
	(dst)->y = fZ; \
	(dst)->z = fZ; \
}

#define CLIP_EDGE_RIGHT(a, b, dstIn, t) \
{ \
	RastVert *dst = (dstIn); \
	float fZ; \
	t = -((a)->x - (a)->z) / (((b)->x - (a)->x) - (b)->z + (a)->z); \
	(dst)->y = ((b)->y - (a)->y) * t + (a)->y; \
	fZ = ((b)->z - (a)->z) * t + (a)->z; \
	(dst)->x = fZ; \
	(dst)->z = fZ; \
}

#define CLIP_EDGE_BOTTOM(a, b, dstIn, t) \
{ \
	RastVert *dst = (dstIn); \
	float fZ; \
	t = -((a)->y + (a)->z) / ((b)->y - (a)->y + (b)->z - (a)->z); \
	(dst)->x = ((b)->x - (a)->x) * t + (a)->x; \
	fZ = ((b)->z - (a)->z) * t + (a)->z; \
	(dst)->z = fZ; \
	(dst)->y = -fZ; \
}

#define CLIP_EDGE_FAR(a, b, dstIn, t) \
{ \
	RastVert *dst = (dstIn); \
	t = (g_ViewParams.m_FarZ2 - (a)->z) / ((b)->z - (a)->z); \
	(dst)->x = ((b)->x - (a)->x) * t + (a)->x; \
	(dst)->y = ((b)->y - (a)->y) * t + (a)->y; \
	(dst)->z = g_ViewParams.m_FarZ2; \
}


// A clipper: clips the polygon *ppVerts (*pnVerts vertices) against one
// plane into *ppOut. Returns FALSE when nothing is left.
#define CLIP_PLANE(NAME, INSIDE, EDGE) \
inline int NAME(void *pUnused, RastVert **ppVerts, int *pnVerts, RastVert **ppOut) \
{ \
	unsigned long inside[50]; \
	RastVert *pV, *pEnd, *pPrev, *pCur, *pOutStart; \
	unsigned long *pFlag; \
	long nInside, i, iPrev; \
	float t; \
 \
	++g_nClipTests; \
	nInside = 0; \
 \
	pV = *ppVerts; \
	pEnd = pV + *pnVerts; \
	pFlag = inside; \
	for(; pV != pEnd; ++pV) \
	{ \
		unsigned long bIn = INSIDE; \
 \
		*pFlag = bIn; \
		nInside += bIn; \
		pFlag++; \
	} \
 \
	if(nInside == 0) \
		return(FALSE); \
 \
	if(nInside != *pnVerts) \
	{ \
		pOutStart = *ppOut; \
		iPrev = *pnVerts - 1; \
		pPrev = &(*ppVerts)[iPrev]; \
		for(i=0; i < *pnVerts; i++) \
		{ \
			pCur = &(*ppVerts)[i]; \
 \
			if(inside[iPrev]) \
			{ \
				RastVert *pCopy = (*ppOut)++; \
 \
				pCopy->x = pPrev->x; \
				pCopy->y = pPrev->y; \
				pCopy->z = pPrev->z; \
				pCopy->rhw = pPrev->rhw; \
				pCopy->color = pPrev->color; \
				pCopy->specular = pPrev->specular; \
				pCopy->u = pPrev->u; \
				pCopy->v = pPrev->v; \
			} \
 \
			if(inside[iPrev] != inside[i]) \
			{ \
				EDGE(pPrev, pCur, *ppOut, t) \
				LERP_CLIP_VERT(pPrev, pCur, *ppOut, t) \
				++(*ppOut); \
			} \
 \
			iPrev = i; \
			pPrev = pCur; \
		} \
 \
		*pnVerts = *ppOut - pOutStart; \
		*ppVerts = pOutStart; \
		*ppOut += *pnVerts; \
	} \
 \
	return(TRUE); \
}

CLIP_PLANE(ClipNear,	(pV->z >= g_ViewParams.m_NearZ),		CLIP_EDGE_NEAR)
CLIP_PLANE(ClipLeft,	(-pV->z < pV->x),		CLIP_EDGE_LEFT)
CLIP_PLANE(ClipTop,		(pV->y < pV->z),		CLIP_EDGE_TOP)
CLIP_PLANE(ClipRight,	(pV->x < pV->z),		CLIP_EDGE_RIGHT)
CLIP_PLANE(ClipBottom,	(-pV->z < pV->y),		CLIP_EDGE_BOTTOM)
CLIP_PLANE(ClipFar,		(pV->z <= g_ViewParams.m_FarZ2),		CLIP_EDGE_FAR)

// Clips a polygon against the planes in nClipFlags, into the clip
// scratch buffer. Returns FALSE when nothing is left.
inline int ClipPoly(DWORD nClipFlags, RastVert **ppVerts, int *pnVerts)
{
	RastVert *pOut, *pVerts;
	int nVerts;
	unsigned char cNear, cLeft, cTop, cRight, cBottom, cFar;

	pOut = (RastVert*)g_pClipScratch;
	pVerts = *ppVerts;
	nVerts = *pnVerts;

	if(nClipFlags & CLIP_NEAR)
	{
		if(!ClipNear(&cNear, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CLIP_LEFT)
	{
		if(!ClipLeft(&cLeft, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CLIP_TOP)
	{
		if(!ClipTop(&cTop, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CLIP_RIGHT)
	{
		if(!ClipRight(&cRight, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CLIP_BOTTOM)
	{
		if(!ClipBottom(&cBottom, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(!(nClipFlags & CLIP_FAR) || ClipFar(&cFar, &pVerts, &nVerts, &pOut))
	{
		*ppVerts = pVerts;
		*pnVerts = nVerts;
		return(TRUE);
	}

	return(FALSE);
}

// The facing of a view space triangle after the divide by z.
#define PROJ_FACING(pV0, pV1, pV2, RESULT) \
{ \
	float fRHW[3]; \
	float v0x, v0y, v1x, v1y, v2x, v2y; \
 \
	fRHW[0] = 1.0f / (pV0)->z; \
	fRHW[1] = 1.0f / (pV1)->z; \
	fRHW[2] = 1.0f / (pV2)->z; \
 \
	v0x = (pV0)->x * fRHW[0]; \
	v0y = (pV0)->y * fRHW[0]; \
	v1x = (pV1)->x * fRHW[1] - v0x; \
	v1y = (pV1)->y * fRHW[1] - v0y; \
	v2x = (pV2)->x * fRHW[2] - v0x; \
	v2y = (pV2)->y * fRHW[2] - v0y; \
 \
	RESULT = v2x * v1y - v2y * v1x; \
}



// Projects a view space position to the screen. The z of the depth gets
// an offset of 7: the model is drawn in front of the world.
#define PROJECT_ZBIAS(pDest, pPos) \
{ \
	float rhw, z; \
	float vOutX, vOutY, vOutZ; \
 \
	rhw = 1.0f / (g_ViewParams.m_DeviceTimesProjection[3][0]*(pPos)->x + (pPos)->y*g_ViewParams.m_DeviceTimesProjection[3][1] + (pPos)->z*g_ViewParams.m_DeviceTimesProjection[3][2] + g_ViewParams.m_DeviceTimesProjection[3][3]); \
	vOutX = (g_ViewParams.m_DeviceTimesProjection[0][0]*(pPos)->x + g_ViewParams.m_DeviceTimesProjection[0][1]*(pPos)->y + g_ViewParams.m_DeviceTimesProjection[0][2]*(pPos)->z + g_ViewParams.m_DeviceTimesProjection[0][3]) * rhw; \
	vOutY = (g_ViewParams.m_DeviceTimesProjection[1][0]*(pPos)->x + g_ViewParams.m_DeviceTimesProjection[1][1]*(pPos)->y + g_ViewParams.m_DeviceTimesProjection[1][2]*(pPos)->z + g_ViewParams.m_DeviceTimesProjection[1][3]) * rhw; \
	z = (pPos)->z + 7.0f; \
	rhw = 1.0f / (g_ViewParams.m_DeviceTimesProjection[3][0]*(pPos)->x + g_ViewParams.m_DeviceTimesProjection[3][1]*(pPos)->y + z*g_ViewParams.m_DeviceTimesProjection[3][2] + g_ViewParams.m_DeviceTimesProjection[3][3]); \
	(pDest)->rhw = rhw; \
	vOutZ = (g_ViewParams.m_DeviceTimesProjection[2][0]*(pPos)->x + g_ViewParams.m_DeviceTimesProjection[2][1]*(pPos)->y + z*g_ViewParams.m_DeviceTimesProjection[2][2] + g_ViewParams.m_DeviceTimesProjection[2][3]) * rhw; \
	(pDest)->x = vOutX; \
	(pDest)->y = vOutY; \
	(pDest)->z = vOutZ; \
}



// Globals...
//
// icl puts .bss in the reverse order of definition.

float			g_fTexWidth;				// 0x1005bedc
float			g_fTexHeight;				// 0x1005bed8
BYTE			*g_pTexData;				// 0x1005bed4
int				g_TexWidth;					// 0x1005bed0
int				g_TexHeight;				// 0x1005becc



// Functions...

void	soft_DrawModelZBias(DWORD texInfo, DWORD flags);		// 0x10015f70
void	soft_DrawModelClipped(DWORD texInfo, DWORD flags);	// 0x10018130
void	soft_DrawModelSimple(DWORD texInfo, DWORD flags);	// 0x10019830
int		soft_ClipTriangle(DWORD flags, DWORD *pOutFlags, RastVert *pV0, RastVert *pV1, RastVert *pV2);	// 0x10017db0


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawModelZBias   [0x10015f70]
//
//	PURPOSE:	Draws the model triangles with a depth offset (the
//				model is in front of the world, as a weapon in view).
//				Clips the triangles that cross a view plane. The z of the
//				depth gets an offset of 7 before the divide.
//
//	NEAR: 7248 of 7739 bytes. The structure is the same as retail
//	(the clipper, the projection with the full matrix, the fan). The
//	clipper of each plane is approximately 100 bytes too large: icl keeps
//	the counters of the inline clipper in memory and does not use
//	"inc mem" for g_nClipTests. The projection order of the matrix rows
//	is not exact.
// ----------------------------------------------------------------------- //

void soft_DrawModelZBias(DWORD texInfo, DWORD flags)
{
	CFixedArray<RastVert, 3> poly(3);
	RastVert *tvPtrs[3];
	RastVert *fanPtrs[3];
	RastUV fanUVs;
	RastVert *pVerts;
	int nVerts, i;
	RastVert *v0, *v1, *v2;
	DWORD clipFlags;
	ModelTri *pTri;
	UVPair *pUV;
	RastVert **pVertPtrs;
	DWORD nTris;
	int width, height;
	int result;
	float facing;
	RastVert *pVert, *pEnd;
	DVector vPos;

	if(!g_pCurTexture || !g_pCurTexture->m_pData)
		return;

	g_pTexData = g_pCurTexture->m_pData->m_Mipmaps[g_pCurTexture->m_iMipmap].m_pData;
	width = g_pCurTexture->m_pData->m_Mipmaps[g_pCurTexture->m_iMipmap].m_Width;
	g_TexWidth = width;
	height = g_pCurTexture->m_pData->m_Mipmaps[g_pCurTexture->m_iMipmap].m_Height;
	g_TexHeight = height;
	g_fTexWidth = (float)width * 65536.0f;
	g_fTexHeight = (float)height * 65536.0f;

	g_Rasterizer.SetTexture(g_pCurTexture);
	g_Rasterizer.SetAlpha(g_pInstance->m_ColorA);

	tvPtrs[0] = &poly.m_Array[0];
	tvPtrs[1] = &poly.m_Array[1];
	tvPtrs[2] = &poly.m_Array[2];

	pTri = &g_pModel->m_Tris[g_iModelLOD * 2];
	pUV = &g_pModel->m_UVs[g_iModelLOD * 6];
	pVertPtrs = g_ppModelVerts;

	nTris = g_pModel->m_nTris - g_iModelLOD * 2;
	while(nTris)
	{
		if(((char*)g_pModelTriBuf)[pTri->m_iNode])
		{
			v0 = pVertPtrs[pTri->m_Indices[0]];
			v1 = pVertPtrs[pTri->m_Indices[1]];
			v2 = pVertPtrs[pTri->m_Indices[2]];

			result = soft_ClipTriangle(g_ClipFlags, &clipFlags, v0, v1, v2);
			if(result == 0)
			{
				PROJ_FACING(v0, v1, v2, facing)
				if(facing > 0.0f)
				{
					PROJECT_ZBIAS(&poly.m_Array[0], v0)
					poly.m_Array[0].color = v0->color;
					PROJECT_ZBIAS(&poly.m_Array[1], v1)
					poly.m_Array[1].color = v1->color;
					PROJECT_ZBIAS(&poly.m_Array[2], v2)
					poly.m_Array[2].color = v2->color;

					g_Rasterizer.DrawTriangle(tvPtrs, (RastUV*)pUV);
				}
			}
			else if(result == 2)
			{
				poly.m_Array[0].x = v0->x;
				poly.m_Array[0].y = v0->y;
				poly.m_Array[0].z = v0->z;
				poly.m_Array[0].color = v0->color;
				poly.m_Array[0].u = pUV[0].u;
				poly.m_Array[0].v = pUV[0].v;
				poly.m_Array[1].x = v1->x;
				poly.m_Array[1].y = v1->y;
				poly.m_Array[1].z = v1->z;
				poly.m_Array[1].color = v1->color;
				poly.m_Array[1].u = pUV[1].u;
				poly.m_Array[1].v = pUV[1].v;
				poly.m_Array[2].x = v2->x;
				poly.m_Array[2].y = v2->y;
				poly.m_Array[2].z = v2->z;
				poly.m_Array[2].color = v2->color;
				poly.m_Array[2].u = pUV[2].u;
				poly.m_Array[2].v = pUV[2].v;

				pVerts = poly.m_Array;
				nVerts = 3;
				if(ClipPoly(clipFlags, &pVerts, &nVerts))
				{
					PROJ_FACING(&pVerts[0], &pVerts[1], &pVerts[2], facing)
					if(facing > 0.0f)
					{
						pEnd = &pVerts[nVerts];
						for(pVert=pVerts; pVert < pEnd; pVert++)
						{
							vPos.x = pVert->x;
							vPos.y = pVert->y;
							vPos.z = pVert->z;
							PROJECT_ZBIAS(pVert, &vPos)
						}

						nVerts--;
						for(i=1; i < nVerts; i++)
						{
							fanPtrs[0] = &pVerts[0];
							fanUVs.m_Verts[0].u = pVerts[0].u;
							fanUVs.m_Verts[0].v = pVerts[0].v;
							fanPtrs[1] = &pVerts[i];
							fanUVs.m_Verts[1].u = pVerts[i].u;
							fanUVs.m_Verts[1].v = pVerts[i].v;
							fanPtrs[2] = &pVerts[i+1];
							fanUVs.m_Verts[2].u = pVerts[i+1].u;
							fanUVs.m_Verts[2].v = pVerts[i+1].v;

							g_Rasterizer.DrawTriangle(fanPtrs, &fanUVs);
						}
					}
				}
			}
		}

		pUV += 3;
		pTri++;
		nTris--;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ClipTriangle   [0x10017db0]
//
//	PURPOSE:	Tests a triangle against the view planes in flags.
//				Returns 0 if it is inside all of them, 1 if it is fully
//				outside one of them, 2 if it crosses one: then pOutFlags
//				gets the planes that are not tested yet.
// ----------------------------------------------------------------------- //

int soft_ClipTriangle(DWORD flags, DWORD *pOutFlags, RastVert *pV0, RastVert *pV1, RastVert *pV2)
{
	int nInside;

	if(flags & CLIP_NEAR)
	{
		nInside = (pV0->z >= g_ViewParams.m_NearZ) + (pV1->z >= g_ViewParams.m_NearZ) + (pV2->z >= g_ViewParams.m_NearZ);
		if(nInside == 0)
			return 1;
		if(nInside != 3)
		{
			*pOutFlags = flags & 0x3f;
			return 2;
		}
	}

	if(flags & CLIP_LEFT)
	{
		nInside = (0.0f - pV0->z < pV0->x) + (0.0f - pV1->z < pV1->x) + (0.0f - pV2->z < pV2->x);
		if(nInside == 0)
			return 1;
		if(nInside != 3)
		{
			*pOutFlags = flags & 0x3e;
			return 2;
		}
	}

	if(flags & CLIP_TOP)
	{
		nInside = (pV0->y < pV0->z) + (pV1->y < pV1->z) + (pV2->y < pV2->z);
		if(nInside == 0)
			return 1;
		if(nInside != 3)
		{
			*pOutFlags = flags & 0x3a;
			return 2;
		}
	}

	if(flags & CLIP_RIGHT)
	{
		nInside = (pV0->x < pV0->z) + (pV1->x < pV1->z) + (pV2->x < pV2->z);
		if(nInside == 0)
			return 1;
		if(nInside != 3)
		{
			*pOutFlags = flags & 0x32;
			return 2;
		}
	}

	if(flags & CLIP_BOTTOM)
	{
		nInside = (0.0f - pV0->z < pV0->y) + (0.0f - pV1->z < pV1->y) + (0.0f - pV2->z < pV2->y);
		if(nInside == 0)
			return 1;
		if(nInside != 3)
		{
			*pOutFlags = flags & 0x22;
			return 2;
		}
	}

	if(flags & CLIP_FAR)
	{
		nInside = (pV0->z <= g_ViewParams.m_FarZ2) + (pV1->z <= g_ViewParams.m_FarZ2) + (pV2->z <= g_ViewParams.m_FarZ2);
		if(nInside == 0)
			return 1;
		if(nInside != 3)
		{
			*pOutFlags = flags & 0x02;
			return 2;
		}
	}

	return 0;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawModelClipped   [0x10018130]
//
//	PURPOSE:	Draws the model triangles. Clips the triangles that cross
//				a view plane.
//
//	NEAR: 6479 of 5873 bytes. The code of each part is the same as
//	retail (the texture prologue, the triangle loop, the ClipPoly write
//	back through pVerts/nVerts, the projection loop and the fan). The
//	clipper of each plane is approximately 100 bytes too large: icl keeps
//	nInside, pFlag and the loop counters in memory, and it uses
//	"mov/inc/mov" for g_nClipTests (retail: "inc mem").
// ----------------------------------------------------------------------- //

void soft_DrawModelClipped(DWORD texInfo, DWORD flags)
{
	CFixedArray<RastVert, 3> poly(3);
	RastVert *tvPtrs[3];
	RastVert *fanPtrs[3];
	RastUV fanUVs;
	RastVert *pVerts;
	int nVerts, i;
	RastVert *v0, *v1, *v2;
	DWORD clipFlags;
	ModelTri *pTri;
	UVPair *pUV;
	RastVert **pVertPtrs;
	DWORD nTris;
	int width, height;
	int result;
	float facing;
	RastVert *pVert;
	float rhw;

	if(!g_pCurTexture || !g_pCurTexture->m_pData)
		return;

	g_pTexData = g_pCurTexture->m_pData->m_Mipmaps[g_pCurTexture->m_iMipmap].m_pData;
	width = g_pCurTexture->m_pData->m_Mipmaps[g_pCurTexture->m_iMipmap].m_Width;
	g_TexWidth = width;
	height = g_pCurTexture->m_pData->m_Mipmaps[g_pCurTexture->m_iMipmap].m_Height;
	g_TexHeight = height;
	g_fTexWidth = (float)width * 65536.0f;
	g_fTexHeight = (float)height * 65536.0f;

	g_Rasterizer.SetTexture(g_pCurTexture);
	g_Rasterizer.SetAlpha(g_pInstance->m_ColorA);

	tvPtrs[0] = &poly.m_Array[0];
	tvPtrs[1] = &poly.m_Array[1];
	tvPtrs[2] = &poly.m_Array[2];

	pTri = &g_pModel->m_Tris[g_iModelLOD * 2];
	pUV = &g_pModel->m_UVs[g_iModelLOD * 6];
	pVertPtrs = g_ppModelVerts;

	nTris = g_pModel->m_nTris - g_iModelLOD * 2;
	while(nTris)
	{
		if(((char*)g_pModelTriBuf)[pTri->m_iNode])
		{
			v0 = pVertPtrs[pTri->m_Indices[0]];
			v1 = pVertPtrs[pTri->m_Indices[1]];
			v2 = pVertPtrs[pTri->m_Indices[2]];

			result = soft_ClipTriangle(g_ClipFlags, &clipFlags, v0, v1, v2);
			if(result == 0)
			{
				PROJ_FACING(v0, v1, v2, facing)
				if(facing > 0.0f)
				{
					poly.m_Array[0].rhw = soft_MatVMul_H((_CVector<float>*)&poly.m_Array[0], (DMatrix*)g_ViewParams.m_DeviceTimesProjection, (_CVector<float>*)v0);
					poly.m_Array[0].color = v0->color;
					poly.m_Array[1].rhw = soft_MatVMul_H((_CVector<float>*)&poly.m_Array[1], (DMatrix*)g_ViewParams.m_DeviceTimesProjection, (_CVector<float>*)v1);
					poly.m_Array[1].color = v1->color;
					poly.m_Array[2].rhw = soft_MatVMul_H((_CVector<float>*)&poly.m_Array[2], (DMatrix*)g_ViewParams.m_DeviceTimesProjection, (_CVector<float>*)v2);
					poly.m_Array[2].color = v2->color;

					g_Rasterizer.DrawTriangle(tvPtrs, (RastUV*)pUV);
				}
			}
			else if(result == 2)
			{
				poly.m_Array[0].x = v0->x;
				poly.m_Array[0].y = v0->y;
				poly.m_Array[0].z = v0->z;
				poly.m_Array[0].color = v0->color;
				poly.m_Array[0].u = pUV[0].u;
				poly.m_Array[0].v = pUV[0].v;
				poly.m_Array[1].x = v1->x;
				poly.m_Array[1].y = v1->y;
				poly.m_Array[1].z = v1->z;
				poly.m_Array[1].color = v1->color;
				poly.m_Array[1].u = pUV[1].u;
				poly.m_Array[1].v = pUV[1].v;
				poly.m_Array[2].x = v2->x;
				poly.m_Array[2].y = v2->y;
				poly.m_Array[2].z = v2->z;
				poly.m_Array[2].color = v2->color;
				poly.m_Array[2].u = pUV[2].u;
				poly.m_Array[2].v = pUV[2].v;

				pVerts = poly.m_Array;
				nVerts = 3;
				if(ClipPoly(clipFlags, &pVerts, &nVerts))
				{
					PROJ_FACING(&pVerts[0], &pVerts[1], &pVerts[2], facing)
					if(facing > 0.0f)
					{
						pVert = pVerts;
						for(i=nVerts; i; i--)
						{
							rhw = 1.0f / pVert->z;
							pVert->rhw = rhw;
							pVert->x = (pVert->x * g_ViewParams.m_fProjX + pVert->z * g_ViewParams.m_fProjXZ) * rhw;
							pVert->y = (pVert->y * g_ViewParams.m_fProjY + pVert->z * g_ViewParams.m_fProjYZ) * rhw;
							pVert->z = (pVert->z * g_ViewParams.m_fProjZ + g_ViewParams.m_fProjZW) * rhw;
							pVert++;
						}

						nVerts--;
						for(i=1; i < nVerts; i++)
						{
							fanPtrs[0] = &pVerts[0];
							fanUVs.m_Verts[0].u = pVerts[0].u;
							fanUVs.m_Verts[0].v = pVerts[0].v;
							fanPtrs[1] = &pVerts[i];
							fanUVs.m_Verts[1].u = pVerts[i].u;
							fanUVs.m_Verts[1].v = pVerts[i].v;
							fanPtrs[2] = &pVerts[i+1];
							fanUVs.m_Verts[2].u = pVerts[i+1].u;
							fanUVs.m_Verts[2].v = pVerts[i+1].v;

							g_Rasterizer.DrawTriangle(fanPtrs, &fanUVs);
						}
					}
				}
			}
		}

		pUV += 3;
		pTri++;
		nTris--;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawModelSimple   [0x10019830]
//
//	PURPOSE:	Draws the model triangles without clipping: the model is
//				fully inside the view.
// ----------------------------------------------------------------------- //

void soft_DrawModelSimple(DWORD texInfo, DWORD flags)
{
	RastVert *verts[3];
	TextureMip *pMip;
	ModelTri *pTri;
	UVPair *pUV;
	RastVert **pVertPtrs;
	DWORD nTris;
	int width, height;

	if(!g_pCurTexture || !g_pCurTexture->m_pData)
		return;

	g_pTexData = g_pCurTexture->m_pData->m_Mipmaps[g_pCurTexture->m_iMipmap].m_pData;
	width = g_pCurTexture->m_pData->m_Mipmaps[g_pCurTexture->m_iMipmap].m_Width;
	g_TexWidth = width;
	height = g_pCurTexture->m_pData->m_Mipmaps[g_pCurTexture->m_iMipmap].m_Height;
	g_TexHeight = height;
	g_fTexWidth = (float)width * 65536.0f;
	g_fTexHeight = (float)height * 65536.0f;

	g_Rasterizer.SetTexture(g_pCurTexture);
	g_Rasterizer.SetAlpha(g_pInstance->m_ColorA);

	pTri = &g_pModel->m_Tris[g_iModelLOD * 2];
	pUV = &g_pModel->m_UVs[g_iModelLOD * 6];
	pVertPtrs = g_ppModelVerts;

	nTris = g_pModel->m_nTris - g_iModelLOD * 2;
	while(nTris)
	{
		if(((char*)g_pModelTriBuf)[pTri->m_iNode])
		{
			verts[0] = pVertPtrs[pTri->m_Indices[0]];
			verts[1] = pVertPtrs[pTri->m_Indices[1]];
			verts[2] = pVertPtrs[pTri->m_Indices[2]];

			if((verts[1]->x - verts[0]->x) * (verts[2]->y - verts[0]->y) -
				(verts[2]->x - verts[0]->x) * (verts[1]->y - verts[0]->y) > 1.5f)
			{
				g_Rasterizer.DrawTriangle(verts, (RastUV*)pUV);
			}
		}

		pUV += 3;
		pTri++;
		nTris--;
	}
}
