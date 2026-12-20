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
// Functions (retail address, size, probable name; "*" = written):
// * 0x10003ee0    80  FreeDeviceList
// * 0x10003f30    64  IsNullRender
// * 0x10003f70   144  GetHook (RenderStruct 0x98)
//   0x10004000   272  TermDirectDraw (the csv row 0x100040c7 is inside it)
//   0x10004110    80  Term (RenderStruct 0x54)
//   0x10004160   224  GetSurfaceFormat (register entry 0x10004168)
//   0x10004240   176  EnumModesCallback (callback)
//   0x100042f0   288  GetSupportedModes (export)
// * 0x10004410    48  FreeModeList (export)
// * 0x10004440   320  RenderDLLSetup (export)
//   0x10004580  1472  Init (RenderStruct 0x50)


// Includes...

#include <stdlib.h>
#include <string.h>
#include "common_stuff.h"


// Defined in other files (to headers at integration)
//
// The functions that RenderDLLSetup gives to the engine. The files that
// own them have link stubs (not retail code) until they are written.

void		soft_Term();											// 0x10004110 (this file, not written)
int			soft_Init(RenderStructInit *pInit);						// 0x10004580 (this file, not written)
void		Unknown58(struct SoftUnknown58 *pData);				// 0x10014350 (soft_context.cpp)
void		soft_BindTexture(void *pTexture);						// 0x10024fd0 (soft_texture.cpp)
void		soft_UnbindTexture(void *pTexture);						// 0x10025620 (soft_texture.cpp)
int			soft_ReleaseTexture(void *pTexture);					// 0x10025640 (soft_texture.cpp)
BOOL		wt_ReturnTrue(struct WorldPortal *pPortal);				// 0x10027c10 (worldtree.cpp; ICF: also SetMasterTexture)
void*		soft_CreateContext(void *pParams);						// 0x10014390 (soft_context.cpp)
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


// Globals...
//
// The other globals of this file (.bss 0x1003b978 .. 0x1003bb5f, shared
// with soft_display.cpp (?)) are not written yet.

DECLARE_DLINK(g_Devices);								// 0x100370e0 (.data)

LPDIRECTDRAW4			g_pDirectDraw;					// 0x1003b99c (?)
LPDIRECTDRAWSURFACE4	g_pBackBuffer;					// 0x1003b9a8 (?)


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
// ----------------------------------------------------------------------- //

BOOL soft_IsNullRender()
{
	return(g_pStruct->GetParameterValueFloat(g_pStruct->GetParameter("nullrender")) != 0.0f);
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
//	ROUTINE:	GetSupportedModes   [0x100042f0]
//
// LINK STUB (not retail code): the export must exist for the link.
// ----------------------------------------------------------------------- //

extern "C" RMode* GetSupportedModes()
{
	return(NULL);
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
	pStruct->CreateContext = soft_CreateContext;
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
	pStruct->Unknown58 = (void (*)())Unknown58;
	pStruct->ReadConsoleVariables = ReadConsoleVariables;
	pStruct->BlitToScreen = soft_BlitToScreen;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_Term, soft_Init   [0x10004110, 0x10004580]
//
// LINK STUBS (not retail code). Remove each stub when its function is
// written.
// ----------------------------------------------------------------------- //

void soft_Term() {}
int soft_Init(RenderStructInit *pInit) {return(0);}
