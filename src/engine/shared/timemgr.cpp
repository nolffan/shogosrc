//------------------------------------------------------------------
//
//	FILE	  : timemgr.cpp
//
//	PURPOSE	  : The time of the engine: the seconds since the
//              start of the program.
//
//	NOTE	  : Client.exe 0x4642f0..0x46433b, server.dll
//              0x1002b526..0x1002b55a. The names are ours. The
//              static initializer (the .CRT$XCU entry, Client
//              0x4642f0, server 0x1002b526) records the start time.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include <mmsystem.h>


// The time at the start of the program, in milliseconds. Client
// 0x48cb24, server 0x1004e5a4.
static DWORD g_StartTime = timeGetTime();


// Returns the time since the start of the program, in seconds.
// Client 0x464310, server 0x1002b537.
float time_GetTime()
{
	return (float)(timeGetTime() - g_StartTime) * 0.001f;
}
