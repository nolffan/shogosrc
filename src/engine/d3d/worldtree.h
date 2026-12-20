// worldtree.h -- the world tree walk (worldtree.cpp, 0x10032fa0 ..
// 0x100338c0) and the callbacks that it calls.
//
// tagnodes.cpp (the visibility pass) and lmpaging.cpp (the lightmap
// pages) fill a FindObjInfo and give it to wt_FindObjectsInVisibleArea.
// The constructor puts the default callbacks of worldtree.cpp in it. The
// linker folds the empty default callbacks (wt_DefaultObjectFn,
// wt_DefaultLeafFn) and Unknown58 into one function (0x10032fa0), but
// the compiler sees three functions: each is a separate immediate.
//
// The files give their own (partial) layouts to the structures that are
// only declared here.

#ifndef __WORLDTREE_H__
#define __WORLDTREE_H__

	struct Leaf;
	struct WorldBsp;
	struct LTObject;
	struct ObjectTreeNode;
	struct WorldPortal;


	typedef void	(*WTObjectFn)(LTObject *pObject, void *pUser);
	typedef void	(*WTLeafFn)(Leaf *pLeaf, void *pUser);
	typedef void	(*WTObjListFn)(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects);
	typedef BOOL	(*WTPortalFn)(WorldPortal *pPortal);


	// ------------------------------------------------------------------ //
	// The functions (worldtree.cpp).
	// ------------------------------------------------------------------ //

	void	Unknown58();																// 0x10032fa0 (RenderStruct 0x58)
	void	wt_DefaultObjectFn(LTObject *pObject, void *pUser);						// 0x10032fa0 (ICF)
	void	wt_DefaultLeafFn(Leaf *pLeaf, void *pUser);								// 0x10032fa0 (ICF)
	void	wt_AddNodeObjects(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects);	// 0x10032fb0
	BOOL	wt_ReturnTrue(WorldPortal *pPortal);										// 0x10033020


	// What the walk calls back (0x20 bytes).
	struct FindObjInfo
	{
					FindObjInfo()
					{
						m_pViewLeaf = NULL;
						m_pWorld = NULL;
						m_ObjectCB = wt_DefaultObjectFn;
						m_LeafCB = wt_DefaultLeafFn;
						m_ObjListCB = wt_AddNodeObjects;
						m_PortalFilterCB = wt_ReturnTrue;
						m_pUser = NULL;
					}

		Leaf		*m_pViewLeaf;		// +0x00 NULL: no PVS (the walk gives all the nodes)
		WorldBsp	*m_pWorld;			// +0x04
		WTObjectFn	m_ObjectCB;			// +0x08
		WTLeafFn	m_LeafCB;			// +0x0c
		WTObjListFn	m_ObjListCB;		// +0x10
		WTPortalFn	m_PortalFilterCB;	// +0x14
		void		*m_pUser;			// +0x18
		WORD		m_FrameCode;		// +0x1c
	};


	void	wt_FindObjectsInVisibleArea(FindObjInfo *pInfo);							// 0x10033030

#endif  // __WORLDTREE_H__
