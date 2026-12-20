// modelanim.cpp -- the model animation: node transforms and vertex
// animation.
//
// soft.ren 0x100083e0 .. 0x100095a0: 4 functions, 4544 bytes.
//
// The node transforms of a model: for each node, a slerp between the
// rotations of two key frames and a lerp between their positions, then
// the parent's transform. The vertex animation: a lerp between the
// packed vertex positions of two frames.
//
// Evidence: The function sizes and the code are those of d3d.ren
// modelanim.cpp. The .bss 0x1003ccd0 .. 0x1003cd4f is used only here.
// The pool is .data1 0x10063b80 .. 0x10063c3f (the last entries are
// 16384.0 and 1/16384 of soft_SetupNodeTransforms).
//
// The start is 0x100083e0, not 0x10008080: 0x10008080 (a COMDAT member)
// and 0x10008090 (the line intersection, d3d.ren intersect_line.cpp)
// have their own pool (0x10063b50 .. 0x10063b73), so they are a
// different object.
//
// The end is 0x100095a0, not 0x100096a0: 0x100095a0 is a second copy of
// quat_ConvertToMatrix with its own pool (0x10063c40 .. 0x10063ccf, a new
// 16-byte block). Most entries of that pool have no reference (the
// linker removed the other functions of that object), so it is a
// different object. Its caller is 0x1001ad92.
//
// FLAGS: /Qip (with the global /GX /O2 /Qrcd). quat_ConvertToMatrix
// (the COMDAT copy) is first, and TransformNode has a register entry
// (eax, edx, ecx). Without /Qip the order and the entries do not agree.
//
// Related source: d3d.ren modelanim.cpp; NOLF ltquatbase.cpp
//
// Functions (retail address, size, name):
//   0x100083e0   256  quat_ConvertToMatrix (inline, out-of-line copy)
//   0x100084e0  1088  soft_TransformNode (register entry, no stack entry)
//   0x10008920  2800  soft_SetupModelTransforms (the csv row 0x10008d77 is
//                     a label inside it)
//   0x10009410   400  soft_SetupNodeTransforms (the vertex animation)
//
// MatMul is not inline here: the calls go to the copy of common_draw.cpp
// (0x100013d0). acos and sin are inline (fpatan, fsin).


// Includes...

#include <windows.h>
#include <math.h>
#include "../../Shogo/AppHeaders/basetypes_de.h"


// Defined in other files (to headers at integration)

// The model file data (model.h), as this file reads it.

// A key frame of a node (0x1c bytes).
struct NodeKeyFrame
{
	DVector			m_Translation;			// +0x00
	float			m_Quaternion[4];		// +0x0c
};

#define MNODE_SCALE		4

struct ModelNode
{
	BYTE			m_Pad00[0x2e];
	BYTE			m_Flags;				// +0x2e
	BYTE			m_Pad2F[0x34 - 0x2f];
	DWORD			m_nChildren;			// +0x34
};

// The animation of a node (0x34 bytes).
struct AnimNode
{
	ModelNode		*m_pNode;				// +0x00
	BYTE			m_Pad04[0x10 - 0x04];
	DVector			m_Scale;				// +0x10
	DVector			m_Translation;			// +0x1c
	NodeKeyFrame	*m_KeyFrames;			// +0x28
	DWORD			m_Pad2C;
	AnimNode		*m_Children;			// +0x30
};

// The vertices of a node.
struct NodeVerts
{
	BYTE			m_Pad00[0x20];
	WORD			*m_Indices;				// +0x20
	DWORD			m_nVerts;				// +0x24
};

// The vertex animation of a node.
struct NodeVertAnim
{
	NodeVerts		*m_pVerts;				// +0x00
	DWORD			m_Pad04;
	BYTE			*m_Positions;			// +0x08 (3 bytes for each vertex, for each frame)
};

struct ModelAnim
{
	BYTE			m_Pad00[0x14];
	NodeVertAnim	**m_VertAnims;			// +0x14
	BYTE			m_Pad18[0x40 - 0x18];
	AnimNode		m_RootNode;				// +0x40
};

struct ModelVert
{
	DVector			m_Vec;					// +0x00
	BYTE			m_Pad0C[0x1c - 0x0c];
};

struct Model
{
	BYTE			m_Pad00[0x8c];
	DWORD			m_nVertAnimNodes;		// +0x8c
	BYTE			m_Pad90[0x98 - 0x90];
	ModelVert		*m_Verts;				// +0x98
};


// Globals... (.bss is in the reverse order of definition)

// .data 0x10037930: two values (1, 2) with no use in the code. SPLIT.md
// puts them in this object (between the vtables of rast_perspgrad.cpp and
// rast_edge.cpp). The name and type are not known.
DWORD				g_Unused10037930[2] = {1, 2};	// 0x10037930

static NodeKeyFrame	*g_pFromKey;			// 0x1003cce0
static DWORD		g_iToKey;				// 0x1003ccd4
static DWORD		g_iFromKey;				// 0x1003ccd0
static NodeKeyFrame	*g_pToKey;				// 0x1003cce4
static float		g_fPercent;				// 0x1003ccd8


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	quat_ConvertToMatrix   [0x100083e0]
//
//	The matrix is the transpose of the NOLF form (mat[1][0] = xy - wz).
// ----------------------------------------------------------------------- //

__inline void quat_ConvertToMatrix(const float *pQuat, float mat[4][4])
{
	float s, xs, ys, zs, wx, wy, wz, xx, xy, xz, yy, yz, zz;

	s = 2.0f / ((pQuat[0]*pQuat[0]) + (pQuat[1]*pQuat[1]) + (pQuat[2]*pQuat[2]) + (pQuat[3]*pQuat[3]));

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
	mat[1][0] = xy - wz;
	mat[2][0] = xz + wy;

	mat[0][1] = xy + wz;
	mat[1][1] = 1.0f - (xx + zz);
	mat[2][1] = yz - wx;

	mat[0][2] = xz - wy;
	mat[1][2] = yz + wx;
	mat[2][2] = 1.0f - (xx + yy);

	mat[0][3] = mat[1][3] = mat[2][3] = mat[3][0] = mat[3][1] = mat[3][2] = 0.0f;
	mat[3][3] = 1.0f;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	quat_Slerp (inline)
//
//	PURPOSE:	The spherical interpolation between two rotations.
// ----------------------------------------------------------------------- //

__inline void quat_Slerp(float *pDest, float *pQ1, float *pQ2, float t)
{
	float rot1q[4];
	float cosom, sinom;
	double omega, scale0, scale1;
	int i;

	cosom = pQ1[0]*pQ2[0] + pQ1[1]*pQ2[1] + pQ1[2]*pQ2[2] + pQ1[3]*pQ2[3];

	if (cosom < 0.0f)
	{
		cosom = -cosom;
		for (i=0; i < 4; i++)
			rot1q[i] = -pQ2[i];
	}
	else
	{
		for (i=0; i < 4; i++)
			rot1q[i] = pQ2[i];
	}

	if ((1.0 - cosom) > 0.00001f)
	{
		omega = acos(cosom);
		sinom = 1.0f / (float)sin(omega);
		scale0 = sin((1.0 - t) * omega) * sinom;
		scale1 = sin(t * omega) * sinom;
	}
	else
	{
		scale0 = 1.0f - t;
		scale1 = t;
	}

	for (i=0; i < 4; i++)
		pDest[i] = (float)(scale0 * pQ1[i] + scale1 * rot1q[i]);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TransformNode   [0x100084e0]
//
//	PURPOSE:	Makes the transform of a node and of its children.
//				Returns the next free matrix.
// ----------------------------------------------------------------------- //

static __inline DMatrix* soft_TransformNode(AnimNode *pFrom, AnimNode *pTo, DMatrix *pParent, DMatrix *pOut)
{
	static DVector vScale;					// 0x1003cce8
	static DVector vTranslation;			// 0x1003ccf4
	static DMatrix tempMat;					// 0x1003cd00
	static float quat[4];					// 0x1003cd40
	DMatrix mat;
	DMatrix *pNext;
	int i;

	g_pFromKey = &pFrom->m_KeyFrames[g_iFromKey];
	g_pToKey = &pTo->m_KeyFrames[g_iToKey];

	quat_Slerp(quat, g_pFromKey->m_Quaternion, g_pToKey->m_Quaternion, g_fPercent);

	quat_ConvertToMatrix(quat, mat.m);

	mat.m[0][3] = g_pFromKey->m_Translation.x + (g_pToKey->m_Translation.x - g_pFromKey->m_Translation.x) * g_fPercent;
	mat.m[1][3] = g_pFromKey->m_Translation.y + (g_pToKey->m_Translation.y - g_pFromKey->m_Translation.y) * g_fPercent;
	mat.m[2][3] = g_pFromKey->m_Translation.z + (g_pToKey->m_Translation.z - g_pFromKey->m_Translation.z) * g_fPercent;

	MatMul(pOut, pParent, &mat);

	pNext = pOut + 1;
	for (i=0; i < pFrom->m_pNode->m_nChildren; i++)
		pNext = soft_TransformNode(&pFrom->m_Children[i], &pTo->m_Children[i], pOut, pNext);

	if (pFrom->m_pNode->m_Flags & MNODE_SCALE)
	{
		vScale.x = pFrom->m_Scale.x + (pTo->m_Scale.x - pFrom->m_Scale.x) * g_fPercent;
		vScale.y = pFrom->m_Scale.y + (pTo->m_Scale.y - pFrom->m_Scale.y) * g_fPercent;
		vScale.z = pFrom->m_Scale.z + (pTo->m_Scale.z - pFrom->m_Scale.z) * g_fPercent;
		vTranslation.x = pFrom->m_Translation.x + (pTo->m_Translation.x - pFrom->m_Translation.x) * g_fPercent;
		vTranslation.y = pFrom->m_Translation.y + (pTo->m_Translation.y - pFrom->m_Translation.y) * g_fPercent;
		vTranslation.z = pFrom->m_Translation.z + (pTo->m_Translation.z - pFrom->m_Translation.z) * g_fPercent;

		mat.m[0][0] = vScale.x;		mat.m[0][1] = 0.0f;			mat.m[0][2] = 0.0f;			mat.m[0][3] = vTranslation.x;
		mat.m[1][0] = 0.0f;			mat.m[1][1] = vScale.y;		mat.m[1][2] = 0.0f;			mat.m[1][3] = vTranslation.y;
		mat.m[2][0] = 0.0f;			mat.m[2][1] = 0.0f;			mat.m[2][2] = vScale.z;		mat.m[2][3] = vTranslation.z;
		mat.m[3][0] = 0.0f;			mat.m[3][1] = 0.0f;			mat.m[3][2] = 0.0f;			mat.m[3][3] = 1.0f;

		tempMat = *pOut;
		MatMul(pOut, &tempMat, &mat);
	}

	return(pNext);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SetupModelTransforms   [0x10008920]
//
//	PURPOSE:	Makes the transforms of all the nodes of a model, between
//				key frame iFromKey of pFromAnim and key frame iToKey of
//				pToAnim.
//
//	The callers (drawmodel.cpp, drawmodelshadows.cpp) give
//	ModelInstance +0x20 (pFromAnim), +0x30 (pToAnim), +0x2c (iFromKey),
//	+0x3c (iToKey) and +0x40 (fPercent).
//
//	NEAR: same size (2800 bytes), 781 vs 786 instructions. The inline
//		copy of soft_TransformNode has a different FPU schedule: the
//		operands of fmul are in the opposite order (ours loads the stack
//		matrix, retail loads the key frame), and the slerp stores of
//		rot1q come later. Tried: MatMul with the operands in the opposite
//		order (local copy, inline), soft_TransformNode as static or
//		__inline (not static).
// ----------------------------------------------------------------------- //

void soft_SetupModelTransforms(Model *pModel, ModelAnim *pFromAnim, ModelAnim *pToAnim,
	DWORD iFromKey, DWORD iToKey, float fPercent, DMatrix *pMat, DMatrix *pNodes)
{
	g_iFromKey = iFromKey;
	g_iToKey = iToKey;
	g_fPercent = fPercent;

	soft_TransformNode(&pFromAnim->m_RootNode, &pToAnim->m_RootNode, pMat, pNodes);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SetupNodeTransforms   [0x10009410]
//
//	PURPOSE:	The vertex animation: puts the positions of each vertex,
//				between frame iFromFrame of pFromAnim and frame iToFrame of
//				pToAnim, into the model's vertices.
//
//	The callers give the same ModelInstance fields as for
//	soft_SetupModelTransforms.
//
//	NEAR: 336 vs 400. Retail keeps pos[0..2] in registers in the
//		loop and writes them to the array only at the end of each node
//		(it also loads them at the start). Ours writes pos[] in each
//		vertex. Tried: int pos[], unsigned pos[], pos[] in the loops,
//		static pos[], pos[] through a pointer, int percent, the stores
//		through pModel->m_Verts[*pIndex], a scale local, pos / 16384.0f,
//		a struct for pos (icl then keeps no memory copy), a for loop with
//		an index for the vertices.
// ----------------------------------------------------------------------- //

void soft_SetupNodeTransforms(Model *pModel, ModelAnim *pFromAnim, ModelAnim *pToAnim,
	DWORD iFromFrame, DWORD iToFrame, float fPercent)
{
	NodeVertAnim *pFrom, *pTo;
	BYTE *pFromPos, *pToPos;
	WORD *pIndex;
	DWORD nVerts;
	long pos[3];
	long percent;
	DWORD i;
	ModelVert *pVert;

	for (i=0; i < pModel->m_nVertAnimNodes; i++)
	{
		percent = (long)(fPercent * 16384.0f);

		pFrom = pFromAnim->m_VertAnims[i];
		pTo = pToAnim->m_VertAnims[i];

		pFromPos = &pFrom->m_Positions[iFromFrame * pFrom->m_pVerts->m_nVerts * 3];
		nVerts = pFrom->m_pVerts->m_nVerts;
		pIndex = pFrom->m_pVerts->m_Indices;
		pToPos = &pTo->m_Positions[iToFrame * pTo->m_pVerts->m_nVerts * 3];

		while (nVerts--)
		{
			pos[0] = (pFromPos[0] << 14) + (pToPos[0] - pFromPos[0]) * percent;
			pos[2] = (pFromPos[2] << 14) + (pToPos[2] - pFromPos[2]) * percent;
			pos[1] = (pFromPos[1] << 14) + (pToPos[1] - pFromPos[1]) * percent;

			pVert = &pModel->m_Verts[*pIndex];
			pVert->m_Vec.x = (float)pos[0] * (1.0f / 16384.0f);
			pVert->m_Vec.y = (float)pos[1] * (1.0f / 16384.0f);
			pVert->m_Vec.z = (float)pos[2] * (1.0f / 16384.0f);

			pFromPos += 3;
			pToPos += 3;
			pIndex++;
		}
	}
}
