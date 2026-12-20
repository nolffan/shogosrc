// renderstruct.h -- the interface between the engine and a render DLL.
//
// Client.exe (0x442510) loads the render DLL, gets "RenderDLLSetup" and
// calls it with &g_RenderStruct (Client.exe 0x48c0d8). The engine fills
// the fields 0x00 .. 0x30 (0x44218c) before the call. RenderDLLSetup
// (d3d.ren 0x1000fbd0) fills the slots 0x50 .. 0xd4. Then the engine calls
// Init (0x50) with a RenderStructInit.
//
// The offsets come from the code of Client.exe and d3d.ren. The names of
// the slots come from what each function does; NOLF and PH have a
// different (later) RenderStruct. A name with "(?)" is not certain.

#ifndef __RENDERSTRUCT_H__
#define __RENDERSTRUCT_H__

	#include <windows.h>
	#include "../../Shogo/AppHeaders/basedefs_de.h"


	// The argument of Init (0x1a8 bytes). Client.exe gives the mode that
	// the user selected and the main window. There is no version field.
	struct RenderStructInit
	{
		RMode		m_Mode;			// 0x000 (0x1a4 bytes)
		HWND		m_hWnd;			// 0x1a4
	};


	// A console variable of the engine (Client.exe gives the handle only).
	typedef void* HRENDERVAR;


	struct RenderStruct
	{
		// Engine functions (Client.exe fills them at 0x44218c).

		// Client.exe 0x441970: gets the texture data of a shared texture (?).
		void*		(*GetSharedTexture)(void *pTexture);						// 0x00
		// Client.exe 0x442210: makes the texture data of a texture ready (?).
		void*		(*GetTexture)(void *pTexture, DBOOL bFlag);				// 0x04
		// Client.exe 0x442440: frees the texture data (?).
		void		(*FreeTexture)(void *pTexture);							// 0x08
		// Client.exe 0x442460: returns pTexture->0x08.
		void*		(*GetTextureData)(void *pTexture);						// 0x0c
		// Client.exe 0x442470: returns pTexture + 0x18.
		void*		(*GetTextureRect)(void *pTexture);						// 0x10
		// Client.exe 0x442480: returns the render data of a texture (+0x0c).
		void*		(*GetTextureRenderData)(void *pTexture);					// 0x14
		// Client.exe 0x442490: sets the render data of a texture (+0x0c).
		void		(*SetTextureRenderData)(void *pTexture, void *pData);		// 0x18
		// Client.exe 0x4424a0: runs a console string.
		void		(*RunConsoleString)(char *pString);						// 0x1c
		// Client.exe 0x4424c0: prints to the console.
		void		(*ConsolePrint)(char *pMsg, ...);							// 0x20
		// Client.exe 0x408c20: finds a console variable (NULL if not set).
		HRENDERVAR	(*GetParameter)(char *pName);								// 0x24
		// Client.exe 0x4424f0
		float		(*GetParameterValueFloat)(HRENDERVAR hVar);				// 0x28
		// Client.exe 0x408c40
		char*		(*GetParameterValueString)(HRENDERVAR hVar);				// 0x2c
		// Client.exe 0x402a70: an empty function.
		void		(*Unused30)();											// 0x30

		// Data.
		DWORD		m_Data34;			// 0x34: Init writes it.
		DWORD		m_Data38;			// 0x38
		DWORD		m_Data3C;			// 0x3c
		DWORD		m_nTrisDrawn;		// 0x40: RenderScene writes it (?).
		DWORD		m_nPolysDrawn;		// 0x44: RenderScene writes it (?).
		DWORD		m_Data48;			// 0x48: used by the lightmap paging.
		DWORD		m_Data4C;			// 0x4c: used by the texture code.

		// Render DLL functions (RenderDLLSetup fills them).
		int			(*Init)(RenderStructInit *pInit);							// 0x50 0x1000fd10
		void		(*Term)();												// 0x54 0x1000f8f0
		void		(*Unknown58)();											// 0x58 0x10032fa0 (empty)
		void		(*BindTexture)(void *pTexture);							// 0x5c 0x10019ac0
		void		(*UnbindTexture)(void *pTexture);							// 0x60 0x10019ae0
		int			(*ReleaseTexture)(void *pTexture);						// 0x64 0x10019bd0 (?)
		int			(*SetMasterTexture)(void *pTexture);						// 0x68 0x10019c10 (?)
		void*		(*CreateContext)(void *pParams);							// 0x6c 0x10014710
		void		(*DeleteContext)(void *pContext);							// 0x70 0x10014420
		void		(*Clear)(RECT *pRect, DWORD flags);						// 0x74 0x10011930
		int			(*Start3D)();											// 0x78 0x10014660
		int			(*End3D)();												// 0x7c 0x100146a0
		int			(*IsIn3D)();												// 0x80 0x100146e0
		int			(*StartOptimized2D)();									// 0x84 0x10015e10
		void		(*EndOptimized2D)();										// 0x88 0x10015ef0
		int			(*IsInOptimized2D)();										// 0x8c 0x10015fb0
		int			(*RenderScene)(void *pContext);							// 0x90 0x10011c50
		void		(*RenderCommand)(int argc, char **argv);					// 0x94 0x10014530
		void*		(*GetHook)(char *pName);									// 0x98 0x1000f7a0
		void		(*SwapBuffers)();										// 0x9c 0x10016a50
		DWORD		(*GetInfoFlags)();										// 0xa0 0x10014650
		DWORD		(*GetScreenFormat)();										// 0xa4 0x10016a40 (?)
		void*		(*CreateSurface)(int width, int height);					// 0xa8 0x10016330
		void		(*DeleteSurface)(void *pSurface);							// 0xac 0x10016460
		void		(*GetSurfaceInfo)(void *pSurface, DWORD *pWidth, DWORD *pHeight, int *pPitch);	// 0xb0 0x10016490
		void*		(*LockSurface)(void *pSurface);							// 0xb4 0x100164c0
		void		(*UnlockSurface)(void *pSurface);							// 0xb8 0x10016510
		int			(*OptimizeSurface)(void *pSurface, DWORD transparentColor);	// 0xbc 0x100159b0
		void		(*UnoptimizeSurface)(void *pSurface);						// 0xc0 0x10015930
		int			(*LockScreen)(int left, int top, int right, int bottom, void **pData, long *pPitch);	// 0xc4 0x10016530
		void		(*UnlockScreen)();										// 0xc8 0x100165d0
		void		(*BlitToScreen)(void *pParams);							// 0xcc 0x10016710
		void		(*MakeScreenShot)(char *pFilename);						// 0xd0 0x10016760
		void		(*ReadConsoleVariables)();								// 0xd4 0x100102f0

		// Engine data after the slots. d3d.ren reads 0xdc (0x1000aea0) and
		// 0xe0 (0x1000d230: a pointer to the world (?)). Client.exe uses
		// fields up to 0x124.
		DWORD		m_DataD8;			// 0xd8
		DWORD		m_DataDC;			// 0xdc
		void		*m_pWorld;			// 0xe0 (?)
		DWORD		m_DataE4[17];		// 0xe4 .. 0x127
	};

#endif  // __RENDERSTRUCT_H__
