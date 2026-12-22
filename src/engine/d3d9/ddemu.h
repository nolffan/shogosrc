// ddemu.h -- the DirectDraw 6 and Direct3D 6 objects of d3d9.ren
// (ddemu.cpp; docs/MODERN.md, M-21).
//
// d3d9.ren is d3d.ren's source (src/engine/d3d/) compiled again with
// LITHTECH_D3D9. That code draws through IDirectDraw4,
// IDirectDrawSurface4, IDirect3D3, IDirect3DDevice3, IDirect3DTexture2 and
// IDirect3DViewport3. In d3d9.ren these are objects of ddemu.cpp, which do
// the work with Direct3D 9 (d9_device.cpp). d3d_state.h includes this
// header after ddraw.h and d3d.h, so that DirectDrawCreate and
// DirectDrawEnumerate make our objects, not ddraw.dll's. d3d9.ren does
// not load ddraw.dll.
//
// Engine-generic: shared with blood2src. A Blood II light-map file that
// calls g_pD3DDevice-> works without a change.

#ifndef __DDEMU_H__
#define __DDEMU_H__

#ifdef LITHTECH_D3D9

	HRESULT WINAPI	ddemu_DirectDrawCreate(GUID *pGUID, LPDIRECTDRAW *ppDD, IUnknown *pOuter);
	HRESULT WINAPI	ddemu_DirectDrawEnumerateA(LPDDENUMCALLBACKA pCallback, LPVOID pContext);

	// d3d_SwapBuffers: shows the screen (all window kinds).
	void			ddemu_Present();

	// The "RenderCommand info" text.
	const char*		ddemu_Describe();

	#undef DirectDrawEnumerate
	#define DirectDrawCreate		ddemu_DirectDrawCreate
	#define DirectDrawEnumerate		ddemu_DirectDrawEnumerateA

#endif  // LITHTECH_D3D9

#endif  // __DDEMU_H__
