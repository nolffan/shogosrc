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

		WorldBsp		*m_pWorldBsp;		// +0x00 MainWorld::m_pWorldBsp (server 0x10028b55) 3.x: m_pWorldTree
		MoveAbstract	*m_pAbstract;		// +0x04 (server 0x10028b61)
		LTObject		*m_pObj;			// +0x08 (server 0x10028b69)
		DDWORD			m_BPriority;		// +0x0c LTObject::m_BPriority (server 0x10028b7a;
											//       SMoveAbstract::ShouldPushObject 0x10028a97)
		DDWORD			m_Unknown_0x10;		// +0x10 = 0 (server 0x10028b71) not known
		DDWORD			m_Unknown_0x14;		// +0x14 = 0 (server 0x10028b75) not known
		DBYTE			m_Unknown_0x18[0x4c];	// +0x18 not known
	};

	typedef char __check_MoveState[(sizeof(MoveState) == 0x64) ? 1 : -1];


	// Moves the object to pos (the MO_ flags of 3.x). Client 0x437a80,
	// server 0x10015d53. The position is a DVector by value (the
	// callers copy 12 bytes to the stack).
	void MoveObject(MoveState *pState, DVector pos, DDWORD flags);


#endif  // __MOVEOBJECT_H__
