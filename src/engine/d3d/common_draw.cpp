// common_draw.cpp -- the common frame code of d3d.ren.
//
// d3d.ren 0x1000ce00 .. 0x1000f6c0: 12 functions, 10432 bytes.
//
// Common frame code: the perspective and sky setup, the world struct
// banks (0x1000d130 .. 0x1000d220), the frame init 0x1000d230 (calls
// ReadConsoleVariables), the view setup 0x1000daf0 and the frustum setup
// 0x1000f590.
//
// Evidence: Register entry 0x1000d0e4 is called from 0x1000daf0:
// 0x1000d0e0 .. 0x1000daf0 is one TU. The initializer 0x1000d1c0 is NOT
// the last function (see the contradictions in SPLIT.md). The pool at
// 0x1004a190 .. 0x1004a23f is in function order. The .bss of this file
// is 0x10045510 .. 0x10045a8f.
//
// Related source: PH common_draw.cpp
//
// Functions (retail address, size, name):
//   0x1000ce00   160  d3d_SetupPerspectiveMatrix (static, register arguments)
//   0x1000cea0   224  d3d_SetupSkyStuff
//   0x1000cf80   352  d3d_NodeFilter (?)
//   0x1000d0e0    80  d3d_SetupProjectionTerms (register entry 0x1000d0e4)
//   0x1000d130    96  d3d_FreeWorldBankList (?)
//   0x1000d190    48  d3d_TermWorldBanks (?)
//   0x1000d1c0    16  dynamic initializer (the DVector globals)
//   0x1000d1d0    80  d3d_InitWorldBanks (?)
//   0x1000d220    16  d3d_ClearWorldBankList (?)
//   0x1000d230  2240  d3d_InitFrame
//   0x1000daf0  6816  d3d_InitViewParams (no optimization: #pragma optimize)
//   0x1000f590   304  d3d_InitFrustum
//
// Compiler flags: /O1 /Qip. The two functions before this file
// (0x1000c8f0, 0x1000ca20) are in objlight.cpp, which has /O2 /Qip.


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
void	sb_Term(StructBank *pBank);												// 0x100339a0 (StdLith)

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


// The view box: the centre of projection and the view window around it
// (the SDK's ViewBoxDef).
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
// d3d_matrix.cpp.

#define VEC_MAGSQR(v) ((v).x*(v).x + (v).y*(v).y + (v).z*(v).z)
#define VEC_MAG(v) ((float)sqrt(VEC_MAGSQR(v)))
#define VEC_SET(v, vx, vy, vz) \
	{\
		(v).x = (float)(vx); (v).y = (float)(vy); (v).z = (float)(vz);\
	}
#define VEC_COPY(d, s) \
	{\
		(d).x = (s).x; (d).y = (s).y; (d).z = (s).z;\
	}
#define VEC_ADD(d, v1, v2) \
	{\
	(d).x = (v1).x + (v2).x;\
	(d).y = (v1).y + (v2).y;\
	(d).z = (v1).z + (v2).z;\
	}
#define VEC_DOT(v1, v2) ( (v1).x*(v2).x + (v1).y*(v2).y + (v1).z*(v2).z )

// A float overload of sqrt (the engine headers; modelanim.cpp has the
// same overloads of acos and sin). VEC_MAG with this overload gives the
// two copies of the argument (two inline levels: this function and
// sqrtf of math.h) in the unoptimized d3d_InitViewParams.
//
// Blood II (0x10013e00) gives the sum directly to sqrt(double).
#ifndef BLOOD2
__inline float sqrt(float x) {return sqrtf(x);}
#endif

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

void MatMul(DMatrix *pDest, DMatrix *pM1, DMatrix *pM2);			// 0x100093b0 (d3d_matrix.cpp)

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
extern RenderStruct	*g_pStruct;				// 0x10045c84 (d3d_state.h)
void			ReadConsoleVariables();		// 0x100102f0 (common_stuff.cpp)
extern DWORD	g_nFramesDrawn;				// 0x10045c40 (common_stuff.cpp)
extern long		g_CV_LockPVS;				// 0x10045b6c (common_stuff.cpp)
extern long		g_CV_CoolFog;				// 0x10045bac (common_stuff.cpp)
extern long		g_CV_LightModels;			// 0x10041168 (common_stuff.cpp)

// Three floats that the function does not use. In Blood II, the caller
// does not make a DVector for them.
#ifdef BLOOD2
	#define FRUSTUM_UNUSED	float xUnused, float yUnused, float zUnused
#else
	#define FRUSTUM_UNUSED	DVector vUnused
#endif

int d3d_InitFrustum(ViewParams *pParams, FRUSTUM_UNUSED,
	float xFov, float yFov, float nearZ, float farZ,
	float screenMinX, float screenMinY, float screenMaxX, float screenMaxY,
	DVector *pPos, DRotation *pRot);


// Globals... (.bss is in the reverse order of definition: the highest
// address is defined first). common_draw.h declares the globals that the
// other files use. The names g_<address> are the globals that only this
// file uses, and that have no certain meaning.

#include "common_draw.h"

struct LitPolyLink;

// .data 0x100410d0 .. 0x100410ef: 32 bytes with initial values (0, 1,
// 800.0f, 0, 1, 0, 0, 0). No code uses them. soft.ren has the same block
// in its common_draw.cpp (0x100370c0). The names and types are not known.
DWORD			g_Unused100410d0[8] = {0, 1, 0x44480000, 0, 1, 0, 0, 0};	// 0x100410d0

LitPolyLink		*g_LitPolys;			// 0x10045a8c (drawlight.cpp)
long			g_nLitPolies;			// 0x10045a88
StructBank		g_LightLinkBank;		// 0x10045a6c
StructBank		g_LitPolyBank;			// 0x10045a50
StructBank		g_WorldBank12;			// 0x10045a34

PanInfo			*g_pGlobalPan;			// 0x10045a30: g_pStruct + 0xe0
WorldObj		*g_pMainWorld;			// 0x10045a2c: the world object of the scene
SceneDesc		*g_pSceneDesc;			// 0x10045a28: the scene of the frame
WorldBsp		*g_pWorldBsp;			// 0x10045a24: the BSP of the main world
RenderWorld		*g_pRenderWorld;		// 0x10045a20: the main world data (the light table)
WORD			g_CurFrameCode;			// 0x10045a1c: the frame code of the world
WORD			g_CurObjectFrameCode;	// 0x10045a18: SceneDesc +0x6c

// (The globals 0x10045a0c .. 0x10045510 are defined after the bank
// functions, see there.)
extern "C"
{
	extern DVector	g_10045a0c;			// 0x10045a0c: SceneDesc +0x38
	extern DVector	g_10045a00;			// 0x10045a00: SceneDesc +0x44
	extern DVector	g_100459e8;			// 0x100459e8: g_vLightScale * 255
	extern float	g_100459e4, g_100459e0, g_100459dc;		// 0x100459dc: g_vLightScale / 255
	extern DWORD	g_100459c8;
}
extern BYTE		g_10045510;				// 0x10045510: the fog value at the eye


// Functions...


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetupPerspectiveMatrix   [0x1000ce00]
//
//	PURPOSE:	A perspective projection with the given clip depths.
//				(A static function: icl passes its arguments in eax, st(0)
//				and on the stack.)
//
//	NEAR:		Same size. Retail keeps nearZ as a double (fstpl, fsubl,
//				fmull) and has a dead fldl/fstp.
// Also tried: -farZ * nearZ without parentheses, -(farZ * nearZ), w and h
// as floats.
// ----------------------------------------------------------------------- //

static void d3d_SetupPerspectiveMatrix(DMatrix *pMatrix, float nearZ, float farZ)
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
//	ROUTINE:	d3d_SetupSkyStuff   [0x1000cea0]
//
//	PURPOSE:	Finds the sky view position: the place of the camera in
//				the world box, mapped into the sky box.
//
//	NEAR:		Same size (224 bytes), 50 against 52 instructions; the
//				x87 order is different.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
void d3d_SetupSkyStuff()
{
	DVector p;

	if(g_pSceneDesc->m_DrawMode == 1)
	{
		p.x = (g_ViewParams.m_Pos.x - g_pWorldBsp->m_MinBox.x) / (g_pWorldBsp->m_MaxBox.x - g_pWorldBsp->m_MinBox.x);
		p.y = (g_ViewParams.m_Pos.y - g_pWorldBsp->m_MinBox.y) / (g_pWorldBsp->m_MaxBox.y - g_pWorldBsp->m_MinBox.y);
		p.z = (g_ViewParams.m_Pos.z - g_pWorldBsp->m_MinBox.z) / (g_pWorldBsp->m_MaxBox.z - g_pWorldBsp->m_MinBox.z);
	}
	else
	{
		p.z = p.y = p.x = 0.5f;
	}

	p.x = g_pSceneDesc->m_SkyViewMin.x + (g_pSceneDesc->m_SkyViewMax.x - g_pSceneDesc->m_SkyViewMin.x) * p.x;
	p.y = g_pSceneDesc->m_SkyViewMin.y + (g_pSceneDesc->m_SkyViewMax.y - g_pSceneDesc->m_SkyViewMin.y) * p.y;
	p.z = g_pSceneDesc->m_SkyViewMin.z + (g_pSceneDesc->m_SkyViewMax.z - g_pSceneDesc->m_SkyViewMin.z) * p.z;
	VEC_COPY(g_ViewParams.m_SkyViewPos, p);
}
#else
void d3d_SetupSkyStuff()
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
		px = py = pz = 0.5f;
	}

	g_ViewParams.m_SkyViewPos.x = g_pSceneDesc->m_SkyViewMin.x + (g_pSceneDesc->m_SkyViewMax.x - g_pSceneDesc->m_SkyViewMin.x) * px;
	g_ViewParams.m_SkyViewPos.y = g_pSceneDesc->m_SkyViewMin.y + (g_pSceneDesc->m_SkyViewMax.y - g_pSceneDesc->m_SkyViewMin.y) * py;
	g_ViewParams.m_SkyViewPos.z = g_pSceneDesc->m_SkyViewMin.z + (g_pSceneDesc->m_SkyViewMax.z - g_pSceneDesc->m_SkyViewMin.z) * pz;
}
#endif


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_NodeFilter   [0x1000cf80]
//
//	PURPOSE:	Returns TRUE if a part of the box of the node is in front of
//				all the clip planes.
//
//	NEAR:		352 against 356 bytes. Retail does "fld corner; fmul st(1)"
//				in the dot product, we do "fld st(0); fmul corner".
// Also tried: corner * normal, the Dot member both ways.
// ----------------------------------------------------------------------- //

int d3d_NodeFilter(VisNode *pNode)
{
	DVector vCorners[8], *pCorners;
	DPlane *pPlane;
	int iPlane, i;

	pCorners = vCorners;

	pCorners[0].x = pNode->m_vCenter.x + pNode->m_vHalfDims.x; pCorners[0].y = pNode->m_vCenter.y + pNode->m_vHalfDims.y; pCorners[0].z = pNode->m_vCenter.z + pNode->m_vHalfDims.z;
	pCorners[1].x = pNode->m_vCenter.x + pNode->m_vHalfDims.x; pCorners[1].y = pNode->m_vCenter.y - pNode->m_vHalfDims.y; pCorners[1].z = pNode->m_vCenter.z + pNode->m_vHalfDims.z;
	pCorners[2].x = pNode->m_vCenter.x - pNode->m_vHalfDims.x; pCorners[2].y = pNode->m_vCenter.y + pNode->m_vHalfDims.y; pCorners[2].z = pNode->m_vCenter.z + pNode->m_vHalfDims.z;
	pCorners[3].x = pNode->m_vCenter.x - pNode->m_vHalfDims.x; pCorners[3].y = pNode->m_vCenter.y - pNode->m_vHalfDims.y; pCorners[3].z = pNode->m_vCenter.z + pNode->m_vHalfDims.z;
	pCorners[4].x = pNode->m_vCenter.x + pNode->m_vHalfDims.x; pCorners[4].y = pNode->m_vCenter.y + pNode->m_vHalfDims.y; pCorners[4].z = pNode->m_vCenter.z - pNode->m_vHalfDims.z;
	pCorners[5].x = pNode->m_vCenter.x + pNode->m_vHalfDims.x; pCorners[5].y = pNode->m_vCenter.y - pNode->m_vHalfDims.y; pCorners[5].z = pNode->m_vCenter.z - pNode->m_vHalfDims.z;
	pCorners[6].x = pNode->m_vCenter.x - pNode->m_vHalfDims.x; pCorners[6].y = pNode->m_vCenter.y + pNode->m_vHalfDims.y; pCorners[6].z = pNode->m_vCenter.z - pNode->m_vHalfDims.z;
	pCorners[7].x = pNode->m_vCenter.x - pNode->m_vHalfDims.x; pCorners[7].y = pNode->m_vCenter.y - pNode->m_vHalfDims.y; pCorners[7].z = pNode->m_vCenter.z - pNode->m_vHalfDims.z;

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
//	ROUTINE:	d3d_SetupProjectionTerms   [0x1000d0e0]
//
//	PURPOSE:	Copies the terms of the device-times-projection matrix
//				that are not zero, for the vertex transforms.
// ----------------------------------------------------------------------- //

void d3d_SetupProjectionTerms(ViewParams *pParams)
{
	pParams->m_fProjX = pParams->m_DeviceTimesProjection.m[0][0];
	pParams->m_fProjXZ = pParams->m_DeviceTimesProjection.m[0][2];
	pParams->m_fProjY = pParams->m_DeviceTimesProjection.m[1][1];
	pParams->m_fProjYZ = pParams->m_DeviceTimesProjection.m[1][2];
	pParams->m_fProjZ = pParams->m_DeviceTimesProjection.m[2][2];
	pParams->m_fProjZW = pParams->m_DeviceTimesProjection.m[2][3];
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FreeWorldBankList   [0x1000d130]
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

void d3d_FreeWorldBankList()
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
//	ROUTINE:	d3d_TermWorldBanks   [0x1000d190]
// ----------------------------------------------------------------------- //

void d3d_TermWorldBanks()
{
	sb_Term(&g_LightLinkBank);
	sb_Term(&g_LitPolyBank);
	sb_Term(&g_WorldBank12);
}


// The globals after the banks. The DVector constructor gives the dynamic
// initializer at 0x1000d1c0 here, between the bank functions.

extern "C"
{
	DVector			g_10045a0c;			// 0x10045a0c: SceneDesc +0x38
	DVector			g_10045a00;			// 0x10045a00: SceneDesc +0x44
}
DVector			g_vLightScale;			// 0x100459f4: SceneDesc +0x50
extern "C"
{
	DVector			g_100459e8;
	float			g_100459e4, g_100459e0, g_100459dc;
}
DWORD			g_LMColor;				// 0x100459d8
BYTE			g_CurObjectAlpha;		// 0x100459d4
DWORD			g_nWorldPoliesDrawn;	// 0x100459d0
DWORD			g_nWorldPoliesProcessed;	// 0x100459cc
extern "C"
{
	DWORD			g_100459c8;
}
DWORD			g_nModelTrisDrawn;		// 0x100459c4
DWORD			g_nParticlesDrawn;		// 0x100459c0
DWORD			g_nLightTests;			// 0x100459bc
DWORD			g_nClipTests;			// 0x100459b8
DWORD			g_nLeavesVisible;		// 0x100459b4
DWORD			g_nSkyPortals;			// 0x100459b0
DWORD			g_nSkyPolies;			// 0x100459ac
DWORD			g_nTrianglesDrawn;		// 0x100459a8
float			g_fFillArea;			// 0x100459a4: the triangle area drawn
DWORD			g_nTextureUploadSaves;	// 0x100459a0
DWORD			g_nLitPoliesUploaded;	// 0x1004599c
LTObject		*g_DynamicLights[40];	// 0x100458fc
DWORD			g_nDynamicLights;		// 0x100458f8
DWORD			g_nTextureBinds;		// 0x100458f4
DWORD			g_nTextureUploads;		// 0x100458f0
DWORD			g_nLightPolysRejected;	// 0x100458ec
Leaf			*g_pViewLeaf;			// 0x100458e8: the leaf of the eye
ViewParams		g_ViewParams;			// 0x1004551c
ClipVert		*g_pClipScratch;		// 0x10045518: the second argument of d3d_InitFrame
DWORD			g_ClipFlags;			// 0x10045514: the clip flags
BYTE			g_10045510;				// 0x10045510: the fog value at the eye


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitWorldBanks   [0x1000d1d0]
// ----------------------------------------------------------------------- //

void d3d_InitWorldBanks()
{
	sb_Init2(&g_LightLinkBank, 8, 64, 64);
	sb_Init2(&g_LitPolyBank, 8, 64, 64);
	sb_Init2(&g_WorldBank12, 12, 512, 2048);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ClearWorldBankList   [0x1000d220]
// ----------------------------------------------------------------------- //

void d3d_ClearWorldBankList()
{
	g_LitPolys = NULL;
}



// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ResetBspFrameCodes (inline, no retail address)
//
//	PURPOSE:	Sets the frame codes of a BSP to zero. d3d_InitFrame uses
//				it when the frame code of the world goes past 0xFFFF.
// ----------------------------------------------------------------------- //

__inline void d3d_ResetBspFrameCodes(WorldBsp *pBsp)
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


#ifdef BLOOD2
// Finds the leaf of a point: the last leaf on the path from the root.
inline Leaf* d3d_FindLeaf(WorldNode *pNode, DVector *pPos)
{
	void *pLeaf;
	DPlane *pPlane;

	pLeaf = NULL;
	for(;;)
	{
		if(pNode->m_Flags & 3)
			return((Leaf*)pLeaf);
		if(pNode->m_pLeaf)
			pLeaf = pNode->m_pLeaf;

		pPlane = pNode->m_pPlane;
		pNode = pNode->m_Sides[(VEC_DOT(*pPos, pPlane->m_Normal) - pPlane->m_Dist) >= -0.0001f];
	}
}
#endif


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitFrame   [0x1000d230]
//
//	PURPOSE:	Sets up the frame: the console variables, the world
//				pointers, the frame codes, the fog value, the colors, the
//				frame counters, the leaf of the eye and the view.
//
//	NEAR:		The fog block (the light table sample) has a different
//				x87 order and different stack slots.
// ----------------------------------------------------------------------- //

int d3d_InitFrame(SceneDesc *pDesc, void *pClipScratch)
{
	WORD fpuControl;
	WorldObj *pWorld;
	DWORD i;
	RenderWorld *pTable;
	DVector vLocal, vInv;
	int iPos[3];
#ifdef BLOOD2
	float c[8], cY[2], cX[2], val;
	DWORD yStride;
#else
	float c000, c100, c010, c110, c001, c101, c011, c111, val;
#endif
	BYTE *pData;
#ifndef BLOOD2
	WorldNode *pNode;
	void *pLeaf;
	DPlane *pPlane;
#endif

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
#ifdef BLOOD2
	g_pClipScratch = (ClipVert*)pClipScratch;
	g_pSceneDesc = pDesc;

	pWorld = pDesc->m_pWorld;
#else
	g_pSceneDesc = pDesc;
	g_pClipScratch = (ClipVert*)pClipScratch;
#endif
	if(pDesc->m_DrawMode == 1)
	{
#ifndef BLOOD2
		pWorld = pDesc->m_pWorld;
#endif
		if(!pWorld)
			return(0);

		g_pRenderWorld = pWorld->m_pWorldData;
#ifdef BLOOD2
		g_pWorldBsp = g_pRenderWorld->m_pBsp;
		g_pMainWorld = pWorld;
#else
		g_pMainWorld = pWorld;
		g_pWorldBsp = g_pRenderWorld->m_pBsp;
#endif
		if((DWORD)g_pWorldBsp->m_pRootNode < 0)
			return(0);

		g_CurFrameCode = pWorld->m_FrameCode;
		if(pWorld->m_FrameCode == 0xFFFF)
		{
			pWorld->m_FrameCode = 1;

			d3d_ResetBspFrameCodes(g_pRenderWorld->m_pBsp);
			for(i=0; i < g_pRenderWorld->m_nModels; i++)
				d3d_ResetBspFrameCodes(g_pRenderWorld->m_Models[i]->m_pBsp);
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

	// The fog value at the eye.
	if(g_CV_CoolFog)
	{
		pTable = g_pRenderWorld;

		vLocal.x = pDesc->m_Pos.x - pTable->m_Origin.x;
		vLocal.y = pDesc->m_Pos.y - pTable->m_Origin.y;
		vLocal.z = pDesc->m_Pos.z - pTable->m_Origin.z;
		vLocal.x *= 0.0025f;
		vLocal.y *= 0.0025f;
		vLocal.z *= 0.0025f;

		iPos[0] = (int)vLocal.x;
		iPos[1] = (int)vLocal.y;
		iPos[2] = (int)vLocal.z;

		vLocal.x = vLocal.x - (float)floor(vLocal.x);
		vLocal.y = vLocal.y - (float)floor(vLocal.y);
		vLocal.z = vLocal.z - (float)floor(vLocal.z);
		vInv.x = 1.0f - vLocal.x;
		vInv.y = 1.0f - vLocal.y;
		vInv.z = 1.0f - vLocal.z;

		pData = &pTable->m_pData[iPos[2]*pTable->m_ZStride + iPos[1]*pTable->m_YStride + iPos[0]];

#ifdef BLOOD2
		// Blood II: the same blend with the order of d3d_GetLightGridColor
		// (along y, then x, then z).
		yStride = pTable->m_YStride;
		c[0] = pData[yStride];
		c[2] = pData[0];
		c[3] = pData[1];
		c[1] = pData[yStride + 1];
		pData += pTable->m_ZStride;
		c[4] = pData[yStride];
		c[6] = pData[0];
		c[7] = pData[1];
		c[5] = pData[yStride + 1];

		cY[0] = vLocal.y*c[0] + vInv.y*c[2];
		cY[1] = vLocal.y*c[1] + vInv.y*c[3];
		cX[0] = vLocal.x*cY[1] + vInv.x*cY[0];
		cY[0] = vLocal.y*c[4] + vInv.y*c[6];
		cY[1] = vLocal.y*c[5] + vInv.y*c[7];
		cX[1] = vLocal.x*cY[1] + vInv.x*cY[0];
		val = vLocal.z*cX[1] + vInv.z*cX[0];
#else
		c000 = pData[0];
		c100 = pData[1];
		c010 = pData[pTable->m_YStride];
		c110 = pData[pTable->m_YStride + 1];
		c001 = pData[pTable->m_ZStride];
		c101 = pData[pTable->m_ZStride + 1];
		c011 = pData[pTable->m_ZStride + pTable->m_YStride];
		c111 = pData[pTable->m_ZStride + pTable->m_YStride + 1];

		val = ((c000*vInv.x + c100*vLocal.x)*vInv.y + (c010*vInv.x + c110*vLocal.x)*vLocal.y)*vInv.z +
			((c001*vInv.x + c101*vLocal.x)*vInv.y + (c011*vInv.x + c111*vLocal.x)*vLocal.y)*vLocal.z;
#endif

		// Retail reads the byte into al and uses all of eax (the
		// compiler does not clear the high bits).
		g_10045510 = (BYTE)((255 - (BYTE)(int)val) / 4);
	}

	g_ClipFlags = 0x3f;

#ifdef BLOOD2
	VEC_COPY(g_10045a0c, pDesc->m_Color38);
	VEC_COPY(g_10045a00, pDesc->m_Color44);
	VEC_COPY(g_vLightScale, pDesc->m_FogColor);
	g_100459e8.x = g_vLightScale.x * 255.0f;
	g_100459e8.y = g_vLightScale.y * 255.0f;
	g_100459e8.z = g_vLightScale.z * 255.0f;
	g_100459dc = g_vLightScale.x * (1.0f / 255.0f);
	g_100459e0 = g_vLightScale.y * (1.0f / 255.0f);
	g_100459e4 = g_vLightScale.z * (1.0f / 255.0f);
#else
	g_10045a0c = pDesc->m_Color38;
	g_10045a00 = pDesc->m_Color44;
	g_vLightScale.x = pDesc->m_FogColor.x;
	g_vLightScale.y = pDesc->m_FogColor.y;
	g_vLightScale.z = pDesc->m_FogColor.z;
	g_100459dc = pDesc->m_FogColor.x * (1.0f / 255.0f);
	g_100459e0 = pDesc->m_FogColor.y * (1.0f / 255.0f);
	g_100459e4 = pDesc->m_FogColor.z * (1.0f / 255.0f);
	g_100459e8.x = pDesc->m_FogColor.x * 255.0f;
	g_100459e8.y = pDesc->m_FogColor.y * 255.0f;
	g_100459e8.z = pDesc->m_FogColor.z * 255.0f;
#endif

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
	g_100459c8 = 0;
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
#ifdef BLOOD2
	if(g_pWorldBsp)
	{
		if(!g_CV_LockPVS)
			g_pViewLeaf = d3d_FindLeaf(g_pWorldBsp->m_pRootNode, &pDesc->m_Pos);
	}
	else
	{
		g_pViewLeaf = NULL;
	}
#else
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
#endif

#ifdef BLOOD2
	d3d_InitFrustum(&g_ViewParams, 1.0f, 1.0f, 1.0f,
#else
	d3d_InitFrustum(&g_ViewParams, DVector(1.0f, 1.0f, 1.0f),
#endif
		pDesc->m_xFov, pDesc->m_yFov, 7.0f, pDesc->m_FarZ,
		(float)pDesc->m_Rect[0], (float)pDesc->m_Rect[1],
		(float)pDesc->m_Rect[2] - 0.1f, (float)pDesc->m_Rect[3] - 0.1f,
		&pDesc->m_Pos, &pDesc->m_Rotation);
	return(1);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitViewParams   [0x1000daf0]
//
//	PURPOSE:	Sets up the view: the screen rectangle, the world-to-camera,
//				projection and device transforms, the far corners of the
//				frustum and its clip planes in camera and world space.
//
//	NOTE:		RETAIL BUG: the projection uses the far Z of g_ViewParams,
//				not the far Z of the view in pParams. A view that is not
//				g_ViewParams gets the far plane of the last frame.
//
//	The view box uses the SDK names (m_COP, m_WindowSize): an operand
//	with an array index changes the operand order of the unoptimized
//	code. The order of the operands in FovXScale, xFarZ, rightX and
//	topY is thus necessary.
// ----------------------------------------------------------------------- //

#pragma optimize("", off)
int d3d_InitViewParams(ViewParams *pParams, ViewBox *pViewBox,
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
	d3d_SetupPerspectiveMatrix(&pParams->m_mProjection, pViewBox->m_NearZ, pParams->m_FarZ);
#else
	d3d_SetupPerspectiveMatrix(&pParams->m_mProjection, pViewBox->m_NearZ, g_ViewParams.m_FarZ);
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
	d3d_SetupProjectionTerms(pParams);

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

	d3d_SetupSkyStuff();
	return(1);
}
#pragma optimize("", on)


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_InitFrustum   [0x1000f590]
//
//	PURPOSE:	Makes a view box from the fields of view and sets up the
//				view.
//
//	The constructor of vScale gives the order of the 1.0 stores. The
//	cast to float before the division gives the float 1.0 constant
//	(fdivrs).
// ----------------------------------------------------------------------- //

int d3d_InitFrustum(ViewParams *pParams, FRUSTUM_UNUSED,
	float xFov, float yFov, float nearZ, float farZ,
	float screenMinX, float screenMinY, float screenMaxX, float screenMaxY,
	DVector *pPos, DRotation *pRot)
{
	ViewBox box;
	DVector vScale(1.0f, 1.0f, 1.0f);
	double xTemp, yTemp;

	box.m_NearZ = nearZ;
	box.m_FarZ = farZ;

	xTemp = 1.5707963f - xFov * 0.5f;
	yTemp = 1.5707963f - yFov * 0.5f;

	box.m_WindowSize[0] = 1.0f / (float)(sin(xTemp) / cos(xTemp));
	box.m_WindowSize[1] = 1.0f / (float)(sin(yTemp) / cos(yTemp));

	box.m_COP.x = 0.0f;
	box.m_COP.y = 0.0f;
	box.m_COP.z = 1.0f;

	d3d_InitViewParams(pParams, &box, screenMinX, screenMinY, screenMaxX, screenMaxY, pPos, pRot, &vScale);
	return(1);
}
