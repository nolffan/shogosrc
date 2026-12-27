// tagnodes.cpp -- the visibility pass over the world.
//
// d3d.ren 0x10031a70 .. 0x10032fa0: 14 functions, 5424 bytes.
//
// The visibility pass: it finds the visible leaves, objects and
// polygons of the world. With a PVS it uses the walk of worldtree.cpp
// and the callbacks of this file; without one it walks the BSP against
// the view frustum. The visible polygons go into a queue
// (g_VisiblePolies), and then to the draw functions.
//
// Evidence: Register entries 0x10031e04 and 0x10032304: 0x10031e00 ..
// 0x10032900 is one TU. The initializer and then the COMDAT template
// members end the object.
//
// FLAGS: This file needs /Qip /O2 (not /O1). /Qip gives the register
// entries. /O2 gives the alignment padding inside the functions (loop heads
// and the targets after a jmp): with /O1, CMoArray::Insert is 16 bytes
// short; with /O2 it is identical.
//
// Related source: PH tagnodes.cpp
//
// Functions (retail address, size, name):
//   0x10031a70   144  d3d_ProcessObjectCB (FindObjInfo object callback)
//   0x10031b00   128  d3d_AddNodeObjects (FindObjInfo object list callback)
//   0x10031b80   640  d3d_ProcessLeafCB (FindObjInfo leaf callback)
//   0x10031e00  1280  d3d_TagNodes (register entry 0x10031e04)
//   0x10032300  1536  d3d_DrawNodes (register entry 0x10032304)
//   0x10032900  1024  d3d_TagAndDrawWorld
//   0x10032d00    64  d3d_DrawWorld (?)
//   0x10032d40    80  dynamic initializer of g_VisiblePolies (cache 500)
//   0x10032d90    32  atexit destructor of g_VisiblePolies
//   0x10032db0    32  CMoArray<WorldPoly*>::_AllocateTArray (COMDAT)
//   0x10032dd0    32  CMoArray::_InitArray (COMDAT)
//   0x10032df0   112  CMoArray::SetSize (COMDAT)
//   0x10032e60   256  CMoArray::Insert (COMDAT)
//   0x10032f60    64  CMoArray::Init (COMDAT)


// Includes...

// Blood II's D3D.REN: the renderer form of Dynarray.h's array helpers
// (inline, no test of m_pArray in the delete helper). The atexit
// destructor 0x100407b0 has one test of m_pArray.
#ifdef BLOOD2
	#define DYNARRAY_RENDERER_FORM
#endif

#include <windows.h>
#include <d3d.h>

#ifndef ASSERT
	#define ASSERT(x)
#endif
#include "../lib/StdLith/Dynarray.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

template<class T> class _CVector
{
public:
	float		x, y, z;
};

#define DVector _CVector<float>

typedef struct DPlane_t
{
	DVector		m_Normal;
	float		m_Dist;
} DPlane;

struct DLink
{
	DLink		*m_pPrev, *m_pNext;
	void		*m_pData;
};

#define FLAG_VISIBLE		1
#define FLAG_UNKNOWN1000	0x1000

// The object type of the objects that are in the leaves.
#define OT_LEAFOBJECT		7

struct Attachment
{
	BYTE		m_Pad00[0x24];
	Attachment	*m_pNext;			// +0x24
};

// The engine's object (de_objects.h), as this file reads it.
struct LTObject
{
	BYTE		m_Pad00[0x28];
	DWORD		m_Flags;			// +0x28
	BYTE		m_Pad2C[0x34 - 0x2c];
	Attachment	*m_Attachments;		// +0x34
	DVector		m_Pos;				// +0x38
	BYTE		m_Pad44[0x60 - 0x44];
	float		m_Radius;			// +0x60
	BYTE		m_Pad64[0x6c - 0x64];
	WORD		m_FrameCode;		// +0x6c
	char		m_ObjectType;		// +0x6e
	BYTE		m_Pad6F[0x124 - 0x6f];
	void		*sd;				// +0x124 (the server data: 0 on the client)
};

// The world (de_world.h), as this file reads it.
struct Surface
{
	BYTE		m_Pad00[0x48];
	void		*m_pTexture;		// +0x48
	DPlane		*m_pPlane;			// +0x4c
	DWORD		m_Flags;			// +0x50
};

#define SURF_INVISIBLE		4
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

struct LeafObjRef
{
	BYTE		m_Pad00[0x18];
	LTObject	*m_pObject;			// +0x18
};

struct Leaf
{
	DVector		m_Center;			// +0x00
	float		m_Radius;			// +0x0c
	BYTE		m_Pad10[0x14 - 0x10];
	DLink		m_Objects;			// +0x14 (LeafObjRef)
	WorldPoly	**m_Polies;			// +0x20
	WORD		m_nPolies;			// +0x24
	WORD		m_FrameCode;		// +0x26
	BYTE		m_Pad28[0x30 - 0x28];	// the leaf array step is 0x30 (0x10032aa0: add ebx,0x30)
};

typedef char __check_Leaf[(sizeof(Leaf) == 0x30) ? 1 : -1];

struct Node
{
	DWORD		m_Flags;			// +0x00
	WorldPoly	*m_pPoly;			// +0x04
	DPlane		*m_pPlane;			// +0x08
	BYTE		m_Pad0C[0x28 - 0x0c];
	DLink		*m_pObjects;		// +0x28 (the object tree node: a list head)
	Node		*m_Sides[2];		// +0x2c
};

#define NF_IN			1
#define NF_OUT			2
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

// The object module table (drawobjects.cpp).
struct ObjectHandler
{
	void		(*m_ModuleInit)();
	void		(*m_ModuleTerm)();
	DWORD		m_bModuleInitted;
	void		(*m_PreFrameFn)();
	void		(*m_ProcessObjectFn)(LTObject *pObject);
};

extern ObjectHandler	g_ObjectHandlers[];			// 0x100419a0 (drawobjects.cpp)

// The engine's RenderStruct (renderstruct.h): the first function gives
// the object of an attachment.
struct RenderStruct
{
	LTObject*	(*ProcessAttachment)(LTObject *pObject, Attachment *pAttachment);	// 0x00
};

extern RenderStruct		*g_pStruct;					// 0x10045c84 (common_stuff.cpp)

// The view (common_draw.cpp: ViewParams at 0x1004551c), as this file reads it.
struct ViewParams
{
	BYTE		m_Pad000[0x234];
	DVector		m_ViewPoints[5];		// +0x234 (0x10045750): the eye and the four far corners (?)
	BYTE		m_Pad270[0x2d0 - 0x270];
	DPlane		m_ClipPlanes2[6];		// +0x2d0 (0x100457ec) (?)
	DPlane		m_ClipPlanes[6];		// +0x330 (0x1004584c)
	BYTE		m_Pad390[0x3b4 - 0x390];
	DVector		m_Pos;					// +0x3b4 (0x100458d0)
};


#define g_ViewPoints			g_ViewParams.m_ViewPoints
#define g_ClipPlanes			g_ViewParams.m_ClipPlanes
#define g_ClipPlanes2			g_ViewParams.m_ClipPlanes2
#define g_ViewPos				g_ViewParams.m_Pos

extern long				g_CV_DrawWorld;				// 0x10041104 (common_stuff.cpp)
extern long				g_CV_DrawFlat;				// 0x10045b20 (common_stuff.cpp)
extern long				g_CV_DrawAll;				// 0x10045b50 (common_stuff.cpp)
extern long				g_CV_ShowPVS;				// 0x10045c00 (common_stuff.cpp)

typedef void (*DrawPolyFn)(WorldPoly *pPoly);
extern DrawPolyFn		g_pfnDrawGouraudPoly;		// 0x10045c9c (d3d_draw.cpp)
extern DrawPolyFn		g_pfnDrawDeferredPoly;		// 0x10045ca0 (d3d_draw.cpp)
extern DrawPolyFn		g_pfnDrawLightmapPoly;		// 0x10045ca4 (d3d_draw.cpp)
extern DrawPolyFn		g_pfnDrawTexturedPoly;		// 0x10045ca8 (d3d_draw.cpp)

extern LPDIRECT3DDEVICE3	g_pD3DDevice;			// 0x100461f8 (d3d_init.cpp)
extern DWORD			g_CurTextureStage;			// 0x1004603c (d3d_init.cpp)
struct RTexture;
extern RTexture*		g_pCurTexture[2];			// 0x10046520 (d3d_texture.cpp)

void	d3d_AddSkyPortal(WorldPoly *pPoly);			// 0x10023c50 (drawpolygrid.cpp / drawsky.cpp)
void	d3d_DrawSky();								// 0x10024210 (drawsky.cpp)
void	d3d_DrawPolyFlat(WorldPoly *pPoly);			// 0x10010e20 (d3d_draw.cpp)
void	d3d_DrawGouraudPoly(WorldPoly *pPoly);		// 0x1001a180 (drawgouraud.cpp)
struct VisNode;
int		d3d_NodeFilter(VisNode *pNode);				// 0x1000cf80 (common_draw.cpp)

// The world tree walk (worldtree.cpp).
#include "worldtree.h"

// A node of the object tree (worldtree.cpp): only its object list here.
struct ObjectTreeNode
{
	DLink		m_Objects;			// +0x00
};


// Globals... (.bss is in the reverse order of definition)

CMoArray<WorldPoly*>	g_VisiblePolies(500);	// 0x10047fd4
DWORD					g_nVisiblePolies;		// 0x10047fd0

// The recursion of d3d_TagNodes keeps these out of its stack.
static WorldPoly		*g_pTagPoly;			// 0x10047fcc
static LTObject			*g_pTagObject;			// 0x10047fc8
static DLink			*g_pTagHead;			// 0x10047fc4
static DLink			*g_pTagLink;			// 0x10047fc0


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_AddVisiblePoly
// ----------------------------------------------------------------------- //

static __inline void d3d_AddVisiblePoly(WorldPoly *&pPoly)
{
	if (g_nVisiblePolies >= g_VisiblePolies.GetSize())
		g_VisiblePolies.Append(pPoly);
	else
		g_VisiblePolies[g_nVisiblePolies] = pPoly;

	g_nVisiblePolies++;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ClipSphere
//
//	PURPOSE:	Tests a sphere against the view frustum. FALSE if it is
//				outside. *pClipFlags gets the planes that it touches.
// ----------------------------------------------------------------------- //

static __inline BOOL d3d_ClipSphere(DVector *pCenter, float radius, DWORD *pClipFlags)
{
	int i;
	DPlane *pPlane;
	float dist;

	*pClipFlags = 0x3f;
	pPlane = g_ClipPlanes;
	for (i=0; i < 6; i++)
	{
		dist = pPlane->m_Normal.x*pCenter->x + pPlane->m_Normal.y*pCenter->y + pPlane->m_Normal.z*pCenter->z - pPlane->m_Dist;
		if (dist < -radius)
			return(FALSE);

		if (dist > radius)
			*pClipFlags &= ~(1 << i);

		pPlane++;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProcessObjectCB   [0x10031a70]
// ----------------------------------------------------------------------- //

void d3d_ProcessObjectCB(LTObject *pObject, void *pUser)
{
	Attachment *pAttachment;
	LTObject *pAttached;

	g_ObjectHandlers[pObject->m_ObjectType].m_ProcessObjectFn(pObject);

	for (pAttachment=pObject->m_Attachments; pAttachment; pAttachment=pAttachment->m_pNext)
	{
		pAttached = g_pStruct->ProcessAttachment(pObject, pAttachment);
		if (pAttached && (pAttached->m_Flags & FLAG_VISIBLE) && pAttached->m_FrameCode != g_CurObjectFrameCode)
		{
			g_ObjectHandlers[pAttached->m_ObjectType].m_ProcessObjectFn(pAttached);
			pAttached->m_FrameCode = g_CurObjectFrameCode;
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_AddNodeObjects   [0x10031b00]
//
//	PURPOSE:	Adds the objects of a node that an object module draws.
// ----------------------------------------------------------------------- //

#ifdef LITHTECH_MODERN
// RETAIL BUG: no test against the end of the list (as wt_AddNodeObjects).
extern LTObject	**g_pObjListEnd;		// worldtree.cpp

#endif
void d3d_AddNodeObjects(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects)
{
	DLink *pCur;
	LTObject *pObject;

	for (pCur=pNode->m_Objects.m_pPrev; pCur != &pNode->m_Objects; pCur=pCur->m_pPrev)
	{
		pObject = (LTObject*)pCur->m_pData;
		if (pObject->sd)
			return;

		if ((pObject->m_Flags & FLAG_VISIBLE) &&
#ifdef LITHTECH_MODERN
			*pppList + *pnObjects < g_pObjListEnd &&
#endif
			pObject->m_FrameCode != g_CurObjectFrameCode &&
			g_ObjectHandlers[pObject->m_ObjectType].m_ProcessObjectFn &&
			pObject->m_ObjectType != OT_LEAFOBJECT &&
			!(pObject->m_Flags & FLAG_UNKNOWN1000))
		{
			(*pppList)[(*pnObjects)++] = pObject;
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProcessLeafObjects
// ----------------------------------------------------------------------- //

static __inline void d3d_ProcessLeafObjects(Leaf *pLeaf)
{
	DLink *pCur;
	LTObject *pObject;

	for (pCur=pLeaf->m_Objects.m_pNext; pCur != &pLeaf->m_Objects; pCur=pCur->m_pNext)
	{
		pObject = ((LeafObjRef*)pCur->m_pData)->m_pObject;
		if (pObject->m_ObjectType == OT_LEAFOBJECT &&
			(pObject->m_Flags & FLAG_VISIBLE) &&
			pObject->m_FrameCode != g_CurObjectFrameCode)
		{
			pObject->m_FrameCode = g_CurObjectFrameCode;
			d3d_ProcessObjectCB(pObject, NULL);
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProcessLeafCB   [0x10031b80]
//
//	PURPOSE:	Clips a visible leaf to the view frustum and queues its
//				objects and polygons.
//	NEAR: size is the same (640). The call of the CMoArray::Insert uses
//		a different register order for the arguments (lea of clipFlags).
// ----------------------------------------------------------------------- //

void d3d_ProcessLeafCB(Leaf *pLeaf, void *pUser)
{
	DWORD clipFlags;
	WORD nPolies;
	WorldPoly **ppPoly;
	WorldPoly *pPoly;

	pLeaf->m_FrameCode = g_CurFrameCode;

	if (!d3d_ClipSphere(&pLeaf->m_Center, pLeaf->m_Radius, &clipFlags))
		return;

	g_nLeavesVisible++;

	d3d_ProcessLeafObjects(pLeaf);

	ppPoly = pLeaf->m_Polies;
	nPolies = pLeaf->m_nPolies;
	while (nPolies--)
	{
		pPoly = *ppPoly;
		if (pPoly->m_FrameCode == g_CurFrameCode)
		{
			pPoly->m_ClipFlags |= clipFlags;
		}
		else
		{
			if ((pPoly->m_pSurface->m_Flags & SURF_SKY) && !g_CV_DrawFlat)
				d3d_AddSkyPortal(pPoly);
			else
				d3d_AddVisiblePoly(pPoly);

			pPoly->m_FrameCode = g_CurFrameCode;
			pPoly->m_ClipFlags = clipFlags;
		}

		ppPoly++;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_PlaneDist
// ----------------------------------------------------------------------- //

#define d3d_PlaneDist(pPlane, pt) \
	((pt).x*(pPlane)->m_Normal.x + (pt).y*(pPlane)->m_Normal.y + (pt).z*(pPlane)->m_Normal.z - (pPlane)->m_Dist)


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FrontVisible / d3d_BackVisible
//
//	PURPOSE:	Tells if a point of the view (the eye or a far corner) is
//				on the front side (<= 0) or the back side (>= 0) of a
//				plane.
// ----------------------------------------------------------------------- //

static __inline BOOL d3d_FrontVisible(DPlane *pPlane)
{
	return(d3d_PlaneDist(pPlane, g_ViewPoints[0]) <= 0.0f ||
		d3d_PlaneDist(pPlane, g_ViewPoints[1]) <= 0.0f ||
		d3d_PlaneDist(pPlane, g_ViewPoints[2]) <= 0.0f ||
		d3d_PlaneDist(pPlane, g_ViewPoints[3]) <= 0.0f ||
		d3d_PlaneDist(pPlane, g_ViewPoints[4]) <= 0.0f);
}

static __inline BOOL d3d_BackVisible(DPlane *pPlane)
{
	return(d3d_PlaneDist(pPlane, g_ViewPoints[0]) >= 0.0f ||
		d3d_PlaneDist(pPlane, g_ViewPoints[1]) >= 0.0f ||
		d3d_PlaneDist(pPlane, g_ViewPoints[2]) >= 0.0f ||
		d3d_PlaneDist(pPlane, g_ViewPoints[3]) >= 0.0f ||
		d3d_PlaneDist(pPlane, g_ViewPoints[4]) >= 0.0f);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TagNodeObject
//
//	PURPOSE:	Gives an object of a BSP node to its object module (if
//				the module draws it and it is not tagged in this frame).
//				Evidence: retail uses the type index of the test again for
//				the call. This occurs only if the object is a parameter.
// ----------------------------------------------------------------------- //

static __inline void d3d_TagNodeObject(LTObject *pObject)
{
	if ((pObject->m_Flags & FLAG_VISIBLE) &&
		pObject->m_FrameCode != g_CurObjectFrameCode &&
		g_ObjectHandlers[pObject->m_ObjectType].m_ProcessObjectFn &&
		pObject->m_ObjectType != OT_LEAFOBJECT &&
		!(pObject->m_Flags & FLAG_UNKNOWN1000))
	{
		pObject->m_FrameCode = g_CurObjectFrameCode;
		d3d_ProcessObjectCB(pObject, NULL);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TagNodes   [0x10031e00]
//
//	PURPOSE:	Walks the BSP without a PVS: it gives the objects of each
//				node to the object modules and queues the polygons in
//				the view frustum.
//
//				It is not static: retail has a stack entry (0x10031e00)
//				and a register entry (0x10031e04). Only a function with
//				external linkage gets the two entries with /Qip.
// ----------------------------------------------------------------------- //

void d3d_TagNodes(Node *pNode)
{
	if (pNode->m_pObjects)
	{
		g_pTagHead = pNode->m_pObjects;
		for (g_pTagLink=g_pTagHead->m_pPrev; g_pTagLink != g_pTagHead; g_pTagLink=g_pTagLink->m_pPrev)
		{
			g_pTagObject = (LTObject*)g_pTagLink->m_pData;
			if (g_pTagObject->sd)
				break;

			d3d_TagNodeObject(g_pTagObject);
		}
	}

	if (pNode->m_Sides[0]->m_Flags & NF_UNKNOWN8)
	{
		if (d3d_FrontVisible(pNode->m_pPlane))
			d3d_TagNodes(pNode->m_Sides[0]);
	}

	if (d3d_PlaneDist(pNode->m_pPlane, g_ViewPos) > 0.001f && pNode->m_pPoly)
	{
		g_pTagPoly = pNode->m_pPoly;
		if (d3d_ClipSphere(&g_pTagPoly->m_Center, g_pTagPoly->m_Radius, &g_pTagPoly->m_ClipFlags))
		{
			g_pTagPoly->m_FrameCode = g_CurFrameCode;
			if ((g_pTagPoly->m_pSurface->m_Flags & SURF_SKY) && !g_CV_DrawFlat)
				d3d_AddSkyPortal(g_pTagPoly);
			else
				d3d_AddVisiblePoly(g_pTagPoly);
		}
	}

	if (pNode->m_Sides[1]->m_Flags & NF_UNKNOWN8)
	{
		if (d3d_BackVisible(pNode->m_pPlane))
			d3d_TagNodes(pNode->m_Sides[1]);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawNodes   [0x10032300]
//
//	PURPOSE:	Draws the polygons of the BSP from back to front (the
//				polygons that d3d_TagNodes tagged in this frame).
//
//				It is not static: retail has a stack entry (0x10032300)
//				and a register entry (0x10032304).
//
//	NEAR: 1536, the same size. The FPU order of the eye test and the
//		first point of d3d_FrontVisible / d3d_BackVisible (they share
//		the plane values) is different: retail loads the 0.0f of the
//		first point to the FPU stack. Tried: the 8 operand orders of the
//		eye test, the two orders of the arms.
// ----------------------------------------------------------------------- //

void d3d_DrawNodes(Node *pNode)
{
	WorldPoly *pPoly;

	if (pNode->m_Flags & (NF_IN|NF_OUT))
		return;

	if (d3d_PlaneDist(pNode->m_pPlane, g_ViewPos) > 0.001f)
	{
		if (d3d_BackVisible(pNode->m_pPlane))
			d3d_DrawNodes(pNode->m_Sides[1]);

		pPoly = pNode->m_pPoly;
		if (pPoly && pPoly->m_FrameCode == g_CurFrameCode &&
			!(pPoly->m_pSurface->m_Flags & (SURF_INVISIBLE|SURF_SKY)))
		{
			if (pPoly->m_pSurface->m_pTexture)
			{
				d3d_DrawGouraudPoly(pPoly);
			}
			else
			{
				if (g_pCurTexture[g_CurTextureStage])
				{
					g_pD3DDevice->SetTexture(0, NULL);
					g_pCurTexture[g_CurTextureStage] = NULL;
				}

				d3d_DrawPolyFlat(pPoly);
			}
		}

		if (d3d_FrontVisible(pNode->m_pPlane))
			d3d_DrawNodes(pNode->m_Sides[0]);
	}
	else
	{
		if (d3d_FrontVisible(pNode->m_pPlane))
			d3d_DrawNodes(pNode->m_Sides[0]);

		if (d3d_BackVisible(pNode->m_pPlane))
			d3d_DrawNodes(pNode->m_Sides[1]);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TagAndDrawWorld   [0x10032900]
//
//	PURPOSE:	Finds the visible leaves, objects and polygons, then draws
//				the polygons.
//	Blood II: identical (the form under BLOOD2). The note is for Shogo.
//	NEAR: 1024, the same size. Register choice in the draw loop: retail
//		keeps ppPoly in esi (and saves it in the clip loop) and keeps
//		the surface flags in eax for the draw tests; ours keeps ppPoly in
//		edi and loads the flags again. Tried: a cast of the texture
//		test, a DWORD texture field.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
static void d3d_TagAndDrawWorld(BOOL bNoPVS)
{
	FindObjInfo info;
	DWORD i;
	Leaf *pLeaf;
	WorldPoly **ppPoly, *pPoly;
	DWORD surfFlags;
	DPlane *pPlane;
	DWORD j;
	float dist;

	g_nLeavesVisible = 0;
	g_nVisiblePolies = 0;

	if (bNoPVS)
	{
		d3d_TagNodes(g_pWorldBsp->m_RootNode);

		for (i=0; i < g_pWorldBsp->m_nLeafs; i++)
		{
			pLeaf = &g_pWorldBsp->m_Leafs[i];
			d3d_ProcessLeafObjects(pLeaf);
		}
	}
	else
	{
		info.m_pViewLeaf = g_pViewLeaf;
		info.m_pWorld = g_pRenderWorld->m_pWorldBsp;
		info.m_FrameCode = g_CurObjectFrameCode;
		info.m_ObjectCB = d3d_ProcessObjectCB;
		info.m_LeafCB = d3d_ProcessLeafCB;
		info.m_ObjListCB = d3d_AddNodeObjects;
		info.m_PortalFilterCB = (WTPortalFn)d3d_NodeFilter;
		wt_FindObjectsInVisibleArea(&info);
	}

	d3d_DrawSky();

	if (!g_CV_DrawWorld)
		return;

	if (g_CV_ShowPVS)
	{
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, FALSE);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
		d3d_DrawNodes(g_pWorldBsp->m_RootNode);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, TRUE);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
		return;
	}

	for (ppPoly=g_VisiblePolies.GetArray(); g_nVisiblePolies--; ppPoly++)
	{
		pPoly = *ppPoly;

		pPlane = pPoly->m_pSurface->m_pPlane;
		if (d3d_PlaneDist(pPlane, g_ViewPos) <= 0.01f)
			continue;

		g_ClipFlags = pPoly->m_ClipFlags;
		if (g_ClipFlags)
		{
			pPlane = g_ClipPlanes2;
			for (j=0; j < 6; j++)
			{
				if (g_ClipFlags & (1 << j))
				{
					dist = pPlane->m_Normal.x*pPoly->m_Center.x + pPlane->m_Normal.y*pPoly->m_Center.y + pPlane->m_Normal.z*pPoly->m_Center.z - pPlane->m_Dist;
					if (dist < -pPoly->m_Radius)
						goto NextPoly;

					if (dist > pPoly->m_Radius)
						g_ClipFlags &= ~(1 << j);
				}

				pPlane++;
			}
		}

		g_nWorldPoliesProcessed++;

		surfFlags = pPoly->m_pSurface->m_Flags;
		if (surfFlags & SURF_INVISIBLE)
			continue;

		if (pPoly->m_pSurface->m_pTexture)
		{
			if (surfFlags & 0x80)
				g_pfnDrawLightmapPoly(pPoly);
			else if (surfFlags & 0x8000)
				g_pfnDrawTexturedPoly(pPoly);
			else
				g_pfnDrawGouraudPoly(pPoly);
		}
		else
		{
			g_pfnDrawDeferredPoly(pPoly);
		}

NextPoly:;
	}
}
#else
static void d3d_TagAndDrawWorld(BOOL bNoPVS)
{
	FindObjInfo info;
	DWORD i;
	Leaf *pLeaf;
	WorldPoly **ppPoly, *pPoly;
	DPlane *pPlane;
	DWORD j;
	float dist;

	g_nLeavesVisible = 0;
	g_nVisiblePolies = 0;

	if (bNoPVS)
	{
		d3d_TagNodes(g_pWorldBsp->m_RootNode);

		for (i=0; i < g_pWorldBsp->m_nLeafs; i++)
		{
			pLeaf = &g_pWorldBsp->m_Leafs[i];
			d3d_ProcessLeafObjects(pLeaf);
		}
	}
	else
	{
		info.m_pViewLeaf = g_pViewLeaf;
		info.m_pWorld = g_pRenderWorld->m_pWorldBsp;
		info.m_FrameCode = g_CurObjectFrameCode;
		info.m_ObjectCB = d3d_ProcessObjectCB;
		info.m_LeafCB = d3d_ProcessLeafCB;
		info.m_ObjListCB = d3d_AddNodeObjects;
		info.m_PortalFilterCB = (WTPortalFn)d3d_NodeFilter;
		wt_FindObjectsInVisibleArea(&info);
	}

	d3d_DrawSky();

	if (!g_CV_DrawWorld)
		return;

	if (g_CV_ShowPVS)
	{
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, FALSE);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
		d3d_DrawNodes(g_pWorldBsp->m_RootNode);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, TRUE);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
		return;
	}

	for (ppPoly=g_VisiblePolies.GetArray(); g_nVisiblePolies--; ppPoly++)
	{
		pPoly = *ppPoly;

		pPlane = pPoly->m_pSurface->m_pPlane;
		if (d3d_PlaneDist(pPlane, g_ViewPos) <= 0.01f)
			continue;

		g_ClipFlags = pPoly->m_ClipFlags;
		if (g_ClipFlags)
		{
			pPlane = g_ClipPlanes2;
			for (j=0; j < 6; j++)
			{
				if ((1 << j) & g_ClipFlags)
				{
					dist = pPlane->m_Normal.x*pPoly->m_Center.x + pPlane->m_Normal.y*pPoly->m_Center.y + pPlane->m_Normal.z*pPoly->m_Center.z - pPlane->m_Dist;
					if (dist < -pPoly->m_Radius)
						goto NextPoly;

					if (dist > pPoly->m_Radius)
						g_ClipFlags &= ~(1 << j);
				}

				pPlane++;
			}
		}

		g_nWorldPoliesProcessed++;

		if (pPoly->m_pSurface->m_Flags & SURF_INVISIBLE)
			continue;

		if (pPoly->m_pSurface->m_pTexture)
		{
			if (pPoly->m_pSurface->m_Flags & 0x80)
				g_pfnDrawLightmapPoly(pPoly);
			else if (pPoly->m_pSurface->m_Flags & 0x8000)
				g_pfnDrawTexturedPoly(pPoly);
			else
				g_pfnDrawGouraudPoly(pPoly);
		}
		else
		{
			g_pfnDrawDeferredPoly(pPoly);
		}

NextPoly:;
	}
}
#endif // BLOOD2


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawWorld   [0x10032d00]
// ----------------------------------------------------------------------- //

void d3d_DrawWorld()
{
#ifdef BLOOD2
	if (g_pViewLeaf && g_pWorldBsp->m_nUnknown40 > 0 && !g_CV_DrawAll)
		d3d_TagAndDrawWorld(FALSE);
	else
#else
	if (!g_pViewLeaf || g_pWorldBsp->m_nUnknown40 <= 0 || g_CV_DrawAll)
#endif
		d3d_TagAndDrawWorld(TRUE);
#ifndef BLOOD2
	else
		d3d_TagAndDrawWorld(FALSE);
#endif
}
