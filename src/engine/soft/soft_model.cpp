// soft_model.cpp -- the model light and the model draw.
//
// soft.ren 0x1000e2a0 .. 0x10010ff0: 19 functions, 11600 bytes.
//
// The model light (0x1000ed60 calls GetDynamicLightColor), the transform
// callbacks 0x1000f190 .. 0x1000f300, the vertex transform 0x1000f390
// (register entry 0x1000f39c), the model draw 0x1000f770 (5120 bytes),
// the model queue, and the model module functions: preframe 0x10010cc0,
// term 0x10010db0, init 0x10010eb0. The dynamic initializer 0x10010e90
// (.CRT$XCU 0x10037040) is NOT the last function: 0x10010eb0 comes after
// it, as in d3d.ren drawmodel.cpp.
//
// Evidence: The pool is continuous from 0x1000e300 to 0x10010eb0 (.data1
// 0x10063e00 .. 0x10063ee4). The pool of rast_draw.cpp ends at
// 0x10063dfc, and the first constant of 0x1000e300 is 0x10063e00 (a new
// 16-byte block). The constants of 0x1000e300 end at 0x10063e14 and the
// first constant of 0x1000ebe0 is 0x10063e18 (the same block): one
// object. 0x1000e2a0 and 0x1000eb50 are the COMDAT copies of inline
// functions (the header functions of the matrix). With /Qip, icl puts the
// COMDAT functions first. 0x1000e300 (the light grid) is an "infreq"
// function with the stack calling convention only (0x1000ed60 calls it
// on the stack): see soft_GetDefaultLightColor.
// Register entry 0x1000f39c is called from 0x1000f770. The module table
// (.data 0x100379f4).
//
// The empty function 0x1000f180 is the null callback of the vertex
// transform. The linker keeps it for all the empty functions (ICF): four
// .CRT$XCU entries point to it.
//
// 0x1000ebe0 calls the DPlane constructor of intersect_line.cpp
// (0x10008080): this file does not define it.
//
// Related source: d3d.ren drawmodel.cpp, d3d_matrix.cpp; PH drawmodel.cpp
//
// Functions (retail address, size, name):
//   0x1000e2a0    96  MatVMul_3x3 (COMDAT)
//   0x1000e300  2128  soft_GetDefaultLightColor (the light grid)
//   0x1000eb50    64  MatVMul_InPlace_3x3 (COMDAT)
//   0x1000eb90    80  soft_CallModelHook
//   0x1000ebe0   384  soft_ApplyCloudShadow
//   0x1000ed60  1056  soft_LightModel
//   0x1000f180    16  soft_NullCallback (the null callbacks; ICF copy)
//   0x1000f190   128  soft_TransformVert (callback)
//   0x1000f210    32  soft_WarbleStart (callback)
//   0x1000f230   208  soft_WarbleTransformVert (callback)
//   0x1000f300   144  soft_EnvMapVert (callback)
//   0x1000f390   992  soft_TransformModelVerts (register entry 0x1000f39c)
//   0x1000f770  5120  soft_DrawModelInstance
//   0x10010b70   240  soft_ClipModel
//   0x10010c60    96  soft_DrawModel (the model queue)
//   0x10010cc0   240  soft_ModelPreFrame (module table)
//   0x10010db0   224  soft_TermModels (module table)
//   0x10010e90    32  dynamic initializer
//   0x10010eb0   320  soft_InitModels (module table)
//
// Compiler flags: /O2 /Qip /Qrcd. /Qrcd is necessary: retail converts float
// to int with fistp and no _ftol call (0x1000f210).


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

// The world's light grid (one sample of 4 bytes per cell: b, g, r, a).
struct LightGridSample
{
	unsigned char	m_b;
	unsigned char	m_g;
	unsigned char	m_r;
	unsigned char	m_a;
};

struct LightGridInfo
{
	LightGridSample	*m_pData;		// +0x00
	unsigned long	m_n04;			// +0x04
	int				m_nYStride;		// +0x08
	unsigned long	m_n0c;			// +0x0c
	unsigned long	m_n10;			// +0x10
	int				m_nMaxX;		// +0x14
	int				m_nMaxY;		// +0x18
	int				m_nMaxZ;		// +0x1c
	int				m_nZStride;		// +0x20
	DVector			m_vCellSize;	// +0x24
	DVector			m_vScale;		// +0x30
	DVector			m_vBase;		// +0x3c
};

// The render world (common_draw).
struct RenderWorld
{
	char			m_Pad00[0x2c];
	LightGridInfo	m_LightGrid;	// 0x2c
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

// The transformed vertex (0x20 bytes).
struct RastVert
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
	long			m_A0;					// 0xa0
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

// A model animation (only the radius).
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
	ModelAnim		*m_pFromAnim;			// 0x20
	char			m_Pad24[0x2c-0x24];
	DWORD			m_iFromKey;				// 0x2c
	ModelAnim		*m_pToAnim;				// 0x30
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
	float			m_NearZ;				// 0x088 (0x1003b484)
	char			m_Pad08C[0x9c-0x8c];
	DMatrix			m_mView;				// 0x09c (0x1003b498)
	char			m_Pad0DC[0x11c-0xdc];
	DMatrix			m_mWorldToCamera;		// 0x11c (0x1003b518)
	char			m_Pad15C[0x1dc-0x15c];
	DMatrix			m_mFullTransform;		// 0x1dc (0x1003b5d8)
	char			m_Pad21C[0x2d0-0x21c];
	DPlane			m_ClipPlanes[6];		// 0x2d0 (0x1003b6cc)
	DPlane			m_ClipPlanes2[6];		// 0x330 (0x1003b72c)
	char			m_Pad390[0x3b4-0x390];
	DVector			m_Pos;					// 0x3b4 (0x1003b7b0)
};

typedef void (__fastcall *TransformFn)(ModelVert *pSrc, RastVert *pDest, ModelNodeXForm *pNode);
typedef void (__fastcall *PostFn)(ModelVert *pSrc, RastVert *pDest);
typedef void (__fastcall *PreFn)();



// Defined in other files (to headers at integration)

#include "common_draw.h"

extern DWORD		g_ModelLightTableMaxX;	// 0x1003bb44 (common_stuff) cloud map mask x
extern DWORD		g_ModelLightTableMaxY;	// 0x1003bb48 (common_stuff) cloud map mask y
extern DWORD		g_ModelLightTableWidth;	// 0x1003bb4c (common_stuff) cloud map pitch
extern BYTE			*g_pModelLightTable;	// 0x1003bb54 (common_stuff) cloud map data

extern BYTE			g_FogAtEye;				// 0x1003b3f0 (common_draw) the fog value at the eye

extern long			g_CV_CloudMapLight;		// 0x100370fc (common_stuff)
extern float		g_CV_LodScale;			// 0x10037168 (common_stuff)
extern long			g_CV_DrawModels;		// 0x10037170 (common_stuff)
extern long			g_CV_TintModels;		// 0x10037180 (common_stuff)
extern long			g_CV_LodOffset;			// 0x1003ba1c (common_stuff)
extern long			g_CV_CoolFog;			// 0x1003ba8c (common_stuff)
extern long			g_CV_ModelWarble;		// 0x1003ba90 (common_stuff)
extern float		g_CV_WarbleScale;		// 0x1003baf0 (common_stuff)
extern long			g_CV_DrawGuns;			// 0x1003bb5c (common_stuff)

void*	dalloc(unsigned long size);										// 0x10004b40 (common_stuff)
void	dfree(void *ptr);												// 0x10004bc0 (common_stuff)
void	soft_DoNothing();												// 0x10027c00 (worldtree)
void	soft_SetupNodeTransforms(Model *pModel, ModelAnim *pFromAnim, ModelAnim *pToAnim,
	DWORD iFromFrame, DWORD iToFrame, float fPercent);			// 0x10009410 (modelanim)
void	soft_SetupModelTransforms(Model *pModel, ModelAnim *pFromAnim, ModelAnim *pToAnim,
	DWORD iFromKey, DWORD iToKey, float fPercent, DMatrix *pMat, DMatrix *pNodes);	// 0x10008920 (modelanim)
void	MatMul(DMatrix *pDest, DMatrix *pM1, DMatrix *pM2);		// 0x100013d0 (common_draw)
Node*	i_IntersectLine(Node *pRoot, DVector *pPoint1, DVector *pPoint2,
	DVector *pIPos, DPlane *pIPlane, void (*fn)(Node *pNode));		// 0x10008090 (modelanim)
void	soft_DrawModelTris(DMatrix *pMat);								// 0x10015de0 (drawmodel.cpp)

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


// The extern __inline functions of the SDK (defined at the end of this
// file) and the light grid (defined below).
void MatVMul_3x3(DVector *pDest, DMatrix *pMat, DVector *pSrc);
void soft_GetDefaultLightColor(LightGridInfo *pGrid, DVector *pPos, unsigned char *pColor);
extern __inline void MatVMul_InPlace_3x3(DMatrix *pMat, DVector *pSrc);


// Globals...

// .data (m_LightAdd points to g_ModelLightAdd below)
extern DVector	g_ModelLightAdd;
ModelHookData g_ModelHookData = {NULL, 0, 0, &g_ModelLightAdd};	// 0x10037970

// .bss: icl puts the static variables first, then the global variables in
// the reverse order of definition. The three static variables and the
// unused global variable give the retail offsets.
float			g_EnvOffsetU;					// 0x1003d118
float			g_EnvOffsetV;					// 0x1003d114
float			g_EnvScaleU;					// 0x1003d110
float			g_EnvScaleV;					// 0x1003d10c
float			g_WarbleTable[32];				// 0x1003d08c
float			g_WarbleDelta[32];				// 0x1003d00c
float			g_fWarbleSpeed;					// 0x1003d008
float			g_fWarbleScale;					// 0x1003d004
long			g_iWarble;						// 0x1003d000
Model			*g_pModel;						// 0x1003cffc
ModelInstance	*g_pInstance;					// 0x1003cff8
ModelAnimTracker *g_pTracker;					// 0x1003cff4
long			g_iModelLOD;					// 0x1003cff0
float			g_fModelDist;					// 0x1003cfec
long			g_bModelEnvMap;					// 0x1003cfe8
float			g_fModelRadius;					// 0x1003cfe4
long			g_bModelLODFlag;				// 0x1003cfe0 (?)
long			g_bModelFullbright;				// 0x1003cfdc
DLink			g_OpaqueModels;					// 0x1003cfd0 (drawmodel.cpp fills it)
DLink			g_TranslucentModels;			// 0x1003cfc4
DVector			g_ModelLightDirs[5];			// 0x1003cf88 .. 0x1003cfc3
void			*g_pModelTriBuf;				// 0x1003cf84
DWORD			g_nModelTriBuf;					// 0x1003cf80
void			*g_pModelBuf2;					// 0x1003cf7c
void			*g_pModelBuf3;					// 0x1003cf78
RastVert		*g_pModelVerts;					// 0x1003cf74
DWORD			g_nModelVerts;					// 0x1003cf70
unsigned char	g_ModelColor[4];				// 0x1003cf6c
ModelNodeXForm	*g_pNodeXForms2;				// 0x1003cf68
ModelNodeXForm	*g_pNodeXForms;					// 0x1003cf64
long			*g_NodeNormals[3];				// 0x1003cf58
RastVert		**g_ppModelVerts;				// 0x1003cf54
DWORD			g_nModelVertPtrs;				// 0x1003cf50
unsigned char	g_ModelAlpha;					// 0x1003cf4c
DVector			g_ModelLightAdd(0.0f, 0.0f, 0.0f);	// 0x1003cf40
DVector			g_ModelAmbient;					// 0x1003cf34
DWORD			g_Unused1003cf30;				// 0x1003cf30 (no reference in the code)
DWORD			g_nNodeXForms;					// 0x1003cf2c
static DWORD	g_nNodeMats;					// 0x1003cf28
static DMatrix	*g_pNodeMats;					// 0x1003cf24
static DMatrix	*g_pNodeXFormsCur;				// 0x1003cf20 (the node transforms for the normals)



// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetDefaultLightColor   [0x1000e300]
//
//	PURPOSE:	Gets the light of the world's light grid at a point: the
//				eight cells around it, blended along y, then x, then z.
//				pColor gets b, g, r (3 bytes).
//
// The name is ours. Retail calls this function on the stack from
// soft_LightModel (0x1000ef70) and from drawsprite.cpp, with no register
// entry. icl 3.0 /Qip gives that only to an "infreq" function: a name
// with one of the words of the inliner (here "default" has "fault").
// As an inline function, or with a name without such a word, icl puts
// it inline in soft_LightModel or gives it a register entry
// (mcpcom -mIPOPT_trace=8).
// ----------------------------------------------------------------------- //

// NEAR: the x87 register order of the blends (2096 against 2128 bytes;
// the frame is 0x1ac against 0x1b4).
void soft_GetDefaultLightColor(LightGridInfo *pGrid, DVector *pPos, unsigned char *pColor)
{
	int iCell[3];
	DVector v;
	DVector vSample[8];
	DVector vLeft, vRight, vNear, vFar;
	DVector vInv;
	DVector vColor;
	LightGridSample *pCell;

	v.x = pPos->x - pGrid->m_vBase.x;
	v.y = pPos->y - pGrid->m_vBase.y;
	v.z = pPos->z - pGrid->m_vBase.z;
	v.x *= pGrid->m_vScale.x;
	v.y *= pGrid->m_vScale.y;
	v.z *= pGrid->m_vScale.z;

	iCell[0] = (int)v.x;
	iCell[1] = (int)v.y;
	iCell[2] = (int)v.z;

	iCell[0] = (iCell[0] < 0) ? 0 : ((iCell[0] > pGrid->m_nMaxX) ? pGrid->m_nMaxX : iCell[0]);
	iCell[1] = (iCell[1] < 0) ? 0 : ((iCell[1] > pGrid->m_nMaxY) ? pGrid->m_nMaxY : iCell[1]);
	iCell[2] = (iCell[2] < 0) ? 0 : ((iCell[2] > pGrid->m_nMaxZ) ? pGrid->m_nMaxZ : iCell[2]);

	v.x -= floor(v.x);
	v.y -= floor(v.y);
	v.z -= floor(v.z);

	vInv.y = 1.0f - v.y;
	vInv.x = 1.0f - v.x;
	vInv.z = 1.0f - v.z;

	pCell = pGrid->m_pData + (pGrid->m_nZStride * iCell[2] + pGrid->m_nYStride * iCell[1] + iCell[0]);

	vSample[0].x = pCell[pGrid->m_nYStride].m_r;
	vSample[0].y = pCell[pGrid->m_nYStride].m_g;
	vSample[0].z = pCell[pGrid->m_nYStride].m_b;
	vSample[1].x = pCell[pGrid->m_nYStride + 1].m_r;
	vSample[1].y = pCell[pGrid->m_nYStride + 1].m_g;
	vSample[1].z = pCell[pGrid->m_nYStride + 1].m_b;
	vSample[2].x = pCell[0].m_r;
	vSample[2].y = pCell[0].m_g;
	vSample[2].z = pCell[0].m_b;
	vSample[3].x = pCell[1].m_r;
	vSample[3].y = pCell[1].m_g;
	vSample[3].z = pCell[1].m_b;

	pCell += pGrid->m_nZStride;

	vSample[4].x = pCell[pGrid->m_nYStride].m_r;
	vSample[4].y = pCell[pGrid->m_nYStride].m_g;
	vSample[4].z = pCell[pGrid->m_nYStride].m_b;
	vSample[5].x = pCell[pGrid->m_nYStride + 1].m_r;
	vSample[5].y = pCell[pGrid->m_nYStride + 1].m_g;
	vSample[5].z = pCell[pGrid->m_nYStride + 1].m_b;
	vSample[6].x = pCell[0].m_r;
	vSample[6].y = pCell[0].m_g;
	vSample[6].z = pCell[0].m_b;
	vSample[7].x = pCell[1].m_r;
	vSample[7].y = pCell[1].m_g;
	vSample[7].z = pCell[1].m_b;

	vLeft.x = v.y * vSample[0].x + vInv.y * vSample[2].x;
	vLeft.y = v.y * vSample[0].y + vInv.y * vSample[2].y;
	vLeft.z = v.y * vSample[0].z + vInv.y * vSample[2].z;

	vRight.x = v.y * vSample[1].x + vInv.y * vSample[3].x;
	vRight.y = v.y * vSample[1].y + vInv.y * vSample[3].y;
	vRight.z = v.y * vSample[1].z + vInv.y * vSample[3].z;

	vNear.x = v.x * vRight.x + vInv.x * vLeft.x;
	vNear.y = v.x * vRight.y + vInv.x * vLeft.y;
	vNear.z = v.x * vRight.z + vInv.x * vLeft.z;

	vLeft.x = v.y * vSample[4].x + vInv.y * vSample[6].x;
	vLeft.y = v.y * vSample[4].y + vInv.y * vSample[6].y;
	vLeft.z = v.y * vSample[4].z + vInv.y * vSample[6].z;

	vRight.x = v.y * vSample[5].x + vInv.y * vSample[7].x;
	vRight.y = v.y * vSample[5].y + vInv.y * vSample[7].y;
	vRight.z = v.y * vSample[5].z + vInv.y * vSample[7].z;

	vFar.x = v.x * vRight.x + vInv.x * vLeft.x;
	vFar.y = v.x * vRight.y + vInv.x * vLeft.y;
	vFar.z = v.x * vRight.z + vInv.x * vLeft.z;

	vColor.x = v.z * vFar.x + vInv.z * vNear.x;
	vColor.y = v.z * vFar.y + vInv.z * vNear.y;
	vColor.z = v.z * vFar.z + vInv.z * vNear.z;

	pColor[2] = (unsigned char)vColor.x;
	pColor[1] = (unsigned char)vColor.y;
	pColor[0] = (unsigned char)vColor.z;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	MatVMul_InPlace_3x3   [0x1000eb50] (COMDAT)
// ----------------------------------------------------------------------- //

extern __inline void MatVMul_InPlace_3x3(DMatrix *pMat, DVector *pSrc)
{
	DVector temp;

	MatVMul_3x3(&temp, pMat, pSrc);
	pSrc->x = temp.x;
	pSrc->y = temp.y;
	pSrc->z = temp.z;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_CallModelHook   [0x1000eb90]
// ----------------------------------------------------------------------- //

void soft_CallModelHook()
{
	ModelInstance *pInstance;
	SceneDesc *pDesc;

	pInstance = g_pInstance;
	pDesc = g_pSceneDesc;
	g_ModelHookData.m_ObjectFlags = pInstance->m_Flags;
	g_ModelHookData.m_hObject = pInstance;
	g_ModelHookData.m_Flags = MHF_USETEXTURE;
	if (pDesc->m_ModelHookFn)
		pDesc->m_ModelHookFn(&g_ModelHookData, pDesc->m_ModelHookUser);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ApplyCloudShadow   [0x1000ebe0]
//
//	PURPOSE:	Darkens the model ambient light with the cloud map when
//				the ground under the model shows the sky.
// ----------------------------------------------------------------------- //

// NEAR: /Qip inlines the DPlane constructor (retail calls 0x10008080 with ecx).
void soft_ApplyCloudShadow()
{
	DPlane plane;
	DVector vEnd, vHit;
	ModelInstance *pInstance;
	Node *pNode;
	float u, v, fScale;
	long x, y;

	if (g_CV_CloudMapLight && g_pModelLightTable && g_pWorldBsp)
	{
		pInstance = g_pInstance;
		vEnd.x = pInstance->m_Pos.x;
		vEnd.y = pInstance->m_Pos.y;
		vEnd.z = pInstance->m_Pos.z;
		vEnd.y -= 200.0f;

		pNode = i_IntersectLine(g_pWorldBsp->m_pRootNode, &pInstance->m_Pos, &vEnd, &vHit, &plane, NULL);
		if (pNode && pNode->m_pPoly && pNode->m_pPoly->m_pSurface &&
			(pNode->m_pPoly->m_pSurface->m_Flags & 0x8000))
		{
			u = (g_pGlobalPan->m_OffsetX + pInstance->m_Pos.x) / g_pGlobalPan->m_ScaleX;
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
//	ROUTINE:	soft_LightModel   [0x1000ed60]
//
//	PURPOSE:	Finds the light add and the ambient light of the model.
// ----------------------------------------------------------------------- //

// The light grid color (b, g, r).
struct ModelColor
{
	unsigned char	b, g, r, a;
};

#define CLAMP255(v) \
	(v) = ((v) < 0.0f) ? 0.0f : (((v) > 255.0f) ? 255.0f : (v));

// NEAR: the stack slots of vDynamic and vMax are exchanged (retail:
// vDynamic at esp+0xc, vMax at esp+0x18). The order of the declarations
// has no effect. Tried: vMax in the inner block, vMax as three floats.
// The color as a structure (not a byte array) stops icl from keeping its
// address in ebp.
void soft_LightModel()
{
	ModelInstance *pInstance;
	DVector vMax, vDynamic;
	ModelColor color;

	pInstance = g_pInstance;
	g_ModelAlpha = pInstance->m_ColorA;

	if (g_bModelFullbright)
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

		soft_CallModelHook();

		g_ModelAmbient.x = (255.0f - g_ModelLightAdd.x) * g_vLightScale.x;
		g_ModelAmbient.y = (255.0f - g_ModelLightAdd.y) * g_vLightScale.y;
		g_ModelAmbient.z = (255.0f - g_ModelLightAdd.z) * g_vLightScale.z;
	}
	else
	{
		soft_GetDynamicLightColor((LTObject*)pInstance, &vDynamic);
		g_ModelLightAdd.x = (g_ModelLightAdd.x + vDynamic.x) * g_vLightScale.x;
		g_ModelLightAdd.y = (g_ModelLightAdd.y + vDynamic.y) * g_vLightScale.y;
		g_ModelLightAdd.z = (g_ModelLightAdd.z + vDynamic.z) * g_vLightScale.z;
		CLAMP255(g_ModelLightAdd.x);
		CLAMP255(g_ModelLightAdd.y);
		CLAMP255(g_ModelLightAdd.z);

		soft_CallModelHook();

		vMax.x = 255.0f - g_ModelLightAdd.x;
		vMax.y = 255.0f - g_ModelLightAdd.y;
		vMax.z = 255.0f - g_ModelLightAdd.z;

		if (g_pRenderWorld)
		{
			soft_GetDefaultLightColor(&g_pRenderWorld->m_LightGrid, &g_pInstance->m_Pos, (unsigned char*)&color);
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

		soft_ApplyCloudShadow();
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_NullPre, soft_NullPost   [0x1000f180]
//
//	PURPOSE:	Empty callbacks. The linker folds them with the other empty
//				functions.
// ----------------------------------------------------------------------- //

static void __fastcall soft_NullPre()
{
}

static void __fastcall soft_NullPost(ModelVert *pSrc, RastVert *pDest)
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TransformVert   [0x1000f190]
//
//	PURPOSE:	The default transform callback: transforms and projects.
// ----------------------------------------------------------------------- //

void __fastcall soft_TransformVert(ModelVert *pSrc, RastVert *pDest, ModelNodeXForm *pNode)
{
	float w;

	w = 1.0f / (pNode->m[12]*pSrc->m_Vec.x + pNode->m[13]*pSrc->m_Vec.y + pNode->m[14]*pSrc->m_Vec.z + pNode->m[15]);
	pDest->sx = (pNode->m[0]*pSrc->m_Vec.x + pNode->m[1]*pSrc->m_Vec.y + pNode->m[2]*pSrc->m_Vec.z + pNode->m[3]) * w;
	pDest->sy = (pNode->m[4]*pSrc->m_Vec.x + pNode->m[5]*pSrc->m_Vec.y + pNode->m[6]*pSrc->m_Vec.z + pNode->m[7]) * w;
	pDest->sz = (pNode->m[8]*pSrc->m_Vec.x + pNode->m[9]*pSrc->m_Vec.y + pNode->m[10]*pSrc->m_Vec.z + pNode->m[11]) * w;
	pDest->rhw = w;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_WarbleStart   [0x1000f210]
// ----------------------------------------------------------------------- //

void __fastcall soft_WarbleStart()
{
	g_iWarble = (long)g_fWarbleSpeed;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_WarbleTransformVert   [0x1000f230]
// ----------------------------------------------------------------------- //

void __fastcall soft_WarbleTransformVert(ModelVert *pSrc, RastVert *pDest, ModelNodeXForm *pNode)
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
//	ROUTINE:	soft_EnvMapVert   [0x1000f300]
// ----------------------------------------------------------------------- //

// NEAR: only the position of "add esp, 0x20" (retail puts it 4 bytes
// earlier, before the fmul of m[5]). The size is the same.
void __fastcall soft_EnvMapVert(ModelVert *pSrc, RastVert *pDest)
{
	ModelNodeXForm *pNode;
	float nx, ny, nz, tu, tv;

	pNode = &g_pNodeXForms[pSrc->m_iNode];
	nx = (float)pSrc->m_Normal[0];
	ny = (float)pSrc->m_Normal[1];
	nz = (float)pSrc->m_Normal[2];

	tu = (pNode->m[0]*nx + pNode->m[1]*ny + pNode->m[2]*nz) * g_EnvScaleU + g_EnvOffsetU;
	tv = g_EnvOffsetV + (pNode->m[4]*nx + pNode->m[5]*ny + pNode->m[6]*nz) * g_EnvScaleV;
	pDest->tu = tu;
	pDest->tv = tv;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TransformModelVerts   [0x1000f390]
//
//	PURPOSE:	Transforms and lights the vertices of the current LOD.
//				fnPre is called once, fnTransform and fnPost for each
//				vertex.
// ----------------------------------------------------------------------- //

// The light of a node (three longs, x 1024).
struct NodeNormal
{
	long	n[3];
};

// NEAR: two stack slots: retail puts the rounded r at ebp-0x34 and b at
// ebp-0x3c, ours puts them the other way. The code is otherwise identical
// (the register entry 0x1000f39c; the stack entry 0x1000f390 is the same).
// The node transform address is an integer sum and the texture coordinates
// are copied as DWORDs: these forms give the retail instruction order.
void soft_TransformModelVerts(PreFn fnPre, TransformFn fnTransform, PostFn fnPost)
{
	DWORD colors[32];
	unsigned char *pColor;
	ModelVert *pVert, *pStart, *pEnd;
	RastVert *pTL, *pDest;
	RastVert **ppVert, **ppLODEnd, **ppList, **ppStop;
	long *pNormal;
	DVector vStep, vColor;
	DWORD i, iStart, u, v;

	soft_SetupNodeTransforms(g_pModel, g_pTracker->m_pFromAnim, g_pTracker->m_pToAnim,
		g_pTracker->m_iFromKey, g_pTracker->m_iToKey, g_pTracker->m_fPercent);

	iStart = g_pModel->m_LODStarts[g_iModelLOD];
	pEnd = &g_pModel->m_Verts[g_pModel->m_nLODVerts];
	pStart = &g_pModel->m_Verts[iStart];
	ppList = g_ppModelVerts;
	ppLODEnd = &g_ppModelVerts[g_pModel->m_nLODVerts];

	vColor = g_ModelLightAdd;
	vStep.x = g_ModelAmbient.x * 0.0625f;
	vStep.y = g_ModelAmbient.y * 0.0625f;
	vStep.z = g_ModelAmbient.z * 0.0625f;

	// Make the color ramp.
	pColor = (unsigned char*)colors;
	for (i=16; i; i--)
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
	ppVert = &g_ppModelVerts[iStart];
	pTL = g_pModelVerts;
	for (pVert=pStart; pVert < pEnd; pVert++)
	{
		*ppVert++ = pTL;
		fnTransform(pVert, pTL, (ModelNodeXForm*)((pVert->m_iNode << 6) + (DWORD)g_pModel->m_Nodes));
		pNormal = ((NodeNormal*)g_NodeNormals[0])[pVert->m_iNode].n;
		pTL->color = colors[(pVert->m_Normal[0]*pNormal[0] + pVert->m_Normal[1]*pNormal[1] +
			pVert->m_Normal[2]*pNormal[2] + 0x20000) >> 14];
		u = *(DWORD*)&pVert->m_tu;
		v = *(DWORD*)&pVert->m_tv;
		*(DWORD*)&pTL->tu = u;
		*(DWORD*)&pTL->tv = v;
		fnPost(pVert, pTL);
		pTL++;
	}

	// The extra vertices start as their own vertices.
	pTL = &g_pModelVerts[g_pModel->m_nLODVerts - iStart];
	ppStop = &ppLODEnd[g_iModelLOD];
	for (ppVert=ppLODEnd; ppVert < ppStop; ppVert++)
	{
		*ppVert = pTL;
		pTL++;
	}

	// Go back over them: transform the ones that are used, and give
	// each one to its two parents.
	pDest = &g_pModelVerts[g_pModel->m_nLODVerts + g_iModelLOD - 1 - iStart];
	pTL = pDest;
	ppVert = ppLODEnd + g_iModelLOD - 1;
	for (pVert=pEnd + g_iModelLOD - 1; pVert >= pEnd; pVert--)
	{
		if (*ppVert == pTL)
		{
			fnTransform(pVert, pDest, (ModelNodeXForm*)((pVert->m_iNode << 6) + (DWORD)g_pModel->m_Nodes));
			pNormal = ((NodeNormal*)g_NodeNormals[0])[pVert->m_iNode].n;
			pTL->color = colors[(pVert->m_Normal[0]*pNormal[0] + pVert->m_Normal[1]*pNormal[1] +
				pVert->m_Normal[2]*pNormal[2] + 0x20000) >> 14];
			u = *(DWORD*)&pVert->m_tu;
		v = *(DWORD*)&pVert->m_tv;
		*(DWORD*)&pTL->tu = u;
		*(DWORD*)&pTL->tv = v;
			fnPost(pVert, pTL);
		}

		ppList[pVert->m_Index1] = *ppVert;
		ppList[pVert->m_Index2] = *ppVert;
		ppVert--;
		pTL--;
		pDest--;
	}
}


// The SDK's inline helpers (matrix_ops.h, the engine's quat_ConvertToMatrix
// and the transform setup). icl inlines them in soft_DrawModelInstance.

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

// Fills nCount DWORDs at pDest with val (the same as d3d_FillDWords).
__inline void soft_FillDWords(void *pDest, DWORD val, DWORD nCount)
{
	__asm
	{
		mov		ecx, nCount
		mov		edi, pDest
		mov		eax, val
		repnz stosd
	}
}

__inline void MatVMul_InPlace_3x3_Inline(DMatrix *pMat, DVector *pSrc)
{
	DVector temp;

	MatVMul_3x3_Inline(&temp, pMat, pSrc);
	pSrc->x = temp.x;
	pSrc->y = temp.y;
	pSrc->z = temp.z;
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

__inline void soft_SetupTransform_Inline(DVector *pPos, float *pRot, DVector *pScale, DMatrix *pMat)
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


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_AllocModelBuffers   (inline in soft_DrawModelInstance)
//
//	PURPOSE:	Makes the work buffers big enough for the current model.
// ----------------------------------------------------------------------- //

static int soft_AllocModelBuffers()
{
	DWORD i, nNodes;

	if (g_pModel->m_nTris > g_nModelTriBuf)
	{
		dfree(g_pModelTriBuf);
		g_pModelTriBuf = dalloc(g_pModel->m_nTris * 4);
		if (!g_pModelTriBuf)
		{
			g_nModelTriBuf = 0;
			return(0);
		}
		g_nModelTriBuf = g_pModel->m_nTris;
	}

	if (g_pModel->m_nVerts > g_nModelVerts)
	{
		dfree(g_pModelVerts);
		g_pModelVerts = (RastVert*)dalloc(g_pModel->m_nVerts * sizeof(RastVert));
		if (!g_pModelVerts)
		{
			g_nModelVerts = 0;
			return(0);
		}
		g_nModelVerts = g_pModel->m_nVerts;
	}

	if (g_pModel->m_nVerts > g_nModelVertPtrs)
	{
		dfree(g_ppModelVerts);
		g_ppModelVerts = (RastVert**)dalloc(g_pModel->m_nVerts * sizeof(RastVert*));
		if (!g_ppModelVerts)
		{
			g_nModelVertPtrs = 0;
			return(0);
		}
		g_nModelVertPtrs = g_pModel->m_nVerts;
	}

	nNodes = g_pModel->m_nNodes;
	if (nNodes > g_nNodeXForms)
	{
		dfree(g_pNodeXForms);
		g_pNodeXForms = (ModelNodeXForm*)dalloc(g_pModel->m_nNodes * sizeof(ModelNodeXForm));
		if (!g_pNodeXForms)
		{
			g_nNodeXForms = 0;
			return(0);
		}
		nNodes = g_pModel->m_nNodes;
		g_nNodeXForms = nNodes;
	}

	if (nNodes > g_nNodeMats)
	{
		dfree(g_pNodeXForms2);
		dfree(g_pNodeMats);
		g_pNodeMats = (DMatrix*)dalloc(g_pModel->m_nNodes * sizeof(DMatrix));
		g_pNodeXForms2 = (ModelNodeXForm*)dalloc(g_pModel->m_nNodes * sizeof(ModelNodeXForm));
		if (!g_pNodeMats || !g_pNodeXForms2)
		{
			g_nNodeMats = 0;
			return(0);
		}

		g_nNodeMats = g_pModel->m_nNodes;
		for (i=0; i < 3; i++)
		{
			dfree(g_NodeNormals[i]);
			g_NodeNormals[i] = (long*)dalloc(g_pModel->m_nNodes * 12);
			if (!g_NodeNormals[i])
				return(0);
		}
	}

	return(1);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawModelInstance   [0x1000f770]
//
//	PURPOSE:	Draws one model instance: selects the LOD, lights the
//				model, makes the node transforms and the node light
//				normals, transforms the vertices and draws the triangles.
// ----------------------------------------------------------------------- //

// NEAR: the frame size, the branches and the calls are the same. icl gives
// different stack slots to the matrices, vLight, vNormal and the RoundFloatToLong
// temporaries (5008 against 5120 bytes, because more of our offsets fit in
// one byte). The x87 order of the vLight transform is also different.
static void soft_DrawModelInstance(ModelInstance *pInstance)
{
	DMatrix mTransform, mView, mNodes;
	DMatrix *pMat;
	DVector vDist, vLight, vNormal;
	ModelAnim *pFromAnim, *pToAnim;
	DMatrix *pXForm;
	long *pNormal;
	unsigned char *pPiece;
	float fMinDist, fMaxDist, fLODStep, fMag, fInv;
	unsigned char alpha, fogAlpha;
	DWORD i;

	g_pTracker = &pInstance->m_Tracker;
	g_pModel = pInstance->m_Tracker.m_pModel;
	g_pInstance = pInstance;
	g_bModelEnvMap = 0;

	if (!g_CV_DrawGuns && (pInstance->m_Flags & 0x40))
		return;

	pFromAnim = g_pTracker->m_pFromAnim;
	pToAnim = g_pTracker->m_pToAnim;

	// Select the LOD from the distance to the eye.
	vDist.x = g_pInstance->m_Pos.x - g_ViewParams.m_Pos.x;
	vDist.y = g_pInstance->m_Pos.y - g_ViewParams.m_Pos.y;
	vDist.z = g_pInstance->m_Pos.z - g_ViewParams.m_Pos.z;
	g_fModelDist = VEC_MAG(vDist);

	fMinDist = g_pModel->m_LODDist[0] * g_CV_LodScale;
	fMaxDist = g_CV_LodScale * g_pModel->m_LODDist[2];
	fLODStep = g_CV_LodScale * g_pModel->m_LODDist[1];

	if (g_CV_TintModels && (pInstance->m_Flags & 4) && pInstance->m_ColorA == 0xff)
		g_bModelFullbright = 1;
	else
		g_bModelFullbright = 0;

	if (g_fModelDist < fMinDist)
	{
		g_iModelLOD = 0;
	}
	else
	{
		if (g_fModelDist > fMaxDist)
			return;

		g_iModelLOD = (long)((g_fModelDist - fMinDist) / fLODStep);
	}

	g_iModelLOD += g_CV_LodOffset;
	if (g_iModelLOD >= g_pModel->m_nLODs)
		g_iModelLOD = g_pModel->m_nLODs - 1;
	if (g_iModelLOD < 0)
		g_iModelLOD = 0;

	if (g_fModelDist >= g_pModel->m_D8)
		g_bModelLODFlag = 1;
	else
		g_bModelLODFlag = 0;

	soft_LightModel();

	if (g_iModelLOD * 2 >= g_pModel->m_A0)
		return;

	if (!soft_AllocModelBuffers())
		return;

	if (g_ModelHookData.m_ObjectFlags & 0x40)
	{
		g_ClipFlags |= 1;
		g_ViewParams.m_NearZ = 0.01f;
	}

	// The model transform. The z column is negated.
	pMat = &mTransform;
	soft_SetupTransform_Inline(&g_pInstance->m_Pos, g_pInstance->m_Rot, &g_pInstance->m_Scale, pMat);
	mTransform.m[0][2] = -mTransform.m[0][2];
	mTransform.m[1][2] = -mTransform.m[1][2];
	mTransform.m[2][2] = -mTransform.m[2][2];
	mTransform.m[3][2] = -mTransform.m[3][2];

	if (g_bModelEnvMap)
	{
		soft_SetupModelTransforms(g_pModel, pFromAnim, pToAnim, g_pTracker->m_iFromKey,
			g_pTracker->m_iToKey, g_pTracker->m_fPercent, pMat, (DMatrix*)g_pNodeXForms);
	}

	if (g_CV_CoolFog)
	{
		soft_GetFogColor(&g_pInstance->m_Pos, g_ModelColor);
		alpha = g_ModelColor[3];
		fogAlpha = g_FogAtEye;
		if (alpha > fogAlpha)
			g_ModelColor[3] = alpha - fogAlpha;
		else
			g_ModelColor[3] = 0;
	}

	if (g_ClipFlags & 0x3f)
	{
		g_pNodeXFormsCur = (DMatrix*)g_pModel->m_Nodes;
		MatMul_Inline(&mNodes, &g_ViewParams.m_mWorldToCamera, pMat);
	}
	else
	{
		MatMul(&mView, &g_ViewParams.m_mView, pMat);
		soft_SetupModelTransforms(g_pModel, pFromAnim, pToAnim, g_pTracker->m_iFromKey,
			g_pTracker->m_iToKey, g_pTracker->m_fPercent, &mView, g_pNodeMats);
		g_pNodeXFormsCur = g_pNodeMats;
		MatMul_Inline(&mNodes, &g_ViewParams.m_mFullTransform, pMat);
	}

	soft_SetupModelTransforms(g_pModel, pFromAnim, pToAnim, g_pTracker->m_iFromKey,
		g_pTracker->m_iToKey, g_pTracker->m_fPercent, &mNodes, (DMatrix*)g_pModel->m_Nodes);

	// The light direction in the space of each node (x 1024).
	vLight.x = -g_ModelLightDirs[3].x;
	vLight.y = -g_ModelLightDirs[3].y;
	vLight.z = -g_ModelLightDirs[3].z;
	MatVMul_InPlace_3x3_Inline(&g_ViewParams.m_mView, &vLight);

	pXForm = g_pNodeXFormsCur;
	pNormal = g_NodeNormals[0];
	for (i=g_pModel->m_nNodes; i; i--)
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

	// Show all the pieces, then hide the pieces of the instance.
	soft_FillDWords(g_pModelTriBuf, 0x01010101, g_pModel->m_nTris);
	if (g_pInstance->m_pHiddenPieces)
	{
		pPiece = g_pInstance->m_pHiddenPieces;
		while (*pPiece != 0xff)
		{
			((unsigned char*)g_pModelTriBuf)[*pPiece] = 0;
			pPiece++;
		}
	}

	if (g_CV_ModelWarble)
	{
		if (g_bModelEnvMap)
			soft_TransformModelVerts(soft_WarbleStart, soft_WarbleTransformVert, soft_EnvMapVert);
		else
			soft_TransformModelVerts(soft_WarbleStart, soft_WarbleTransformVert, soft_NullPost);
	}
	else
	{
		if (g_bModelEnvMap)
			soft_TransformModelVerts(soft_NullPre, soft_TransformVert, soft_EnvMapVert);
		else
			soft_TransformModelVerts(soft_NullPre, soft_TransformVert, soft_NullPost);
	}

	soft_DrawModelTris(pMat);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ClipModel   [0x10010b70]
//
//	PURPOSE:	Tests the model sphere against the view planes. Returns
//				FALSE when it is outside. Clears the bit of each plane
//				that the sphere is fully in front of.
// ----------------------------------------------------------------------- //

// The plane loop is in a separate static function (icl puts it in line
// here). The icl inliner looks for loops only in the original body of a
// function (mcpcom -mIPOPT_trace=8: "has loops"). With the loop in a
// helper, soft_ClipModel "has no loops", and with more than 15 statements
// and expressions icl does not put it in line in soft_DrawModel. Thus
// soft_ClipModel is a function of its own with the register entry (eax,
// edx), as in retail.
//
// NEAR: 240 bytes as retail. icl moves the -radius out of the loop; retail
// calculates it again for each plane (fld st(1); fsubr 0.0). Tried: the
// tests in other orders (the "else if" order keeps it in the loop, but the
// tests change order), a double radius, the radius from g_fModelRadius in
// the helper, a goto exit.
static int soft_ClipToPlanes(DPlane *pPlane, DVector *pPos, float radius, DWORD *pClipFlags)
{
	float dist;
	int i;

	*pClipFlags = 0x3f;
	for (i=0; i < 6; i++)
	{
		dist = pPlane->DistTo(*pPos);

		if (dist < -radius)
			return(0);

		if (dist > radius)
			*pClipFlags &= ~(1 << i);

		pPlane++;
	}

	return(1);
}

static int soft_ClipModel(ModelInstance *pInstance, DWORD *pClipFlags)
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

	return(soft_ClipToPlanes(pPlane, &pInstance->m_Pos, g_fModelRadius, pClipFlags));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawModel   [0x10010c60]
// ----------------------------------------------------------------------- //

// NEAR: only the frame differs: icl gives 0x14 bytes and the counter at
// esp+0xc; retail has 0x0c bytes and the counter at esp+8. Tried: one
// condition, early returns, a local for the ticks.
void soft_DrawModel(ModelInstance *pInstance)
{
	CBaseCounter cnt;

	if (g_CV_DrawModels)
	{
		if (soft_ClipModel(pInstance, &g_ClipFlags))
		{
			cnt_StartCounter(&cnt);
			soft_DrawModelInstance(pInstance);
			*g_pSceneDesc->m_pTicks[1] += cnt_EndCounter(&cnt);
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ModelPreFrame   [0x10010cc0]
// ----------------------------------------------------------------------- //

void soft_ModelPreFrame()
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
//	ROUTINE:	soft_InitWarbleTable   (inline in soft_InitModels)
// ----------------------------------------------------------------------- //

static inline void soft_InitWarbleTable()
{
	int i;
	float fSin, k;

	for (i=0; i < 32; i++)
	{
		fSin = (float)sin((float)i * (1.0f / 32.0f) * 6.2831855f);

		// RETAIL BUG: the clamped scale sets the wave size, but the
		// unclamped scale is added as the base.
		k = (1.0f - (g_CV_WarbleScale < 0.0f ? 0.0f : (g_CV_WarbleScale > 1.0f ? 1.0f : g_CV_WarbleScale))) * 0.5f;
		g_WarbleTable[i] = fSin * k + (k + g_CV_WarbleScale);
	}

	for (i=0; i < 32; i++)
		g_WarbleDelta[i] = g_WarbleTable[(i+1) & 31] - g_WarbleTable[i];
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TermModels   [0x10010db0]
// ----------------------------------------------------------------------- //

void soft_TermModels()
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

	dfree(g_pModelBuf2);
	g_pModelBuf2 = NULL;
	dfree(g_pModelTriBuf);
	g_pModelTriBuf = NULL;
	dfree(g_ppModelVerts);
	g_ppModelVerts = NULL;
	dfree(g_pModelVerts);
	g_pModelVerts = NULL;
	dfree(g_pNodeXForms);
	g_pNodeXForms = NULL;
	g_nNodeXForms = 0;
	dfree(g_pNodeXForms2);
	g_pNodeXForms2 = NULL;
	dfree(g_pNodeMats);
	g_pNodeMats = NULL;

	soft_DoNothing();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_InitModels   [0x10010eb0]
// ----------------------------------------------------------------------- //

// NEAR: icl keeps g_CV_WarbleScale in a stack double for the loop; retail
// reads it from memory in each pass (14 small blocks, the size is the same).
void soft_InitModels()
{
	memset(g_NodeNormals, 0, sizeof(g_NodeNormals));
	soft_InitWarbleTable();

	g_pNodeMats = NULL;
	g_pNodeXForms2 = NULL;
	g_nNodeXForms = 0;
	g_pNodeXForms = NULL;
	g_nModelVerts = 0;
	g_pModelVerts = NULL;
	g_nModelVertPtrs = 0;
	g_ppModelVerts = NULL;
	g_nModelTriBuf = 0;
	g_pModelTriBuf = NULL;
	g_pModelBuf3 = NULL;
	g_pModelBuf2 = NULL;
	g_OpaqueModels.m_pPrev = g_OpaqueModels.m_pNext = &g_OpaqueModels;
	g_fWarbleScale = 0.0f;
	g_fWarbleSpeed = 0.0f;
	g_TranslucentModels.m_pPrev = g_TranslucentModels.m_pNext = &g_TranslucentModels;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	MatVMul_3x3   [0x1000e2a0] (COMDAT)
//
//	PURPOSE:	Matrix multiply with the upper left 3x3.
//
// The SDK's matrix_ops.h has these functions as extern __inline. icl
// keeps an out-of-line copy (COMDAT) of each one in this object, and
// the linker keeps this copy.
// ----------------------------------------------------------------------- //

extern __inline void MatVMul_3x3(DVector *pDest, DMatrix *pMat, DVector *pSrc)
{
	pDest->x = pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z;
	pDest->y = pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z;
	pDest->z = pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z;
}
