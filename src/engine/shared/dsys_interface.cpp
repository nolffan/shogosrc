// dsys_interface.cpp -- STAND-IN: partly written (src/engine/SPLIT.md, package P5).
// Client.exe 0x4201b0..0x4212fa (38 functions); server.dll 0x1000a713..0x1000ada6 (11 functions).
//------------------------------------------------------------------
//
//	FILE	  : dsys_interface.cpp
//
//	PURPOSE	  : The system-dependent functions of the engine (dsi_):
//              start up, shut down, error output. One file for both
//              binaries: the client build (LT_CLIENT_BUILD) prints to
//              the console, the server build to the server app.
//
//------------------------------------------------------------------

// Includes....
#include <windows.h>
#include "bdefs.h"
#include "servermgr.h"


// Defined in other files (to headers at integration)
void con_PrintString(unsigned long color, int filterLevel, char *pMsg);	// Client 0x416000 (console.cpp)


#ifdef LT_CLIENT_BUILD
	// A console variable: DebugBreak on each RETURN_ERROR. Client 0x489d7c.
	extern int g_bBreakOnError;
#endif


// Client 0x4202e0. In server.dll the body is empty: the linker shares its
// bare `ret` (server 0x1001d6f4) with other empty functions.
void dsi_OnReturnError(int err)
{
#ifdef LT_CLIENT_BUILD
	if (g_bBreakOnError)
		DebugBreak();
#endif
}


#ifdef LT_CLIENT_BUILD

// Client 0x421240.
void dsi_PrintToConsole(char *pMsg, ...)
{
	va_list marker;
	char msg[500];

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	con_PrintString(0xFFFF, 0, msg);
}

#else

// Server 0x1000ad1d.
void dsi_PrintToConsole(char *pMsg, ...)
{
	va_list marker;
	char msg[1000];

	if (g_pServerMgr && g_pServerMgr->m_pServerAppHandler)
	{
		va_start(marker, pMsg);
		vsprintf(msg, pMsg, marker);
		va_end(marker);

		g_pServerMgr->m_pServerAppHandler->ConsoleOutputFn(msg);
	}
}

#endif
