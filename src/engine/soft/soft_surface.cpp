// soft_surface.cpp -- 2D surfaces and the screen.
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
// Functions (retail address, size, name):
//   0x10004eb0   336  soft_CreateSurface (0xa8)
//   0x10005000    64  soft_DeleteSurface (0xac)
//   0x10005040    48  soft_GetSurfaceInfo (0xb0)
//   0x10005070    96  soft_LockSurface (0xb4)
//   0x100050d0    48  soft_UnlockSurface (0xb8)
//   0x10005100   208  soft_LockScreen (0xc4)
//   0x100051d0    64  soft_UnlockScreen (0xc8)
//   0x10005210   288  soft_BlitNormal (register entry 0x10005214)
//   0x10005330    80  soft_BlitToScreen (0xcc)
//   0x10005380   992  soft_MakeScreenShot (0xd0)
//   0x10005760    16  soft_GetScreenFormat (0xa4)
//   0x10005770   464  soft_SwapBuffers (0x9c)
//   0x10005940   160  the dynamic initializer (g_SurfaceFormat1, g_SurfaceFormat2)
//
// This file needs /Qip (the register entry 0x10005214).


// Includes...

#include <stdio.h>
#include <string.h>
#include "common_stuff.h"


// Defines...

// A 2D surface (CreateSurface).
struct SoftSurface
{
	LPDIRECTDRAWSURFACE4	m_pSurface;			// 0x00 (system memory)
	DDSURFACEDESC2			m_Desc;				// 0x04
	DWORD					m_TransparentColor;	// 0x80 (the color key that is set)
	void					*m_pOptimized;		// 0x84 (d3d.ren: the optimized copy)
};

// The argument of BlitToScreen (RenderStruct 0xcc).
#define BLIT_TRANSPARENT	1

struct BlitRequest
{
	SoftSurface				*m_pSurface;		// 0x00
	DWORD					m_BlitOptions;		// 0x04 (BLIT_ flags)
	DWORD					m_TransparentColor;	// 0x08
	RECT					*m_pSrcRect;		// 0x0c
	RECT					*m_pDestRect;		// 0x10
};

// A pixel format description (0x34 bytes; the name is ours). Only the
// initializer of this file uses the two objects.
//
// NEAR (the initializer 0x10005940): the same stores, but two stores
// (a WORD and a DWORD of g_SurfaceFormat2) are in a different order.
// Tried: the order of the stores in the constructor (natural and
// reversed).
class SurfaceFormat
{
public:

			SurfaceFormat(DWORD type)
			{
				m_Type = type;
				m_Data18[2] = m_Data18[1] = m_Data18[0] = 0;
				m_Data24 = 0;
				m_Data28[1] = m_Data28[2] = m_Data28[0] = 0;
				m_Data14 = m_Data10 = 0;
				m_Data0C = 0;
				m_Data08 = m_Data04 = 0;
			}

	DWORD	m_Type;			// 0x00
	DWORD	m_Data04;		// 0x04
	DWORD	m_Data08;		// 0x08
	WORD	m_Data0C;		// 0x0c
	DWORD	m_Data10;		// 0x10
	DWORD	m_Data14;		// 0x14
	DWORD	m_Data18[3];	// 0x18
	DWORD	m_Data24;		// 0x24
	DWORD	m_Data28[3];	// 0x28
};


// Defined in other files (to headers at integration)

void		soft_FreeOptimizedSurface(SoftSurface *pSurface);	// 0x10027c00 (worldtree.cpp; ICF, empty)
void		soft_BlitOptimized(BlitRequest *pRequest);			// 0x10023ea0 (soft_display.cpp) (?)
extern BOOL	g_bInOptimized2D;									// 0x10040038 (soft_context.cpp, a common symbol)
extern BOOL	g_bIn3D;											// 0x1004003c (soft_context.cpp, a common symbol)


// Globals...
//
// .bss 0x1003bb70 .. 0x1003bbf7, from the high address to the low
// address (icl puts .bss in the reverse order of definition).

SurfaceFormat	g_SurfaceFormat1(1);					// 0x1003bbc4
SurfaceFormat	g_SurfaceFormat2(2);					// 0x1003bb90
SurfaceFormat	*g_SurfaceFormats[2] = {&g_SurfaceFormat1, &g_SurfaceFormat2};	// 0x100378f0 (.data)
long			g_bScreenLocked = 0;					// 0x1003bb70
RECT			g_ScreenLockRect;						// 0x1003bb74


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_CreateSurface   [0x10004eb0] (RenderStruct 0xa8)
//
//	PURPOSE:	Makes a 2D surface in system memory.
// ----------------------------------------------------------------------- //

void* soft_CreateSurface(int width, int height)
{
	DDSURFACEDESC2 desc;
	LPDIRECTDRAWSURFACE4 pDDSurface;
	SoftSurface *pSurface;
	DDCOLORKEY colorKey;

	if(!g_pDirectDraw)
		return(NULL);

	if(!width || !height)
		return(NULL);

	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.dwWidth = width;
	desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
	desc.dwHeight = height;
	desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;

	if(g_pDirectDraw->CreateSurface(&desc, &pDDSurface, NULL) != DD_OK)
		return(NULL);

	pSurface = (SoftSurface*)dalloc_z(sizeof(SoftSurface));
	if(!pSurface)
	{
		pDDSurface->Release();
		return(NULL);
	}

	pSurface->m_pSurface = pDDSurface;

	colorKey.dwColorSpaceHighValue = colorKey.dwColorSpaceLowValue = 0;
	pDDSurface->SetColorKey(DDCKEY_SRCBLT, &colorKey);
	pSurface->m_TransparentColor = 0;

	memset(&pSurface->m_Desc, 0, sizeof(pSurface->m_Desc));
	pSurface->m_Desc.dwSize = sizeof(pSurface->m_Desc);
	pDDSurface->GetSurfaceDesc(&pSurface->m_Desc);

	return(pSurface);
}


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
//	ROUTINE:	soft_LockScreen   [0x10005100] (RenderStruct 0xc4)
// ----------------------------------------------------------------------- //

int soft_LockScreen(int left, int top, int right, int bottom, void **pData, long *pPitch)
{
	DDSURFACEDESC2 desc;

	if(!g_pBackBuffer || g_bScreenLocked)
		return(FALSE);

	g_ScreenLockRect.left = left;
	g_ScreenLockRect.top = top;
	g_ScreenLockRect.right = right;
	g_ScreenLockRect.bottom = bottom;

	desc.dwSize = sizeof(desc);
	if(g_pBackBuffer->Lock(&g_ScreenLockRect, &desc, DDLOCK_WAIT, NULL) == DD_OK)
	{
		if(pData)
			*pData = desc.lpSurface;

		if(pPitch)
			*pPitch = desc.lPitch;

		g_bScreenLocked = 1;
		return(TRUE);
	}
	else
	{
		return(FALSE);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_UnlockScreen   [0x100051d0] (RenderStruct 0xc8)
// ----------------------------------------------------------------------- //

void soft_UnlockScreen()
{
	if(!g_pBackBuffer || !g_bScreenLocked)
		return;

	g_pBackBuffer->Unlock(&g_ScreenLockRect);
	g_bScreenLocked = 0;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_BlitNormal   [0x10005210]
//
//	PURPOSE:	Blits a surface to the back buffer with DirectDraw.
// ----------------------------------------------------------------------- //

void soft_BlitNormal(BlitRequest *pRequest)
{
	SoftSurface *pSurface;
	RECT srcRect, destRect, *pRect;
	DDBLTFX fx;
	DWORD flags;

	pSurface = pRequest->m_pSurface;

	if(g_bIn3D)
	{
		AddDebugMessage(20, "Warning: drawing a nonoptimized surface while in 3D mode.");
	}

	pRect = pRequest->m_pSrcRect;
	srcRect.left = pRect->left;
	srcRect.top = pRect->top;
	srcRect.right = pRect->right;
	srcRect.bottom = pRect->bottom;
	pRect = pRequest->m_pDestRect;
	destRect.left = pRect->left;
	destRect.top = pRect->top;
	destRect.right = pRect->right;
	destRect.bottom = pRect->bottom;
	fx.dwSize = sizeof(fx);

	flags = 0;
	if(pRequest->m_BlitOptions & BLIT_TRANSPARENT)
	{
		if(pSurface->m_TransparentColor != pRequest->m_TransparentColor)
		{
			DDCOLORKEY colorKey;

			colorKey.dwColorSpaceLowValue = pRequest->m_TransparentColor;
			colorKey.dwColorSpaceHighValue = pRequest->m_TransparentColor;
			pSurface->m_pSurface->SetColorKey(DDCKEY_SRCBLT, &colorKey);
			pSurface->m_TransparentColor = pRequest->m_TransparentColor;
		}

		flags = DDBLT_KEYSRC;
	}

	g_pBackBuffer->Blt(&destRect, pSurface->m_pSurface, &srcRect, flags, &fx);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_BlitToScreen   [0x10005330] (RenderStruct 0xcc)
// ----------------------------------------------------------------------- //

void soft_BlitToScreen(void *pParams)
{
	BlitRequest *pRequest = (BlitRequest*)pParams;

	if(!g_pBackBuffer || !pRequest || !pRequest->m_pSurface)
		return;

	if(pRequest->m_pSurface->m_pOptimized && g_bInOptimized2D && g_bIn3D)
		soft_BlitOptimized(pRequest);
	else
		soft_BlitNormal(pRequest);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_MakeScreenShot   [0x10005380] (RenderStruct 0xd0)
//
//	PURPOSE:	Writes the back buffer to a 24-bit BMP file.
//
// NEAR: the same instructions. Only the stack places of r, g and b
// differ: retail has r, g, b at esp+0xc8, 0xcc, 0xd0; ours has b, g, r
// there. Tried: the two orders of the declaration and of the stores.
// ----------------------------------------------------------------------- //

void soft_MakeScreenShot(char *pFilename)
{
	DDSURFACEDESC2 desc;
	DWORD width, height, x, y, imageSize;
	FILE *fp;
	BITMAPFILEHEADER fileHeader;
	BITMAPINFOHEADER infoHeader;
	long pitch;
	WORD *pBits, *pLine;
	int color;
	unsigned char r, g, b;

	if(!g_pBackBuffer)
		return;

	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	g_pBackBuffer->GetSurfaceDesc(&desc);

	width = desc.dwWidth;
	height = desc.dwHeight;
	imageSize = width * height;

	fp = fopen(pFilename, "wb");
	if(!fp)
		return;

	memset(&fileHeader, 0, sizeof(fileHeader));
	memset(&infoHeader, 0, sizeof(infoHeader));

	fileHeader.bfType = 0x4d42;
	fileHeader.bfSize = imageSize*3 + sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
	fileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);

	infoHeader.biSize = sizeof(BITMAPINFOHEADER);
	infoHeader.biWidth = width;
	infoHeader.biHeight = height;
	infoHeader.biPlanes = 1;
	infoHeader.biBitCount = 24;
	infoHeader.biCompression = BI_RGB;

	fwrite(&fileHeader, sizeof(fileHeader), 1, fp);
	fwrite(&infoHeader, sizeof(infoHeader), 1, fp);

	desc.dwSize = sizeof(desc);
	if(g_pBackBuffer->Lock(NULL, &desc, DDLOCK_WAIT, NULL) != DD_OK)
	{
		fclose(fp);
		return;
	}

	pitch = desc.lPitch >> 1;
	pBits = (WORD*)desc.lpSurface;

	// The BMP lines go from the bottom to the top.
	y = height;
	while(y > 0)
	{
		--y;
		pLine = &pBits[y * pitch];

		if(!g_ScreenFormat)
		{
			// 565
			for(x=0; x < width; x++)
			{
				color = *pLine;
				r = (unsigned char)((color >> 11) << 3);
				g = (unsigned char)(((color >> 5) & 0x3F) << 2);
				b = (unsigned char)((color & 0x1F) << 3);
				++pLine;

				fwrite(&b, 1, 1, fp);
				fwrite(&g, 1, 1, fp);
				fwrite(&r, 1, 1, fp);
			}
		}
		else
		{
			// 555
			for(x=0; x < width; x++)
			{
				color = *pLine;
				r = (unsigned char)((color >> 10) << 3);
				g = (unsigned char)(((color >> 5) & 0x1F) << 3);
				b = (unsigned char)((color & 0x1F) << 3);
				++pLine;

				fwrite(&b, 1, 1, fp);
				fwrite(&g, 1, 1, fp);
				fwrite(&r, 1, 1, fp);
			}
		}
	}

	g_pBackBuffer->Unlock(NULL);
	fclose(fp);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetScreenFormat   [0x10005760] (RenderStruct 0xa4)
// ----------------------------------------------------------------------- //

DWORD soft_GetScreenFormat()
{
	return(g_ScreenFormat);
}



// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SwapBuffers   [0x10005770] (RenderStruct 0x9c)
//
//	PURPOSE:	Shows the frame. Full screen: a flip. Windowed: a blit to
//				the client area of the window.
//
// ----------------------------------------------------------------------- //

void soft_SwapBuffers()
{
	RECT rect, srcRect, destRect;
	POINT pt;
	DDBLTFX fx;

	if(!g_pFrontBuffer)
		return;

	if(!g_pWindowPrimary)
	{
		g_pFrontBuffer->Flip(NULL, DDFLIP_WAIT);
		return;
	}

	if(g_bWindowed)
	{
		GetClientRect(g_hWnd, &rect);
		pt.x = rect.left;
		pt.y = rect.top;
		ClientToScreen(g_hWnd, &pt);
	}
	else
	{
		GetWindowRect(GetDesktopWindow(), &rect);
		pt.x = rect.left;
		pt.y = rect.top;
	}

	srcRect.top = srcRect.left = 0;
	srcRect.right = g_ScreenWidth;
	srcRect.bottom = g_ScreenHeight;

	if(g_ScreenScaleX != 1 || g_ScreenScaleY != 1)
	{
		destRect.left = pt.x;
		destRect.top = pt.y;
		destRect.right = pt.x + g_ScreenWidth*g_ScreenScaleX;
		destRect.bottom = pt.y + g_ScreenHeight*g_ScreenScaleY;

		memset(&fx, 0, sizeof(fx));
		fx.dwSize = sizeof(fx);
		g_pWindowPrimary->Blt(&destRect, g_pFrontBuffer, &srcRect, DDBLT_WAIT, &fx);
	}
	else
	{
		g_pWindowPrimary->BltFast(pt.x, pt.y, g_pFrontBuffer, &srcRect, DDBLTFAST_WAIT);
	}
}
