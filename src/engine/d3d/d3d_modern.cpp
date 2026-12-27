// d3d_modern.cpp -- the modern build's display code of d3d.ren.
//
// docs/MODERN.md: M-5 (the modes: modern resolutions, 32 bits), M-6 (a
// borderless window), M-7 (32-bit colour on a 5-6-5 engine) and M-8 (the
// texture filters). Only the modern build compiles this file
// (build/build.mk, XLIBS_d3d); the retail functions call it from blocks
// under LITHTECH_MODERN.
//
// The engine (Client.exe) works with 16-bit pixels: its 2D surfaces, its
// colors, the console text that it writes into the locked screen, and the
// movies all use the screen format that GetScreenFormat gives (5-5-5 or
// 5-6-5). Retail d3d.ren thus always sets a 16-bit display mode. Here the
// screen can have 32 bits for each pixel. The engine still sees a 5-6-5
// screen, and this file changes the pixels where they go to the screen:
//
//   - A 2D surface is 5-6-5 (in system memory, as in retail). A blit of it
//     to the screen goes through a copy in the screen's format, made
//     again only after the engine changes the surface (UnlockSurface).
//   - LockScreen gives a 5-6-5 copy of the rectangle; UnlockScreen writes
//     back only the pixels that the engine changed. Thus the 3D picture
//     under the console text keeps its 32-bit colors.
//   - The movies (de_smacker.cpp) get the DirectDraw object and the back
//     buffer through GetHook. Here they get stand-ins: the stand-in
//     DirectDraw object makes a 5-6-5 video surface, and the stand-in back
//     buffer changes it to 32 bits in its Blt and BltFast.
//   - Optimized surfaces are textures, as in retail: they do not depend
//     on the format of the screen.

#ifdef LITHTECH_MODERN

// Includes...

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "d3d_state.h"
#include "../inc/m20_perf.h"

M20_DEFINE();


// Defined in other files...

extern long	g_bScreenLocked;			// d3d_surface.cpp
extern RECT	g_ScreenLockRect;			// d3d_surface.cpp


// Globals...

DWORD	g_bScreen32 = 0;
DWORD	g_ModernWindowMode = 0;

// The shifts of the 8-bit channels of the 32-bit screen format.
static DWORD	g_RShift = 16, g_GShift = 8, g_BShift = 0;

// 5-6-5 to the screen's 32-bit format (256 KB, made by d3dm_InitScreen).
static DWORD	*g_p565To32 = NULL;

// The 5-6-5 copy of the locked screen rectangle, and the pixels as they
// were when it was locked.
static WORD		*g_pLockCopy = NULL;
static DWORD	g_LockCopySize = 0;
static BYTE		*g_pLockBits = NULL;
static long		g_LockPitch = 0;

// The 32-bit copy of a movie frame (the stand-in back buffer).
static LPDIRECTDRAWSURFACE4	g_pMovie32 = NULL;
static DWORD	g_Movie32Width = 0, g_Movie32Height = 0;

// The texture filter console variables (d3dm_SetFilters).
static HRENDERVAR	g_hAnisotropic = NULL;
static HRENDERVAR	g_hTrilinear = NULL;
static HRENDERVAR	g_hVSync = NULL;
static long		g_LastAniso = -1, g_LastTrilinear = -1, g_LastFilterBilinear = -1;


// ----------------------------------------------------------------------- //
// Pixels.
// ----------------------------------------------------------------------- //

static DWORD d3dm_Make32(DWORD r, DWORD g, DWORD b)
{
	return((r << g_RShift) | (g << g_GShift) | (b << g_BShift));
}

static WORD d3dm_32To565(DWORD color)
{
	DWORD r, g, b;

	r = (color >> g_RShift) & 0xFF;
	g = (color >> g_GShift) & 0xFF;
	b = (color >> g_BShift) & 0xFF;
	return((WORD)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)));
}

static DWORD d3dm_565To32(DWORD color)
{
	DWORD r, g, b;

	if(g_p565To32)
		return(g_p565To32[color & 0xFFFF]);

	r = (color >> 11) & 0x1F;
	g = (color >> 5) & 0x3F;
	b = color & 0x1F;
	return(d3dm_Make32((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)));
}

static DWORD d3dm_555To32(DWORD color)
{
	DWORD r, g, b;

	r = (color >> 10) & 0x1F;
	g = (color >> 5) & 0x1F;
	b = color & 0x1F;
	return(d3dm_Make32((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2)));
}

static DWORD d3dm_MaskShift(DWORD mask)
{
	DWORD shift;

	shift = 0;
	if(!mask)
		return(0);

	while(!(mask & 1))
	{
		mask >>= 1;
		++shift;
	}

	return(shift);
}

static void d3dm_Set565(DDPIXELFORMAT *pPF)
{
	memset(pPF, 0, sizeof(DDPIXELFORMAT));
	pPF->dwSize = sizeof(DDPIXELFORMAT);
	pPF->dwFlags = DDPF_RGB;
	pPF->dwRGBBitCount = 16;
	pPF->dwRBitMask = 0xF800;
	pPF->dwGBitMask = 0x07E0;
	pPF->dwBBitMask = 0x001F;
}


// ----------------------------------------------------------------------- //
// The mode list (M-5).
//
// Retail lists the 16-bit modes of each device. Here: every mode of at
// least 640x480 in 32 bits, of every shape (the 16:9, 16:10 and 21:9
// modes too), and a 16-bit mode only where its size has no 32-bit mode.
// The list is sorted by width, height and bit depth.
// ----------------------------------------------------------------------- //

static void d3dm_InsertMode(RMode *pMode)
{
	RMode **ppCur;

	ppCur = &g_pModeList;
	while(*ppCur)
	{
		RMode *pCur = *ppCur;

		if(pCur->m_Width > pMode->m_Width)
			break;

		if(pCur->m_Width == pMode->m_Width)
		{
			if(pCur->m_Height > pMode->m_Height)
				break;

			if(pCur->m_Height == pMode->m_Height && pCur->m_BitDepth > pMode->m_BitDepth)
				break;
		}

		ppCur = &pCur->m_pNext;
	}

	pMode->m_pNext = *ppCur;
	*ppCur = pMode;
}

static BOOL d3dm_HasMode(DWORD width, DWORD height, DWORD bitDepth)
{
	RMode *pCur;

	for(pCur=g_pModeList; pCur; pCur=pCur->m_pNext)
	{
		if(pCur->m_Width == width && pCur->m_Height == height && pCur->m_BitDepth == bitDepth &&
			strcmp(pCur->m_InternalName, g_pEnumDevice->m_Name) == 0)
		{
			return(TRUE);
		}
	}

	return(FALSE);
}

static void d3dm_AddMode(DWORD width, DWORD height, DWORD bitDepth)
{
	RMode *pMode;

	if(d3dm_HasMode(width, height, bitDepth))
		return;

	pMode = (RMode*)malloc(sizeof(RMode));
	if(!pMode)
		return;

	memset(pMode, 0, sizeof(RMode));
	pMode->m_bHardware = TRUE;
	strncpy(pMode->m_InternalName, g_pEnumDevice->m_Name, sizeof(pMode->m_InternalName)-1);
	strncpy(pMode->m_Description, g_pEnumDevice->m_Desc, sizeof(pMode->m_Description)-1);
	pMode->m_Width = width;
	pMode->m_Height = height;
	pMode->m_BitDepth = bitDepth;
	d3dm_InsertMode(pMode);
}

HRESULT WINAPI d3dm_EnumModesCallback(LPDDSURFACEDESC2 pDesc, LPVOID pUser)
{
	DWORD bits;

	bits = pDesc->ddpfPixelFormat.dwRGBBitCount;
	if(bits != 16 && bits != 32)
		return(DDENUMRET_OK);

	// Retail lists 16-bit modes of all sizes. A 32-bit mode must be at
	// least 640x480 (the menus are 640x480).
	if(bits == 32 && (pDesc->dwWidth < 640 || pDesc->dwHeight < 480))
		return(DDENUMRET_OK);

	d3dm_AddMode(pDesc->dwWidth, pDesc->dwHeight, bits);
	return(DDENUMRET_OK);
}

// After the modes of g_pEnumDevice: remove each 16-bit mode whose size
// has a 32-bit mode.
void d3dm_EndDeviceModes()
{
	RMode **ppCur, *pCur;

	ppCur = &g_pModeList;
	while(*ppCur)
	{
		pCur = *ppCur;
		if(pCur->m_BitDepth == 16 && strcmp(pCur->m_InternalName, g_pEnumDevice->m_Name) == 0 &&
			d3dm_HasMode(pCur->m_Width, pCur->m_Height, 32))
		{
			*ppCur = pCur->m_pNext;
			free(pCur);
		}
		else
		{
			ppCur = &pCur->m_pNext;
		}
	}
}


// ----------------------------------------------------------------------- //
// The window and the screen (M-6, M-7).
// ----------------------------------------------------------------------- //

// The bit depth of the full-screen display mode: the mode's own (32 or
// 16). A mode with no bit depth gets 32.
DWORD d3dm_GetBitDepth(RenderStructInit *pInit)
{
	HRENDERVAR hVar;
	char *pStr;

	// The kind of window.
	g_ModernWindowMode = 0;
	if(g_bWindowed)
	{
		g_ModernWindowMode = 1;
		hVar = g_pStruct->GetParameter("WindowMode");
		pStr = hVar ? g_pStruct->GetParameterValueString(hVar) : NULL;
		if(pStr && atoi(pStr) == 2)
			g_ModernWindowMode = 2;
	}

	if(pInit->m_Mode.m_BitDepth == 16)
		return(16);

	return(32);
}

// Puts the main window where the kind of window needs it. Retail centers a
// window on the desktop with a wrong top (RETAIL_BUGS.md, "Direct3D: the
// window rectangle uses the desktop width for its top"), and makes a full
// screen window TOPMOST.
void d3dm_PlaceWindow(RenderStructInit *pInit)
{
	RECT desk, rect;
	DWORD style;
	long width, height;

	GetWindowRect(GetDesktopWindow(), &desk);
	width = (long)pInit->m_Mode.m_Width;
	height = (long)pInit->m_Mode.m_Height;

	if(g_ModernWindowMode == 0)
	{
		SetWindowLong(g_hWnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
		SetWindowPos(g_hWnd, HWND_TOPMOST, 0, 0, width, height, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
	}
	else if(g_ModernWindowMode == 2)
	{
		// A borderless window on all of the desktop. d3dm_Present scales
		// the picture to it.
		SetWindowLong(g_hWnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
		SetWindowPos(g_hWnd, HWND_TOP, desk.left, desk.top, desk.right - desk.left,
			desk.bottom - desk.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
	}
	else
	{
		style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE;
		rect.left = desk.left + ((desk.right - desk.left) - width) / 2;
		rect.top = desk.top + ((desk.bottom - desk.top) - height) / 2;
		rect.right = rect.left + width;
		rect.bottom = rect.top + height;
		SetWindowLong(g_hWnd, GWL_STYLE, style);
		AdjustWindowRect(&rect, style, FALSE);

		// Keep the title bar on the desktop.
		if(rect.top < desk.top)
		{
			rect.bottom += desk.top - rect.top;
			rect.top = desk.top;
		}

		if(rect.left < desk.left)
		{
			rect.right += desk.left - rect.left;
			rect.left = desk.left;
		}

		SetWindowPos(g_hWnd, HWND_NOTOPMOST, rect.left, rect.top, rect.right - rect.left,
			rect.bottom - rect.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);

		// M-28: AdjustWindowRect does not know the DPI of the monitor. If the
		// frame has a different size, make the inner part the size of the mode.
		if(GetClientRect(g_hWnd, &desk) && desk.right > 0 && desk.bottom > 0 &&
			(desk.right != width || desk.bottom != height))
		{
			SetWindowPos(g_hWnd, HWND_NOTOPMOST, 0, 0, rect.right - rect.left + width - desk.right,
				rect.bottom - rect.top + height - desk.bottom, SWP_NOMOVE | SWP_NOZORDER);
		}
	}
}

// After the surfaces are made: a 32-bit screen? Then the engine gets the
// 5-6-5 format, and this file changes the pixels.
BOOL d3dm_InitScreen()
{
	DDPIXELFORMAT pf;
	DWORD i, r, g, b;

	g_bScreen32 = FALSE;

	memset(&pf, 0, sizeof(pf));
	pf.dwSize = sizeof(pf);
	if(g_pFrontBuffer->GetPixelFormat(&pf) != DD_OK)
		return(FALSE);

	if(!(pf.dwFlags & DDPF_RGB) || pf.dwRGBBitCount != 32 ||
		CountBits(pf.dwRBitMask) != 8 || CountBits(pf.dwGBitMask) != 8 || CountBits(pf.dwBBitMask) != 8)
	{
		return(FALSE);
	}

	g_RShift = d3dm_MaskShift(pf.dwRBitMask);
	g_GShift = d3dm_MaskShift(pf.dwGBitMask);
	g_BShift = d3dm_MaskShift(pf.dwBBitMask);

	if(!g_p565To32)
		g_p565To32 = (DWORD*)malloc(65536 * sizeof(DWORD));

	if(g_p565To32)
	{
		for(i=0; i < 65536; i++)
		{
			r = (i >> 11) & 0x1F;
			g = (i >> 5) & 0x3F;
			b = i & 0x1F;
			g_p565To32[i] = d3dm_Make32((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
		}
	}

	g_ScreenFormat = 0;		// The engine works in 5-6-5.
	g_bScreen32 = TRUE;
	AddDebugMessage(0, "32-bit screen (the engine's 2D is 5-6-5)");
	return(TRUE);
}

void d3dm_Term()
{
	if(g_pMovie32)
	{
		g_pMovie32->Release();
		g_pMovie32 = NULL;
	}

	g_Movie32Width = g_Movie32Height = 0;
	g_bScreen32 = FALSE;
	g_hAnisotropic = g_hTrilinear = NULL;
	g_LastAniso = g_LastTrilinear = g_LastFilterBilinear = -1;
}

// The z-buffer format: retail takes the first that the device gives (often
// 16 bits). Here: the deepest one, and one without stencil bits if it can.
void d3dm_ZFormat(LPDDPIXELFORMAT pFormat)
{
	BOOL bBetter;

	if(!(pFormat->dwFlags & DDPF_ZBUFFER))
		return;

	if(g_bFindZFormat)
	{
		bBetter = TRUE;
	}
	else if(pFormat->dwZBufferBitDepth - pFormat->dwStencilBitDepth >
		g_ZFormat.dwZBufferBitDepth - g_ZFormat.dwStencilBitDepth)
	{
		bBetter = TRUE;
	}
	else
	{
		bBetter = (pFormat->dwZBufferBitDepth - pFormat->dwStencilBitDepth ==
			g_ZFormat.dwZBufferBitDepth - g_ZFormat.dwStencilBitDepth) &&
			pFormat->dwStencilBitDepth < g_ZFormat.dwStencilBitDepth;
	}

	if(bBetter)
	{
		memcpy(&g_ZFormat, pFormat, sizeof(DDPIXELFORMAT));
		g_bFindZFormat = FALSE;
	}
}


// ----------------------------------------------------------------------- //
// The 2D surfaces (M-7).
// ----------------------------------------------------------------------- //

// CreateSurface: on a 32-bit screen, a 2D surface is 5-6-5.
void d3dm_SurfaceDesc(DDSURFACEDESC2 *pDesc)
{
	if(!g_bScreen32)
		return;

	pDesc->dwFlags |= DDSD_PIXELFORMAT;
	d3dm_Set565(&pDesc->ddpfPixelFormat);
}

void d3dm_FreeSurface(D3DSurface *pSurface)
{
	if(pSurface->m_pMirror)
	{
		pSurface->m_pMirror->Release();
		pSurface->m_pMirror = NULL;
	}
}

// DirectDraw 7 flags; the DirectX 6 headers do not have them. Earlier
// DirectDraw versions ignore them.
#ifndef DDLOCK_DISCARDCONTENTS
#define DDLOCK_DISCARDCONTENTS	0x00002000L
#endif
#ifndef DDFLIP_NOVSYNC
#define DDFLIP_NOVSYNC			0x00000008L
#endif

// Makes a surface in the format of the screen: in video memory if the
// card has the memory, else in system memory.
//
// M-20: a blit from a system memory surface to the back buffer (video
// memory) is not done by the card. Wine (wined3d) then copies all of the
// back buffer to system memory, blits there and copies it back: the
// program waits for the card each time, and the time grows with the
// size of the screen. With a video memory copy the card does the blit.
static LPDIRECTDRAWSURFACE4 d3dm_Create32(DWORD width, DWORD height)
{
	DDSURFACEDESC2 desc;
	LPDIRECTDRAWSURFACE4 pSurface;

	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
	desc.dwWidth = width;
	desc.dwHeight = height;
	desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY;
	desc.ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
	if(g_pBackBuffer->GetPixelFormat(&desc.ddpfPixelFormat) != DD_OK)
		return(NULL);

	if(g_pDirectDraw->CreateSurface(&desc, &pSurface, NULL) == DD_OK)
		return(pSurface);

	desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
	if(g_pDirectDraw->CreateSurface(&desc, &pSurface, NULL) != DD_OK)
		return(NULL);

	return(pSurface);
}

// TRUE if the rectangle covers all of the surface.
static BOOL d3dm_IsWhole(RECT *pRect, DDSURFACEDESC2 *pDesc)
{
	return(pRect->left <= 0 && pRect->top <= 0 &&
		pRect->right >= (long)pDesc->dwWidth && pRect->bottom >= (long)pDesc->dwHeight);
}

// Copies a rectangle of a 16-bit surface (5-6-5, or 5-5-5 if b555) to the
// same place in a 32-bit surface.
static BOOL d3dm_Copy16To32(LPDIRECTDRAWSURFACE4 pSrc, LPDIRECTDRAWSURFACE4 pDest, RECT *pRect, BOOL b555)
{
	DDSURFACEDESC2 srcDesc, destDesc;
	WORD *pSrcLine;
	DWORD *pDestLine;
	long x, y, width, height;

	memset(&srcDesc, 0, sizeof(srcDesc));
	srcDesc.dwSize = sizeof(srcDesc);
	if(pSrc->Lock(NULL, &srcDesc, DDLOCK_WAIT | DDLOCK_READONLY, NULL) != DD_OK)
		return(FALSE);

	// A video memory surface that was lost (a mode change) is made again;
	// all of it is written here.
	if(pDest->IsLost() == DDERR_SURFACELOST)
		pDest->Restore();

	// When all of the surface changes, its old pixels are not needed: the
	// lock does not copy them from the card first (M-20).
	memset(&destDesc, 0, sizeof(destDesc));
	destDesc.dwSize = sizeof(destDesc);
	if(pDest->Lock(NULL, &destDesc, DDLOCK_WAIT | DDLOCK_WRITEONLY |
		(d3dm_IsWhole(pRect, &srcDesc) ? DDLOCK_DISCARDCONTENTS : 0), NULL) != DD_OK)
	{
		pSrc->Unlock(NULL);
		return(FALSE);
	}

	width = (long)srcDesc.dwWidth;
	height = (long)srcDesc.dwHeight;
	if((long)destDesc.dwWidth < width)
		width = (long)destDesc.dwWidth;
	if((long)destDesc.dwHeight < height)
		height = (long)destDesc.dwHeight;

	for(y=pRect->top; y < pRect->bottom && y < height; y++)
	{
		if(y < 0)
			continue;

		pSrcLine = (WORD*)((BYTE*)srcDesc.lpSurface + y * srcDesc.lPitch);
		pDestLine = (DWORD*)((BYTE*)destDesc.lpSurface + y * destDesc.lPitch);
		for(x=(pRect->left < 0 ? 0 : pRect->left); x < pRect->right && x < width; x++)
		{
			pDestLine[x] = b555 ? d3dm_555To32(pSrcLine[x]) : d3dm_565To32(pSrcLine[x]);
		}
	}

	pDest->Unlock(NULL);
	pSrc->Unlock(NULL);
	return(TRUE);
}

// The 32-bit copy of a 2D surface, made again if the engine changed it.
static BOOL d3dm_UpdateMirror(D3DSurface *pSurface)
{
	RECT rect;

	if(!pSurface->m_pMirror)
	{
		pSurface->m_pMirror = d3dm_Create32(pSurface->m_Desc.dwWidth, pSurface->m_Desc.dwHeight);
		if(!pSurface->m_pMirror)
			return(FALSE);

		pSurface->m_bMirrorDirty = TRUE;
		pSurface->m_MirrorKey = 0xFFFFFFFF;
	}

	if(pSurface->m_bMirrorDirty)
	{
		rect.left = rect.top = 0;
		rect.right = (long)pSurface->m_Desc.dwWidth;
		rect.bottom = (long)pSurface->m_Desc.dwHeight;
		M20_BEGIN(t);
		if(!d3dm_Copy16To32(pSurface->m_pSurface, pSurface->m_pMirror, &rect, FALSE))
			return(FALSE);
		M20_END(t, 13, "Mirror");

		pSurface->m_bMirrorDirty = FALSE;
	}

	return(TRUE);
}

// The non-optimized blit (d3d_BlitNormal) to a 32-bit screen.
void d3dm_BlitNormal(BlitRequest *pRequest)
{
	D3DSurface *pSurface;
	RECT srcRect, destRect;
	DDBLTFX fx;
	DDCOLORKEY colorKey;
	DWORD flags;

	pSurface = pRequest->m_pSurface;
	if(!d3dm_UpdateMirror(pSurface))
		return;

	if(g_bIn3D)
	{
		AddDebugMessage(20, "Warning: drawing a nonoptimized surface while in 3D mode.");
		if(g_pD3DDevice)
			g_pD3DDevice->EndScene();
	}

	srcRect = *pRequest->m_pSrcRect;
	destRect = *pRequest->m_pDestRect;
	memset(&fx, 0, sizeof(fx));
	fx.dwSize = sizeof(fx);

	flags = 0;
	if(pRequest->m_BlitOptions & BLIT_TRANSPARENT)
	{
		if(pSurface->m_MirrorKey != (pRequest->m_TransparentColor & 0xFFFF))
		{
			colorKey.dwColorSpaceLowValue = d3dm_565To32(pRequest->m_TransparentColor);
			colorKey.dwColorSpaceHighValue = colorKey.dwColorSpaceLowValue;
			pSurface->m_pMirror->SetColorKey(DDCKEY_SRCBLT, &colorKey);
			pSurface->m_MirrorKey = pRequest->m_TransparentColor & 0xFFFF;
		}

		flags = DDBLT_KEYSRC;
	}

	if(g_pBackBuffer->Blt(&destRect, pSurface->m_pMirror, &srcRect, flags, &fx) == DDERR_SURFACELOST)
	{
		// The video memory copy was lost (M-20): make it again.
		pSurface->m_pMirror->Restore();
		pSurface->m_bMirrorDirty = TRUE;
		if(d3dm_UpdateMirror(pSurface))
			g_pBackBuffer->Blt(&destRect, pSurface->m_pMirror, &srcRect, flags, &fx);
	}

	if(g_bIn3D)
	{
		if(g_pD3DDevice)
			g_pD3DDevice->BeginScene();
	}
}


// ----------------------------------------------------------------------- //
// The locked screen (M-7).
// ----------------------------------------------------------------------- //

int d3dm_LockScreen(int left, int top, int right, int bottom, void **pData, long *pPitch)
{
	DDSURFACEDESC2 desc;
	DWORD width, height, size, x, y;
	DWORD *pLine;
	WORD *pCopy;

	if(!g_pBackBuffer || g_bScreenLocked || right <= left || bottom <= top)
		return(FALSE);

	g_ScreenLockRect.left = left;
	g_ScreenLockRect.top = top;
	g_ScreenLockRect.right = right;
	g_ScreenLockRect.bottom = bottom;

	width = (DWORD)(right - left);
	height = (DWORD)(bottom - top);
	size = width * height;
	if(size > g_LockCopySize)
	{
		if(g_pLockCopy)
			free(g_pLockCopy);

		// The copy that the engine changes, then the pixels as they were.
		g_pLockCopy = (WORD*)malloc(size * 2 * sizeof(WORD));
		g_LockCopySize = g_pLockCopy ? size : 0;
		if(!g_pLockCopy)
			return(FALSE);
	}

	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	if(g_pBackBuffer->Lock(&g_ScreenLockRect, &desc, DDLOCK_WAIT, NULL) != DD_OK)
		return(FALSE);

	g_pLockBits = (BYTE*)desc.lpSurface;
	g_LockPitch = desc.lPitch;

	pCopy = g_pLockCopy;
	for(y=0; y < height; y++)
	{
		pLine = (DWORD*)(g_pLockBits + y * g_LockPitch);
		for(x=0; x < width; x++)
			*pCopy++ = d3dm_32To565(pLine[x]);
	}

	memcpy(g_pLockCopy + size, g_pLockCopy, size * sizeof(WORD));

	if(pData)
		*pData = g_pLockCopy;

	if(pPitch)
		*pPitch = (long)(width * sizeof(WORD));

	g_bScreenLocked = 1;
	return(TRUE);
}

void d3dm_UnlockScreen()
{
	DWORD width, height, size, x, y;
	DWORD *pLine;
	WORD *pCopy, *pOld;

	if(!g_pBackBuffer || !g_bScreenLocked)
		return;

	width = (DWORD)(g_ScreenLockRect.right - g_ScreenLockRect.left);
	height = (DWORD)(g_ScreenLockRect.bottom - g_ScreenLockRect.top);
	size = width * height;

	pCopy = g_pLockCopy;
	pOld = g_pLockCopy + size;
	for(y=0; y < height; y++)
	{
		pLine = (DWORD*)(g_pLockBits + y * g_LockPitch);
		for(x=0; x < width; x++)
		{
			if(*pCopy != *pOld)
				pLine[x] = d3dm_565To32(*pCopy);

			++pCopy;
			++pOld;
		}
	}

	g_pBackBuffer->Unlock(&g_ScreenLockRect);
	g_pLockBits = NULL;
	g_bScreenLocked = 0;
}


// ----------------------------------------------------------------------- //
// The screen shot (a 24-bit BMP, as in retail).
// ----------------------------------------------------------------------- //

void d3dm_MakeScreenShot(char *pFilename)
{
	DDSURFACEDESC2 desc;
	BITMAPFILEHEADER fileHeader;
	BITMAPINFOHEADER infoHeader;
	FILE *fp;
	DWORD width, height, x, y, lineSize;
	DWORD *pLine;
	BYTE *pOut;

	if(!g_pBackBuffer)
		return;

	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	if(g_pBackBuffer->Lock(NULL, &desc, DDLOCK_WAIT, NULL) != DD_OK)
		return;

	width = desc.dwWidth;
	height = desc.dwHeight;
	lineSize = (width * 3 + 3) & ~3;

	pOut = (BYTE*)malloc(lineSize);
	fp = pOut ? fopen(pFilename, "wb") : NULL;
	if(fp)
	{
		memset(&fileHeader, 0, sizeof(fileHeader));
		memset(&infoHeader, 0, sizeof(infoHeader));
		fileHeader.bfType = 0x4d42;
		fileHeader.bfSize = lineSize * height + sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
		fileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
		infoHeader.biSize = sizeof(BITMAPINFOHEADER);
		infoHeader.biWidth = width;
		infoHeader.biHeight = height;
		infoHeader.biPlanes = 1;
		infoHeader.biBitCount = 24;
		infoHeader.biCompression = BI_RGB;
		fwrite(&fileHeader, sizeof(fileHeader), 1, fp);
		fwrite(&infoHeader, sizeof(infoHeader), 1, fp);

		memset(pOut, 0, lineSize);
		y = height;
		while(y > 0)
		{
			--y;
			pLine = (DWORD*)((BYTE*)desc.lpSurface + y * desc.lPitch);
			for(x=0; x < width; x++)
			{
				pOut[x*3 + 0] = (BYTE)(pLine[x] >> g_BShift);
				pOut[x*3 + 1] = (BYTE)(pLine[x] >> g_GShift);
				pOut[x*3 + 2] = (BYTE)(pLine[x] >> g_RShift);
			}

			fwrite(pOut, lineSize, 1, fp);
		}

		fclose(fp);
	}

	if(pOut)
		free(pOut);

	g_pBackBuffer->Unlock(NULL);
}


// ----------------------------------------------------------------------- //
// SwapBuffers in a window (M-6). Retail blits the picture to the client
// area at its size. Here a window that is larger than the picture (the
// borderless window on all of the desktop) gets the picture scaled with
// its shape kept, and black bars at the sides or at the top and bottom.
// ----------------------------------------------------------------------- //

// Blt to the primary surface, with the part of the window outside the
// desktop cut off. A window larger than the desktop (or partly off it)
// gives a destination outside the primary surface; Wine's DirectDraw then
// refuses the Blt and the window stays black.
static void d3dm_PresentBlt(RECT *pDest, RECT *pSrc)
{
	RECT dest, src;
	long screenW, screenH, destW, destH, srcW, srcH;

	screenW = GetSystemMetrics(SM_CXSCREEN);
	screenH = GetSystemMetrics(SM_CYSCREEN);
	dest = *pDest;
	src = *pSrc;
	destW = dest.right - dest.left;
	destH = dest.bottom - dest.top;
	srcW = src.right - src.left;
	srcH = src.bottom - src.top;
	if(destW <= 0 || destH <= 0 || screenW <= 0 || screenH <= 0)
		return;

	if(dest.left < 0)
	{
		src.left += ((0 - dest.left) * srcW) / destW;
		dest.left = 0;
	}

	if(dest.top < 0)
	{
		src.top += ((0 - dest.top) * srcH) / destH;
		dest.top = 0;
	}

	if(dest.right > screenW)
	{
		src.right -= ((dest.right - screenW) * srcW) / destW;
		dest.right = screenW;
	}

	if(dest.bottom > screenH)
	{
		src.bottom -= ((dest.bottom - screenH) * srcH) / destH;
		dest.bottom = screenH;
	}

	if(dest.right <= dest.left || dest.bottom <= dest.top ||
		src.right <= src.left || src.bottom <= src.top)
	{
		return;
	}

	if((dest.right - dest.left) == (src.right - src.left) &&
		(dest.bottom - dest.top) == (src.bottom - src.top))
	{
		g_pWindowPrimary->BltFast(dest.left, dest.top, g_pFrontBuffer, &src, DDBLTFAST_WAIT);
	}
	else
	{
		g_pWindowPrimary->Blt(&dest, g_pFrontBuffer, &src, DDBLT_WAIT, NULL);
	}
}

void d3dm_Present()
{
	RECT client, srcRect, destRect, bar;
	POINT pt;
	DDBLTFX fx;
	long clientW, clientH, destW, destH;

#ifdef LITHTECH_D3D9
	// M-21: the Direct3D 9 device scales the screen to the window.
	ddemu_Present();
	return;
#endif

	GetClientRect(g_hWnd, &client);
	pt.x = 0;
	pt.y = 0;
	ClientToScreen(g_hWnd, &pt);

	clientW = client.right - client.left;
	clientH = client.bottom - client.top;
	if(clientW <= 0 || clientH <= 0)
		return;

	srcRect.left = srcRect.top = 0;
	srcRect.right = g_ScreenWidth;
	srcRect.bottom = g_ScreenHeight;

	if(clientW == (long)g_ScreenWidth && clientH == (long)g_ScreenHeight)
	{
		destRect.left = pt.x;
		destRect.top = pt.y;
		destRect.right = pt.x + clientW;
		destRect.bottom = pt.y + clientH;
		d3dm_PresentBlt(&destRect, &srcRect);
		return;
	}

	// Fit the picture into the client area.
	if(clientW * (long)g_ScreenHeight > clientH * (long)g_ScreenWidth)
	{
		destH = clientH;
		destW = (clientH * (long)g_ScreenWidth) / (long)g_ScreenHeight;
	}
	else
	{
		destW = clientW;
		destH = (clientW * (long)g_ScreenHeight) / (long)g_ScreenWidth;
	}

	destRect.left = pt.x + (clientW - destW) / 2;
	destRect.top = pt.y + (clientH - destH) / 2;
	destRect.right = destRect.left + destW;
	destRect.bottom = destRect.top + destH;

	memset(&fx, 0, sizeof(fx));
	fx.dwSize = sizeof(fx);
	fx.dwFillColor = 0;

	// The bars.
	if(destW < clientW)
	{
		bar.top = pt.y;
		bar.bottom = pt.y + clientH;
		bar.left = pt.x;
		bar.right = destRect.left;
		if(bar.right > bar.left)
			g_pWindowPrimary->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);

		bar.left = destRect.right;
		bar.right = pt.x + clientW;
		if(bar.right > bar.left)
			g_pWindowPrimary->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
	}

	if(destH < clientH)
	{
		bar.left = pt.x;
		bar.right = pt.x + clientW;
		bar.top = pt.y;
		bar.bottom = destRect.top;
		if(bar.bottom > bar.top)
			g_pWindowPrimary->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);

		bar.top = destRect.bottom;
		bar.bottom = pt.y + clientH;
		if(bar.bottom > bar.top)
			g_pWindowPrimary->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
	}

	d3dm_PresentBlt(&destRect, &srcRect);
}


// ----------------------------------------------------------------------- //
// The movie stand-ins (M-7).
//
// de_smacker.cpp asks for "LPDIRECTDRAW" and "BACKBUFFER". It makes a
// video surface in the display mode's format (without DDSD_PIXELFORMAT),
// has Smacker write 5-5-5 or 5-6-5 pixels into it (GetScreenFormat), and
// blits it to the back buffer. On a 32-bit screen these stand-ins make the
// video surface 5-6-5 and change its pixels to 32 bits for the blit. All
// the other methods go to the real objects.
// ----------------------------------------------------------------------- //

// The source of a movie blit: a 16-bit surface gives its 32-bit copy.
static LPDIRECTDRAWSURFACE4 d3dm_MovieSource(LPDIRECTDRAWSURFACE4 pSrc, LPRECT pSrcRect)
{
	DDSURFACEDESC2 desc;
	RECT rect;
	BOOL b555;

	if(!pSrc || !g_bScreen32)
		return(pSrc);

	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	if(pSrc->GetSurfaceDesc(&desc) != DD_OK || desc.ddpfPixelFormat.dwRGBBitCount != 16)
		return(pSrc);

	b555 = (desc.ddpfPixelFormat.dwGBitMask == 0x03E0);

	if(!g_pMovie32 || g_Movie32Width < desc.dwWidth || g_Movie32Height < desc.dwHeight)
	{
		if(g_pMovie32)
			g_pMovie32->Release();

		g_pMovie32 = d3dm_Create32(desc.dwWidth, desc.dwHeight);
		g_Movie32Width = g_pMovie32 ? desc.dwWidth : 0;
		g_Movie32Height = g_pMovie32 ? desc.dwHeight : 0;
		if(!g_pMovie32)
			return(pSrc);
	}

	if(pSrcRect)
	{
		rect = *pSrcRect;
	}
	else
	{
		rect.left = rect.top = 0;
		rect.right = (long)desc.dwWidth;
		rect.bottom = (long)desc.dwHeight;
	}

	if(!d3dm_Copy16To32(pSrc, g_pMovie32, &rect, b555))
		return(pSrc);

	return(g_pMovie32);
}


// A movie that de_smacker.cpp scales to all of the screen
// (PLAYBACK_FULLSCREEN) is stretched to the shape of the screen. Here it
// keeps its own shape: the largest rectangle of its shape in the middle of
// the screen, and black bars beside it or above and below it.
static BOOL d3dm_FitMovie(LPRECT pDestRect, LPRECT pSrcRect, RECT *pFitRect)
{
	RECT bar;
	DDBLTFX fx;
	long srcW, srcH, destW, destH, fitW, fitH;

	if(!pDestRect || pDestRect->left != 0 || pDestRect->top != 0 ||
		pDestRect->right != (long)g_ScreenWidth || pDestRect->bottom != (long)g_ScreenHeight)
	{
		return(FALSE);
	}

	srcW = pSrcRect->right - pSrcRect->left;
	srcH = pSrcRect->bottom - pSrcRect->top;
	destW = (long)g_ScreenWidth;
	destH = (long)g_ScreenHeight;
	if(srcW <= 0 || srcH <= 0)
		return(FALSE);

	if(destW * srcH > destH * srcW)
	{
		fitH = destH;
		fitW = (destH * srcW) / srcH;
	}
	else
	{
		fitW = destW;
		fitH = (destW * srcH) / srcW;
	}

	if(fitW == destW && fitH == destH)
		return(FALSE);

	pFitRect->left = (destW - fitW) / 2;
	pFitRect->top = (destH - fitH) / 2;
	pFitRect->right = pFitRect->left + fitW;
	pFitRect->bottom = pFitRect->top + fitH;

	memset(&fx, 0, sizeof(fx));
	fx.dwSize = sizeof(fx);
	fx.dwFillColor = 0;
	if(pFitRect->left > 0)
	{
		bar.top = 0; bar.bottom = destH;
		bar.left = 0; bar.right = pFitRect->left;
		g_pBackBuffer->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
		bar.left = pFitRect->right; bar.right = destW;
		g_pBackBuffer->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
	}

	if(pFitRect->top > 0)
	{
		bar.left = 0; bar.right = destW;
		bar.top = 0; bar.bottom = pFitRect->top;
		g_pBackBuffer->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
		bar.top = pFitRect->bottom; bar.bottom = destH;
		g_pBackBuffer->Blt(&bar, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
	}

	return(TRUE);
}


class CModernDirectDraw : public IDirectDraw4
{
public:

	STDMETHOD(QueryInterface)(REFIID riid, LPVOID FAR *ppvObj) { return g_pDirectDraw->QueryInterface(riid, ppvObj); }
	STDMETHOD_(ULONG,AddRef)() { return 1; }
	STDMETHOD_(ULONG,Release)() { return 1; }
	STDMETHOD(Compact)() { return g_pDirectDraw->Compact(); }
	STDMETHOD(CreateClipper)(DWORD a, LPDIRECTDRAWCLIPPER FAR *b, IUnknown FAR *c) { return g_pDirectDraw->CreateClipper(a, b, c); }
	STDMETHOD(CreatePalette)(DWORD a, LPPALETTEENTRY b, LPDIRECTDRAWPALETTE FAR *c, IUnknown FAR *d) { return g_pDirectDraw->CreatePalette(a, b, c, d); }
	STDMETHOD(CreateSurface)(LPDDSURFACEDESC2 pDesc, LPDIRECTDRAWSURFACE4 FAR *ppSurface, IUnknown FAR *pOuter)
	{
		DDSURFACEDESC2 desc;

		// A plain surface with no format: make it 5-6-5, the format that
		// the engine gives to Smacker.
		if(pDesc && g_bScreen32 && !(pDesc->dwFlags & DDSD_PIXELFORMAT) &&
			!(pDesc->ddsCaps.dwCaps & (DDSCAPS_PRIMARYSURFACE | DDSCAPS_ZBUFFER | DDSCAPS_TEXTURE | DDSCAPS_3DDEVICE)))
		{
			desc = *pDesc;
			desc.dwFlags |= DDSD_PIXELFORMAT;
			d3dm_Set565(&desc.ddpfPixelFormat);
			return g_pDirectDraw->CreateSurface(&desc, ppSurface, pOuter);
		}

		return g_pDirectDraw->CreateSurface(pDesc, ppSurface, pOuter);
	}
	STDMETHOD(DuplicateSurface)(LPDIRECTDRAWSURFACE4 a, LPDIRECTDRAWSURFACE4 FAR *b) { return g_pDirectDraw->DuplicateSurface(a, b); }
	STDMETHOD(EnumDisplayModes)(DWORD a, LPDDSURFACEDESC2 b, LPVOID c, LPDDENUMMODESCALLBACK2 d) { return g_pDirectDraw->EnumDisplayModes(a, b, c, d); }
	STDMETHOD(EnumSurfaces)(DWORD a, LPDDSURFACEDESC2 b, LPVOID c, LPDDENUMSURFACESCALLBACK2 d) { return g_pDirectDraw->EnumSurfaces(a, b, c, d); }
	STDMETHOD(FlipToGDISurface)() { return g_pDirectDraw->FlipToGDISurface(); }
	STDMETHOD(GetCaps)(LPDDCAPS a, LPDDCAPS b) { return g_pDirectDraw->GetCaps(a, b); }
	STDMETHOD(GetDisplayMode)(LPDDSURFACEDESC2 a) { return g_pDirectDraw->GetDisplayMode(a); }
	STDMETHOD(GetFourCCCodes)(LPDWORD a, LPDWORD b) { return g_pDirectDraw->GetFourCCCodes(a, b); }
	STDMETHOD(GetGDISurface)(LPDIRECTDRAWSURFACE4 FAR *a) { return g_pDirectDraw->GetGDISurface(a); }
	STDMETHOD(GetMonitorFrequency)(LPDWORD a) { return g_pDirectDraw->GetMonitorFrequency(a); }
	STDMETHOD(GetScanLine)(LPDWORD a) { return g_pDirectDraw->GetScanLine(a); }
	STDMETHOD(GetVerticalBlankStatus)(LPBOOL a) { return g_pDirectDraw->GetVerticalBlankStatus(a); }
	STDMETHOD(Initialize)(GUID FAR *a) { return g_pDirectDraw->Initialize(a); }
	STDMETHOD(RestoreDisplayMode)() { return g_pDirectDraw->RestoreDisplayMode(); }
	STDMETHOD(SetCooperativeLevel)(HWND a, DWORD b) { return g_pDirectDraw->SetCooperativeLevel(a, b); }
	STDMETHOD(SetDisplayMode)(DWORD a, DWORD b, DWORD c, DWORD d, DWORD e) { return g_pDirectDraw->SetDisplayMode(a, b, c, d, e); }
	STDMETHOD(WaitForVerticalBlank)(DWORD a, HANDLE b) { return g_pDirectDraw->WaitForVerticalBlank(a, b); }
	STDMETHOD(GetAvailableVidMem)(LPDDSCAPS2 a, LPDWORD b, LPDWORD c) { return g_pDirectDraw->GetAvailableVidMem(a, b, c); }
	STDMETHOD(GetSurfaceFromDC)(HDC a, LPDIRECTDRAWSURFACE4 *b) { return g_pDirectDraw->GetSurfaceFromDC(a, b); }
	STDMETHOD(RestoreAllSurfaces)() { return g_pDirectDraw->RestoreAllSurfaces(); }
	STDMETHOD(TestCooperativeLevel)() { return g_pDirectDraw->TestCooperativeLevel(); }
	STDMETHOD(GetDeviceIdentifier)(LPDDDEVICEIDENTIFIER a, DWORD b) { return g_pDirectDraw->GetDeviceIdentifier(a, b); }
};


class CModernBackBuffer : public IDirectDrawSurface4
{
public:

	STDMETHOD(QueryInterface)(REFIID riid, LPVOID FAR *ppvObj) { return g_pBackBuffer->QueryInterface(riid, ppvObj); }
	STDMETHOD_(ULONG,AddRef)() { return 1; }
	STDMETHOD_(ULONG,Release)() { return 1; }
	STDMETHOD(AddAttachedSurface)(LPDIRECTDRAWSURFACE4 a) { return g_pBackBuffer->AddAttachedSurface(a); }
	STDMETHOD(AddOverlayDirtyRect)(LPRECT a) { return g_pBackBuffer->AddOverlayDirtyRect(a); }
	STDMETHOD(Blt)(LPRECT pDestRect, LPDIRECTDRAWSURFACE4 pSrc, LPRECT pSrcRect, DWORD flags, LPDDBLTFX pFX)
	{
		RECT fitRect;

		// A movie scaled to all of the screen keeps its shape.
		if(pSrc && pSrcRect && d3dm_FitMovie(pDestRect, pSrcRect, &fitRect))
			pDestRect = &fitRect;

		return g_pBackBuffer->Blt(pDestRect, d3dm_MovieSource(pSrc, pSrcRect), pSrcRect, flags, pFX);
	}
	STDMETHOD(BltBatch)(LPDDBLTBATCH a, DWORD b, DWORD c) { return g_pBackBuffer->BltBatch(a, b, c); }
	STDMETHOD(BltFast)(DWORD x, DWORD y, LPDIRECTDRAWSURFACE4 pSrc, LPRECT pSrcRect, DWORD flags)
	{
		return g_pBackBuffer->BltFast(x, y, d3dm_MovieSource(pSrc, pSrcRect), pSrcRect, flags);
	}
	STDMETHOD(DeleteAttachedSurface)(DWORD a, LPDIRECTDRAWSURFACE4 b) { return g_pBackBuffer->DeleteAttachedSurface(a, b); }
	STDMETHOD(EnumAttachedSurfaces)(LPVOID a, LPDDENUMSURFACESCALLBACK2 b) { return g_pBackBuffer->EnumAttachedSurfaces(a, b); }
	STDMETHOD(EnumOverlayZOrders)(DWORD a, LPVOID b, LPDDENUMSURFACESCALLBACK2 c) { return g_pBackBuffer->EnumOverlayZOrders(a, b, c); }
	STDMETHOD(Flip)(LPDIRECTDRAWSURFACE4 a, DWORD b) { return g_pBackBuffer->Flip(a, b); }
	STDMETHOD(GetAttachedSurface)(LPDDSCAPS2 a, LPDIRECTDRAWSURFACE4 FAR *b) { return g_pBackBuffer->GetAttachedSurface(a, b); }
	STDMETHOD(GetBltStatus)(DWORD a) { return g_pBackBuffer->GetBltStatus(a); }
	STDMETHOD(GetCaps)(LPDDSCAPS2 a) { return g_pBackBuffer->GetCaps(a); }
	STDMETHOD(GetClipper)(LPDIRECTDRAWCLIPPER FAR *a) { return g_pBackBuffer->GetClipper(a); }
	STDMETHOD(GetColorKey)(DWORD a, LPDDCOLORKEY b) { return g_pBackBuffer->GetColorKey(a, b); }
	STDMETHOD(GetDC)(HDC FAR *a) { return g_pBackBuffer->GetDC(a); }
	STDMETHOD(GetFlipStatus)(DWORD a) { return g_pBackBuffer->GetFlipStatus(a); }
	STDMETHOD(GetOverlayPosition)(LPLONG a, LPLONG b) { return g_pBackBuffer->GetOverlayPosition(a, b); }
	STDMETHOD(GetPalette)(LPDIRECTDRAWPALETTE FAR *a) { return g_pBackBuffer->GetPalette(a); }
	STDMETHOD(GetPixelFormat)(LPDDPIXELFORMAT a) { return g_pBackBuffer->GetPixelFormat(a); }
	STDMETHOD(GetSurfaceDesc)(LPDDSURFACEDESC2 a) { return g_pBackBuffer->GetSurfaceDesc(a); }
	STDMETHOD(Initialize)(LPDIRECTDRAW a, LPDDSURFACEDESC2 b) { return g_pBackBuffer->Initialize(a, b); }
	STDMETHOD(IsLost)() { return g_pBackBuffer->IsLost(); }
	STDMETHOD(Lock)(LPRECT a, LPDDSURFACEDESC2 b, DWORD c, HANDLE d) { return g_pBackBuffer->Lock(a, b, c, d); }
	STDMETHOD(ReleaseDC)(HDC a) { return g_pBackBuffer->ReleaseDC(a); }
	STDMETHOD(Restore)() { return g_pBackBuffer->Restore(); }
	STDMETHOD(SetClipper)(LPDIRECTDRAWCLIPPER a) { return g_pBackBuffer->SetClipper(a); }
	STDMETHOD(SetColorKey)(DWORD a, LPDDCOLORKEY b) { return g_pBackBuffer->SetColorKey(a, b); }
	STDMETHOD(SetOverlayPosition)(LONG a, LONG b) { return g_pBackBuffer->SetOverlayPosition(a, b); }
	STDMETHOD(SetPalette)(LPDIRECTDRAWPALETTE a) { return g_pBackBuffer->SetPalette(a); }
	STDMETHOD(Unlock)(LPRECT a) { return g_pBackBuffer->Unlock(a); }
	STDMETHOD(UpdateOverlay)(LPRECT a, LPDIRECTDRAWSURFACE4 b, LPRECT c, DWORD d, LPDDOVERLAYFX e) { return g_pBackBuffer->UpdateOverlay(a, b, c, d, e); }
	STDMETHOD(UpdateOverlayDisplay)(DWORD a) { return g_pBackBuffer->UpdateOverlayDisplay(a); }
	STDMETHOD(UpdateOverlayZOrder)(DWORD a, LPDIRECTDRAWSURFACE4 b) { return g_pBackBuffer->UpdateOverlayZOrder(a, b); }
	STDMETHOD(GetDDInterface)(LPVOID FAR *a) { return g_pBackBuffer->GetDDInterface(a); }
	STDMETHOD(PageLock)(DWORD a) { return g_pBackBuffer->PageLock(a); }
	STDMETHOD(PageUnlock)(DWORD a) { return g_pBackBuffer->PageUnlock(a); }
	STDMETHOD(SetSurfaceDesc)(LPDDSURFACEDESC2 a, DWORD b) { return g_pBackBuffer->SetSurfaceDesc(a, b); }
	STDMETHOD(SetPrivateData)(REFGUID a, LPVOID b, DWORD c, DWORD d) { return g_pBackBuffer->SetPrivateData(a, b, c, d); }
	STDMETHOD(GetPrivateData)(REFGUID a, LPVOID b, LPDWORD c) { return g_pBackBuffer->GetPrivateData(a, b, c); }
	STDMETHOD(FreePrivateData)(REFGUID a) { return g_pBackBuffer->FreePrivateData(a); }
	STDMETHOD(GetUniquenessValue)(LPDWORD a) { return g_pBackBuffer->GetUniquenessValue(a); }
	STDMETHOD(ChangeUniquenessValue)() { return g_pBackBuffer->ChangeUniquenessValue(); }
};

static CModernDirectDraw	g_ModernDirectDraw;
static CModernBackBuffer	g_ModernBackBuffer;

// d3d_GetHook: the stand-ins (on a 16-bit screen too: a movie keeps its
// shape). NULL: the retail hook.
void* d3dm_GetHook(char *pName)
{
	if(strcmp(pName, "LPDIRECTDRAW") == 0)
		return(g_pDirectDraw ? (void*)&g_ModernDirectDraw : NULL);
	else if(strcmp(pName, "BACKBUFFER") == 0)
		return(g_pBackBuffer ? (void*)&g_ModernBackBuffer : NULL);

	return(NULL);
}


// ----------------------------------------------------------------------- //
// The texture filters (M-8).
//
// Retail has bilinear filtering ("Bilinear") and no mipmap filter
// (D3DTFP_POINT). Here: "Trilinear" 1 filters between the mipmaps, and
// "Anisotropic" N (2, 4, 8 or 16) is anisotropic filtering of degree N,
// held to what the device can do. Stage 0 only: stage 1 is the lightmap
// stage (linear, as in retail). Called each frame (d3d_Start3D) and after
// the 2D code changes the filters (d3d_EndOptimized2D).
// ----------------------------------------------------------------------- //

static long d3dm_GetVar(HRENDERVAR *phVar, char *pName)
{
	char str[64];

	if(!*phVar)
	{
		*phVar = g_pStruct->GetParameter(pName);
		if(!*phVar)
		{
			sprintf(str, "%s 0", pName);
			g_pStruct->RunConsoleString(str);
			*phVar = g_pStruct->GetParameter(pName);
			if(!*phVar)
				return(0);
		}
	}

	return((long)g_pStruct->GetParameterValueFloat(*phVar));
}

// M-20: the flags of the flip in full screen. "VSync" 0 (the default)
// flips at once (DDFLIP_NOVSYNC): the frame rate is not held to the
// refresh rate of the display, and the frame limiter (FramerateLimit)
// sets it. Retail flips with DDFLIP_WAIT only: the flip waits for the
// vertical blank, and a frame that is a little too long for one refresh
// waits for the next one (thus 60, then 30 frames a second on a 60 Hz
// display).
DWORD d3dm_FlipFlags()
{
	if(d3dm_GetVar(&g_hVSync, "VSync"))
		return(DDFLIP_WAIT);

	return(DDFLIP_WAIT | DDFLIP_NOVSYNC);
}

void d3dm_SetFilters(BOOL bForce)
{
	long aniso, trilinear, maxAniso;
	DWORD filterCaps;

	if(!g_pD3DDevice || g_bInOptimized2D)
		return;

	aniso = d3dm_GetVar(&g_hAnisotropic, "Anisotropic");
	trilinear = d3dm_GetVar(&g_hTrilinear, "Trilinear");

	filterCaps = g_D3DCaps.m_TriCaps.dwTextureFilterCaps;
	maxAniso = (long)g_D3DCaps.m_Desc.dwMaxAnisotropy;
	if(maxAniso <= 0 || maxAniso > 16)
		maxAniso = 16;

	if(!(filterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC) || !g_CV_Bilinear)
		aniso = 0;

	if(aniso > maxAniso)
		aniso = maxAniso;

	if(aniso < 2)
		aniso = 0;

	if(!(filterCaps & D3DPTFILTERCAPS_LINEARMIPLINEAR) && !(filterCaps & D3DPTFILTERCAPS_MIPFLINEAR))
		trilinear = 0;

	trilinear = trilinear ? 1 : 0;

	if(!bForce && aniso == g_LastAniso && trilinear == g_LastTrilinear && g_CV_Bilinear == g_LastFilterBilinear)
		return;

	if(aniso)
	{
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_MAXANISOTROPY, (DWORD)aniso);
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTFN_ANISOTROPIC);
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_MAGFILTER,
			(filterCaps & D3DPTFILTERCAPS_MAGFANISOTROPIC) ? D3DTFG_ANISOTROPIC : D3DTFG_LINEAR);
	}
	else
	{
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_MAXANISOTROPY, 1);
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, g_CV_Bilinear ? D3DTFG_LINEAR : D3DTFG_POINT);
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_MINFILTER, g_CV_Bilinear ? D3DTFN_LINEAR : D3DTFN_POINT);
	}

	g_pD3DDevice->SetTextureStageState(0, D3DTSS_MIPFILTER, trilinear ? D3DTFP_LINEAR : D3DTFP_POINT);

	if(aniso != g_LastAniso || trilinear != g_LastTrilinear)
	{
		AddDebugMessage(0, "Texture filters: anisotropic %d, trilinear %d", aniso, trilinear);
	}

	g_LastAniso = aniso;
	g_LastTrilinear = trilinear;
	g_LastFilterBilinear = g_CV_Bilinear;
}

// ----------------------------------------------------------------------- //
// The frame-time log (M-20, ../inc/m20_perf.h): with LITHTECH_PERFLOG set,
// d3d_SetupPerf puts a timed function in place of each RenderStruct
// function that draws, and SwapBuffers writes perf-d3d.log.
// ----------------------------------------------------------------------- //

// M-21: d3d9.ren writes perf-d3d9.log, d3d.ren (d3d6.ren) perf-d3d.log.
#ifdef LITHTECH_D3D9
	#define D3DM_PERFLOG	"perf-d3d9.log"
#else
	#define D3DM_PERFLOG	"perf-d3d.log"
#endif

static RenderStruct	g_PerfReal;

#define M20_WRAP_VOID0(fn, id) \
	static void m20_##fn() { M20_BEGIN(t); g_PerfReal.fn(); M20_END(t, id, #fn); }
#define M20_WRAP_INT0(fn, id) \
	static int m20_##fn() { int r; M20_BEGIN(t); r = g_PerfReal.fn(); M20_END(t, id, #fn); return(r); }

M20_WRAP_INT0(Start3D, 0)
M20_WRAP_INT0(End3D, 1)
M20_WRAP_INT0(StartOptimized2D, 2)
M20_WRAP_VOID0(EndOptimized2D, 3)
M20_WRAP_VOID0(UnlockScreen, 6)

static int m20_RenderScene(void *pContext)
{
	int r;
	M20_BEGIN(t);
	r = g_PerfReal.RenderScene(pContext);
	M20_END(t, 4, "RenderScene");
	return(r);
}

static int m20_LockScreen(int left, int top, int right, int bottom, void **pData, long *pPitch)
{
	int r;
	M20_BEGIN(t);
	r = g_PerfReal.LockScreen(left, top, right, bottom, pData, pPitch);
	M20_END(t, 5, "LockScreen");
	return(r);
}

static long g_M20BlitsThisFrame = 0;

static void m20_BlitToScreen(void *pParams)
{
	M20_BEGIN(t);
	g_PerfReal.BlitToScreen(pParams);
	if(g_M20BlitsThisFrame++ == 0)
		M20_END(t, 14, "Blit1st");
	else
		M20_END(t, 7, "BlitRest");
}

static void m20_Clear(RECT *pRect, DWORD flags)
{
	M20_BEGIN(t);
	g_PerfReal.Clear(pRect, flags);
	M20_END(t, 8, "Clear");
}

static void* m20_LockSurface(void *pSurface)
{
	void *r;
	M20_BEGIN(t);
	r = g_PerfReal.LockSurface(pSurface);
	M20_END(t, 9, "LockSurface");
	return(r);
}

static void m20_UnlockSurface(void *pSurface)
{
	M20_BEGIN(t);
	g_PerfReal.UnlockSurface(pSurface);
	M20_END(t, 10, "UnlockSurface");
}

static int m20_OptimizeSurface(void *pSurface, DWORD transparentColor)
{
	int r;
	M20_BEGIN(t);
	r = g_PerfReal.OptimizeSurface(pSurface, transparentColor);
	M20_END(t, 11, "OptimizeSurface");
	return(r);
}

static void m20_SwapBuffers()
{
	M20_BEGIN(t);
	g_PerfReal.SwapBuffers();
	M20_END(t, 12, "SwapBuffers");
	g_M20BlitsThisFrame = 0;
	M20_Frame(D3DM_PERFLOG);
}

void d3dm_SetupPerf(RenderStruct *pStruct)
{
	if(!M20_IsOn(D3DM_PERFLOG))
		return;

	g_PerfReal = *pStruct;
	pStruct->Start3D = m20_Start3D;
	pStruct->End3D = m20_End3D;
	pStruct->StartOptimized2D = m20_StartOptimized2D;
	pStruct->EndOptimized2D = m20_EndOptimized2D;
	pStruct->RenderScene = m20_RenderScene;
	pStruct->LockScreen = m20_LockScreen;
	pStruct->UnlockScreen = m20_UnlockScreen;
	pStruct->BlitToScreen = m20_BlitToScreen;
	pStruct->Clear = m20_Clear;
	pStruct->LockSurface = m20_LockSurface;
	pStruct->UnlockSurface = m20_UnlockSurface;
	pStruct->OptimizeSurface = m20_OptimizeSurface;
	pStruct->SwapBuffers = m20_SwapBuffers;
}

#endif  // LITHTECH_MODERN
