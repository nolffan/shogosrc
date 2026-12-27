//------------------------------------------------------------------
//
//	FILE	  : visit_pvs.h
//
//	PURPOSE	  : The visit of the potentially visible set of a world
//              (visit_pvs.cpp).
//
//	NOTE	  : Ours (the names are ours). visit_pvs.cpp,
//              servermgr.cpp and s_client.cpp use it.
//
//------------------------------------------------------------------

#ifndef __VISIT_PVS_H__
#define __VISIT_PVS_H__


	#include "bdefs.h"


	class Leaf;
	class WorldBsp;
	class LTObject;


	typedef void (*VisitObjectFn)(LTObject *pObject, void *pUser);
	typedef void (*VisitListFn)(DLink *pListHead, LTObject ***pppList, DDWORD *pCount);
	typedef int (*VisitFilterFn)(LTObject *pObject);


	// The default callbacks of a request.
	void		vis_DefaultObjectFn(LTObject *pObject, void *pUser);	// server 0x1001d6f4 (an empty function)
	void		vis_DefaultLeafFn(LTObject *pObject, void *pUser);		// server 0x1001d6f4 (folded with the one above)
	int			vis_DefaultFilter(LTObject *pObject);					// server 0x10028b14 (returns 1)

	// The list callbacks: they add the objects of a list to the visit.
	void		vis_AddObjects(DLink *pListHead, LTObject ***pppList, DDWORD *pCount);			// server 0x1002b55a
	void		vis_AddServerObjects(DLink *pListHead, LTObject ***pppList, DDWORD *pCount);	// server 0x1002b5a8


	// The request of a visit. 0x20 bytes.
	struct VisitPVSRequest
	{
		// Inline: server.dll calls the copy at 0x1001cebe (s_client.cpp).
		VisitPVSRequest()
		{
			m_pLeaf = DNULL;
			m_pWorldBsp = DNULL;
			m_ObjectCB = vis_DefaultObjectFn;
			m_ObjectCB2 = vis_DefaultLeafFn;
			m_ListCB = vis_AddObjects;
			m_FilterFn = vis_DefaultFilter;
			m_pUser = DNULL;
		}

		Leaf			*m_pLeaf;		// +0x00 the leaf of the viewer
		WorldBsp		*m_pWorldBsp;	// +0x04 (server 0x1002826a sm_IterateVisList)
		VisitObjectFn	m_ObjectCB;		// +0x08 called for each visible object
		VisitObjectFn	m_ObjectCB2;	// +0x0c called for each visible leaf (with the Leaf*)
		VisitListFn		m_ListCB;		// +0x10 adds the objects of an object tree node
		VisitFilterFn	m_FilterFn;		// +0x14 accepts a portal (the WorldBsp+0x5c entry)
		void			*m_pUser;		// +0x18 given to the callbacks
		D_WORD			m_FrameCode;	// +0x1c an object with this frame code is done
	};

	typedef char __check_VisitPVSRequest[(sizeof(VisitPVSRequest) == 0x20) ? 1 : -1];


	// Visits the leaves and the objects that the leaf of the request
	// can see. Server 0x1002b5f8.
	void		vis_VisitPVS(VisitPVSRequest *pRequest);
#ifdef LITHTECH_MODERN

	// M-B44: TRUE if pNext, the next free entry of the object list of the
	// current visit, is past the end of the list.
	BOOL		vis_IsListFull(LTObject **pNext);
#endif

	// The request of the current visit. Client 0x48cb28, server
	// 0x1004e5a8.
	extern VisitPVSRequest	*g_pVisitRequest;


#endif  // __VISIT_PVS_H__
