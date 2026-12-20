//------------------------------------------------------------------
//
//	FILE	  : moveobject.h
//
//	PURPOSE	  : The movement of an object with collisions
//              (moveobject.cpp, in Client.exe and server.dll).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (shared/src/moveobject.h). The layout is from the
//              retail code (the proof is at each field).
//
//------------------------------------------------------------------

#ifndef __MOVEOBJECT_H__
#define __MOVEOBJECT_H__


	#include "bdefs.h"


	class LTObject;
	class WorldBsp;
	class MoveAbstract;		// collision.h
	class Node;
	struct MotionInfo;		// motion.h


	// The flags of MoveObject (the 3.x names; the values are from the
	// calls: server 0x100161bd MO_SETCHANGEFLAG, 0x10015e59 MO_TELEPORT,
	// 0x10015eae MO_MOVESTANDINGONS, 0x1001602a MO_GOTHRUWORLD,
	// 0x10015fdd MO_DETACHSTANDING).
	#define MO_DETACHSTANDING	(1<<0)
	#define MO_SETCHANGEFLAG	(1<<1)
	#define MO_MOVESTANDINGONS	(1<<2)
	#define MO_TELEPORT			(1<<3)
	#define MO_GOTHRUWORLD		(1<<4)	// No world collision.


	// The state of one move. 0x64 bytes: FullMoveObject has it as its
	// only local (server 0x10028b3a `sub esp,0x64`). The callers set
	// +0x00..+0x14 and MoveObject sets the rest.
	struct MoveState
	{
		void			Setup(WorldBsp *pWorldBsp, MoveAbstract *pAbstract, LTObject *pObj, DDWORD bPriority)
		{
			m_pWorldBsp = pWorldBsp;
			m_pAbstract = pAbstract;
			m_pObj = pObj;
			m_BPriority = bPriority;
			m_Unknown_0x10 = 0;
			m_Unknown_0x14 = 0;
		}

		// Server 0x10016204 (out of line at /O1). Client.exe expands it.
		void			SetupCall();

		// Server 0x10016214, Client 0x43a6f0 (out of line in both).
		void			Inherit(MoveState *pOther, LTObject *pObj);

		WorldBsp		*m_pWorldBsp;		// +0x00 MainWorld::m_pWorldBsp (server 0x10028b55) 3.x: m_pWorldTree
		MoveAbstract	*m_pAbstract;		// +0x04 (server 0x10028b61)
		LTObject		*m_pObj;			// +0x08 (server 0x10028b69)
		DDWORD			m_BPriority;		// +0x0c LTObject::m_BPriority (server 0x10028b7a;
											//       SMoveAbstract::ShouldPushObject 0x10028a97)
		union
		{
			DDWORD		m_Unknown_0x10;		// +0x10 = 0 (server 0x10028b71)
			LTObject	**m_CustomTestObjects;	// the 3.x name: only these objects are
											//       tested (DetectAndProcessCollisions server 0x10016520)
		};
		union
		{
			DDWORD		m_Unknown_0x14;		// +0x14 = 0 (server 0x10028b75)
			DDWORD		m_nCustomTestObjects;
		};

		// Set by MoveObject. The 3.x names.
		DDWORD			m_bServer;			// +0x18 MoveAbstract::IsServer (server 0x10016204)
		DVector			*m_pStartPos;		// +0x1c (server 0x100164ab) 3.x: m_vStartPos
		DVector			m_vDestPos;			// +0x20 (server 0x100164ae)
		DVector			m_vDeltaPos;		// +0x2c (server 0x100164c7)
		DVector			m_vMoveCenter;		// +0x38 (server 0x100164f7)
		float			m_fMoveRadius;		// +0x44 (server 0x1001654b)
		DVector			m_vMoveMin;			// +0x48 (server 0x10016569)
		DVector			m_vMoveMax;			// +0x54 (server 0x10016569)
		DMatrix			*m_pWMObjectTransform;	// +0x60 (RotateWorldModel server 0x10017d4b)
	};

	typedef char __check_MoveState[(sizeof(MoveState) == 0x64) ? 1 : -1];


	// The physics of one frame (Client 0x436b50, server 0x100151a5).
	// FALSE when the object stops (IFLAG_APPLYPHYSICS is cleared).
	BOOL CalcMotion(MotionInfo *pInfo);

	// Client 0x437590, server 0x1001599c.
	void DetachObjectStanding(LTObject *pObj);

	// Client 0x4375e0, server 0x100159d0.
	void DetachObjectsStandingOn(LTObject *pObj);

	// Client 0x437620, server 0x10015a05.
	void SetObjectStanding(LTObject *pObj, LTObject *pStandingOn, Node *pNode);

	// Client 0x437680, server 0x10015a46.
	void RetransformWorldModel(LTObject *pWorldModel);

	// Client 0x4379f0, server 0x10015cb6.
	void InitialWorldModelRotate(LTObject *pWorldModel);

	// Moves the object to pos (the MO_ flags). Client 0x437a80,
	// server 0x10015d53. The position is a DVector by value (the
	// callers copy 12 bytes to the stack).
	void MoveObject(MoveState *pState, DVector pos, DDWORD flags);

	// Client 0x43a880, server 0x1001775b. bCollide: grow the object
	// with collisions. bTrivialReject: TRUE without a change if the
	// dims are the same.
	BOOL ChangeObjectDimensions(MoveState *pState, DVector *pNewDims, BOOL bCollide, BOOL bTrivialReject);

	// Client 0x43ad80, server 0x10017b47.
	void RotateWorldModel(MoveState *pState, DRotation *pNewRot);


#endif  // __MOVEOBJECT_H__
