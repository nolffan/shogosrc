// counter.cpp -- QueryPerformanceCounter counters.
//
// soft.ren 0x10004e10 .. 0x10004eb0: 4 functions, 160 bytes.
//
// The counter functions and CBaseCounter.
//
// Evidence: Register entry 0x10004e84 is called from 0x10004e30.
//
// Related source: d3d.ren counter.cpp; PH counter.cpp
//
// Functions (retail address, size, probable name):
//   0x10004e10    32  cnt_StartCounter
//   0x10004e30    16  cnt_EndCounter
//   0x10004e40    64  CBaseCounter::CBaseCounter
//   0x10004e80    48  CBaseCounter::CountTicks (register entry 0x10004e84)


// Includes...

#include "counter.h"


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	cnt_StartCounter   [0x10004e10]
// ----------------------------------------------------------------------- //

void cnt_StartCounter(CBaseCounter *pCounter)
{
	pCounter->StartMicro();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	cnt_EndCounter   [0x10004e30]
// ----------------------------------------------------------------------- //

DWORD cnt_EndCounter(CBaseCounter *pCounter)
{
	return(pCounter->CountTicks());
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CBaseCounter::CBaseCounter   [0x10004e40]
// ----------------------------------------------------------------------- //

CBaseCounter::CBaseCounter(DWORD startMode)
{
	if(startMode == CSTART_MILLI)
		StartMilli();
	else if(startMode == CSTART_MICRO)
		StartMicro();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CBaseCounter::CountTicks   [0x10004e80]
//
// NEAR: the body (register entry 0x10004e84, this in ecx) is the same.
// Retail also has a stack entry "mov eax,[esp+4]" at 0x10004e80; ours
// has none (d3d.ren has the same difference). Tried: a parameter that is
// not used, a static member. The result is a DWORD: retail subtracts
// only the low parts.
// ----------------------------------------------------------------------- //

DWORD CBaseCounter::CountTicks()
{
	LARGE_INTEGER curTime;

	QueryPerformanceCounter(&curTime);
	return((DWORD)(curTime.QuadPart - m_Data.QuadPart));
}
