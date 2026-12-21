//------------------------------------------------------------------
//
//	FILE	  : intersect_line.cpp
//
//	PURPOSE	  : Line segments against the world BSP.
//
//	NOTE	  : In both binaries. Client.exe 0x42f840..0x42fdf0,
//              server.dll 0x10011206..0x100116e6. SPLIT.md gave this
//              range to lasm.cpp. The name is from LithTech 3.x
//              (world/src/intersect_line.cpp). d3d.ren has its own
//              copy of i_IntersectLine (d3d/intersect_line.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "de_world.h"
#include "intersect_line.h"


// Defines....

#define INTERSECT_EPSILON		0.1f
#define INTERSECT_STACK_SIZE	400

// Surface::m_Flags: the surface is solid (name ours). InsideConvex
// tests it (server 0x100115e9).
#define SURF_SOLID				(1<<0)


// Structures....

// The far part of a crossed segment (i_IntersectLine). 0x20 bytes.
struct IntersectStackEntry
{
	Node		*m_pNode;			// +0x00 the node to walk
	Node		*m_pCrossNode;		// +0x04 the node whose plane the segment crosses
	DVector		m_Point1;			// +0x08 the intersection point
	DVector		m_Point2;			// +0x14 the end of the segment
};


// ----------------------------------------------------------------------- //
// Is pPt inside the convex polygon (on the side of each edge plane)?
// Server 0x100115da; Client.exe expands it into i_IntersectLineNode.
// The 3.x name.
// ----------------------------------------------------------------------- //

inline BOOL InsideConvex(WorldPoly *pPoly, DVector *pPt)
{
	DPlane edgePlane;
	DVector vTemp;
	DVector *pNormal;
	SPolyVertex *pCur, *pPrev, *pEnd;

	if(!(pPoly->m_pSurface->m_Flags & SURF_SOLID))
		return FALSE;

	pNormal = &pPoly->m_pSurface->m_pPlane->m_Normal;
	pEnd = &pPoly->m_Vertices[pPoly->m_nVertices];
	pPrev = pEnd - 1;

	for(pCur=pPoly->m_Vertices; pCur != pEnd; )
	{
		VEC_SUB(vTemp, pPrev->m_Vertex->m_Vec, pCur->m_Vertex->m_Vec);
		VEC_CROSS(edgePlane.m_Normal, *pNormal, vTemp);
		VEC_NORM(edgePlane.m_Normal);
		edgePlane.m_Dist = VEC_DOT(edgePlane.m_Normal, pCur->m_Vertex->m_Vec);

		if(DIST_TO_PLANE(*pPt, edgePlane) < 0.0f)
			return FALSE;

		pPrev = pCur;
		++pCur;
	}

	return TRUE;
}


// ----------------------------------------------------------------------- //
// Finds the first solid node that the segment from pPoint1 to pPoint2
// touches. It returns the node whose plane the segment crosses there
// (or NULL), the point and the plane that faces pPoint1. The callback
// (can be NULL) gets each node that the walk goes through. The walk does
// not recurse: it keeps the far part of each crossed segment on a stack.
// Client 0x42f840, server 0x10011206.
//
// The parenthesized plane operand of the x term of the plane test at
// the end makes the compiler load the plane first, as retail does.
// NEAR: (both) the same size and instructions. Some registers of the
// copies of point2 differ (Client: the stack entry; server: the copy
// from the stack entry). A struct copy to the stack entry fixes the
// Client copy (one block left) but breaks the server copy.
// ----------------------------------------------------------------------- //

Node* i_IntersectLine(Node *pRoot, DVector *pPoint1, DVector *pPoint2,
	DVector *pIPos, DPlane *pIPlane, void (*fn)(Node *pNode))
{
	IntersectStackEntry stack[INTERSECT_STACK_SIZE];
	IntersectStackEntry *pStackPos;
	DVector point2, point1;
	float dot1, dot2, t;
	int side;
	Node *pHit;
	DPlane *pPlane;

	pHit = NULL;
	point1.x = pPoint1->x;
	point1.y = pPoint1->y;
	point1.z = pPoint1->z;
	pStackPos = stack;
	point2.x = pPoint2->x;
	point2.y = pPoint2->y;
	point2.z = pPoint2->z;

	while(1)
	{
		while(pRoot->m_Flags & NF_IN)
		{
			if(pStackPos == stack)
				return(NULL);

			pStackPos--;
			pHit = pStackPos->m_pCrossNode;
			point1 = pStackPos->m_Point1;
			point2 = pStackPos->m_Point2;
			pRoot = pStackPos->m_pNode;
		}

		if(pRoot->m_Flags & NF_OUT)
			break;

		if(fn)
			fn(pRoot);

		pPlane = pRoot->m_pPlane;
		dot1 = DIST_TO_PLANE(point1, *pPlane);
		dot2 = DIST_TO_PLANE(point2, *pPlane);

		if(dot1 > -INTERSECT_EPSILON && dot2 > -INTERSECT_EPSILON)
		{
			pRoot = pRoot->m_Sides[1];
		}
		else if(dot1 < INTERSECT_EPSILON && dot2 < INTERSECT_EPSILON)
		{
			pRoot = pRoot->m_Sides[0];
		}
		else
		{
			// Walk the near part now, keep the far part on the stack.
			side = dot1 > 0.0f;
			t = -dot1 / (dot2 - dot1);

			pStackPos->m_pCrossNode = pRoot;
			pStackPos->m_pNode = pRoot->m_Sides[!side];
			pRoot = pRoot->m_Sides[side];
			VEC_COPY(pStackPos->m_Point2, point2);
			pStackPos++;

			VEC_LERP(pStackPos[-1].m_Point1, point1, point2, t);
			VEC_COPY(point2, pStackPos[-1].m_Point1);
		}
	}

	if(pHit)
	{
		VEC_COPY(*pIPos, point1);

		if((pPoint1->x * (pHit->m_pPlane->m_Normal.x) + pHit->m_pPlane->m_Normal.y*pPoint1->y + pHit->m_pPlane->m_Normal.z*pPoint1->z - pHit->m_pPlane->m_Dist) > 0.0f)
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


// ----------------------------------------------------------------------- //
// Finds the first polygon that the segment of pQuery touches (front
// side). It fills in m_pNodeHit and *m_pIntersectPt and returns TRUE.
// It recurses into the side of the first point first. Client 0x42fb10,
// server 0x10011447 (name ours; 3.x: IntersectLineNode). The static
// iPoint has a guard and an empty destructor for atexit (Client
// 0x42fdf0, server 0x100116e6: one `ret`).
// ----------------------------------------------------------------------- //

int i_IntersectLineNode(Node *pRoot, LineQuery *pQuery)
{
	static DVector iPoint;			// Client 0x48bda0, server 0x1004df18
	static float t;					// Client 0x48bdb0, server 0x1004df28
	float dot1, dot2;
	int side;

	while(1)
	{
		if(pRoot->m_Flags & (NF_IN|NF_OUT))
			return FALSE;

		if(pQuery->m_pCallback)
			pQuery->m_pCallback(pRoot);

		dot1 = DIST_TO_PLANE(*pQuery->m_pP0, *pRoot->m_pPlane);
		dot2 = DIST_TO_PLANE(*pQuery->m_pP1, *pRoot->m_pPlane);

		if(dot1 > -INTERSECT_EPSILON && dot2 > -INTERSECT_EPSILON)
		{
			pRoot = pRoot->m_Sides[1];
		}
		else if(dot1 < INTERSECT_EPSILON && dot2 < INTERSECT_EPSILON)
		{
			pRoot = pRoot->m_Sides[0];
		}
		else
		{
			side = dot1 > 0.0f;

			// Test the side the starting point is on.
			if(i_IntersectLineNode(pRoot->m_Sides[side], pQuery))
				return TRUE;

			// Check for a polygon intersection.
			if(side == 1 && pRoot->m_pPoly)
			{
				t = -dot1 / (dot2 - dot1);
				VEC_LERP(iPoint, *pQuery->m_pP0, *pQuery->m_pP1, t);

				if(InsideConvex(pRoot->m_pPoly, &iPoint))
				{
					pQuery->m_pNodeHit = pRoot;
					VEC_COPY(*pQuery->m_pIntersectPt, iPoint);
					return TRUE;
				}
			}

			// Go into the other side.
			pRoot = pRoot->m_Sides[!side];
		}
	}
}
