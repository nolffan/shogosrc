// d3d_modern.h -- the modern build's display code of d3d.ren
// (d3d_modern.cpp; docs/MODERN.md, M-5 .. M-8).
//
// Only the modern build (LITHTECH_MODERN) compiles d3d_modern.cpp and
// reads this header. The retail functions call into it from blocks under
// LITHTECH_MODERN; the legacy build is not changed.

#ifndef __D3D_MODERN_H__
#define __D3D_MODERN_H__

#ifdef LITHTECH_MODERN

	// TRUE when the screen (the back buffer) has 32 bits for each pixel.
	// Then the engine still sees a 5-6-5 screen (GetScreenFormat gives 0):
	// its 2D surfaces are 5-6-5, and this code changes their pixels into
	// the format of the screen where they go to the screen.
	extern DWORD	g_bScreen32;

	// The kind of window (the "WindowMode" console variable, read in
	// d3d_Init): 0 full screen, 1 a window with a frame, 2 a borderless
	// window that covers the desktop. Full screen when "windowed" is not 1.
	extern DWORD	g_ModernWindowMode;

	// The mode list (GetSupportedModes).
	HRESULT WINAPI	d3dm_EnumModesCallback(LPDDSURFACEDESC2 pDesc, LPVOID pUser);
	void			d3dm_EndDeviceModes();

	// d3d_Init and d3d_InitDevice.
	DWORD			d3dm_GetBitDepth(RenderStructInit *pInit);
	void			d3dm_PlaceWindow(RenderStructInit *pInit);
	BOOL			d3dm_InitScreen();
	void			d3dm_Term();
	void			d3dm_ZFormat(LPDDPIXELFORMAT pFormat);

	// The 2D surfaces and the screen (d3d_surface.cpp).
	void			d3dm_SurfaceDesc(DDSURFACEDESC2 *pDesc);
	void			d3dm_FreeSurface(struct D3DSurface *pSurface);
	int				d3dm_LockScreen(int left, int top, int right, int bottom, void **pData, long *pPitch);
	void			d3dm_UnlockScreen();
	void			d3dm_BlitNormal(struct BlitRequest *pRequest);
	void			d3dm_MakeScreenShot(char *pFilename);
	void			d3dm_Present();
	DWORD			d3dm_FlipFlags();

	// The "LPDIRECTDRAW" and "BACKBUFFER" hooks (the movies).
	void*			d3dm_GetHook(char *pName);

	// The texture filters: bilinear, trilinear and anisotropic.
	void			d3dm_SetFilters(BOOL bForce);

	// The frame-time log (M-20): with LITHTECH_PERFLOG set, timed
	// functions in the RenderStruct (RenderDLLSetup).
	void			d3dm_SetupPerf(RenderStruct *pStruct);

#endif  // LITHTECH_MODERN

#endif  // __D3D_MODERN_H__
