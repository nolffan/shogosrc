//------------------------------------------------------------------
//
//	FILE	  : counter.h
//
//	PURPOSE	  : The QueryPerformanceCounter timers (counter.cpp).
//
//	NOTE	  : The names are from the later LithTech engines
//              (kernel/src/sys/win/counter.h). LithTech 1.0 has one
//              class Counter (no CounterFinal) and cnt_StartCounter /
//              cnt_EndCounter are real functions, not inline ones
//              (Client 0x4171a0, 0x4171b0).
//
//------------------------------------------------------------------

#ifndef __COUNTER_H__
#define __COUNTER_H__


	// You can start a counter in its constructor with these.
	#define CSTART_NONE			0
	#define CSTART_MILLI		1
	#define CSTART_MICRO		2


	class Counter
	{
	public:
						Counter(unsigned long startMode=CSTART_NONE);	// Client 0x4170d0, server 0x100047b5

		// Measure in milliseconds (1/1,000).
		void			StartMS();			// Client 0x417170, server 0x10004825 (one copy with StartMicro)
		unsigned long	EndMS();			// Client 0x417100, server 0x100047da
		unsigned long	CountMS();			// Client 0x417160, server 0x10004820

		// Measure in ticks of the performance counter.
		void			StartMicro();		// Client 0x417170, server 0x10004825
		unsigned long	EndMicro();			// Client 0x417180, server 0x1000482d
		unsigned long	CountMicro();		// (not in the images)

		unsigned long	m_Data[2];
	};


	// How many ticks per second are there?
	unsigned long	cnt_NumTicksPerSecond();				// Client 0x4170b0

	// Start a counter.
	void			cnt_StartCounter(Counter &cCounter);	// Client 0x4171a0, server 0x10004847

	// Returns the number of ticks since you called cnt_StartCounter.
	unsigned long	cnt_EndCounter(Counter &cCounter);		// Client 0x4171b0, server 0x10004850


#endif  // __COUNTER_H__
