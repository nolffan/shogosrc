// drawlight.cpp -- light objects.
//
// soft.ren 0x100059e0 .. 0x10005e50: 2 functions, 1136 bytes.
//
// The light object function of the object module table (OT_LIGHT, .data
// 0x10037a40). It has a C++ EH frame (funclet 0x10005de9, handler
// 0x10005e40, FuncInfo .data1 0x10063900).
//
// Evidence: The module table. Its only callees are the counter functions.
//
// Related source: d3d.ren drawlight.cpp (d3d_ProcessLight); PH
// drawlight.cpp
//
// Functions (retail address, size, probable name):
//   0x100059e0  1120  soft_ProcessLight (module table; EH)
//   0x10005e40    16  EH handler of 0x100059e0
//
// The pool .data1 0x10063900 .. 0x1006393f (the FuncInfo, then 0,
// 100000, -100000 and 0.01, as in d3d.ren).


// Includes...

#include "common_stuff.h"
#include "counter.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The engine types (src/engine/inc/de_objects.h, de_world.h), as the
// renderer uses them.
struct LTObject
{
	BYTE		m_Pad00[0x28];
	DWORD		m_Flags;			// +0x28
	BYTE		m_Pad2C[0x38 - 0x2c];
	DVector		m_Pos;				// +0x38
	BYTE		m_Pad44[0x128 - 0x44];
};

struct DynamicLight : public LTObject
{
	float		m_LightRadius;		// +0x128
};

struct Vertex
{
	DVector		m_Vec;				// +0x00
	DWORD		m_Unknown_0xc;
};

struct SPolyVertex
{
	Vertex		*m_Vertex;			// +0x00
	BYTE		m_Unknown_0x4[0x14];
};

struct LightLink;

struct WorldPoly
{
	BYTE		m_Unknown_0x0[0x18];
	LightLink	*m_pLights;			// +0x18 the dynamic lights that touch the polygon
	BYTE		m_Unknown_0x1c[0x40 - 0x1c];
	WORD		m_nVertices;		// +0x40
	WORD		m_nExtraVertices;	// +0x42
	SPolyVertex	m_Vertices[1];		// +0x44
};

#define NF_IN		1
#define NF_OUT		2

struct Node
{
	DWORD		m_Flags;			// +0x00
	WorldPoly	*m_pPoly;			// +0x04
	DPlane		*m_pPlane;			// +0x08
	BYTE		m_Unknown_0xc[0x2c - 0xc];
	Node		*m_Sides[2];		// +0x2c
};

struct WorldBsp
{
	BYTE		m_Unknown_0x0[0x44];
	Node		*m_RootNode;		// +0x44
};

// The frame information of the engine (?). The light code adds its
// time to *m_pLightTicks.
struct SceneDesc
{
	BYTE		m_Unknown_0x0[0x18];
	DWORD		*m_pLightTicks;		// +0x18 (?)
};

// A dynamic light that touches a polygon (8 bytes, g_LightLinkBank).
struct LightLink
{
	LightLink	*m_pNext;			// +0x00
	LTObject	*m_pLight;			// +0x04
};

// A polygon that has dynamic lights (8 bytes, g_LitPolyBank).
struct LitPolyLink
{
	WorldPoly	*m_pPoly;			// +0x00
	LitPolyLink	*m_pNext;			// +0x04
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

// The time counter of a block (PH drawobjects.cpp).
class CountAdder
{
public:
	CountAdder(DWORD *pNum)
	{
		m_pNum = pNum;
		cnt_StartCounter(&m_Counter);
	}
	~CountAdder()
	{
		*m_pNum += cnt_EndCounter(&m_Counter);
	}

	CBaseCounter	m_Counter;
	DWORD			*m_pNum;
};



// Defines...

#define MAX_DYNAMIC_LIGHTS		40
#define LIGHT_NODESTACK_SIZE	1000


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ProcessLight   [0x100059e0]
//
//	PURPOSE:	Adds a visible light to the dynamic light list (for the
//				models), and finds the world polygons that it lights.
//
// NEAR: 1136 vs 1120. One test for the two early returns gives the
// retail tail (one epilogue for them). Two differences stay: our loop
// sets the EH state again (state 0) on each jump back to the loop start,
// and the blocks after the loop are in a different order; our funclet
// keeps "this" in a stack slot and reads m_pNum through it, retail reads
// cntAdd.m_pNum from the frame (ebp-0x8c). Tried: break for return, the
// d3d.ren order of the locals, CountAdder derived from CBaseCounter,
// while(1), an inner while for the stack pop.
// This file needs /GX (the destructor of cntAdd).
// ----------------------------------------------------------------------- //

void soft_ProcessLight(LTObject *pObject)
{
	Node *nodeStack[LIGHT_NODESTACK_SIZE];
	CountAdder cntAdd(g_pSceneDesc->m_pLightTicks);
	DVector vMax, vMin;
	Node **pStackPos;
	Node *pNode;
	WorldPoly *pPoly;
	DPlane *pPlane;
	SPolyVertex *pVert;
	LitPolyLink *pPolyLink;
	LightLink *pLightLink;
	float dist;
	DWORD nVerts;

	if(!g_CV_DynamicLight || (pObject->m_Flags & FLAG_FOGLIGHT))
		return;

	if(!(pObject->m_Flags & FLAG_ONLYLIGHTWORLD) && g_nDynamicLights < MAX_DYNAMIC_LIGHTS)
	{
		g_DynamicLights[g_nDynamicLights++] = pObject;
	}

	pStackPos = nodeStack;
	pNode = g_pWorldBsp->m_RootNode;
	for(;;)
	{
		if(pNode->m_Flags & (NF_IN|NF_OUT))
		{
			if(pStackPos == nodeStack)
				return;

			pNode = *(--pStackPos);
			continue;
		}

		pPlane = pNode->m_pPlane;
		dist = pPlane->m_Normal.x*pObject->m_Pos.x + pPlane->m_Normal.y*pObject->m_Pos.y + pPlane->m_Normal.z*pObject->m_Pos.z - pPlane->m_Dist;

		if(dist < 0.0f - ((DynamicLight*)pObject)->m_LightRadius)
		{
			pNode = pNode->m_Sides[0];
			continue;
		}

		if(dist > ((DynamicLight*)pObject)->m_LightRadius)
		{
			pNode = pNode->m_Sides[1];
			continue;
		}

		// The light touches the node's plane: test the box of the polygon.
		pPoly = pNode->m_pPoly;
		vMin.x = vMin.y = vMin.z = 100000.0f;
		vMax.x = vMax.y = vMax.z = -100000.0f;

		pVert = pPoly->m_Vertices;
		nVerts = pPoly->m_nVertices;
		while(nVerts--)
		{
			if(vMin.x > pVert->m_Vertex->m_Vec.x) vMin.x = pVert->m_Vertex->m_Vec.x;
			if(pVert->m_Vertex->m_Vec.y < vMin.y) vMin.y = pVert->m_Vertex->m_Vec.y;
			if(pVert->m_Vertex->m_Vec.z < vMin.z) vMin.z = pVert->m_Vertex->m_Vec.z;
			if(vMax.x < pVert->m_Vertex->m_Vec.x) vMax.x = pVert->m_Vertex->m_Vec.x;
			if(pVert->m_Vertex->m_Vec.y > vMax.y) vMax.y = pVert->m_Vertex->m_Vec.y;
			if(pVert->m_Vertex->m_Vec.z > vMax.z) vMax.z = pVert->m_Vertex->m_Vec.z;

			pVert++;
		}

		if(pObject->m_Pos.x - vMax.x > ((DynamicLight*)pObject)->m_LightRadius ||
			pObject->m_Pos.y - vMax.y > ((DynamicLight*)pObject)->m_LightRadius ||
			pObject->m_Pos.z - vMax.z > ((DynamicLight*)pObject)->m_LightRadius ||
			vMin.x - pObject->m_Pos.x > ((DynamicLight*)pObject)->m_LightRadius ||
			vMin.y - pObject->m_Pos.y > ((DynamicLight*)pObject)->m_LightRadius ||
			vMin.z - pObject->m_Pos.z > ((DynamicLight*)pObject)->m_LightRadius ||
			((pObject->m_Flags & FLAG_DONTLIGHTBACKFACING) && dist < 0.01f))
		{
			g_nLightPolysRejected++;
		}
		else
		{
			// Put the polygon in the lit polygon list (once).
			if(!pPoly->m_pLights)
			{
				pPolyLink = (LitPolyLink*)sb_Allocate(&g_LitPolyBank);
				if(pPolyLink)
				{
					pPolyLink->m_pPoly = pPoly;
					pPolyLink->m_pNext = g_LitPolys;
					g_LitPolys = pPolyLink;
				}
			}

			pLightLink = (LightLink*)sb_Allocate(&g_LightLinkBank);
			if(pLightLink)
			{
				pLightLink->m_pLight = pObject;
				pLightLink->m_pNext = pPoly->m_pLights;
				pPoly->m_pLights = pLightLink;
			}
		}

		*pStackPos++ = pNode->m_Sides[1];
		pNode = pNode->m_Sides[0];
	}
}
