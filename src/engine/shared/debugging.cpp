//------------------------------------------------------------------
//
//	FILE	  : debugging.cpp
//
//	PURPOSE	  : The helper debugging routines.
//
//	CREATED	  : Client.exe 0x41cb00..0x41cb39; server.dll
//              0x100088bb..0x100088ed.
//
//	NOTE	  : The name is from the LithTech 3.x engine
//              (kernel/src/debugging.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include <stdio.h>


// Client 0x41cb00, server 0x100088bb. Formats the message and sends
// it to the debugger.
void DebugOut(char *pMsg, ...)
{
	char msg[10000];
	va_list marker;

	va_start(marker, pMsg);
#ifdef LITHTECH_MODERN
	// M-B42.
	_vsnprintf(msg, sizeof(msg) - 1, pMsg, marker);
	msg[sizeof(msg) - 1] = 0;
#else
	vsprintf(msg, pMsg, marker);
#endif
	va_end(marker);

	OutputDebugString(msg);
}
