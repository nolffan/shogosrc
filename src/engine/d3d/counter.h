// counter.h -- QueryPerformanceCounter counters (counter.cpp,
// 0x10010410 .. 0x100104b0).

#ifndef __COUNTER_H__
#define __COUNTER_H__

	#include <windows.h>


	#define CSTART_NONE		0
	#define CSTART_MICRO	1
	#define CSTART_MILLI	2


	// A counter is one QueryPerformanceCounter value (8 bytes).
	class CBaseCounter
	{
	public:

						CBaseCounter(DWORD startMode=CSTART_NONE);	// 0x10010440

		void			StartMicro()	{QueryPerformanceCounter(&m_Data);}
		void			StartMilli()	{QueryPerformanceCounter(&m_Data);}
		LONGLONG		CountTicks();								// 0x10010470

		LARGE_INTEGER	m_Data;
	};


	void	cnt_StartCounter(CBaseCounter *pCounter);		// 0x10010410
	DWORD	cnt_EndCounter(CBaseCounter *pCounter);			// 0x10010430

#endif  // __COUNTER_H__
