//------------------------------------------------------------------
//
//	FILE	  : smoveabstract.h
//
//	PURPOSE	  : The server's MoveAbstract (the physics interface of
//              collision.h) and the server's CMsgObjectIO
//              (smoveabstract.cpp).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (server/src/smoveabstract.h, servermgr.cpp).
//
//------------------------------------------------------------------

#ifndef __SMOVEABSTRACT_H__
#define __SMOVEABSTRACT_H__


	#include "bdefs.h"
	#include "collision.h"		// MoveAbstract.
	#include "ltmessage.h"		// CMsgObjectIO.


	class CServerMgr;
	class LTObject;


	// The server's MoveAbstract. 8 bytes: CServerMgr::Init allocates 8
	// bytes and expands the constructor (server 0x10025ce4, Client
	// 0x452030). CServerMgr::Term frees it with `delete` (server
	// 0x100262a4): the class has no destructor. Vtable: server
	// 0x10042920, Client 0x47bd30 (12 slots, the MoveAbstract slots).
	// The functions are in the file in the slot order, but DoCrush
	// (slot 7) is between GetCollisionInfo... DoTouchNotify (slot 2)
	// and PutObjectInContainer (slot 3).
	class SMoveAbstract : public MoveAbstract
	{
	public:

						SMoveAbstract(CServerMgr *pServerMgr)	{m_pServerMgr = pServerMgr;}

		virtual void			SetObjectChangeFlags(LTObject *pObj, DDWORD flags);		// Client 0x459f80, server 0x10028917
		virtual CollisionInfo*&	GetCollisionInfo();										// Client 0x45a070, server 0x1002892d
		virtual void			DoTouchNotify(LTObject *pMain, LTObject *pTouching, DVector &stopVel, float force);	// Client 0x45a080, server 0x10028936
		virtual void			PutObjectInContainer(LTObject *pObj, LTObject *pContainer);	// Client 0x45a110, server 0x100289aa
		virtual void			BreakContainerLinks(LTObject *pObj);					// Client 0x45a130, server 0x100289c2
		virtual void			MoveAttachments(MoveState *pState);						// Client 0x45a150, server 0x100289d8
		virtual BOOL			ShouldPushObject(MoveState *pState, LTObject *pPusher, LTObject *pPushee);	// Client 0x45a230, server 0x10028a8b
		virtual void			DoCrush(LTObject *pObject, LTObject *pCrusher);			// Client 0x45a0e0, server 0x10028985
		virtual void			CheckMaxPos(MoveState *pState, DVector *pPos);			// Client 0x45a250, server 0x10028aa1
		virtual DDWORD			IsServer();												// Client 0x402940 (a shared `return 1`), server 0x10028b14
		virtual BOOL			CanOptimizeObject(LTObject *pObject);					// Client 0x45a2f0, server 0x10028b18
		virtual char*			GetObjectClassName(LTObject *pObject);					// Client 0x45a320, server 0x10028b25

	public:

		CServerMgr		*m_pServerMgr;		// +0x04 (server 0x10025cfb)
	};


	// The server's CMsgObjectIO: an object goes on the wire as its
	// object ID (or its serialize ID in a save game). 8 bytes:
	// CServerMgr::Init does `new` with 8 bytes and calls the
	// constructor (server 0x10025cba). Vtable: server 0x10042954,
	// Client 0x47bd68.
	class CMessageObjectHelper : public CMsgObjectIO
	{
	public:

						CMessageObjectHelper(CServerMgr *pServerMgr);	// Client 0x459940, server 0x100287c7

		virtual DRESULT	ReadObject(LMessageImpl *pMsg, HOBJECT &hObj);		// Client 0x459960, server 0x100287d9
		virtual DRESULT	WriteObject(LMessageImpl *pMsg, HOBJECT hObj);		// Client 0x459a80, server 0x10028869
		virtual DRESULT	WriteHStringArgList(LMessageImpl *pMsg, int messageCode, va_list *pList);	// Client 0x459d10, server 0x1002889e
		virtual DRESULT	GetPosRef(CPosRef **ppRef);							// Client 0x459f60, server 0x10028903

	public:

		CServerMgr		*m_pServerMgr;		// +0x04 (server 0x100287d3)
	};


	// MoveObject with a MoveState for the server (the 3.x name).
	// Nothing happens without a world. Client 0x45a340, server
	// 0x10028b37.
	void FullMoveObject(CServerMgr *pServerMgr, LTObject *pObj, DVector *pNewPos, DDWORD flags);


#endif  // __SMOVEABSTRACT_H__
