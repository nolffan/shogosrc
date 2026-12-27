// worldtree.cpp -- the world tree walk with callbacks.
//
// soft.ren 0x10027b90 .. 0x100284b0: 5 functions, 2336 bytes.
//
// The default callbacks (0x10027b90, the empty function 0x10027c00,
// 0x10027c10), the walk 0x10027c20 (a 20044-byte stack frame, _chkstk)
// and the recursion 0x10028120.
//
// Evidence: The function sizes are those of d3d.ren worldtree.cpp (112,
// 16, 16, 1280, 912). A new pool at .data1 0x10064680. .bss 0x10060f90 .. 0x10060f9f (statics) and 0x10061564 .. 0x1006156f (common symbols). The source is that of d3d.ren worldtree.cpp.
//
// Related source: d3d.ren worldtree.cpp; PH worldtree.cpp
//
// Functions (retail address, size, name):
//   0x10027b90   112  wt_AddNodeObjects
//   0x10027c00    16  soft_DoNothing (empty; ICF: RenderStruct 0x94, 0xc0)
//   0x10027c10    16  wt_ReturnTrue (also RenderStruct 0x68)
//   0x10027c20  1280  wt_FindObjectsInVisibleArea
//   0x10028120   912  wt_RecurseTree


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
	WORD		m_Flags;			// +0x06 (bit 1: open (?))
	BYTE		m_Pad08[0x24 - 0x08];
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

typedef void	(*WTObjectFn)(LTObject *pObject, void *pUser);
typedef void	(*WTLeafFn)(Leaf *pLeaf, void *pUser);
typedef void	(*WTObjListFn)(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects);
typedef BOOL	(*WTPortalFn)(WorldPortal *pPortal);

void	soft_DoNothing();
void	wt_DefaultObjectFn(LTObject *pObject, void *pUser);
void	wt_DefaultLeafFn(Leaf *pLeaf, void *pUser);
void	wt_AddNodeObjects(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects);
BOOL	wt_ReturnTrue(WorldPortal *pPortal);
void wt_RecurseTree(ObjectTreeNode *pNode, LTObject **pList, int nObjects);

// What the walk calls back (0x20 bytes). tagnodes.cpp makes them.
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

	Leaf		*m_pViewLeaf;		// +0x00 NULL: no PVS (the walk gives all the nodes)
	WorldBsp	*m_pWorld;			// +0x04
	WTObjectFn	m_ObjectCB;			// +0x08
	WTLeafFn	m_LeafCB;			// +0x0c
	WTObjListFn	m_ObjListCB;		// +0x10
	WTPortalFn	m_PortalFilterCB;	// +0x14
	void		*m_pUser;			// +0x18
	WORD		m_FrameCode;		// +0x1c
};


// Defines...

#define MAX_VISIBLE_OBJECTS		5000


// Globals... (.bss is in the reverse order of definition)

static BYTE			*g_pVisBits;		// 0x10060f9c
static DWORD		g_iVisBit;			// 0x10060f98
FindObjInfo			*g_pFindInfo;		// 0x10060f94 (soft_display.cpp uses it)
#ifdef LITHTECH_MODERN
LTObject		**g_pObjListEnd;			// soft_display.cpp uses it too
#else
static LTObject		**g_pObjListEnd;	// 0x10060f90
#endif

LTObject			**g_pNewObjList;	// 0x10061564
LTObject			**g_pCurObj;		// 0x10061568
int					g_nNewObjects;		// 0x1006156c


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_AddNodeObjects   [0x10027b90]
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
//	ROUTINE:	soft_DoNothing   [0x10027c00]
//
//	PURPOSE:	Does nothing. The linker folds the empty functions into
//				this one (the FindObjInfo default callbacks, RenderStruct
//				0x94 and 0xc0, soft_FreeOptimizedSurface). In soft.ren it
//				comes after wt_AddNodeObjects (in d3d.ren before it).
// ----------------------------------------------------------------------- //

void soft_DoNothing()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_DefaultObjectFn, wt_DefaultLeafFn   [0x10027c00 (ICF)]
//
//	PURPOSE:	The default callbacks of FindObjInfo. They do nothing; the
//				linker folds them into soft_DoNothing. In d3d.ren the FindObjInfo constructor
//				stores the address as two immediates.
// ----------------------------------------------------------------------- //

void wt_DefaultObjectFn(LTObject *pObject, void *pUser)
{
}

void wt_DefaultLeafFn(Leaf *pLeaf, void *pUser)
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_FreeOptimizedSurface   [0x10027c00 (ICF)]
//
//	PURPOSE:	soft_DeleteSurface calls it. It does nothing (soft.ren
//				does not optimize surfaces). Its file is not known: it
//				is here for the link.
// ----------------------------------------------------------------------- //

void soft_FreeOptimizedSurface(struct SoftSurface *pSurface)
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SetGamma   [0x10027c00 (ICF)]
//
//	PURPOSE:	ReadConsoleVariables (common_stuff.cpp) calls it. It does
//				nothing (d3d.ren sets the gamma of the screen here). Its
//				file is not known: it is here for the link.
// ----------------------------------------------------------------------- //

void soft_SetGamma()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_ReturnTrue   [0x10027c10]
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
//	ROUTINE:	wt_RecurseTree   [0x10028120]
//
//	PURPOSE:	Walks a node of the object tree. pList has the objects
//				that can be in the node.
// ----------------------------------------------------------------------- //

static __inline void wt_RecurseNode(ObjectTreeNode *pNode, LTObject **pList, int nObjects)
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
				pCur = pList;

				pNewList = bBack ? &pList[nObjects] : pList;

				g_nNewObjects = 0;
				if (&pNewList[nObjects] < g_pObjListEnd)
				{
					i = nObjects;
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
				if (bBack)
				{
					wt_RecurseTree(pNode->m_Sides[0], g_pNewObjList, g_nNewObjects);
				}
				else
				{
					nObjects = g_nNewObjects;
					pList = g_pNewObjList;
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
				pCur = pList;

				i = nObjects;
				nObjects = 0;
				if (&pList[i] < g_pObjListEnd)
				{
					while (i--)
					{
						if ((*pCur)->m_FrameCode != g_pFindInfo->m_FrameCode)
						{
							if (pPlane->m_Normal.x*(*pCur)->m_Pos.x + pPlane->m_Normal.y*(*pCur)->m_Pos.y + pPlane->m_Normal.z*(*pCur)->m_Pos.z - pPlane->m_Dist > -(*pCur)->m_Radius)
								pList[nObjects++] = *pCur;
						}

						pCur++;
					}
				}

				pNode = pNode->m_Sides[1];
				continue;
			}
		}

		return;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_FindObjectsInVisibleArea   [0x10027c20]
//
//	NEAR: ours 1232 bytes, retail 1280 (d3d.ren: ours 1312). The loop
//		without a PVS is the same. The inline copy of wt_RecurseTree
//		differs: the pNewList select (retail: test ebx / je, ours:
//		jne / jmp) and the registers and spills after it. Tried: the
//		two tests as one (i==0 ||), i > 0, if (i), an empty i == 0
//		branch, pNewList as an if (pList + nObjects, +=). A plain
//		(not inline) wt_RecurseTree gets nearer for 0x10028120 (912
//		bytes, 11 blocks), but then our icl does not put it in line
//		here (retail does).
//
//	The loop without a PVS reads objectList[j], not pList[j]: retail
//	uses the start of objectList after the callback. (The callbacks
//	add to the list, thus the two are the same.)
//
//	PURPOSE:	Walks the object tree of the world. It uses the PVS of
//				the viewer's leaf if there is one.
// ----------------------------------------------------------------------- //

void wt_FindObjectsInVisibleArea(FindObjInfo *pInfo)
{
	LTObject *objectList[MAX_VISIBLE_OBJECTS];
	int nObjects;
	LTObject **pList;
	DWORD i;
	int j;
	LeafList *pLeafList;
	WorldPortal *pPortal;

	g_pFindInfo = pInfo;
	g_pObjListEnd = &objectList[MAX_VISIBLE_OBJECTS];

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

			g_iVisBit = 0;
			g_pVisBits = pLeafList->m_pData;
			wt_RecurseNode(pInfo->m_pWorld->m_ObjRootNode, objectList, 0);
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
				pInfo->m_ObjectCB(objectList[j], pInfo->m_pUser);
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	wt_RecurseTree   [0x10028120]
//
//	NEAR: 896 vs 912 (the same in d3d.ren) (the inline body in this wrapper).
//		Retail uses the addresses of its own arguments (lea esi,[esp+0x14]):
//		the body is not a copy. With the body here (not inline): 912
//		bytes, 11 blocks (the pNewList select, esi+4 against esp+0x34
//		for pList), but wt_FindObjectsInVisibleArea then calls it. The pNewList
//		compare and the loop counter (retail: mov ecx,eax / dec eax; ours:
//		lea) differ. Tried: __inline (it inlines into itself), static, a
//		definition after the caller, a plain loop (912 bytes, 13 blocks).
//		Also tried: the body here (plain) with /Qip and
//		-mIPOPT_inline_max_stats=300 for this file (the plain body is 278
//		statements+expressions, above the limit 230). Then icl puts it in
//		line in wt_FindObjectsInVisibleArea and the function order is
//		that of retail, but 0x10027b90 is not identical (the /Qip
//		register entries) and the two functions do not get nearer.
// ----------------------------------------------------------------------- //

void wt_RecurseTree(ObjectTreeNode *pNode, LTObject **pList, int nObjects)
{
	wt_RecurseNode(pNode, pList, nObjects);
}
