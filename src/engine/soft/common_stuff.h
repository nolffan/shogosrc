// common_stuff.h -- memory, debug output and console variables of soft.ren
// (common_stuff.cpp, 0x10004b40 .. 0x10004d90), and the shared state of
// the renderer.
//
// Only ADD to this header (other files include it). Keep it compiling.
// The console variable table of soft.ren (.data 0x10037184, 95 entries)
// is not written yet: see SPLIT.md.

#ifndef __COMMON_STUFF_H__
#define __COMMON_STUFF_H__

	#include <windows.h>
	#include <ddraw.h>
	#include "renderstruct.h"
	#include "../../Shogo/AppHeaders/dlink.h"


	// A console variable of the renderer (0x14 bytes). The table is at
	// .data 0x10037184 (95 entries). ReadConsoleVariables gives the value
	// to m_pIntVal (as an int) or to m_pFloatVal.
	struct ConVar
	{
		char		*m_pName;			// 0x00
		long		*m_pIntVal;			// 0x04
		float		*m_pFloatVal;		// 0x08
		float		m_DefaultVal;		// 0x0c
		HRENDERVAR	m_hVar;				// 0x10
	};


	// The engine's RenderStruct (RenderDLLSetup keeps the pointer).
	extern RenderStruct	*g_pStruct;				// 0x1003bb64 (common_stuff)

	// The console variables that the written functions use.
	extern long			g_CV_RenderDebug;		// 0x1003ba08 (common_stuff)

	// The device list head (.data 0x100370e0, a circular DLink list).
	extern DLink		g_Devices;				// 0x100370e0 (common_init)

	// The DirectDraw objects that GetHook gives.
	extern LPDIRECTDRAW4		g_pDirectDraw;	// 0x1003b9a8 (common_init)
	extern LPDIRECTDRAWSURFACE4	g_pBackBuffer;	// 0x1003b99c (common_init)

	// The other DirectDraw objects of common_init.cpp (d3d.ren names).
	extern LPDIRECTDRAWSURFACE4	g_pWindowPrimary;	// 0x1003b9a4 (common_init: the primary surface in a window)
	extern LPDIRECTDRAWSURFACE4	g_pFrontBuffer;		// 0x1003b9a0 (common_init)

	// One DirectDraw device (0xec bytes; the d3d.ren name). gdenum.cpp
	// makes the list (g_Devices).
	struct D3DDeviceInfo
	{
		struct D3DDeviceInfo	*m_pPrev;		// 0x00 (a DLink)
		struct D3DDeviceInfo	*m_pNext;		// 0x04
		void					*m_pData;		// 0x08 (points to itself)
		BOOL					m_bHardware;	// 0x0c
		GUID					m_DriverGUID;	// 0x10
		GUID					*m_pDriverGUID;	// 0x20
		char					m_Name[100];	// 0x24
		char					m_Desc[100];	// 0x88
	};

	extern D3DDeviceInfo	*g_pEnumDevice;		// 0x1003b970 (common_init)
	extern RMode			*g_pModeList;		// 0x1003b974 (common_init)

	void	soft_FreeDeviceList();				// 0x10003ee0 (common_init)
	BOOL	soft_IsNullRender();				// 0x10003f30 (common_init)
	void	soft_Term();						// 0x10004110 (common_init)
	BOOL	soft_EnumDevices();					// 0x10007660 (gdenum)

	// The other globals of common_stuff.cpp (d3d.ren names and layout).
	extern float		g_CV_EnvPanSpeed;	// 0x100370f0 (common_stuff)
	extern long		g_CV_DrawWorld;	// 0x100370f4 (common_stuff)
	extern float		g_CV_ShadowZRange;	// 0x100370f8 (common_stuff)
	extern long		g_CV_CloudMapLight;	// 0x100370fc (common_stuff)
	extern float		g_CV_SkyScale;	// 0x10037100 (common_stuff)
	extern float		g_CV_Gamma;	// 0x10037104 (common_stuff)
	extern float		g_CV_MipmapDist;	// 0x10037108 (common_stuff)
	extern long		g_CV_UseDX6Commands;	// 0x1003710c (common_stuff)
	extern long		g_CV_LightAddPoly;	// 0x10037110 (common_stuff)
	extern long		g_CV_FogR;	// 0x10037114 (common_stuff)
	extern long		g_CV_FogG;	// 0x10037118 (common_stuff)
	extern long		g_CV_FogB;	// 0x1003711c (common_stuff)
	extern float		g_CV_FogFarZ;	// 0x10037120 (common_stuff)
	extern float		g_CV_ModelDist1;	// 0x10037124 (common_stuff)
	extern float		g_CV_ModelDist2;	// 0x10037128 (common_stuff)
	extern float		g_CV_ModelDist3;	// 0x1003712c (common_stuff)
	extern float		g_CV_MipMapDist[3];	// 0x10037130 (common_stuff: no table entry; drawsprite.cpp)
	extern long		g_CV_ClearScreen;	// 0x1003713c (common_stuff)
	extern long		g_CV_DrawEnable;	// 0x10037140 (common_stuff)
	extern long		g_CV_DrawSky;	// 0x10037144 (common_stuff)
	extern long		g_CV_TextureModels;	// 0x10037148 (common_stuff)
	extern long		g_CV_DrawSprites;	// 0x1003714c (common_stuff)
	extern long		g_CV_DrawPolyGrids;	// 0x10037150 (common_stuff)
	extern long		g_CV_DynamicLight;	// 0x10037154 (common_stuff)
	extern long		g_CV_LightModels;	// 0x10037158 (common_stuff)
	extern long		g_CV_ModelFullbrite;	// 0x1003715c (common_stuff)
	extern long		g_CV_ShadowLodOffset;	// 0x10037160 (common_stuff)
	extern long		g_CV_MaxModelShadows;	// 0x10037164 (common_stuff)
	extern float		g_CV_LodScale;	// 0x10037168 (common_stuff)
	extern long		g_CV_DrawParticles;	// 0x1003716c (common_stuff)
	extern long		g_CV_DrawModels;	// 0x10037170 (common_stuff)
	extern long		g_CV_DrawLineSystems;	// 0x10037174 (common_stuff)
	extern long		g_CV_LightMap;	// 0x10037178 (common_stuff)
	extern long		g_CV_Dither;	// 0x1003717c (common_stuff)
	extern long		g_CV_TintModels;	// 0x10037180 (common_stuff)
	extern float		g_CV_ColorScale;	// 0x1003bb60 (common_stuff)
	extern long		g_CV_DrawGuns;	// 0x1003bb5c (common_stuff)
	extern DWORD		g_ScreenFormat;	// 0x1003bb58 (common_stuff)
	extern BYTE		*g_pModelLightTable;	// 0x1003bb54 (common_stuff)
	extern DWORD		g_ModelLightTableHeight;	// 0x1003bb50 (common_stuff)
	extern DWORD		g_ModelLightTableWidth;	// 0x1003bb4c (common_stuff)
	extern DWORD		g_ModelLightTableMaxY;	// 0x1003bb48 (common_stuff)
	extern DWORD		g_ModelLightTableMaxX;	// 0x1003bb44 (common_stuff)
	extern void		*g_pModelLightTableTexture;	// 0x1003bb40 (common_stuff)
	extern HWND		g_hWnd;	// 0x1003bb3c (common_stuff)
	extern DWORD		g_bWindowed;	// 0x1003bb38 (common_stuff)
	extern DWORD		g_ScreenBitDepth;	// 0x1003bb34 (common_stuff)
	extern float		g_CV_SoftBrightScale;	// 0x1003bb30 (common_stuff)
	extern DWORD		g_SurfaceMemFlag;	// 0x1003bb2c (common_stuff)
	extern DWORD		g_ScreenWidth;	// 0x1003bb28 (common_stuff)
	extern DWORD		g_ScreenHeight;	// 0x1003bb24 (common_stuff)
	extern DWORD		g_nFramesDrawn;	// 0x1003bb20 (common_stuff)
	extern long		g_bNoLightmaps;	// 0x1003bb1c (common_stuff)
	extern DWORD		g_bMMXRast;	// 0x1003bb18 (common_stuff)
	extern DWORD		g_bRGBRast;	// 0x1003bb14 (common_stuff)
	extern DWORD		g_bSysMem;	// 0x1003bb10 (common_stuff)
	extern long		g_CV_Saturate;	// 0x1003bb0c (common_stuff)
	extern float		g_CV_LightSaturate;	// 0x1003bb08 (common_stuff)
	extern float		g_LastLightSaturate;	// 0x1003bb04 (common_stuff)
	extern DWORD		g_bLightSaturateSet;	// 0x1003bb00 (common_stuff)
	extern long		g_CV_FilterOptimized;	// 0x1003bafc (common_stuff)
	extern long		g_CV_FixTJunc;	// 0x1003baf8 (common_stuff)
	extern float		g_CV_WarbleSpeed;	// 0x1003baf4 (common_stuff)
	extern float		g_CV_WarbleScale;	// 0x1003baf0 (common_stuff)
	extern DWORD		g_ScreenScaleX;	// 0x1003baec (common_stuff)
	extern DWORD		g_ScreenScaleY;	// 0x1003bae8 (common_stuff)
	extern long		g_CV_BrightRamps;	// 0x1003bae4 (common_stuff)
	extern long		g_CV_ShowPVS;	// 0x1003bae0 (common_stuff)
	extern float		g_CV_EnvScale;	// 0x1003badc (common_stuff)
	extern long		g_CV_EnvMapAll;	// 0x1003bad8 (common_stuff)
	extern long		g_CV_EnvMapEnable;	// 0x1003bad4 (common_stuff)
	extern long		g_CV_MasterPaletteMode;	// 0x1003bad0 (common_stuff)
	extern long		g_CV_OptimizeSurfaces;	// 0x1003bacc (common_stuff)
	extern long		g_CV_ShowSkySplits;	// 0x1003bac8 (common_stuff)
	extern long		g_CV_GroupOffset9;	// 0x1003bac4 (common_stuff)
	extern long		g_CV_GroupOffset8;	// 0x1003bac0 (common_stuff)
	extern long		g_CV_GroupOffset7;	// 0x1003babc (common_stuff)
	extern long		g_CV_GroupOffset6;	// 0x1003bab8 (common_stuff)
	extern long		g_CV_GroupOffset5;	// 0x1003bab4 (common_stuff)
	extern long		g_CV_GroupOffset4;	// 0x1003bab0 (common_stuff)
	extern long		g_CV_GroupOffset3;	// 0x1003baac (common_stuff)
	extern long		g_CV_GroupOffset2;	// 0x1003baa8 (common_stuff)
	extern long		g_CV_GroupOffset1;	// 0x1003baa4 (common_stuff)
	extern long		g_CV_GroupOffset0;	// 0x1003baa0 (common_stuff)
	extern long		g_CV_TripleBuffer;	// 0x1003ba9c (common_stuff)
	extern long		g_CV_InvertHack;	// 0x1003ba98 (common_stuff)
	extern long		g_CV_Force1Pass;	// 0x1003ba94 (common_stuff)
	extern long		g_CV_ModelWarble;	// 0x1003ba90 (common_stuff)
	extern long		g_CV_CoolFog;	// 0x1003ba8c (common_stuff)
	extern long		g_CV_RGBRast;	// 0x1003ba88 (common_stuff)
	extern long		g_CV_RefRast;	// 0x1003ba84 (common_stuff)
	extern long		g_CV_MMXRast;	// 0x1003ba80 (common_stuff)
	extern long		g_CV_Force2Pass;	// 0x1003ba7c (common_stuff)
	extern long		g_CV_FogEnable;	// 0x1003ba78 (common_stuff)
	extern float		g_CV_FogNearZ;	// 0x1003ba74 (common_stuff)
	extern float		g_CV_SkyFogNearZ;	// 0x1003ba70 (common_stuff)
	extern float		g_CV_SkyFogFarZ;	// 0x1003ba6c (common_stuff)
	extern float		g_FogValues[7];	// 0x1003ba50 (common_stuff)
	extern long		g_CV_LockPVS;	// 0x1003ba4c (common_stuff)
	extern long		g_CV_Texture4444;	// 0x1003ba48 (common_stuff)
	extern long		g_CV_ShowFullbriteModels;	// 0x1003ba44 (common_stuff)
	extern long		g_CV_MipmapOffset;	// 0x1003ba40 (common_stuff)
	extern long		g_CV_ShowTextureUpload;	// 0x1003ba3c (common_stuff)
	extern long		g_CV_BumpMap;	// 0x1003ba38 (common_stuff)
	extern long		g_CV_ShowFillInfo;	// 0x1003ba34 (common_stuff)
	extern long		g_CV_DrawAll;	// 0x1003ba30 (common_stuff)
	extern long		g_CV_ShowSplits;	// 0x1003ba2c (common_stuff)
	extern long		g_CV_ShadowLight;	// 0x1003ba28 (common_stuff)
	extern long		g_CV_FastLight;	// 0x1003ba24 (common_stuff)
	extern long		g_CV_ShowTextureCounts;	// 0x1003ba20 (common_stuff)
	extern long		g_CV_LodOffset;	// 0x1003ba1c (common_stuff)
	extern long		g_CV_Wireframe;	// 0x1003ba18 (common_stuff)
	extern long		g_CV_ModelBoxes;	// 0x1003ba14 (common_stuff)
	extern float		g_CV_MipmapBias;	// 0x1003ba10 (common_stuff)
	extern DWORD		g_Unused3ba0c;	// 0x1003ba0c (common_stuff)
	extern long		g_CV_ShowPolyCounts;	// 0x1003ba04 (common_stuff)
	extern long		g_CV_DrawFlat;	// 0x1003ba00 (common_stuff)
	extern DWORD		g_Unused3b9fc;	// 0x1003b9fc (common_stuff)
	extern long		g_CV_LightmapsOnly;	// 0x1003b9f8 (common_stuff)
	extern long		g_CV_Bilinear;	// 0x1003b9f4 (common_stuff)
	extern ConVar		g_ConVars[];	// 0x10037184 (common_stuff)


	void*	dalloc(unsigned long size);							// 0x10004b40
	void*	dalloc_z(unsigned long size);						// 0x10004b70
	void	dfree(void *ptr);									// 0x10004bc0
	void	AddDebugMessage(int debugLevel, char *pMsg, ...);	// 0x10004be0
	void	AddConsoleVariables();								// 0x10004c50
	void	ReadConsoleVariables();								// 0x10004ce0

	void			MyStrUpr(char *pStr);						// 0x10004d90 (conparse)
	unsigned long	CountBits(unsigned long val);				// 0x10004df0 (conparse)

#endif  // __COMMON_STUFF_H__
