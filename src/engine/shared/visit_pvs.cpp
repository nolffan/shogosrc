//------------------------------------------------------------------
//
//	FILE	  : visit_pvs.cpp
//
//	PURPOSE	  : A visit of the potentially visible set (PVS): the
//              objects that a leaf can see, by the object tree of
//              the world.
//
//	NOTE	  : Client.exe 0x464340..0x464b05, server.dll
//              0x1002b55a..0x1002b935. The file name is the survey's;
//              the function names are ours (servermgr.cpp and
//              s_client.cpp use them). Client.exe expands the bit
//              reader and the two split functions; it also expands
//              one level of vis_VisitNode into vis_VisitPVS.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "de_objects.h"
#include "de_world.h"


// The request of a visit (the same declaration as in servermgr.cpp
// and s_client.cpp; to a header at integration). 0x20 bytes.
typedef void (*VisitObjectFn)(LTObject *pObject, void *pUser);
typedef void (*VisitListFn)(DLink *pListHead, LTObject ***pppList, DDWORD *pCount);
typedef int (*VisitFilterFn)(LTObject *pObject);

void		vis_DefaultObjectFn(LTObject *pObject, void *pUser);
void		vis_AddObjects(DLink *pListHead, LTObject ***pppList, DDWORD *pCount);
int			vis_DefaultFilter(LTObject *pObject);

struct VisitPVSRequest
{
	VisitPVSRequest()
	{
		m_pLeaf = DNULL;
		m_pWorldBsp = DNULL;
		m_ObjectCB = vis_DefaultObjectFn;
		m_ObjectCB2 = vis_DefaultObjectFn;
		m_ListCB = vis_AddObjects;
		m_FilterFn = vis_DefaultFilter;
		m_pUser = DNULL;
	}

	Leaf			*m_pLeaf;		// +0x00 the leaf of the viewer
	WorldBsp		*m_pWorldBsp;	// +0x04
	VisitObjectFn	m_ObjectCB;		// +0x08 called for each visible object
	VisitObjectFn	m_ObjectCB2;	// +0x0c called for each visible leaf (with the Leaf*)
	VisitListFn		m_ListCB;		// +0x10 adds the objects of an object tree node
	VisitFilterFn	m_FilterFn;		// +0x14 accepts a portal (the WorldBsp+0x5c entry)
	void			*m_pUser;		// +0x18 given to the callbacks
	D_WORD			m_FrameCode;	// +0x1c an object with this frame code is done
};


// The size of the object list of a visit.
#define MAX_VISIT_OBJECTS	5000


// ---------------------------------------------------------------------------- //
// Globals.
// ---------------------------------------------------------------------------- //

// The first four are in the .bss of this file. The last three are not
// initialized (common symbols): the linker puts them after all the
// .bss (Client 0x48d2b4.., server 0x1004ed3c..).
VisitPVSRequest		*g_pVisitRequest = DNULL;	// Client 0x48cb28, server 0x1004e5a8
static DDWORD		g_VisBitPos;			// Client 0x48cb2c, server 0x1004e5ac
static DBYTE		*g_pVisBits;			// Client 0x48cb30, server 0x1004e5b0
static LTObject		**g_pVisitEnd;			// Client 0x48cb34, server 0x1004e5b4 (the end of the list)

LTObject			**g_pVisCurObject;		// Client 0x48d2b4, server 0x1004ed3c
DDWORD				g_nVisFrontObjects;		// Client 0x48d2b8, server 0x1004ed40
LTObject			**g_pVisFrontObjects;	// Client 0x48d2bc, server 0x1004ed44


// ---------------------------------------------------------------------------- //
// Functions.
// ---------------------------------------------------------------------------- //

// The default callbacks of a VisitPVSRequest. The linker folds them
// into other functions (server 0x1001d6f4, an empty function, and
// 0x10028b14, `return 1`).
void vis_DefaultObjectFn(LTObject *pObject, void *pUser)
{
}

int vis_DefaultFilter(LTObject *pObject)
{
	return 1;
}


// Adds the client objects of a list (the server objects are at the
// start of the list: the walk goes from the end and stops at the first
// server object). Client 0x464340, server 0x1002b55a.
void vis_AddObjects(DLink *pListHead, LTObject ***pppList, DDWORD *pCount)
{
	DLink *pCur;
	LTObject *pObj;

	for (pCur=pListHead->m_pPrev; pCur != pListHead; pCur=pCur->m_pPrev)
	{
		pObj = (LTObject*)pCur->m_pData;
		if (pObj->sd)
			break;

		// RETAIL BUG: the test uses the start of the list, not the
		// next free entry. A list can go past MAX_VISIT_OBJECTS.
		if (*pppList < g_pVisitEnd)
		{
			if (pObj->m_FrameCode != g_pVisitRequest->m_FrameCode)
			{
				(*pppList)[*pCount] = pObj;
				(*pCount)++;
			}
		}
	}
}


// Adds the server objects of a list (from the start of the list, up
// to the first client object). Client 0x4643a0, server 0x1002b5a8.
void vis_AddServerObjects(DLink *pListHead, LTObject ***pppList, DDWORD *pCount)
{
	DLink *pCur;
	LTObject *pObj;

	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pObj = (LTObject*)pCur->m_pData;
		if (!pObj->sd)
			break;

		// RETAIL BUG: the same test as in vis_AddObjects.
		if (*pppList >= g_pVisitEnd)
			break;

		if (pObj->m_FrameCode != g_pVisitRequest->m_FrameCode)
		{
			(*pppList)[*pCount] = pObj;
			(*pCount)++;
		}
	}
}


// Reads the next bit of the visibility data. Server 0x1002b80a.
inline DBYTE vis_ReadBit()
{
	DBYTE bit;

	bit = g_pVisBits[g_VisBitPos >> 3] & (1 << (g_VisBitPos & 7));
	g_VisBitPos++;
	return bit;
}


// The objects of pList that touch the back side of the plane. The new
// list is after the old list if bKeepList is set (the old list is then
// used for the front side). Server 0x1002b830.
inline LTObject** vis_SplitBack(DPlane *pPlane, LTObject **pList, DDWORD count, DDWORD *pOutCount, DDWORD bKeepList)
{
	LTObject **pOut, *pObj;

	pOut = pList;
	if (bKeepList)
		pOut = &pList[count];

	*pOutCount = 0;
	if (&pOut[count] < g_pVisitEnd)
	{
		while (count--)
		{
			pObj = *pList;
			if (pObj->m_FrameCode != g_pVisitRequest->m_FrameCode)
			{
				if (VEC_DOT(pObj->m_Pos, pPlane->m_Normal) - pPlane->m_Dist < pObj->m_Radius)
				{
					pOut[*pOutCount] = pObj;
					(*pOutCount)++;
				}
			}

			pList++;
		}
	}

	return pOut;
}


// The objects of pList that touch the front side of the plane, in
// place. Server 0x1002b8b2.
inline LTObject** vis_SplitFront(DPlane *pPlane, LTObject **pList, DDWORD count, DDWORD *pOutCount)
{
	LTObject **pOut, *pObj;

	pOut = pList;
	*pOutCount = 0;
	if (&pList[count] >= g_pVisitEnd)
		return pOut;

	while (count--)
	{
		pObj = *pList;
		if (pObj->m_FrameCode != g_pVisitRequest->m_FrameCode)
		{
			if (VEC_DOT(pObj->m_Pos, pPlane->m_Normal) - pPlane->m_Dist > -pObj->m_Radius)
			{
				pOut[*pOutCount] = pObj;
				(*pOutCount)++;
			}
		}

		pList++;
	}

	return pOut;
}


// Visits an object tree node and the nodes under it. pList has the
// objects of the nodes above that can touch this node. Client 0x464820,
// server 0x1002b6df.
inline void vis_VisitNode(ObjectTreeNode *pNode, LTObject **pList, DDWORD count)
{
	Leaf *pLeaf;
	DDWORD bBack;

	for (;;)
	{
		g_pVisitRequest->m_ListCB(&pNode->m_Objects, &pList, &count);

		// A visible leaf: visit its objects.
		if (pNode->m_pNode->m_pLeaf && vis_ReadBit())
		{
			pLeaf = pNode->m_pNode->m_pLeaf;
			g_pVisitRequest->m_ObjectCB2((LTObject*)pLeaf, g_pVisitRequest->m_pUser);

			for (g_pVisCurObject=pList; count--; g_pVisCurObject++)
			{
				if ((*g_pVisCurObject)->m_FrameCode != g_pVisitRequest->m_FrameCode)
				{
					(*g_pVisCurObject)->m_FrameCode = g_pVisitRequest->m_FrameCode;
					g_pVisitRequest->m_ObjectCB(*g_pVisCurObject, g_pVisitRequest->m_pUser);
				}
			}

			count = 0;
		}

		bBack = pNode->m_Sides[1]->m_pNode->m_Flags & NF_UNKNOWN8;

		if ((pNode->m_Sides[0]->m_pNode->m_Flags & NF_UNKNOWN8) && vis_ReadBit())
		{
			g_pVisFrontObjects = vis_SplitBack(pNode->m_pNode->m_pPlane, pList, count, &g_nVisFrontObjects, bBack);
			if (bBack)
			{
				vis_VisitNode(pNode->m_Sides[0], g_pVisFrontObjects, g_nVisFrontObjects);
			}
			else
			{
				pList = g_pVisFrontObjects;
				count = g_nVisFrontObjects;
				pNode = pNode->m_Sides[0];
				continue;
			}
		}

		if (bBack && vis_ReadBit())
		{
			pList = vis_SplitFront(pNode->m_pNode->m_pPlane, pList, count, &count);
			pNode = pNode->m_Sides[1];
			continue;
		}

		break;
	}
}


// Visits the objects that the leaf of the request can see. Without a
// leaf (or without visibility data), it visits all the objects.
// Client 0x464400, server 0x1002b5f8.
void vis_VisitPVS(VisitPVSRequest *pRequest)
{
	LTObject *objectList[MAX_VISIT_OBJECTS];
	LTObject **pList;
	LeafList *pLeafList;
	DDWORD i;
	int count, j;

	g_pVisitEnd = &objectList[MAX_VISIT_OBJECTS];
	g_pVisitRequest = pRequest;

	if (pRequest->m_pLeaf && pRequest->m_pLeaf->m_nLeafLists > 0)
	{
		for (i=0; i < pRequest->m_pLeaf->m_nLeafLists; i++)
		{
			pLeafList = &pRequest->m_pLeaf->m_LeafLists[i];

			// The first list is the leaf's own. The other lists are
			// behind a portal: the portal must be open.
			if (i != 0)
			{
				DBYTE *pPortal = (DBYTE*)pRequest->m_pWorldBsp->m_Unknown_0x5c + pLeafList->m_Unknown_0x0 * 0x24;

				if (!(pPortal[6] & 1))
					continue;

				if (!pRequest->m_FilterFn((LTObject*)pPortal))
					continue;
			}

			g_pVisBits = pLeafList->m_pData;
			g_VisBitPos = 0;
			vis_VisitNode(pRequest->m_pWorldBsp->m_ObjRootNode, objectList, 0);
		}
	}
	else
	{
		for (i=0; i < pRequest->m_pWorldBsp->m_nObjNodes; i++)
		{
			pList = objectList;
			count = 0;
			pRequest->m_ListCB(&pRequest->m_pWorldBsp->m_ObjNodes[i].m_Objects, &pList, (DDWORD*)&count);

			for (j=0; j < count; j++)
				pRequest->m_ObjectCB(pList[j], pRequest->m_pUser);
		}
	}
}
