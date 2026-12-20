// common_stuff.cpp -- memory, debug output and the console variables.
//
// soft.ren 0x10004b40 .. 0x10004d90: 6 functions, 592 bytes.
//
// dalloc, dalloc_z, dfree, AddDebugMessage, AddConsoleVariables and
// ReadConsoleVariables. The console variable table is .data 0x10037184
// (95 entries of 0x14 bytes).
//
// Evidence: The cvar names (.data1 0x10063230 .. 0x10063860), then
// "d3drender.dll: out of memory" (0x10063870) and "%s %f" (0x10063890).
// The same order as d3d.ren.
//
// Related source: d3d.ren common_stuff.cpp; PH common_stuff.cpp
//
// Functions (retail address, size, name):
//   0x10004b40    48  dalloc
//   0x10004b70    80  dalloc_z
//   0x10004bc0    32  dfree
//   0x10004be0   112  AddDebugMessage
//   0x10004c50   144  AddConsoleVariables
//   0x10004ce0   176  ReadConsoleVariables (RenderStruct 0xd4)


// Includes...

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_stuff.h"


// Globals...
//
// The console variables and their table (.data 0x100370f0 .. 0x100378ef)
// are not written yet. Only the globals that the written functions use
// are here.

RenderStruct	*g_pStruct = NULL;						// 0x1003bb64
long			g_CV_RenderDebug;						// 0x1003ba08


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	dalloc   [0x10004b40]
// ----------------------------------------------------------------------- //

void* dalloc(unsigned long size)
{
	void *ret;

	ret = malloc(size);
	if(!ret && g_pStruct)
		g_pStruct->ConsolePrint("d3drender.dll: out of memory");

	return(ret);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	dalloc_z   [0x10004b70]
// ----------------------------------------------------------------------- //

void* dalloc_z(unsigned long size)
{
	void *ret;

	ret = malloc(size);
	if(!ret)
	{
		if(g_pStruct)
			g_pStruct->ConsolePrint("d3drender.dll: out of memory");
	}
	else
	{
		memset(ret, 0, size);
	}

	return(ret);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	dfree   [0x10004bc0]
// ----------------------------------------------------------------------- //

void dfree(void *ptr)
{
	if(ptr)
		free(ptr);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	AddDebugMessage   [0x10004be0]
//
//	PURPOSE:	Prints a message if the RenderDebug level is high enough.
// ----------------------------------------------------------------------- //

void AddDebugMessage(int debugLevel, char *pMsg, ...)
{
	char str[256];
	va_list marker;

	if(debugLevel <= g_CV_RenderDebug)
	{
		// RETAIL BUG: vsprintf has no limit. A message of more than 255
		// characters writes past str.
		va_start(marker, pMsg);
		vsprintf(str, pMsg, marker);
		va_end(marker);

		g_pStruct->ConsolePrint(str);
	}
}


// Link stubs (not retail code): RenderDLLSetup needs these functions.
// Remove each stub when its function is written.

void AddConsoleVariables() {}
void ReadConsoleVariables() {}
