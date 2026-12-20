//------------------------------------------------------------------
//
//	FILE	  : smoveabstract.cpp
//
//	PURPOSE	  : The server's MoveAbstract (SMoveAbstract), the
//              server's CMsgObjectIO (CMessageObjectHelper) and
//              FullMoveObject.
//
//	NOTE	  : In both binaries. Client.exe 0x459940..0x45a3ab,
//              server.dll 0x100287c7..0x10028b8d. The name is from
//              the LithTech 3.x engine (server/src/smoveabstract.cpp).
//
//              The file starts with CMessageObjectHelper: in
//              server.dll it follows shellbind.cpp, in Client.exe it
//              follows shellnet.cpp (Client 0x459940..0x459f71, not
//              shellnet.cpp's), thus it is in this object (or in a
//              file of its own between "shellnet" and
//              "smoveabstract"). The file ends with FullMoveObject
//              (Client 0x45a340, server 0x10028b37): the last three
//              SMoveAbstract virtuals and FullMoveObject are past the
//              survey's ends (Client 0x45a2e1, server 0x10028b14).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "smoveabstract.h"
#include "moveobject.h"
#include "s_object.h"
#include "shellbind.h"
#include "packet.h"
#include "ltmessage.h"


// Defined in other files (to headers at integration)

	// The links between objects (3.x interlink.cpp; the code is in
	// the range of lasm.cpp's file in both binaries).
	void		CreateInterLink(CServerMgr *pServerMgr, LTObject *pOwner, void *pOther, DDWORD linkType);	// Client 0x42f6d0, server 0x1001111f
	void		BreakInterLinks(CServerMgr *pServerMgr, LTObject *pObj, DDWORD linkType, DBOOL bNotify);		// Client 0x42f5f0, server 0x1001104d

	// s_object.cpp: the object of an object ID (3.x sm_FindObject).
	LTObject*	sm_FindObject(CServerMgr *pServerMgr, D_WORD objectID);		// Client 0x449f00, server 0x1001f4bf

	// stringmgr.cpp: formats string messageCode of the resource
	// module. The string goes to the packet as raw bytes; *pLen
	// gets its length (names ours).
	void*		str_FormatString(void *hModule, int messageCode, va_list *pList, int *pLen);	// Client 0x460bb0, server 0x100293ff
	void		str_FreeString(void *pString);								// Client 0x460c70, server 0x1002948e

	// The console variable DebugMaxPos (Client 0x48b274, server 0x1004de7c).
	extern float g_DebugMaxPos;


// The link type of a container and an object in it (3.x interlink.h).
#define LINKTYPE_CONTAINER	1

// The MoveObject flags of an attachment (3.x: MO_DETACHSTANDING |
// MO_MOVESTANDINGONS | MO_TELEPORT; the values are not known yet).
#define MO_ATTACHMENTFLAGS	0xd


// ----------------------------------------------------------------------- //
// CMessageObjectHelper.
// ----------------------------------------------------------------------- //

// Client 0x459940, server 0x100287c7.
CMessageObjectHelper::CMessageObjectHelper(CServerMgr *pServerMgr)
{
	m_pServerMgr = pServerMgr;
}


// Client 0x459960, server 0x100287d9. A packet with flag 1 (a save
// game) has serialize IDs: search all the object lists. Else the ID
// is an index into the object map.
DRESULT CMessageObjectHelper::ReadObject(LMessageImpl *pMsg, HOBJECT &hObj)
{
	D_WORD id;
	int i;
	DLink *pListHead, *pCur;
	LTObject *pObj;
	LTRecord *pRecord;

	hObj = DNULL;

	id = pMsg->m_pPacket->ReadType((D_WORD)0);
	if (pMsg->m_pPacket->m_Flags & 1)
	{
		if (id != 0xFFFF)
		{
			// The inner loop stops at the object, but the outer loop
			// searches the other object types too.
			for (i=0; i < NUM_OBJECTTYPES; i++)
			{
				pListHead = &g_pServerMgr->m_ObjectMgr.m_ObjectLists[i].m_Head;
				for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
				{
					pObj = (LTObject*)pCur->m_pData;
					if (pObj->m_SerializeID == id)
					{
						hObj = pObj;
						break;
					}
				}
			}
		}
	}
	else
	{
		if (id != 0xFFFF && id < m_pServerMgr->m_ObjectMap.GetSize())
		{
			pRecord = &m_pServerMgr->m_ObjectMap[id];
			if (pRecord->m_nRecordType == 1)
				hObj = (HOBJECT)pRecord->m_pRecordData;
		}
	}

	return DE_OK;
}


// Client 0x459a80, server 0x10028869.
// NEAR (Client only): in the two branches without an object, the
// /O2 copy loads 2 into ebp before m_Pos (ship: eax, ebp, ecx; ours:
// ecx, eax, ebp). Same size; server.dll is identical.
DRESULT CMessageObjectHelper::WriteObject(LMessageImpl *pMsg, HOBJECT hObj)
{
	CPacket *pPacket;

	pPacket = pMsg->m_pPacket;
	if (pPacket->m_Flags & 1)
	{
		if (hObj)
			pPacket->WriteType((D_WORD)hObj->m_SerializeID);
		else
			pPacket->WriteType((D_WORD)0xFFFF);
	}
	else
	{
		if (hObj)
			pPacket->WriteType((D_WORD)hObj->m_ObjectID);
		else
			pPacket->WriteType((D_WORD)0xFFFF);
	}

	return DE_OK;
}


// Client 0x459d10, server 0x1002889e. The string comes from the
// server shell's module.
DRESULT CMessageObjectHelper::WriteHStringArgList(LMessageImpl *pMsg, int messageCode, va_list *pList)
{
	void *pString;
	int len;

	pString = str_FormatString(
		shb_GetModule((ShellBinding*)m_pServerMgr->m_ClassMgr.m_hShellModule),
		messageCode, pList, &len);

	if (pString)
	{
		pMsg->m_pPacket->WriteType((D_WORD)len);
		pMsg->m_pPacket->WriteRaw(pString, (D_WORD)len);
		str_FreeString(pString);
	}
	else
	{
		pMsg->m_pPacket->WriteType((D_WORD)0);
	}

	return DE_OK;
}


// Client 0x459f60, server 0x10028903. The compressed positions are
// relative to the world.
DRESULT CMessageObjectHelper::GetPosRef(CPosRef **ppRef)
{
	*ppRef = (CPosRef*)m_pServerMgr->m_pWorldData;
	return DE_OK;
}


// ----------------------------------------------------------------------- //
// SMoveAbstract.
// ----------------------------------------------------------------------- //

// Client 0x459f80, server 0x10028917.
void SMoveAbstract::SetObjectChangeFlags(LTObject *pObj, DDWORD flags)
{
	::SetObjectChangeFlags(m_pServerMgr, pObj, flags);
}


// Client 0x45a070, server 0x1002892d.
CollisionInfo*& SMoveAbstract::GetCollisionInfo()
{
	return m_pServerMgr->m_pCollisionInfo;
}


// Client 0x45a080, server 0x10028936.
void SMoveAbstract::DoTouchNotify(LTObject *pMain, LTObject *pTouching, DVector &stopVel, float force)
{
	if (m_pServerMgr->m_pCollisionInfo)
	{
		m_pServerMgr->m_pCollisionInfo->m_vStopVel = stopVel;
		m_pServerMgr->m_pCollisionInfo->m_hObject = pTouching;

		pMain->sd->m_pClass->m_EngineMessageFn(pMain->sd->m_pObject, MID_TOUCHNOTIFY, pTouching, force);
	}
}


// Client 0x45a0e0, server 0x10028985.
void SMoveAbstract::DoCrush(LTObject *pObject, LTObject *pCrusher)
{
	pObject->sd->m_pClass->m_EngineMessageFn(pObject->sd->m_pObject, MID_CRUSH, pCrusher, 0.0f);
}


// Client 0x45a110, server 0x100289aa.
void SMoveAbstract::PutObjectInContainer(LTObject *pObj, LTObject *pContainer)
{
	CreateInterLink(m_pServerMgr, pContainer, pObj, LINKTYPE_CONTAINER);
}


// Client 0x45a130, server 0x100289c2.
void SMoveAbstract::BreakContainerLinks(LTObject *pObj)
{
	BreakInterLinks(m_pServerMgr, pObj, LINKTYPE_CONTAINER, FALSE);
}


// Client 0x45a150, server 0x100289d8. Moves the attachments to the
// position of the object (the offset rotation is not used).
void SMoveAbstract::MoveAttachments(MoveState *pState)
{
	Attachment *pAttachment;
	LTObject *pAttachedObj;
	MoveState moveState;
	DVector attachPos;

	pAttachment = pState->m_pObj->m_Attachments;
	while (pAttachment)
	{
		pAttachedObj = sm_FindObject(m_pServerMgr, pAttachment->m_nChildID);
		if (pAttachedObj)
		{
			attachPos = pState->m_pObj->m_Pos + pAttachment->m_OffsetPos;

			moveState.Setup(pState->m_pWorldBsp, pState->m_pAbstract, pAttachedObj, pAttachedObj->m_BPriority);

			MoveObject(&moveState, attachPos, MO_ATTACHMENTFLAGS);
		}

		pAttachment = pAttachment->m_pNext;
	}
}


// Client 0x45a230, server 0x10028a8b.
BOOL SMoveAbstract::ShouldPushObject(MoveState *pState, LTObject *pPusher, LTObject *pPushee)
{
	return pPushee->m_BPriority < pState->m_BPriority;
}


// Client 0x45a250, server 0x10028aa1.
void SMoveAbstract::CheckMaxPos(MoveState *pState, DVector *pPos)
{
	if (g_DebugMaxPos > 0.0f && pPos->MagSqr() > g_DebugMaxPos * g_DebugMaxPos)
	{
		dsi_ConsolePrint("Server: position larger than 'DebugMaxPos'");
		dsi_ConsolePrint("Object class: %s, position (%.2f, %.2f, %.2f)",
			pState->m_pObj->sd->m_pClass->m_ClassName,
			pPos->x, pPos->y, pPos->z);
	}
}


// Client 0x402940 (the linker shares one `return 1`), server 0x10028b14.
DDWORD SMoveAbstract::IsServer()
{
	return TRUE;
}


// Client 0x45a2f0, server 0x10028b18.
BOOL SMoveAbstract::CanOptimizeObject(LTObject *pObject)
{
	return ::CanOptimizeObject(pObject);
}


// Client 0x45a320, server 0x10028b25.
char* SMoveAbstract::GetObjectClassName(LTObject *pObject)
{
	return pObject->sd->m_pClass->m_ClassName;
}


// ----------------------------------------------------------------------- //
// Client 0x45a340, server 0x10028b37.
// ----------------------------------------------------------------------- //
void FullMoveObject(CServerMgr *pServerMgr, LTObject *pObj, DVector *pNewPos, DDWORD flags)
{
	MoveState moveState;

	if (pServerMgr->m_pWorldData)
	{
		moveState.Setup(pServerMgr->m_pWorldData->m_pWorldBsp, pServerMgr->m_MoveAbstract, pObj, pObj->m_BPriority);

		MoveObject(&moveState, *pNewPos, flags);
	}
}
