// counter.h -- QueryPerformanceCounter counters (counter.cpp, soft.ren
// 0x10004e10 .. 0x10004eb0; the same file as d3d.ren counter.cpp).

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

						CBaseCounter(DWORD startMode=CSTART_NONE);	// 0x10004e40

		void			StartMicro()	{QueryPerformanceCounter(&m_Data);}
		void			StartMilli()	{QueryPerformanceCounter(&m_Data);}
		DWORD			CountTicks();								// 0x10004e80

		LARGE_INTEGER	m_Data;
	};


	void	cnt_StartCounter(CBaseCounter *pCounter);		// 0x10004e10
	DWORD	cnt_EndCounter(CBaseCounter *pCounter);			// 0x10004e30

#endif  // __COUNTER_H__
