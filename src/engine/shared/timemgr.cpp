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


#ifdef LITHTECH_MODERN
// M-10 (docs/MODERN.md): the time of the engine comes from the
// performance counter, not from timeGetTime. timeGetTime gives whole
// milliseconds: at 240 frames a second (4.2 ms) each frame time was 4 or
// 5 ms, an error of up to a quarter. The value is still a float of
// seconds since the start of the program (the interfaces use it): its
// step stays below 0.5 ms for the first 2 hours 16 minutes, and below
// 1 ms for the first 4 hours 33 minutes (as in retail).

// The performance counter at the start, and its counts a second (0: no
// counter; then timeGetTime as in retail).
static LARGE_INTEGER g_StartCount;
static LARGE_INTEGER g_CountFreq;

static DWORD time_Start()
{
	if (!QueryPerformanceFrequency(&g_CountFreq) || g_CountFreq.QuadPart <= 0)
		g_CountFreq.QuadPart = 0;
	else
		QueryPerformanceCounter(&g_StartCount);

	return timeGetTime();
}

static DWORD g_StartTime = time_Start();


float time_GetTime()
{
	LARGE_INTEGER now;

	if (!g_CountFreq.QuadPart)
		return (float)(timeGetTime() - g_StartTime) * 0.001f;

	QueryPerformanceCounter(&now);
	return (float)((double)(now.QuadPart - g_StartCount.QuadPart) / (double)g_CountFreq.QuadPart);
}
#else
// The time at the start of the program, in milliseconds. Client
// 0x48cb24, server 0x1004e5a4.
static DWORD g_StartTime = timeGetTime();


// Returns the time since the start of the program, in seconds.
// Client 0x464310, server 0x1002b537.
float time_GetTime()
{
	return (float)(timeGetTime() - g_StartTime) * 0.001f;
}
#endif
