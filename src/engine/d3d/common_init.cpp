// common_init.cpp -- the DLL interface (exports, Init, Term). PARTLY WRITTEN.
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
// Functions (retail address, size, probable name):
//   0x1000f6c0    80  ?
//   0x1000f710    64  ?
//   0x1000f750    80  ?
//   0x1000f7a0    80  GetHook (d3d_GetHook)
//   0x1000f7f0   256  ?
//   0x1000f8f0    80  d3d_Term
//   0x1000f940   208  ?
//   0x1000fa10   160  EnumDisplayModesCallback (callback)
//   0x1000fab0   240  GetSupportedModes (export 1)
//   0x1000fba0    48  FreeModeList (export 2)
//   0x1000fbd0   320  RenderDLLSetup (export 3)
//   0x1000fd10  1088  d3d_Init
//
// Written: GetHook, FreeModeList, RenderDLLSetup. The rest is not
// written yet.


// Includes...

#include <stdlib.h>
#include <string.h>
#include "d3d_state.h"


// Defined in other files (to headers at integration)

void		d3d_Term();												// 0x1000f8f0 (this file, not written)
int			d3d_Init(RenderStructInit *pInit);						// 0x1000fd10 (this file, not written)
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
void		ReadConsoleVariables();									// 0x100102f0 (common_stuff.cpp)


// Globals...
//
// .bss 0x10045a90 .. 0x10045b13 is probably this file's .bss (it is between
// the .bss of common_draw and of common_stuff). icl puts .bss in the
// reverse order of definition. The users of 0x10045ab4 .. 0x10045b10 are
// mostly in d3d_init.cpp: it can be one structure. Only the globals that
// the written functions use are here now.

LPDIRECTDRAW4			g_pDirectDraw = NULL;		// 0x10045ac8
LPDIRECTDRAWSURFACE4	g_pZBuffer = NULL;			// 0x10045ac4 (?)
LPDIRECTDRAWSURFACE4	g_pFrontBuffer = NULL;		// 0x10045ac0 (?)
LPDIRECTDRAWSURFACE4	g_pBackBuffer = NULL;		// 0x10045abc


// Functions...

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
	if(strcmp(pHook, "LPDIRECTDRAW") == 0)
		return(g_pDirectDraw);
	else if(strcmp(pHook, "BACKBUFFER") == 0)
		return(g_pBackBuffer);
	else
		return(NULL);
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
}

// STUBS for the link test only. Remove each one when its function is
// written. They are not retail code.

extern "C" RMode* GetSupportedModes() {return(NULL);}			// 0x1000fab0
void d3d_Term() {}											// 0x1000f8f0
int d3d_Init(RenderStructInit *pInit) {return(0);}				// 0x1000fd10
