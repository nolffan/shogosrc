// counter.cpp -- QueryPerformanceCounter counters.
//
// d3d.ren 0x10010410 .. 0x100104b0: 4 functions, 160 bytes.
//
// QueryPerformanceCounter counters.
//
// Evidence: Register entry 0x10010474 is called from 0x10010430.
//
// Related source: PH counter.cpp
//
// Functions (retail address, size, name):
//   0x10010410    32  cnt_StartCounter
//   0x10010430    16  cnt_EndCounter
//   0x10010440    48  CBaseCounter::CBaseCounter
//   0x10010470    64  CBaseCounter::CountTicks (register entry 0x10010474)


// Includes...

#include "counter.h"


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	cnt_StartCounter   [0x10010410]
//
// NEAR: retail loads the argument before the import address ("mov eax,
// [esp+8]; mov edx,ds:QueryPerformanceCounter"); ours loads the import
// first. Tried: the inline member, a direct call, a local pointer; the
// flags /G6 /Qscope_alloc /Qmem /Qip /O2 /Oy-.
// ----------------------------------------------------------------------- //

void cnt_StartCounter(CBaseCounter *pCounter)
{
	pCounter->StartMicro();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	cnt_EndCounter   [0x10010430]
// ----------------------------------------------------------------------- //

DWORD cnt_EndCounter(CBaseCounter *pCounter)
{
	return((DWORD)pCounter->CountTicks());
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CBaseCounter::CBaseCounter   [0x10010440]
// ----------------------------------------------------------------------- //

CBaseCounter::CBaseCounter(DWORD startMode)
{
	if(startMode == CSTART_MILLI)
		StartMilli();
	else if(startMode == CSTART_MICRO)
		StartMicro();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CBaseCounter::CountTicks   [0x10010470]
//
// NEAR: retail has a stack entry "mov eax,[esp+4]" at 0x10010470 and the
// body (register entry 0x10010474, this in ecx) gives the address of the
// local with "lea eax,[esp+8]; push eax". Ours has no stack entry and
// gives it with "mov eax,0xc; add eax,esp". cnt_EndCounter calls the
// register entry. The Blood II form (0x100166d4) is identical from the
// register entry on. Tried: inline (then it is inlined). The source form
// that makes icl give a stack entry to a thiscall function is not known.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
DWORD CBaseCounter::CountTicks()
{
	LARGE_INTEGER curTime;

	QueryPerformanceCounter(&curTime);
	return(curTime.LowPart - m_Data[0]);
}
#else
LONGLONG CBaseCounter::CountTicks()
{
	LARGE_INTEGER curTime;

	QueryPerformanceCounter(&curTime);
	return(curTime.QuadPart - m_Data.QuadPart);
}
#endif
