//------------------------------------------------------------------
//
//	FILE	  : interlink.h
//
//	PURPOSE	  : The links between two server objects (and between an
//              object and an attached sound). The functions are in
//              shared/interlink.cpp.
//
//	NOTE	  : The names are from LithTech 3.x (server/src/interlink.h).
//              servermgr.cpp has its own copy of struct InterLink and
//              the LINKTYPE_ values (the same layout); it can use this
//              header at integration.
//
//------------------------------------------------------------------

#ifndef __INTERLINK_H__
#define __INTERLINK_H__


	class CServerMgr;


	// InterLink::m_Type.
	#define LINKTYPE_INTERLINK		0	// ServerDE::CreateInterObjectLink
	#define LINKTYPE_CONTAINER		1	// An object in a container (smoveabstract.cpp)
	#define LINKTYPE_SOUND			2	// An attached sound: m_pOther is a CSoundTrack


	// 0x14 bytes: the bank at CServerMgr::m_InterLinkBank (server
	// 0x10025df7 Init).
	struct InterLink
	{
		DDWORD		m_Type;			// +0x00 LINKTYPE_ (Client 0x42f61d)
		LTObject	*m_pOwner;		// +0x04 (Client 0x42f765)
		void		*m_pOther;		// +0x08 (Client 0x42f768)
		DLink		*m_pOwnerLink;	// +0x0c in m_pOwner->sd->m_Links (Client 0x42f76b)
		DLink		*m_pOtherLink;	// +0x10 in the other object's m_Links (Client 0x42f7c2)
	};


	// Client 0x42f530, server 0x10010fa3. Breaks the LINKTYPE_INTERLINK
	// and LINKTYPE_SOUND links from pOwner to pOther. No notification.
	void	sm_BreakInterObjectLink(CServerMgr *pServerMgr, LTObject *pOwner, LTObject *pOther);

	// Client 0x42f5f0, server 0x1001104d. Breaks all the links of one
	// type that pObj has.
	void	BreakInterLinks(CServerMgr *pServerMgr, LTObject *pObj, DDWORD linkType, BOOL bNotify);

	// Client 0x42f6d0, server 0x1001111f.
	DRESULT	sm_CreateInterObjectLink(CServerMgr *pServerMgr, LTObject *pOwner, LTObject *pOther, DDWORD linkType);


#endif  // __INTERLINK_H__
