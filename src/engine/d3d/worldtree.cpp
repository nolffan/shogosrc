// worldtree.cpp -- the world tree walk with callbacks.
//
// d3d.ren 0x10032fa0 .. 0x100338c0: 5 functions, 2336 bytes.
//
// The walk over the object tree of the world (WorldBsp::m_ObjRootNode).
// The leaf lists of the viewer's leaf (the PVS) give one bit for each
// node in the order of the walk. The walk gives each visible leaf and
// each visible object to the callbacks of a FindObjInfo.
//
// Evidence: These come after the initializer and the COMDAT members of
// tagnodes.cpp: a new object. .bss 0x10047fe0 .. 0x10047fec (globals set
// to zero) and 0x100485b4 .. 0x100485bc (common symbols: they come after
// the .bss of all the objects).
//
// FLAGS: This file needs /Qip (and /O1, the default). With /Qip the
// compiler expands the __inline walk (wt_RecurseTree) one time in
// wt_FindObjectsInVisibleArea, and it does not expand the walk in its
// own copy ("not inlined due to direct recursion"). Without /Qip, the
// copy of the walk expands itself one time (1728 bytes, not 912). With
// /Qip, the globals of the walk must not be static: with static globals
// /Qip gives different code (928 bytes, 25 differences in the walk).
//
// Related source: PH: FindObjectsInVisibleArea / world tree code (names
// only)
//
// Functions (retail address, size, name):
//   0x10032fa0    16  Unknown58 (empty; the default callbacks of
//                     FindObjInfo; RenderStruct 0x58 also points to it)
//   0x10032fb0   112  wt_AddNodeObjects (the default object list callback)
//   0x10033020    16  wt_ReturnTrue (the default portal filter)
//   0x10033030  1280  wt_FindObjectsInVisibleArea
//   0x10033530   912  wt_RecurseTree (__inline: the walk expands it one
//                     time, this is the copy that is not expanded)


// Includes...

#include <windows.h>


// Defined in other files (to headers at integration)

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

// The engine's object (de_objects.h), as this file reads it.
struct LTObject
{
	BYTE		m_Pad00[0x38];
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
struct LeafList
{
	WORD		m_iPortal;			// +0x00
	WORD		m_nBytes;			// +0x02
	BYTE		*m_pData;			// +0x04 one bit for each node of the walk
};

struct Leaf
{
	BYTE		m_Pad00[0x10];
	LeafList	*m_LeafLists;		// +0x10
	BYTE		m_Pad14[0x2c - 0x14];
	WORD		m_nLeafLists;		// +0x2c
	WORD		m_Pad2E;
};

struct Node
{
	DWORD		m_Flags;			// +0x00
	void		*m_pPoly;			// +0x04
	DPlane		*m_pPlane;			// +0x08
	WORD		m_PlaneType;		// +0x0c
	WORD		m_Pad0E;
	Leaf		*m_pLeaf;			// +0x10
};

#define NF_UNKNOWN8		8

struct ObjectTreeNode
{
	DLink			m_Objects;		// +0x00
	Node			*m_pNode;		// +0x0c
	ObjectTreeNode	*m_Sides[2];	// +0x10
};

// The portals of the world (0x24 bytes) (?).
struct WorldPortal
{
	char		*m_pName;			// +0x00
	WORD		m_Unknown04;		// +0x04
#ifdef BLOOD2
	WORD		m_Flags;			// +0x06 (bit 1: open (?))
	BYTE		m_Pad08[0x24 - 0x08];
#else
	BYTE		m_Flags;			// +0x06 (bit 1: open (?))
	BYTE		m_Pad07[0x24 - 0x07];
#endif
};

struct WorldBsp
{
	BYTE			m_Pad00[0x18];
	ObjectTreeNode	*m_ObjNodes;	// +0x18
	DWORD			m_nObjNodes;	// +0x1c
	BYTE			m_Pad20[0x48 - 0x20];
	ObjectTreeNode	*m_ObjRootNode;	// +0x48
	BYTE			m_Pad4C[0x5c - 0x4c];
	WorldPortal		*m_Portals;		// +0x5c
};

#include "worldtree.h"



// Defines...

#define MAX_VISIBLE_OBJECTS		5000


// Globals... (.bss is in the reverse order of definition)
//
// These are not static: see FLAGS above.

BYTE				*g_pVisBits = NULL;		// 0x10047fec
DWORD				g_iVisBit = 0;			// 0x10047fe8
FindObjInfo			*g_pFindInfo = NULL;		// 0x10047fe4
LTObject			**g_pObjListEnd = NULL;	// 0x10047fe0

LTObject			**g_pNewObjList;	// 0x100485b4
LTObject			**g_pCurObj;		// 0x100485b8
int					g_nNewObjects;		// 0x100485bc


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	Unknown58   [0x10032fa0]
//
//	PURPOSE:	Does nothing. The linker folds all the empty functions
//				into this one (the FindObjInfo default callbacks and
//				RenderStruct 0x58).
// ----------------------------------------------------------------------- //

void Unknown58()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_DefaultObjectFn, wt_DefaultLeafFn   [0x10032fa0 (ICF)]
//
//	PURPOSE:	The default callbacks of FindObjInfo. They do nothing; the
//				linker folds them into Unknown58. Evidence: the FindObjInfo
//				constructor in tagnodes.cpp (0x10032900) stores 0x10032fa0
//				as two immediates, not one register.
// ----------------------------------------------------------------------- //

void wt_DefaultObjectFn(LTObject *pObject, void *pUser)
{
}

void wt_DefaultLeafFn(Leaf *pLeaf, void *pUser)
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_AddNodeObjects   [0x10032fb0]
//
//	PURPOSE:	Adds the objects of a node to the object list.
//
// RETAIL BUG: The test against the end of the list uses only the start
// of the list (*pppList), not the next free entry. A node with many
// objects can write past the end of the list.
// ----------------------------------------------------------------------- //

void wt_AddNodeObjects(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects)
{
	DLink *pCur;
	LTObject *pObject;

	for (pCur=pNode->m_Objects.m_pPrev; pCur != &pNode->m_Objects; pCur=pCur->m_pPrev)
	{
		pObject = (LTObject*)pCur->m_pData;
		if (pObject->sd)
			return;

#ifdef LITHTECH_MODERN
		if (*pppList + *pnObjects < g_pObjListEnd && pObject->m_FrameCode != g_pFindInfo->m_FrameCode)
#else
		if (*pppList < g_pObjListEnd && pObject->m_FrameCode != g_pFindInfo->m_FrameCode)
#endif
		{
			(*pppList)[(*pnObjects)++] = pObject;
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_ReturnTrue   [0x10033020]
// ----------------------------------------------------------------------- //

BOOL wt_ReturnTrue(WorldPortal *pPortal)
{
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_NextVisBit
//
//	PURPOSE:	Gets the next bit of the PVS.
// ----------------------------------------------------------------------- //

static __inline BYTE wt_NextVisBit()
{
	BYTE bit;

	bit = (BYTE)(g_pVisBits[g_iVisBit >> 3] & (1 << (g_iVisBit & 7)));
	g_iVisBit++;
	return(bit);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_FilterBackObjects
//
//	PURPOSE:	Copies the objects of pCur that touch the back side of
//				pPlane to pNewList. nNewObjects gets their number. It
//				returns pNewList. It does nothing if the list can go
//				past the end of the object list.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
static __inline LTObject** wt_FilterBackObjects(DPlane *pPlane, LTObject **pCur, int i, int &nNewObjects)
{
	LTObject **pNewList = pCur;

	nNewObjects = 0;
	if (&pNewList[i] >= g_pObjListEnd)
		return(pNewList);

	while (i--)
	{
		if ((*pCur)->m_FrameCode != g_pFindInfo->m_FrameCode)
		{
			if (pPlane->m_Normal.x*(*pCur)->m_Pos.x + pPlane->m_Normal.y*(*pCur)->m_Pos.y + pPlane->m_Normal.z*(*pCur)->m_Pos.z - pPlane->m_Dist > -(*pCur)->m_Radius)
				pNewList[nNewObjects++] = *pCur;
		}

		pCur++;
	}

	return(pNewList);
}
#else
static __inline LTObject** wt_FilterBackObjects(DPlane *pPlane, LTObject **pCur, int i, LTObject **pNewList, int &nNewObjects)
{
	if (&pNewList[i] >= g_pObjListEnd)
	{
		nNewObjects = 0;
		return(pNewList);
	}

	nNewObjects = 0;
	while (i--)
	{
		if ((*pCur)->m_FrameCode != g_pFindInfo->m_FrameCode)
		{
			if (pPlane->m_Normal.x*(*pCur)->m_Pos.x + pPlane->m_Normal.y*(*pCur)->m_Pos.y + pPlane->m_Normal.z*(*pCur)->m_Pos.z - pPlane->m_Dist > -(*pCur)->m_Radius)
				pNewList[nNewObjects++] = *pCur;
		}

		pCur++;
	}

	return(pNewList);
}
#endif // BLOOD2

#ifdef BLOOD2

// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_FilterFrontObjects
//
//	PURPOSE:	The same for the front side. The new list goes after the
//				objects if the back side is visible too, else in place.
// ----------------------------------------------------------------------- //

static __inline LTObject** wt_FilterFrontObjects(DPlane *pPlane, LTObject **pCur, int i, DWORD bBack, int &nNewObjects)
{
	LTObject **pNewList = pCur;
	if (bBack)
		pNewList = &pCur[i];

	nNewObjects = 0;
	if (&pNewList[i] >= g_pObjListEnd)
		return(pNewList);

	while (i--)
	{
		if ((*pCur)->m_FrameCode != g_pFindInfo->m_FrameCode)
		{
			if (pPlane->m_Normal.x*(*pCur)->m_Pos.x + pPlane->m_Normal.y*(*pCur)->m_Pos.y + pPlane->m_Normal.z*(*pCur)->m_Pos.z - pPlane->m_Dist < (*pCur)->m_Radius)
				pNewList[nNewObjects++] = *pCur;
		}

		pCur++;
	}

	return(pNewList);
}

#endif

// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_RecurseTree   [0x10033530]
//
//	PURPOSE:	Walks a node of the object tree. pList has the objects
//				that can be in the node. The front side goes to a new
//				list after the objects (if the back side is visible
//				too) or in place.
//
//	Blood II: identical (the forms under BLOOD2). The note below is for Shogo.
//	NEAR: 912, the same size. Retail copies the new list pointer to a
//		register on each path before it stores it (g_pNewObjList and
//		pList), and keeps the plane pointer of the back side in esi
//		(ours puts it in a stack slot). Tried: the list helpers for the
//		two sides, four shapes of the bounds test, pNewList and pCur in
//		other orders, g_pNewObjList set in each path.
// ----------------------------------------------------------------------- //

static __inline void wt_RecurseTree(ObjectTreeNode *pNode, LTObject **pList, int nObjects)
{
	DWORD bBack;
	DPlane *pPlane;
	LTObject **pCur, **pNewList;
	int i;

	while (1)
	{
		g_pFindInfo->m_ObjListCB(pNode, &pList, &nObjects);

		if (pNode->m_pNode->m_pLeaf)
		{
			if (wt_NextVisBit())
			{
				g_pFindInfo->m_LeafCB(pNode->m_pNode->m_pLeaf, g_pFindInfo->m_pUser);

				g_pCurObj = pList;
				while (nObjects--)
				{
					if ((*g_pCurObj)->m_FrameCode != g_pFindInfo->m_FrameCode)
					{
						(*g_pCurObj)->m_FrameCode = g_pFindInfo->m_FrameCode;
						g_pFindInfo->m_ObjectCB(*g_pCurObj, g_pFindInfo->m_pUser);
					}

					g_pCurObj++;
				}

				nObjects = 0;
			}
		}

		bBack = pNode->m_Sides[1]->m_pNode->m_Flags & NF_UNKNOWN8;

		if (pNode->m_Sides[0]->m_pNode->m_Flags & NF_UNKNOWN8)
		{
			if (wt_NextVisBit())
			{
				pPlane = pNode->m_pNode->m_pPlane;
#ifdef BLOOD2
				g_pNewObjList = wt_FilterFrontObjects(pPlane, pList, nObjects, bBack, g_nNewObjects);
#else
				pCur = pList;
				pNewList = pList;
				i = nObjects;
				if (bBack)
					pNewList = &pCur[nObjects];

				g_nNewObjects = 0;
				if (&pNewList[i] < g_pObjListEnd)
				{
					while (i--)
					{
						if ((*pCur)->m_FrameCode != g_pFindInfo->m_FrameCode)
						{
							if (pPlane->m_Normal.x*(*pCur)->m_Pos.x + pPlane->m_Normal.y*(*pCur)->m_Pos.y + pPlane->m_Normal.z*(*pCur)->m_Pos.z - pPlane->m_Dist < (*pCur)->m_Radius)
								pNewList[g_nNewObjects++] = *pCur;
						}

						pCur++;
					}
				}

				g_pNewObjList = pNewList;
#endif
				if (bBack)
				{
					wt_RecurseTree(pNode->m_Sides[0], g_pNewObjList, g_nNewObjects);
				}
				else
				{
#ifdef BLOOD2
					pList = g_pNewObjList;
#endif
					nObjects = g_nNewObjects;
#ifndef BLOOD2
					pList = g_pNewObjList;
#endif
					pNode = pNode->m_Sides[0];
					continue;
				}
			}
		}

		if (bBack)
		{
			if (wt_NextVisBit())
			{
				pPlane = pNode->m_pNode->m_pPlane;
#ifdef BLOOD2
				pList = wt_FilterBackObjects(pPlane, pList, nObjects, nObjects);
#else
				pList = wt_FilterBackObjects(pPlane, pList, nObjects, pList, nObjects);
#endif
				pNode = pNode->m_Sides[1];
				continue;
			}
		}

		return;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_FindObjectsInVisibleArea   [0x10033030]
//
//	PURPOSE:	Walks the object tree of the world. It uses the PVS of
//				the viewer's leaf if there is one.
//
//	Blood II: identical (the forms under BLOOD2). The note below is for Shogo.
//	NEAR: 1312 vs 1280. The walk is the same as wt_RecurseTree (the same
//		near). In the portal test, ours keeps i*8 in a register for the
//		two uses of pLeafList[i] (retail uses [edi+ebx*8] two times), and
//		this changes the registers of the test. Tried: i > 0, if (i),
//		one test with ||, the portal by index, an index variable.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
void wt_FindObjectsInVisibleArea(FindObjInfo *pInfo)
{
	LTObject *objectList[MAX_VISIBLE_OBJECTS];
	int nObjects;
	LTObject **pList;
	DWORD i;
	int j;
	LeafList *pLeafList;
	WorldPortal *pPortal;

	g_pObjListEnd = &objectList[MAX_VISIBLE_OBJECTS];
	g_pFindInfo = pInfo;

	if (pInfo->m_pViewLeaf && pInfo->m_pViewLeaf->m_nLeafLists > 0)
	{
		for (i=0; i < pInfo->m_pViewLeaf->m_nLeafLists; i++)
		{
			pLeafList = &pInfo->m_pViewLeaf->m_LeafLists[i];
			if (i != 0)
			{
				pPortal = &pInfo->m_pWorld->m_Portals[pLeafList->m_iPortal];
				if (!(pPortal->m_Flags & 1))
					continue;

				if (!pInfo->m_PortalFilterCB(pPortal))
					continue;
			}

			g_pVisBits = pLeafList->m_pData;
			g_iVisBit = 0;
			wt_RecurseTree(pInfo->m_pWorld->m_ObjRootNode, objectList, 0);
		}
	}
	else
	{
		for (i=0; i < pInfo->m_pWorld->m_nObjNodes; i++)
		{
			pList = objectList;
			nObjects = 0;
			pInfo->m_ObjListCB(&pInfo->m_pWorld->m_ObjNodes[i], &pList, &nObjects);

			for (j=0; j < nObjects; j++)
				pInfo->m_ObjectCB(pList[j], pInfo->m_pUser);
		}
	}
}
#else
void wt_FindObjectsInVisibleArea(FindObjInfo *pInfo)
{
	LTObject *objectList[MAX_VISIBLE_OBJECTS];
	int nObjects;
	LTObject **pList;
	DWORD i;
	int j;
	LeafList *pLeafList;
	WorldPortal *pPortal;

	g_pObjListEnd = &objectList[MAX_VISIBLE_OBJECTS];
	g_pFindInfo = pInfo;

	if (pInfo->m_pViewLeaf && pInfo->m_pViewLeaf->m_nLeafLists > 0)
	{
		for (i=0; i < pInfo->m_pViewLeaf->m_nLeafLists; i++)
		{
			pLeafList = pInfo->m_pViewLeaf->m_LeafLists;

			if (i != 0)
			{
				pPortal = &pInfo->m_pWorld->m_Portals[pLeafList[i].m_iPortal];
				if (!(pPortal->m_Flags & 1))
					continue;

				if (!pInfo->m_PortalFilterCB(pPortal))
					continue;
			}

			g_iVisBit = 0;
			g_pVisBits = pLeafList[i].m_pData;
			wt_RecurseTree(pInfo->m_pWorld->m_ObjRootNode, objectList, 0);
		}
	}
	else
	{
		for (i=0; i < pInfo->m_pWorld->m_nObjNodes; i++)
		{
			nObjects = 0;
			pList = objectList;
			pInfo->m_ObjListCB(&pInfo->m_pWorld->m_ObjNodes[i], &pList, &nObjects);

			for (j=0; j < nObjects; j++)
				pInfo->m_ObjectCB(pList[j], pInfo->m_pUser);
		}
	}
}
#endif // BLOOD2
