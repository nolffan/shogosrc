// ----------------------------------------------------------------------- //
//
// MODULE  : m10_frametime.h
//
// PURPOSE : M-10 (docs/MODERN.md): amounts that the game adds each frame,
//           made independent of the frame rate. Some code of the client
//           shell adds a fixed amount each frame (the head tilt when the
//           player strafes, the look up and look down keys, the pushes of
//           explosions, ...). At 240 frames a second these went 8 times
//           as fast as at 30. Here such an amount is scaled by the frame
//           time against a frame of the reference rate.
//
//           The reference rate is 30 frames a second: the engine's
//           ServerFPS default and the rate that the game's per-frame
//           amounts agree with (0.075 radians a frame for the look keys is
//           2.25 radians a second at 30, near FastTurnRate's 2.3).
//
//           Modern build only (SHOGOSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#ifndef __M10_FRAMETIME_H__
#define __M10_FRAMETIME_H__

#include <math.h>

#define M10_REFERENCE_FPS	30.0f

// The number of reference frames in fFrameTime (seconds). The frame time
// is limited to 0.1 s (as CMoveMgr limits it), so that a long frame (a
// load) does not give a very large step.
inline float M10_Frames(float fFrameTime)
{
	if (fFrameTime < 0.0f)
		fFrameTime = 0.0f;
	else if (fFrameTime > 0.1f)
		fFrameTime = 0.1f;

	return fFrameTime * M10_REFERENCE_FPS;
}

// fAmount, an amount for each reference frame, for a frame of fFrameTime.
inline float M10_PerFrame(float fAmount, float fFrameTime)
{
	return fAmount * M10_Frames(fFrameTime);
}

#endif // __M10_FRAMETIME_H__
