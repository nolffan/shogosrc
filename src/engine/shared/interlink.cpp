//------------------------------------------------------------------
//
//	FILE	  : interlink.cpp
//
//	PURPOSE	  : The links between two server objects (and between an
//              object and an attached sound).
//
//	NOTE	  : In both binaries. Client.exe 0x42f530..0x42f833,
//              server.dll 0x10010fa3..0x10011205. SPLIT.md gave this
//              range to lasm.cpp. The name is from LithTech 3.x
//              (server/src/interlink.cpp), which has the same four
//              functions. In 1.0 each function gets the server manager.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "de_objects.h"
#include "soundtrack.h"
#include "object_bank.h"
#include "interlink.h"


// Defined in other files (to headers at integration)

	// The DLink bank (the 3.x g_DLinkBank). Client 0x48a878 (another
	// file), server 0x1004e550 (servermgr.cpp).
	extern ObjectBank<DLink> g_DLinkBank;


// ----------------------------------------------------------------------- //
// Is there a link of this type from pOwner to pOther?
// Client 0x42f7f0, server 0x100111cb. The 3.x name.
// ----------------------------------------------------------------------- //

static BOOL DoesLinkExist(LTObject *pOwner, LTObject *pOther, DDWORD linkType)
{
	DLink *pListHead, *pCur;
	InterLink *pLink;

	pListHead = &pOwner->sd->m_Links;
	pCur = pListHead->m_pNext;
	while(pCur != pListHead)
	{
		pLink = (InterLink*)pCur->m_pData;

		if(pLink->m_Type == linkType && pLink->m_pOwner == pOwner && pLink->m_pOther == pOther)
			return TRUE;

		pCur = pCur->m_pNext;
	}

	return FALSE;
}


// ----------------------------------------------------------------------- //
// ServerDE::BreakInterObjectLink calls it. Client 0x42f530,
// server 0x10010fa3 (3.x: DisconnectLinks).
// ----------------------------------------------------------------------- //

void sm_BreakInterObjectLink(CServerMgr *pServerMgr, LTObject *pOwner, LTObject *pOther)
{
	DLink *pListHead, *pCur, *pNext;
	InterLink *pLink;

	pListHead = &pOwner->sd->m_Links;
	pCur = pListHead->m_pNext;
	while(pCur != pListHead)
	{
		pNext = pCur->m_pNext;
		pLink = (InterLink*)pCur->m_pData;

		if((pLink->m_Type == LINKTYPE_INTERLINK || pLink->m_Type == LINKTYPE_SOUND) &&
			pLink->m_pOwner == pOwner && pLink->m_pOther == pOther)
		{
			if(pLink->m_Type == LINKTYPE_SOUND)
			{
				((CSoundTrack*)pLink->m_pOther)->m_pObjectData = DNULL;
			}
			else
			{
				dl_Remove(pLink->m_pOtherLink);
				g_DLinkBank.Free(pLink->m_pOtherLink);
			}

			dl_Remove(pLink->m_pOwnerLink);
			g_DLinkBank.Free(pLink->m_pOwnerLink);
			sb_Free(&pServerMgr->m_InterLinkBank, pLink);
		}

		pCur = pNext;
	}
}


// ----------------------------------------------------------------------- //
// Breaks all the links of one type that pObj has.
// Client 0x42f5f0, server 0x1001104d. The 3.x name.
// ----------------------------------------------------------------------- //

void BreakInterLinks(CServerMgr *pServerMgr, LTObject *pObj, DDWORD linkType, BOOL bNotify)
{
	DLink *pListHead, *pCur, *pNext;
	InterLink *pLink;
	CSoundTrack *pSoundTrack;

	pListHead = &pObj->sd->m_Links;
	pCur = pListHead->m_pNext;
	while(pCur != pListHead)
	{
		pNext = pCur->m_pNext;

		pLink = (InterLink*)pCur->m_pData;
		if(pLink->m_Type == linkType)
		{
			// Kill the sound...
			if(pLink->m_Type == LINKTYPE_SOUND)
			{
				pSoundTrack = (CSoundTrack*)pLink->m_pOther;
				if(!(pSoundTrack->m_dwFlags & PLAYSOUND_GETHANDLE))
				{
					pSoundTrack->m_Unknown_0x20 = 0.0f;
					pSoundTrack->m_Unknown_0x10 = TRUE;
				}
				pSoundTrack->m_pObjectData = DNULL;
			}
			else
			{
				// Notify the owner that the link is being broken.
				if(bNotify)
				{
					pLink->m_pOwner->sd->m_pClass->m_EngineMessageFn(
						pLink->m_pOwner->sd->m_pObject, MID_LINKBROKEN, pLink->m_pOther, 0.0f);
				}

				dl_Remove(pLink->m_pOtherLink);
				g_DLinkBank.Free(pLink->m_pOtherLink);
			}

			dl_Remove(pLink->m_pOwnerLink);
			g_DLinkBank.Free(pLink->m_pOwnerLink);
			sb_Free(&pServerMgr->m_InterLinkBank, pLink);
		}

		pCur = pNext;
	}
}


// ----------------------------------------------------------------------- //
// ServerDE::CreateInterObjectLink calls it. Client 0x42f6d0,
// server 0x1001111f (3.x: CreateInterLink).
// ----------------------------------------------------------------------- //

DRESULT sm_CreateInterObjectLink(CServerMgr *pServerMgr, LTObject *pOwner, LTObject *pOther, DDWORD linkType)
{
	InterLink *pLink;
	DLink *pOwnerLink, *pOtherLink;

	// Don't link them if they already are.
	if(DoesLinkExist(pOwner, pOther, linkType))
		return DE_OK;

	if(pOwner == pOther)
		return DE_ERROR;

	pLink = (InterLink*)sb_Allocate(&pServerMgr->m_InterLinkBank);
	pOwnerLink = g_DLinkBank.Allocate();

	pOwnerLink->m_pData = pLink;
	pLink->m_Type = linkType;
	pLink->m_pOwner = pOwner;
	pLink->m_pOther = pOther;
	pLink->m_pOwnerLink = pOwnerLink;

	dl_Insert(&pOwner->sd->m_Links, pOwnerLink);

	if(linkType == LINKTYPE_SOUND)
	{
		((CSoundTrack*)pOther)->m_pObjectData = pLink;
	}
	else
	{
		pOtherLink = g_DLinkBank.Allocate();

		pOtherLink->m_pData = pLink;
		pLink->m_pOtherLink = pOtherLink;

		dl_Insert(&((LTObject*)pOther)->sd->m_Links, pOtherLink);
	}

	return DE_OK;
}
