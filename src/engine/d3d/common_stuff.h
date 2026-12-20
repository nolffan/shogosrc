// common_stuff.h -- memory, debug output and console variables of d3d.ren
// (common_stuff.cpp, 0x10010150 .. 0x10010390).

#ifndef __COMMON_STUFF_H__
#define __COMMON_STUFF_H__

	#include "renderstruct.h"


	// A console variable of the renderer (0x14 bytes). The table is at
	// 0x10041194 (95 entries). Read gives the value to m_pIntVal (as an
	// int) or to m_pFloatVal.
	struct ConVar
	{
		char		*m_pName;			// 0x00
		long		*m_pIntVal;			// 0x04
		float		*m_pFloatVal;		// 0x08
		float		m_DefaultVal;		// 0x0c
		HRENDERVAR	m_hVar;				// 0x10
	};


	void*	dalloc(unsigned long size);							// 0x10010150
	void*	dalloc_z(unsigned long size);						// 0x10010190
	void	dfree(void *ptr);									// 0x100101e0
	void	AddDebugMessage(int debugLevel, char *pMsg, ...);	// 0x10010200
	void	AddConsoleVariables();								// 0x10010250
	void	ReadConsoleVariables();								// 0x100102f0

#endif  // __COMMON_STUFF_H__
