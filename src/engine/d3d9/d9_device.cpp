// d9_device.cpp -- the Direct3D 9 device of d3d9.ren (d9.h).
//
// docs/MODERN.md, M-21. The only file of d3d9.ren that includes the
// Direct3D 9 headers. ddemu.cpp (the DirectDraw 6 and Direct3D 6 objects
// that the drawing code of d3d.ren uses) calls these functions.
//
// The device:
//
//   - A windowed Direct3D 9 device on the engine's window, always. For
//     full screen, ddemu.cpp changes the display mode and the window
//     covers the display (as nolfsrc's d3d9.ren). The present goes
//     through the swap chain of Direct3D 9: the Steam overlay and other
//     overlays find it there (under Proton: DXVK on Vulkan).
//   - The screen is a render target of its own, of the mode's size
//     (multisampled with "Antialiasing"), with its own depth buffer. The
//     back buffer of the swap chain has the size of the window's client
//     area. d9_Present scales the screen to it with its shape kept.
//   - Direct3D 6 drew pre-transformed vertices (D3DTLVERTEX); Direct3D 9
//     draws them the same way (D3DFVF_XYZRHW), with the same pixel centres.
//     The linear table fog is a texture stage (the fog stage, below).
//
// Engine-generic: shared with blood2src.

#ifdef LITHTECH_D3D9

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// icl 2.4 does not know __declspec(uuid) and __declspec(novtable), which
// the DirectX 9 headers use.
#undef DECLSPEC_UUID
#define DECLSPEC_UUID(x)
#undef DECLSPEC_NOVTABLE
#define DECLSPEC_NOVTABLE
#include <d3d9.h>
#include "d9.h"


// ----------------------------------------------------------------------- //
// Globals.
// ----------------------------------------------------------------------- //

typedef IDirect3D9* (WINAPI *Direct3DCreate9Fn)(UINT version);

static HMODULE					g_hD3D9 = NULL;
static IDirect3D9				*g_pD3D9 = NULL;
static IDirect3DDevice9			*g_pDev = NULL;
static D3DPRESENT_PARAMETERS	g_PP;
static D9Settings				g_Settings;
static D3DMULTISAMPLE_TYPE		g_MS = D3DMULTISAMPLE_NONE;
static IDirect3DSurface9		*g_pScreen = NULL;		// the screen: render target of the mode's size
static IDirect3DSurface9		*g_pDepth = NULL;		// its depth buffer
static IDirect3DSurface9		*g_pResolve = NULL;		// the resolved screen (antialiasing only)
static IDirect3DSurface9		*g_pReadRT = NULL;		// a rectangle of the screen to read
static IDirect3DSurface9		*g_pReadback = NULL;	// its system memory copy
static DWORD					g_ReadWidth = 0, g_ReadHeight = 0;
static IDirect3DTexture9		*g_pGammaTex = NULL;	// the screen as a texture (the gamma pass, M-26)
static IDirect3DPixelShader9	*g_pGammaShader = NULL;
static BOOL						g_bGammaFailed = FALSE;	// the device cannot do the gamma pass
static float					g_GammaExponent = 1.0f;	// d9_SetGamma
static BOOL						g_bInScene = FALSE;
static D9Caps					g_Caps;
static char						g_Desc[600];

// The state that the drawing code asked for, and the state that the
// device has. g_bDirty: the device's state was changed by d9_Blit or the
// present, so the asked-for state goes to the device again at the next
// draw.
static DWORD	g_AppRS[D9RS_COUNT];
static BYTE		g_bAppRS[D9RS_COUNT];
static DWORD	g_DevRS[D9RS_COUNT];
static BYTE		g_bDevRS[D9RS_COUNT];
static DWORD	g_AppTSS[D9_STAGES][D9TSS_COUNT];
static BYTE		g_bAppTSS[D9_STAGES][D9TSS_COUNT];
static DWORD	g_DevTSS[D9_STAGES][D9TSS_COUNT];
static BYTE		g_bDevTSS[D9_STAGES][D9TSS_COUNT];
static DWORD	g_AppSamp[D9_STAGES][D9SAMP_COUNT];
static BYTE		g_bAppSamp[D9_STAGES][D9SAMP_COUNT];
static DWORD	g_DevSamp[D9_STAGES][D9SAMP_COUNT];
static BYTE		g_bDevSamp[D9_STAGES][D9SAMP_COUNT];
static D9Tex	*g_pAppTex[D9_STAGES];
static IDirect3DBaseTexture9	*g_pDevTex[D9_STAGES];
static DWORD	g_DevFVF = 0;
static D9Tex	*g_pTextures = NULL;
static IDirect3DTexture9	*g_pFogTex = NULL;		// the fog stage's texture (2x1)
static DWORD	g_FogTexColor = 0;			// its color (RGB)
static DWORD	g_FogCoord = D9_FOGCOORD_NONE;	// d9_SetFogCoord
static int		g_FogStage = -1;			// the stage with the fog on the device (-1: none)
static DWORD	g_Generation = 1;
static BOOL		g_bResetPending = FALSE;	// d9_SetVSync		// changes when the screen loses its picture
static BOOL		g_bDirty = FALSE;

struct D9Tex
{
	D9Tex				*m_pNext;	// all the textures (g_pTextures)
	D9Tex				*m_pPrev;
	IDirect3DTexture9	*m_pTex;	// NULL after d9_Destroy
	DWORD				m_Width;
	DWORD				m_Height;
	DWORD				m_nLevels;
	DWORD				m_Format;
};

static const D3DFORMAT g_D3DFormats[D9F_COUNT] =
{
	D3DFMT_UNKNOWN, D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_A1R5G5B5,
	D3DFMT_A4R4G4B4, D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8
};


// ----------------------------------------------------------------------- //
// The device's state, set only when it changes.
// ----------------------------------------------------------------------- //

static void d9_ForgetDeviceState()
{
	memset(g_bDevRS, 0, sizeof(g_bDevRS));
	memset(g_bDevTSS, 0, sizeof(g_bDevTSS));
	memset(g_bDevSamp, 0, sizeof(g_bDevSamp));
	memset(g_pDevTex, 0, sizeof(g_pDevTex));
	g_DevFVF = 0;
	g_FogStage = -1;
	g_bDirty = TRUE;
}

static void dev_RS(DWORD state, DWORD value)
{
	if(state >= D9RS_COUNT || !g_pDev)
		return;

	if(g_bDevRS[state] && g_DevRS[state] == value)
		return;

	g_pDev->SetRenderState((D3DRENDERSTATETYPE)state, value);
	g_DevRS[state] = value;
	g_bDevRS[state] = 1;
}

static void dev_TSS(DWORD stage, DWORD state, DWORD value)
{
	if(stage >= D9_STAGES || state >= D9TSS_COUNT || !g_pDev)
		return;

	if(g_bDevTSS[stage][state] && g_DevTSS[stage][state] == value)
		return;

	g_pDev->SetTextureStageState(stage, (D3DTEXTURESTAGESTATETYPE)state, value);
	g_DevTSS[stage][state] = value;
	g_bDevTSS[stage][state] = 1;
}

static void dev_Samp(DWORD stage, DWORD state, DWORD value)
{
	if(stage >= D9_STAGES || state >= D9SAMP_COUNT || !g_pDev)
		return;

	if(g_bDevSamp[stage][state] && g_DevSamp[stage][state] == value)
		return;

	g_pDev->SetSamplerState(stage, (D3DSAMPLERSTATETYPE)state, value);
	g_DevSamp[stage][state] = value;
	g_bDevSamp[stage][state] = 1;
}

static void dev_Tex(DWORD stage, IDirect3DBaseTexture9 *pTex)
{
	if(stage >= D9_STAGES || !g_pDev)
		return;

	if(g_pDevTex[stage] == pTex)
		return;

	g_pDev->SetTexture(stage, pTex);
	g_pDevTex[stage] = pTex;
}

static void dev_FVF(DWORD fvf)
{
	if(g_DevFVF == fvf)
		return;

	g_pDev->SetFVF(fvf);
	g_DevFVF = fvf;
}

// The asked-for state to the device again.
static void d9_ApplyAppState()
{
	DWORD i, j;

	if(!g_bDirty)
		return;

	for(i=0; i < D9RS_COUNT; i++)
	{
		if(g_bAppRS[i])
			dev_RS(i, g_AppRS[i]);
	}

	for(i=0; i < D9_STAGES; i++)
	{
		for(j=0; j < D9TSS_COUNT; j++)
		{
			if(g_bAppTSS[i][j])
				dev_TSS(i, j, g_AppTSS[i][j]);
		}

		for(j=0; j < D9SAMP_COUNT; j++)
		{
			if(g_bAppSamp[i][j])
				dev_Samp(i, j, g_AppSamp[i][j]);
		}

		dev_Tex(i, g_pAppTex[i] ? g_pAppTex[i]->m_pTex : NULL);
	}

	g_bDirty = FALSE;
}


// ----------------------------------------------------------------------- //
// The fog stage: linear fog of each pixel, in w (the distance from the
// eye along the view, 1 / rhw).
//
// Direct3D 6 table fog on pre-transformed vertices (d3d.ren: start and end
// are distances from the eye, the device has its projection matrix) is
// fog in w for each pixel. Direct3D 9 does not do that the same on each
// implementation: Wine's wined3d uses the z of the vertices (0 .. 1) for
// table fog on pre-transformed vertices. With start and end in world
// units, the fog is then almost the same on all pixels (none for a start
// above 1). Vertex fog (the specular alpha of each vertex) is a byte
// from 0 to 1: the fog factor of a vertex out of the fog range is
// clamped before the interpolation. On a polygon with such a vertex, the
// pixels between get the wrong fog: too much fog with a vertex in front
// of the fog start, too little fog with a vertex behind the fog end.
//
// Thus the fog is a texture stage after the stages of the drawing code:
// ddemu.cpp gives each vertex a texture coordinate set with the fog
// amount a = (w - start) / (end - start), without a clamp. This is
// linear in w, and the interpolation with perspective correction gives
// the correct a on each pixel. The fog texture has two texels: the fog
// color with alpha 0 and with alpha 255. With u = 0.25 + 0.5 * a, linear
// filtering and the clamp address mode, its alpha is a, clamped to 0 .. 1,
// on each pixel. The stage blends the fog color over the current color
// with that alpha (D3DTOP_BLENDTEXTUREALPHA), and keeps the current
// alpha: the same as the fog of Direct3D (before the alpha blend; d3d.ren
// does not use the specular color, SPECULARENABLE is FALSE).
//
// The stage is the first stage that the drawing code does not use
// (COLOROP D3DTOP_DISABLE; d3d.ren uses stages 0 and 1). The stage after
// it gets D3DTOP_DISABLE. When the device has no free stage, the draw
// uses the vertex fog (ddemu.cpp also puts it in the specular alpha).
// ----------------------------------------------------------------------- //

static BOOL d9_FogTexColor(DWORD color)
{
	D3DLOCKED_RECT lr;
	DWORD *pTexels;

	color &= 0xFFFFFF;
	if(!g_pFogTex)
	{
		if(FAILED(g_pDev->CreateTexture(2, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_pFogTex, NULL)))
		{
			g_pFogTex = NULL;
			return(FALSE);
		}
	}
	else if(g_FogTexColor == color)
	{
		return(TRUE);
	}

	if(FAILED(g_pFogTex->LockRect(0, &lr, NULL, 0)))
		return(FALSE);

	pTexels = (DWORD*)lr.pBits;
	pTexels[0] = color;
	pTexels[1] = 0xFF000000 | color;
	g_pFogTex->UnlockRect(0);
	g_FogTexColor = color;
	return(TRUE);
}

// The device's stage gets the asked-for state again.
static void d9_RestoreStage(DWORD stage)
{
	DWORD j;

	if(stage >= D9_STAGES)
		return;

	for(j=0; j < D9TSS_COUNT; j++)
	{
		if(g_bAppTSS[stage][j])
			dev_TSS(stage, j, g_AppTSS[stage][j]);
	}

	for(j=0; j < D9SAMP_COUNT; j++)
	{
		if(g_bAppSamp[stage][j])
			dev_Samp(stage, j, g_AppSamp[stage][j]);
	}

	dev_Tex(stage, g_pAppTex[stage] ? g_pAppTex[stage]->m_pTex : NULL);
}

// The device without the fog stage.
static void d9_FogStageOff()
{
	if(g_FogStage < 0)
		return;

	d9_RestoreStage((DWORD)g_FogStage);
	d9_RestoreStage((DWORD)g_FogStage + 1);
	if(g_bAppRS[D9RS_FOGENABLE])
		dev_RS(D9RS_FOGENABLE, g_AppRS[D9RS_FOGENABLE]);
	g_FogStage = -1;
}

// Before a draw: the fog stage, if the draw has a fog coordinate.
static void d9_FogStage()
{
	DWORD stage, maxStages;

	if(g_FogCoord == D9_FOGCOORD_NONE)
	{
		d9_FogStageOff();
		return;
	}

	maxStages = g_Caps.m_MaxStages;
	if(maxStages > D9_STAGES)
		maxStages = D9_STAGES;

	for(stage=0; stage < maxStages; stage++)
	{
		if(g_AppTSS[stage][D9TSS_COLOROP] == D3DTOP_DISABLE)
			break;
	}

	// No free stage: the vertex fog.
	if(stage >= maxStages || !d9_FogTexColor(g_AppRS[D9RS_FOGCOLOR]))
	{
		d9_FogStageOff();
		return;
	}

	if(g_FogStage >= 0 && (DWORD)g_FogStage != stage)
		d9_FogStageOff();

	dev_RS(D9RS_FOGENABLE, FALSE);
	dev_TSS(stage, D9TSS_COLOROP, D3DTOP_BLENDTEXTUREALPHA);
	dev_TSS(stage, D9TSS_COLORARG1, D3DTA_TEXTURE);
	dev_TSS(stage, D9TSS_COLORARG2, D3DTA_CURRENT);
	dev_TSS(stage, D9TSS_ALPHAOP, D3DTOP_SELECTARG1);
	dev_TSS(stage, D9TSS_ALPHAARG1, D3DTA_CURRENT);
	dev_TSS(stage, D9TSS_TEXCOORDINDEX, g_FogCoord);
	dev_Samp(stage, D9SAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	dev_Samp(stage, D9SAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	dev_Samp(stage, D9SAMP_MAGFILTER, D3DTEXF_LINEAR);
	dev_Samp(stage, D9SAMP_MINFILTER, D3DTEXF_LINEAR);
	dev_Samp(stage, D9SAMP_MIPFILTER, D3DTEXF_NONE);
	dev_Tex(stage, g_pFogTex);
	if(stage + 1 < D9_STAGES)
	{
		dev_TSS(stage + 1, D9TSS_COLOROP, D3DTOP_DISABLE);
		dev_TSS(stage + 1, D9TSS_ALPHAOP, D3DTOP_DISABLE);
	}

	g_FogStage = (int)stage;
}

void d9_SetFogCoord(DWORD index)
{
	g_FogCoord = index;
}

static void d9_BeginScene()
{
	if(!g_bInScene && g_pDev)
	{
		if(SUCCEEDED(g_pDev->BeginScene()))
			g_bInScene = TRUE;
	}
}

static void d9_EndScene()
{
	if(g_bInScene && g_pDev)
	{
		g_pDev->EndScene();
		g_bInScene = FALSE;
	}
}


// ----------------------------------------------------------------------- //
// The adapter.
// ----------------------------------------------------------------------- //

static BOOL d9_LoadD3D()
{
	Direct3DCreate9Fn fn;

	if(g_pD3D9)
		return(TRUE);

	if(!g_hD3D9)
		g_hD3D9 = LoadLibrary("d3d9.dll");

	if(!g_hD3D9)
		return(FALSE);

	fn = (Direct3DCreate9Fn)GetProcAddress(g_hD3D9, "Direct3DCreate9");
	if(!fn)
		return(FALSE);

	g_pD3D9 = fn(D3D_SDK_VERSION);
	return(g_pD3D9 != NULL);
}

static void d9_FillCaps(D9Caps *pCaps, D3DCAPS9 *pD3DCaps)
{
	D3DADAPTER_IDENTIFIER9 id;
	DWORD i;

	memset(pCaps, 0, sizeof(D9Caps));
	pCaps->m_MaxTextureWidth = 2048;
	pCaps->m_MaxTextureHeight = 2048;
	pCaps->m_MaxAnisotropy = 16;
	pCaps->m_MaxStages = 2;
	pCaps->m_TextureMemory = 256 * 1024 * 1024;

	if(pD3DCaps)
	{
		pCaps->m_MaxTextureWidth = pD3DCaps->MaxTextureWidth;
		pCaps->m_MaxTextureHeight = pD3DCaps->MaxTextureHeight;
		pCaps->m_MaxAnisotropy = (pD3DCaps->RasterCaps & D3DPRASTERCAPS_ANISOTROPY) ? pD3DCaps->MaxAnisotropy : 1;
		if(pCaps->m_MaxAnisotropy < 1)
			pCaps->m_MaxAnisotropy = 1;
		pCaps->m_MaxStages = pD3DCaps->MaxSimultaneousTextures;
	}

	for(i=1; i < D9F_COUNT; i++)
	{
		pCaps->m_bFormats[i] = SUCCEEDED(g_pD3D9->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL,
			D3DFMT_X8R8G8B8, 0, D3DRTYPE_TEXTURE, g_D3DFormats[i]));
	}

	memset(&id, 0, sizeof(id));
	if(SUCCEEDED(g_pD3D9->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &id)))
	{
		strncpy(pCaps->m_Driver, id.Driver, sizeof(pCaps->m_Driver)-1);
		strncpy(pCaps->m_Description, id.Description, sizeof(pCaps->m_Description)-1);
		pCaps->m_VendorId = id.VendorId;
		pCaps->m_DeviceId = id.DeviceId;
		pCaps->m_SubSysId = id.SubSysId;
		pCaps->m_Revision = id.Revision;
		pCaps->m_DriverVersion = id.DriverVersion;
	}
	else
	{
		strcpy(pCaps->m_Driver, "d3d9.dll");
		strcpy(pCaps->m_Description, "Direct3D 9");
	}
}

BOOL d9_GetAdapterCaps(D9Caps *pCaps)
{
	D3DCAPS9 caps;

	if(g_pDev)
	{
		*pCaps = g_Caps;
		return(TRUE);
	}

	if(!d9_LoadD3D())
		return(FALSE);

	if(SUCCEEDED(g_pD3D9->GetDeviceCaps(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &caps)))
		d9_FillCaps(pCaps, &caps);
	else
		d9_FillCaps(pCaps, NULL);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
// The device.
// ----------------------------------------------------------------------- //

static void d9_ReleaseTargets()
{
	if(g_pDev)
	{
		IDirect3DSurface9 *pBack = NULL;

		// The back buffer bound again first, so that the device keeps no
		// reference to the surfaces that are released here.
		if(SUCCEEDED(g_pDev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBack)))
		{
			g_pDev->SetRenderTarget(0, pBack);
			pBack->Release();
		}

		g_pDev->SetDepthStencilSurface(NULL);
	}

	if(g_pScreen) { g_pScreen->Release(); g_pScreen = NULL; }
	if(g_pDepth) { g_pDepth->Release(); g_pDepth = NULL; }
	if(g_pResolve) { g_pResolve->Release(); g_pResolve = NULL; }
	if(g_pReadRT) { g_pReadRT->Release(); g_pReadRT = NULL; }
	if(g_pReadback) { g_pReadback->Release(); g_pReadback = NULL; }
	if(g_pGammaTex) { g_pGammaTex->Release(); g_pGammaTex = NULL; }
	g_ReadWidth = g_ReadHeight = 0;
}

static BOOL d9_MakeTargets()
{
	D3DVIEWPORT9 vp;

	if(FAILED(g_pDev->CreateRenderTarget(g_Settings.m_Width, g_Settings.m_Height, D3DFMT_X8R8G8B8,
		g_MS, 0, FALSE, &g_pScreen, NULL)))
	{
		return(FALSE);
	}

	if(FAILED(g_pDev->CreateDepthStencilSurface(g_Settings.m_Width, g_Settings.m_Height, D3DFMT_D24S8,
		g_MS, 0, FALSE, &g_pDepth, NULL)))
	{
		return(FALSE);
	}

	if(g_MS != D3DMULTISAMPLE_NONE)
	{
		if(FAILED(g_pDev->CreateRenderTarget(g_Settings.m_Width, g_Settings.m_Height, D3DFMT_X8R8G8B8,
			D3DMULTISAMPLE_NONE, 0, FALSE, &g_pResolve, NULL)))
		{
			return(FALSE);
		}
	}

	g_pDev->SetRenderTarget(0, g_pScreen);
	g_pDev->SetDepthStencilSurface(g_pDepth);

	vp.X = vp.Y = 0;
	vp.Width = g_Settings.m_Width;
	vp.Height = g_Settings.m_Height;
	vp.MinZ = 0.0f;
	vp.MaxZ = 1.0f;
	g_pDev->SetViewport(&vp);

	g_pDev->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0, 1.0f, 0);
	return(TRUE);
}

// The device's state as Direct3D 6 started it, and the states that only
// Direct3D 9 has.
static void d9_StartingState()
{
	DWORD i;

	d9_ForgetDeviceState();

	// The states that d9_Blit changes, with the value that the drawing
	// code had before it set them (Direct3D 6 with a z-buffer: z on).
	g_AppRS[D9RS_ZENABLE] = TRUE;			g_bAppRS[D9RS_ZENABLE] = 1;
	g_AppRS[D9RS_ZWRITEENABLE] = TRUE;		g_bAppRS[D9RS_ZWRITEENABLE] = 1;
	g_AppRS[D9RS_ALPHABLENDENABLE] = FALSE;	g_bAppRS[D9RS_ALPHABLENDENABLE] = 1;
	g_AppRS[D9RS_SRCBLEND] = D3DBLEND_ONE;	g_bAppRS[D9RS_SRCBLEND] = 1;
	g_AppRS[D9RS_DESTBLEND] = D3DBLEND_ZERO;	g_bAppRS[D9RS_DESTBLEND] = 1;
	g_AppRS[D9RS_ALPHATESTENABLE] = FALSE;	g_bAppRS[D9RS_ALPHATESTENABLE] = 1;
	g_AppRS[D9RS_ALPHAFUNC] = D3DCMP_ALWAYS;	g_bAppRS[D9RS_ALPHAFUNC] = 1;
	g_AppRS[D9RS_ALPHAREF] = 0;				g_bAppRS[D9RS_ALPHAREF] = 1;
	g_AppRS[D9RS_FOGENABLE] = FALSE;		g_bAppRS[D9RS_FOGENABLE] = 1;
	g_AppRS[D9RS_SPECULARENABLE] = FALSE;	g_bAppRS[D9RS_SPECULARENABLE] = 1;
	g_AppRS[D9RS_CULLMODE] = D3DCULL_CCW;	g_bAppRS[D9RS_CULLMODE] = 1;
	g_AppRS[D9RS_FILLMODE] = D3DFILL_SOLID;	g_bAppRS[D9RS_FILLMODE] = 1;
	g_AppRS[D9RS_STENCILENABLE] = FALSE;	g_bAppRS[D9RS_STENCILENABLE] = 1;
	g_AppRS[D9RS_LIGHTING] = FALSE;			g_bAppRS[D9RS_LIGHTING] = 1;
	g_AppRS[D9RS_FOGVERTEXMODE] = 0;		g_bAppRS[D9RS_FOGVERTEXMODE] = 1;
	g_AppRS[D9RS_CLIPPING] = TRUE;			g_bAppRS[D9RS_CLIPPING] = 1;
	g_AppRS[D9RS_WRAP0] = 0;				g_bAppRS[D9RS_WRAP0] = 1;
	g_AppRS[D9RS_COLORWRITEENABLE] = 0xF;	g_bAppRS[D9RS_COLORWRITEENABLE] = 1;
	g_AppRS[D9RS_SCISSORTESTENABLE] = FALSE;	g_bAppRS[D9RS_SCISSORTESTENABLE] = 1;
	g_AppRS[D9RS_MULTISAMPLEANTIALIAS] = TRUE;	g_bAppRS[D9RS_MULTISAMPLEANTIALIAS] = 1;

	for(i=0; i < D9_STAGES; i++)
	{
		g_AppTSS[i][D9TSS_COLOROP] = i ? D3DTOP_DISABLE : D3DTOP_MODULATE;
		g_AppTSS[i][D9TSS_COLORARG1] = D3DTA_TEXTURE;
		g_AppTSS[i][D9TSS_COLORARG2] = i ? D3DTA_CURRENT : D3DTA_DIFFUSE;
		g_AppTSS[i][D9TSS_ALPHAOP] = i ? D3DTOP_DISABLE : D3DTOP_SELECTARG1;
		g_AppTSS[i][D9TSS_ALPHAARG1] = D3DTA_TEXTURE;
		g_AppTSS[i][D9TSS_ALPHAARG2] = i ? D3DTA_CURRENT : D3DTA_DIFFUSE;
		g_AppTSS[i][D9TSS_TEXCOORDINDEX] = i;
		g_bAppTSS[i][D9TSS_COLOROP] = g_bAppTSS[i][D9TSS_COLORARG1] = g_bAppTSS[i][D9TSS_COLORARG2] = 1;
		g_bAppTSS[i][D9TSS_ALPHAOP] = g_bAppTSS[i][D9TSS_ALPHAARG1] = g_bAppTSS[i][D9TSS_ALPHAARG2] = 1;
		g_bAppTSS[i][D9TSS_TEXCOORDINDEX] = 1;

		g_AppSamp[i][D9SAMP_MAGFILTER] = D3DTEXF_POINT;
		g_AppSamp[i][D9SAMP_MINFILTER] = D3DTEXF_POINT;
		g_AppSamp[i][D9SAMP_MIPFILTER] = D3DTEXF_NONE;
		g_AppSamp[i][D9SAMP_ADDRESSU] = D3DTADDRESS_WRAP;
		g_AppSamp[i][D9SAMP_ADDRESSV] = D3DTADDRESS_WRAP;
		g_AppSamp[i][D9SAMP_MAXMIPLEVEL] = 0;
		g_bAppSamp[i][D9SAMP_MAGFILTER] = g_bAppSamp[i][D9SAMP_MINFILTER] = g_bAppSamp[i][D9SAMP_MIPFILTER] = 1;
		g_bAppSamp[i][D9SAMP_ADDRESSU] = g_bAppSamp[i][D9SAMP_ADDRESSV] = g_bAppSamp[i][D9SAMP_MAXMIPLEVEL] = 1;
	}

	d9_ApplyAppState();
}

static D3DMULTISAMPLE_TYPE d9_PickSamples(DWORD samples)
{
	DWORD n;

	if(samples > 16)
		samples = 16;

	for(n=samples; n >= 2; n--)
	{
		if(SUCCEEDED(g_pD3D9->CheckDeviceMultiSampleType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL,
			D3DFMT_X8R8G8B8, TRUE, (D3DMULTISAMPLE_TYPE)n, NULL)) &&
			SUCCEEDED(g_pD3D9->CheckDeviceMultiSampleType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL,
			D3DFMT_D24S8, TRUE, (D3DMULTISAMPLE_TYPE)n, NULL)))
		{
			return((D3DMULTISAMPLE_TYPE)n);
		}
	}

	return(D3DMULTISAMPLE_NONE);
}

static void d9_ClientSize(UINT *pWidth, UINT *pHeight)
{
	RECT rect;

	*pWidth = g_Settings.m_Width;
	*pHeight = g_Settings.m_Height;
	if(GetClientRect(g_Settings.m_hWnd, &rect) && rect.right > rect.left && rect.bottom > rect.top)
	{
		*pWidth = (DWORD)(rect.right - rect.left);
		*pHeight = (DWORD)(rect.bottom - rect.top);
	}
}

BOOL d9_Create(const D9Settings *pSettings)
{
	D3DCAPS9 caps;
	HRESULT hResult;
	DWORD i;

	d9_Destroy();

	if(!d9_LoadD3D())
		return(FALSE);

	g_Settings = *pSettings;

	memset(g_bAppRS, 0, sizeof(g_bAppRS));
	memset(g_bAppTSS, 0, sizeof(g_bAppTSS));
	memset(g_bAppSamp, 0, sizeof(g_bAppSamp));
	memset(g_pAppTex, 0, sizeof(g_pAppTex));

	memset(&g_PP, 0, sizeof(g_PP));
	d9_ClientSize(&g_PP.BackBufferWidth, &g_PP.BackBufferHeight);
	g_PP.BackBufferFormat = D3DFMT_X8R8G8B8;
	g_PP.BackBufferCount = 1;
	g_PP.SwapEffect = D3DSWAPEFFECT_DISCARD;
	g_PP.hDeviceWindow = g_Settings.m_hWnd;
	g_PP.Windowed = TRUE;
	g_PP.EnableAutoDepthStencil = FALSE;
	g_PP.PresentationInterval = g_Settings.m_VSync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;

	// No D3DCREATE_FPU_PRESERVE: Direct3D 9 sets the FPU to single
	// precision, as Direct3D 6 did for d3d.ren (it did not ask for
	// DDSCL_FPUPRESERVE). The engine expects that.
	hResult = g_pD3D9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, g_Settings.m_hWnd,
		D3DCREATE_HARDWARE_VERTEXPROCESSING, &g_PP, &g_pDev);
	if(FAILED(hResult))
	{
		hResult = g_pD3D9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, g_Settings.m_hWnd,
			D3DCREATE_SOFTWARE_VERTEXPROCESSING, &g_PP, &g_pDev);
	}

	if(FAILED(hResult))
	{
		g_pDev = NULL;
		return(FALSE);
	}

	g_pDev->GetDeviceCaps(&caps);
	d9_FillCaps(&g_Caps, &caps);

	g_MS = d9_PickSamples(g_Settings.m_Samples);
	if(!d9_MakeTargets())
	{
		// No multisampled target: no antialiasing.
		d9_ReleaseTargets();
		g_MS = D3DMULTISAMPLE_NONE;
		if(!d9_MakeTargets())
		{
			d9_Destroy();
			return(FALSE);
		}
	}

	sprintf(g_Desc, "%s (Direct3D 9, %s), %lux%lu, antialiasing %d, vsync %lu",
		g_Caps.m_Description, g_Caps.m_Driver, g_Settings.m_Width, g_Settings.m_Height,
		(int)(g_MS == D3DMULTISAMPLE_NONE ? 0 : (int)g_MS), g_Settings.m_VSync);

	for(i=0; i < D9_STAGES; i++)
		g_pDevTex[i] = NULL;

	d9_StartingState();
	g_Generation++;
	return(TRUE);
}

void d9_Destroy()
{
	D9Tex *pTex;

	d9_EndScene();
	d9_ReleaseTargets();

	if(g_pFogTex)
	{
		g_pFogTex->Release();
		g_pFogTex = NULL;
	}
	g_FogStage = -1;

	if(g_pGammaShader)
	{
		g_pGammaShader->Release();
		g_pGammaShader = NULL;
	}
	g_bGammaFailed = FALSE;

	// A texture that the drawing code still has stays as an empty
	// texture until it frees it.
	for(pTex=g_pTextures; pTex; pTex=pTex->m_pNext)
	{
		if(pTex->m_pTex)
		{
			pTex->m_pTex->Release();
			pTex->m_pTex = NULL;
		}
	}

	if(g_pDev)
	{
		g_pDev->Release();
		g_pDev = NULL;
	}

	memset(g_pAppTex, 0, sizeof(g_pAppTex));
	memset(g_pDevTex, 0, sizeof(g_pDevTex));
}

BOOL d9_IsReady()
{
	return(g_pDev != NULL);
}

void d9_GetCaps(D9Caps *pCaps)
{
	if(g_pDev)
		*pCaps = g_Caps;
	else
		d9_GetAdapterCaps(pCaps);
}

DWORD d9_GetSamples()
{
	return(g_MS == D3DMULTISAMPLE_NONE ? 0 : (DWORD)g_MS);
}

const char* d9_Describe()
{
	return(g_Desc);
}


// ----------------------------------------------------------------------- //
// Textures.
// ----------------------------------------------------------------------- //

D9Tex* d9_TexCreate(DWORD width, DWORD height, DWORD nLevels, DWORD format)
{
	D9Tex *pTex;

	if(!g_pDev || format == D9F_NONE || format >= D9F_COUNT || !width || !height)
		return(NULL);

	pTex = (D9Tex*)malloc(sizeof(D9Tex));
	if(!pTex)
		return(NULL);

	memset(pTex, 0, sizeof(D9Tex));
	if(nLevels < 1)
		nLevels = 1;

	if(FAILED(g_pDev->CreateTexture(width, height, nLevels, 0, g_D3DFormats[format],
		D3DPOOL_MANAGED, &pTex->m_pTex, NULL)))
	{
		free(pTex);
		return(NULL);
	}

	pTex->m_Width = width;
	pTex->m_Height = height;
	pTex->m_nLevels = pTex->m_pTex->GetLevelCount();
	pTex->m_Format = format;
	pTex->m_pPrev = NULL;
	pTex->m_pNext = g_pTextures;
	if(g_pTextures)
		g_pTextures->m_pPrev = pTex;
	g_pTextures = pTex;
	return(pTex);
}

void d9_TexFree(D9Tex *pTex)
{
	DWORD i;

	if(!pTex)
		return;

	for(i=0; i < D9_STAGES; i++)
	{
		if(g_pAppTex[i] == pTex)
			g_pAppTex[i] = NULL;

		if(pTex->m_pTex && g_pDevTex[i] == pTex->m_pTex)
		{
			if(g_pDev)
				g_pDev->SetTexture(i, NULL);
			g_pDevTex[i] = NULL;
		}
	}

	if(pTex->m_pTex)
		pTex->m_pTex->Release();

	if(pTex->m_pPrev)
		pTex->m_pPrev->m_pNext = pTex->m_pNext;
	else
		g_pTextures = pTex->m_pNext;
	if(pTex->m_pNext)
		pTex->m_pNext->m_pPrev = pTex->m_pPrev;

	free(pTex);
}

BOOL d9_TexLock(D9Tex *pTex, DWORD level, const RECT *pRect, void **ppBits, long *pPitch, BOOL bReadOnly)
{
	D3DLOCKED_RECT lr;

	if(!pTex || !pTex->m_pTex || level >= pTex->m_nLevels)
		return(FALSE);

	if(FAILED(pTex->m_pTex->LockRect(level, &lr, pRect, bReadOnly ? D3DLOCK_READONLY : 0)))
		return(FALSE);

	*ppBits = lr.pBits;
	*pPitch = lr.Pitch;
	return(TRUE);
}

void d9_TexUnlock(D9Tex *pTex, DWORD level)
{
	if(pTex && pTex->m_pTex && level < pTex->m_nLevels)
		pTex->m_pTex->UnlockRect(level);
}

BOOL d9_TexValid(D9Tex *pTex)
{
	return(pTex && pTex->m_pTex);
}


// ----------------------------------------------------------------------- //
// The asked-for state.
// ----------------------------------------------------------------------- //

void d9_SetRenderState(DWORD state, DWORD value)
{
	if(state >= D9RS_COUNT)
		return;

	g_AppRS[state] = value;
	g_bAppRS[state] = 1;
	if(!g_bDirty)
		dev_RS(state, value);
}

void d9_SetTextureStageState(DWORD stage, DWORD state, DWORD value)
{
	if(stage >= D9_STAGES || state >= D9TSS_COUNT)
		return;

	g_AppTSS[stage][state] = value;
	g_bAppTSS[stage][state] = 1;
	if(!g_bDirty)
		dev_TSS(stage, state, value);
}

void d9_SetSamplerState(DWORD stage, DWORD state, DWORD value)
{
	if(stage >= D9_STAGES || state >= D9SAMP_COUNT)
		return;

	g_AppSamp[stage][state] = value;
	g_bAppSamp[stage][state] = 1;
	if(!g_bDirty)
		dev_Samp(stage, state, value);
}

void d9_SetTexture(DWORD stage, D9Tex *pTex)
{
	if(stage >= D9_STAGES)
		return;

	g_pAppTex[stage] = pTex;
	if(!g_bDirty)
		dev_Tex(stage, pTex ? pTex->m_pTex : NULL);
}

BOOL d9_Validate(DWORD *pPasses)
{
	if(!g_pDev)
		return(FALSE);

	d9_ApplyAppState();
	return(SUCCEEDED(g_pDev->ValidateDevice(pPasses)));
}


// ----------------------------------------------------------------------- //
// Drawing.
// ----------------------------------------------------------------------- //

static DWORD d9_Stride(DWORD fvf)
{
	DWORD stride;

	stride = 0;
	if(fvf & D3DFVF_XYZRHW)
		stride += 16;
	else if(fvf & D3DFVF_XYZ)
		stride += 12;

	if(fvf & D3DFVF_NORMAL)
		stride += 12;
	if(fvf & 0x20)				// D3DFVF_RESERVED1 (Direct3D 6), D3DFVF_PSIZE (9)
		stride += 4;
	if(fvf & D3DFVF_DIFFUSE)
		stride += 4;
	if(fvf & D3DFVF_SPECULAR)
		stride += 4;

	stride += ((fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT) * 8;
	return(stride);
}

static DWORD d9_PrimCount(DWORD primType, DWORD n)
{
	switch(primType)
	{
		case D3DPT_POINTLIST:		return(n);
		case D3DPT_LINELIST:		return(n / 2);
		case D3DPT_LINESTRIP:		return(n > 1 ? n - 1 : 0);
		case D3DPT_TRIANGLELIST:	return(n / 3);
		case D3DPT_TRIANGLESTRIP:	return(n > 2 ? n - 2 : 0);
		case D3DPT_TRIANGLEFAN:		return(n > 2 ? n - 2 : 0);
	}

	return(0);
}

void d9_Draw(DWORD primType, DWORD fvf, const void *pVerts, DWORD nVerts)
{
	DWORD nPrims;

	if(!g_pDev || !pVerts)
		return;

	nPrims = d9_PrimCount(primType, nVerts);
	if(!nPrims)
		return;

	d9_ApplyAppState();
	d9_FogStage();
	d9_BeginScene();
	dev_FVF(fvf);
	g_pDev->DrawPrimitiveUP((D3DPRIMITIVETYPE)primType, nPrims, pVerts, d9_Stride(fvf));
}

void d9_DrawIndexed(DWORD primType, DWORD fvf, const void *pVerts, DWORD nVerts,
	const WORD *pIndices, DWORD nIndices)
{
	DWORD nPrims;

	if(!g_pDev || !pVerts || !pIndices || !nVerts)
		return;

	nPrims = d9_PrimCount(primType, nIndices);
	if(!nPrims)
		return;

	d9_ApplyAppState();
	d9_FogStage();
	d9_BeginScene();
	dev_FVF(fvf);
	g_pDev->DrawIndexedPrimitiveUP((D3DPRIMITIVETYPE)primType, 0, nVerts, nPrims,
		pIndices, D3DFMT_INDEX16, pVerts, d9_Stride(fvf));
}

void d9_Clear(DWORD nRects, const RECT *pRects, DWORD flags, DWORD color, float z)
{
	D3DRECT rects[16];
	DWORD i, n, d3dFlags;

	if(!g_pDev)
		return;

	d3dFlags = 0;
	if(flags & D9CLEAR_TARGET)
		d3dFlags |= D3DCLEAR_TARGET;
	if(flags & D9CLEAR_ZBUFFER)
		d3dFlags |= D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL;

	if(!d3dFlags)
		return;

	// Clear is limited by the scissor test and the color mask: both off.
	dev_RS(D9RS_SCISSORTESTENABLE, FALSE);
	dev_RS(D9RS_COLORWRITEENABLE, 0xF);
	g_bDirty = TRUE;

	if(!nRects || !pRects)
	{
		g_pDev->Clear(0, NULL, d3dFlags, color, z, 0);
		return;
	}

	while(nRects)
	{
		n = nRects > 16 ? 16 : nRects;
		for(i=0; i < n; i++)
		{
			rects[i].x1 = pRects[i].left < 0 ? 0 : pRects[i].left;
			rects[i].y1 = pRects[i].top < 0 ? 0 : pRects[i].top;
			rects[i].x2 = pRects[i].right > (long)g_Settings.m_Width ? (long)g_Settings.m_Width : pRects[i].right;
			rects[i].y2 = pRects[i].bottom > (long)g_Settings.m_Height ? (long)g_Settings.m_Height : pRects[i].bottom;
		}

		g_pDev->Clear(n, rects, d3dFlags, color, z, 0);
		pRects += n;
		nRects -= n;
	}
}


// ----------------------------------------------------------------------- //
// 2D: blits and reads.
// ----------------------------------------------------------------------- //

struct D9BlitVert
{
	float	x, y, z, rhw;
	float	u, v;
};

#define D9_BLITFVF	(D3DFVF_XYZRHW | D3DFVF_TEX1)

void d9_Blit(D9Tex *pTex, DWORD texWidth, DWORD texHeight, const RECT *pSrc, const RECT *pDest, BOOL bKey, BOOL bLinear)
{
	D9BlitVert v[4];
	float x0, y0, x1, y1, u0, v0, u1, v1;
	DWORD i;
	BOOL bBlend;

	if(!g_pDev || !pTex || !pTex->m_pTex || !texWidth || !texHeight)
		return;

	if(pDest->right <= pDest->left || pDest->bottom <= pDest->top)
		return;

	g_bDirty = TRUE;
	d9_BeginScene();

	// A texel of the color key is 0 in the blit texture (color and alpha,
	// UpdateBlitTex in ddemu.cpp), thus the texture is premultiplied. A
	// scaled blit (M-22) filters: an edge pixel mixes the art with key
	// texels. With an alpha test only, that pixel is darker (the key's
	// color 0 is in it); a key color that is not black does not come
	// through. Thus a scaled blit with a key blends (ONE, INVSRCALPHA): the
	// edge has the art's color over the screen, with no key color in it.
	// A blit of the same size keeps the alpha test: it stays exact.
	bBlend = bKey && bLinear;
	dev_RS(D9RS_ZENABLE, FALSE);
	dev_RS(D9RS_ZWRITEENABLE, FALSE);
	dev_RS(D9RS_ALPHABLENDENABLE, bBlend);
	dev_RS(D9RS_SRCBLEND, D3DBLEND_ONE);
	dev_RS(D9RS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	dev_RS(D9RS_ALPHATESTENABLE, bKey);
	dev_RS(D9RS_ALPHAFUNC, D3DCMP_GREATER);
	dev_RS(D9RS_ALPHAREF, bBlend ? 0 : 0x7F);
	dev_RS(D9RS_FOGENABLE, FALSE);
	dev_RS(D9RS_SPECULARENABLE, FALSE);
	dev_RS(D9RS_CULLMODE, D3DCULL_NONE);
	dev_RS(D9RS_FILLMODE, D3DFILL_SOLID);
	dev_RS(D9RS_STENCILENABLE, FALSE);
	dev_RS(D9RS_COLORWRITEENABLE, 0xF);
	dev_RS(D9RS_SCISSORTESTENABLE, FALSE);
	dev_RS(D9RS_LIGHTING, FALSE);
	dev_TSS(0, D9TSS_COLOROP, D3DTOP_SELECTARG1);
	dev_TSS(0, D9TSS_COLORARG1, D3DTA_TEXTURE);
	dev_TSS(0, D9TSS_ALPHAOP, D3DTOP_SELECTARG1);
	dev_TSS(0, D9TSS_ALPHAARG1, D3DTA_TEXTURE);
	dev_TSS(0, D9TSS_TEXCOORDINDEX, 0);
	dev_TSS(1, D9TSS_COLOROP, D3DTOP_DISABLE);
	dev_TSS(1, D9TSS_ALPHAOP, D3DTOP_DISABLE);
	dev_Samp(0, D9SAMP_MAGFILTER, bLinear ? D3DTEXF_LINEAR : D3DTEXF_POINT);
	dev_Samp(0, D9SAMP_MINFILTER, bLinear ? D3DTEXF_LINEAR : D3DTEXF_POINT);
	dev_Samp(0, D9SAMP_MIPFILTER, D3DTEXF_NONE);
	dev_Samp(0, D9SAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	dev_Samp(0, D9SAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	dev_Samp(0, D9SAMP_MAXMIPLEVEL, 0);
	dev_Tex(0, pTex->m_pTex);
	for(i=1; i < D9_STAGES; i++)
		dev_Tex(i, NULL);
	dev_FVF(D9_BLITFVF);

	// Pixel centres: the corners of the rectangle at -0.5.
	x0 = (float)pDest->left - 0.5f;
	y0 = (float)pDest->top - 0.5f;
	x1 = (float)pDest->right - 0.5f;
	y1 = (float)pDest->bottom - 0.5f;
	u0 = (float)pSrc->left / (float)texWidth;
	v0 = (float)pSrc->top / (float)texHeight;
	u1 = (float)pSrc->right / (float)texWidth;
	v1 = (float)pSrc->bottom / (float)texHeight;

	for(i=0; i < 4; i++)
	{
		v[i].z = 0.0f;
		v[i].rhw = 1.0f;
	}

	v[0].x = x0; v[0].y = y0; v[0].u = u0; v[0].v = v0;
	v[1].x = x1; v[1].y = y0; v[1].u = u1; v[1].v = v0;
	v[2].x = x1; v[2].y = y1; v[2].u = u1; v[2].v = v1;
	v[3].x = x0; v[3].y = y1; v[3].u = u0; v[3].v = v1;
	g_pDev->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, v, sizeof(D9BlitVert));
}

// The screen as a surface that is not multisampled.
static IDirect3DSurface9* d9_ResolvedScreen()
{
	if(!g_pResolve)
		return(g_pScreen);

	d9_EndScene();
	g_pDev->StretchRect(g_pScreen, NULL, g_pResolve, NULL, D3DTEXF_NONE);
	return(g_pResolve);
}

BOOL d9_ReadScreen(const RECT *pRect, DWORD *pDest, long destPitch)
{
	D3DLOCKED_RECT lr;
	RECT src, dest;
	long y, width, height;

	if(!g_pDev || !g_pScreen)
		return(FALSE);

	// Only the part on the screen.
	src = *pRect;
	if(src.left < 0) src.left = 0;
	if(src.top < 0) src.top = 0;
	if(src.right > (long)g_Settings.m_Width) src.right = (long)g_Settings.m_Width;
	if(src.bottom > (long)g_Settings.m_Height) src.bottom = (long)g_Settings.m_Height;
	width = src.right - src.left;
	height = src.bottom - src.top;
	if(width <= 0 || height <= 0)
		return(TRUE);

	d9_EndScene();

	// The rectangle is copied (and resolved) to the corner of a render
	// target of its size or larger, and only that target is read: a lock
	// of a small part of the screen reads only that part.
	if(!g_pReadRT || (long)g_ReadWidth < width || (long)g_ReadHeight < height)
	{
		if(g_pReadRT) { g_pReadRT->Release(); g_pReadRT = NULL; }
		if(g_pReadback) { g_pReadback->Release(); g_pReadback = NULL; }
		g_ReadWidth = (DWORD)width > g_ReadWidth ? (DWORD)width : g_ReadWidth;
		g_ReadHeight = (DWORD)height > g_ReadHeight ? (DWORD)height : g_ReadHeight;

		if(FAILED(g_pDev->CreateRenderTarget(g_ReadWidth, g_ReadHeight, D3DFMT_X8R8G8B8,
			D3DMULTISAMPLE_NONE, 0, FALSE, &g_pReadRT, NULL)))
		{
			g_pReadRT = NULL;
			return(FALSE);
		}

		if(FAILED(g_pDev->CreateOffscreenPlainSurface(g_ReadWidth, g_ReadHeight,
			D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &g_pReadback, NULL)))
		{
			g_pReadback = NULL;
			return(FALSE);
		}
	}

	dest.left = dest.top = 0;
	dest.right = width;
	dest.bottom = height;
	if(FAILED(g_pDev->StretchRect(g_pScreen, &src, g_pReadRT, &dest, D3DTEXF_NONE)))
		return(FALSE);

	if(FAILED(g_pDev->GetRenderTargetData(g_pReadRT, g_pReadback)))
		return(FALSE);

	if(FAILED(g_pReadback->LockRect(&lr, NULL, D3DLOCK_READONLY)))
		return(FALSE);

	pDest = (DWORD*)((BYTE*)pDest + (src.top - pRect->top) * destPitch) + (src.left - pRect->left);
	for(y=0; y < height; y++)
	{
		memcpy((BYTE*)pDest + y * destPitch, (BYTE*)lr.pBits + y * lr.Pitch, width * sizeof(DWORD));
	}

	g_pReadback->UnlockRect();
	return(TRUE);
}


// ----------------------------------------------------------------------- //
// The present.
// ----------------------------------------------------------------------- //

// After a lost device, or when the client area has a new size.
static BOOL d9_Reset()
{
	DWORD i;

	d9_EndScene();
	d9_ReleaseTargets();
	d9_ClientSize(&g_PP.BackBufferWidth, &g_PP.BackBufferHeight);
	if(FAILED(g_pDev->Reset(&g_PP)))
		return(FALSE);

	if(!d9_MakeTargets())
	{
		d9_ReleaseTargets();
		g_MS = D3DMULTISAMPLE_NONE;
		if(!d9_MakeTargets())
			return(FALSE);
	}

	for(i=0; i < D9_STAGES; i++)
		g_pDevTex[i] = NULL;

	d9_ForgetDeviceState();
	g_Generation++;
	return(TRUE);
}

DWORD d9_Generation()
{
	return(g_Generation);
}

// VSync changed: the next present resets the device with it.
void d9_SetVSync(DWORD vsync)
{
	DWORD interval;

	interval = vsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
	g_Settings.m_VSync = vsync;
	if(g_pDev && g_PP.PresentationInterval != interval)
	{
		g_PP.PresentationInterval = interval;
		g_bResetPending = TRUE;
	}
}

// The gamma pass (M-26): each color of the screen to the power of
// g_GammaExponent. The assembly of the shader:
//
//   ps_2_0
//   dcl t0.xy
//   dcl_2d s0
//   texld r0, t0, s0
//   max r0, r0, c0.z			(no logarithm of 0)
//   pow r1.x, r0.x, c0.x
//   pow r1.y, r0.y, c0.x
//   pow r1.z, r0.z, c0.x
//   mov r1.w, c0.y
//   mov oC0, r1
static const DWORD g_GammaShaderCode[] =
{
	0xFFFF0200,
	0x0200001F, 0x80000000, 0xB0030000,
	0x0200001F, 0x90000000, 0xA00F0800,
	0x03000042, 0x800F0000, 0xB0E40000, 0xA0E40800,
	0x0300000B, 0x800F0000, 0x80E40000, 0xA0AA0000,
	0x03000020, 0x80010001, 0x80000000, 0xA0000000,
	0x03000020, 0x80020001, 0x80550000, 0xA0000000,
	0x03000020, 0x80040001, 0x80AA0000, 0xA0000000,
	0x02000001, 0x80080001, 0xA0550000,
	0x02000001, 0x800F0800, 0x80E40001,
	0x0000FFFF
};

void d9_SetGamma(float exponent)
{
	g_GammaExponent = exponent;
}

// Draws the screen to the rectangle pFit of the back buffer with the
// gamma. FALSE: nothing was drawn (the present then copies the screen).
// The desktop's gamma ramp is not used: it has no effect in a window.
static BOOL d9_GammaPass(IDirect3DSurface9 *pBack, const RECT *pFit)
{
	IDirect3DSurface9 *pSurf;
	RECT src;
	D9Tex tex;
	float c[4];
	BOOL bSameSize;
	HRESULT hResult;

	if(g_bGammaFailed)
		return(FALSE);

	if(!g_pGammaShader && FAILED(g_pDev->CreatePixelShader(g_GammaShaderCode, &g_pGammaShader)))
	{
		g_pGammaShader = NULL;
		g_bGammaFailed = TRUE;
		return(FALSE);
	}

	if(!g_pGammaTex && FAILED(g_pDev->CreateTexture(g_Settings.m_Width, g_Settings.m_Height, 1,
		D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &g_pGammaTex, NULL)))
	{
		g_pGammaTex = NULL;
		g_bGammaFailed = TRUE;
		return(FALSE);
	}

	// The copy also resolves a multisampled screen.
	if(FAILED(g_pGammaTex->GetSurfaceLevel(0, &pSurf)))
		return(FALSE);
	hResult = g_pDev->StretchRect(g_pScreen, NULL, pSurf, NULL, D3DTEXF_NONE);
	pSurf->Release();
	if(FAILED(hResult))
		return(FALSE);

	g_pDev->SetDepthStencilSurface(NULL);
	g_pDev->SetRenderTarget(0, pBack);
	g_pDev->SetPixelShader(g_pGammaShader);
	c[0] = g_GammaExponent;
	c[1] = 1.0f;
	c[2] = 1.0e-10f;
	c[3] = 0.0f;
	g_pDev->SetPixelShaderConstantF(0, c, 1);

	// d9_Blit sets all the other states, and draws.
	memset(&tex, 0, sizeof(tex));
	tex.m_pTex = g_pGammaTex;
	src.left = src.top = 0;
	src.right = (long)g_Settings.m_Width;
	src.bottom = (long)g_Settings.m_Height;
	bSameSize = pFit->right - pFit->left == src.right && pFit->bottom - pFit->top == src.bottom;
	d9_Blit(&tex, g_Settings.m_Width, g_Settings.m_Height, &src, pFit, FALSE, !bSameSize);
	d9_EndScene();

	g_pDev->SetPixelShader(NULL);
	g_pDev->SetTexture(0, NULL);
	g_pDev->SetRenderTarget(0, g_pScreen);
	g_pDev->SetDepthStencilSurface(g_pDepth);
	d9_ForgetDeviceState();
	return(TRUE);
}

void d9_Present()
{
	IDirect3DSurface9 *pBack, *pSrc;
	RECT fit;
	UINT clientW, clientH;
	DWORD destW, destH, sw, sh;
	HRESULT hResult;

	if(!g_pDev || !g_pScreen)
		return;

	d9_EndScene();

	// A client area of a new size: a back buffer of its size.
	d9_ClientSize(&clientW, &clientH);
	if(clientW != g_PP.BackBufferWidth || clientH != g_PP.BackBufferHeight || g_bResetPending)
	{
		g_bResetPending = FALSE;
		// The screen is made again: the next frame draws it again.
		if(!d9_Reset())
			return;
	}

	pBack = NULL;
	if(FAILED(g_pDev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pBack)))
		return;

	// The largest rectangle of the screen's shape in the middle.
	sw = g_Settings.m_Width;
	sh = g_Settings.m_Height;
	clientW = g_PP.BackBufferWidth;
	clientH = g_PP.BackBufferHeight;
	if(clientW * sh > clientH * sw)
	{
		destH = clientH;
		destW = (clientH * sw) / sh;
	}
	else
	{
		destW = clientW;
		destH = (clientW * sh) / sw;
	}

	fit.left = (long)(clientW - destW) / 2;
	fit.top = (long)(clientH - destH) / 2;
	fit.right = fit.left + (long)destW;
	fit.bottom = fit.top + (long)destH;

	if(destW != clientW || destH != clientH)
	{
		g_pDev->SetRenderTarget(0, pBack);
		g_pDev->Clear(0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
		g_pDev->SetRenderTarget(0, g_pScreen);
		d9_ForgetDeviceState();
	}

	// Without gamma (the default), only a copy.
	if(g_GammaExponent == 1.0f || !d9_GammaPass(pBack, &fit))
	{
		pSrc = d9_ResolvedScreen();
		g_pDev->StretchRect(pSrc, NULL, pBack, &fit,
			(destW == sw && destH == sh) ? D3DTEXF_NONE : D3DTEXF_LINEAR);
	}
	pBack->Release();

	hResult = g_pDev->Present(NULL, NULL, NULL, NULL);
	if(hResult == D3DERR_DEVICELOST)
	{
		// Another program has the display: wait until the device can be
		// reset. Managed textures come back by themselves.
		if(g_pDev->TestCooperativeLevel() == D3DERR_DEVICENOTRESET)
			d9_Reset();
	}
}

#endif  // LITHTECH_D3D9
