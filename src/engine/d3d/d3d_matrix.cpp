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
// Written: MatVMul_3x3, MatVMul_InPlace_3x3, d3d_Floor.


// Includes...

#include <math.h>


// The SDK types (basetypes_de.h, matrix_ops.h), as d3d.ren uses them.

typedef struct
{
	float m[4][4];
} DMatrix;

struct DVector
{
	float x, y, z;
};


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_Floor   [0x10009390]
// ----------------------------------------------------------------------- //

float d3d_Floor(float val)
{
	return((float)floor(val));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	MatVMul_3x3   [0x10009610]
//
//	PURPOSE:	Matrix multiply with the upper left 3x3.
// ----------------------------------------------------------------------- //

void MatVMul_3x3(DVector *pDest, DMatrix *pMat, DVector *pSrc)
{
	pDest->x = pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z;
	pDest->y = pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z;
	pDest->z = pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	MatVMul_InPlace_3x3   [0x10009ef0]
// ----------------------------------------------------------------------- //

void MatVMul_InPlace_3x3(DMatrix *pMat, DVector *pSrc)
{
	DVector temp;

	MatVMul_3x3(&temp, pMat, pSrc);
	pSrc->x = temp.x;
	pSrc->y = temp.y;
	pSrc->z = temp.z;
}
