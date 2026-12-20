//------------------------------------------------------------------
//
//	FILE	  : bdefs.h
//
//	PURPOSE	  : The base header of the engine (Client.exe and
//              server.dll). Every engine source includes it first.
//
//	NOTE	  : Ours (src/engine/SPLIT.md). The name is from the
//              LithTech 3.x engine (shared/src/bdefs.h), which has the
//              same error macros. The game SDK (src/Shogo/AppHeaders)
//              gives the public types.
//
//------------------------------------------------------------------

#ifndef __BDEFS_H__
#define __BDEFS_H__


	// The two builds of the 42 shared files. Client.dsp defines
	// LT_CLIENT_BUILD (Client.exe, /O2), server.dsp LT_SERVER_BUILD
	// (server.dll, /O1). Where the two copies of a function are not the
	// same, put the difference in an #ifdef of these.
	#if !defined(LT_CLIENT_BUILD) && !defined(LT_SERVER_BUILD)
		#error Define LT_CLIENT_BUILD or LT_SERVER_BUILD (the project does).
	#endif


	// The SDK says `class DObject; typedef DObject* HOBJECT;`. The engine
	// calls its object LTObject (de_objects.h), as the later engines do.
	// This makes HOBJECT an LTObject*.
	#define DObject LTObject


	// The engine sees the SDK headers as C (basedefs_de.h: COMPILE_WITH_C).
	// Proven: CClientMgr calls ClientShellDE::OnEngineInitialized at +4 of
	// the C view (Client 0x40dd42, 0x410450).
	#define DIRECTENGINE_COMPILE

	// The projects link StdLith, RezMgr and Lith (src/engine/lib): no
	// `#pragma comment(lib)` from rezmgr.h (\proj\libs\...).
	#define NO_PRAGMA_LIBS


	// Includes....
	// windows.h first: after the SDK headers it does not compile.
	#include <windows.h>
	#include <stdio.h>
	#include <stdlib.h>
	#include <string.h>
	#include <stdarg.h>
	#include <math.h>

	#include "basedefs_de.h"
	#include "StdLith.h"


	#pragma warning(disable : 4100)		// unreferenced formal parameter
	#pragma warning(disable : 4244)		// conversion, possible loss of data
	#pragma warning(disable : 4305)		// truncation from double to float


	// ---------------------------------------------------------------- //
	// Memory (de_memory.cpp).
	// ---------------------------------------------------------------- //

	void*	dalloc(unsigned long size);		// Client 0x41b800, server 0x10007e4a
	void	dfree(void *ptr);				// Client 0x41b8b0, server 0x10007ec9


	// ---------------------------------------------------------------- //
	// Error output (dsys_interface.cpp).
	// ---------------------------------------------------------------- //

	// The debug level (the console variable DebugLevel). A RETURN_ERROR
	// prints its message only at this level or higher.
	// Client 0x489d10, server 0x1004d8d0.
	extern int g_DebugLevel;

	// "DE ERROR: %s returned %s (%s)". The first item of .data in both
	// binaries (Client 0x4800d0, server 0x100460d0): thus the first
	// object with initialized data defines it.
	extern char *g_ReturnErrString;

	// An empty string (all zero). Client 0x489d18, server 0x1004d8d4.
	// classmgr.cpp defines it (by the .bss order).
	extern char g_EmptyString[];

	// Empty in server.dll (0x1001d6f4, a bare `ret` that the linker shares);
	// in Client.exe (0x4202e0) it calls DebugBreak if a console variable
	// says so.
	void dsi_OnReturnError(int err);

	// Formats the message and prints it. Client 0x421240: to the console
	// (con_PrintString). server 0x1000ad1d: to the server app handler
	// (g_pServerMgr->m_pServerAppHandler->ConsoleOutputFn). One function,
	// two bodies: dsys_interface.cpp. (NOLF calls it dsi_ServerError.)
	void dsi_PrintToConsole(char *pMsg, ...);
	#define dsi_ConsolePrint dsi_PrintToConsole

	// Formats the message and sends it to the debugger
	// (OutputDebugString). debugging.cpp: Client 0x41cb00, server
	// 0x100088bb. Name ours.
	void DebugOut(char *pMsg, ...);


	// The parameter checks of the interface functions:
	//
	//   dsi_OnReturnError(err);
	//   if (g_DebugLevel >= level)
	//       dsi_PrintToConsole(g_ReturnErrString, "<fnName>", "<err>", " ");
	//   return err;
	//
	// Proven: CPhysicsLT::SetVelocity (Client 0x404b00) pushes " ",
	// "DE_INVALIDPARAMS", "CPhysicsLT::SetVelocity" and [0x4800d0]. The
	// code is stringized as it is written (#err), not as its number.
	#define RETURN_ERROR_PARAM(debugLevel, fnName, err, param) \
	{ \
		dsi_OnReturnError(err); \
		if (g_DebugLevel >= debugLevel) \
			dsi_PrintToConsole(g_ReturnErrString, #fnName, #err, param); \
		return (err); \
	}

	// RETURN_ERROR must stringize err itself: through RETURN_ERROR_PARAM,
	// the preprocessor expands err first and the string becomes "60"
	// (not "DE_INVALIDPARAMS"). The two strings then also stop the tail
	// merge of the error blocks (CommonLT::GetModelAnimUserDims, server
	// 0x1000ea23).
	#define RETURN_ERROR(debugLevel, fnName, err) \
	{ \
		dsi_OnReturnError(err); \
		if (g_DebugLevel >= debugLevel) \
			dsi_PrintToConsole(g_ReturnErrString, #fnName, #err, " "); \
		return (err); \
	}

	// The same, for a function that does not return the code.
	#define GENERATE_ERROR(debugLevel, fnName, err, errorString) \
	{ \
		dsi_OnReturnError(err); \
		if (g_DebugLevel >= debugLevel) \
			dsi_PrintToConsole(g_ReturnErrString, #fnName, #err, errorString); \
	}

	#define CHECK_PARAMS(condition, fnName) \
		if (!(condition)) \
		{ \
			RETURN_ERROR(2, fnName, DE_INVALIDPARAMS); \
		}


	// Useful...
	#define MIN(x, y)	(((x) < (y)) ? (x) : (y))
	#define MAX(x, y)	(((x) > (y)) ? (x) : (y))


#endif  // __BDEFS_H__
