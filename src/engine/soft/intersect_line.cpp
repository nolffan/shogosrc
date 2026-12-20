// intersect_line.cpp -- line intersection with the world BSP.
//
// soft.ren 0x10008080 .. 0x100083e0: 2 functions, 864 bytes.
//
// A line segment against the BSP nodes. The walk does not recurse: it
// keeps the far part of each crossed segment on a stack of 400 entries.
//
// Evidence: The code is that of d3d.ren intersect_line.cpp. The .data1
// pool is 0x10063b50 .. 0x10063b73; the pools of modelanim.cpp
// (0x10063b80) and of rast_perspgrad.cpp are on each side. The DPlane
// constructor (0x10008080) is first: soft_model.cpp calls it.
//
// Related source: d3d.ren intersect_line.cpp; PH intersect_line.cpp (a
// later, recursive version)
//
// Functions (retail address, size, name):
//   0x10008080    16  DPlane::DPlane
//   0x10008090   848  i_IntersectLine


// Includes...

#include <windows.h>


// Defined in other files (to headers at integration)

template<class T> class _CVector
{
public:
	_CVector() {}

	float		x, y, z;
};

#define DVector _CVector<float>

typedef struct DPlane_t
{
				DPlane_t();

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
//	ROUTINE:	DPlane::DPlane   [0x10008080]
//
//	PURPOSE:	Does nothing. It is not inline: soft_model.cpp
//				(soft_ApplyCloudShadow) calls it.
// ----------------------------------------------------------------------- //

DPlane_t::DPlane_t()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	i_IntersectLine   [0x10008090]
//
//	NEAR: 800 against 848 bytes (the same instructions). Only the stack
//		frame layout is different: retail puts point1 and point2 after
//		the node stack (esp+0x3204, esp+0x3210); icl puts point2 at esp+4.
//		Thus some displacements of ours are 8-bit, and the alignment fill
//		is different. Tried: other declaration orders, a struct and an
//		array for the two points (the struct gives esp+4 for both).
//		Retail also has the COMDAT constructor of _CVector (0x10008080)
//		before this function; ours does not make it (tried: an inline
//		constructor here, basetypes_de.h, the vector operator-).
//
//	PURPOSE:	Finds the first solid node that the segment from pPoint1
//				to pPoint2 touches. It returns the node whose plane the
//				segment crosses there (or NULL), the point and the plane
//				that faces pPoint1. The callback (can be NULL) gets each
//				node that the walk goes through.
// ----------------------------------------------------------------------- //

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
	point1 = *pPoint1;
	point2 = *pPoint2;
	pStackPos = stack;

	while (1)
	{
		if (pRoot->m_Flags & NF_IN)
		{
			if (pStackPos == stack)
				return(NULL);

			pStackPos--;
			pHit = pStackPos->m_pCrossNode;
			point1 = pStackPos->m_Point1;
			point2 = pStackPos->m_Point2;
			pRoot = pStackPos->m_pNode;
			continue;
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
		if (pPlane->m_Normal.x*pPoint1->x + pPlane->m_Normal.y*pPoint1->y + pPlane->m_Normal.z*pPoint1->z - pPlane->m_Dist > 0.0f)
		{
			pIPlane->m_Normal.x = pHit->m_pPlane->m_Normal.x;
			pIPlane->m_Normal.y = pHit->m_pPlane->m_Normal.y;
			pIPlane->m_Normal.z = pHit->m_pPlane->m_Normal.z;
			pIPlane->m_Dist = pHit->m_pPlane->m_Dist;
		}
		else
		{
			pIPlane->m_Normal.x = -pHit->m_pPlane->m_Normal.x;
			pIPlane->m_Normal.y = -pHit->m_pPlane->m_Normal.y;
			pIPlane->m_Normal.z = -pHit->m_pPlane->m_Normal.z;
			pIPlane->m_Dist = -pHit->m_pPlane->m_Dist;
		}
	}

	return(pHit);
}
