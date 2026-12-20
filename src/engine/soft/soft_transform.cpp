// soft_transform.cpp -- the quaternion to matrix conversion (the name of
// the file is not known).
//
// soft.ren 0x100095a0 .. 0x100096a0: 1 function, 256 bytes.
//
// Evidence: 0x100095a0 is a second copy of quat_ConvertToMatrix, not
// inline (modelanim.cpp has the first copy, 0x100083e0). It has its own
// .data1 pool (0x10063c40 .. 0x10063ccf, a new 16-byte block). Most
// entries of that pool have no reference (100000.0, -100000.0, 0.005,
// 16384.0, 0.814 ...): the linker removed the other functions of this
// object. Only 2.0 (0x10063c98) and 1.0 (0x10063c9c) are used. The only
// caller is 0x1001ad92 (drawpolygrid.cpp). d3d.ren has the same
// function, not inline, in texstage.cpp with d3d_SetupTransform; the
// 100000.0 tests of the pool agree with d3d_SetupTransform.
//
// The pool of this file is not the same as retail: the entries of the
// removed functions are not here.
//
// Related source: d3d.ren texstage.cpp; NOLF ltquatbase.cpp
//
// Functions (retail address, size, name):
//   0x100095a0   256  quat_ConvertToMatrix


// Includes...

#include <windows.h>


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	quat_ConvertToMatrix   [0x100095a0]
//
//	PURPOSE:	Makes a rotation matrix from a quaternion (x, y, z, w).
// ----------------------------------------------------------------------- //

void quat_ConvertToMatrix(float *pQuat, float mat[4][4])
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
