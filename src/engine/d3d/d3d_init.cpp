// d3d_init.cpp -- the Direct3D device: setup, caps and the frame calls.
//
// d3d.ren 0x10013240 .. 0x10015480: 19 functions, 8768 bytes.
//
// Device setup: gamma (0x10013240), the caps dump (0x10013850), the
// chipset detection (0x100142f0), DeleteContext, RenderCommand,
// GetInfoFlags, Start3D, End3D, IsIn3D, CreateContext, InitDevice
// (0x10014780: DirectDrawCreate, IDirect3D3, the device, the viewport,
// the material) and the texture stage setup.
//
// Evidence: Register entries 0x100142a8 (called in the range). The
// strings of InitDevice end before the pool of the surfaces. 0x10014530
// .. 0x10014780 is one TU.
//
// Related source: PH d3d_init.cpp
//
// Functions (retail address, size, probable name):
//   0x10013240  1552  gamma update (?)
//   0x10013850  1024  caps dump (?)
//   0x10013c50   736  ?
//   0x10013f30    16  ?
//   0x10013f40   752  ?
//   0x10014230   112  ?
//   0x100142a0    80  ?
//   0x100142f0   304  chipset detection (?)
//   0x10014420    48  d3d_DeleteContext (0x70)
//   0x10014450   192  ?
//   0x10014510    32  ?
//   0x10014530   288  d3d_RenderCommand (0x94)
//   0x10014650    16  d3d_GetInfoFlags (0xa0)
//   0x10014660    64  d3d_Start3D (0x78)
//   0x100146a0    64  d3d_End3D (0x7c)
//   0x100146e0    16  d3d_IsIn3D (0x80)
//   0x100146f0    32  d3d_InitSubsystems
//   0x10014710   112  d3d_CreateContext (0x6c)
//   0x10014780  3328  d3d_InitDevice (?)

// Includes...

#include <string.h>
#include <math.h>
#include "d3d_state.h"


// Defined in other files (to headers at integration)

void	d3d_SetTextureModulate();								// 0x10010660 (d3d_common.cpp)
void	d3d_TermTextureData();									// 0x10018f10 (d3d_texture.cpp)
void	d3d_FreeTextures();										// 0x10019080 (d3d_texture.cpp)
void	d3d_ListTextureFormats();								// 0x10019580 (d3d_texture.cpp)
int		d3d_SelectTextureFormats();								// 0x10019c80 (d3d_texture.cpp)
void	d3d_TermObjectModules();								// 0x10020bd0 (drawobjects.cpp)
void	d3d_InitObjectModules();								// 0x10020cd0 (drawobjects.cpp)
int		d3d_CreateLightmapPages(void *pContext);				// 0x1002ae30 (lmpaging.cpp)
void	d3d_FreeContextLightmaps(void *pContext);				// 0x1002b900 (lmsurfaces.cpp)
void	d3d_SetLightmapTextureStages();							// 0x10030700 (lmworld.cpp)
void	Unknown58();											// 0x10032fa0 (worldtree.cpp: an empty function; ICF folds the empty functions)


// Globals...
//
// .bss 0x10046030 .. 0x100461ff. icl puts .bss in the reverse order of
// definition: the first global here has the highest address.

LPDIRECT3DDEVICE3		g_pD3DDevice;			// 0x100461f8
BOOL					g_bZBufferEnable;		// 0x100461f4 (D3DRENDERSTATE_ZENABLE)
LPDIRECT3D3				g_pD3D;					// 0x100461f0
LPDIRECT3DMATERIAL3		g_pBackgroundMaterial;	// 0x100461ec
LPDIRECT3DVIEWPORT3		g_pD3DViewport;			// 0x100461e8
BOOL					g_bLightmapCapable;		// 0x100461e4
BOOL					g_bGouraudFullbrites;	// 0x100461e0
BOOL					g_bForce1Pass;			// 0x100461dc
BOOL					g_bLightAddPoly;		// 0x100461d8
BOOL					g_bModelFullbrites;		// 0x100461d4
BOOL					g_bCanDoShadows;		// 0x100461d0
BOOL					g_bPowerVR;				// 0x100461cc
D3DCaps					g_D3DCaps;				// 0x10046064
BOOL					g_bFindZFormat;			// 0x10046060
DDPIXELFORMAT			g_ZFormat;				// 0x10046040
DWORD					g_CurTextureStage;		// 0x1004603c (?)
DWORD					g_b1PassLightmaps;		// 0x10046038
DWORD					g_bIn3D;				// 0x10046034
DWORD					g_bInOptimized2D;		// 0x10046030


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetGamma   [0x10013240]
//	Blood II: identical. Shogo is NEAR: same size; the float compares (fcom/fcomps) and the order of the COM argument stores are different.
//
//	PURPOSE:	Sets the render states that the console variables control
//				(gamma, fog, mipmap bias, dither, bilinear), when they
//				changed. ReadConsoleVariables calls it.
// ----------------------------------------------------------------------- //

void d3d_SetGamma()
{
	DDCOLORCONTROL cc;
	HRESULT hResult;
	float gamma, fogNearZ, fogFarZ;

	if(!g_pD3DDevice)
		return;

	if(g_CV_Gamma == 1.0f)
		g_CV_Gamma = 100.0f;

	// Gamma.
	if(!g_bGammaSet || g_CV_Gamma != g_LastGamma)
	{
		if(g_pColorControl)
		{
			memset(&cc, 0, sizeof(cc));
			cc.dwSize = sizeof(cc);
			cc.dwFlags = DDCOLOR_GAMMA;

			gamma = g_CV_Gamma;
			if(g_CV_Gamma < 40.0f)
				gamma = 40.0f;
			else if(g_CV_Gamma > 100.0f)
				gamma = 100.0f;

			cc.lGamma = (long)gamma;

			hResult = IDirectDrawColorControl_SetColorControls(g_pColorControl, &cc);
			if(hResult != DD_OK)
				g_pStruct->ConsolePrint("Error changing gamma (0x%x)", hResult & 0xFFFF);
		}

		g_bGammaSet = TRUE;
		g_LastGamma = g_CV_Gamma;
	}

	// Fog.
	if(!(g_D3DCaps.m_TriCaps.dwRasterCaps & D3DPRASTERCAPS_FOGTABLE))
		g_CV_FogEnable = 0;

	fogNearZ = g_CV_FogNearZ;
	fogFarZ = g_CV_FogFarZ;
#ifdef BLOOD2
	if(fogNearZ == fogFarZ)
#else
	if(fogFarZ == fogNearZ)
#endif
		g_CV_FogEnable = 0;

	if(!g_bFogSet ||
		g_LastFogEnable != g_CV_FogEnable ||
		g_LastFogR != g_CV_FogR ||
		g_LastFogG != g_CV_FogG ||
		g_LastFogB != g_CV_FogB ||
		fabs(g_LastFogNearZ - fogNearZ) > 0.001f ||
		fabs(g_LastFogFarZ - fogFarZ) > 0.001f)
	{
		g_FogValues[4] = (float)g_CV_FogR * (1.0f / 255.0f);
		g_FogValues[5] = (float)g_CV_FogG * (1.0f / 255.0f);
		g_FogValues[6] = (float)g_CV_FogB * (1.0f / 255.0f);

#ifdef BLOOD2
		if(g_CV_CoolFog)
			IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_FOGTABLEMODE, D3DFOG_NONE);
		else
#else
		if(!g_CV_CoolFog)
#endif
			IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_FOGTABLEMODE, D3DFOG_LINEAR);
#ifndef BLOOD2
		else
			IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_FOGTABLEMODE, D3DFOG_NONE);
#endif

		IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_FOGCOLOR,
			RGBA_MAKE((long)(g_FogValues[4] * 255.0f), (long)(g_FogValues[5] * 255.0f), (long)(g_FogValues[6] * 255.0f), 255));
		IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_FOGTABLESTART, *((DWORD*)&g_CV_FogNearZ));
		IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_FOGTABLEEND, *((DWORD*)&g_CV_FogFarZ));
		IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_FOGENABLE, g_CV_FogEnable);

		g_FogValues[0] = (g_FogValues[4] - 0.5f) * 2.0f * 255.0f;
		g_FogValues[1] = (g_FogValues[5] - 0.5f) * 2.0f * 255.0f;
		g_FogValues[2] = (g_FogValues[6] - 0.5f) * 2.0f * 255.0f;
		g_FogValues[3] = g_CV_FogFarZ - g_CV_FogNearZ;

		g_LastFogEnable = g_CV_FogEnable;
		g_LastFogR = g_CV_FogR;
		g_LastFogG = g_CV_FogG;
		g_LastFogB = g_CV_FogB;
		g_LastFogNearZ = g_CV_FogNearZ;
		g_LastFogFarZ = g_CV_FogFarZ;
		g_bFogSet = TRUE;
	}

	// Mipmap bias.
	if(!g_bMipmapBiasSet || g_LastMipmapBias != g_CV_MipmapBias)
	{
		IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 0, D3DTSS_MIPMAPLODBIAS, *((DWORD*)&g_CV_MipmapBias));
		g_bMipmapBiasSet = TRUE;
		g_LastMipmapBias = g_CV_MipmapBias;
	}

	// Dither.
	if(!g_bDitherSet || g_LastDither != g_CV_Dither)
	{
		if(g_pD3DDevice)
		{
			IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_DITHERENABLE, g_CV_Dither);
			g_bDitherSet = TRUE;
			g_LastDither = g_CV_Dither;
		}
	}

	// Bilinear filtering.
	if(!g_bBilinearSet || g_LastBilinear != g_CV_Bilinear)
	{
		if(g_pD3DDevice)
		{
#ifdef BLOOD2
			IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 0, D3DTSS_MINFILTER, g_CV_Bilinear ? D3DTFN_LINEAR : D3DTFN_POINT);
#endif
			IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 0, D3DTSS_MAGFILTER, g_CV_Bilinear ? D3DTFG_LINEAR : D3DTFG_POINT);
#ifndef BLOOD2
			IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 0, D3DTSS_MINFILTER, g_CV_Bilinear ? D3DTFN_LINEAR : D3DTFN_POINT);
#endif
			IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 0, D3DTSS_MIPFILTER, D3DTFP_POINT);
			g_bBilinearSet = TRUE;
			g_LastBilinear = g_CV_Bilinear;
		}
	}
#ifdef LITHTECH_MODERN

	// M-8: trilinear and anisotropic filtering.
	d3dm_SetFilters(TRUE);
#endif
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ListDeviceCaps   [0x10013850]
//	NEAR: same size; retail loads g_pDirectDraw one more time near the end.
//
//	PURPOSE:	Prints the driver and the caps of the device (the
//				LISTDEVICECAPS command).
// Also tried: YESNO as an inline function.
// ----------------------------------------------------------------------- //

#define YESNO(x)	((x) ? "Yes" : "No")

void d3d_ListDeviceCaps()
{
	DDDEVICEIDENTIFIER id;

	if(g_pDirectDraw)
	{
		memset(&id, 0, sizeof(id));
		if(IDirectDraw4_GetDeviceIdentifier(g_pDirectDraw, &id, 0) == DD_OK)
		{
			g_pStruct->ConsolePrint("---------------------------------------------------------------");
			g_pStruct->ConsolePrint("Driver: %s", id.szDriver);
			g_pStruct->ConsolePrint("Description: %s", id.szDescription);
			g_pStruct->ConsolePrint("Product: 0x%x, Version: 0x%x, SubVersion: 0x%x, Build: 0x%x",
				HIWORD(id.liDriverVersion.HighPart), LOWORD(id.liDriverVersion.HighPart),
				HIWORD(id.liDriverVersion.LowPart), LOWORD(id.liDriverVersion.LowPart));
			g_pStruct->ConsolePrint("VendorID: 0x%x, DeviceID: 0x%x, SubSysID: 0x%x, Revision: 0x%x",
				id.dwVendorId, id.dwDeviceId, id.dwSubSysId, id.dwRevision);
			g_pStruct->ConsolePrint("---------------------------------------------------------------");
		}
	}

	g_pStruct->ConsolePrint("Model fullbrites: %s, Gouraud fullbrites: %s",
		YESNO(g_bModelFullbrites), YESNO(g_bGouraudFullbrites));
	g_pStruct->ConsolePrint("Lightmap capable: %s, Light add poly: %s",
		YESNO(g_bLightmapCapable), YESNO(g_bLightAddPoly));
	g_pStruct->ConsolePrint("DrawPrim: %s, Dither: %s",
		YESNO(g_D3DCaps.m_bDrawPrim), YESNO(g_D3DCaps.m_bDither));
	g_pStruct->ConsolePrint("Src blend SRCCOLOR: %s, Dest blend SRCALPHA: %s",
		YESNO(g_D3DCaps.m_bSrcBlendSrcColor), YESNO(g_D3DCaps.m_bDestBlendSrcAlpha));
	g_pStruct->ConsolePrint("TBlend Add: %s, TBlend Modulate (gouraud): %s",
		YESNO(g_D3DCaps.m_bTBlendAdd), YESNO(g_D3DCaps.m_bTBlendModulate));
	g_pStruct->ConsolePrint("LINEARMIPNEAREST supported: %s",
		YESNO(g_D3DCaps.m_TriCaps.dwTextureFilterCaps & D3DPTFILTERCAPS_LINEARMIPNEAREST));
	g_pStruct->ConsolePrint("Square textures only: %s, Vid mem textures: %s",
		YESNO(g_D3DCaps.m_TriCaps.dwTextureCaps & D3DPTEXTURECAPS_SQUAREONLY), YESNO(g_D3DCaps.m_bVidMemTextures));
	g_pStruct->ConsolePrint("System mem textures: %s, AGP mem textures: %s",
		YESNO(g_D3DCaps.m_bSysMemTextures), YESNO(g_D3DCaps.m_bAGPTextures));
	g_pStruct->ConsolePrint("Texture Memory: %d, Video Memory: %d",
		g_D3DCaps.m_dwTextureMem, g_D3DCaps.m_dwVideoMem);
	g_pStruct->ConsolePrint("ZBuffer Depth: %d, Device Depth: %d",
		g_D3DCaps.m_nZBufferBits, g_D3DCaps.m_nDeviceBits);
	g_pStruct->ConsolePrint("Z-test: %s, Table fog: %s, Palette alpha: %s",
		YESNO(g_D3DCaps.m_TriCaps.dwRasterCaps & D3DPRASTERCAPS_ZTEST),
		YESNO(g_D3DCaps.m_TriCaps.dwRasterCaps & D3DPRASTERCAPS_FOGTABLE),
		YESNO(g_D3DCaps.m_TriCaps.dwTextureCaps & D3DPTEXTURECAPS_ALPHAPALETTE));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetDeviceCaps   [0x10013c50]
//	Blood II: identical (the forms under BLOOD2). The note is for Shogo.
//	NEAR: 848 of 736 bytes; retail uses lea for the stack addresses, ours uses mov+add.
//
//	PURPOSE:	Reads the caps of the device into g_D3DCaps. Only
//				d3d_InitDevice calls it (a register entry only).
// ----------------------------------------------------------------------- //

static void d3d_GetDeviceCaps(LPDIRECT3DDEVICE3 pDevice, D3DCaps *pCaps)
{
	D3DDEVICEDESC halDesc, helDesc;
	D3DDEVICEDESC *pDesc;
	D3DPRIMCAPS *pTriCaps;
	DDSCAPS2 ddsCaps;
	DWORD texTotal, texFree, vidTotal, vidFree;

	memset(&halDesc, 0, sizeof(halDesc));
	memset(&helDesc, 0, sizeof(helDesc));
#ifdef BLOOD2
	helDesc.dwSize = halDesc.dwSize = sizeof(D3DDEVICEDESC);
#else
	halDesc.dwSize = helDesc.dwSize = sizeof(D3DDEVICEDESC);
#endif
	IDirect3DDevice3_GetCaps(pDevice, &halDesc, &helDesc);

	pDesc = &halDesc;
	if(g_CV_RefRast || g_CV_MMXRast || g_CV_RGBRast)
		pDesc = &helDesc;

	ddsCaps.dwCaps = DDSCAPS_TEXTURE;
	IDirectDraw4_GetAvailableVidMem(g_pDirectDraw, &ddsCaps, &texTotal, &texFree);
	ddsCaps.dwCaps = DDSCAPS_VIDEOMEMORY;
	IDirectDraw4_GetAvailableVidMem(g_pDirectDraw, &ddsCaps, &vidTotal, &vidFree);

	pCaps->m_bDrawPrim = !!(pDesc->dwDevCaps & D3DDEVCAPS_DRAWPRIMTLVERTEX);
	pCaps->m_bVidMemTextures = !!(pDesc->dwDevCaps & D3DDEVCAPS_TEXTUREVIDEOMEMORY);
	pCaps->m_bSysMemTextures = !!(pDesc->dwDevCaps & D3DDEVCAPS_TEXTURESYSTEMMEMORY);
	pCaps->m_bAGPTextures = !!(pDesc->dwDevCaps & D3DDEVCAPS_TEXTURENONLOCALVIDMEM);

	switch(pDesc->dwDeviceZBufferBitDepth)
	{
		case DDBD_8:	pCaps->m_nZBufferBits = 8; break;
		case DDBD_16:	pCaps->m_nZBufferBits = 16; break;
		case DDBD_24:	pCaps->m_nZBufferBits = 24; break;
		case DDBD_32:	pCaps->m_nZBufferBits = 32; break;
		default:		pCaps->m_nZBufferBits = -1; break;
	}

	switch(pDesc->dwDeviceRenderBitDepth)
	{
		case DDBD_8:	pCaps->m_nDeviceBits = 8; break;
		case DDBD_16:	pCaps->m_nDeviceBits = 16; break;
		case DDBD_24:	pCaps->m_nDeviceBits = 24; break;
		case DDBD_32:	pCaps->m_nDeviceBits = 32; break;
		default:		pCaps->m_nDeviceBits = -1; break;
	}

	pTriCaps = &pDesc->dpcTriCaps;
	pCaps->m_bDither = !!(pTriCaps->dwRasterCaps & D3DPRASTERCAPS_DITHER);
	pCaps->m_bSrcBlendSrcColor = !!(pTriCaps->dwSrcBlendCaps & D3DPBLENDCAPS_SRCCOLOR);
	pCaps->m_bDestBlendSrcAlpha = !!(pTriCaps->dwDestBlendCaps & D3DPBLENDCAPS_SRCALPHA);
	pCaps->m_bTBlendAdd = !!(pTriCaps->dwTextureBlendCaps & D3DPTBLENDCAPS_ADD);
	pCaps->m_bTBlendModulate = !!(pTriCaps->dwTextureBlendCaps & D3DPTBLENDCAPS_MODULATE);
	pCaps->m_dwTextureMem = texTotal;
	pCaps->m_dwVideoMem = vidTotal;
	pCaps->m_Desc = *pDesc;
#ifdef BLOOD2
	memcpy(&pCaps->m_TriCaps, pTriCaps, sizeof(pCaps->m_TriCaps));
#else
	pCaps->m_TriCaps = *pTriCaps;
#endif

	g_bZBufferEnable = TRUE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_EnumAttachedCallback   [0x10013f30]
//
//	PURPOSE:	Gets the back buffer of the flipping chain.
// ----------------------------------------------------------------------- //

HRESULT WINAPI d3d_EnumAttachedCallback(LPDIRECTDRAWSURFACE4 pSurface, LPDDSURFACEDESC2 pDesc, LPVOID pUser)
{
	g_pBackBuffer = pSurface;
	return(DDENUMRET_CANCEL);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetDefaultStates   [0x10013f40]
// ----------------------------------------------------------------------- //

void d3d_SetDefaultStates()
{
	IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 0, D3DTSS_TEXCOORDINDEX, 0);
	IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 1, D3DTSS_TEXCOORDINDEX, 1);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_FOGTABLEMODE, D3DFOG_LINEAR);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_FOGENABLE, FALSE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_ANTIALIAS, FALSE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_COLORKEYENABLE, FALSE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_ZENABLE, g_bZBufferEnable);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_ZWRITEENABLE, TRUE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_ZFUNC, D3DCMP_LESSEQUAL);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_SPECULARENABLE, FALSE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_SUBPIXEL, TRUE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_SHADEMODE, D3DSHADE_GOURAUD);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_TEXTUREPERSPECTIVE, TRUE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_DITHERENABLE, TRUE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_TEXTUREADDRESSU, D3DTADDRESS_WRAP);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_TEXTUREADDRESSV, D3DTADDRESS_WRAP);
	d3d_SetTextureModulate();
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_WRAPU, FALSE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_WRAPV, FALSE);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_FILLMODE, D3DFILL_SOLID);
	IDirect3DDevice3_SetRenderState(g_pD3DDevice, D3DRENDERSTATE_MIPMAPLODBIAS, *((DWORD*)&g_CV_MipmapBias));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_EnumZBufferCallback   [0x10014230]
//
//	PURPOSE:	Keeps the first z-buffer format that the device gives.
// ----------------------------------------------------------------------- //

HRESULT WINAPI d3d_EnumZBufferCallback(LPDDPIXELFORMAT pFormat, LPVOID pUser)
{
#ifdef LITHTECH_MODERN
	// M-7: the deepest z-buffer.
	d3dm_ZFormat(pFormat);
#else
	if(g_bFindZFormat)
	{
		memcpy(&g_ZFormat, pFormat, sizeof(DDPIXELFORMAT));
		g_bFindZFormat = FALSE;
	}
#endif

	return(D3DENUMRET_OK);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_IsForceMode   [0x100142a0]
//
//	PURPOSE:	TRUE if the console string pParam is pValue (no case).
// ----------------------------------------------------------------------- //

BOOL d3d_IsForceMode(char *pParam, char *pValue)
{
	HRENDERVAR hVar;

	hVar = g_pStruct->GetParameter(pParam);
	if(hVar)
	{
		if(_stricmp(g_pStruct->GetParameterValueString(hVar), pValue) == 0)
			return(TRUE);
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DetectCard   [0x100142f0]
//
//	PURPOSE:	Turns off what the card cannot do. The ForceMode console
//				variable can name the card.
// ----------------------------------------------------------------------- //

void d3d_DetectCard()
{
	DDDEVICEIDENTIFIER id;
	char bPermedia, bPowerVR;

	if(!g_pDirectDraw || !g_pStruct)
		return;

	g_bCanDoShadows = TRUE;
	g_bPowerVR = FALSE;
	memset(&id, 0, sizeof(id));

	if(IDirectDraw4_GetDeviceIdentifier(g_pDirectDraw, &id, 0) != DD_OK)
		return;

	bPermedia = FALSE;
	if(d3d_IsForceMode("ForceMode", "PowerVR"))
	{
		bPowerVR = TRUE;
	}
	else
	{
		bPowerVR = FALSE;
		if(d3d_IsForceMode("ForceMode", "Permedia2"))
			bPermedia = TRUE;
	}

	if(!bPowerVR && !bPermedia)
	{
		if(id.dwVendorId == 0x104C)
		{
			bPermedia = TRUE;
		}
		else if(id.dwVendorId == 0x1033)
		{
			if(id.dwDeviceId == 0x46 || id.dwDeviceId == 0x2A)
				bPowerVR = TRUE;
		}
	}

	if(bPowerVR)
	{
		g_pStruct->ConsolePrint("POWERVR DETECTED: disabling shadows and fullbrites");
		g_bPowerVR = TRUE;
		g_bCanDoShadows = FALSE;
	}
	else if(bPermedia)
	{
		g_pStruct->ConsolePrint("PERMEDIA 2 DETECTED: disabling lightmapping and shadows");
		g_bLightmapCapable = FALSE;
		g_bCanDoShadows = FALSE;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DeleteContext   [0x10014420] (RenderStruct 0x70)
// ----------------------------------------------------------------------- //

void d3d_DeleteContext(void *pContext)
{
	if(pContext)
	{
		d3d_FreeContextLightmaps(pContext);
		dfree(pContext);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TermD3D   [0x10014450]
//
//	PURPOSE:	Frees the textures and the Direct3D objects.
// ----------------------------------------------------------------------- //

void d3d_TermD3D()
{
	d3d_TermTextureData();

	if(g_pColorControl)
	{
		IDirectDrawColorControl_Release(g_pColorControl);
		g_pColorControl = NULL;
	}

	if(g_pD3DViewport)
	{
		IDirect3DViewport3_Release(g_pD3DViewport);
		g_pD3DViewport = NULL;
	}

	if(g_pBackgroundMaterial)
	{
		IDirect3DMaterial3_Release(g_pBackgroundMaterial);
		g_pBackgroundMaterial = NULL;
	}

	if(g_pD3DDevice)
	{
		IDirect3DDevice3_Release(g_pD3DDevice);
		g_pD3DDevice = NULL;
	}

	if(g_pZBuffer)
	{
		IDirectDrawSurface4_Release(g_pZBuffer);
		g_pZBuffer = NULL;
	}

	if(g_pD3D)
	{
		IDirect3D3_Release(g_pD3D);
		g_pD3D = NULL;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TermSubsystems   [0x10014510]
// ----------------------------------------------------------------------- //

void d3d_TermSubsystems()
{
	d3d_TermDraw();
	Unknown58();
	d3d_TermObjectModules();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_RenderCommand   [0x10014530] (RenderStruct 0x94)
// ----------------------------------------------------------------------- //

void d3d_RenderCommand(int argc, char **argv)
{
	if(argc > 0)
	{
		MyStrUpr(argv[0]);

		if(strcmp(argv[0], "LISTDEVICES") == 0)
		{
			d3d_ListDevices();
		}
		else if(strcmp(argv[0], "LISTTEXTUREFORMATS") == 0)
		{
			d3d_ListTextureFormats();
		}
		else if(strcmp(argv[0], "LISTDEVICECAPS") == 0)
		{
			d3d_ListDeviceCaps();
		}
		else if(strcmp(argv[0], "FREETEXTURES") == 0)
		{
			d3d_FreeTextures();
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetInfoFlags   [0x10014650] (RenderStruct 0xa0)
// ----------------------------------------------------------------------- //

DWORD d3d_GetInfoFlags()
{
	return(0);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_Start3D   [0x10014660] (RenderStruct 0x78)
// ----------------------------------------------------------------------- //

int d3d_Start3D()
{
	HRESULT hResult;

	if(g_bIn3D || !g_pD3DDevice)
		return(FALSE);

	hResult = IDirect3DDevice3_BeginScene(g_pD3DDevice);
	if(hResult == D3D_OK)
	{
		g_bIn3D = TRUE;
#ifdef LITHTECH_MODERN
		d3dm_SetFilters(FALSE);
#endif
		return(TRUE);
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_End3D   [0x100146a0] (RenderStruct 0x7c)
// ----------------------------------------------------------------------- //

int d3d_End3D()
{
	if(!g_bIn3D || !g_pD3DDevice)
		return(FALSE);

	g_bIn3D = FALSE;
	IDirect3DDevice3_EndScene(g_pD3DDevice);
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_IsIn3D   [0x100146e0] (RenderStruct 0x80)
//
// The engine gets a DBOOL (char): retail sign-extends the low byte.
// ----------------------------------------------------------------------- //

int d3d_IsIn3D()
{
	return((DBOOL)g_bIn3D);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitSubsystems   [0x100146f0]
// ----------------------------------------------------------------------- //

int d3d_InitSubsystems()
{
	d3d_InitDraw();
	Unknown58();
	d3d_InitObjectModules();
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_CreateContext   [0x10014710] (RenderStruct 0x6c)
// ----------------------------------------------------------------------- //

void* d3d_CreateContext(void *pParams)
{
	D3DRenderContext *pContext;

	pContext = (D3DRenderContext*)dalloc_z(sizeof(D3DRenderContext));
	if(!pContext)
		return(NULL);

	pContext->m_pWorld = ((D3DRenderContextInit*)pParams)->m_pWorld;
	pContext->m_wCurFrameCode = 0xFFFF;

	if(g_bLightmapCapable)
	{
		if(!d3d_CreateLightmapPages(pContext))
		{
			AddDebugMessage(0, "Warning: unable to create lightmap pages.  Lightmapping disabled.");
			g_bLightmapCapable = FALSE;
		}
	}

	return(pContext);
}

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitDevice   [0x10014780]
//	Blood II: identical (the forms under BLOOD2). The note is for Shogo.
//	NEAR: 3359 of 3328 bytes; retail does not keep pInit in ebp, and some COM argument stores are in a different order.
//
//	PURPOSE:	Makes the DirectDraw object, the surfaces, the z-buffer,
//				the Direct3D device, the viewport and the background
//				material on the device pDevice.
// ----------------------------------------------------------------------- //

#define INITDEVICE_ERROR(msg) \
	{\
		AddDebugMessage(1, msg);\
		d3d_TermDirectDraw();\
		return(FALSE);\
	}

BOOL d3d_InitDevice(D3DDeviceInfo *pDevice, RenderStructInit *pInit)
{
	GUID deviceGUID;
	LPDIRECTDRAW pDD;
	DDSURFACEDESC2 ddsd;
	DDBLTFX fx;
	D3DVIEWPORT2 vp;
	D3DMATERIAL mat;
	D3DMATERIALHANDLE hMat;
	DWORD nPasses, i;
	HRESULT hResult;

	ShowCursor(FALSE);

	if(g_CV_RefRast)
	{
		g_pStruct->ConsolePrint("USING DIRECT3D REFERENCE RASTERIZER (SLOOOOOOOW!)");
		deviceGUID = IID_IDirect3DRefDevice;
		g_SurfaceMemFlag = DDSCAPS_SYSTEMMEMORY;
	}
	else if(g_CV_RGBRast)
	{
		deviceGUID = IID_IDirect3DRGBDevice;
		g_SurfaceMemFlag = DDSCAPS_SYSTEMMEMORY;
	}
	else if(g_CV_MMXRast)
	{
		deviceGUID = IID_IDirect3DMMXDevice;
		g_SurfaceMemFlag = DDSCAPS_SYSTEMMEMORY;
	}
	else
	{
		deviceGUID = IID_IDirect3DHALDevice;
	}

	// DirectDraw.
	g_pDirectDraw = NULL;
	if(DirectDrawCreate(pDevice->m_pDriverGUID, &pDD, NULL) != DD_OK)
		INITDEVICE_ERROR("DirectDrawCreate failed.");

	hResult = IDirectDraw_QueryInterface(pDD, IID_IDirectDraw4, (void**)&g_pDirectDraw);
	IDirectDraw_Release(pDD);
	if(hResult != DD_OK)
		INITDEVICE_ERROR("Unable to get IDirectDraw4 interface.");

	if(IDirectDraw4_SetCooperativeLevel(g_pDirectDraw, pInit->m_hWnd,
		g_bWindowed ? DDSCL_NORMAL : (DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN)) != DD_OK)
		INITDEVICE_ERROR("SetCooperativeLevel failed.");

	if(!g_bWindowed)
	{
		if(IDirectDraw4_SetDisplayMode(g_pDirectDraw, pInit->m_Mode.m_Width, pInit->m_Mode.m_Height,
			g_ScreenBitDepth, 0, 0) != DD_OK)
			INITDEVICE_ERROR("SetDisplayMode failed.");
	}

	if(IDirectDraw4_QueryInterface(g_pDirectDraw, IID_IDirect3D3, (void**)&g_pD3D) != DD_OK)
		INITDEVICE_ERROR("QueryInterface(IID_IDirect3D3) failed.. are you running NT 4.0?");

	// The surfaces.
#ifdef BLOOD2
	if(g_bWindowed || g_bNoLightmaps)
	{
		// A window: the primary surface and a render surface.
		memset(&ddsd, 0, sizeof(ddsd));
		ddsd.dwSize = sizeof(ddsd);
		ddsd.dwFlags = DDSD_CAPS;
		ddsd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
		if(IDirectDraw4_CreateSurface(g_pDirectDraw, &ddsd, &g_pWindowPrimary, NULL) != DD_OK)
			INITDEVICE_ERROR("Unable to create a primary surface.");

		memset(&ddsd, 0, sizeof(ddsd));
		ddsd.dwSize = sizeof(ddsd);
		ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
		ddsd.ddsCaps.dwCaps = g_SurfaceMemFlag | DDSCAPS_3DDEVICE;
		ddsd.dwBackBufferCount = 0;
		ddsd.dwWidth = pInit->m_Mode.m_Width;
		ddsd.dwHeight = pInit->m_Mode.m_Height;
		if(IDirectDraw4_CreateSurface(g_pDirectDraw, &ddsd, &g_pFrontBuffer, NULL) != DD_OK)
			INITDEVICE_ERROR("Failed to make rendering surface.");

		g_pBackBuffer = g_pFrontBuffer;
	}
	else
#else
	if(!g_bWindowed && !g_bNoLightmaps)
#endif
	{
		// A flipping chain.
		memset(&ddsd, 0, sizeof(ddsd));
		ddsd.dwSize = sizeof(ddsd);
		ddsd.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
		ddsd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE;
		ddsd.dwBackBufferCount = g_CV_TripleBuffer ? 2 : 1;

		if(IDirectDraw4_CreateSurface(g_pDirectDraw, &ddsd, &g_pFrontBuffer, NULL) != DD_OK)
		{
			if(ddsd.dwBackBufferCount != 2)
				INITDEVICE_ERROR("Unable to create a primary surface.");

			AddDebugMessage(0, "Unable to use triple buffering.");
			ddsd.dwBackBufferCount = 1;
			if(IDirectDraw4_CreateSurface(g_pDirectDraw, &ddsd, &g_pFrontBuffer, NULL) != DD_OK)
				INITDEVICE_ERROR("Unable to create a primary surface.");
		}

		g_pBackBuffer = NULL;
		IDirectDrawSurface4_EnumAttachedSurfaces(g_pFrontBuffer, NULL, d3d_EnumAttachedCallback);
		if(!g_pBackBuffer)
			INITDEVICE_ERROR("Couldn't get pointer to offscreen surface.");
#ifndef BLOOD2
	}
	else
	{
		// A window: the primary surface and a render surface.
		memset(&ddsd, 0, sizeof(ddsd));
		ddsd.dwSize = sizeof(ddsd);
		ddsd.dwFlags = DDSD_CAPS;
		ddsd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
		if(IDirectDraw4_CreateSurface(g_pDirectDraw, &ddsd, &g_pWindowPrimary, NULL) != DD_OK)
			INITDEVICE_ERROR("Unable to create a primary surface.");

		memset(&ddsd, 0, sizeof(ddsd));
		ddsd.dwSize = sizeof(ddsd);
		ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
		ddsd.ddsCaps.dwCaps = g_SurfaceMemFlag | DDSCAPS_3DDEVICE;
		ddsd.dwBackBufferCount = 0;
		ddsd.dwWidth = pInit->m_Mode.m_Width;
		ddsd.dwHeight = pInit->m_Mode.m_Height;
		if(IDirectDraw4_CreateSurface(g_pDirectDraw, &ddsd, &g_pFrontBuffer, NULL) != DD_OK)
			INITDEVICE_ERROR("Failed to make rendering surface.");

		g_pBackBuffer = g_pFrontBuffer;
#endif
	}

	if(FAILED(IDirectDrawSurface4_QueryInterface(g_pFrontBuffer, IID_IDirectDrawColorControl, (void**)&g_pColorControl)))
		g_pColorControl = NULL;

	// Clear the buffers.
	memset(&fx, 0, sizeof(fx));
	fx.dwSize = sizeof(fx);
	for(i=0; i < 4; i++)
	{
		IDirectDrawSurface4_Blt(g_pBackBuffer, NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
		IDirectDrawSurface4_Flip(g_pFrontBuffer, NULL, DDFLIP_WAIT);
	}

	// The z-buffer.
	g_bFindZFormat = TRUE;
	if(IDirect3D3_EnumZBufferFormats(g_pD3D, deviceGUID, d3d_EnumZBufferCallback, NULL) != D3D_OK || g_bFindZFormat)
		INITDEVICE_ERROR("Unable to find an acceptable z-buffer format.");

	memset(&ddsd, 0, sizeof(ddsd));
	ddsd.dwSize = sizeof(ddsd);
	ddsd.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
	ddsd.dwWidth = pInit->m_Mode.m_Width;
	ddsd.dwHeight = pInit->m_Mode.m_Height;
	ddsd.ddsCaps.dwCaps = g_SurfaceMemFlag | DDSCAPS_ZBUFFER;
	// memcpy, not a struct copy: retail copies through a pointer register.
	memcpy(&ddsd.ddpfPixelFormat, &g_ZFormat, sizeof(ddsd.ddpfPixelFormat));
	if(IDirectDraw4_CreateSurface(g_pDirectDraw, &ddsd, &g_pZBuffer, NULL) != DD_OK)
		INITDEVICE_ERROR("Failed to make z-buffer.");

	IDirectDrawSurface4_AddAttachedSurface(g_pBackBuffer, g_pZBuffer);

	// The device.
	if(IDirect3D3_CreateDevice(g_pD3D, deviceGUID, g_pBackBuffer, &g_pD3DDevice, NULL) != D3D_OK)
		INITDEVICE_ERROR("Failed to create device.");

	if(IDirect3D3_CreateViewport(g_pD3D, &g_pD3DViewport, NULL) != D3D_OK)
		INITDEVICE_ERROR("Unable to create Direct3D viewport.");

	if(IDirect3DDevice3_AddViewport(g_pD3DDevice, g_pD3DViewport) != D3D_OK)
		INITDEVICE_ERROR("IDirect3DDevice2::AddViewport failed.");

	memset(&vp, 0, sizeof(vp));
	vp.dwSize = sizeof(vp);
	vp.dwX = 0;
	vp.dwY = 0;
	vp.dwWidth = pInit->m_Mode.m_Width;
	vp.dwHeight = pInit->m_Mode.m_Height;
	vp.dvClipX = -1.0f;
	vp.dvClipY = 1.0f;
	vp.dvClipWidth = 2.0f;
	vp.dvClipHeight = 2.0f;
	vp.dvMinZ = 0.0f;
	vp.dvMaxZ = 1.0f;
	IDirect3DViewport3_SetViewport2(g_pD3DViewport, &vp);

	if(IDirect3DDevice3_SetCurrentViewport(g_pD3DDevice, g_pD3DViewport) != D3D_OK)
		INITDEVICE_ERROR("IDirect3DDevice2::SetCurrentViewport failed.");

	// The background material.
	if(IDirect3D3_CreateMaterial(g_pD3D, &g_pBackgroundMaterial, NULL) != D3D_OK)
		INITDEVICE_ERROR("IDirect3D2::CreateMaterial failed.");

	memset(&mat, 0, sizeof(mat));
	mat.dwSize = sizeof(mat);
#ifdef BLOOD2
	mat.diffuse.r = mat.diffuse.g = mat.diffuse.b = 0.0f;
	mat.ambient.r = mat.ambient.g = mat.ambient.b = 0.0f;
#else
	mat.diffuse.r = 0.0f;
	mat.diffuse.g = 0.0f;
	mat.diffuse.b = 0.0f;
	mat.ambient.r = 0.0f;
	mat.ambient.g = 0.0f;
	mat.ambient.b = 0.0f;
#endif
	IDirect3DMaterial3_SetMaterial(g_pBackgroundMaterial, &mat);

	if(IDirect3DMaterial3_GetHandle(g_pBackgroundMaterial, g_pD3DDevice, &hMat) != D3D_OK)
		INITDEVICE_ERROR("IDirect3DMaterial::GetHandle failed.");

	IDirect3DViewport3_SetBackground(g_pD3DViewport, hMat);

	// What the device can do.
	d3d_GetDeviceCaps(g_pD3DDevice, &g_D3DCaps);
	d3d_SetDefaultStates();

	g_bModelFullbrites = !(g_D3DCaps.m_TriCaps.dwRasterCaps & D3DPRASTERCAPS_ZBUFFERLESSHSR);

	if(g_bModelFullbrites && (g_D3DCaps.m_TriCaps.dwSrcBlendCaps & D3DPBLENDCAPS_SRCALPHA))
		g_bGouraudFullbrites = TRUE;
	else
		g_bGouraudFullbrites = FALSE;

	if((g_D3DCaps.m_TriCaps.dwSrcBlendCaps & D3DPBLENDCAPS_ZERO) && (g_D3DCaps.m_TriCaps.dwDestBlendCaps & D3DPBLENDCAPS_SRCCOLOR))
		g_bLightmapCapable = TRUE;
	else
		g_bLightmapCapable = FALSE;

	if((g_D3DCaps.m_TriCaps.dwSrcBlendCaps & D3DPBLENDCAPS_ONE) && (g_D3DCaps.m_TriCaps.dwDestBlendCaps & D3DPBLENDCAPS_ONE))
		g_bLightAddPoly = TRUE;
	else
		g_bLightAddPoly = FALSE;

	// One or two passes for the lightmaps.
#ifdef BLOOD2
	g_CurTextureStage = g_b1PassLightmaps = 0;
#endif
	g_bForce1Pass = g_CV_Force1Pass;
#ifdef BLOOD2
	if(g_bForce1Pass)
#else
	g_CurTextureStage = g_b1PassLightmaps = 0;
	if(!g_bForce1Pass)
	{
		AddDebugMessage(0, "Using 2 pass lightmapping.");
	}
	else
#endif
	{
		d3d_SetLightmapTextureStages();

#ifdef BLOOD2
		if(IDirect3DDevice3_ValidateDevice(g_pD3DDevice, &nPasses) == D3D_OK &&
			g_D3DCaps.m_Desc.wMaxSimultaneousTextures > 1)
		{
			IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 1, D3DTSS_MINFILTER, D3DTFN_LINEAR);
			IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 1, D3DTSS_MAGFILTER, D3DTFG_LINEAR);
			IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 1, D3DTSS_MIPFILTER, D3DTFP_POINT);
			g_b1PassLightmaps = 1;
			AddDebugMessage(0, "Using 1 pass lightmapping!");
		}
		else
#else
		if(IDirect3DDevice3_ValidateDevice(g_pD3DDevice, &nPasses) != D3D_OK ||
			g_D3DCaps.m_Desc.wMaxSimultaneousTextures <= 1)
#endif
		{
			g_bForce1Pass = FALSE;
			AddDebugMessage(0, "Force1Pass doesn't work on this card.  Using 2 pass lightmapping.");
		}
#ifdef BLOOD2
	}
	else
	{
		AddDebugMessage(0, "Using 2 pass lightmapping.");
#else
		else
		{
			IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 1, D3DTSS_MAGFILTER, D3DTFG_LINEAR);
			IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 1, D3DTSS_MINFILTER, D3DTFN_LINEAR);
			IDirect3DDevice3_SetTextureStageState(g_pD3DDevice, 1, D3DTSS_MIPFILTER, D3DTFP_POINT);
			g_b1PassLightmaps = 1;
			AddDebugMessage(0, "Using 1 pass lightmapping!");
		}
#endif
	}

	d3d_DetectCard();

	if(!d3d_SelectTextureFormats())
	{
		d3d_TermDirectDraw();
		return(FALSE);
	}

	return(TRUE);
}
