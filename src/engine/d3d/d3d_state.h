// d3d_state.h -- the DirectDraw and Direct3D state of d3d.ren, and the
// functions of range B (0x1000f6c0 .. 0x1001a180) that other files call.
//
// d3d.ren uses DirectX 6 (DDRAW: DirectDrawEnumerateA, DirectDrawCreate;
// the IIDs in .rdata are IDirectDraw, IDirectDraw4, IDirectDrawSurface4,
// IDirectDrawGammaControl, IDirect3D3, IDirect3DTexture2 and the HAL, RGB,
// MMX and reference device GUIDs).
//
// All these globals are in .bss. icl puts the .bss of a file in the
// reverse order of definition, and the .bss of the files in link order.
// The owner file in the comment comes from this rule. A name with "(?)"
// is not certain.
//
// Only ADD to this header (other files include it). Keep it compiling.

#ifndef __D3D_STATE_H__
#define __D3D_STATE_H__

	#include <windows.h>
	#include <ddraw.h>
	#include <d3d.h>
#ifdef LITHTECH_D3D9
	// M-21: d3d9.ren makes its DirectDraw objects itself (Direct3D 9).
	#include "../d3d9/ddemu.h"
#endif
	#include "renderstruct.h"
	#include "../../Shogo/AppHeaders/dlink.h"
	#include "common_stuff.h"
	#include "counter.h"


	// ------------------------------------------------------------------ //
	// common_init.cpp (.bss 0x10045a90 .. 0x10045b13)
	// ------------------------------------------------------------------ //

	// One DirectDraw device (0xec bytes). gdenum.cpp makes the list.
	// common_init.cpp, d3d_init.cpp and gdenum.cpp use this definition.
	struct D3DDeviceInfo
	{
		DLink					m_Link;			// 0x00 (in g_Devices; m_pData points to the device)
		BOOL					m_bHardware;	// 0x0c
		GUID					m_DriverGUID;	// 0x10
		GUID					*m_pDriverGUID;	// 0x20
		char					m_Name[100];	// 0x24
		char					m_Desc[100];	// 0x88
	};

	// The head of the circular device list (.data 0x100410f0, a DLink:
	// {&g_Devices, &g_Devices, NULL}). Each link is the m_Link of a
	// D3DDeviceInfo. Its m_pData points to that D3DDeviceInfo.
	extern DLink					g_Devices;				// 0x100410f0 (common_init)

	extern D3DDeviceInfo			*g_pEnumDevice;			// 0x10045a90 (GetSupportedModes)
	extern RMode					*g_pModeList;			// 0x10045a94 (GetSupportedModes)
	// The bank of the object queue links (a StdLith StructBank, 0x1c
	// bytes: include struct_bank.h, or declare it in the file).
	// d3d_Init: sb_Init2(&g_ObjectLinkBank, 0x10, 0x20, 0x80).
	//	extern StructBank			g_ObjectLinkBank;		// 0x10045a98

	extern LPDIRECTDRAWCOLORCONTROL	g_pColorControl;		// 0x10045ab4
	extern LPDIRECTDRAWSURFACE4		g_pZBuffer;				// 0x10045ab8 (attached to the back buffer)
	extern LPDIRECTDRAWSURFACE4		g_pBackBuffer;			// 0x10045abc ("BACKBUFFER" hook)
	extern LPDIRECTDRAWSURFACE4		g_pFrontBuffer;			// 0x10045ac0 (the flip chain, or the render target in a window)
	extern LPDIRECTDRAWSURFACE4		g_pWindowPrimary;		// 0x10045ac4 (the primary surface in a window)
	extern LPDIRECTDRAW4			g_pDirectDraw;			// 0x10045ac8 ("LPDIRECTDRAW" hook)
	extern DWORD					g_Unused45acc;			// 0x10045acc (no code uses it)

	// The last value of a console variable, and a flag that tells that
	// the value is set. d3d_Init sets the flags to 0.
	extern long						g_LastBilinear;			// 0x10045ad0
	extern DWORD					g_bBilinearSet;			// 0x10045ad4
	extern long						g_LastDither;			// 0x10045ad8
	extern DWORD					g_bDitherSet;			// 0x10045adc
	extern float					g_LastMipmapBias;		// 0x10045ae0
	extern DWORD					g_bMipmapBiasSet;		// 0x10045ae4
	extern float					g_LastFogFarZ;			// 0x10045ae8 (?)
	extern float					g_LastFogNearZ;			// 0x10045aec (?)
	extern long						g_LastFogR;				// 0x10045af0
	extern long						g_LastFogG;				// 0x10045af4
	extern long						g_LastFogB;				// 0x10045af8
	extern long						g_LastFogEnable;		// 0x10045afc
	extern DWORD					g_bFogSet;				// 0x10045b00
	extern float					g_LastGamma;			// 0x10045b04
	extern DWORD					g_bGammaSet;			// 0x10045b08
	extern float					g_LastWarbleScale;		// 0x10045b0c
	extern DWORD					g_bWarbleScaleSet;		// 0x10045b10

	void	d3d_FreeDeviceList();								// 0x1000f6c0 (called by gdenum)
	BOOL	d3d_IsNullRender();									// 0x1000f710
	void	d3d_ListDevices();									// 0x1000f750
	void	d3d_TermDirectDraw();								// 0x1000f7f0
	void	d3d_Term();											// 0x1000f8f0


	// ------------------------------------------------------------------ //
	// common_stuff.cpp (.bss 0x10045b14 .. 0x10045c87): the globals that
	// are not console variables. d3d_Init (0x1000fd10) sets them.
	// ------------------------------------------------------------------ //

	extern float					g_FogValues[7];			// 0x10045b70 .. 0x10045b8b: [0..2] (fog color - 0.5)*2*255, [3] FogFarZ - FogNearZ, [4..6] the fog color 0..1
	extern DWORD					g_ScreenScaleY;			// 0x10045c08 (?) (d3d_Init sets it to 1)
	extern DWORD					g_ScreenScaleX;			// 0x10045c0c (?) (d3d_Init sets it to 1)
	extern DWORD					g_bLightSaturateSet;	// 0x10045c20
	extern float					g_LastLightSaturate;	// 0x10045c24
	extern DWORD					g_bSysMem;				// 0x10045c30 (the "SysMem" console variable)
	extern DWORD					g_nFramesDrawn;			// 0x10045c40 (?) (common_draw increments it)
	extern DWORD					g_ScreenHeight;			// 0x10045c44
	extern DWORD					g_ScreenWidth;			// 0x10045c48
	extern DWORD					g_SurfaceMemFlag;		// 0x10045c4c (DDSCAPS_VIDEOMEMORY, or DDSCAPS_SYSTEMMEMORY)
	extern DWORD					g_ScreenBitDepth;		// 0x10045c54 (always 16)
	extern DWORD					g_bWindowed;			// 0x10045c58
	extern HWND						g_hWnd;					// 0x10045c5c

	// A table of bytes (width*height) that d3d_RenderScene makes from a
	// texture of the world; drawmodel.cpp reads it (?).
	extern void						*g_pModelLightTableTexture;	// 0x10045c60 (?)
	extern DWORD					g_ModelLightTableMaxX;	// 0x10045c64 (?) (width-1)
	extern DWORD					g_ModelLightTableMaxY;	// 0x10045c68 (?) (height-1)
	extern DWORD					g_ModelLightTableWidth;	// 0x10045c6c (?)
	extern DWORD					g_ModelLightTableHeight;	// 0x10045c70 (?)
	extern BYTE						*g_pModelLightTable;	// 0x10045c74 (?)

	// The format of the screen: 1 for 5-5-5, 0 for 5-6-5.
	extern DWORD					g_ScreenFormat;			// 0x10045c78


	// ------------------------------------------------------------------ //
	// d3d_init.cpp (.bss 0x10046030 .. 0x100461ff (?))
	// ------------------------------------------------------------------ //

	extern LPDIRECT3D3				g_pD3D;					// 0x100461f0
	extern LPDIRECT3DDEVICE3		g_pD3DDevice;			// 0x100461f8
	extern LPDIRECT3DVIEWPORT3		g_pD3DViewport;			// 0x100461e8
	extern LPDIRECT3DMATERIAL3		g_pBackgroundMaterial;	// 0x100461ec

	// The texture stage that the next BindTexture uses (0 or 1). Set
	// by InitDevice (0x1001507f).
	extern DWORD					g_CurTextureStage;		// 0x1004603c (?)
	// 1 when the device does one-pass lightmaps (InitDevice 0x10015182).
	extern DWORD					g_b1PassLightmaps;		// 0x10046038 (?)

	// The frame state.
	extern DWORD					g_bIn3D;				// 0x10046034 (Start3D, End3D, IsIn3D) (read and written as a DWORD)
	extern DWORD					g_bInOptimized2D;		// 0x10046030 (StartOptimized2D ...)

	// What the device can do (d3d_GetDeviceCaps 0x10013c50 fills it).
	struct D3DCaps
	{
		BOOL			m_bSrcBlendSrcColor;	// 0x000 0x10046064
		BOOL			m_bDestBlendSrcAlpha;	// 0x004
		BOOL			m_bTBlendAdd;			// 0x008
		BOOL			m_bTBlendModulate;		// 0x00c
		BOOL			m_bDither;				// 0x010
		BOOL			m_bDrawPrim;			// 0x014
		BOOL			m_bVidMemTextures;		// 0x018
		BOOL			m_bSysMemTextures;		// 0x01c
		BOOL			m_bAGPTextures;			// 0x020
		long			m_nZBufferBits;			// 0x024 (-1: not known)
		long			m_nDeviceBits;			// 0x028 (-1: not known)
		DWORD			m_dwTextureMem;			// 0x02c
		DWORD			m_dwVideoMem;			// 0x030
		D3DDEVICEDESC	m_Desc;					// 0x034 0x10046098
		D3DPRIMCAPS		m_TriCaps;				// 0x130 0x10046194
	};

	extern DDPIXELFORMAT			g_ZFormat;				// 0x10046040 (the z-buffer format)
	extern BOOL						g_bFindZFormat;			// 0x10046060
	extern D3DCaps					g_D3DCaps;				// 0x10046064 .. 0x100461cb
	extern BOOL						g_bPowerVR;				// 0x100461cc (no shadows, no fullbrites)
	extern BOOL						g_bCanDoShadows;		// 0x100461d0
	extern BOOL						g_bModelFullbrites;		// 0x100461d4
	extern BOOL						g_bLightAddPoly;		// 0x100461d8
	extern BOOL						g_bForce1Pass;			// 0x100461dc (Force1Pass, 0 if the card cannot)
	extern BOOL						g_bGouraudFullbrites;	// 0x100461e0
	extern BOOL						g_bLightmapCapable;		// 0x100461e4
	extern BOOL						g_bZBufferEnable;		// 0x100461f4 (D3DRENDERSTATE_ZENABLE value)

	// The render context (0x430 bytes). CreateContext (0x10014710) makes
	// it. The lightmap code (lmpaging.cpp, lmsurfaces.cpp) uses the rest.
	struct D3DRenderContext
	{
		DWORD			m_Unknown00[2];			// 0x000
		void			*m_pWorld;				// 0x008 (from the engine's context init)
		WORD			m_wCurFrameCode;		// 0x00c (0xFFFF at the start)
		WORD			m_wPad0e;				// 0x00e
		BYTE			m_Unknown10[0x420];		// 0x010
	};

	// The argument of CreateContext (RenderStruct 0x6c).
	struct D3DRenderContextInit
	{
		void			*m_pWorld;				// 0x00
	};

	// d3d_init.cpp
	void	d3d_SetGamma();										// 0x10013240 (all the console-variable render states)
	void	d3d_ListDeviceCaps();								// 0x10013850
	void	d3d_SetDefaultStates();								// 0x10013f40
	BOOL	d3d_IsForceMode(char *pParam, char *pValue);		// 0x100142a0
	void	d3d_DetectCard();									// 0x100142f0
	void	d3d_TermD3D();										// 0x10014450 (d3d_TermDirectDraw calls it)
	void	d3d_TermSubsystems();								// 0x10014510 (d3d_Term calls it)
	int		d3d_InitSubsystems();									// 0x100146f0 (d3d_Init calls it; returns TRUE)
	BOOL	d3d_InitDevice(D3DDeviceInfo *pDevice, RenderStructInit *pInit);	// 0x10014780


	// ------------------------------------------------------------------ //
	// d3d_draw.cpp (.bss 0x10045c88 .. 0x1004602f), with the old
	// d3d_common.cpp. The files give their own types to these globals:
	//	ClipVert		*g_TLVertPool;			// 0x10046018 (32-byte TL vertices)
	//	PolyGroup		*g_pPolyGroups;			// 0x10045fb8 (the texture groups of the texture pass)
	//	(?)				*g_pGouraudPolies;		// 0x10045fb4 (the gouraud groups)
	//	DeferredPoly	*g_pDeferredPolies;		// 0x10045fb0
	//	DrawPolyFn		g_pfnDrawTexturedPoly;	// 0x10045ca8 (and Lightmap ca4, Deferred ca0, Gouraud c9c)
	//	StructBank		g_ClipVertBank;			// 0x10045ff4 (0x100, 0x10)
	//	StructBank		g_DeferredPolyBank;		// 0x10045fd8 (0x18, 0x80, 0x300)
	//	StructBank		g_PolyGroupBank;		// 0x10045fbc (0xc, 0x64: PolyGroup, GouraudGroup)
	//	DVector			g_vLastLightScale;		// 0x1004601c (5, 5, 5)
	// and these functions:
	//	BOOL d3d_ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts);	// 0x100104b0
	//	void d3d_DeferPoly(WorldPoly *pPoly);		// 0x10010900 (register entry 0x10010904)
	//	void d3d_DrawPolyFlat(WorldPoly *pPoly);	// 0x10010e20 (register entry 0x10010e24)
	// ------------------------------------------------------------------ //

	extern DWORD					g_nFramesSinceClear;	// 0x10045c98 (Clear sets 0, RenderScene adds 1)
	extern DWORD					g_bDrawGouraudFullbrites;	// 0x10045cac (?)
	// The light scale tables: entry i is i * the model light scale.
	extern BYTE						g_LightTableR[256];		// 0x10045cb0
	extern BYTE						g_LightTableG[256];		// 0x10045db0
	extern BYTE						g_LightTableB[256];		// 0x10045eb0
	extern DWORD					g_nTLVertPool;			// 0x10046010 (the size of g_TLVertPool)
	extern DWORD					g_nTLVertPool14;		// 0x10046014 (the vertices used in g_TLVertPool)

	void	d3d_SetTextureModulate();							// 0x10010660
	void	d3d_SetTranslucentStates();							// 0x100107a0
	void	d3d_UnsetTranslucentStates(int bZWrite);			// 0x10010830
	BOOL	d3d_GrowTLVertPool(DWORD nWanted);					// 0x10010890
	void	d3d_FreeDeferredPolies(struct DeferredPoly *pList);	// 0x100113b0
	void	d3d_DisableTexture();								// 0x100114d0
	void	d3d_DrawDeferredPolies();							// 0x10011520
	void	d3d_Clear(RECT *pRect, DWORD flags);				// 0x10011930 (RenderStruct 0x74)
	void	d3d_SetDrawMode(int mode);							// 0x100119c0 (register entry 0x100119c4)
	void	d3d_DrawWorldPolies(int bAdditive);					// 0x10011a40 (register entry 0x10011a44)
	void	d3d_SetTransforms();								// 0x10011b80
	void	d3d_TermDraw();										// 0x100125b0
	void	d3d_InitDraw();										// 0x10012620


	// ------------------------------------------------------------------ //
	// d3d_texture.cpp (.bss 0x10046220 .. 0x10046674)
	// ------------------------------------------------------------------ //

	// A texture in video memory (0x3c bytes, from g_RTextureBank).
	struct RTexture
	{
		float					m_fInvWidth;		// 0x00 (1 / width)
		float					m_fInvHeight;		// 0x04 (1 / height)
		LPDIRECT3DTEXTURE2		m_pD3DTexture;		// 0x08
		LPDIRECTDRAWSURFACE4	m_pSurface;			// 0x0c
		DWORD					m_MemoryUse;		// 0x10 (bytes)
		WORD					m_FrameCode;		// 0x14 (g_CurFrameCode when last used)
		WORD					m_Pad16;			// 0x16
		RTexture				*m_pSelf;			// 0x18
		DLink					m_Link;				// 0x1c (in g_TextureList or a lightmap list)
		WORD					m_Width;			// 0x28 (of the first mipmap of the data)
		WORD					m_Height;			// 0x2a
		void					*m_pSharedTexture;	// 0x2c (the engine's texture; +0x08 points back)
		BYTE					m_bFullbrite;		// 0x30 (?) (TextureData flag 1)
		BYTE					m_Stage;			// 0x31
		WORD					m_bMasterPalette;	// 0x32 (counted in RenderStruct m_Data4C)
		DWORD					m_Flags;			// 0x34 (bit 0: kept, not freed by UnbindTexture)
		RTexture				*m_pNext;			// 0x38
	};

	// The texture format groups: the pixel format of each kind of
	// texture (d3d_SelectTextureFormats fills g_TextureFormats).
	#define TF_ALPHA		0
	#define TF_NORMAL		1
	#define TF_PALETTIZED	2
	#define TF_INTERFACE	3
	#define TF_LIGHTMAP		4
	#define NUM_TF			5

	struct TextureFormat;
	extern TextureFormat*			g_TextureFormats[NUM_TF];	// 0x1004652c

	// The texture that is set on each texture stage (NULL: none).
	extern RTexture*				g_pCurTexture[2];		// 0x10046520
	// The texel size of the texture on each stage (1/width, 1/height).
	extern float					g_TextureScale[2][2];	// 0x10046510
	// All the RTextures of the engine's textures (a DLink head).
	extern DLink					g_TextureList;			// 0x10041958


	// ------------------------------------------------------------------ //
	// The functions of range B that other files call. The names and the
	// types are not final ("(?)").
	// ------------------------------------------------------------------ //

	// common_init.cpp
	void	d3d_FreeDeviceList();								// 0x1000f6c0 (called by gdenum)

	// d3d_draw.cpp (with the old d3d_common.cpp). See the d3d_draw.cpp
	// section below.

	// d3d_texture.cpp
	// Makes the RTexture of a texture (the engine's SharedTexture) and
	// returns it (NULL if it cannot). flags goes to RTexture m_Flags.
	int		d3d_SetTexture(void *pTexture, DWORD stage, DWORD flags);	// 0x10019690 (register entry 0x1001969c)
	void	d3d_TermTextureData();								// 0x10018f10
	void	d3d_FreeTextures();									// 0x10019080
	void	d3d_ClearUploadCounts();							// 0x100194c0
	void	d3d_PrintUploadCounts();							// 0x100194e0
	void	d3d_ListTextureFormats();							// 0x10019580
	int		d3d_UpdateLightmap(struct LMWorldPoly *pPoly);		// 0x10019730 (lmworld)
	DWORD	d3d_GetTextureFullbrite(void *pTexture, DWORD stage);	// 0x10019a90
	int		d3d_SelectTextureFormats();							// 0x10019c80

	// ------------------------------------------------------------------ //
	// The surfaces (d3d_surface.cpp, d3d_optimizedsurface.cpp).
	// ------------------------------------------------------------------ //

	// One tile of an optimized surface (0x20 bytes): a texture of at most
	// 128x128 pixels.
	struct OptimizedTile
	{
		RECT					m_Rect;			// 0x00 (the part of the surface)
		DWORD					m_TexWidth;		// 0x10
		DWORD					m_TexHeight;	// 0x14
		LPDIRECT3DTEXTURE2		m_pTexture;		// 0x18
		LPDIRECTDRAWSURFACE4	m_pSurface;		// 0x1c
	};

	// The textures of an optimized surface (OptimizeSurface makes it).
	struct OptimizedSurface
	{
		DWORD					m_nTilesX;		// 0x00
		DWORD					m_nTilesY;		// 0x04
		OptimizedTile			m_Tiles[1];		// 0x08 (m_nTilesX * m_nTilesY)
	};

	// A 2D surface (0x88 bytes). CreateSurface (0x10016330) makes it.
	struct D3DSurface
	{
		LPDIRECTDRAWSURFACE4	m_pSurface;			// 0x00 (system memory)
		DDSURFACEDESC2			m_Desc;				// 0x04
		DWORD					m_TransparentColor;	// 0x80 (the color key that is set)
		OptimizedSurface		*m_pOptimized;		// 0x84
#ifdef LITHTECH_MODERN
		// The modern build (d3d_modern.cpp): the 32-bit copy that a
		// 32-bit screen gets its blits from, and its state.
		LPDIRECTDRAWSURFACE4	m_pMirror;			// the copy in the screen's format
		DWORD					m_bMirrorDirty;		// the 5-6-5 pixels changed
		DWORD					m_MirrorKey;		// the 5-6-5 color key set on the copy (0xFFFFFFFF: none)
#endif
	};

	// The argument of BlitToScreen (RenderStruct 0xcc).
	#define BLIT_TRANSPARENT	1

	struct BlitRequest
	{
		D3DSurface				*m_pSurface;		// 0x00
		DWORD					m_BlitOptions;		// 0x04 (BLIT_ flags)
		DWORD					m_TransparentColor;	// 0x08
		RECT					*m_pSrcRect;		// 0x0c
		RECT					*m_pDestRect;		// 0x10
	};

	// d3d_optimizedsurface.cpp
	void	d3d_FreeOptimizedSurface(D3DSurface *pSurface);			// 0x10015480
	void	d3d_BlitOptimized(BlitRequest *pRequest);				// 0x10015fc0

#ifdef LITHTECH_MODERN
	#include "d3d_modern.h"

#endif
#endif  // __D3D_STATE_H__
