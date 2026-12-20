//------------------------------------------------------------------
//
//	FILE	  : intersect_line.h
//
//	PURPOSE	  : Line segments against the world BSP (shared/
//              intersect_line.cpp). The 3.x name.
//
//	NOTE	  : collision.cpp and fullintersectline.cpp have their own
//              copies of these declarations (the same); they can use
//              this header at integration.
//
//------------------------------------------------------------------

#ifndef __INTERSECT_LINE_H__
#define __INTERSECT_LINE_H__


	class Node;


	// The query of i_IntersectLineNode (name ours).
	struct LineQuery
	{
		DVector		*m_pP0;							// +0x00 (server 0x10011482)
		DVector		*m_pP1;							// +0x04 (server 0x10011499)
		DVector		*m_pIntersectPt;				// +0x08 the output (server 0x100115ac)
		void		(*m_pCallback)(Node *pNode);	// +0x0c (server 0x10011477)
		Node		*m_pNodeHit;					// +0x10 the output (server 0x100115af)
	};


	// Client 0x42f840, server 0x10011206.
	Node*	i_IntersectLine(Node *pRoot, DVector *pPoint1, DVector *pPoint2,
		DVector *pIPos, DPlane *pIPlane, void (*fn)(Node *pNode));

	// Client 0x42fb10, server 0x10011447 (name ours).
	int		i_IntersectLineNode(Node *pRoot, LineQuery *pQuery);


#endif  // __INTERSECT_LINE_H__
