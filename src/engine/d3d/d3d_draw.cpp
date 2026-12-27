// d3d_draw.cpp -- the world polygon draw, Clear and RenderScene.
//
// d3d.ren 0x100104b0 .. 0x100126a0: 23 functions, 8688 bytes.
//
// The small Direct3D helpers (the clipper, the texture-stage and
// translucency states, the TL vertex pool), the deferred and flat world
// polygons, the ShowFillInfo measure, the draw mode (which function draws
// each kind of world polygon), the light-add polygon, Clear (0x74),
// RenderScene (0x90), and the init and term of the draw banks.
//
// Evidence: Register entries 0x10010904, 0x10010e24, 0x100119c4,
// 0x10011a44 and 0x10011ab8: 0x10010e20 .. 0x10011520 and 0x100119c0 ..
// 0x10011c50 are one TU. The strings of RenderScene come before the new
// pool of 0x100126a0. One .data1 pool (0x1004aa00 .. 0x1004aa6f).
//
// The 5 functions 0x100104b0 .. 0x10010890 were a separate stand-in
// (d3d_common.cpp). They are in this file now: 0x10010890 grows the TL
// vertex pool (.bss 0x10046010, 0x10046018), and these globals are in
// the .bss of this file (0x10045c88 .. 0x1004602f), between the globals
// that only this file uses. The pool of this file is the only pool
// between common_stuff and d3d_skyobjects.
//
// Related source: PH d3d_draw.cpp, d3d_clip.h
//
// Functions (retail address, size, name):
//   0x100104b0   432  d3d_ClipPoly (the inline ClipPoly, not inlined)
//   0x10010660   320  d3d_SetTextureModulate
//   0x100107a0   144  d3d_SetTranslucentStates
//   0x10010830    96  d3d_UnsetTranslucentStates
//   0x10010890   112  d3d_GrowTLVertPool
//   0x10010900    96  d3d_DeferPoly (register entry 0x10010904)
//   0x10010960  1216  d3d_DrawPolyFillInfo (not in the function list)
//   0x10010e20  1424  d3d_DrawPolyFlat (register entry 0x10010e24)
//   0x100113b0    32  d3d_FreeDeferredPolies
//   0x100113d0   256  d3d_SetDrawFunctions (static: eax only)
//   0x100114d0    80  d3d_DisableTexture
//   0x10011520    80  d3d_DrawDeferredPolies
//   0x10011570   960  d3d_DrawLightAddPoly (static: eax only)
//   0x10011930   144  d3d_Clear (RenderStruct 0x74)
//   0x100119c0   128  d3d_SetDrawMode (register entry 0x100119c4)
//   0x10011a40   112  d3d_DrawWorldPolies (register entry 0x10011a44)
//   0x10011ab0   208  d3d_SetD3DMat (register entry 0x10011ab8)
//   0x10011b80   208  d3d_SetTransforms
//   0x10011c50  2400  d3d_RenderScene (RenderStruct 0x90)
//   0x100125b0    80  d3d_TermDraw
//   0x10012600    32  dynamic initializer (g_vLastLightScale)
//   0x10012620   128  d3d_InitDraw


// Includes...

#include <string.h>
#include "d3d_state.h"
#ifndef ASSERT
	#define ASSERT(x)
#endif
#include "../lib/StdLith/struct_bank.h"


// Types...

#ifdef BLOOD2
// Blood II: the inline clippers and the types that they use.
#define B2_LMCLIP_OWN_TEXTURE
#include "../../engine-blood2/d3d/b2_lmclip.h"
#else
struct TLVec
{
	float	x, y, z;
};

// The 32-byte TL vertex (D3DTLVERTEX, FVF 0x1c4) as the clippers see it.
// This file keeps its own copy of ClipVert (clipvert.h has the shared
// one). With clipvert.h (the SDK DVector, which has a constructor)
// d3d_DrawPolyFillInfo and d3d_DrawPolyFlat change. The layout is the
// same.
struct ClipVert
{
	TLVec			m_vPos;				// +0x00
	float			m_fRHW;				// +0x0c
	DWORD			m_Diffuse;			// +0x10 (b, g, r, a)
	DWORD			m_Specular;			// +0x14
	float			m_fU;				// +0x18
	float			m_fV;				// +0x1c
};

struct TLMatrix
{
	float	m[4][4];
};

// The view of the frame (common_draw.cpp). Only the fields that this file
// uses.
struct ViewParams
{
	char		m_Pad00[0x1c];
	int			m_Left;					// +0x1c (0x10045538)
	int			m_Top;					// +0x20
	int			m_Right;				// +0x24
	int			m_Bottom;				// +0x28
	char		m_Pad2C[0x88 - 0x2c];
	float		m_NearZ;				// +0x88 (0x100455a4)
	char		m_Pad8C[0xdc - 0x8c];
	TLMatrix	m_mProjection;			// +0xdc (0x100455f8)
	TLMatrix	m_mWorldToCamera;		// +0x11c (0x10045638)
	TLMatrix	m_m15C;					// +0x15c
	TLMatrix	m_m19C;					// +0x19c
	TLMatrix	m_mFullTransform;		// +0x1dc (0x100456f8)
	float		m_fProjScaleX;			// +0x21c (0x10045738)
	float		m_fProjCenterX;			// +0x220
	float		m_fProjScaleY;			// +0x224
	float		m_fProjCenterY;			// +0x228
	float		m_fProjScaleZ;			// +0x22c
	float		m_fProjOffsetZ;			// +0x230
};
#endif

// One vertex of a world polygon (0x18 bytes).
struct WorldPolyVert
{
	TLVec		*m_pVert;				// +0x00
	DWORD		m_Data[5];
};

// A surface of the world (the parts that this file uses).
struct WorldSurface
{
	char		m_Pad00[0x50];
	DWORD		m_Flags;				// +0x50
};

#define SURF_DOUBLESIDED	0x80

// A world polygon (the parts that this file uses).
struct WorldPoly
{
	char			m_Pad00[0x10];
	WorldSurface	*m_pSurface;		// +0x10
	char			m_Pad14[0x40 - 0x14];
	WORD			m_nVerts;			// +0x40
	WORD			m_nTJuncVerts;		// +0x42
	WorldPolyVert	m_Verts[1];			// +0x44 (then the T-junction vertices)
};

// A polygon that is drawn after the world (0x18 bytes, StructBank).
struct DeferredPoly
{
	WorldPoly		*m_pPoly;			// +0x00
	DWORD			m_Reserved[3];
	DWORD			m_ClipFlags;		// +0x10
	DeferredPoly	*m_pNext;			// +0x14
};

typedef void (*DrawPolyFn)(WorldPoly *pPoly);

// The engine's object, as this file uses it.
struct LTObject
{
	BYTE			m_Unknown00[0x6e];
	char			m_ObjectType;			// 0x6e
};

// The scene description (the argument of RenderScene), as this file uses
// it.
#define DRAWMODE_OBJECTLIST		2

struct SceneDesc
{
	long			m_DrawMode;				// 0x00
	DWORD			*m_pTicks_Render_Objects;	// 0x04
	BYTE			m_Unknown08[0x5c - 0x08];
	DVector			m_GlobalLightAdd;		// 0x5c
	float			m_FrameTime;			// 0x68
	BYTE			m_Unknown6C[0xc4 - 0x6c];
	DVector			m_Pos;					// 0xc4 (?)
	BYTE			m_UnknownD0[0xe0 - 0xd0];
	LTObject		**m_pObjectList;		// 0xe0
	long			m_ObjectListSize;		// 0xe4
};

// The clip scratch buffer of a frame (0x2580 bytes on the stack: 300
// vertices of 0x20 bytes). d3d_InitFrame keeps its address in
// g_pClipScratch. RETAIL BUG: no function tests the vertex count against
// it (common_draw.h, CLIP_SCRATCH). The modern build has room for
// CLIP_SCRATCH vertices (the test below).
struct FrameInfo
{
#ifdef LITHTECH_MODERN
	BYTE			m_Data[2 * 6 * (64 + 6 + 1) * 0x20];
#else
	BYTE			m_Data[0x2580];
#endif
};

// The queues of the texture pass (drawoverlays.cpp, lmsurfaces.cpp,
// lmworld.cpp) and of the gouraud pass (drawgouraud.cpp).
struct PolyGroup;
struct GouraudGroup;

// The functions of each object type (drawobjects.cpp).
#define NUM_OBJECTTYPES		10

struct ObjectHandler
{
	void			(*m_ModuleInit)();
	void			(*m_ModuleTerm)();
	DWORD			m_bModuleInitted;
	void			(*m_PreFrameFn)();
	void			(*m_ProcessObjectFn)(LTObject *pObject);
};

// One color of the palette of a texture (?).
struct TexColor
{
	BYTE			m_Unknown;
	BYTE			m_R;					// (?)
	BYTE			m_G;
	BYTE			m_B;
};

struct TexPalette
{
	BYTE			m_Unknown00[0x18];
	TexColor		m_Colors[256];			// 0x18
};

// One mipmap of the engine's texture data (0x14 bytes).
struct TexMip
{
	DWORD			m_Width;				// 0x00
	DWORD			m_Height;				// 0x04
	long			m_Pitch;				// 0x08
	BYTE			*m_Data;				// 0x0c
	BYTE			*m_AlphaData;			// 0x10 (?)
};

// The engine's texture data (RenderStruct GetTexture returns it), as this
// file uses it.
struct TextureData
{
	BYTE			m_Unknown00[0x38];
	TexPalette		*m_pPalette;			// 0x38 (?)
	BYTE			m_Unknown3C[0x48 - 0x3c];
	TexMip			m_Mips[1];				// 0x48
};

// RenderStruct GetTexture: the second argument is a pointer (the header
// gives DBOOL).
typedef TextureData* (*GetTextureFn)(void *pTexture, DBOOL *pbFlag);

#define CPLANE_NEAR		0x01
#define CPLANE_FAR		0x02
#define CPLANE_LEFT		0x04
#define CPLANE_TOP		0x08
#define CPLANE_RIGHT	0x10
#define CPLANE_BOTTOM	0x20

#define CLEARSCREEN_SCREEN	1
#define CLEARSCREEN_RENDER	2


// Defined in other files (to headers at integration)

#include "common_draw.h"

#ifdef LITHTECH_MODERN
// FrameInfo has room for CLIP_SCRATCH vertices of 0x20 bytes.
typedef char FrameInfoSizeCheck[(sizeof(FrameInfo) == CLIP_SCRATCH * 0x20) ? 1 : -1];
#endif

// common_draw.cpp


void	d3d_FreeWorldBankList();						// 0x1000d130 (common_draw.cpp) (?)
void	d3d_ClearWorldBankList();						// 0x1000d220 (common_draw.cpp) (?)

// drawmodel.cpp
extern "C" float	g_100454ec;					// 0x100454ec (env map scale V)
extern "C" float	g_100454f0;					// 0x100454f0 (env map scale U)
extern "C" float	g_100454f4;					// 0x100454f4 (env map offset V)
extern "C" float	g_100454f8;					// 0x100454f8 (env map offset U)
extern float		g_fWarbleSpeed;				// 0x100453e8 (the warble time)
extern float		g_fWarbleScale;				// 0x100453e4 (its fraction)
void	d3d_RebuildWarbleTable();							// 0x1000c610

// drawobjects.cpp
extern ObjectHandler	g_ObjectHandlers[NUM_OBJECTTYPES];	// 0x100419a0
void	d3d_DrawObjects();								// 0x10020c10
void	d3d_ObjectsPreFrame();							// 0x10020cb0
void	d3d_FreeSkyPortals();							// 0x10023cc0 (drawsky.cpp)
void	d3d_InitSkyPortals();							// 0x100243e0 (drawsky.cpp)

// lightmap.cpp, tagnodes.cpp
void	lm_SetLightSaturate(float saturate);			// 0x1002abb0
void	d3d_DrawWorld();								// 0x10032d00 (?)

// The math library.
extern "C" double floor(double x);						// 0x10033a10

void	d3d_InitWorldBanks();							// 0x1000d1d0 (common_draw.cpp) (?)
void	d3d_TermWorldBanks();							// 0x1000d190 (common_draw.cpp)

// drawmodel_tri.cpp: the six clippers.
int ClipNear(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10005f20
int ClipLeft(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100061f0 (?)
int ClipTop(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100064c0 (?)
int ClipRight(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006780 (?)
int ClipBottom(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006a40 (?)
int ClipFar(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006d10 (?)

// The functions that the draw mode selects.
void	d3d_QueueGouraudPoly(WorldPoly *pPoly);			// 0x1001a0c0 (drawgouraud.cpp)
void	d3d_QueueTexturedPoly(WorldPoly *pPoly);		// 0x100217b0 (drawoverlays.cpp) (?)
void	d3d_QueueLightmapPoly(WorldPoly *pPoly);		// 0x1002bc20 (lmsurfaces.cpp) (?)
void	d3d_QueueLMPoly(struct LMWorldPoly *pPoly);		// 0x10030640 (drawlightmaps.cpp)

void	d3d_SetLightmapTextureStages();					// 0x10030700 (drawlightmaps.cpp)
void	d3d_ResetTextureStages();						// 0x10030800 (drawlightmaps.cpp)
void	Unknown58();									// 0x10032fa0 (worldtree.cpp, empty)
void	d3d_DrawOverlays();								// 0x10020d10 (drawoverlays.cpp) (?)
void	d3d_FlushLMTexGroups();							// 0x1002d440 (lmworld.cpp)
void	d3d_DrawMultiPassPolies();						// 0x10030070 (drawlightmaps.cpp)
void	d3d_SetGouraudBlend(int bAdditive);				// 0x1001ab70 (drawgouraud.cpp) (?)
void	d3d_FlushGouraudPolies();						// 0x1001abf0 (drawgouraud.cpp) (?)
void	d3d_UnsetGouraudBlend();						// 0x1001abc0 (drawgouraud.cpp) (?)


// Globals...
//
// .bss 0x10045c88 .. 0x1004602f. icl puts .bss in the reverse order of
// definition: the first global here has the highest address.

DVector			g_vLastLightScale(5.0f, 5.0f, 5.0f);	// 0x1004601c
ClipVert		*g_TLVertPool;							// 0x10046018
DWORD			g_nTLVertPool14;						// 0x10046014 (?) (RenderScene sets it to 0)
DWORD			g_nTLVertPool;							// 0x10046010
StructBank		g_ClipVertBank;							// 0x10045ff4
StructBank		g_DeferredPolyBank;						// 0x10045fd8
StructBank		g_PolyGroupBank;						// 0x10045fbc
PolyGroup		*g_pPolyGroups;							// 0x10045fb8: the texture groups of the textured polygons
GouraudGroup	*g_pGouraudPolies;						// 0x10045fb4: the gouraud groups
DeferredPoly	*g_pDeferredPolies;						// 0x10045fb0
BYTE			g_LightTableB[256];						// 0x10045eb0 (?)
BYTE			g_LightTableG[256];						// 0x10045db0 (?)
BYTE			g_LightTableR[256];						// 0x10045cb0 (?)
DWORD			g_bDrawGouraudFullbrites;						// 0x10045cac (?)
DrawPolyFn		g_pfnDrawTexturedPoly;					// 0x10045ca8
DrawPolyFn		g_pfnDrawLightmapPoly;					// 0x10045ca4
DrawPolyFn		g_pfnDrawDeferredPoly;					// 0x10045ca0
DrawPolyFn		g_pfnDrawGouraudPoly;					// 0x10045c9c
DWORD			g_nFramesSinceClear;					// 0x10045c98
DWORD			g_DrawFlag94;							// 0x10045c94 (?)
DWORD			g_DrawFlag90;							// 0x10045c90 (?)


// Inlines...

// Fills a light table: entry i is i * scale (in 16.16 fixed point).
inline void d3d_BuildLightTable(BYTE *pTable, float scale)
{
	DWORD i, step, value;

	step = (DWORD)(scale * 65536.0f);
	value = 0;
	i = 256;
	while(i--)
	{
		*pTable++ = (BYTE)(value >> 16);
		value += step;
	}
}

// The difference of two numbers (not negative).
inline float FLOAT_DIFF(float a, float b)
{
#ifdef BLOOD2
	return((b < a) ? (a - b) : (b - a));
#else
	return((a > b) ? (a - b) : (b - a));
#endif
}

#ifndef BLOOD2
// Clips a polygon against the planes in nClipFlags, into the clip scratch
// buffer. FALSE when nothing is left.
inline BOOL ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	int nVerts;
	BYTE cNear, cLeft, cTop, cRight, cBottom, cFar;

	pOut = (ClipVert*)g_pClipScratch;
	pVerts = *ppVerts;
	nVerts = *pnVerts;

	if(nClipFlags & CPLANE_NEAR)
	{
		if(!ClipNear(&cNear, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_LEFT)
	{
		if(!ClipLeft(&cLeft, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_TOP)
	{
		if(!ClipTop(&cTop, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_RIGHT)
	{
		if(!ClipRight(&cRight, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_BOTTOM)
	{
		if(!ClipBottom(&cBottom, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(!(nClipFlags & CPLANE_FAR) ||
		ClipFar(&cFar, &pVerts, &nVerts, &pOut))
	{
		*ppVerts = pVerts;
		*pnVerts = nVerts;
		return(TRUE);
	}

	return(FALSE);
}

// Non-homogenous matrix multiply (matrix_ops.h MatVMul_InPlace).
inline void TL_MatVMul_InPlace(TLMatrix *pMat, TLVec *pSrc)
{
	TLVec temp;

	temp.x = pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3];
	temp.y = pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3];
	temp.z = pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3];
	pSrc->x = temp.x; pSrc->y = temp.y; pSrc->z = temp.z;
}

// Matrix multiply with the homogenous divide (MatVMul_InPlace_H).
inline float TL_MatVMul_InPlace_H(TLMatrix *pMat, TLVec *pSrc)
{
	float one_over_w = 1.0f / (pMat->m[3][0]*pSrc->x + pMat->m[3][1]*pSrc->y + pMat->m[3][2]*pSrc->z + pMat->m[3][3]);
	TLVec temp;

	temp.x = one_over_w * (pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3]);
	temp.y = one_over_w * (pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3]);
	temp.z = one_over_w * (pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3]);

	pSrc->x = temp.x; pSrc->y = temp.y; pSrc->z = temp.z;
	return(one_over_w);
}

// Projects a camera-space vertex to the screen.
inline void d3d_ProjectTLVert(ClipVert *pVert)
{
	float rhw;

	rhw = 1.0f / pVert->m_vPos.z;
	pVert->m_fRHW = rhw;
	pVert->m_vPos.x = (pVert->m_vPos.x*g_ViewParams.m_fProjScaleX + pVert->m_vPos.z*g_ViewParams.m_fProjCenterX) * rhw;
	pVert->m_vPos.y = (pVert->m_vPos.y*g_ViewParams.m_fProjScaleY + pVert->m_vPos.z*g_ViewParams.m_fProjCenterY) * rhw;
	pVert->m_vPos.z = (pVert->m_vPos.z*g_ViewParams.m_fProjScaleZ + g_ViewParams.m_fProjOffsetZ) * rhw;
}

// Transforms the vertices to the screen. Clips them first if g_ClipFlags
// says so. FALSE when nothing is left.
inline BOOL d3d_XFormClip(ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pVert;
	int i;

	if(g_ClipFlags)
	{
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			TL_MatVMul_InPlace(&g_ViewParams.m_mWorldToCamera, &pVert->m_vPos);
			pVert++;
		}

		if(!ClipPoly(g_ClipFlags, ppVerts, pnVerts))
			return(FALSE);

		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			d3d_ProjectTLVert(pVert);
			pVert++;
		}
	}
	else
	{
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			pVert->m_fRHW = TL_MatVMul_InPlace_H(&g_ViewParams.m_mFullTransform, &pVert->m_vPos);
			pVert++;
		}
	}

	return(TRUE);
}
#endif

// Sets a D3D matrix to the identity.
inline void D3DMat_Identity(D3DMATRIX *pMat)
{
	pMat->_11 = 1.0f; pMat->_12 = 0.0f; pMat->_13 = 0.0f; pMat->_14 = 0.0f;
	pMat->_21 = 0.0f; pMat->_22 = 1.0f; pMat->_23 = 0.0f; pMat->_24 = 0.0f;
	pMat->_31 = 0.0f; pMat->_32 = 0.0f; pMat->_33 = 1.0f; pMat->_34 = 0.0f;
	pMat->_41 = 0.0f; pMat->_42 = 0.0f; pMat->_43 = 0.0f; pMat->_44 = 1.0f;
}

// Takes the texture off the current texture stage.
inline void d3d_UnsetTexture()
{
	if(g_pCurTexture[g_CurTextureStage])
	{
		g_pD3DDevice->SetTexture(0, NULL);
		g_pCurTexture[g_CurTextureStage] = NULL;
	}
}


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ClipPoly   [0x100104b0]
//
//	PURPOSE:	ClipPoly for the other files (lmsurfaces).
// ----------------------------------------------------------------------- //

BOOL d3d_ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	int nVerts;
	BYTE cNear, cLeft, cTop, cRight, cBottom, cFar;

	pOut = (ClipVert*)g_pClipScratch;
	pVerts = *ppVerts;
	nVerts = *pnVerts;

	if(nClipFlags & CPLANE_NEAR)
	{
		if(!ClipNear(&cNear, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_LEFT)
	{
		if(!ClipLeft(&cLeft, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_TOP)
	{
		if(!ClipTop(&cTop, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_RIGHT)
	{
		if(!ClipRight(&cRight, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_BOTTOM)
	{
		if(!ClipBottom(&cBottom, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(!(nClipFlags & CPLANE_FAR) ||
		ClipFar(&cFar, &pVerts, &nVerts, &pOut))
	{
		*ppVerts = pVerts;
		*pnVerts = nVerts;
		return(TRUE);
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetTextureModulate   [0x10010660]
//
//	PURPOSE:	Sets stage 0 to texture * diffuse (color and alpha).
// ----------------------------------------------------------------------- //

void d3d_SetTextureModulate()
{
	if(g_CV_UseDX6Commands)
	{
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
		g_pD3DDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
	}
	else
	{
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATEALPHA);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetTranslucentStates   [0x100107a0]
// ----------------------------------------------------------------------- //

void d3d_SetTranslucentStates()
{
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_UnsetTranslucentStates   [0x10010830]
//
// NEAR: retail gets the stack address for the call with "lea" before
// "add esp,-N". Ours gets it after the add, with "mov reg,N; add reg,esp".
// This is the same in all of d3d.ren (about 15 functions). No source form
// or icl option changes it.
// ----------------------------------------------------------------------- //

void d3d_UnsetTranslucentStates(int bZWrite)
{
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
	if(bZWrite)
	{
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GrowTLVertPool   [0x10010890]
//
//	PURPOSE:	Makes the TL vertex pool hold nWanted vertices.
// ----------------------------------------------------------------------- //

BOOL d3d_GrowTLVertPool(DWORD nWanted)
{
	ClipVert *pNew;

	pNew = (ClipVert*)dalloc(nWanted * sizeof(ClipVert));
	if(!pNew)
		return(FALSE);

	memcpy(pNew, g_TLVertPool, g_nTLVertPool * sizeof(ClipVert));
	if(g_TLVertPool)
		dfree(g_TLVertPool);

	g_TLVertPool = pNew;
	g_nTLVertPool = nWanted;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DeferPoly   [0x10010900]
//
//	PURPOSE:	Puts a polygon on the deferred list (it is drawn flat
//				after the world).
// ----------------------------------------------------------------------- //

void d3d_DeferPoly(WorldPoly *pPoly)
{
	DeferredPoly *pDeferred;

	pDeferred = (DeferredPoly*)sb_Allocate(&g_DeferredPolyBank);
#ifdef LITHTECH_MODERN
	if(!pDeferred)
		return;
#endif
	pDeferred->m_pPoly = pPoly;
	pDeferred->m_pNext = g_pDeferredPolies;
	pDeferred->m_ClipFlags = g_ClipFlags;
	g_pDeferredPolies = pDeferred;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawPolyFillInfo   [0x10010960]
//
//	PURPOSE:	ShowFillInfo: adds the screen area of the polygon to
//				g_fFillArea and draws the polygon later.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
#ifdef LITHTECH_MODERN
	#define MAX_FILLPOLY_VERTS	CLIP_MAXVERTS
	#define MAX_FLATPOLY_VERTS	CLIP_MAXVERTS
#else
	#define MAX_FILLPOLY_VERTS	30		// the counts of the array constructor
	#define MAX_FLATPOLY_VERTS	40
#endif

// Two times the screen area of a triangle (0x10017d80; the register
// entry is 0x10017d8c).
float d3d_GetTriArea2(ClipVert *pV0, ClipVert *pV1, ClipVert *pV2)
{
	return(pV0->m_vPos.x*pV1->m_vPos.y - pV1->m_vPos.x*pV0->m_vPos.y
		+ pV0->m_vPos.y*pV2->m_vPos.x - pV0->m_vPos.x*pV2->m_vPos.y
		+ pV2->m_vPos.y*pV1->m_vPos.x - pV2->m_vPos.x*pV1->m_vPos.y);
}

void d3d_DrawPolyFillInfo(WorldPoly *pPoly)
{
	ClipVert verts[MAX_FILLPOLY_VERTS], *pVerts, *pOut;
	WorldPolyVert *pVert;
	int nVerts;
	WORD i;
	float fArea;

#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(pPoly->m_nVerts > CLIP_MAXVERTS)
		return;
#endif

	nVerts = pPoly->m_nVerts;
	pVerts = verts;
	pVert = pPoly->m_Verts;
	pOut = verts;
	for(i=nVerts; i > 0; i--)
	{
		pOut->m_vPos.x = pVert->m_pVert->x;
		pOut->m_vPos.y = pVert->m_pVert->y;
		pOut->m_vPos.z = pVert->m_pVert->z;
		pVert++;
		pOut++;
	}

	if(d3d_XFormClipTL(&pVerts, &nVerts))
	{
		fArea = 0.0f;
		for(i=0; i < nVerts-2; i++)
			fArea += d3d_GetTriArea2(&pVerts[0], &pVerts[i+1], &pVerts[i+2]);

		if(pPoly->m_pSurface->m_Flags & SURF_DOUBLESIDED)
			fArea += fArea;

		g_fFillArea += fArea * 0.5f;
		d3d_DeferPoly(pPoly);
	}
}
#else
void d3d_DrawPolyFillInfo(WorldPoly *pPoly)
{
#ifdef LITHTECH_MODERN
	ClipVert verts[CLIP_MAXVERTS];
#else
	ClipVert verts[32];
#endif
	ClipVert *pVerts;
	int nVerts;
	WORD i, iTri;
	float fArea;

#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(pPoly->m_nVerts > CLIP_MAXVERTS)
		return;
#endif

	nVerts = pPoly->m_nVerts;
	pVerts = verts;
	for(i=0; i < pPoly->m_nVerts; i++)
	{
		verts[i].m_vPos.x = pPoly->m_Verts[i].m_pVert->x;
		verts[i].m_vPos.y = pPoly->m_Verts[i].m_pVert->y;
		verts[i].m_vPos.z = pPoly->m_Verts[i].m_pVert->z;
	}

	if(!d3d_XFormClip(&pVerts, &nVerts))
		return;

	fArea = 0.0f;
	for(iTri=0; iTri < nVerts-2; iTri++)
	{
		fArea += pVerts[iTri+1].m_vPos.y * pVerts[0].m_vPos.x - pVerts[iTri+1].m_vPos.x * pVerts[0].m_vPos.y
			+ pVerts[0].m_vPos.y * pVerts[iTri+2].m_vPos.x - pVerts[0].m_vPos.x * pVerts[iTri+2].m_vPos.y
			+ pVerts[iTri+1].m_vPos.x * pVerts[iTri+2].m_vPos.y - pVerts[iTri+1].m_vPos.y * pVerts[iTri+2].m_vPos.x;
	}

	if(pPoly->m_pSurface->m_Flags & SURF_DOUBLESIDED)
		fArea += fArea;

	g_fFillArea += fArea * 0.5f;
	d3d_DeferPoly(pPoly);
}
#endif


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawPolyFlat   [0x10010e20]
//
//	PURPOSE:	DrawFlat and ShowSplits: draws the polygon in one color
//				(the address of its surface, or of the polygon).
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
// Transforms, clips and draws a polygon.
inline void d3d_DrawTLPoly(ClipVert *pVerts, int nVerts)
{
	if(d3d_XFormClipTL(&pVerts, &nVerts))
	{
		g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
			D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
		g_nWorldPoliesDrawn++;
	}
}

struct SPolyVertex;
void	d3d_GetPolyVertices(WorldPoly *pPoly, SPolyVertex **ppVerts, DWORD *pnVerts);		// 0x10008f20 (drawworldmodel.cpp)

void d3d_DrawPolyFlat(WorldPoly *pPoly)
{
	ClipVert verts[MAX_FLATPOLY_VERTS], *pOut;
	WorldPolyVert *pVert;
	DWORD nPolyVerts;
	int i;
	DWORD color;

	if(g_CV_ShowSplits)
		color = (DWORD)pPoly;
	else
		color = (DWORD)pPoly->m_pSurface;

	d3d_UnsetTexture();
	d3d_GetPolyVertices(pPoly, (SPolyVertex**)&pVert, &nPolyVerts);
#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(nPolyVerts > CLIP_MAXVERTS)
		return;
#endif

	pOut = verts;
	for(i=nPolyVerts; i > 0; i--)
	{
		pOut->m_vPos.x = pVert->m_pVert->x;
		pOut->m_vPos.y = pVert->m_pVert->y;
		pOut->m_vPos.z = pVert->m_pVert->z;
		pOut->m_Diffuse = color;
		pVert++;
		pOut++;
	}

	g_nTrianglesDrawn += nPolyVerts - 2;
	d3d_DrawTLPoly(verts, nPolyVerts);
}
#else
void d3d_DrawPolyFlat(WorldPoly *pPoly)
{
#ifdef LITHTECH_MODERN
	ClipVert verts[CLIP_MAXVERTS];
#else
	ClipVert verts[40];
#endif
	ClipVert *pVerts;
	int nVerts, i;
	WorldPolyVert *pPolyVerts;
	DWORD color;

	if(!g_CV_ShowSplits)
		color = (DWORD)pPoly->m_pSurface;
	else
		color = (DWORD)pPoly;

	d3d_UnsetTexture();

	if(!g_CV_FixTJunc)
	{
		pPolyVerts = pPoly->m_Verts;
		nVerts = pPoly->m_nVerts;
	}
	else
	{
		pPolyVerts = &pPoly->m_Verts[pPoly->m_nVerts];
		nVerts = pPoly->m_nTJuncVerts;
	}
#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h, M-B10): no test of the vertex count.
	if(nVerts > CLIP_MAXVERTS)
		return;
#endif

	pVerts = verts;
	for(i=0; i < nVerts; i++)
	{
		pVerts->m_vPos.x = pPolyVerts->m_pVert->x;
		pVerts->m_vPos.y = pPolyVerts->m_pVert->y;
		pVerts->m_vPos.z = pPolyVerts->m_pVert->z;
		pVerts->m_Diffuse = color;
		pPolyVerts++;
		pVerts++;
	}

	g_nTrianglesDrawn += nVerts - 2;

	pVerts = verts;
	if(!d3d_XFormClip(&pVerts, &nVerts))
		return;

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
		D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
	g_nWorldPoliesDrawn++;
}
#endif


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FreeDeferredPolies   [0x100113b0]
// ----------------------------------------------------------------------- //

void d3d_FreeDeferredPolies(DeferredPoly *pList)
{
	DeferredPoly *pNext;

	while(pList)
	{
		pNext = pList->m_pNext;
		sb_Free(&g_DeferredPolyBank, pList);
		pList = pNext;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetDrawFunctions   [0x100113d0]
//
//	PURPOSE:	Selects the function that draws each kind of world
//				polygon.
// ----------------------------------------------------------------------- //

static void d3d_SetDrawFunctions(int mode)
{
	DrawPolyFn pFn;

	g_pfnDrawGouraudPoly = d3d_QueueGouraudPoly;
	g_pfnDrawDeferredPoly = d3d_DeferPoly;
	g_pfnDrawTexturedPoly = d3d_QueueTexturedPoly;

	// The order of the stores in each block is the retail order of the
	// statements: icl stores to these non-static globals in the reverse
	// order (the data-table check, 2026-12-22: with the other order each
	// store went to the other global of the pair; the values were the same).
	if(g_bForce1Pass)
	{
		pFn = (DrawPolyFn)d3d_QueueLMPoly;
		g_pfnDrawTexturedPoly = pFn;
		g_pfnDrawLightmapPoly = pFn;
	}
	else
	{
		g_pfnDrawLightmapPoly = d3d_QueueLightmapPoly;
	}

	if(g_CV_ShowFillInfo)
	{
		pFn = d3d_DrawPolyFillInfo;
		g_pfnDrawTexturedPoly = pFn;
		g_pfnDrawLightmapPoly = pFn;
		g_pfnDrawGouraudPoly = pFn;
		g_pfnDrawDeferredPoly = pFn;
	}
	else if(g_CV_DrawFlat)
	{
		pFn = d3d_DeferPoly;
		g_pfnDrawTexturedPoly = pFn;
		g_pfnDrawLightmapPoly = pFn;
		g_pfnDrawGouraudPoly = pFn;
		g_pfnDrawDeferredPoly = pFn;
	}
	else if(!g_CV_LightMap || !g_bLightmapCapable || !((DWORD*)g_pWorldBsp)[0x118/4])
	{
		pFn = d3d_QueueGouraudPoly;
		g_pfnDrawLightmapPoly = pFn;
		g_pfnDrawTexturedPoly = pFn;
	}

	if(mode == 1)
	{
		pFn = d3d_QueueGouraudPoly;
		g_pfnDrawLightmapPoly = pFn;
		g_pfnDrawTexturedPoly = pFn;
	}

	if(!*(void**)g_pGlobalPan)
		g_pfnDrawTexturedPoly = d3d_QueueGouraudPoly;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DisableTexture   [0x100114d0]
// ----------------------------------------------------------------------- //

void d3d_DisableTexture()
{
	d3d_UnsetTexture();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawDeferredPolies   [0x10011520]
// ----------------------------------------------------------------------- //

void d3d_DrawDeferredPolies()
{
	DeferredPoly *pCur, *pNext;

	pCur = g_pDeferredPolies;
	while(pCur)
	{
		pNext = pCur->m_pNext;
		g_ClipFlags = pCur->m_ClipFlags;
		d3d_DrawPolyFlat(pCur->m_pPoly);
		sb_Free(&g_DeferredPolyBank, pCur);
		pCur = pNext;
	}

	g_pDeferredPolies = NULL;
}


// A D3DCOLOR as bit fields. d3d_DrawLightAddPoly sets the color one field
// at a time: icl then masks and shifts each field into the DWORD.
struct ColorFields
{
	DWORD	b : 8;
	DWORD	g : 8;
	DWORD	r : 8;
	DWORD	a : 8;
};

union ColorValue
{
	DWORD		dwColor;
	ColorFields	fields;
};


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawLightAddPoly   [0x10011570]
//
//	PURPOSE:	Adds a color to the whole view (two additive triangles).
// ----------------------------------------------------------------------- //

static void d3d_DrawLightAddPoly(float *pAdd)
{
	ClipVert verts[6];
	ColorValue color;

	if(!g_CV_LightAddPoly || !g_bLightAddPoly)
		return;

	if(pAdd[0] < 0.001f && pAdd[1] < 0.001f && pAdd[2] < 0.001f)
		return;

	color.dwColor = 0;
	color.fields.r = (BYTE)(int)(pAdd[0] * 255.0f);
	color.fields.g = (BYTE)(int)(pAdd[1] * 255.0f);
	color.fields.b = (BYTE)(int)(pAdd[2] * 255.0f);

	verts[0].m_vPos.x = (float)g_ViewParams.m_Left;
	verts[0].m_vPos.y = (float)g_ViewParams.m_Top;
	verts[1].m_vPos.x = (float)g_ViewParams.m_Right;
	verts[1].m_vPos.y = (float)g_ViewParams.m_Top;
	verts[2].m_vPos.x = (float)g_ViewParams.m_Right;
	verts[2].m_vPos.y = (float)g_ViewParams.m_Bottom;
	verts[3].m_vPos.x = (float)g_ViewParams.m_Left;
	verts[3].m_vPos.y = (float)g_ViewParams.m_Top;
	verts[4].m_vPos.x = (float)g_ViewParams.m_Right;
	verts[4].m_vPos.y = (float)g_ViewParams.m_Bottom;
	verts[5].m_vPos.x = (float)g_ViewParams.m_Left;
	verts[5].m_vPos.y = (float)g_ViewParams.m_Bottom;

	verts[5].m_Diffuse = verts[4].m_Diffuse = verts[3].m_Diffuse =
		verts[2].m_Diffuse = verts[1].m_Diffuse = verts[0].m_Diffuse = color.dwColor;

#ifdef LITHTECH_MODERN
	for(int iVert=0; iVert < 6; iVert++)
	{
		verts[iVert].m_vPos.z = 0.0f;
		verts[iVert].m_fRHW = 1.0f;
	}
#endif

	d3d_UnsetTexture();

	if(g_CV_FogEnable)
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, FALSE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_ONE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_ONE);

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, verts, 6, D3DDP_DONOTCLIP);

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, g_bZBufferEnable);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);

	if(g_CV_FogEnable)
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_Clear   [0x10011930]
//
// NEAR: retail gets the stack address for the call with "lea" before
// "add esp,-N". Ours gets it after the add, with "mov reg,N; add reg,esp".
// This is the same in all of d3d.ren (about 15 functions). No source form
// or icl option changes it.
// Also tried: a D3DRECT local filled field by field, a RECT[1]
// array, a local D3DRECT pointer; the flags /G3 /G4 /G6 /GB /Qxi /Ox /Os
// and the mcpcom options -mGLOB_machine_model, -mGLOB_opt_for_size,
// -mP2OPT_rel_opt, -mP2OPT_optimize_call_stack, -mP3OPT_pcg_opt_level
// (icl passes -m options to mcpcom; none gives the lea form).
// ----------------------------------------------------------------------- //

void d3d_Clear(RECT *pRect, DWORD flags)
{
	RECT rect;
	DWORD d3dFlags;

	if(!g_pD3DViewport)
		return;

	rect = *pRect;

	d3dFlags = 0;
	if(flags & CLEARSCREEN_RENDER)
		d3dFlags = D3DCLEAR_ZBUFFER;
	if(flags & CLEARSCREEN_SCREEN)
		d3dFlags |= D3DCLEAR_TARGET;

	g_pD3DViewport->Clear(1, (D3DRECT*)&rect, d3dFlags);
	g_nFramesSinceClear = 0;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetDrawMode   [0x100119c0]
// ----------------------------------------------------------------------- //

void d3d_SetDrawMode(int mode)
{
	d3d_SetDrawFunctions(mode);

	if(mode == 1)
	{
		g_DrawFlag90 = 1;
		g_DrawFlag94 = 1;
	}
	else
	{
		g_DrawFlag90 = 0;
		g_DrawFlag94 = 1;
	}

	if(g_bGouraudFullbrites)
	{
		if(mode == 1)
			g_bDrawGouraudFullbrites = 0;
		else
			g_bDrawGouraudFullbrites = 1;
	}
	else
	{
		g_bDrawGouraudFullbrites = 0;
	}

	if(g_bForce1Pass)
		d3d_SetLightmapTextureStages();
	else
		Unknown58();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawWorldPolies   [0x10011a40]
//
//	PURPOSE:	Draws the queued world polygons.
// ----------------------------------------------------------------------- //

void d3d_DrawWorldPolies(int bAdditive)
{
	d3d_DrawOverlays();

	if(g_bForce1Pass)
		d3d_DrawMultiPassPolies();
	else
		d3d_FlushLMTexGroups();

	if(g_bForce1Pass)
		d3d_ResetTextureStages();
	else
		Unknown58();

	if(g_pGouraudPolies)
	{
		d3d_SetGouraudBlend(bAdditive);
		d3d_FlushGouraudPolies();
		d3d_UnsetGouraudBlend();
	}

	if(g_pDeferredPolies)
	{
		d3d_DisableTexture();
		d3d_DrawDeferredPolies();
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetD3DMat   [0x10011ab0]
//
//	PURPOSE:	Gives a D3D matrix (transposed) from an engine matrix.
// ----------------------------------------------------------------------- //

void d3d_SetD3DMat(TLMatrix *pSrc, D3DMATRIX *pDest)
{
	D3DMATRIX mat;

	mat = *((D3DMATRIX*)pSrc);
	pDest->_11 = mat._11;
	pDest->_12 = mat._21;
	pDest->_13 = mat._31;
	pDest->_14 = mat._41;
	pDest->_21 = mat._12;
	pDest->_22 = mat._22;
	pDest->_23 = mat._32;
	pDest->_24 = mat._42;
	pDest->_31 = mat._13;
	pDest->_32 = mat._23;
	pDest->_33 = mat._33;
	pDest->_34 = mat._43;
	pDest->_41 = mat._14;
	pDest->_42 = mat._24;
	pDest->_43 = mat._34;
	pDest->_44 = mat._44;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetTransforms   [0x10011b80]
//
//	PURPOSE:	Gives the world, view and projection matrices to D3D.
//
// NEAR: retail gets the stack address for the call with "lea" before
// "add esp,-N". Ours gets it after the add, with "mov reg,N; add reg,esp".
// This is the same in all of d3d.ren (about 15 functions). No source form
// or icl option changes it.
// ----------------------------------------------------------------------- //

void d3d_SetTransforms()
{
	D3DMATRIX mat;

	D3DMat_Identity(&mat);
	g_pD3DDevice->SetTransform(D3DTRANSFORMSTATE_WORLD, &mat);

	d3d_SetD3DMat(&g_ViewParams.m_mWorldToCamera, &mat);
	g_pD3DDevice->SetTransform(D3DTRANSFORMSTATE_VIEW, &mat);

	d3d_SetD3DMat(&g_ViewParams.m_mProjection, &mat);
	g_pD3DDevice->SetTransform(D3DTRANSFORMSTATE_PROJECTION, &mat);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_RenderScene   [0x10011c50]
//
//	PURPOSE:	Draws the scene of a frame (RenderStruct 0x90).
//
//	NEAR (Blood II, D3D.REN 0x10019970): one stack slot. Retail puts bFlag
//				after the clip scratch buffer, ours puts it in front.
//				Tried: other types, scopes and orders of the locals, an
//				inline function for the light table.
// ----------------------------------------------------------------------- //

// The mip of the model light table.
#ifdef BLOOD2
#define TABLE_MIP(field)	pTex->m_Mips[0].field
#else
#define TABLE_MIP(field)	pMip->field
#endif

int d3d_RenderScene(void *pContext)
{
	SceneDesc *pDesc = (SceneDesc*)pContext;
#ifdef BLOOD2
	BYTE frame[sizeof(FrameInfo)];
	CBaseCounter counter;
	FrameInfo *pFrame = (FrameInfo*)frame;
#else
	CBaseCounter counter;
	FrameInfo frame;
#endif
	TextureData *pTex;
	TexMip *pMip;
	DBOOL bFlag;
	BYTE *pDest, *pDestLine, *pSrc, *pSrcLine;
	DWORD x, y;
	TexColor *pColor;
	LTObject **ppObj, *pObj;
	long i, nObjects;
	long type;

	if(!pDesc || !g_pFrontBuffer || !g_pD3DDevice || !g_pDirectDraw || !g_bIn3D)
		return(0);

	if(g_bInOptimized2D)
	{
		AddDebugMessage(0, "Error: tried to render 3D while in optimized 2D mode.");
		return(0);
	}

	// Restore the surfaces if they are lost.
	if(g_pFrontBuffer->IsLost() == DDERR_SURFACELOST)
	{
		if(g_pFrontBuffer->Restore() == DD_OK)
		{
			g_pBackBuffer->Restore();
			g_pZBuffer->Restore();
			d3d_FreeTextures();
		}
	}

	if(!g_bLightSaturateSet || g_CV_LightSaturate != g_LastLightSaturate)
	{
		lm_SetLightSaturate(g_CV_LightSaturate);
		g_bLightSaturateSet = TRUE;
		g_LastLightSaturate = g_CV_LightSaturate;
	}

	g_100454f8 = g_CV_EnvPanSpeed * pDesc->m_Pos.x + 0.5f;
	g_100454f4 = g_CV_EnvPanSpeed * pDesc->m_Pos.z + 0.5f;
	g_100454ec = g_100454f0 = (1.0f / 254.0f) / g_CV_EnvScale;

#ifdef BLOOD2
	if(d3d_InitFrame(pDesc, pFrame))
#else
	if(d3d_InitFrame(pDesc, &frame))
#endif
	{
		// Make the model light table from the texture of the world.
		if(g_pModelLightTableTexture != *(void**)g_pGlobalPan)
		{
			g_pModelLightTableTexture = NULL;
			if(g_pModelLightTable)
			{
				dfree(g_pModelLightTable);
				g_pModelLightTable = NULL;
			}

			if(*(void**)g_pGlobalPan)
			{
				pTex = ((GetTextureFn)g_pStruct->GetTexture)(*(void**)g_pGlobalPan, &bFlag);
				if(pTex)
				{
					pMip = &pTex->m_Mips[0];
					g_pModelLightTable = (BYTE*)dalloc(TABLE_MIP(m_Width) * TABLE_MIP(m_Height));
					if(g_pModelLightTable)
					{
						pDestLine = g_pModelLightTable;
						pSrcLine = TABLE_MIP(m_Data);
						y = TABLE_MIP(m_Height);
						while(y--)
						{
#ifdef BLOOD2
							pSrc = pSrcLine;
							pDest = pDestLine;
#else
							pDest = pDestLine;
							pSrc = pSrcLine;
#endif
							x = TABLE_MIP(m_Width);
							while(x--)
							{
								pColor = &pTex->m_pPalette->m_Colors[*pSrc++];
								*pDest++ = (BYTE)(((int)pColor->m_R + pColor->m_G + pColor->m_B) / 3);
							}

							pDestLine += TABLE_MIP(m_Width);
							pSrcLine += TABLE_MIP(m_Pitch);
						}
					}

					g_ModelLightTableWidth = pMip->m_Width;
					g_ModelLightTableHeight = pMip->m_Height;
					g_ModelLightTableMaxX = pMip->m_Width - 1;
					g_ModelLightTableMaxY = pMip->m_Height - 1;
					g_pModelLightTableTexture = *(void**)g_pGlobalPan;
					g_pStruct->FreeTexture(*(void**)g_pGlobalPan);
				}
			}
		}

		// Make the light tables again if the light scale changed.
		if(FLOAT_DIFF(g_vLastLightScale.x, g_vLightScale.x) > 0.001f ||
			FLOAT_DIFF(g_vLastLightScale.y, g_vLightScale.y) > 0.001f ||
			FLOAT_DIFF(g_vLastLightScale.z, g_vLightScale.z) > 0.001f)
		{
			d3d_BuildLightTable(g_LightTableR, g_vLightScale.x);
			d3d_BuildLightTable(g_LightTableG, g_vLightScale.y);
			d3d_BuildLightTable(g_LightTableB, g_vLightScale.z);
			g_vLastLightScale = g_vLightScale;
		}

		g_nTLVertPool14 = 0;
		g_pDeferredPolies = NULL;
		g_pGouraudPolies = NULL;
		g_pPolyGroups = NULL;
		g_pStruct->m_nPolysDrawn = 0;
		g_pStruct->m_nTrisDrawn = 0;

		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FILLMODE,
			g_CV_Wireframe ? D3DFILL_WIREFRAME : D3DFILL_SOLID);

		d3d_SetTransforms();
		d3d_ObjectsPreFrame();
		d3d_ClearWorldBankList();
		d3d_InitSkyPortals();
		d3d_ClearUploadCounts();

		if(g_CV_DrawEnable)
		{
			if(g_pSceneDesc->m_DrawMode == DRAWMODE_OBJECTLIST)
			{
				ppObj = g_pSceneDesc->m_pObjectList;
				nObjects = g_pSceneDesc->m_ObjectListSize;
				for(i=0; i < nObjects; i++)
				{
					pObj = ppObj[i];
					if(pObj)
					{
						type = pObj->m_ObjectType;
						if(type >= 0 && type < NUM_OBJECTTYPES && g_ObjectHandlers[type].m_ProcessObjectFn)
							g_ObjectHandlers[type].m_ProcessObjectFn(pObj);
					}
				}
			}
			else
			{
				d3d_SetDrawMode(0);
				d3d_DrawWorld();
				d3d_DrawWorldPolies(0);
			}

			cnt_StartCounter(&counter);
			d3d_DrawObjects();
			*g_pSceneDesc->m_pTicks_Render_Objects += cnt_EndCounter(&counter);

			d3d_DrawLightAddPoly(&pDesc->m_GlobalLightAdd.x);
		}

		d3d_FreeSkyPortals();
		d3d_FreeWorldBankList();
		d3d_PrintUploadCounts();

		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FILLMODE, D3DFILL_SOLID);

		if(g_CV_ShowTextureCounts)
		{
			AddDebugMessage(0, "Texture changes: %d", g_nTextureBinds);
			AddDebugMessage(0, "Texture uploads: %d", g_nTextureUploads);
		}

		if(g_CV_ShowPolyCounts)
		{
			g_pStruct->ConsolePrint("World Polies Processed: %d", g_nWorldPoliesProcessed);
			g_pStruct->ConsolePrint("World Polies Drawn: %d", g_nWorldPoliesDrawn);
			g_pStruct->ConsolePrint("Num Light Tests: %d", g_nLightTests);
			g_pStruct->ConsolePrint("Num Lit Polies: %d (textured and uploaded: %d)", g_nLitPolies, g_nLitPoliesUploaded);
			g_pStruct->ConsolePrint("Model triangles drawn: %d", g_nModelTrisDrawn);
			g_pStruct->ConsolePrint("Particles drawn: %d", g_nParticlesDrawn);
			g_pStruct->ConsolePrint("Num Clip Tests: %d", g_nClipTests);
			g_pStruct->ConsolePrint("Visible Leaves: %d", g_nLeavesVisible);
			g_pStruct->ConsolePrint("Sky Portals: %d", g_nSkyPortals);
			g_pStruct->ConsolePrint("Sky Polies (fragments): %d", g_nSkyPolies);
			g_pStruct->ConsolePrint("Visible lights: %d, rejected: %d", g_nDynamicLights, g_nLightPolysRejected);
			g_pStruct->ConsolePrint("Texture upload saves: %d", g_nTextureUploadSaves);
			g_pStruct->ConsolePrint("Triangles: %d", g_nTrianglesDrawn);
		}

		if(g_CV_ShowFillInfo)
		{
			g_pStruct->ConsolePrint("Tri area drawn: %.3f", g_fFillArea);
			g_pStruct->ConsolePrint("Overdraw: %.3f", g_fFillArea /
				(float)((g_ViewParams.m_Right - g_ViewParams.m_Left) * (g_ViewParams.m_Bottom - g_ViewParams.m_Top)));
		}
	}

	// Make the warble table again if the scale changed.
	if(!g_bWarbleScaleSet || g_LastWarbleScale != g_CV_WarbleScale)
	{
		AddDebugMessage(9, "Rebuilding warble table");
		d3d_RebuildWarbleTable();
		g_bWarbleScaleSet = TRUE;
		g_LastWarbleScale = g_CV_WarbleScale;
	}

	g_fWarbleSpeed += g_CV_WarbleSpeed * g_pSceneDesc->m_FrameTime;
	g_fWarbleScale = (float)(g_fWarbleSpeed - floor(g_fWarbleSpeed));

	g_nFramesSinceClear++;
	return(0);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TermDraw   [0x100125b0]
// ----------------------------------------------------------------------- //

void d3d_TermDraw()
{
	d3d_TermWorldBanks();
	sb_Term(&g_ClipVertBank);
	sb_Term(&g_PolyGroupBank);
	sb_Term(&g_DeferredPolyBank);

	if(g_TLVertPool)
	{
		dfree(g_TLVertPool);
		g_TLVertPool = NULL;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitDraw   [0x10012620]
// ----------------------------------------------------------------------- //

void d3d_InitDraw()
{
	d3d_InitWorldBanks();
	sb_Init(&g_ClipVertBank, 0x100, 0x10);
	sb_Init(&g_PolyGroupBank, 0xc, 0x64);
	sb_Init2(&g_DeferredPolyBank, sizeof(DeferredPoly), 0x80, 0x300);
	g_TLVertPool = NULL;
}
