// drawmodel.cpp -- the model triangles.
//
// soft.ren 0x10015d30 .. 0x100199b0: 8 functions, 15488 bytes.
//
// The model texture select 0x10015d30 (called from 0x10015de0 at its
// register entry 0x10015d38), the model draw dispatch 0x10015de0 (called
// from 0x1000f770), the model process function of the module table
// (0x10015e90), the model queue draw 0x10015f10, and three model draw
// functions 0x10015f70 (7744 bytes), 0x10018130 (5888 bytes) and
// 0x10019830 with the triangle clip test 0x10017db0 (also called from
// drawpolygrid.cpp).
//
// Evidence: Register entry 0x10015d38 is called from 0x10015de0.
// 0x10015de0 calls all the draw functions. The pool .data1 0x100640e0 ..
// 0x10064113 is continuous. The .bss 0x1005becc .. 0x1005bedf (the
// texture of the triangles) is used only by the three draw functions.
//
// Related source: d3d.ren drawmodel_tri.cpp, drawmodel.cpp
//
// Functions (retail address, size, name, status):
//   0x10015d30   176  soft_SetupModelTexture (register entry 0x10015d38)  identical (/Qip)
//   0x10015de0   176  soft_DrawModelTris                                  identical (/Qip, part 2 not in the object)
//   0x10015e90   128  soft_ProcessModel (module table)                    identical
//   0x10015f10    96  soft_DrawModels                                     identical
//   0x10015f70  7744  soft_DrawModelZBias                                 NEAR
//   0x10017db0   896  soft_ClipTriangle                                   identical (no /Qip)
//   0x10018130  5888  soft_DrawModelClipped                               NEAR
//   0x10019830   384  soft_DrawModelSimple                                identical (no /Qip)
//
// TWO OBJECTS: This range is two translation units in retail.
//   Part 1: 0x10015d30 .. 0x10015f70 (soft_SetupModelTexture ..
//   soft_DrawModels). It must have /Qip: 0x10015de0 calls the register
//   entry 0x10015d38.
//   Part 2: 0x10015f70 .. 0x100199b0 (soft_DrawModelZBias ..
//   soft_DrawModelSimple). It must not have /Qip: retail calls
//   soft_ClipTriangle and the draw functions with stack arguments, and
//   0x10015de0 does not inline soft_DrawModelSimple. With /Qip in one
//   object, icl inlines soft_DrawModelSimple into soft_DrawModelTris.
//   The pool .data1 0x100640e0 .. 0x10064113 is used only by part 2.
// At integration, move part 2 (from soft_DrawModelZBias) to its own file
// (for example drawmodel_tri.cpp, as in d3d.ren) with the clipper.
// Part 1 can be the tail of another /Qip object (soft_frame.cpp ?) or its
// own file. Until then, this object does not match as one unit.


// Includes...

#include "common_stuff.h"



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
struct SoftModel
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

extern StructBank		g_ObjectLinkBank;			// 0x1003b978
extern DLink			g_Models;					// 0x1003cfd0 (soft_model.cpp)
extern float			g_fModelDist;				// 0x1003cfec (soft_model.cpp)
extern int				g_ModelLOD;					// 0x1003cff0 (soft_model.cpp)
extern ModelInstance	*g_pModelInstance;			// 0x1003cff8 (soft_model.cpp)
extern SoftModel		*g_pModel;					// 0x1003cffc (soft_model.cpp)
extern RastVert			**g_ModelVertPtrs;			// 0x1003cf54 (soft_model.cpp)
extern char				*g_ModelNodeVisible;		// 0x1003cf84 (soft_model.cpp)
extern DWORD			g_ModelDrawFlags;			// 0x10037974 (soft_model.cpp)
extern DWORD			g_ModelDrawFlags2;			// 0x10037978 (soft_model.cpp)
extern BOOL				g_bOddFrame;				// 0x1005bddc

extern long				g_CV_DrawModels;			// 0x10037170 (common_stuff.cpp)
extern long				g_CV_ModelMipmaps;			// 0x10037148 (common_stuff.cpp)
extern float			g_CV_MipmapDist1;			// 0x10037124 (common_stuff.cpp)
extern float			g_CV_MipmapDist2;			// 0x10037128 (common_stuff.cpp)
extern float			g_CV_MipmapDist3;			// 0x1003712c (common_stuff.cpp)

extern DWORD			g_ModelClipFlags;			// 0x1003b3f4 (common_draw.cpp)
extern float			g_NearZ;					// 0x1003b484 (common_draw.cpp)
extern float			g_FarZ;						// 0x1003b48c (common_draw.cpp)
extern RastVert			*g_pClipScratch;			// 0x1003b3f8 (common_draw.cpp)
extern DWORD			g_nClipTests;				// 0x1003b898 (common_draw.cpp)
extern float			g_mWorldToScreen[4][4];		// 0x1003b558 (common_draw.cpp)
extern float			g_ProjXScale;				// 0x1003b618 (common_draw.cpp)
extern float			g_ProjXOffset;				// 0x1003b61c (common_draw.cpp)
extern float			g_ProjYScale;				// 0x1003b620 (common_draw.cpp)
extern float			g_ProjYOffset;				// 0x1003b624 (common_draw.cpp)
extern float			g_ProjZScale;				// 0x1003b628 (common_draw.cpp)
extern float			g_ProjZOffset;				// 0x1003b62c (common_draw.cpp)

extern SoftTexture		*g_pCurTexture;				// 0x10037b20 (soft_texture.cpp)
extern CRasterizer		g_Rasterizer;				// 0x1005be20 (soft_frame.cpp)

void	soft_SetTexture(void *pTexture, DWORD flags, DWORD iMipmap);	// 0x10025720 (soft_texture.cpp)
float	soft_TransformVert(RastVert *pDest, float *pMat, RastVert *pSrc);	// 0x10014700 (soft_context.cpp): returns the rhw
void	soft_QueueModel(ModelInstance *pInstance);	// 0x10010c60 (soft_model.cpp)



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

// A fixed array on the stack (0x10005e50: the constructor does nothing).
// The constructor is not defined in this file: retail calls it.
template<class T, int N>
class FixedArray
{
public:
				FixedArray(int nElements);

	T			m_Array[N];
};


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
	t = (g_NearZ - (a)->z) / ((b)->z - (a)->z); \
	(dst)->x = ((b)->x - (a)->x) * t + (a)->x; \
	(dst)->y = ((b)->y - (a)->y) * t + (a)->y; \
	(dst)->z = g_NearZ; \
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
	t = (g_FarZ - (a)->z) / ((b)->z - (a)->z); \
	(dst)->x = ((b)->x - (a)->x) * t + (a)->x; \
	(dst)->y = ((b)->y - (a)->y) * t + (a)->y; \
	(dst)->z = g_FarZ; \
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

CLIP_PLANE(ClipNear,	(pV->z >= g_NearZ),		CLIP_EDGE_NEAR)
CLIP_PLANE(ClipLeft,	(-pV->z < pV->x),		CLIP_EDGE_LEFT)
CLIP_PLANE(ClipTop,		(pV->y < pV->z),		CLIP_EDGE_TOP)
CLIP_PLANE(ClipRight,	(pV->x < pV->z),		CLIP_EDGE_RIGHT)
CLIP_PLANE(ClipBottom,	(-pV->z < pV->y),		CLIP_EDGE_BOTTOM)
CLIP_PLANE(ClipFar,		(pV->z <= g_FarZ),		CLIP_EDGE_FAR)

// Clips a polygon against the planes in nClipFlags, into the clip
// scratch buffer. Returns FALSE when nothing is left.
inline int ClipPoly(DWORD nClipFlags, RastVert **ppVerts, int *pnVerts)
{
	RastVert *pOut, *pVerts;
	int nVerts;
	unsigned char cNear, cLeft, cTop, cRight, cBottom, cFar;

	pOut = g_pClipScratch;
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
	rhw = 1.0f / (g_mWorldToScreen[3][0]*(pPos)->x + (pPos)->y*g_mWorldToScreen[3][1] + (pPos)->z*g_mWorldToScreen[3][2] + g_mWorldToScreen[3][3]); \
	vOutX = (g_mWorldToScreen[0][0]*(pPos)->x + g_mWorldToScreen[0][1]*(pPos)->y + g_mWorldToScreen[0][2]*(pPos)->z + g_mWorldToScreen[0][3]) * rhw; \
	vOutY = (g_mWorldToScreen[1][0]*(pPos)->x + g_mWorldToScreen[1][1]*(pPos)->y + g_mWorldToScreen[1][2]*(pPos)->z + g_mWorldToScreen[1][3]) * rhw; \
	z = (pPos)->z + 7.0f; \
	rhw = 1.0f / (g_mWorldToScreen[3][0]*(pPos)->x + g_mWorldToScreen[3][1]*(pPos)->y + z*g_mWorldToScreen[3][2] + g_mWorldToScreen[3][3]); \
	(pDest)->rhw = rhw; \
	vOutZ = (g_mWorldToScreen[2][0]*(pPos)->x + g_mWorldToScreen[2][1]*(pPos)->y + z*g_mWorldToScreen[2][2] + g_mWorldToScreen[2][3]) * rhw; \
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
//	ROUTINE:	soft_SetupModelTexture   [0x10015d30]
//
//	PURPOSE:	Selects the skin of the model and its mipmap by the
//				distance. pInfo is not used.
// ----------------------------------------------------------------------- //

void soft_SetupModelTexture(float dist, DWORD *pInfo)
{
	void *pSkin;
	DWORD iMipmap;

	pSkin = g_pModelInstance->m_pSkin;
	if(pSkin && g_CV_ModelMipmaps && (g_ModelDrawFlags & 1))
	{
		dist += g_pModel->m_MipmapOffset;

		if(dist > g_CV_MipmapDist3)
			iMipmap = 3;
		else if(dist > g_CV_MipmapDist2)
			iMipmap = 2;
		else if(dist > g_CV_MipmapDist1)
			iMipmap = 1;
		else
			iMipmap = 0;

		soft_SetTexture(pSkin, 4, iMipmap);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawModelTris   [0x10015de0]
//
//	PURPOSE:	Draws the triangles of the current model (soft_model.cpp
//				sets it up). pInstance is not used.
// ----------------------------------------------------------------------- //

void soft_DrawModelTris(ModelInstance *pInstance)
{
	DWORD texInfo;

	texInfo = 0;
	soft_SetupModelTexture(g_fModelDist, &texInfo);

	g_bOddFrame = !g_bOddFrame;

	if(g_ModelDrawFlags2 & 0x40)
		soft_DrawModelZBias(texInfo, 0);
	else if(g_ModelClipFlags & 0x3f)
		soft_DrawModelClipped(texInfo, 0);
	else
		soft_DrawModelSimple(texInfo, 0);

	if(g_ModelDrawFlags2 & 0x40)
		g_NearZ = 7.0f;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ProcessModel   [0x10015e90] (module table)
//
//	PURPOSE:	Puts a visible model in the model queue.
// ----------------------------------------------------------------------- //

void soft_ProcessModel(LTObject *pObject)
{
	ObjectLink *pLink;

	if(g_CV_DrawModels && ((ModelInstance*)pObject)->m_pModel)
	{
		pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
		pLink->m_pObject = pObject;
		pLink->m_Link.m_pData = pLink;
		dl_Insert(&g_Models, &pLink->m_Link);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawModels   [0x10015f10]
// ----------------------------------------------------------------------- //

void soft_DrawModels()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;

	pCur = g_Models.m_pNext;
	while(pCur != &g_Models)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		soft_QueueModel((ModelInstance*)pLink->m_pObject);
		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(&g_Models);
}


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
	FixedArray<RastVert, 3> poly(3);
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
	g_Rasterizer.SetAlpha(g_pModelInstance->m_ColorA);

	tvPtrs[0] = &poly.m_Array[0];
	tvPtrs[1] = &poly.m_Array[1];
	tvPtrs[2] = &poly.m_Array[2];

	pTri = &g_pModel->m_Tris[g_ModelLOD * 2];
	pUV = &g_pModel->m_UVs[g_ModelLOD * 6];
	pVertPtrs = g_ModelVertPtrs;

	nTris = g_pModel->m_nTris - g_ModelLOD * 2;
	while(nTris)
	{
		if(g_ModelNodeVisible[pTri->m_iNode])
		{
			v0 = pVertPtrs[pTri->m_Indices[0]];
			v1 = pVertPtrs[pTri->m_Indices[1]];
			v2 = pVertPtrs[pTri->m_Indices[2]];

			result = soft_ClipTriangle(g_ModelClipFlags, &clipFlags, v0, v1, v2);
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
		nInside = (pV0->z >= g_NearZ) + (pV1->z >= g_NearZ) + (pV2->z >= g_NearZ);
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
		nInside = (pV0->z <= g_FarZ) + (pV1->z <= g_FarZ) + (pV2->z <= g_FarZ);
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
	FixedArray<RastVert, 3> poly(3);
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
	g_Rasterizer.SetAlpha(g_pModelInstance->m_ColorA);

	tvPtrs[0] = &poly.m_Array[0];
	tvPtrs[1] = &poly.m_Array[1];
	tvPtrs[2] = &poly.m_Array[2];

	pTri = &g_pModel->m_Tris[g_ModelLOD * 2];
	pUV = &g_pModel->m_UVs[g_ModelLOD * 6];
	pVertPtrs = g_ModelVertPtrs;

	nTris = g_pModel->m_nTris - g_ModelLOD * 2;
	while(nTris)
	{
		if(g_ModelNodeVisible[pTri->m_iNode])
		{
			v0 = pVertPtrs[pTri->m_Indices[0]];
			v1 = pVertPtrs[pTri->m_Indices[1]];
			v2 = pVertPtrs[pTri->m_Indices[2]];

			result = soft_ClipTriangle(g_ModelClipFlags, &clipFlags, v0, v1, v2);
			if(result == 0)
			{
				PROJ_FACING(v0, v1, v2, facing)
				if(facing > 0.0f)
				{
					poly.m_Array[0].rhw = soft_TransformVert(&poly.m_Array[0], &g_mWorldToScreen[0][0], v0);
					poly.m_Array[0].color = v0->color;
					poly.m_Array[1].rhw = soft_TransformVert(&poly.m_Array[1], &g_mWorldToScreen[0][0], v1);
					poly.m_Array[1].color = v1->color;
					poly.m_Array[2].rhw = soft_TransformVert(&poly.m_Array[2], &g_mWorldToScreen[0][0], v2);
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
							pVert->x = (pVert->x * g_ProjXScale + pVert->z * g_ProjXOffset) * rhw;
							pVert->y = (pVert->y * g_ProjYScale + pVert->z * g_ProjYOffset) * rhw;
							pVert->z = (pVert->z * g_ProjZScale + g_ProjZOffset) * rhw;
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
	g_Rasterizer.SetAlpha(g_pModelInstance->m_ColorA);

	pTri = &g_pModel->m_Tris[g_ModelLOD * 2];
	pUV = &g_pModel->m_UVs[g_ModelLOD * 6];
	pVertPtrs = g_ModelVertPtrs;

	nTris = g_pModel->m_nTris - g_ModelLOD * 2;
	while(nTris)
	{
		if(g_ModelNodeVisible[pTri->m_iNode])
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
