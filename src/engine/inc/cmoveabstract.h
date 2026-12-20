//------------------------------------------------------------------
//
//	FILE	  : cmoveabstract.h
//
//	PURPOSE	  : The client's MoveAbstract (the physics interface of
//              collision.h) and the client's CMsgObjectIO
//              (cmoveabstract.cpp, Client 0x4114b0..0x411ac8).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (client/src/cmoveabstract.h) where 3.x has the class.
//              The server's versions are in smoveabstract.h.
//
//------------------------------------------------------------------

#ifndef __CMOVEABSTRACT_H__
#define __CMOVEABSTRACT_H__


	#include "bdefs.h"
	#include "collision.h"		// MoveAbstract.
	#include "ltmessage.h"		// CMsgObjectIO.


	class CClientMgr;
	class LTObject;


	// The client's CMsgObjectIO: an object goes on the wire as its
	// object ID. 8 bytes: CreateClientMgr does `new` with 8 bytes and
	// calls the constructor (Client 0x40eeed). Vtable: Client 0x47b6a0
	// (4 slots). Name ours (the server's class is
	// CMessageObjectHelper).
	class CClientMessageObjectHelper : public CMsgObjectIO
	{
	public:
						CClientMessageObjectHelper(CClientMgr *pClientMgr);	// Client 0x4114b0
		virtual DRESULT	ReadObject(LMessageImpl *pMsg, HOBJECT &hObj);		// Client 0x4114d0
		virtual DRESULT	WriteObject(LMessageImpl *pMsg, HOBJECT hObj);		// Client 0x411580
		virtual DRESULT	WriteHStringArgList(LMessageImpl *pMsg, int messageCode, va_list *pList);	// Client 0x411790
		virtual DRESULT	GetPosRef(CPosRef **ppRef);							// Client 0x4119e0

	public:

		CClientMgr		*m_pClientMgr;		// +0x04 (Client 0x4114bc)
	};


	// The client's MoveAbstract. 8 bytes: CreateClientMgr allocates 8
	// bytes and expands the constructor (Client 0x40ef12). Vtable:
	// Client 0x47b63c (12 slots, the MoveAbstract slots). The linker
	// folds the empty functions: SetObjectChangeFlags,
	// PutObjectInContainer, DoCrush and CheckMaxPos are Client
	// 0x411ab0 (`ret 8`); BreakContainerLinks and MoveAttachments are
	// Client 0x477da0 (`ret 4`); IsServer is Client 0x478c40 (`return
	// 0`); CanOptimizeObject is Client 0x477d90 (`return 0`, `ret 4`).
	class CMoveAbstract : public MoveAbstract
	{
	public:
						CMoveAbstract(CClientMgr *pClientMgr)	{m_pClientMgr = pClientMgr;}

		virtual void			SetObjectChangeFlags(LTObject *pObj, DDWORD flags);
		virtual CollisionInfo*&	GetCollisionInfo();										// Client 0x411a10
		virtual void			DoTouchNotify(LTObject *pMain, LTObject *pTouching, DVector &stopVel, float force);	// Client 0x411a20
		virtual void			PutObjectInContainer(LTObject *pObj, LTObject *pContainer);
		virtual void			BreakContainerLinks(LTObject *pObj);
		virtual void			MoveAttachments(MoveState *pState);
		virtual BOOL			ShouldPushObject(MoveState *pState, LTObject *pPusher, LTObject *pPushee);	// Client 0x411a80
		virtual void			DoCrush(LTObject *pObject, LTObject *pCrusher);
		virtual void			CheckMaxPos(MoveState *pState, DVector *pPos);
		virtual DDWORD			IsServer();
		virtual BOOL			CanOptimizeObject(LTObject *pObject);
		virtual char*			GetObjectClassName(LTObject *pObject);					// Client 0x411ac0

	public:

		CClientMgr		*m_pClientMgr;		// +0x04 (Client 0x411a10)
	};


#endif  // __CMOVEABSTRACT_H__
