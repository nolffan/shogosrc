//------------------------------------------------------------------
//
//	FILE	  : lttimer.cpp
//
//	PURPOSE	  : LTTimer: a timer that fires at an update rate.
//
//	NOTE	  : In both binaries. Client.exe 0x434030..0x4340f7,
//              server.dll 0x100135c3..0x1001365c. Not in the survey's
//              table: SPLIT.md gave Client 0x434030..0x434070 to
//              memorywatch.cpp and server 0x100135c3..0x1001365d to
//              model.cpp. The name is from the later LithTech engines
//              (shared/src/lttimer.cpp); the code is the same.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "lttimer.h"


// Client 0x434030, server 0x100135c3.
LTTimer::LTTimer()
{
	m_UpdateRate = 0.0f;
	m_Adjust = 0.0f;
}


// Client 0x434050, server 0x100135db.
void LTTimer::SetUpdateRate(float rate)
{
	m_UpdateRate = rate;
	m_Adjust = 0.0f;
	m_Counter.StartMS();
}


// Client 0x434070, server 0x100135ef.
float LTTimer::GetUpdateRate()
{
	return m_UpdateRate;
}


// Client 0x434080, server 0x100135f3.
BOOL LTTimer::Update()
{
	float secondsElapsed, invUpdateRate;

	if(m_UpdateRate == 0.0f)
		return FALSE;

	invUpdateRate = 1.0f / m_UpdateRate;

	secondsElapsed = (m_Counter.CountMS() / 1000.0f) + m_Adjust;
	if(secondsElapsed > invUpdateRate)
	{
		m_Adjust = (float)fmod(secondsElapsed, invUpdateRate);
		m_Counter.StartMS();
		return TRUE;
	}
	else
	{
		return FALSE;
	}
}
