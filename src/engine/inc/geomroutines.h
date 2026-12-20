//------------------------------------------------------------------
//
//	FILE	  : geomroutines.h
//
//	PURPOSE	  : The rotation and transform helpers of the engine: the
//              quaternion inline functions (the SDK's ltquatbase.cpp
//              form) and the gr_ functions.
//
//	NOTE	  : The names are from LithTech 3.x. The inline functions
//              have the SDK form (a float pointer and a float[4][4];
//              the operands in the order pQuat[i] * s): with it,
//              Client.exe expands them with the retail order of the
//              FPU instructions. Server.dll does not expand them: its
//              out-of-line copies are quat_ConvertToMatrix (server
//              0x100084dc, after obj_SetupWorldModelTransform) and
//              quat_ConvertFromMatrix (server 0x1000f54f). Client.exe
//              has its own copy of quat_ConvertToMatrix at 0x442020
//              (render.cpp).
//
//------------------------------------------------------------------

#ifndef __GEOMROUTINES_H__
#define __GEOMROUTINES_H__


	#include <math.h>


	// The indices of a quaternion.
	#define QX	0
	#define QY	1
	#define QZ	2
	#define QW	3

	// The table of quat_ConvertFromMatrix. It is static: retail has a
	// copy in the .data of each file that includes it (for example
	// Client 0x483268 impl_common.cpp, 0x4841a4 render.cpp; server
	// 0x10047798).
	static int g_QNext[3] = {QY, QZ, QX};


	// The matrix of a rotation.
	inline void quat_ConvertToMatrix(float *pQuat, float mat[4][4])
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


	// The right, up and forward vectors of a rotation (the 3.x name):
	// the columns of its matrix. Server.dll has its copy at 0x1000ea5e
	// (impl_common.cpp); Client.exe expands it in its callers
	// (render.cpp, impl_common.cpp, soundmgr.cpp CSoundMgr::Update).
	inline void gr_GetRotationVectors(DRotation *pRot, DVector *pRight, DVector *pUp, DVector *pForward)
	{
		DMatrix mat;

		quat_ConvertToMatrix((float*)pRot, mat.m);

		pRight->x = mat.m[0][0];
		pRight->y = mat.m[1][0];
		pRight->z = mat.m[2][0];

		pUp->x = mat.m[0][1];
		pUp->y = mat.m[1][1];
		pUp->z = mat.m[2][1];

		pForward->x = mat.m[0][2];
		pForward->y = mat.m[1][2];
		pForward->z = mat.m[2][2];
	}


	// The rotation of a matrix.
	inline void quat_ConvertFromMatrix(float *pQuat, float mat[4][4])
	{
		float diag, s;
		int i, j, k;

		diag = mat[0][0] + mat[1][1] + mat[2][2] + 1.0f;

		if (diag < 0.00001f)
		{
			i = QX;
			if (mat[QY][QY] > mat[QX][QX])
				i = QY;
			if (mat[QZ][QZ] > mat[i][i])
				i = QZ;

			j = g_QNext[i];
			k = g_QNext[j];

			s = (float)sqrt(mat[i][i] - (mat[j][j] + mat[k][k]) + 1.0f);

			pQuat[i] = s * 0.5f;
			s = 0.5f / s;
			pQuat[QW] = (mat[k][j] - mat[j][k]) * s;
			pQuat[j] = (mat[j][i] + mat[i][j]) * s;
			pQuat[k] = (mat[k][i] + mat[i][k]) * s;
			return;
		}
		else
		{
			s = (float)sqrt(diag);
		}

		pQuat[3] = s * 0.5f;
		s = 0.5f / s;

		pQuat[0] = (mat[2][1] - mat[1][2]) * s;
		pQuat[1] = (mat[0][2] - mat[2][0]) * s;
		pQuat[2] = (mat[1][0] - mat[0][1]) * s;
	}


	// The matrix that scales, then rotates, then moves. Each of pPos,
	// pRot and pScale can be NULL. geomroutines.cpp: Client 0x425f00,
	// server 0x1000e210.
	void gr_SetupTransformation(DVector *pPos, DRotation *pRot, DVector *pScale, DMatrix *pMat);


#endif  // __GEOMROUTINES_H__
