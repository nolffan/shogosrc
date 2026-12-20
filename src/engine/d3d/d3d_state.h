// d3d_state.h -- the DirectDraw and Direct3D state of d3d.ren.
//
// d3d.ren uses DirectX 6 (DDRAW: DirectDrawEnumerateA, DirectDrawCreate;
// the IIDs in .rdata are IDirectDraw, IDirectDraw4, IDirectDrawSurface4,
// IDirectDrawGammaControl, IDirect3D3, IDirect3DTexture2 and the HAL, RGB,
// MMX and reference device GUIDs).
//
// All these globals are in .bss. The file that defines each one is not
// certain: the .bss order does not follow the files (see SPLIT.md). The
// most probable owner is in the comment. Until integration, a file that
// uses one of them declares it in its "Defined in other files" block, or
// includes this header.

#ifndef __D3D_STATE_H__
#define __D3D_STATE_H__

	#include <windows.h>
	#include <ddraw.h>
	#include <d3d.h>
	#include "renderstruct.h"


	// The engine's RenderStruct (RenderDLLSetup keeps the pointer).
	extern RenderStruct				*g_pStruct;				// 0x10045c84 (common_stuff)

	// DirectDraw (InitDevice 0x10014780 makes them; probably defined in
	// common_init: its .bss is 0x10045a90 .. 0x10045b13).
	extern LPDIRECTDRAW4			g_pDirectDraw;			// 0x10045ac8 ("LPDIRECTDRAW" hook)
	extern LPDIRECTDRAWSURFACE4		g_pBackBuffer;			// 0x10045abc ("BACKBUFFER" hook)
	extern LPDIRECTDRAWSURFACE4		g_pFrontBuffer;			// 0x10045ac0 (?)
	extern LPDIRECTDRAWSURFACE4		g_pZBuffer;				// 0x10045ac4 (?)

	// Direct3D (probably defined in d3d_init).
	extern LPDIRECT3D3				g_pD3D;					// 0x100461f0
	extern LPDIRECT3DDEVICE3		g_pD3DDevice;			// 0x100461f8
	extern LPDIRECT3DVIEWPORT3		g_pD3DViewport;			// 0x100461e8
	extern LPDIRECT3DMATERIAL3		g_pBackgroundMaterial;	// 0x100461ec
	extern D3DDEVICEDESC			g_DeviceDesc;			// 0x10046064 (?) (the HAL caps)

	// The frame state.
	extern char						g_bIn3D;				// 0x10046034 (Start3D, End3D, IsIn3D)
	extern char						g_bInOptimized2D;		// 0x10046030 (StartOptimized2D ...)
	extern DWORD					g_ScreenFormat;			// 0x10045c78 (GetScreenFormat (?))

#endif  // __D3D_STATE_H__
