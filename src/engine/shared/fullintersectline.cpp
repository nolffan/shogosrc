//------------------------------------------------------------------
//
//	FILE	  : fullintersectline.cpp
//
//	PURPOSE	  : IntersectSegment: a segment against the world BSP, the
//              world models and the objects. ClientDE::IntersectSegment
//              and ServerDE::IntersectSegment call i_IntersectSegment.
//
//	NOTE	  : In both binaries. Client.exe 0x422d80..0x4243cb,
//              server.dll 0x1000b6d5..0x1000cb5d. SPLIT.md gave this
//              range to game_serialize.cpp; the name is from the
//              LithTech 3.x engine (world/src/fullintersectline.cpp),
//              which also turns the optimizer off for this file.
//              The retail code of this file has no optimization in
//              both binaries (ebp frames, each value through memory).
//              Blood II's engine has the same code.
//
//------------------------------------------------------------------

// The retail code of this file is not optimized. The pragma comes
// before the includes: the out-of-line copies of the inline functions
// of the headers (MatVMul_H, ...) are not optimized either.
#pragma optimize("gty", off)

// Includes....
#include "bdefs.h"
#include "de_objects.h"
#include "de_world.h"
#include "counter.h"
#include "object_bank.h"


// sqrt is a call, not the intrinsic.
#pragma function(sqrt)


// Defined in other files (to headers at integration)

	// lasm.cpp (as in collision.cpp).
	struct LineQuery						// name ours
	{
		DVector		*m_pP0;							// +0x00
		DVector		*m_pP1;							// +0x04
		DVector		*m_pIntersectPt;				// +0x08
		void		(*m_pCallback)(Node *pNode);	// +0x0c
		Node		*m_pNodeHit;					// +0x10 the output
	};

	Node*	i_IntersectLine(Node *pRoot, DVector *pPoint1, DVector *pPoint2,
		DVector *pIPos, DPlane *pIPlane, void (*fn)(Node *pNode));	// Client 0x42f840, server 0x10011206
	int		i_IntersectLineNode(Node *pRoot, LineQuery *pQuery);		// Client 0x42fb10, server 0x10011447

	// servermgr.cpp (the ShowTicks counters).
	extern DDWORD	g_Ticks_Intersect;		// Client 0x48c69c, server 0x1004e544
	extern DDWORD	g_nIntersectCalls;		// Client 0x48c6a0, server 0x1004e548

	// The DLink bank (the 3.x g_DLinkBank; servermgr.h has it too).
	// Client 0x48a878 (clientde_impl.cpp), server 0x1004e550
	// (servermgr.cpp).
	extern ObjectBank<DLink> g_DLinkBank;


// Defines....

// The object is a world model (OT_WORLDMODEL or OT_CONTAINER).
inline DBOOL HasWorldModel(LTObject *pObj)
{
	return pObj->m_ObjectType == OT_WORLDMODEL || pObj->m_ObjectType == OT_CONTAINER;
}

// The object has server data (it is a server object).
inline BOOL IsServerObject(LTObject *pObj)
{
	return pObj->sd != 0;
}

#define FIL_DISTSQR(a, b) \
	(((a).x-(b).x)*((a).x-(b).x) + ((a).y-(b).y)*((a).y-(b).y) + ((a).z-(b).z)*((a).z-(b).z))


// Get the intersection point and see if it's inside the other dimensions.
// RETAIL BUG: the macro sets the plane normal on the X axis and the
// plane distance from min.x for all six faces. For a Y or Z face of the
// box, the plane of the intersection is wrong.
#ifdef LITHTECH_MODERN
// M-B47: the normal is on the axis of the face (coord0).
#define DO_PLANE_TEST(planeCoord, coord0, coord1, coord2, normalDirection) \
	t = (planeCoord - pPoint1->coord0) / (pPoint2->coord0 - pPoint1->coord0);\
	testCoords[0] = pPoint1->coord1 + ((pPoint2->coord1 - pPoint1->coord1) * t);\
	if (testCoords[0] > pObj->m_MinBox.coord1 && testCoords[0] < pObj->m_MaxBox.coord1)\
	{\
		testCoords[1] = pPoint1->coord2 + ((pPoint2->coord2 - pPoint1->coord2) * t);\
		if (testCoords[1] > pObj->m_MinBox.coord2 && testCoords[1] < pObj->m_MaxBox.coord2)\
		{\
			pIntersectPt->coord0 = planeCoord;\
			pIntersectPt->coord1 = testCoords[0];\
			pIntersectPt->coord2 = testCoords[1];\
			pIntersectPlane->m_Normal.coord0 = normalDirection;\
			pIntersectPlane->m_Normal.coord1 = 0.0f;\
			pIntersectPlane->m_Normal.coord2 = 0.0f;\
			pIntersectPlane->m_Dist = planeCoord * normalDirection;\
			return TRUE;\
		}\
	}
#else
#define DO_PLANE_TEST(planeCoord, coord0, coord1, coord2, normalDirection) \
	t = (planeCoord - pPoint1->coord0) / (pPoint2->coord0 - pPoint1->coord0);\
	testCoords[0] = pPoint1->coord1 + ((pPoint2->coord1 - pPoint1->coord1) * t);\
	if (testCoords[0] > pObj->m_MinBox.coord1 && testCoords[0] < pObj->m_MaxBox.coord1)\
	{\
		testCoords[1] = pPoint1->coord2 + ((pPoint2->coord2 - pPoint1->coord2) * t);\
		if (testCoords[1] > pObj->m_MinBox.coord2 && testCoords[1] < pObj->m_MaxBox.coord2)\
		{\
			pIntersectPt->coord0 = planeCoord;\
			pIntersectPt->coord1 = testCoords[0];\
			pIntersectPt->coord2 = testCoords[1];\
			pIntersectPlane->m_Normal.x = normalDirection;\
			pIntersectPlane->m_Normal.y = 0.0f;\
			pIntersectPlane->m_Normal.z = 0.0f;\
			pIntersectPlane->m_Dist = pObj->m_MinBox.x * normalDirection;\
			return TRUE;\
		}\
	}
#endif


// Just sets up the current 'closest object'.
#define USE_THIS_OBJECT(pServerObj, distSqr, plane, intersectionPt, hPoly) \
	g_IntersectionBestDistSqr = distSqr;\
	g_pIntersection = pServerObj;\
	g_IntersectionPlane.m_Normal.x = plane.m_Normal.x;\
	g_IntersectionPlane.m_Normal.y = plane.m_Normal.y;\
	g_IntersectionPlane.m_Normal.z = plane.m_Normal.z;\
	g_IntersectionPlane.m_Dist = plane.m_Dist;\
	g_IntersectionPos.x = intersectionPt.x;\
	g_IntersectionPos.y = intersectionPt.y;\
	g_IntersectionPos.z = intersectionPt.z;\
	g_hWorldPoly = hPoly;


// Globals...

typedef void (*FindIntersectionsFn)(WorldBsp *pWorldBsp, Node **pNodeIntersectionPtr,
	DVector *pIntersectionPosPtr, float *pDistSqrPtr, HPOLY *hWorldPoly,
	DVector *pPoint1, DVector *pPoint2, BOOL bWorldModel);

static FindIntersectionsFn g_FindIntersectionsFn;	// Client 0x48b290, server 0x1004de90

// The object test of each BSP node on the segment (the server or the
// client objects).
static void (*g_ObjectNodeFn)(Node *pNode);			// Client 0x48b2a4

// The current query.
static IntersectQuery	*g_pCurQuery;				// Client 0x48b2cc
static int				g_bProcessNonSolid;			// Client 0x48b2c8

// The world models that the segment can hit (DLinks, m_pData is the
// object). They are tested after the world.
static DLink			*g_pWorldModelList;			// Client 0x48b2d0

// The world intersection.
static Node				*g_pWorldIntersection;		// Client 0x48b2c4
static DVector			g_WorldIntersectionPos;		// Client 0x48b2d8
static float			g_WorldIntersectionDistSqr;	// Client 0x48b2e4

// The current best object intersection (0 if none).
static LTObject			*g_pIntersection;			// Client 0x48b2ec
static float			g_IntersectionBestDistSqr;	// Client 0x48b2e8
static DPlane			g_IntersectionPlane;		// Client 0x48b2f0
static DVector			g_IntersectionPos;			// Client 0x48b2b8
static HPOLY			g_hWorldPoly;				// Client 0x48b304

// The direction of the segment (normalized) and the direction / V.V.
// One declaration: the retail object has 4 static initializers.
static DVector			g_V, g_VTimesInvVV;			// Client 0x48b298, 0x48b2a8
static float			g_VPTimesInvVV;				// Client 0x48b300
static float			g_LineLen;					// Client 0x48b2d4



// The functions are in the retail order (the code is not optimized, so
// the order of the definitions is the order in the image).
static void i_ServerNodeFn(Node *pNode);
static void i_HandlePossibleIntersection(DVector *pPoint1, DVector *pPoint2, LTObject *pObj);
static BOOL i_BoundingBoxTest(DVector *pPoint1, DVector *pPoint2, LTObject *pObj,
	DVector *pIntersectPt, DPlane *pIntersectPlane);
static BOOL i_QuickSphereTest(DVector *pPoint1, DVector *pPoint2, LTObject *pObj);
static void i_ClientNodeFn(Node *pNode);
static void i_FindIntersectionsHPoly(WorldBsp *pWorldBsp, Node **pNodeIntersectionPtr,
	DVector *pIntersectionPosPtr, float *pDistSqrPtr, HPOLY *hWorldPoly,
	DVector *pPoint1, DVector *pPoint2, BOOL bWorldModel);
static void i_FindIntersections(WorldBsp *pWorldBsp, Node **pNodeIntersectionPtr,
	DVector *pIntersectionPosPtr, float *pDistSqrPtr, HPOLY *hWorldPoly,
	DVector *pPoint1, DVector *pPoint2, BOOL bWorldModel);
static void i_TestWorldModels();
static void i_FreeWorldModelList(DLink *pList);


// bServer selects the objects (server or client) and the world model
// object that a world hit gives. Client 0x422dbc, server 0x1000b711.
// NEAR: the same instructions; only the frame slots of the locals are
// different. VC's unoptimized code puts the locals in the frame in the
// order of a hash of their names; the retail names are not known.
// The frame has 12 bytes more (0x30) than the known locals: dirVec is
// a guess (the 3.x comments name a dirVec).
BOOL i_IntersectSegment(IntersectQuery *pQuery, IntersectInfo *pInfo, WorldBsp *pWorldBsp, BOOL bServer)
{
	Counter cCounter;
	WorldBsp *pBsp;
	DVector dirVec;
	float InvVV, VP, testMag, lineLen;
	HPOLY hPoly;

	++g_nIntersectCalls;
	cnt_StartCounter(cCounter);

	g_ObjectNodeFn = bServer ? i_ServerNodeFn : i_ClientNodeFn;
	pBsp = pWorldBsp;

	// Init..
	g_pWorldModelList = 0;
	g_pCurQuery = pQuery;
	g_pIntersection = 0;
	g_pWorldIntersection = 0;
	g_hWorldPoly = INVALID_HPOLY;
	g_bProcessNonSolid = !(pQuery->m_Flags & IGNORE_NONSOLID);

	// Precalculate stuff to totally accelerate i_QuickSphereTest.
	g_V.x = pQuery->m_To.x - pQuery->m_From.x;
	g_V.y = pQuery->m_To.y - pQuery->m_From.y;
	g_V.z = pQuery->m_To.z - pQuery->m_From.z;
	g_LineLen = lineLen = (float)sqrt(g_V.x*g_V.x + g_V.y*g_V.y + g_V.z*g_V.z);
	g_V.x /= g_LineLen;
	g_V.y /= g_LineLen;
	g_V.z /= g_LineLen;

	// Was it too short?
	testMag = g_V.x*g_V.x + g_V.y*g_V.y + g_V.z*g_V.z;
	if (testMag < 0.5f || testMag > 2.0f)
		return FALSE;

	VP = g_V.x*pQuery->m_From.x + g_V.y*pQuery->m_From.y + g_V.z*pQuery->m_From.z;
	InvVV = 1.0f / (g_V.x*g_V.x + g_V.y*g_V.y + g_V.z*g_V.z);
	g_VTimesInvVV.x = g_V.x * InvVV;
	g_VTimesInvVV.y = g_V.y * InvVV;
	g_VTimesInvVV.z = g_V.z * InvVV;
	g_VPTimesInvVV = VP * InvVV;

	if (pQuery->m_Flags & INTERSECT_HPOLY)
		g_FindIntersectionsFn = i_FindIntersectionsHPoly;
	else
		g_FindIntersectionsFn = i_FindIntersections;

	// Test the world (and the objects on the way), then the world models.
	g_FindIntersectionsFn(pBsp, &g_pWorldIntersection, &g_WorldIntersectionPos,
		&g_WorldIntersectionDistSqr, &hPoly, &pQuery->m_From, &pQuery->m_To, FALSE);

	i_TestWorldModels();
	i_FreeWorldModelList(g_pWorldModelList);

	g_Ticks_Intersect += cnt_EndCounter(cCounter);

	// Use the world if it is nearer than the object.
	if (g_pWorldIntersection && (!g_pIntersection || g_WorldIntersectionDistSqr < g_IntersectionBestDistSqr))
	{
		pInfo->m_Point.x = g_WorldIntersectionPos.x;
		pInfo->m_Point.y = g_WorldIntersectionPos.y;
		pInfo->m_Point.z = g_WorldIntersectionPos.z;
		pInfo->m_Plane.m_Normal.x = g_pWorldIntersection->m_pPlane->m_Normal.x;
		pInfo->m_Plane.m_Normal.y = g_pWorldIntersection->m_pPlane->m_Normal.y;
		pInfo->m_Plane.m_Normal.z = g_pWorldIntersection->m_pPlane->m_Normal.z;
		pInfo->m_Plane.m_Dist = g_pWorldIntersection->m_pPlane->m_Dist;
		pInfo->m_hObject = pWorldBsp->m_WorldModels[bServer];
		pInfo->m_SurfaceFlags = g_pWorldIntersection->m_Flags;
		pInfo->m_hPoly = hPoly;
		return TRUE;
	}
	else if (g_pIntersection)
	{
		pInfo->m_Point.x = g_IntersectionPos.x;
		pInfo->m_Point.y = g_IntersectionPos.y;
		pInfo->m_Point.z = g_IntersectionPos.z;
		pInfo->m_Plane.m_Normal.x = g_IntersectionPlane.m_Normal.x;
		pInfo->m_Plane.m_Normal.y = g_IntersectionPlane.m_Normal.y;
		pInfo->m_Plane.m_Normal.z = g_IntersectionPlane.m_Normal.z;
		pInfo->m_Plane.m_Dist = g_IntersectionPlane.m_Dist;
		pInfo->m_hObject = g_pIntersection;
		pInfo->m_SurfaceFlags = 0;
		pInfo->m_hPoly = g_hWorldPoly;
		return TRUE;
	}

	return FALSE;
}


// The object test of one BSP node: the server objects.
// Client 0x423184, server 0x1000bad9.
static void i_ServerNodeFn(Node *pNode)
{
	DLink *pHead, *pCur;
	LTObject *pObject;

	if (pNode->m_pObjNode)
	{
		pHead = &pNode->m_pObjNode->m_Objects;
		for (pCur=pHead->m_pNext; pCur != pHead; pCur=pCur->m_pNext)
		{
			pObject = (LTObject*)pCur->m_pData;

			// The server objects are first in the list.
			if (!IsServerObject(pObject))
				break;

			if ((pObject->m_Flags & (FLAG_SOLID|FLAG_RAYHIT)) || g_bProcessNonSolid)
				i_HandlePossibleIntersection(&g_pCurQuery->m_From, &g_pCurQuery->m_To, pObject);
		}
	}
}


// Tries everything it can think of to reject this object intersection.
// If it does intersect and is closer than the current best intersection
// then it replaces the current one. World models go into a list: the
// segment is tested against their BSP later.
// Client 0x42320c, server 0x1000bb61.
static void i_HandlePossibleIntersection(DVector *pPoint1, DVector *pPoint2, LTObject *pObj)
{
	DVector testPt;
	DPlane testPlane;
	float distToIntersectionSqr;
	DLink *pLink;

	// Quick sphere test.
	if (i_QuickSphereTest(pPoint1, pPoint2, pObj))
	{
		// Ok, filter if necessary.
		if (g_pCurQuery->m_FilterFn && !g_pCurQuery->m_FilterFn(pObj, g_pCurQuery->m_pUserData))
			return;

		if (i_BoundingBoxTest(pPoint1, pPoint2, pObj, &testPt, &testPlane))
		{
			// A world model goes into the list: its BSP is tested later.
			if (HasWorldModel(pObj))
			{
				pLink = g_DLinkBank.Allocate();
				pLink->m_pData = pObj;
				pLink->m_pNext = g_pWorldModelList;
				g_pWorldModelList = pLink;
				return;
			}

			distToIntersectionSqr = FIL_DISTSQR(testPt, g_pCurQuery->m_From);

			if (g_pIntersection)
			{
				if (distToIntersectionSqr < g_IntersectionBestDistSqr)
				{
					USE_THIS_OBJECT(pObj, distToIntersectionSqr, testPlane, testPt, INVALID_HPOLY);
				}
			}
			else
			{
				USE_THIS_OBJECT(pObj, distToIntersectionSqr, testPlane, testPt, INVALID_HPOLY);
			}
		}
	}
}


// Client 0x423437, server 0x1000bd46.
static BOOL i_BoundingBoxTest(DVector *pPoint1, DVector *pPoint2, LTObject *pObj,
	DVector *pIntersectPt, DPlane *pIntersectPlane)
{
	float t;
	float testCoords[2];

	// Left/Right.
	if (pPoint1->x < pObj->m_MinBox.x)
	{
		if (pPoint2->x < pObj->m_MinBox.x)
			return FALSE;

		DO_PLANE_TEST(pObj->m_MinBox.x, x, y, z, -1.0f);
	}
	else if (pPoint1->x > pObj->m_MaxBox.x)
	{
		if (pPoint2->x > pObj->m_MaxBox.x)
			return FALSE;

		DO_PLANE_TEST(pObj->m_MaxBox.x, x, y, z, 1.0f);
	}

	// Top/Bottom.
	if (pPoint1->y < pObj->m_MinBox.y)
	{
		if (pPoint2->y < pObj->m_MinBox.y)
			return FALSE;

		DO_PLANE_TEST(pObj->m_MinBox.y, y, x, z, -1.0f);
	}
	else if (pPoint1->y > pObj->m_MaxBox.y)
	{
		if (pPoint2->y > pObj->m_MaxBox.y)
			return FALSE;

		DO_PLANE_TEST(pObj->m_MaxBox.y, y, x, z, 1.0f);
	}

	// Front/Back.
	if (pPoint1->z < pObj->m_MinBox.z)
	{
		if (pPoint2->z < pObj->m_MinBox.z)
			return FALSE;

		DO_PLANE_TEST(pObj->m_MinBox.z, z, x, y, -1.0f);
	}
	else if (pPoint1->z > pObj->m_MaxBox.z)
	{
		if (pPoint2->z > pObj->m_MaxBox.z)
			return FALSE;

		DO_PLANE_TEST(pObj->m_MaxBox.z, z, x, y, 1.0f);
	}

	return FALSE;
}


// Client 0x423b15, server 0x1000c424.
static BOOL i_QuickSphereTest(DVector *pPoint1, DVector *pPoint2, LTObject *pObj)
{
	float t;
	DVector closest, vecTo;

	// Find the closest point to the line.
	t = g_VTimesInvVV.x*pObj->m_Pos.x + g_VTimesInvVV.y*pObj->m_Pos.y + g_VTimesInvVV.z*pObj->m_Pos.z - g_VPTimesInvVV;

	if (t < -pObj->m_Radius || t > (g_LineLen + pObj->m_Radius))
		return FALSE;

	// Now see if it's within range.
	closest.x = g_V.x * t + g_pCurQuery->m_From.x;
	closest.y = g_V.y * t + g_pCurQuery->m_From.y;
	closest.z = g_V.z * t + g_pCurQuery->m_From.z;

	vecTo.x = closest.x - pObj->m_Pos.x;
	vecTo.y = closest.y - pObj->m_Pos.y;
	vecTo.z = closest.z - pObj->m_Pos.z;

	return (vecTo.x*vecTo.x + vecTo.y*vecTo.y + vecTo.z*vecTo.z) < pObj->m_RadiusSqr;
}


// The object test of one BSP node: the client objects.
// Client 0x423c09, server 0x1000c518.
static void i_ClientNodeFn(Node *pNode)
{
	DLink *pHead, *pCur;
	LTObject *pObject;

	if (pNode->m_pObjNode)
	{
		pHead = &pNode->m_pObjNode->m_Objects;
		for (pCur=pHead->m_pPrev; pCur != pHead; pCur=pCur->m_pPrev)
		{
			pObject = (LTObject*)pCur->m_pData;

			// The client objects are last in the list.
			if (IsServerObject(pObject))
				break;

			if ((pObject->m_Flags & (FLAG_SOLID|FLAG_RAYHIT)) || g_bProcessNonSolid)
				i_HandlePossibleIntersection(&g_pCurQuery->m_From, &g_pCurQuery->m_To, pObject);
		}
	}
}


// Finds intersections a slower way, but fills in hWorldPoly.
// Client 0x423c8f, server 0x1000c59e.
static void i_FindIntersectionsHPoly(WorldBsp *pWorldBsp, Node **pNodeIntersectionPtr,
	DVector *pIntersectionPosPtr, float *pDistSqrPtr, HPOLY *hWorldPoly,
	DVector *pPoint1, DVector *pPoint2, BOOL bWorldModel)
{
	LineQuery query;

	query.m_pP0 = pPoint1;
	query.m_pP1 = pPoint2;
	query.m_pIntersectPt = pIntersectionPosPtr;
	query.m_pCallback = ((g_pCurQuery->m_Flags & INTERSECT_OBJECTS) && !bWorldModel) ? g_ObjectNodeFn : 0;

	if (i_IntersectLineNode(pWorldBsp->m_RootNode, &query))
	{
		*hWorldPoly = ((DDWORD)pWorldBsp->m_Index << 16) | (query.m_pNodeHit - pWorldBsp->m_Nodes);
		*pNodeIntersectionPtr = query.m_pNodeHit;
		*pDistSqrPtr = FIL_DISTSQR(g_pCurQuery->m_From, *query.m_pIntersectPt);
	}
	else
	{
		*hWorldPoly = INVALID_HPOLY;
		*pNodeIntersectionPtr = 0;
	}
}


// Client 0x423d87, server 0x1000c696.
static void i_FindIntersections(WorldBsp *pWorldBsp, Node **pNodeIntersectionPtr,
	DVector *pIntersectionPosPtr, float *pDistSqrPtr, HPOLY *hWorldPoly,
	DVector *pPoint1, DVector *pPoint2, BOOL bWorldModel)
{
	void (*fn)(Node *pNode);
	DPlane iPlane;

	fn = ((g_pCurQuery->m_Flags & INTERSECT_OBJECTS) && !bWorldModel) ? g_ObjectNodeFn : 0;

	*hWorldPoly = INVALID_HPOLY;
	*pNodeIntersectionPtr = i_IntersectLine(pWorldBsp->m_RootNode, pPoint1, pPoint2, pIntersectionPosPtr, &iPlane, fn);
	if (*pNodeIntersectionPtr)
	{
		*pDistSqrPtr = FIL_DISTSQR(*pPoint1, *pIntersectionPosPtr);
	}
}


// Tests the segment against the BSP of each world model in the list.
// Client 0x423e3c, server 0x1000c74b.
// VEC_MULSCALAR (its parenthesized scalar) gives retail's FPU order of
// planePt.
// NEAR: two frame slots (pCur and pNodeIntersection) are swapped (the
// names of the locals decide the slots).
static void i_TestWorldModels()
{
	Node *pNodeIntersection;
	DLink *pCur;
	LTObject *pObj;
	DVector planePt;
	float distToIntersectionSqr;
	DVector points[2];
	DPlane tempPlane;
	HPOLY hWorldPoly;
	WorldModelInstance *pWorldModel;
	DVector intersectionPt;

	pCur = g_pWorldModelList;
	while (pCur)
	{
		pObj = (LTObject*)pCur->m_pData;
		pWorldModel = (WorldModelInstance*)pObj;

		// Pre-rotate the endpoints for the worldmodel.
		MatVMul_H(&points[0], &pWorldModel->m_BackTransform, &g_pCurQuery->m_From);
		MatVMul_H(&points[1], &pWorldModel->m_BackTransform, &g_pCurQuery->m_To);

		g_FindIntersectionsFn(((WorldModelInstance*)pObj)->m_pWorldData->m_pWorldBsp,
			&pNodeIntersection, &intersectionPt, &distToIntersectionSqr, &hWorldPoly,
			&points[0], &points[1], TRUE);

		if (pNodeIntersection)
		{
			MatVMul_InPlace_H(&pWorldModel->m_Transform, &intersectionPt);
			distToIntersectionSqr = FIL_DISTSQR(g_pCurQuery->m_From, intersectionPt);

			if (g_pIntersection)
			{
				if (distToIntersectionSqr < g_IntersectionBestDistSqr)
				{
					VEC_MULSCALAR(planePt, pNodeIntersection->m_pPlane->m_Normal, pNodeIntersection->m_pPlane->m_Dist);
					MatVMul_3x3(&tempPlane.m_Normal, &pWorldModel->m_Transform, &pNodeIntersection->m_pPlane->m_Normal);
					tempPlane.m_Dist = tempPlane.m_Normal.x*planePt.x + tempPlane.m_Normal.y*planePt.y + tempPlane.m_Normal.z*planePt.z;

					USE_THIS_OBJECT(pObj, distToIntersectionSqr, tempPlane, intersectionPt, hWorldPoly);
				}
			}
			else
			{
				VEC_MULSCALAR(planePt, pNodeIntersection->m_pPlane->m_Normal, pNodeIntersection->m_pPlane->m_Dist);
				MatVMul_3x3(&tempPlane.m_Normal, &pWorldModel->m_Transform, &pNodeIntersection->m_pPlane->m_Normal);
				tempPlane.m_Dist = tempPlane.m_Normal.x*planePt.x + tempPlane.m_Normal.y*planePt.y + tempPlane.m_Normal.z*planePt.z;

				USE_THIS_OBJECT(pObj, distToIntersectionSqr, tempPlane, intersectionPt, hWorldPoly);
			}
		}

		pCur = pCur->m_pNext;
	}
}


// Gives the links of the world model list back to the bank.
// Client 0x42438d, server 0x1000cb1f.
static void i_FreeWorldModelList(DLink *pList)
{
	DLink *pCur, *pNext;

	pCur = pList;
	while (pCur)
	{
		pNext = pCur->m_pNext;
		sb_Free(&g_DLinkBank.m_Bank, pCur);
		pCur = pNext;
	}
}


#pragma optimize("", on)
