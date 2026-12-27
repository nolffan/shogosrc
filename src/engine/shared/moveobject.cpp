//------------------------------------------------------------------
//
//	FILE	  : moveobject.cpp
//
//	PURPOSE	  : The physics of one frame (CalcMotion), the movement
//              of an object with the collisions against other objects
//              and the world, the objects that stand on other objects,
//              the dims of an object and the rotation of world models.
//
//	CREATED	  : Client.exe 0x436b50..0x43bc2c; server.dll
//              0x100151a5..0x1001823f.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (shared/src/moveobject.cpp, motion.cpp) where 3.x has
//              the same function. Other names are ours.
//
//              The DVector members at the end of the range (Client
//              0x43bc30..0x43bd6d, server 0x100158ad, 0x100158cc,
//              0x1001820c) are the out-of-line copies of the
//              DVector.h templates. They come from the header.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "geomroutines.h"
#include "de_world.h"
#include "de_objects.h"
#include "motion.h"
#include "collision.h"
#include "counter.h"
#include "moveobject.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

	// de_objects.cpp.
	ObjectTreeNode*	obj_LinkIntoWorld(WorldBsp *pWorldBsp, LTObject *pObj, DVector *pPos, float radius);	// Client 0x41bdd0, server 0x1000823f
	void	obj_SetupWorldModelTransform(WorldModelInstance *pWorldModel);	// Client 0x41bf00, server 0x10008340

	// de_mainworld.cpp: moves the BSP of a world model to its transform.
	void	w_TransformWorldModel(WorldModelInstance *pWorldModel, DMatrix *pTransform);	// Client 0x41b3a0, server 0x10007b19


// The parameters of CalcMotion in MotionInfo (the fields that motion.h
// does not name yet; clientde_impl.cpp uses the same macros).
#define MOTION_DT(pInfo)			(*(float*)&(pInfo)->m_Unknown_0x04)			// +0x04 the frame time
#define MOTION_FLAGS(pInfo)			((pInfo)->m_Unknown_0x08[0])				// +0x08 the object flags
#define MOTION_VELOCITY(pInfo)		(*(DVector**)&(pInfo)->m_Unknown_0x08[1])	// +0x0c
#define MOTION_ACCELERATION(pInfo)	(*(DVector**)&(pInfo)->m_Unknown_0x08[2])	// +0x10
#define MOTION_OFFSET(pInfo)		(*(DVector*)(pInfo)->m_Unknown_0x34)		// +0x34 the displacement

// The 3.x change flags (packetdefs.h of 3.x).
#define CF_POSITION		(1<<1)
#define CF_TELEPORT		(1<<9)

// LTObject::m_InternalFlags: the object moves now (the 3.x name).
#define IFLAG_MOVING	(1<<1)

#define MAX_CREAL		1e37f

#define MAX_INTERSECTING_OBJECTS	100
#define MAX_CARRIED_OBJECTS			32


// Adds the ticks of its life to a counter (3.x syscounter.h).
class CountAdder
{
public:
					CountAdder(DDWORD *pCount)
					{
						m_pCount = pCount;
						cnt_StartCounter(m_Counter);
					}

					~CountAdder()
					{
						*m_pCount += cnt_EndCounter(m_Counter);
					}

	Counter			m_Counter;
	DDWORD			*m_pCount;
};


// The matrix of a rotation: geomroutines.h (server 0x100084dc is the
// out-of-line copy).


// ------------------------------------------------------------------ //
// Structures.
// ------------------------------------------------------------------ //

// An object that stands on the object that moves, and its position
// relative to it (the 3.x name).
struct StartPosInfo
{
	LTObject	*m_pObj;
	DVector		m_vRelPos;
};


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// Client 0x48be88, server 0x1004e000.
DDWORD g_Ticks_MoveObject;

// Client 0x48be8c, server 0x1004e004.
DDWORD g_nMoveObjectCalls;

// The planes of a box, in the order of GetSmallestPushaway. Client
// 0x48be90, server 0x1004e008. The static initializer is Client
// 0x4374d0, server 0x1001590b.
static DVector g_PushPlanes[6] =
{
	DVector(1.0f, 0.0f, 0.0f),
	DVector(-1.0f, 0.0f, 0.0f),
	DVector(0.0f, 1.0f, 0.0f),
	DVector(0.0f, -1.0f, 0.0f),
	DVector(0.0f, 0.0f, 1.0f),
	DVector(0.0f, 0.0f, -1.0f)
};


// ------------------------------------------------------------------ //
// Helpers.
// ------------------------------------------------------------------ //

// TRUE if the object has a BSP (a world model or a container).
inline BOOL HasWorldModel(LTObject *pObj)
{
	return pObj->m_ObjectType == OT_WORLDMODEL || pObj->m_ObjectType == OT_CONTAINER;
}


// ------------------------------------------------------------------ //
// The physics of one frame.
// ------------------------------------------------------------------ //

// NEAR (both copies): the Client copy has the retail block order and
// differs in registers only. In the server copy, retail keeps pDr in a
// stack slot (ours folds it to pInfo+0x34) and puts the AddGravity
// block at the end. An if block for the first goto and a do/while(0)
// with break for the second give the server block order (238 against
// 368 masked lines) but make the Client copy worse: not kept.
// Client 0x436b50, server 0x100151a5. The 3.x motion.cpp. The
// displacement goes to the MotionInfo (MOTION_OFFSET).
BOOL CalcMotion(MotionInfo *pInfo)
{
	LTObject *pObj;
	DVector *n, *pDr;
	DVector objectNormal, vTemp, q, gravity, slopeVel;
	float timeIntegral, velocityMagSqr, accelMagSqr, dot, fExp;
	BOOL bFriction;

	bFriction = FALSE;
	pObj = pInfo->m_pObject;
	timeIntegral = MOTION_DT(pInfo) * MOTION_DT(pInfo) * 0.5f;
	gravity.Init();

	velocityMagSqr = MOTION_VELOCITY(pInfo)->MagSqr();
	accelMagSqr = MOTION_ACCELERATION(pInfo)->MagSqr();

	// Stop objects that move very slowly.
	if (velocityMagSqr < 0.1f)
	{
		VEC_INIT(*MOTION_VELOCITY(pInfo));
		velocityMagSqr = 0.0f;
	}

	if (accelMagSqr < 0.1f)
	{
		VEC_INIT(*MOTION_ACCELERATION(pInfo));
		accelMagSqr = 0.0f;
	}

	pDr = &MOTION_OFFSET(pInfo);
	pDr->Init();

	if (MOTION_FLAGS(pInfo) & FLAG_GRAVITY)
	{
		if (pObj->m_pStandingOn)
		{
			// Try to disable its physics.
			if (velocityMagSqr < 0.1f && accelMagSqr < 0.1f)
			{
				VEC_SET(pObj->m_Velocity, 0.0f, 0.0f, 0.0f);
				VEC_SET(pObj->m_Acceleration, 0.0f, 0.0f, 0.0f);
				pObj->m_InternalFlags &= ~IFLAG_APPLYPHYSICS;
				return FALSE;
			}

			if (pObj->m_pNodeStandingOn)
			{
				n = &pObj->m_pNodeStandingOn->m_pPlane->m_Normal;
			}
			else
			{
				n = &objectNormal;
				VEC_MULSCALAR(objectNormal, pInfo->m_UnitForce, -1.0f);
			}

			// Make the acceleration parallel to the plane.
			if (accelMagSqr > 0.001f)
			{
				vTemp = n->Cross(*MOTION_ACCELERATION(pInfo));
				if (VEC_MAGSQR(vTemp) > 0.1f)
				{
					DVector vTemp2;

					VEC_NORM(vTemp);
					vTemp2 = vTemp.Cross(*n);
					*MOTION_ACCELERATION(pInfo) = vTemp2 * (float)sqrt(accelMagSqr);
				}
			}

			if (velocityMagSqr <= 0.001f)
				goto AddGravity;

			// The direction along the plane.
			vTemp = n->Cross(*MOTION_VELOCITY(pInfo));
			if (VEC_MAGSQR(vTemp) > 0.001f)
			{
				VEC_NORM(vTemp);
				q = vTemp.Cross(*n);
			}
			else
			{
				VEC_INIT(q);
			}

			dot = MOTION_VELOCITY(pInfo)->Dot(*n);
			if (dot < 0.001f)
			{
				if (VEC_MAGSQR(q) < 0.001)
				{
					MOTION_VELOCITY(pInfo)->Init();
					goto AddGravity;
				}

				if (dot <= -10.0f)
				{
					dot += 10.0f;
					*MOTION_VELOCITY(pInfo) -= *n * dot;
					velocityMagSqr = MOTION_VELOCITY(pInfo)->MagSqr();
				}

				slopeVel = q * q.Dot(*MOTION_VELOCITY(pInfo));
				if (slopeVel.MagSqr() > 1.0f)
				{
					bFriction = TRUE;
				}
				else
				{
					MOTION_VELOCITY(pInfo)->Init();
					velocityMagSqr = 0.0f;
				}
			}

			if (velocityMagSqr >= 0.1f && pInfo->m_ForceMag > 0.001f)
			{
				dot = pInfo->m_Force.Dot(*n);
				if (dot < pInfo->m_SlideRatio * pInfo->m_ForceMag)
					gravity = *n * dot;
				else
					gravity = pInfo->m_Force;
			}
		}
		else
		{
			gravity = pInfo->m_Force;
		}
	}
	else if (velocityMagSqr < 0.1f && accelMagSqr < 0.1f)
	{
		pObj->m_Velocity.Init();
		pObj->m_Acceleration.Init();
		pObj->m_InternalFlags &= ~IFLAG_APPLYPHYSICS;
		return FALSE;
	}

AddGravity:
	*MOTION_ACCELERATION(pInfo) += gravity;

	// With friction:
	// v = (a / k) + (v0 - a / k) * exp(-k * t)
	// x = x0 + (a / k) * t + (k * v0 - a) * (1 - exp(-k * t)) / k^2
	if (bFriction && pObj->m_FrictionCoefficient > 0.0f)
	{
		fExp = (float)exp(-pObj->m_FrictionCoefficient * MOTION_DT(pInfo));
		gravity = *MOTION_ACCELERATION(pInfo) / pObj->m_FrictionCoefficient;
		q = *MOTION_VELOCITY(pInfo) - gravity;
		q *= fExp;
		slopeVel = q + gravity;

		*pDr = gravity * MOTION_DT(pInfo);
		gravity = *MOTION_VELOCITY(pInfo) * pObj->m_FrictionCoefficient;
		gravity -= *MOTION_ACCELERATION(pInfo);
		gravity *= ((1.0f - fExp) / pObj->m_FrictionCoefficient / pObj->m_FrictionCoefficient);
		*pDr += gravity;
		pObj->m_Velocity = slopeVel;
		return TRUE;
	}
	else
	{
		// v = v0 + a * t
		// x = x0 + v0 * t + .5 * a * t^2
		vTemp = *MOTION_ACCELERATION(pInfo) * MOTION_DT(pInfo);
		*pDr = *MOTION_VELOCITY(pInfo) * MOTION_DT(pInfo);
		*pDr += *MOTION_ACCELERATION(pInfo) * (timeIntegral * 0.5f);
		pObj->m_Velocity += vTemp;
		*MOTION_VELOCITY(pInfo) = pObj->m_Velocity;
		return TRUE;
	}
}


// ------------------------------------------------------------------ //
// Standing on objects.
// ------------------------------------------------------------------ //

// Client 0x437590, server 0x1001599c. Detaches the object from the
// object that it stands on.
void DetachObjectStanding(LTObject *pObj)
{
	if (pObj->m_pStandingOn)
	{
		dl_Remove(&pObj->m_StandingOnLink);
		pObj->m_pStandingOn = DNULL;
	}

	pObj->m_pNodeStandingOn = DNULL;
}


// Client 0x4375e0, server 0x100159d0.
void DetachObjectsStandingOn(LTObject *pObj)
{
	DLink *pCur, *pNext;
	LTObject *pStandingObj;

	pCur = pObj->m_ObjectsStandingOn.m_pNext;
	while (pCur != &pObj->m_ObjectsStandingOn)
	{
		pNext = pCur->m_pNext;

		pStandingObj = (LTObject*)pCur->m_pData;
		DetachObjectStanding(pStandingObj);
		pStandingObj->m_InternalFlags |= IFLAG_APPLYPHYSICS;

		pCur = pNext;
	}
}


// Client 0x437620, server 0x10015a05. The object stands on another one.
void SetObjectStanding(LTObject *pObj, LTObject *pStandingOn, Node *pNode)
{
	DetachObjectStanding(pObj);

	if (pStandingOn)
	{
		dl_Insert(&pStandingOn->m_ObjectsStandingOn, &pObj->m_StandingOnLink);
	}

	pObj->m_pStandingOn = pStandingOn;
	pObj->m_pNodeStandingOn = pNode;
}


// ------------------------------------------------------------------ //
// World models.
// ------------------------------------------------------------------ //

// Client 0x437680, server 0x10015a46.
void RetransformWorldModel(LTObject *pWorldModel)
{
	if (((WorldModelInstance*)pWorldModel)->m_pWorldData)
	{
		obj_SetupWorldModelTransform((WorldModelInstance*)pWorldModel);

		if (!(pWorldModel->m_Flags & FLAG_BOXPHYSICS))
		{
			w_TransformWorldModel((WorldModelInstance*)pWorldModel,
				&((WorldModelInstance*)pWorldModel)->m_Transform);
		}
	}
}


// NEAR (Client): same size. In the expanded MatVMul_InPlace_H, the
// compiler adds the three products of a row in another order. The
// server copy is identical.
// Client 0x4376c0, server 0x10015a72. The dims of a world model for its
// rotation.
static void SetupWorldModelDims(LTObject *pObj, DMatrix *pTransform)
{
	WorldModelInstance *pWorldModel;
	DVector pts[8], minPt, maxPt;
	DVector *pPos;
	int i;

	pWorldModel = (WorldModelInstance*)pObj;
	pObj->m_Dims[0] = pWorldModel->m_pWorldData->m_pOriginalBsp->m_MaxBox.x - pWorldModel->m_pWorldData->m_pOriginalBsp->m_MinBox.x;
	pObj->m_Dims[1] = pWorldModel->m_pWorldData->m_pOriginalBsp->m_MaxBox.y - pWorldModel->m_pWorldData->m_pOriginalBsp->m_MinBox.y;
	pObj->m_Dims[2] = pWorldModel->m_pWorldData->m_pOriginalBsp->m_MaxBox.z - pWorldModel->m_pWorldData->m_pOriginalBsp->m_MinBox.z;
	VEC_MULSCALAR(pObj->m_Dims, pObj->m_Dims, 0.5f);

	pPos = &pObj->m_Pos;
	pts[0].Init(pPos->x+pObj->m_Dims.x, pPos->y+pObj->m_Dims.y, pPos->z+pObj->m_Dims.z);
	pts[1].Init(pPos->x+pObj->m_Dims.x, pPos->y-pObj->m_Dims.y, pPos->z+pObj->m_Dims.z);
	pts[2].Init(pPos->x+pObj->m_Dims.x, pPos->y+pObj->m_Dims.y, pPos->z-pObj->m_Dims.z);
	pts[3].Init(pPos->x+pObj->m_Dims.x, pPos->y-pObj->m_Dims.y, pPos->z-pObj->m_Dims.z);

	pts[4].Init(pPos->x-pObj->m_Dims.x, pPos->y+pObj->m_Dims.y, pPos->z+pObj->m_Dims.z);
	pts[5].Init(pPos->x-pObj->m_Dims.x, pPos->y-pObj->m_Dims.y, pPos->z+pObj->m_Dims.z);
	pts[6].Init(pPos->x-pObj->m_Dims.x, pPos->y+pObj->m_Dims.y, pPos->z-pObj->m_Dims.z);
	pts[7].Init(pPos->x-pObj->m_Dims.x, pPos->y-pObj->m_Dims.y, pPos->z-pObj->m_Dims.z);

	minPt.Init(MAX_CREAL, MAX_CREAL, MAX_CREAL);
	maxPt.Init(-MAX_CREAL, -MAX_CREAL, -MAX_CREAL);

	for (i=0; i < 8; i++)
	{
		MatVMul_InPlace_H(pTransform, &pts[i]);
		VEC_MIN(minPt, minPt, pts[i]);
		VEC_MAX(maxPt, maxPt, pts[i]);
	}

	pObj->m_Dims.x = (maxPt.x - minPt.x) * 0.5f;
	pObj->m_Dims.y = (maxPt.y - minPt.y) * 0.5f;
	pObj->m_Dims.z = (maxPt.z - minPt.z) * 0.5f;
	pObj->m_Radius = VEC_MAG(pObj->m_Dims) + 0.1f;
	pObj->m_RadiusSqr = pObj->m_Radius * pObj->m_Radius;
}


// Client 0x438810, server 0x10015cdb. The box of the object from its
// position and dims.
inline void SetObjectBoundingBox(LTObject *pObj, BOOL bTransformWorldModel)
{
	VEC_SUB(pObj->m_MinBox, pObj->m_Pos, pObj->m_Dims);
	VEC_ADD(pObj->m_MaxBox, pObj->m_Dims, pObj->m_Pos);

	if (bTransformWorldModel && HasWorldModel(pObj))
	{
		RetransformWorldModel(pObj);
	}
}


// Client 0x4379f0, server 0x10015cb6. When a world model is made: its
// dims for its first rotation.
void InitialWorldModelRotate(LTObject *pWorldModel)
{
	obj_SetupWorldModelTransform((WorldModelInstance*)pWorldModel);
	SetupWorldModelDims(pWorldModel, &((WorldModelInstance*)pWorldModel)->m_Transform);
	SetObjectBoundingBox(pWorldModel, TRUE);
}


// ------------------------------------------------------------------ //
// MoveState.
// ------------------------------------------------------------------ //

// Server 0x10016204.
inline void MoveState::SetupCall()
{
	m_bServer = m_pAbstract->IsServer();
}


// Server 0x10016214, Client 0x43a6f0.
inline void MoveState::Inherit(MoveState *pOther, LTObject *pObj)
{
	Setup(pOther->m_pWorldBsp, pOther->m_pAbstract, pObj, pOther->m_BPriority);
}


// ------------------------------------------------------------------ //
// Collisions.
// ------------------------------------------------------------------ //

// Server 0x1001623c (Client.exe expands it; its own copy is at
// 0x4391c0). Collides the object with a BSP. P1 gets the final
// position. TRUE if the object hit something.
inline BOOL CollideAgainstWorld(MoveState *pState, WorldBsp *pWorldBsp, LTObject *pObj,
	DVector *pP0, DVector *pP1, BOOL bSlide, BOOL bResponse)
{
	CollideRequest request;
	CollideInfo info;
	float forceMagSqr;

	if (pObj->m_Flags & FLAG_GOTHRUWORLD)
		return FALSE;

	request.m_pAbstract = pState->m_pAbstract;
	request.m_iWorldObj = pState->m_bServer;
	request.m_pCollisionInfo = pState->m_pAbstract->GetCollisionInfo();
	request.m_pWorld = pWorldBsp;
	request.m_pObject = pObj;
	VEC_COPY(request.m_OriginalPos, *pP0);
	VEC_COPY(request.m_NewPos, *pP1);
	VEC_COPY(request.m_Dims, pObj->m_Dims);
	request.m_bStairStep = !!(pObj->m_Flags & FLAG_STAIRSTEP);
	request.m_bSlide = bSlide;

	CollideWithWorld(&request, &info);

	// The final position.
	VEC_COPY(*pP1, info.m_FinalPos);

	if (bResponse)
	{
		// See if it stands on something.
		if (info.m_pStandingOn)
		{
			SetObjectStanding(pObj, info.m_pStandingOn->m_pWorldBsp->m_WorldModels[pState->m_bServer],
				info.m_pStandingOn);
		}

		if (info.m_nHits > 0)
		{
			SetObjectBoundingBox(pObj, TRUE);

			forceMagSqr = info.m_vForce.MagSqr();
			if (forceMagSqr >= pObj->m_ForceIgnoreLimitSqr)
			{
				pState->m_pAbstract->DoTouchNotify(pObj,
					pState->m_pAbstract->GetCollisionInfo()->m_hObject,
					info.m_VelOffset, (float)sqrt(forceMagSqr));
			}

			// Apply the velocity offset.
			VEC_ADD(pObj->m_Velocity, info.m_VelOffset, pObj->m_Velocity);
		}
	}

	return info.m_nHits > 0;
}


// Client 0x438310, server 0x10016398. TRUE if the boxes intersect by more
// than the tolerance.
static BOOL DoBoxesIntersect(DVector *pMin1, DVector *pMax1, DVector *pMin2, DVector *pMax2, float fTolerance)
{
	if (pMin1->x - pMax2->x >= -fTolerance || pMax1->x - pMin2->x <= fTolerance ||
		pMin1->y - pMax2->y >= -fTolerance || pMax1->y - pMin2->y <= fTolerance ||
		pMin1->z - pMax2->z >= -fTolerance || pMax1->z - pMin2->z <= fTolerance)
	{
		return FALSE;
	}
	else
	{
		return TRUE;
	}
}


// Client 0x438890, server 0x1001640a. TRUE if the two objects intersect.
// *bWorldModel is TRUE if one of them is a world model.
inline BOOL DoObjectsIntersect(LTObject *pObj1, LTObject *pObj2,
	DVector *pObj1MinBox, DVector *pObj1MaxBox, DVector *pObj2MinBox, DVector *pObj2MaxBox,
	float boxTolerance, BOOL *bWorldModel)
{
	LTObject *pWorldModel;
	DVector *pOtherMinBox, *pOtherMaxBox;

	if (!DoBoxesIntersect(pObj1MinBox, pObj1MaxBox, pObj2MinBox, pObj2MaxBox, boxTolerance))
		return FALSE;

	// If one of them is a world model, do a better test.
	pWorldModel = DNULL;
	if (HasWorldModel(pObj1) && !(pObj1->m_Flags & FLAG_BOXPHYSICS))
	{
		pWorldModel = pObj1;
		pOtherMinBox = pObj2MinBox;
		pOtherMaxBox = pObj2MaxBox;
	}
	else if (HasWorldModel(pObj2) && !(pObj2->m_Flags & FLAG_BOXPHYSICS))
	{
		pWorldModel = pObj2;
		pOtherMinBox = pObj1MinBox;
		pOtherMaxBox = pObj1MaxBox;
	}

	if (pWorldModel)
	{
		*bWorldModel = TRUE;
		if (DoesSegmentIntersectBSP(((WorldModelInstance*)pWorldModel)->m_pWorldData->m_pOriginalBsp->m_RootNode,
			pOtherMinBox, pOtherMaxBox))
			return TRUE;
		else
			return FALSE;
	}

	*bWorldModel = FALSE;
	return TRUE;
}


// Server 0x1001669e (Client.exe expands it). The box that the move goes
// through.
inline void GetMovementBox(DVector *pvMoveMin, DVector *pvMoveMax, DVector *pvDeltaPos, DVector *pMinBox, DVector *pMaxBox)
{
	VEC_COPY(*pvMoveMin, *pMinBox);
	VEC_COPY(*pvMoveMax, *pMaxBox);

	if (pvDeltaPos->x > 0.0f)
	{
		pvMoveMin->x -= pvDeltaPos->x;
	}
	else if (pvDeltaPos->x < 0.0f)
	{
		pvMoveMax->x -= pvDeltaPos->x;
	}

	if (pvDeltaPos->y > 0.0f)
	{
		pvMoveMin->y -= pvDeltaPos->y;
	}
	else if (pvDeltaPos->y < 0.0f)
	{
		pvMoveMax->y -= pvDeltaPos->y;
	}

	if (pvDeltaPos->z > 0.0f)
	{
		pvMoveMin->z -= pvDeltaPos->z;
	}
	else if (pvDeltaPos->z < 0.0f)
	{
		pvMoveMax->z -= pvDeltaPos->z;
	}
}


// Client 0x438940, server 0x10016876. Gives each object a touch
// notification and puts them in the containers.
inline void DoNonsolidCollision(MoveAbstract *pAbstract, LTObject *pObj1, LTObject *pObj2)
{
	CollisionInfo *pInfo;
	DVector zeroVec;

	pInfo = pAbstract->GetCollisionInfo();

	VEC_INIT(pInfo->m_Plane.m_Normal);
	pInfo->m_Plane.m_Dist = 0.0f;
	pInfo->m_hPoly = 0;

	zeroVec.Init();

	if (pObj1->m_Flags & FLAG_TOUCH_NOTIFY)
	{
		pAbstract->DoTouchNotify(pObj1, pObj2, zeroVec, 0.0f);
	}

	if (pObj2->m_Flags & FLAG_TOUCH_NOTIFY)
	{
		pAbstract->DoTouchNotify(pObj2, pObj1, zeroVec, 0.0f);
	}

	if (pObj1->m_ObjectType == OT_CONTAINER)
	{
		pAbstract->PutObjectInContainer(pObj2, pObj1);
	}

	if (pObj2->m_ObjectType == OT_CONTAINER)
	{
		pAbstract->PutObjectInContainer(pObj1, pObj2);
	}
}


// Client 0x4389e0, server 0x10016916. Collides two solid objects; one of
// them is a world model. TRUE if the mover is stopped.
// NEAR (both): server 926 of 930 bytes, 28 blocks; the x87 order and
// the stores of vecTo, pos1 and vDir (retail keeps vecTo.x on the FPU
// stack and copies vDir with movsd after pos1). Client 1898 of 2009
// bytes: the inline budget. Retail calls MagSqr (in vDir.Norm()) and
// the DVector(x,y,z) constructor (0x43bc50, 0x43bc30) and other
// callees out of line; ours expands other calls. Tried (srv-near-5):
// VEC_SUB and VEC_ADD for vecTo and pos1, VEC_SUB only, and
// vecTo + pos2 (server 16 or 17 blocks but smaller, Client worse).
inline BOOL DoSolidWMCollision(MoveState *pState, LTObject *pTestObj,
	DVector *pStartPos, DVector *pDestPos, BOOL bResponse, BOOL *bCollision)
{
	DVector pos1, pos2, vecTo, vDir;
	DVector minBox, maxBox;
	BOOL bWorldModel;
	MoveState moveState;

	*bCollision = FALSE;

	// A world model moves into an object.
	if (HasWorldModel(pState->m_pObj))
	{
		// pState->m_pObj pushes pTestObj.
		pos2 = pTestObj->m_Pos;

		vecTo = *pDestPos - *pStartPos;
		pos1 = pos2 + vecTo;

		vDir = vecTo;
		vDir.Norm();
		pos1 += vDir * 0.5f;

		// Does the blocker hit the mover at a point of the move?
		if (!CollideAgainstWorld(pState,
			((WorldModelInstance*)pState->m_pObj)->m_pWorldData->m_pOriginalBsp,
			pTestObj, &pos1, &pos2, !(pState->m_pObj->m_Flags & FLAG_NOSLIDING), bResponse))
		{
			return FALSE;
		}

		*bCollision = TRUE;

		if (pState->m_pAbstract->ShouldPushObject(pState, pState->m_pObj, pTestObj))
		{
			// Move the blocker to its new position.
			moveState.Inherit(pState, pTestObj);
			MoveObject(&moveState, pos2, MO_DETACHSTANDING|MO_SETCHANGEFLAG|MO_MOVESTANDINGONS);

			minBox.x = pTestObj->m_MinBox.x + 0.1f;
			minBox.y = pTestObj->m_MinBox.y + 0.1f;
			minBox.z = pTestObj->m_MinBox.z + 0.1f;

			maxBox.x = pTestObj->m_MaxBox.x - 0.1f;
			maxBox.y = pTestObj->m_MaxBox.y - 0.1f;
			maxBox.z = pTestObj->m_MaxBox.z - 0.1f;

			if (!DoObjectsIntersect(pState->m_pObj, pTestObj,
				&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox,
				&minBox, &maxBox, 0.1f, &bWorldModel))
			{
				return FALSE;
			}

			// They still intersect: crush pTestObj.
			pState->m_pAbstract->DoCrush(pTestObj, pState->m_pObj);
		}

		// Move the world model back a little.
		vecTo = pTestObj->m_Pos - pos2;
		*pDestPos += vecTo;
		return TRUE;
	}
	// An object moves into a world model.
	else
	{
		pos2 = *pDestPos;

		if (!CollideAgainstWorld(pState,
			((WorldModelInstance*)pTestObj)->m_pWorldData->m_pOriginalBsp,
			pState->m_pObj, pStartPos, &pos2, !(pState->m_pObj->m_Flags & FLAG_NOSLIDING), bResponse))
		{
			return FALSE;
		}

		*bCollision = TRUE;

		if (!pState->m_pAbstract->ShouldPushObject(pState, pState->m_pObj, pTestObj))
		{
			*pDestPos = pos2;
			return TRUE;
		}

		vecTo = *pDestPos - pos2;
		pos1 = pTestObj->m_Pos + vecTo;

		// Move the blocker to its new position.
		moveState.Inherit(pState, pTestObj);
		MoveObject(&moveState, pos1, MO_DETACHSTANDING|MO_SETCHANGEFLAG|MO_MOVESTANDINGONS);

		minBox.x = pTestObj->m_MinBox.x + 0.1f;
		minBox.y = pTestObj->m_MinBox.y + 0.1f;
		minBox.z = pTestObj->m_MinBox.z + 0.1f;

		maxBox.x = pTestObj->m_MaxBox.x - 0.1f;
		maxBox.y = pTestObj->m_MaxBox.y - 0.1f;
		maxBox.z = pTestObj->m_MaxBox.z - 0.1f;

		if (!DoObjectsIntersect(pState->m_pObj, pTestObj,
			&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox,
			&minBox, &maxBox, 0.1f, &bWorldModel))
		{
			return FALSE;
		}

		// They still intersect: crush pTestObj.
		pState->m_pAbstract->DoCrush(pTestObj, pState->m_pObj);

		// Move the mover back a little.
		vecTo = pTestObj->m_Pos - pos1;
		*pDestPos += vecTo;
		return TRUE;
	}
}


// Client 0x4397f0, server 0x10017060. The smallest move that takes the
// mover box out of the blocker box.
static void GetSmallestPushaway(DVector *pMoverMin, DVector *pMoverMax,
	DVector *pBlockerMin, DVector *pBlockerMax, DVector *pPushAmount, int *pPushPlane)
{
	float minPush, testPush;
	int minPushDim, i, curPushPlane, minPushPlane;

	minPush = MAX_CREAL;
	minPushDim = 0;
	curPushPlane = 0;
	minPushPlane = 0;

	for (i=0; i < 3; i++)
	{
		testPush = (*pBlockerMax)[i] - (*pMoverMin)[i];
		if (fabs(testPush) < fabs(minPush))
		{
			minPush = testPush;
			minPushDim = i;
			minPushPlane = curPushPlane;
		}
		++curPushPlane;

		testPush = (*pBlockerMin)[i] - (*pMoverMax)[i];
		if (fabs(testPush) < fabs(minPush))
		{
			minPush = testPush;
			minPushDim = i;
			minPushPlane = curPushPlane;
		}
		++curPushPlane;
	}

	pPushAmount->Init(0.0f, 0.0f, 0.0f);
	VEC_INDEX(*pPushAmount, minPushDim) = minPush;
	*pPushPlane = minPushPlane;
}


// Client 0x4393c0, server 0x10016cb8. Collides two solid objects with
// their boxes. TRUE if the mover is stopped.
static BOOL DoSolidBBoxCollision(MoveState *pState, LTObject *pTestObj,
	DVector *pStartPos, DVector *pDestPos)
{
	DVector pushAmount, newPos;
	int pushPlane;
	float fPlaneDist;
	DVector vDeltaPos, vNormal;
	float fDot1, fDot2;
	MoveState moveState;

	// If one of the objects does not slide, get the movement delta.
	if ((pTestObj->m_Flags & FLAG_NOSLIDING) || (pState->m_pObj->m_Flags & FLAG_NOSLIDING))
	{
		VEC_SUB(vDeltaPos, *pDestPos, *pStartPos);
	}

	// The pusher has a higher blocking priority: it moves the blocker.
	if (pState->m_pAbstract->ShouldPushObject(pState, pState->m_pObj, pTestObj))
	{
		GetSmallestPushaway(&pTestObj->m_MinBox, &pTestObj->m_MaxBox,
			&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox, &pushAmount, &pushPlane);

		if (pushPlane & 1)
			fPlaneDist = -VEC_INDEX(pState->m_pObj->m_MinBox, (pushPlane - 1) >> 1);
		else
			fPlaneDist = VEC_INDEX(pTestObj->m_MaxBox, pushPlane >> 1);

		// Was it pushed up?
		if (pushPlane == 2 || pushPlane == 3)
		{
			// The higher object stands on the lower one.
			if (pState->m_pObj->m_Pos.y > pTestObj->m_Pos.y)
			{
				if (pDestPos->y < pStartPos->y)
					SetObjectStanding(pState->m_pObj, pTestObj, DNULL);
			}
			else
			{
				if (pDestPos->y > pStartPos->y)
					SetObjectStanding(pTestObj, pState->m_pObj, DNULL);
			}
		}

		if (!(pTestObj->m_Flags & FLAG_NOSLIDING))
		{
			VEC_ADD(newPos, pushAmount, pTestObj->m_Pos);
		}
		else
		{
			fDot2 = -VEC_MAG(pushAmount);
			VEC_DIVSCALAR(vNormal, pushAmount, -fDot2);

			fDot1 = VEC_DOT(vNormal, vDeltaPos) + fDot2;
			VEC_MULSCALAR(newPos, vDeltaPos, 1.0f - (-fDot1 / (fDot2 - fDot1)));
			VEC_ADD(newPos, newPos, pTestObj->m_Pos);
		}

		moveState.Inherit(pState, pTestObj);
		MoveObject(&moveState, newPos, MO_DETACHSTANDING|MO_SETCHANGEFLAG|MO_MOVESTANDINGONS);

		DoInterObjectCollisionResponse(pState->m_pAbstract, pTestObj,
			pState->m_pObj, &g_PushPlanes[pushPlane], fPlaneDist);

		if (DoBoxesIntersect(&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox,
			&pTestObj->m_MinBox, &pTestObj->m_MaxBox, 0.1f))
		{
			// They still intersect: crush pTestObj.
			pState->m_pAbstract->DoCrush(pTestObj, pState->m_pObj);
		}
		else
		{
			return FALSE;
		}
	}

	// The smallest move that takes the mover out.
	GetSmallestPushaway(&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox,
		&pTestObj->m_MinBox, &pTestObj->m_MaxBox, &pushAmount, &pushPlane);

	if (pushPlane & 1)
		fPlaneDist = -VEC_INDEX(pTestObj->m_MinBox, (pushPlane - 1) >> 1);
	else
		fPlaneDist = VEC_INDEX(pTestObj->m_MaxBox, pushPlane >> 1);

	if (pushPlane == 2 || pushPlane == 3)
	{
		if (pState->m_pObj->m_Pos.y > pTestObj->m_Pos.y)
		{
			if (pDestPos->y < pStartPos->y)
				SetObjectStanding(pState->m_pObj, pTestObj, DNULL);
		}
		else
		{
			if (pDestPos->y > pStartPos->y)
				SetObjectStanding(pTestObj, pState->m_pObj, DNULL);
		}
	}

	if (!(pState->m_pObj->m_Flags & FLAG_NOSLIDING))
	{
		VEC_ADD(*pDestPos, pushAmount, *pDestPos);
	}
	else
	{
		fDot2 = -VEC_MAG(pushAmount);
		VEC_DIVSCALAR(vNormal, pushAmount, -fDot2);

		fDot1 = fDot2 - VEC_DOT(vNormal, vDeltaPos);
		VEC_MULSCALAR(*pDestPos, vDeltaPos, -fDot1 / (fDot2 - fDot1));
		VEC_ADD(*pDestPos, *pDestPos, *pStartPos);
	}

	DoInterObjectCollisionResponse(pState->m_pAbstract, pState->m_pObj,
		pTestObj, &g_PushPlanes[pushPlane], fPlaneDist);

	return TRUE;
}


// Server 0x100175ed (Client.exe expands it). TRUE if one of the objects
// is a world model without box physics.
inline BOOL IsWorldModel(LTObject *pObj1, LTObject *pObj2)
{
	if (HasWorldModel(pObj1) && !(pObj1->m_Flags & FLAG_BOXPHYSICS))
	{
		return TRUE;
	}
	else if (HasWorldModel(pObj2) && !(pObj2->m_Flags & FLAG_BOXPHYSICS))
	{
		return TRUE;
	}

	return FALSE;
}


// Client 0x4398a0, server 0x1001714e. The object moves more than its
// size: test the object at the planes of the blocker on its path. TRUE
// if the mover is stopped.
// NEAR (both): server 1165 of 1183 bytes (41 blocks), Client 3561 of
// 3664. Retail strength-reduces the index i into pointers to
// m_vDeltaPos[i] and m_MaxBox[i] and computes t1 as fld min; fsub
// start; fdiv delta. Tried (srv-near-5): DDWORD i; an if/else for
// bPushAway (no change).
static BOOL CheckIntersectOnMovement(MoveState *pState, LTObject *pTestObj)
{
	float t1, t2, tClosest, tFarthest;
	int i, nIterations;
	BOOL bCollide, bMoved, bStopped;
	BOOL bPushAway, bWorldModel, bClosestIsT1;
	DVector vTempDestPos;

	bPushAway = (pTestObj->m_Flags & FLAG_SOLID) && (pState->m_pObj->m_Flags & FLAG_SOLID);

	nIterations = 0;
	bWorldModel = IsWorldModel(pState->m_pObj, pTestObj);

	do
	{
		// Put the mover on each plane of the blocker and see if the
		// objects collide.
		bMoved = bCollide = bStopped = FALSE;
		for (i=0; i < 3 && !bCollide; i++)
		{
			// t == 0.0f is the start position.
			t1 = t2 = 0.0f;

			if (VEC_INDEX(pState->m_vDeltaPos, i) < 0.0f || VEC_INDEX(pState->m_vDeltaPos, i) > 0.0f)
			{
				t1 = (VEC_INDEX(pTestObj->m_MinBox, i) - VEC_INDEX(*pState->m_pStartPos, i)) / VEC_INDEX(pState->m_vDeltaPos, i);
				t1 = DCLAMP(t1, 0.0f, 1.0f);
				t2 = (VEC_INDEX(pTestObj->m_MaxBox, i) - VEC_INDEX(*pState->m_pStartPos, i)) / VEC_INDEX(pState->m_vDeltaPos, i);
				t2 = DCLAMP(t2, 0.0f, 1.0f);
			}

			if (t1 < t2)
			{
				bClosestIsT1 = TRUE;
				tClosest = t1;
				tFarthest = t2;
			}
			else
			{
				bClosestIsT1 = FALSE;
				tClosest = t2;
				tFarthest = t1;
			}

			if (tClosest > 0.0f || bWorldModel)
			{
				if (!bPushAway ||
					(bClosestIsT1 && VEC_INDEX(pState->m_vDeltaPos, i) > 0.0f) ||
					(!bClosestIsT1 && VEC_INDEX(pState->m_vDeltaPos, i) < 0.0f))
				{
					bMoved = TRUE;
					VEC_LERP(pState->m_pObj->m_Pos, *pState->m_pStartPos, pState->m_vDestPos, tClosest);
					SetObjectBoundingBox(pState->m_pObj, TRUE);

					if (DoBoxesIntersect(&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox,
						&pTestObj->m_MinBox, &pTestObj->m_MaxBox, 0.01f))
					{
						bCollide = TRUE;
					}
				}
			}

			if (!bCollide && (tFarthest > 0.0f || bWorldModel))
			{
				if (!bPushAway ||
					(bClosestIsT1 && VEC_INDEX(pState->m_vDeltaPos, i) < 0.0f) ||
					(!bClosestIsT1 && VEC_INDEX(pState->m_vDeltaPos, i) > 0.0f))
				{
					bMoved = TRUE;
					VEC_LERP(pState->m_pObj->m_Pos, *pState->m_pStartPos, pState->m_vDestPos, tFarthest);
					SetObjectBoundingBox(pState->m_pObj, TRUE);

					if (DoBoxesIntersect(&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox,
						&pTestObj->m_MinBox, &pTestObj->m_MaxBox, 0.01f))
					{
						bCollide = TRUE;
					}
				}
			}

			if (bMoved && !bCollide)
			{
				bMoved = FALSE;

				// Back to the end of the move.
				VEC_ADD(pState->m_pObj->m_Pos, *pState->m_pStartPos, pState->m_vDeltaPos);
				SetObjectBoundingBox(pState->m_pObj, TRUE);
			}
		}

		if (bCollide)
		{
			if (bPushAway)
			{
				if (bWorldModel)
				{
					pState->m_pObj->m_Pos = pState->m_vDestPos;
					SetObjectBoundingBox(pState->m_pObj, TRUE);

					bStopped = DoSolidWMCollision(pState, pTestObj, pState->m_pStartPos,
						&pState->m_vDestPos, TRUE, &bCollide);

					if (bStopped)
					{
						pState->m_pObj->m_Pos = pState->m_vDestPos;
						SetObjectBoundingBox(pState->m_pObj, TRUE);
					}
				}
				else
				{
					bStopped = DoSolidBBoxCollision(pState, pTestObj, pState->m_pStartPos,
						&pState->m_pObj->m_Pos);
				}
			}
			else
			{
				// With a world model, see if it really hits it.
				bStopped = TRUE;
				if (bWorldModel)
				{
					vTempDestPos = pState->m_vDestPos;

					if (HasWorldModel(pTestObj) && !(pTestObj->m_Flags & FLAG_BOXPHYSICS))
					{
						bStopped = CollideAgainstWorld(pState,
							((WorldModelInstance*)pTestObj)->m_pWorldData->m_pOriginalBsp,
							pState->m_pObj, pState->m_pStartPos, &vTempDestPos, FALSE, FALSE);
					}
					else if (HasWorldModel(pState->m_pObj) && !(pState->m_pObj->m_Flags & FLAG_BOXPHYSICS))
					{
						bStopped = CollideAgainstWorld(pState,
							((WorldModelInstance*)pState->m_pObj)->m_pWorldData->m_pOriginalBsp,
							pTestObj, pState->m_pStartPos, &vTempDestPos, FALSE, FALSE);
					}
				}

				if (bStopped)
				{
					DoNonsolidCollision(pState->m_pAbstract, pTestObj, pState->m_pObj);
				}

				bStopped = FALSE;
			}
		}

		// The mover moved and nothing stopped it: to the end of the move.
		if (bMoved && !bStopped)
		{
			VEC_ADD(pState->m_pObj->m_Pos, *pState->m_pStartPos, pState->m_vDeltaPos);
			SetObjectBoundingBox(pState->m_pObj, TRUE);
		}
	}
	while (bPushAway && bCollide && !bStopped && nIterations++ < 10);

	return bStopped;
}


// Server 0x10016740 (Client.exe expands it). TRUE if the mover is
// stopped.
inline BOOL MaybeCollide(MoveState *pState, LTObject *pTestObj)
{
	BOOL bStopped, bWorldModel, bCollision;

	// Do not move objects that move now.
	if (pTestObj->m_InternalFlags & IFLAG_MOVING)
		return FALSE;

	// The object moves more than its size: it can go through the blocker.
	if (pState->m_pObj->m_Dims.x < fabs(pState->m_vDeltaPos.x) ||
		pState->m_pObj->m_Dims.y < fabs(pState->m_vDeltaPos.y) ||
		pState->m_pObj->m_Dims.z < fabs(pState->m_vDeltaPos.z))
	{
		return CheckIntersectOnMovement(pState, pTestObj);
	}

	if (!DoObjectsIntersect(pState->m_pObj, pTestObj,
		&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox,
		&pTestObj->m_MinBox, &pTestObj->m_MaxBox, 0.0f, &bWorldModel))
	{
		return FALSE;
	}

	if ((pTestObj->m_Flags & FLAG_SOLID) && (pState->m_pObj->m_Flags & FLAG_SOLID))
	{
		if (bWorldModel)
		{
			bStopped = DoSolidWMCollision(pState, pTestObj, pState->m_pStartPos,
				&pState->m_vDestPos, TRUE, &bCollision);

			if (bStopped)
				pState->m_pObj->m_Pos = pState->m_vDestPos;

			return bStopped;
		}
		else
		{
			bStopped = DoSolidBBoxCollision(pState, pTestObj, pState->m_pStartPos,
				&pState->m_vDestPos);

			if (bStopped)
				pState->m_pObj->m_Pos = pState->m_vDestPos;

			return bStopped;
		}
	}

	// Tell the objects.
	DoNonsolidCollision(pState->m_pAbstract, pTestObj, pState->m_pObj);
	return FALSE;
}


// Client 0x43a720, server 0x10017621. Finds the objects that can touch
// the box of the move: a walk of the object tree with a stack. The
// objects of the server are at the head of each list, the objects of
// the client at the tail (obj_LinkIntoWorld).
static void FindObjectsInBox(MoveState *pState, ObjectTreeNode *pNode,
	LTObject **pObjects, int *pnObjects)
{
	ObjectTreeNode *stack[1000], **pStack;
	DLink *pCur;
	LTObject *pObj;
	float dist;

	*pnObjects = 0;
	pStack = stack;

	for (;;)
	{
		// At the end of a branch: go back to the last branch on the stack.
		while (pNode->m_pNode->m_Flags & (NF_IN|NF_OUT))
		{
			if (pStack == stack)
				return;

			--pStack;
			pNode = *pStack;
		}

		pCur = pNode->m_Objects[pState->m_bServer];
		while (pCur != &pNode->m_Objects)
		{
			pObj = (LTObject*)pCur->m_pData;
			if ((pObj->sd != DNULL) != pState->m_bServer)
				break;

			if (pObj != pState->m_pObj &&
				((pObj->m_Flags & (FLAG_SOLID|FLAG_TOUCH_NOTIFY)) || pObj->m_ObjectType == OT_CONTAINER) &&
				(pState->m_bServer || (!(pObj->m_Flags & FLAG_CLIENTNONSOLID) && (pObj->m_Flags & FLAG_SOLID))) &&
				DoBoxesIntersect(&pObj->m_MinBox, &pObj->m_MaxBox, &pState->m_vMoveMin, &pState->m_vMoveMax, -1.0f))
			{
				pObjects[*pnObjects] = pObj;
				(*pnObjects)++;
				if (*pnObjects >= MAX_INTERSECTING_OBJECTS)
					return;
			}

			pCur = (*pCur)[pState->m_bServer];
		}

		dist = DIST_TO_PLANE(pState->m_vMoveCenter, *pNode->m_pNode->m_pPlane);
		if (dist < -pState->m_fMoveRadius)
		{
			pNode = pNode->m_Sides[0];
		}
		else if (dist > pState->m_fMoveRadius)
		{
			pNode = pNode->m_Sides[1];
		}
		else
		{
			*pStack = pNode->m_Sides[1];
			++pStack;
			pNode = pNode->m_Sides[0];
		}
	}
}


// NEAR (Client): retail calls DVector::operator- (Client 0x43bca0) for
// the last m_vDeltaPos; ours expands it and calls the DVector(x,y,z)
// constructor instead (the inline budget, 12 bytes more stack). The
// server copy is identical. .Mag() for one or both VEC_MAGs (the 3.x
// form) spends the budget too early and loses the server copy.
// Client 0x4383a0, server 0x100164a2. Collides the object that moves
// with the other objects.
static void DetectAndProcessCollisions(MoveState *pState, DVector *pStartPos, DVector *pDestPos)
{
	int i, nRestarts;
	LTObject *pTestObj;
	LTObject *pHitObjects[2];
	LTObject **pObjects;
	LTObject *objectArray[MAX_INTERSECTING_OBJECTS];
	int nObjects;

	pState->m_pStartPos = pStartPos;
	pState->m_vDestPos = *pDestPos;
	pState->m_vDeltaPos = *pDestPos - *pStartPos;
	pState->m_vMoveCenter = *pStartPos + pState->m_vDeltaPos * 0.5f;
	pState->m_fMoveRadius = (VEC_MAG(pState->m_vDeltaPos) * 0.5f) + VEC_MAG(pState->m_pObj->m_Dims);

	GetMovementBox(&pState->m_vMoveMin, &pState->m_vMoveMax, &pState->m_vDeltaPos,
		&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox);

	if (pState->m_CustomTestObjects)
	{
		pObjects = pState->m_CustomTestObjects;
		nObjects = pState->m_nCustomTestObjects;
	}
	else
	{
		pObjects = objectArray;
		FindObjectsInBox(pState, pState->m_pWorldBsp->m_ObjRootNode, objectArray, &nObjects);
	}

	pHitObjects[0] = pHitObjects[1] = DNULL;

	for (i=nObjects-1, nRestarts=0; i >= 0 && nRestarts < 10; i--)
	{
		pTestObj = pObjects[i];

		if (MaybeCollide(pState, pTestObj))
		{
			// It hit this object last time or the time before: stop.
			if (pTestObj == pHitObjects[0] || pTestObj == pHitObjects[1])
				return;

			pHitObjects[nRestarts & 1] = pTestObj;

			SetObjectBoundingBox(pState->m_pObj, TRUE);

			i = nObjects;
			nRestarts++;

			pState->m_vDestPos = pState->m_pObj->m_Pos;
			pState->m_vDeltaPos = pState->m_vDestPos - *pStartPos;
		}
	}
}


// ------------------------------------------------------------------ //
// MoveObject.
// ------------------------------------------------------------------ //

// NEAR (Client): same size. In the expanded SetObjectBoundingBox, four
// fadd instructions have the operands in the other order (Pos + Dims
// against Dims + Pos), and one store moves. The server copy is
// identical. The operand order of VEC_ADD does not change the code;
// "(pObj->m_Pos.x)" in SetObjectBoundingBox fixes the x add here but
// changes four identical functions.
// Client 0x437a80, server 0x10015d53. THE function to move an object.
// It moves MAX_CARRIED_OBJECTS objects that stand on it.
void MoveObject(MoveState *pState, DVector P1, DDWORD flags)
{
	LTObject *pWasStandingOnObj;
	LTObject *pObjOn;
	DVector startPos, delta;
	DLink *pCur;
	StartPosInfo startPosInfo[MAX_CARRIED_OBJECTS];
	int nNumObjectsStanding;
	BOOL bWorldModel;
	MoveState moveState;
	CollisionInfo collisionInfo, *pOldCollisionInfo;

	pState->SetupCall();

	// Do not move again if it moves now.
	if (pState->m_pObj->m_InternalFlags & IFLAG_MOVING)
		return;

	// Save some work if we can.
	if (pState->m_pAbstract->CanOptimizeObject(pState->m_pObj))
	{
		VEC_COPY(pState->m_pObj->m_Pos, P1);
		return;
	}

	VEC_SUB(delta, P1, pState->m_pObj->m_Pos);
	if (VEC_MAGSQR(delta) < 0.0001f)
		return;

	++g_nMoveObjectCalls;

	pState->m_pAbstract->CheckMaxPos(pState, &P1);

	CountAdder cnt(&g_Ticks_MoveObject);

	// Stack the collision info: this function is re-entrant.
	pOldCollisionInfo = pState->m_pAbstract->GetCollisionInfo();
	pState->m_pAbstract->GetCollisionInfo() = &collisionInfo;
	memset(&collisionInfo, 0, sizeof(CollisionInfo));

	pState->m_pAbstract->BreakContainerLinks(pState->m_pObj);

	// The moving flag: the objects that it pushes cannot move it. The
	// physics flag: physics next time.
	pState->m_pObj->m_InternalFlags |= IFLAG_MOVING | IFLAG_APPLYPHYSICS;

	if (flags & MO_TELEPORT)
	{
		VEC_COPY(startPos, P1);
	}
	else
	{
		VEC_COPY(startPos, pState->m_pObj->m_Pos);
	}

	// The object that it stands on.
	if (pState->m_pObj->m_pStandingOn && !pState->m_pObj->m_pNodeStandingOn && !(flags & MO_TELEPORT))
		pWasStandingOnObj = pState->m_pObj->m_pStandingOn;
	else
		pWasStandingOnObj = DNULL;

	if (flags & MO_MOVESTANDINGONS)
	{
		// Keep the objects that stand on it, to move them later.
		pCur = pState->m_pObj->m_ObjectsStandingOn.m_pNext;
		nNumObjectsStanding = -1;

		while (pCur != &pState->m_pObj->m_ObjectsStandingOn)
		{
			pObjOn = (LTObject*)pCur->m_pData;
			pCur = pCur->m_pNext;

			// RETAIL BUG: the test lets nNumObjectsStanding reach
			// MAX_CARRIED_OBJECTS, so the 33rd object is written past
			// the end of startPosInfo.
#ifdef LITHTECH_MODERN
			if (!(pObjOn->m_Flags & FLAG_DONTFOLLOWSTANDING) && nNumObjectsStanding < MAX_CARRIED_OBJECTS - 1)	// M-B44
#else
			if (!(pObjOn->m_Flags & FLAG_DONTFOLLOWSTANDING) && nNumObjectsStanding < MAX_CARRIED_OBJECTS)
#endif
			{
				nNumObjectsStanding++;
				startPosInfo[nNumObjectsStanding].m_pObj = pObjOn;
				VEC_SUB(startPosInfo[nNumObjectsStanding].m_vRelPos, pObjOn->m_Pos, pState->m_pObj->m_Pos);
			}
			else
			{
				DetachObjectStanding(pObjOn);
			}
		}
	}
	else
	{
		DetachObjectsStandingOn(pState->m_pObj);
	}

	if ((pState->m_pObj->m_Flags & (FLAG_SOLID|FLAG_TOUCH_NOTIFY)) || pState->m_pObj->m_ObjectType == OT_CONTAINER)
	{
		if (!(flags & MO_TELEPORT))
		{
			// Remove the small parts of the move.
			if (fabs(delta.x) < 0.001f)
				delta.x = 0.0f;

			if (fabs(delta.y) < 0.001f)
				delta.y = 0.0f;

			if (fabs(delta.z) < 0.001f)
				delta.z = 0.0f;

			VEC_ADD(P1, startPos, delta);
		}

		if (flags & MO_DETACHSTANDING)
			DetachObjectStanding(pState->m_pObj);

		VEC_COPY(pState->m_pObj->m_Pos, P1);
		SetObjectBoundingBox(pState->m_pObj, TRUE);

		// Collide it with the other objects.
		DetectAndProcessCollisions(pState, &startPos, &pState->m_pObj->m_Pos);
	}
	else
	{
		VEC_COPY(pState->m_pObj->m_Pos, P1);
	}

	// Collide it with the world.
	if (!(flags & MO_TELEPORT) && !(flags & MO_GOTHRUWORLD))
	{
		CollideAgainstWorld(pState, pState->m_pWorldBsp, pState->m_pObj, &startPos,
			&pState->m_pObj->m_Pos, !(pState->m_pObj->m_Flags & FLAG_NOSLIDING), TRUE);
	}

	SetObjectBoundingBox(pState->m_pObj, TRUE);
	obj_LinkIntoWorld(pState->m_pWorldBsp, pState->m_pObj, &pState->m_pObj->m_Pos, pState->m_pObj->m_Radius);

	if (flags & MO_MOVESTANDINGONS)
	{
		// Move all the objects that stood on it by the same amount.
		while (nNumObjectsStanding >= 0)
		{
			pObjOn = startPosInfo[nNumObjectsStanding].m_pObj;
			VEC_ADD(delta, pState->m_pObj->m_Pos, startPosInfo[nNumObjectsStanding].m_vRelPos);

			moveState.Inherit(pState, pObjOn);
			MoveObject(&moveState, delta, MO_DETACHSTANDING|MO_SETCHANGEFLAG|MO_MOVESTANDINGONS|(flags & MO_TELEPORT));

			// It still stands on it if it is near.
			if (DoBoxesIntersect(&pObjOn->m_MinBox, &pObjOn->m_MaxBox,
				&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox, -0.01f))
			{
				SetObjectStanding(pObjOn, pState->m_pObj, DNULL);
			}

			nNumObjectsStanding--;
		}
	}

	if (pWasStandingOnObj && !HasWorldModel(pWasStandingOnObj))
	{
		if (DoObjectsIntersect(pWasStandingOnObj, pState->m_pObj,
			&pWasStandingOnObj->m_MinBox, &pWasStandingOnObj->m_MaxBox,
			&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox, -0.01f, &bWorldModel))
		{
			SetObjectStanding(pState->m_pObj, pWasStandingOnObj, DNULL);
		}
	}

	// It does not move now.
	pState->m_pObj->m_InternalFlags &= ~IFLAG_MOVING;

	if (flags & MO_SETCHANGEFLAG)
	{
		pState->m_pAbstract->SetObjectChangeFlags(pState->m_pObj, CF_POSITION);

		if (flags & MO_TELEPORT)
			pState->m_pAbstract->SetObjectChangeFlags(pState->m_pObj, CF_TELEPORT);
	}

	pState->m_pAbstract->MoveAttachments(pState);

	pState->m_pAbstract->GetCollisionInfo() = pOldCollisionInfo;
}


// ------------------------------------------------------------------ //
// Dims.
// ------------------------------------------------------------------ //

// Client 0x43ab20, server 0x10017943. Makes one dim of the object larger
// with collisions: it moves the object to the two sides and centers it.
static void GrowDim(MoveState *pState, int nDim, float *pNewDim)
{
	MoveState moveState;
	LTObject *pObj;
	DVector vNewPos, vPos;
	float fDiff, fOldPos, fLow, fHigh, fGrow;

	pObj = pState->m_pObj;

	fDiff = *pNewDim - pObj->m_Dims[nDim];

	VEC_COPY(vNewPos, pObj->m_Pos);
	fOldPos = vNewPos[nDim];

	// Move it in the negative direction.
	vNewPos[nDim] -= fDiff;
	moveState.Setup(pState->m_pWorldBsp, pState->m_pAbstract, pObj, pObj->m_BPriority);
	MoveObject(&moveState, vNewPos, MO_DETACHSTANDING);

	VEC_COPY(vPos, pObj->m_Pos);
	fLow = vPos[nDim];

	// Move it in the positive direction.
	VEC_COPY(vNewPos, pObj->m_Pos);
	vNewPos[nDim] += fDiff + fDiff;
	MoveObject(&moveState, vNewPos, MO_DETACHSTANDING);

	VEC_COPY(vPos, pObj->m_Pos);
	fHigh = vPos[nDim];

	if (fOldPos + fDiff > fHigh)
	{
		if (fOldPos - fDiff >= fLow)
		{
			// It did not move in the positive direction: go back.
			VEC_COPY(vNewPos, pObj->m_Pos);
			vNewPos[nDim] -= fDiff + fDiff;
			MoveObject(&moveState, vNewPos, MO_DETACHSTANDING);

			VEC_COPY(vPos, pObj->m_Pos);
			VEC_COPY(vNewPos, pObj->m_Pos);
			fLow = vPos[nDim];
			fGrow = (fHigh - fLow) * 0.5f;
			vNewPos[nDim] += fGrow;
		}
		else
		{
			VEC_COPY(vNewPos, pObj->m_Pos);
			fGrow = (fHigh - fLow) * 0.5f;
			vNewPos[nDim] -= fGrow;
		}
	}
	else
	{
		VEC_COPY(vNewPos, pObj->m_Pos);
		fGrow = (fHigh - fLow) * 0.5f;
		vNewPos[nDim] -= fGrow;
	}

	MoveObject(&moveState, vNewPos, MO_DETACHSTANDING|MO_SETCHANGEFLAG|MO_MOVESTANDINGONS);
	pObj->m_Dims[nDim] += fGrow;
}


// Client 0x43a880, server 0x1001775b. Changes the dims of the object.
// With bCollide, it grows the object with collisions; FALSE if the
// object did not get the new dims.
BOOL ChangeObjectDimensions(MoveState *pState, DVector *pNewDims, BOOL bCollide, BOOL bTrivialReject)
{
	DVector vOldDims, vDiff;
	BOOL bRet;
	LTObject *pObj;

	pState->SetupCall();
	pObj = pState->m_pObj;

	// The dims did not change.
	if (bTrivialReject)
	{
		if (VEC_DISTSQR(pObj->m_Dims, *pNewDims) < 0.0001f)
			return TRUE;
	}

	if (bCollide && (pObj->m_Flags & FLAG_SOLID))
	{
		VEC_COPY(vOldDims, *pNewDims);

		if (pObj->m_Dims.y >= pNewDims->y)
			pObj->m_Dims.y = pNewDims->y;
		else
			GrowDim(pState, 1, &pNewDims->y);

		if (pObj->m_Dims.x >= pNewDims->x)
			pObj->m_Dims.x = pNewDims->x;
		else
			GrowDim(pState, 0, &pNewDims->x);

		if (pObj->m_Dims.z >= pNewDims->z)
			pObj->m_Dims.z = pNewDims->z;
		else
			GrowDim(pState, 2, &pNewDims->z);

		VEC_SUB(vDiff, vOldDims, pObj->m_Dims);
		bRet = VEC_MAGSQR(vDiff) < 0.001f;
		VEC_COPY(*pNewDims, pObj->m_Dims);
	}
	else
	{
		bRet = TRUE;
		pObj->m_Dims = *pNewDims;
	}

	// RETAIL BUG: m_RadiusSqr is the square of the dims, not of
	// m_Radius (SetupWorldModelDims sets m_Radius * m_Radius).
	pObj->m_Radius = pObj->m_Dims.Mag() + 0.5f;
	pObj->m_RadiusSqr = pObj->m_Dims.Dot(pObj->m_Dims);

	DetachObjectStanding(pObj);
	SetObjectBoundingBox(pObj, TRUE);
	obj_LinkIntoWorld(pState->m_pWorldBsp, pObj, &pObj->m_Pos, pObj->m_Radius);
	return bRet;
}


// ------------------------------------------------------------------ //
// The rotation of world models.
// ------------------------------------------------------------------ //

// The world model of an object (the 3.x form, objectmgr.h).
inline WorldModelInstance* ToWorldModel(LTObject *pObject)
{
	return (WorldModelInstance*)pObject;
}

// Client 0x43b540, server 0x10017e5c. The world model of pState
// rotated: push pTestObj out of it.
// ToWorldModel in the first DoesSegmentIntersectBSP gives the retail
// load order (the server copy is identical).
// NEAR (Client): same size. Two stores of the expanded code at Client
// 0x43b8b8 are in the other order, and one DVector local is 4 bytes
// from its retail stack slot (0x43b987).
static void MaybeCollideWorldModel(MoveState *pState, LTObject *pTestObj)
{
	DVector pos1, pos2;
	DVector min, max, vTemp;
	BOOL bRet;
	MoveState moveState;
	WorldData *pWorldData;
#ifdef LITHTECH_MODERN
	int nPushes;
#endif

	// Only the objects of the server.
	if (!pTestObj->sd)
		return;

	pWorldData = ((WorldModelInstance*)pState->m_pObj)->m_pWorldData;

	// They do not intersect.
	if (!DoBoxesIntersect(&pState->m_pObj->m_MinBox, &pState->m_pObj->m_MaxBox,
		&pTestObj->m_MinBox, &pTestObj->m_MaxBox, 0.01f))
		return;

	if (!DoesSegmentIntersectBSP(ToWorldModel(pState->m_pObj)->m_pWorldData->m_pOriginalBsp->m_RootNode,
		&pTestObj->m_MinBox, &pTestObj->m_MaxBox))
		return;

	// A solid collision?
	if ((pState->m_pObj->m_Flags & FLAG_SOLID) && (pTestObj->m_Flags & FLAG_SOLID))
	{
		// The world model pushes pTestObj.
		VEC_COPY(pos2, pTestObj->m_Pos);
		MatVMul_H(&pos1, pState->m_pWMObjectTransform, &pos2);

		VEC_SUB(vTemp, pos1, pos2);
		if (VEC_MAGSQR(vTemp) < 0.001f)
			return;

		// The start position must not intersect the world model.
#ifdef LITHTECH_MODERN
		VEC_SUB(vTemp, pTestObj->m_Pos, pState->m_pObj->m_Pos);

		// M-B44: the same position gives no direction. Go up.
		if (VEC_MAGSQR(vTemp) < 0.000001f)
		{
			VEC_SET(vTemp, 0.0f, 1.0f, 0.0f);
		}
		VEC_NORM(vTemp);

		nPushes = 0;
		do
		{
			// M-B44: each push is one unit. This is more than the size
			// of a world, thus the object can not come out.
			if (++nPushes > 20000)
				return;

#else
		VEC_SUB(vTemp, pTestObj->m_Pos, pState->m_pObj->m_Pos);
		VEC_NORM(vTemp);

		do
		{
#endif
			VEC_SUB(min, pos1, pTestObj->m_Dims);
			VEC_ADD(max, pos1, pTestObj->m_Dims);

			bRet = DoesSegmentIntersectBSP(pWorldData->m_pOriginalBsp->m_RootNode, &min, &max);
			if (bRet)
			{
				VEC_ADD(pos1, vTemp, pos1);
			}
		}
		while (bRet);

		// A velocity for the collision response.
		VEC_COPY(vTemp, pTestObj->m_Velocity);
		VEC_SUB(pTestObj->m_Velocity, pos2, pos1);
		bRet = CollideAgainstWorld(pState, pWorldData->m_pOriginalBsp, pTestObj,
			&pos1, &pos2, !(pTestObj->m_Flags & FLAG_NOSLIDING), TRUE);
		VEC_COPY(pTestObj->m_Velocity, vTemp);

		if (bRet)
		{
			moveState.Setup(pState->m_pWorldBsp, pState->m_pAbstract, pTestObj, pTestObj->m_BPriority);
			MoveObject(&moveState, pos2, MO_DETACHSTANDING|MO_SETCHANGEFLAG|MO_MOVESTANDINGONS);

			// They still intersect: the world model pushed the object
			// into the world. Crush it.
			if (DoesSegmentIntersectBSP(pWorldData->m_pOriginalBsp->m_RootNode,
				&pTestObj->m_MinBox, &pTestObj->m_MaxBox))
			{
				pState->m_pAbstract->DoCrush(pTestObj, pState->m_pObj);
			}
		}
	}
	else
	{
		DoNonsolidCollision(pState->m_pAbstract, pState->m_pObj, pTestObj);
	}
}


// Client 0x43bb40, server 0x10018130. Tests the objects of the object
// tree near the world model of pState.
static void CollideWorldModelTree(MoveState *pState, ObjectTreeNode *pNode)
{
	LTObject *objects[32];
	DLink *pCur;
	LTObject *pObj;
	int nObjects, i;
	DDWORD bServer;
	float dist;
	DDWORD bTest;

	while (TRUE)
	{
		// The named test keeps one test block at the top (as retail).
		bTest = pNode->m_pNode->m_Flags & NF_UNKNOWN8;
		if (!bTest)
			break;

		// Copy the objects of the node first: the collisions can change
		// the list.
		bServer = pState->m_bServer;
		nObjects = 0;
		pCur = pNode->m_Objects[bServer];
		while (pCur != &pNode->m_Objects)
		{
			if (nObjects >= 32)
				break;

			pObj = (LTObject*)pCur->m_pData;
			if ((pObj->sd != DNULL) != bServer)
				break;

			if (pObj != pState->m_pObj)
			{
				objects[nObjects] = pObj;
				nObjects++;
			}

			pCur = (*pCur)[bServer];
		}

		for (i=0; i < nObjects; i++)
		{
			MaybeCollideWorldModel(pState, objects[i]);
		}

		dist = DIST_TO_PLANE(pState->m_pObj->m_Pos, *pNode->m_pNode->m_pPlane);
		if (dist < -pState->m_pObj->m_Radius)
		{
			pNode = pNode->m_Sides[0];
		}
		else if (dist > pState->m_pObj->m_Radius)
		{
			pNode = pNode->m_Sides[1];
		}
		else
		{
			CollideWorldModelTree(pState, pNode->m_Sides[1]);
			pNode = pNode->m_Sides[0];
		}
	}
}


// NEAR (Client): one instruction longer. Retail uses esi for the head
// of m_ObjectsStandingOn (add esi,0xc4); ours uses lea ecx. The server
// copy is identical. A pHead local, or pState->m_pObj in the loop,
// makes the server copy 5 bytes larger.
// Client 0x43ad80, server 0x10017b47. Rotates the world model and moves
// the objects out of the way.
void RotateWorldModel(MoveState *pState, DRotation *pNewRot)
{
	DMatrix fullTransform;
	DMatrix temp, backTrans, backRot, forwardRot, forwardTrans;
	DVector newPos;
	MoveState moveState;
	LTObject *pObj, *pObjOn;
	DLink *pCur;
	int nNumObjectsStanding;
	StartPosInfo startPosInfo[MAX_CARRIED_OBJECTS];
	DDWORD i;
	CollisionInfo collisionInfo, *pOldCollisionInfo;

	pState->SetupCall();

	pObj = pState->m_pObj;

	// Back to the origin, the old rotation transposed, the new rotation,
	// back to the position.
	MAT_SET(backTrans,
		1.0f, 0.0f, 0.0f, -pObj->m_Pos.x,
		0.0f, 1.0f, 0.0f, -pObj->m_Pos.y,
		0.0f, 0.0f, 1.0f, -pObj->m_Pos.z,
		0.0f, 0.0f, 0.0f, 1.0f);

	MAT_SET(forwardTrans,
		1.0f, 0.0f, 0.0f, pObj->m_Pos.x,
		0.0f, 1.0f, 0.0f, pObj->m_Pos.y,
		0.0f, 0.0f, 1.0f, pObj->m_Pos.z,
		0.0f, 0.0f, 0.0f, 1.0f);

	quat_ConvertToMatrix((float*)&pObj->m_Rotation, backRot.m);
	MatTranspose3x3(&backRot);

	quat_ConvertToMatrix((float*)pNewRot, forwardRot.m);

	MatMul(&fullTransform, &forwardTrans, &forwardRot);
	MatMul(&temp, &fullTransform, &backRot);
	MatMul(&fullTransform, &temp, &backTrans);

	// The new rotation and its dims.
	ROT_COPY(pObj->m_Rotation, *pNewRot);
	obj_SetupWorldModelTransform((WorldModelInstance*)pObj);
	SetupWorldModelDims(pObj, &((WorldModelInstance*)pObj)->m_Transform);
	SetObjectBoundingBox(pObj, TRUE);

	// Its new place in the tree.
	obj_LinkIntoWorld(pState->m_pWorldBsp, pState->m_pObj, &pState->m_pObj->m_Pos, pState->m_pObj->m_Radius);

	// With box physics, do not test the objects.
	if (pObj->m_Flags & FLAG_BOXPHYSICS)
		return;

	// Stack the collision info: this function is re-entrant.
	pOldCollisionInfo = pState->m_pAbstract->GetCollisionInfo();
	pState->m_pAbstract->GetCollisionInfo() = &collisionInfo;
	memset(&collisionInfo, 0, sizeof(CollisionInfo));

	// Keep the objects that stand on it, to move them later.
	pCur = pObj->m_ObjectsStandingOn.m_pNext;
	nNumObjectsStanding = -1;
	while (pCur != &pObj->m_ObjectsStandingOn)
	{
		pObjOn = (LTObject*)pCur->m_pData;
		pCur = pCur->m_pNext;

		// RETAIL BUG: as in MoveObject, the 33rd object is written past
		// the end of startPosInfo.
#ifdef LITHTECH_MODERN
		if (!(pObjOn->m_Flags & FLAG_DONTFOLLOWSTANDING) && nNumObjectsStanding < MAX_CARRIED_OBJECTS - 1)	// M-B44
#else
		if (!(pObjOn->m_Flags & FLAG_DONTFOLLOWSTANDING) && nNumObjectsStanding < MAX_CARRIED_OBJECTS)
#endif
		{
			nNumObjectsStanding++;
			startPosInfo[nNumObjectsStanding].m_pObj = pObjOn;
			VEC_COPY(startPosInfo[nNumObjectsStanding].m_vRelPos, pObjOn->m_Pos);
		}
		else
		{
			DetachObjectStanding(pObjOn);
		}
	}

	// Find the objects that intersect it and push them away.
	pState->m_pWMObjectTransform = &fullTransform;

	if (pState->m_CustomTestObjects)
	{
		for (i=0; i < pState->m_nCustomTestObjects; i++)
		{
			MaybeCollideWorldModel(pState, pState->m_CustomTestObjects[i]);
		}
	}
	else
	{
		CollideWorldModelTree(pState, pState->m_pWorldBsp->m_ObjRootNode);
	}

	// Move the objects that stood on it.
	while (nNumObjectsStanding >= 0)
	{
		pObjOn = startPosInfo[nNumObjectsStanding].m_pObj;

		// Rotate its position.
		MatVMul_H(&newPos, &fullTransform, &startPosInfo[nNumObjectsStanding].m_vRelPos);
		moveState.Setup(pState->m_pWorldBsp, pState->m_pAbstract, pObjOn, pObjOn->m_BPriority);

		// Down a little, so that it hits the object again.
		newPos.y -= 0.5f;
		MoveObject(&moveState, newPos, MO_DETACHSTANDING|MO_SETCHANGEFLAG|MO_MOVESTANDINGONS);

		nNumObjectsStanding--;
	}

	pState->m_pAbstract->GetCollisionInfo() = pOldCollisionInfo;
}
