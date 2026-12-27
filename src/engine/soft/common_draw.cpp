// common_draw.cpp -- the common frame code.
//
// soft.ren 0x10001000 .. 0x10003ee0: 14 functions, 12000 bytes.
//
// The common frame code (the same layer as d3d.ren common_draw.cpp): the
// dynamic light colour at a point, the fog value, the matrix multiply,
// the perspective and projection setup, the world struct banks, the
// frame init 0x10001a40 (calls ReadConsoleVariables), the view setup
// 0x10002340 and the frustum setup 0x10003dc0.
//
// Evidence: Register entry 0x100018d4 is called from 0x10002340. The
// function sizes and the order are those of d3d.ren common_draw.cpp
// (0x1000c8f0 .. 0x1000f6c0). The .bss of this file is 0x1003b3f0 ..
// 0x1003b96f: the same layout as d3d.ren (0x10045510 .. 0x10045a8f, minus
// 0xa120). The pool .data1 0x10063000 .. 0x100630cf.
//
// Related source: d3d.ren common_draw.cpp; PH common_draw.cpp
//
// Functions (retail address, size, name):
//   0x10001000   288  soft_GetDynamicLightColor
//   0x10001120   688  soft_GetFogColor
//   0x100013d0   544  MatMul (in d3d.ren it is in d3d_matrix.cpp)
//   0x100015f0   160  soft_SetupPerspectiveMatrix (static, register arguments)
//   0x10001690   208  soft_SetupSkyStuff
//   0x10001760   368  soft_NodeFilter (?)
//   0x100018d0    80  soft_SetupProjectionTerms (register entry 0x100018d4)
//   0x10001920   112  soft_FreeWorldBankList (?)
//   0x10001990    48  soft_TermWorldBanks (?)
//   0x100019c0   112  soft_InitWorldBanks (?)
//   0x10001a30    16  soft_ClearWorldBankList (?)
//   0x10001a40  2304  soft_InitFrame
//   0x10002340  6784  soft_InitViewParams (no optimization: #pragma optimize)
//   0x10003dc0   288  soft_InitFrustum
//
// Compiler flags: /Qip /Qrcd. /Qip gives the register entries
// (soft_SetupPerspectiveMatrix, 0x100018d4) and the in-line fsqrt; /Qrcd
// gives the float to int conversions without fldcw.
//
// The dynamic initializer of the DVector globals is empty. The linker
// folds it into 0x1000f180 (the first .CRT$XCU entry 0x10037010).


// Includes...

#include <windows.h>
#include <math.h>
#include <string.h>


// The types, as this file uses them (to headers at integration).

typedef struct
{
	float m[4][4];
} DMatrix;

// The SDK's DVector (_CVector<float> of dvector.h), as this file uses it.
template<class T> class _CVector
{
public:
			_CVector() {}
			_CVector(float mx, float my, float mz) {x=mx; y=my; z=mz;}

	void	Init(float px=0.0f, float py=0.0f, float pz=0.0f) {x = px; y = py; z = pz;}
	float	Dot(_CVector v) const {return (x * v.x) + (y * v.y) + (z * v.z);}

	_CVector	operator + (_CVector v) const {return _CVector(x + v.x, y + v.y, z + v.z);}
	_CVector	operator - (_CVector v) const {return _CVector(x - v.x, y - v.y, z - v.z);}
	_CVector	operator * (_CVector v) const {return _CVector(x * v.x, y * v.y, z * v.z);}
	_CVector	operator / (_CVector v) const {return _CVector(x / v.x, y / v.y, z / v.z);}
	_CVector	operator * (float v) const {return _CVector(x * v, y * v, z * v);}
	void	operator += (_CVector v) {x += v.x; y += v.y; z += v.z;}

	float x, y, z;
};

#define DVector _CVector<float>

// StdLith struct_bank.h.
typedef struct StructLink_t
{
	struct StructLink_t *m_pSLNext;
} StructLink;

typedef struct StructBank_t
{
	unsigned long	m_StructSize;
	unsigned long	m_AlignedStructSize;
	unsigned long	m_CacheSize;
	unsigned long	m_nPages;
	unsigned long	m_nTotalObjects;
	void			*m_PageHead;
	StructLink		*m_FreeListHead;
} StructBank;

int		sb_Init2(StructBank *pBank, unsigned long structSize, unsigned long cacheSize,
			unsigned long nPreallocations);										// 0x10033930 (StdLith)
void	sb_Term(StructBank *pBank);												// 0x100285c0 (StdLith)

inline void sb_Free(StructBank *pBank, void *pObj)
{
	StructLink *pLink = (StructLink*)pObj;

	pLink->m_pSLNext = pBank->m_FreeListHead;
	pBank->m_FreeListHead = pLink;
}


// An object of the engine (de_objects.h), as this file uses it.
struct LTObject
{
	BYTE		m_Pad00[0x28];
	DWORD		m_Flags2;			// +0x28 (?)
	BYTE		m_Pad2C[0x30 - 0x2c];
	BYTE		m_ColorR;			// +0x30
	BYTE		m_ColorG;			// +0x31
	BYTE		m_ColorB;			// +0x32
	BYTE		m_ColorA;			// +0x33
	BYTE		m_Pad34[0x38 - 0x34];
	DVector		m_Pos;				// +0x38
	BYTE		m_Pad44[0x128 - 0x44];
	float		m_LightRadius;		// +0x128 (DynamicLight)
};




// A plane (basetypes_de.h DPlane).
typedef struct DPlane_t
{
	DVector		m_Normal;
	float		m_Dist;
} DPlane;


// The view box: the centre of projection and the view window around it.
struct ViewBox
{
	DVector		m_COP;				// +0x00 (the centre of projection)
	float		m_WindowSize[2];	// +0x0c (the half width and height)
	float		m_NearZ;			// +0x14
	float		m_FarZ;				// +0x18
};


// The clip planes, in their order in the view.
#define CPLANE_NEAR_INDEX		0
#define CPLANE_FAR_INDEX		1
#define CPLANE_LEFT_INDEX		2
#define CPLANE_TOP_INDEX		3
#define CPLANE_RIGHT_INDEX		4
#define CPLANE_BOTTOM_INDEX		5
#define NUM_CLIPPLANES			6

#define MAX_FARZ				50000.0f


// The view state shared by the draw modules (0x3cc bytes; g_ViewParams).
struct ViewParams
{
	ViewBox		m_ViewBox;					// +0x000
	long		m_Left;						// +0x01c
	long		m_Top;						// +0x020
	long		m_Right;					// +0x024
	long		m_Bottom;					// +0x028
	float		m_fScreenMinX;				// +0x02c
	float		m_fScreenMaxX;				// +0x030 (the last pixel)
	float		m_fScreenMinY;				// +0x034
	float		m_fScreenMaxY;				// +0x038
	long		m_ClipMinX;					// +0x03c
	long		m_ClipMaxX;					// +0x040
	long		m_ClipMinY;					// +0x044
	long		m_ClipMaxY;					// +0x048
	float		m_Unknown4C;				// +0x04c
	float		m_Unknown50;				// +0x050
	float		m_fScreenWidth;				// +0x054
	float		m_fScreenHeight;			// +0x058
	float		m_fHalfWidth;				// +0x05c
	float		m_fHalfHeight;				// +0x060
	float		m_fInvHalfWidth;			// +0x064
	float		m_fInvHalfHeight;			// +0x068
	float		m_fCenterX;					// +0x06c
	float		m_fCenterY;					// +0x070
	float		m_fScaleX;					// +0x074
	float		m_fScaleY;					// +0x078
	float		m_fInvScaleX;				// +0x07c
	float		m_fInvScaleY;				// +0x080
	float		m_fScaleXY;					// +0x084
	float		m_NearZ;					// +0x088
	float		m_FarZ;						// +0x08c
	float		m_FarZ2;					// +0x090
	float		m_fFovXScale;				// +0x094
	float		m_fFovYScale;				// +0x098
	DMatrix		m_mView;					// +0x09c
	DMatrix		m_mProjection;				// +0x0dc (the perspective matrix)
	DMatrix		m_mWorldToCamera;			// +0x11c
	DMatrix		m_DeviceTimesProjection;	// +0x15c
	DMatrix		m_mUnknown19C;				// +0x19c
	DMatrix		m_mFullTransform;			// +0x1dc
	float		m_fProjX;					// +0x21c
	float		m_fProjXZ;					// +0x220
	float		m_fProjY;					// +0x224
	float		m_fProjYZ;					// +0x228
	float		m_fProjZ;					// +0x22c
	float		m_fProjZW;					// +0x230
	DVector		m_ViewPoints[5];			// +0x234 (the eye and the far corners)
	DPlane		m_CSClipPlanes[6];			// +0x270
	DPlane		m_ClipPlanes[6];			// +0x2d0
	DPlane		m_ReallyClosePlanes[6];		// +0x330
	DVector		m_vUp;						// +0x390
	DVector		m_vRight;					// +0x39c
	DVector		m_vForward;					// +0x3a8
	DVector		m_Pos;						// +0x3b4
	DVector		m_SkyViewPos;				// +0x3c0
};






// A visibility node (?) with a box.
struct VisNode
{
	BYTE		m_Pad00[0x0c];
	DVector		m_vCenter;			// +0x0c
	DVector		m_vHalfDims;		// +0x18
};


// The SDK's matrix and vector helpers (basetypes_de.h, matrix_ops.h,
// dvector.h), as this file uses them. MatMul is a function of
// soft_matrix.cpp.

#define VEC_MAGSQR(v) ((v).x*(v).x + (v).y*(v).y + (v).z*(v).z)
#define VEC_MAG(v) ((float)sqrt(VEC_MAGSQR(v)))
#define VEC_SET(v, vx, vy, vz) \
	{\
		(v).x = (float)(vx); (v).y = (float)(vy); (v).z = (float)(vz);\
	}
#define VEC_ADD(d, v1, v2) \
	{\
	(d).x = (v1).x + (v2).x;\
	(d).y = (v1).y + (v2).y;\
	(d).z = (v1).z + (v2).z;\
	}
#define VEC_DOT(v1, v2) ( (v1).x*(v2).x + (v1).y*(v2).y + (v1).z*(v2).z )

#define VEC_NORM(v) \
	{\
		float __temp_normalizer_____;\
		__temp_normalizer_____ = 1.0f / VEC_MAG(v);\
		(v).x *= __temp_normalizer_____;\
		(v).y *= __temp_normalizer_____;\
		(v).z *= __temp_normalizer_____;\
	}

#define MAT_SET(dest, \
	e00, e01, e02, e03,\
	e10, e11, e12, e13,\
	e20, e21, e22, e23,\
	e30, e31, e32, e33)\
	{\
	(dest).m[0][0] = e00; (dest).m[0][1] = e01; (dest).m[0][2] = e02; (dest).m[0][3] = e03;\
	(dest).m[1][0] = e10; (dest).m[1][1] = e11; (dest).m[1][2] = e12; (dest).m[1][3] = e13;\
	(dest).m[2][0] = e20; (dest).m[2][1] = e21; (dest).m[2][2] = e22; (dest).m[2][3] = e23;\
	(dest).m[3][0] = e30; (dest).m[3][1] = e31; (dest).m[3][2] = e32; (dest).m[3][3] = e33;\
	}

void MatMul(DMatrix *pDest, DMatrix *pM1, DMatrix *pM2);			// 0x100013d0 (this file)

__inline void Mat_Identity(DMatrix *pMat)
{
	MAT_SET(*pMat,
		1.0f, 0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f);
}

__inline void Mat_GetBasisVectors(DMatrix *pMat, DVector *pRight, DVector *pUp, DVector *pForward)
{
	pRight->x = pMat->m[0][0];
	pRight->y = pMat->m[1][0];
	pRight->z = pMat->m[2][0];

	pUp->x = pMat->m[0][1];
	pUp->y = pMat->m[1][1];
	pUp->z = pMat->m[2][1];

	pForward->x = pMat->m[0][2];
	pForward->y = pMat->m[1][2];
	pForward->z = pMat->m[2][2];
}

#define MAT_COPY(dest, src) \
	{\
	(dest).m[0][0] = (src).m[0][0];\
	(dest).m[0][1] = (src).m[0][1];\
	(dest).m[0][2] = (src).m[0][2];\
	(dest).m[0][3] = (src).m[0][3];\
	(dest).m[1][0] = (src).m[1][0];\
	(dest).m[1][1] = (src).m[1][1];\
	(dest).m[1][2] = (src).m[1][2];\
	(dest).m[1][3] = (src).m[1][3];\
	(dest).m[2][0] = (src).m[2][0];\
	(dest).m[2][1] = (src).m[2][1];\
	(dest).m[2][2] = (src).m[2][2];\
	(dest).m[2][3] = (src).m[2][3];\
	(dest).m[3][0] = (src).m[3][0];\
	(dest).m[3][1] = (src).m[3][1];\
	(dest).m[3][2] = (src).m[3][2];\
	(dest).m[3][3] = (src).m[3][3];\
	}

__inline void MatTranspose3x3(DMatrix *pMat)
{
	float temp;
	float *d = (float*)pMat->m;

	temp = d[1]; d[1] = d[4]; d[4] = temp;
	temp = d[2]; d[2] = d[8]; d[8] = temp;
	temp = d[9]; d[9] = d[6]; d[6] = temp;
}

__inline void MatVMul_3x3(DVector *pDest, DMatrix *pMat, DVector *pSrc)
{
	pDest->x = pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z;
	pDest->y = pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z;
	pDest->z = pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z;
}

__inline void MatVMul_InPlace_Transposed3x3(DMatrix *pMat, DVector *pSrc)
{
	DVector temp;

	temp.x = pMat->m[0][0]*pSrc->x + pMat->m[1][0]*pSrc->y + pMat->m[2][0]*pSrc->z;
	temp.y = pMat->m[0][1]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[2][1]*pSrc->z;
	temp.z = pMat->m[0][2]*pSrc->x + pMat->m[1][2]*pSrc->y + pMat->m[2][2]*pSrc->z;

	pSrc->x = temp.x; pSrc->y = temp.y; pSrc->z = temp.z;
}

// A rotation (the SDK's DRotation: a quaternion).
typedef struct DRotation_t
{
	DVector		m_Vec;
	float		m_Spin;
} DRotation;


// A light table link (the leaf object lists).
struct WorldLink
{
	WorldLink	*m_pPrev;			// +0x00
	WorldLink	*m_pNext;			// +0x04
	void		*m_pData;			// +0x08
};

// A node in the node array of a BSP (size 0x30), as this file uses it.
struct BspNode
{
	BYTE		m_Pad00[0x26];
	WORD		m_FrameCode;		// +0x26
	BYTE		m_Pad28[0x30 - 0x28];
};

// A BSP node in the tree walk, as this file uses it.
struct WorldNode
{
	DWORD		m_Flags;			// +0x00 (bits 0 and 1: a leaf)
	BYTE		m_Pad04[0x08 - 0x04];
	DPlane		*m_pPlane;			// +0x08
	BYTE		m_Pad0C[0x10 - 0x0c];
	void		*m_pLeaf;			// +0x10
	BYTE		m_Pad14[0x26 - 0x14];
	WORD		m_FrameCode;		// +0x26
	BYTE		m_Pad28[0x2c - 0x28];
	WorldNode	*m_Sides[2];		// +0x2c (back, front)
};

// A BSP leaf (?), as this file uses it (size 0x18).
struct WorldLeaf
{
	WorldLink	m_Objects;			// +0x00 (the list head)
	BYTE		m_Pad0C[0x18 - 0x0c];
};

// An object in a leaf list, as this file uses it.
struct LeafObject
{
	BYTE		m_Pad00[0x6c];
	WORD		m_FrameCode;		// +0x6c
};

// A surface (?), as this file uses it (size 0x10).
struct WorldSurface
{
	BYTE		m_Pad00[0x0c];
	WORD		m_FrameCode;		// +0x0c
	BYTE		m_Pad0E[0x10 - 0x0e];
};

// A polygon (?), as this file uses it.
struct WorldPoly
{
	BYTE		m_Pad00[0x3a];
	WORD		m_FrameCode;		// +0x3a
};

// The world BSP, as this file uses it.
struct WorldBsp
{
	BYTE		m_Pad00[0x18];
	WorldLeaf	*m_Leafs;			// +0x18
	DWORD		m_nLeafs;			// +0x1c
	BYTE		m_Pad20[0x30 - 0x20];
	BspNode		*m_Nodes;			// +0x30
	DWORD		m_nNodes;			// +0x34
	BYTE		m_Pad38[0x44 - 0x38];
	WorldNode	*m_pRootNode;		// +0x44
	BYTE		m_Pad48[0x4c - 0x48];
	WorldPoly	**m_Polies;			// +0x4c
	DWORD		m_nPolies;			// +0x50
	WorldSurface *m_Surfaces;		// +0x54
	DWORD		m_nSurfaces;		// +0x58
	BYTE		m_Pad5C[0xe0 - 0x5c];
	DVector		m_MinBox;			// +0xe0
	DVector		m_MaxBox;			// +0xec
};

// A world model (?): the first field is its BSP.
struct WorldModel
{
	WorldBsp	*m_pBsp;			// +0x00
};

// The main world data, with the light table (the fog grid).
struct RenderWorld
{
	BYTE		m_Pad00[0x04];
	WorldBsp	*m_pBsp;			// +0x04
	BYTE		*m_pData;			// +0x08
	BYTE		m_Pad0C[0x10 - 0x0c];
	long		m_YStride;			// +0x10
	BYTE		m_Pad14[0x1c - 0x14];
	long		m_ZStride;			// +0x1c
	DVector		m_Origin;			// +0x20
	BYTE		m_Pad2C[0xa0 - 0x2c];
	WorldModel	**m_Models;			// +0xa0
	DWORD		m_nModels;			// +0xa4
};

// The world object of the scene, as this file uses it.
struct WorldObj
{
	BYTE		m_Pad00[0x08];
	RenderWorld	*m_pWorldData;		// +0x08
	WORD		m_FrameCode;		// +0x0c
};

// The scene description, as this file uses it.
struct SceneDesc
{
	long		m_DrawMode;			// +0x00
	BYTE		m_Pad04[0x34 - 0x04];
	WorldObj	*m_pWorld;			// +0x34
	DVector		m_Color38;			// +0x38
	DVector		m_Color44;			// +0x44
	DVector		m_FogColor;			// +0x50 (?)
	BYTE		m_Pad5C[0x6c - 0x5c];
	WORD		m_Word6C;			// +0x6c
	BYTE		m_Pad6E[0x88 - 0x6e];
	DVector		m_SkyViewMin;		// +0x88 (the sky definition +0x84)
	DVector		m_SkyViewMax;		// +0x94
	BYTE		m_PadA0[0xa8 - 0xa0];
	long		m_Rect[4];			// +0xa8 (left, top, right, bottom)
	float		m_xFov;				// +0xb8
	float		m_yFov;				// +0xbc
	float		m_FarZ;				// +0xc0
	DVector		m_Pos;				// +0xc4
	DRotation	m_Rotation;			// +0xd0
};

// The quaternion to a rotation matrix (?) (the engine's quat_ConvertToMatrix).
__inline void quat_ConvertToMatrix(const float *pQuat, float mat[4][4])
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

// Round to the nearest in the FPU mode (LithTech's RoundFloatToInt).
__inline long RoundFloatToInt(float val)
{
	long ret;

	__asm
	{
		fld		val
		fistp	ret
	}

	return(ret);
}


// Defined in other files (to headers at integration)

struct RenderStruct;
extern RenderStruct	*g_pStruct;				// 0x1003bb64 (common_stuff.cpp)
void			ReadConsoleVariables();		// 0x10004ce0 (common_stuff.cpp)
extern DWORD	g_nFramesDrawn;				// 0x1003bb20 (common_stuff.cpp)
extern long		g_CV_LockPVS;				// 0x1003ba4c (common_stuff.cpp)
extern long		g_CV_CoolFog;				// 0x1003ba8c (common_stuff.cpp)
extern long		g_CV_LightModels;			// 0x10037158 (common_stuff.cpp)

int soft_InitFrustum(ViewParams *pParams, DVector vUnused,
	float xFov, float yFov, float nearZ, float farZ,
	float screenMinX, float screenMinY, float screenMaxX, float screenMaxY,
	DVector *pPos, DRotation *pRot);


// Globals... (.bss is in the reverse order of definition: the highest
// address is defined first). common_draw.h declares the globals that the
// other files use. The names g_<address> are the globals that only this
// file uses, and that have no certain meaning.

#include "common_draw.h"

struct LitPolyLink;

// .data 0x100370c0 .. 0x100370df: 32 bytes with initial values (0, 1,
// 800.0f, 0, 1, 0, 0, 0). No code uses them. d3d.ren has the same block
// before its device list (0x100410d0). The names and types are not known.
DWORD			g_Unused100370c0[8] = {0, 1, 0x44480000, 0, 1, 0, 0, 0};	// 0x100370c0

LitPolyLink		*g_LitPolys;			// 0x1003b96c (drawlight.cpp)
long			g_nLitPolies;			// 0x1003b968
StructBank		g_LightLinkBank;		// 0x1003b94c
StructBank		g_LitPolyBank;			// 0x1003b930
StructBank		g_WorldBank12;			// 0x1003b914

PanInfo			*g_pGlobalPan;			// 0x1003b910: g_pStruct + 0xe0
WorldObj		*g_pMainWorld;			// 0x1003b90c: the world object of the scene
SceneDesc		*g_pSceneDesc;			// 0x1003b908: the scene of the frame
WorldBsp		*g_pWorldBsp;			// 0x1003b904: the BSP of the main world
RenderWorld		*g_pRenderWorld;		// 0x1003b900: the main world data (the light table)
WORD			g_CurFrameCode;			// 0x1003b8fc: the frame code of the world
WORD			g_CurObjectFrameCode;	// 0x1003b8f8: SceneDesc +0x6c

// (The globals 0x1003b8ec .. 0x1003b3f0 are defined after the bank
// functions, see there.)
extern "C"
{
	extern DVector	g_1003b8ec;			// 0x1003b8ec: SceneDesc +0x38
	extern DVector	g_1003b8e0;			// 0x1003b8e0: SceneDesc +0x44
	extern DWORD	g_1003b8a8;
}
extern BYTE		g_FogAtEye;				// 0x1003b3f0: the fog value at the eye


// Functions...


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetDynamicLightColor   [0x10001000]
//
//	PURPOSE:	Adds the light of the dynamic lights that touch an object.
//
//	NOTE:		Needs /Qrcd: without it, the float to int conversions get
//				fldcw sequences.
// ----------------------------------------------------------------------- //

void soft_GetDynamicLightColor(LTObject *pObj, DVector *pColor)
{
	DWORD i;
	LTObject *pLight;
	float dx, dy, dz, distSqr, scale;

	pColor->x = 0.0f;
	pColor->y = 0.0f;
	pColor->z = 0.0f;

	if(g_CV_LightModels)
	{
		for(i=0; i < g_nDynamicLights; i++)
		{
			pLight = g_DynamicLights[i];

			dx = pLight->m_Pos.x - pObj->m_Pos.x;
			dy = pLight->m_Pos.y - pObj->m_Pos.y;
			dz = pLight->m_Pos.z - pObj->m_Pos.z;
			distSqr = dx*dx + dy*dy + dz*dz;

			if(distSqr < pLight->m_LightRadius*pLight->m_LightRadius)
			{
				scale = (1.0f - (float)sqrt(distSqr) / pLight->m_LightRadius) * 0.7f;
				pColor->x += (float)(pLight->m_ColorR - (255 - pLight->m_ColorR)) * scale;
				pColor->y += (float)(pLight->m_ColorG - (255 - pLight->m_ColorG)) * scale;
				pColor->z += (float)(pLight->m_ColorB - (255 - pLight->m_ColorB)) * scale;
				pLight->m_Flags2 = pLight->m_Flags2;
			}
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetFogColor   [0x10001120]
//
//	PURPOSE:	Gets the fog value at a point from the light table of the
//				world. It writes the value to pColor[3]. Without cool fog
//				it writes 0xff.
//
//	NEAR:		Same size and instructions. Only the stack slots are
//				different: retail has res[] at the bottom of the frame
//				(esp+0x08) and lerp[] at the top (esp+0x54); we have them
//				the other way round. The order of the declarations does
//				not change this.
// ----------------------------------------------------------------------- //

void soft_GetFogColor(DVector *pPos, unsigned char *pColor)
{
	RenderWorld *pTable;
	DVector vLocal, vInv;
	int iPos[3];
	double fX, fY, fZ;
	float c[8];
	float lerp[2], res[2];
	BYTE *pData;

	if(g_CV_CoolFog)
	{
		pTable = g_pRenderWorld;

		vLocal.x = pPos->x - pTable->m_Origin.x;
		vLocal.y = pPos->y - pTable->m_Origin.y;
		vLocal.z = pPos->z - pTable->m_Origin.z;
		fX = vLocal.x * 0.0025f;
		fY = vLocal.y * 0.0025f;
		fZ = vLocal.z * 0.0025f;

		iPos[0] = (int)fX;
		iPos[1] = (int)fY;
		iPos[2] = (int)fZ;

		fX = fX - floor(fX);
		fY = fY - floor(fY);
		fZ = fZ - floor(fZ);
		vLocal.x = (float)fX;
		vLocal.y = (float)fY;
		vLocal.z = (float)fZ;
		vInv.x = 1.0f;
		vInv.y = 1.0f;
		vInv.z = 1.0f;
		vInv.x -= vLocal.x;
		vInv.y -= vLocal.y;
		vInv.z -= vLocal.z;

		pData = &pTable->m_pData[iPos[2]*pTable->m_ZStride + iPos[1]*pTable->m_YStride + iPos[0]];

		c[0] = pData[pTable->m_YStride];
		c[1] = pData[pTable->m_YStride + 1];
		c[2] = pData[0];
		c[3] = pData[1];

		pData += pTable->m_ZStride;

		c[4] = pData[pTable->m_YStride];
		c[5] = pData[pTable->m_YStride + 1];
		c[6] = pData[0];
		c[7] = pData[1];

		lerp[0] = vInv.y*c[2] + vLocal.y*c[0];
		lerp[1] = vInv.y*c[3] + vLocal.y*c[1];
		res[0] = vInv.x*lerp[0] + vLocal.x*lerp[1];

		lerp[0] = vInv.y*c[6] + vLocal.y*c[4];
		lerp[1] = vInv.y*c[7] + vLocal.y*c[5];
		res[1] = vInv.x*lerp[0] + vLocal.x*lerp[1];

		pColor[3] = (unsigned char)(int)(vInv.z*res[0] + vLocal.z*res[1]);
	}
	else
	{
		pColor[3] = 0xff;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	MatMul   [0x100013d0]
//
//	PURPOSE:	pDest = pMat1 * pMat2. (d3d.ren has it in d3d_matrix.cpp.)
// ----------------------------------------------------------------------- //

__inline void MatMul(DMatrix *pDest, DMatrix *pMat1, DMatrix *pMat2)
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


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SetupPerspectiveMatrix   [0x100015f0]
//
//	PURPOSE:	A perspective projection with the given clip depths.
//				(A static function: icl passes its arguments in eax, st(0)
//				and on the stack.)
//
//	NOTE:		Needs /Qip (the register entry).
// ----------------------------------------------------------------------- //

static void soft_SetupPerspectiveMatrix(DMatrix *pMatrix, float nearZ, float farZ)
{
	double fov, w;

	fov = (float)(3.14159265358979 / 4.0);
	w = cos(fov) / sin(fov);

	MAT_SET(*pMatrix,
		(float)w, 0.0f, 0.0f, 0.0f,
		0.0f, (float)w, 0.0f, 0.0f,
		0.0f, 0.0f, farZ / (farZ - nearZ), (-farZ * nearZ) / (farZ - nearZ),
		0.0f, 0.0f, 1.0f, 0.0f);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SetupSkyStuff   [0x10001690]
//
//	PURPOSE:	Finds the sky view position: the place of the camera in
//				the world box, mapped into the sky box.
// ----------------------------------------------------------------------- //

void soft_SetupSkyStuff()
{
	float px, py, pz;

	if(g_pSceneDesc->m_DrawMode == 1)
	{
		px = (g_ViewParams.m_Pos.x - g_pWorldBsp->m_MinBox.x) / (g_pWorldBsp->m_MaxBox.x - g_pWorldBsp->m_MinBox.x);
		py = (g_ViewParams.m_Pos.y - g_pWorldBsp->m_MinBox.y) / (g_pWorldBsp->m_MaxBox.y - g_pWorldBsp->m_MinBox.y);
		pz = (g_ViewParams.m_Pos.z - g_pWorldBsp->m_MinBox.z) / (g_pWorldBsp->m_MaxBox.z - g_pWorldBsp->m_MinBox.z);
	}
	else
	{
		px = 0.5f;
		py = 0.5f;
		pz = 0.5f;
	}

	DVector v;
	v.x = g_pSceneDesc->m_SkyViewMin.x + (g_pSceneDesc->m_SkyViewMax.x - g_pSceneDesc->m_SkyViewMin.x) * px;
	v.y = g_pSceneDesc->m_SkyViewMin.y + (g_pSceneDesc->m_SkyViewMax.y - g_pSceneDesc->m_SkyViewMin.y) * py;
	v.z = g_pSceneDesc->m_SkyViewMin.z + (g_pSceneDesc->m_SkyViewMax.z - g_pSceneDesc->m_SkyViewMin.z) * pz;
	g_ViewParams.m_SkyViewPos = v;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_NodeFilter   [0x10001760]
//
//	PURPOSE:	Returns TRUE if a part of the box of the node is in front of
//				all the clip planes.
//
// ----------------------------------------------------------------------- //

int soft_NodeFilter(VisNode *pNode)
{
	DVector vCorners[8];
	DPlane *pPlane;
	int iPlane, i;


	vCorners[0].x = pNode->m_vCenter.x + pNode->m_vHalfDims.x; vCorners[0].y = pNode->m_vCenter.y + pNode->m_vHalfDims.y; vCorners[0].z = pNode->m_vCenter.z + pNode->m_vHalfDims.z;
	vCorners[1].x = pNode->m_vCenter.x + pNode->m_vHalfDims.x; vCorners[1].y = pNode->m_vCenter.y - pNode->m_vHalfDims.y; vCorners[1].z = pNode->m_vCenter.z + pNode->m_vHalfDims.z;
	vCorners[2].x = pNode->m_vCenter.x - pNode->m_vHalfDims.x; vCorners[2].y = pNode->m_vCenter.y + pNode->m_vHalfDims.y; vCorners[2].z = pNode->m_vCenter.z + pNode->m_vHalfDims.z;
	vCorners[3].x = pNode->m_vCenter.x - pNode->m_vHalfDims.x; vCorners[3].y = pNode->m_vCenter.y - pNode->m_vHalfDims.y; vCorners[3].z = pNode->m_vCenter.z + pNode->m_vHalfDims.z;
	vCorners[4].x = pNode->m_vCenter.x + pNode->m_vHalfDims.x; vCorners[4].y = pNode->m_vCenter.y + pNode->m_vHalfDims.y; vCorners[4].z = pNode->m_vCenter.z - pNode->m_vHalfDims.z;
	vCorners[5].x = pNode->m_vCenter.x + pNode->m_vHalfDims.x; vCorners[5].y = pNode->m_vCenter.y - pNode->m_vHalfDims.y; vCorners[5].z = pNode->m_vCenter.z - pNode->m_vHalfDims.z;
	vCorners[6].x = pNode->m_vCenter.x - pNode->m_vHalfDims.x; vCorners[6].y = pNode->m_vCenter.y + pNode->m_vHalfDims.y; vCorners[6].z = pNode->m_vCenter.z - pNode->m_vHalfDims.z;
	vCorners[7].x = pNode->m_vCenter.x - pNode->m_vHalfDims.x; vCorners[7].y = pNode->m_vCenter.y - pNode->m_vHalfDims.y; vCorners[7].z = pNode->m_vCenter.z - pNode->m_vHalfDims.z;

	for(iPlane=0; iPlane < 6; iPlane++)
	{
		pPlane = &g_ViewParams.m_ClipPlanes[iPlane];
		for(i=0; i < 8; i++)
		{
			if((pPlane->m_Normal.x*vCorners[i].x + pPlane->m_Normal.y*vCorners[i].y + pPlane->m_Normal.z*vCorners[i].z - pPlane->m_Dist) > 0.0f)
				goto NextPlane;
		}

		return(0);

	NextPlane:;
	}

	return(1);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SetupProjectionTerms   [0x100018d0]
//
//	PURPOSE:	Copies the terms of the device-times-projection matrix
//				that are not zero, for the vertex transforms.
// ----------------------------------------------------------------------- //

void soft_SetupProjectionTerms(ViewParams *pParams)
{
	pParams->m_fProjX = pParams->m_DeviceTimesProjection.m[0][0];
	pParams->m_fProjXZ = pParams->m_DeviceTimesProjection.m[0][2];
	pParams->m_fProjY = pParams->m_DeviceTimesProjection.m[1][1];
	pParams->m_fProjYZ = pParams->m_DeviceTimesProjection.m[1][2];
	pParams->m_fProjZ = pParams->m_DeviceTimesProjection.m[2][2];
	pParams->m_fProjZW = pParams->m_DeviceTimesProjection.m[2][3];
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_FreeWorldBankList   [0x10001920]
//
// ----------------------------------------------------------------------- //

struct BankUser
{
	struct BankObj	*m_pObj;
	BankUser		*m_pNext;
};

struct BankObj
{
	BYTE			m_Pad00[0x18];
	struct BankLink	*m_pLinks;		// +0x18
};

struct BankLink
{
	BankLink		*m_pNext;
};

void soft_FreeWorldBankList()
{
	BankUser *pUser, *pNextUser;
	BankLink *pLink, *pNextLink;

	g_nLitPolies = 0;
	pUser = (BankUser*)g_LitPolys;
	while(pUser)
	{
		g_nLitPolies++;

		pLink = pUser->m_pObj->m_pLinks;
		while(pLink)
		{
			pNextLink = pLink->m_pNext;
			sb_Free(&g_LightLinkBank, pLink);
			pLink = pNextLink;
		}

		pUser->m_pObj->m_pLinks = NULL;
		pNextUser = pUser->m_pNext;
		sb_Free(&g_LitPolyBank, pUser);
		pUser = pNextUser;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TermWorldBanks   [0x10001990]
// ----------------------------------------------------------------------- //

void soft_TermWorldBanks()
{
	sb_Term(&g_LightLinkBank);
	sb_Term(&g_LitPolyBank);
	sb_Term(&g_WorldBank12);
}


// The globals after the banks. The DVector constructor gives the dynamic
// initializer at 0x1000d1c0 here, between the bank functions.

extern "C"
{
	DVector			g_1003b8ec;			// 0x1003b8ec: SceneDesc +0x38
	DVector			g_1003b8e0;			// 0x1003b8e0: SceneDesc +0x44
}
DVector			g_vLightScale;			// 0x1003b8d4: SceneDesc +0x50
DVector			g_LightScale255;		// 0x1003b8c8: g_vLightScale * 255
DVector			g_LightScale;			// 0x1003b8bc: g_vLightScale / 255
DWORD			g_LMColor;				// 0x1003b8b8
BYTE			g_CurObjectAlpha;		// 0x1003b8b4
DWORD			g_nWorldPoliesDrawn;	// 0x1003b8b0
DWORD			g_nWorldPoliesProcessed;	// 0x1003b8ac
extern "C"
{
	DWORD			g_1003b8a8;
}
DWORD			g_nModelTrisDrawn;		// 0x1003b8a4
DWORD			g_nParticlesDrawn;		// 0x1003b8a0
DWORD			g_nLightTests;			// 0x1003b89c
DWORD			g_nClipTests;			// 0x1003b898
DWORD			g_nLeavesVisible;		// 0x1003b894
DWORD			g_nSkyPortals;			// 0x1003b890
DWORD			g_nSkyPolies;			// 0x1003b88c
DWORD			g_nTrianglesDrawn;		// 0x1003b888
float			g_fFillArea;			// 0x1003b884: the triangle area drawn
DWORD			g_nTextureUploadSaves;	// 0x1003b880
DWORD			g_nLitPoliesUploaded;	// 0x1003b87c
LTObject		*g_DynamicLights[40];	// 0x1003b7dc
DWORD			g_nDynamicLights;		// 0x1003b7d8
DWORD			g_nTextureBinds;		// 0x1003b7d4
DWORD			g_nTextureUploads;		// 0x1003b7d0
DWORD			g_nLightPolysRejected;	// 0x1003b7cc
Leaf			*g_pViewLeaf;			// 0x1003b7c8: the leaf of the eye
ViewParams		g_ViewParams;			// 0x1003b3fc
ClipVert		*g_pClipScratch;		// 0x1003b3f8: the second argument of soft_InitFrame
DWORD			g_ClipFlags;			// 0x1003b3f4: the clip flags
BYTE			g_FogAtEye;				// 0x1003b3f0: the fog value at the eye


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_InitWorldBanks   [0x100019c0]
// ----------------------------------------------------------------------- //

void soft_InitWorldBanks()
{
	sb_Init2(&g_LightLinkBank, 8, 64, 64);
	sb_Init2(&g_LitPolyBank, 8, 64, 64);
	sb_Init2(&g_WorldBank12, 12, 512, 2048);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ClearWorldBankList   [0x10001a30]
// ----------------------------------------------------------------------- //

void soft_ClearWorldBankList()
{
	g_LitPolys = NULL;
}



// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ResetBspFrameCodes (inline, no retail address)
//
//	PURPOSE:	Sets the frame codes of a BSP to zero. soft_InitFrame uses
//				it when the frame code of the world goes past 0xFFFF.
// ----------------------------------------------------------------------- //

__inline void soft_ResetBspFrameCodes(WorldBsp *pBsp)
{
	DWORD i;
	WorldLink *pCur, *pListHead;

	for(i=0; i < pBsp->m_nNodes; i++)
		pBsp->m_Nodes[i].m_FrameCode = 0;

	for(i=0; i < pBsp->m_nLeafs; i++)
	{
		pListHead = &pBsp->m_Leafs[i].m_Objects;
		for(pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
			((LeafObject*)pCur->m_pData)->m_FrameCode = 0;
	}

	for(i=0; i < pBsp->m_nSurfaces; i++)
		pBsp->m_Surfaces[i].m_FrameCode = 0;

	for(i=0; i < pBsp->m_nPolies; i++)
		pBsp->m_Polies[i]->m_FrameCode = 0;

#ifndef LITHTECH_MODERN
	// RETAIL BUG: This sets the node frame codes a second time. It
	// is not necessary.
	for(i=0; i < pBsp->m_nNodes; i++)
		pBsp->m_Nodes[i].m_FrameCode = 0;
#endif
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_InitFrame   [0x10001a40]
//
//	PURPOSE:	Sets up the frame: the console variables, the world
//				pointers, the frame codes, the fog value, the colors, the
//				frame counters, the leaf of the eye and the view.
//
//	NEAR:		2448 bytes, retail 2304. The start, the frame code loops,
//				the colour block and the counters are the same. Two parts
//				are different: (1) the fog block (the same light table
//				sample as soft_GetFogColor): retail reads the bytes in a
//				different order and schedules the x87 code differently;
//				(2) the call of soft_InitFrustum: retail keeps 1.0f in edi
//				(set before the fog block) and writes the arguments in
//				place, we convert the rectangle into frame temporaries
//				and copy a DVector temporary.
// ----------------------------------------------------------------------- //

int soft_InitFrame(SceneDesc *pDesc, void *pClipScratch)
{
	WORD fpuControl;
	WorldObj *pWorld;
	DWORD i;
	RenderWorld *pTable;
	DVector vLocal, vInv;
	int iPos[3];
	double fX, fY, fZ;
	float c[8];
	float lerp[2], res[2];
	BYTE *pData, fogVal;
	WorldNode *pNode;
	void *pLeaf;
	DPlane *pPlane;

	// Use 24 bit precision in the FPU.
	__asm
	{
		fstcw fpuControl
		and fpuControl, 0FCFFh
		fldcw fpuControl
	}

	ReadConsoleVariables();
	g_nFramesDrawn++;
	g_pGlobalPan = (PanInfo*)((char*)g_pStruct + 0xe0);
	g_pSceneDesc = pDesc;
	g_pClipScratch = (ClipVert*)pClipScratch;

	pWorld = pDesc->m_pWorld;
	if(pDesc->m_DrawMode == 1)
	{
		if(!pWorld)
			return(0);

		g_pRenderWorld = pWorld->m_pWorldData;
		g_pWorldBsp = g_pRenderWorld->m_pBsp;
		g_pMainWorld = pWorld;
		if((DWORD)g_pWorldBsp->m_pRootNode < 0)
			return(0);

		g_CurFrameCode = pWorld->m_FrameCode;
		if(pWorld->m_FrameCode == 0xFFFF)
		{
			pWorld->m_FrameCode = 1;

			soft_ResetBspFrameCodes(g_pRenderWorld->m_pBsp);
			for(i=0; i < g_pRenderWorld->m_nModels; i++)
				soft_ResetBspFrameCodes(g_pRenderWorld->m_Models[i]->m_pBsp);
		}

		pWorld->m_FrameCode++;
	}
	else
	{
		g_pWorldBsp = NULL;
		g_pRenderWorld = NULL;
		g_pMainWorld = NULL;
	}

	g_CurObjectFrameCode = pDesc->m_Word6C;

	// The fog value at the eye (the same code as soft_GetFogColor).
	if(g_CV_CoolFog)
	{
		pTable = g_pRenderWorld;

		vLocal.x = pDesc->m_Pos.x - pTable->m_Origin.x;
		vLocal.y = pDesc->m_Pos.y - pTable->m_Origin.y;
		vLocal.z = pDesc->m_Pos.z - pTable->m_Origin.z;
		fX = vLocal.x * 0.0025f;
		fY = vLocal.y * 0.0025f;
		fZ = vLocal.z * 0.0025f;

		iPos[0] = (int)fX;
		iPos[1] = (int)fY;
		iPos[2] = (int)fZ;

		fX = fX - floor(fX);
		fY = fY - floor(fY);
		fZ = fZ - floor(fZ);
		vLocal.x = (float)fX;
		vLocal.y = (float)fY;
		vLocal.z = (float)fZ;
		vInv.x = 1.0f;
		vInv.y = 1.0f;
		vInv.z = 1.0f;
		vInv.x -= vLocal.x;
		vInv.y -= vLocal.y;
		vInv.z -= vLocal.z;

		pData = &pTable->m_pData[iPos[2]*pTable->m_ZStride + iPos[1]*pTable->m_YStride + iPos[0]];

		c[0] = pData[pTable->m_YStride];
		c[1] = pData[pTable->m_YStride + 1];
		c[2] = pData[0];
		c[3] = pData[1];

		pData += pTable->m_ZStride;

		c[4] = pData[pTable->m_YStride];
		c[5] = pData[pTable->m_YStride + 1];
		c[6] = pData[0];
		c[7] = pData[1];

		lerp[0] = vInv.y*c[2] + vLocal.y*c[0];
		lerp[1] = vInv.y*c[3] + vLocal.y*c[1];
		res[0] = vInv.x*lerp[0] + vLocal.x*lerp[1];

		lerp[0] = vInv.y*c[6] + vLocal.y*c[4];
		lerp[1] = vInv.y*c[7] + vLocal.y*c[5];
		res[1] = vInv.x*lerp[0] + vLocal.x*lerp[1];

		fogVal = (BYTE)(int)(vInv.z*res[0] + vLocal.z*res[1]);
		g_FogAtEye = (BYTE)((255 - fogVal) / 4);
	}

	g_ClipFlags = 0x3f;

	g_1003b8ec = pDesc->m_Color38;
	g_1003b8e0 = pDesc->m_Color44;
	g_vLightScale.x = pDesc->m_FogColor.x;
	g_vLightScale.y = pDesc->m_FogColor.y;
	g_vLightScale.z = pDesc->m_FogColor.z;
	g_LightScale.x = pDesc->m_FogColor.x * (1.0f / 255.0f);
	g_LightScale.y = pDesc->m_FogColor.y * (1.0f / 255.0f);
	g_LightScale.z = pDesc->m_FogColor.z * (1.0f / 255.0f);
	g_LightScale255.x = pDesc->m_FogColor.x * 255.0f;
	g_LightScale255.y = pDesc->m_FogColor.y * 255.0f;
	g_LightScale255.z = pDesc->m_FogColor.z * 255.0f;

	((BYTE*)&g_LMColor)[2] = (BYTE)RoundFloatToInt(g_vLightScale.x * 255.0f);
	((BYTE*)&g_LMColor)[1] = (BYTE)RoundFloatToInt(g_vLightScale.y * 255.0f);
	((BYTE*)&g_LMColor)[0] = (BYTE)RoundFloatToInt(g_vLightScale.z * 255.0f);
	((BYTE*)&g_LMColor)[3] = 0xff;
	g_CurObjectAlpha = 0xff;

	// The counters of the frame.
	g_nWorldPoliesProcessed = 0;
	g_nWorldPoliesDrawn = 0;
	g_nParticlesDrawn = 0;
	g_nModelTrisDrawn = 0;
	g_1003b8a8 = 0;
	g_nLightTests = 0;
	g_nClipTests = 0;
	g_nLightPolysRejected = 0;
	g_nSkyPortals = 0;
	g_nSkyPolies = 0;
	g_nDynamicLights = 0;
	g_nTrianglesDrawn = 0;
	g_nTextureUploads = 0;
	g_nTextureBinds = 0;
	g_fFillArea = 0;
	g_nLitPoliesUploaded = 0;
	g_nTextureUploadSaves = 0;

	// The leaf of the eye.
	if(!g_pWorldBsp)
	{
		g_pViewLeaf = NULL;
	}
	else if(!g_CV_LockPVS)
	{
		pNode = g_pWorldBsp->m_pRootNode;
		pLeaf = NULL;
		while(!(pNode->m_Flags & 3))
		{
			if(pNode->m_pLeaf)
				pLeaf = pNode->m_pLeaf;

			pPlane = pNode->m_pPlane;
			pNode = pNode->m_Sides[(VEC_DOT(pDesc->m_Pos, pPlane->m_Normal) - pPlane->m_Dist) >= -0.0001f];
		}

		g_pViewLeaf = (Leaf*)pLeaf;
	}

	soft_InitFrustum(&g_ViewParams, DVector(1.0f, 1.0f, 1.0f),
		pDesc->m_xFov, pDesc->m_yFov, 7.0f, pDesc->m_FarZ,
		(float)pDesc->m_Rect[0], (float)pDesc->m_Rect[1],
		(float)pDesc->m_Rect[2] - 0.1f, (float)pDesc->m_Rect[3] - 0.1f,
		&pDesc->m_Pos, &pDesc->m_Rotation);
	return(1);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_InitViewParams   [0x10002340]
//
//	PURPOSE:	Sets up the view: the screen rectangle, the world-to-camera,
//				projection and device transforms, the far corners of the
//				frustum and its clip planes in camera and world space.
//
//	NOTE:		RETAIL BUG: the projection uses the far Z of g_ViewParams,
//				not the far Z of the view in pParams. A view that is not
//				g_ViewParams gets the far plane of the last frame.
//
//	NOTE:		Compiled without optimization (retail has the frame
//				pointer code of icl /Od). Identical (only the alignment
//				padding after the function is different).
// ----------------------------------------------------------------------- //

#pragma optimize("", off)
int soft_InitViewParams(ViewParams *pParams, ViewBox *pViewBox,
	float screenMinX, float screenMinY, float screenMaxX, float screenMaxY,
	DVector *pPos, DRotation *pRot, DVector *pScale)
{
	DVector forwardVec, zPlanePos;
	DMatrix mRotation, mBackTranslate, mTempWorld, mScale, mShear, mFOVScale;
	DMatrix mProjection, mDevice;
	float xFarZ, yFarZ;
	DWORD i;
	float leftX, rightX, topY, bottomY, normalZ;
	DMatrix mBackTransform;

	memcpy(&pParams->m_ViewBox, pViewBox, sizeof(pParams->m_ViewBox));
	pParams->m_Pos.x = pPos->x;
	pParams->m_Pos.y = pPos->y;
	pParams->m_Pos.z = pPos->z;

	pParams->m_FarZ = pViewBox->m_FarZ;
	if(pParams->m_FarZ < 3.0f)
		pParams->m_FarZ = 3.0f;
	if(pParams->m_FarZ > MAX_FARZ)
		pParams->m_FarZ = MAX_FARZ;
	pParams->m_NearZ = pViewBox->m_NearZ;
	pParams->m_FarZ2 = pParams->m_FarZ;

	pParams->m_Left = RoundFloatToInt(screenMinX);
	pParams->m_Top = RoundFloatToInt(screenMinY);
	pParams->m_Right = RoundFloatToInt(screenMaxX);
	pParams->m_Bottom = RoundFloatToInt(screenMaxY);

	pParams->m_fScreenMinX = (float)pParams->m_Left;
	pParams->m_fScreenMinY = (float)pParams->m_Top;
	pParams->m_fScreenMaxX = (float)pParams->m_Right - 1.0f;
	pParams->m_fScreenMaxY = (float)pParams->m_Bottom - 1.0f;

	pParams->m_ClipMinX = RoundFloatToInt(pParams->m_fScreenMinX);
	pParams->m_ClipMaxX = RoundFloatToInt(pParams->m_fScreenMaxX);
	pParams->m_ClipMinY = RoundFloatToInt(pParams->m_fScreenMinY);
	pParams->m_ClipMaxY = RoundFloatToInt(pParams->m_fScreenMaxY);

	// The rotation and the translation into camera space.
	quat_ConvertToMatrix((float*)pRot, mRotation.m);
	Mat_GetBasisVectors(&mRotation, &pParams->m_vRight, &pParams->m_vUp, &pParams->m_vForward);

	MatTranspose3x3(&mRotation);
	MAT_SET(mBackTranslate,
		1.0f, 0.0f, 0.0f, -pPos->x,
		0.0f, 1.0f, 0.0f, -pPos->y,
		0.0f, 0.0f, 1.0f, -pPos->z,
		0.0f, 0.0f, 0.0f, 1.0f);
	MatMul(&mTempWorld, &mRotation, &mBackTranslate);

	MAT_SET(mScale,
		pScale->x, 0.0f, 0.0f, 0.0f,
		0.0f, pScale->y, 0.0f, 0.0f,
		0.0f, 0.0f, pScale->z, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f);
	MatMul(&pParams->m_mView, &mScale, &mTempWorld);

	// Shear so the centre of projection is on the z axis.
	MAT_SET(mShear,
		1.0f, 0.0f, -pViewBox->m_COP.x / pViewBox->m_COP.z, 0.0f,
		0.0f, 1.0f, -pViewBox->m_COP.y / pViewBox->m_COP.z, 0.0f,
		0.0f, 0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f);

	// The sides of the frustum to unit slopes.
	pParams->m_fFovXScale = pViewBox->m_COP.z / pViewBox->m_WindowSize[0];
	pParams->m_fFovYScale = pViewBox->m_COP.z / pViewBox->m_WindowSize[1];

	MAT_SET(mFOVScale,
		pParams->m_fFovXScale, 0.0f, 0.0f, 0.0f,
		0.0f, pParams->m_fFovYScale, 0.0f, 0.0f,
		0.0f, 0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f);

	MatMul(&mProjection, &mFOVScale, &mShear);
	MatMul(&pParams->m_mWorldToCamera, &mProjection, &pParams->m_mView);

#ifdef LITHTECH_MODERN
	soft_SetupPerspectiveMatrix(&pParams->m_mProjection, pViewBox->m_NearZ, pParams->m_FarZ);
#else
	soft_SetupPerspectiveMatrix(&pParams->m_mProjection, pViewBox->m_NearZ, g_ViewParams.m_FarZ);
#endif

	// Projection space to the screen.
	pParams->m_fScreenWidth = screenMaxX - screenMinX;
	pParams->m_fScreenHeight = screenMaxY - screenMinY;
	pParams->m_fHalfWidth = pParams->m_fScreenWidth * 0.5f;
	pParams->m_fHalfHeight = pParams->m_fScreenHeight * 0.5f;
	pParams->m_fInvHalfWidth = 1.0f / pParams->m_fHalfWidth;
	pParams->m_fInvHalfHeight = 1.0f / pParams->m_fHalfHeight;
	pParams->m_fCenterX = screenMinX + pParams->m_fHalfWidth;
	pParams->m_fCenterY = screenMinY + pParams->m_fHalfHeight;
	pParams->m_fScaleX = pParams->m_fHalfWidth * pParams->m_fFovXScale;
	pParams->m_fScaleY = pParams->m_fHalfHeight * pParams->m_fFovYScale;
	pParams->m_fInvScaleX = 1.0f / pParams->m_fScaleX;
	pParams->m_fInvScaleY = 1.0f / pParams->m_fScaleY;
	pParams->m_fScaleXY = pParams->m_fScaleX * pParams->m_fScaleY;

	Mat_Identity(&mDevice);
	mDevice.m[0][0] = pParams->m_fHalfWidth - 0.0001f;
	mDevice.m[0][3] = pParams->m_fCenterX;
	mDevice.m[1][1] = -(pParams->m_fHalfHeight - 0.0001f);
	mDevice.m[1][3] = pParams->m_fCenterY;

	MatMul(&pParams->m_DeviceTimesProjection, &mDevice, &pParams->m_mProjection);
	MatMul(&pParams->m_mFullTransform, &pParams->m_DeviceTimesProjection, &pParams->m_mWorldToCamera);
	soft_SetupProjectionTerms(pParams);

	// The far corners of the frustum in camera space, then in world space.
	xFarZ = (pParams->m_FarZ * pViewBox->m_WindowSize[0]) / pViewBox->m_COP.z;
	yFarZ = (pParams->m_FarZ * pViewBox->m_WindowSize[1]) / pViewBox->m_COP.z;

	VEC_SET(pParams->m_ViewPoints[0], 0.0f, 0.0f, 0.0f);
	VEC_SET(pParams->m_ViewPoints[1], -xFarZ, yFarZ, pParams->m_FarZ);
	VEC_SET(pParams->m_ViewPoints[2], xFarZ, yFarZ, pParams->m_FarZ);
	VEC_SET(pParams->m_ViewPoints[3], -xFarZ, -yFarZ, pParams->m_FarZ);
	VEC_SET(pParams->m_ViewPoints[4], xFarZ, -yFarZ, pParams->m_FarZ);

	for(i=0; i < 5; i++)
	{
		MatVMul_InPlace_Transposed3x3(&pParams->m_mView, &pParams->m_ViewPoints[i]);
		VEC_ADD(pParams->m_ViewPoints[i], pParams->m_ViewPoints[i], *pPos);
	}

	// The clip planes in camera space.
	leftX = pViewBox->m_COP.x - pViewBox->m_WindowSize[0];
	rightX = pViewBox->m_COP.x + pViewBox->m_WindowSize[0];
	topY = pViewBox->m_COP.y + pViewBox->m_WindowSize[1];
	bottomY = pViewBox->m_COP.y - pViewBox->m_WindowSize[1];
	normalZ = pViewBox->m_COP.z;

	VEC_SET(pParams->m_CSClipPlanes[CPLANE_NEAR_INDEX].m_Normal, 0.0f, 0.0f, 1.0f);
	pParams->m_CSClipPlanes[CPLANE_NEAR_INDEX].m_Dist = 1.0f;

	VEC_SET(pParams->m_CSClipPlanes[CPLANE_FAR_INDEX].m_Normal, 0.0f, 0.0f, -1.0f);
	pParams->m_CSClipPlanes[CPLANE_FAR_INDEX].m_Dist = -pParams->m_FarZ;

	VEC_SET(pParams->m_CSClipPlanes[CPLANE_LEFT_INDEX].m_Normal, normalZ, 0.0f, -leftX);
	VEC_SET(pParams->m_CSClipPlanes[CPLANE_RIGHT_INDEX].m_Normal, -normalZ, 0.0f, rightX);
	VEC_SET(pParams->m_CSClipPlanes[CPLANE_TOP_INDEX].m_Normal, 0.0f, -normalZ, topY);
	VEC_SET(pParams->m_CSClipPlanes[CPLANE_BOTTOM_INDEX].m_Normal, 0.0f, normalZ, -bottomY);

	VEC_NORM(pParams->m_CSClipPlanes[CPLANE_LEFT_INDEX].m_Normal);
	VEC_NORM(pParams->m_CSClipPlanes[CPLANE_TOP_INDEX].m_Normal);
	VEC_NORM(pParams->m_CSClipPlanes[CPLANE_RIGHT_INDEX].m_Normal);
	VEC_NORM(pParams->m_CSClipPlanes[CPLANE_BOTTOM_INDEX].m_Normal);

	pParams->m_CSClipPlanes[CPLANE_TOP_INDEX].m_Dist = pParams->m_CSClipPlanes[CPLANE_BOTTOM_INDEX].m_Dist = 0.0f;
	pParams->m_CSClipPlanes[CPLANE_LEFT_INDEX].m_Dist = pParams->m_CSClipPlanes[CPLANE_RIGHT_INDEX].m_Dist = 0.0f;

	// The clip planes in world space.
	MAT_COPY(mBackTransform, pParams->m_mView);
	MatTranspose3x3(&mBackTransform);
	for(i=0; i < NUM_CLIPPLANES; i++)
	{
		if(i != CPLANE_NEAR_INDEX && i != CPLANE_FAR_INDEX)
		{
			MatVMul_3x3(&pParams->m_ClipPlanes[i].m_Normal, &mBackTransform, &pParams->m_CSClipPlanes[i].m_Normal);
			pParams->m_ClipPlanes[i].m_Dist = VEC_DOT(pParams->m_ClipPlanes[i].m_Normal, *pPos);
		}
	}

	// The z planes go through the near and far points in front of the eye.
	forwardVec.x = mRotation.m[2][0];
	forwardVec.y = mRotation.m[2][1];
	forwardVec.z = mRotation.m[2][2];

	zPlanePos.x = forwardVec.x * pViewBox->m_NearZ;
	zPlanePos.y = forwardVec.y * pViewBox->m_NearZ;
	zPlanePos.z = forwardVec.z * pViewBox->m_NearZ;
	zPlanePos.x += pPos->x;
	zPlanePos.y += pPos->y;
	zPlanePos.z += pPos->z;
	MatVMul_3x3(&pParams->m_ClipPlanes[CPLANE_NEAR_INDEX].m_Normal,
		&mBackTransform, &pParams->m_CSClipPlanes[CPLANE_NEAR_INDEX].m_Normal);
	pParams->m_ClipPlanes[CPLANE_NEAR_INDEX].m_Dist =
		VEC_DOT(pParams->m_ClipPlanes[CPLANE_NEAR_INDEX].m_Normal, zPlanePos);

	zPlanePos.x = forwardVec.x * pParams->m_FarZ;
	zPlanePos.y = forwardVec.y * pParams->m_FarZ;
	zPlanePos.z = forwardVec.z * pParams->m_FarZ;
	zPlanePos.x += pPos->x;
	zPlanePos.y += pPos->y;
	zPlanePos.z += pPos->z;
	MatVMul_3x3(&pParams->m_ClipPlanes[CPLANE_FAR_INDEX].m_Normal,
		&mBackTransform, &pParams->m_CSClipPlanes[CPLANE_FAR_INDEX].m_Normal);
	pParams->m_ClipPlanes[CPLANE_FAR_INDEX].m_Dist =
		VEC_DOT(pParams->m_ClipPlanes[CPLANE_FAR_INDEX].m_Normal, zPlanePos);

	// The really close planes: the near plane is nearer.
	memcpy(pParams->m_ReallyClosePlanes, pParams->m_ClipPlanes, sizeof(pParams->m_ReallyClosePlanes));
	zPlanePos.x = forwardVec.x * 0.01f;
	zPlanePos.y = forwardVec.y * 0.01f;
	zPlanePos.z = forwardVec.z * 0.01f;
	zPlanePos.x += pPos->x;
	zPlanePos.y += pPos->y;
	zPlanePos.z += pPos->z;
	pParams->m_ReallyClosePlanes[CPLANE_NEAR_INDEX].m_Dist =
		VEC_DOT(pParams->m_ClipPlanes[CPLANE_NEAR_INDEX].m_Normal, zPlanePos);

	soft_SetupSkyStuff();
	return(1);
}
#pragma optimize("", on)


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_InitFrustum   [0x10003dc0]
//
//	PURPOSE:	Makes a view box from the fields of view and sets up the
//				view.
// ----------------------------------------------------------------------- //

int soft_InitFrustum(ViewParams *pParams, DVector vUnused,
	float xFov, float yFov, float nearZ, float farZ,
	float screenMinX, float screenMinY, float screenMaxX, float screenMaxY,
	DVector *pPos, DRotation *pRot)
{
	ViewBox box;
	DVector vScale;
	double xTemp, yTemp;

	vScale.Init(1.0f, 1.0f, 1.0f);

	box.m_NearZ = nearZ;
	box.m_FarZ = farZ;

	xTemp = 1.5707963f - xFov * 0.5f;
	yTemp = 1.5707963f - yFov * 0.5f;

	box.m_WindowSize[0] = 1.0f / (float)(sin(xTemp) / cos(xTemp));
	box.m_WindowSize[1] = 1.0f / (float)(sin(yTemp) / cos(yTemp));

	box.m_COP.x = 0.0f;
	box.m_COP.y = 0.0f;
	box.m_COP.z = 1.0f;

	soft_InitViewParams(pParams, &box, screenMinX, screenMinY, screenMaxX, screenMaxY, pPos, pRot, &vScale);
	return(1);
}
