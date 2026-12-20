// impl_common.cpp -- package P5 (src/engine/SPLIT.md).
// Client.exe 0x426a00..0x42aad2 (67 functions); server.dll 0x1000e938..0x10010fa3.
// (Server 0x1000e1ab..0x1000e938 is not this file: it is the file of
// Client 0x425e80..0x4269f7, the Huffman code and gr_SetupTransformation.)
//------------------------------------------------------------------
//
//	FILE	  : impl_common.cpp
//
//	PURPOSE	  : The functions that the client and the server
//              interfaces share: the shared part of CommonLT
//              (CLTCommonShared), the default functions of PhysicsLT,
//              the BSP point tests, the rotation and matrix helpers,
//              the compressed vectors and rotations of the network
//              messages, the model node functions and the file lists.
//
//	NOTE	  : The class names are from the LithTech 3.x engine
//              (shared/src/shared_iltcommon.cpp, shared_iltphysics.cpp,
//              impl_common.cpp). The functions of the ClientDE and
//              ServerDE function tables have the prefix ci_ (the 3.x
//              impl_common prefix is ic_).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "common_de.h"
#include "physics_lt.h"
#include "matrix_ops.h"
#include "de_objects.h"
#include "de_world.h"
#include "packet.h"
#include "counter.h"
#include "model.h"
#include "filemgr.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// The transform of a position, a rotation and a scale (the 3.x name,
// geomroutines.cpp). Client 0x425f00, server 0x1000e210 (the file
// before this one).
void gr_SetupTransformation(DVector *pPos, DRotation *pRot, DVector *pScale, DMatrix *pMat);

// stringmgr.cpp (name ours). Client 0x460dc0, server 0x100295a0.
void str_DeleteString(HSTRING hString);

// objectmgr.cpp (names ours). Server 0x1001abb3: TRUE if the node is in
// the hidden node list, and its position in the list. Server 0x1001ab95:
// the number of nodes in the list (Client 0x43fa20, 0x43f9f0).
BOOL obj_IsNodeHidden(ModelInstance *pInstance, DDWORD iNode, DDWORD *pIndex);
DDWORD obj_GetNumHiddenNodes(ModelInstance *pInstance);


// ------------------------------------------------------------------ //
// Model data (model.cpp; the fields that this file uses).
// ------------------------------------------------------------------ //

// The model of a model object: ModelInstance::m_AnimTracker.m_pModel
// (object +0x140, CommonLT::GetModelAnimUserDims Client 0x426a87).
#define OBJ_MODEL(hObj)				(((ModelInstance*)(hObj))->m_AnimTracker.m_pModel)

// ------------------------------------------------------------------ //
// The shared part of CommonLT (the 3.x CLTCommonShared). The client
// (clientde_impl.cpp) and the server (serverde_impl.cpp) derive from it.
// ------------------------------------------------------------------ //

class CLTCommonShared : public CommonLT
{
public:

	virtual DRESULT	Parse(ConParse *pParse);
	virtual DRESULT GetObjectType(HOBJECT hObj, DDWORD *type);
	virtual DRESULT	GetModelAnimUserDims(HOBJECT hObject, DVector *pDims, HMODELANIM hAnim);
	virtual DRESULT GetRotationVectors(DRotation &rot, DVector &up, DVector &right, DVector &forward);
	virtual DRESULT SetupEuler(DRotation &rot, float pitch, float yaw, float roll);
	virtual DRESULT	CreateMessage(LMessage* &pMsg);
};


// The table of quat_ConvertFromMatrix. Client 0x483268, server
// 0x10047798.
#define QX	0
#define QY	1
#define QZ	2
#define QW	3
static int g_QNext[3] = {QY, QZ, QX};


// Three angles (pitch, yaw, roll) as one object (name ours). The
// engine calls its member on the parameters of ic_SetupEuler directly.
struct IC_Euler
{
	void	ToMatrix(DMatrix *pMat);

	float	m_Pitch, m_Yaw, m_Roll;
};

// A matrix with C++ operations (name ours). The server keeps the members
// out of line at the end of the file (0x10010bb2, 0x10010d91).
struct IC_Matrix : public DMatrix
{
	void	SetupRot(DVector u, float a);
	void	Mul(DMatrix *pOther, DMatrix *pDest);
};


// ------------------------------------------------------------------ //
// Prototypes.
// ------------------------------------------------------------------ //

DRESULT ic_SetupEuler(DRotation *pRotation, float pitch, float yaw, float roll);


// ------------------------------------------------------------------ //
// Inline helpers.
// ------------------------------------------------------------------ //

// Client.exe expands these. Server.dll has its copies after their first
// user.

// The matrix of a rotation (the 3.x name). Server 0x100084dc (the copy
// of de_objects.cpp).
inline void quat_ConvertToMatrix(DRotation *pRot, DMatrix *pMat)
{
	float s, xs, ys, zs, wx, wy, wz, xx, xy, xz, yy, yz, zz;
	float *pQuat = (float*)pRot;

	s = 2.0f / (pQuat[0]*pQuat[0] + pQuat[1]*pQuat[1] + pQuat[2]*pQuat[2] + pQuat[3]*pQuat[3]);

	xs = pQuat[0] * s;
	ys = pQuat[1] * s;
	zs = pQuat[2] * s;

	wx = pQuat[3] * xs;
	wy = pQuat[3] * ys;
	wz = pQuat[3] * zs;

	xx = pQuat[0] * xs;
	xy = pQuat[0] * ys;
	xz = pQuat[0] * zs;

	yy = pQuat[1] * ys;
	yz = pQuat[1] * zs;
	zz = pQuat[2] * zs;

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


// The rotation of a matrix (the SDK's ltquatbase.cpp). Server 0x1000f54f,
// Client 0x4282d0.
inline void quat_ConvertFromMatrix(float *pQuat, float mat[4][4])
{
	float diag, s;
	int i, j, k;

	diag = mat[0][0] + mat[1][1] + mat[2][2] + 1.0f;

	if (diag < 0.00001f)
	{
		i = QX;
		if (mat[QY][QY] > mat[QX][QX])
			i = QY;
		if (mat[QZ][QZ] > mat[i][i])
			i = QZ;

		j = g_QNext[i];
		k = g_QNext[j];

		s = (float)sqrt(mat[i][i] - (mat[j][j] + mat[k][k]) + 1.0f);

		pQuat[i] = s * 0.5f;
		s = 0.5f / s;
		pQuat[QW] = (mat[k][j] - mat[j][k]) * s;
		pQuat[j] = (mat[j][i] + mat[i][j]) * s;
		pQuat[k] = (mat[k][i] + mat[i][k]) * s;
		return;
	}
	else
	{
		s = (float)sqrt(diag);
	}

	pQuat[3] = s * 0.5f;
	s = 0.5f / s;

	pQuat[0] = (mat[2][1] - mat[1][2]) * s;
	pQuat[1] = (mat[0][2] - mat[2][0]) * s;
	pQuat[2] = (mat[1][0] - mat[0][1]) * s;
}


// The three vectors of a rotation (the 3.x name). Server 0x1000ea5e.
inline void gr_GetRotationVectors(DRotation *pRot, DVector *pRight, DVector *pUp, DVector *pForward)
{
	DMatrix mat;

	quat_ConvertToMatrix(pRot, &mat);

	pRight->x = mat.m[0][0];
	pRight->y = mat.m[1][0];
	pRight->z = mat.m[2][0];

	pUp->x = mat.m[0][1];
	pUp->y = mat.m[1][1];
	pUp->z = mat.m[2][1];

	pForward->x = mat.m[0][2];
	pForward->y = mat.m[1][2];
	pForward->z = mat.m[2][2];
}


// ------------------------------------------------------------------ //
// CLTCommonShared.
// ------------------------------------------------------------------ //

// Client 0x426a00, server 0x1000e938.
DRESULT CLTCommonShared::Parse(ConParse *pParse)
{
	return pParse->Parse() ? DE_OK : DE_FINISHED;
}


// Client 0x426a20, server 0x1000e94c.
DRESULT CLTCommonShared::GetObjectType(HOBJECT hObj, DDWORD *type)
{
	CHECK_PARAMS(hObj, CommonLT::GetObjectType);

	*type = hObj->m_ObjectType;
	return DE_OK;
}


// Client 0x426a70, server 0x1000e996.
DRESULT CLTCommonShared::GetModelAnimUserDims(HOBJECT hObject, DVector *pDims, HMODELANIM hAnim)
{
	if (!hObject || hObject->m_ObjectType != OT_MODEL)
	{
		RETURN_ERROR(1, CommonLT::GetModelAnimUserDims, DE_INVALIDPARAMS);
	}

	if (hAnim >= OBJ_MODEL(hObject)->m_nAnims)
	{
		RETURN_ERROR_PARAM(1, CommonLT::GetModelAnimUserDims, DE_INVALIDPARAMS, "invalid hAnim");
	}

	pDims->x = OBJ_MODEL(hObject)->m_Anims[hAnim].m_vDims.x;
	pDims->y = OBJ_MODEL(hObject)->m_Anims[hAnim].m_vDims.y;
	pDims->z = OBJ_MODEL(hObject)->m_Anims[hAnim].m_vDims.z;
	return DE_OK;
}


// Client 0x426b60, server 0x1000ea41.
// NEAR (Client): the expanded quat_ConvertToMatrix has the operands of
// some FPU instructions in a different order. Same size. The server copy
// is the same as retail.
DRESULT CLTCommonShared::GetRotationVectors(DRotation &rot, DVector &up, DVector &right, DVector &forward)
{
	gr_GetRotationVectors(&rot, &right, &up, &forward);
	return DE_OK;
}


// Client 0x426cc0, server 0x1000eab0.
DRESULT CLTCommonShared::SetupEuler(DRotation &rot, float pitch, float yaw, float roll)
{
	return ic_SetupEuler(&rot, pitch, yaw, roll);
}


// Client 0x426ce0. Server.dll does not have it (CLTCommonServer has its
// own).
DRESULT CLTCommonShared::CreateMessage(LMessage* &pMsg)
{
	CPacket *pPacket;

	pPacket = packet_Get();
	pMsg = &pPacket->m_Msg;
	return DE_OK;
}


// ------------------------------------------------------------------ //
// PhysicsLT: the functions that the client and the server share.
// ------------------------------------------------------------------ //

// Client 0x426d10, server 0x1000ead7.
DRESULT PhysicsLT::GetFrictionCoefficient(HOBJECT hObj, float &coeff)
{
	CHECK_PARAMS(hObj, PhysicsLT::GetFrictionCoefficient);

	coeff = hObj->m_FrictionCoefficient;
	return DE_OK;
}


// Client 0x426d70, server 0x1000eb23.
DRESULT PhysicsLT::SetFrictionCoefficient(HOBJECT hObj, float coeff)
{
	CHECK_PARAMS(hObj, PhysicsLT::SetFrictionCoefficient);

	hObj->m_FrictionCoefficient = coeff;
	return DE_OK;
}


// Client 0x426dc0, server 0x1000eb6d. The object keeps the square of
// the limit.
DRESULT PhysicsLT::GetForceIgnoreLimit(HOBJECT hObj, float &limit)
{
	CHECK_PARAMS(hObj, PhysicsLT::GetForceIgnoreLimit);

	limit = (float)sqrt(hObj->m_ForceIgnoreLimitSqr);
	return DE_OK;
}


// Client 0x426e20, server 0x1000ebc5.
DRESULT PhysicsLT::SetForceIgnoreLimit(HOBJECT hObj, float limit)
{
	// RETAIL BUG: the error names GetForceIgnoreLimit.
	CHECK_PARAMS(hObj, PhysicsLT::GetForceIgnoreLimit);

	hObj->m_ForceIgnoreLimitSqr = limit * limit;
	return DE_OK;
}


// Client 0x426e80, server 0x1000ec13.
DRESULT PhysicsLT::GetVelocity(HOBJECT hObj, DVector *pVel)
{
	if (hObj && pVel)
	{
		VEC_COPY(*pVel, hObj->m_Velocity);
		return DE_OK;
	}

	RETURN_ERROR(1, CommonLT::GetVelocity, DE_INVALIDPARAMS);
}


// Client 0x426ee0, server 0x1000ec6c.
DRESULT PhysicsLT::GetAcceleration(HOBJECT hObj, DVector *pAccel)
{
	if (hObj && pAccel)
	{
		VEC_COPY(*pAccel, hObj->m_Acceleration);
		return DE_OK;
	}

	RETURN_ERROR(2, CommonLT::GetAcceleration, DE_INVALIDPARAMS);
}


// Client 0x426f50, server 0x1000ecce.
DRESULT PhysicsLT::GetObjectMass(HOBJECT hObj, float &mass)
{
	CHECK_PARAMS(hObj, CommonLT::GetObjectMass);

	mass = hObj->m_Mass;
	return DE_OK;
}


// Client 0x426fb0, server 0x1000ed1a.
DRESULT PhysicsLT::SetObjectMass(HOBJECT hObj, float mass)
{
	// RETAIL BUG: the error names GetObjectMass.
	CHECK_PARAMS(hObj, CommonLT::GetObjectMass);

	hObj->m_Mass = mass;
	return DE_OK;
}


// Client 0x427000, server 0x1000ed64.
DRESULT PhysicsLT::GetStandingOn(HOBJECT hObj, CollisionInfo *pInfo)
{
	WorldBsp *pBsp;
	LTObject *pStandingOn;

	if (hObj && pInfo)
	{
		VEC_SET(pInfo->m_vStopVel, 0.0f, 0.0f, 0.0f);

		pStandingOn = hObj->m_pStandingOn;
		if (pStandingOn)
		{
			if (hObj->m_pNodeStandingOn)
			{
				pBsp = hObj->m_pNodeStandingOn->m_pWorldBsp;

				pInfo->m_Plane.m_Normal.x = hObj->m_pNodeStandingOn->m_pPlane->m_Normal.x;
				pInfo->m_Plane.m_Normal.y = hObj->m_pNodeStandingOn->m_pPlane->m_Normal.y;
				pInfo->m_Plane.m_Normal.z = hObj->m_pNodeStandingOn->m_pPlane->m_Normal.z;
				pInfo->m_Plane.m_Dist = hObj->m_pNodeStandingOn->m_pPlane->m_Dist;
				pInfo->m_hObject = hObj->m_pNodeStandingOn->m_pWorldBsp->m_WorldModels[m_ClientServerType];
				pInfo->m_hPoly = (HPOLY)((hObj->m_pNodeStandingOn - pBsp->m_Nodes) | (pBsp->m_Index << 16));
			}
			else
			{
				pInfo->m_Plane.m_Normal.x = 0.0f;
				pInfo->m_Plane.m_Normal.y = 1.0f;
				pInfo->m_Plane.m_Normal.z = 0.0f;
				pInfo->m_Plane.m_Dist = pStandingOn->m_Dims.y + pStandingOn->m_Pos.y;
				pInfo->m_hObject = pStandingOn;
				pInfo->m_hPoly = 0;
			}
		}
		else
		{
			pInfo->m_hObject = DNULL;
		}

		return DE_OK;
	}

	RETURN_ERROR(2, PhysicsLT::GetStandingOn, DE_INVALIDPARAMS);
}


// Client 0x427140, server 0x1000ee73.
DRESULT PhysicsLT::GetObjectDims(HOBJECT hObj, DVector *pNewDims)
{
	if (hObj && pNewDims)
	{
		*pNewDims = hObj->m_Dims;
		return DE_OK;
	}

	RETURN_ERROR(2, PhysicsLT::GetObjectDims, DE_INVALIDPARAMS);
}


// ------------------------------------------------------------------ //
// Vector and BSP helpers.
// ------------------------------------------------------------------ //

// Client 0x4271b0, server 0x1000eec8 (the 3.x name). A vector at right
// angles to pVec, near pRef (or near the Y axis if pRef is 0).
void gr_GetPerpendicularVector(DVector *pVec, DVector *pRef, DVector *pPerp)
{
	float dot, t;
	DVector temp, tempRef;

	if (!pRef)
	{
		VEC_SET(tempRef, 0.0f, 1.0f, 0.0f);
		pRef = &tempRef;
	}

	VEC_COPY(*pPerp, *pRef);

	// Are pRef and pVec the same? If not, we can exit.
	dot = VEC_DOT(*pVec, *pPerp);
	if (dot > 0.99f || dot < -0.99f)
	{
		// Try to modify it as little as possible.
		pPerp->x += 5.0f;
		pPerp->y += 5.0f;
		pPerp->z += 5.0f;
		VEC_NORM(*pPerp);

		dot = VEC_DOT(*pVec, *pPerp);
		if (dot > 0.99f || dot < -0.99f)
		{
			pPerp->x += 5.0f;
			pPerp->y -= 2.0f;
			pPerp->z -= 5.0f;
			VEC_NORM(*pPerp);
		}
	}

	// Make pVec and pPerp linear independent.
	t = -VEC_DOT(*pVec, *pPerp);
	VEC_MULSCALAR(temp, *pVec, t);
	VEC_ADD(*pPerp, *pPerp, temp);
	VEC_NORM(*pPerp);
}


// Client 0x4273b0, server 0x1000f0a7 (the 3.x name).
void gr_BuildFrameOfReference(DVector *pVec, DVector *pUp, DVector *pRight, DVector *pNewUp, DVector *pForward)
{
	DVector tempRef;

	VEC_COPY(*pForward, *pVec);
	VEC_NORM(*pForward);

	// Treat the vector as the forward vector and come up with 2 other vectors.
	if (pUp)
	{
		VEC_COPY(tempRef, *pUp);
		VEC_NORM(tempRef);
		gr_GetPerpendicularVector(pForward, &tempRef, pNewUp);
	}
	else
	{
		gr_GetPerpendicularVector(pForward, DNULL, pNewUp);
	}

	// Create the right vector.
	VEC_CROSS(*pRight, *pForward, *pNewUp);
}


// Client 0x4274c0, server 0x1000f1b1 (name ours). Where a sphere is in
// the BSP: 1 inside, 0 outside, 2 on a side (it touches a node that is
// out).
DDWORD w_GetSphereStatus(Node *pRoot, DVector *pCenter, float radius)
{
	Node *stack[500];
	Node **pStackPos;
	float dot;

	pStackPos = stack;
	for (;;)
	{
		while (pRoot->m_Flags & (NF_IN|NF_OUT))
		{
			if (pStackPos == stack)
				return pRoot->m_Flags & NF_IN;

			--pStackPos;
			pRoot = *pStackPos;
		}

		dot = VEC_DOT(pRoot->m_pPlane->m_Normal, *pCenter) - pRoot->m_pPlane->m_Dist;
		if (dot > radius)
		{
			pRoot = pRoot->m_Sides[1];
		}
		else if (dot < -radius)
		{
			pRoot = pRoot->m_Sides[0];
		}
		else
		{
			if (pRoot->m_Sides[0]->m_Flags & NF_OUT)
				return 2;

			*pStackPos = pRoot->m_Sides[0];
			pStackPos++;
			pRoot = pRoot->m_Sides[1];
		}
	}
}


// Client 0x427570, server 0x1000f238 (name ours). TRUE if the point is
// in the BSP.
int w_IsPointInsideBSP(Node *pRoot, DVector *pPoint)
{
	while (1)
	{
		if (pRoot->m_Flags & NF_OUT)
			return 0;
		else if (pRoot->m_Flags & NF_IN)
			return 1;
		else
			pRoot = pRoot->m_Sides[(VEC_DOT(*pPoint, pRoot->m_pPlane->m_Normal) - pRoot->m_pPlane->m_Dist) > 0.0f];
	}
}


// ------------------------------------------------------------------ //
// Model nodes.
// ------------------------------------------------------------------ //

// Client 0x4275d0, server 0x1000f283 (name ours). The index of the node
// with this name (the case is not important).
BOOL model_FindNode(Model *pModel, char *pName, DDWORD *pIndex)
{
	DDWORD i;

	for (i=0; i < pModel->m_nNodes; i++)
	{
		if (CHelpers::UpperStrcmp(pModel->m_FlatNodeList[i]->m_pName, pName))
		{
			*pIndex = i;
			return TRUE;
		}
	}

	return FALSE;
}


// The model code has the Z axis the other way: this changes the sign of
// the Z column of a matrix (name ours).
#define MAT_FLIPZ(mat) \
	{ \
		(mat).m[0][2] = -(mat).m[0][2]; \
		(mat).m[1][2] = -(mat).m[1][2]; \
		(mat).m[2][2] = -(mat).m[2][2]; \
		(mat).m[3][2] = -(mat).m[3][2]; \
	}


// Client 0x427620, server 0x1000f2c6 (name ours). The position and the
// rotation of a node of a model object in the world.
void ic_GetModelNodeTransform(LTObject *pObj, DDWORD iNode, DVector *pPos, DRotation *pRot)
{
	ModelInstance *pInstance;
	Model *pModel;
	DMatrix mat, nodeMat;
	DVector right, up, forward;
	float mag;

	pInstance = (ModelInstance*)pObj;
	pModel = pInstance->m_AnimTracker.m_pModel;

	gr_SetupTransformation(&pObj->m_Pos, &pObj->m_Rotation, &pObj->m_Scale, &mat);
	MAT_FLIPZ(mat);

	model_GetNodeTransform(pModel,
		(ModelAnim*)pInstance->m_AnimTracker.m_Prev.m_pAnim, (ModelAnim*)pInstance->m_AnimTracker.m_Cur.m_pAnim,
		pInstance->m_AnimTracker.m_Prev.m_iFrame, pInstance->m_AnimTracker.m_Cur.m_iFrame,
		pInstance->m_AnimTracker.m_Percent, iNode, &mat, &nodeMat);
	MAT_FLIPZ(nodeMat);

	pPos->x = nodeMat.m[0][3];
	pPos->y = nodeMat.m[1][3];
	pPos->z = nodeMat.m[2][3];

	// Take the scale out of the matrix.
	if (pObj->m_Scale.x != 1.0f || pObj->m_Scale.y != 1.0f || pObj->m_Scale.z != 1.0f)
	{
		Mat_GetBasisVectors(&nodeMat, &right, &up, &forward);

		mag = VEC_MAG(right);
		VEC_DIVSCALAR(right, right, mag);

		mag = VEC_MAG(up);
		VEC_DIVSCALAR(up, up, mag);

		VEC_CROSS(forward, up, right);

		Mat_SetBasisVectors(&nodeMat, &right, &up, &forward);
	}

	quat_ConvertFromMatrix((float*)pRot, nodeMat.m);
}


// Client 0x427990, server 0x1000f684.
DBOOL ci_GetModelNodeTransform(HOBJECT hObj, char *pNodeName, DVector *pPos, DRotation *pRot)
{
	Model *pModel;
	DDWORD iNode;

	if (hObj && hObj->m_ObjectType == OT_MODEL)
	{
		pModel = OBJ_MODEL(hObj);
		if (((ModelInstance*)hObj)->m_AnimTracker.m_Cur.m_pAnim)
		{
			if (model_FindNode(pModel, pNodeName, &iNode))
			{
				ic_GetModelNodeTransform(hObj, iNode, pPos, pRot);
				return TRUE;
			}
		}
	}

	return FALSE;
}


// Client 0x4279f0, server 0x1000f6d3 (name ours). The matrix of a node of
// a model object with this position, rotation and scale.
void ic_GetModelNodeMatrix(LTObject *pObj, DVector *pPos, DRotation *pRot, DVector *pScale, DDWORD iNode, DMatrix *pMat)
{
	ModelInstance *pInstance;
	Model *pModel;
	DMatrix mat;

	pInstance = (ModelInstance*)pObj;
	pModel = pInstance->m_AnimTracker.m_pModel;

	gr_SetupTransformation(pPos, pRot, pScale, &mat);
	MAT_FLIPZ(mat);

	model_GetNodeTransform(pModel,
		(ModelAnim*)pInstance->m_AnimTracker.m_Prev.m_pAnim, (ModelAnim*)pInstance->m_AnimTracker.m_Cur.m_pAnim,
		pInstance->m_AnimTracker.m_Prev.m_iFrame, pInstance->m_AnimTracker.m_Cur.m_iFrame,
		pInstance->m_AnimTracker.m_Percent, iNode, &mat, pMat);
	MAT_FLIPZ(*pMat);
}


// ------------------------------------------------------------------ //
// Matrices and rotations.
// ------------------------------------------------------------------ //

// Client 0x427ab0, server 0x1000f775.
void ci_SetupTransformationMatrix(DMatrix *pMat, DVector *pTranslation, DRotation *pRotation)
{
	gr_SetupTransformation(pTranslation, pRotation, DNULL, pMat);
}


// Client 0x427ad0, server 0x1000f78c.
void ci_SetupTranslationMatrix(DMatrix *pMat, DVector *pTranslation)
{
	gr_SetupTransformation(pTranslation, DNULL, DNULL, pMat);
}


// Client 0x427af0, server 0x1000f7a1.
void ci_SetupRotationMatrix(DMatrix *pMat, DRotation *pRot)
{
	gr_SetupTransformation(DNULL, pRot, DNULL, pMat);
}


// Client 0x427b10, server 0x1000f7b6.
void ci_SetupTranslationFromMatrix(DVector *pTranslation, DMatrix *pMat)
{
	pTranslation->x = pMat->m[0][3];
	pTranslation->y = pMat->m[1][3];
	pTranslation->z = pMat->m[2][3];
}


// Client 0x427b30, server 0x1000f7d0.
void ci_SetupRotationFromMatrix(DRotation *pRot, DMatrix *pMat)
{
	quat_ConvertFromMatrix((float*)pRot, pMat->m);
}


// Client 0x427c40, server 0x1000f7e0.
void ci_StartCounter(struct DCounter_t *pCounter)
{
	cnt_StartCounter(*(Counter*)pCounter);
}


// Client 0x427c50, server 0x1000f7eb.
DDWORD ci_EndCounter(struct DCounter_t *pCounter)
{
	return cnt_EndCounter(*(Counter*)pCounter);
}


// Client 0x427c60 (inline), server 0x1000f815 (name ours: the SDK's
// quat_Slerp). Interpolate between two rotations.
inline void quat_Slerp(DRotation *pDest, DRotation *pQ1, DRotation *pQ2, float t)
{
	DRotation rot1;
	float omega, cosom, sinom;
	float scale0, scale1;
	int i;

	cosom = pQ1->m_Spin*pQ2->m_Spin + pQ1->m_Vec.z*pQ2->m_Vec.z +
		pQ1->m_Vec.y*pQ2->m_Vec.y + pQ1->m_Vec.x*pQ2->m_Vec.x;

	// Use the shortest path.
	if (cosom < 0.0f)
	{
		cosom = -cosom;
		for (i=0; i < 4; i++)
			((float*)&rot1)[i] = -((float*)pQ2)[i];
	}
	else
	{
		rot1 = *pQ2;
	}

	if ((1.0 - cosom) > 0.00001f)
	{
		omega = (float)acos(cosom);
		sinom = (float)sin(omega);
		scale0 = (float)(sin((1.0 - t) * omega) / sinom);
		scale1 = (float)(sin(t * omega) / sinom);
	}
	else
	{
		// The rotations are almost the same: use a linear interpolation.
		scale0 = 1.0f - t;
		scale1 = t;
	}

	for (i=0; i < 4; i++)
		((float*)pDest)[i] = scale0*((float*)pQ1)[i] + scale1*((float*)&rot1)[i];
}


// Client 0x427c60, server 0x1000f7f6.
DRESULT ci_InterpolateRotation(DRotation *pDest, DRotation *pRot1, DRotation *pRot2, float t)
{
	quat_Slerp(pDest, pRot1, pRot2, t);
	return DE_OK;
}


// Client 0x427d80, server 0x1000f903.
DRESULT ic_SetupEuler(DRotation *pRotation, float pitch, float yaw, float roll)
{
	DMatrix mat;

	((IC_Euler*)&pitch)->ToMatrix(&mat);
	quat_ConvertFromMatrix((float*)pRotation, mat.m);
	return DE_OK;
}


// Client 0x427f90, server 0x1000f927.
void ci_GetRotationVectorsFromMatrix(DMatrix *pMat, DVector *pUp, DVector *pRight, DVector *pForward)
{
	Mat_GetBasisVectors(pMat, pRight, pUp, pForward);
}


// Client 0x427fe0, server 0x1000f940.
// NEAR (Client): the expanded quat_ConvertToMatrix has the operands of
// some FPU instructions in a different order. Same size. The server copy
// is the same as retail.
void ci_RotateAroundAxis(DRotation *pRotation, DVector *pAxis, float amount)
{
	DMatrix mat;
	IC_Matrix rot;
	DMatrix temp;

	quat_ConvertToMatrix(pRotation, &mat);
	rot.SetupRot(*pAxis, amount);
	rot.Mul(&mat, &temp);
	mat = temp;
	quat_ConvertFromMatrix((float*)pRotation, mat.m);
}


// Client 0x4283e0, server 0x1000f9a6.
// NEAR (Client): the expanded quat_ConvertToMatrix has the operands of
// some FPU instructions in a different order. Same size. The server copy
// is the same as retail.
void ci_EulerRotateX(DRotation *pRotation, float amount)
{
	DVector up, right, forward;

	gr_GetRotationVectors(pRotation, &right, &up, &forward);
	ci_RotateAroundAxis(pRotation, &right, amount);
}


// Client 0x428480, server 0x1000f9da.
void ci_EulerRotateY(DRotation *pRotation, float amount)
{
	DVector up, right, forward;

	gr_GetRotationVectors(pRotation, &right, &up, &forward);
	ci_RotateAroundAxis(pRotation, &up, amount);
}


// Client 0x428530, server 0x1000fa0e.
// NEAR (Client): the expanded quat_ConvertToMatrix has the operands of
// some FPU instructions in a different order. Same size. The server copy
// is the same as retail.
void ci_EulerRotateZ(DRotation *pRotation, float amount)
{
	DVector up, right, forward;

	gr_GetRotationVectors(pRotation, &right, &up, &forward);
	ci_RotateAroundAxis(pRotation, &forward, amount);
}


// Client 0x4285e0, server 0x1000fa42.
DBOOL ci_UpperStrcmp(char *pString1, char *pString2)
{
	return CHelpers::UpperStrcmp(pString1, pString2);
}


// ------------------------------------------------------------------ //
// The members of the helper classes (the server keeps these at the end
// of the file).
// ------------------------------------------------------------------ //

// Server 0x10010c95 (Client inline).
inline void IC_Euler::ToMatrix(DMatrix *pMat)
{
	float cp, sp, cy, sy, cr, sr;

	cy = (float)cos(m_Yaw);
	sy = (float)sin(m_Yaw);
	cp = (float)cos(m_Pitch);
	sp = (float)sin(m_Pitch);
	cr = (float)cos(m_Roll);
	sr = (float)sin(m_Roll);

	pMat->m[0][0] = sr*sp*sy + cr*cy;
	pMat->m[0][1] = cr*sp*sy - sr*cy;
	pMat->m[0][2] = cp*sy;
	pMat->m[1][0] = sr*cp;
	pMat->m[1][1] = cr*cp;
	pMat->m[1][2] = -sp;
	pMat->m[2][0] = sr*sp*cy - cr*sy;
	pMat->m[2][1] = cr*sp*cy + sr*sy;
	pMat->m[2][2] = cp*cy;

	pMat->m[3][2] = 0.0f;
	pMat->m[3][1] = 0.0f;
	pMat->m[3][0] = 0.0f;
	pMat->m[2][3] = 0.0f;
	pMat->m[1][3] = 0.0f;
	pMat->m[0][3] = 0.0f;
	pMat->m[3][3] = 1.0f;
}


// Server 0x10010bb2 (Client inline). Rotate 'a' radians around u (the
// same as Mat_SetupRot).
inline void IC_Matrix::SetupRot(DVector u, float a)
{
	float s, c, t;
	float tx, ty, tz;
	float sx, sy, sz;

	s = (float)sin(a);
	c = (float)cos(a);
	t = 1.0f - c;

	tx = t * u.x;	ty = t * u.y;	tz = t * u.z;
	sx = s * u.x;	sy = s * u.y;	sz = s * u.z;

	m[0][0] = tx*u.x + c;
	m[1][0] = tx*u.y + sz;
	m[2][0] = tx*u.z - sy;

	m[0][1] = tx*u.y - sz;
	m[1][1] = ty*u.y + c;
	m[2][1] = ty*u.z + sx;

	m[0][2] = tx*u.z + sy;
	m[1][2] = ty*u.z - sx;
	m[2][2] = tz*u.z + c;

	// Make the unfilled parts identity.
	m[3][0] = 0.0f;	m[3][1] = 0.0f;	m[3][2] = 0.0f;
	m[0][3] = 0.0f;	m[1][3] = 0.0f;	m[2][3] = 0.0f;
	m[3][3] = 1.0f;
}


// Client 0x42a8c0, server 0x10010d91. pDest = this * pOther.
inline void IC_Matrix::Mul(DMatrix *pOther, DMatrix *pDest)
{
	pDest->m[0][0] = m[0][0]*pOther->m[0][0] + m[0][1]*pOther->m[1][0] + m[0][2]*pOther->m[2][0] + m[0][3]*pOther->m[3][0];
	pDest->m[0][1] = m[0][0]*pOther->m[0][1] + m[0][1]*pOther->m[1][1] + m[0][2]*pOther->m[2][1] + m[0][3]*pOther->m[3][1];
	pDest->m[0][2] = m[0][0]*pOther->m[0][2] + m[0][1]*pOther->m[1][2] + m[0][2]*pOther->m[2][2] + m[0][3]*pOther->m[3][2];
	pDest->m[0][3] = m[0][0]*pOther->m[0][3] + m[0][1]*pOther->m[1][3] + m[0][2]*pOther->m[2][3] + m[0][3]*pOther->m[3][3];

	pDest->m[1][0] = m[1][0]*pOther->m[0][0] + m[1][1]*pOther->m[1][0] + m[1][2]*pOther->m[2][0] + m[1][3]*pOther->m[3][0];
	pDest->m[1][1] = m[1][0]*pOther->m[0][1] + m[1][1]*pOther->m[1][1] + m[1][2]*pOther->m[2][1] + m[1][3]*pOther->m[3][1];
	pDest->m[1][2] = m[1][0]*pOther->m[0][2] + m[1][1]*pOther->m[1][2] + m[1][2]*pOther->m[2][2] + m[1][3]*pOther->m[3][2];
	pDest->m[1][3] = m[1][0]*pOther->m[0][3] + m[1][1]*pOther->m[1][3] + m[1][2]*pOther->m[2][3] + m[1][3]*pOther->m[3][3];

	pDest->m[2][0] = m[2][0]*pOther->m[0][0] + m[2][1]*pOther->m[1][0] + m[2][2]*pOther->m[2][0] + m[2][3]*pOther->m[3][0];
	pDest->m[2][1] = m[2][0]*pOther->m[0][1] + m[2][1]*pOther->m[1][1] + m[2][2]*pOther->m[2][1] + m[2][3]*pOther->m[3][1];
	pDest->m[2][2] = m[2][0]*pOther->m[0][2] + m[2][1]*pOther->m[1][2] + m[2][2]*pOther->m[2][2] + m[2][3]*pOther->m[3][2];
	pDest->m[2][3] = m[2][0]*pOther->m[0][3] + m[2][1]*pOther->m[1][3] + m[2][2]*pOther->m[2][3] + m[2][3]*pOther->m[3][3];

	pDest->m[3][0] = m[3][0]*pOther->m[0][0] + m[3][1]*pOther->m[1][0] + m[3][2]*pOther->m[2][0] + m[3][3]*pOther->m[3][0];
	pDest->m[3][1] = m[3][0]*pOther->m[0][1] + m[3][1]*pOther->m[1][1] + m[3][2]*pOther->m[2][1] + m[3][3]*pOther->m[3][1];
	pDest->m[3][2] = m[3][0]*pOther->m[0][2] + m[3][1]*pOther->m[1][2] + m[3][2]*pOther->m[2][2] + m[3][3]*pOther->m[3][2];
	pDest->m[3][3] = m[3][0]*pOther->m[0][3] + m[3][1]*pOther->m[1][3] + m[3][2]*pOther->m[2][3] + m[3][3]*pOther->m[3][3];
}


// ------------------------------------------------------------------ //
// Compressed vectors, positions and rotations in packets (names ours;
// CCompress in the 3.x engine).
// ------------------------------------------------------------------ //

// The sign of a value as -1 or 1.
#define IC_SIGN(x)	((x) < 0.0f ? -1 : 1)

// A compressed position: 16 bits for each axis, and a byte with the
// bits above 16 (CompWorldPos in the 3.x engine). Only the three words
// go into a packet.
struct CompPos
{
	D_WORD		m_Pos[3];
	DBYTE		m_Extra;
};

// A compressed rotation: 6 bytes, or 3 bytes if the first byte is
// negative (the up vector comes from the forward vector).
struct CompRot
{
	char		m_Bytes[6];
};

// MainWorld +0x8c (in de_world.h m_Unknown_0x8c): 1 / (m_MaxBox -
// m_MinBox) on each axis (server 0x1000fcb9).
#define WORLD_INVEXTENTS(pWorld)	(*(DVector*)(pWorld)->m_Unknown_0x8c)


// Client 0x428600, server 0x1000fa52. The largest axis goes as a float,
// the other two as 18 bits of a fraction of it.
//
// The order bits tell which axis is the largest:
// Order	A	B	C
// 0		x	y	z
// 1		y	x	z
// 2		z	x	y
void ic_WriteCompVector(CPacket *pPacket, DVector *pVal)
{
	float fA, fB, fC, fAbsA, fAbsVec;
	DDWORD dwB, dwC;
	DBYTE order;

	// Pick X as the coord with the largest magnitude.
	fAbsVec = (float)fabs(pVal->x);
	fA = pVal->x;
	fB = pVal->y;
	fC = pVal->z;
	fAbsA = fAbsVec;
	order = 0;

	// Is the magnitude of Y larger?
	fAbsVec = (float)fabs(pVal->y);
	if (fAbsVec > fAbsA)
	{
		fA = pVal->y;
		fB = pVal->x;
		fAbsA = fAbsVec;
		order = (1 << 6);
	}

	// Is the magnitude of Z larger?
	fAbsVec = (float)fabs(pVal->z);
	if (fAbsVec > fAbsA)
	{
		fA = pVal->z;
		fB = pVal->x;
		fC = pVal->y;
		fAbsA = fAbsVec;
		order = (1 << 7);
	}

	// The scaled value of the B coord.
	dwB = (DDWORD)((fabs(fB) / fAbsA) * ((1 << 18) - 1));
	order |= ((dwB >> 16) & 0x03) << 3;
	if (IC_SIGN(fB) != IC_SIGN(fA))
		order |= (1 << 5);

	// The scaled value of the C coord.
	dwC = (DDWORD)((fabs(fC) / fAbsA) * ((1 << 18) - 1));
	order |= (dwC >> 16) & 0x03;
	if (IC_SIGN(fC) != IC_SIGN(fA))
		order |= (1 << 2);

	pPacket->WriteType(fA);
	pPacket->WriteType((D_WORD)dwB);
	pPacket->WriteType((D_WORD)dwC);
	pPacket->WriteType(order);
}


// Client 0x4289e0, server 0x1000fbc9.
void ic_ReadCompVector(CPacket *pPacket, DVector *pVal)
{
	float fA, fB, fC;
	DDWORD dwB, dwC, dwTemp;
	DBYTE order;

	fA = pPacket->ReadType((float)0.0f);
	dwB = pPacket->ReadType((D_WORD)0);
	dwC = pPacket->ReadType((D_WORD)0);
	order = pPacket->ReadType((DBYTE)0);

	// RETAIL BUG: the encoder scales by 2^18 - 1, but this divides by
	// 2^18. Thus B and C come back small by 1 part in 262144.
	dwTemp = ((order >> 3) & 0x03) << 16;
	fB = (fA * (dwB + dwTemp)) / (float)(1 << 18);
	if (order & (1 << 5))
		fB *= -1.0f;

	dwTemp = (order & 0x03) << 16;
	fC = (fA * (dwC + dwTemp)) / (float)(1 << 18);
	if (order & (1 << 2))
		fC *= -1.0f;

	switch (order >> 6)
	{
		default:
		case 0:
			pVal->x = fA;
			pVal->y = fB;
			pVal->z = fC;
			break;

		case 1:
			pVal->x = fB;
			pVal->y = fA;
			pVal->z = fC;
			break;

		case 2:
			pVal->x = fB;
			pVal->y = fC;
			pVal->z = fA;
			break;
	}
}


// Client 0x428c70, server 0x1000fca2.
void ic_CompressPos(CompPos *pOut, DVector *pPos, MainWorld *pWorld)
{
	DDWORD xVal, yVal, zVal;

	// RETAIL BUG: the scale is 65536 and not 65535. A position on the
	// maximum side of the world box gives 65536, and the word becomes 0
	// (the minimum side). Only m_Extra keeps the bit, and m_Extra does
	// not go into the packet.
	xVal = (DDWORD)((pPos->x - pWorld->m_MinBox.x) * WORLD_INVEXTENTS(pWorld).x * 65536.0f);
	yVal = (DDWORD)((pPos->y - pWorld->m_MinBox.y) * WORLD_INVEXTENTS(pWorld).y * 65536.0f);
	zVal = (DDWORD)((pPos->z - pWorld->m_MinBox.z) * WORLD_INVEXTENTS(pWorld).z * 65536.0f);

	pOut->m_Pos[0] = (D_WORD)xVal;
	pOut->m_Pos[1] = (D_WORD)yVal;
	pOut->m_Pos[2] = (D_WORD)zVal;
	pOut->m_Extra = (DBYTE)((xVal >> 16) | (yVal >> 16) | (zVal >> 16));
}


// Client 0x428cf0, server 0x1000fd1d.
void ic_WriteCompPos(CPacket *pPacket, CompPos *pPos)
{
	pPacket->WriteType(pPos->m_Pos[0]);
	pPacket->WriteType(pPos->m_Pos[1]);
	pPacket->WriteType(pPos->m_Pos[2]);
}


// Client 0x428ef0, server 0x1000fd4d.
void ic_WriteCompPosition(CPacket *pPacket, DVector *pPos, MainWorld *pWorld)
{
	CompPos compPos;

	ic_CompressPos(&compPos, pPos, pWorld);
	ic_WriteCompPos(pPacket, &compPos);
}


// Client 0x428f20, server 0x1000fd72. Without a world the position is
// zero.
void ic_ReadCompPos(CPacket *pPacket, DVector *pPos, MainWorld *pWorld)
{
	DDWORD xVal, yVal, zVal;
	float fx, fy, fz;

	if (!pWorld)
	{
		if (pPos)
		{
			VEC_INIT(*pPos);
		}
		return;
	}

	xVal = pPacket->ReadType((D_WORD)0);
	yVal = pPacket->ReadType((D_WORD)0);
	zVal = pPacket->ReadType((D_WORD)0);

	fx = (float)xVal / 65536.0f;
	fy = (float)yVal / 65536.0f;
	fz = (float)zVal / 65536.0f;

	// NEAR: the server copy stores fx and fy on the stack, and loads
	// both box values before the subtraction (204 bytes, ours 184).
	pPos->x = pWorld->m_MinBox.x + (pWorld->m_MaxBox.x - pWorld->m_MinBox.x) * fx;
	pPos->y = pWorld->m_MinBox.y + (pWorld->m_MaxBox.y - pWorld->m_MinBox.y) * fy;
	pPos->z = pWorld->m_MinBox.z + (pWorld->m_MaxBox.z - pWorld->m_MinBox.z) * fz;
}


// Client inline, server 0x1000ff80. The forward vector from the first 3
// bytes, and an up vector at right angles to it.
inline void ic_UncompressSuperRotation(char *bytes, DVector *pUp, DVector *pForward)
{
	float t;

	pForward->x = ((bytes[1] / 127.0f) - 0.5f) * 2.0f;
	pForward->y = ((bytes[0] / 127.0f) - 0.5f) * 2.0f;
	pForward->z = (float)bytes[2] / 127.0f;

	// Make a false up vector, then make it at right angles to forward.
	VEC_SET(*pUp, pForward->x, pForward->y + 50.0f, pForward->z);
	t = -VEC_DOT(*pForward, *pUp) / VEC_MAGSQR(*pForward);
	VEC_ADDSCALED(*pUp, *pUp, *pForward, t);
}


// Client 0x429140, server 0x1000fe3e.
// NEAR (Client): same size, some FPU operands in a different order.
// The server copy is the same as retail.
void ic_CompressRotation(DRotation *pRot, CompRot *pCompRot)
{
	DMatrix mat;
	DBOOL bSuperCompressed;
	DVector testUp, testForward;
	DVector realUp;
	float dot;

	quat_ConvertToMatrix(pRot, &mat);
	realUp.x = mat.m[0][1];
	realUp.y = mat.m[1][1];
	realUp.z = mat.m[2][1];

	pCompRot->m_Bytes[0] = (char)((1.0f + mat.m[1][2]) * 63.9f);
	pCompRot->m_Bytes[1] = (char)((1.0f + mat.m[0][2]) * 63.9f);
	pCompRot->m_Bytes[2] = (char)(mat.m[2][2] * 127.9f);
	pCompRot->m_Bytes[3] = (char)(mat.m[0][1] * 127.9f);
	pCompRot->m_Bytes[4] = (char)(mat.m[1][1] * 127.9f);
	pCompRot->m_Bytes[5] = (char)(mat.m[2][1] * 127.9f);

	// Can it go in 3 bytes?
	bSuperCompressed = FALSE;
	ic_UncompressSuperRotation(pCompRot->m_Bytes, &testUp, &testForward);
	if (VEC_MAGSQR(testUp) > 0.1f)
	{
		VEC_NORM(testUp);

		dot = VEC_DOT(testUp, realUp);
		if (dot > 0.999f)
		{
			bSuperCompressed = TRUE;
		}
		else if (dot < -0.999f)
		{
			bSuperCompressed = TRUE;
			pCompRot->m_Bytes[1] = pCompRot->m_Bytes[1] == 0 ? -1 : -pCompRot->m_Bytes[1];
		}
	}

	if (bSuperCompressed)
	{
		pCompRot->m_Bytes[0] = pCompRot->m_Bytes[0] == 0 ? -1 : -pCompRot->m_Bytes[0];
	}
}


// Client 0x429400, server 0x10010042.
// NEAR (Client): the retail code calls the first WriteType and expands
// the other five; this code calls two.
void ic_WriteCompRot(CPacket *pPacket, CompRot *pRot)
{
	pPacket->WriteType(pRot->m_Bytes[0]);
	pPacket->WriteType(pRot->m_Bytes[1]);
	pPacket->WriteType(pRot->m_Bytes[2]);

	if (pRot->m_Bytes[0] >= 0)
	{
		pPacket->WriteType(pRot->m_Bytes[3]);
		pPacket->WriteType(pRot->m_Bytes[4]);
		pPacket->WriteType(pRot->m_Bytes[5]);
	}
}


// Client 0x429720, server 0x10010095.
void ic_WriteCompRotation(CPacket *pPacket, DRotation *pRot)
{
	CompRot compRot;

	ic_CompressRotation(pRot, &compRot);
	ic_WriteCompRot(pPacket, &compRot);
}


// Client 0x4299d0, server 0x1001011c.
void ic_UncompressRotation(char *bytes, DRotation *pRot)
{
	DMatrix mat;
	DVector right, up, forward;
	BOOL bFlip;

	if (bytes[0] < 0)
	{
		bytes[0] = -bytes[0];

		bFlip = FALSE;
		if (bytes[1] < 0)
		{
			bytes[1] = -bytes[1];
			bFlip = TRUE;
		}

		ic_UncompressSuperRotation(bytes, &up, &forward);

		VEC_NORM(up);
		VEC_NORM(forward);

		if (bFlip)
		{
			VEC_NEGATE(up, up);
		}
	}
	else
	{
		forward.y = ((bytes[0] / 127.0f) - 0.5f) * 2.0f;
		forward.x = ((bytes[1] / 127.0f) - 0.5f) * 2.0f;
		forward.z = (float)bytes[2] / 127.0f;

		up.x = (float)bytes[3] / 127.0f;
		up.y = (float)bytes[4] / 127.0f;
		up.z = (float)bytes[5] / 127.0f;
	}

	// Make the three vectors at right angles.
	VEC_CROSS(right, forward, up);
	VEC_CROSS(forward, up, right);
	VEC_NORM(right);
	VEC_NORM(forward);
	VEC_CROSS(up, right, forward);

	Mat_SetBasisVectors(&mat, &right, &up, &forward);
	quat_ConvertFromMatrix((float*)pRot, mat.m);
}


// Client 0x429750, server 0x100100b7.
// NEAR (Client): the retail code calls the first ReadType and expands
// the other five; this code expands all six.
void ic_ReadCompRotation(CPacket *pPacket, DRotation *pRot)
{
	CompRot compRot;

	compRot.m_Bytes[0] = pPacket->ReadType((char)0);
	compRot.m_Bytes[1] = pPacket->ReadType((char)0);
	compRot.m_Bytes[2] = pPacket->ReadType((char)0);

	if (compRot.m_Bytes[0] >= 0)
	{
		compRot.m_Bytes[3] = pPacket->ReadType((char)0);
		compRot.m_Bytes[4] = pPacket->ReadType((char)0);
		compRot.m_Bytes[5] = pPacket->ReadType((char)0);
	}

	ic_UncompressRotation(compRot.m_Bytes, pRot);
}


// NEAR (Client): same size, some FPU operands in a different order.
// The server copy is the same as retail.
// Client 0x429e80, server 0x1001039f. Only the rotation around the Y
// axis, in one byte.
void ic_WriteYRotation(CPacket *pPacket, DRotation *pRot)
{
	DMatrix mat;
	DVector right, up, forward;
	char angle;

	quat_ConvertToMatrix(pRot, &mat);
	Mat_GetBasisVectors(&mat, &right, &up, &forward);

	angle = (char)((float)atan2(forward.x, forward.z) * (127.0f / MATH_PI));
	pPacket->WriteType((DBYTE)angle);
}


// Client 0x429fa0 (not in server.dll).
void ic_ReadYRotation(CPacket *pPacket, DRotation *pRot)
{
	char angle;

	angle = (char)pPacket->ReadType((DBYTE)0);
	ic_SetupEuler(pRot, 0.0f, (angle / 127.0f) * MATH_PI, 0.0f);
}


// Client 0x42a050, server 0x100103fa.
void ci_AlignRotation(DRotation *pRotation, DVector *pVector, DVector *pUp)
{
	DMatrix mat;
	DVector right, up, forward;

	gr_BuildFrameOfReference(pVector, pUp, &right, &up, &forward);
	MAT_SET(mat,
		right.x, up.x, forward.x, 0.0f,
		right.y, up.y, forward.y, 0.0f,
		right.z, up.z, forward.z, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f);
	quat_ConvertFromMatrix((float*)pRotation, mat.m);
}


// ------------------------------------------------------------------ //
// Model nodes and animations.
// ------------------------------------------------------------------ //

// Client 0x42a210, server 0x10010481.
DRESULT ci_GetNextModelNode(HOBJECT hObject, HMODELNODE hNode, HMODELNODE *pNext)
{
	Model *pModel;

	if (hObject && hObject->m_ObjectType == OT_MODEL)
	{
		pModel = OBJ_MODEL(hObject);

		// NEAR: the server copy loads pModel before hNode and has no
		// jump in the increment (103 bytes, ours 105).
		if (hNode == INVALID_MODEL_NODE)
			hNode = 0;
		else
			hNode++;

		if (hNode >= pModel->m_nNodes)
			return DE_FINISHED;

		*pNext = hNode;
		return DE_OK;
	}

	RETURN_ERROR(1, GetNextModelNode, DE_INVALIDPARAMS);
}


// Client 0x42a290, server 0x100104e8.
DRESULT ci_GetModelNodeName(HOBJECT hObject, HMODELNODE hNode, char *pName, DDWORD maxLen)
{
	Model *pModel;

	// RETAIL BUG: this tests hNode and not pName, thus node 0 has no
	// name. The error message has the name GetNextModelNode.
	if (!hNode || !maxLen || !hObject || hObject->m_ObjectType != OT_MODEL)
		RETURN_ERROR(1, GetNextModelNode, DE_INVALIDPARAMS);

	pModel = OBJ_MODEL(hObject);
	if (hNode >= pModel->m_nNodes)
		RETURN_ERROR(1, GetNextModelNode, DE_INVALIDPARAMS);

	strncpy(pName, pModel->m_FlatNodeList[hNode]->m_pName, maxLen-1);
	return DE_OK;
}


// Client 0x42a330, server 0x10010562.
DRESULT ci_GetModelNodeHideStatus(HOBJECT hObj, char *pNodeName, DBOOL *bHidden)
{
	DDWORD iNode, index;

	if (hObj && hObj->m_ObjectType == OT_MODEL)
	{
		if (!model_FindNode(OBJ_MODEL(hObj), pNodeName, &iNode))
			RETURN_ERROR(1, GetModelNodeHideStatus, DE_NODENOTFOUND);

		*bHidden = (DBOOL)obj_IsNodeHidden((ModelInstance*)hObj, iNode, &index);
		return DE_OK;
	}

	RETURN_ERROR(1, GetModelNodeHideStatus, DE_INVALIDPARAMS);
}


// Client 0x42a3f0, server 0x1001060b (name of serverde_impl.cpp; the
// server SetModelNodeHideStatus calls it, the client table points to it).
// The hidden nodes are a list of
// node indices that ends with 0xFF.
DRESULT ic_SetModelNodeHideStatus(HOBJECT hObj, char *pNodeName, DBOOL bHidden)
{
	ModelInstance *pInstance;
	DDWORD iNode, index, nHidden;
	DBYTE *pOldList;

	pInstance = (ModelInstance*)hObj;
	if (hObj && hObj->m_ObjectType == OT_MODEL)
	{
		if (!model_FindNode(OBJ_MODEL(hObj), pNodeName, &iNode))
			RETURN_ERROR(1, SetModelNodeHideStatus, DE_NODENOTFOUND);

		if (obj_IsNodeHidden(pInstance, iNode, &index) == (bHidden != 0))
			return LT_NOCHANGE;

		nHidden = obj_GetNumHiddenNodes(pInstance);
		if (bHidden)
		{
			// Add the node to the list.
			pOldList = pInstance->m_pHiddenNodes;
			pInstance->m_pHiddenNodes = (DBYTE*)dalloc(nHidden + 2);
			if (!pInstance->m_pHiddenNodes)
				RETURN_ERROR(1, SetModelNodeHideStatus, DE_ERROR);

			memcpy(pInstance->m_pHiddenNodes, pOldList, nHidden);
			// NEAR: the retail code has the base and index registers of
			// these two stores the other way around.
			pInstance->m_pHiddenNodes[nHidden] = (DBYTE)iNode;
			pInstance->m_pHiddenNodes[nHidden+1] = 0xFF;

			if (pOldList)
				dfree(pOldList);
		}
		else
		{
			// Remove the node from the list.
			memmove(&pInstance->m_pHiddenNodes[index], &pInstance->m_pHiddenNodes[index+1], nHidden - index);
		}

		return DE_OK;
	}

	RETURN_ERROR(1, SetModelNodeHideStatus, DE_INVALIDPARAMS);
}


// Client 0x42a5a0, server 0x10010776.
HMODELANIM ci_GetAnimIndex(HOBJECT hObj, char *pAnimName)
{
	Model *pModel;
	ModelAnim *pAnim;

	if (hObj && hObj->m_ObjectType == OT_MODEL)
	{
		pModel = OBJ_MODEL(hObj);
		pAnim = model_FindAnim(pModel, pAnimName);
		if (pAnim)
			return pAnim - pModel->m_Anims;
	}

	return (HMODELANIM)-1;
}


// ------------------------------------------------------------------ //
// Strings and file lists.
// ------------------------------------------------------------------ //

// Client 0x42a5f0, server 0x100107ae.
void ci_FreeString(HSTRING hString)
{
	if (hString)
		str_DeleteString(hString);
}


// Client 0x42a7b0, server 0x100108ef (below).
BOOL ic_IsFileInList(FileEntry *pList, char *pName);


// Client 0x42a600, server 0x100107c0 (the 3.x name). The files and
// directories in a directory of all the trees. A name that is in more
// than one tree is in the list one time.
// NEAR: the register use is different (the retail code keeps pList in
// ebx and counts nTrees down).
FileEntry* ic_GetFileList(HLTFileTree *pTrees, int nTrees, char *pDirName)
{
	FileEntry *pList, *pEntry;
	LTFindInfo info;
	char fullName[256];
	int i;

	pList = DNULL;
	for (i=0; i < nTrees; i++)
	{
		info.m_pInternal = DNULL;
		while (df_FindNext(pTrees[i], pDirName, &info))
		{
			if (ic_IsFileInList(pList, info.m_Name))
				continue;

			if (pDirName[0] == 0)
				strcpy(fullName, info.m_Name);
			else
				sprintf(fullName, "%s\\%s", pDirName, info.m_Name);

			pEntry = (FileEntry*)dalloc(sizeof(FileEntry) + strlen(fullName) + strlen(info.m_Name) + 5);
			pEntry->m_pBaseFilename = (char*)(pEntry + 1);
			pEntry->m_pFullFilename = (char*)pEntry + sizeof(FileEntry) + strlen(info.m_Name) + 1;
			memcpy(pEntry->m_pBaseFilename, info.m_Name, strlen(info.m_Name)+1);
			memcpy(pEntry->m_pFullFilename, fullName, strlen(fullName)+1);

			pEntry->m_pNext = pList;
			pList = pEntry;
			pEntry->m_Type = (info.m_Type == DIRECTORY_TYPE) ? TYPE_DIRECTORY : TYPE_FILE;
		}
	}

	return pList;
}


// Client 0x42a7b0, server 0x100108ef (name ours). TRUE if the list has
// a file with this name.
BOOL ic_IsFileInList(FileEntry *pList, char *pName)
{
	while (pList)
	{
		if (stricmp(pList->m_pBaseFilename, pName) == 0)
			return TRUE;

		pList = pList->m_pNext;
	}

	return FALSE;
}


// Client 0x42a7f0, server 0x10010918.
void ci_FreeFileList(FileEntry *pHead)
{
	FileEntry *pNext;

	while (pHead)
	{
		pNext = pHead->m_pNext;
		dfree(pHead);
		pHead = pNext;
	}
}


// Client 0x42a810, server 0x10010933.
DFLOAT ci_Random(DFLOAT min, DFLOAT max)
{
	return ((float)rand() / RAND_MAX) * (max - min) + min;
}
