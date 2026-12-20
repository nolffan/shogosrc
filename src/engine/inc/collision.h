//------------------------------------------------------------------
//
//	FILE	  : collision.h
//
//	PURPOSE	  : The collision of a moving box (or point) with the
//              world BSP (collision.cpp, in Client.exe and
//              server.dll), and the collision response.
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (shared/src/collision.h, moveobject.h). The layouts are
//              from the retail code (the proof is at each field).
//
//------------------------------------------------------------------

#ifndef __COLLISION_H__
#define __COLLISION_H__


	#include "bdefs.h"
	#include "de_world.h"


	class LTObject;
	struct MoveState;


	// The time of a collision. The impulse of the stopping force uses it.
	// (server 0x10003bc1 CalculateCollisionResponse: 0.01)
	#define IMPULSE_TIME_CONSTANT	0.01f


	// The physics interface of each side (CollideWithWorld calls it). The
	// slots are the 3.x slots: GetCollisionInfo at +0x04 (server
	// 0x10003c3a), DoTouchNotify at +0x08 (server 0x10003d50) and
	// GetObjectClassName at +0x2c (server 0x10002c74).
	class MoveAbstract
	{
	public:
		virtual void			SetObjectChangeFlags(LTObject *pObj, DDWORD flags)=0;
		virtual CollisionInfo*&	GetCollisionInfo()=0;
		virtual void			DoTouchNotify(LTObject *pMain, LTObject *pTouching, DVector &stopVel, float force)=0;
		virtual void			PutObjectInContainer(LTObject *pObj, LTObject *pContainer)=0;
		virtual void			BreakContainerLinks(LTObject *pObj)=0;
		virtual void			MoveAttachments(MoveState *pState)=0;
		// ShouldPushObject and CanOptimizeObject return a 32-bit BOOL:
		// the callers test eax (server 0x10016a2e, 0x10015d82) and the
		// server versions set eax (0x10028a9a, 0x1001eb4c).
		virtual BOOL			ShouldPushObject(MoveState *pState, LTObject *pPusher, LTObject *pPushee)=0;
		virtual void			DoCrush(LTObject *pObject, LTObject *pCrusher)=0;
		virtual void			CheckMaxPos(MoveState *pState, DVector *pPos)=0;
		virtual DDWORD			IsServer()=0;
		virtual BOOL			CanOptimizeObject(LTObject *pObject)=0;
		virtual char*			GetObjectClassName(LTObject *pObject)=0;
	};


	// The input of CollideWithWorld. 0x40 bytes: CollideWithWorld copies
	// 0x10 dwords of it (server 0x10002943).
	struct CollideRequest
	{
		MoveAbstract	*m_pAbstract;		// +0x00 (server 0x10002c6e)
		CollisionInfo	*m_pCollisionInfo;	// +0x04 (server 0x10003a9a)
		DDWORD			m_iWorldObj;		// +0x08 0 (client) or 1 (server): the index into
											//       WorldBsp::m_WorldModels (server 0x100031c8) name ours
		WorldBsp		*m_pWorld;			// +0x0c (server 0x100031c2)
		DVector			m_OriginalPos;		// +0x10 (server 0x10002975)
		DVector			m_NewPos;			// +0x1c (server 0x1000298e)
		DVector			m_Dims;				// +0x28 (server 0x10002a9f)
		DDWORD			m_bStairStep;		// +0x34 a dword compare (server 0x10002af7) name ours
		LTObject		*m_pObject;			// +0x38 (server 0x10002961)
		DDWORD			m_bSlide;			// +0x3c a dword compare: not 0 pushes back, 0 slides
											//       (server 0x100033d6) name ours
	};

	typedef char __check_CollideRequest[(sizeof(CollideRequest) == 0x40) ? 1 : -1];


	// The output of CollideWithWorld. CollideWithWorld clears +0x0c..+0x2c
	// (server 0x1000295e..0x10002970).
	struct CollideInfo
	{
		DVector		m_FinalPos;			// +0x00 (server 0x10002c94)
		DDWORD		m_nHits;			// +0x0c (server 0x10003195)
		Node		*m_pStandingOn;		// +0x10 (server 0x10003396)
		DVector		m_vForce;			// +0x14 (server 0x10003b18)
		DVector		m_VelOffset;		// +0x20 (server 0x10003b4b)
	};

	typedef char __check_CollideInfo[(sizeof(CollideInfo) == 0x2c) ? 1 : -1];


	// Client 0x4129b0, server 0x1000290e.
	void CollideWithWorld(CollideRequest *pRequest, CollideInfo *pInfo);

	// TRUE if the segment from P0 to P1 hits the solid of the BSP.
	// Client 0x4123d0, server 0x1000236b. Name ours.
	int DoesSegmentIntersectBSP(Node *pRoot, DVector *pP0, DVector *pP1);

	// Client 0x414070, server 0x10003a91.
	void DoObjectCollisionResponse(CollisionInfo *pCollisionInfo, CollideInfo *pInfo,
		LTObject *pObj, LTObject *pWorldObj, Node *pNode);

	// Client 0x414220, server 0x10003c2e.
	void DoInterObjectCollisionResponse(MoveAbstract *pAbstract, LTObject *pObj1,
		LTObject *pObj2, DVector *pPlane, float fPlaneDist);


#endif  // __COLLISION_H__
