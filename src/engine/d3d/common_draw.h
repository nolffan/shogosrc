// common_draw.h -- the frame state of d3d.ren (common_draw.cpp,
// 0x1000c8f0 .. 0x1000f6c0, .bss 0x10045510 .. 0x10045a8f).
//
// The files of d3d.ren give their own (partial) layouts to the structures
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
	extern LitPolyLink		*g_LitPolys;			// 0x10045a8c
	extern long				g_nLitPolies;			// 0x10045a88
	extern StructBank_t		g_LightLinkBank;		// 0x10045a6c
	extern StructBank_t		g_LitPolyBank;			// 0x10045a50
	extern StructBank_t		g_WorldBank12;			// 0x10045a34 (12-byte structures: the sky portals)

	// The engine data at RenderStruct +0xe0: the global pan texture (the
	// sky pan and the cloud map) and its scale and offset.
	extern PanInfo			*g_pGlobalPan;			// 0x10045a30
	extern WorldObj			*g_pMainWorld;			// 0x10045a2c (the world object of the scene)
	extern SceneDesc		*g_pSceneDesc;			// 0x10045a28 (the scene of the frame)
	extern WorldBsp			*g_pWorldBsp;			// 0x10045a24 (the BSP of the main world)
	extern RenderWorld		*g_pRenderWorld;		// 0x10045a20 (the data of the main world)
	extern WORD				g_CurFrameCode;			// 0x10045a1c (the frame code of the world)
	extern WORD				g_CurObjectFrameCode;	// 0x10045a18 (SceneDesc +0x6c)

	// The global light scale (SceneDesc +0x50, 0..1).
	extern _CVector<float>	g_vLightScale;			// 0x100459f4
	// The light scale as a D3D color (B, G, R, A = 0xff): the diffuse
	// color of the lightmap vertices.
	extern DWORD			g_LMColor;				// 0x100459d8
	// The alpha of the object that is drawn (0xff at the frame start).
	extern BYTE				g_CurObjectAlpha;		// 0x100459d4

	// The frame counters (d3d_InitFrame sets them to 0, ShowPolyCounts
	// shows them).
	extern DWORD			g_nWorldPoliesDrawn;		// 0x100459d0
	extern DWORD			g_nWorldPoliesProcessed;	// 0x100459cc
	extern DWORD			g_nModelTrisDrawn;			// 0x100459c4
	extern DWORD			g_nParticlesDrawn;			// 0x100459c0
	extern DWORD			g_nLightTests;				// 0x100459bc
	extern DWORD			g_nClipTests;				// 0x100459b8
	extern DWORD			g_nLeavesVisible;			// 0x100459b4
	extern DWORD			g_nSkyPortals;				// 0x100459b0
	extern DWORD			g_nSkyPolies;				// 0x100459ac
	extern DWORD			g_nTrianglesDrawn;			// 0x100459a8
	extern float			g_fFillArea;				// 0x100459a4
	extern DWORD			g_nTextureUploadSaves;		// 0x100459a0
	extern DWORD			g_nLitPoliesUploaded;		// 0x1004599c

	// The dynamic lights of the frame.
	extern LTObject			*g_DynamicLights[40];		// 0x100458fc
	extern DWORD			g_nDynamicLights;			// 0x100458f8

	extern DWORD			g_nTextureBinds;			// 0x100458f4
	extern DWORD			g_nTextureUploads;			// 0x100458f0
	extern DWORD			g_nLightPolysRejected;		// 0x100458ec
	extern Leaf				*g_pViewLeaf;				// 0x100458e8 (the leaf of the eye)

	extern ViewParams		g_ViewParams;				// 0x1004551c (0x3c0 bytes)

	// The clip scratch buffer of the frame (the second argument of
	// d3d_InitFrame: a buffer on the stack of d3d_RenderScene).
	extern ClipVert			*g_pClipScratch;			// 0x10045518
	// The clip planes of the polygon that is drawn (CPLANE_ flags).
	extern DWORD			g_ClipFlags;				// 0x10045514


	// ------------------------------------------------------------------ //
	// The functions.
	// ------------------------------------------------------------------ //

	void	d3d_GetDynamicLightColor(LTObject *pObj, _CVector<float> *pColor);		// 0x1000c8f0
	void	d3d_GetFogColor(_CVector<float> *pPos, BYTE *pColor);					// 0x1000ca20 (writes pColor[3])
	void	d3d_TermWorldBanks();													// 0x1000d190
	void	d3d_InitWorldBanks();													// 0x1000d1d0
	void	d3d_ClearWorldBankList();												// 0x1000d220
	int		d3d_InitFrame(SceneDesc *pDesc, void *pClipScratch);					// 0x1000d230
	int		d3d_InitViewParams(ViewParams *pParams, ViewBox *pBox,
				float xFov, float yFov, float nearZ, float farZ,
				_CVector<float> *pPos, DRotation_t *pRot, _CVector<float> *pScale);	// 0x1000daf0

	// The sizes of the clippers' arrays (lmclip.cpp, drawmodel_tri.cpp,
	// drawlightmaps.cpp).
	//
	// RETAIL BUG: no function tests the vertex count of a polygon against
	// these arrays. A clipper keeps a flag for each vertex in inside[50];
	// d3d_DrawLMPoly, d3d_DrawPanLMPoly and d3d_DrawLMOnlyPoly copy the
	// vertices to verts[64]; d3d_DrawMultiPassPolies gives the clippers
	// clipBuffer[512] for their output (each clipper keeps its output and
	// moves the pointer two times its vertex count). A polygon of more
	// vertices writes past the array, on the stack.
	//
	// RETAIL BUG: the clip scratch buffer of a frame (g_pClipScratch,
	// FrameInfo in d3d_draw.cpp, on the stack of d3d_RenderScene) has room
	// for 300 vertices (0x2580 bytes). The clippers ClipNear .. ClipFar
	// (drawmodel_tri.cpp) put their output there, and each one moves the
	// pointer two times its vertex count. No function tests the vertex
	// count against the buffer: a polygon of 22 vertices that all 6 planes
	// cut can use 12 * 22 + 42 = 306 vertices, and a polygon of more
	// vertices writes past FrameInfo, on the stack.
	//
	// The modern build skips a polygon of more than CLIP_MAXVERTS vertices,
	// and its arrays have room for such a polygon: a clipper adds one
	// vertex at most (6 planes), and the clip buffer holds two times the
	// output of the 6 clippers. The clippers ClipNear .. ClipFar skip a
	// polygon of more than CLIP_INSIDE vertices, and the clip scratch
	// buffer (CLIP_SCRATCH vertices) holds two times the output of the 6
	// clippers for such a polygon.
#ifdef LITHTECH_MODERN
	#define CLIP_MAXVERTS	64
	#define CLIP_INSIDE		(CLIP_MAXVERTS + 6)
	#define LMCLIP_BUFFER	(2 * 6 * CLIP_INSIDE)
	#define CLIP_SCRATCH	(2 * 6 * (CLIP_INSIDE + 1))
#else
	#define CLIP_INSIDE		50
	#define LMCLIP_BUFFER	512
#endif

#endif  // __COMMON_DRAW_H__
