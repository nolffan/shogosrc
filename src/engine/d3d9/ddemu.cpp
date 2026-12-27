// ddemu.cpp -- the DirectDraw 6 and Direct3D 6 objects of d3d9.ren
// (ddemu.h; docs/MODERN.md, M-21).
//
// The drawing code of d3d.ren (src/engine/d3d/) is the same in d3d9.ren.
// It gets these objects from DirectDrawCreate (ddemu.h), and does with
// them what it did with ddraw.dll's. The objects do the work with the
// Direct3D 9 device (d9.h, d9_device.cpp). Only what d3d.ren (and Blood
// II's light-map files) use is done; the other methods return
// DDERR_UNSUPPORTED.
//
// The objects:
//
//   CEmuDD1, CEmuDD4  IDirectDraw, IDirectDraw4: the display modes
//                     (EnumDisplaySettings), the full-screen mode
//                     (ChangeDisplaySettings), the surfaces.
//   CEmuSurface       IDirectDrawSurface4, of these kinds:
//                     - SK_SCREEN: the back buffer, in a window the render
//                       surface: the device's screen. A Lock reads the
//                       screen into a system memory copy (only the part
//                       that is not read yet); the pixels that the code
//                       changes go back to the screen before the next
//                       draw. A Blt from a surface draws it as a texture.
//                     - SK_FRONT (full screen), SK_PRIMARY (a window): a
//                       Flip or a present of SK_SCREEN; nothing else.
//                     - SK_ZBUFFER: nothing (the device has its depth).
//                     - SK_TEXTURE: a managed Direct3D 9 texture in the
//                       same pixel format, a surface for each mipmap.
//                     - SK_PLAIN: system memory pixels; a blit of it to
//                       the screen goes through an A8R8G8B8 texture.
//   CEmuTexture2      IDirect3DTexture2 of a texture surface.
//   CEmuD3D           IDirect3D3.
//   CEmuDevice        IDirect3DDevice3: the Direct3D 6 states changed to
//                     the Direct3D 9 states, the pre-transformed vertices
//                     drawn as they are.
//   CEmuViewport      IDirect3DViewport3: Clear.
//   CEmuMaterial      IDirect3DMaterial3: the background (black).
//
// Engine-generic: shared with blood2src.

#ifdef LITHTECH_D3D9

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "../d3d/d3d_state.h"
#include "d9.h"


// ----------------------------------------------------------------------- //
// The trace (LITHTECH_D3D9TRACE=<file>): the device calls, to find a
// difference from d3d.ren. Only the first EMU_TRACE_MAX lines.
// ----------------------------------------------------------------------- //

#define EMU_TRACE_MAX	200000
static FILE		*g_pTrace = NULL;
static long		g_nTraceLines = -1;

static void emu_Trace(const char *pFormat, ...)
{
	char name[MAX_PATH];
	va_list args;

	if(g_nTraceLines < 0)
	{
		g_nTraceLines = EMU_TRACE_MAX;
		if(GetEnvironmentVariable("LITHTECH_D3D9TRACE", name, sizeof(name)) > 0)
			g_pTrace = fopen(name, "w");
		if(!g_pTrace)
			g_nTraceLines = 0;		// (no trace: EMU_TRACE costs nothing)
	}

	if(!g_pTrace || g_nTraceLines <= 0)
		return;

	va_start(args, pFormat);
	vfprintf(g_pTrace, pFormat, args);
	va_end(args);
	fputc('\n', g_pTrace);
	if(--g_nTraceLines == 0)
		fclose(g_pTrace);
}

#define EMU_TRACE	if(g_nTraceLines != 0) emu_Trace


// ----------------------------------------------------------------------- //
// Pixel formats.
// ----------------------------------------------------------------------- //

static DWORD emu_Bpp(DWORD format)
{
	return(format >= D9F_X888 ? 4 : 2);
}

static BOOL emu_HasAlpha(DWORD format)
{
	return(format == D9F_1555 || format == D9F_4444 || format == D9F_8888);
}

static void emu_MakePF(DWORD format, DDPIXELFORMAT *pPF)
{
	memset(pPF, 0, sizeof(DDPIXELFORMAT));
	pPF->dwSize = sizeof(DDPIXELFORMAT);
	pPF->dwFlags = DDPF_RGB;
	switch(format)
	{
		case D9F_565:
			pPF->dwRGBBitCount = 16;
			pPF->dwRBitMask = 0xF800; pPF->dwGBitMask = 0x07E0; pPF->dwBBitMask = 0x001F;
			break;
		case D9F_X555:
			pPF->dwRGBBitCount = 16;
			pPF->dwRBitMask = 0x7C00; pPF->dwGBitMask = 0x03E0; pPF->dwBBitMask = 0x001F;
			break;
		case D9F_1555:
			pPF->dwFlags |= DDPF_ALPHAPIXELS;
			pPF->dwRGBBitCount = 16;
			pPF->dwRBitMask = 0x7C00; pPF->dwGBitMask = 0x03E0; pPF->dwBBitMask = 0x001F;
			pPF->dwRGBAlphaBitMask = 0x8000;
			break;
		case D9F_4444:
			pPF->dwFlags |= DDPF_ALPHAPIXELS;
			pPF->dwRGBBitCount = 16;
			pPF->dwRBitMask = 0x0F00; pPF->dwGBitMask = 0x00F0; pPF->dwBBitMask = 0x000F;
			pPF->dwRGBAlphaBitMask = 0xF000;
			break;
		case D9F_8888:
			pPF->dwFlags |= DDPF_ALPHAPIXELS;
			pPF->dwRGBAlphaBitMask = 0xFF000000;
			// no break
		default:
			pPF->dwRGBBitCount = 32;
			pPF->dwRBitMask = 0xFF0000; pPF->dwGBitMask = 0xFF00; pPF->dwBBitMask = 0xFF;
			break;
	}
}

static DWORD emu_FormatOfPF(const DDPIXELFORMAT *pPF)
{
	if(!(pPF->dwFlags & DDPF_RGB))
		return(D9F_NONE);

	if(pPF->dwRGBBitCount == 16)
	{
		if(pPF->dwRBitMask == 0xF800 && pPF->dwGBitMask == 0x07E0 && pPF->dwBBitMask == 0x001F)
			return(D9F_565);
		if(pPF->dwRBitMask == 0x7C00 && pPF->dwGBitMask == 0x03E0 && pPF->dwBBitMask == 0x001F)
			return((pPF->dwFlags & DDPF_ALPHAPIXELS) && pPF->dwRGBAlphaBitMask == 0x8000 ? D9F_1555 : D9F_X555);
		if(pPF->dwRBitMask == 0x0F00 && pPF->dwGBitMask == 0x00F0 && pPF->dwBBitMask == 0x000F)
			return(D9F_4444);
	}
	else if(pPF->dwRGBBitCount == 32)
	{
		if(pPF->dwRBitMask == 0xFF0000 && pPF->dwGBitMask == 0xFF00 && pPF->dwBBitMask == 0xFF)
			return((pPF->dwFlags & DDPF_ALPHAPIXELS) && pPF->dwRGBAlphaBitMask == 0xFF000000 ? D9F_8888 : D9F_X888);
	}

	return(D9F_NONE);
}

// 5-6-5 to A8R8G8B8 (opaque).
static DWORD *g_p565ToARGB = NULL;

static DWORD emu_ToARGB(DWORD format, DWORD p)
{
	DWORD r, g, b, a;

	switch(format)
	{
		case D9F_565:
			if(g_p565ToARGB)
				return(g_p565ToARGB[p & 0xFFFF]);
			r = (p >> 11) & 0x1F; g = (p >> 5) & 0x3F; b = p & 0x1F;
			return(0xFF000000 | (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | ((b << 3) | (b >> 2)));
		case D9F_X555:
		case D9F_1555:
			r = (p >> 10) & 0x1F; g = (p >> 5) & 0x1F; b = p & 0x1F;
			a = (format == D9F_X555 || (p & 0x8000)) ? 0xFF : 0;
			return((a << 24) | (((r << 3) | (r >> 2)) << 16) | (((g << 3) | (g >> 2)) << 8) | ((b << 3) | (b >> 2)));
		case D9F_4444:
			a = (p >> 12) & 0xF; r = (p >> 8) & 0xF; g = (p >> 4) & 0xF; b = p & 0xF;
			return(((a * 17) << 24) | ((r * 17) << 16) | ((g * 17) << 8) | (b * 17));
		case D9F_X888:
			return(p | 0xFF000000);
	}

	return(p);
}

static DWORD emu_FromARGB(DWORD format, DWORD c)
{
	DWORD a = c >> 24, r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;

	switch(format)
	{
		case D9F_565:	return(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
		case D9F_X555:	return(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
		case D9F_1555:	return((a >= 0x80 ? 0x8000 : 0) | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
		case D9F_4444:	return(((a >> 4) << 12) | ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4));
		case D9F_X888:	return(c & 0xFFFFFF);
	}

	return(c);
}

static DWORD emu_GetPixel(const BYTE *pLine, long x, DWORD bpp)
{
	return(bpp == 2 ? ((const WORD*)pLine)[x] : ((const DWORD*)pLine)[x]);
}

static void emu_PutPixel(BYTE *pLine, long x, DWORD bpp, DWORD p)
{
	if(bpp == 2)
		((WORD*)pLine)[x] = (WORD)p;
	else
		((DWORD*)pLine)[x] = p;
}


// ----------------------------------------------------------------------- //
// The state of the display.
// ----------------------------------------------------------------------- //

class CEmuSurface;
class CEmuDD4;

static HWND			g_hEmuWnd = NULL;
static BOOL			g_bEmuFullScreen = FALSE;	// DDSCL_FULLSCREEN
static BOOL			g_bModeChanged = FALSE;		// ChangeDisplaySettings was called
static DWORD		g_ModeWidth = 0, g_ModeHeight = 0;
static CEmuSurface	*g_pEmuScreen = NULL;		// the SK_SCREEN surface (one)
static CEmuDD4		*g_pEmuDD4 = NULL;			// the DirectDraw object of the device
static char			g_EmuDesc[700] = "d3d9.ren: no device";

// The screen's system memory copy (M-21: a Lock of the screen).
static DWORD		*g_pShadow = NULL;			// width x height, X8R8G8B8
static DWORD		g_ShadowW = 0, g_ShadowH = 0;
#define MAX_VALID_RECTS	16
static RECT			g_ValidRects[MAX_VALID_RECTS];	// the parts of the copy that are the screen
static long			g_nValidRects = 0;
// The pixels that a Lock changed, to draw on the screen (alpha 0xFF).
static DWORD		*g_pOverlay = NULL;
static D9Tex		*g_pOverlayTex = NULL;
static RECT			g_PendingRect;
static BOOL			g_bPending = FALSE;
// The locked rectangle as it was (to find the changed pixels).
static DWORD		*g_pLockSnap = NULL;
static DWORD		g_LockSnapSize = 0;

static void emu_UnionRect(RECT *pDest, const RECT *pRect)
{
	if(pRect->left < pDest->left) pDest->left = pRect->left;
	if(pRect->top < pDest->top) pDest->top = pRect->top;
	if(pRect->right > pDest->right) pDest->right = pRect->right;
	if(pRect->bottom > pDest->bottom) pDest->bottom = pRect->bottom;
}

static BOOL emu_ClipRect(RECT *pRect, long width, long height)
{
	if(pRect->left < 0) pRect->left = 0;
	if(pRect->top < 0) pRect->top = 0;
	if(pRect->right > width) pRect->right = width;
	if(pRect->bottom > height) pRect->bottom = height;
	return(pRect->right > pRect->left && pRect->bottom > pRect->top);
}

static void emu_FreeScreenCopies()
{
	if(g_pShadow) { free(g_pShadow); g_pShadow = NULL; }
	if(g_pOverlay) { free(g_pOverlay); g_pOverlay = NULL; }
	if(g_pLockSnap) { free(g_pLockSnap); g_pLockSnap = NULL; }
	if(g_pOverlayTex) { d9_TexFree(g_pOverlayTex); g_pOverlayTex = NULL; }
	g_ShadowW = g_ShadowH = 0;
	g_LockSnapSize = 0;
	g_nValidRects = 0;
	g_bPending = FALSE;
}

// The pixels that Locks changed go to the screen.
static void emu_FlushOverlay()
{
	RECT rect;
	BYTE *pBits;
	long pitch, y, width;

	if(!g_bPending)
		return;

	g_bPending = FALSE;
	rect = g_PendingRect;
	if(!emu_ClipRect(&rect, (long)g_ShadowW, (long)g_ShadowH))
		return;

	if(!g_pOverlayTex)
		g_pOverlayTex = d9_TexCreate(g_ShadowW, g_ShadowH, 1, D9F_8888);

	width = rect.right - rect.left;
	if(g_pOverlayTex && d9_TexLock(g_pOverlayTex, 0, &rect, (void**)&pBits, &pitch, FALSE))
	{
		for(y=rect.top; y < rect.bottom; y++)
			memcpy(pBits + (y - rect.top) * pitch, g_pOverlay + y * g_ShadowW + rect.left, width * sizeof(DWORD));

		d9_TexUnlock(g_pOverlayTex, 0);
		d9_Blit(g_pOverlayTex, g_ShadowW, g_ShadowH, &rect, &rect, TRUE, FALSE);
	}

	for(y=rect.top; y < rect.bottom; y++)
		memset(g_pOverlay + y * g_ShadowW + rect.left, 0, width * sizeof(DWORD));
}

// Before a draw that changes the screen: the changed pixels first, and the
// copy is no longer the screen.
static void emu_PreDraw()
{
	emu_FlushOverlay();
	g_nValidRects = 0;
}

static DWORD		g_ShadowGeneration = 0;

static BOOL emu_IsValid(const RECT *pRect)
{
	long i;

	// After a reset of the device the screen has a new picture.
	if(g_ShadowGeneration != d9_Generation())
	{
		g_ShadowGeneration = d9_Generation();
		g_nValidRects = 0;
		return(FALSE);
	}

	for(i=0; i < g_nValidRects; i++)
	{
		if(pRect->left >= g_ValidRects[i].left && pRect->top >= g_ValidRects[i].top &&
			pRect->right <= g_ValidRects[i].right && pRect->bottom <= g_ValidRects[i].bottom)
		{
			return(TRUE);
		}
	}

	return(FALSE);
}

// The copy of the rectangle made the screen's (read from the device).
static BOOL emu_ReadShadow(const RECT *pRect)
{
	RECT rect;

	if(emu_IsValid(pRect))
		return(TRUE);

	rect = *pRect;
	if(g_nValidRects >= MAX_VALID_RECTS)
	{
		rect.left = rect.top = 0;
		rect.right = (long)g_ShadowW;
		rect.bottom = (long)g_ShadowH;
		g_nValidRects = 0;
	}

	// The changed pixels are drawn first: the copy keeps them.
	emu_FlushOverlay();
	if(!d9_ReadScreen(&rect, g_pShadow + rect.top * g_ShadowW + rect.left, (long)(g_ShadowW * sizeof(DWORD))))
		return(FALSE);

	g_ValidRects[g_nValidRects++] = rect;
	return(TRUE);
}

static void emu_DescribeDevice()
{
	sprintf(g_EmuDesc, "d3d9.ren: %s", d9_Describe());
}


// ----------------------------------------------------------------------- //
// The settings from the engine's console variables.
// ----------------------------------------------------------------------- //

static DWORD emu_GetVar(char *pName, DWORD def)
{
	HRENDERVAR hVar;

	if(!g_pStruct)
		return(def);

	hVar = g_pStruct->GetParameter(pName);
	if(!hVar)
		return(def);

	return((DWORD)g_pStruct->GetParameterValueFloat(hVar));
}

// The device, when the screen surface is made.
static BOOL emu_CreateDevice(DWORD width, DWORD height, BOOL bFullScreen)
{
	D9Settings settings;
	DWORD i;

	memset(&settings, 0, sizeof(settings));
	settings.m_hWnd = g_hEmuWnd;
	settings.m_Width = width;
	settings.m_Height = height;
	settings.m_bFullScreen = bFullScreen;
	settings.m_VSync = emu_GetVar("VSync", 0);
	settings.m_Samples = emu_GetVar("Antialiasing", 0);

	if(!d9_Create(&settings))
	{
		sprintf(g_EmuDesc, "d3d9.ren: could not make a Direct3D 9 device");
		AddDebugMessage(0, g_EmuDesc);
		return(FALSE);
	}

	emu_FreeScreenCopies();
	g_pShadow = (DWORD*)malloc(width * height * sizeof(DWORD));
	g_pOverlay = (DWORD*)malloc(width * height * sizeof(DWORD));
	if(!g_pShadow || !g_pOverlay)
	{
		emu_FreeScreenCopies();
		d9_Destroy();
		return(FALSE);
	}

	memset(g_pOverlay, 0, width * height * sizeof(DWORD));
	g_ShadowW = width;
	g_ShadowH = height;

	if(!g_p565ToARGB)
	{
		g_p565ToARGB = (DWORD*)malloc(65536 * sizeof(DWORD));
		if(g_p565ToARGB)
		{
			DWORD r, g, b;
			for(i=0; i < 65536; i++)
			{
				r = (i >> 11) & 0x1F; g = (i >> 5) & 0x3F; b = i & 0x1F;
				g_p565ToARGB[i] = 0xFF000000 | (((r << 3) | (r >> 2)) << 16) |
					(((g << 2) | (g >> 4)) << 8) | ((b << 3) | (b >> 2));
			}
		}
	}

	emu_DescribeDevice();
	AddDebugMessage(0, g_EmuDesc);
	if(g_pStruct)
		g_pStruct->ConsolePrint(g_EmuDesc);
	return(TRUE);
}

static void emu_DestroyDevice()
{
	emu_FreeScreenCopies();
	d9_Destroy();
	strcpy(g_EmuDesc, "d3d9.ren: no device");
}


// ----------------------------------------------------------------------- //
// IDirect3DTexture2.
// ----------------------------------------------------------------------- //

#define EMU_UNSUPPORTED		{ return(DDERR_UNSUPPORTED); }

class CEmuTexture2 : public IDirect3DTexture2
{
public:
	ULONG			m_nRefs;
	CEmuSurface		*m_pSurface;

	STDMETHOD(QueryInterface)(REFIID riid, LPVOID *ppvObj);
	STDMETHOD_(ULONG,AddRef)() { return(++m_nRefs); }
	STDMETHOD_(ULONG,Release)();
	STDMETHOD(GetHandle)(LPDIRECT3DDEVICE2 a, LPD3DTEXTUREHANDLE b) EMU_UNSUPPORTED
	STDMETHOD(PaletteChanged)(DWORD a, DWORD b) { return(D3D_OK); }
	STDMETHOD(Load)(LPDIRECT3DTEXTURE2 pSrc);
};


// ----------------------------------------------------------------------- //
// IDirectDrawSurface4.
// ----------------------------------------------------------------------- //

#define SK_PLAIN	0
#define SK_TEXTURE	1
#define SK_SCREEN	2
#define SK_FRONT	3
#define SK_PRIMARY	4
#define SK_ZBUFFER	5

class CEmuSurface : public IDirectDrawSurface4
{
public:
	ULONG			m_nRefs;
	DWORD			m_Kind;
	DDSURFACEDESC2	m_Desc;			// width, height, caps, pixel format
	DWORD			m_Format;		// D9F_
	DWORD			m_Bpp;

	// SK_PLAIN
	BYTE			*m_pBits;
	long			m_Pitch;

	// SK_TEXTURE: the root (level 0) owns the texture and the other levels.
	CEmuSurface		*m_pRoot;
	D9Tex			*m_pTex;
	DWORD			m_Level;
	CEmuSurface		*m_pNextLevel;
	CEmuTexture2	*m_pTexture2;

	// A blit of this surface to the screen (SK_PLAIN, SK_TEXTURE).
	D9Tex			*m_pBlitTex;
	BOOL			m_bBlitDirty;
	DWORD			m_BlitKey;		// the key in m_pBlitTex (0xFFFFFFFF: none)
	BOOL			m_bHasKey;
	DWORD			m_Key;			// DDCKEY_SRCBLT

	// SK_FRONT: the back buffer.
	CEmuSurface		*m_pBack;

	// The lock.
	RECT			m_LockRect;
	DWORD			m_LockFlags;
	BOOL			m_bLocked;

					CEmuSurface(DWORD kind);
	void			Free();
	BOOL			CpuLock(BYTE **ppBits, long *pPitch, BOOL bReadOnly);
	void			CpuUnlock();
	BOOL			UpdateBlitTex(BOOL bKey, DWORD key);
	HRESULT			BltToScreen(RECT *pDest, CEmuSurface *pSrc, RECT *pSrcRect, BOOL bKey, DWORD key);
	HRESULT			CpuBlt(RECT *pDest, CEmuSurface *pSrc, RECT *pSrcRect, BOOL bKey, DWORD key);
	HRESULT			ColorFill(RECT *pDest, DWORD color);
	void			FullRect(RECT *pRect);

	STDMETHOD(QueryInterface)(REFIID riid, LPVOID *ppvObj);
	STDMETHOD_(ULONG,AddRef)();
	STDMETHOD_(ULONG,Release)();
	STDMETHOD(AddAttachedSurface)(LPDIRECTDRAWSURFACE4 a) { return(DD_OK); }
	STDMETHOD(AddOverlayDirtyRect)(LPRECT a) EMU_UNSUPPORTED
	STDMETHOD(Blt)(LPRECT pDestRect, LPDIRECTDRAWSURFACE4 pSrc, LPRECT pSrcRect, DWORD flags, LPDDBLTFX pFX);
	STDMETHOD(BltBatch)(LPDDBLTBATCH a, DWORD b, DWORD c) EMU_UNSUPPORTED
	STDMETHOD(BltFast)(DWORD x, DWORD y, LPDIRECTDRAWSURFACE4 pSrc, LPRECT pSrcRect, DWORD flags);
	STDMETHOD(DeleteAttachedSurface)(DWORD a, LPDIRECTDRAWSURFACE4 b) { return(DD_OK); }
	STDMETHOD(EnumAttachedSurfaces)(LPVOID pContext, LPDDENUMSURFACESCALLBACK2 pCallback);
	STDMETHOD(EnumOverlayZOrders)(DWORD a, LPVOID b, LPDDENUMSURFACESCALLBACK2 c) EMU_UNSUPPORTED
	STDMETHOD(Flip)(LPDIRECTDRAWSURFACE4 a, DWORD b);
	STDMETHOD(GetAttachedSurface)(LPDDSCAPS2 pCaps, LPDIRECTDRAWSURFACE4 *ppSurface);
	STDMETHOD(GetBltStatus)(DWORD a) { return(DD_OK); }
	STDMETHOD(GetCaps)(LPDDSCAPS2 pCaps) { *pCaps = m_Desc.ddsCaps; return(DD_OK); }
	STDMETHOD(GetClipper)(LPDIRECTDRAWCLIPPER *a) EMU_UNSUPPORTED
	STDMETHOD(GetColorKey)(DWORD flags, LPDDCOLORKEY pKey);
	STDMETHOD(GetDC)(HDC *a) EMU_UNSUPPORTED
	STDMETHOD(GetFlipStatus)(DWORD a) { return(DD_OK); }
	STDMETHOD(GetOverlayPosition)(LPLONG a, LPLONG b) EMU_UNSUPPORTED
	STDMETHOD(GetPalette)(LPDIRECTDRAWPALETTE *a) EMU_UNSUPPORTED
	STDMETHOD(GetPixelFormat)(LPDDPIXELFORMAT pPF) { *pPF = m_Desc.ddpfPixelFormat; return(DD_OK); }
	STDMETHOD(GetSurfaceDesc)(LPDDSURFACEDESC2 pDesc);
	STDMETHOD(Initialize)(LPDIRECTDRAW a, LPDDSURFACEDESC2 b) { return(DDERR_ALREADYINITIALIZED); }
	STDMETHOD(IsLost)() { return(DD_OK); }
	STDMETHOD(Lock)(LPRECT pRect, LPDDSURFACEDESC2 pDesc, DWORD flags, HANDLE h);
	STDMETHOD(ReleaseDC)(HDC a) EMU_UNSUPPORTED
	STDMETHOD(Restore)() { return(DD_OK); }
	STDMETHOD(SetClipper)(LPDIRECTDRAWCLIPPER a) { return(DD_OK); }
	STDMETHOD(SetColorKey)(DWORD flags, LPDDCOLORKEY pKey);
	STDMETHOD(SetOverlayPosition)(LONG a, LONG b) EMU_UNSUPPORTED
	STDMETHOD(SetPalette)(LPDIRECTDRAWPALETTE a) EMU_UNSUPPORTED
	STDMETHOD(Unlock)(LPRECT pRect);
	STDMETHOD(UpdateOverlay)(LPRECT a, LPDIRECTDRAWSURFACE4 b, LPRECT c, DWORD d, LPDDOVERLAYFX e) EMU_UNSUPPORTED
	STDMETHOD(UpdateOverlayDisplay)(DWORD a) EMU_UNSUPPORTED
	STDMETHOD(UpdateOverlayZOrder)(DWORD a, LPDIRECTDRAWSURFACE4 b) EMU_UNSUPPORTED
	STDMETHOD(GetDDInterface)(LPVOID *ppDD);
	STDMETHOD(PageLock)(DWORD a) { return(DD_OK); }
	STDMETHOD(PageUnlock)(DWORD a) { return(DD_OK); }
	STDMETHOD(SetSurfaceDesc)(LPDDSURFACEDESC2 a, DWORD b) EMU_UNSUPPORTED
	STDMETHOD(SetPrivateData)(REFGUID a, LPVOID b, DWORD c, DWORD d) EMU_UNSUPPORTED
	STDMETHOD(GetPrivateData)(REFGUID a, LPVOID b, LPDWORD c) EMU_UNSUPPORTED
	STDMETHOD(FreePrivateData)(REFGUID a) EMU_UNSUPPORTED
	STDMETHOD(GetUniquenessValue)(LPDWORD a) EMU_UNSUPPORTED
	STDMETHOD(ChangeUniquenessValue)() EMU_UNSUPPORTED
};

CEmuSurface::CEmuSurface(DWORD kind)
{
	m_nRefs = 1;
	m_Kind = kind;
	memset(&m_Desc, 0, sizeof(m_Desc));
	m_Desc.dwSize = sizeof(m_Desc);
	m_Format = D9F_NONE;
	m_Bpp = 0;
	m_pBits = NULL;
	m_Pitch = 0;
	m_pRoot = NULL;
	m_pTex = NULL;
	m_Level = 0;
	m_pNextLevel = NULL;
	m_pTexture2 = NULL;
	m_pBlitTex = NULL;
	m_bBlitDirty = TRUE;
	m_BlitKey = 0xFFFFFFFF;
	m_bHasKey = FALSE;
	m_Key = 0;
	m_pBack = NULL;
	m_bLocked = FALSE;
	m_LockFlags = 0;
}

void CEmuSurface::FullRect(RECT *pRect)
{
	pRect->left = pRect->top = 0;
	pRect->right = (long)m_Desc.dwWidth;
	pRect->bottom = (long)m_Desc.dwHeight;
}

void CEmuSurface::Free()
{
	CEmuSurface *pLevel, *pNext;

	if(m_pBlitTex)
	{
		d9_TexFree(m_pBlitTex);
		m_pBlitTex = NULL;
	}

	switch(m_Kind)
	{
		case SK_PLAIN:
			if(m_pBits)
				free(m_pBits);
			m_pBits = NULL;
			break;

		case SK_TEXTURE:
			if(!m_pRoot)
			{
				for(pLevel=m_pNextLevel; pLevel; pLevel=pNext)
				{
					pNext = pLevel->m_pNextLevel;
					pLevel->Free();
					delete pLevel;
				}

				m_pNextLevel = NULL;
				if(m_pTex)
					d9_TexFree(m_pTex);
				m_pTex = NULL;
			}
			break;

		case SK_FRONT:
			// The back buffer stays (the drawing code can release it after
			// the front buffer), without its device.
			if(m_pBack)
			{
				m_pBack->Free();
				m_pBack->m_Kind = SK_ZBUFFER;
				m_pBack = NULL;
			}
			break;

		case SK_SCREEN:
			if(g_pEmuScreen == this)
			{
				g_pEmuScreen = NULL;
				emu_DestroyDevice();
			}
			break;
	}
}

STDMETHODIMP CEmuSurface::QueryInterface(REFIID riid, LPVOID *ppvObj)
{
	if(m_Kind == SK_TEXTURE && IsEqualIID(riid, IID_IDirect3DTexture2))
	{
		CEmuSurface *pRoot = m_pRoot ? m_pRoot : this;

		if(!pRoot->m_pTexture2)
		{
			pRoot->m_pTexture2 = new CEmuTexture2;
			if(!pRoot->m_pTexture2)
				return(E_OUTOFMEMORY);

			pRoot->m_pTexture2->m_nRefs = 0;
			pRoot->m_pTexture2->m_pSurface = pRoot;
			pRoot->AddRef();
		}

		pRoot->m_pTexture2->AddRef();
		*ppvObj = pRoot->m_pTexture2;
		return(DD_OK);
	}

	if(IsEqualIID(riid, IID_IDirectDrawSurface4) || IsEqualIID(riid, IID_IUnknown))
	{
		AddRef();
		*ppvObj = this;
		return(DD_OK);
	}

	// No IDirectDrawColorControl and no IDirectDrawGammaControl: as Wine's
	// DirectDraw, d3d.ren then sets no gamma.
	*ppvObj = NULL;
	return(E_NOINTERFACE);
}

STDMETHODIMP_(ULONG) CEmuSurface::AddRef()
{
	return(++m_nRefs);
}

STDMETHODIMP_(ULONG) CEmuSurface::Release()
{
	ULONG n;

	if(m_nRefs == 0)
		return(0);

	n = --m_nRefs;
	if(n == 0)
	{
		// A mipmap level and the back buffer go with their root.
		if(m_Kind == SK_TEXTURE && m_pRoot)
			return(0);

		if(m_Kind == SK_SCREEN && g_pEmuScreen == this && m_Desc.ddsCaps.dwCaps & DDSCAPS_BACKBUFFER)
			return(0);

		Free();
		delete this;
	}

	return(n);
}

STDMETHODIMP CEmuSurface::GetColorKey(DWORD flags, LPDDCOLORKEY pKey)
{
	if(!m_bHasKey)
		return(DDERR_NOCOLORKEY);

	pKey->dwColorSpaceLowValue = pKey->dwColorSpaceHighValue = m_Key;
	return(DD_OK);
}

STDMETHODIMP CEmuSurface::SetColorKey(DWORD flags, LPDDCOLORKEY pKey)
{
	if(!(flags & DDCKEY_SRCBLT))
		return(DD_OK);

	if(!pKey)
	{
		m_bHasKey = FALSE;
		return(DD_OK);
	}

	m_bHasKey = TRUE;
	m_Key = pKey->dwColorSpaceLowValue;
	return(DD_OK);
}

STDMETHODIMP CEmuSurface::GetSurfaceDesc(LPDDSURFACEDESC2 pDesc)
{
	DWORD size;

	size = pDesc->dwSize;
	if(size > sizeof(DDSURFACEDESC2) || size < sizeof(DDSURFACEDESC))
		size = sizeof(DDSURFACEDESC2);

	memcpy(pDesc, &m_Desc, size);
	pDesc->dwSize = size;
	return(DD_OK);
}

STDMETHODIMP CEmuSurface::GetDDInterface(LPVOID *ppDD)
{
	*ppDD = (LPVOID)g_pEmuDD4;
	return(g_pEmuDD4 ? DD_OK : DDERR_GENERIC);
}

STDMETHODIMP CEmuSurface::EnumAttachedSurfaces(LPVOID pContext, LPDDENUMSURFACESCALLBACK2 pCallback)
{
	if(m_Kind == SK_FRONT && m_pBack)
	{
		m_pBack->AddRef();
		pCallback(m_pBack, &m_pBack->m_Desc, pContext);
	}
	else if(m_Kind == SK_TEXTURE && m_pNextLevel)
	{
		m_pNextLevel->AddRef();
		pCallback(m_pNextLevel, &m_pNextLevel->m_Desc, pContext);
	}

	return(DD_OK);
}

STDMETHODIMP CEmuSurface::GetAttachedSurface(LPDDSCAPS2 pCaps, LPDIRECTDRAWSURFACE4 *ppSurface)
{
	CEmuSurface *pRoot, *pLevel;
	DWORD width, height;

	*ppSurface = NULL;
	if(m_Kind == SK_FRONT && m_pBack)
	{
		m_pBack->AddRef();
		*ppSurface = m_pBack;
		return(DD_OK);
	}

	if(m_Kind != SK_TEXTURE)
		return(DDERR_NOTFOUND);

	// The next mipmap level, made the first time.
	pRoot = m_pRoot ? m_pRoot : this;
	if(!m_pNextLevel)
	{
		if(m_Level + 1 >= pRoot->m_Desc.dwMipMapCount)
			return(DDERR_NOTFOUND);

		pLevel = new CEmuSurface(SK_TEXTURE);
		if(!pLevel)
			return(DDERR_OUTOFMEMORY);

		width = m_Desc.dwWidth >> 1;
		height = m_Desc.dwHeight >> 1;
		pLevel->m_Desc = pRoot->m_Desc;
		pLevel->m_Desc.dwWidth = width ? width : 1;
		pLevel->m_Desc.dwHeight = height ? height : 1;
		pLevel->m_Desc.lPitch = pLevel->m_Desc.dwWidth * pRoot->m_Bpp;
		pLevel->m_Desc.dwMipMapCount = pRoot->m_Desc.dwMipMapCount - (m_Level + 1);
		pLevel->m_Desc.ddsCaps.dwCaps |= DDSCAPS_MIPMAP;
		pLevel->m_Format = pRoot->m_Format;
		pLevel->m_Bpp = pRoot->m_Bpp;
		pLevel->m_pRoot = pRoot;
		pLevel->m_pTex = pRoot->m_pTex;
		pLevel->m_Level = m_Level + 1;
		pLevel->m_nRefs = 0;
		m_pNextLevel = pLevel;
	}

	m_pNextLevel->AddRef();
	*ppSurface = m_pNextLevel;
	return(DD_OK);
}

BOOL CEmuSurface::CpuLock(BYTE **ppBits, long *pPitch, BOOL bReadOnly)
{
	if(m_Kind == SK_PLAIN)
	{
		*ppBits = m_pBits;
		*pPitch = m_Pitch;
		return(m_pBits != NULL);
	}

	if(m_Kind == SK_TEXTURE)
		return(d9_TexLock(m_pTex, m_Level, NULL, (void**)ppBits, pPitch, bReadOnly));

	return(FALSE);
}

void CEmuSurface::CpuUnlock()
{
	if(m_Kind == SK_TEXTURE)
		d9_TexUnlock(m_pTex, m_Level);
}

STDMETHODIMP CEmuSurface::Lock(LPRECT pRect, LPDDSURFACEDESC2 pDesc, DWORD flags, HANDLE h)
{
	RECT rect;
	BYTE *pBits;
	long pitch, y, width, height;

	if(!pDesc)
		return(DDERR_INVALIDPARAMS);

	if(pRect)
		rect = *pRect;
	else
		FullRect(&rect);

	if(!emu_ClipRect(&rect, (long)m_Desc.dwWidth, (long)m_Desc.dwHeight))
		return(DDERR_INVALIDRECT);

	pBits = NULL;
	pitch = 0;
	switch(m_Kind)
	{
		case SK_PLAIN:
			if(!m_pBits)
				return(DDERR_GENERIC);
			pBits = m_pBits + rect.top * m_Pitch + rect.left * m_Bpp;
			pitch = m_Pitch;
			break;

		case SK_TEXTURE:
			if(!d9_TexLock(m_pTex, m_Level, pRect ? &rect : NULL, (void**)&pBits, &pitch, (flags & DDLOCK_READONLY) != 0))
				return(DDERR_GENERIC);
			break;

		case SK_SCREEN:
			EMU_TRACE("LOCKSCREEN %ld %ld %ld %ld %lx", rect.left, rect.top, rect.right, rect.bottom, flags);
			if(!g_pShadow || !emu_ReadShadow(&rect))
				return(DDERR_GENERIC);

			pBits = (BYTE*)(g_pShadow + rect.top * g_ShadowW + rect.left);
			pitch = (long)(g_ShadowW * sizeof(DWORD));
			if(!(flags & DDLOCK_READONLY))
			{
				// The rectangle as it is now: the Unlock draws the pixels
				// that changed.
				width = rect.right - rect.left;
				height = rect.bottom - rect.top;
				if((DWORD)(width * height) > g_LockSnapSize)
				{
					if(g_pLockSnap)
						free(g_pLockSnap);
					g_pLockSnap = (DWORD*)malloc(width * height * sizeof(DWORD));
					g_LockSnapSize = g_pLockSnap ? (DWORD)(width * height) : 0;
					if(!g_pLockSnap)
						return(DDERR_OUTOFMEMORY);
				}

				for(y=0; y < height; y++)
					memcpy(g_pLockSnap + y * width, g_pShadow + (rect.top + y) * g_ShadowW + rect.left, width * sizeof(DWORD));
			}
			break;

		default:
			return(DDERR_UNSUPPORTED);
	}

	m_LockRect = rect;
	m_LockFlags = flags;
	m_bLocked = TRUE;

	memcpy(pDesc, &m_Desc, sizeof(DDSURFACEDESC2) < pDesc->dwSize ? sizeof(DDSURFACEDESC2) : pDesc->dwSize);
	pDesc->dwSize = sizeof(DDSURFACEDESC2);
	pDesc->dwFlags |= DDSD_LPSURFACE | DDSD_PITCH;
	pDesc->lpSurface = pBits;
	pDesc->lPitch = pitch;
	return(DD_OK);
}

STDMETHODIMP CEmuSurface::Unlock(LPRECT pRect)
{
	long x, y, width, height;
	DWORD *pNow, *pOld, *pOut;
	RECT changed;
	BOOL bChanged;

	if(!m_bLocked)
		return(DDERR_NOTLOCKED);

	m_bLocked = FALSE;
	switch(m_Kind)
	{
		case SK_PLAIN:
			if(!(m_LockFlags & DDLOCK_READONLY))
				m_bBlitDirty = TRUE;
			break;

		case SK_TEXTURE:
			d9_TexUnlock(m_pTex, m_Level);
			if(!(m_LockFlags & DDLOCK_READONLY))
				m_bBlitDirty = TRUE;
			break;

		case SK_SCREEN:
			if(m_LockFlags & DDLOCK_READONLY)
				break;

			width = m_LockRect.right - m_LockRect.left;
			height = m_LockRect.bottom - m_LockRect.top;
			bChanged = FALSE;
			changed.left = changed.top = 0x7FFFFFFF;
			changed.right = changed.bottom = -1;
			for(y=0; y < height; y++)
			{
				pNow = g_pShadow + (m_LockRect.top + y) * g_ShadowW + m_LockRect.left;
				pOld = g_pLockSnap + y * width;
				pOut = g_pOverlay + (m_LockRect.top + y) * g_ShadowW + m_LockRect.left;
				for(x=0; x < width; x++)
				{
					if(pNow[x] != pOld[x])
					{
						pOut[x] = pNow[x] | 0xFF000000;
						if(m_LockRect.left + x < changed.left) changed.left = m_LockRect.left + x;
						if(m_LockRect.left + x >= changed.right) changed.right = m_LockRect.left + x + 1;
						if(m_LockRect.top + y < changed.top) changed.top = m_LockRect.top + y;
						changed.bottom = m_LockRect.top + y + 1;
						bChanged = TRUE;
					}
				}
			}

			if(bChanged)
			{
				if(g_bPending)
					emu_UnionRect(&g_PendingRect, &changed);
				else
					g_PendingRect = changed;
				g_bPending = TRUE;
			}
			break;
	}

	return(DD_OK);
}

// The A8R8G8B8 copy of the surface that a blit to the screen draws.
BOOL CEmuSurface::UpdateBlitTex(BOOL bKey, DWORD key)
{
	BYTE *pSrc, *pDest, *pSrcLine;
	DWORD *pDestLine, p, keyMask, wantKey;
	long srcPitch, destPitch, x, y, width, height;

	wantKey = bKey ? key : 0xFFFFFFFF;
	if(m_pBlitTex && !d9_TexValid(m_pBlitTex))
	{
		d9_TexFree(m_pBlitTex);
		m_pBlitTex = NULL;
	}

	if(!m_pBlitTex)
	{
		m_pBlitTex = d9_TexCreate(m_Desc.dwWidth, m_Desc.dwHeight, 1, D9F_8888);
		if(!m_pBlitTex)
			return(FALSE);
		m_bBlitDirty = TRUE;
	}

	if(!m_bBlitDirty && m_BlitKey == wantKey)
		return(TRUE);

	if(!CpuLock(&pSrc, &srcPitch, TRUE))
		return(FALSE);

	if(!d9_TexLock(m_pBlitTex, 0, NULL, (void**)&pDest, &destPitch, FALSE))
	{
		CpuUnlock();
		return(FALSE);
	}

	width = (long)m_Desc.dwWidth;
	height = (long)m_Desc.dwHeight;
	keyMask = (m_Bpp == 4) ? 0xFFFFFF : 0xFFFF;
	for(y=0; y < height; y++)
	{
		pSrcLine = pSrc + y * srcPitch;
		pDestLine = (DWORD*)(pDest + y * destPitch);
		for(x=0; x < width; x++)
		{
			p = emu_GetPixel(pSrcLine, x, m_Bpp);
			if(bKey && (p & keyMask) == (key & keyMask))
				pDestLine[x] = 0;
			else
				pDestLine[x] = emu_ToARGB(m_Format, p) | 0xFF000000;
		}
	}

	d9_TexUnlock(m_pBlitTex, 0);
	CpuUnlock();
	m_bBlitDirty = FALSE;
	m_BlitKey = wantKey;
	return(TRUE);
}

HRESULT CEmuSurface::BltToScreen(RECT *pDest, CEmuSurface *pSrc, RECT *pSrcRect, BOOL bKey, DWORD key)
{
	BOOL bLinear;

	if(pSrc->m_Kind != SK_PLAIN && pSrc->m_Kind != SK_TEXTURE)
		return(DDERR_UNSUPPORTED);

	emu_PreDraw();
	if(!pSrc->UpdateBlitTex(bKey, key))
		return(DDERR_GENERIC);

	// M-22 scales the HUD and the menus with blits to a larger rectangle:
	// those are filtered (DirectDraw's stretch takes the nearest pixel).
	// A blit of the same size stays exact.
	bLinear = (pDest->right - pDest->left) != (pSrcRect->right - pSrcRect->left) ||
		(pDest->bottom - pDest->top) != (pSrcRect->bottom - pSrcRect->top);
	d9_Blit(pSrc->m_pBlitTex, pSrc->m_Desc.dwWidth, pSrc->m_Desc.dwHeight, pSrcRect, pDest, bKey, bLinear);
	return(DD_OK);
}

// A blit between two surfaces in memory: nearest pixel, a color key.
HRESULT CEmuSurface::CpuBlt(RECT *pDest, CEmuSurface *pSrc, RECT *pSrcRect, BOOL bKey, DWORD key)
{
	BYTE *pD, *pS, *pDLine, *pSLine;
	long dPitch, sPitch, x, y, dw, dh, sw, sh, sx, sy;
	DWORD p, keyMask;
	BOOL bSame;

	if(pSrc == this)
		return(DDERR_UNSUPPORTED);

	if(!pSrc->CpuLock(&pS, &sPitch, TRUE))
		return(DDERR_GENERIC);

	if(!CpuLock(&pD, &dPitch, FALSE))
	{
		pSrc->CpuUnlock();
		return(DDERR_GENERIC);
	}

	dw = pDest->right - pDest->left;
	dh = pDest->bottom - pDest->top;
	sw = pSrcRect->right - pSrcRect->left;
	sh = pSrcRect->bottom - pSrcRect->top;
	bSame = (m_Format == pSrc->m_Format);
	keyMask = (pSrc->m_Bpp == 4) ? 0xFFFFFF : 0xFFFF;

	if(bSame && !bKey && dw == sw && dh == sh)
	{
		for(y=0; y < dh; y++)
		{
			memcpy(pD + (pDest->top + y) * dPitch + pDest->left * m_Bpp,
				pS + (pSrcRect->top + y) * sPitch + pSrcRect->left * pSrc->m_Bpp, dw * m_Bpp);
		}
	}
	else if(dw > 0 && dh > 0 && sw > 0 && sh > 0)
	{
		for(y=0; y < dh; y++)
		{
			sy = pSrcRect->top + (y * sh) / dh;
			pSLine = pS + sy * sPitch;
			pDLine = pD + (pDest->top + y) * dPitch;
			for(x=0; x < dw; x++)
			{
				sx = pSrcRect->left + (x * sw) / dw;
				p = emu_GetPixel(pSLine, sx, pSrc->m_Bpp);
				if(bKey && (p & keyMask) == (key & keyMask))
					continue;

				if(!bSame)
					p = emu_FromARGB(m_Format, emu_ToARGB(pSrc->m_Format, p));

				emu_PutPixel(pDLine, pDest->left + x, m_Bpp, p);
			}
		}
	}

	CpuUnlock();
	pSrc->CpuUnlock();
	m_bBlitDirty = TRUE;
	return(DD_OK);
}

HRESULT CEmuSurface::ColorFill(RECT *pDest, DWORD color)
{
	BYTE *pBits, *pLine;
	long pitch, x, y;

	if(m_Kind == SK_SCREEN)
	{
		emu_PreDraw();
		d9_Clear(1, pDest, D9CLEAR_TARGET, color | 0xFF000000, 1.0f);
		return(DD_OK);
	}

	if(m_Kind == SK_FRONT || m_Kind == SK_PRIMARY)
		return(DD_OK);

	if(!CpuLock(&pBits, &pitch, FALSE))
		return(DDERR_GENERIC);

	for(y=pDest->top; y < pDest->bottom; y++)
	{
		pLine = pBits + y * pitch;
		for(x=pDest->left; x < pDest->right; x++)
			emu_PutPixel(pLine, x, m_Bpp, color);
	}

	CpuUnlock();
	m_bBlitDirty = TRUE;
	return(DD_OK);
}

STDMETHODIMP CEmuSurface::Blt(LPRECT pDestRect, LPDIRECTDRAWSURFACE4 pSrc, LPRECT pSrcRect, DWORD flags, LPDDBLTFX pFX)
{
	CEmuSurface *pSource;
	RECT dest, src;
	BOOL bKey;
	DWORD key;

	if(pDestRect)
		dest = *pDestRect;
	else
		FullRect(&dest);

	if(flags & DDBLT_COLORFILL)
	{
		if(!emu_ClipRect(&dest, (long)m_Desc.dwWidth, (long)m_Desc.dwHeight))
			return(DD_OK);
		return(ColorFill(&dest, pFX ? pFX->dwFillColor : 0));
	}

	pSource = (CEmuSurface*)pSrc;
	if(!pSource)
		return(DDERR_INVALIDPARAMS);

	// The window's primary surface: d3d_SwapBuffers presents (ddemu_Present).
	if(m_Kind == SK_PRIMARY || m_Kind == SK_FRONT)
		return(DD_OK);

	if(pSrcRect)
		src = *pSrcRect;
	else
		pSource->FullRect(&src);

	bKey = FALSE;
	key = 0;
	if((flags & DDBLT_KEYSRCOVERRIDE) && pFX)
	{
		bKey = TRUE;
		key = pFX->ddckSrcColorkey.dwColorSpaceLowValue;
	}
	else if((flags & DDBLT_KEYSRC) && pSource->m_bHasKey)
	{
		bKey = TRUE;
		key = pSource->m_Key;
	}

	if(src.right <= src.left || src.bottom <= src.top || dest.right <= dest.left || dest.bottom <= dest.top)
		return(DD_OK);

	if(m_Kind == SK_SCREEN)
	{
		EMU_TRACE("BLT %ld %ld %ld %ld from %ld %ld %ld %ld key %d kind %lu", dest.left, dest.top, dest.right, dest.bottom,
			src.left, src.top, src.right, src.bottom, bKey, pSource->m_Kind);
		return(BltToScreen(&dest, pSource, &src, bKey, key));
	}

	if(!emu_ClipRect(&dest, (long)m_Desc.dwWidth, (long)m_Desc.dwHeight) ||
		!emu_ClipRect(&src, (long)pSource->m_Desc.dwWidth, (long)pSource->m_Desc.dwHeight))
	{
		return(DD_OK);
	}

	return(CpuBlt(&dest, pSource, &src, bKey, key));
}

STDMETHODIMP CEmuSurface::BltFast(DWORD x, DWORD y, LPDIRECTDRAWSURFACE4 pSrc, LPRECT pSrcRect, DWORD flags)
{
	CEmuSurface *pSource;
	RECT src, dest;
	DDBLTFX fx;

	pSource = (CEmuSurface*)pSrc;
	if(!pSource)
		return(DDERR_INVALIDPARAMS);

	if(pSrcRect)
		src = *pSrcRect;
	else
		pSource->FullRect(&src);

	dest.left = (long)x;
	dest.top = (long)y;
	dest.right = dest.left + (src.right - src.left);
	dest.bottom = dest.top + (src.bottom - src.top);

	memset(&fx, 0, sizeof(fx));
	fx.dwSize = sizeof(fx);
	return(Blt(&dest, pSrc, &src, (flags & DDBLTFAST_SRCCOLORKEY) ? DDBLT_KEYSRC : 0, &fx));
}

STDMETHODIMP CEmuSurface::Flip(LPDIRECTDRAWSURFACE4 a, DWORD b)
{
	ddemu_Present();
	return(DD_OK);
}


// IDirect3DTexture2 (needs CEmuSurface).

STDMETHODIMP CEmuTexture2::QueryInterface(REFIID riid, LPVOID *ppvObj)
{
	return(m_pSurface->QueryInterface(riid, ppvObj));
}

STDMETHODIMP_(ULONG) CEmuTexture2::Release()
{
	ULONG n;
	CEmuSurface *pSurface;

	if(m_nRefs == 0)
		return(0);

	n = --m_nRefs;
	if(n == 0)
	{
		pSurface = m_pSurface;
		pSurface->m_pTexture2 = NULL;
		delete this;
		pSurface->Release();
	}

	return(n);
}

// Copies all the levels of pSrc (the same size and format) to this.
STDMETHODIMP CEmuTexture2::Load(LPDIRECT3DTEXTURE2 pSrcTex)
{
	CEmuSurface *pDest, *pSrc;
	DDSCAPS2 caps;
	LPDIRECTDRAWSURFACE4 pNext;
	RECT rect;
	HRESULT hResult;

	if(!pSrcTex)
		return(DDERR_INVALIDPARAMS);

	pDest = m_pSurface;
	pSrc = ((CEmuTexture2*)pSrcTex)->m_pSurface;
	memset(&caps, 0, sizeof(caps));
	caps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;

	while(pDest && pSrc)
	{
		pDest->FullRect(&rect);
		hResult = pDest->CpuBlt(&rect, pSrc, &rect, FALSE, 0);
		if(hResult != DD_OK)
			return(hResult);

		if(pDest->GetAttachedSurface(&caps, &pNext) != DD_OK)
			break;
		pDest = (CEmuSurface*)pNext;
		pDest->Release();

		if(pSrc->GetAttachedSurface(&caps, &pNext) != DD_OK)
			break;
		pSrc = (CEmuSurface*)pNext;
		pSrc->Release();
	}

	return(D3D_OK);
}


// ----------------------------------------------------------------------- //
// IDirect3DMaterial3, IDirect3DViewport3.
// ----------------------------------------------------------------------- //

class CEmuMaterial : public IDirect3DMaterial3
{
public:
	ULONG		m_nRefs;
	D3DMATERIAL	m_Mat;

	STDMETHOD(QueryInterface)(REFIID riid, LPVOID *ppvObj) { *ppvObj = NULL; return(E_NOINTERFACE); }
	STDMETHOD_(ULONG,AddRef)() { return(++m_nRefs); }
	STDMETHOD_(ULONG,Release)() { ULONG n = --m_nRefs; if(!n) delete this; return(n); }
	STDMETHOD(SetMaterial)(LPD3DMATERIAL pMat) { memcpy(&m_Mat, pMat, sizeof(m_Mat)); return(D3D_OK); }
	STDMETHOD(GetMaterial)(LPD3DMATERIAL pMat) { memcpy(pMat, &m_Mat, sizeof(m_Mat)); return(D3D_OK); }
	STDMETHOD(GetHandle)(LPDIRECT3DDEVICE3 a, LPD3DMATERIALHANDLE pHandle) { *pHandle = (D3DMATERIALHANDLE)this; return(D3D_OK); }
};

class CEmuViewport : public IDirect3DViewport3
{
public:
	ULONG				m_nRefs;
	D3DVIEWPORT2		m_VP;
	D3DMATERIALHANDLE	m_hBackground;

	DWORD	BackColor();

	STDMETHOD(QueryInterface)(REFIID riid, LPVOID *ppvObj) { *ppvObj = NULL; return(E_NOINTERFACE); }
	STDMETHOD_(ULONG,AddRef)() { return(++m_nRefs); }
	STDMETHOD_(ULONG,Release)() { ULONG n = --m_nRefs; if(!n) delete this; return(n); }
	STDMETHOD(Initialize)(LPDIRECT3D a) { return(DDERR_ALREADYINITIALIZED); }
	STDMETHOD(GetViewport)(LPD3DVIEWPORT a) EMU_UNSUPPORTED
	STDMETHOD(SetViewport)(LPD3DVIEWPORT a) { return(D3D_OK); }
	STDMETHOD(TransformVertices)(DWORD a, LPD3DTRANSFORMDATA b, DWORD c, LPDWORD d) EMU_UNSUPPORTED
	STDMETHOD(LightElements)(DWORD a, LPD3DLIGHTDATA b) EMU_UNSUPPORTED
	STDMETHOD(SetBackground)(D3DMATERIALHANDLE h) { m_hBackground = h; return(D3D_OK); }
	STDMETHOD(GetBackground)(LPD3DMATERIALHANDLE a, LPBOOL b) EMU_UNSUPPORTED
	STDMETHOD(SetBackgroundDepth)(LPDIRECTDRAWSURFACE a) EMU_UNSUPPORTED
	STDMETHOD(GetBackgroundDepth)(LPDIRECTDRAWSURFACE *a, LPBOOL b) EMU_UNSUPPORTED
	STDMETHOD(Clear)(DWORD nRects, LPD3DRECT pRects, DWORD flags);
	STDMETHOD(AddLight)(LPDIRECT3DLIGHT a) EMU_UNSUPPORTED
	STDMETHOD(DeleteLight)(LPDIRECT3DLIGHT a) EMU_UNSUPPORTED
	STDMETHOD(NextLight)(LPDIRECT3DLIGHT a, LPDIRECT3DLIGHT *b, DWORD c) EMU_UNSUPPORTED
	STDMETHOD(GetViewport2)(LPD3DVIEWPORT2 pVP) { memcpy(pVP, &m_VP, sizeof(m_VP)); return(D3D_OK); }
	STDMETHOD(SetViewport2)(LPD3DVIEWPORT2 pVP) { memcpy(&m_VP, pVP, sizeof(m_VP)); return(D3D_OK); }
	STDMETHOD(SetBackgroundDepth2)(LPDIRECTDRAWSURFACE4 a) EMU_UNSUPPORTED
	STDMETHOD(GetBackgroundDepth2)(LPDIRECTDRAWSURFACE4 *a, LPBOOL b) EMU_UNSUPPORTED
	STDMETHOD(Clear2)(DWORD nRects, LPD3DRECT pRects, DWORD flags, D3DCOLOR color, D3DVALUE z, DWORD stencil);
};

static BYTE emu_ColorByte(float f)
{
	if(f <= 0.0f)
		return(0);
	if(f >= 1.0f)
		return(255);
	return((BYTE)(f * 255.0f + 0.5f));
}

DWORD CEmuViewport::BackColor()
{
	CEmuMaterial *pMat = (CEmuMaterial*)m_hBackground;

	if(!pMat)
		return(0);

	return((emu_ColorByte(pMat->m_Mat.diffuse.r) << 16) | (emu_ColorByte(pMat->m_Mat.diffuse.g) << 8) |
		emu_ColorByte(pMat->m_Mat.diffuse.b));
}

STDMETHODIMP CEmuViewport::Clear(DWORD nRects, LPD3DRECT pRects, DWORD flags)
{
	return(Clear2(nRects, pRects, flags, BackColor(), 1.0f, 0));
}

STDMETHODIMP CEmuViewport::Clear2(DWORD nRects, LPD3DRECT pRects, DWORD flags, D3DCOLOR color, D3DVALUE z, DWORD stencil)
{
	DWORD d9Flags;

	d9Flags = 0;
	if(flags & D3DCLEAR_TARGET)
		d9Flags |= D9CLEAR_TARGET;
	if(flags & D3DCLEAR_ZBUFFER)
		d9Flags |= D9CLEAR_ZBUFFER;

	if(d9Flags & D9CLEAR_TARGET)
		emu_PreDraw();

	EMU_TRACE("CLEAR %lu %lx %lx %g", nRects, flags, color, z);
	// D3DRECT and RECT have the same layout.
	d9_Clear(nRects, (const RECT*)pRects, d9Flags, color, z);
	return(D3D_OK);
}


// ----------------------------------------------------------------------- //
// IDirect3DDevice3.
// ----------------------------------------------------------------------- //

#define EMU_RS_COUNT	256
#define EMU_TSS_COUNT	32

class CEmuDevice : public IDirect3DDevice3
{
public:
	ULONG				m_nRefs;
	DWORD				m_RS[EMU_RS_COUNT];			// the Direct3D 6 values, for GetRenderState
	DWORD				m_TSS[D9_STAGES][EMU_TSS_COUNT];
	CEmuTexture2		*m_pTex[D9_STAGES];
	BOOL				m_bLegacyBlend;			// TEXTUREMAPBLEND was set (Wine's rule)
	LPDIRECT3DVIEWPORT3	m_pViewport;

					CEmuDevice();
	void			SetTexMapBlend(DWORD blend);
	void			SetSamp(DWORD stage, DWORD state, DWORD value) { d9_SetSamplerState(stage, state, value); }
	BOOL			FogVerts(DWORD *pFVF, LPVOID *ppVerts, DWORD nVerts);

	STDMETHOD(QueryInterface)(REFIID riid, LPVOID *ppvObj) { *ppvObj = NULL; return(E_NOINTERFACE); }
	STDMETHOD_(ULONG,AddRef)() { return(++m_nRefs); }
	STDMETHOD_(ULONG,Release)();
	STDMETHOD(GetCaps)(LPD3DDEVICEDESC pHal, LPD3DDEVICEDESC pHel);
	STDMETHOD(GetStats)(LPD3DSTATS a) EMU_UNSUPPORTED
	STDMETHOD(AddViewport)(LPDIRECT3DVIEWPORT3 a) { return(D3D_OK); }
	STDMETHOD(DeleteViewport)(LPDIRECT3DVIEWPORT3 a) { return(D3D_OK); }
	STDMETHOD(NextViewport)(LPDIRECT3DVIEWPORT3 a, LPDIRECT3DVIEWPORT3 *b, DWORD c) EMU_UNSUPPORTED
	STDMETHOD(EnumTextureFormats)(LPD3DENUMPIXELFORMATSCALLBACK pCallback, LPVOID pContext);
	STDMETHOD(BeginScene)() { return(D3D_OK); }
	STDMETHOD(EndScene)() { return(D3D_OK); }
	STDMETHOD(GetDirect3D)(LPDIRECT3D3 *a) EMU_UNSUPPORTED
	STDMETHOD(SetCurrentViewport)(LPDIRECT3DVIEWPORT3 pVP) { m_pViewport = pVP; return(D3D_OK); }
	STDMETHOD(GetCurrentViewport)(LPDIRECT3DVIEWPORT3 *ppVP) { *ppVP = m_pViewport; if(m_pViewport) m_pViewport->AddRef(); return(D3D_OK); }
	STDMETHOD(SetRenderTarget)(LPDIRECTDRAWSURFACE4 a, DWORD b) EMU_UNSUPPORTED
	STDMETHOD(GetRenderTarget)(LPDIRECTDRAWSURFACE4 *a) EMU_UNSUPPORTED
	STDMETHOD(Begin)(D3DPRIMITIVETYPE a, DWORD b, DWORD c) EMU_UNSUPPORTED
	STDMETHOD(BeginIndexed)(D3DPRIMITIVETYPE a, DWORD b, LPVOID c, DWORD d, DWORD e) EMU_UNSUPPORTED
	STDMETHOD(Vertex)(LPVOID a) EMU_UNSUPPORTED
	STDMETHOD(Index)(WORD a) EMU_UNSUPPORTED
	STDMETHOD(End)(DWORD a) EMU_UNSUPPORTED
	STDMETHOD(GetRenderState)(D3DRENDERSTATETYPE state, LPDWORD pValue);
	STDMETHOD(SetRenderState)(D3DRENDERSTATETYPE state, DWORD value);
	STDMETHOD(GetLightState)(D3DLIGHTSTATETYPE a, LPDWORD b) EMU_UNSUPPORTED
	STDMETHOD(SetLightState)(D3DLIGHTSTATETYPE a, DWORD b) { return(D3D_OK); }
	STDMETHOD(SetTransform)(D3DTRANSFORMSTATETYPE a, LPD3DMATRIX b) { return(D3D_OK); }
	STDMETHOD(GetTransform)(D3DTRANSFORMSTATETYPE a, LPD3DMATRIX b) EMU_UNSUPPORTED
	STDMETHOD(MultiplyTransform)(D3DTRANSFORMSTATETYPE a, LPD3DMATRIX b) EMU_UNSUPPORTED
	STDMETHOD(DrawPrimitive)(D3DPRIMITIVETYPE type, DWORD fvf, LPVOID pVerts, DWORD nVerts, DWORD flags);
	STDMETHOD(DrawIndexedPrimitive)(D3DPRIMITIVETYPE type, DWORD fvf, LPVOID pVerts, DWORD nVerts,
		LPWORD pIndices, DWORD nIndices, DWORD flags);
	STDMETHOD(SetClipStatus)(LPD3DCLIPSTATUS a) EMU_UNSUPPORTED
	STDMETHOD(GetClipStatus)(LPD3DCLIPSTATUS a) EMU_UNSUPPORTED
	STDMETHOD(DrawPrimitiveStrided)(D3DPRIMITIVETYPE a, DWORD b, LPD3DDRAWPRIMITIVESTRIDEDDATA c, DWORD d, DWORD e) EMU_UNSUPPORTED
	STDMETHOD(DrawIndexedPrimitiveStrided)(D3DPRIMITIVETYPE a, DWORD b, LPD3DDRAWPRIMITIVESTRIDEDDATA c, DWORD d, LPWORD e, DWORD f, DWORD g) EMU_UNSUPPORTED
	STDMETHOD(DrawPrimitiveVB)(D3DPRIMITIVETYPE a, LPDIRECT3DVERTEXBUFFER b, DWORD c, DWORD d, DWORD e) EMU_UNSUPPORTED
	STDMETHOD(DrawIndexedPrimitiveVB)(D3DPRIMITIVETYPE a, LPDIRECT3DVERTEXBUFFER b, LPWORD c, DWORD d, DWORD e) EMU_UNSUPPORTED
	STDMETHOD(ComputeSphereVisibility)(LPD3DVECTOR a, LPD3DVALUE b, DWORD c, DWORD d, LPDWORD e) EMU_UNSUPPORTED
	STDMETHOD(GetTexture)(DWORD stage, LPDIRECT3DTEXTURE2 *ppTex);
	STDMETHOD(SetTexture)(DWORD stage, LPDIRECT3DTEXTURE2 pTex);
	STDMETHOD(GetTextureStageState)(DWORD stage, D3DTEXTURESTAGESTATETYPE state, LPDWORD pValue);
	STDMETHOD(SetTextureStageState)(DWORD stage, D3DTEXTURESTAGESTATETYPE state, DWORD value);
	STDMETHOD(ValidateDevice)(LPDWORD pPasses);
};

static CEmuDevice *g_pEmuDevice = NULL;

CEmuDevice::CEmuDevice()
{
	DWORD i;

	m_nRefs = 1;
	memset(m_RS, 0, sizeof(m_RS));
	memset(m_TSS, 0, sizeof(m_TSS));
	memset(m_pTex, 0, sizeof(m_pTex));
	m_bLegacyBlend = FALSE;
	m_pViewport = NULL;

	// The Direct3D 6 defaults that GetRenderState can give.
	m_RS[D3DRENDERSTATE_ZENABLE] = TRUE;
	m_RS[D3DRENDERSTATE_FILLMODE] = D3DFILL_SOLID;
	m_RS[D3DRENDERSTATE_SHADEMODE] = D3DSHADE_GOURAUD;
	m_RS[D3DRENDERSTATE_ZWRITEENABLE] = TRUE;
	m_RS[D3DRENDERSTATE_LASTPIXEL] = TRUE;
	m_RS[D3DRENDERSTATE_SRCBLEND] = D3DBLEND_ONE;
	m_RS[D3DRENDERSTATE_DESTBLEND] = D3DBLEND_ZERO;
	m_RS[D3DRENDERSTATE_CULLMODE] = D3DCULL_CCW;
	m_RS[D3DRENDERSTATE_ZFUNC] = D3DCMP_LESSEQUAL;
	m_RS[D3DRENDERSTATE_ALPHAFUNC] = D3DCMP_ALWAYS;
	m_RS[D3DRENDERSTATE_TEXTUREMAPBLEND] = D3DTBLEND_MODULATE;
	m_RS[D3DRENDERSTATE_TEXTUREPERSPECTIVE] = TRUE;
	for(i=0; i < D9_STAGES; i++)
	{
		m_TSS[i][D3DTSS_COLOROP] = i ? D3DTOP_DISABLE : D3DTOP_MODULATE;
		m_TSS[i][D3DTSS_COLORARG1] = D3DTA_TEXTURE;
		m_TSS[i][D3DTSS_COLORARG2] = D3DTA_CURRENT;
		m_TSS[i][D3DTSS_ALPHAOP] = i ? D3DTOP_DISABLE : D3DTOP_SELECTARG1;
		m_TSS[i][D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
		m_TSS[i][D3DTSS_ALPHAARG2] = D3DTA_CURRENT;
		m_TSS[i][D3DTSS_TEXCOORDINDEX] = i;
		m_TSS[i][D3DTSS_ADDRESS] = D3DTADDRESS_WRAP;
		m_TSS[i][D3DTSS_ADDRESSU] = D3DTADDRESS_WRAP;
		m_TSS[i][D3DTSS_ADDRESSV] = D3DTADDRESS_WRAP;
		m_TSS[i][D3DTSS_MAGFILTER] = D3DTFG_POINT;
		m_TSS[i][D3DTSS_MINFILTER] = D3DTFN_POINT;
		m_TSS[i][D3DTSS_MIPFILTER] = D3DTFP_NONE;
		m_TSS[i][D3DTSS_MAXANISOTROPY] = 1;
	}
	m_TSS[0][D3DTSS_COLORARG2] = D3DTA_DIFFUSE;
	m_TSS[0][D3DTSS_ALPHAARG2] = D3DTA_DIFFUSE;
}

STDMETHODIMP_(ULONG) CEmuDevice::Release()
{
	ULONG n;
	DWORD i;

	n = --m_nRefs;
	if(!n)
	{
		for(i=0; i < D9_STAGES; i++)
		{
			d9_SetTexture(i, NULL);
			if(m_pTex[i])
				m_pTex[i]->Release();
		}

		if(g_pEmuDevice == this)
			g_pEmuDevice = NULL;
		delete this;
	}

	return(n);
}

STDMETHODIMP CEmuDevice::GetCaps(LPD3DDEVICEDESC pHal, LPD3DDEVICEDESC pHel)
{
	D3DDEVICEDESC desc;
	D3DPRIMCAPS *pTri;
	D9Caps caps;
	DWORD size;

	d9_GetCaps(&caps);
	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.dwFlags = D3DDD_COLORMODEL | D3DDD_DEVCAPS | D3DDD_TRICAPS | D3DDD_LINECAPS |
		D3DDD_DEVICERENDERBITDEPTH | D3DDD_DEVICEZBUFFERBITDEPTH;
	desc.dcmColorModel = D3DCOLOR_RGB;
	desc.dwDevCaps = D3DDEVCAPS_FLOATTLVERTEX | D3DDEVCAPS_DRAWPRIMTLVERTEX | D3DDEVCAPS_TEXTUREVIDEOMEMORY |
		D3DDEVCAPS_TLVERTEXSYSTEMMEMORY | D3DDEVCAPS_DRAWPRIMITIVES2;
	desc.bClipping = TRUE;

	pTri = &desc.dpcTriCaps;
	pTri->dwSize = sizeof(D3DPRIMCAPS);
	pTri->dwMiscCaps = D3DPMISCCAPS_MASKZ | D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW | D3DPMISCCAPS_CULLCCW;
	pTri->dwRasterCaps = D3DPRASTERCAPS_DITHER | D3DPRASTERCAPS_ZTEST | D3DPRASTERCAPS_SUBPIXEL |
		D3DPRASTERCAPS_FOGVERTEX | D3DPRASTERCAPS_FOGTABLE | D3DPRASTERCAPS_MIPMAPLODBIAS |
		(caps.m_MaxAnisotropy > 1 ? D3DPRASTERCAPS_ANISOTROPY : 0);
	pTri->dwZCmpCaps = 0xFF;
	pTri->dwSrcBlendCaps = 0x1FFF;
	pTri->dwDestBlendCaps = 0x1FFF;
	pTri->dwAlphaCmpCaps = 0xFF;
	pTri->dwShadeCaps = D3DPSHADECAPS_COLORGOURAUDRGB | D3DPSHADECAPS_SPECULARGOURAUDRGB |
		D3DPSHADECAPS_ALPHAGOURAUDBLEND | D3DPSHADECAPS_FOGGOURAUD;
	pTri->dwTextureCaps = D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_TRANSPARENCY;
	pTri->dwTextureFilterCaps = D3DPTFILTERCAPS_NEAREST | D3DPTFILTERCAPS_LINEAR | D3DPTFILTERCAPS_MIPNEAREST |
		D3DPTFILTERCAPS_MIPLINEAR | D3DPTFILTERCAPS_LINEARMIPNEAREST | D3DPTFILTERCAPS_LINEARMIPLINEAR |
		D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MIPFPOINT |
		D3DPTFILTERCAPS_MIPFLINEAR | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MAGFLINEAR |
		(caps.m_MaxAnisotropy > 1 ? (D3DPTFILTERCAPS_MINFANISOTROPIC | D3DPTFILTERCAPS_MAGFANISOTROPIC) : 0);
	pTri->dwTextureBlendCaps = D3DPTBLENDCAPS_DECAL | D3DPTBLENDCAPS_MODULATE | D3DPTBLENDCAPS_DECALALPHA |
		D3DPTBLENDCAPS_MODULATEALPHA | D3DPTBLENDCAPS_COPY | D3DPTBLENDCAPS_ADD;
	pTri->dwTextureAddressCaps = D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_MIRROR | D3DPTADDRESSCAPS_CLAMP |
		D3DPTADDRESSCAPS_BORDER | D3DPTADDRESSCAPS_INDEPENDENTUV;
	desc.dpcLineCaps = *pTri;

	desc.dwDeviceRenderBitDepth = DDBD_16 | DDBD_32;
	desc.dwDeviceZBufferBitDepth = DDBD_16 | DDBD_24 | DDBD_32;
	desc.dwMinTextureWidth = desc.dwMinTextureHeight = 1;
	desc.dwMaxTextureWidth = caps.m_MaxTextureWidth;
	desc.dwMaxTextureHeight = caps.m_MaxTextureHeight;
	desc.dwMaxTextureRepeat = 8192;
	desc.dwMaxTextureAspectRatio = 0;
	desc.dwMaxAnisotropy = caps.m_MaxAnisotropy;
	desc.dvGuardBandLeft = -8192.0f;
	desc.dvGuardBandTop = -8192.0f;
	desc.dvGuardBandRight = 8192.0f;
	desc.dvGuardBandBottom = 8192.0f;
	desc.dwStencilCaps = 0xFF;
	desc.dwFVFCaps = 8;
	desc.dwTextureOpCaps = 0x00FFFFFF;
	desc.wMaxTextureBlendStages = 8;
	desc.wMaxSimultaneousTextures = (WORD)(caps.m_MaxStages > 8 ? 8 : (caps.m_MaxStages < 1 ? 1 : caps.m_MaxStages));

	if(pHal)
	{
		size = pHal->dwSize > sizeof(desc) ? sizeof(desc) : pHal->dwSize;
		memcpy(pHal, &desc, size);
		pHal->dwSize = size;
	}

	if(pHel)
	{
		size = pHel->dwSize > sizeof(desc) ? sizeof(desc) : pHel->dwSize;
		memcpy(pHel, &desc, size);
		pHel->dwSize = size;
	}

	return(D3D_OK);
}

STDMETHODIMP CEmuDevice::EnumTextureFormats(LPD3DENUMPIXELFORMATSCALLBACK pCallback, LPVOID pContext)
{
	// The order of Wine's DirectDraw (the 16-bit formats first).
	static const DWORD order[] = {D9F_X555, D9F_1555, D9F_4444, D9F_565, D9F_X888, D9F_8888};
	DDPIXELFORMAT pf;
	D9Caps caps;
	DWORD i;

	d9_GetCaps(&caps);
	for(i=0; i < sizeof(order)/sizeof(order[0]); i++)
	{
		if(!caps.m_bFormats[order[i]])
			continue;

		emu_MakePF(order[i], &pf);
		EMU_TRACE("ETF %lu", order[i]);
		if(pCallback(&pf, pContext) != D3DENUMRET_OK)
			break;
	}

	return(D3D_OK);
}

STDMETHODIMP CEmuDevice::GetRenderState(D3DRENDERSTATETYPE state, LPDWORD pValue)
{
	if((DWORD)state >= EMU_RS_COUNT)
		return(DDERR_INVALIDPARAMS);

	*pValue = m_RS[state];
	return(D3D_OK);
}

// D3DRENDERSTATE_TEXTUREMAPBLEND on stage 0, as Wine's DirectDraw does it.
void CEmuDevice::SetTexMapBlend(DWORD blend)
{
	BOOL bTexAlpha;

	bTexAlpha = m_pTex[0] && emu_HasAlpha(m_pTex[0]->m_pSurface->m_Format);
	switch(blend)
	{
		case D3DTBLEND_MODULATE:
			d9_SetTextureStageState(0, D9TSS_ALPHAOP, bTexAlpha ? D3DTOP_SELECTARG1 : D3DTOP_SELECTARG2);
			d9_SetTextureStageState(0, D9TSS_ALPHAARG1, D3DTA_TEXTURE);
			d9_SetTextureStageState(0, D9TSS_ALPHAARG2, D3DTA_DIFFUSE);
			d9_SetTextureStageState(0, D9TSS_COLORARG1, D3DTA_TEXTURE);
			d9_SetTextureStageState(0, D9TSS_COLORARG2, D3DTA_DIFFUSE);
			d9_SetTextureStageState(0, D9TSS_COLOROP, D3DTOP_MODULATE);
			break;

		case D3DTBLEND_ADD:
			d9_SetTextureStageState(0, D9TSS_COLOROP, D3DTOP_ADD);
			d9_SetTextureStageState(0, D9TSS_COLORARG1, D3DTA_TEXTURE);
			d9_SetTextureStageState(0, D9TSS_COLORARG2, D3DTA_DIFFUSE);
			d9_SetTextureStageState(0, D9TSS_ALPHAOP, D3DTOP_SELECTARG2);
			d9_SetTextureStageState(0, D9TSS_ALPHAARG2, D3DTA_DIFFUSE);
			break;

		case D3DTBLEND_MODULATEALPHA:
			d9_SetTextureStageState(0, D9TSS_COLORARG1, D3DTA_TEXTURE);
			d9_SetTextureStageState(0, D9TSS_ALPHAARG1, D3DTA_TEXTURE);
			d9_SetTextureStageState(0, D9TSS_COLORARG2, D3DTA_DIFFUSE);
			d9_SetTextureStageState(0, D9TSS_ALPHAARG2, D3DTA_DIFFUSE);
			d9_SetTextureStageState(0, D9TSS_COLOROP, D3DTOP_MODULATE);
			d9_SetTextureStageState(0, D9TSS_ALPHAOP, D3DTOP_MODULATE);
			break;

		case D3DTBLEND_COPY:
		case D3DTBLEND_DECAL:
			d9_SetTextureStageState(0, D9TSS_COLOROP, D3DTOP_SELECTARG1);
			d9_SetTextureStageState(0, D9TSS_COLORARG1, D3DTA_TEXTURE);
			d9_SetTextureStageState(0, D9TSS_ALPHAOP, D3DTOP_SELECTARG1);
			d9_SetTextureStageState(0, D9TSS_ALPHAARG1, D3DTA_TEXTURE);
			break;

		case D3DTBLEND_DECALALPHA:
			d9_SetTextureStageState(0, D9TSS_COLOROP, D3DTOP_BLENDTEXTUREALPHA);
			d9_SetTextureStageState(0, D9TSS_COLORARG1, D3DTA_TEXTURE);
			d9_SetTextureStageState(0, D9TSS_COLORARG2, D3DTA_DIFFUSE);
			d9_SetTextureStageState(0, D9TSS_ALPHAOP, D3DTOP_SELECTARG2);
			d9_SetTextureStageState(0, D9TSS_ALPHAARG2, D3DTA_DIFFUSE);
			break;
	}
}

STDMETHODIMP CEmuDevice::SetRenderState(D3DRENDERSTATETYPE state, DWORD value)
{
	DWORD s = (DWORD)state;

	if(s >= EMU_RS_COUNT)
		return(DDERR_INVALIDPARAMS);

	EMU_TRACE("RS %lu %lx", s, value);
	m_RS[s] = value;
	switch(s)
	{
		// The same states in Direct3D 9.
		case D3DRENDERSTATE_ZENABLE:
		case D3DRENDERSTATE_FILLMODE:
		case D3DRENDERSTATE_SHADEMODE:
		case D3DRENDERSTATE_ZWRITEENABLE:
		case D3DRENDERSTATE_ALPHATESTENABLE:
		case D3DRENDERSTATE_LASTPIXEL:
		case D3DRENDERSTATE_SRCBLEND:
		case D3DRENDERSTATE_DESTBLEND:
		case D3DRENDERSTATE_CULLMODE:
		case D3DRENDERSTATE_ZFUNC:
		case D3DRENDERSTATE_ALPHAREF:
		case D3DRENDERSTATE_ALPHAFUNC:
		case D3DRENDERSTATE_DITHERENABLE:
		case D3DRENDERSTATE_ALPHABLENDENABLE:
		case D3DRENDERSTATE_FOGENABLE:
		case D3DRENDERSTATE_SPECULARENABLE:
		case D3DRENDERSTATE_FOGCOLOR:
		case D3DRENDERSTATE_FOGTABLESTART:
		case D3DRENDERSTATE_FOGTABLEEND:
		case D3DRENDERSTATE_FOGTABLEDENSITY:
		case D3DRENDERSTATE_RANGEFOGENABLE:
		case D3DRENDERSTATE_STENCILENABLE:
		case D3DRENDERSTATE_STENCILFAIL:
		case D3DRENDERSTATE_STENCILZFAIL:
		case D3DRENDERSTATE_STENCILPASS:
		case D3DRENDERSTATE_STENCILFUNC:
		case D3DRENDERSTATE_STENCILREF:
		case D3DRENDERSTATE_STENCILMASK:
		case D3DRENDERSTATE_STENCILWRITEMASK:
		case D3DRENDERSTATE_TEXTUREFACTOR:
			d9_SetRenderState(s, value);
			break;

		// Linear table fog: the fog stage of each pixel (CEmuDevice::FogVerts).
		case D3DRENDERSTATE_FOGTABLEMODE:
			d9_SetRenderState(s, value == D3DFOG_LINEAR ? D3DFOG_NONE : value);
			break;

		case D3DRENDERSTATE_TEXTUREMAPBLEND:
			m_bLegacyBlend = TRUE;
			SetTexMapBlend(value);
			break;

		// The texture states of Direct3D 5 and earlier: stage 0.
		case D3DRENDERSTATE_TEXTUREADDRESS:
			SetSamp(0, D9SAMP_ADDRESSU, value);
			SetSamp(0, D9SAMP_ADDRESSV, value);
			break;

		case D3DRENDERSTATE_TEXTUREADDRESSU:
			SetSamp(0, D9SAMP_ADDRESSU, value);
			break;

		case D3DRENDERSTATE_TEXTUREADDRESSV:
			SetSamp(0, D9SAMP_ADDRESSV, value);
			break;

		case D3DRENDERSTATE_MIPMAPLODBIAS:
			SetSamp(0, D9SAMP_MIPMAPLODBIAS, value);
			break;

		case D3DRENDERSTATE_WRAPU:
		case D3DRENDERSTATE_WRAPV:
			d9_SetRenderState(D9RS_WRAP0, (m_RS[D3DRENDERSTATE_WRAPU] ? D3DWRAP_U : 0) |
				(m_RS[D3DRENDERSTATE_WRAPV] ? D3DWRAP_V : 0));
			break;

		default:
			// The wrap of each texture coordinate set: the same.
			if(s >= D3DRENDERSTATE_WRAP0 && s <= D3DRENDERSTATE_WRAP0 + 7)
				d9_SetRenderState(s, value);
			// Else nothing in Direct3D 9: ANTIALIAS (edge antialiasing),
			// TEXTUREPERSPECTIVE (always on), SUBPIXEL, FLUSHBATCH,
			// COLORKEYENABLE (no texture of d3d.ren has a color key).
			break;
	}

	return(D3D_OK);
}

STDMETHODIMP CEmuDevice::GetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE state, LPDWORD pValue)
{
	if(stage >= D9_STAGES || (DWORD)state >= EMU_TSS_COUNT)
		return(DDERR_INVALIDPARAMS);

	*pValue = m_TSS[stage][state];
	return(D3D_OK);
}

STDMETHODIMP CEmuDevice::SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE state, DWORD value)
{
	DWORD s = (DWORD)state;

	if(stage >= D9_STAGES || s >= EMU_TSS_COUNT)
		return(DDERR_INVALIDPARAMS);

	EMU_TRACE("TSS %lu %lu %lx", stage, s, value);
	m_TSS[stage][s] = value;
	switch(s)
	{
		case D3DTSS_ADDRESS:
			SetSamp(stage, D9SAMP_ADDRESSU, value);
			SetSamp(stage, D9SAMP_ADDRESSV, value);
			break;

		case D3DTSS_ADDRESSU:		SetSamp(stage, D9SAMP_ADDRESSU, value); break;
		case D3DTSS_ADDRESSV:		SetSamp(stage, D9SAMP_ADDRESSV, value); break;
		case D3DTSS_BORDERCOLOR:	SetSamp(stage, D9SAMP_BORDERCOLOR, value); break;
		case D3DTSS_MIPMAPLODBIAS:	SetSamp(stage, D9SAMP_MIPMAPLODBIAS, value); break;
		case D3DTSS_MAXMIPLEVEL:	SetSamp(stage, D9SAMP_MAXMIPLEVEL, value); break;
		case D3DTSS_MAXANISOTROPY:	SetSamp(stage, D9SAMP_MAXANISOTROPY, value); break;

		// D3DTFG_: POINT 1, LINEAR 2, FLATCUBIC 3, GAUSSIANCUBIC 4, ANISOTROPIC 5.
		case D3DTSS_MAGFILTER:
			SetSamp(stage, D9SAMP_MAGFILTER, value == D3DTFG_POINT ? D9TEXF_POINT :
				(value == D3DTFG_ANISOTROPIC ? D9TEXF_ANISOTROPIC : D9TEXF_LINEAR));
			break;

		// D3DTFN_: POINT 1, LINEAR 2, ANISOTROPIC 3.
		case D3DTSS_MINFILTER:
			SetSamp(stage, D9SAMP_MINFILTER, value == D3DTFN_POINT ? D9TEXF_POINT :
				(value == D3DTFN_ANISOTROPIC ? D9TEXF_ANISOTROPIC : D9TEXF_LINEAR));
			break;

		// D3DTFP_: NONE 1, POINT 2, LINEAR 3.
		case D3DTSS_MIPFILTER:
			SetSamp(stage, D9SAMP_MIPFILTER, value == D3DTFP_LINEAR ? D9TEXF_LINEAR :
				(value == D3DTFP_POINT ? D9TEXF_POINT : D9TEXF_NONE));
			break;

		default:
			// COLOROP .. TEXCOORDINDEX and the bump states: the same.
			if(s >= D3DTSS_COLOROP && s <= D3DTSS_TEXCOORDINDEX)
				d9_SetTextureStageState(stage, s, value);
			break;
	}

	return(D3D_OK);
}

STDMETHODIMP CEmuDevice::GetTexture(DWORD stage, LPDIRECT3DTEXTURE2 *ppTex)
{
	if(stage >= D9_STAGES)
		return(DDERR_INVALIDPARAMS);

	*ppTex = m_pTex[stage];
	if(m_pTex[stage])
		m_pTex[stage]->AddRef();
	return(D3D_OK);
}

STDMETHODIMP CEmuDevice::SetTexture(DWORD stage, LPDIRECT3DTEXTURE2 pTex)
{
	CEmuTexture2 *pNew = (CEmuTexture2*)pTex;

	if(stage >= D9_STAGES)
		return(DDERR_INVALIDPARAMS);

	EMU_TRACE("TEX %lu %p fmt %lu %lux%lu", stage, pNew, pNew ? pNew->m_pSurface->m_Format : 0,
		pNew ? pNew->m_pSurface->m_Desc.dwWidth : 0, pNew ? pNew->m_pSurface->m_Desc.dwHeight : 0);
	if(pNew)
		pNew->AddRef();
	if(m_pTex[stage])
		m_pTex[stage]->Release();
	m_pTex[stage] = pNew;

	d9_SetTexture(stage, pNew ? pNew->m_pSurface->m_pTex : NULL);

	// Wine: with TEXTUREMAPBLEND MODULATE, the alpha comes from the
	// texture only if it has alpha.
	if(stage == 0 && m_bLegacyBlend && m_RS[D3DRENDERSTATE_TEXTUREMAPBLEND] == D3DTBLEND_MODULATE)
		SetTexMapBlend(D3DTBLEND_MODULATE);

	return(D3D_OK);
}

STDMETHODIMP CEmuDevice::ValidateDevice(LPDWORD pPasses)
{
	DWORD passes = 1;

	if(!d9_Validate(&passes))
		return(DDERR_GENERIC);

	if(pPasses)
		*pPasses = passes;
	return(D3D_OK);
}

// Linear table fog. d3d.ren's fog start and end are distances from the
// eye (Direct3D 6 table fog in w, 1/rhw: the device has d3d.ren's
// projection matrix). Direct3D 9 table fog on pre-transformed vertices is
// not the same on each implementation (Wine's wined3d uses the z of the
// vertices, 0 .. 1: with start and end in world units there is almost no
// fog; Wine's Direct3D 6 does the same, thus d3d6.ren under Wine has
// almost no fog). Here a copy of the vertices gets one more texture
// coordinate set: u = (w - start) / (end - start), the fog amount without
// a clamp, v = 0. It is linear in w: interpolated with perspective
// correction it is the fog amount of each pixel. d9_device.cpp clamps it
// and blends the fog color on each pixel (the fog stage). The specular
// alpha of the copy also gets the fog factor of the vertex, (end - w) /
// (end - start) clamped to 0 .. 1, for the vertex fog of Direct3D 9 when
// the device has no free stage. A vertex without a specular color gets
// one (black, which adds nothing).
//
// A clamped factor of each vertex is not correct on a polygon with a
// vertex out of the fog range: the pixels between get too much fog (a
// vertex in front of the fog start) or too little fog (a vertex behind
// the fog end). The u of each vertex has no clamp.
static BYTE		*g_pFogVerts = NULL;
static DWORD	g_FogVertsSize = 0;

BOOL CEmuDevice::FogVerts(DWORD *pFVF, LPVOID *ppVerts, DWORD nVerts)
{
	DWORD fvf, newFVF, stride, newStride, specOffset, i, size, nTex;
	float start, end, range, scale, w, f;
	BYTE *pSrc, *pDest;
	BOOL bHasSpec;

	d9_SetFogCoord(D9_FOGCOORD_NONE);
	fvf = *pFVF;
	if(!m_RS[D3DRENDERSTATE_FOGENABLE] || m_RS[D3DRENDERSTATE_FOGTABLEMODE] != D3DFOG_LINEAR)
		return(TRUE);

	if((fvf & D3DFVF_POSITION_MASK) != D3DFVF_XYZRHW || (fvf & (D3DFVF_NORMAL | 0x20)))
		return(TRUE);

	// Texture coordinate sets of 2 floats only (Direct3D 6 has no other
	// size), and a free set for the fog.
	nTex = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
	if((fvf >> 16) != 0 || nTex >= 8)
		return(TRUE);

	bHasSpec = (fvf & D3DFVF_SPECULAR) != 0;
	newFVF = (fvf & ~D3DFVF_TEXCOUNT_MASK) | D3DFVF_SPECULAR | ((nTex + 1) << D3DFVF_TEXCOUNT_SHIFT);
	stride = 16 + ((fvf & D3DFVF_DIFFUSE) ? 4 : 0) + (bHasSpec ? 4 : 0) + nTex * 8;
	newStride = stride + (bHasSpec ? 0 : 4) + 8;
	specOffset = 16 + ((fvf & D3DFVF_DIFFUSE) ? 4 : 0);

	size = newStride * nVerts;
	if(size > g_FogVertsSize)
	{
		if(g_pFogVerts)
			free(g_pFogVerts);
		g_FogVertsSize = size + 4096;
		g_pFogVerts = (BYTE*)malloc(g_FogVertsSize);
		if(!g_pFogVerts)
		{
			g_FogVertsSize = 0;
			return(FALSE);
		}
	}

	start = *(float*)&m_RS[D3DRENDERSTATE_FOGTABLESTART];
	end = *(float*)&m_RS[D3DRENDERSTATE_FOGTABLEEND];
	range = end - start;

	// The u of the fog stage: 0.25 + 0.5 * the fog amount (the centres of
	// the two texels of the fog texture). With start >= end the fog is a
	// step at end: a large scale makes it a step of each pixel.
	scale = (range > 0.0f) ? (0.5f / range) : 65536.0f;

	pSrc = (BYTE*)*ppVerts;
	pDest = g_pFogVerts;
	for(i=0; i < nVerts; i++)
	{
		if(bHasSpec)
		{
			memcpy(pDest, pSrc, stride);
		}
		else
		{
			memcpy(pDest, pSrc, specOffset);
			*(DWORD*)(pDest + specOffset) = 0;
			memcpy(pDest + specOffset + 4, pSrc + specOffset, stride - specOffset);
		}

		w = ((float*)pSrc)[3];
		w = (w > 0.0f) ? (1.0f / w) : end;
		if(range > 0.0f)
		{
			f = (end - w) / range;
			((float*)(pDest + newStride - 8))[0] = 0.25f + (w - start) * scale;
		}
		else
		{
			f = (w < end) ? 1.0f : 0.0f;
			((float*)(pDest + newStride - 8))[0] = 0.5f + (w - end) * scale;
		}
		((float*)(pDest + newStride - 8))[1] = 0.0f;

		if(f < 0.0f)
			f = 0.0f;
		else if(f > 1.0f)
			f = 1.0f;

		pDest[specOffset + 3] = (BYTE)(f * 255.0f + 0.5f);
		pSrc += stride;
		pDest += newStride;
	}

	d9_SetFogCoord(nTex);
	*pFVF = newFVF;
	*ppVerts = g_pFogVerts;
	return(TRUE);
}

STDMETHODIMP CEmuDevice::DrawPrimitive(D3DPRIMITIVETYPE type, DWORD fvf, LPVOID pVerts, DWORD nVerts, DWORD flags)
{
	if(g_nTraceLines != 0 && pVerts)
	{
		float *f = (float*)pVerts;
		EMU_TRACE("DP %d fvf %lx n %lu v0 %g %g %g %g c %lx s %lx", type, fvf, nVerts, f[0], f[1], f[2], f[3],
			((DWORD*)f)[4], ((DWORD*)f)[5]);
	}
	emu_PreDraw();
	FogVerts(&fvf, &pVerts, nVerts);
	d9_Draw((DWORD)type, fvf, pVerts, nVerts);
	return(D3D_OK);
}

STDMETHODIMP CEmuDevice::DrawIndexedPrimitive(D3DPRIMITIVETYPE type, DWORD fvf, LPVOID pVerts, DWORD nVerts,
	LPWORD pIndices, DWORD nIndices, DWORD flags)
{
	EMU_TRACE("DIP %d fvf %lx n %lu i %lu", type, fvf, nVerts, nIndices);
	emu_PreDraw();
	FogVerts(&fvf, &pVerts, nVerts);
	d9_DrawIndexed((DWORD)type, fvf, pVerts, nVerts, pIndices, nIndices);
	return(D3D_OK);
}


// ----------------------------------------------------------------------- //
// IDirect3D3.
// ----------------------------------------------------------------------- //

class CEmuD3D : public IDirect3D3
{
public:
	ULONG		m_nRefs;

	STDMETHOD(QueryInterface)(REFIID riid, LPVOID *ppvObj) { *ppvObj = NULL; return(E_NOINTERFACE); }
	STDMETHOD_(ULONG,AddRef)() { return(++m_nRefs); }
	STDMETHOD_(ULONG,Release)() { ULONG n = --m_nRefs; if(!n) delete this; return(n); }
	STDMETHOD(EnumDevices)(LPD3DENUMDEVICESCALLBACK a, LPVOID b) EMU_UNSUPPORTED
	STDMETHOD(CreateLight)(LPDIRECT3DLIGHT *a, LPUNKNOWN b) EMU_UNSUPPORTED
	STDMETHOD(CreateMaterial)(LPDIRECT3DMATERIAL3 *ppMat, LPUNKNOWN pOuter);
	STDMETHOD(CreateViewport)(LPDIRECT3DVIEWPORT3 *ppVP, LPUNKNOWN pOuter);
	STDMETHOD(FindDevice)(LPD3DFINDDEVICESEARCH a, LPD3DFINDDEVICERESULT b) EMU_UNSUPPORTED
	STDMETHOD(CreateDevice)(REFCLSID guid, LPDIRECTDRAWSURFACE4 pTarget, LPDIRECT3DDEVICE3 *ppDevice, LPUNKNOWN pOuter);
	STDMETHOD(CreateVertexBuffer)(LPD3DVERTEXBUFFERDESC a, LPDIRECT3DVERTEXBUFFER *b, DWORD c, LPUNKNOWN d) EMU_UNSUPPORTED
	STDMETHOD(EnumZBufferFormats)(REFCLSID guid, LPD3DENUMPIXELFORMATSCALLBACK pCallback, LPVOID pContext);
	STDMETHOD(EvictManagedTextures)() { return(D3D_OK); }
};

STDMETHODIMP CEmuD3D::CreateMaterial(LPDIRECT3DMATERIAL3 *ppMat, LPUNKNOWN pOuter)
{
	CEmuMaterial *pMat = new CEmuMaterial;

	if(!pMat)
		return(DDERR_OUTOFMEMORY);

	pMat->m_nRefs = 1;
	memset(&pMat->m_Mat, 0, sizeof(pMat->m_Mat));
	*ppMat = pMat;
	return(D3D_OK);
}

STDMETHODIMP CEmuD3D::CreateViewport(LPDIRECT3DVIEWPORT3 *ppVP, LPUNKNOWN pOuter)
{
	CEmuViewport *pVP = new CEmuViewport;

	if(!pVP)
		return(DDERR_OUTOFMEMORY);

	pVP->m_nRefs = 1;
	memset(&pVP->m_VP, 0, sizeof(pVP->m_VP));
	pVP->m_hBackground = 0;
	*ppVP = pVP;
	return(D3D_OK);
}

STDMETHODIMP CEmuD3D::CreateDevice(REFCLSID guid, LPDIRECTDRAWSURFACE4 pTarget, LPDIRECT3DDEVICE3 *ppDevice, LPUNKNOWN pOuter)
{
	*ppDevice = NULL;
	if(!d9_IsReady() || !pTarget || ((CEmuSurface*)pTarget)->m_Kind != SK_SCREEN)
		return(DDERR_GENERIC);

	if(g_pEmuDevice)
	{
		g_pEmuDevice->AddRef();
		*ppDevice = g_pEmuDevice;
		return(D3D_OK);
	}

	g_pEmuDevice = new CEmuDevice;
	if(!g_pEmuDevice)
		return(DDERR_OUTOFMEMORY);

	*ppDevice = g_pEmuDevice;
	return(D3D_OK);
}

// One format: 24 bits of depth (the device's is D24S8).
STDMETHODIMP CEmuD3D::EnumZBufferFormats(REFCLSID guid, LPD3DENUMPIXELFORMATSCALLBACK pCallback, LPVOID pContext)
{
	DDPIXELFORMAT pf;

	memset(&pf, 0, sizeof(pf));
	pf.dwSize = sizeof(pf);
	pf.dwFlags = DDPF_ZBUFFER;
	pf.dwZBufferBitDepth = 24;
	pf.dwZBitMask = 0x00FFFFFF;
	pCallback(&pf, pContext);
	return(D3D_OK);
}


// ----------------------------------------------------------------------- //
// IDirectDraw4.
// ----------------------------------------------------------------------- //

class CEmuDD4 : public IDirectDraw4
{
public:
	ULONG		m_nRefs;

	STDMETHOD(QueryInterface)(REFIID riid, LPVOID *ppvObj);
	STDMETHOD_(ULONG,AddRef)() { return(++m_nRefs); }
	STDMETHOD_(ULONG,Release)();
	STDMETHOD(Compact)() { return(DD_OK); }
	STDMETHOD(CreateClipper)(DWORD a, LPDIRECTDRAWCLIPPER *b, IUnknown *c) EMU_UNSUPPORTED
	STDMETHOD(CreatePalette)(DWORD a, LPPALETTEENTRY b, LPDIRECTDRAWPALETTE *c, IUnknown *d) EMU_UNSUPPORTED
	STDMETHOD(CreateSurface)(LPDDSURFACEDESC2 pDesc, LPDIRECTDRAWSURFACE4 *ppSurface, IUnknown *pOuter);
	STDMETHOD(DuplicateSurface)(LPDIRECTDRAWSURFACE4 a, LPDIRECTDRAWSURFACE4 *b) EMU_UNSUPPORTED
	STDMETHOD(EnumDisplayModes)(DWORD flags, LPDDSURFACEDESC2 pDesc, LPVOID pContext, LPDDENUMMODESCALLBACK2 pCallback);
	STDMETHOD(EnumSurfaces)(DWORD a, LPDDSURFACEDESC2 b, LPVOID c, LPDDENUMSURFACESCALLBACK2 d) EMU_UNSUPPORTED
	STDMETHOD(FlipToGDISurface)() { return(DD_OK); }
	STDMETHOD(GetCaps)(LPDDCAPS pHW, LPDDCAPS pHEL);
	STDMETHOD(GetDisplayMode)(LPDDSURFACEDESC2 pDesc);
	STDMETHOD(GetFourCCCodes)(LPDWORD a, LPDWORD b) EMU_UNSUPPORTED
	STDMETHOD(GetGDISurface)(LPDIRECTDRAWSURFACE4 *a) EMU_UNSUPPORTED
	STDMETHOD(GetMonitorFrequency)(LPDWORD a) EMU_UNSUPPORTED
	STDMETHOD(GetScanLine)(LPDWORD a) EMU_UNSUPPORTED
	STDMETHOD(GetVerticalBlankStatus)(LPBOOL a) EMU_UNSUPPORTED
	STDMETHOD(Initialize)(GUID *a) { return(DDERR_ALREADYINITIALIZED); }
	STDMETHOD(RestoreDisplayMode)();
	STDMETHOD(SetCooperativeLevel)(HWND hWnd, DWORD flags);
	STDMETHOD(SetDisplayMode)(DWORD width, DWORD height, DWORD bpp, DWORD refresh, DWORD flags);
	STDMETHOD(WaitForVerticalBlank)(DWORD a, HANDLE b) { return(DD_OK); }
	STDMETHOD(GetAvailableVidMem)(LPDDSCAPS2 pCaps, LPDWORD pTotal, LPDWORD pFree);
	STDMETHOD(GetSurfaceFromDC)(HDC a, LPDIRECTDRAWSURFACE4 *b) EMU_UNSUPPORTED
	STDMETHOD(RestoreAllSurfaces)() { return(DD_OK); }
	STDMETHOD(TestCooperativeLevel)() { return(DD_OK); }
	STDMETHOD(GetDeviceIdentifier)(LPDDDEVICEIDENTIFIER pId, DWORD flags);
};

static void emu_FillDDCaps(LPDDCAPS pCaps)
{
	DDCAPS caps;
	D9Caps d9;
	DWORD size;

	if(!pCaps)
		return;

	d9_GetAdapterCaps(&d9);
	memset(&caps, 0, sizeof(caps));
	caps.dwSize = sizeof(caps);
	caps.dwCaps = DDCAPS_3D | DDCAPS_BLT | DDCAPS_BLTSTRETCH | DDCAPS_BLTCOLORFILL | DDCAPS_COLORKEY;
	caps.dwCKeyCaps = DDCKEYCAPS_SRCBLT;
	caps.dwVidMemTotal = d9.m_TextureMemory;
	caps.dwVidMemFree = d9.m_TextureMemory;
	caps.ddsCaps.dwCaps = DDSCAPS_3DDEVICE | DDSCAPS_TEXTURE | DDSCAPS_ZBUFFER | DDSCAPS_FLIP |
		DDSCAPS_PRIMARYSURFACE | DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY | DDSCAPS_MIPMAP;

	size = pCaps->dwSize;
	if(size > sizeof(caps) || size < 4)
		size = sizeof(caps);
	memcpy(pCaps, &caps, size);
	pCaps->dwSize = size;
}

STDMETHODIMP CEmuDD4::QueryInterface(REFIID riid, LPVOID *ppvObj)
{
	CEmuD3D *pD3D;

	if(IsEqualIID(riid, IID_IDirect3D3))
	{
		pD3D = new CEmuD3D;
		if(!pD3D)
			return(E_OUTOFMEMORY);
		pD3D->m_nRefs = 1;
		*ppvObj = pD3D;
		return(DD_OK);
	}

	if(IsEqualIID(riid, IID_IDirectDraw4) || IsEqualIID(riid, IID_IUnknown))
	{
		AddRef();
		*ppvObj = this;
		return(DD_OK);
	}

	*ppvObj = NULL;
	return(E_NOINTERFACE);
}

STDMETHODIMP_(ULONG) CEmuDD4::Release()
{
	ULONG n = --m_nRefs;

	if(!n)
	{
		if(g_pEmuDD4 == this)
			g_pEmuDD4 = NULL;
		delete this;
	}

	return(n);
}

STDMETHODIMP CEmuDD4::GetCaps(LPDDCAPS pHW, LPDDCAPS pHEL)
{
	emu_FillDDCaps(pHW);
	emu_FillDDCaps(pHEL);
	return(DD_OK);
}

STDMETHODIMP CEmuDD4::SetCooperativeLevel(HWND hWnd, DWORD flags)
{
	if(hWnd)
		g_hEmuWnd = hWnd;

	g_bEmuFullScreen = (flags & DDSCL_FULLSCREEN) != 0;
	return(DD_OK);
}

// Full screen: the display gets the mode's size (the bit depth of the
// desktop stays: the screen is 32-bit anyway). The window covers it
// (d3dm_PlaceWindow).
STDMETHODIMP CEmuDD4::SetDisplayMode(DWORD width, DWORD height, DWORD bpp, DWORD refresh, DWORD flags)
{
	DEVMODE dm;

	g_ModeWidth = width;
	g_ModeHeight = height;

	memset(&dm, 0, sizeof(dm));
	dm.dmSize = sizeof(dm);
	if(EnumDisplaySettings(NULL, ENUM_CURRENT_SETTINGS, &dm) &&
		dm.dmPelsWidth == width && dm.dmPelsHeight == height)
	{
		return(DD_OK);
	}

	memset(&dm, 0, sizeof(dm));
	dm.dmSize = sizeof(dm);
	dm.dmPelsWidth = width;
	dm.dmPelsHeight = height;
	dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
	if(ChangeDisplaySettings(&dm, CDS_FULLSCREEN) == DISP_CHANGE_SUCCESSFUL)
		g_bModeChanged = TRUE;
	else
		AddDebugMessage(0, "d3d9.ren: could not set the display mode %dx%d", width, height);

	return(DD_OK);
}

STDMETHODIMP CEmuDD4::RestoreDisplayMode()
{
	if(g_bModeChanged)
	{
		ChangeDisplaySettings(NULL, 0);
		g_bModeChanged = FALSE;
	}

	return(DD_OK);
}

STDMETHODIMP CEmuDD4::GetDisplayMode(LPDDSURFACEDESC2 pDesc)
{
	DEVMODE dm;

	memset(&dm, 0, sizeof(dm));
	dm.dmSize = sizeof(dm);
	EnumDisplaySettings(NULL, ENUM_CURRENT_SETTINGS, &dm);
	memset(pDesc, 0, sizeof(DDSURFACEDESC2));
	pDesc->dwSize = sizeof(DDSURFACEDESC2);
	pDesc->dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
	pDesc->dwWidth = dm.dmPelsWidth;
	pDesc->dwHeight = dm.dmPelsHeight;
	pDesc->dwRefreshRate = dm.dmDisplayFrequency;
	emu_MakePF(D9F_X888, &pDesc->ddpfPixelFormat);
	return(DD_OK);
}

// The 32-bit modes of the display, each size one time.
STDMETHODIMP CEmuDD4::EnumDisplayModes(DWORD flags, LPDDSURFACEDESC2 pDesc, LPVOID pContext, LPDDENUMMODESCALLBACK2 pCallback)
{
	DEVMODE dm;
	DDSURFACEDESC2 desc;
	DWORD i, j, n, sizes[256][2];
	BOOL bSeen;

	n = 0;
	for(i=0; ; i++)
	{
		memset(&dm, 0, sizeof(dm));
		dm.dmSize = sizeof(dm);
		if(!EnumDisplaySettings(NULL, i, &dm))
			break;

		if(dm.dmBitsPerPel != 32 && dm.dmBitsPerPel != 24)
			continue;

		bSeen = FALSE;
		for(j=0; j < n; j++)
		{
			if(sizes[j][0] == dm.dmPelsWidth && sizes[j][1] == dm.dmPelsHeight)
				bSeen = TRUE;
		}

		if(bSeen || n >= 256)
			continue;

		sizes[n][0] = dm.dmPelsWidth;
		sizes[n][1] = dm.dmPelsHeight;
		n++;

		memset(&desc, 0, sizeof(desc));
		desc.dwSize = sizeof(desc);
		desc.dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_PITCH;
		desc.dwWidth = dm.dmPelsWidth;
		desc.dwHeight = dm.dmPelsHeight;
		desc.lPitch = dm.dmPelsWidth * 4;
		emu_MakePF(D9F_X888, &desc.ddpfPixelFormat);
		if(pCallback(&desc, pContext) != DDENUMRET_OK)
			break;
	}

	return(DD_OK);
}

STDMETHODIMP CEmuDD4::GetAvailableVidMem(LPDDSCAPS2 pCaps, LPDWORD pTotal, LPDWORD pFree)
{
	D9Caps caps;

	d9_GetAdapterCaps(&caps);
	if(pTotal)
		*pTotal = caps.m_TextureMemory;
	if(pFree)
		*pFree = caps.m_TextureMemory;
	return(DD_OK);
}

STDMETHODIMP CEmuDD4::GetDeviceIdentifier(LPDDDEVICEIDENTIFIER pId, DWORD flags)
{
	D9Caps caps;

	memset(pId, 0, sizeof(DDDEVICEIDENTIFIER));
	if(!d9_GetAdapterCaps(&caps))
		return(DDERR_GENERIC);

	strncpy(pId->szDriver, caps.m_Driver, sizeof(pId->szDriver)-1);
	strncpy(pId->szDescription, caps.m_Description, sizeof(pId->szDescription)-1);
	pId->liDriverVersion = caps.m_DriverVersion;
	pId->dwVendorId = caps.m_VendorId;
	pId->dwDeviceId = caps.m_DeviceId;
	pId->dwSubSysId = caps.m_SubSysId;
	pId->dwRevision = caps.m_Revision;
	return(DD_OK);
}

STDMETHODIMP CEmuDD4::CreateSurface(LPDDSURFACEDESC2 pDesc, LPDIRECTDRAWSURFACE4 *ppSurface, IUnknown *pOuter)
{
	CEmuSurface *pSurface, *pBack;
	DWORD caps, width, height, nLevels;
	DDPIXELFORMAT pf;

	*ppSurface = NULL;
	if(!pDesc)
		return(DDERR_INVALIDPARAMS);

	caps = (pDesc->dwFlags & DDSD_CAPS) ? pDesc->ddsCaps.dwCaps : 0;
	width = (pDesc->dwFlags & DDSD_WIDTH) ? pDesc->dwWidth : 0;
	height = (pDesc->dwFlags & DDSD_HEIGHT) ? pDesc->dwHeight : 0;
	EMU_TRACE("CS flags %lx caps %lx %lux%lu mips %lu pf %lx %lu %lx %lx %lx %lx", pDesc->dwFlags, caps, width, height,
		pDesc->dwMipMapCount, pDesc->ddpfPixelFormat.dwFlags, pDesc->ddpfPixelFormat.dwRGBBitCount,
		pDesc->ddpfPixelFormat.dwRBitMask, pDesc->ddpfPixelFormat.dwGBitMask, pDesc->ddpfPixelFormat.dwBBitMask,
		pDesc->ddpfPixelFormat.dwRGBAlphaBitMask);

	// Full screen: the flipping chain. The back buffer is the screen.
	if(caps & DDSCAPS_PRIMARYSURFACE)
	{
		if(!(caps & DDSCAPS_FLIP))
		{
			// A window's primary surface: d3d_SwapBuffers presents.
			pSurface = new CEmuSurface(SK_PRIMARY);
			if(!pSurface)
				return(DDERR_OUTOFMEMORY);
			pSurface->m_Desc.dwFlags = DDSD_CAPS | DDSD_PIXELFORMAT;
			pSurface->m_Desc.ddsCaps.dwCaps = caps;
			pSurface->m_Format = D9F_X888;
			pSurface->m_Bpp = 4;
			emu_MakePF(D9F_X888, &pSurface->m_Desc.ddpfPixelFormat);
			*ppSurface = pSurface;
			return(DD_OK);
		}

		if(g_pEmuScreen)
			return(DDERR_PRIMARYSURFACEALREADYEXISTS);

		width = g_ModeWidth;
		height = g_ModeHeight;
		if(!width || !height)
			return(DDERR_INVALIDMODE);

		pSurface = new CEmuSurface(SK_FRONT);
		pBack = new CEmuSurface(SK_SCREEN);
		if(!pSurface || !pBack)
			return(DDERR_OUTOFMEMORY);

		pSurface->m_Desc.dwFlags = pBack->m_Desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_PITCH;
		pSurface->m_Desc.dwWidth = pBack->m_Desc.dwWidth = width;
		pSurface->m_Desc.dwHeight = pBack->m_Desc.dwHeight = height;
		pSurface->m_Desc.lPitch = pBack->m_Desc.lPitch = width * 4;
		pSurface->m_Desc.ddsCaps.dwCaps = caps | DDSCAPS_FRONTBUFFER | DDSCAPS_VIDEOMEMORY;
		pBack->m_Desc.ddsCaps.dwCaps = DDSCAPS_BACKBUFFER | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY;
		pSurface->m_Format = pBack->m_Format = D9F_X888;
		pSurface->m_Bpp = pBack->m_Bpp = 4;
		emu_MakePF(D9F_X888, &pSurface->m_Desc.ddpfPixelFormat);
		emu_MakePF(D9F_X888, &pBack->m_Desc.ddpfPixelFormat);
		pSurface->m_pBack = pBack;

		g_pEmuScreen = pBack;
		if(!emu_CreateDevice(width, height, TRUE))
		{
			g_pEmuScreen = NULL;
			delete pBack;
			pSurface->m_pBack = NULL;
			delete pSurface;
			return(DDERR_GENERIC);
		}

		*ppSurface = pSurface;
		return(DD_OK);
	}

	if(caps & DDSCAPS_ZBUFFER)
	{
		pSurface = new CEmuSurface(SK_ZBUFFER);
		if(!pSurface)
			return(DDERR_OUTOFMEMORY);
		pSurface->m_Desc = *pDesc;
		pSurface->m_Desc.dwSize = sizeof(DDSURFACEDESC2);
		*ppSurface = pSurface;
		return(DD_OK);
	}

	if(!width || !height)
		return(DDERR_INVALIDPARAMS);

	// A window's render surface: the screen.
	if(caps & DDSCAPS_3DDEVICE)
	{
		if(g_pEmuScreen)
			return(DDERR_GENERIC);

		pSurface = new CEmuSurface(SK_SCREEN);
		if(!pSurface)
			return(DDERR_OUTOFMEMORY);

		pSurface->m_Desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_PITCH;
		pSurface->m_Desc.dwWidth = width;
		pSurface->m_Desc.dwHeight = height;
		pSurface->m_Desc.lPitch = width * 4;
		pSurface->m_Desc.ddsCaps.dwCaps = caps;
		pSurface->m_Format = D9F_X888;
		pSurface->m_Bpp = 4;
		emu_MakePF(D9F_X888, &pSurface->m_Desc.ddpfPixelFormat);

		g_pEmuScreen = pSurface;
		if(!emu_CreateDevice(width, height, g_bEmuFullScreen))
		{
			g_pEmuScreen = NULL;
			delete pSurface;
			return(DDERR_GENERIC);
		}

		*ppSurface = pSurface;
		return(DD_OK);
	}

	// The pixel format: the one asked for, else the screen's.
	if(pDesc->dwFlags & DDSD_PIXELFORMAT)
		pf = pDesc->ddpfPixelFormat;
	else
		emu_MakePF(D9F_X888, &pf);

	if(caps & DDSCAPS_TEXTURE)
	{
		pSurface = new CEmuSurface(SK_TEXTURE);
		if(!pSurface)
			return(DDERR_OUTOFMEMORY);

		pSurface->m_Format = emu_FormatOfPF(&pf);
		nLevels = ((pDesc->dwFlags & DDSD_MIPMAPCOUNT) && (caps & DDSCAPS_MIPMAP)) ? pDesc->dwMipMapCount : 1;
		if(pSurface->m_Format == D9F_NONE)
		{
			delete pSurface;
			return(DDERR_INVALIDPIXELFORMAT);
		}

		pSurface->m_pTex = d9_TexCreate(width, height, nLevels, pSurface->m_Format);
		if(!pSurface->m_pTex)
		{
			delete pSurface;
			return(DDERR_OUTOFVIDEOMEMORY);
		}

		pSurface->m_Bpp = emu_Bpp(pSurface->m_Format);
		pSurface->m_Desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_PITCH | DDSD_MIPMAPCOUNT;
		pSurface->m_Desc.dwWidth = width;
		pSurface->m_Desc.dwHeight = height;
		pSurface->m_Desc.lPitch = width * pSurface->m_Bpp;
		pSurface->m_Desc.dwMipMapCount = nLevels;
		pSurface->m_Desc.ddsCaps = pDesc->ddsCaps;
		emu_MakePF(pSurface->m_Format, &pSurface->m_Desc.ddpfPixelFormat);
		*ppSurface = pSurface;
		return(DD_OK);
	}

	// A plain surface in system memory.
	pSurface = new CEmuSurface(SK_PLAIN);
	if(!pSurface)
		return(DDERR_OUTOFMEMORY);

	pSurface->m_Format = emu_FormatOfPF(&pf);
	if(pSurface->m_Format == D9F_NONE)
	{
		delete pSurface;
		return(DDERR_INVALIDPIXELFORMAT);
	}

	pSurface->m_Bpp = emu_Bpp(pSurface->m_Format);
	pSurface->m_Pitch = (long)((width * pSurface->m_Bpp + 3) & ~3);
	pSurface->m_pBits = (BYTE*)malloc(pSurface->m_Pitch * height);
	if(!pSurface->m_pBits)
	{
		delete pSurface;
		return(DDERR_OUTOFMEMORY);
	}

	memset(pSurface->m_pBits, 0, pSurface->m_Pitch * height);
	pSurface->m_Desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_PITCH;
	pSurface->m_Desc.dwWidth = width;
	pSurface->m_Desc.dwHeight = height;
	pSurface->m_Desc.lPitch = pSurface->m_Pitch;
	pSurface->m_Desc.ddsCaps.dwCaps = caps ? caps : DDSCAPS_OFFSCREENPLAIN;
	emu_MakePF(pSurface->m_Format, &pSurface->m_Desc.ddpfPixelFormat);
	*ppSurface = pSurface;
	return(DD_OK);
}


// ----------------------------------------------------------------------- //
// IDirectDraw (DirectDrawCreate): IDirectDraw4 and the caps only.
// ----------------------------------------------------------------------- //

class CEmuDD1 : public IDirectDraw
{
public:
	ULONG		m_nRefs;

	STDMETHOD(QueryInterface)(REFIID riid, LPVOID *ppvObj);
	STDMETHOD_(ULONG,AddRef)() { return(++m_nRefs); }
	STDMETHOD_(ULONG,Release)() { ULONG n = --m_nRefs; if(!n) delete this; return(n); }
	STDMETHOD(Compact)() { return(DD_OK); }
	STDMETHOD(CreateClipper)(DWORD a, LPDIRECTDRAWCLIPPER *b, IUnknown *c) EMU_UNSUPPORTED
	STDMETHOD(CreatePalette)(DWORD a, LPPALETTEENTRY b, LPDIRECTDRAWPALETTE *c, IUnknown *d) EMU_UNSUPPORTED
	STDMETHOD(CreateSurface)(LPDDSURFACEDESC a, LPDIRECTDRAWSURFACE *b, IUnknown *c) EMU_UNSUPPORTED
	STDMETHOD(DuplicateSurface)(LPDIRECTDRAWSURFACE a, LPDIRECTDRAWSURFACE *b) EMU_UNSUPPORTED
	STDMETHOD(EnumDisplayModes)(DWORD a, LPDDSURFACEDESC b, LPVOID c, LPDDENUMMODESCALLBACK d) EMU_UNSUPPORTED
	STDMETHOD(EnumSurfaces)(DWORD a, LPDDSURFACEDESC b, LPVOID c, LPDDENUMSURFACESCALLBACK d) EMU_UNSUPPORTED
	STDMETHOD(FlipToGDISurface)() { return(DD_OK); }
	STDMETHOD(GetCaps)(LPDDCAPS pHW, LPDDCAPS pHEL) { emu_FillDDCaps(pHW); emu_FillDDCaps(pHEL); return(DD_OK); }
	STDMETHOD(GetDisplayMode)(LPDDSURFACEDESC a) EMU_UNSUPPORTED
	STDMETHOD(GetFourCCCodes)(LPDWORD a, LPDWORD b) EMU_UNSUPPORTED
	STDMETHOD(GetGDISurface)(LPDIRECTDRAWSURFACE *a) EMU_UNSUPPORTED
	STDMETHOD(GetMonitorFrequency)(LPDWORD a) EMU_UNSUPPORTED
	STDMETHOD(GetScanLine)(LPDWORD a) EMU_UNSUPPORTED
	STDMETHOD(GetVerticalBlankStatus)(LPBOOL a) EMU_UNSUPPORTED
	STDMETHOD(Initialize)(GUID *a) { return(DDERR_ALREADYINITIALIZED); }
	STDMETHOD(RestoreDisplayMode)() EMU_UNSUPPORTED
	STDMETHOD(SetCooperativeLevel)(HWND a, DWORD b) EMU_UNSUPPORTED
	STDMETHOD(SetDisplayMode)(DWORD a, DWORD b, DWORD c) EMU_UNSUPPORTED
	STDMETHOD(WaitForVerticalBlank)(DWORD a, HANDLE b) { return(DD_OK); }
};

STDMETHODIMP CEmuDD1::QueryInterface(REFIID riid, LPVOID *ppvObj)
{
	CEmuDD4 *pDD4;

	if(IsEqualIID(riid, IID_IDirectDraw4))
	{
		pDD4 = new CEmuDD4;
		if(!pDD4)
			return(E_OUTOFMEMORY);

		pDD4->m_nRefs = 1;
		g_pEmuDD4 = pDD4;
		*ppvObj = pDD4;
		return(DD_OK);
	}

	if(IsEqualIID(riid, IID_IDirectDraw) || IsEqualIID(riid, IID_IUnknown))
	{
		AddRef();
		*ppvObj = this;
		return(DD_OK);
	}

	*ppvObj = NULL;
	return(E_NOINTERFACE);
}


// ----------------------------------------------------------------------- //
// The entry points (ddemu.h).
// ----------------------------------------------------------------------- //

HRESULT WINAPI ddemu_DirectDrawCreate(GUID *pGUID, LPDIRECTDRAW *ppDD, IUnknown *pOuter)
{
	CEmuDD1 *pDD;

	*ppDD = NULL;
	pDD = new CEmuDD1;
	if(!pDD)
		return(DDERR_OUTOFMEMORY);

	pDD->m_nRefs = 1;
	*ppDD = pDD;
	return(DD_OK);
}

// One device: the display, as Wine's DirectDraw names it. Configurations
// with "CardDesc" "display" work with d3d.ren and d3d9.ren.
HRESULT WINAPI ddemu_DirectDrawEnumerateA(LPDDENUMCALLBACKA pCallback, LPVOID pContext)
{
	char name[32], desc[64];

	strcpy(name, "display");
	strcpy(desc, "Direct3D 9");
	pCallback(NULL, desc, name, pContext);
	return(DD_OK);
}

// The "Gamma" console variable (M-26) as the exponent of the present. 100
// is no change, as in retail; a larger value is brighter, a smaller one
// is darker. A value below 10 is a factor: retail's autoexec.cfg has 1.0,
// and d3d_SetGamma reads it as 100.
static float emu_GammaExponent(float gamma)
{
	if(gamma <= 0.0f)
		return(1.0f);
	if(gamma < 10.0f)
		gamma *= 100.0f;
	if(gamma < 40.0f)
		gamma = 40.0f;
	else if(gamma > 250.0f)
		gamma = 250.0f;
	return(gamma == 100.0f ? 1.0f : 100.0f / gamma);
}

void ddemu_Present()
{
	if(!g_pEmuScreen)
		return;

	static HRENDERVAR hVSync = NULL;
	static HRENDERVAR hGamma = NULL;

	EMU_TRACE("PRESENT");
	emu_FlushOverlay();

	// "VSync" can change while the game runs (the modern options page).
	if(!hVSync && g_pStruct)
		hVSync = g_pStruct->GetParameter("VSync");
	if(hVSync)
		d9_SetVSync(g_pStruct->GetParameterValueFloat(hVSync) != 0.0f);

	if(!hGamma && g_pStruct)
		hGamma = g_pStruct->GetParameter("Gamma");
	if(hGamma)
		d9_SetGamma(emu_GammaExponent(g_pStruct->GetParameterValueFloat(hGamma)));

	d9_Present();
}

const char* ddemu_Describe()
{
	return(g_EmuDesc);
}

#endif  // LITHTECH_D3D9
