// d3d_matrix.cpp -- matrix helpers. PARTLY WRITTEN.
//
// d3d.ren 0x10009390 .. 0x10009f30: 5 functions, 2976 bytes.
//
// Matrix helpers: a floor wrapper, MatMul, MatVMul_3x3, the light
// grid sample 0x10009670 and MatVMul_InPlace.
//
// Evidence: Small float functions between two initializer-ended files.
// The pool and the call graph do not join them to the files next to them.
//
// Related source: PH d3d_matrix.cpp
//
// Functions (retail address, size, probable name):
//   0x10009390    32  floor wrapper (?)
//   0x100093b0   608  MatMul
//   0x10009610    96  MatVMul_3x3
//   0x10009670  2176  ?
//   0x10009ef0    64  MatVMul_InPlace_3x3
//
// The code of MatMul, MatVMul_3x3 and MatVMul_InPlace_3x3 is the code of
// the SDK's matrix_ops.h (__inline functions there). Here they are real
// functions: the other files call them (MatMul has 13 calls). In a test,
// icl 2.4 /O1 puts an __inline function that it does not inline after the
// dynamic initializer of the object that uses it; no object before
// 0x10009390 calls these functions, so this is a file of its own. Thus
// the files of d3d.ren do not include the SDK's matrix_ops.h (or they
// include a different version of it). The types here are local until
// integration.
//
// Written: all five.


// Includes...

#include <math.h>


// The SDK types (basetypes_de.h, matrix_ops.h), as d3d.ren uses them.

typedef struct
{
	float m[4][4];
} DMatrix;

template<class T> class _CVector
{
public:
	_CVector() {}

	float x, y, z;
};

#define DVector _CVector<float>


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


// Functions...

// The out-of-line copies of these __inline functions (COMDATs) are
// first in link order here, thus the linker keeps them. icl puts the
// "extern __inline" copies after the other functions of the object, in
// the reverse order of definition. The definitions are thus in the
// reverse order of the retail addresses.

float	d3d_Floor(float val);											// 0x10009390
void	MatMul(DMatrix *pDest, DMatrix *pMat1, DMatrix *pMat2);		// 0x100093b0
void	MatVMul_3x3(DVector *pDest, DMatrix *pMat, DVector *pSrc);		// 0x10009610

// ----------------------------------------------------------------------- //
//	ROUTINE:	MatVMul_InPlace_3x3   [0x10009ef0]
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
//	ROUTINE:	d3d_GetLightGridColor   [0x10009670]
//
//	PURPOSE:	Gets the light of the world's light grid at a point: the
//				eight cells around it, blended along y, then x, then z.
//				pColor gets b, g, r (3 bytes).
//
//	NEAR:		2192 bytes (retail 2176). The start, the clamps and the floor
//				calls are identical. The vInv code and the blend that follows
//				have a different x87 schedule (operand order and spills of the
//				v.y products). The term order, the order of vInv and four
//				separate y blends do not change it. The cell index order
//				(z, y, x) makes the index code as retail.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
// Blood II 0x1000fde0 (2,060 bytes): all the instructions are the same.
// Only the stack slots of vInv and vColor are exchanged (8 instructions).
extern __inline void d3d_GetLightGridColor(LightGridInfo *pGrid, DVector *pPos, DVector *pColorOut)
{
	int iCell[3];
	DVector v;
	DVector vSample[8];
	DVector vY[2], vX[2];
	DVector vColor;
	DVector vInv;
	LightGridSample *pCell;
	unsigned char *pColor;

	pColor = (unsigned char*)pColorOut;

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

	v.x -= d3d_Floor(v.x);
	v.y -= d3d_Floor(v.y);
	v.z -= d3d_Floor(v.z);

	vInv.x = 1.0f - v.x;
	vInv.y = 1.0f - v.y;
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

	vY[0].x = v.y * vSample[0].x + vInv.y * vSample[2].x;
	vY[0].y = v.y * vSample[0].y + vInv.y * vSample[2].y;
	vY[0].z = v.y * vSample[0].z + vInv.y * vSample[2].z;

	vY[1].x = v.y * vSample[1].x + vInv.y * vSample[3].x;
	vY[1].y = v.y * vSample[1].y + vInv.y * vSample[3].y;
	vY[1].z = v.y * vSample[1].z + vInv.y * vSample[3].z;

	vX[0].x = v.x * vY[1].x + vInv.x * vY[0].x;
	vX[0].y = v.x * vY[1].y + vInv.x * vY[0].y;
	vX[0].z = v.x * vY[1].z + vInv.x * vY[0].z;

	vY[0].x = v.y * vSample[4].x + vInv.y * vSample[6].x;
	vY[0].y = v.y * vSample[4].y + vInv.y * vSample[6].y;
	vY[0].z = v.y * vSample[4].z + vInv.y * vSample[6].z;

	vY[1].x = v.y * vSample[5].x + vInv.y * vSample[7].x;
	vY[1].y = v.y * vSample[5].y + vInv.y * vSample[7].y;
	vY[1].z = v.y * vSample[5].z + vInv.y * vSample[7].z;

	vX[1].x = v.x * vY[1].x + vInv.x * vY[0].x;
	vX[1].y = v.x * vY[1].y + vInv.x * vY[0].y;
	vX[1].z = v.x * vY[1].z + vInv.x * vY[0].z;

	vColor.x = v.z * vX[1].x + vInv.z * vX[0].x;
	vColor.y = v.z * vX[1].y + vInv.z * vX[0].y;
	vColor.z = v.z * vX[1].z + vInv.z * vX[0].z;

	pColor[2] = (unsigned char)vColor.x;
	pColor[1] = (unsigned char)vColor.y;
	pColor[0] = (unsigned char)vColor.z;
}
#else
extern __inline void d3d_GetLightGridColor(LightGridInfo *pGrid, DVector *pPos, DVector *pColorOut)
{
	int iCell[3];
	DVector v;
	DVector vSample[8];
	DVector vLeft, vRight, vNear, vFar;
	DVector vInv;
	DVector vColor;
	LightGridSample *pCell;
	unsigned char *pColor;

	pColor = (unsigned char*)pColorOut;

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

	v.x -= d3d_Floor(v.x);
	v.y -= d3d_Floor(v.y);
	v.z -= d3d_Floor(v.z);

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
#endif

// ----------------------------------------------------------------------- //
//	ROUTINE:	MatVMul_3x3   [0x10009610]
//
//	PURPOSE:	Matrix multiply with the upper left 3x3.
// ----------------------------------------------------------------------- //

extern __inline void MatVMul_3x3(DVector *pDest, DMatrix *pMat, DVector *pSrc)
{
	pDest->x = pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z;
	pDest->y = pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z;
	pDest->z = pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z;
}

// ----------------------------------------------------------------------- //
//	ROUTINE:	MatMul   [0x100093b0]
//
//	PURPOSE:	pDest = pMat1 * pMat2.
// ----------------------------------------------------------------------- //

extern __inline void MatMul(DMatrix *pDest, DMatrix *pMat1, DMatrix *pMat2)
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
//	ROUTINE:	d3d_Floor   [0x10009390]
// ----------------------------------------------------------------------- //

extern __inline float d3d_Floor(float val)
{
	return((float)floor(val));
}
