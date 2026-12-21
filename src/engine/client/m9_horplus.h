// m9_horplus.h -- the modern build's widescreen field of view, "Hor+"
// (docs/MODERN.md, M-9). Modern build only (LITHTECH_MODERN).
//
// Retail draws the field of view that the game gives a camera across the
// screen, whatever its shape. The console variable "HorPlus" tells the
// engine to make the view wider on a screen wider than 4:3, with the
// vertical view of a 4:3 screen of the same height:
//
//   0  retail (the default): the game's field of view as it is.
//   1  the game gives a 4:3 pair (x, y). x becomes
//      2 atan(tan(x/2) * F); y stays.
//   2  the game gives y from the shape of the camera rectangle, linearly
//      (Shogo: y = x * height / width). x as for 1, and y becomes y * F:
//      the y that the game gives on a 4:3 screen.
//
// F is the aspect ratio of the screen over 4:3 (1 on a 4:3 screen: no
// change). The engine changes the field of view where it gives a camera
// to the renderer (cm_Render) and where it changes a screen point into a
// direction (ci_Get3DCameraPt), so that the picture and what the game
// measures against it agree. The camera keeps the game's values:
// GetCameraFOV gives what the game set.
//
// Each project's game code sets the mode that fits it (Shogo: 2, in
// SHOGOSRC_MODERN code). Blood II keeps 0 until its game code sets one.

#ifndef __M9_HORPLUS_H__
#define __M9_HORPLUS_H__

#ifdef LITHTECH_MODERN

#include <math.h>

// The mode of "HorPlus" (0 if there is no such variable).
inline int m9_HorPlusMode()
{
	LTCommandVar *pVar;

	pVar = cc_FindConsoleVar(&g_ClientConsoleState, "horplus");
	if (!pVar)
		return 0;

	return (int)pVar->floatVal;
}

// Changes a camera's field of view (radians) for a screen of the given
// size.
inline void m9_HorPlus(float *pFovX, float *pFovY, DDWORD screenWidth, DDWORD screenHeight)
{
	float factor;
	int mode;

	if (screenWidth == 0 || screenHeight == 0)
		return;

	mode = m9_HorPlusMode();
	if (mode != 1 && mode != 2)
		return;

	factor = ((float)screenWidth * 3.0f) / ((float)screenHeight * 4.0f);
	if (factor > 0.999f && factor < 1.001f)
		return;

	if (*pFovX > 0.0f && *pFovX < 3.1f)
		*pFovX = 2.0f * (float)atan(tan(*pFovX * 0.5f) * factor);

	if (mode == 2)
		*pFovY = *pFovY * factor;
}

#endif  // LITHTECH_MODERN

#endif  // __M9_HORPLUS_H__
