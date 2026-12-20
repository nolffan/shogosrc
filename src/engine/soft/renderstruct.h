// renderstruct.h -- the interface between the engine and a render DLL.
//
// Client.exe (0x442510) loads the render DLL, gets "RenderDLLSetup" and
// calls it with &g_RenderStruct (Client.exe 0x48c0d8). The engine fills
// the fields 0x00 .. 0x30 (0x44218c) before the call. RenderDLLSetup
// (soft.ren 0x10004440) fills the slots 0x50 .. 0xd4. Then the engine calls
// Init (0x50) with a RenderStructInit.
//
// This is a copy of src/engine/d3d/renderstruct.h with the soft.ren
// addresses of the slots (one header for the two at integration). soft.ren
// puts one empty function in 0x94 and 0xc0, and GetInfoFlags (0x100142a0)
// in 0xa0 and 0xbc (the linker folds identical functions).
//
// The offsets come from the code of Client.exe, d3d.ren and soft.ren. The names of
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

		// Client.exe 0x441970: gives the object of an attachment (the
		// draw of the objects of soft_display.cpp calls it).
		void*		(*ProcessAttachment)(void *pObject, void *pAttachment);	// 0x00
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
		int			(*Init)(RenderStructInit *pInit);							// 0x50 0x10004580
		void		(*Term)();												// 0x54 0x10004110
		void		(*SetSkyTextures)();										// 0x58 0x10014350 (the six sky box textures; the name is ours)
		void		(*BindTexture)(void *pTexture);							// 0x5c 0x10024fd0
		void		(*UnbindTexture)(void *pTexture);							// 0x60 0x10025620
		int			(*ReleaseTexture)(void *pTexture);						// 0x64 0x10025640 (?)
		int			(*SetMasterTexture)(void *pTexture);						// 0x68 0x10027c10 (?)
		void*		(*CreateContext)(void *pParams);							// 0x6c 0x10014390
		void		(*DeleteContext)(void *pContext);							// 0x70 0x10014280
		void		(*Clear)(RECT *pRect, DWORD flags);						// 0x74 0x10024000
		int			(*Start3D)();											// 0x78 0x100142b0
		int			(*End3D)();												// 0x7c 0x100142e0
		int			(*IsIn3D)();												// 0x80 0x10014310
		int			(*StartOptimized2D)();									// 0x84 0x10014320
		void		(*EndOptimized2D)();										// 0x88 0x10014330
		int			(*IsInOptimized2D)();										// 0x8c 0x10014340
		int			(*RenderScene)(void *pContext);							// 0x90 0x10023ec0
		void		(*RenderCommand)(int argc, char **argv);					// 0x94 0x10027c00
		void*		(*GetHook)(char *pName);									// 0x98 0x10003f70
		void		(*SwapBuffers)();										// 0x9c 0x10005770
		DWORD		(*GetInfoFlags)();										// 0xa0 0x100142a0
		DWORD		(*GetScreenFormat)();										// 0xa4 0x10005760 (?)
		void*		(*CreateSurface)(int width, int height);					// 0xa8 0x10004eb0
		void		(*DeleteSurface)(void *pSurface);							// 0xac 0x10005000
		void		(*GetSurfaceInfo)(void *pSurface, DWORD *pWidth, DWORD *pHeight, int *pPitch);	// 0xb0 0x10005040
		void*		(*LockSurface)(void *pSurface);							// 0xb4 0x10005070
		void		(*UnlockSurface)(void *pSurface);							// 0xb8 0x100050d0
		int			(*OptimizeSurface)(void *pSurface, DWORD transparentColor);	// 0xbc 0x100142a0
		void		(*UnoptimizeSurface)(void *pSurface);						// 0xc0 0x10027c00
		int			(*LockScreen)(int left, int top, int right, int bottom, void **pData, long *pPitch);	// 0xc4 0x10005100
		void		(*UnlockScreen)();										// 0xc8 0x100051d0
		void		(*BlitToScreen)(void *pParams);							// 0xcc 0x10005330
		void		(*MakeScreenShot)(char *pFilename);						// 0xd0 0x10005380
		void		(*ReadConsoleVariables)();								// 0xd4 0x10004ce0

		// Engine data after the slots. d3d.ren reads 0xdc (0x1000aea0) and
		// 0xe0 (0x1000d230: a pointer to the world (?)). Client.exe uses
		// fields up to 0x124.
		DWORD		m_DataD8;			// 0xd8
		DWORD		m_DataDC;			// 0xdc
		void		*m_pWorld;			// 0xe0 (?)
		DWORD		m_DataE4[17];		// 0xe4 .. 0x127
	};

#endif  // __RENDERSTRUCT_H__
