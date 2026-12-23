// intersect_line.cpp -- line intersection with the world BSP.
//
// d3d.ren 0x1002a0a0 .. 0x1002a3d0: 1 function, 816 bytes.
//
// A line segment against the BSP nodes. The walk does not recurse: it
// keeps the far part of each crossed segment on a stack of 400 entries.
//
// Evidence: A pool (0x1004c040 .. 0x1004c05c) and string boundary on
// each side. The callers are in drawpsys_tri.cpp and drawmodel.cpp
// (0x10008429, 0x1000a269, 0x1000c31e).
//
// Related source: PH intersect_line.cpp (a later, recursive version)
//
// Functions (retail address, size, name):
//   0x1002a0a0   816  i_IntersectLine (the csv row 0x1002a3a7 is a label
//                     inside it)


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

// A BSP node (de_world.h), as this file reads it.
struct Node
{
	DWORD		m_Flags;			// +0x00
	void		*m_pPoly;			// +0x04
	DPlane		*m_pPlane;			// +0x08
	BYTE		m_Pad0C[0x2c - 0x0c];
	Node		*m_Sides[2];		// +0x2c
};

#define NF_IN		1
#define NF_OUT		2


// Defines...

#define INTERSECT_EPSILON		0.1f
#define INTERSECT_STACK_SIZE	400


// Structures...

// The far part of a crossed segment.
struct IntersectStackEntry
{
	Node		*m_pNode;			// The node to walk.
	Node		*m_pCrossNode;		// The node whose plane the segment crosses.
	DVector		m_Point1;			// The intersection point.
	DVector		m_Point2;			// The end of the segment.
};


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	i_IntersectLine   [0x1002a0a0]
//
//	Blood II: identical (the forms under BLOOD2). The note is for Shogo.
//	NEAR: 816, the same size. The FPU order of the two plane distances
//		and the tests: retail starts with the x product, loads the test
//		constants to the FPU stack and tests dot1 before dot2 is
//		complete; ours starts with the y product and tests against the
//		constants in memory. Tried: the operand orders of the products,
//		the tests with the constant first, dot2 first, no pPlane local,
//		t = dot1 / (dot1 - dot2).
//
//		The vector copies to the stack entry, to point2 and to *pIPos
//		are member by member (as VEC_COPY): with a struct copy, the
//		compiler uses rep movs and keeps pRoot in a stack slot.
//
//	PURPOSE:	Finds the first solid node that the segment from pPoint1
//				to pPoint2 touches. It returns the node whose plane the
//				segment crosses there (or NULL), the point and the plane
//				that faces pPoint1. The callback (can be NULL) gets each
//				node that the walk goes through.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
// Copies a vector. With it, icl gives the two points the slots of retail.
inline void i_CopyVec(DVector *pDest, DVector *pSrc)
{
	pDest->x = pSrc->x;
	pDest->y = pSrc->y;
	pDest->z = pSrc->z;
}

#endif
Node* i_IntersectLine(Node *pRoot, DVector *pPoint1, DVector *pPoint2,
	DVector *pIPos, DPlane *pIPlane, void (*fn)(Node *pNode))
{
	IntersectStackEntry stack[INTERSECT_STACK_SIZE];
	IntersectStackEntry *pStackPos;
	DVector point1, point2;
	float dot1, dot2, t;
	int side;
	Node *pHit;
	DPlane *pPlane;

	pHit = NULL;
#ifdef BLOOD2
	i_CopyVec(&point1, pPoint1);
	i_CopyVec(&point2, pPoint2);
#else
	point1.x = pPoint1->x;
	point1.y = pPoint1->y;
	point1.z = pPoint1->z;
	point2.x = pPoint2->x;
	point2.y = pPoint2->y;
	point2.z = pPoint2->z;
#endif
	pStackPos = stack;

	while (1)
	{
		while (pRoot->m_Flags & NF_IN)
		{
			if (pStackPos == stack)
				return(NULL);

			pStackPos--;
			pHit = pStackPos->m_pCrossNode;
			point1 = pStackPos->m_Point1;
			point2 = pStackPos->m_Point2;
			pRoot = pStackPos->m_pNode;
		}

		if (pRoot->m_Flags & NF_OUT)
			break;

		if (fn)
			fn(pRoot);

		pPlane = pRoot->m_pPlane;
		dot1 = pPlane->m_Normal.x*point1.x + pPlane->m_Normal.y*point1.y + pPlane->m_Normal.z*point1.z - pPlane->m_Dist;
		dot2 = pPlane->m_Normal.x*point2.x + pPlane->m_Normal.y*point2.y + pPlane->m_Normal.z*point2.z - pPlane->m_Dist;

		if (dot1 > -INTERSECT_EPSILON && dot2 > -INTERSECT_EPSILON)
		{
			pRoot = pRoot->m_Sides[1];
		}
		else if (dot1 < INTERSECT_EPSILON && dot2 < INTERSECT_EPSILON)
		{
			pRoot = pRoot->m_Sides[0];
		}
		else
		{
			side = dot1 > 0.0f;

			t = -dot1 / (dot2 - dot1);

			pStackPos->m_Point1.x = point1.x + (point2.x - point1.x) * t;
			pStackPos->m_Point1.y = point1.y + (point2.y - point1.y) * t;
			pStackPos->m_Point1.z = point1.z + (point2.z - point1.z) * t;
			pStackPos->m_pNode = pRoot->m_Sides[!side];
			pStackPos->m_Point2.x = point2.x;
			pStackPos->m_Point2.y = point2.y;
			pStackPos->m_Point2.z = point2.z;
			pStackPos->m_pCrossNode = pRoot;

			point2.x = pStackPos->m_Point1.x;
			point2.y = pStackPos->m_Point1.y;
			point2.z = pStackPos->m_Point1.z;
			pRoot = pRoot->m_Sides[side];
			pStackPos++;
		}
	}

	if (pHit)
	{
		pIPos->x = point1.x;
		pIPos->y = point1.y;
		pIPos->z = point1.z;

		pPlane = pHit->m_pPlane;
#ifdef BLOOD2
		if (pPlane->m_Normal.x*pPoint1->x + pPlane->m_Normal.y*pPoint1->y + pPlane->m_Normal.z*pPoint1->z - pPlane->m_Dist > 0.0f)
		{
			pIPlane->m_Normal.x = pHit->m_pPlane->m_Normal.x;
			pIPlane->m_Normal.y = pHit->m_pPlane->m_Normal.y;
			pIPlane->m_Normal.z = pHit->m_pPlane->m_Normal.z;
			pIPlane->m_Dist = pHit->m_pPlane->m_Dist;
		}
		else
#else
		if (pPlane->m_Normal.x*pPoint1->x + pPlane->m_Normal.y*pPoint1->y + pPlane->m_Normal.z*pPoint1->z - pPlane->m_Dist <= 0.0f)
#endif
		{
			pIPlane->m_Normal.x = -pHit->m_pPlane->m_Normal.x;
			pIPlane->m_Normal.y = -pHit->m_pPlane->m_Normal.y;
			pIPlane->m_Normal.z = -pHit->m_pPlane->m_Normal.z;
			pIPlane->m_Dist = -pHit->m_pPlane->m_Dist;
		}
#ifndef BLOOD2
		else
		{
			pIPlane->m_Normal.x = pHit->m_pPlane->m_Normal.x;
			pIPlane->m_Normal.y = pHit->m_pPlane->m_Normal.y;
			pIPlane->m_Normal.z = pHit->m_pPlane->m_Normal.z;
			pIPlane->m_Dist = pHit->m_pPlane->m_Dist;
		}
#endif
	}

	return(pHit);
}
