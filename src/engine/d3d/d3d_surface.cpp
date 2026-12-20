// d3d_surface.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10016330 .. 0x10016be0: 12 functions, 2224 bytes.
//
// Surfaces and the screen: CreateSurface, DeleteSurface, GetSurfaceInfo,
// Lock/UnlockSurface, LockScreen, UnlockScreen, the non-optimized blit
// warning (0x10016610), BlitToScreen, MakeScreenShot ("wb"),
// GetScreenFormat and SwapBuffers.
//
// Evidence: Register entry 0x10016614 is called from 0x10016710. The
// strings after 0x10016760 come before the new pool at 0x10016be0.
//
// Related source: PH d3d_surface.cpp
//
// Functions (retail address, size, probable name):
//   0x10016330   304  d3d_CreateSurface (0xa8)
//   0x10016460    48  d3d_DeleteSurface (0xac)
//   0x10016490    48  d3d_GetSurfaceInfo (0xb0)
//   0x100164c0    80  d3d_LockSurface (0xb4)
//   0x10016510    32  d3d_UnlockSurface (0xb8)
//   0x10016530   160  d3d_LockScreen (0xc4)
//   0x100165d0    64  d3d_UnlockScreen (0xc8)
//   0x10016610   256  ?
//   0x10016710    80  d3d_BlitToScreen (0xcc)
//   0x10016760   736  d3d_MakeScreenShot (0xd0)
//   0x10016a40    16  d3d_GetScreenFormat (0xa4) (?)
//   0x10016a50   400  d3d_SwapBuffers (0x9c)

// Includes...

#include <windows.h>


// STUBS for the link test only. Remove each one when its function is
// written. They are not retail code.

void d3d_SwapBuffers() {}									// 0x10016a50
DWORD d3d_GetScreenFormat() {return(0);}					// 0x10016a40
void* d3d_CreateSurface(int width, int height) {return(0);}		// 0x10016330
void d3d_DeleteSurface(void *pSurface) {}					// 0x10016460
void d3d_GetSurfaceInfo(void *pSurface, DWORD *pWidth, DWORD *pHeight, int *pPitch) {}	// 0x10016490
void* d3d_LockSurface(void *pSurface) {return(0);}				// 0x100164c0
void d3d_UnlockSurface(void *pSurface) {}					// 0x10016510
int d3d_LockScreen(int left, int top, int right, int bottom, void **pData, long *pPitch) {return(0);}	// 0x10016530
void d3d_UnlockScreen() {}									// 0x100165d0
void d3d_BlitToScreen(void *pParams) {}						// 0x10016710
void d3d_MakeScreenShot(char *pFilename) {}					// 0x10016760
