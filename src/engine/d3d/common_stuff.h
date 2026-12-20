// common_stuff.h -- memory, debug output and console variables of d3d.ren
// (common_stuff.cpp, 0x10010150 .. 0x10010390).

#ifndef __COMMON_STUFF_H__
#define __COMMON_STUFF_H__

	#include "renderstruct.h"


	// A console variable of the renderer (0x14 bytes). The table is at
	// 0x10041194 (95 entries). Read gives the value to m_pIntVal (as an
	// int) or to m_pFloatVal.
	struct ConVar
	{
		char		*m_pName;			// 0x00
		long		*m_pIntVal;			// 0x04
		float		*m_pFloatVal;		// 0x08
		float		m_DefaultVal;		// 0x0c
		HRENDERVAR	m_hVar;				// 0x10
	};


	// The engine's RenderStruct (RenderDLLSetup keeps the pointer).
	extern RenderStruct	*g_pStruct;			// 0x10045c84

	// d3d_Init sets it to 0. InitDevice sets it when the device cannot
	// do lightmaps. ReadConsoleVariables then sets LightMap to 0.
	extern long			g_bNoLightmaps;		// 0x10045c3c (?)

	// The console variables with a value (.data).
	extern float  g_CV_EnvPanSpeed;          // 0x10041100
	extern long   g_CV_DrawWorld;            // 0x10041104
	extern float  g_CV_ShadowZRange;         // 0x10041108
	extern long   g_CV_CloudMapLight;        // 0x1004110c
	extern float  g_CV_SkyScale;             // 0x10041110
	extern float  g_CV_Gamma;                // 0x10041114
	extern float  g_CV_MipmapDist;           // 0x10041118
	extern long   g_CV_UseDX6Commands;       // 0x1004111c
	extern long   g_CV_LightAddPoly;         // 0x10041120
	extern long   g_CV_FogR;                 // 0x10041124
	extern long   g_CV_FogG;                 // 0x10041128
	extern long   g_CV_FogB;                 // 0x1004112c
	extern float  g_CV_FogFarZ;              // 0x10041130
	extern float  g_CV_ModelDist1;           // 0x10041134
	extern float  g_CV_ModelDist2;           // 0x10041138
	extern float  g_CV_ModelDist3;           // 0x1004113c
	extern long   g_CV_ClearScreen;          // 0x1004114c
	extern long   g_CV_DrawEnable;           // 0x10041150
	extern long   g_CV_DrawSky;              // 0x10041154
	extern long   g_CV_TextureModels;        // 0x10041158
	extern long   g_CV_DrawSprites;          // 0x1004115c
	extern long   g_CV_DrawPolyGrids;        // 0x10041160
	extern long   g_CV_DynamicLight;         // 0x10041164
	extern long   g_CV_LightModels;          // 0x10041168
	extern long   g_CV_ModelFullbrite;       // 0x1004116c
	extern long   g_CV_ShadowLodOffset;      // 0x10041170
	extern long   g_CV_MaxModelShadows;      // 0x10041174
	extern float  g_CV_LodScale;             // 0x10041178
	extern long   g_CV_DrawParticles;        // 0x1004117c
	extern long   g_CV_DrawModels;           // 0x10041180
	extern long   g_CV_DrawLineSystems;      // 0x10041184
	extern long   g_CV_LightMap;             // 0x10041188
	extern long   g_CV_Dither;               // 0x1004118c
	extern long   g_CV_TintModels;           // 0x10041190

	// The console variables without a value (.bss).
	extern long   g_CV_Bilinear;             // 0x10045b14
	extern long   g_CV_LightmapsOnly;        // 0x10045b18
	extern long   g_CV_DrawFlat;             // 0x10045b20
	extern long   g_CV_ShowPolyCounts;       // 0x10045b24
	extern long   g_CV_RenderDebug;          // 0x10045b28
	extern float  g_CV_MipmapBias;           // 0x10045b30
	extern long   g_CV_ModelBoxes;           // 0x10045b34
	extern long   g_CV_Wireframe;            // 0x10045b38
	extern long   g_CV_LodOffset;            // 0x10045b3c
	extern long   g_CV_ShowTextureCounts;    // 0x10045b40
	extern long   g_CV_FastLight;            // 0x10045b44
	extern long   g_CV_ShadowLight;          // 0x10045b48
	extern long   g_CV_ShowSplits;           // 0x10045b4c
	extern long   g_CV_DrawAll;              // 0x10045b50
	extern long   g_CV_ShowFillInfo;         // 0x10045b54
	extern long   g_CV_BumpMap;              // 0x10045b58
	extern long   g_CV_ShowTextureUpload;    // 0x10045b5c
	extern long   g_CV_MipmapOffset;         // 0x10045b60
	extern long   g_CV_ShowFullbriteModels;  // 0x10045b64
	extern long   g_CV_Texture4444;          // 0x10045b68
	extern long   g_CV_LockPVS;              // 0x10045b6c
	extern float  g_CV_SkyFogFarZ;           // 0x10045b8c
	extern float  g_CV_SkyFogNearZ;          // 0x10045b90
	extern float  g_CV_FogNearZ;             // 0x10045b94
	extern long   g_CV_FogEnable;            // 0x10045b98
	extern long   g_CV_Force2Pass;           // 0x10045b9c
	extern long   g_CV_MMXRast;              // 0x10045ba0
	extern long   g_CV_RefRast;              // 0x10045ba4
	extern long   g_CV_RGBRast;              // 0x10045ba8
	extern long   g_CV_CoolFog;              // 0x10045bac
	extern long   g_CV_ModelWarble;          // 0x10045bb0
	extern long   g_CV_Force1Pass;           // 0x10045bb4
	extern long   g_CV_InvertHack;           // 0x10045bb8
	extern long   g_CV_TripleBuffer;         // 0x10045bbc
	extern long   g_CV_GroupOffset0;         // 0x10045bc0
	extern long   g_CV_GroupOffset1;         // 0x10045bc4
	extern long   g_CV_GroupOffset2;         // 0x10045bc8
	extern long   g_CV_GroupOffset3;         // 0x10045bcc
	extern long   g_CV_GroupOffset4;         // 0x10045bd0
	extern long   g_CV_GroupOffset5;         // 0x10045bd4
	extern long   g_CV_GroupOffset6;         // 0x10045bd8
	extern long   g_CV_GroupOffset7;         // 0x10045bdc
	extern long   g_CV_GroupOffset8;         // 0x10045be0
	extern long   g_CV_GroupOffset9;         // 0x10045be4
	extern long   g_CV_ShowSkySplits;        // 0x10045be8
	extern long   g_CV_OptimizeSurfaces;     // 0x10045bec
	extern long   g_CV_MasterPaletteMode;    // 0x10045bf0
	extern long   g_CV_EnvMapEnable;         // 0x10045bf4
	extern long   g_CV_EnvMapAll;            // 0x10045bf8
	extern float  g_CV_EnvScale;             // 0x10045bfc
	extern long   g_CV_ShowPVS;              // 0x10045c00
	extern long   g_CV_BrightRamps;          // 0x10045c04
	extern float  g_CV_WarbleScale;          // 0x10045c10
	extern float  g_CV_WarbleSpeed;          // 0x10045c14
	extern long   g_CV_FixTJunc;             // 0x10045c18
	extern long   g_CV_FilterOptimized;      // 0x10045c1c
	extern float  g_CV_LightSaturate;        // 0x10045c28
	extern long   g_CV_Saturate;             // 0x10045c2c
	extern float  g_CV_SoftBrightScale;      // 0x10045c50
	extern long   g_CV_DrawGuns;             // 0x10045c7c
	extern float  g_CV_ColorScale;           // 0x10045c80


	void*	dalloc(unsigned long size);							// 0x10010150
	void*	dalloc_z(unsigned long size);						// 0x10010190
	void	dfree(void *ptr);									// 0x100101e0
	void	AddDebugMessage(int debugLevel, char *pMsg, ...);	// 0x10010200
	void	AddConsoleVariables();								// 0x10010250
	void	ReadConsoleVariables();								// 0x100102f0

	// conparse.cpp
	void			MyStrUpr(char *pStr);						// 0x10010390
	unsigned long	CountBits(unsigned long val);				// 0x100103e0

#endif  // __COMMON_STUFF_H__
