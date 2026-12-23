// objlight.cpp -- the light and the fog at a point, for the objects.
//
// d3d.ren 0x1000c8f0 .. 0x1000ce00: 2 functions, 1296 bytes.
//
// The model light from the dynamic lights (0x1000c8f0) and the fog value
// at a point from the light table of the world (0x1000ca20).
//
// Evidence: d3d_GetDynamicLightColor is identical only at /O2 /Qip (fsqrt
// in line); the rest of common_draw.cpp is /O1 /Qip (d3d_InitWorldBanks
// is not identical at /O2). The .data1 pool has zero padding at
// 0x1004a1a8, the end of a TU. Thus this is a TU of its own, compiled
// with /O2 /Qip. The globals that it reads are in common_draw.cpp.
//
// Related source: PH common_draw.cpp
//
// Functions (retail address, size, name):
//   0x1000c8f0   304  d3d_GetDynamicLightColor
//   0x1000ca20   992  d3d_GetFogColor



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
__inline float sqrt(float x) {return sqrtf(x);}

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

int d3d_InitFrustum(ViewParams *pParams, DVector vUnused,
	float xFov, float yFov, float nearZ, float farZ,
	float screenMinX, float screenMinY, float screenMaxX, float screenMaxY,
	DVector *pPos, DRotation *pRot);


// The globals (common_draw.cpp).

#include "common_draw.h"


// Functions...


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetDynamicLightColor   [0x1000c8f0]
//
//	PURPOSE:	Adds the light of the dynamic lights that touch an object.
// ----------------------------------------------------------------------- //

void d3d_GetDynamicLightColor(LTObject *pObj, DVector *pColor)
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
//	ROUTINE:	d3d_GetFogColor   [0x1000ca20]
//
//	PURPOSE:	Gets the fog value at a point from the light table of the
//				world. It writes the value to pColor[3]. Without cool fog
//				it writes 0xff.
//
//	NEAR:		784 vs 992 bytes. The x87 order and the stack slots are
//				different. The retail code keeps the fractions as
//				doubles.
//
//	Blood II (0x10012e60, 818 bytes): all the instructions are the same;
//	9 stack addresses differ. It uses floats and the blend order of
//	d3d_InitFrame (y, x, z).
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
// Without this function, icl does not store vInv as retail does.
inline void d3d_InvVec(DVector *pInv, DVector *pV)
{
	pInv->x = 1.0f - pV->x;
	pInv->y = 1.0f - pV->y;
	pInv->z = 1.0f - pV->z;
}

void d3d_GetFogColor(DVector *pPos, unsigned char *pColor)
{
	RenderWorld *pTable;
	DVector vLocal, vInv;
	int iPos[3];
	float c[8], cY[2], cX[2], val;
	BYTE *pData;

	if(g_CV_CoolFog)
	{
		pTable = g_pRenderWorld;

		vLocal.x = pPos->x - pTable->m_Origin.x;
		vLocal.y = pPos->y - pTable->m_Origin.y;
		vLocal.z = pPos->z - pTable->m_Origin.z;
		vLocal.x *= 0.0025f;
		vLocal.y *= 0.0025f;
		vLocal.z *= 0.0025f;
		iPos[0] = (int)vLocal.x;
		iPos[1] = (int)vLocal.y;
		iPos[2] = (int)vLocal.z;
		vLocal.x = vLocal.x - (float)floor(vLocal.x);
		vLocal.y = vLocal.y - (float)floor(vLocal.y);
		vLocal.z = vLocal.z - (float)floor(vLocal.z);
		d3d_InvVec(&vInv, &vLocal);

		pData = &pTable->m_pData[iPos[2]*pTable->m_ZStride + iPos[1]*pTable->m_YStride + iPos[0]];

		c[0] = pData[pTable->m_YStride];
		c[2] = pData[0];
		c[3] = pData[1];
		c[1] = pData[pTable->m_YStride + 1];
		pData += pTable->m_ZStride;
		c[4] = pData[pTable->m_YStride];
		c[6] = pData[0];
		c[7] = pData[1];
		c[5] = pData[pTable->m_YStride + 1];

		cY[0] = vLocal.y*c[0] + vInv.y*c[2];
		cY[1] = vLocal.y*c[1] + vInv.y*c[3];
		cX[0] = vLocal.x*cY[1] + vInv.x*cY[0];
		cY[0] = vLocal.y*c[4] + vInv.y*c[6];
		cY[1] = vLocal.y*c[5] + vInv.y*c[7];
		cX[1] = vLocal.x*cY[1] + vInv.x*cY[0];
		val = vLocal.z*cX[1] + vInv.z*cX[0];
		pColor[3] = (unsigned char)(int)val;
	}
	else
	{
		pColor[3] = 0xff;
	}
}
#else
void d3d_GetFogColor(DVector *pPos, unsigned char *pColor)
{
	RenderWorld *pTable;
	DVector vLocal, vInv;
	int iPos[3];
	double fX, fY, fZ;
	float c[8];
	float lerpX[2], lerpY[2];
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
		vInv.x = (float)(1.0f - fX);
		vInv.y = (float)(1.0f - fY);
		vInv.z = (float)(1.0f - fZ);

		pData = &pTable->m_pData[iPos[2]*pTable->m_ZStride + iPos[1]*pTable->m_YStride + iPos[0]];

		c[0] = pData[0];
		c[1] = pData[1];
		c[2] = pData[pTable->m_YStride];
		c[3] = pData[pTable->m_YStride + 1];
		c[4] = pData[pTable->m_ZStride];
		c[5] = pData[pTable->m_ZStride + 1];
		c[6] = pData[pTable->m_ZStride + pTable->m_YStride];
		c[7] = pData[pTable->m_ZStride + pTable->m_YStride + 1];

		lerpX[0] = (float)((c[0]*vInv.x + c[1]*fX)*vInv.y + (c[2]*vInv.x + c[3]*fX)*fY);
		lerpX[1] = (float)((c[4]*vInv.x + c[5]*fX)*vInv.y + (c[6]*vInv.x + c[7]*fX)*fY);
		lerpY[0] = lerpX[0]*vInv.z;
		lerpY[1] = (float)(lerpX[1]*fZ);

		pColor[3] = (unsigned char)(int)(lerpY[0] + lerpY[1]);
	}
	else
	{
		pColor[3] = 0xff;
	}
}
#endif // BLOOD2
