// drawpolygrid.cpp -- poly grids.
//
// soft.ren 0x1001ac30 .. 0x1001d770: 15 functions, 11072 bytes.
//
// Flags: /Qip (the register entries 0x1001aeec, 0x1001b24c, 0x1001d66c and
// the static functions 0x1001d500, 0x1001d5b0 that take their arguments in
// registers) and /Qrcd (no fldcw around a float to int conversion; all of
// soft.ren has only one fldcw, at 0x10001a5e).
//
// Four COMDAT functions of a shared header (this file is the first object
// that uses them; drawsprite.cpp calls them too): Mat_Identity, the view
// sphere test, the object transform and the vertex transform. Then the
// triangle list draw 0x1001aee0, the module table functions, the poly grid
// draw 0x1001b240 (8896 bytes) with its two vertex helpers and the
// triangle area 0x1001d660.
//
// Evidence: Register entry 0x1001b24c is called from 0x1001b1d0 and
// 0x1001d6a0; 0x1001aeec and 0x1001d66c from 0x1001b240. The order and
// the sizes are those of d3d.ren drawpolygrid.cpp. The pool .data1
// 0x10064178 .. 0x100641df is continuous. .bss 0x1005bf10 .. 0x1005c1cf.
//
// Related source: d3d.ren drawpolygrid.cpp; AVP2 ph/d3d_clip.h (the
// clipper); PH drawpolygrid.cpp
//
// Functions (retail address, size, name):
//   0x1001ac30    64  Mat_Identity (COMDAT, matrix_ops.h)
//   0x1001ac70   128  soft_ClipSphere (COMDAT)
//   0x1001acf0   304  soft_SetupTransform (COMDAT)
//   0x1001ae20   192  soft_TransformVerts (COMDAT)
//   0x1001aee0   576  soft_DrawTriList (register entry 0x1001aeec)
//   0x1001b120    48  soft_PolyGridPreFrame (module table)
//   0x1001b150   128  soft_ProcessPolyGrid (module table)
//   0x1001b1d0   112  soft_DrawPolyGrids
//   0x1001b240  8896  soft_DrawPolyGrid (register entry 0x1001b24c)
//   0x1001d500   176  MakeVertUnsigned (static)
//   0x1001d5b0   176  MakeVertSigned (static)
//   0x1001d660    64  soft_GetTriArea (register entry 0x1001d66c)
//   0x1001d6a0   112  soft_DrawTranslucentPolyGrids
//   0x1001d710    64  soft_PolyGridModuleTerm (module table)
//   0x1001d750    32  soft_PolyGridModuleInit (module table)


// Includes...

#include "common_stuff.h"


// Defined in other files (to headers at integration)

// The engine object (de_objects.h), as this file reads it.
struct LTObject
{
	BYTE		m_Pad00[0x28];
	DWORD		m_Flags;			// +0x28
	BYTE		m_Pad2C[0x33 - 0x2c];
	BYTE		m_ColorA;			// +0x33
	BYTE		m_Pad34[0x38 - 0x34];
	DVector		m_Pos;				// +0x38
	float		m_Rotation[4];		// +0x44
	DVector		m_Scale;			// +0x54
	BYTE		m_Pad60[0x128 - 0x60];
};

// A frame of a sprite animation.
struct SpriteEntry
{
	void		*m_pTex;			// +0x00 (the engine's SharedTexture)
};

// The sprite animation state of an object (0x14 bytes).
struct SpriteTracker
{
	void		*m_pSprite;			// +0x00
	void		*m_pCurAnim;		// +0x04
	SpriteEntry	*m_pCurFrame;		// +0x08
	DWORD		m_MsFrameRate;		// +0x0c
	DWORD		m_CurTime;			// +0x10
};

// OT_POLYGRID (de_objects.h PolyGrid), as this file reads it.
struct LTPolyGrid : public LTObject
{
	char			*m_Data;			// +0x128 (the heights: Width * Height bytes)
	WORD			*m_Indices;			// +0x12c (triangle list)
	void			*m_pSprite;			// +0x130
	SpriteTracker	m_SpriteTracker;	// +0x134
	void			*m_pEnvMap;			// +0x148
	float			m_xPan;				// +0x14c
	float			m_yPan;				// +0x150
	float			m_xScale;			// +0x154
	float			m_yScale;			// +0x158
	DWORD			m_Unknown15c;		// +0x15c
	DWORD			m_nIndices;			// +0x160
	BYTE			m_Pad164[0x170 - 0x164];
	DWORD			m_Width;			// +0x170
	DWORD			m_Height;			// +0x174
	PGColor			m_ColorTable[256];	// +0x178
};

// The 32-byte vertex of the polygon draw (the layout of D3DTLVERTEX).
struct ClipVert
{
	DVector		m_vPos;				// +0x00
	float		m_fRHW;				// +0x0c
	BYTE		m_Diffuse[4];		// +0x10 (b, g, r, a)
	DWORD		m_Specular;			// +0x14
	float		m_fU;				// +0x18
	float		m_fV;				// +0x1c
};

// The view parameters of the frame (common_draw.cpp, .bss 0x1003b3fc).
struct ViewParams
{
	BYTE		m_Pad000[0x88];
	float		m_NearZ;			// +0x88 (0x1003b484)
	BYTE		m_Pad08c[0x90 - 0x8c];
	float		m_FarZ;				// +0x90 (0x1003b48c)
	BYTE		m_Pad094[0x11c - 0x94];
	DMatrix		m_mWorldToCamera;	// +0x11c
	DMatrix		m_mProjection;		// +0x15c (camera space to the screen; 0x1003b558)
	BYTE		m_Pad19c[0x1dc - 0x19c];
	DMatrix		m_mFullTransform;	// +0x1dc (world space to the screen)
	float		m_ProjX;			// +0x21c (0x1003b618)
	float		m_ProjXZ;			// +0x220
	float		m_ProjY;			// +0x224
	float		m_ProjYZ;			// +0x228
	float		m_ProjZZ;			// +0x22c
	float		m_ProjZ;			// +0x230
	BYTE		m_Pad234[0x2d0 - 0x234];
	DPlane		m_ClipPlanes[6];	// +0x2d0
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

extern long			g_CV_DrawPolyGrids;			// 0x10037150 (common_stuff.cpp)
extern StructBank	g_ObjectLinkBank;			// 0x1003b978 (common_init.cpp)
#include "common_draw.h"
// The selected texture of soft_texture.cpp (only the fields used here).
struct SoftTexture
{
	void			*m_pRTexture;		// 0x00
	DWORD			m_iMip;				// 0x04
	float			m_ScaleV;			// 0x08 (the scale of the mipmap)
	float			m_ScaleU;			// 0x0c
};

#include "soft_texture.h"

void	quat_ConvertToMatrix(float *pQuat, float mat[4][4]);				// 0x100095a0 (modelanim.cpp)
struct RastVert;	// drawmodel_tri.cpp: the vertex of the model triangles (the same layout as ClipVert)
int		soft_ClipTriangle(DWORD clipFlags, DWORD *pOutMask,
			RastVert *pV0, RastVert *pV1, RastVert *pV2);					// 0x10017db0 (drawmodel_tri.cpp)
struct SpanEdge;
struct SpanGradients;
#include "soft_context.h"
void	soft_DrawTexturedSpans(SpanEdge *pSpans, int yMin, int yMax, WORD id, BYTE alpha,
			int bAlpha, SpanGradients *pGrad);								// 0x10015050 (soft_frame.cpp)


// Defines...

#define CLIP_NEAR		0x01
#define CLIP_FAR		0x02
#define CLIP_LEFT		0x04
#define CLIP_TOP		0x08
#define CLIP_RIGHT		0x10
#define CLIP_BOTTOM		0x20
#define CLIP_ALL		0x3f

#define MAX_CLIP_VERTS	50


// Globals...
//
// static: retail puts these before the function static s_Reversed (and
// its guard). As external globals, our icl puts s_Reversed first. As
// statics they come first, in the order of definition, but icl puts the
// floats in the order VScale, UScale, AlphaScale, VOffset, UOffset (not
// the order of definition) and the guard after s_Reversed.

static DLink			g_SolidPolyGrids;				// 0x1005bf10
static DLink			g_TranslucentPolyGrids;			// 0x1005bf1c
static float			g_fPolyGridUOffset;				// 0x1005bf28
static float			g_fPolyGridVOffset;				// 0x1005bf2c
static float			g_fPolyGridUScale;				// 0x1005bf30
static float			g_fPolyGridVScale;				// 0x1005bf34
static float			g_fPolyGridAlphaScale;			// 0x1005bf38
static DWORD			g_nPolyGridVerts;				// 0x1005bf3c
static ClipVert		*g_pPolyGridVerts;				// 0x1005bf40
static DWORD			g_nPolyGridIndices;				// 0x1005bf44
static WORD			*g_pPolyGridIndices;			// 0x1005bf48


// Inline functions (a shared header: to headers at integration)...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ClipSphere   [0x1001ac70] (COMDAT)
//
//	PURPOSE:	Returns FALSE if the sphere is outside a view plane. Clears
//				the bit of each plane that the sphere is fully inside of.
// ----------------------------------------------------------------------- //

inline BOOL soft_ClipSphere(DVector *pPos, float radius, DPlane *pPlanes, DWORD *pClipFlags)
{
	int i;
	float dist;

	*pClipFlags = CLIP_ALL;
	for(i=0; i < 6; i++)
	{
		dist = DIST_TO_PLANE(*pPos, *pPlanes);
		if(dist < -radius)
			return FALSE;

		if(dist > radius)
			*pClipFlags &= ~(1 << i);

		pPlanes++;
	}

	return TRUE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SetupTransform   [0x1001acf0] (COMDAT)
//
//	PURPOSE:	Makes the transform of an object from its position, rotation
//				and scale. A rotation value out of range becomes 0 (w: 1).
// ----------------------------------------------------------------------- //

inline void soft_SetupTransform(DVector *pPos, float *pRot, DVector *pScale, DMatrix *pMat)
{
	if(pRot[0] > 100000.0f || pRot[0] < -100000.0f)
		pRot[0] = 0.0f;

	if(pRot[1] > 100000.0f || pRot[1] < -100000.0f)
		pRot[1] = 0.0f;

	if(pRot[2] > 100000.0f || pRot[2] < -100000.0f)
		pRot[2] = 0.0f;

	if(pRot[3] > 100000.0f || pRot[3] < -100000.0f)
		pRot[3] = 1.0f;

	quat_ConvertToMatrix(pRot, pMat->m);

	pMat->m[0][0] *= pScale->x;
	pMat->m[1][0] *= pScale->x;
	pMat->m[2][0] *= pScale->x;

	pMat->m[0][1] *= pScale->y;
	pMat->m[1][1] *= pScale->y;
	pMat->m[2][1] *= pScale->y;

	pMat->m[0][2] *= pScale->z;
	pMat->m[1][2] *= pScale->z;
	pMat->m[2][2] *= pScale->z;

	pMat->m[0][3] = pPos->x;
	pMat->m[1][3] = pPos->y;
	pMat->m[2][3] = pPos->z;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TransformVerts   [0x1001ae20] (COMDAT)
//
//	PURPOSE:	Transforms the positions of the vertices in place.
// ----------------------------------------------------------------------- //

inline void soft_TransformVerts(ClipVert *pVerts, DWORD nVerts, DMatrix *pMat)
{
	if(nVerts)
	{
		do
		{
			MatVMul_InPlace_H(pMat, &pVerts->m_vPos);
			pVerts++;
		}
		while(--nVerts);
	}
}


// The clipper (as AVP2 ph/d3d_clip.h). Each color byte is rounded with
// fistp.
//
// static and not inline: icl then expands all six clip planes into
// soft_DrawPolyGrid, and each copy has its own stack slots, as in retail.
static int RoundF(float f)
{
	int n;
	__asm fld f
	__asm fistp n
	return n;
}

inline void LerpClipVert(ClipVert *a, ClipVert *b, ClipVert *dst, float t)
{
	dst->m_fU = (b->m_fU - a->m_fU) * t + a->m_fU;
	dst->m_fV = (b->m_fV - a->m_fV) * t + a->m_fV;
	dst->m_Diffuse[2] = (BYTE)RoundF(a->m_Diffuse[2] + (b->m_Diffuse[2] - a->m_Diffuse[2]) * t);
	dst->m_Diffuse[1] = (BYTE)RoundF(a->m_Diffuse[1] + (b->m_Diffuse[1] - a->m_Diffuse[1]) * t);
	dst->m_Diffuse[0] = (BYTE)RoundF(a->m_Diffuse[0] + (b->m_Diffuse[0] - a->m_Diffuse[0]) * t);
	dst->m_Diffuse[3] = (BYTE)RoundF(a->m_Diffuse[3] + (b->m_Diffuse[3] - a->m_Diffuse[3]) * t);
}

inline float ClipEdgeNear(DVector *a, DVector *b, DVector *dst)
{
	float t;

	t = (g_ViewParams.m_NearZ - a->z) / (b->z - a->z);
	dst->x = (b->x - a->x) * t + a->x;
	dst->y = (b->y - a->y) * t + a->y;
	dst->z = g_ViewParams.m_NearZ;
	return t;
}

inline float ClipEdgeLeft(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->x + a->z) / (b->x - a->x + b->z - a->z);
	dst->y = (b->y - a->y) * t + a->y;
	fZ = (b->z - a->z) * t + a->z;
	dst->z = fZ;
	dst->x = -fZ;
	return t;
}

inline float ClipEdgeTop(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->y - a->z) / (b->y - a->y - b->z + a->z);
	dst->x = (b->x - a->x) * t + a->x;
	fZ = (b->z - a->z) * t + a->z;
	dst->y = fZ;
	dst->z = fZ;
	return t;
}

inline float ClipEdgeRight(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->x - a->z) / (b->x - a->x - b->z + a->z);
	dst->y = (b->y - a->y) * t + a->y;
	fZ = (b->z - a->z) * t + a->z;
	dst->x = fZ;
	dst->z = fZ;
	return t;
}

inline float ClipEdgeBottom(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->y + a->z) / (b->y - a->y + b->z - a->z);
	dst->x = (b->x - a->x) * t + a->x;
	fZ = (b->z - a->z) * t + a->z;
	dst->z = fZ;
	dst->y = -fZ;
	return t;
}

inline float ClipEdgeFar(DVector *a, DVector *b, DVector *dst)
{
	float t;

	t = (g_ViewParams.m_FarZ - a->z) / (b->z - a->z);
	dst->x = (b->x - a->x) * t + a->x;
	dst->y = (b->y - a->y) * t + a->y;
	dst->z = g_ViewParams.m_FarZ;
	return t;
}

#define CLIP_PLANE(NAME, INSIDE, EDGE) \
inline BOOL NAME(ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut) \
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
	if(nInside != *pnVerts) \
	{ \
		pOutStart = *ppOut; \
		iPrev = *pnVerts - 1; \
		pPrev = &(*ppVerts)[iPrev]; \
		for(i=0; i < *pnVerts; i++) \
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
				t = EDGE(&pPrev->m_vPos, &pCur->m_vPos, &(*ppOut)->m_vPos); \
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
		*ppOut += *pnVerts; \
	} \
 \
	return TRUE; \
}

CLIP_PLANE(ClipNear,	(pV->m_vPos.z >= g_ViewParams.m_NearZ),	ClipEdgeNear)
CLIP_PLANE(ClipLeft,	(-pV->m_vPos.z < pV->m_vPos.x),			ClipEdgeLeft)
CLIP_PLANE(ClipTop,		(pV->m_vPos.y < pV->m_vPos.z),			ClipEdgeTop)
CLIP_PLANE(ClipRight,	(pV->m_vPos.x < pV->m_vPos.z),			ClipEdgeRight)
CLIP_PLANE(ClipBottom,	(-pV->m_vPos.z < pV->m_vPos.y),			ClipEdgeBottom)
CLIP_PLANE(ClipFar,		(pV->m_vPos.z <= g_ViewParams.m_FarZ),	ClipEdgeFar)

// Clips a polygon against the planes in nClipFlags, into the clip
// scratch buffer. FALSE when nothing is left.
inline BOOL ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	int nVerts;

	pOut = g_pClipScratch;
	pVerts = *ppVerts;
	nVerts = *pnVerts;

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


// Functions...

float	soft_GetTriArea(ClipVert *pV0, ClipVert *pV1, ClipVert *pV2);
void	soft_DrawPolyGrid(LTObject *pObject, ViewParams *pParams, DWORD bForceClip);


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawTriList   [0x1001aee0]
//
//	PURPOSE:	Draws a list of triangles (three indices each). A triangle
//				with its back to the viewer is drawn with the vertices in
//				the other order.
// ----------------------------------------------------------------------- //

void soft_DrawTriList(ClipVert *pVerts, WORD *pIndices, int nIndices)
{
	ClipVert tri[3];

	while(nIndices >= 3)
	{
		if(soft_GetTriArea(&pVerts[pIndices[0]], &pVerts[pIndices[1]], &pVerts[pIndices[2]]) > 0.0f)
		{
			tri[0] = pVerts[pIndices[0]];
			tri[1] = pVerts[pIndices[1]];
			tri[2] = pVerts[pIndices[2]];
			pIndices += 3;
		}
		else
		{
			tri[2] = pVerts[pIndices[0]];
			tri[1] = pVerts[pIndices[1]];
			tri[0] = pVerts[pIndices[2]];
			pIndices += 3;
		}

		soft_DrawPoly(tri, 3, 0, 0xff, 1, soft_DrawTexturedSpans);
		nIndices -= 3;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_PolyGridPreFrame   [0x1001b120] (module table)
// ----------------------------------------------------------------------- //

void soft_PolyGridPreFrame()
{
	dl_TieOff(&g_TranslucentPolyGrids);
	dl_TieOff(&g_SolidPolyGrids);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ProcessPolyGrid   [0x1001b150] (module table)
//
//	PURPOSE:	Puts a visible poly grid in one of the two queues.
// ----------------------------------------------------------------------- //

void soft_ProcessPolyGrid(LTObject *pObject)
{
	DLink *pList;
	ObjectLink *pLink;

	if(g_CV_DrawPolyGrids)
	{
		if(pObject->m_ColorA == 255)
			pList = &g_SolidPolyGrids;
		else
			pList = &g_TranslucentPolyGrids;

		pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
		pLink->m_pObject = pObject;
		pLink->m_Link.m_pData = pLink;
		dl_Insert(pList, &pLink->m_Link);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawPolyGrids   [0x1001b1d0]
// ----------------------------------------------------------------------- //

void soft_DrawPolyGrids()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;

	if(g_SolidPolyGrids.m_pNext == &g_SolidPolyGrids)
		return;

	pCur = g_SolidPolyGrids.m_pNext;
	while(pCur != &g_SolidPolyGrids)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		soft_DrawPolyGrid(pLink->m_pObject, &g_ViewParams, 0);
		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(&g_SolidPolyGrids);
}


static void MakeVertUnsigned(LTPolyGrid *pGrid, ClipVert *pVert, float fU, float fV, DWORD height);
static void MakeVertSigned(LTPolyGrid *pGrid, ClipVert *pVert, float fU, float fV, int height);


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawPolyGrid   [0x1001b240]
//
//	PURPOSE:	Draws one poly grid. bForceClip is 0 from the queues.
//
// NEAR: 8900 vs 8884 bytes (from the register entry), 2278 vs 2270
// instructions. The six clip planes are inline as in retail (RoundF is
// static, not inline: as an inline function icl did not expand ClipFar).
// The clip blocks have the retail instructions, but some stack slots of
// the clipper (nVerts, pVerts, pOut, bInside) and of the locals (tri,
// pParams) are different. The FPU schedule of the bounding sphere and of
// the texture scales is different. Tried: the orders of the setup
// statements (this order is the best), the scale expressions in other
// forms.
// ----------------------------------------------------------------------- //

void soft_DrawPolyGrid(LTObject *pObject, ViewParams *pParams, DWORD bForceClip)
{
	LTPolyGrid *pGrid;
	ClipVert tri[3];
	ClipVert *pTri;
	DMatrix mCentre, mTransform, mTemp, mCamera, mTemp2, mFull;
	ClipVert *pVert, *pVerts, *pPolyVerts;
	int nPolyVerts;
	DWORD clipFlags, outMask;
	DVector vDims, vScale;
	float fU, fV, area;
	DWORD nVerts, i, x, y, nTris, nIndicesPerRow;
	BOOL bClip;
	int status;
	char *pRow, *pData;
	BYTE *pURow, *pUData;
	WORD *pRowIndices, *pIndices, *pOut;

	pTri = tri;

	pGrid = (LTPolyGrid*)pObject;
	if(!pGrid->m_Data)
		return;

	// The bounding sphere.
	vDims.x = (float)pGrid->m_Width * 0.5f * pGrid->m_Scale.x;
	vDims.z = (float)pGrid->m_Height * 0.5f * pGrid->m_Scale.z;
	vDims.y = 128.0f * pGrid->m_Scale.y;
	if(!soft_ClipSphere(&pGrid->m_Pos, VEC_MAG(vDims) + 1.0f, pParams->m_ClipPlanes, &clipFlags))
		return;

	// The texture.
	if(pGrid->m_pSprite && pGrid->m_SpriteTracker.m_pCurFrame &&
		pGrid->m_SpriteTracker.m_pCurFrame->m_pTex &&
		soft_SetTexture(pGrid->m_SpriteTracker.m_pCurFrame->m_pTex, 0, 0))
	{
		// The texture is set.
	}
	else
	{
		soft_UnsetTexture();
	}

	g_fPolyGridAlphaScale = (float)pGrid->m_ColorA * (1.0f / 255.0f);
	pGrid->m_Flags |= 0x20000000;
	g_fPolyGridVOffset = pGrid->m_yPan;
	g_fPolyGridUOffset = pGrid->m_xPan;
	bClip = (clipFlags & CLIP_ALL) != 0;
	g_fPolyGridVScale = (g_CurTexture.m_ScaleV / pGrid->m_yScale) * pGrid->m_Scale.z;
	vScale.x = ((float)(pGrid->m_Width + 1) * pGrid->m_Scale.x) / (float)pGrid->m_Width;
	vScale.y = pGrid->m_Scale.y;
	g_fPolyGridUScale = (g_CurTexture.m_ScaleU / pGrid->m_xScale) * pGrid->m_Scale.x;
	vScale.z = ((float)(pGrid->m_Height + 1) * pGrid->m_Scale.z) / (float)pGrid->m_Height;

	// The transformation. The grid is centred on the object.
	soft_SetupTransform(&pGrid->m_Pos, pGrid->m_Rotation, &vScale, &mTransform);
	Mat_Identity(&mCentre);
	mCentre.m[0][3] = -((float)(pGrid->m_Width - 1) * 0.5f);
	mCentre.m[2][3] = -((float)(pGrid->m_Height - 1) * 0.5f);
	if(pGrid->m_Flags & 2)
		mCentre.m[1][3] = -128.0f;

	MatMul(&mTemp, &pParams->m_mWorldToCamera, &mTransform);
	MatMul(&mCamera, &mTemp, &mCentre);

	// The vertex buffer.
	nVerts = pGrid->m_Height * pGrid->m_Width;
	if(nVerts > g_nPolyGridVerts)
	{
		if(g_pPolyGridVerts)
			dfree(g_pPolyGridVerts);

		g_pPolyGridVerts = (ClipVert*)dalloc(nVerts * sizeof(ClipVert));
		if(!g_pPolyGridVerts)
		{
			g_nPolyGridVerts = 0;
			return;
		}

		g_nPolyGridVerts = nVerts;
	}

	// Make the vertices.
	fV = 0.0f;
	pVert = pVerts = g_pPolyGridVerts;
	if(pGrid->m_Flags & 2)
	{
		// Unsigned heights.
		pURow = (BYTE*)pGrid->m_Data;
		for(y=pGrid->m_Height; y; y--)
		{
			fU = 0.0f;
			pUData = pURow;
			for(x=pGrid->m_Width; x; x--)
			{
				MakeVertUnsigned(pGrid, pVert, fU, fV, *pUData);
				fU += 1.0f;
				pVert++;
				pUData++;
			}

			fV += 1.0f;
			pURow += pGrid->m_Width;
		}
	}
	else
	{
		// Signed heights.
		pRow = pGrid->m_Data;
		for(y=pGrid->m_Height; y; y--)
		{
			fU = 0.0f;
			pData = pRow;
			for(x=pGrid->m_Width; x; x--)
			{
				MakeVertSigned(pGrid, pVert, fU, fV, *pData);
				fU += 1.0f;
				pVert++;
				pData++;
			}

			fV += 1.0f;
			pRow += pGrid->m_Width;
		}
	}

	if(bForceClip || bClip)
	{
		// RETAIL BUG: the old index buffer is not freed.
		if(pGrid->m_nIndices > g_nPolyGridIndices)
		{
			g_pPolyGridIndices = (WORD*)dalloc(pGrid->m_nIndices * sizeof(WORD));
			if(!g_pPolyGridIndices)
			{
				g_nPolyGridIndices = 0;
				return;
			}

			g_nPolyGridIndices = pGrid->m_nIndices;
		}

		// The vertices to camera space.
		soft_TransformVerts(pVerts, nVerts, &mCamera);

		// Clip and draw the triangles that the frustum cuts. Keep the
		// others.
		nIndicesPerRow = (pGrid->m_Width * 3 - 3) * 2;
		nTris = pGrid->m_Width * 2 - 2;
		pOut = g_pPolyGridIndices;
		pRowIndices = pGrid->m_Indices;
		for(y=pGrid->m_Height - 1; y; y--)
		{
			pIndices = pRowIndices;
			for(i=nTris; i; i--)
			{
				status = soft_ClipTriangle(clipFlags, &outMask,
					(RastVert*)&pVerts[pIndices[0]], (RastVert*)&pVerts[pIndices[1]], (RastVert*)&pVerts[pIndices[2]]);
				if(status == 0)
				{
					pOut[0] = pIndices[0];
					pOut[1] = pIndices[1];
					pOut[2] = pIndices[2];
					pOut += 3;
				}
				else if(status != 1)
				{
					pTri[0] = pVerts[pIndices[0]];
					pTri[1] = pVerts[pIndices[1]];
					pTri[2] = pVerts[pIndices[2]];

					pPolyVerts = pTri;
					nPolyVerts = 3;
					if(ClipPoly(outMask, &pPolyVerts, &nPolyVerts))
					{
						// Project the polygon.
						pVert = pPolyVerts;
						for(x=nPolyVerts; x; x--)
						{
							pVert->m_fRHW = 1.0f / pVert->m_vPos.z;
							pVert->m_vPos.x = (pVert->m_vPos.x*g_ViewParams.m_ProjX + pVert->m_vPos.z*g_ViewParams.m_ProjXZ) * pVert->m_fRHW;
							pVert->m_vPos.y = (pVert->m_vPos.y*g_ViewParams.m_ProjY + pVert->m_vPos.z*g_ViewParams.m_ProjYZ) * pVert->m_fRHW;
							pVert->m_vPos.z = (pVert->m_vPos.z*g_ViewParams.m_ProjZZ + g_ViewParams.m_ProjZ) * pVert->m_fRHW;
							pVert++;
						}

						// The facing of the polygon.
						area = 0.0f;
						for(x=0; (int)x < nPolyVerts - 2; x++)
							area += soft_GetTriArea(&pPolyVerts[0], &pPolyVerts[x+1], &pPolyVerts[x+2]);

						if(area < 0.0f)
						{
							static ClipVert s_Reversed[20];

							for(x=0; (int)x < nPolyVerts; x++)
								s_Reversed[nPolyVerts - 1 - x] = pPolyVerts[x];

							soft_DrawPoly(s_Reversed, nPolyVerts, 0, 0xff, 1, soft_DrawTexturedSpans);
						}
						else
						{
							soft_DrawPoly(pPolyVerts, nPolyVerts, 0, 0xff, 1, soft_DrawTexturedSpans);
						}
					}
				}

				pIndices += 3;
			}

			pRowIndices += nIndicesPerRow;
		}

		// The kept triangles.
		if(pOut - g_pPolyGridIndices > 0)
		{
			pVert = pVerts;
			for(i=nVerts; i; i--)
			{
				pVert->m_fRHW = MatVMul_InPlace_H(&g_ViewParams.m_mProjection, &pVert->m_vPos);
				pVert++;
			}

			soft_DrawTriList(pVerts, g_pPolyGridIndices, pOut - g_pPolyGridIndices);
		}
	}
	else
	{
		// Nothing to clip: project all the vertices and draw the grid.
		MatMul(&mTemp2, &pParams->m_mFullTransform, &mTransform);
		MatMul(&mFull, &mTemp2, &mCentre);

		pVert = pVerts;
		for(i=nVerts; i; i--)
		{
			pVert->m_fRHW = MatVMul_InPlace_H(&mFull, &pVert->m_vPos);
			pVert++;
		}

		if(pGrid->m_nIndices)
			soft_DrawTriList(pVerts, pGrid->m_Indices, pGrid->m_nIndices);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	MakeVertUnsigned   [0x1001d500] (static)
//
//	PURPOSE:	Makes the vertex of an unsigned height.
//
// The parameters: retail reads fV from the stack slot of the fourth
// parameter. Thus fU and fV come before the height (fU goes in st0).
// The FPU schedule agrees only when the globals of this file are static.
// ----------------------------------------------------------------------- //

static void MakeVertUnsigned(LTPolyGrid *pGrid, ClipVert *pVert, float fU, float fV, DWORD height)
{
	PGColor *pColor;
	float u, v;

	pColor = &pGrid->m_ColorTable[height];
	pVert->m_vPos.y = (float)height;
	pVert->m_vPos.x = fU;
	pVert->m_vPos.z = fV;
	u = (fU + g_fPolyGridUOffset) * g_fPolyGridUScale;
	v = (fV + g_fPolyGridVOffset) * g_fPolyGridVScale;
	pVert->m_Diffuse[2] = (BYTE)pColor->x;
	pVert->m_Diffuse[1] = (BYTE)pColor->y;
	pVert->m_Diffuse[0] = (BYTE)pColor->z;
	pVert->m_Diffuse[3] = (BYTE)(pColor->a * g_fPolyGridAlphaScale);
	pVert->m_fU = u;
	pVert->m_fV = v;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	MakeVertSigned   [0x1001d5b0] (static)
//
//	PURPOSE:	Makes the vertex of a signed height.
//
// The parameters: retail reads fV from the stack slot of the fourth
// parameter. Thus fU and fV come before the height (fU goes in st0).
// The FPU schedule agrees only when the globals of this file are static.
// ----------------------------------------------------------------------- //

static void MakeVertSigned(LTPolyGrid *pGrid, ClipVert *pVert, float fU, float fV, int height)
{
	PGColor *pColor;
	float u, v;

	pColor = &pGrid->m_ColorTable[height + 128];
	pVert->m_vPos.y = (float)height;
	pVert->m_vPos.x = fU;
	pVert->m_vPos.z = fV;
	u = (fU + g_fPolyGridUOffset) * g_fPolyGridUScale;
	v = (fV + g_fPolyGridVOffset) * g_fPolyGridVScale;
	pVert->m_Diffuse[2] = (BYTE)pColor->x;
	pVert->m_Diffuse[1] = (BYTE)pColor->y;
	pVert->m_Diffuse[0] = (BYTE)pColor->z;
	pVert->m_Diffuse[3] = (BYTE)(pColor->a * g_fPolyGridAlphaScale);
	pVert->m_fU = u;
	pVert->m_fV = v;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetTriArea   [0x1001d660]
//
//	PURPOSE:	Twice the signed area of a screen triangle.
// ----------------------------------------------------------------------- //

float soft_GetTriArea(ClipVert *pV0, ClipVert *pV1, ClipVert *pV2)
{
	return pV0->m_vPos.x*pV1->m_vPos.y - pV1->m_vPos.x*pV0->m_vPos.y +
		pV0->m_vPos.y*pV2->m_vPos.x - pV0->m_vPos.x*pV2->m_vPos.y +
		pV2->m_vPos.y*pV1->m_vPos.x - pV2->m_vPos.x*pV1->m_vPos.y;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawTranslucentPolyGrids   [0x1001d6a0]
// ----------------------------------------------------------------------- //

void soft_DrawTranslucentPolyGrids()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;

	if(g_TranslucentPolyGrids.m_pNext == &g_TranslucentPolyGrids)
		return;

	pCur = g_TranslucentPolyGrids.m_pNext;
	while(pCur != &g_TranslucentPolyGrids)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		soft_DrawPolyGrid(pLink->m_pObject, &g_ViewParams, 0);
		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(&g_TranslucentPolyGrids);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_PolyGridModuleTerm   [0x1001d710] (module table)
// ----------------------------------------------------------------------- //
//
// The order of the four stores is the retail order of the statements
// (the order of PolyGridModuleInit): icl writes them in the reverse
// order. With the other order each zero went to another of the four
// globals first (the data-table check, 2026-12-22); the result is the
// same.

void soft_PolyGridModuleTerm()
{
	dfree(g_pPolyGridVerts);
	dfree(g_pPolyGridIndices);
	g_pPolyGridVerts = NULL;
	g_nPolyGridVerts = 0;
	g_pPolyGridIndices = NULL;
	g_nPolyGridIndices = 0;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_PolyGridModuleInit   [0x1001d750] (module table)
// ----------------------------------------------------------------------- //

void soft_PolyGridModuleInit()
{
	g_pPolyGridVerts = NULL;
	g_nPolyGridVerts = 0;
	g_pPolyGridIndices = NULL;
	g_nPolyGridIndices = 0;
}
