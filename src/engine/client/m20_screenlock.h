// m20_screenlock.h: the 2D functions lock only the part of the screen
// that they draw to (docs/MODERN.md, M-20). LITHTECH_MODERN only.
//
// Retail: a 2D function that draws to the screen (FillRect,
// DrawSurfaceSolidColor and the other DrawSurfaceToSurface forms that
// the renderer does not blit, the text, the warps) locks ALL of the
// screen each time. A lock of the screen copies the back buffer from the
// card to the CPU, and the program waits for the card to finish the
// frame. The 32-bit screen of d3d.ren (M-7) also changes each pixel of
// the locked area to 5-6-5 and back. Thus each call cost a time that
// grows with the size of the screen. A list of 8 weapons drew 16 times
// each frame.
//
// m20_LockScreenArea locks only the rectangle, and gives a pointer to
// where the screen's pixel (0, 0) would be, with the pitch of the locked
// data: the callers address the pixels with screen coordinates, as
// before. Each renderer gives the rectangle's first pixel and a pitch
// (DirectDraw's Lock of a rectangle, or the 5-6-5 copy of d3d.ren), thus
// the result is correct for all of them.
//
// Include after render.h and clientsurface.h.

#ifndef __M20_SCREENLOCK_H__
#define __M20_SCREENLOCK_H__

#ifdef LITHTECH_MODERN

// The screen's rectangle (left, top, right, bottom: screen coordinates,
// right and bottom not included). An empty rectangle locks all of the
// screen, as retail. Returns DNULL if the lock fails.
inline D_WORD* m20_LockScreenArea(int left, int top, int right, int bottom, DDWORD *pPitch)
{
	void *pData;
	long pitch;

	if (!g_pCisRender)
		return DNULL;

	if (left < 0)
		left = 0;
	if (top < 0)
		top = 0;
	if (right > (int)g_ScreenSurface.m_Width)
		right = (int)g_ScreenSurface.m_Width;
	if (bottom > (int)g_ScreenSurface.m_Height)
		bottom = (int)g_ScreenSurface.m_Height;

	if (right <= left || bottom <= top)
	{
		left = top = 0;
		right = (int)g_ScreenSurface.m_Width;
		bottom = (int)g_ScreenSurface.m_Height;
	}

	if (!g_pCisRender->LockScreen(left, top, right, bottom, &pData, &pitch))
		return DNULL;

	*pPitch = (DDWORD)pitch >> 1;
	return (D_WORD*)pData - ((long)top * (long)*pPitch + left);
}

#endif  // LITHTECH_MODERN

#endif  // __M20_SCREENLOCK_H__
