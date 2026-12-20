// soft_surface.cpp -- PARTLY WRITTEN (the small RenderStruct functions).
//
// soft.ren 0x10004eb0 .. 0x100059e0: 13 functions, 2864 bytes.
//
// CreateSurface, DeleteSurface, GetSurfaceInfo, Lock/UnlockSurface,
// LockScreen, UnlockScreen, the non-optimized blit, BlitToScreen,
// MakeScreenShot ("wb"), GetScreenFormat, SwapBuffers and a dynamic
// initializer (it sets 26 globals at .bss 0x1003bb90 .. 0x1003bbf7).
//
// Evidence: RenderStruct slots 0x9c, 0xa4 .. 0xb8, 0xc4 .. 0xd0. Register
// entry 0x10005214 is called from 0x10005330. The strings "Warning:
// drawing a nonoptimized surface ..." (0x100638a0) and "wb" (0x100638e0).
// The second .CRT$XCU entry (0x10037020) is 0x10005940. The order is that
// of d3d.ren d3d_surface.cpp.
//
// Related source: d3d.ren d3d_surface.cpp; PH d3d_surface.cpp
//
// Functions (retail address, size, probable name; "*" = written):
//   0x10004eb0   336  CreateSurface (0xa8)
// * 0x10005000    64  DeleteSurface (0xac)
// * 0x10005040    48  GetSurfaceInfo (0xb0)
// * 0x10005070    96  LockSurface (0xb4)
// * 0x100050d0    48  UnlockSurface (0xb8)
//   0x10005100   208  LockScreen (0xc4)
//   0x100051d0    64  UnlockScreen (0xc8)
//   0x10005210   288  BlitNormal (register entry 0x10005214)
//   0x10005330    80  BlitToScreen (0xcc)
//   0x10005380   992  MakeScreenShot (0xd0)
// * 0x10005760    16  GetScreenFormat (0xa4)
//   0x10005770   464  SwapBuffers (0x9c)
//   0x10005940   160  dynamic initializer


// Includes...

#include "common_stuff.h"



// Defines...

// A 2D surface (CreateSurface).
struct SoftSurface
{
	LPDIRECTDRAWSURFACE4	m_pSurface;			// 0x00
	DDSURFACEDESC2			m_Desc;				// 0x04
};


// Defined in other files (to headers at integration)

void		soft_FreeOptimizedSurface(struct SoftSurface *pSurface);	// 0x10027c00 (worldtree.cpp; ICF, empty)


// Globals...

DWORD		g_ScreenFormat;								// 0x1003bb58 (?)


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DeleteSurface   [0x10005000] (RenderStruct 0xac)
//
// The call goes to the empty function 0x10027c00. It is probably the
// release of an optimized copy (as d3d_FreeOptimizedSurface in d3d.ren):
// soft.ren does not optimize surfaces. The linker folds it.
// ----------------------------------------------------------------------- //

void soft_DeleteSurface(void *hSurface)
{
	SoftSurface *pSurface = (SoftSurface*)hSurface;

	if(!pSurface)
		return;

	soft_FreeOptimizedSurface(pSurface);
	pSurface->m_pSurface->Release();
	dfree(pSurface);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetSurfaceInfo   [0x10005040] (RenderStruct 0xb0)
// ----------------------------------------------------------------------- //

void soft_GetSurfaceInfo(void *hSurface, DWORD *pWidth, DWORD *pHeight, int *pPitch)
{
	SoftSurface *pSurface = (SoftSurface*)hSurface;

	if(pSurface)
	{
		if(pWidth)
			*pWidth = pSurface->m_Desc.dwWidth;

		if(pHeight)
			*pHeight = pSurface->m_Desc.dwHeight;

		if(pPitch)
			*pPitch = pSurface->m_Desc.lPitch;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_LockSurface   [0x10005070] (RenderStruct 0xb4)
// ----------------------------------------------------------------------- //

void* soft_LockSurface(void *hSurface)
{
	SoftSurface *pSurface = (SoftSurface*)hSurface;
	DDSURFACEDESC2 desc;

	if(!pSurface)
		return(NULL);

	desc.dwSize = sizeof(desc);
	if(pSurface->m_pSurface->Lock(NULL, &desc, 0, NULL) == DD_OK)
		return(desc.lpSurface);
	else
		return(NULL);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_UnlockSurface   [0x100050d0] (RenderStruct 0xb8)
// ----------------------------------------------------------------------- //

void soft_UnlockSurface(void *hSurface)
{
	SoftSurface *pSurface = (SoftSurface*)hSurface;

	if(!pSurface)
		return;

	pSurface->m_pSurface->Unlock(NULL);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetScreenFormat   [0x10005760] (RenderStruct 0xa4)
// ----------------------------------------------------------------------- //

DWORD soft_GetScreenFormat()
{
	return(g_ScreenFormat);
}



// Link stubs (not retail code): RenderDLLSetup needs these functions.
// Remove each stub when its function is written.

void* soft_CreateSurface(int width, int height) {return(0);}
int soft_LockScreen(int left, int top, int right, int bottom, void **pData, long *pPitch) {return(0);}
void soft_UnlockScreen() {}
void soft_BlitToScreen(void *pParams) {}
void soft_MakeScreenShot(char *pFilename) {}
void soft_SwapBuffers() {}
