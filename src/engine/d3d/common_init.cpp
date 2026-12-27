// common_init.cpp -- the DLL interface (exports, Init, Term). 
//
// d3d.ren 0x1000f6c0 .. 0x10010150: 12 functions, 2704 bytes.
//
// The DLL interface: GetHook, Term, the mode enumeration callback,
// GetSupportedModes, FreeModeList, RenderDLLSetup, Init, and the device
// list helpers.
//
// Evidence: Its strings (0x1004a250 .. 0x1004a3xx: "nullrender", "Device:
// %s", "BACKBUFFER", "LPDIRECTDRAW", "windowed", "SysMem", ...) come
// before the console variable names. .data 0x100410f0 (the device list
// head) comes before the cvar values of common_stuff. The start
// 0x1000f6c0 is not certain (0x1000f6c0 can be the last function of
// common_draw).
//
// Related source: PH common_init.cpp; soft.ren 0x100040xx (the same
// layer)
//
// Functions (retail address, size, name):
//   0x1000f6c0    80  d3d_FreeDeviceList
//   0x1000f710    64  d3d_IsNullRender
//   0x1000f750    80  d3d_ListDevices
//   0x1000f7a0    80  d3d_GetHook (RenderStruct 0x98)
//   0x1000f7f0   256  d3d_TermDirectDraw
//   0x1000f8f0    80  d3d_Term (RenderStruct 0x54)
//   0x1000f940   208  d3d_GetSurfaceFormat (register entry 0x1000f948)
//   0x1000fa10   160  d3d_EnumModesCallback (callback)
//   0x1000fab0   240  GetSupportedModes (export 1)
//   0x1000fba0    48  FreeModeList (export 2)
//   0x1000fbd0   320  RenderDLLSetup (export 3)
//   0x1000fd10  1088  d3d_Init (RenderStruct 0x50)


// Includes...

#include <stdlib.h>
#include <string.h>
#include "d3d_state.h"

#define ASSERT(x)		// struct_bank.h needs it.
#include "../lib/StdLith/struct_bank.h"


// Defined in other files (to headers at integration)

int			d3d_EnumDevices();										// 0x1002a000 (gdenum.cpp)
void		Unknown58();											// 0x10032fa0 (worldtree.cpp)
void		d3d_BindTexture(void *pTexture);						// 0x10019ac0 (d3d_texture.cpp)
void		d3d_UnbindTexture(void *pTexture);						// 0x10019ae0 (d3d_texture.cpp)
int			d3d_ReleaseTexture(void *pTexture);						// 0x10019bd0 (d3d_texture.cpp)
int			d3d_SetMasterTexture(void *pTexture);					// 0x10019c10 (d3d_texture.cpp)
void*		d3d_CreateContext(void *pParams);						// 0x10014710 (d3d_init.cpp)
void		d3d_DeleteContext(void *pContext);						// 0x10014420 (d3d_init.cpp)
void		d3d_Clear(RECT *pRect, DWORD flags);					// 0x10011930 (d3d_draw.cpp)
int			d3d_Start3D();											// 0x10014660 (d3d_init.cpp)
int			d3d_End3D();											// 0x100146a0 (d3d_init.cpp)
int			d3d_IsIn3D();											// 0x100146e0 (d3d_init.cpp)
int			d3d_StartOptimized2D();									// 0x10015e10 (d3d_optimizedsurface.cpp)
void		d3d_EndOptimized2D();									// 0x10015ef0 (d3d_optimizedsurface.cpp)
int			d3d_IsInOptimized2D();									// 0x10015fb0 (d3d_optimizedsurface.cpp)
int			d3d_OptimizeSurface(void *pSurface, DWORD transparentColor);	// 0x100159b0 (d3d_optimizedsurface.cpp)
void		d3d_UnoptimizeSurface(void *pSurface);					// 0x10015930 (d3d_optimizedsurface.cpp)
int			d3d_RenderScene(void *pContext);						// 0x10011c50 (d3d_draw.cpp)
void		d3d_RenderCommand(int argc, char **argv);				// 0x10014530 (d3d_init.cpp)
void		d3d_SwapBuffers();										// 0x10016a50 (d3d_surface.cpp)
DWORD		d3d_GetInfoFlags();										// 0x10014650 (d3d_init.cpp)
DWORD		d3d_GetScreenFormat();									// 0x10016a40 (d3d_surface.cpp)
void*		d3d_CreateSurface(int width, int height);				// 0x10016330 (d3d_surface.cpp)
void		d3d_DeleteSurface(void *pSurface);						// 0x10016460 (d3d_surface.cpp)
void		d3d_GetSurfaceInfo(void *pSurface, DWORD *pWidth, DWORD *pHeight, int *pPitch);	// 0x10016490 (d3d_surface.cpp)
void*		d3d_LockSurface(void *pSurface);						// 0x100164c0 (d3d_surface.cpp)
void		d3d_UnlockSurface(void *pSurface);						// 0x10016510 (d3d_surface.cpp)
int			d3d_LockScreen(int left, int top, int right, int bottom, void **pData, long *pPitch);	// 0x10016530 (d3d_surface.cpp)
void		d3d_UnlockScreen();										// 0x100165d0 (d3d_surface.cpp)
void		d3d_BlitToScreen(void *pParams);						// 0x10016710 (d3d_surface.cpp)
void		d3d_MakeScreenShot(char *pFilename);					// 0x10016760 (d3d_surface.cpp)


// Prototypes...

int			d3d_Init(RenderStructInit *pInit);						// 0x1000fd10


// Defines...

#define RENDER_OK			0
#define RENDER_ERROR		1
#define RENDER_NODEVICES	10		// d3d_EnumDevices found no device.


// Globals...
//
// .data: the device list head (0x100410f0).
//
// .bss 0x10045a90 .. 0x10045acb (padded to 0x10045acf: the .bss of each
// object is a multiple of 16 bytes). icl puts .bss in the reverse order
// of definition, so the globals are here from the high address to the
// low address. The render-state flags after it (0x10045ad0 ..
// 0x10045b13) are in common_stuff.cpp. d3d_Init sets the "Set" flags to
// 0: then the code that uses each console variable (d3d_init.cpp,
// d3d_draw.cpp) sets it again.

DECLARE_DLINK(g_Devices);								// 0x100410f0 (.data)

LPDIRECTDRAW4			g_pDirectDraw;					// 0x10045ac8
LPDIRECTDRAWSURFACE4	g_pWindowPrimary;				// 0x10045ac4 (the primary surface in a window)
LPDIRECTDRAWSURFACE4	g_pFrontBuffer;					// 0x10045ac0
LPDIRECTDRAWSURFACE4	g_pBackBuffer;					// 0x10045abc
LPDIRECTDRAWSURFACE4	g_pZBuffer;						// 0x10045ab8
LPDIRECTDRAWCOLORCONTROL	g_pColorControl;			// 0x10045ab4
StructBank				g_ObjectLinkBank;				// 0x10045a98
RMode					*g_pModeList;					// 0x10045a94
D3DDeviceInfo			*g_pEnumDevice;					// 0x10045a90


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FreeDeviceList   [0x1000f6c0]
//
//	PURPOSE:	Frees the device list that d3d_EnumDevices made.
// ----------------------------------------------------------------------- //

void d3d_FreeDeviceList()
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
//	ROUTINE:	d3d_IsNullRender   [0x1000f710]
//
//	PURPOSE:	Returns TRUE if the console variable "nullrender" is set.
// ----------------------------------------------------------------------- //

BOOL d3d_IsNullRender()
{
	return(g_pStruct->GetParameterValueFloat(g_pStruct->GetParameter("nullrender")) != 0.0f);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ListDevices   [0x1000f750]
//
//	PURPOSE:	Prints the names of the devices (the LISTDEVICES command).
// ----------------------------------------------------------------------- //

void d3d_ListDevices()
{
	DLink *pCur;

	for(pCur=g_Devices.m_pPrev; pCur != &g_Devices; pCur=pCur->m_pPrev)
	{
		g_pStruct->ConsolePrint("Device: %s", ((D3DDeviceInfo*)pCur->m_pData)->m_Name);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetHook   [0x1000f7a0]
//
//	PURPOSE:	Gives the engine a DirectDraw object by its name.
//
// The two orders of the tests give the same code. This order puts the
// strings in the retail order (.data1: "BACKBUFFER" 0x1004a280, then
// "LPDIRECTDRAW" 0x1004a290): icl writes them in the reverse order.
// ----------------------------------------------------------------------- //

void* d3d_GetHook(char *pHook)
{
#ifdef LITHTECH_MODERN
	// M-7: on a 32-bit screen the movies get stand-ins.
	void *pModernHook = d3dm_GetHook(pHook);
	if(pModernHook)
		return(pModernHook);

#endif
	if(strcmp(pHook, "LPDIRECTDRAW") == 0)
		return(g_pDirectDraw);
	else if(strcmp(pHook, "BACKBUFFER") == 0)
		return(g_pBackBuffer);
	else
		return(NULL);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TermDirectDraw   [0x1000f7f0]
//
//	PURPOSE:	Releases Direct3D, the surfaces and DirectDraw.
// ----------------------------------------------------------------------- //

void d3d_TermDirectDraw()
{
#ifdef LITHTECH_MODERN
	d3dm_Term();
#endif
	ShowCursor(TRUE);
	d3d_TermD3D();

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
//	ROUTINE:	d3d_Term   [0x1000f8f0]
// ----------------------------------------------------------------------- //

void d3d_Term()
{
	d3d_FreeDeviceList();
	d3d_TermSubsystems();
	d3d_TermDirectDraw();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetSurfaceFormat   [0x1000f940]
//
//	PURPOSE:	Finds the 16-bit format of a surface: 1 for 5-5-5, 0 for
//				5-6-5. Returns FALSE for other formats.
//
// NEAR: retail gets the stack address for the call with "lea" before
// "add esp,-N". Ours gets it after the add, with "mov reg,N; add reg,esp".
// This is the same in about 15 functions of d3d.ren; see
// GetSupportedModes. No source form or icl option changes it.
// ----------------------------------------------------------------------- //

BOOL d3d_GetSurfaceFormat(LPDIRECTDRAWSURFACE4 pSurface, DWORD *pFormat)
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
//	ROUTINE:	d3d_EnumModesCallback   [0x1000fa10]
//
//	PURPOSE:	Adds a 16-bit display mode of g_pEnumDevice to the mode
//				list.
// ----------------------------------------------------------------------- //

static HRESULT WINAPI d3d_EnumModesCallback(LPDDSURFACEDESC2 pDesc, LPVOID pUser)
{
	RMode *pMode;

	if(pDesc->ddpfPixelFormat.dwRGBBitCount == 16)
	{
		pMode = (RMode*)malloc(sizeof(RMode));
		if(pMode)
		{
			pMode->m_bHardware = TRUE;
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
//	ROUTINE:	GetSupportedModes   [0x1000fab0]
//
//	PURPOSE:	Makes the list of the 16-bit modes of all the devices.
//
// NEAR: retail gives &pDD4 to QueryInterface with "lea eax,[esp+0x14];
// push eax". Ours makes the address with "mov edx,0x20; add edx,esp" in
// a slot that "add esp,-0xc" makes. The same difference is in
// CBaseCounter::CountTicks and in d3d_init.cpp. No /O, /G or /Q option
// of icl 2.4 changes it (tried: /O2, /Ox, /Ot, /Oi, /G3 .. /G6, /GB).
// ----------------------------------------------------------------------- //

extern "C" RMode* GetSupportedModes()
{
	DLink *pCur;
	D3DDeviceInfo *pDevice;
	LPDIRECTDRAW4 pDD4;
	LPDIRECTDRAW pDD;

	g_pModeList = NULL;
	d3d_EnumDevices();

	for(pCur=g_Devices.m_pNext; pCur != &g_Devices; pCur=pCur->m_pNext)
	{
		pDevice = (D3DDeviceInfo*)pCur->m_pData;

		if(DirectDrawCreate(pDevice->m_pDriverGUID, &pDD, NULL) == DD_OK)
		{
			if(pDD->QueryInterface(IID_IDirectDraw4, (LPVOID*)&pDD4) == DD_OK)
			{
				g_pEnumDevice = pDevice;
#ifdef LITHTECH_MODERN
				// M-5: modern resolutions in 32 bits.
				pDD4->EnumDisplayModes(0, NULL, NULL, d3dm_EnumModesCallback);
				d3dm_EndDeviceModes();
#else
				pDD4->EnumDisplayModes(0, NULL, NULL, d3d_EnumModesCallback);
#endif
				pDD4->Release();
			}

			pDD->Release();
		}
	}

	d3d_FreeDeviceList();
	return(g_pModeList);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	FreeModeList   [0x1000fba0]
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
//	ROUTINE:	RenderDLLSetup   [0x1000fbd0]
//
//	PURPOSE:	Keeps the engine's RenderStruct and fills its functions.
// ----------------------------------------------------------------------- //

extern "C" void RenderDLLSetup(RenderStruct *pStruct)
{
	g_pStruct = pStruct;

	pStruct->Init = d3d_Init;
	pStruct->Term = d3d_Term;
	pStruct->BindTexture = d3d_BindTexture;
	pStruct->UnbindTexture = d3d_UnbindTexture;
	pStruct->SetMasterTexture = d3d_SetMasterTexture;
	pStruct->CreateContext = d3d_CreateContext;
	pStruct->DeleteContext = d3d_DeleteContext;
	pStruct->Clear = d3d_Clear;
	pStruct->Start3D = d3d_Start3D;
	pStruct->End3D = d3d_End3D;
	pStruct->IsIn3D = d3d_IsIn3D;
	pStruct->StartOptimized2D = d3d_StartOptimized2D;
	pStruct->EndOptimized2D = d3d_EndOptimized2D;
	pStruct->IsInOptimized2D = d3d_IsInOptimized2D;
	pStruct->OptimizeSurface = d3d_OptimizeSurface;
	pStruct->UnoptimizeSurface = d3d_UnoptimizeSurface;
	pStruct->RenderScene = d3d_RenderScene;
	pStruct->RenderCommand = d3d_RenderCommand;
	pStruct->GetHook = d3d_GetHook;
	pStruct->SwapBuffers = d3d_SwapBuffers;
	pStruct->GetInfoFlags = d3d_GetInfoFlags;
	pStruct->GetScreenFormat = d3d_GetScreenFormat;
	pStruct->CreateSurface = d3d_CreateSurface;
	pStruct->DeleteSurface = d3d_DeleteSurface;
	pStruct->GetSurfaceInfo = d3d_GetSurfaceInfo;
	pStruct->LockSurface = d3d_LockSurface;
	pStruct->UnlockSurface = d3d_UnlockSurface;
	pStruct->LockScreen = d3d_LockScreen;
	pStruct->UnlockScreen = d3d_UnlockScreen;
	pStruct->MakeScreenShot = d3d_MakeScreenShot;
	pStruct->ReleaseTexture = d3d_ReleaseTexture;
	pStruct->Unknown58 = Unknown58;
	pStruct->ReadConsoleVariables = ReadConsoleVariables;
	pStruct->BlitToScreen = d3d_BlitToScreen;
#ifdef LITHTECH_MODERN
	d3dm_SetupPerf(pStruct);
#endif
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FindDevice
//
//	PURPOSE:	Finds a device by its name (the case is not important).
//				icl puts it inline in d3d_Init: it has no address.
// ----------------------------------------------------------------------- //

static D3DDeviceInfo* d3d_FindDevice(char *pName)
{
	char deviceName[100], testName[100];
	DLink *pCur;
	D3DDeviceInfo *pTest, *pRet;

	pRet = NULL;
	strncpy(deviceName, pName, sizeof(deviceName));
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
			pRet = pTest;
			break;
		}
	}

	return(pRet);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_Init   [0x1000fd10]
//
//	PURPOSE:	Starts the renderer: reads the console variables, finds
//				the device that the mode names (or the first device
//				that starts), and sets up the window.
//
// NEAR: the same blocks, 48 bytes more. Retail keeps the addresses of
// the two name buffers of d3d_FindDevice in two frame slots; ours keeps
// one in esi. The order of the stores after the "SysMem" conversion is
// different, and the jump from the end of the name search is not the
// same. d3d_IsNullRender stays a call in retail; icl puts it inline in
// ours.
// ----------------------------------------------------------------------- //

int d3d_Init(RenderStructInit *pInit)
{
	char *pModeDevice, *pStr;
	DLink *pCur;
	D3DDeviceInfo *pDevice, *pFound, *pTest;
	RECT wndRect, rect;

	AddConsoleVariables();
	ReadConsoleVariables();

	pStr = g_pStruct->GetParameterValueString(g_pStruct->GetParameter("windowed"));
	g_bWindowed = pStr ? ((atoi(pStr) == 1) ? TRUE : FALSE) : FALSE;

	g_bSysMem = (DWORD)g_pStruct->GetParameterValueFloat(g_pStruct->GetParameter("SysMem"));

	g_ScreenScaleX = g_ScreenScaleY = 1;
#ifdef LITHTECH_MODERN
	// M-5: the mode's bit depth (32 by default), not always 16.
	g_ScreenBitDepth = d3dm_GetBitDepth(pInit);
#else
	g_ScreenBitDepth = 16;
#endif
	g_bNoLightmaps = 0;
	g_SurfaceMemFlag = DDSCAPS_VIDEOMEMORY;
	g_hWnd = pInit->m_hWnd;
	g_ScreenWidth = pInit->m_Mode.m_Width;
	g_ScreenHeight = pInit->m_Mode.m_Height;

	if(!d3d_EnumDevices())
		return(RENDER_NODEVICES);

	// Use the device that the mode names.
	pDevice = NULL;
	pModeDevice = pInit->m_Mode.m_InternalName;
	if(pModeDevice[0] != 0)
	{
		pFound = d3d_FindDevice(pModeDevice);
		if(pFound)
		{
			if(d3d_InitDevice(pFound, pInit))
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
			if(d3d_InitDevice(pTest, pInit))
			{
				pDevice = pTest;
				break;
			}
		}
	}

	if(!pDevice)
	{
		d3d_Term();
		AddDebugMessage(0, "Can't find any d3d devices to use!");
		return(RENDER_ERROR);
	}

	strncpy(pModeDevice, pDevice->m_Name, sizeof(pInit->m_Mode.m_InternalName)-1);
	strncpy(pInit->m_Mode.m_Description, pDevice->m_Desc, sizeof(pInit->m_Mode.m_Description)-1);
	AddDebugMessage(0, "Using Direct3D Device %s", pDevice->m_Name);

	g_bBilinearSet = g_bDitherSet = g_bMipmapBiasSet = g_bFogSet = g_bGammaSet = g_bWarbleScaleSet = 0;
	g_nFramesDrawn = 0;

#ifdef LITHTECH_MODERN
	// M-6: a window with a frame, a borderless window, or full screen.
	if(!d3d_IsNullRender())
		d3dm_PlaceWindow(pInit);
	else
#endif
	if(g_bWindowed || d3d_IsNullRender())
	{
		// Center the window on the desktop.
		GetWindowRect(GetDesktopWindow(), &wndRect);

		// RETAIL BUG: the top uses the width of the desktop and the width
		// of the mode (not the heights). The window is not at the vertical
		// center of the desktop.
		rect.left = ((wndRect.right - wndRect.left) - pInit->m_Mode.m_Width) / 2;
		rect.top = ((wndRect.right - wndRect.left) - pInit->m_Mode.m_Width) / 2;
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

#ifdef LITHTECH_MODERN
	// M-7: a 32-bit screen is also good.
	if(!d3d_GetSurfaceFormat(g_pFrontBuffer, &g_ScreenFormat) && !d3dm_InitScreen())
#else
	if(!d3d_GetSurfaceFormat(g_pFrontBuffer, &g_ScreenFormat))
#endif
	{
		d3d_Term();
		AddDebugMessage(0, "Unknown DirectDraw surface format.");
		return(RENDER_ERROR);
	}

	sb_Init2(&g_ObjectLinkBank, 0x10, 0x20, 0x80);
	d3d_InitSubsystems();

	g_pStruct->m_Data34 = g_pStruct->m_Data34 / g_ScreenScaleX;
	g_pStruct->m_Data38 = g_pStruct->m_Data38 / g_ScreenScaleY;

	return(RENDER_OK);
}
