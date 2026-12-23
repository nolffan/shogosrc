// drawlight.cpp -- light objects.
//
// d3d.ren 0x1001ac60 .. 0x1001b120: 1 function, 1216 bytes.
//
// Light objects: d3d_ProcessLight (the object module table, type 4).
// It puts a dynamic light in the light list for the models, and it walks
// the world BSP to find the polygons that the light touches.
//
// Evidence: The module table entry. The float pool is 0x1004bc70 ..
// 0x1004bc7f (0, 100000, -100000, 0.01). The next pool (0x1004bc80)
// holds the constants of 0x1001b120 and of 0x1001b430 (the line system
// draw), so 0x1001b120 .. 0x1001b2b0 is in drawlinesystem.cpp, not here
// (SPLIT.md gave 0x1001ac60 .. 0x1001b2b0 to this file).
//
// Related source: PH drawlight.cpp
//
// Functions (retail address, size, name):
//   0x1001ac60  1216  d3d_ProcessLight (module table type 4)

//
// Compiler flags: /Ot (per-file flags in d3d.dsp). The status of
// each function is in its ROUTINE comment (NEAR), or it is identical.

// Includes...

#include "d3d_state.h"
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

extern long			g_CV_DynamicLight;			// 0x10041164 (common_stuff.cpp)


// Defines...

#define MAX_DYNAMIC_LIGHTS		40
#define LIGHT_NODESTACK_SIZE	1000


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProcessLight   [0x1001ac60]
//
//	PURPOSE:	Adds a visible light to the dynamic light list (for the
//				models), and finds the world polygons that it lights.
//
//	Blood II: identical (the form under BLOOD2). The note is for Shogo.
//	NEAR:		1216 bytes, the same size. The retail stack frame is 8 bytes
//				larger (0x100c, here 0x1004): the inline sb_Allocate has a
//				second temporary, and pPoly is on the stack. Retail reads
//				pObject from the stack each time; here it is in ebp. Thus
//				the registers of the box loop are different. The counter
//				address: retail "lea ebx,[esp+8]", here "mov ebx,esp; add".
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
void d3d_ProcessLight(LTObject *pObject)
{
	CountAdder cntAdd(g_pSceneDesc->m_pLightTicks);
	DVector vMax, vMin;
	Node *nodeStack[LIGHT_NODESTACK_SIZE];
	Node **pStackPos;
	Node *pNode;
	WorldPoly *pPoly;
	DPlane *pPlane;
	DVector *pVec;
	SPolyVertex *pVert;
	LitPolyLink *pPolyLink;
	LightLink *pLightLink;
	float radius, x, y, z;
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
		while(pNode->m_Flags & (NF_IN|NF_OUT))
		{
			if(pStackPos == nodeStack)
				return;

			pNode = *(--pStackPos);
		}

		pPlane = pNode->m_pPlane;
		dist = pPlane->m_Normal.x*pObject->m_Pos.x + pPlane->m_Normal.y*pObject->m_Pos.y + pPlane->m_Normal.z*pObject->m_Pos.z - pPlane->m_Dist;
		radius = ((DynamicLight*)pObject)->m_LightRadius;
		x = pObject->m_Pos.x;
		y = pObject->m_Pos.y;
		z = pObject->m_Pos.z;

		if(dist < -((DynamicLight*)pObject)->m_LightRadius)
		{
			pNode = pNode->m_Sides[0];
			continue;
		}

		if(dist > radius)
		{
			pNode = pNode->m_Sides[1];
			continue;
		}

		// The light touches the node's plane: test the box of the polygon.
		pPoly = pNode->m_pPoly;
		vMin.z = vMin.y = vMin.x = 100000.0f;
		vMax.z = vMax.y = vMax.x = -100000.0f;

		pVert = pPoly->m_Vertices;
		nVerts = pPoly->m_nVertices;
		while(nVerts--)
		{

			if(pVert->m_Vertex->m_Vec.x < vMin.x) vMin.x = pVert->m_Vertex->m_Vec.x;
			if(pVert->m_Vertex->m_Vec.y < vMin.y) vMin.y = pVert->m_Vertex->m_Vec.y;
			if(pVert->m_Vertex->m_Vec.z < vMin.z) vMin.z = pVert->m_Vertex->m_Vec.z;
			if(pVert->m_Vertex->m_Vec.x > vMax.x) vMax.x = pVert->m_Vertex->m_Vec.x;
			if(pVert->m_Vertex->m_Vec.y > vMax.y) vMax.y = pVert->m_Vertex->m_Vec.y;
			if(pVert->m_Vertex->m_Vec.z > vMax.z) vMax.z = pVert->m_Vertex->m_Vec.z;

			pVert++;
		}

		if(x - vMax.x > radius || y - vMax.y > radius || z - vMax.z > radius ||
			vMin.x - x > radius || vMin.y - y > radius || vMin.z - z > radius ||
			((pObject->m_Flags & FLAG_DONTLIGHTBACKFACING) && dist < 0.01f))
		{
			g_nLightPolysRejected++;
		}
		else
		{
			// Put the polygon in the lit polygon list (once).
			if(!pPoly->m_pLights)
			{
				if(pPolyLink = (LitPolyLink*)sb_Allocate(&g_LitPolyBank))
				{
					pPolyLink->m_pPoly = pPoly;
					pPolyLink->m_pNext = g_LitPolys;
					g_LitPolys = pPolyLink;
				}
			}

			if(pLightLink = (LightLink*)sb_Allocate(&g_LightLinkBank))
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
#else
void d3d_ProcessLight(LTObject *pObject)
{
	CountAdder cntAdd(g_pSceneDesc->m_pLightTicks);
	DVector vMax, vMin;
	Node *nodeStack[LIGHT_NODESTACK_SIZE];
	Node **pStackPos;
	Node *pNode;
	WorldPoly *pPoly;
	DPlane *pPlane;
	DVector *pVec;
	SPolyVertex *pVert;
	LitPolyLink *pPolyLink;
	LightLink *pLightLink;
	float radius, x, y, z;
	float dist;
	DWORD nVerts;

	if(!g_CV_DynamicLight)
		return;

	if(pObject->m_Flags & FLAG_FOGLIGHT)
		return;

	if(!(pObject->m_Flags & FLAG_ONLYLIGHTWORLD) && g_nDynamicLights < MAX_DYNAMIC_LIGHTS)
	{
		g_DynamicLights[g_nDynamicLights++] = pObject;
	}

	pStackPos = nodeStack;
	pNode = g_pWorldBsp->m_RootNode;
	for(;;)
	{
		while(pNode->m_Flags & (NF_IN|NF_OUT))
		{
			if(pStackPos == nodeStack)
				return;

			pNode = *(--pStackPos);
		}

		pPlane = pNode->m_pPlane;
		dist = pPlane->m_Normal.x*pObject->m_Pos.x + pPlane->m_Normal.y*pObject->m_Pos.y + pPlane->m_Normal.z*pObject->m_Pos.z - pPlane->m_Dist;
		radius = ((DynamicLight*)pObject)->m_LightRadius;
		x = pObject->m_Pos.x;
		y = pObject->m_Pos.y;
		z = pObject->m_Pos.z;

		if(dist < -((DynamicLight*)pObject)->m_LightRadius)
		{
			pNode = pNode->m_Sides[0];
			continue;
		}

		if(dist > radius)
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
			pVec = &pVert->m_Vertex->m_Vec;

			if(vMin.x > pVec->x) vMin.x = pVec->x;
			if(vMin.y > pVec->y) vMin.y = pVec->y;
			if(vMin.z > pVec->z) vMin.z = pVec->z;
			if(pVec->x > vMax.x) vMax.x = pVec->x;
			if(pVec->y > vMax.y) vMax.y = pVec->y;
			if(pVec->z > vMax.z) vMax.z = pVec->z;

			pVert++;
		}

		if(x - vMax.x <= radius && y - vMax.y <= radius && z - vMax.z <= radius &&
			vMin.x - x <= radius && vMin.y - y <= radius && vMin.z - z <= radius &&
			!((pObject->m_Flags & FLAG_DONTLIGHTBACKFACING) && dist < 0.01f))
		{
			// Put the polygon in the lit polygon list (once).
			if(!pPoly->m_pLights)
			{
				if(pPolyLink = (LitPolyLink*)sb_Allocate(&g_LitPolyBank))
				{
					pPolyLink->m_pPoly = pPoly;
					pPolyLink->m_pNext = g_LitPolys;
					g_LitPolys = pPolyLink;
				}
			}

			if(pLightLink = (LightLink*)sb_Allocate(&g_LightLinkBank))
			{
				pLightLink->m_pLight = pObject;
				pLightLink->m_pNext = pPoly->m_pLights;
				pPoly->m_pLights = pLightLink;
			}
		}
		else
		{
			g_nLightPolysRejected++;
		}

		*pStackPos++ = pNode->m_Sides[1];
		pNode = pNode->m_Sides[0];
	}
}
#endif // BLOOD2
