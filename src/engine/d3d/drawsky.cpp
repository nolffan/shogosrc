// drawsky.cpp -- the sky portals and the sky view.
//
// d3d.ren 0x10023c50 .. 0x100243f0: 6 functions, 1952 bytes.
//
// The world draw puts each visible sky portal polygon in a list
// (d3d_AddSkyPortal). d3d_DrawSky finds the screen box of all the sky
// portals, makes the sky view (.bss 0x10046730) for that box and draws
// the sky objects (d3d_skyobjects.cpp, 0x10012f00) with it.
//
// Evidence: The sky portal list (.bss 0x1004777c) is used only here.
// 0x10023c50 adds to it, so this file starts at 0x10023c50, not at
// 0x10023cc0 (SPLIT.md gave 0x10023c50 to drawpolygrid.cpp). The pool
// 0x1004bde0 .. 0x1004be2f holds the constants of 0x10023d00 and
// 0x10024210. The next file (drawsprite.cpp) starts at 0x100243f0 with
// a MatVMul COMDAT.
//
// Related source: PH d3d_drawsky.cpp
//
// Functions (retail address, size, name):
//   0x10023c50   112  d3d_AddSkyPortal
//   0x10023cc0    64  d3d_FreeSkyPortals
//   0x10023d00  1296  d3d_GetSkyPortalBox
//   0x10024210   464  d3d_DrawSky
//   0x100243e0    16  d3d_InitSkyPortals

//
// Compiler flags: /Qip /Ot (per-file flags in d3d.dsp). The status of
// each function is in its ROUTINE comment (NEAR), or it is identical.

// Includes...

#include "d3d_state.h"


// Defined in other files (to headers at integration)

struct TLVec
{
	float	x, y, z;
};

// The 32-byte TL vertex (D3DTLVERTEX, FVF 0x1c4) as the clippers see it.
struct ClipVert
{
	DVector			m_vPos;				// +0x00
	float			m_fRHW;				// +0x0c
	DWORD			m_Diffuse;			// +0x10
	DWORD			m_Specular;			// +0x14
	float			m_fU;				// +0x18
	float			m_fV;				// +0x1c
};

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
	BYTE		m_Pad02C[0x11c - 0x2c];
	DMatrix		m_mWorldToCamera;			// +0x11c
	DMatrix		m_DeviceTimesProjection;	// +0x15c
	BYTE		m_Pad19C[0x3c0 - 0x19c];
	DVector		m_SkyViewPos;				// +0x3c0
};

// The engine's world (src/engine/inc/de_world.h), as this file uses it.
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

int sb_AllocateNewStructPage(StructBank *pBank, unsigned long nAllocations);	// 0x100339b0 (StdLith)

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
extern ViewParams	g_ViewParams;				// 0x1004551c
extern void			*g_pClipScratch;			// 0x10045518
extern DWORD		g_nSkyPortals;				// 0x100459b0
extern StructBank	g_WorldBank12;				// 0x10045a34
extern "C" SceneDesc	*g_10045a28;			// 0x10045a28: the scene of the frame

int		d3d_InitViewParams(ViewParams *pParams, ViewBox *pViewBox,
	float screenMinX, float screenMinY, float screenMaxX, float screenMaxY,
	DVector *pPos, DRotation *pRot, DVector *pScale);	// 0x1000daf0 (common_draw.cpp)

// d3d_skyobjects.cpp
void	d3d_DrawSkyObjects();					// 0x10012f00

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
#define CPLANE_ALL		0x3f

#define MAX_SKYPORTAL_VERTS		50
#define SKY_BOX_BIG				10000.0f
#define SKY_NEARZ				0.01f

#define SKY_MIN(a, b)	((a) < (b) ? (a) : (b))
#define SKY_MAX(a, b)	((a) > (b) ? (a) : (b))


// Globals...
//
// .bss 0x10046720 .. 0x10047787. icl puts .bss in the reverse order of
// definition: the first global here has the highest address.
// 0x10046afc .. 0x1004777b (0xc80 bytes) is between g_SkyPortals and
// g_SkyViewParams. No code uses it (an unused array (?)); it is not
// defined here.

DLink			g_SkyPortals;					// 0x1004777c
ViewParams		g_SkyViewParams;				// 0x10046730 (0x3cc bytes)
float			g_SkyPortalMinX;				// 0x1004672c
float			g_SkyPortalMinY;				// 0x10046728
float			g_SkyPortalMaxX;				// 0x10046724
float			g_SkyPortalMaxY;				// 0x10046720


// Inlines...

// Clips a polygon against the planes in nClipFlags, into the clip scratch
// buffer. FALSE when nothing is left (d3d_draw.cpp).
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


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_AddSkyPortal   [0x10023c50]
//
//	PURPOSE:	Puts a sky portal polygon in the list of the frame.
//
//	NEAR:		96 bytes, retail 112. Retail sb_Allocate sets the result
//				to 0 and tests it again.
// ----------------------------------------------------------------------- //

void d3d_AddSkyPortal(WorldPoly *pPoly)
{
	DLink *pLink;

	pLink = (DLink*)sb_Allocate(&g_WorldBank12);
	if(pLink)
	{
		pLink->m_pData = pPoly;
		dl_Insert(&g_SkyPortals, pLink);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FreeSkyPortals   [0x10023cc0]
//
//	NEAR:		same size. Retail reads the free list head before it
//				reads m_pNext (register order).
// ----------------------------------------------------------------------- //

void d3d_FreeSkyPortals()
{
	DLink *pCur, *pFree;

	pCur = g_SkyPortals.m_pNext;
	while(pCur != &g_SkyPortals)
	{
		pFree = pCur;
		pCur = pCur->m_pNext;
		sb_Free(&g_WorldBank12, pFree);
	}

	dl_TieOff(&g_SkyPortals);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetSkyPortalBox   [0x10023d00]
//
//	PURPOSE:	Finds the screen box of all the sky portals of the frame,
//				and frees the list. FALSE when the box is too small.
//
//	NEAR:		1328 bytes, retail 1295.
// ----------------------------------------------------------------------- //

BOOL d3d_GetSkyPortalBox()
{
	ClipVert verts[MAX_SKYPORTAL_VERTS];
	ClipVert *pVerts, *pVert, *pEnd;
	int nVerts, i;
	DLink *pCur;
	WorldPoly *pPoly;
	DVector vScreen;

	g_SkyPortalMaxY = g_SkyPortalMaxX = -SKY_BOX_BIG;
	g_SkyPortalMinY = g_SkyPortalMinX = SKY_BOX_BIG;

	for(pCur=g_SkyPortals.m_pNext; pCur != &g_SkyPortals; pCur=pCur->m_pNext)
	{
		pPoly = (WorldPoly*)pCur->m_pData;

		for(i=0; i < pPoly->m_nVertices; i++)
		{
			MatVMul_H(&verts[i].m_vPos, &g_ViewParams.m_mWorldToCamera, pPoly->m_Vertices[i].m_pVert);
		}

		nVerts = pPoly->m_nVertices;
		pVerts = verts;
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
//	ROUTINE:	d3d_DrawSky   [0x10024210]
//
//	PURPOSE:	Draws the sky objects in the screen box of the sky portals,
//				with the sky view.
//
//	NEAR:		480 bytes, retail 464. Retail keeps a pointer to
//				box.m_fHalfW in ebx, and computes the box in another order.
// ----------------------------------------------------------------------- //

void d3d_DrawSky()
{
	ViewBox box;
	DVector vScale;
	float ooWidth, ooHeight;
	float viewLeft, viewTop, viewRight, viewBottom;
	float x1, y1, x2, y2;

	if(!g_CV_DrawSky || g_10045a28->m_nSkyObjects <= 0)
		return;

	if(!d3d_GetSkyPortalBox())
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
	box.m_fFar = g_10045a28->m_FarZ;

	vScale.x = vScale.y = vScale.z = g_CV_SkyScale;

	d3d_InitViewParams(&g_SkyViewParams, &box,
		g_SkyPortalMinX, g_SkyPortalMinY, g_SkyPortalMaxX, g_SkyPortalMaxY,
		&g_ViewParams.m_SkyViewPos, &g_10045a28->m_Rotation, &vScale);

	d3d_DrawSkyObjects();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitSkyPortals   [0x100243e0]
// ----------------------------------------------------------------------- //

void d3d_InitSkyPortals()
{
	dl_TieOff(&g_SkyPortals);
}
