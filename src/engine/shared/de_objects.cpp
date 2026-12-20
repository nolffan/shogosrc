//------------------------------------------------------------------
//
//	FILE	  : de_objects.cpp
//
//	PURPOSE	  : The two end nodes of the BSP (NODE_IN, NODE_OUT), the
//              links of the objects into the object tree of the world,
//              the links of the poly grids into the leaves, and the
//              transform of the world models.
//
//	CREATED	  : Client.exe 0x41b8e0..0x41c4f4; server.dll
//              0x10007ee7..0x100088bb.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (world/src/de_nodes.cpp, de_objects.cpp) where 3.x has
//              the same function. Other names are ours.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "de_world.h"
#include "de_objects.h"


// Defined in other files (to headers at integration)

	// The transform of a position, a rotation and a scale (the 3.x name,
	// geomroutines.cpp). impl_common.cpp: Client 0x425f00, server 0x1000e210.
	void gr_SetupTransformation(DVector *pPos, DRotation *pRot, DVector *pScale, DMatrix *pMat);


// ------------------------------------------------------------------ //
// Inline functions of the engine. Server.dll does not expand them: its
// copies follow obj_SetupWorldModelTransform (quat_ConvertToMatrix
// 0x100084dc). Client.exe expands them here; its own copy of
// quat_ConvertToMatrix is at 0x442020. (To a header at integration.)
// ------------------------------------------------------------------ //

inline void quat_ConvertToMatrix(DRotation *pRot, DMatrix *pMat)
{
	float s, xs, ys, zs, wx, wy, wz, xx, xy, xz, yy, yz, zz;
	float *pQuat = (float*)pRot;

	s = 2.0f / (pQuat[0]*pQuat[0] + pQuat[1]*pQuat[1] + pQuat[2]*pQuat[2] + pQuat[3]*pQuat[3]);

	xs = s * pQuat[0];
	ys = s * pQuat[1];
	zs = s * pQuat[2];

	wx = xs * pQuat[3];
	wy = ys * pQuat[3];
	wz = zs * pQuat[3];

	xx = xs * pQuat[0];
	xy = ys * pQuat[0];
	xz = zs * pQuat[0];

	yy = ys * pQuat[1];
	yz = zs * pQuat[1];
	zz = zs * pQuat[2];

	pMat->m[0][0] = 1.0f - (yy + zz);
	pMat->m[0][1] = xy - wz;
	pMat->m[0][2] = xz + wy;

	pMat->m[1][0] = xy + wz;
	pMat->m[1][1] = 1.0f - (xx + zz);
	pMat->m[1][2] = yz - wx;

	pMat->m[2][0] = xz - wy;
	pMat->m[2][1] = yz + wx;
	pMat->m[2][2] = 1.0f - (xx + yy);

	pMat->m[0][3] = pMat->m[1][3] = pMat->m[2][3] = pMat->m[3][0] = pMat->m[3][1] = pMat->m[3][2] = 0.0f;
	pMat->m[3][3] = 1.0f;
}


// ------------------------------------------------------------------ //
// Structures.
// ------------------------------------------------------------------ //

// One link of a poly grid into one leaf of the world (name ours). 0x20
// bytes: the bank allocates 0x20 (Client 0x41b9a9).
struct PGLeafLink
{
	DLink		m_LeafLink;			// +0x00 in the list of the leaf (Leaf +0x14)
	DLink		m_GridLink;			// +0x0c in the list of the grid (LTPolyGrid::m_LeafLinks)
	LTObject	*m_pObject;			// +0x18 the poly grid
	Leaf		*m_pLeaf;			// +0x1c the leaf
};


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// The end nodes of the BSP. Client: the nodes 0x48b070, 0x48b0a8 (.bss),
// the pointers 0x481fec, 0x481ff0 (.data). Server: the nodes 0x1004dcb8,
// 0x1004dcf0, the pointers 0x100467e4, 0x100467e8.
static Node _g_InNode(NF_IN);
static Node _g_OutNode(NF_OUT);

Node *NODE_IN = &_g_InNode;
Node *NODE_OUT = &_g_OutNode;

// The state of FilterPolyGridIntoLeaves. These are globals in retail.
// Client 0x48b0e0, 0x48b0e4, 0x48b0e8; server 0x1004dd28, 0x1004dd2c,
// 0x1004dd30.
static PGLeafLink	*g_pCurLeafLink;
static int			g_CurSide;
static int			g_iCurPoint;

// The bank of the PGLeafLinks and its reference count. Client 0x48b0f0,
// 0x48b10c; server 0x1004dd38, 0x1004dd54.
static StructBank	g_LeafLinkBank;
static int			g_LeafLinkBankRefCount;


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

ObjectTreeNode* FindObjectTreeNode(ObjectTreeNode *pNode, DVector *pPos, float radius);
void obj_UnlinkFromWorld(LTObject *pObj);


// Client 0x41b9a0, server 0x10007f45. dsi_InitResources calls it.
void obj_InitLeafLinkBank()
{
	if (g_LeafLinkBankRefCount == 0)
		sb_Init(&g_LeafLinkBank, sizeof(PGLeafLink), 32);

	++g_LeafLinkBankRefCount;
}


// Client 0x41b9d0, server 0x10007f66. dsi_TermResources calls it.
void obj_TermLeafLinkBank()
{
	--g_LeafLinkBankRefCount;
	if (g_LeafLinkBankRefCount == 0)
		sb_Term(&g_LeafLinkBank);
}


// Client 0x41b9f0, server 0x10007f7a. Filters the points of a poly grid
// down the BSP and links the grid into each leaf that it touches.
void FilterPolyGridIntoLeaves(Node *pNode, DVector *pPoints, int nPoints,
	LTObject *pObject, DLink *pGridList)
{
	int side;
	DPlane *pPlane;

	while (!(pNode->m_Flags & (NF_IN|NF_OUT)))
	{
		if (pNode->m_pLeaf)
		{
			g_pCurLeafLink = (PGLeafLink*)sb_Allocate(&g_LeafLinkBank);
			g_pCurLeafLink->m_GridLink.m_pData = g_pCurLeafLink;
			g_pCurLeafLink->m_LeafLink.m_pData = g_pCurLeafLink;
			g_pCurLeafLink->m_pObject = pObject;
			g_pCurLeafLink->m_pLeaf = pNode->m_pLeaf;
			dl_Insert(&pNode->m_pLeaf->m_Unknown_0x14, &g_pCurLeafLink->m_LeafLink);
			dl_Insert(pGridList, &g_pCurLeafLink->m_GridLink);
			return;
		}

		pPlane = pNode->m_pPlane;
		side = DIST_TO_PLANE(pPoints[0], *pPlane) > 0.0f;
		for (g_iCurPoint=1; g_iCurPoint < nPoints; g_iCurPoint++)
		{
			g_CurSide = DIST_TO_PLANE(pPoints[g_iCurPoint], *pNode->m_pPlane) > 0.0f;
			if (g_CurSide != side)
			{
				side = 2;
				break;
			}
		}

		if (side == 2)
		{
			FilterPolyGridIntoLeaves(pNode->m_Sides[0], pPoints, nPoints, pObject, pGridList);
			pNode = pNode->m_Sides[1];
		}
		else
		{
			pNode = pNode->m_Sides[side];
		}
	}
}


// Client 0x41bb70, server 0x100080d3. Links a poly grid into each leaf
// that its box touches.
void pg_LinkIntoWorld(WorldBsp *pWorldBsp, LTPolyGrid *pGrid)
{
	DVector pts[8], halfDims;
	DMatrix mat;
	int i;

	halfDims.x = (float)pGrid->m_Width * 0.5f;
	halfDims.z = (float)pGrid->m_Height * 0.5f;

	VEC_SET(pts[0], -halfDims.x, -127.0f, -halfDims.z);
	VEC_SET(pts[1], halfDims.x, -127.0f, -halfDims.z);
	VEC_SET(pts[2], halfDims.x, 127.0f, -halfDims.z);
	VEC_SET(pts[3], -halfDims.x, 127.0f, -halfDims.z);
	VEC_SET(pts[4], -halfDims.x, -127.0f, halfDims.z);
	VEC_SET(pts[5], halfDims.x, -127.0f, halfDims.z);
	VEC_SET(pts[6], halfDims.x, 127.0f, halfDims.z);
	VEC_SET(pts[7], -halfDims.x, 127.0f, halfDims.z);

	gr_SetupTransformation(&pGrid->m_Pos, &pGrid->m_Rotation, &pGrid->m_Scale, &mat);
	for (i=0; i < 8; i++)
	{
		MatVMul_InPlace_H(&mat, &pts[i]);
	}

	FilterPolyGridIntoLeaves(pWorldBsp->m_RootNode, pts, 8, pGrid, &pGrid->m_LeafLinks);
}


// Client 0x41bd70, server 0x100081ed. Removes all the leaf links of a
// poly grid.
void pg_UnlinkFromWorld(LTPolyGrid *pGrid)
{
	DLink *pCur, *pNext;
	PGLeafLink *pLink;

	pCur = pGrid->m_LeafLinks.m_pNext;
	while (pCur != &pGrid->m_LeafLinks)
	{
		pNext = pCur->m_pNext;

		pLink = (PGLeafLink*)pCur->m_pData;
		dl_Remove(&pLink->m_LeafLink);
		dl_Remove(&pLink->m_GridLink);
		sb_Free(&g_LeafLinkBank, pLink);

		pCur = pNext;
	}
}


// Client 0x41bdd0, server 0x1000823f.
ObjectTreeNode* obj_LinkIntoWorld(WorldBsp *pWorldBsp, LTObject *pObj, DVector *pPos, float radius)
{
	ObjectTreeNode *pNode;

	obj_UnlinkFromWorld(pObj);

	pNode = FindObjectTreeNode(pWorldBsp->m_ObjRootNode, pPos, radius);
	if (pNode)
	{
		if (pObj->sd)
		{
			dl_Insert(&pNode->m_Objects, &pObj->m_WorldLink);
		}
		else
		{
			dl_Insert(pNode->m_Objects.m_pPrev, &pObj->m_WorldLink);

			if (pObj->m_ObjectType == OT_POLYGRID)
				pg_LinkIntoWorld(pWorldBsp, (LTPolyGrid*)pObj);
		}

		pObj->m_pObjNode = pNode;
	}

	return pNode;
}


// Client 0x41be50, server 0x100082b2. Finds the smallest node of the
// object tree that contains the sphere. 0 = the sphere is outside.
ObjectTreeNode* FindObjectTreeNode(ObjectTreeNode *pNode, DVector *pPos, float radius)
{
	float dist;

	for (;;)
	{
		dist = DIST_TO_PLANE(*pPos, *pNode->m_pNode->m_pPlane);
		if (dist > radius)
		{
			if (pNode->m_Sides[1] == g_pObjTreeIn)
				return pNode;

			pNode = pNode->m_Sides[1];
		}
		else if (dist < -radius)
		{
			pNode = pNode->m_Sides[0];
			if (pNode == g_pObjTreeOut)
				return 0;
		}
		else
		{
			return pNode;
		}
	}
}


// Client 0x41bec0, server 0x10008313.
void obj_UnlinkFromWorld(LTObject *pObj)
{
	if (pObj->m_pObjNode)
	{
		dl_Remove(&pObj->m_WorldLink);
		pObj->m_pObjNode = 0;
	}

	if (pObj->m_ObjectType == OT_POLYGRID)
		pg_UnlinkFromWorld((LTPolyGrid*)pObj);
}


// Client 0x41bf00, server 0x10008340. The transform of a world model
// and its inverse. Client.exe expands quat_ConvertToMatrix and
// MatTranspose3x3 here and calls its MatMul (0x41c2e0).
// NEAR (Client only): in the expanded quat_ConvertToMatrix, retail
// schedules the arguments of the first MatMul call and the zero stores
// one product earlier. The size and the operations are the same.
void obj_SetupWorldModelTransform(WorldModelInstance *pWorldModel)
{
	DVector *pTrans, pos;
	DMatrix mBack, mForward, mRotation, mTemp;

	pTrans = &pWorldModel->m_pWorldData->m_pWorldBsp->m_WorldTranslation;
	VEC_SUB(pos, pWorldModel->m_Pos, *pTrans);

	MAT_SET(mBack,
		1.0f, 0.0f, 0.0f, -pTrans->x,
		0.0f, 1.0f, 0.0f, -pTrans->y,
		0.0f, 0.0f, 1.0f, -pTrans->z,
		0.0f, 0.0f, 0.0f, 1.0f);

	MAT_SET(mForward,
		1.0f, 0.0f, 0.0f, pos.x + pTrans->x,
		0.0f, 1.0f, 0.0f, pos.y + pTrans->y,
		0.0f, 0.0f, 1.0f, pos.z + pTrans->z,
		0.0f, 0.0f, 0.0f, 1.0f);

	quat_ConvertToMatrix(&pWorldModel->m_Rotation, &mRotation);

	// Forward = mForward * mRotation * mBack.
	MatMul(&mTemp, &mForward, &mRotation);
	MatMul(&pWorldModel->m_Transform, &mTemp, &mBack);

	// Back = the inverses in the other order.
	mForward.m[0][3] = -mForward.m[0][3];
	mForward.m[1][3] = -mForward.m[1][3];
	mForward.m[2][3] = -mForward.m[2][3];
	mBack.m[0][3] = -mBack.m[0][3];
	mBack.m[1][3] = -mBack.m[1][3];
	mBack.m[2][3] = -mBack.m[2][3];
	MatTranspose3x3(&mRotation);

	MatMul(&mTemp, &mBack, &mRotation);
	MatMul(&pWorldModel->m_BackTransform, &mTemp, &mForward);
}
