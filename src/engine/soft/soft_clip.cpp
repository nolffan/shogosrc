// soft_clip.cpp -- the visibility pass and the world draw (name not known).
//
// soft.ren 0x10024840 .. 0x10024f20: 4 functions, 1760 bytes.
//
// The leaf callback of the world tree walk (0x10024840) clips a visible
// leaf to the view and tags its polygons. 0x10024980 starts the walk.
// 0x10024aa0 walks the BSP from back to front and draws the tagged
// polygons. 0x10024c00 (called from the frame draw) does the pass,
// the draw and then the sky. This is the soft.ren form of d3d.ren
// tagnodes.cpp.
//
// Evidence: The pool starts at .data1 0x100644f0 after the strings of
// soft_display.cpp. Register entry 0x10024aa8 (external, recursive)
// and the register-only function 0x10024980 (static) need /Qip.
// .bss 0x1005c5d0 .. 0x1005c637 is used only here. The end (0x10024f20)
// agrees with the pool (continuous to 0x1006450b).
//
// FLAGS: This file needs /Qip (the register entries).
//
// NOTE: The object callback 0x100246f0 and the object list callback
// 0x10024790 (the first two functions of d3d.ren tagnodes.cpp) are in
// front of this range. They have no pool entries, so they can be the
// start of this file, not the end of soft_display.cpp.
//
// Related source: d3d.ren tagnodes.cpp; PH tagnodes.cpp
//
// Functions (retail address, size, name):
//   0x10024840   320  soft_ProcessLeafCB (FindObjInfo leaf callback)
//   0x10024980   288  soft_FindVisibleObjects (static, register argument)
//   0x10024aa0   352  soft_DrawNodes (register entry 0x10024aa8; recursive)
//   0x10024c00   800  soft_DrawWorld


// Includes...

#include <string.h>
#include "common_stuff.h"


// Defined in other files (to headers at integration)

// The engine's object (de_objects.h).
struct LTObject;

// The world (de_world.h), as this file reads it.
struct Surface
{
	BYTE		m_Pad00[0x50];
	DWORD		m_Flags;			// +0x50
};

#define SURF_SKY			0x10

struct WorldPoly
{
	DVector		m_Center;			// +0x00
	float		m_Radius;			// +0x0c
	Surface		*m_pSurface;		// +0x10
	BYTE		m_Pad14[0x3a - 0x14];
	WORD		m_FrameCode;		// +0x3a
	DWORD		m_ClipFlags;		// +0x3c the frustum planes that the polygon touches
};

struct Leaf
{
	DVector		m_Center;			// +0x00
	float		m_Radius;			// +0x0c
	BYTE		m_Pad10[0x20 - 0x10];
	WorldPoly	**m_Polies;			// +0x20
	WORD		m_nPolies;			// +0x24
	WORD		m_FrameCode;		// +0x26
	float		m_FarZ;				// +0x28 (0: the default far Z)
	DWORD		m_Pad2C;
};

struct Node
{
	DWORD		m_Flags;			// +0x00
	WorldPoly	*m_pPoly;			// +0x04
	DPlane		*m_pPlane;			// +0x08
	BYTE		m_Pad0C[0x18 - 0x0c];
	DVector		m_Center;			// +0x18
	float		m_Radius;			// +0x24
	DWORD		m_Pad28;
	Node		*m_Sides[2];		// +0x2c
};

#define NF_UNKNOWN8		8

struct WorldBsp
{
	BYTE		m_Pad00[0x30];
	Leaf		*m_Leafs;			// +0x30
	DWORD		m_nLeafs;			// +0x34
	DWORD		m_Pad38;
	DWORD		m_nUnknown3C;		// +0x3c
	DWORD		m_nUnknown40;		// +0x40
	Node		*m_RootNode;		// +0x44
};

struct RenderWorld
{
	DWORD		m_Pad00;
	WorldBsp	*m_pWorldBsp;		// +0x04
};

// The view state (common_draw.cpp, g_ViewParams), as this file reads it.
struct ViewParams
{
	BYTE		m_Pad000[0x2d0];
	DPlane		m_ClipPlanes[6];			// +0x2d0
	DPlane		m_ReallyClosePlanes[6];		// +0x330
	BYTE		m_Pad390[0x3a8 - 0x390];
	DVector		m_vForward;					// +0x3a8
	DVector		m_Pos;						// +0x3b4
	BYTE		m_Pad3C0[0x3cc - 0x3c0];
};

extern WorldBsp		*g_pWorldBsp;			// 0x1003b904 (common_draw.cpp)
extern RenderWorld	*g_pRenderWorld;		// 0x1003b900 (common_draw.cpp)
extern WORD			g_CurFrameCode;			// 0x1003b8fc (common_draw.cpp)
extern WORD			g_CurObjectFrameCode;	// 0x1003b8f8 (common_draw.cpp)
extern DWORD		g_nLeavesVisible;		// 0x1003b894 (common_draw.cpp)
extern Leaf			*g_pViewLeaf;			// 0x1003b7c8 (common_draw.cpp)
extern ViewParams	g_ViewParams;			// 0x1003b3fc (common_draw.cpp)

extern long			g_CV_DrawAll;			// 0x1003ba30 (common_stuff.cpp)
extern long			g_CV_DrawFlat;			// 0x1003ba00 (common_stuff.cpp)

struct VisNode;
int		soft_NodeFilter(VisNode *pNode);				// 0x10001760 (common_draw.cpp)
void	soft_AddSkyPortal(WorldPoly *pPoly);			// 0x10005e60 (drawsky.cpp)
void	soft_DrawSky();									// 0x100072c0 (drawsky.cpp)
void	soft_DrawWorldPoly(WorldPoly *pPoly);			// 0x10015a80 (soft_frame.cpp)
void	soft_ProcessObjectCB(LTObject *pObject, void *pUser);	// 0x100246f0 (soft_display.cpp (?))
struct ObjectTreeNode;
void	soft_AddNodeObjects(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects);	// 0x10024790 (soft_display.cpp (?))

// worldtree.cpp
struct WorldPortal;
typedef void	(*WTObjectFn)(LTObject *pObject, void *pUser);
typedef void	(*WTLeafFn)(Leaf *pLeaf, void *pUser);
typedef void	(*WTObjListFn)(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects);
typedef BOOL	(*WTPortalFn)(WorldPortal *pPortal);

void	wt_DefaultObjectFn(LTObject *pObject, void *pUser);		// 0x10027c00 (ICF)
void	wt_DefaultLeafFn(Leaf *pLeaf, void *pUser);				// 0x10027c00 (ICF)
void	wt_AddNodeObjects(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects);	// 0x10027b90
BOOL	wt_ReturnTrue(WorldPortal *pPortal);						// 0x10027c10

struct FindObjInfo
{
				FindObjInfo()
				{
					m_pViewLeaf = NULL;
					m_pWorld = NULL;
					m_ObjectCB = wt_DefaultObjectFn;
					m_LeafCB = wt_DefaultLeafFn;
					m_ObjListCB = wt_AddNodeObjects;
					m_PortalFilterCB = wt_ReturnTrue;
					m_pUser = NULL;
				}

	Leaf		*m_pViewLeaf;		// +0x00
	WorldBsp	*m_pWorld;			// +0x04
	WTObjectFn	m_ObjectCB;			// +0x08
	WTLeafFn	m_LeafCB;			// +0x0c
	WTObjListFn	m_ObjListCB;		// +0x10
	WTPortalFn	m_PortalFilterCB;	// +0x14
	void		*m_pUser;			// +0x18
	WORD		m_FrameCode;		// +0x1c
};

void	wt_FindObjectsInVisibleArea(FindObjInfo *pInfo);		// 0x10027c20


// Defines...

#define CLIP_ALL		0x3f
#define DEFAULT_FARZ	65000.0f


// Globals... (.bss is in the reverse order of definition)

// The recursion of soft_DrawNodes keeps these out of its stack.
static float	g_ClipDist;				// 0x1005c634
static int		g_iClipPlane;			// 0x1005c630

// The clip planes of the frame (g_ViewParams.m_ClipPlanes with the far
// plane of the view leaf).
static DPlane	g_ClipPlanes[6];		// 0x1005c5d0


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ClipSphere
//
//	PURPOSE:	Tests a sphere against the view frustum. FALSE if it is
//				outside. *pClipFlags gets the planes that it touches.
// ----------------------------------------------------------------------- //

static __inline BOOL soft_ClipSphere(DVector *pCenter, float radius, DWORD *pClipFlags)
{
	int i;
	DPlane *pPlane;
	float dist;

	*pClipFlags = CLIP_ALL;
	pPlane = g_ViewParams.m_ReallyClosePlanes;
	for(i=0; i < 6; i++)
	{
		dist = pPlane->m_Normal.x*pCenter->x + pPlane->m_Normal.y*pCenter->y + pPlane->m_Normal.z*pCenter->z - pPlane->m_Dist;
		if(dist < -radius)
			return(FALSE);

		if(dist > radius)
			*pClipFlags &= ~(1 << i);

		pPlane++;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ProcessLeafCB   [0x10024840]
//
//	PURPOSE:	Clips a visible leaf to the view frustum and tags its
//				polygons. The sky polygons go to the sky portals.
// ----------------------------------------------------------------------- //

void soft_ProcessLeafCB(Leaf *pLeaf, void *pUser)
{
	DWORD clipFlags;
	WORD nPolies;
	WorldPoly **ppPoly;
	WorldPoly *pPoly;

	pLeaf->m_FrameCode = g_CurFrameCode;

	if(!soft_ClipSphere(&pLeaf->m_Center, pLeaf->m_Radius, &clipFlags))
		return;

	g_nLeavesVisible++;

	ppPoly = pLeaf->m_Polies;
	nPolies = pLeaf->m_nPolies;
	while(nPolies--)
	{
		pPoly = *ppPoly;
		if(pPoly->m_FrameCode == g_CurFrameCode)
		{
			pPoly->m_ClipFlags |= clipFlags;
		}
		else
		{
			if((pPoly->m_pSurface->m_Flags & SURF_SKY) && !g_CV_DrawFlat)
				soft_AddSkyPortal(pPoly);

			pPoly->m_FrameCode = g_CurFrameCode;
			pPoly->m_ClipFlags = clipFlags;
		}

		ppPoly++;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_FindVisibleObjects   [0x10024980]
//
//	PURPOSE:	Walks the world tree from the view leaf. It gives the
//				visible objects to the object modules and tags the
//				polygons of the visible leaves. Without a PVS, it only
//				gives the objects.
// ----------------------------------------------------------------------- //

static void soft_FindVisibleObjects(BOOL bNoPVS)
{
	FindObjInfo info;
	float farZ;

	g_nLeavesVisible = 0;
	memcpy(g_ClipPlanes, g_ViewParams.m_ClipPlanes, sizeof(g_ClipPlanes));

	if(g_pViewLeaf && !bNoPVS)
	{
		farZ = DEFAULT_FARZ;
		if(g_pViewLeaf->m_FarZ != 0.0f)
			farZ = g_pViewLeaf->m_FarZ;
		info.m_pViewLeaf = g_pViewLeaf;

		// The far plane goes through the point at farZ in front of the eye.
		g_ClipPlanes[1].m_Dist =
			(farZ*g_ViewParams.m_vForward.x + g_ViewParams.m_Pos.x) * g_ClipPlanes[1].m_Normal.x +
			(farZ*g_ViewParams.m_vForward.y + g_ViewParams.m_Pos.y) * g_ClipPlanes[1].m_Normal.y +
			(farZ*g_ViewParams.m_vForward.z + g_ViewParams.m_Pos.z) * g_ClipPlanes[1].m_Normal.z;
	}
	else
	{
		info.m_pViewLeaf = NULL;
	}

	info.m_pWorld = g_pRenderWorld->m_pWorldBsp;
	info.m_FrameCode = g_CurObjectFrameCode;
	info.m_ObjectCB = soft_ProcessObjectCB;
	info.m_LeafCB = soft_ProcessLeafCB;
	info.m_ObjListCB = soft_AddNodeObjects;
	info.m_PortalFilterCB = (WTPortalFn)soft_NodeFilter;
	wt_FindObjectsInVisibleArea(&info);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawNodes   [0x10024aa0]
//
//	PURPOSE:	Draws the tagged polygons of the BSP from back to front.
//				A node that is outside the view is not drawn.
// ----------------------------------------------------------------------- //

void soft_DrawNodes(Node *pNode, DWORD clipFlags)
{
	DWORD side;

	for(g_iClipPlane=0; g_iClipPlane < 6; g_iClipPlane++)
	{
		if(clipFlags & (1 << g_iClipPlane))
		{
			g_ClipDist = pNode->m_Center.x*g_ClipPlanes[g_iClipPlane].m_Normal.x +
				g_ClipPlanes[g_iClipPlane].m_Normal.y*pNode->m_Center.y +
				g_ClipPlanes[g_iClipPlane].m_Normal.z*pNode->m_Center.z -
				g_ClipPlanes[g_iClipPlane].m_Dist;

			if(g_ClipDist > pNode->m_Radius)
				clipFlags &= ~(1 << g_iClipPlane);
			else if(g_ClipDist < -pNode->m_Radius)
				return;
		}
	}

	side = (DIST_TO_PLANE(g_ViewParams.m_Pos, *pNode->m_pPlane) > 0.001f) ? 1 : 0;

	if(pNode->m_Sides[side]->m_Flags & NF_UNKNOWN8)
		soft_DrawNodes(pNode->m_Sides[side], clipFlags);

	if(side == 1 && pNode->m_pPoly && pNode->m_pPoly->m_FrameCode == g_CurFrameCode)
		soft_DrawWorldPoly(pNode->m_pPoly);

	if(pNode->m_Sides[!side]->m_Flags & NF_UNKNOWN8)
		soft_DrawNodes(pNode->m_Sides[!side], clipFlags);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawWorld   [0x10024c00]
//
//	PURPOSE:	Finds the visible leaves, objects and polygons, draws the
//				polygons and then the sky. Without a PVS, all the leaves
//				are clipped to the view.
// ----------------------------------------------------------------------- //

void soft_DrawWorld()
{
	DWORD i;

	if(g_pViewLeaf && g_pWorldBsp->m_nUnknown40 > 0 && !g_CV_DrawAll)
	{
		soft_FindVisibleObjects(FALSE);
	}
	else
	{
		soft_FindVisibleObjects(TRUE);

		for(i=0; i < g_pWorldBsp->m_nLeafs; i++)
			soft_ProcessLeafCB(&g_pWorldBsp->m_Leafs[i], NULL);
	}

	soft_DrawNodes(g_pWorldBsp->m_RootNode, CLIP_ALL);
	soft_DrawSky();
}
