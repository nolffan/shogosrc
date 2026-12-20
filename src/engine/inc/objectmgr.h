//------------------------------------------------------------------
//
//	FILE	  : objectmgr.h
//
//	PURPOSE	  : The object manager (objectmgr.cpp, Client 0x43ee10..,
//              server 0x1001a0f2..): the struct banks of the objects
//              and the lists of the objects of each type. The server
//              manager and the client manager each have one.
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (shared/src/objectmgr.h). The layout is from om_Init
//              (server 0x1001a6ec) and om_Term (server 0x1001a84e).
//
//------------------------------------------------------------------

#ifndef __OBJECTMGR_H__
#define __OBJECTMGR_H__


	#include "bdefs.h"
	#include "de_objects.h"


	// The functions of one object type. The table has NUM_OBJECTTYPES
	// entries: server 0x10048088, Client 0x4840b0 (.data). om_CreateObject
	// calls Init (server 0x1001aac4), om_DestroyObject calls Term
	// (server 0x1001ab69). Names ours.
	typedef void		(*ObjInitFn)(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject *pObject);
	typedef void		(*ObjTermFn)(ObjectMgr *pMgr, LTObject *pObject);
	typedef DVector*	(*ObjGetCenterFn)(LTObject *pObject);	// &m_Pos or the system center
	typedef float		(*ObjGetRadiusFn)(LTObject *pObject);

	struct ObjectTypeFns
	{
		ObjInitFn		m_InitFn;		// +0x00
		ObjTermFn		m_TermFn;		// +0x04
		ObjGetCenterFn	m_GetCenterFn;	// +0x08
		ObjGetRadiusFn	m_GetRadiusFn;	// +0x0c
	};
	extern ObjectTypeFns g_ObjectTypeFns[NUM_OBJECTTYPES];	// name ours


	// The object manager. 0x218 bytes (the end of m_ObjectLists).
	// CServerMgr has one at +0x548 (server 0x1002711a).
	class ObjectMgr
	{
	public:
		// In the list of all object managers (g_ObjectMgrs). m_pData =
		// this (om_Init server 0x1001a831..0x1001a847).
		DLink		m_Link;						// +0x00
		StructBank	m_ParticleBank;				// +0x0c PSParticle, 0x30 bytes (0x1001a7cf)
		StructBank	m_LineBank;					// +0x28 LSLine, 0x44 bytes (0x1001a7db)
		StructBank	m_AttachmentBank;			// +0x44 Attachment, 0x28 bytes (0x1001a80b)
		StructBank	m_ObjectBankList[NUM_OBJECTTYPES];	// +0x60 one for each OT_ type
												//       (0x1001a6f5..0x1001a7a3)
		DList		m_ObjectLists[NUM_OBJECTTYPES];		// +0x178 LTObject::m_ListLink
												//       (0x1001a819..0x1001a82f)
	};
	typedef char __check_ObjectMgr[(sizeof(ObjectMgr) == 0x218) ? 1 : -1];


	// The list of all object managers. Server: the head is at 0x10048078
	// (.data, a DECLARE_DLINK). Name ours.
	extern DLink g_ObjectMgrs;

	// The last frame code (LTObject::m_FrameCode). Server 0x10048070
	// (.data, = 1). om_GetNextFrameCode (server 0x1001acda) increments
	// it; at 0 it sets it to 1 and clears the code of all objects.
	extern unsigned short g_CurFrameCode;		// name ours

	// The attachments (names ours). om_CreateAttachment attaches the
	// object childID to pParent. Client 0x43fa60, server 0x1001abe2;
	// Client 0x43fb20, server 0x1001ac75.
	DRESULT om_CreateAttachment(ObjectMgr *pMgr, LTObject *pParent, D_WORD childID, DDWORD iSocket,
		DVector *pOffset, DRotation *pRotOffset, Attachment **ppAttachment);
	DRESULT om_RemoveAttachment(ObjectMgr *pMgr, LTObject *pParent, Attachment *pAttachment);


#endif  // __OBJECTMGR_H__
