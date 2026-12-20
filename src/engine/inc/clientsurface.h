//------------------------------------------------------------------
//
//	FILE	  : clientsurface.h
//
//	PURPOSE	  : The surfaces of ClientDE (client/clientde_impl.cpp,
//              Client 0x40ab80..0x40d900) and the 2D clip and warp
//              functions (client/interface_helpers.cpp, Client
//              0x42e1a0..0x42f0d0).
//
//	NOTE	  : Ours. The cis_ and cr_ names are from LithTech 3.x
//              where they agree. A surface is a buffer of the renderer
//              (16-bit pixels): the functions lock the buffer and draw
//              into it with the CPU.
//
//------------------------------------------------------------------

#ifndef __CLIENTSURFACE_H__
#define __CLIENTSURFACE_H__


	#include "bdefs.h"
	#include "GoodLinkList.h"


	struct RenderStruct;	// render.h
	struct LoadedBitmap;	// load_pcx.h


	// CisSurface::m_Flags.
	#define CISF_OPTIMIZED		(1<<1)		// OptimizeSurface (Client 0x40b8fa)
	#define CISF_BACKUP555		(1<<2)		// The backup has 5-5-5 pixels (Client 0x40d838)


	// The surface record. 0x28 bytes: sb_Init(&g_SurfaceBank, 0x28, 10)
	// (Client 0x40b528). The surfaces are in the list g_Surfaces
	// (clientde_impl.cpp). An HSURFACE is a CisSurface*.
	struct CisSurface : public CGLLNode		// +0x00 m_pGPrev, +0x04 m_pGNext
	{
						CisSurface() {}

		DWORD			*m_pBackup;			// +0x08 the pixels when the renderer is away
		void			*m_hBuffer;			// +0x0c the buffer of the renderer
		DDWORD			m_Width;			// +0x10
		DDWORD			m_Height;			// +0x14
		DDWORD			m_Pitch;			// +0x18 in pixels
		DDWORD			m_Flags;			// +0x1c CISF_
		HDECOLOR		m_TransparentColor;	// +0x20 (OptimizeSurface)
		void			*m_pUserData;		// +0x24
	};

	typedef char __check_CisSurface[(sizeof(CisSurface) == 0x28) ? 1 : -1];


	// The destination point of cr_ClipRect. Note: cr_ClipRect writes a
	// whole DRect into it (the callers give a DRect).
	struct CisPoint
	{
		int x, y;
	};


	// clientde_impl.cpp.
	extern CisSurface	g_ScreenSurface;		// Client 0x48a730
	extern RenderStruct	*g_pCisRender;			// Client 0x48a870
	extern D_WORD		g_TransparentColor16;	// Client 0x48a72c
	extern D_WORD		g_FillColor16;			// Client 0x48a85a

	CisSurface*	cis_CreateSurface(DDWORD width, DDWORD height);		// Client 0x40ac50
	CisSurface*	cis_CreateSurfaceFromBitmap(LoadedBitmap *pBitmap);	// Client 0x40ad80
	void		cis_Term();											// Client 0x40d490
	BOOL		cis_Init(RenderStruct *pStruct);					// Client 0x40d530
	BOOL		cis_RendererGoingAway();							// Client 0x40d7d0
	DDWORD		cis_GetMemoryUsage();								// Client 0x40d8d0


	// interface_helpers.cpp: the 2D clip functions. Client 0x42e1a0,
	// 0x42e210, 0x42e3d0, 0x42e4c0, 0x42e620.
	int		cr_ClipFillRect(DRect *pDest, int *pRect1In, DRect *pRect2);
	int		cr_ClipScaleRects(int srcWidth, int srcHeight, int sLeft, int sTop, int sRight, int sBottom,
				int destWidth, int destHeight, int dLeft, int dTop, int dRight, int dBottom,
				DRect *pSrcRect, DRect *pDestRect);
	int		cr_ClipRect(int srcWidth, int srcHeight, int sLeft, int sTop, int sRight, int sBottom,
				int destWidth, int destHeight, int dLeft, int dTop, DRect *pSrcRect, CisPoint *pDestPt);
	void	cr_SetupWarp(void *pLeftEdges, void *pRightEdges, DWarpPt *pCoords, int nCoords, int *pMinY, int *pMaxY);
	int		cr_ClipWarpPoly(DWarpPt **ppVerts, int *pnVerts, float rectLeft, float rectTop, float rectRight, float rectBottom);

	// interface_helpers.cpp: the scan line functions of a warp (names
	// ours). Client 0x42eb50, 0x42ee10, 0x42f0d0.
	typedef DRESULT (*WarpFn)(CisSurface *pDest, CisSurface *pSrc, void *pLeftCoords, void *pRightCoords, int minY, int maxY);
	DRESULT	cr_WarpNormal(CisSurface *pDest, CisSurface *pSrc, void *pLeftCoords, void *pRightCoords, int minY, int maxY);
	DRESULT	cr_WarpTransparent(CisSurface *pDest, CisSurface *pSrc, void *pLeftCoords, void *pRightCoords, int minY, int maxY);
	DRESULT	cr_WarpSolidColor(CisSurface *pDest, CisSurface *pSrc, void *pLeftCoords, void *pRightCoords, int minY, int maxY);


#endif  // __CLIENTSURFACE_H__
