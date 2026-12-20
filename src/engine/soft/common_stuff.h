// common_stuff.h -- memory, debug output and console variables of soft.ren
// (common_stuff.cpp, 0x10004b40 .. 0x10004d90), and the shared state of
// the renderer.
//
// Only ADD to this header (other files include it). Keep it compiling.
// The console variable table of soft.ren (.data 0x10037184, 95 entries)
// is not written yet: see SPLIT.md.

#ifndef __COMMON_STUFF_H__
#define __COMMON_STUFF_H__

	#include <windows.h>
	#include <ddraw.h>
	#include "renderstruct.h"
	#include "../../Shogo/AppHeaders/dlink.h"


	// A console variable of the renderer (0x14 bytes). The table is at
	// .data 0x10037184 (95 entries). ReadConsoleVariables gives the value
	// to m_pIntVal (as an int) or to m_pFloatVal.
	struct ConVar
	{
		char		*m_pName;			// 0x00
		long		*m_pIntVal;			// 0x04
		float		*m_pFloatVal;		// 0x08
		float		m_DefaultVal;		// 0x0c
		HRENDERVAR	m_hVar;				// 0x10
	};


	// The engine's RenderStruct (RenderDLLSetup keeps the pointer).
	extern RenderStruct	*g_pStruct;				// 0x1003bb64 (common_stuff)

	// The console variables that the written functions use.
	extern long			g_CV_RenderDebug;		// 0x1003ba08 (common_stuff)

	// The device list head (.data 0x100370e0, a circular DLink list).
	extern DLink		g_Devices;				// 0x100370e0 (common_init)

	// The DirectDraw objects that GetHook gives.
	extern LPDIRECTDRAW4		g_pDirectDraw;	// 0x1003b99c (?)
	extern LPDIRECTDRAWSURFACE4	g_pBackBuffer;	// 0x1003b9a8 (?)


	void*	dalloc(unsigned long size);							// 0x10004b40
	void*	dalloc_z(unsigned long size);						// 0x10004b70
	void	dfree(void *ptr);									// 0x10004bc0
	void	AddDebugMessage(int debugLevel, char *pMsg, ...);	// 0x10004be0
	void	AddConsoleVariables();								// 0x10004c50
	void	ReadConsoleVariables();								// 0x10004ce0

	void			MyStrUpr(char *pStr);						// 0x10004d90 (conparse)
	unsigned long	CountBits(unsigned long val);				// 0x10004df0 (conparse)

#endif  // __COMMON_STUFF_H__
