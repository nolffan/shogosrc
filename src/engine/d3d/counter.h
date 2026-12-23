// counter.h -- QueryPerformanceCounter counters (counter.cpp,
// 0x10010410 .. 0x100104b0).

#ifndef __COUNTER_H__
#define __COUNTER_H__

	#include <windows.h>


	#define CSTART_NONE		0
	#define CSTART_MICRO	1
	#define CSTART_MILLI	2


	// A counter is one QueryPerformanceCounter value (8 bytes). In Blood II
	// it is two DWORDs, as m_Data of the class Counter in the client, and
	// CountTicks gives only the low DWORD. The size is the same, but a
	// LARGE_INTEGER has an alignment of 8: a function with a counter on its
	// stack then has a larger frame.
	class CBaseCounter
	{
	public:

						CBaseCounter(DWORD startMode=CSTART_NONE);	// 0x10010440

#ifdef BLOOD2
		void			StartMicro()	{QueryPerformanceCounter((LARGE_INTEGER*)m_Data);}
		void			StartMilli()	{QueryPerformanceCounter((LARGE_INTEGER*)m_Data);}
		DWORD			CountTicks();								// D3D.REN 0x100166d0

		DWORD			m_Data[2];
#else
		void			StartMicro()	{QueryPerformanceCounter(&m_Data);}
		void			StartMilli()	{QueryPerformanceCounter(&m_Data);}
		LONGLONG		CountTicks();								// 0x10010470

		LARGE_INTEGER	m_Data;
#endif
	};


	void	cnt_StartCounter(CBaseCounter *pCounter);		// 0x10010410
	DWORD	cnt_EndCounter(CBaseCounter *pCounter);			// 0x10010430

#endif  // __COUNTER_H__
