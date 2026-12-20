//------------------------------------------------------------------
//
//	FILE	  : geomroutines.cpp
//
//	PURPOSE	  : Geometry helpers: the matrix of a position, a rotation
//              and a scale.
//
//	CREATED	  : For the Shogo engine decompilation.
//
//	NOTE	  : In both binaries. Client.exe 0x425f00..0x4260db,
//              server.dll 0x1000e210..0x1000e2f0. The name of the file
//              and of gr_SetupTransformation are from LithTech 3.x
//              (shared/src/geomroutines.cpp). The link order puts this
//              file between game_serialize.cpp and huffman.cpp.
//
//              Client.exe expands quat_ConvertToMatrix and Mat_Identity
//              in gr_SetupTransformation. Server.dll calls them: its
//              Mat_Identity (matrix_ops.h) is the COMDAT at 0x1000e29d
//              (this file is its first user); its quat_ConvertToMatrix
//              is the copy of de_objects.cpp (0x100084dc).
//
//              The .data of this file is the header copy of the
//              quaternion table {1, 2, 0} (Client 0x48323c, server
//              0x1004776c), as in each file that includes the header.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "matrix_ops.h"
#include "geomroutines.h"


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Makes the matrix that scales, then rotates, then moves. Each of
// pPos, pRot and pScale can be NULL. Client 0x425f00, server 0x1000e210.
void gr_SetupTransformation(DVector *pPos, DRotation *pRot, DVector *pScale, DMatrix *pMat)
{
	if (pRot)
	{
		quat_ConvertToMatrix((float*)pRot, pMat->m);
	}
	else
	{
		Mat_Identity(pMat);
	}

	if (pScale)
	{
		pMat->m[0][0] *= pScale->x;
		pMat->m[1][0] *= pScale->x;
		pMat->m[2][0] *= pScale->x;

		pMat->m[0][1] *= pScale->y;
		pMat->m[1][1] *= pScale->y;
		pMat->m[2][1] *= pScale->y;

		pMat->m[0][2] *= pScale->z;
		pMat->m[1][2] *= pScale->z;
		pMat->m[2][2] *= pScale->z;
	}

	if (pPos)
	{
		pMat->m[0][3] = pPos->x;
		pMat->m[1][3] = pPos->y;
		pMat->m[2][3] = pPos->z;
	}
}
