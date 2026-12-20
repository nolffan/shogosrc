//------------------------------------------------------------------
//
//	FILE	  : s_object.h
//
//	PURPOSE	  : Server object helpers that are inline (s_object.cpp
//              area).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (server/src/s_object.h). Client.exe expands both
//              functions into their callers (for example Client
//              0x459f80, 0x45a2f0); server.dll (/O1) calls one
//              out-of-line copy (server 0x1001ee41, 0x1001eb2b, in
//              the range of s_object.cpp, the first object that uses
//              them). Thus they are inline functions of a header.
//
//------------------------------------------------------------------

#ifndef __S_OBJECT_H__
#define __S_OBJECT_H__


	#include "bdefs.h"
	#include "servermgr.h"


	// Server 0x1001ee41. Puts the object in the list of changed objects
	// (if it is the first change and a world is loaded) and adds the
	// CF_ flags.
	inline DRESULT SetObjectChangeFlags(CServerMgr *pServerMgr, LTObject *pObj, DDWORD flags)
	{
		LTRecord *pRecord;

		if (!(pObj->m_InternalFlags & IFLAG_INWORLD))
			RETURN_ERROR_PARAM(1, SetObjectChangeFlags, DE_OBJECTNOTINWORLD, pObj->sd->m_pClass->m_ClassName);

		pRecord = &pServerMgr->m_ObjectMap[pObj->m_ObjectID];
		if (pRecord->m_nRecordType != 1 || !pRecord->m_pRecordData)
			RETURN_ERROR_PARAM(1, SetObjectChangeFlags, DE_ERROR, pObj->sd->m_pClass->m_ClassName);

		if (pObj->sd->m_ChangeFlags == 0 && pServerMgr->m_Unknown_0x1a0 && pServerMgr->m_pWorldData)
		{
			pObj->sd->m_pChangedNext = pServerMgr->m_ChangedObjectHead;
			pServerMgr->m_ChangedObjectHead = pObj;
		}

		pObj->sd->m_ChangeFlags |= flags;
		return DE_OK;
	}


	// Server 0x1001eb2b. TRUE if the server need not send the object
	// in each update: it has no special effect message, and it has
	// none of the flags 0x1612001 or it has 0x10000000. (The FLAG_
	// names of these bits are not known yet.)
	inline BOOL CanOptimizeObject(LTObject *pObj)
	{
		return !pObj->sd->m_cSpecialEffectMsg.m_pPacket &&
			(!(pObj->m_Flags & 0x1612001) || (pObj->m_Flags & 0x10000000));
	}


	// A new object of the class from the object bank of the class, with
	// the constructor of the class. Name ours. Server.dll keeps the out
	// of line copy at 0x100019d6 (classmgr.cpp is its first user);
	// Client.exe expands it.
	inline LPBASECLASS sm_AllocateObjectOfClass(CServerMgr *pServerMgr, ClassDef *pClass)
	{
		CClassData *pClassData;
		LPBASECLASS pObject;

		pClassData = (CClassData*)pClass->m_pInternal[pServerMgr->m_ClassMgr.m_ClassIndex];
		pObject = (LPBASECLASS)sb_Allocate(&pClassData->m_ObjectBank);
		pObject->m_hObject = DNULL;
		pObject->m_pFirstAggregate = DNULL;
		pClass->m_ConstructFn(pObject);
		return pObject;
	}


	// The opposite of sm_AllocateObjectOfClass: the destructor of the
	// class, then the object back to the bank. Name ours. Server.dll
	// keeps the out of line copy at 0x10023a45 (serverde_impl.cpp);
	// Client.exe expands it.
	inline void sm_FreeObjectOfClass(CServerMgr *pServerMgr, ClassDef *pClass, LPBASECLASS pObject)
	{
		CClassData *pClassData;

		pClassData = (CClassData*)pClass->m_pInternal[pServerMgr->m_ClassMgr.m_ClassIndex];
		pClass->m_DestructFn(pObject);
		sb_Free(&pClassData->m_ObjectBank, pObject);
	}


#endif  // __S_OBJECT_H__
