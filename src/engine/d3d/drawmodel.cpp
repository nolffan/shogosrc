// drawmodel.cpp -- draws one model. PARTLY WRITTEN (0x1000aea0 is a STUB).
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
//   0x10009f30   624  d3d_AllocModelBuffers
//   0x1000a1a0    80  d3d_CallModelHook
//   0x1000a1f0   464  d3d_ApplyCloudShadow
//   0x1000a3c0  1104  d3d_LightModel
//   0x1000a810    16  DPlane::DPlane (COMDAT)
//   0x1000a820   160  d3d_TransformVert (callback)
//   0x1000a8c0    64  d3d_WarbleStart (callback)
//   0x1000a900   240  d3d_WarbleTransformVert (callback)
//   0x1000a9f0   160  d3d_EnvMapVert (callback)
//   0x1000aa90  1008  d3d_TransformModelVerts (register entry 0x1000aa9c)
//   0x1000ae80    32  d3d_TransformModelVertsDefault
//   0x1000aea0  4800  d3d_DrawModelInstance
//   0x1000c160   256  d3d_ClipModel
//   0x1000c260    96  d3d_DrawModel
//   0x1000c2c0   112  d3d_ModelLineTest
//   0x1000c330   192  d3d_SetupShadowMatrix
//   0x1000c3f0   544  d3d_InitModelLightDirs
//   0x1000c610   176  d3d_InitWarbleTable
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

struct DVector
{
	DVector() {}
	DVector(float a, float b, float c) {x=a; y=b; z=c;}

	float	Dot(DVector &v) {return x*v.x + y*v.y + z*v.z;}

	void	Norm()
	{
		float f = 1.0f / (float)sqrt(x*x + y*y + z*z);
		x *= f;
		y *= f;
		z *= f;
	}

	float x, y, z;
};

struct DPlane
{
	DPlane();

	float	DistTo(DVector &vec) {return m_Normal.Dot(vec) - m_Dist;}

	DVector	m_Normal;
	float	m_Dist;
};

class LTObject;
struct LightGridInfo;

// A list link (StdLith dlink.h LTLink).
struct LTLink
{
	LTLink	*m_pPrev;
	LTLink	*m_pNext;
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
struct CloudMapInfo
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
	DWORD			m_A0;					// 0xa0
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

struct AnimFrame
{
	char			m_Pad00[0x30];
	float			m_Radius;				// 0x30
};

// The anim tracker (the instance +0x12c).
struct ModelAnimTracker
{
	char			m_Pad00[0x20];
	void			*m_20;					// 0x20
	char			m_Pad24[0x2c-0x24];
	void			*m_2c;					// 0x2c
	void			*m_30;					// 0x30
	char			m_Pad34[0x3c-0x34];
	void			*m_3c;					// 0x3c
	void			*m_40;					// 0x40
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
	ModelAnimTracker m_Tracker;				// 0x12c
	Model			*m_pModel;				// 0x140 (in the tracker)
	char			m_Pad144[0x14c-0x144];
	AnimFrame		*m_pFrame1;				// 0x14c
	char			m_Pad150[0x15c-0x150];
	AnimFrame		*m_pFrame2;				// 0x15c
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
	char			m_Pad000[0x2d0];
	DPlane			m_ClipPlanes[6];		// 0x2d0 (0x100457ec)
	DPlane			m_ClipPlanes2[6];		// 0x330 (0x1004584c)
};

typedef void (__fastcall *TransformFn)(ModelVert *pSrc, TLVertex *pDest, ModelNodeXForm *pNode);
typedef void (__fastcall *PostFn)(ModelVert *pSrc, TLVertex *pDest);
typedef void (*PreFn)();


// Defined in other files (to headers at integration)

extern ViewParams g_ViewParams;									// 0x1004551c (common_draw)
extern "C" DWORD g_10045514;										// 0x10045514 (common_draw)
extern "C" SceneDesc *g_10045a28;								// 0x10045a28 (common_draw) the scene
extern "C" WorldBsp *g_10045a24;								// 0x10045a24 (common_draw) the world bsp

extern "C" RenderWorld *g_10045a20;								// 0x10045a20 (common_draw) the render world
extern "C" CloudMapInfo *g_10045a30;								// 0x10045a30 (common_draw) &g_pStruct->m_pWorld
extern "C" float g_100459f4;										// 0x100459f4 (common_draw) the model light scale
extern "C" float g_100459f8;										// 0x100459f8
extern "C" float g_100459fc;										// 0x100459fc
extern "C" long g_10045c64;										// 0x10045c64 (common_stuff) cloud map mask x
extern "C" long g_10045c68;										// 0x10045c68 (common_stuff) cloud map mask y
extern "C" long g_10045c6c;										// 0x10045c6c (common_stuff) cloud map pitch
extern "C" unsigned char *g_10045c74;							// 0x10045c74 (common_stuff) cloud map data

extern long		g_CV_CloudMapLight;								// 0x1004110c (common_stuff)
extern long		g_CV_DrawModels;								// 0x10041180 (common_stuff)
extern float	g_CV_WarbleScale;								// 0x10045c10 (common_stuff)

void*	dalloc(unsigned long size);										// 0x10010150 (common_stuff.h: includes the SDK DVector)
void	dfree(void *ptr);												// 0x100101e0
void d3d_ReleaseModelVB();										// 0x10007530 (drawmodel_tri)
void d3d_GetLightGridColor(LightGridInfo *pGrid, DVector *pPos, DVector *pColor);	// 0x10009670 (d3d_matrix)
void d3d_GetDynamicLightColor(LTObject *pObj, DVector *pColor);	// 0x1000c8f0 (common_draw)
void d3d_GetWorldLightColor(DVector *pPos, unsigned char *pColor);	// 0x1000ca20 (common_draw)
void MatMul(DMatrix *pDest, DMatrix *pM1, DMatrix *pM2);			// 0x100093b0 (d3d_matrix)
void d3d_SetupNodeTransforms(Model *pModel, void *p1, void *p2, void *p3, void *p4, void *p5);	// 0x100318e0 (modelanim)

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
ModelHookData g_ModelHookData = {NULL, 0, 0, NULL};				// 0x100410c0 (m_LightAdd below)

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
extern "C" ModelAnimTracker	*g_100453d4;						// 0x100453d4 (below)
extern "C" Model			*g_100453dc;
extern "C" ModelInstance	*g_100453d8;
extern "C" long				g_100453d0;
float			g_fModelDist;									// 0x100453cc
long			g_bModelEnvMap;									// 0x100453c8
float			g_fModelRadius;									// 0x100453c4
extern "C" long				g_100453c0;
extern "C" long				g_100453bc;
extern "C"
{
	LTLink		g_100453b0;										// 0x100453b0 a list (drawmodelshadows uses it)
	LTLink		g_100453a4;										// 0x100453a4 a list (drawmodelshadows uses it)
}
DVector			g_ModelLightDirs[5];							// 0x10045368 .. 0x100453a3
extern "C" void				*g_10045364;
static DWORD	g_n10045360;
extern "C" void				*g_1004535c;
extern "C" void				*g_10045358;
extern "C" TLVertex			*g_10045354;
static DWORD	g_n10045350;
unsigned char	g_ModelColor[4];								// 0x1004534c
static ModelNodeXForm	*g_pNodeXForms2;								// 0x10045348
static ModelNodeXForm	*g_pNodeXForms;									// 0x10045344
long			*g_NodeNormals[3];								// 0x10045338
extern "C" TLVertex			**g_10045334;
static DWORD	g_n10045330;
unsigned char	g_ModelAlpha;									// 0x1004532c
DVector			g_ModelLightAdd(0.0f, 0.0f, 0.0f);				// 0x10045320
DVector			g_ModelAmbient;									// 0x10045314
static DMatrix		*g_pNodeMats;									// 0x10045308
static DWORD			g_nNodeMats;									// 0x10045304
static DWORD			g_nNodeXForms;									// 0x10045300

extern "C"
{
	ModelAnimTracker	*g_100453d4;
	Model				*g_100453dc;
	ModelInstance		*g_100453d8;
	long				g_100453d0;
	long				g_100453c0;
	long				g_100453bc;
	void				*g_10045364;
	void				*g_1004535c;
	void				*g_10045358;
	TLVertex			*g_10045354;
	TLVertex			**g_10045334;
}


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_AllocModelBuffers   [0x10009f30]
//
//	PURPOSE:	Makes the work buffers big enough for the current model.
// ----------------------------------------------------------------------- //

// NEAR: retail loads g_100453dc before it stores g_pNodeMats in the second allocation (22 lines).
int d3d_AllocModelBuffers()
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
	pDesc = g_10045a28;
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

// NEAR: /Qip inlines the DPlane constructor (retail calls 0x1000a810); the clamp compares use memory constants.
void d3d_ApplyCloudShadow()
{
	DPlane plane;
	DVector vEnd, vHit;
	ModelInstance *pInstance;
	Node *pNode;
	float u, v, fScale;
	long x, y;

	if (g_CV_CloudMapLight && g_10045c74 && g_10045a24)
	{
		pInstance = g_100453d8;
		vEnd.x = pInstance->m_Pos.x;
		vEnd.y = pInstance->m_Pos.y;
		vEnd.z = pInstance->m_Pos.z;
		vEnd.y -= 200.0f;

		pNode = i_IntersectLine(g_10045a24->m_pRootNode, &pInstance->m_Pos, &vEnd, &vHit, &plane, NULL);
		if (pNode && pNode->m_pPoly && pNode->m_pPoly->m_pSurface &&
			(pNode->m_pPoly->m_pSurface->m_Flags & 0x8000))
		{
			u = (pInstance->m_Pos.x + g_10045a30->m_OffsetX) / g_10045a30->m_ScaleX;
			v = (g_10045a30->m_OffsetZ + pInstance->m_Pos.z) / g_10045a30->m_ScaleZ;
			fScale = (pInstance->m_Pos.y - vHit.y) * 0.0025f;

			x = (long)u & g_10045c64;
			y = (long)v & g_10045c68;
			fScale += (float)g_10045c74[x + y*g_10045c6c] * (1.0f / 255.0f);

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

// NEAR: register allocation, the clamp code and the colour array address differ (145 lines).
void d3d_LightModel()
{
	ModelInstance *pInstance;
	DVector vDynamic, vMax;
	unsigned char color[4];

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

	g_ModelLightAdd.x += g_10045a28->m_ModelAdd.x;
	g_ModelLightAdd.y += g_10045a28->m_ModelAdd.y;
	g_ModelLightAdd.z += g_10045a28->m_ModelAdd.z;

	if (pInstance->m_Flags & 0x200)
	{
		g_ModelLightAdd.x *= g_100459f4;
		g_ModelLightAdd.y *= g_100459f8;
		g_ModelLightAdd.z *= g_100459fc;
		CLAMP255(g_ModelLightAdd.x);
		CLAMP255(g_ModelLightAdd.y);
		CLAMP255(g_ModelLightAdd.z);

		d3d_CallModelHook();

		g_ModelAmbient.x = (255.0f - g_ModelLightAdd.x) * g_100459f4;
		g_ModelAmbient.y = (255.0f - g_ModelLightAdd.y) * g_100459f8;
		g_ModelAmbient.z = (255.0f - g_ModelLightAdd.z) * g_100459fc;
	}
	else
	{
		d3d_GetDynamicLightColor((LTObject*)pInstance, &vDynamic);
		g_ModelLightAdd.x = (g_ModelLightAdd.x + vDynamic.x) * g_100459f4;
		g_ModelLightAdd.y = (g_ModelLightAdd.y + vDynamic.y) * g_100459f8;
		g_ModelLightAdd.z = (g_ModelLightAdd.z + vDynamic.z) * g_100459fc;
		CLAMP255(g_ModelLightAdd.x);
		CLAMP255(g_ModelLightAdd.y);
		CLAMP255(g_ModelLightAdd.z);

		d3d_CallModelHook();

		vMax.x = 255.0f - g_ModelLightAdd.x;
		vMax.y = 255.0f - g_ModelLightAdd.y;
		vMax.z = 255.0f - g_ModelLightAdd.z;

		if (g_10045a20)
		{
			d3d_GetLightGridColor((LightGridInfo*)&g_10045a20->m_LightGrid, &g_100453d8->m_Pos, (DVector*)color);
			g_ModelAmbient.x = (float)(DWORD)color[2];
			g_ModelAmbient.y = (float)(DWORD)color[1];
			g_ModelAmbient.z = (float)(DWORD)color[0];

			g_ModelAmbient.x = (g_ModelAmbient.x + g_10045a28->m_ModelDirAdd.x) * g_100459f4;
			g_ModelAmbient.y = (g_ModelAmbient.y + g_10045a28->m_ModelDirAdd.y) * g_100459f8;
			g_ModelAmbient.z = (g_ModelAmbient.z + g_10045a28->m_ModelDirAdd.z) * g_100459fc;

			if (g_ModelAmbient.x > vMax.x)
				g_ModelAmbient.x = vMax.x;
			if (g_ModelAmbient.y > vMax.y)
				g_ModelAmbient.y = vMax.y;
			if (g_ModelAmbient.z > vMax.z)
				g_ModelAmbient.z = vMax.z;
		}
		else
		{
			g_ModelAmbient.z = 0.0f;
			g_ModelAmbient.y = 0.0f;
			g_ModelAmbient.x = 0.0f;
		}

		d3d_ApplyCloudShadow();
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	DPlane::DPlane   [0x1000a810]
//
//	PURPOSE:	The empty constructor. It is defined after its first user
//				(d3d_ApplyCloudShadow), thus it is not inlined there.
// ----------------------------------------------------------------------- //

DPlane::DPlane()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TransformVert   [0x1000a820]
//
//	PURPOSE:	The default transform callback: transforms and projects.
// ----------------------------------------------------------------------- //

// NEAR: one byte of pad only (159 against 160 bytes).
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

void d3d_WarbleStart()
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

// NEAR: fxch order at the u add (7 lines).
void __fastcall d3d_EnvMapVert(ModelVert *pSrc, TLVertex *pDest)
{
	ModelNodeXForm *pNode;
	float nx, ny, nz, u, v;

	pNode = &g_pNodeXForms[pSrc->m_iNode];
	nx = (float)pSrc->m_Normal[0];
	ny = (float)pSrc->m_Normal[1];
	nz = (float)pSrc->m_Normal[2];

	u = (pNode->m[0]*nx + pNode->m[1]*ny + pNode->m[2]*nz) * g_100454f0;
	v = (pNode->m[4]*nx + pNode->m[5]*ny + pNode->m[6]*nz) * g_100454ec;
	u += g_100454f8;
	v += g_100454f4;
	pDest->tu = u;
	pDest->tv = v;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_NullPre, d3d_NullPost
//
//	PURPOSE:	Empty callbacks. The linker folds them with the other empty
//				functions (0x10009380).
// ----------------------------------------------------------------------- //

static void d3d_NullPre()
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

// NEAR: loop code and frame layout differ (241 lines). Retail also has a stack entry at 0x1000aa90.
static void d3d_TransformModelVerts(PreFn fnPre, TransformFn fnTransform, PostFn fnPost)
{
	DWORD colors[16];
	unsigned char *pColor;
	ModelVert *pVert, *pStart, *pEnd;
	TLVertex *pTL, *pDest;
	TLVertex **ppVert, **ppLODEnd, **ppList, **ppStop;
	long *pNormal;
	float r, g, b, stepR, stepG, stepB;
	DWORD i, iStart;

	d3d_SetupNodeTransforms(g_100453dc, g_100453d4->m_20, g_100453d4->m_30,
		g_100453d4->m_2c, g_100453d4->m_3c, g_100453d4->m_40);

	iStart = g_100453dc->m_LODStarts[g_100453d0];
	pStart = &g_100453dc->m_Verts[iStart];
	pEnd = &g_100453dc->m_Verts[g_100453dc->m_nLODVerts];

	stepR = g_ModelAmbient.x * 0.0625f;
	stepG = g_ModelAmbient.y * 0.0625f;
	stepB = g_ModelAmbient.z * 0.0625f;
	ppList = g_10045334;
	ppLODEnd = &g_10045334[g_100453dc->m_nLODVerts];
	r = g_ModelLightAdd.x;
	g = g_ModelLightAdd.y;
	b = g_ModelLightAdd.z;

	// Make the color ramp.
	pColor = (unsigned char*)colors;
	for (i=0; i < 16; i++)
	{
		pColor[2] = (unsigned char)RoundFloatToLong(r);
		pColor[1] = (unsigned char)RoundFloatToLong(g);
		pColor[0] = (unsigned char)RoundFloatToLong(b);
		pColor[3] = g_ModelAlpha;
		r += stepR;
		g += stepG;
		b += stepB;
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
		pNormal = &g_NodeNormals[0][pVert->m_iNode*3];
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
			pNormal = &g_NodeNormals[0][pVert->m_iNode*3];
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


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TransformModelVertsDefault   [0x1000ae80]
// ----------------------------------------------------------------------- //

void d3d_TransformModelVertsDefault()
{
	d3d_TransformModelVerts(d3d_NullPre, d3d_TransformVert, d3d_NullPost);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModelInstance   [0x1000aea0]
//
//	PURPOSE:	Draws one model instance.
//
//	STUB: NOT WRITTEN. This body only lights and transforms the model so
//	that the file links. The retail function is 4800 bytes (see
//	/tmp/rA/m_aea0.s).
// ----------------------------------------------------------------------- //

// NEAR: /Qip inlines this function into d3d_DrawModel; retail does not.
static int d3d_ClipModel(ModelInstance *pInstance, DWORD *pClipFlags);

static void d3d_DrawModelInstance(ModelInstance *pInstance)
{
	g_100453d8 = pInstance;
	g_100453dc = pInstance->m_pModel;
	d3d_LightModel();
	if (d3d_AllocModelBuffers())
		d3d_TransformModelVertsDefault();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ClipModel   [0x1000c160]
//
//	PURPOSE:	Tests the model sphere against the view planes. Returns
//				FALSE when it is outside. Clears the bit of each plane
//				that the sphere is fully in front of.
// ----------------------------------------------------------------------- //

static int d3d_ClipModel(ModelInstance *pInstance, DWORD *pClipFlags)
{
	float radius, scale, dist;
	DPlane *pPlane;
	int i;

	radius = MAX(pInstance->m_pFrame1->m_Radius, pInstance->m_pFrame2->m_Radius);
	scale = MAX(pInstance->m_Scale.x, MAX(pInstance->m_Scale.y, pInstance->m_Scale.z));
	g_fModelRadius = radius * scale;

	if (pInstance->m_Flags & 0x40)
		pPlane = g_ViewParams.m_ClipPlanes2;
	else
		pPlane = g_ViewParams.m_ClipPlanes;

	radius = g_fModelRadius;
	*pClipFlags = 0x3f;
	for (i=0; i < 6; i++)
	{
		dist = pPlane->DistTo(pInstance->m_Pos);

		if (dist < -radius)
			return(0);

		if (dist > radius)
			*pClipFlags &= ~(1 << i);

		pPlane++;
	}

	return(1);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModel   [0x1000c260]
// ----------------------------------------------------------------------- //

// NEAR: d3d_ClipModel is inlined here (see d3d_ClipModel).
void d3d_DrawModel(ModelInstance *pInstance)
{
	CBaseCounter cnt;

	if (g_CV_DrawModels)
	{
		if (d3d_ClipModel(pInstance, &g_10045514))
		{
			cnt_StartCounter(&cnt);
			d3d_DrawModelInstance(pInstance);
			*g_10045a28->m_pTicks[1] += cnt_EndCounter(&cnt);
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
	return(i_IntersectLine(g_10045a24->m_pRootNode, pPos, &vEnd, &vHit, pPlane, NULL) != NULL);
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

	g_100453b0.m_pPrev = g_100453b0.m_pNext = &g_100453b0;
	g_100453a4.m_pPrev = g_100453a4.m_pNext = &g_100453a4;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitWarbleTable   [0x1000c610]
// ----------------------------------------------------------------------- //

void d3d_InitWarbleTable()
{
	int i;
	float fSin, fScale, k;

	for (i=0; i < 32; i++)
	{
		fSin = (float)sin((float)i * (1.0f / 32.0f) * 6.2831855f);
		fScale = g_CV_WarbleScale;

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
// ----------------------------------------------------------------------- //

// NEAR: retail inlines d3d_InitWarbleTable and memset here; this build calls them.
void d3d_InitModels()
{
	memset(g_NodeNormals, 0, sizeof(g_NodeNormals));
	d3d_InitWarbleTable();

	g_pNodeMats = NULL;
	g_pNodeXForms2 = NULL;
	g_nNodeXForms = 0;
	g_pNodeXForms = NULL;
	g_n10045350 = 0;
	g_10045354 = NULL;
	g_n10045330 = 0;
	g_10045334 = NULL;
	g_n10045360 = 0;
	g_10045364 = NULL;
	g_10045358 = NULL;
	g_1004535c = NULL;
	g_100453b0.m_pPrev = g_100453b0.m_pNext = &g_100453b0;
	g_fWarbleScale = 0.0f;
	g_fWarbleSpeed = 0.0f;
	g_100453a4.m_pPrev = g_100453a4.m_pNext = &g_100453a4;
}
