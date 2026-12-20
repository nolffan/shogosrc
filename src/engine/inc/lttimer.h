//------------------------------------------------------------------
//
//	FILE	  : lttimer.h
//
//	PURPOSE	  : LTTimer: a timer that fires at an update rate. It uses
//              the millisecond counter (counter.h) and keeps the
//              remainder of each period, so that the timer stays at
//              the rate.
//
//	NOTE	  : The names are from the later LithTech engines
//              (shared/src/lttimer.h). lttimer.cpp: Client
//              0x434030..0x4340f7, server 0x100135c3..0x1001365c.
//
//------------------------------------------------------------------

#ifndef __LTTIMER_H__
#define __LTTIMER_H__


	// Includes....
	#include "counter.h"


	class LTTimer
	{
	public:

						LTTimer();							// Client 0x434030, server 0x100135c3

		void			SetUpdateRate(float rate);			// Client 0x434050, server 0x100135db
		float			GetUpdateRate();					// Client 0x434070, server 0x100135ef

		// Returns TRUE if the timer has 'fired'.
		BOOL			Update();							// Client 0x434080, server 0x100135f3

	protected:

		Counter			m_Counter;		// +0x00
		float			m_UpdateRate;	// +0x08
		float			m_Adjust;		// +0x0c
	};

	typedef char __check_LTTimer[(sizeof(LTTimer) == 0x10) ? 1 : -1];


#endif  // __LTTIMER_H__
