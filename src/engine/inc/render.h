//------------------------------------------------------------------
//
//	FILE	  : render.h
//
//	PURPOSE	  : The engine side of the interface between Client.exe
//              and a render DLL: RenderStruct as Client.exe sees it
//              (g_RenderStruct, render.cpp).
//
//	NOTE	  : Ours. d3d.ren has its own copy (d3d/renderstruct.h,
//              soft/renderstruct.h). The engine copy is different in
//              two places, from the Client.exe code:
//              - The struct is 0x108 bytes, not 0x128.
//              - IsIn3D, OptimizeSurface and LockScreen return a byte.
//              The engine files include this header, not the copy of
//              a render DLL.
//
//------------------------------------------------------------------

#ifndef __RENDER_H__
#define __RENDER_H__


	#include <windows.h>
	#include "basedefs_de.h"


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
		// Returns a byte (Client 0x407676: test al,al).
		DBOOL		(*IsIn3D)();												// 0x80 0x100146e0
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
		// Returns a byte (Client 0x40b97a: neg al).
		DBOOL		(*OptimizeSurface)(void *pSurface, DWORD transparentColor);	// 0xbc 0x100159b0
		void		(*UnoptimizeSurface)(void *pSurface);						// 0xc0 0x10015930
		// Returns a byte (Client 0x40ae8b, 0x463e4c: test al,al).
		DBOOL		(*LockScreen)(int left, int top, int right, int bottom, void **pData, long *pPitch);	// 0xc4 0x10016530
		void		(*UnlockScreen)();										// 0xc8 0x100165d0
		void		(*BlitToScreen)(void *pParams);							// 0xcc 0x10016710
		void		(*MakeScreenShot)(char *pFilename);						// 0xd0 0x10016760
		void		(*ReadConsoleVariables)();								// 0xd4 0x100102f0

		// Engine data after the slots. d3d.ren reads 0xdc (0x1000aea0) and
		// 0xe0 (0x1000d230). 0xdc is the environment map
		// (consolecommands.cpp); 0xe0 starts the global pan textures
		// (clientde_impl.cpp RENDER_GLOBALPANS).
		DWORD		m_DataD8;			// 0xd8
		DWORD		m_DataDC;			// 0xdc
		void		*m_pWorld;			// 0xe0 (?)
		DWORD		m_DataE4[9];		// 0xe4 .. 0x107
	};

	// Client.exe clears 0x42 dwords (Client 0x442177), and g_hRenderDLL
	// (Client 0x48c1e0) follows g_RenderStruct (Client 0x48c0d8).
	typedef char __check_RenderStruct[(sizeof(RenderStruct) == 0x108) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// render.cpp (the 3.x names where 3.x has the function).
	// ---------------------------------------------------------------- //

	class CClientMgr;
	class LTObject;
	class Attachment;
	struct TextureData;		// dtxmgr.h
	struct FileData;		// the record of a file of the client file manager


	// A texture that the engine shares between its users (the 3.x
	// name). 0x24 bytes: the bank at CClientMgr+0xc94 (Client
	// 0x40eca2).
	class SharedTexture
	{
	public:
		DDWORD			m_Flags;			// +0x00 ST_ flags (Client 0x402108)
		TextureData		*m_pEngineData;		// +0x04 the system memory copy (Client 0x442214)
		void			*m_pRenderData;		// +0x08 the renderer's texture (Client 0x401fce, 0x442464)
		DLink			m_Link;				// +0x0c in CClientMgr::m_List_0xa50 (Client 0x402020)
		DDWORD			m_Unknown_0x18[2];	// +0x18 not known
		FileData		*m_pFile;			// +0x20 (Client 0x402048, 0x4422a6)
	};

	typedef char __check_SharedTexture[(sizeof(SharedTexture) == 0x24) ? 1 : -1];

	// SharedTexture::m_Flags.
	#define ST_TAGGED			1


	// The system memory cache of the texture data (the 3.x name).
	struct SysCache
	{
		DDWORD			m_MaxMem;			// +0x00 (Client 0x442908)
		DDWORD			m_CurMem;			// +0x04
		DList			m_List;				// +0x08 most recently used first
	};

	// Client 0x48bf18.
	extern SysCache g_SysCache;

	// The render struct of the engine. Client 0x48c0d8.
	extern RenderStruct g_RenderStruct;

	// Clears the render struct and sets the engine functions (all of
	// it when bFullClear is TRUE). Client 0x442170.
	void		r_InitRenderStruct(BOOL bFullClear);

	// Loads the render DLL of the mode and starts it. Client 0x442510.
	DRESULT		r_InitRender(CClientMgr *pClientMgr, RMode *pMode);

	// Stops the render DLL. surfaceHandling: 0, 1 or 2 (what happens
	// to the surfaces of the client). Client 0x442910.
	DRESULT		r_TermRender(CClientMgr *pClientMgr, int surfaceHandling);

	// Client 0x442a40, 0x442a60.
	void		r_BindTexture(SharedTexture *pTexture);
	void		r_UnbindTexture(SharedTexture *pTexture);

	// Moves and turns the child of an attachment to its parent.
	// Client 0x441970.
	LTObject*	r_ProcessAttachment(LTObject *pParent, Attachment *pAttachment);


#endif  // __RENDER_H__
