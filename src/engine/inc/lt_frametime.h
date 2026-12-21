//------------------------------------------------------------------
//
//	FILE	  : lt_frametime.h
//
//	PURPOSE	  : M-10 (docs/MODERN.md), modern build only
//              (LITHTECH_MODERN): the time of a frame in whole
//              milliseconds, as the animation trackers take it, with
//              no loss of the fraction.
//
//	NOTE	  : The engine gives the trackers (int)(frame time * 1000)
//              and drops the rest: up to 1 ms each frame, about 0.5 ms
//              on average. At 240 frames a second (4.2 ms a frame) the
//              animations of the models and sprites were slower by
//              about one eighth (the weapon animations too, so the
//              weapons fired more slowly). These functions keep the fraction for the next
//              frame. Ours; nolfsrc (M-P1-23) does the same.
//
//------------------------------------------------------------------

#ifndef __LT_FRAMETIME_H__
#define __LT_FRAMETIME_H__

// One time each frame: the whole milliseconds of fFrameTime (seconds);
// the fraction stays in *pCarry for the next frame.
inline unsigned long lt_FrameMs(float fFrameTime, float *pCarry)
{
	float fMs;
	unsigned long nMs;

	fMs = fFrameTime * 1000.0f + *pCarry;
	if (fMs < 0.0f)
		fMs = 0.0f;

	nMs = (unsigned long)fMs;
	*pCarry = fMs - (float)nMs;
	return nMs;
}


// The same for code that runs one time for each object in a tick: the
// tick is known by its frame code, and all the objects of a tick get the
// same milliseconds.
struct LTTickMs
{
	unsigned long	m_FrameCode;
	int				m_bValid;
	float			m_Carry;
	unsigned long	m_Ms;
};

inline unsigned long lt_TickMs(LTTickMs *pState, float fFrameTime, unsigned long frameCode)
{
	if (!pState->m_bValid || pState->m_FrameCode != frameCode)
	{
		pState->m_bValid = 1;
		pState->m_FrameCode = frameCode;
		pState->m_Ms = lt_FrameMs(fFrameTime, &pState->m_Carry);
	}

	return pState->m_Ms;
}

#endif  // __LT_FRAMETIME_H__
