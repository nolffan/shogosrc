// common_stuff.cpp -- memory, debug output and the console variables.
//
// d3d.ren 0x10010150 .. 0x10010390: 6 functions, 576 bytes.
//
// Memory (dalloc, dalloc_z, dfree), AddDebugMessage, and the console
// variables: the table at .data 0x10041194 (95 entries), the values
// (.data 0x10041100 .. 0x10041193 and .bss 0x10045ad0 .. 0x10045c87),
// AddConsoleVariables and ReadConsoleVariables.
//
// Evidence: The cvar names (.data1 0x1004a390 .. 0x1004a9c0) and then
// "d3drender.dll: out of memory" (0x1004a9d0) and "%s %f" (0x1004a9f0).
// soft.ren has the same order. g_pStruct (0x10045c84) is probably the
// first global of this file (icl puts .bss in the reverse order of
// definition).
//
// Related source: PH common_stuff.cpp; soft.ren 0x10004b40 .. 0x10004d90
//
// Functions (retail address, size, name):
//   0x10010150    64  dalloc
//   0x10010190    80  dalloc_z
//   0x100101e0    32  dfree
//   0x10010200    80  AddDebugMessage
//   0x10010250   160  AddConsoleVariables
//   0x100102f0   160  ReadConsoleVariables


// Includes...

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "d3d_state.h"


// Defined in other files (to headers at integration)

void	d3d_SetGamma();									// 0x10013240 (d3d_init.cpp) (?)


// Globals...

RenderStruct	*g_pStruct = NULL;						// 0x10045c84

// Console variables with a value (.data 0x10041100 .. 0x10041193, in this order).

float	g_CV_EnvPanSpeed = 0.0005f;       // 0x10041100
long	g_CV_DrawWorld = 1;                // 0x10041104
float	g_CV_ShadowZRange = 17.0f;        // 0x10041108
long	g_CV_CloudMapLight = 1;            // 0x1004110c
float	g_CV_SkyScale = 1.0f;             // 0x10041110
float	g_CV_Gamma = 100.0f;              // 0x10041114
float	g_CV_MipmapDist = 390.0f;         // 0x10041118
long	g_CV_UseDX6Commands = 1;           // 0x1004111c
long	g_CV_LightAddPoly = 1;             // 0x10041120
long	g_CV_FogR = 255;                   // 0x10041124
long	g_CV_FogG = 255;                   // 0x10041128
long	g_CV_FogB = 255;                   // 0x1004112c
float	g_CV_FogFarZ = 2000.0f;           // 0x10041130
float	g_CV_ModelDist1 = 150.0f;         // 0x10041134
float	g_CV_ModelDist2 = 250.0f;         // 0x10041138
float	g_CV_ModelDist3 = 350.0f;         // 0x1004113c
// 0x10041140 .. 0x1004114b: three floats that no code and no table entry
// uses (perhaps the variables of removed console variables).
float	g_Unused41140 = 800.0f;           // 0x10041140
float	g_Unused41144 = 1300.0f;          // 0x10041144
float	g_Unused41148 = 1800.0f;          // 0x10041148
long	g_CV_ClearScreen = 1;              // 0x1004114c
long	g_CV_DrawEnable = 1;               // 0x10041150
long	g_CV_DrawSky = 1;                  // 0x10041154
long	g_CV_TextureModels = 1;            // 0x10041158
long	g_CV_DrawSprites = 1;              // 0x1004115c
long	g_CV_DrawPolyGrids = 1;            // 0x10041160
long	g_CV_DynamicLight = 1;             // 0x10041164
long	g_CV_LightModels = 1;              // 0x10041168
long	g_CV_ModelFullbrite = 1;           // 0x1004116c
long	g_CV_ShadowLodOffset = 100;        // 0x10041170
long	g_CV_MaxModelShadows = 1;          // 0x10041174
float	g_CV_LodScale = 1.0f;             // 0x10041178
long	g_CV_DrawParticles = 1;            // 0x1004117c
long	g_CV_DrawModels = 1;               // 0x10041180
long	g_CV_DrawLineSystems = 1;          // 0x10041184
long	g_CV_LightMap = 1;                 // 0x10041188
long	g_CV_Dither = 1;                   // 0x1004118c
long	g_CV_TintModels = 1;               // 0x10041190

// Console variables without a value (.bss; icl puts .bss in the reverse
// order of definition: these are in the order of their addresses, high to low).

float	g_CV_ColorScale;                  // 0x10045c80
long	g_CV_DrawGuns;                     // 0x10045c7c
DWORD	g_ScreenFormat;                    // 0x10045c78 (1: 5-5-5, 0: 5-6-5)
BYTE	*g_pModelLightTable;               // 0x10045c74 (?) (width*height bytes)
DWORD	g_ModelLightTableHeight;           // 0x10045c70 (?)
DWORD	g_ModelLightTableWidth;            // 0x10045c6c (?)
DWORD	g_ModelLightTableMaxY;             // 0x10045c68 (?) (height-1)
DWORD	g_ModelLightTableMaxX;             // 0x10045c64 (?) (width-1)
void	*g_pModelLightTableTexture;        // 0x10045c60 (?) (the texture that made the table)
HWND	g_hWnd;                            // 0x10045c5c
DWORD	g_bWindowed;                       // 0x10045c58
DWORD	g_ScreenBitDepth;                  // 0x10045c54 (always 16)
float	g_CV_SoftBrightScale;             // 0x10045c50
DWORD	g_SurfaceMemFlag;                  // 0x10045c4c (DDSCAPS_VIDEOMEMORY or DDSCAPS_SYSTEMMEMORY)
DWORD	g_ScreenWidth;                     // 0x10045c48
DWORD	g_ScreenHeight;                    // 0x10045c44
DWORD	g_nFramesDrawn;                    // 0x10045c40 (?) (common_draw increments it)
long	g_bNoLightmaps;                    // 0x10045c3c (?) (d3d_Init sets it to 0; InitDevice reads it)
DWORD	g_Unused45c38;                     // 0x10045c38 (no code uses it)
DWORD	g_Unused45c34;                     // 0x10045c34 (no code uses it)
DWORD	g_bSysMem;                         // 0x10045c30 (the "SysMem" console variable)
long	g_CV_Saturate;                     // 0x10045c2c
float	g_CV_LightSaturate;               // 0x10045c28
float	g_LastLightSaturate;               // 0x10045c24 (d3d_draw.cpp)
DWORD	g_bLightSaturateSet;               // 0x10045c20
long	g_CV_FilterOptimized;              // 0x10045c1c
long	g_CV_FixTJunc;                     // 0x10045c18
float	g_CV_WarbleSpeed;                 // 0x10045c14
float	g_CV_WarbleScale;                 // 0x10045c10
DWORD	g_ScreenScaleX;                    // 0x10045c0c (?) (d3d_Init sets it to 1)
DWORD	g_ScreenScaleY;                    // 0x10045c08 (?) (d3d_Init sets it to 1)
long	g_CV_BrightRamps;                  // 0x10045c04
long	g_CV_ShowPVS;                      // 0x10045c00
float	g_CV_EnvScale;                    // 0x10045bfc
long	g_CV_EnvMapAll;                    // 0x10045bf8
long	g_CV_EnvMapEnable;                 // 0x10045bf4
long	g_CV_MasterPaletteMode;            // 0x10045bf0
long	g_CV_OptimizeSurfaces;             // 0x10045bec
long	g_CV_ShowSkySplits;                // 0x10045be8
long	g_CV_GroupOffset9;                 // 0x10045be4
long	g_CV_GroupOffset8;                 // 0x10045be0
long	g_CV_GroupOffset7;                 // 0x10045bdc
long	g_CV_GroupOffset6;                 // 0x10045bd8
long	g_CV_GroupOffset5;                 // 0x10045bd4
long	g_CV_GroupOffset4;                 // 0x10045bd0
long	g_CV_GroupOffset3;                 // 0x10045bcc
long	g_CV_GroupOffset2;                 // 0x10045bc8
long	g_CV_GroupOffset1;                 // 0x10045bc4
long	g_CV_GroupOffset0;                 // 0x10045bc0
long	g_CV_TripleBuffer;                 // 0x10045bbc
long	g_CV_InvertHack;                   // 0x10045bb8
long	g_CV_Force1Pass;                   // 0x10045bb4
long	g_CV_ModelWarble;                  // 0x10045bb0
long	g_CV_CoolFog;                      // 0x10045bac
long	g_CV_RGBRast;                      // 0x10045ba8
long	g_CV_RefRast;                      // 0x10045ba4
long	g_CV_MMXRast;                      // 0x10045ba0
long	g_CV_Force2Pass;                   // 0x10045b9c
long	g_CV_FogEnable;                    // 0x10045b98
float	g_CV_FogNearZ;                    // 0x10045b94
float	g_CV_SkyFogNearZ;                 // 0x10045b90
float	g_CV_SkyFogFarZ;                  // 0x10045b8c
float	g_FogValues[7];                    // 0x10045b70 .. 0x10045b8b: [0..2] (fog color - 0.5)*2*255 (r, g, b), [3] FogFarZ - FogNearZ, [4..6] the fog color from 0 to 1 (d3d_SetGamma)
long	g_CV_LockPVS;                      // 0x10045b6c
long	g_CV_Texture4444;                  // 0x10045b68
long	g_CV_ShowFullbriteModels;          // 0x10045b64
long	g_CV_MipmapOffset;                 // 0x10045b60
long	g_CV_ShowTextureUpload;            // 0x10045b5c
long	g_CV_BumpMap;                      // 0x10045b58
long	g_CV_ShowFillInfo;                 // 0x10045b54
long	g_CV_DrawAll;                      // 0x10045b50
long	g_CV_ShowSplits;                   // 0x10045b4c
long	g_CV_ShadowLight;                  // 0x10045b48
long	g_CV_FastLight;                    // 0x10045b44
long	g_CV_ShowTextureCounts;            // 0x10045b40
long	g_CV_LodOffset;                    // 0x10045b3c
long	g_CV_Wireframe;                    // 0x10045b38
long	g_CV_ModelBoxes;                   // 0x10045b34
float	g_CV_MipmapBias;                  // 0x10045b30
DWORD	g_Unused45b2c;                     // 0x10045b2c (no code uses it)
long	g_CV_RenderDebug;                  // 0x10045b28
long	g_CV_ShowPolyCounts;               // 0x10045b24
long	g_CV_DrawFlat;                     // 0x10045b20
DWORD	g_Unused45b1c;                     // 0x10045b1c (no code uses it)
long	g_CV_LightmapsOnly;                // 0x10045b18
long	g_CV_Bilinear;                     // 0x10045b14

// The last value given to the device of each render state, and if it is
// set (0x10045ad0 .. 0x10045b13: the lowest .bss addresses of this file).
// d3d_Init sets the "Set" flags to 0.
DWORD					g_bWarbleScaleSet;				// 0x10045b10
float					g_LastWarbleScale;				// 0x10045b0c
DWORD					g_bGammaSet;					// 0x10045b08
float					g_LastGamma;					// 0x10045b04
DWORD					g_bFogSet;						// 0x10045b00
long					g_LastFogEnable;				// 0x10045afc
long					g_LastFogB;						// 0x10045af8
long					g_LastFogG;						// 0x10045af4
long					g_LastFogR;						// 0x10045af0
float					g_LastFogNearZ;					// 0x10045aec (?)
float					g_LastFogFarZ;					// 0x10045ae8 (?)
DWORD					g_bMipmapBiasSet;				// 0x10045ae4
float					g_LastMipmapBias;				// 0x10045ae0
DWORD					g_bDitherSet;					// 0x10045adc
long					g_LastDither;					// 0x10045ad8
DWORD					g_bBilinearSet;					// 0x10045ad4
long					g_LastBilinear;					// 0x10045ad0

// The table (.data 0x10041194, 95 entries).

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
//	ROUTINE:	dalloc   [0x10010150]
// ----------------------------------------------------------------------- //

void* dalloc(unsigned long size)
{
	void *ret;

	ret = malloc(size);
	if(!ret && g_pStruct)
		g_pStruct->ConsolePrint("d3drender.dll: out of memory");

	return(ret);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	dalloc_z   [0x10010190]
// ----------------------------------------------------------------------- //

void* dalloc_z(unsigned long size)
{
	void *ret;

	ret = malloc(size);
	if(!ret)
	{
		if(g_pStruct)
			g_pStruct->ConsolePrint("d3drender.dll: out of memory");
	}
	else
	{
		memset(ret, 0, size);
	}

	return(ret);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	dfree   [0x100101e0]
// ----------------------------------------------------------------------- //

void dfree(void *ptr)
{
	if(ptr)
		free(ptr);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	AddDebugMessage   [0x10010200]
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
		// characters (for example a long device name) writes past str.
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
//	ROUTINE:	AddConsoleVariables   [0x10010250]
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
//	ROUTINE:	ReadConsoleVariables   [0x100102f0]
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

	d3d_SetGamma();

	if(g_bNoLightmaps)
		g_CV_LightMap = 0;
}
