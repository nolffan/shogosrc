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

#include "common_draw.h"

// The 32-byte TL vertex (D3DTLVERTEX, FVF 0x1c4) as the clippers see it.
#include "clipvert.h"

// The view box (the SDK's ViewBoxDef): the centre of projection and the
// size of the view window around it (common_draw.cpp).
struct ViewBox
{
	DVector		m_COP;				// +0x00 (x, y, the focal distance)
	float		m_WindowSize[2];	// +0x0c (the half width, the half height)
	float		m_NearZ;			// +0x14
	float		m_FarZ;				// +0x18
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

// common_draw.cpp: d3d_InitViewParams (0x1000daf0) is in common_draw.h.

// d3d_skyobjects.cpp
void	d3d_DrawSkyObjects();					// 0x10012f00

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
#define CPLANE_ALL		0x3f

#ifdef LITHTECH_MODERN
#define MAX_SKYPORTAL_VERTS		CLIP_MAXVERTS
#else
#define MAX_SKYPORTAL_VERTS		50
#endif
#define SKY_BOX_BIG				10000.0f
#define SKY_NEARZ				0.01f

#define SKY_MIN(a, b)	((a) < (b) ? (a) : (b))
#define SKY_MAX(a, b)	((a) > (b) ? (a) : (b))


// Globals...
//
// .bss 0x10046720 .. 0x10047787. icl puts .bss in the reverse order of
// definition: the first global here has the highest address.
// 0x10046afc .. 0x1004777b (0xc80 bytes) is between g_SkyPortals and
// g_SkyViewParams. No code uses it. The .bss of one object is one block,
// so it is a global of this file (an unused array; 0xc80 bytes is 100
// ClipVerts (?)).

DLink			g_SkyPortals;					// 0x1004777c
BYTE			g_Unused10046afc[0xc80];		// 0x10046afc (no code uses it)
ViewParams		g_SkyViewParams;				// 0x10046730 (0x3cc bytes)
float			g_SkyPortalMinX;				// 0x1004672c
float			g_SkyPortalMinY;				// 0x10046728
float			g_SkyPortalMaxX;				// 0x10046724
float			g_SkyPortalMaxY;				// 0x10046720


// Inlines...

#ifdef BLOOD2

// Blood II: the clippers are inline functions.
#include "clippoly.h"

#else

// Clips a polygon against the planes in nClipFlags, into the clip scratch
// buffer. FALSE when nothing is left (d3d_draw.cpp).
inline BOOL ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	int nVerts;
	BYTE cNear, cLeft, cTop, cRight, cBottom, cFar;

	pOut = (ClipVert*)g_pClipScratch;
	nVerts = *pnVerts;
	pVerts = *ppVerts;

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
		*pnVerts = nVerts;
		*ppVerts = pVerts;
		return(TRUE);
	}

	return(FALSE);
}

#endif


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_AddSkyPortal   [0x10023c50]
//
//	PURPOSE:	Puts a sky portal polygon in the list of the frame.
//
//	The assignment in the condition keeps the second test of the
//	result (retail tests it after sb_Allocate merges its two results).
// ----------------------------------------------------------------------- //

void d3d_AddSkyPortal(WorldPoly *pPoly)
{
	DLink *pLink;

	if(pLink = (DLink*)sb_Allocate(&g_WorldBank12))
	{
		pLink->m_pData = pPoly;
		dl_Insert(&g_SkyPortals, pLink);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FreeSkyPortals   [0x10023cc0]
// ----------------------------------------------------------------------- //

void d3d_FreeSkyPortals()
{
	DLink *pCur, *pNext;

	pCur = g_SkyPortals.m_pNext;
	while(pCur != &g_SkyPortals)
	{
		pNext = pCur->m_pNext;
		sb_Free(&g_WorldBank12, pCur);
		pCur = pNext;
	}

	dl_TieOff(&g_SkyPortals);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetSkyPortalBox   [0x10023d00]
//
//	PURPOSE:	Finds the screen box of all the sky portals of the frame,
//				and frees the list. FALSE when the box is too small.
//
//	Blood II (0x1002ce30, 5200 bytes): identical.
//
//	NEAR (Shogo): 1295 bytes, retail 1296. The compare of g_SkyPortalMaxX
//				is different: retail loads g_SkyPortalMaxX again and
//				compares it with st(2); ours keeps vScreen.x on the FPU
//				stack and compares it with the global.
// ----------------------------------------------------------------------- //

BOOL d3d_GetSkyPortalBox()
{
	ClipVert verts[MAX_SKYPORTAL_VERTS];
	ClipVert *pVerts, *pVert, *pEnd;
	int nVerts, i;
	DLink *pCur, *pNext;
	WorldPoly *pPoly;
	DVector vScreen;

	g_SkyPortalMinX = g_SkyPortalMinY = SKY_BOX_BIG;
	g_SkyPortalMaxX = g_SkyPortalMaxY = -SKY_BOX_BIG;

	pCur = g_SkyPortals.m_pNext;
	while(pCur != &g_SkyPortals)
	{
		pPoly = (WorldPoly*)pCur->m_pData;

#ifdef LITHTECH_MODERN
		// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
		for(i=0; i < pPoly->m_nVertices && i < CLIP_MAXVERTS; i++)
#else
		for(i=0; i < pPoly->m_nVertices; i++)
#endif
		{
			MatVMul_H(&verts[i].m_vPos, &g_ViewParams.m_mWorldToCamera, pPoly->m_Vertices[i].m_pVert);
		}

		pVerts = verts;
#ifdef LITHTECH_MODERN
		nVerts = i;
#else
		nVerts = pPoly->m_nVertices;
#endif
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

		pNext = pCur->m_pNext;
		sb_Free(&g_WorldBank12, pCur);
		pCur = pNext;
	}

	dl_TieOff(&g_SkyPortals);

	return(g_SkyPortalMaxX - g_SkyPortalMinX > 0.9f && g_SkyPortalMaxY - g_SkyPortalMinY > 0.9f);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawSky   [0x10024210]
//
//	PURPOSE:	Draws the sky objects in the screen box of the sky portals,
//				with the sky view.
//
//	Blood II (0x1002e280): identical.
//
//	NEAR (Shogo): the same size (464 bytes). The FPU schedule of the box
//				is different: retail loads g_SkyPortalMaxY first.
// ----------------------------------------------------------------------- //

void d3d_DrawSky()
{
	ViewBox box;
	DVector vScale;
	float xMinPrev, yMinPrev, xMaxPrev, yMaxPrev;
	float xMin, yMin, xMax, yMax;

	if(!g_CV_DrawSky || g_pSceneDesc->m_nSkyObjects <= 0)
		return;

	if(!d3d_GetSkyPortalBox())
		return;

	// The screen box of the sky portals, in the view window.
	xMinPrev = g_ViewParams.m_ViewBox.m_COP.x - g_ViewParams.m_ViewBox.m_WindowSize[0];
	yMinPrev = g_ViewParams.m_ViewBox.m_COP.y - g_ViewParams.m_ViewBox.m_WindowSize[1];
	xMaxPrev = g_ViewParams.m_ViewBox.m_COP.x + g_ViewParams.m_ViewBox.m_WindowSize[0];
	yMaxPrev = g_ViewParams.m_ViewBox.m_COP.y + g_ViewParams.m_ViewBox.m_WindowSize[1];

	xMin = (g_SkyPortalMinX - (float)g_ViewParams.m_Left) / (float)(g_ViewParams.m_Right - g_ViewParams.m_Left);
	yMin = (g_SkyPortalMinY - (float)g_ViewParams.m_Top) / (float)(g_ViewParams.m_Bottom - g_ViewParams.m_Top);
	xMax = (g_SkyPortalMaxX - (float)g_ViewParams.m_Left) / (float)(g_ViewParams.m_Right - g_ViewParams.m_Left);
	yMax = (g_SkyPortalMaxY - (float)g_ViewParams.m_Top) / (float)(g_ViewParams.m_Bottom - g_ViewParams.m_Top);

	xMin = xMinPrev + (xMaxPrev - xMinPrev) * xMin;
	yMin = -(yMinPrev + (yMaxPrev - yMinPrev) * yMin);
	xMax = xMinPrev + (xMaxPrev - xMinPrev) * xMax;
	yMax = -(yMinPrev + (yMaxPrev - yMinPrev) * yMax);

	box.m_COP.z = 1.0f;
	box.m_COP.x = xMin + (xMax - xMin) * 0.5f;
	box.m_COP.y = yMin + (yMax - yMin) * 0.5f;
	box.m_WindowSize[0] = (xMax - xMin) * 0.5f;
	box.m_WindowSize[1] = -(yMax - yMin) * 0.5f;

	box.m_NearZ = SKY_NEARZ;
	box.m_FarZ = g_pSceneDesc->m_FarZ;

	VEC_SET(vScale, g_CV_SkyScale, g_CV_SkyScale, g_CV_SkyScale);

	d3d_InitViewParams(&g_SkyViewParams, &box,
		g_SkyPortalMinX, g_SkyPortalMinY, g_SkyPortalMaxX, g_SkyPortalMaxY,
		&g_ViewParams.m_SkyViewPos, &g_pSceneDesc->m_Rotation, &vScale);

	d3d_DrawSkyObjects();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitSkyPortals   [0x100243e0]
// ----------------------------------------------------------------------- //

void d3d_InitSkyPortals()
{
	dl_TieOff(&g_SkyPortals);
}
