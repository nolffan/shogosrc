//------------------------------------------------------------------
//
//	FILE	  : collision.cpp
//
//	PURPOSE	  : The collision of a moving box (or point) with the
//              world BSP, and the collision response.
//
//	CREATED	  : Client.exe 0x411ad0..0x414440 (and ClipPolyIntoBox at
//              0x4111f0); server.dll 0x10001a2f..0x10003e38.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (shared/src/collision.cpp) where 3.x has the same
//              function. Other names are ours.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "de_objects.h"
#include "de_world.h"
#include "collision.h"


// Defined in other files (to headers at integration)

	// counter.cpp. Client 0x4170b0.., server 0x100047b5..
	class Counter
	{
	public:
						Counter(unsigned long startMode=0);	// Client 0x4170d0, server 0x100047b5
		unsigned long	m_Data[2];
	};

	void			cnt_StartCounter(Counter &cCounter);	// Client 0x4171a0, server 0x10004847
	unsigned long	cnt_EndCounter(Counter &cCounter);		// Client 0x4171b0, server 0x10004850

	// Adds the time of its scope to a total.
	class CountAdder
	{
	public:
			CountAdder(DDWORD *pNum)
			{
				m_pNum = pNum;
				cnt_StartCounter(m_Counter);
			}

			~CountAdder()
			{
				*m_pNum += cnt_EndCounter(m_Counter);
			}

		Counter	m_Counter;
		DDWORD	*m_pNum;
	};

	// impl_common.cpp: w_GetSphereStatus (de_world.h).

	// lasm.cpp. The segment tests of the point physics (the d3d.ren copy
	// of i_IntersectLine is d3d/intersect_line.cpp).
	struct LineQuery						// name ours
	{
		DVector		*m_pP0;							// +0x00 (server 0x10011482)
		DVector		*m_pP1;							// +0x04 (server 0x10011499)
		DVector		*m_pIntersectPt;				// +0x08
		void		(*m_pCallback)(Node *pNode);	// +0x0c (server 0x10011477)
		Node		*m_pNodeHit;					// +0x10 the output (server 0x1000280c)
	};

	Node*	i_IntersectLine(Node *pRoot, DVector *pPoint1, DVector *pPoint2,
		DVector *pIPos, DPlane *pIPlane, void (*fn)(Node *pNode));	// Client 0x42f840, server 0x10011206
	int		i_IntersectLineNode(Node *pRoot, LineQuery *pQuery);		// Client 0x42fb10, server 0x10011447 (name ours)


// ------------------------------------------------------------------ //
// Definitions.
// ------------------------------------------------------------------ //

#define MAX_PHYSICS_ITERATIONS				40
#define NUM_BOX_POINTS						8
#define MAX_INTERSECT_PUSHBACK_ITERATIONS	50
#define MAX_PUSH_PLANES						20

// The side of a plane.
#define BackSide	0
#define FrontSide	1
#define Intersect	2


// ------------------------------------------------------------------ //
// Structures.
// ------------------------------------------------------------------ //

struct PhysicsSphere
{
	float		m_Radius;
	DVector		m_Center;
};

struct ClassifyPoints
{
	DPlane			*m_pPlane;			// +0x00
	DVector			*m_pPoints;			// +0x04
	PhysicsSphere	*m_pSphere;			// +0x08
	float			min, max;			// +0x0c
	DDWORD			*m_bCalcMinMax;		// +0x14
	DVector			m_MinPos, m_MaxPos;	// +0x18
};

typedef int (*ClassifyFn)(ClassifyPoints *pClassify);

// A plane that the box was pushed away from. m_pID is the address of the
// plane in the world: PushBack and SlideBack do not add a plane twice
// (server 0x1000348b).
struct PushPlane
{
	DPlane		m_Plane;
	DPlane		*m_pID;
};


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// Counters.
DDWORD g_nClipPolyCalls;		// server 0x1004d938
DDWORD g_ClipPolyTicks;			// server 0x1004d8d8
DDWORD g_SetupBoxTicks;			// server 0x1004d93c
DDWORD g_PushTicks;				// server 0x1004d8e4
DDWORD g_IntersectTicks;		// server 0x1004dc00
DDWORD g_nSphereTests;			// server 0x1004dc04
DDWORD g_nNodesVisited;			// server 0x1004d8fc

// The current request and its output.
CollideRequest	*g_pRequest;	// server 0x1004dc0c
CollideInfo		*g_pInfo;		// server 0x1004dc08

// The current PBlock (a cell of the world grid).
WorldGridCell	*g_pPBlock;		// server 0x1004d8e0

// The radius of the box.
float			g_BoxRadius;	// server 0x1004d8dc

// The planes that the box was pushed away from.
int				g_nPushPlanes;	// server 0x1004d8f8

PhysicsSphere	g_StartSphere, g_EndSphere, g_WholeSphere;	// server 0x1004d8e8, 0x1004d940, 0x1004d900
DVector			g_Offset, g_P0, g_P1;						// server 0x1004d910, 0x1004d920, 0x1004d92c
DVector			g_MovePts[2][NUM_BOX_POINTS];				// server 0x1004d950
PushPlane		g_PushPlanes[MAX_PUSH_PLANES];				// server 0x1004da10

// The six planes of the box. ClipPolyIntoBox clips with them.
DPlane g_BoxPlanes[6] =										// server 0x1004dba0
{
	DPlane(1.0f, 0.0f, 0.0f, 0.0f),
	DPlane(-1.0f, 0.0f, 0.0f, 0.0f),
	DPlane(0.0f, 1.0f, 0.0f, 0.0f),
	DPlane(0.0f, -1.0f, 0.0f, 0.0f),
	DPlane(0.0f, 0.0f, 1.0f, 0.0f),
	DPlane(0.0f, 0.0f, -1.0f, 0.0f)
};

float g_BoxPlaneSigns[6] = {1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f};	// server 0x100461b0


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

#ifdef LITHTECH_MODERN
// M-B44: the sizes of the lists in ClipPolyIntoBox.
#define CPIB_MAX_NEWPOINTS	512
#define CPIB_MAX_LIST		2048
#define CPIB_MAX_POLYPOINTS	256

#endif
// Clips the polygon with the box (g_BoxPlanes). TRUE if some of it is
// in the box. Client 0x4111f0, server 0x10001a2f.
// NEAR: register and frame allocation (server same size, 24 blocks;
// Client 740 against 701 bytes). Client retail has one "return FALSE"
// epilogue that the two early returns jump to; ours has three. Tried: a
// bRet local (no change), nested ifs with one return at the end (683
// bytes, one epilogue, but the tests are inverted).
int ClipPolyIntoBox(WorldPoly *pPoly)
{
#ifdef LITHTECH_MODERN
	// M-B44: room for the largest polygon of a world file, and for the
	// lists of the six planes.
	DVector newPoints[CPIB_MAX_NEWPOINTS];
	DVector *pointList[CPIB_MAX_LIST];
	DVector *polyPoints[CPIB_MAX_POLYPOINTS];
#else
	DVector newPoints[200];
	DVector *pointList[200];
	DVector *polyPoints[40];
#endif
	DVector **pIn, **pOut, **pOutStart;
	DVector *pCur, *pNew;
	float sign, prevDot, curDot, t, radius;
	int i, j, iPrev, axis, nPoints, nNewPoints, prevSide, curSide;

	++g_nClipPolyCalls;
	CountAdder cntAdd(&g_ClipPolyTicks);

	// Only solid polygons.
	if(!(pPoly->m_pSurface->m_Flags & 1))
		return FALSE;

	radius = g_WholeSphere.m_Radius + pPoly->m_Radius;
	if(VEC_DISTSQR(g_WholeSphere.m_Center, pPoly->m_Center) > radius*radius)
		return FALSE;

	nPoints = pPoly->m_nVertices;
	nNewPoints = 0;
	pOut = pOutStart = pointList;
	pIn = polyPoints;
#ifdef LITHTECH_MODERN
	// M-B44: a polygon that does not fit. The sphere test found it, thus
	// it counts as in the box.
	if(nPoints > CPIB_MAX_POLYPOINTS)
		return TRUE;

#endif
	// RETAIL BUG: no limit test. A polygon with more than 40 vertices
	// writes past polyPoints, and many cut points can write past
	// newPoints and pointList (200 entries each).
	for(i=0; i < nPoints; i++)
		polyPoints[i] = &pPoly->m_Vertices[i].m_Vertex->m_Vec;

	// Clip the polygon with each plane of the box.
	for(i=0; i < 6; i++)
	{
		sign = g_BoxPlaneSigns[i];
		axis = i >> 1;

		iPrev = nPoints - 1;
		prevDot = sign * VEC_INDEX(*pIn[iPrev], axis) - g_BoxPlanes[i].m_Dist;
		if(prevDot > 0.001f)
			prevSide = 1;
		else
			prevSide = 0;

		pNew = &newPoints[nNewPoints];
		for(j=0; j < nPoints; j++)
		{
#ifdef LITHTECH_MODERN
			// M-B44.
			if(nNewPoints >= CPIB_MAX_NEWPOINTS || (pOut - pointList) >= CPIB_MAX_LIST - 2)
				return TRUE;

#endif
			pCur = pIn[j];
			curDot = sign * VEC_INDEX(*pCur, axis) - g_BoxPlanes[i].m_Dist;
			if(curDot > 0.001f)
				curSide = 1;
			else
				curSide = 0;

			if(prevSide)
				*pOut++ = pIn[iPrev];

			if(prevSide != curSide)
			{
				t = prevDot / (prevDot - curDot);
				pNew->x = (pCur->x - pIn[iPrev]->x) * t + pIn[iPrev]->x;
				pNew->y = (pCur->y - pIn[iPrev]->y) * t + pIn[iPrev]->y;
				pNew->z = (pCur->z - pIn[iPrev]->z) * t + pIn[iPrev]->z;
				*pOut++ = pNew;
				++pNew;
				++nNewPoints;
			}

			prevDot = curDot;
			iPrev = j;
			prevSide = curSide;
		}

		pIn = pOutStart;
		nPoints = pOut - pOutStart;
		pOutStart = pOut;
		if(nPoints == 0)
			return FALSE;
	}

	return TRUE;
}


// ------------------------------------------------------------------ //
// Classify functions.
// ------------------------------------------------------------------ //

// Client 0x411c60, server 0x10001d3d.
static int ReallyClassifyPointsGeneric(ClassifyPoints *pClassify)
{
	DVector *pCur = pClassify->m_pPoints;
	int count = 8;
	float dot;

	pClassify->min = 1e37f;
	pClassify->max = -1e37f;

	while(count--)
	{
		dot = DIST_TO_PLANE(*pCur, *pClassify->m_pPlane);

		if(dot < pClassify->min)
			pClassify->min = dot;

		if(dot > pClassify->max)
			pClassify->max = dot;

		++pCur;
	}

	return (pClassify->min < -0.001f && pClassify->max > -0.001f) ? Intersect : (int)(pClassify->min > -0.001f);
}

// Client 0x411d00, server 0x10001dbd.
static int ClassifyPointsGeneric(ClassifyPoints *pClassify)
{
	float dot;

	++g_nSphereTests;

	dot = DIST_TO_PLANE(pClassify->m_pSphere->m_Center, *pClassify->m_pPlane);
	if(dot > pClassify->m_pSphere->m_Radius)
	{
		*pClassify->m_bCalcMinMax = FALSE;
		return FrontSide;
	}
	else if(dot < -pClassify->m_pSphere->m_Radius)
	{
		*pClassify->m_bCalcMinMax = FALSE;
		return BackSide;
	}
	else
	{
		return ReallyClassifyPointsGeneric(pClassify);
	}
}

// Client 0x411d70, server 0x10001e17.
int ClassifyHighX(ClassifyPoints *pClassify)
{
	pClassify->min = (pClassify->m_MinPos.x) - pClassify->m_pPlane->m_Dist;
	pClassify->max = (pClassify->m_MaxPos.x) - pClassify->m_pPlane->m_Dist;
	return (int)(pClassify->min <= -0.001f && pClassify->max > -0.001f) ? Intersect : (int)(pClassify->min > -0.001f);
}

// Client 0x411dd0, server 0x10001e63.
int ClassifyLowX(ClassifyPoints *pClassify)
{
	pClassify->min = -(pClassify->m_MaxPos.x) - pClassify->m_pPlane->m_Dist;
	pClassify->max = -(pClassify->m_MinPos.x) - pClassify->m_pPlane->m_Dist;
	return (int)(pClassify->min <= -0.001f && pClassify->max > -0.001f) ? Intersect : (int)(pClassify->min > -0.001f);
}

// Client 0x411e30, server 0x10001eb3.
int ClassifyHighY(ClassifyPoints *pClassify)
{
	pClassify->min = (pClassify->m_MinPos.y) - pClassify->m_pPlane->m_Dist;
	pClassify->max = (pClassify->m_MaxPos.y) - pClassify->m_pPlane->m_Dist;
	return (int)(pClassify->min <= -0.001f && pClassify->max > -0.001f) ? Intersect : (int)(pClassify->min > -0.001f);
}

// Client 0x411e90, server 0x10001eff.
int ClassifyLowY(ClassifyPoints *pClassify)
{
	pClassify->min = -(pClassify->m_MaxPos.y) - pClassify->m_pPlane->m_Dist;
	pClassify->max = -(pClassify->m_MinPos.y) - pClassify->m_pPlane->m_Dist;
	return (int)(pClassify->min <= -0.001f && pClassify->max > -0.001f) ? Intersect : (int)(pClassify->min > -0.001f);
}

// Client 0x411ef0, server 0x10001f4f.
int ClassifyHighZ(ClassifyPoints *pClassify)
{
	pClassify->min = (pClassify->m_MinPos.z) - pClassify->m_pPlane->m_Dist;
	pClassify->max = (pClassify->m_MaxPos.z) - pClassify->m_pPlane->m_Dist;
	return (int)(pClassify->min <= -0.001f && pClassify->max > -0.001f) ? Intersect : (int)(pClassify->min > -0.001f);
}

// Client 0x411f50, server 0x10001f9b.
int ClassifyLowZ(ClassifyPoints *pClassify)
{
	pClassify->min = -(pClassify->m_MaxPos.z) - pClassify->m_pPlane->m_Dist;
	pClassify->max = -(pClassify->m_MinPos.z) - pClassify->m_pPlane->m_Dist;
	return (int)(pClassify->min <= -0.001f && pClassify->max > -0.001f) ? Intersect : (int)(pClassify->min > -0.001f);
}

// server 0x100461c8.
ClassifyFn g_ClassifyFns[] =
{
	ClassifyHighX, ClassifyLowX,
	ClassifyHighY, ClassifyLowY,
	ClassifyHighZ, ClassifyLowZ,
	ClassifyPointsGeneric
};


// ------------------------------------------------------------------ //
// The box.
// ------------------------------------------------------------------ //

// Sets up the spheres, the points and the planes of the box that moves
// from g_P0 to g_P1. FALSE if it does not move enough.
// Client 0x411fb0, server 0x10001feb.
// NEAR (server only): the operand order of the fadd in the box points.
// The Client copy is identical. Retail server.dll loads p->x and p->y
// first and g_pRequest->m_Dims.z first; ours loads the dims first in
// all six. "(p->y) + g_pRequest->m_Dims.y" fixes the server copy but
// changes the Client copy. A form without p (offsetPos[i]) is worse.
static int SetupBox()
{
	DVector offsetPos[2];
	DVector v;
	DVector boxMin, boxMax;
	DVector *pBoxPts, *p;
	int i, bRet;

	bRet = FALSE;
	CountAdder cntAdd(&g_SetupBoxTicks);

	VEC_SUB(v, g_P1, g_P0);
	if(fabs(v.x) < 0.0001f && fabs(v.y) < 0.0001f && fabs(v.z) < 0.0001f)
		return bRet;

	VEC_ADD(offsetPos[0], g_Offset, g_P0);
	VEC_ADD(offsetPos[1], g_Offset, g_P1);

	// Setup the box points.
	for(i=0; i < 2; i++)
	{
		pBoxPts = g_MovePts[i];
		p = &offsetPos[i];

		VEC_SET(pBoxPts[0], p->x - g_pRequest->m_Dims.x, p->y + g_pRequest->m_Dims.y, p->z - g_pRequest->m_Dims.z);
		VEC_SET(pBoxPts[1], p->x - g_pRequest->m_Dims.x, p->y + g_pRequest->m_Dims.y, g_pRequest->m_Dims.z + p->z);
		VEC_SET(pBoxPts[2], p->x + g_pRequest->m_Dims.x, p->y + g_pRequest->m_Dims.y, g_pRequest->m_Dims.z + p->z);
		VEC_SET(pBoxPts[3], p->x + g_pRequest->m_Dims.x, p->y + g_pRequest->m_Dims.y, p->z - g_pRequest->m_Dims.z);

		VEC_SET(pBoxPts[4], p->x - g_pRequest->m_Dims.x, p->y - g_pRequest->m_Dims.y, p->z - g_pRequest->m_Dims.z);
		VEC_SET(pBoxPts[5], p->x - g_pRequest->m_Dims.x, p->y - g_pRequest->m_Dims.y, g_pRequest->m_Dims.z + p->z);
		VEC_SET(pBoxPts[6], p->x + g_pRequest->m_Dims.x, p->y - g_pRequest->m_Dims.y, g_pRequest->m_Dims.z + p->z);
		VEC_SET(pBoxPts[7], p->x + g_pRequest->m_Dims.x, p->y - g_pRequest->m_Dims.y, p->z - g_pRequest->m_Dims.z);
	}

	// Setup the spheres.
	VEC_COPY(g_StartSphere.m_Center, offsetPos[0]);
	VEC_COPY(g_EndSphere.m_Center, offsetPos[1]);
	g_StartSphere.m_Radius = g_EndSphere.m_Radius = g_BoxRadius;

	g_WholeSphere.m_Center = offsetPos[0] + v * 0.5f;
	g_WholeSphere.m_Radius = v.Mag() + g_BoxRadius;

	VEC_MIN(boxMin, offsetPos[0], offsetPos[1]);
	VEC_MAX(boxMax, offsetPos[0], offsetPos[1]);

	VEC_SUB(boxMin, boxMin, g_pRequest->m_Dims);
	VEC_ADD(boxMax, boxMax, g_pRequest->m_Dims);

	g_BoxPlanes[0].m_Dist = boxMin.x;
	g_BoxPlanes[1].m_Dist = -boxMax.x;
	g_BoxPlanes[2].m_Dist = boxMin.y;
	g_BoxPlanes[3].m_Dist = -boxMax.y;
	g_BoxPlanes[4].m_Dist = boxMin.z;
	g_BoxPlanes[5].m_Dist = -boxMax.z;

	bRet = TRUE;
	return bRet;
}


// Sets up the points and the planes of a box that does not move.
// Client 0x413040, server 0x100024b6.
inline void SetupBoxPoints(DVector *pMin, DVector *pMax)
{
	VEC_SET(g_MovePts[0][0], pMin->x, pMax->y, pMin->z);
	VEC_SET(g_MovePts[0][1], pMin->x, pMax->y, pMax->z);
	VEC_SET(g_MovePts[0][2], pMax->x, pMax->y, pMax->z);
	VEC_SET(g_MovePts[0][3], pMax->x, pMax->y, pMin->z);
	VEC_COPY(g_MovePts[0][4], g_MovePts[0][0]);
	VEC_COPY(g_MovePts[0][5], g_MovePts[0][1]);
	VEC_COPY(g_MovePts[0][6], g_MovePts[0][2]);
	VEC_COPY(g_MovePts[0][7], g_MovePts[0][3]);

	VEC_SET(g_MovePts[1][0], pMin->x, pMin->y, pMin->z);
	VEC_SET(g_MovePts[1][1], pMin->x, pMin->y, pMax->z);
	VEC_SET(g_MovePts[1][2], pMax->x, pMin->y, pMax->z);
	VEC_SET(g_MovePts[1][3], pMax->x, pMin->y, pMin->z);
	VEC_COPY(g_MovePts[1][4], g_MovePts[1][0]);
	VEC_COPY(g_MovePts[1][5], g_MovePts[1][1]);
	VEC_COPY(g_MovePts[1][6], g_MovePts[1][2]);
	VEC_COPY(g_MovePts[1][7], g_MovePts[1][3]);

	g_BoxPlanes[0].m_Dist = pMin->x;
	g_BoxPlanes[1].m_Dist = -pMax->x;
	g_BoxPlanes[2].m_Dist = pMin->y;
	g_BoxPlanes[3].m_Dist = -pMax->y;
	g_BoxPlanes[4].m_Dist = pMin->z;
	g_BoxPlanes[5].m_Dist = -pMax->z;
}


static int DoesBoxIntersectBSP(Node *pNode, PhysicsSphere *pSphere);

// Client 0x4123d0, server 0x1000236b.
int DoesSegmentIntersectBSP(Node *pRoot, DVector *pP0, DVector *pP1)
{
	DDWORD status;

	VEC_SUB(g_WholeSphere.m_Center, *pP1, *pP0);
	VEC_MULSCALAR(g_WholeSphere.m_Center, g_WholeSphere.m_Center, 0.5f);
	g_WholeSphere.m_Radius = VEC_MAG(g_WholeSphere.m_Center) + 0.1f;
	VEC_ADD(g_WholeSphere.m_Center, g_WholeSphere.m_Center, *pP0);

	if(!w_IsPointInsideBSP(pRoot, &g_WholeSphere.m_Center) ||
		!w_IsPointInsideBSP(pRoot, pP0) ||
		!w_IsPointInsideBSP(pRoot, pP1))
	{
		return TRUE;
	}

	status = w_GetSphereStatus(pRoot, &g_WholeSphere.m_Center, g_WholeSphere.m_Radius);
	if(status == 1)
		return FALSE;
	else if(status == 0)
		return TRUE;

	g_Offset.x = g_Offset.y = g_Offset.z = 0.0f;
	SetupBoxPoints(pP0, pP1);
	return DoesBoxIntersectBSP(pRoot, &g_WholeSphere);
}


// TRUE if a polygon of the BSP is in the box (the sphere first selects
// the nodes). Client 0x412730, server 0x100026dc.
static int DoesBoxIntersectBSP(Node *pNode, PhysicsSphere *pSphere)
{
	Node *nodeStack[1000];
	Node **pStack;
	float dot;

	pStack = nodeStack;
	for(;;)
	{
		while(pNode->m_Flags & (NF_IN|NF_OUT))
		{
			if(pStack == nodeStack)
				return FALSE;

			--pStack;
			pNode = *pStack;
		}

		dot = DIST_TO_PLANE(pSphere->m_Center, *pNode->m_pPlane);
		if(dot > pSphere->m_Radius)
		{
			pNode = pNode->m_Sides[FrontSide];
		}
		else if(dot < -pSphere->m_Radius)
		{
			pNode = pNode->m_Sides[BackSide];
		}
		else
		{
			if(pNode->m_pPoly && ClipPolyIntoBox(pNode->m_pPoly))
				return TRUE;

			*pStack = pNode->m_Sides[BackSide];
			++pStack;
			pNode = pNode->m_Sides[FrontSide];
		}
	}
}


// ------------------------------------------------------------------ //
// The collision.
// ------------------------------------------------------------------ //

// The HPOLY of a node: the node index and the world model index.
#define NODE_TO_HPOLY(pNode) \
	((HPOLY)(((pNode) - (pNode)->m_pWorldBsp->m_Nodes) | ((pNode)->m_pWorldBsp->m_Index << 16)))

static void SetupStairStepBox(DVector *pMin, DVector *pMax);
static int CollideBoxWithTree(D_WORD iNode, CollideInfo *pInfo, int bPushBack);
static void StairStep(D_WORD iNode, CollideInfo *pInfo);


// The physics of an object with FLAG_POINTCOLLIDE: a segment, not a box.
// Client 0x4127e0, server 0x10002770.
// NEAR: the x87 operand order in the clip of the move (4 to 7 blocks).
// Retail sums the dot product y, x, z; ours z, y, x. Tried:
// VEC_DOT(pRequest->m_OriginalPos, pPlane->m_Normal) (no change).
static void DoPointCollision(CollideRequest *pRequest, CollideInfo *pInfo)
{
	LineQuery query;
	DPlane plane;
	DVector intersectPt, move;
	Node *pNode;
	DPlane *pPlane;
	float dist, t;
	int i;

	VEC_COPY(pInfo->m_FinalPos, pRequest->m_NewPos);

	for(i=0; i < MAX_PHYSICS_ITERATIONS; i++)
	{
		if(!i_IntersectLine(pRequest->m_pWorld->m_RootNode, &pRequest->m_OriginalPos,
			&pInfo->m_FinalPos, &intersectPt, &plane, DNULL))
		{
			return;
		}

		dist = DIST_TO_PLANE(pInfo->m_FinalPos, plane);
		if(dist >= 0.01f)
			return;

		query.m_pP0 = &pRequest->m_OriginalPos;
		query.m_pP1 = &pInfo->m_FinalPos;
		query.m_pIntersectPt = &intersectPt;
		query.m_pCallback = DNULL;
		if(!i_IntersectLineNode(pRequest->m_pWorld->m_RootNode, &query))
			return;

		pNode = query.m_pNodeHit;
		DoObjectCollisionResponse(g_pRequest->m_pCollisionInfo, pInfo, pRequest->m_pObject,
			g_pRequest->m_pWorld->m_WorldModels[g_pRequest->m_iWorldObj], pNode);

		if(pRequest->m_bSlide)
		{
			t = 0.1f - dist;
			pInfo->m_FinalPos.x += pNode->m_pPlane->m_Normal.x * t;
			pInfo->m_FinalPos.y += pNode->m_pPlane->m_Normal.y * t;
			pInfo->m_FinalPos.z += pNode->m_pPlane->m_Normal.z * t;
		}
		else
		{
			VEC_SUB(move, pInfo->m_FinalPos, pRequest->m_OriginalPos);
			pPlane = pNode->m_pPlane;
			t = ((pPlane->m_Dist + 0.1f) - VEC_DOT(pPlane->m_Normal, pRequest->m_OriginalPos)) /
				VEC_DOT(move, pPlane->m_Normal);
			VEC_ADDSCALED(pInfo->m_FinalPos, pRequest->m_OriginalPos, move, t);
		}

		pInfo->m_nHits++;
	}

	if(g_DebugLevel > 0)
	{
		dsi_PrintToConsole("Error: (point) physics recursed infinitely on a %s",
			pRequest->m_pAbstract->GetObjectClassName(pRequest->m_pObject));
	}
}


// Client 0x4129b0, server 0x1000290e.
// NEAR: server frame slots only (pOldRequest/pOldInfo swapped, x and y
// in the parameter slots). Client: same size; the frame is 4 bytes
// larger, the order of the zero stores to pInfo and of two loads
// differs. The error path has its own restore and return (retail
// Client 0x412d8c has a second epilogue).
// In both images retail puts x and y in the slots of oldP0 (their live
// ranges do not overlap). Tried: the order of the declarations, oldP0
// in the stair step block, x, y and z in the else block.
void CollideWithWorld(CollideRequest *pRequest, CollideInfo *pInfo)
{
	CollideInfo *pOldInfo;
	CollideRequest *pOldRequest;
	Counter cnt;
	DVector oldP0, boxMax, boxMin;
	CollideRequest request;
	WorldBsp *pWorld;
	DDWORD oldHits;
	int i, x, y, z;

	g_nClipPolyCalls = g_SetupBoxTicks = g_ClipPolyTicks = g_PushTicks = 0;
	g_IntersectTicks = g_nSphereTests = g_nNodesVisited = 0;
	cnt_StartCounter(cnt);

	request = *pRequest;
	pOldRequest = g_pRequest;
	g_pRequest = &request;
	pOldInfo = g_pInfo;
	g_pInfo = pInfo;

	pInfo->m_vForce.x = pInfo->m_vForce.y = pInfo->m_vForce.z = 0.0f;
	pInfo->m_pStandingOn = DNULL;
	pInfo->m_nHits = 0;
	pInfo->m_VelOffset.x = pInfo->m_VelOffset.y = pInfo->m_VelOffset.z = 0.0f;

	if(pRequest->m_pObject->m_Flags & FLAG_POINTCOLLIDE)
	{
		DoPointCollision(pRequest, pInfo);
		g_pRequest = pOldRequest;
	}
	else
	{
		g_nPushPlanes = 0;
		VEC_COPY(g_P0, pRequest->m_OriginalPos);
		VEC_COPY(g_P1, pRequest->m_NewPos);
		g_Offset.z = g_Offset.y = g_Offset.x = 0.0f;

		// Find the PBlock.
		pWorld = g_pRequest->m_pWorld;
		x = (int)((g_P0.x - pWorld->m_Grid.m_vOrigin.x) / pWorld->m_Grid.m_vCell.x);
		y = (int)((g_P0.y - pWorld->m_Grid.m_vOrigin.y) / pWorld->m_Grid.m_vCell.y);
		z = (int)((g_P0.z - pWorld->m_Grid.m_vOrigin.z) / pWorld->m_Grid.m_vCell.z);

		if(x < 0) x = 0; else if(x > (int)pWorld->m_Grid.m_nCountX-1) x = pWorld->m_Grid.m_nCountX-1;
		if(y < 0) y = 0; else if(y > (int)pWorld->m_Grid.m_nCountY-1) y = pWorld->m_Grid.m_nCountY-1;
		if(z < 0) z = 0; else if(z > (int)pWorld->m_Grid.m_nCountZ-1) z = pWorld->m_Grid.m_nCountZ-1;

		if(x >= 0 && y >= 0 && z >= 0)
		{
			g_pPBlock = &pWorld->m_Grid.m_pCells[z*pWorld->m_Grid.m_nSliceStride + y*pWorld->m_Grid.m_nCountX + x];

			// Step up stairs.
			if(pRequest->m_bStairStep)
			{
				g_Offset.y = -(pRequest->m_Dims.y * 0.75f);
				g_pRequest->m_Dims.x = pRequest->m_Dims.x;
				g_pRequest->m_Dims.y = pRequest->m_Dims.y;
				g_pRequest->m_Dims.z = pRequest->m_Dims.z;
				g_pRequest->m_Dims.y *= 0.25f;

				VEC_COPY(oldP0, g_P0);
				SetupStairStepBox(&boxMin, &boxMax);
				StairStep(g_pPBlock->m_Unknown_0x6, pInfo);
				VEC_COPY(g_P0, oldP0);

				g_Offset.y = pRequest->m_Dims.y * 0.25f;
				g_pRequest->m_Dims.x = pRequest->m_Dims.x;
				g_pRequest->m_Dims.y = pRequest->m_Dims.y;
				g_pRequest->m_Dims.z = pRequest->m_Dims.z;
				g_pRequest->m_Dims.y *= 0.75f;
			}

			g_BoxRadius = VEC_MAG(g_pRequest->m_Dims) + 0.01f;

			for(i=0; i < MAX_PHYSICS_ITERATIONS; i++)
			{
				oldHits = pInfo->m_nHits;

				if(SetupBox())
					CollideBoxWithTree(g_pPBlock->m_Unknown_0x6, pInfo, i > 0);

				if(oldHits == pInfo->m_nHits)
					break;
			}

			if(i == MAX_PHYSICS_ITERATIONS)
			{
				if(g_DebugLevel > 0)
				{
					dsi_PrintToConsole("Error: physics recursed infinitely on a %s",
						g_pRequest->m_pAbstract->GetObjectClassName(pRequest->m_pObject));
				}

				VEC_COPY(g_P1, g_P0);
			}

			VEC_COPY(pInfo->m_FinalPos, g_P1);
		}
		else
		{
			dsi_PrintToConsole("World %s doesn't have PBlocks!", pWorld->m_WorldName);
			g_pRequest = pOldRequest;
			g_pInfo = pOldInfo;
			return;
		}

		g_pRequest = pOldRequest;
	}

	g_pInfo = pOldInfo;
}


// Sets up the box of the stair step test.
// Client 0x412dc0, server 0x10002cd3.
// NEAR: the x87 operand order of the first add (6 blocks server, 4 Client).
static void SetupStairStepBox(DVector *pMin, DVector *pMax)
{
	DVector halfDims;

	VEC_MIN(*pMin, g_P0, g_P1);
	VEC_MAX(*pMax, g_P0, g_P1);

	*pMax += g_Offset + g_pRequest->m_Dims;
	*pMin += g_Offset - g_pRequest->m_Dims;

	halfDims = (*pMax - *pMin) * 0.5f;
	g_WholeSphere.m_Center = *pMin + halfDims;
	g_WholeSphere.m_Radius = halfDims.Mag() + 1.0f;

	SetupBoxPoints(pMin, pMax);
}


// Moves the box out of all the push planes. It starts again at the first
// plane after each move, 10 moves at most.
// Client 0x413b20, server 0x100034e9.
// NEAR: same size; the operand order of one product and the frame slots.
// At the end retail loads g_P1 first in "g_P1 += move"; ours loads move
// first. VEC_ADD for "pts[j] += move" is worse. Tried (srv-near-5):
// VEC_DOT of the normal and of the point in place of DIST_TO_PLANE
// (one block more in each), g_P1 += move, g_P1 = g_P1 + move,
// g_P1 = move + g_P1 (worse), VEC_ADD(g_P1, move, g_P1) and three
// component += (no change).
inline void PushOutOfPlanes()
{
	DVector center, move;
	DVector pts[NUM_BOX_POINTS];
	DPlane *pPlane;
	float dist, minDist;
	int i, j, nPushes;

	VEC_ADD(center, g_Offset, g_P1);

	VEC_SET(pts[0], center.x + g_pRequest->m_Dims.x, center.y + g_pRequest->m_Dims.y, center.z + g_pRequest->m_Dims.z);
	VEC_SET(pts[1], center.x - g_pRequest->m_Dims.x, center.y + g_pRequest->m_Dims.y, center.z + g_pRequest->m_Dims.z);
	VEC_SET(pts[2], center.x - g_pRequest->m_Dims.x, center.y + g_pRequest->m_Dims.y, center.z - g_pRequest->m_Dims.z);
	VEC_SET(pts[3], center.x + g_pRequest->m_Dims.x, center.y + g_pRequest->m_Dims.y, center.z - g_pRequest->m_Dims.z);
	VEC_SET(pts[4], center.x + g_pRequest->m_Dims.x, center.y - g_pRequest->m_Dims.y, center.z + g_pRequest->m_Dims.z);
	VEC_SET(pts[5], center.x - g_pRequest->m_Dims.x, center.y - g_pRequest->m_Dims.y, center.z + g_pRequest->m_Dims.z);
	VEC_SET(pts[6], center.x - g_pRequest->m_Dims.x, center.y - g_pRequest->m_Dims.y, center.z - g_pRequest->m_Dims.z);
	VEC_SET(pts[7], center.x + g_pRequest->m_Dims.x, center.y - g_pRequest->m_Dims.y, center.z - g_pRequest->m_Dims.z);

	nPushes = 0;
	for(i=0; i < g_nPushPlanes && nPushes < 10; i++)
	{
		pPlane = &g_PushPlanes[i].m_Plane;

		minDist = 1e37f;
		for(j=0; j < NUM_BOX_POINTS; j++)
		{
			dist = DIST_TO_PLANE(pts[j], *pPlane);
			if(dist < minDist)
				minDist = dist;
		}

		if(minDist < 0.09f)
		{
			minDist = 0.1f - minDist;
			VEC_MULSCALAR(move, pPlane->m_Normal, minDist);
			VEC_ADD(g_P1, g_P1, move);

			for(j=0; j < NUM_BOX_POINTS; j++)
				pts[j] += move;

			i = -1;
			nPushes++;
		}
	}
}


// Adds a plane to the push planes and pushes the box out of all of them.
// Client: in CollideBoxWithTree. Server 0x10003401.
inline void PushBack(DPlane *pPlane, DPlane *pID, float amount)
{
	DVector move;
	int i;

	CountAdder cntAdd(&g_PushTicks);

	move = pPlane->m_Normal * (amount + 0.1f);
	g_P1 += move;

	if(g_nPushPlanes < MAX_PUSH_PLANES)
	{
		if(pID)
		{
			for(i=0; i < g_nPushPlanes; i++)
			{
				if(g_PushPlanes[i].m_pID == pID)
					return;
			}
		}

		g_PushPlanes[g_nPushPlanes].m_Plane.m_Normal.x = pPlane->m_Normal.x;
		g_PushPlanes[g_nPushPlanes].m_Plane.m_Normal.y = pPlane->m_Normal.y;
		g_PushPlanes[g_nPushPlanes].m_Plane.m_Normal.z = pPlane->m_Normal.z;
		g_PushPlanes[g_nPushPlanes].m_Plane.m_Dist = pPlane->m_Dist;
		g_PushPlanes[g_nPushPlanes].m_pID = pID;
		g_nPushPlanes++;

		if(g_nPushPlanes > 1)
			PushOutOfPlanes();
	}
}


// Moves the end point back along the move until the box touches the plane
// (amount is the distance of the box from the plane at the end point).
// Client: in CollideBoxWithTree. Server 0x100036a1.
inline void SlideBack(DPlane *pPlane, DPlane *pID, float amount)
{
	DVector move;
	float startDist, t;
	int i;

	VEC_SUB(move, g_P1, g_P0);
	startDist = amount - VEC_DOT(move, pPlane->m_Normal);
	t = -(startDist / (amount - startDist));
	VEC_MULSCALAR(g_P1, move, t);
	VEC_ADD(g_P1, g_P0, g_P1);

	if(g_nPushPlanes < MAX_PUSH_PLANES)
	{
		if(pID)
		{
			for(i=0; i < g_nPushPlanes; i++)
			{
				if(g_PushPlanes[i].m_pID == pID)
					return;
			}
		}

		g_PushPlanes[g_nPushPlanes].m_Plane.m_Normal.x = pPlane->m_Normal.x;
		g_PushPlanes[g_nPushPlanes].m_Plane.m_Normal.y = pPlane->m_Normal.y;
		g_PushPlanes[g_nPushPlanes].m_Plane.m_Normal.z = pPlane->m_Normal.z;
		g_PushPlanes[g_nPushPlanes].m_Plane.m_Dist = pPlane->m_Dist;
		g_PushPlanes[g_nPushPlanes].m_pID = pID;
		g_nPushPlanes++;

		if(g_nPushPlanes > 1)
			PushOutOfPlanes();
	}
}


// The box hits the polygon of pNode on the way to the back side. FALSE if
// the box does not move after the response.
// Client: in CollideBoxWithTree. Server 0x10003357.
inline int HandleHit(Node *pNode, CollideInfo *pInfo, ClassifyPoints *pClassify)
{
	if(pNode->m_pPlane->m_Normal.y > 0.01f)
	{
		if(!g_pInfo->m_pStandingOn ||
			g_pInfo->m_pStandingOn->m_pPlane->m_Normal.y < pNode->m_pPlane->m_Normal.y)
		{
			g_pInfo->m_pStandingOn = pNode;
		}
	}

	DoObjectCollisionResponse(g_pRequest->m_pCollisionInfo, pInfo, g_pRequest->m_pObject,
		g_pRequest->m_pWorld->m_WorldModels[g_pRequest->m_iWorldObj], pNode);
	pInfo->m_nHits++;

	// The end points must have their distances.
	if(!*pClassify[0].m_bCalcMinMax)
		ReallyClassifyPointsGeneric(&pClassify[1]);

	if(g_pRequest->m_bSlide)
		PushBack(pNode->m_pPlane, pNode->m_pPlane, -pClassify[1].min);
	else
		SlideBack(pNode->m_pPlane, pNode->m_pPlane, pClassify[1].min);

	return SetupBox();
}


// Sets the collision info of the request to the polygon of pNode.
#define SET_COLLISION_INFO(pNode) \
	{\
		g_pRequest->m_pCollisionInfo->m_Plane.m_Normal.x = (pNode)->m_pPlane->m_Normal.x;\
		g_pRequest->m_pCollisionInfo->m_Plane.m_Normal.y = (pNode)->m_pPlane->m_Normal.y;\
		g_pRequest->m_pCollisionInfo->m_Plane.m_Normal.z = (pNode)->m_pPlane->m_Normal.z;\
		g_pRequest->m_pCollisionInfo->m_Plane.m_Dist = (pNode)->m_pPlane->m_Dist;\
		g_pRequest->m_pCollisionInfo->m_hObject = g_pRequest->m_pWorld->m_WorldModels[g_pRequest->m_iWorldObj];\
		g_pRequest->m_pCollisionInfo->m_hPoly = NODE_TO_HPOLY(pNode);\
	}


// Walks the PBlock tree of the world with the moving box.
// Client 0x413270, server 0x10002eb8.
// The classify setup is in the 3.x order (points, the chained
// m_bCalcMinMax, spheres): the server stores are then as retail.
// The push direction is a local of its own (vPush), not pos: with it
// the server copy adds the push to g_P1 as retail (srv-near-5).
// NEAR (Client only): the same instructions. In the inline SlideBack
// retail loads move.y and move.z and multiplies by t (fld move; fmul
// t); ours loads t first (2 pairs). Tried (srv-near-5) in SlideBack:
// t * (move.x), (move.x) * t and move.x * (t) (no change); t as an
// array (no change); the products in z y x order and g_P1 = move * t
// (worse, and the server SlideBack changes). Tried before
// (srv-near-4): g_P1 += pos (Client worse), *&pos as the operand,
// VEC_ADD(g_P1, pos, g_P1) and parentheses (no change).
static int CollideBoxWithTree(D_WORD iNode, CollideInfo *pInfo, int bPushBack)
{
	D_WORD nodeStack[1000];
	D_WORD *pStack;
	ClassifyPoints classify[2];
	DDWORD bCalcMinMax;
	DVector pos, move, vPush;
	D_WORD *pEntry;
	Node *pNode;
	float dot;
	int side1, side;
	DDWORD i;

	CountAdder cntAdd(&g_IntersectTicks);

	VEC_ADD(pos, g_P0, g_Offset);
	classify[0].m_pPoints = g_MovePts[0];
	classify[1].m_pPoints = g_MovePts[1];
	classify[0].m_bCalcMinMax = classify[1].m_bCalcMinMax = &bCalcMinMax;
	classify[0].m_pSphere = &g_StartSphere;
	classify[1].m_pSphere = &g_EndSphere;

	VEC_SUB(classify[0].m_MinPos, pos, g_pRequest->m_Dims);
	VEC_ADD(classify[0].m_MaxPos, pos, g_pRequest->m_Dims);

	VEC_ADD(pos, g_P1, g_Offset);
	VEC_SUB(classify[1].m_MinPos, pos, g_pRequest->m_Dims);
	VEC_ADD(classify[1].m_MaxPos, pos, g_pRequest->m_Dims);

	pStack = nodeStack;
	for(;;)
	{
		while(iNode == 0xFFFE || iNode == 0xFFFF)
		{
			if(pStack == nodeStack)
				return TRUE;

			--pStack;
			iNode = *pStack;
		}

		++g_nNodesVisited;
		pEntry = &g_pPBlock->m_pData[iNode*3];
		pNode = &g_pRequest->m_pWorld->m_Nodes[pEntry[0]];

		dot = DIST_TO_PLANE(g_WholeSphere.m_Center, *pNode->m_pPlane);
		if(dot > g_WholeSphere.m_Radius)
		{
			iNode = pEntry[2];
			continue;
		}
		else if(dot < -g_WholeSphere.m_Radius)
		{
			iNode = pEntry[1];
			continue;
		}

		bCalcMinMax = TRUE;
		classify[0].m_pPlane = classify[1].m_pPlane = pNode->m_pPlane;
		i = g_ClassifyFns[pNode->m_PlaneType](&classify[0]);
		side1 = g_ClassifyFns[pNode->m_PlaneType](&classify[1]);

		if(i == side1)
		{
			if(i == Intersect)
			{
				if(ClipPolyIntoBox(pNode->m_pPoly))
				{
					if(bPushBack)
					{
						// Push the end point back until the box is out of the polygon.
						VEC_SUB(move, g_P1, g_P0);
						VEC_NEGATE(vPush, move);
						VEC_NORM(vPush);
						VEC_ADD(vPush, vPush, pNode->m_pPlane->m_Normal);

						DoObjectCollisionResponse(g_pRequest->m_pCollisionInfo, pInfo, g_pRequest->m_pObject,
							g_pRequest->m_pWorld->m_WorldModels[g_pRequest->m_iWorldObj], pNode);
						pInfo->m_nHits++;

						for(i=0; i < MAX_INTERSECT_PUSHBACK_ITERATIONS; i++)
						{
							if(!ClipPolyIntoBox(pNode->m_pPoly))
								break;

							VEC_ADD(g_P1, g_P1, vPush);
							if(!SetupBox())
								return FALSE;
						}

						if(i == MAX_INTERSECT_PUSHBACK_ITERATIONS)
						{
							VEC_COPY(g_P1, g_P0);
							return FALSE;
						}
					}
					else
					{
						SET_COLLISION_INFO(pNode);
						pInfo->m_nHits++;
					}
				}

				// Go to the side of the start point first.
				side = DIST_TO_PLANE(g_P0, *pNode->m_pPlane) > -0.001f;
				*pStack = pEntry[!side + 1];
				++pStack;
				iNode = pEntry[side + 1];
			}
			else
			{
				iNode = pEntry[i + 1];
			}
		}
		else if(i == FrontSide && ClipPolyIntoBox(pNode->m_pPoly))
		{
			if(!HandleHit(pNode, pInfo, classify))
				return FALSE;

			iNode = pEntry[2];
		}
		else
		{
			// Go to the side of the start point first.
			side = DIST_TO_PLANE(g_P0, *pNode->m_pPlane) > -0.001f;
			*pStack = pEntry[!side + 1];
			++pStack;
			iNode = pEntry[side + 1];
		}
	}
}


// Moves the box up onto the floor polygons that it hits (the box is the
// lower part of the object).
// Client 0x413d30, server 0x100037b5.
// The velocity sum is made only after the polygon and normal tests (a
// separate if and a hit flag), the distance of the points is VEC_DOT
// of the plane normal (not DIST_TO_PLANE of *pNode->m_pPlane), and the
// front-side test has an empty arm that goes to the shared
// iNode = pEntry[2] (srv-near-5).
// NEAR: server 733 of 732 bytes, 2 blocks: retail puts the empty
// front-side arm (fstp; jmp) in line, ours after the function body.
// Client 813 of 825 bytes, 8 blocks (13 before). Tried (srv-near-5):
// the velocity sum through DVector::Dot of an operator+ temporary, or
// in a comma expression (worse); nested ifs with the push written two
// times (Client worse); if (dot <= radius) around the rest (as the
// empty arm). The front-side arm with iNode = pEntry[2]; continue
// gives server 735 bytes, Client 7 blocks.
static void StairStep(D_WORD iNode, CollideInfo *pInfo)
{
	D_WORD nodeStack[1000];
	D_WORD *pStack;
	DVector boxMin, boxMax, move, vel;
	D_WORD *pEntry;
	Node *pNode;
	float dot, dist, minDist;
	int i;
	DDWORD bHit;

	pStack = nodeStack;
	for(;;)
	{
		while(iNode == 0xFFFE || iNode == 0xFFFF)
		{
			if(pStack == nodeStack)
				return;

			--pStack;
			iNode = *pStack;
		}

		pEntry = &g_pPBlock->m_pData[iNode*3];
		pNode = &g_pRequest->m_pWorld->m_Nodes[pEntry[0]];

		dot = DIST_TO_PLANE(g_WholeSphere.m_Center, *pNode->m_pPlane);
		if(dot > g_WholeSphere.m_Radius)
		{
			// To the front side (at the end of the loop).
		}
		else if(dot < -g_WholeSphere.m_Radius)
		{
			iNode = pEntry[1];
			continue;
		}
		else
		{
			if(pNode->m_pPoly && pNode->m_pPlane->m_Normal.y > 0.3f)
			{
				VEC_ADD(vel, g_pRequest->m_pObject->m_Velocity, g_pInfo->m_VelOffset);
				bHit = VEC_DOT(vel, pNode->m_pPlane->m_Normal) <= 0.0f && ClipPolyIntoBox(pNode->m_pPoly);
			}
			else
			{
				bHit = FALSE;
			}

			if(bHit)
			{
				minDist = 500.0f;
				pInfo->m_nHits++;
				SET_COLLISION_INFO(pNode);

				for(i=0; i < 4; i++)
				{
					dist = VEC_DOT(pNode->m_pPlane->m_Normal, g_MovePts[1][i]) - pNode->m_pPlane->m_Dist;
					if(dist < minDist)
						minDist = dist;
				}

				if(minDist < 0.0f)
				{
					if(pNode->m_pPlane->m_Normal.y > 0.9f)
					{
						DoObjectCollisionResponse(g_pRequest->m_pCollisionInfo, pInfo, g_pRequest->m_pObject,
							g_pRequest->m_pWorld->m_WorldModels[g_pRequest->m_iWorldObj], pNode);
					}

					VEC_MULSCALAR(move, pNode->m_pPlane->m_Normal, -minDist);
					VEC_ADD(g_P0, g_P0, move);
					VEC_ADD(g_P1, g_P1, move);
					SetupStairStepBox(&boxMin, &boxMax);
					g_pInfo->m_pStandingOn = pNode;
				}
			}
			else
			{
				*pStack = pEntry[1];
				++pStack;
			}
		}

		iNode = pEntry[2];
	}
}


// ------------------------------------------------------------------ //
// The collision response.
// ------------------------------------------------------------------ //

// The velocity change and the force that stop pObj at the plane. FALSE if
// the object does not move into the plane.
// Client: in DoObjectCollisionResponse. Server 0x10003b6a.
// NEAR (server copy): the x87 stack of the -0.05 push (5 blocks).
// VEC_MULSCALAR(temp, pPlane->m_Normal, -0.05f) makes the server copy
// identical, but then the Client copy in DoObjectCollisionResponse is
// near (the order of the fadd operands). Tried also: an initialized
// local, temp *= -0.05f, operator+=, VEC_ADDSCALED, a second local
// (frictionZone, the 3.x name) with each of these, VEC_ADD with the
// operands swapped, the full 3.x form; none fits both.
inline int CalculateCollisionResponse(LTObject *pObj, DVector *pVel, DPlane *pPlane,
	DVector *pVelOffset, DVector *pForce)
{
	DVector temp;
	float dot;

	dot = VEC_DOT(*pVel, pPlane->m_Normal);
	if(dot < 0.0f)
	{
		VEC_MULSCALAR(*pVelOffset, pPlane->m_Normal, -dot);

		temp = *pVelOffset * IMPULSE_TIME_CONSTANT;
		VEC_MULSCALAR(*pForce, temp, pObj->m_Mass);

		// Push it a little away from the plane.
		temp = pPlane->m_Normal * -0.05f;
		VEC_ADD(*pVelOffset, *pVelOffset, temp);
		return TRUE;
	}

	return FALSE;
}


// Client 0x414070, server 0x10003a91.
void DoObjectCollisionResponse(CollisionInfo *pCollisionInfo, CollideInfo *pInfo,
	LTObject *pObj, LTObject *pWorldObj, Node *pNode)
{
	DVector vel, velOffset, force;

	pCollisionInfo->m_Plane.m_Normal.x = pNode->m_pPlane->m_Normal.x;
	pCollisionInfo->m_Plane.m_Normal.y = pNode->m_pPlane->m_Normal.y;
	pCollisionInfo->m_Plane.m_Normal.z = pNode->m_pPlane->m_Normal.z;
	pCollisionInfo->m_Plane.m_Dist = pNode->m_pPlane->m_Dist;
	pCollisionInfo->m_hObject = pWorldObj;
	pCollisionInfo->m_hPoly = NODE_TO_HPOLY(pNode);

	VEC_ADD(vel, pObj->m_Velocity, pInfo->m_VelOffset);
	if(CalculateCollisionResponse(pObj, &vel, pNode->m_pPlane, &velOffset, &force))
	{
		if(pObj->m_Flags & FLAG_TOUCH_NOTIFY)
			pInfo->m_vForce += force;

		pObj->m_InternalFlags |= IFLAG_APPLYPHYSICS;
		pInfo->m_VelOffset += velOffset;
	}
}


// The response of two objects that hit each other: each one stops at the
// plane (if its blocking priority is not higher), and each one with
// FLAG_TOUCH_NOTIFY gets the force.
// Client 0x414220, server 0x10003c2e.
// The dot products and the velocity changes are arrays (the 3.x form):
// with two scalar locals the compiler puts them in parameter slots.
void DoInterObjectCollisionResponse(MoveAbstract *pAbstract, LTObject *pObj1,
	LTObject *pObj2, DVector *pPlane, float fPlaneDist)
{
	CollisionInfo *pCollisionInfo;
	float vDotN[2], forceMagSqr, forceMag;
	DVector velOffset[2], diff, temp;

	pCollisionInfo = pAbstract->GetCollisionInfo();

	vDotN[0] = VEC_DOT(pObj1->m_Velocity, *pPlane);
	VEC_MULSCALAR(velOffset[0], *pPlane, -vDotN[0]);

	VEC_NEGATE(temp, *pPlane);
	vDotN[1] = VEC_DOT(temp, pObj2->m_Velocity);
	VEC_MULSCALAR(velOffset[1], temp, -vDotN[1]);

	VEC_COPY(pCollisionInfo->m_Plane.m_Normal, *pPlane);
	pCollisionInfo->m_Plane.m_Dist = fPlaneDist;
	pCollisionInfo->m_hPoly = 0;

	// The force of the hit.
	VEC_SUB(diff, velOffset[0], velOffset[1]);
	VEC_MULSCALAR(temp, diff, (pObj1->m_Mass + pObj2->m_Mass) * IMPULSE_TIME_CONSTANT);
	forceMagSqr = VEC_MAGSQR(temp);
	forceMag = (float)sqrt(forceMagSqr);

	if((pObj1->m_Flags & FLAG_TOUCH_NOTIFY) && forceMagSqr >= pObj1->m_ForceIgnoreLimitSqr)
		pAbstract->DoTouchNotify(pObj1, pObj2, velOffset[0], forceMag);

	if((pObj2->m_Flags & FLAG_TOUCH_NOTIFY) && forceMagSqr >= pObj2->m_ForceIgnoreLimitSqr)
		pAbstract->DoTouchNotify(pObj2, pObj1, velOffset[1], -forceMag);

	if(vDotN[0] < 0.0f && pObj1->m_BPriority <= pObj2->m_BPriority)
	{
		VEC_ADD(pObj1->m_Velocity, pObj1->m_Velocity, velOffset[0]);
		pObj1->m_InternalFlags |= IFLAG_APPLYPHYSICS;
	}

	if(vDotN[1] < 0.0f && pObj2->m_BPriority <= pObj1->m_BPriority)
	{
		VEC_ADD(pObj2->m_Velocity, pObj2->m_Velocity, velOffset[1]);
		pObj2->m_InternalFlags |= IFLAG_APPLYPHYSICS;
	}
}
