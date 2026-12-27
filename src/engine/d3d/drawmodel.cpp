// drawmodel.cpp -- draws one model.
//
// Build flags: /O1 /Qip. /Qip gives the register entries and the
// constant arguments of the retail calls. /O2 /Qip makes more differences.
//
// d3d.ren 0x10009f30 .. 0x1000c8f0: 21 functions, 10688 bytes.
//
// Draws one model: allocates the vertex buffers (0x10009f30), lights the
// model, the main model draw 0x1000aea0, the timing 0x1000c260. Ends with
// the dynamic initializer 0x1000c7a0 and the model module init 0x1000c7c0
// (the first entry of the object module table 0x100419a0).
//
// Evidence: Register entry 0x1000aa9c is called from 0x1000aea0.
// Initializer 0x1000c7a0. 0x1000c7c0 is in the module table with the
// other model functions (0x1000c6c0, 0x1000c3f0) of this file.
//
// Related source: PH drawmodel.cpp
//
// Functions (retail address, size, name):
//   0x10009f30   624  d3d_InitModelBuffers
//   0x1000a1a0    80  d3d_CallModelHook
//   0x1000a1f0   464  d3d_ApplyCloudShadow
//   0x1000a3c0  1104  d3d_LightModel
//   0x1000a810    16  DPlane::DPlane (COMDAT)
//   0x1000a820   160  d3d_TransformVert (callback)
//   0x1000a8c0    64  d3d_WarbleStart (callback)
//   0x1000a900   240  d3d_WarbleTransformVert (callback)
//   0x1000a9f0   160  d3d_EnvMapVert (callback)
//   0x1000aa90  1008  d3d_TransformModelVerts (stack entry; register entry 0x1000aa9c)
//   0x1000ae80    32  d3d_TransformModelVertsDefault
//   0x1000aea0  4800  d3d_DrawModelInstance
//   0x1000c160   256  d3d_ClipModel
//   0x1000c260    96  d3d_DrawModel
//   0x1000c2c0   112  d3d_ModelLineTest
//   0x1000c330   192  d3d_SetupShadowMatrix
//   0x1000c3f0   544  d3d_InitModelLightDirs
//   0x1000c610   176  d3d_RebuildWarbleTable
//   0x1000c6c0   224  d3d_TermModels
//   0x1000c7a0    32  dynamic initializer
//   0x1000c7c0   304  d3d_InitModels


#define MAX(a, b)	((a) > (b) ? (a) : (b))

// The vector macros of DVector.h (this file does not include it).
#define VEC_MAGSQR(v) ((v).x*(v).x + (v).y*(v).y + (v).z*(v).z)
#define VEC_MAG(v) ((float)sqrt(VEC_MAGSQR(v)))

#define VEC_NORM(v) \
	{\
		float __temp_normalizer_____;\
		__temp_normalizer_____ = 1.0f / VEC_MAG(v);\
		(v).x *= __temp_normalizer_____;\
		(v).y *= __temp_normalizer_____;\
		(v).z *= __temp_normalizer_____;\
	}

#define VEC_SET(v, vx, vy, vz) \
	{\
		(v).x = (float)(vx); (v).y = (float)(vy); (v).z = (float)(vz);\
	}

// Includes...

#include <windows.h>
#include <math.h>
#include <string.h>

#pragma intrinsic(memset)
#include "counter.h"


// Types (local until integration).

typedef struct
{
	float m[4][4];
} DMatrix;

template<class T> class _CVector
{
public:
	_CVector() {}
	_CVector(float a, float b, float c) {x=a; y=b; z=c;}

	float	Dot(_CVector &v) {return x*v.x + y*v.y + z*v.z;}

	void	Norm()
	{
		float f = 1.0f / (float)sqrt(x*x + y*y + z*z);
		x *= f;
		y *= f;
		z *= f;
	}

	float x, y, z;
};

#define DVector _CVector<float>

typedef struct DPlane_t
{
	DPlane_t();

	float	DistTo(DVector &vec) {return m_Normal.Dot(vec) - m_Dist;}

	DVector	m_Normal;
	float	m_Dist;
} DPlane;

struct LTObject;
struct LightGridInfo;

// A list link (the SDK's dlink.h DLink).
class DLink
{
public:
	DLink	*m_pPrev;
	DLink	*m_pNext;
	void	*m_pData;
};

// The world surface, poly and BSP node (de_world.h), as this file reads them.
struct Surface
{
	char	m_Pad00[0x50];
	DWORD	m_Flags;			// 0x50
};

struct WorldPoly
{
	char	m_Pad00[0x10];
	Surface	*m_pSurface;		// 0x10
};

struct Node
{
	DWORD		m_Flags;		// 0x00
	WorldPoly	*m_pPoly;		// 0x04
};

// The render world (common_draw 0x10045a20).
struct RenderWorld
{
	char	m_Pad00[0x2c];
	char	m_LightGrid[0x14];	// 0x2c (LightGridInfo)
};

// The cloud map placement (the RenderStruct +0xe0).
struct PanInfo
{
	DWORD	m_00;
	float	m_OffsetX;			// 0x04
	float	m_OffsetZ;			// 0x08
	float	m_ScaleX;			// 0x0c
	float	m_ScaleZ;			// 0x10
};

// The world bsp (only the root node).
struct WorldBsp
{
	char	m_Pad00[0x44];
	Node	*m_pRootNode;		// 0x44
};

// The 32-byte transformed vertex (D3DTLVERTEX).
struct TLVertex
{
	float	sx, sy, sz, rhw;		// 0x00
	DWORD	color;					// 0x10
	DWORD	specular;				// 0x14
	float	tu, tv;					// 0x18
};

// A model vertex (0x1c bytes).
struct ModelVert
{
	DVector			m_Vec;			// 0x00
	float			m_tu, m_tv;		// 0x0c
	signed char		m_Normal[3];	// 0x14
	unsigned char	m_iNode;		// 0x17
	WORD			m_Index1;		// 0x18
	WORD			m_Index2;		// 0x1a
};

// A model node transform (0x40 bytes).
struct ModelNodeXForm
{
	float m[16];
};

// The model (Model*, the instance +0x140).
struct Model
{
	char			m_Pad00[0x90];
	DWORD			m_nTris;				// 0x90
	DWORD			m_nVerts;				// 0x94
	ModelVert		*m_Verts;				// 0x98
	DWORD			m_nLODVerts;			// 0x9c
	long			m_A0;					// 0xa0 (compared with the LOD * 2)
	char			m_PadA4[0xb0-0xa4];
	long			m_nLODs;				// 0xb0
	float			m_LODDist[3];			// 0xb4
	char			m_PadC0[0xc4-0xc0];
	WORD			*m_LODStarts;			// 0xc4
	ModelNodeXForm	*m_Nodes;				// 0xc8
	unsigned int	m_nNodes;				// 0xcc
	char			m_PadD0[0xd8-0xd0];
	float			m_D8;					// 0xd8
};

// A model animation.
struct ModelAnim
{
	char			m_Pad00[0x30];
	float			m_Radius;				// 0x30
};

// The anim tracker (the instance +0x12c).
struct ModelAnimTracker
{
	char			m_Pad00[0x14];
	Model			*m_pModel;				// 0x14 (the instance +0x140)
	char			m_Pad18[0x20-0x18];
	ModelAnim		*m_pFromAnim;			// 0x20 (the instance +0x14c)
	char			m_Pad24[0x2c-0x24];
	DWORD			m_iFromKey;				// 0x2c
	ModelAnim		*m_pToAnim;				// 0x30 (the instance +0x15c)
	char			m_Pad34[0x3c-0x34];
	DWORD			m_iToKey;				// 0x3c
	float			m_fPercent;				// 0x40
};

struct ModelInstance
{
	char			m_Pad00[0x28];
	DWORD			m_Flags;				// 0x28
	char			m_Pad2C[0x30-0x2c];
	unsigned char	m_ColorR;				// 0x30
	unsigned char	m_ColorG;				// 0x31
	unsigned char	m_ColorB;				// 0x32
	unsigned char	m_ColorA;				// 0x33
	char			m_Pad34[0x38-0x34];
	DVector			m_Pos;					// 0x38
	float			m_Rot[4];				// 0x44
	DVector			m_Scale;				// 0x54
	char			m_Pad60[0x12c-0x60];
	ModelAnimTracker m_Tracker;				// 0x12c .. 0x16f
	char			m_Pad170[0x17c-0x170];
	unsigned char	*m_pHiddenPieces;		// 0x17c (the list ends with 0xff)
};

typedef void (*ModelHookFn)(struct ModelHookData_t *pData, void *pUser);

typedef struct ModelHookData_t
{
	ModelInstance	*m_hObject;
	unsigned long	m_Flags;
	unsigned long	m_ObjectFlags;
	DVector			*m_LightAdd;
} ModelHookData;

#define MHF_USETEXTURE	1

struct SceneDesc
{
	int				m_DrawMode;				// 0x00
	DWORD			*m_pTicks[6];			// 0x04
	DVector			m_ModelAdd;				// 0x1c
	DVector			m_ModelDirAdd;			// 0x28
	char			m_Pad34[0xe8-0x34];
	ModelHookFn		m_ModelHookFn;			// 0xe8
	void			*m_ModelHookUser;		// 0xec
};

struct ViewParams
{
	char			m_Pad000[0x88];
	float			m_NearZ;				// 0x088 (0x100455a4)
	char			m_Pad08C[0x9c-0x8c];
	DMatrix			m_mView;				// 0x09c (0x100455b8)
	char			m_Pad0DC[0x11c-0xdc];
	DMatrix			m_mWorldToCamera;		// 0x11c (0x10045638)
	char			m_Pad15C[0x1dc-0x15c];
	DMatrix			m_mFullTransform;		// 0x1dc (0x100456f8)
	char			m_Pad21C[0x2d0-0x21c];
	DPlane			m_ClipPlanes[6];		// 0x2d0 (0x100457ec)
	DPlane			m_ClipPlanes2[6];		// 0x330 (0x1004584c)
	char			m_Pad390[0x3b4-0x390];
	DVector			m_Pos;					// 0x3b4 (0x100458d0)
};

// The render struct (renderstruct.h), as this file reads it.
struct RenderStruct
{
	char			m_Pad000[0xdc];
	DWORD			m_DataDC;				// 0xdc (the env map texture)
};

typedef void (__fastcall *TransformFn)(ModelVert *pSrc, TLVertex *pDest, ModelNodeXForm *pNode);
typedef void (__fastcall *PostFn)(ModelVert *pSrc, TLVertex *pDest);
#ifdef BLOOD2
#define PRE_CALL	__fastcall				// as the other two callbacks
#else
#define PRE_CALL
#endif
typedef void (PRE_CALL *PreFn)();


// Defined in other files (to headers at integration)

#include "common_draw.h"


extern DWORD g_ModelLightTableMaxX;								// 0x10045c64 (common_stuff) cloud map mask x
extern DWORD g_ModelLightTableMaxY;								// 0x10045c68 (common_stuff) cloud map mask y
extern DWORD g_ModelLightTableWidth;							// 0x10045c6c (common_stuff) cloud map pitch
extern BYTE *g_pModelLightTable;								// 0x10045c74 (common_stuff) cloud map data

extern long		g_CV_CloudMapLight;								// 0x1004110c (common_stuff)
extern float	g_CV_LodScale;									// 0x10041178 (common_stuff)
extern long		g_CV_DrawModels;								// 0x10041180 (common_stuff)
extern long		g_CV_TintModels;								// 0x10041190 (common_stuff)
extern long		g_CV_LodOffset;									// 0x10045b3c (common_stuff)
extern long		g_CV_CoolFog;									// 0x10045bac (common_stuff)
extern long		g_CV_ModelWarble;								// 0x10045bb0 (common_stuff)
extern long		g_CV_EnvMapEnable;								// 0x10045bf4 (common_stuff)
extern long		g_CV_EnvMapAll;									// 0x10045bf8 (common_stuff)
extern float	g_CV_WarbleScale;								// 0x10045c10 (common_stuff)
extern long		g_CV_DrawGuns;									// 0x10045c7c (common_stuff)
extern RenderStruct	*g_pStruct;									// 0x10045c84 (common_stuff)
extern BYTE		g_10045510;										// 0x10045510 (common_draw) the fog value at the eye

void*	dalloc(unsigned long size);										// 0x10010150 (common_stuff.h: includes the SDK DVector)
void	dfree(void *ptr);												// 0x100101e0
void d3d_ReleaseModelVB();										// 0x10007530 (drawmodel_tri)
void d3d_GetLightGridColor(LightGridInfo *pGrid, DVector *pPos, DVector *pColor);	// 0x10009670 (d3d_matrix)
void MatMul(DMatrix *pDest, DMatrix *pM1, DMatrix *pM2);			// 0x100093b0 (d3d_matrix)
void d3d_SetupModelTransforms(Model *pModel, ModelAnim *pFromAnim, ModelAnim *pToAnim,
	DWORD iFromKey, DWORD iToKey, float fPercent, DMatrix *pMat, DMatrix *pNodes);	// 0x10030dd0 (modelanim)
void d3d_SetupNodeTransforms(Model *pModel, ModelAnim *pFromAnim, ModelAnim *pToAnim,
	DWORD iFromFrame, DWORD iToFrame, float fPercent);			// 0x100318e0 (modelanim)
void d3d_DrawModelPart(DMatrix *pMat);							// 0x1001ffd0 (drawmodelshadows)

// common_stuff.cpp's inline: rounds with the FPU (no _ftol).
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
Node* i_IntersectLine(Node *pRoot, DVector *pPoint1, DVector *pPoint2,
	DVector *pIPos, DPlane *pIPlane, void (*fn)(Node *pNode));		// 0x1002a0a0 (intersect_line)


// Globals...

// .data
extern DVector	g_ModelLightAdd;
ModelHookData g_ModelHookData = {NULL, 0, 0, &g_ModelLightAdd};	// 0x100410c0 (m_LightAdd: retail .data holds &g_ModelLightAdd)

// .bss (in the reverse order of the addresses)
extern "C"
{
	float		g_100454f8;										// 0x100454f8 env map offset U (B sets it)
	float		g_100454f4;										// 0x100454f4 env map offset V
	float		g_100454f0;										// 0x100454f0 env map scale U
	float		g_100454ec;										// 0x100454ec env map scale V
}
float			g_WarbleTable[32];								// 0x1004546c
float			g_WarbleDelta[32];								// 0x100453ec
float			g_fWarbleSpeed;									// 0x100453e8
float			g_fWarbleScale;									// 0x100453e4
long			g_iWarble;										// 0x100453e0
extern "C"
{
	Model				*g_100453dc;							// 0x100453dc
	ModelInstance		*g_100453d8;							// 0x100453d8
	ModelAnimTracker	*g_100453d4;							// 0x100453d4
	long				g_100453d0;								// 0x100453d0
}
float			g_fModelDist;									// 0x100453cc
long			g_bModelEnvMap;									// 0x100453c8
float			g_fModelRadius;									// 0x100453c4
extern "C"
{
	long				g_100453c0;								// 0x100453c0
	long				g_100453bc;								// 0x100453bc
}
DLink			g_OpaqueModels;									// 0x100453b0 (drawobjects.cpp fills it)
DLink			g_TranslucentModels;							// 0x100453a4 (drawobjects.cpp fills it)
DVector			g_ModelLightDirs[5];							// 0x10045368 .. 0x100453a3
extern "C"
{
	void				*g_10045364;							// 0x10045364
}
DWORD	g_n10045360;									// 0x10045360
extern "C"
{
	void				*g_1004535c;							// 0x1004535c
	void				*g_10045358;							// 0x10045358
	TLVertex			*g_10045354;							// 0x10045354
}
DWORD	g_n10045350;	// 0x10045350 (not static: retail reloads the vertex count after the store)
unsigned char	g_ModelColor[4];								// 0x1004534c
ModelNodeXForm	*g_pNodeXForms2;								// 0x10045348
ModelNodeXForm	*g_pNodeXForms;									// 0x10045344
long			*g_NodeNormals[3];								// 0x10045338
extern "C"
{
	TLVertex			**g_10045334;							// 0x10045334
}
DWORD	g_n10045330;									// 0x10045330
unsigned char	g_ModelAlpha;									// 0x1004532c
DVector			g_ModelLightAdd(0.0f, 0.0f, 0.0f);				// 0x10045320
DVector			g_ModelAmbient;									// 0x10045314
static long		g_10045310;										// 0x10045310 (no code uses it)
static DMatrix	*g_pNodeXFormsCur;								// 0x1004530c (the node transforms for the normals)
static DMatrix		*g_pNodeMats;									// 0x10045308
static DWORD			g_nNodeMats;									// 0x10045304
static DWORD			g_nNodeXForms;									// 0x10045300


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitModelBuffers   [0x10009f30]
//
//	PURPOSE:	Makes the work buffers big enough for the current model.
//
//	NAME:		Not known. Retail does not put it inline in
//				d3d_DrawModelInstance. With the name "init" icl 2.4 /Qip
//				marks it "infreq" and keeps the call, as retail (see
//				d3d_RebuildWarbleTable). Blood II has it inline in
//				d3d_DrawModelInstance and has no copy of it: its name
//				there has no "init".
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
#define d3d_InitModelBuffers	d3d_GrowModelBuffers
#endif

int d3d_InitModelBuffers()
{
	DWORD i, nNodes;

	if (g_100453dc->m_nTris > g_n10045360)
	{
		dfree(g_10045364);
		g_10045364 = dalloc(g_100453dc->m_nTris * 4);
		if (!g_10045364)
		{
			g_n10045360 = 0;
			return(0);
		}
		g_n10045360 = g_100453dc->m_nTris;
	}

	if (g_100453dc->m_nVerts > g_n10045350)
	{
		dfree(g_10045354);
		g_10045354 = (TLVertex*)dalloc(g_100453dc->m_nVerts * sizeof(TLVertex));
		if (!g_10045354)
		{
			g_n10045350 = 0;
			return(0);
		}
		g_n10045350 = g_100453dc->m_nVerts;
	}

	if (g_100453dc->m_nVerts > g_n10045330)
	{
		dfree(g_10045334);
		g_10045334 = (TLVertex**)dalloc(g_100453dc->m_nVerts * sizeof(TLVertex*));
		if (!g_10045334)
		{
			g_n10045330 = 0;
			return(0);
		}
		g_n10045330 = g_100453dc->m_nVerts;
	}

	nNodes = g_100453dc->m_nNodes;
	if (nNodes > g_nNodeXForms)
	{
		dfree(g_pNodeXForms);
		g_pNodeXForms = (ModelNodeXForm*)dalloc(g_100453dc->m_nNodes * sizeof(ModelNodeXForm));
		if (!g_pNodeXForms)
		{
			g_nNodeXForms = 0;
			return(0);
		}
		nNodes = g_100453dc->m_nNodes;
		g_nNodeXForms = nNodes;
	}

	if (nNodes > g_nNodeMats)
	{
		dfree(g_pNodeXForms2);
		dfree(g_pNodeMats);
		g_pNodeMats = (DMatrix*)dalloc(g_100453dc->m_nNodes * sizeof(DMatrix));
		g_pNodeXForms2 = (ModelNodeXForm*)dalloc(g_100453dc->m_nNodes * sizeof(ModelNodeXForm));
		if (!g_pNodeMats || !g_pNodeXForms2)
		{
			g_nNodeMats = 0;
			return(0);
		}

		g_nNodeMats = g_100453dc->m_nNodes;
		for (i=0; i < 3; i++)
		{
			dfree(g_NodeNormals[i]);
			g_NodeNormals[i] = (long*)dalloc(g_100453dc->m_nNodes * 12);
			if (!g_NodeNormals[i])
				return(0);
		}
	}

	return(1);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_CallModelHook   [0x1000a1a0]
// ----------------------------------------------------------------------- //

void d3d_CallModelHook()
{
	ModelInstance *pInstance;
	SceneDesc *pDesc;

	pInstance = g_100453d8;
	pDesc = g_pSceneDesc;
	g_ModelHookData.m_ObjectFlags = pInstance->m_Flags;
	g_ModelHookData.m_hObject = pInstance;
	g_ModelHookData.m_Flags = MHF_USETEXTURE;
	if (pDesc->m_ModelHookFn)
		pDesc->m_ModelHookFn(&g_ModelHookData, pDesc->m_ModelHookUser);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ApplyCloudShadow   [0x1000a1f0]
//
//	PURPOSE:	Darkens the model ambient light with the cloud map when
//				the ground under the model shows the sky.
// ----------------------------------------------------------------------- //

// NEAR: the x87 code of the clamp. Retail loads 0.2f before the add
// and compares with "fcomp st(1)"; ours compares with the memory
// constants ("fcoms"). The DPlane constructor is not the cause: the
// call is the same (mcpcom -mIPOPT_trace=8: "min_stats", not inlined).
// Tried: "if / else if" (the retail size, but the same compare form),
// the operands in the other order, two separate ifs, the 1.0f test first.
void d3d_ApplyCloudShadow()
{
	DPlane plane;
	DVector vEnd, vHit;
	ModelInstance *pInstance;
	Node *pNode;
	float u, v, fScale;
	long x, y;

	if (g_CV_CloudMapLight && g_pModelLightTable && g_pWorldBsp)
	{
		pInstance = g_100453d8;
		vEnd.x = pInstance->m_Pos.x;
		vEnd.y = pInstance->m_Pos.y;
		vEnd.z = pInstance->m_Pos.z;
		vEnd.y -= 200.0f;

		pNode = i_IntersectLine(g_pWorldBsp->m_pRootNode, &pInstance->m_Pos, &vEnd, &vHit, &plane, NULL);
		if (pNode && pNode->m_pPoly && pNode->m_pPoly->m_pSurface &&
			(pNode->m_pPoly->m_pSurface->m_Flags & 0x8000))
		{
			u = (pInstance->m_Pos.x + g_pGlobalPan->m_OffsetX) / g_pGlobalPan->m_ScaleX;
			v = (g_pGlobalPan->m_OffsetZ + pInstance->m_Pos.z) / g_pGlobalPan->m_ScaleZ;
			fScale = (pInstance->m_Pos.y - vHit.y) * 0.0025f;

			x = (long)u & g_ModelLightTableMaxX;
			y = (long)v & g_ModelLightTableMaxY;
			fScale += (float)g_pModelLightTable[x + y*g_ModelLightTableWidth] * (1.0f / 255.0f);

			fScale = (fScale < 0.2f) ? 0.2f : ((fScale > 1.0f) ? 1.0f : fScale);

			g_ModelAmbient.x *= fScale;
			g_ModelAmbient.y *= fScale;
			g_ModelAmbient.z *= fScale;
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_LightModel   [0x1000a3c0]
//
//	PURPOSE:	Finds the light add and the ambient light of the model.
// ----------------------------------------------------------------------- //

#define CLAMP255(v) \
	(v) = ((v) < 0.0f) ? 0.0f : (((v) > 255.0f) ? 255.0f : (v));

// With no render world, the scene light and the maximum also apply (Shogo:
// the jump at 0x1000a5c1 to 0x1000a628). Identical in Blood II (D3D.REN
// 0x10010840), near in Shogo.
void d3d_LightModel()
{
	ModelInstance *pInstance;
	DVector vDynamic, vMax;
	struct { unsigned char b, g, r, a; } color;

	pInstance = g_100453d8;
	g_ModelAlpha = pInstance->m_ColorA;

	if (g_100453bc)
	{
		g_ModelLightAdd.z = 0.0f;
		g_ModelLightAdd.y = 0.0f;
		g_ModelLightAdd.x = 0.0f;
	}
	else
	{
		g_ModelLightAdd.x = (float)(DWORD)pInstance->m_ColorR;
		g_ModelLightAdd.y = (float)(DWORD)pInstance->m_ColorG;
		g_ModelLightAdd.z = (float)(DWORD)pInstance->m_ColorB;
	}

	g_ModelLightAdd.x += g_pSceneDesc->m_ModelAdd.x;
	g_ModelLightAdd.y += g_pSceneDesc->m_ModelAdd.y;
	g_ModelLightAdd.z += g_pSceneDesc->m_ModelAdd.z;

	if (pInstance->m_Flags & 0x200)
	{
		g_ModelLightAdd.x *= g_vLightScale.x;
		g_ModelLightAdd.y *= g_vLightScale.y;
		g_ModelLightAdd.z *= g_vLightScale.z;
		CLAMP255(g_ModelLightAdd.x);
		CLAMP255(g_ModelLightAdd.y);
		CLAMP255(g_ModelLightAdd.z);

		d3d_CallModelHook();

		g_ModelAmbient.x = (255.0f - g_ModelLightAdd.x) * g_vLightScale.x;
		g_ModelAmbient.y = (255.0f - g_ModelLightAdd.y) * g_vLightScale.y;
		g_ModelAmbient.z = (255.0f - g_ModelLightAdd.z) * g_vLightScale.z;
	}
	else
	{
		d3d_GetDynamicLightColor((LTObject*)pInstance, &vDynamic);
		g_ModelLightAdd.x = (g_ModelLightAdd.x + vDynamic.x) * g_vLightScale.x;
		g_ModelLightAdd.y = (g_ModelLightAdd.y + vDynamic.y) * g_vLightScale.y;
		g_ModelLightAdd.z = (g_ModelLightAdd.z + vDynamic.z) * g_vLightScale.z;
		CLAMP255(g_ModelLightAdd.x);
		CLAMP255(g_ModelLightAdd.y);
		CLAMP255(g_ModelLightAdd.z);

		d3d_CallModelHook();

		vMax.x = 255.0f - g_ModelLightAdd.x;
		vMax.y = 255.0f - g_ModelLightAdd.y;
		vMax.z = 255.0f - g_ModelLightAdd.z;

		if (g_pRenderWorld)
		{
			d3d_GetLightGridColor((LightGridInfo*)&g_pRenderWorld->m_LightGrid, &g_100453d8->m_Pos, (DVector*)&color);
			g_ModelAmbient.x = (float)(DWORD)color.r;
			g_ModelAmbient.y = (float)(DWORD)color.g;
			g_ModelAmbient.z = (float)(DWORD)color.b;
		}
		else
		{
			g_ModelAmbient.z = 0.0f;
			g_ModelAmbient.y = 0.0f;
			g_ModelAmbient.x = 0.0f;
		}

		g_ModelAmbient.x += g_pSceneDesc->m_ModelDirAdd.x;
		g_ModelAmbient.y += g_pSceneDesc->m_ModelDirAdd.y;
		g_ModelAmbient.z += g_pSceneDesc->m_ModelDirAdd.z;
		g_ModelAmbient.x *= g_vLightScale.x;
		g_ModelAmbient.y *= g_vLightScale.y;
		g_ModelAmbient.z *= g_vLightScale.z;

		if (g_ModelAmbient.x > vMax.x)
			g_ModelAmbient.x = vMax.x;
		if (g_ModelAmbient.y > vMax.y)
			g_ModelAmbient.y = vMax.y;
		if (g_ModelAmbient.z > vMax.z)
			g_ModelAmbient.z = vMax.z;

		d3d_ApplyCloudShadow();
		return;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	DPlane::DPlane   [0x1000a810]
//
//	PURPOSE:	The empty constructor. It is defined after its first user
//				(d3d_ApplyCloudShadow), thus it is not inlined there.
// ----------------------------------------------------------------------- //

DPlane_t::DPlane_t()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TransformVert   [0x1000a820]
//
//	PURPOSE:	The default transform callback: transforms and projects.
// ----------------------------------------------------------------------- //

void __fastcall d3d_TransformVert(ModelVert *pSrc, TLVertex *pDest, ModelNodeXForm *pNode)
{
	float *m = pNode->m;
	float w;

	w = 1.0f / (m[12]*pSrc->m_Vec.x + m[13]*pSrc->m_Vec.y + m[14]*pSrc->m_Vec.z + m[15]);
	pDest->sx = (m[0]*pSrc->m_Vec.x + m[1]*pSrc->m_Vec.y + m[2]*pSrc->m_Vec.z + m[3]) * w;
	pDest->sy = (m[4]*pSrc->m_Vec.x + m[5]*pSrc->m_Vec.y + m[6]*pSrc->m_Vec.z + m[7]) * w;
	pDest->sz = (m[8]*pSrc->m_Vec.x + m[9]*pSrc->m_Vec.y + m[10]*pSrc->m_Vec.z + m[11]) * w;
	pDest->rhw = w;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_WarbleStart   [0x1000a8c0]
// ----------------------------------------------------------------------- //

void PRE_CALL d3d_WarbleStart()
{
	g_iWarble = (long)g_fWarbleSpeed;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_WarbleTransformVert   [0x1000a900]
// ----------------------------------------------------------------------- //

void __fastcall d3d_WarbleTransformVert(ModelVert *pSrc, TLVertex *pDest, ModelNodeXForm *pNode)
{
	float *m = pNode->m;
	float w, scale;
	float x, y, z;
	long i;

	i = g_iWarble & 31;
	scale = g_WarbleDelta[i] * g_fWarbleScale + g_WarbleTable[i];
	g_iWarble++;

	x = pSrc->m_Vec.x * scale;
	y = pSrc->m_Vec.y * scale;
	z = pSrc->m_Vec.z * scale;

	w = 1.0f / (m[12]*x + m[13]*y + m[14]*z + m[15]);
	pDest->sx = (m[0]*x + m[1]*y + m[2]*z + m[3]) * w;
	pDest->sy = (m[4]*x + m[5]*y + m[6]*z + m[7]) * w;
	pDest->sz = (m[8]*x + m[9]*y + m[10]*z + m[11]) * w;
	pDest->rhw = w;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_EnvMapVert   [0x1000a9f0]
// ----------------------------------------------------------------------- //

void __fastcall d3d_EnvMapVert(ModelVert *pSrc, TLVertex *pDest)
{
	ModelNodeXForm *pNode;
	float nx, ny, nz, u, v;

	pNode = &g_pNodeXForms[pSrc->m_iNode];
	nx = (float)pSrc->m_Normal[0];
	ny = (float)pSrc->m_Normal[1];
	nz = (float)pSrc->m_Normal[2];

	u = g_100454f8 + (pNode->m[0]*nx + pNode->m[1]*ny + pNode->m[2]*nz) * g_100454f0;
	v = g_100454f4 + (pNode->m[4]*nx + pNode->m[5]*ny + pNode->m[6]*nz) * g_100454ec;
	pDest->tu = u;
	pDest->tv = v;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_NullPre, d3d_NullPost
//
//	PURPOSE:	Empty callbacks. The linker folds them with the other empty
//				functions (0x10009380).
// ----------------------------------------------------------------------- //

static void PRE_CALL d3d_NullPre()
{
}

static void __fastcall d3d_NullPost(ModelVert *pSrc, TLVertex *pDest)
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TransformModelVerts   [0x1000aa90]
//
//	PURPOSE:	Transforms and lights the vertices of the current LOD.
//				fnPre is called once, fnTransform and fnPost for each
//				vertex.
// ----------------------------------------------------------------------- //

// NEAR (Shogo): register allocation and spills in the set-up and in the loops
// differ (23 blocks, retail is 48 bytes larger). It is not static, thus
// icl makes the stack entry 0x1000aa90 in front of the register entry
// 0x1000aa9c, as retail.
#ifdef BLOOD2
// Identical in D3D.REN (0x10010e70). The color ramp array has 32 entries
// in Blood II; only the first 16 are used.
void d3d_TransformModelVerts(PreFn fnPre, TransformFn fnTransform, PostFn fnPost)
{
	DWORD colors[32];
	unsigned char *pColor;
	ModelVert *pVert, *pStart, *pEnd;
	TLVertex *pTL, *pDest;
	TLVertex **ppVert, **ppLODEnd, **ppList, **ppStop;
	long *pNormal;
	DVector vColor, vStep;
	float tu, tv;
	ModelNodeXForm *pNode;
	DWORD i, iStart;

	d3d_SetupNodeTransforms(g_100453dc, g_100453d4->m_pFromAnim, g_100453d4->m_pToAnim,
		g_100453d4->m_iFromKey, g_100453d4->m_iToKey, g_100453d4->m_fPercent);

	iStart = g_100453dc->m_LODStarts[g_100453d0];
	pStart = &g_100453dc->m_Verts[iStart];
	pEnd = &g_100453dc->m_Verts[g_100453dc->m_nLODVerts];
	ppList = g_10045334;
	ppLODEnd = &g_10045334[g_100453dc->m_nLODVerts];

	vColor.x = g_ModelLightAdd.x;
	vColor.y = g_ModelLightAdd.y;
	vColor.z = g_ModelLightAdd.z;
	vStep.x = g_ModelAmbient.x * 0.0625f;
	vStep.y = g_ModelAmbient.y * 0.0625f;
	vStep.z = g_ModelAmbient.z * 0.0625f;

	// Make the color ramp.
	pColor = (unsigned char*)colors;
	for (i=16; i != 0; i--)
	{
		pColor[2] = (unsigned char)RoundFloatToLong(vColor.x);
		pColor[1] = (unsigned char)RoundFloatToLong(vColor.y);
		pColor[0] = (unsigned char)RoundFloatToLong(vColor.z);
		pColor[3] = g_ModelAlpha;
		vColor.x += vStep.x;
		vColor.y += vStep.y;
		vColor.z += vStep.z;
		pColor += 4;
	}

	fnPre();

	// Transform the vertices of the LOD.
	ppVert = &g_10045334[iStart];
	pTL = g_10045354;
	for (pVert=pStart; pVert < pEnd; pVert++)
	{
		*ppVert++ = pTL;
		pNode = &g_100453dc->m_Nodes[pVert->m_iNode];
		fnTransform(pVert, pTL, pNode);
		pNormal = ((long (*)[3])g_NodeNormals[0])[pVert->m_iNode];
		pTL->color = colors[(pVert->m_Normal[0]*pNormal[0] + pVert->m_Normal[1]*pNormal[1] +
			pVert->m_Normal[2]*pNormal[2] + 0x20000) >> 14];
		tu = pVert->m_tu;
		tv = pVert->m_tv;
		pTL->tu = tu;
		pTL->tv = tv;
		fnPost(pVert, pTL);
		pTL++;
	}

	// The extra vertices start as their own vertices.
	pTL = &g_10045354[g_100453dc->m_nLODVerts - iStart];
	ppStop = &ppLODEnd[g_100453d0];
	for (ppVert=ppLODEnd; ppVert < ppStop; ppVert++)
	{
		*ppVert = pTL;
		pTL++;
	}

	// Go back over them: transform the ones that are used, and give
	// each one to its two parents.
	pDest = &g_10045354[g_100453dc->m_nLODVerts + g_100453d0 - 1 - iStart];
	pTL = pDest;
	ppVert = ppLODEnd + g_100453d0 - 1;
	pVert = pEnd + g_100453d0 - 1;
	for ( ; pVert >= pEnd; pVert--)
	{
		if (*ppVert == pTL)
		{
			pNode = &g_100453dc->m_Nodes[pVert->m_iNode];
			fnTransform(pVert, pDest, pNode);
			pNormal = ((long (*)[3])g_NodeNormals[0])[pVert->m_iNode];
			pTL->color = colors[(pVert->m_Normal[0]*pNormal[0] + pVert->m_Normal[1]*pNormal[1] +
				pVert->m_Normal[2]*pNormal[2] + 0x20000) >> 14];
			tu = pVert->m_tu;
			tv = pVert->m_tv;
			pTL->tu = tu;
			pTL->tv = tv;
			fnPost(pVert, pTL);
		}

		ppList[pVert->m_Index1] = *ppVert;
		ppList[pVert->m_Index2] = *ppVert;
		ppVert--;
		pTL--;
		pDest--;
	}
}
#else
void d3d_TransformModelVerts(PreFn fnPre, TransformFn fnTransform, PostFn fnPost)
{
	DWORD colors[16];
	unsigned char *pColor;
	ModelVert *pVert, *pStart, *pEnd;
	TLVertex *pTL, *pDest;
	TLVertex **ppVert, **ppLODEnd, **ppList, **ppStop;
	long *pNormal;
	DVector vColor, vStep;
	DWORD i, iStart;

	d3d_SetupNodeTransforms(g_100453dc, g_100453d4->m_pFromAnim, g_100453d4->m_pToAnim,
		g_100453d4->m_iFromKey, g_100453d4->m_iToKey, g_100453d4->m_fPercent);

	iStart = g_100453dc->m_LODStarts[g_100453d0];
	pStart = &g_100453dc->m_Verts[iStart];
	pEnd = &g_100453dc->m_Verts[g_100453dc->m_nLODVerts];
	ppList = g_10045334;
	ppLODEnd = &g_10045334[g_100453dc->m_nLODVerts];

	vStep.x = g_ModelAmbient.x * 0.0625f;
	vStep.y = g_ModelAmbient.y * 0.0625f;
	vStep.z = g_ModelAmbient.z * 0.0625f;
	vColor.x = g_ModelLightAdd.x;
	vColor.y = g_ModelLightAdd.y;
	vColor.z = g_ModelLightAdd.z;

	// Make the color ramp.
	pColor = (unsigned char*)colors;
	for (i=16; i != 0; i--)
	{
		pColor[2] = (unsigned char)RoundFloatToLong(vColor.x);
		pColor[1] = (unsigned char)RoundFloatToLong(vColor.y);
		pColor[0] = (unsigned char)RoundFloatToLong(vColor.z);
		pColor[3] = g_ModelAlpha;
		vColor.x += vStep.x;
		vColor.y += vStep.y;
		vColor.z += vStep.z;
		pColor += 4;
	}

	fnPre();

	// Transform the vertices of the LOD.
	ppVert = &g_10045334[iStart];
	pTL = g_10045354;
	for (pVert=pStart; pVert < pEnd; pVert++)
	{
		*ppVert++ = pTL;
		fnTransform(pVert, pTL, &g_100453dc->m_Nodes[pVert->m_iNode]);
		pNormal = ((long (*)[3])g_NodeNormals[0])[pVert->m_iNode];
		pTL->color = colors[(pVert->m_Normal[0]*pNormal[0] + pVert->m_Normal[1]*pNormal[1] +
			pVert->m_Normal[2]*pNormal[2] + 0x20000) >> 14];
		pTL->tu = pVert->m_tu;
		pTL->tv = pVert->m_tv;
		fnPost(pVert, pTL);
		pTL++;
	}

	// The extra vertices start as their own vertices.
	pTL = &g_10045354[g_100453dc->m_nLODVerts - iStart];
	ppStop = &ppLODEnd[g_100453d0];
	for (ppVert=ppLODEnd; ppVert < ppStop; ppVert++)
	{
		*ppVert = pTL;
		pTL++;
	}

	// Go back over them: transform the ones that are used, and give
	// each one to its two parents.
	pTL = &g_10045354[g_100453dc->m_nLODVerts + g_100453d0 - 1 - iStart];
	pDest = pTL;
	ppVert = &ppLODEnd[g_100453d0 - 1];
	for (pVert=&pEnd[g_100453d0 - 1]; pVert >= pEnd; pVert--)
	{
		if (*ppVert == pTL)
		{
			fnTransform(pVert, pDest, &g_100453dc->m_Nodes[pVert->m_iNode]);
			pNormal = ((long (*)[3])g_NodeNormals[0])[pVert->m_iNode];
			pTL->color = colors[(pVert->m_Normal[0]*pNormal[0] + pVert->m_Normal[1]*pNormal[1] +
				pVert->m_Normal[2]*pNormal[2] + 0x20000) >> 14];
			pTL->tu = pVert->m_tu;
			pTL->tv = pVert->m_tv;
			fnPost(pVert, pTL);
		}

		ppList[pVert->m_Index1] = *ppVert;
		ppList[pVert->m_Index2] = *ppVert;
		ppVert--;
		pTL--;
		pDest--;
	}
}
#endif


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TransformModelVertsDefault   [0x1000ae80]
// ----------------------------------------------------------------------- //

void d3d_TransformModelVertsDefault()
{
	d3d_TransformModelVerts(d3d_NullPre, d3d_TransformVert, d3d_NullPost);
}


// The SDK's inline helpers (matrix_ops.h, the engine's quat_ConvertToMatrix
// and drawpsys_tri.cpp's d3d_SetupTransform). icl inlines them here.

// Fills nCount DWORDs at pDest with val.
__inline void d3d_FillDWords(void *pDest, DWORD val, DWORD nCount)
{
	__asm
	{
		mov		ecx, nCount
		mov		edi, pDest
		mov		eax, val
		repnz stosd
	}
}

__inline void MatMul_Inline(DMatrix *pDest, DMatrix *pMat1, DMatrix *pMat2)
{
	pDest->m[0][0] = pMat1->m[0][0]*pMat2->m[0][0] + pMat1->m[0][1]*pMat2->m[1][0] + pMat1->m[0][2]*pMat2->m[2][0] + pMat1->m[0][3]*pMat2->m[3][0];
	pDest->m[1][0] = pMat1->m[1][0]*pMat2->m[0][0] + pMat1->m[1][1]*pMat2->m[1][0] + pMat1->m[1][2]*pMat2->m[2][0] + pMat1->m[1][3]*pMat2->m[3][0];
	pDest->m[2][0] = pMat1->m[2][0]*pMat2->m[0][0] + pMat1->m[2][1]*pMat2->m[1][0] + pMat1->m[2][2]*pMat2->m[2][0] + pMat1->m[2][3]*pMat2->m[3][0];
	pDest->m[3][0] = pMat1->m[3][0]*pMat2->m[0][0] + pMat1->m[3][1]*pMat2->m[1][0] + pMat1->m[3][2]*pMat2->m[2][0] + pMat1->m[3][3]*pMat2->m[3][0];

	pDest->m[0][1] = pMat1->m[0][0]*pMat2->m[0][1] + pMat1->m[0][1]*pMat2->m[1][1] + pMat1->m[0][2]*pMat2->m[2][1] + pMat1->m[0][3]*pMat2->m[3][1];
	pDest->m[1][1] = pMat1->m[1][0]*pMat2->m[0][1] + pMat1->m[1][1]*pMat2->m[1][1] + pMat1->m[1][2]*pMat2->m[2][1] + pMat1->m[1][3]*pMat2->m[3][1];
	pDest->m[2][1] = pMat1->m[2][0]*pMat2->m[0][1] + pMat1->m[2][1]*pMat2->m[1][1] + pMat1->m[2][2]*pMat2->m[2][1] + pMat1->m[2][3]*pMat2->m[3][1];
	pDest->m[3][1] = pMat1->m[3][0]*pMat2->m[0][1] + pMat1->m[3][1]*pMat2->m[1][1] + pMat1->m[3][2]*pMat2->m[2][1] + pMat1->m[3][3]*pMat2->m[3][1];

	pDest->m[0][2] = pMat1->m[0][0]*pMat2->m[0][2] + pMat1->m[0][1]*pMat2->m[1][2] + pMat1->m[0][2]*pMat2->m[2][2] + pMat1->m[0][3]*pMat2->m[3][2];
	pDest->m[1][2] = pMat1->m[1][0]*pMat2->m[0][2] + pMat1->m[1][1]*pMat2->m[1][2] + pMat1->m[1][2]*pMat2->m[2][2] + pMat1->m[1][3]*pMat2->m[3][2];
	pDest->m[2][2] = pMat1->m[2][0]*pMat2->m[0][2] + pMat1->m[2][1]*pMat2->m[1][2] + pMat1->m[2][2]*pMat2->m[2][2] + pMat1->m[2][3]*pMat2->m[3][2];
	pDest->m[3][2] = pMat1->m[3][0]*pMat2->m[0][2] + pMat1->m[3][1]*pMat2->m[1][2] + pMat1->m[3][2]*pMat2->m[2][2] + pMat1->m[3][3]*pMat2->m[3][2];

	pDest->m[0][3] = pMat1->m[0][0]*pMat2->m[0][3] + pMat1->m[0][1]*pMat2->m[1][3] + pMat1->m[0][2]*pMat2->m[2][3] + pMat1->m[0][3]*pMat2->m[3][3];
	pDest->m[1][3] = pMat1->m[1][0]*pMat2->m[0][3] + pMat1->m[1][1]*pMat2->m[1][3] + pMat1->m[1][2]*pMat2->m[2][3] + pMat1->m[1][3]*pMat2->m[3][3];
	pDest->m[2][3] = pMat1->m[2][0]*pMat2->m[0][3] + pMat1->m[2][1]*pMat2->m[1][3] + pMat1->m[2][2]*pMat2->m[2][3] + pMat1->m[2][3]*pMat2->m[3][3];
	pDest->m[3][3] = pMat1->m[3][0]*pMat2->m[0][3] + pMat1->m[3][1]*pMat2->m[1][3] + pMat1->m[3][2]*pMat2->m[2][3] + pMat1->m[3][3]*pMat2->m[3][3];
}

__inline void MatVMul_3x3_Inline(DVector *pDest, DMatrix *pMat, DVector *pSrc)
{
	pDest->x = pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z;
	pDest->y = pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z;
	pDest->z = pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z;
}

__inline void MatVMul_InPlace_3x3_Inline(DMatrix *pMat, DVector *pSrc)
{
	DVector temp;

#ifdef BLOOD2
	float x = pSrc->x;

	temp.x = pMat->m[0][0]*x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z;
	temp.y = pMat->m[1][0]*x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z;
	temp.z = pMat->m[2][0]*x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z;
	*(DWORD*)&pSrc->x = *(DWORD*)&temp.x;
	*(DWORD*)&pSrc->y = *(DWORD*)&temp.y;
	*(DWORD*)&pSrc->z = *(DWORD*)&temp.z;
#else
	MatVMul_3x3_Inline(&temp, pMat, pSrc);
	pSrc->x = temp.x;
	pSrc->y = temp.y;
	pSrc->z = temp.z;
#endif
}

__inline void MatVMul_Transposed3x3(DVector *pDest, DMatrix *pMat, DVector *pSrc)
{
	pDest->x = pMat->m[0][0]*pSrc->x + pMat->m[1][0]*pSrc->y + pMat->m[2][0]*pSrc->z;
	pDest->y = pMat->m[0][1]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[2][1]*pSrc->z;
	pDest->z = pMat->m[0][2]*pSrc->x + pMat->m[1][2]*pSrc->y + pMat->m[2][2]*pSrc->z;
}

__inline void quat_ConvertToMatrix_Inline(float *pQuat, float mat[4][4])
{
	float s, xs, ys, zs, wx, wy, wz, xx, xy, xz, yy, yz, zz;

	s = 2.0f / ((pQuat[0] * pQuat[0]) + (pQuat[1] * pQuat[1]) +
		(pQuat[2] * pQuat[2]) + (pQuat[3] * pQuat[3]));

	xs = pQuat[0] * s;
	ys = pQuat[1] * s;
	zs = pQuat[2] * s;

	wx = pQuat[3] * xs;
	wy = pQuat[3] * ys;
	wz = pQuat[3] * zs;

	xx = pQuat[0] * xs;
	xy = pQuat[0] * ys;
	xz = pQuat[0] * zs;

	yy = pQuat[1] * ys;
	yz = pQuat[1] * zs;

	zz = pQuat[2] * zs;

	mat[0][0] = 1.0f - (yy + zz);
	mat[0][1] = xy - wz;
	mat[0][2] = xz + wy;

	mat[1][0] = xy + wz;
	mat[1][1] = 1.0f - (xx + zz);
	mat[1][2] = yz - wx;

	mat[2][0] = xz - wy;
	mat[2][1] = yz + wx;
	mat[2][2] = 1.0f - (xx + yy);

	mat[0][3] = mat[1][3] = mat[2][3] = mat[3][0] = mat[3][1] = mat[3][2] = 0.0f;
	mat[3][3] = 1.0f;
}

__inline void d3d_SetupTransform_Inline(DVector *pPos, float *pRot, DVector *pScale, DMatrix *pMat)
{
	if(pRot[0] > 100000.0f || pRot[0] < -100000.0f)
		pRot[0] = 0.0f;

	if(pRot[1] > 100000.0f || pRot[1] < -100000.0f)
		pRot[1] = 0.0f;

	if(pRot[2] > 100000.0f || pRot[2] < -100000.0f)
		pRot[2] = 0.0f;

	if(pRot[3] > 100000.0f || pRot[3] < -100000.0f)
		pRot[3] = 1.0f;

	quat_ConvertToMatrix_Inline(pRot, pMat->m);

	pMat->m[0][0] *= pScale->x;
	pMat->m[1][0] *= pScale->x;
	pMat->m[2][0] *= pScale->x;

	pMat->m[0][1] *= pScale->y;
	pMat->m[1][1] *= pScale->y;
	pMat->m[2][1] *= pScale->y;

	pMat->m[0][2] *= pScale->z;
	pMat->m[1][2] *= pScale->z;
	pMat->m[2][2] *= pScale->z;

	pMat->m[0][3] = pPos->x;
	pMat->m[1][3] = pPos->y;
	pMat->m[2][3] = pPos->z;
}


#ifdef BLOOD2
// Blood II only: the last part of the light set-up of d3d_DrawModelInstance.
// The name is not known. As an inline function its locals get the stack
// slots of retail.
__inline void d3d_LightNodes()
{
	DVector vLight, vNormal;
	DMatrix *pXForm;
	long *pNormal;
	float fMag, fInv;
	DWORD i;

	// The light direction in the space of each node (x 1024).
	vLight.y = -g_ModelLightDirs[3].y;
	vLight.z = -g_ModelLightDirs[3].z;
	vLight.x = -g_ModelLightDirs[3].x;
	MatVMul_InPlace_3x3_Inline(&g_ViewParams.m_mView, &vLight);

	pXForm = g_pNodeXFormsCur;
	pNormal = g_NodeNormals[0];
	for (i=g_100453dc->m_nNodes; i != 0; i--)
	{
		MatVMul_Transposed3x3(&vNormal, pXForm, &vLight);

		fMag = VEC_MAG(vNormal);
		if (fMag < 0.0001f || fMag > 10000.0f)
		{
			vNormal.x = 1.0f;
			vNormal.y = 0.0f;
			vNormal.z = 0.0f;
		}
		else
		{
			fInv = 1.0f / fMag;
			vNormal.x *= fInv;
			vNormal.y *= fInv;
			vNormal.z *= fInv;
		}

		pNormal[0] = RoundFloatToLong(vNormal.x * 1024.0f);
		pNormal[1] = RoundFloatToLong(vNormal.y * 1024.0f);
		pNormal[2] = RoundFloatToLong(vNormal.z * 1024.0f);

		pNormal += 3;
		pXForm++;
	}
}
#endif


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModelInstance   [0x1000aea0]
//
//	PURPOSE:	Draws one model instance: selects the LOD, lights the
//				model, makes the node transforms and the node light
//				normals, transforms the vertices and draws the triangles.
// ----------------------------------------------------------------------- //

// Identical in D3D.REN (0x10011230). Shogo: NEAR, 4800 bytes as retail. 17 small blocks differ: three float compares use a memory operand
// where retail loads the constant or g_fModelDist into a register
// (the LOD compare, the quaternion w test, the node normal length test),
// and the x87 order in the quaternion products is different.
static void d3d_DrawModelInstance(ModelInstance *pInstance)
{
	DMatrix mTransform, mView, mNodes;
	DVector vDist, vLight, vNormal;
	ModelAnim *pFromAnim, *pToAnim;
	DMatrix *pXForm;
	long *pNormal;
	unsigned char *pPiece;
	float fMinDist, fMaxDist, fLODStep, fMag, fInv;
	BYTE nAlpha, nFog;
	DWORD i;

	g_100453d4 = &pInstance->m_Tracker;
	g_100453dc = pInstance->m_Tracker.m_pModel;
	g_100453d8 = pInstance;

	if ((g_CV_EnvMapAll || (pInstance->m_Flags & 0x20)) && g_CV_EnvMapEnable && g_pStruct->m_DataDC)
		g_bModelEnvMap = 1;
	else
		g_bModelEnvMap = 0;

	if (!g_CV_DrawGuns && (pInstance->m_Flags & 0x40))
		return;

	pFromAnim = g_100453d4->m_pFromAnim;
	pToAnim = g_100453d4->m_pToAnim;

	// Select the LOD from the distance to the eye.
	vDist.x = g_100453d8->m_Pos.x - g_ViewParams.m_Pos.x;
	vDist.y = g_100453d8->m_Pos.y - g_ViewParams.m_Pos.y;
	vDist.z = g_100453d8->m_Pos.z - g_ViewParams.m_Pos.z;
	g_fModelDist = VEC_MAG(vDist);

	fMinDist = g_100453dc->m_LODDist[0] * g_CV_LodScale;
	fMaxDist = g_CV_LodScale * g_100453dc->m_LODDist[2];
	fLODStep = g_CV_LodScale * g_100453dc->m_LODDist[1];

	if (g_CV_TintModels && (pInstance->m_Flags & 4) && pInstance->m_ColorA == 0xff)
		g_100453bc = 1;
	else
		g_100453bc = 0;

	if (fMinDist > g_fModelDist)
	{
		g_100453d0 = 0;
	}
	else
	{
		if (g_fModelDist > fMaxDist)
			return;

		g_100453d0 = (long)((g_fModelDist - fMinDist) / fLODStep);
	}

	g_100453d0 += g_CV_LodOffset;
	if (g_100453d0 >= g_100453dc->m_nLODs)
		g_100453d0 = g_100453dc->m_nLODs - 1;
	if (g_100453d0 < 0)
		g_100453d0 = 0;

#ifdef BLOOD2
	if (g_fModelDist >= g_100453dc->m_D8)
		g_100453c0 = 1;
	else
		g_100453c0 = 0;
#else
	if (g_fModelDist < g_100453dc->m_D8)
		g_100453c0 = 0;
	else
		g_100453c0 = 1;
#endif

	d3d_LightModel();

	if (g_100453d0 * 2 >= g_100453dc->m_A0)
		return;

	if (!d3d_InitModelBuffers())
		return;

	if (g_ModelHookData.m_ObjectFlags & 0x40)
	{
		g_ClipFlags |= 1;
		g_ViewParams.m_NearZ = 0.01f;
	}

	// The model transform. The z column is negated.
	d3d_SetupTransform_Inline(&g_100453d8->m_Pos, g_100453d8->m_Rot, &g_100453d8->m_Scale, &mTransform);
	mTransform.m[0][2] = -mTransform.m[0][2];
	mTransform.m[1][2] = -mTransform.m[1][2];
	mTransform.m[2][2] = -mTransform.m[2][2];
	mTransform.m[3][2] = -mTransform.m[3][2];

	if (g_bModelEnvMap)
	{
		d3d_SetupModelTransforms(g_100453dc, pFromAnim, pToAnim, g_100453d4->m_iFromKey,
			g_100453d4->m_iToKey, g_100453d4->m_fPercent, &mTransform, (DMatrix*)g_pNodeXForms);
	}

	if (g_CV_CoolFog)
	{
		d3d_GetFogColor(&g_100453d8->m_Pos, g_ModelColor);
		nAlpha = g_ModelColor[3];
		nFog = g_10045510;
		if (nAlpha > nFog)
			g_ModelColor[3] = nAlpha - nFog;
		else
			g_ModelColor[3] = 0;
	}

	if (g_ClipFlags & 0x3f)
	{
		g_pNodeXFormsCur = (DMatrix*)g_100453dc->m_Nodes;
		MatMul_Inline(&mNodes, &g_ViewParams.m_mWorldToCamera, &mTransform);
	}
	else
	{
		MatMul(&mView, &g_ViewParams.m_mView, &mTransform);
		d3d_SetupModelTransforms(g_100453dc, pFromAnim, pToAnim, g_100453d4->m_iFromKey,
			g_100453d4->m_iToKey, g_100453d4->m_fPercent, &mView, g_pNodeMats);
		g_pNodeXFormsCur = g_pNodeMats;
		MatMul_Inline(&mNodes, &g_ViewParams.m_mFullTransform, &mTransform);
	}

	d3d_SetupModelTransforms(g_100453dc, pFromAnim, pToAnim, g_100453d4->m_iFromKey,
		g_100453d4->m_iToKey, g_100453d4->m_fPercent, &mNodes, (DMatrix*)g_100453dc->m_Nodes);

#ifdef BLOOD2
	d3d_LightNodes();
#else
	// The light direction in the space of each node (x 1024).
	vLight.x = -g_ModelLightDirs[3].x;
	vLight.y = -g_ModelLightDirs[3].y;
	vLight.z = -g_ModelLightDirs[3].z;
	MatVMul_InPlace_3x3_Inline(&g_ViewParams.m_mView, &vLight);

	pXForm = g_pNodeXFormsCur;
	pNormal = g_NodeNormals[0];
	for (i=g_100453dc->m_nNodes; i != 0; i--)
	{
		MatVMul_Transposed3x3(&vNormal, pXForm, &vLight);

		fMag = VEC_MAG(vNormal);
		if (fMag < 0.0001f || fMag > 10000.0f)
		{
			vNormal.x = 1.0f;
			vNormal.y = 0.0f;
			vNormal.z = 0.0f;
		}
		else
		{
			fInv = 1.0f / fMag;
			vNormal.x *= fInv;
			vNormal.y *= fInv;
			vNormal.z *= fInv;
		}

		pNormal[0] = RoundFloatToLong(vNormal.x * 1024.0f);
		pNormal[1] = RoundFloatToLong(vNormal.y * 1024.0f);
		pNormal[2] = RoundFloatToLong(vNormal.z * 1024.0f);

		pXForm++;
		pNormal += 3;
	}
#endif

	// Show all the pieces, then hide the pieces of the instance.
	d3d_FillDWords(g_10045364, 0x01010101, g_100453dc->m_nTris);
	if (g_100453d8->m_pHiddenPieces)
	{
		pPiece = g_100453d8->m_pHiddenPieces;
		while (*pPiece != 0xff)
		{
			((unsigned char*)g_10045364)[*pPiece] = 0;
			pPiece++;
		}
	}

	if (g_CV_ModelWarble)
	{
		if (g_bModelEnvMap)
			d3d_TransformModelVerts(d3d_WarbleStart, d3d_WarbleTransformVert, d3d_EnvMapVert);
		else
			d3d_TransformModelVerts(d3d_WarbleStart, d3d_WarbleTransformVert, d3d_NullPost);
	}
	else
	{
		if (g_bModelEnvMap)
			d3d_TransformModelVerts(d3d_NullPre, d3d_TransformVert, d3d_EnvMapVert);
		else
			d3d_TransformModelVerts(d3d_NullPre, d3d_TransformVert, d3d_NullPost);
	}

	d3d_DrawModelPart(&mTransform);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ClipModel   [0x1000c160]
//
//	PURPOSE:	Tests the model sphere against the view planes. Returns
//				FALSE when it is outside. Clears the bit of each plane
//				that the sphere is fully in front of.
// ----------------------------------------------------------------------- //

// The plane loop is in a separate static function (icl puts it in line
// here). The icl inliner looks for loops only in the original body of a
// function (mcpcom -mIPOPT_trace=8: "has loops"). With the loop in a
// helper, d3d_ClipModel "has no loops", and with more than 15 statements
// and expressions icl does not put it in line in d3d_DrawModel. Thus
// d3d_ClipModel is a function of its own with the register entry, as in
// retail (soft.ren has the same form).
//
// NEAR (d3d_ClipModel): in D3D.REN (0x10012580) two instructions differ:
// retail takes the negated radius from the FPU stack in each pass (fld st(1);
// fsubr [0.0]), ours from g_fModelRadius (with the argument icl moves the
// negation out of the loop). In Shogo: 272 bytes, retail 256. The loop is as retail. The
// MAX compares use a memory operand (fxch; fcom [mem]); retail compares
// two registers (fcom st(1)) and tests only C0. The soft.ren retail code
// has our form. Tried: locals for the two radii, MAX written with <, <=,
// >= and a double cast, an inline max function, /O2 for the file.
static int d3d_ClipToPlanes(DPlane *pPlane, DVector *pPos, float radius, DWORD *pClipFlags)
{
	float dist;
	int i;

	*pClipFlags = 0x3f;
	for (i=0; i < 6; i++)
	{
		dist = pPlane->DistTo(*pPos);

#ifdef BLOOD2
		if (-g_fModelRadius > dist)		// the same value
#else
		if (dist < -radius)
#endif
			return(0);

		if (dist > radius)
			*pClipFlags &= ~(1 << i);

		pPlane++;
	}

	return(1);
}

static int d3d_ClipModel(ModelInstance *pInstance, DWORD *pClipFlags)
{
	float radius, scale;
	DPlane *pPlane;

	radius = MAX(pInstance->m_Tracker.m_pFromAnim->m_Radius, pInstance->m_Tracker.m_pToAnim->m_Radius);
	scale = MAX(pInstance->m_Scale.x, MAX(pInstance->m_Scale.y, pInstance->m_Scale.z));
	g_fModelRadius = radius * scale;

	if (pInstance->m_Flags & 0x40)
		pPlane = g_ViewParams.m_ClipPlanes2;
	else
		pPlane = g_ViewParams.m_ClipPlanes;

#ifdef BLOOD2
	if (!d3d_ClipToPlanes(pPlane, &pInstance->m_Pos, g_fModelRadius, pClipFlags))
		return(0);
	return(1);
#else
	return(d3d_ClipToPlanes(pPlane, &pInstance->m_Pos, g_fModelRadius, pClipFlags));
#endif
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModel   [0x1000c260]
// ----------------------------------------------------------------------- //

// Identical in D3D.REN (0x10012670): see CBaseCounter in counter.h for the
// reason. Shogo: NEAR, only the frame differs: icl gives 0x14 bytes and makes the
// counter address with mov and add; retail has 0x0c bytes, `lea` and a
// push for the argument slot (soft.ren has the same difference). Tried: a
// pointer local for the counter, a local for the ticks.
void d3d_DrawModel(ModelInstance *pInstance)
{
	CBaseCounter cnt;

	if (g_CV_DrawModels)
	{
		if (d3d_ClipModel(pInstance, &g_ClipFlags))
		{
			cnt_StartCounter(&cnt);
			d3d_DrawModelInstance(pInstance);
			*g_pSceneDesc->m_pTicks[1] += cnt_EndCounter(&cnt);
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ModelLineTest   [0x1000c2c0]
//
//	PURPOSE:	Casts a line 3000 units down from pPos into the world.
//				Returns TRUE when it hits something.
// ----------------------------------------------------------------------- //

int d3d_ModelLineTest(DVector *pPos, DPlane *pPlane)
{
	DVector vEnd, vHit;

	if (g_fModelDist > 1500.0f)
		return(0);

	vEnd.x = pPos->x;
	vEnd.y = pPos->y - 3000.0f;
	vEnd.z = pPos->z;
	return(i_IntersectLine(g_pWorldBsp->m_pRootNode, pPos, &vEnd, &vHit, pPlane, NULL) != NULL);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetupShadowMatrix   [0x1000c330]
//
//	PURPOSE:	Makes the matrix that projects along pDir onto pPlane.
// ----------------------------------------------------------------------- //

void d3d_SetupShadowMatrix(DMatrix *pMat, DPlane *pPlane, DVector *pUnused, DVector *pDir)
{
	float dot;

	dot = pPlane->m_Normal.x*pDir->x + pPlane->m_Normal.y*pDir->y + pPlane->m_Normal.z*pDir->z;

	pMat->m[0][0] = -pPlane->m_Normal.x*pDir->x + dot;
	pMat->m[0][1] = -pPlane->m_Normal.y*pDir->x;
	pMat->m[0][2] = -pPlane->m_Normal.z*pDir->x;
	pMat->m[0][3] = pDir->x*pPlane->m_Dist;

	pMat->m[1][0] = -pPlane->m_Normal.x*pDir->y;
	pMat->m[1][1] = -pPlane->m_Normal.y*pDir->y + dot;
	pMat->m[1][2] = -pPlane->m_Normal.z*pDir->y;
	pMat->m[1][3] = pDir->y*pPlane->m_Dist;

	pMat->m[2][0] = -pPlane->m_Normal.x*pDir->z;
	pMat->m[2][1] = -pPlane->m_Normal.y*pDir->z;
	pMat->m[2][2] = -pPlane->m_Normal.z*pDir->z + dot;
	pMat->m[2][3] = pDir->z*pPlane->m_Dist;

	pMat->m[3][0] = 0.0f;
	pMat->m[3][1] = 0.0f;
	pMat->m[3][2] = 0.0f;
	pMat->m[3][3] = dot;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitModelLightDirs   [0x1000c3f0]
// ----------------------------------------------------------------------- //

void d3d_InitModelLightDirs()
{
	VEC_SET(g_ModelLightDirs[3], 0.0f, -2.0f, -1.0f);
	VEC_NORM(g_ModelLightDirs[3]);

	VEC_SET(g_ModelLightDirs[4], 0.0f, -2.0f, 0.0f);
	VEC_NORM(g_ModelLightDirs[4]);

	VEC_SET(g_ModelLightDirs[0], 0.0f, -1.0f, -1.0f);
	VEC_SET(g_ModelLightDirs[1], -2.0f, -2.0f, -2.0f);
	VEC_SET(g_ModelLightDirs[2], 2.0f, -2.0f, -1.0f);
	VEC_NORM(g_ModelLightDirs[0]);
	VEC_NORM(g_ModelLightDirs[1]);
	VEC_NORM(g_ModelLightDirs[2]);

	g_OpaqueModels.m_pPrev = g_OpaqueModels.m_pNext = &g_OpaqueModels;
	g_TranslucentModels.m_pPrev = g_TranslucentModels.m_pNext = &g_TranslucentModels;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_RebuildWarbleTable   [0x1000c610]
//
//	NAME:		d3d_draw.cpp calls it after the message "Rebuilding warble
//				table". The name must not contain "init": icl 2.4 /Qip
//				marks a function "infreq" when its name contains "init",
//				"err", "exit", "fail", "fault", "warn" (and some more
//				words) and does not put it inline. Retail puts this
//				function inline in d3d_InitModels.
// ----------------------------------------------------------------------- //

void d3d_RebuildWarbleTable()
{
	int i;
	float fSin, fScale, k;

	for (i=0; i < 32; i++)
	{
		fSin = (float)sin((float)i * (1.0f / 32.0f) * 6.2831855f);
		fScale = g_CV_WarbleScale;
#ifdef LITHTECH_MODERN
		if (fScale < 0.0f)
			fScale = 0.0f;
		else if (fScale > 1.0f)
			fScale = 1.0f;
#endif

		// RETAIL BUG: the clamped scale sets the wave size, but the
		// unclamped scale is added as the base.
		k = (1.0f - (fScale < 0.0f ? 0.0f : (fScale > 1.0f ? 1.0f : fScale))) * 0.5f;
		g_WarbleTable[i] = fSin * k + (fScale + k);
	}

	for (i=0; i < 32; i++)
		g_WarbleDelta[i] = g_WarbleTable[(i+1) & 31] - g_WarbleTable[i];
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TermModels   [0x1000c6c0]
// ----------------------------------------------------------------------- //

void d3d_TermModels()
{
	int i;

	for (i=0; i < 3; i++)
	{
		if (g_NodeNormals[i])
		{
			dfree(g_NodeNormals[i]);
			g_NodeNormals[i] = NULL;
		}
	}

	dfree(g_1004535c);
	g_1004535c = NULL;
	dfree(g_10045364);
	g_10045364 = NULL;
	dfree(g_10045334);
	g_10045334 = NULL;
	dfree(g_10045354);
	g_10045354 = NULL;
	dfree(g_pNodeXForms);
	g_pNodeXForms = NULL;
	g_nNodeXForms = 0;
	dfree(g_pNodeXForms2);
	g_pNodeXForms2 = NULL;
	dfree(g_pNodeMats);
	g_pNodeMats = NULL;

	d3d_ReleaseModelVB();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitModels   [0x1000c7c0]
//
//	The loop that clears g_NodeNormals gives the retail "push edi;
//	rep stosd; pop eax" (icl changes the loop into a block fill).
// ----------------------------------------------------------------------- //

void d3d_InitModels()
{
	int i;

	for (i=0; i < 3; i++)
		g_NodeNormals[i] = NULL;

	d3d_RebuildWarbleTable();

	g_1004535c = NULL;
	g_10045358 = NULL;
	g_10045364 = NULL;
	g_n10045360 = 0;
	g_10045334 = NULL;
	g_n10045330 = 0;
	g_10045354 = NULL;
	g_n10045350 = 0;
	g_pNodeXForms = NULL;
	g_nNodeXForms = 0;
	g_pNodeXForms2 = NULL;
	g_pNodeMats = NULL;
	g_OpaqueModels.m_pPrev = g_OpaqueModels.m_pNext = &g_OpaqueModels;
	g_fWarbleScale = 0.0f;
	g_fWarbleSpeed = 0.0f;
	g_TranslucentModels.m_pPrev = g_TranslucentModels.m_pNext = &g_TranslucentModels;
}
