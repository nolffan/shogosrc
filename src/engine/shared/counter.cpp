//------------------------------------------------------------------
//
//	FILE	  : counter.cpp
//
//	PURPOSE	  : The QueryPerformanceCounter timers.
//
//	CREATED	  : Client.exe 0x4170b0..0x4171b9; server.dll
//              0x100047b5..0x10004859.
//
//	NOTE	  : The names are from the later LithTech engines
//              (kernel/src/sys/win/counter.cpp). LithTech 1.0 has no
//              g_CountDiv: EndMicro gives the raw ticks.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "counter.h"


// Client 0x4170b0 (server.dll has no copy: no caller).
unsigned long cnt_NumTicksPerSecond()
{
	LARGE_INTEGER perSec;

	QueryPerformanceFrequency(&perSec);
	return (unsigned long)perSec.QuadPart;
}


// Client 0x4170d0, server 0x100047b5. The two arms call two functions
// with the same body (StartMicro, StartMS). The linker folds the two
// bodies into one, but the two calls stay.
Counter::Counter(unsigned long startMode)
{
	if(startMode == CSTART_MICRO)
		StartMicro();
	else if(startMode == CSTART_MILLI)
		StartMS();
}


// Client 0x417100, server 0x100047da.
unsigned long Counter::EndMS()
{
	LARGE_INTEGER curCount, *pInCount, perSec;
	LONGLONG timeElapsed;

	pInCount = (LARGE_INTEGER*)m_Data;
	QueryPerformanceCounter(&curCount);

	QueryPerformanceFrequency(&perSec);
	timeElapsed = curCount.QuadPart - pInCount->QuadPart;
	return (unsigned long)((timeElapsed*(LONGLONG)1000) / perSec.QuadPart);
}


// Client 0x417160, server 0x10004820.
unsigned long Counter::CountMS()
{
	return EndMS();
}


// Client 0x417170, server 0x10004825 (one copy with StartMicro).
void Counter::StartMS()
{
	LARGE_INTEGER *pInt;

	pInt = (LARGE_INTEGER*)m_Data;
	QueryPerformanceCounter(pInt);
}


// Client 0x417170, server 0x10004825.
void Counter::StartMicro()
{
	LARGE_INTEGER *pInt;

	pInt = (LARGE_INTEGER*)m_Data;
	QueryPerformanceCounter(pInt);
}


// Client 0x417180, server 0x1000482d.
unsigned long Counter::EndMicro()
{
	LARGE_INTEGER curCount, *pInCount;

	pInCount = (LARGE_INTEGER*)m_Data;
	QueryPerformanceCounter(&curCount);

	return (unsigned long)(curCount.QuadPart - pInCount->QuadPart);
}


// Not in the images (no caller).
unsigned long Counter::CountMicro()
{
	return EndMicro();
}


// Client 0x4171a0, server 0x10004847.
void cnt_StartCounter(Counter &cCounter)
{
	cCounter.StartMicro();
}


// Client 0x4171b0, server 0x10004850.
unsigned long cnt_EndCounter(Counter &cCounter)
{
	return cCounter.EndMicro();
}
