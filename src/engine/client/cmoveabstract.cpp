//------------------------------------------------------------------
//
//	FILE	  : cmoveabstract.cpp
//
//	PURPOSE	  : The client's MoveAbstract (CMoveAbstract) and the
//              client's CMsgObjectIO (CClientObjectIO).
//
//	CREATED	  : Client.exe 0x4114b0..0x411ac8 (Client only).
//
//	NOTE	  : The name is from the LithTech 3.x engine
//              (client/src/cmoveabstract.cpp). The file starts at
//              Client 0x4114b0: Client 0x4111f0 (ClipPolyIntoBox) is
//              collision.cpp code. The CMsgObjectIO functions are at
//              the start, as in smoveabstract.cpp.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "cmoveabstract.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "packet.h"
#include "ltmessage.h"
#include "de_objects.h"
#include "moveobject.h"
#include "shellbind.h"
#include "clientshell_de.h"


// Defined in other files (to headers at integration)

	// c_unknown.cpp: the object of an object ID (name ours).
	LTObject*	cm_FindObject(CClientMgr *pClientMgr, D_WORD objectID);	// Client 0x402440

	// stringmgr.cpp: formats string messageCode of the resource
	// module (names from smoveabstract.cpp).
	void*		str_FormatString(void *hModule, int messageCode, va_list *pList, int *pLen);	// Client 0x460bb0
	void		str_FreeString(void *pString);								// Client 0x460c70


// The fields of CClientMgr that the header does not name.
#define CLIENT_COLLISIONINFO(pClientMgr)	(*(CollisionInfo**)&(pClientMgr)->m_Unknown_0x48)	// +0x48 (Client 0x411a13)
#define CLIENT_SHELLMODULE(pClientMgr)		((ShellBinding*)(pClientMgr)->m_hShellModule)		// +0x128 (Client 0x4117a5)

// MoveState::m_Unknown_0x10: the move tests the objects (the 3.x name).
#define STATE_CUSTOMTESTOBJECTS(pState)		((pState)->m_Unknown_0x10)


// ----------------------------------------------------------------------- //
// CClientObjectIO.
// ----------------------------------------------------------------------- //

// Client 0x4114b0.
CClientObjectIO::CClientObjectIO(CClientMgr *pClientMgr)
{
	m_pClientMgr = pClientMgr;
}


// Client 0x4114d0. The ID is an index into the object map of the
// client.
DRESULT CClientObjectIO::ReadObject(LMessageImpl *pMsg, HOBJECT &hObj)
{
	D_WORD id;

	hObj = DNULL;

	id = pMsg->m_pPacket->ReadType((D_WORD)0);
	if (id != 0xFFFF)
		hObj = cm_FindObject(m_pClientMgr, id);

	return DE_OK;
}


// Client 0x411580.
DRESULT CClientObjectIO::WriteObject(LMessageImpl *pMsg, HOBJECT hObj)
{
	if (hObj)
		pMsg->m_pPacket->WriteType((D_WORD)hObj->m_ObjectID);
	else
		pMsg->m_pPacket->WriteType((D_WORD)0xFFFF);

	return DE_OK;
}


// Client 0x411790. The string comes from the client shell's module.
DRESULT CClientObjectIO::WriteHStringArgList(LMessageImpl *pMsg, int messageCode, va_list *pList)
{
	void *pString;
	int len;

	pString = str_FormatString(shb_GetModule(CLIENT_SHELLMODULE(m_pClientMgr)),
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


// Client 0x4119e0. The compressed positions are relative to the world
// of the current shell.
DRESULT CClientObjectIO::GetPosRef(CPosRef **ppRef)
{
	*ppRef = DNULL;
	if (m_pClientMgr->m_pCurShell)
		*ppRef = (CPosRef*)m_pClientMgr->m_pCurShell->m_pWorld;

	return DE_OK;
}


// ----------------------------------------------------------------------- //
// CMoveAbstract.
// ----------------------------------------------------------------------- //

// Client 0x411ab0 (the linker folds it with the other `ret 8` functions).
void CMoveAbstract::SetObjectChangeFlags(LTObject *pObj, DDWORD flags)
{
}


// Client 0x411a10.
CollisionInfo*& CMoveAbstract::GetCollisionInfo()
{
	return CLIENT_COLLISIONINFO(m_pClientMgr);
}


// Client 0x411a20.
void CMoveAbstract::DoTouchNotify(LTObject *pMain, LTObject *pTouching, DVector &stopVel, float force)
{
	ClientShellDE *pClientShell;

	if (CLIENT_COLLISIONINFO(m_pClientMgr))
	{
		CLIENT_COLLISIONINFO(m_pClientMgr)->m_vStopVel = stopVel;
		CLIENT_COLLISIONINFO(m_pClientMgr)->m_hObject = pTouching;

		pClientShell = m_pClientMgr->m_pClientShell;
		if (pClientShell)
		{
			pClientShell->OnTouchNotify(pClientShell, pMain, CLIENT_COLLISIONINFO(m_pClientMgr), force);
		}
	}
}


// Client 0x411ab0 (folded).
void CMoveAbstract::DoCrush(LTObject *pObject, LTObject *pCrusher)
{
}


// Client 0x411ab0 (folded).
void CMoveAbstract::PutObjectInContainer(LTObject *pObj, LTObject *pContainer)
{
}


// Client 0x477da0 (folded).
void CMoveAbstract::BreakContainerLinks(LTObject *pObj)
{
}


// Client 0x477da0 (folded).
void CMoveAbstract::MoveAttachments(MoveState *pState)
{
}


// Client 0x411a80.
BOOL CMoveAbstract::ShouldPushObject(MoveState *pState, LTObject *pPusher, LTObject *pPushee)
{
	if (STATE_CUSTOMTESTOBJECTS(pState) && pState->m_pObj == pPusher)
		return TRUE;

	return FALSE;
}


// Client 0x411ab0 (folded).
void CMoveAbstract::CheckMaxPos(MoveState *pState, DVector *pPos)
{
}


// Client 0x478c40 (folded).
DDWORD CMoveAbstract::IsServer()
{
	return FALSE;
}


// Client 0x477d90 (folded).
BOOL CMoveAbstract::CanOptimizeObject(LTObject *pObject)
{
	return FALSE;
}


// Client 0x411ac0.
char* CMoveAbstract::GetObjectClassName(LTObject *pObject)
{
	return "CLIENT-OBJECT";
}
