// drawsky.cpp -- the sky portals and the sky view.
//
// soft.ren 0x10005e50 .. 0x100074a0: 5 functions, 5712 bytes.
//
// The world draw puts each visible sky portal polygon in a list
// (soft_AddSkyPortal). soft_DrawSky finds the screen box of all the sky
// portals, makes the sky view (.bss 0x1003bc10) for that box and draws
// the sky objects (drawskyobjects.cpp, 0x1001da90) with it.
//
// Evidence: The function sizes and the code are those of d3d.ren
// drawsky.cpp. The .bss 0x1003bc00 .. 0x1003cc63 is used only here. The
// COMDAT member 0x10005e50 is first: icl puts the COMDAT members first
// with /Qip (SPLIT.md, rule 8). soft.ren has no FreeSkyPortals.
//
// FLAGS: none (the global /GX /O2 /Qrcd). Without /Qip the constructor
// (not inline, out of the class) is at the end of our object, not
// first, so the image order is not that of retail. With /Qip the
// constructor is first, but icl puts the clippers out of line. Thus the
// flag is not known.
//
// Related source: d3d.ren drawsky.cpp; d3d.ren drawmodel_tri.cpp (the
// clippers); PH d3d_drawsky.cpp
//
// Functions (retail address, size, name):
//   0x10005e50    16  ClipVertArray::ClipVertArray (COMDAT)
//   0x10005e60   112  soft_AddSkyPortal
//   0x10005ed0  5104  soft_GetSkyPortalBox (the six clippers are inline)
//   0x100072c0   464  soft_DrawSky
//   0x10007490    16  soft_InitSkyPortals


// Includes...

#include <windows.h>
#include "../../Shogo/AppHeaders/basetypes_de.h"


// Defined in other files (to headers at integration)

// The 32-byte vertex of the clippers.
struct ClipVert
{
	DVector			m_vPos;				// +0x00
	float			m_fRHW;				// +0x0c
	DWORD			m_Diffuse;			// +0x10 (b, g, r, a)
	DWORD			m_Specular;			// +0x14
	float			m_fU;				// +0x18
	float			m_fV;				// +0x1c
};

#define CLR(p, i)	(((unsigned char*)&(p)->m_Diffuse)[i])

// The view box: the centre of projection and the view window around it
// (common_draw.cpp).
struct ViewBox
{
	float		m_fOffX;			// +0x00 (the COP)
	float		m_fOffY;			// +0x04
	float		m_fFocal;			// +0x08
	float		m_fHalfW;			// +0x0c (the window)
	float		m_fHalfH;			// +0x10
	float		m_fNear;			// +0x14
	float		m_fFar;				// +0x18
};

// The view of the frame (common_draw.cpp, 0x3cc bytes), as this file uses
// it.
struct ViewParams
{
	ViewBox		m_ViewBox;					// +0x000
	long		m_Left;						// +0x01c
	long		m_Top;						// +0x020
	long		m_Right;					// +0x024
	long		m_Bottom;					// +0x028
	BYTE		m_Pad02C[0x88 - 0x2c];
	float		m_NearZ;					// +0x088
	float		m_Unknown8C;				// +0x08c
	float		m_FarZ;						// +0x090
	BYTE		m_Pad094[0x11c - 0x94];
	DMatrix		m_mWorldToCamera;			// +0x11c
	DMatrix		m_DeviceTimesProjection;	// +0x15c
	BYTE		m_Pad19C[0x3c0 - 0x19c];
	DVector		m_SkyViewPos;				// +0x3c0
};

// The engine's world, as this file uses it.
struct SPolyVertex
{
	DVector			*m_pVert;			// +0x00
	BYTE			m_Pad04[0x18 - 0x04];
};

struct WorldPoly
{
	BYTE			m_Pad00[0x40];
	WORD			m_nVertices;		// +0x40
	WORD			m_nExtraVertices;	// +0x42
	SPolyVertex		m_Vertices[1];		// +0x44
};

// The scene description, as this file uses it.
struct SceneDesc
{
	BYTE		m_Pad00[0xa0];
	void		**m_SkyObjects;			// +0xa0
	long		m_nSkyObjects;			// +0xa4
	BYTE		m_PadA8[0xc0 - 0xa8];
	float		m_FarZ;					// +0xc0
	DVector		m_Pos;					// +0xc4
	DRotation	m_Rotation;				// +0xd0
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

// common_draw.cpp
extern ClipVert		*g_pClipScratch;		// 0x1003b3f8
extern ViewParams	g_ViewParams;			// 0x1003b3fc
extern DWORD		g_nSkyPortals;			// 0x1003b890
extern DWORD		g_nClipTests;			// 0x1003b898
extern SceneDesc	*g_pSceneDesc;			// 0x1003b908
extern StructBank	g_WorldBank12;			// 0x1003b914 (12-byte structures: the sky portals)
int		soft_InitViewParams(ViewParams *pParams, ViewBox *pBox,
			float xFov, float yFov, float nearZ, float farZ,
			DVector *pPos, DRotation *pRot, DVector *pScale);	// 0x10002340

// common_stuff.cpp
extern float	g_CV_SkyScale;				// 0x10037100
extern long		g_CV_DrawSky;				// 0x10037144

// drawskyobjects.cpp
void	soft_DrawSkyObjects();				// 0x1001da90


// Defines...

#define CPLANE_NEAR		0x01
#define CPLANE_FAR		0x02
#define CPLANE_LEFT		0x04
#define CPLANE_TOP		0x08
#define CPLANE_RIGHT	0x10
#define CPLANE_BOTTOM	0x20
#define CPLANE_ALL		0x3f

#define MAX_SKYPORTAL_VERTS		50
#define SKY_BOX_BIG				10000.0f
#define SKY_NEARZ				0.01f

#define SKY_MIN(a, b)	((a) < (b) ? (a) : (b))
#define SKY_MAX(a, b)	((a) > (b) ? (a) : (b))


// Types...

// Round to the nearest integer in the mode of the FPU.
inline long RoundF(float f)
{
	long n;
	__asm fld f
	__asm fistp n
	return n;
}

// The clip helpers (as d3d.ren drawmodel_tri.cpp).

inline void LerpClipVert(ClipVert *a, ClipVert *b, ClipVert *dst, float t)
{
	dst->m_fU = (b->m_fU - a->m_fU) * t + a->m_fU;
	dst->m_fV = (b->m_fV - a->m_fV) * t + a->m_fV;
	CLR(dst, 2) = (unsigned char)RoundF(CLR(a, 2) + (CLR(b, 2) - CLR(a, 2)) * t);
	CLR(dst, 1) = (unsigned char)RoundF(CLR(a, 1) + (CLR(b, 1) - CLR(a, 1)) * t);
	CLR(dst, 0) = (unsigned char)RoundF(CLR(a, 0) + (CLR(b, 0) - CLR(a, 0)) * t);
	CLR(dst, 3) = (unsigned char)RoundF(CLR(a, 3) + (CLR(b, 3) - CLR(a, 3)) * t);
}

inline float ClipEdgeNear(DVector *a, DVector *b, DVector *dst)
{
	float t;

	t = (g_ViewParams.m_NearZ - a->z) / (b->z - a->z);
	dst->x = (b->x - a->x) * t + a->x;
	dst->y = (b->y - a->y) * t + a->y;
	dst->z = g_ViewParams.m_NearZ;
	return(t);
}

inline float ClipEdgeLeft(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->x + a->z) / (b->x - a->x + b->z - a->z);
	dst->y = (b->y - a->y) * t + a->y;
	fZ = (b->z - a->z) * t + a->z;
	dst->z = fZ;
	dst->x = -fZ;
	return(t);
}

inline float ClipEdgeTop(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->y - a->z) / ((b->y - a->y) - b->z + a->z);
	dst->x = (b->x - a->x) * t + a->x;
	fZ = (b->z - a->z) * t + a->z;
	dst->z = fZ;
	dst->y = fZ;
	return(t);
}

inline float ClipEdgeRight(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->x - a->z) / ((b->x - a->x) - b->z + a->z);
	dst->y = (b->y - a->y) * t + a->y;
	fZ = (b->z - a->z) * t + a->z;
	dst->z = fZ;
	dst->x = fZ;
	return(t);
}

inline float ClipEdgeBottom(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->y + a->z) / (b->y - a->y + b->z - a->z);
	dst->x = (b->x - a->x) * t + a->x;
	fZ = (b->z - a->z) * t + a->z;
	dst->z = fZ;
	dst->y = -fZ;
	return(t);
}

inline float ClipEdgeFar(DVector *a, DVector *b, DVector *dst)
{
	float t;

	t = (g_ViewParams.m_FarZ - a->z) / (b->z - a->z);
	dst->x = (b->x - a->x) * t + a->x;
	dst->y = (b->y - a->y) * t + a->y;
	dst->z = g_ViewParams.m_FarZ;
	return(t);
}


// A clipper: clips the polygon *ppVerts (*pnVerts vertices) against one
// plane into *ppOut. Returns FALSE when nothing is left.
#define CLIP_PLANE(NAME, INSIDE, EDGE) \
inline int NAME(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut) \
{ \
	unsigned long inside[50]; \
	ClipVert *pV, *pEnd, *pPrev, *pCur, *pOutStart; \
	unsigned long *pFlag; \
	long nInside, i, iPrev; \
	float t; \
 \
	nInside = 0; \
	++g_nClipTests; \
 \
	pV = *ppVerts; \
	pEnd = pV + *pnVerts; \
	pFlag = inside; \
	for (; pV != pEnd; ++pV) \
	{ \
		unsigned long bIn = INSIDE; \
 \
		*pFlag = bIn; \
		nInside += bIn; \
		pFlag++; \
	} \
 \
	if (nInside == 0) \
		return(FALSE); \
 \
	if (nInside != *pnVerts) \
	{ \
		pOutStart = *ppOut; \
		iPrev = *pnVerts - 1; \
		pPrev = &(*ppVerts)[iPrev]; \
		for (i = 0; i < *pnVerts; i++) \
		{ \
			pCur = &(*ppVerts)[i]; \
 \
			if (inside[iPrev]) \
			{ \
				*((*ppOut)++) = *pPrev; \
			} \
 \
			if (inside[iPrev] != inside[i]) \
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
	return(TRUE); \
}

CLIP_PLANE(ClipNear,	(pV->m_vPos.z >= g_ViewParams.m_NearZ),	ClipEdgeNear)
CLIP_PLANE(ClipLeft,	(-pV->m_vPos.z < pV->m_vPos.x),			ClipEdgeLeft)
CLIP_PLANE(ClipTop,		(pV->m_vPos.y < pV->m_vPos.z),			ClipEdgeTop)
CLIP_PLANE(ClipRight,	(pV->m_vPos.x < pV->m_vPos.z),			ClipEdgeRight)
CLIP_PLANE(ClipBottom,	(-pV->m_vPos.z < pV->m_vPos.y),			ClipEdgeBottom)
CLIP_PLANE(ClipFar,		(pV->m_vPos.z <= g_ViewParams.m_FarZ),	ClipEdgeFar)


// Clips a polygon against the planes in nClipFlags, into the clip scratch
// buffer. FALSE when nothing is left.
inline BOOL ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	int nVerts;
	BYTE cNear, cLeft, cTop, cRight, cBottom, cFar;

	pOut = g_pClipScratch;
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
	if(nClipFlags & CPLANE_FAR)
	{
		if(!ClipFar(&cFar, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}

	*ppVerts = pVerts;
	*pnVerts = nVerts;
	return(TRUE);
}


// A fixed buffer of clip vertices.
class ClipVertArray
{
public:

			ClipVertArray(int nVerts);

	ClipVert	m_Verts[MAX_SKYPORTAL_VERTS];
};


// Globals...
//
// .bss 0x1003bc00 .. 0x1003cc63. icl puts .bss in the reverse order of
// definition: the first global here has the highest address.

DLink			g_SkyPortals;					// 0x1003cc5c
ClipVert		g_SkyPortalVerts[100];			// 0x1003bfdc (no code uses it)
ViewParams		g_SkyViewParams;				// 0x1003bc10 (0x3cc bytes)
float			g_SkyPortalMinX;				// 0x1003bc0c
float			g_SkyPortalMinY;				// 0x1003bc08
float			g_SkyPortalMaxX;				// 0x1003bc04
float			g_SkyPortalMaxY;				// 0x1003bc00


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipVertArray::ClipVertArray   [0x10005e50]
//
//	The callers are in drawsky.cpp, soft_frame.cpp, drawmodel.cpp,
//	drawpolygrid.cpp, drawsprite.cpp and drawworldmodel.cpp.
// ----------------------------------------------------------------------- //

ClipVertArray::ClipVertArray(int nVerts)
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_AddSkyPortal   [0x10005e60]
//
//	PURPOSE:	Puts a sky portal polygon in the list of the frame.
// ----------------------------------------------------------------------- //

void soft_AddSkyPortal(WorldPoly *pPoly)
{
	DLink *pLink;

	if(pLink = (DLink*)sb_Allocate(&g_WorldBank12))
	{
		pLink->m_pData = pPoly;
		dl_Insert(&g_SkyPortals, pLink);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetSkyPortalBox   [0x10005ed0]
//
//	PURPOSE:	Finds the screen box of all the sky portals of the frame,
//				and frees the list. FALSE when the box is too small.
//
//	NEAR: 4592 vs 5104. Retail has all six clippers inline; icl inlines
//		five here and calls ClipFar (an out-of-line copy is in our
//		object). The inline clippers of retail read ppVerts, pnVerts and
//		ppOut through stack slots; ours uses the values directly. The
//		frame is 0xbc8 vs 0xcc8. Tried: /Qip, /O1, /Ob1, /Oi-, static
//		clippers, static inline, __inline, references, other definition
//		orders, asm in LerpClipVert, pOut from the caller.
// ----------------------------------------------------------------------- //

BOOL soft_GetSkyPortalBox()
{
	ClipVertArray verts(MAX_SKYPORTAL_VERTS);
	ClipVert *pVerts, *pVert, *pEnd;
	int nVerts, i;
	DLink *pCur;
	WorldPoly *pPoly;
	DVector vScreen;

	g_SkyPortalMinY = g_SkyPortalMinX = SKY_BOX_BIG;
	g_SkyPortalMaxY = g_SkyPortalMaxX = -SKY_BOX_BIG;

	for(pCur=g_SkyPortals.m_pNext; pCur != &g_SkyPortals; pCur=pCur->m_pNext)
	{
		pPoly = (WorldPoly*)pCur->m_pData;

		for(i=0; i < pPoly->m_nVertices; i++)
		{
			MatVMul_H(&verts.m_Verts[i].m_vPos, &g_ViewParams.m_mWorldToCamera, pPoly->m_Vertices[i].m_pVert);
		}

		nVerts = pPoly->m_nVertices;
		pVerts = verts.m_Verts;
		if(ClipPoly(CPLANE_ALL, &pVerts, &nVerts))
		{
			pEnd = &pVerts[nVerts];
			for(pVert=pVerts; pVert != pEnd; pVert++)
			{
				MatVMul_H(&vScreen, &g_ViewParams.m_DeviceTimesProjection, &pVert->m_vPos);
				g_SkyPortalMinX = SKY_MIN(g_SkyPortalMinX, vScreen.x);
				g_SkyPortalMinY = SKY_MIN(g_SkyPortalMinY, vScreen.y);
				g_SkyPortalMaxX = SKY_MAX(g_SkyPortalMaxX, vScreen.x);
				g_SkyPortalMaxY = SKY_MAX(g_SkyPortalMaxY, vScreen.y);
			}

			g_nSkyPortals++;
		}

		sb_Free(&g_WorldBank12, pCur);
	}

	dl_TieOff(&g_SkyPortals);

	if(g_SkyPortalMaxX - g_SkyPortalMinX <= 0.9f || g_SkyPortalMaxY - g_SkyPortalMinY <= 0.9f)
		return(FALSE);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawSky   [0x100072c0]
//
//	PURPOSE:	Draws the sky objects in the screen box of the sky portals,
//				with the sky view.
//
//	NEAR: 480 vs 464 (as in d3d.ren). Retail keeps &box.m_fHalfW in ebx
//		and the pool has one 0.0 / 1.0 / 0.5 entry that two places use;
//		this suggests an inline helper for the box setup.
// ----------------------------------------------------------------------- //

void soft_DrawSky()
{
	ViewBox box;
	DVector vScale;
	float ooWidth, ooHeight;
	float viewLeft, viewTop, viewRight, viewBottom;
	float x1, y1, x2, y2;

	if(!g_CV_DrawSky || g_pSceneDesc->m_nSkyObjects <= 0)
		return;

	if(!soft_GetSkyPortalBox())
		return;

	ooWidth = 1.0f / (float)(g_ViewParams.m_Right - g_ViewParams.m_Left);
	ooHeight = 1.0f / (float)(g_ViewParams.m_Bottom - g_ViewParams.m_Top);

	viewLeft = g_ViewParams.m_ViewBox.m_fOffX - g_ViewParams.m_ViewBox.m_fHalfW;
	viewRight = g_ViewParams.m_ViewBox.m_fOffX + g_ViewParams.m_ViewBox.m_fHalfW;
	viewTop = g_ViewParams.m_ViewBox.m_fOffY + g_ViewParams.m_ViewBox.m_fHalfH;
	viewBottom = g_ViewParams.m_ViewBox.m_fOffY - g_ViewParams.m_ViewBox.m_fHalfH;

	// The screen box in the view window.
	x1 = viewLeft + (g_SkyPortalMinX - (float)g_ViewParams.m_Left) * ooWidth * (viewRight - viewLeft);
	x2 = viewLeft + (g_SkyPortalMaxX - (float)g_ViewParams.m_Left) * ooWidth * (viewRight - viewLeft);
	y1 = -(viewBottom + (g_SkyPortalMinY - (float)g_ViewParams.m_Top) * ooHeight * (viewTop - viewBottom));
	y2 = -(viewBottom + (g_SkyPortalMaxY - (float)g_ViewParams.m_Top) * ooHeight * (viewTop - viewBottom));

	box.m_fHalfW = (x2 - x1) * 0.5f;
	box.m_fOffX = x1 + (x2 - x1) * 0.5f;
	box.m_fHalfH = (y1 - y2) * 0.5f;
	box.m_fOffY = y1 + (y2 - y1) * 0.5f;
	box.m_fFocal = 1.0f;
	box.m_fNear = SKY_NEARZ;
	box.m_fFar = g_pSceneDesc->m_FarZ;

	vScale.x = vScale.y = vScale.z = g_CV_SkyScale;

	soft_InitViewParams(&g_SkyViewParams, &box,
		g_SkyPortalMinX, g_SkyPortalMinY, g_SkyPortalMaxX, g_SkyPortalMaxY,
		&g_ViewParams.m_SkyViewPos, &g_pSceneDesc->m_Rotation, &vScale);

	soft_DrawSkyObjects();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_InitSkyPortals   [0x10007490]
// ----------------------------------------------------------------------- //

void soft_InitSkyPortals()
{
	dl_TieOff(&g_SkyPortals);
}
