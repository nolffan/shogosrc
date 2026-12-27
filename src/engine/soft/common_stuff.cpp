// common_stuff.cpp -- memory, debug output and the console variables.
//
// soft.ren 0x10004b40 .. 0x10004d90: 6 functions, 592 bytes.
//
// dalloc, dalloc_z, dfree, AddDebugMessage, AddConsoleVariables and
// ReadConsoleVariables. The console variable table is .data 0x10037184
// (95 entries of 0x14 bytes).
//
// Evidence: The cvar names (.data1 0x10063230 .. 0x10063860), then
// "d3drender.dll: out of memory" (0x10063870) and "%s %f" (0x10063890).
// The same order as d3d.ren.
//
// Related source: d3d.ren common_stuff.cpp; PH common_stuff.cpp
//
// Functions (retail address, size, name):
//   0x10004b40    48  dalloc
//   0x10004b70    80  dalloc_z
//   0x10004bc0    32  dfree
//   0x10004be0   112  AddDebugMessage
//   0x10004c50   144  AddConsoleVariables
//   0x10004ce0   176  ReadConsoleVariables (RenderStruct 0xd4)


// Includes...

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_stuff.h"


// Defined in other files (to headers at integration)

void	soft_SetGamma();									// 0x10027c00 (empty; ICF with soft_DoNothing)


// Globals...
//
// The layout is the same as in d3d.ren (common_stuff.cpp): .data
// 0x100370f0 .. 0x10037183 (the values), .data 0x10037184 (the table) and
// .bss 0x1003b9b0 .. 0x1003bb67. Some globals have d3d.ren names and are
// not used by soft.ren.

RenderStruct	*g_pStruct = NULL;						// 0x1003bb64

// Console variables with a value (.data 0x100370f0 .. 0x10037183, in this order).

float	g_CV_EnvPanSpeed = 0.0005f;       // 0x100370f0
long	g_CV_DrawWorld = 1;                // 0x100370f4
float	g_CV_ShadowZRange = 17.0f;        // 0x100370f8
long	g_CV_CloudMapLight = 1;            // 0x100370fc
float	g_CV_SkyScale = 1.0f;             // 0x10037100
float	g_CV_Gamma = 100.0f;              // 0x10037104
float	g_CV_MipmapDist = 390.0f;         // 0x10037108
long	g_CV_UseDX6Commands = 1;           // 0x1003710c
long	g_CV_LightAddPoly = 1;             // 0x10037110
long	g_CV_FogR = 255;                   // 0x10037114
long	g_CV_FogG = 255;                   // 0x10037118
long	g_CV_FogB = 255;                   // 0x1003711c
float	g_CV_FogFarZ = 2000.0f;           // 0x10037120
float	g_CV_ModelDist1 = 150.0f;         // 0x10037124
float	g_CV_ModelDist2 = 250.0f;         // 0x10037128
float	g_CV_ModelDist3 = 350.0f;         // 0x1003712c
// 0x10037130 .. 0x1003713b: three distances that no table entry sets
// (the variables of removed console variables (?)). soft.ren uses them
// as one array: the sprite mipmap distances (drawsprite.cpp).
float	g_CV_MipMapDist[3] = {800.0f, 1300.0f, 1800.0f};	// 0x10037130
long	g_CV_ClearScreen = 1;              // 0x1003713c
long	g_CV_DrawEnable = 1;               // 0x10037140
long	g_CV_DrawSky = 1;                  // 0x10037144
long	g_CV_TextureModels = 1;            // 0x10037148
long	g_CV_DrawSprites = 1;              // 0x1003714c
long	g_CV_DrawPolyGrids = 1;            // 0x10037150
long	g_CV_DynamicLight = 1;             // 0x10037154
long	g_CV_LightModels = 1;              // 0x10037158
long	g_CV_ModelFullbrite = 1;           // 0x1003715c
long	g_CV_ShadowLodOffset = 100;        // 0x10037160
long	g_CV_MaxModelShadows = 1;          // 0x10037164
float	g_CV_LodScale = 1.0f;             // 0x10037168
long	g_CV_DrawParticles = 1;            // 0x1003716c
long	g_CV_DrawModels = 1;               // 0x10037170
long	g_CV_DrawLineSystems = 1;          // 0x10037174
long	g_CV_LightMap = 1;                 // 0x10037178
long	g_CV_Dither = 1;                   // 0x1003717c
long	g_CV_TintModels = 1;               // 0x10037180

// Console variables without a value (.bss; icl puts .bss in the reverse
// order of definition: these are in the order of their addresses, high to low).

float	g_CV_ColorScale;                  // 0x1003bb60
long	g_CV_DrawGuns;                     // 0x1003bb5c
DWORD	g_ScreenFormat;                    // 0x1003bb58 (1: 5-5-5, 0: 5-6-5)
BYTE	*g_pModelLightTable;               // 0x1003bb54 (?) (width*height bytes)
DWORD	g_ModelLightTableHeight;           // 0x1003bb50 (?)
DWORD	g_ModelLightTableWidth;            // 0x1003bb4c (?)
DWORD	g_ModelLightTableMaxY;             // 0x1003bb48 (?) (height-1)
DWORD	g_ModelLightTableMaxX;             // 0x1003bb44 (?) (width-1)
void	*g_pModelLightTableTexture;        // 0x1003bb40 (?) (the texture that made the table)
HWND	g_hWnd;                            // 0x1003bb3c
DWORD	g_bWindowed;                       // 0x1003bb38
DWORD	g_ScreenBitDepth;                  // 0x1003bb34 (always 16)
float	g_CV_SoftBrightScale;             // 0x1003bb30
DWORD	g_SurfaceMemFlag;                  // 0x1003bb2c (DDSCAPS_VIDEOMEMORY or DDSCAPS_SYSTEMMEMORY)
DWORD	g_ScreenWidth;                     // 0x1003bb28
DWORD	g_ScreenHeight;                    // 0x1003bb24
DWORD	g_nFramesDrawn;                    // 0x1003bb20 (?) (common_draw increments it)
long	g_bNoLightmaps;                    // 0x1003bb1c (?) (d3d_Init sets it to 0; InitDevice reads it)
DWORD	g_bMMXRast;                        // 0x1003bb18 (soft_Init: "d3dmmx" is 1)
DWORD	g_bRGBRast;                        // 0x1003bb14 (soft_Init: "d3drgb" is 1)
DWORD	g_bSysMem;                         // 0x1003bb10 (the "SysMem" console variable)
long	g_CV_Saturate;                     // 0x1003bb0c
float	g_CV_LightSaturate;               // 0x1003bb08
float	g_LastLightSaturate;               // 0x1003bb04 
DWORD	g_bLightSaturateSet;               // 0x1003bb00
long	g_CV_FilterOptimized;              // 0x1003bafc
long	g_CV_FixTJunc;                     // 0x1003baf8
float	g_CV_WarbleSpeed;                 // 0x1003baf4
float	g_CV_WarbleScale;                 // 0x1003baf0
DWORD	g_ScreenScaleX;                    // 0x1003baec (?) (d3d_Init sets it to 1)
DWORD	g_ScreenScaleY;                    // 0x1003bae8 (?) (d3d_Init sets it to 1)
long	g_CV_BrightRamps;                  // 0x1003bae4
long	g_CV_ShowPVS;                      // 0x1003bae0
float	g_CV_EnvScale;                    // 0x1003badc
long	g_CV_EnvMapAll;                    // 0x1003bad8
long	g_CV_EnvMapEnable;                 // 0x1003bad4
long	g_CV_MasterPaletteMode;            // 0x1003bad0
long	g_CV_OptimizeSurfaces;             // 0x1003bacc
long	g_CV_ShowSkySplits;                // 0x1003bac8
long	g_CV_GroupOffset9;                 // 0x1003bac4
long	g_CV_GroupOffset8;                 // 0x1003bac0
long	g_CV_GroupOffset7;                 // 0x1003babc
long	g_CV_GroupOffset6;                 // 0x1003bab8
long	g_CV_GroupOffset5;                 // 0x1003bab4
long	g_CV_GroupOffset4;                 // 0x1003bab0
long	g_CV_GroupOffset3;                 // 0x1003baac
long	g_CV_GroupOffset2;                 // 0x1003baa8
long	g_CV_GroupOffset1;                 // 0x1003baa4
long	g_CV_GroupOffset0;                 // 0x1003baa0
long	g_CV_TripleBuffer;                 // 0x1003ba9c
long	g_CV_InvertHack;                   // 0x1003ba98
long	g_CV_Force1Pass;                   // 0x1003ba94
long	g_CV_ModelWarble;                  // 0x1003ba90
long	g_CV_CoolFog;                      // 0x1003ba8c
long	g_CV_RGBRast;                      // 0x1003ba88
long	g_CV_RefRast;                      // 0x1003ba84
long	g_CV_MMXRast;                      // 0x1003ba80
long	g_CV_Force2Pass;                   // 0x1003ba7c
long	g_CV_FogEnable;                    // 0x1003ba78
float	g_CV_FogNearZ;                    // 0x1003ba74
float	g_CV_SkyFogNearZ;                 // 0x1003ba70
float	g_CV_SkyFogFarZ;                  // 0x1003ba6c
float	g_FogValues[7];                    // 0x1003ba50 .. 0x1003ba6b: [0..2] (fog color - 0.5)*2*255 (r, g, b), [3] FogFarZ - FogNearZ, [4..6] the fog color from 0 to 1 (d3d_SetGamma)
long	g_CV_LockPVS;                      // 0x1003ba4c
long	g_CV_Texture4444;                  // 0x1003ba48
long	g_CV_ShowFullbriteModels;          // 0x1003ba44
long	g_CV_MipmapOffset;                 // 0x1003ba40
long	g_CV_ShowTextureUpload;            // 0x1003ba3c
long	g_CV_BumpMap;                      // 0x1003ba38
long	g_CV_ShowFillInfo;                 // 0x1003ba34
long	g_CV_DrawAll;                      // 0x1003ba30
long	g_CV_ShowSplits;                   // 0x1003ba2c
long	g_CV_ShadowLight;                  // 0x1003ba28
long	g_CV_FastLight;                    // 0x1003ba24
long	g_CV_ShowTextureCounts;            // 0x1003ba20
long	g_CV_LodOffset;                    // 0x1003ba1c
long	g_CV_Wireframe;                    // 0x1003ba18
long	g_CV_ModelBoxes;                   // 0x1003ba14
float	g_CV_MipmapBias;                  // 0x1003ba10
DWORD	g_Unused3ba0c;                     // 0x1003ba0c (d3d.ren: no code uses it)
long	g_CV_RenderDebug;                  // 0x1003ba08
long	g_CV_ShowPolyCounts;               // 0x1003ba04
long	g_CV_DrawFlat;                     // 0x1003ba00
DWORD	g_Unused3b9fc;                     // 0x1003b9fc (d3d.ren: no code uses it)
long	g_CV_LightmapsOnly;                // 0x1003b9f8
long	g_CV_Bilinear;                     // 0x1003b9f4

// The render state flags (.bss 0x1003b9b0 .. 0x1003b9f3: the lowest
// addresses of this object). soft_Init (common_init.cpp) sets the "Set"
// flags to 0. soft.ren does not use the globals that have "(d3d.ren)".
// Evidence: the .bss of common_stuff.cpp starts on a 16-byte boundary,
// and g_CV_Bilinear (0x1003b9f4) comes right after g_bWarbleScaleSet.

DWORD					g_bWarbleScaleSet;				// 0x1003b9f0
float					g_LastWarbleScale;				// 0x1003b9ec (d3d.ren)
DWORD					g_bGammaSet;					// 0x1003b9e8
float					g_LastGamma;					// 0x1003b9e4 (d3d.ren)
DWORD					g_bFogSet;						// 0x1003b9e0
long					g_LastFogEnable;				// 0x1003b9dc (d3d.ren)
long					g_LastFogB;						// 0x1003b9d8 (d3d.ren)
long					g_LastFogG;						// 0x1003b9d4 (d3d.ren)
long					g_LastFogR;						// 0x1003b9d0 (d3d.ren)
float					g_LastFogNearZ;					// 0x1003b9cc (d3d.ren)
float					g_LastFogFarZ;					// 0x1003b9c8 (d3d.ren)
DWORD					g_bMipmapBiasSet;				// 0x1003b9c4
float					g_LastMipmapBias;				// 0x1003b9c0 (d3d.ren)
DWORD					g_bDitherSet;					// 0x1003b9bc
long					g_LastDither;					// 0x1003b9b8 (d3d.ren)
DWORD					g_bBilinearSet;					// 0x1003b9b4
long					g_LastBilinear;					// 0x1003b9b0 (d3d.ren)

// The table (.data 0x10037184, 95 entries).

ConVar g_ConVars[] =
{
	{"DrawGuns",               &g_CV_DrawGuns,               NULL,                         1.0f},
	{"ColorScale",             NULL,                         &g_CV_ColorScale,             1.0f},
	{"TintModels",             &g_CV_TintModels,             NULL,                         1.0f},
	{"SoftBrightScale",        NULL,                         &g_CV_SoftBrightScale,        1.5f},
	{"Saturate",               &g_CV_Saturate,               NULL,                         0.0f},
	{"Bilinear",               &g_CV_Bilinear,               NULL,                         1.0f},
	{"EnvMapEnable",           &g_CV_EnvMapEnable,           NULL,                         0.0f},
	{"Texture4444",            &g_CV_Texture4444,            NULL,                         0.0f},
	{"FixTJunc",               &g_CV_FixTJunc,               NULL,                         0.0f},
	{"ModelDist1",             NULL,                         &g_CV_ModelDist1,             150.0f},
	{"ModelDist2",             NULL,                         &g_CV_ModelDist2,             250.0f},
	{"ModelDist3",             NULL,                         &g_CV_ModelDist3,             350.0f},
	{"LightSaturate",          NULL,                         &g_CV_LightSaturate,          1.0f},
	{"FilterOptimized",        &g_CV_FilterOptimized,        NULL,                         0.0f},
	{"ShowPVS",                &g_CV_ShowPVS,                NULL,                         0.0f},
	{"OptimizeSurfaces",       &g_CV_OptimizeSurfaces,       NULL,                         0.0f},
	{"BrightRamps",            &g_CV_BrightRamps,            NULL,                         0.0f},
	{"MasterPaletteMode",      &g_CV_MasterPaletteMode,      NULL,                         0.0f},
	{"ShowSkySplits",          &g_CV_ShowSkySplits,          NULL,                         0.0f},
	{"WarbleSpeed",            NULL,                         &g_CV_WarbleSpeed,            25.0f},
	{"WarbleScale",            NULL,                         &g_CV_WarbleScale,            0.92f},
	{"EnvMapAll",              &g_CV_EnvMapAll,              NULL,                         0.0f},
	{"EnvPanSpeed",            NULL,                         &g_CV_EnvPanSpeed,            0.0005f},
	{"EnvScale",               NULL,                         &g_CV_EnvScale,               1.0f},
	{"DrawWorld",              &g_CV_DrawWorld,              NULL,                         1.0f},
	{"ShadowZRange",           NULL,                         &g_CV_ShadowZRange,           17.0f},
	{"CloudMapLight",          &g_CV_CloudMapLight,          NULL,                         1.0f},
	{"SkyScale",               NULL,                         &g_CV_SkyScale,               1.0f},
	{"Gamma",                  NULL,                         &g_CV_Gamma,                  100.0f},
	{"GroupOffset0",           &g_CV_GroupOffset0,           NULL,                         0.0f},
	{"GroupOffset1",           &g_CV_GroupOffset1,           NULL,                         0.0f},
	{"GroupOffset2",           &g_CV_GroupOffset2,           NULL,                         0.0f},
	{"GroupOffset3",           &g_CV_GroupOffset3,           NULL,                         0.0f},
	{"GroupOffset4",           &g_CV_GroupOffset4,           NULL,                         0.0f},
	{"GroupOffset5",           &g_CV_GroupOffset5,           NULL,                         0.0f},
	{"GroupOffset6",           &g_CV_GroupOffset6,           NULL,                         0.0f},
	{"GroupOffset7",           &g_CV_GroupOffset7,           NULL,                         0.0f},
	{"GroupOffset8",           &g_CV_GroupOffset8,           NULL,                         0.0f},
	{"GroupOffset9",           &g_CV_GroupOffset9,           NULL,                         0.0f},
	{"TripleBuffer",           &g_CV_TripleBuffer,           NULL,                         0.0f},
	{"MipmapDist",             NULL,                         &g_CV_MipmapDist,             375.0f},
	{"UseDX6Commands",         &g_CV_UseDX6Commands,         NULL,                         1.0f},
	{"ClearScreen",            &g_CV_ClearScreen,            NULL,                         1.0f},
	{"InvertHack",             &g_CV_InvertHack,             NULL,                         0.0f},
	{"Force1Pass",             &g_CV_Force1Pass,             NULL,                         0.0f},
	{"LightAddPoly",           &g_CV_LightAddPoly,           NULL,                         1.0f},
	{"ModelWarble",            &g_CV_ModelWarble,            NULL,                         0.0f},
	{"CoolFog",                &g_CV_CoolFog,                NULL,                         0.0f},
	{"MMXRast",                &g_CV_MMXRast,                NULL,                         0.0f},
	{"RGBRast",                &g_CV_RGBRast,                NULL,                         0.0f},
	{"RefRast",                &g_CV_RefRast,                NULL,                         0.0f},
	{"Force2Pass",             &g_CV_Force2Pass,             NULL,                         0.0f},
	{"FogEnable",              &g_CV_FogEnable,              NULL,                         0.0f},
	{"FogR",                   &g_CV_FogR,                   NULL,                         255.0f},
	{"FogG",                   &g_CV_FogG,                   NULL,                         255.0f},
	{"FogB",                   &g_CV_FogB,                   NULL,                         255.0f},
	{"FogNearZ",               NULL,                         &g_CV_FogNearZ,               0.0f},
	{"FogFarZ",                NULL,                         &g_CV_FogFarZ,                2000.0f},
	{"SkyFogNearZ",            NULL,                         &g_CV_SkyFogNearZ,            0.0f},
	{"SkyFogFarZ",             NULL,                         &g_CV_SkyFogFarZ,             2000.0f},
	{"MipmapOffset",           &g_CV_MipmapOffset,           NULL,                         0.0f},
	{"LockPVS",                &g_CV_LockPVS,                NULL,                         0.0f},
	{"DrawEnable",             &g_CV_DrawEnable,             NULL,                         1.0f},
	{"ShowFullbriteModels",    &g_CV_ShowFullbriteModels,    NULL,                         0.0f},
	{"ShowTextureUpload",      &g_CV_ShowTextureUpload,      NULL,                         0.0f},
	{"BumpMap",                &g_CV_BumpMap,                NULL,                         0.0f},
	{"DrawSky",                &g_CV_DrawSky,                NULL,                         1.0f},
	{"TextureModels",          &g_CV_TextureModels,          NULL,                         1.0f},
	{"ShowFillInfo",           &g_CV_ShowFillInfo,           NULL,                         0.0f},
	{"DrawAll",                &g_CV_DrawAll,                NULL,                         0.0f},
	{"DrawSprites",            &g_CV_DrawSprites,            NULL,                         1.0f},
	{"DrawPolyGrids",          &g_CV_DrawPolyGrids,          NULL,                         1.0f},
	{"DrawParticles",          &g_CV_DrawParticles,          NULL,                         1.0f},
	{"DrawModels",             &g_CV_DrawModels,             NULL,                         1.0f},
	{"DrawLineSystems",        &g_CV_DrawLineSystems,        NULL,                         1.0f},
	{"ShowSplits",             &g_CV_ShowSplits,             NULL,                         0.0f},
	{"ShadowLight",            &g_CV_ShadowLight,            NULL,                         0.0f},
	{"DynamicLight",           &g_CV_DynamicLight,           NULL,                         1.0f},
	{"FastLight",              &g_CV_FastLight,              NULL,                         0.0f},
	{"LightModels",            &g_CV_LightModels,            NULL,                         1.0f},
	{"ModelFullbrite",         &g_CV_ModelFullbrite,         NULL,                         1.0f},
	{"ShowTextureCounts",      &g_CV_ShowTextureCounts,      NULL,                         0.0f},
	{"ShadowLodOffset",        &g_CV_ShadowLodOffset,        NULL,                         100.0f},
	{"MaxModelShadows",        &g_CV_MaxModelShadows,        NULL,                         1.0f},
	{"LodScale",               NULL,                         &g_CV_LodScale,               1.0f},
	{"LodOffset",              &g_CV_LodOffset,              NULL,                         0.0f},
	{"Wireframe",              &g_CV_Wireframe,              NULL,                         0.0f},
	{"ModelBoxes",             &g_CV_ModelBoxes,             NULL,                         0.0f},
	{"MipmapBias",             NULL,                         &g_CV_MipmapBias,             0.0f},
	{"RenderDebug",            &g_CV_RenderDebug,            NULL,                         0.0f},
	{"ShowPolyCounts",         &g_CV_ShowPolyCounts,         NULL,                         0.0f},
	{"LightMap",               &g_CV_LightMap,               NULL,                         1.0f},
	{"DrawFlat",               &g_CV_DrawFlat,               NULL,                         0.0f},
	{"LightmapsOnly",          &g_CV_LightmapsOnly,          NULL,                         0.0f},
	{"Dither",                 &g_CV_Dither,                 NULL,                         1.0f},
};


// Rounds with the FPU (no _ftol).
inline long RoundFloatToLong(float val)
{
	long ret;

	__asm
	{
		fld		val
		fistp	ret
	}

	return(ret);
}


#define NUM_CONVARS		(sizeof(g_ConVars) / sizeof(g_ConVars[0]))


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	dalloc   [0x10004b40]
// ----------------------------------------------------------------------- //

void* dalloc(unsigned long size)
{
	void *ret;

	ret = malloc(size);
	if(!ret && g_pStruct)
#ifdef LITHTECH_MODERN
		g_pStruct->ConsolePrint("soft.ren: out of memory");
#else
		g_pStruct->ConsolePrint("d3drender.dll: out of memory");
#endif

	return(ret);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	dalloc_z   [0x10004b70]
// ----------------------------------------------------------------------- //

void* dalloc_z(unsigned long size)
{
	void *ret;

	ret = malloc(size);
	if(!ret)
	{
		if(g_pStruct)
#ifdef LITHTECH_MODERN
			g_pStruct->ConsolePrint("soft.ren: out of memory");
#else
			g_pStruct->ConsolePrint("d3drender.dll: out of memory");
#endif
	}
	else
	{
		memset(ret, 0, size);
	}

	return(ret);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	dfree   [0x10004bc0]
// ----------------------------------------------------------------------- //

void dfree(void *ptr)
{
	if(ptr)
		free(ptr);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	AddDebugMessage   [0x10004be0]
//
//	PURPOSE:	Prints a message if the RenderDebug level is high enough.
// ----------------------------------------------------------------------- //

void AddDebugMessage(int debugLevel, char *pMsg, ...)
{
	char str[256];
	va_list marker;

	if(debugLevel <= g_CV_RenderDebug)
	{
		// RETAIL BUG: vsprintf has no limit. A message of more than 255
		// characters writes past str.
		va_start(marker, pMsg);
#ifdef LITHTECH_MODERN
		_vsnprintf(str, sizeof(str)-1, pMsg, marker);
		str[sizeof(str)-1] = 0;
#else
		vsprintf(str, pMsg, marker);
#endif
		va_end(marker);

		g_pStruct->ConsolePrint(str);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	AddConsoleVariables   [0x10004c50]
//
//	PURPOSE:	Gets the console variables. Sets the default value of
//				each variable that the console does not have.
// ----------------------------------------------------------------------- //

void AddConsoleVariables()
{
	DWORD i;
	HRENDERVAR hVar;
	char *pName;
	float defaultVal;
	char str[256];

	for(i=0; i < NUM_CONVARS; i++)
	{
		pName = g_ConVars[i].m_pName;
		defaultVal = g_ConVars[i].m_DefaultVal;

		hVar = g_pStruct->GetParameter(pName);
		if(!hVar)
		{
			sprintf(str, "%s %f", pName, defaultVal);
			g_pStruct->RunConsoleString(str);
			hVar = g_pStruct->GetParameter(pName);
		}

		g_ConVars[i].m_hVar = hVar;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ReadConsoleVariables   [0x10004ce0]
//
//	PURPOSE:	Reads the values of all the console variables.
// ----------------------------------------------------------------------- //

void ReadConsoleVariables()
{
	DWORD i;

	for(i=0; i < NUM_CONVARS; i++)
	{
		if(g_ConVars[i].m_pIntVal)
		{
			*g_ConVars[i].m_pIntVal = RoundFloatToLong(g_pStruct->GetParameterValueFloat(g_ConVars[i].m_hVar));
		}
		else if(g_ConVars[i].m_pFloatVal)
		{
			*g_ConVars[i].m_pFloatVal = g_pStruct->GetParameterValueFloat(g_ConVars[i].m_hVar);
		}
	}

	// The gamma function of d3d.ren is empty here (the linker folds it
	// with 0x10027c00).
	soft_SetGamma();

	if(g_bNoLightmaps)
		g_CV_LightMap = 0;
}
