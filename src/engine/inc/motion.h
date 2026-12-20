//------------------------------------------------------------------
//
//	FILE	  : motion.h
//
//	PURPOSE	  : MotionInfo: the gravity and the slide ratio that the
//              physics uses (moveobject.cpp). CServerMgr has one
//              (+0x1a8).
//
//	NOTE	  : Ours. The name and the two functions are from the
//              LithTech 3.x engine (shared/src/motion.h). Shogo has
//              0x14 bytes in front of m_Force (the object that moves
//              now and one more value: s_object, server 0x1001ef3f).
//
//------------------------------------------------------------------

#ifndef __MOTION_H__
#define __MOTION_H__


	#include "bdefs.h"


	// 0x40 bytes: CServerMgr has it at +0x1a8 and m_MoveAbstract
	// at +0x1e8 (server 0x10025d02 CServerMgr::Init).
	struct MotionInfo
	{
		// The constructor is inline: server 0x10020ca5 (in the
		// CServerMgr constructor), Client 0x4100a2.
		MotionInfo()
		{
			// Set the gravity... (VEC_SET, not the DVector constructor:
			// with the constructor this constructor is not inline.)
			DVector force;
			VEC_SET(force, 0.0f, -2000.0f, 0.0f);
			SetForce(&force);

			// The slide ratio. This is the inverse cosine of the angle
			// between the plane normal and gravity (135 degrees).
			m_SlideRatio = -0.7071f;
		}

		// Server 0x10020d55, Client 0x40ef50 (out of line).
		void SetForce(const DVector *pForce)
		{
			m_Force = *pForce;
			m_ForceMag = m_Force.Mag();
			if (m_ForceMag > 0.00001f)
			{
				m_UnitForce = m_Force;
				m_UnitForce /= m_ForceMag;
			}
			else
			{
				VEC_INIT(m_UnitForce);	// z, y, x (server 0x10020da4)
			}
		}

		LTObject	*m_pObject;			// +0x00 (server 0x1001ef4b s_object: the object that moves)
		DDWORD		m_Unknown_0x04;		// +0x04 (server 0x1001ef48 s_object: a parameter)
		DDWORD		m_Unknown_0x08[3];	// +0x08 not known
		DVector		m_Force;			// +0x14 (server 0x10020d5e SetForce)
		DVector		m_UnitForce;		// +0x20 (server 0x10020d7c SetForce)
		float		m_ForceMag;			// +0x2c (server 0x10020d74 SetForce)
		float		m_SlideRatio;		// +0x30 (server 0x10020cce CServerMgr::CServerMgr)
		DDWORD		m_Unknown_0x34[3];	// +0x34 not known
	};

	typedef char __check_MotionInfo[(sizeof(MotionInfo) == 0x40) ? 1 : -1];


#endif  // __MOTION_H__
