// common_draw.h -- the frame state of soft.ren (common_draw.cpp,
// 0x10001000 .. 0x10003ee0, .bss 0x1003b3f0 .. 0x1003b96f).
//
// The files of soft.ren give their own (partial) layouts to the structures
// here. Only the tag names must agree, because the tag names are in the
// mangled names of the globals and of the functions. Include this header
// after the definition of DVector (the SDK's _CVector<float>, or a local
// copy of it with the same name).
//
// icl puts the .bss of a file in the reverse order of definition. The
// definitions in common_draw.cpp are thus in the order of the addresses,
// from the highest to the lowest. Do not change that order.

#ifndef __COMMON_DRAW_H__
#define __COMMON_DRAW_H__

	#include <windows.h>


	template<class T> class _CVector;

	struct ViewParams;
	struct ViewBox;
	struct SceneDesc;
	struct LTObject;
	struct WorldBsp;
	struct RenderWorld;
	struct WorldObj;
	struct PanInfo;
	struct ClipVert;
	struct LitPolyLink;
	struct DRotation_t;
	struct Leaf;
	struct StructBank_t;


	// ------------------------------------------------------------------ //
	// The globals (from the highest address to the lowest).
	// ------------------------------------------------------------------ //

	// The polygons that the dynamic lights touch (drawlight.cpp), and
	// the StdLith banks of their links.
	extern LitPolyLink		*g_LitPolys;			// 0x1003b96c
	extern long				g_nLitPolies;			// 0x1003b968
	extern StructBank_t		g_LightLinkBank;		// 0x1003b94c
	extern StructBank_t		g_LitPolyBank;			// 0x1003b930
	extern StructBank_t		g_WorldBank12;			// 0x1003b914 (12-byte structures: the sky portals)

	// The engine data at RenderStruct +0xe0: the global pan texture (the
	// sky pan and the cloud map) and its scale and offset.
	extern PanInfo			*g_pGlobalPan;			// 0x1003b910
	extern WorldObj			*g_pMainWorld;			// 0x1003b90c (the world object of the scene)
	extern SceneDesc		*g_pSceneDesc;			// 0x1003b908 (the scene of the frame)
	extern WorldBsp			*g_pWorldBsp;			// 0x1003b904 (the BSP of the main world)
	extern RenderWorld		*g_pRenderWorld;		// 0x1003b900 (the data of the main world)
	extern WORD				g_CurFrameCode;			// 0x1003b8fc (the frame code of the world)
	extern WORD				g_CurObjectFrameCode;	// 0x1003b8f8 (SceneDesc +0x6c)

	// The global light scale (SceneDesc +0x50, 0..1).
	extern _CVector<float>	g_vLightScale;			// 0x1003b8d4
	extern _CVector<float>	g_LightScale255;		// 0x1003b8c8 (g_vLightScale * 255)
	extern _CVector<float>	g_LightScale;			// 0x1003b8bc (g_vLightScale / 255)
	// The light scale as a D3D color (B, G, R, A = 0xff): the diffuse
	// color of the lightmap vertices.
	extern DWORD			g_LMColor;				// 0x1003b8b8
	// The alpha of the object that is drawn (0xff at the frame start).
	extern BYTE				g_CurObjectAlpha;		// 0x1003b8b4

	// The frame counters (soft_InitFrame sets them to 0, ShowPolyCounts
	// shows them).
	extern DWORD			g_nWorldPoliesDrawn;		// 0x1003b8b0
	extern DWORD			g_nWorldPoliesProcessed;	// 0x1003b8ac
	extern DWORD			g_nModelTrisDrawn;			// 0x1003b8a4
	extern DWORD			g_nParticlesDrawn;			// 0x1003b8a0
	extern DWORD			g_nLightTests;				// 0x1003b89c
	extern DWORD			g_nClipTests;				// 0x1003b898
	extern DWORD			g_nLeavesVisible;			// 0x1003b894
	extern DWORD			g_nSkyPortals;				// 0x1003b890
	extern DWORD			g_nSkyPolies;				// 0x1003b88c
	extern DWORD			g_nTrianglesDrawn;			// 0x1003b888
	extern float			g_fFillArea;				// 0x1003b884
	extern DWORD			g_nTextureUploadSaves;		// 0x1003b880
	extern DWORD			g_nLitPoliesUploaded;		// 0x1003b87c

	// The dynamic lights of the frame.
	extern LTObject			*g_DynamicLights[40];		// 0x1003b7dc
	extern DWORD			g_nDynamicLights;			// 0x1003b7d8

	extern DWORD			g_nTextureBinds;			// 0x1003b7d4
	extern DWORD			g_nTextureUploads;			// 0x1003b7d0
	extern DWORD			g_nLightPolysRejected;		// 0x1003b7cc
	extern Leaf				*g_pViewLeaf;				// 0x1003b7c8 (the leaf of the eye)

	extern ViewParams		g_ViewParams;				// 0x1003b3fc (0x3c0 bytes)

	// The clip scratch buffer of the frame (the second argument of
	// soft_InitFrame: a buffer on the stack of soft_RenderScene).
	extern ClipVert			*g_pClipScratch;			// 0x1003b3f8
	// The clip planes of the polygon that is drawn (CPLANE_ flags).
	extern DWORD			g_ClipFlags;				// 0x1003b3f4


	// ------------------------------------------------------------------ //
	// The functions.
	// ------------------------------------------------------------------ //

	void	soft_GetDynamicLightColor(LTObject *pObj, _CVector<float> *pColor);		// 0x10001000
	void	soft_GetFogColor(_CVector<float> *pPos, BYTE *pColor);					// 0x10001120 (writes pColor[3])
	void	soft_TermWorldBanks();													// 0x10001990
	void	soft_InitWorldBanks();													// 0x100019c0
	void	soft_ClearWorldBankList();												// 0x10001a30
	int		soft_InitFrame(SceneDesc *pDesc, void *pClipScratch);					// 0x10001a40
	int		soft_InitViewParams(ViewParams *pParams, ViewBox *pBox,
				float xFov, float yFov, float nearZ, float farZ,
				_CVector<float> *pPos, DRotation_t *pRot, _CVector<float> *pScale);	// 0x10002340

#endif  // __COMMON_DRAW_H__
