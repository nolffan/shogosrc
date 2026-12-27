// common_init.cpp -- the DLL interface (exports, Init, Term). PARTLY WRITTEN.
//
// soft.ren 0x10003ee0 .. 0x10004b40: 11 functions, 3168 bytes.
//
// The DLL interface: the device list, IsNullRender, GetHook, the
// DirectDraw term, Term, the surface format, the mode enumeration
// callback, GetSupportedModes, FreeModeList, RenderDLLSetup and Init.
//
// Evidence: The strings .data1 0x100630e0 .. 0x10063220 ("nullrender",
// "BACKBUFFER", "LPDIRECTDRAW", "windowed", ...). Register entry
// 0x10004168 is called from 0x10004580. The order is that of d3d.ren
// common_init.cpp. 0x100040c7 (a row of the csv) is a block of
// 0x10004000.
//
// Related source: d3d.ren common_init.cpp; PH common_init.cpp
//
// Functions (retail address, size, name):
//   0x10003ee0    80  soft_FreeDeviceList
//   0x10003f30    64  soft_IsNullRender
//   0x10003f70   144  soft_GetHook (RenderStruct 0x98)
//   0x10004000   272  soft_TermDirectDraw (the csv row 0x100040c7 is inside it)
//   0x10004110    80  soft_Term (RenderStruct 0x54)
//   0x10004160   224  soft_GetSurfaceFormat (register entry 0x10004168)
//   0x10004240   176  soft_EnumModesCallback (callback)
//   0x100042f0   288  GetSupportedModes (export)
//   0x10004410    48  FreeModeList (export)
//   0x10004440   320  RenderDLLSetup (export)
//   0x10004580  1472  soft_Init (RenderStruct 0x50)


// Includes...

#include <stdlib.h>
#include <string.h>
#include "common_stuff.h"

#define ASSERT(x)		// struct_bank.h needs it.
#include "../lib/StdLith/struct_bank.h"


// Defined in other files (to headers at integration)
//
// The functions that RenderDLLSetup gives to the engine. The files that
// own them have link stubs (not retail code) until they are written.

void		soft_TermD3D();											// 0x100141d0 (soft_context.cpp) (?)
void		soft_TermSubsystems();									// 0x10014210 (soft_context.cpp) (?)
BOOL		soft_InitDevice(D3DDeviceInfo *pDevice, RenderStructInit *pInit);	// 0x100240d0 (soft_display.cpp) (?)
int		soft_InitSubsystems();									// 0x100240b0 (soft_display.cpp)
void		soft_SetSkyTextures(struct SkyTextures *pTextures);	// 0x10014350 (soft_context.cpp)
void		soft_BindTexture(void *pTexture);						// 0x10024fd0 (soft_texture.cpp)
void		soft_UnbindTexture(void *pTexture);						// 0x10025620 (soft_texture.cpp)
int			soft_ReleaseTexture(void *pTexture);					// 0x10025640 (soft_texture.cpp)
BOOL		wt_ReturnTrue(struct WorldPortal *pPortal);				// 0x10027c10 (worldtree.cpp; ICF: also SetMasterTexture)
void*		soft_CreateContext(struct SoftContextInit *pParams);	// 0x10014390 (soft_context.cpp)
void		soft_DeleteContext(void *pContext);						// 0x10014280 (soft_context.cpp)
void		soft_Clear(RECT *pRect, DWORD flags);					// 0x10024000 (soft_display.cpp)
int			soft_Start3D();											// 0x100142b0 (soft_context.cpp)
int			soft_End3D();											// 0x100142e0 (soft_context.cpp)
int			soft_IsIn3D();											// 0x10014310 (soft_context.cpp)
int			soft_StartOptimized2D();								// 0x10014320 (soft_context.cpp)
void		soft_EndOptimized2D();									// 0x10014330 (soft_context.cpp)
int			soft_IsInOptimized2D();									// 0x10014340 (soft_context.cpp)
DWORD		soft_GetInfoFlags();									// 0x100142a0 (soft_context.cpp; ICF: also OptimizeSurface)
void		soft_DoNothing();										// 0x10027c00 (worldtree.cpp; ICF: RenderCommand, UnoptimizeSurface)
int			soft_RenderScene(void *pContext);						// 0x10023ec0 (soft_display.cpp)
void		soft_SwapBuffers();										// 0x10005770 (soft_surface.cpp)
DWORD		soft_GetScreenFormat();									// 0x10005760 (soft_surface.cpp)
void*		soft_CreateSurface(int width, int height);				// 0x10004eb0 (soft_surface.cpp)
void		soft_DeleteSurface(void *pSurface);						// 0x10005000 (soft_surface.cpp)
void		soft_GetSurfaceInfo(void *pSurface, DWORD *pWidth, DWORD *pHeight, int *pPitch);	// 0x10005040 (soft_surface.cpp)
void*		soft_LockSurface(void *pSurface);						// 0x10005070 (soft_surface.cpp)
void		soft_UnlockSurface(void *pSurface);						// 0x100050d0 (soft_surface.cpp)
int			soft_LockScreen(int left, int top, int right, int bottom, void **pData, long *pPitch);	// 0x10005100 (soft_surface.cpp)
void		soft_UnlockScreen();									// 0x100051d0 (soft_surface.cpp)
void		soft_BlitToScreen(void *pParams);						// 0x10005330 (soft_surface.cpp)
void		soft_MakeScreenShot(char *pFilename);					// 0x10005380 (soft_surface.cpp)


// Prototypes...

int			soft_Init(RenderStructInit *pInit);						// 0x10004580


// Defines...

#define RENDER_OK			0
#define RENDER_ERROR		1
#define RENDER_NODEVICES	10		// soft_EnumDevices found no device.


// Globals...
//
// .data: the device list head (0x100370e0).
//
// .bss 0x1003b970 .. 0x1003b9af: the same layout as d3d.ren. icl puts
// .bss in the reverse order of definition, so the globals are here from
// the high address to the low address. soft_Init sets the "Set" flags to
// 0. soft.ren does not use the d3d.ren globals that have "(d3d.ren)".

DECLARE_DLINK(g_Devices);								// 0x100370e0 (.data)

// The render state flags (0x1003b9b0 .. 0x1003b9f3) are in
// common_stuff.cpp: the .bss of that object starts at 0x1003b9b0.
extern DWORD			g_bWarbleScaleSet;				// 0x1003b9f0 (common_stuff.cpp)
extern DWORD			g_bGammaSet;					// 0x1003b9e8 (common_stuff.cpp)
extern DWORD			g_bFogSet;						// 0x1003b9e0 (common_stuff.cpp)
extern DWORD			g_bMipmapBiasSet;				// 0x1003b9c4 (common_stuff.cpp)
extern DWORD			g_bDitherSet;					// 0x1003b9bc (common_stuff.cpp)
extern DWORD			g_bBilinearSet;					// 0x1003b9b4 (common_stuff.cpp)

DWORD					g_Unused3b9ac;					// 0x1003b9ac (no code uses it)
LPDIRECTDRAW4			g_pDirectDraw;					// 0x1003b9a8
LPDIRECTDRAWSURFACE4	g_pWindowPrimary;				// 0x1003b9a4 (the primary surface in a window)
LPDIRECTDRAWSURFACE4	g_pFrontBuffer;					// 0x1003b9a0
LPDIRECTDRAWSURFACE4	g_pBackBuffer;					// 0x1003b99c
LPDIRECTDRAWSURFACE4	g_pZBufferSurface;				// 0x1003b998 (d3d.ren g_pZBuffer; no code of soft.ren uses it)
LPDIRECTDRAWCOLORCONTROL	g_pColorControl;			// 0x1003b994 (d3d.ren)
StructBank				g_ObjectLinkBank;				// 0x1003b978
RMode					*g_pModeList;					// 0x1003b974
D3DDeviceInfo			*g_pEnumDevice;					// 0x1003b970


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_FreeDeviceList   [0x10003ee0]
//
//	PURPOSE:	Frees the device list that soft_EnumDevices made.
// ----------------------------------------------------------------------- //

void soft_FreeDeviceList()
{
	DLink *pCur, *pNext;

	pCur = g_Devices.m_pNext;
	while(pCur != &g_Devices)
	{
		pNext = pCur->m_pNext;
		dfree(pCur->m_pData);
		pCur = pNext;
	}

	dl_TieOff(&g_Devices);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_IsNullRender   [0x10003f30]
//
//	PURPOSE:	Returns TRUE if the console variable "nullrender" is set.
//
//	NOTES:		The local hVar gives the same code here, but it makes the
//				function too large for the icl inliner (more than 15
//				statements and expressions, mcpcom -mIPOPT_trace=8). Thus
//				soft_Init calls it, as retail does. With the call in one
//				expression, icl put it in line in soft_Init.
// ----------------------------------------------------------------------- //

BOOL soft_IsNullRender()
{
	HRENDERVAR hVar;

	hVar = g_pStruct->GetParameter("nullrender");
	return(g_pStruct->GetParameterValueFloat(hVar) != 0.0f);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetHook   [0x10003f70]
//
//	PURPOSE:	Gives the engine a DirectDraw object by its name.
// ----------------------------------------------------------------------- //

void* soft_GetHook(char *pHook)
{
	if(strcmp(pHook, "LPDIRECTDRAW") == 0)
		return(g_pDirectDraw);
	else if(strcmp(pHook, "BACKBUFFER") == 0)
		return(g_pBackBuffer);
	else
		return(NULL);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TermDirectDraw   [0x10004000]
//
//	PURPOSE:	Releases the surfaces and DirectDraw.
// ----------------------------------------------------------------------- //

void soft_TermDirectDraw()
{
	ShowCursor(TRUE);
	soft_TermD3D();

	if(g_pModelLightTable)
	{
		dfree(g_pModelLightTable);
		g_pModelLightTable = NULL;
	}

	g_pModelLightTableTexture = NULL;

	if(g_pWindowPrimary)
	{
		// In a window, the back buffer is the front buffer.
		g_pWindowPrimary->Release();
		g_pWindowPrimary = NULL;

		if(g_pFrontBuffer)
		{
			g_pFrontBuffer->Release();
			g_pFrontBuffer = NULL;
		}

		g_pBackBuffer = NULL;
	}
	else
	{
		if(g_pFrontBuffer)
		{
			g_pFrontBuffer->Release();
			g_pFrontBuffer = NULL;
		}

		// The back buffer is attached to the front buffer.
		if(g_pBackBuffer)
			g_pBackBuffer = NULL;
	}

	if(g_pDirectDraw)
	{
		g_pDirectDraw->RestoreDisplayMode();
		g_pDirectDraw->SetCooperativeLevel(NULL, DDSCL_NORMAL);
		g_pDirectDraw->Release();
		g_pDirectDraw = NULL;
	}

	sb_Term(&g_ObjectLinkBank);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_Term   [0x10004110] (RenderStruct 0x54)
// ----------------------------------------------------------------------- //

void soft_Term()
{
	soft_FreeDeviceList();
	soft_TermSubsystems();
	soft_TermDirectDraw();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetSurfaceFormat   [0x10004160]
//
//	PURPOSE:	Finds the 16-bit format of a surface: 1 for 5-5-5, 0 for
//				5-6-5. Returns FALSE for other formats.
// ----------------------------------------------------------------------- //

BOOL soft_GetSurfaceFormat(LPDIRECTDRAWSURFACE4 pSurface, DWORD *pFormat)
{
	DDPIXELFORMAT pf;
	unsigned short rBits, gBits, bBits;

	memset(&pf, 0, sizeof(pf));
	pf.dwSize = sizeof(pf);
	pSurface->GetPixelFormat(&pf);

	rBits = (unsigned short)CountBits(pf.dwRBitMask);
	gBits = (unsigned short)CountBits(pf.dwGBitMask);
	bBits = (unsigned short)CountBits(pf.dwBBitMask);

	if(rBits == 5 && gBits == 5 && bBits == 5)
	{
		*pFormat = 1;
		return(TRUE);
	}
	else if(rBits == 5 && gBits == 6 && bBits == 5)
	{
		*pFormat = 0;
		return(TRUE);
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_EnumModesCallback   [0x10004240]
//
//	PURPOSE:	Adds a 16-bit display mode of g_pEnumDevice to the mode
//				list. The modes are not hardware modes.
// ----------------------------------------------------------------------- //

static HRESULT WINAPI soft_EnumModesCallback(LPDDSURFACEDESC2 pDesc, LPVOID pUser)
{
	RMode *pMode;

	if(pDesc->ddpfPixelFormat.dwRGBBitCount == 16)
	{
		pMode = (RMode*)malloc(sizeof(RMode));
		if(pMode)
		{
			pMode->m_bHardware = FALSE;
			strncpy(pMode->m_InternalName, g_pEnumDevice->m_Name, sizeof(pMode->m_InternalName)-1);
			strncpy(pMode->m_Description, g_pEnumDevice->m_Desc, sizeof(pMode->m_Description)-1);
			pMode->m_Width = pDesc->dwWidth;
			pMode->m_Height = pDesc->dwHeight;
			pMode->m_BitDepth = pDesc->ddpfPixelFormat.dwRGBBitCount;
			pMode->m_pNext = g_pModeList;
			g_pModeList = pMode;
		}
	}

	return(DDENUMRET_OK);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	GetSupportedModes   [0x100042f0]
//
//	PURPOSE:	Makes the list of the 16-bit modes of all the devices.
// ----------------------------------------------------------------------- //

extern "C" RMode* GetSupportedModes()
{
	DLink *pCur;
	D3DDeviceInfo *pDevice;
	LPDIRECTDRAW4 pDD4;
	LPDIRECTDRAW pDD;

	g_pModeList = NULL;
	soft_EnumDevices();

	for(pCur=g_Devices.m_pNext; pCur != &g_Devices; pCur=pCur->m_pNext)
	{
		pDevice = (D3DDeviceInfo*)pCur->m_pData;

		if(DirectDrawCreate(pDevice->m_pDriverGUID, &pDD, NULL) == DD_OK)
		{
			if(pDD->QueryInterface(IID_IDirectDraw4, (LPVOID*)&pDD4) == DD_OK)
			{
				g_pEnumDevice = pDevice;
				pDD4->EnumDisplayModes(0, NULL, NULL, soft_EnumModesCallback);
				pDD4->Release();
			}

			pDD->Release();
		}
	}

	soft_FreeDeviceList();
	return(g_pModeList);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	FreeModeList   [0x10004410]
// ----------------------------------------------------------------------- //

extern "C" void FreeModeList(RMode *pModes)
{
	RMode *pCur, *pNext;

	pCur = pModes;
	while(pCur)
	{
		pNext = pCur->m_pNext;
		free(pCur);
		pCur = pNext;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	RenderDLLSetup   [0x10004440]
//
//	PURPOSE:	Keeps the engine's RenderStruct and fills its functions.
// ----------------------------------------------------------------------- //

extern "C" void RenderDLLSetup(RenderStruct *pStruct)
{
	g_pStruct = pStruct;

	pStruct->Init = soft_Init;
	pStruct->Term = soft_Term;
	pStruct->BindTexture = soft_BindTexture;
	pStruct->UnbindTexture = soft_UnbindTexture;
	pStruct->SetMasterTexture = (int (*)(void*))wt_ReturnTrue;
	pStruct->CreateContext = (void* (*)(void*))soft_CreateContext;
	pStruct->DeleteContext = soft_DeleteContext;
	pStruct->Clear = soft_Clear;
	pStruct->Start3D = soft_Start3D;
	pStruct->End3D = soft_End3D;
	pStruct->IsIn3D = soft_IsIn3D;
	pStruct->StartOptimized2D = soft_StartOptimized2D;
	pStruct->EndOptimized2D = soft_EndOptimized2D;
	pStruct->IsInOptimized2D = soft_IsInOptimized2D;
	pStruct->OptimizeSurface = (int (*)(void*, DWORD))soft_GetInfoFlags;
	pStruct->UnoptimizeSurface = (void (*)(void*))soft_DoNothing;
	pStruct->RenderScene = soft_RenderScene;
	pStruct->RenderCommand = (void (*)(int, char**))soft_DoNothing;
	pStruct->GetHook = soft_GetHook;
	pStruct->SwapBuffers = soft_SwapBuffers;
	pStruct->GetInfoFlags = soft_GetInfoFlags;
	pStruct->GetScreenFormat = soft_GetScreenFormat;
	pStruct->CreateSurface = soft_CreateSurface;
	pStruct->DeleteSurface = soft_DeleteSurface;
	pStruct->GetSurfaceInfo = soft_GetSurfaceInfo;
	pStruct->LockSurface = soft_LockSurface;
	pStruct->UnlockSurface = soft_UnlockSurface;
	pStruct->LockScreen = soft_LockScreen;
	pStruct->UnlockScreen = soft_UnlockScreen;
	pStruct->MakeScreenShot = soft_MakeScreenShot;
	pStruct->ReleaseTexture = soft_ReleaseTexture;
	pStruct->SetSkyTextures = (void (*)())soft_SetSkyTextures;
	pStruct->ReadConsoleVariables = ReadConsoleVariables;
	pStruct->BlitToScreen = soft_BlitToScreen;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_Init   [0x10004580] (RenderStruct 0x50)
//
//	PURPOSE:	Starts the renderer: reads the console variables, finds
//				the device that the mode names (or the first device
//				that starts), and sets up the window.
//
// NEAR: 16 bytes more. The selection of the device differs: retail
// sets pDevice (ebp) to NULL before the test of the name, keeps pTest in
// ebp in the first loop and saves pDevice around the loops. Tried: the
// condition as "!g_bWindowed && !soft_IsNullRender()", soft_FindDevice
// as a function and inline, the place of "pDevice = NULL", the order of
// the declarations, pDevice as the variable of the second loop (same
// size, 11 blocks). The frame order differs too: retail has rect and
// wndRect below deviceName and testName (esp+0x1c, not esp+0xfc). The
// declaration order and block scopes do not change it.
// ----------------------------------------------------------------------- //

int soft_Init(RenderStructInit *pInit)
{
	char *pModeDevice, *pStr;
	DLink *pCur;
	D3DDeviceInfo *pDevice, *pFound, *pTest;
	RECT wndRect, rect;
	char deviceName[100], testName[100];

	AddConsoleVariables();
	ReadConsoleVariables();

	pStr = g_pStruct->GetParameterValueString(g_pStruct->GetParameter("windowed"));
	g_bWindowed = pStr ? ((atoi(pStr) == 1) ? TRUE : FALSE) : FALSE;

	g_bSysMem = (DWORD)g_pStruct->GetParameterValueFloat(g_pStruct->GetParameter("SysMem"));

	g_hWnd = pInit->m_hWnd;
	g_ScreenBitDepth = 16;
	g_bNoLightmaps = 0;
	g_SurfaceMemFlag = DDSCAPS_VIDEOMEMORY;
	g_ScreenScaleX = g_ScreenScaleY = 1;

	// Retail stores g_ScreenScaleX first. icl gives this order with
	// g_ScreenScaleY on the left here (not in the statement above).
	if(g_pStruct->GetParameterValueFloat(g_pStruct->GetParameter("pixeldouble")) != 0.0f)
		g_ScreenScaleY = g_ScreenScaleX = 2;

	g_ScreenWidth = pInit->m_Mode.m_Width / g_ScreenScaleX;
	g_ScreenHeight = pInit->m_Mode.m_Height / g_ScreenScaleY;
	g_ScreenBitDepth = 16;
	g_bNoLightmaps = 1;
	g_SurfaceMemFlag = DDSCAPS_SYSTEMMEMORY;

	if(g_pStruct->GetParameterValueFloat(g_pStruct->GetParameter("d3dmmx")) == 1.0f)
	{
		g_bMMXRast = 1;
	}
	else if(g_pStruct->GetParameterValueFloat(g_pStruct->GetParameter("d3drgb")) == 1.0f)
	{
		g_bRGBRast = 1;
		g_ScreenBitDepth = 16;
	}

	if(!soft_EnumDevices())
		return(RENDER_NODEVICES);

	// Use the device that the mode names.
	pModeDevice = pInit->m_Mode.m_InternalName;
	pDevice = NULL;
	if(pModeDevice[0] != 0)
	{
		pFound = NULL;
		strncpy(deviceName, pModeDevice, sizeof(deviceName));
#ifdef LITHTECH_MODERN
		deviceName[sizeof(deviceName)-1] = 0;
#endif
		MyStrUpr(deviceName);

		for(pCur=g_Devices.m_pNext; pCur != &g_Devices; pCur=pCur->m_pNext)
		{
			pTest = (D3DDeviceInfo*)pCur->m_pData;

			strncpy(testName, pTest->m_Name, sizeof(testName));
			MyStrUpr(testName);
			if(strcmp(deviceName, testName) == 0)
			{
				pFound = pTest;
				break;
			}
		}

		if(pFound)
		{
			if(soft_InitDevice(pFound, pInit))
				pDevice = pFound;
			else
				AddDebugMessage(1, "Can't initialize hardware device: %s", pModeDevice);
		}
		else
		{
			AddDebugMessage(1, "Can't find hardware device: %s", pModeDevice);
		}
	}

	// Else use the first device that starts.
	if(!pDevice)
	{
		for(pCur=g_Devices.m_pNext; pCur != &g_Devices; pCur=pCur->m_pNext)
		{
			pTest = (D3DDeviceInfo*)pCur->m_pData;
			if(soft_InitDevice(pTest, pInit))
			{
				pDevice = pTest;
				break;
			}
		}
	}

	if(!pDevice)
	{
		soft_Term();
		AddDebugMessage(0, "Can't find any d3d devices to use!");
		return(RENDER_ERROR);
	}

	strncpy(pModeDevice, pDevice->m_Name, sizeof(pInit->m_Mode.m_InternalName)-1);
	strncpy(pInit->m_Mode.m_Description, pDevice->m_Desc, sizeof(pInit->m_Mode.m_Description)-1);
	AddDebugMessage(0, "Using Direct3D Device %s", pDevice->m_Name);

	g_bBilinearSet = g_bDitherSet = g_bMipmapBiasSet = g_bFogSet = g_bGammaSet = g_bWarbleScaleSet = 0;
	g_nFramesDrawn = 0;

	if(g_bWindowed || soft_IsNullRender())
	{
		// Center the window on the desktop.
		GetWindowRect(GetDesktopWindow(), &wndRect);

		// RETAIL BUG: the top uses the width of the desktop and the width
		// of the mode (not the heights). The window is not at the vertical
		// center of the desktop.
		rect.left = ((wndRect.right - wndRect.left) - pInit->m_Mode.m_Width) / 2;
#ifdef LITHTECH_MODERN
		// M-B07: the heights, so that the window is at the center.
		rect.top = ((int)(wndRect.bottom - wndRect.top) - (int)pInit->m_Mode.m_Height) / 2;
#else
		rect.top = ((wndRect.right - wndRect.left) - pInit->m_Mode.m_Width) / 2;
#endif
		rect.right = rect.left + pInit->m_Mode.m_Width;
		rect.bottom = rect.top + pInit->m_Mode.m_Height;
		AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

		SetWindowPos(g_hWnd, HWND_TOP, rect.left, rect.top,
			rect.right - rect.left, rect.bottom - rect.top, SWP_NOREPOSITION);
	}
	else
	{
		SetWindowPos(g_hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE|SWP_NOSIZE);
	}

	if(!soft_GetSurfaceFormat(g_pFrontBuffer, &g_ScreenFormat))
	{
		soft_Term();
		AddDebugMessage(0, "Unknown DirectDraw surface format.");
		return(RENDER_ERROR);
	}

	sb_Init2(&g_ObjectLinkBank, 0x10, 0x20, 0x80);
	soft_InitSubsystems();

	g_pStruct->m_Data34 = g_pStruct->m_Data34 / g_ScreenScaleX;
	g_pStruct->m_Data38 = g_pStruct->m_Data38 / g_ScreenScaleY;

	return(RENDER_OK);
}
