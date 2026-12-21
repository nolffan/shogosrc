// ----------------------------------------------------------------------- //
//
// MODULE  : m9_widescreen.h
//
// PURPOSE : The modern build's widescreen code of the client shell
//           (docs/MODERN.md):
//
//           M-9   Hor+ on a wide screen. The engine makes the view wider
//                 ("HorPlus", src/engine/client/m9_horplus.h). Shogo gives
//                 a camera y = x * height / width of its rectangle, so the
//                 game sets mode 2. The player's mode change gives a 4:3
//                 pair from the server; the client now makes y from the
//                 rectangle as everywhere else (RETAIL BUG). The splash
//                 screen keeps its shape.
//           M-11  "FieldOfView": the horizontal field of view of the player
//                 at 4:3, 75 to 120 degrees (90 is retail). A mode with a
//                 wider view (108 degrees) gets wider by the same zoom
//                 factor: tan(x'/2) = tan(x/2) * tan(FieldOfView/2).
//           M-12  "RestrictCinematicsTo4x3": while a cinematic camera is
//                 active on a screen wider than 4:3, black bars fill the
//                 screen beside the centred 4:3 area.
//
//           Modern build only (SHOGOSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#ifndef __M9_WIDESCREEN_H__
#define __M9_WIDESCREEN_H__

#include <math.h>
#include <stdio.h>

// The value of a console variable, or fDefault if there is none.
inline float M9_GetConsoleFloat(CClientDE* pClientDE, char* pName, float fDefault)
{
	HCONSOLEVAR hVar = pClientDE->GetConsoleVar(pName);
	if (!hVar) return fDefault;

	return pClientDE->GetVarValueFloat(hVar);
}

// After the renderer starts: the engine's Hor+ for Shogo's cameras.
inline void M9_Init(CClientDE* pClientDE)
{
	pClientDE->RunConsoleString("HorPlus 2");
}

// The "FieldOfView" setting in degrees, held to 75 .. 120.
inline float M11_GetFieldOfView(CClientDE* pClientDE)
{
	float fFov = M9_GetConsoleFloat(pClientDE, "FieldOfView", 90.0f);
	if (fFov < 75.0f) fFov = 75.0f;
	if (fFov > 120.0f) fFov = 120.0f;
	return fFov;
}

// The player's horizontal field of view (radians) for the game's x.
inline float M11_PlayerFovX(CClientDE* pClientDE, float fFovX)
{
	float fFov = M11_GetFieldOfView(pClientDE);
	if (fFov == 90.0f || fFovX <= 0.0f || fFovX >= 3.1f) return fFovX;

	float fScale = (float)tan(fFov * (MATH_PI / 180.0f) * 0.5f);
	return 2.0f * (float)atan(tan(fFovX * 0.5f) * fScale);
}

// y for x and the camera's rectangle, as the game makes it.
inline float M9_FovY(CClientDE* pClientDE, HLOCALOBJ hCamera, float fFovX)
{
	DBOOL bFullScreen;
	int nLeft = 0, nTop = 0, nRight = 640, nBottom = 480;

	pClientDE->GetCameraRect(hCamera, &bFullScreen, &nLeft, &nTop, &nRight, &nBottom);
	if (bFullScreen)
	{
		DDWORD dwWidth = 640, dwHeight = 480;
		pClientDE->GetSurfaceDims(pClientDE->GetScreenSurface(), &dwWidth, &dwHeight);
		nLeft = nTop = 0;
		nRight = (int)dwWidth;
		nBottom = (int)dwHeight;
	}

	if (nRight <= nLeft || nBottom <= nTop) return fFovX * 0.75f;

	return (fFovX * (float)(nBottom - nTop)) / (float)(nRight - nLeft);
}

// M-12: after the scene of a cinematic camera, black bars beside the 4:3
// area of a wide screen.
inline void M12_DrawCinematicBars(CClientDE* pClientDE)
{
	if (M9_GetConsoleFloat(pClientDE, "RestrictCinematicsTo4x3", 0.0f) == 0.0f) return;

	HSURFACE hScreen = pClientDE->GetScreenSurface();
	DDWORD dwWidth = 0, dwHeight = 0;
	pClientDE->GetSurfaceDims(hScreen, &dwWidth, &dwHeight);

	int nWidth43 = (int)((dwHeight * 4) / 3);
	if (nWidth43 >= (int)dwWidth) return;

	int nBar = ((int)dwWidth - nWidth43) / 2;
	HDECOLOR hBlack = pClientDE->SetupColor1(0.0f, 0.0f, 0.0f, DFALSE);

	DRect rcBar;
	rcBar.top = 0;
	rcBar.bottom = (int)dwHeight;
	rcBar.left = 0;
	rcBar.right = nBar;
	pClientDE->FillRect(hScreen, &rcBar, hBlack);

	rcBar.left = (int)dwWidth - nBar;
	rcBar.right = (int)dwWidth;
	pClientDE->FillRect(hScreen, &rcBar, hBlack);
}

// M-9: the splash screen in the largest rectangle of its shape in the
// middle of the screen (retail stretches it to the screen).
inline void M9_FitRect(DRect* pDest, DDWORD dwSrcWidth, DDWORD dwSrcHeight)
{
	int nDestW = pDest->right - pDest->left;
	int nDestH = pDest->bottom - pDest->top;
	if (!dwSrcWidth || !dwSrcHeight || nDestW <= 0 || nDestH <= 0) return;

	int nFitW, nFitH;
	if (nDestW * (int)dwSrcHeight > nDestH * (int)dwSrcWidth)
	{
		nFitH = nDestH;
		nFitW = (nDestH * (int)dwSrcWidth) / (int)dwSrcHeight;
	}
	else
	{
		nFitW = nDestW;
		nFitH = (nDestW * (int)dwSrcHeight) / (int)dwSrcWidth;
	}

	pDest->left += (nDestW - nFitW) / 2;
	pDest->top += (nDestH - nFitH) / 2;
	pDest->right = pDest->left + nFitW;
	pDest->bottom = pDest->top + nFitH;
}

#endif // __M9_WIDESCREEN_H__
