//------------------------------------------------------------------
//
//	FILE	  : ratetracker.cpp
//
//	PURPOSE	  : CRateTracker: a rate (bytes or packets a second, the
//              frame rate) over a time period.
//
//	NOTE	  : Client.exe 0x4418f0..0x441964, server.dll
//              0x1001b20c..0x1001b265 (3 functions each). The survey
//              gives the Client range to render.cpp and the server
//              range to s_client.cpp. The LithTech 3.x engine has the
//              same code in its own file (shared/src/ratetracker.cpp),
//              and the alphabetical link order puts it between
//              predict.cpp and render.cpp (Client), and between
//              parse_world_info.cpp and s_client.cpp (server). The
//              class is in netmgr.h.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "netmgr.h"


// Client 0x4418f0, server 0x1001b20c.
CRateTracker::CRateTracker()
{
	m_Time = 0.0001f;
	m_Period = 2.0f;
	m_Total = 0.0f;
}


// Client 0x441910, server 0x1001b221.
void CRateTracker::Update(float timeDelta)
{
	m_Time += timeDelta;

	if (m_Period != 0.0f && m_Time > m_Period)
	{
		CalcRate();
	}
}


// Client 0x441950, server 0x1001b24d: the rate of this period becomes the start of the
// next period (3.x: RateTracker::Cycle).
void CRateTracker::CalcRate()
{
	float curRate;

	curRate = m_Total / m_Time;
	m_Time = 0.1f;
	m_Total = curRate * m_Time;
}
