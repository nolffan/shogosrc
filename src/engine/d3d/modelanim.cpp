// modelanim.cpp -- the model animation: node transforms and vertex
// animation.
//
// d3d.ren 0x10030840 .. 0x10031a70: 6 functions, 4656 bytes.
//
// The node transforms of a model: for each node, a slerp between the
// rotations of two key frames and a lerp between their positions, then
// the parent's transform. The vertex animation: a lerp between the
// packed vertex positions of two frames.
//
// Evidence: The .bss 0x10047f20 .. 0x10047f9c is used only here. The name
// is not certain.
//
// FLAGS: This file needs /Qip /O2 (not /O1). /Qip: the recursive node
// function has a register entry (eax, edx, ecx), and the root function
// has an inline copy of it (with acos, sin, quat_ConvertToMatrix and
// MatMul inline). /O2: the alignment padding inside the functions.
//
// Related source: NOLF ltquatbase.cpp (quat_ConvertToMatrix, quat_Slerp).
//
// Functions (retail address, size, name):
//   0x10030840    32  acos(float) (math.h, inline, out-of-line copy) NOT IN OUR OBJECT
//   0x10030860    16  sin(float) (math.h, inline, out-of-line copy) NOT IN OUR OBJECT
//   0x10030870   256  quat_ConvertToMatrix (inline, out-of-line copy) NEAR
//   0x10030970  1120  d3d_TransformNode (register entry, no stack entry)
//   0x10030dd0  2832  d3d_SetupModelTransforms
//   0x100318e0   400  d3d_SetupNodeTransforms (the vertex animation)
//
// MatMul is inline here (matrix_ops.h). The calls that icl does not
// inline go to the copy of d3d_matrix.cpp (0x100093b0): the linker keeps
// one copy of the COMDAT.


// Includes...

#include <windows.h>
#include <math.h>


// Defined in other files (to headers at integration)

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

// matrix_ops.h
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

// The float overloads of acos and sin (retail 0x10030840, 0x10030860).
// Without /Qip, icl makes out-of-line copies of these two functions that
// are the same as retail. With /Qip, icl puts them inline in
// d3d_TransformNode, thus our object does not have these copies. The
// form through acosf and sinf (math.h) gives a TransformNode that is
// nearer to retail than the form with (double) casts.
#ifndef BLOOD2
__inline float acos(float x) {return acosf(x);}
__inline float sin(float x) {return sinf(x);}
#endif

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

static NodeKeyFrame	*g_pFromKey;			// 0x10047f34
static DWORD		g_iToKey;				// 0x10047f30
static DWORD		g_iFromKey;				// 0x10047f2c
static NodeKeyFrame	*g_pToKey;				// 0x10047f28
static float		g_fPercent;				// 0x10047f24


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	quat_ConvertToMatrix   [0x10030870]
//
//	The NOLF form (ltquatbase.cpp: a float[4][4] argument, not a
//	DMatrix pointer), but the matrix is the transpose of the NOLF
//	matrix (mat[1][0] = xy - wz), as in soft.ren. With it, the inline copy in
//	d3d_SetupModelTransforms has the retail x87 order (733 of 838
//	instructions match; with a DMatrix pointer 435).
//
//	NEAR: same size (256 bytes). The FPU schedule differs in 4 places
//	(retail spills a double and loads it again with fldl).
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


#ifdef BLOOD2
// A copy of a matrix, element by element. With a structure copy the order
// of some operands in the MatMul after it is not the retail order.
#define COPY_MATRIX(pDest, pSrc) \
	(pDest)->m[0][0] = (pSrc)->m[0][0]; (pDest)->m[0][1] = (pSrc)->m[0][1]; \
	(pDest)->m[0][2] = (pSrc)->m[0][2]; (pDest)->m[0][3] = (pSrc)->m[0][3]; \
	(pDest)->m[1][0] = (pSrc)->m[1][0]; (pDest)->m[1][1] = (pSrc)->m[1][1]; \
	(pDest)->m[1][2] = (pSrc)->m[1][2]; (pDest)->m[1][3] = (pSrc)->m[1][3]; \
	(pDest)->m[2][0] = (pSrc)->m[2][0]; (pDest)->m[2][1] = (pSrc)->m[2][1]; \
	(pDest)->m[2][2] = (pSrc)->m[2][2]; (pDest)->m[2][3] = (pSrc)->m[2][3]; \
	(pDest)->m[3][0] = (pSrc)->m[3][0]; (pDest)->m[3][1] = (pSrc)->m[3][1]; \
	(pDest)->m[3][2] = (pSrc)->m[3][2]; (pDest)->m[3][3] = (pSrc)->m[3][3];

// ----------------------------------------------------------------------- //
//	ROUTINE:	quat_Slerp (inline)
//
//	PURPOSE:	The slerp between two rotations (Blood II). Its t
//				argument is the value that retail keeps on the stack as a
//				double.
// ----------------------------------------------------------------------- //
__inline void quat_Slerp(float *pDest, const float *pFrom, const float *pTo, float t)
{
	float rot1q[4];
	float cosom, omega, sinom, scale0, scale1;
	int i;

	cosom = pFrom[0]*pTo[0] + pFrom[1]*pTo[1] + pFrom[2]*pTo[2] + pFrom[3]*pTo[3];

	if (cosom < 0.0f)
	{
		cosom = -cosom;
		for (i=0; i < 4; i++)
			rot1q[i] = -pTo[i];
	}
	else
	{
		for (i=0; i < 4; i++)
			rot1q[i] = pTo[i];
	}

	if ((1.0 - cosom) > 0.00001f)
	{
		omega = acos(cosom);
		sinom = sin(omega);
		scale0 = (float)sin((1.0 - t) * omega) / sinom;
		scale1 = (float)sin(t * omega) / sinom;
	}
	else
	{
		scale0 = 1.0f - t;
		scale1 = t;
	}

	for (i=0; i < 4; i++)
		pDest[i] = (float)(scale0 * pFrom[i] + scale1 * rot1q[i]);
}
#endif


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TransformNode   [0x10030970]
//
//	PURPOSE:	Makes the transform of a node and of its children.
//				Returns the next free matrix.
//
//	Blood II: identical (the form under BLOOD2, with quat_Slerp). The
//	note below is for Shogo.
//	NEAR: 1136 vs 1120. Here and in retail, acos(float) and sin(float)
//		are calls (0x10030840, 0x10030860): mcpcom -mIPOPT_trace=8 says
//		"stmt(8) + expr(12) > inline_min_stats(15)" once _sinf is inline
//		in them. Retail also keeps
//		g_pToKey in a register in the loops, and compares cosom with a
//		0.0 that it loads early. Tried: static, not static, __inline
//		(__inline gives the retail shape: the root function gets the
//		inline copy), float/double omega, sinom and cosom, int loop
//		counters, the NOLF quat_Slerp shape, acos/sin through
//		acosf/sinf, the overloads before or after this function, and
//		the flags /Oi-, /Ob2, /Op.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
static __inline DMatrix* d3d_TransformNode(AnimNode *pFrom, AnimNode *pTo, DMatrix *pParent, DMatrix *pOut)
{
	static DVector vScale;					// 0x10047f94
	static DVector vTranslation;			// 0x10047f88
	static DMatrix tempMat;					// 0x10047f48
	static float quat[4];					// 0x10047f38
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
		pNext = d3d_TransformNode(&pFrom->m_Children[i], &pTo->m_Children[i], pOut, pNext);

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

		COPY_MATRIX(&tempMat, pOut);
		MatMul(pOut, &tempMat, &mat);
	}

	return(pNext);
}
#else
static __inline DMatrix* d3d_TransformNode(AnimNode *pFrom, AnimNode *pTo, DMatrix *pParent, DMatrix *pOut)
{
	static DVector vScale;					// 0x10047f94
	static DVector vTranslation;			// 0x10047f88
	static DMatrix tempMat;					// 0x10047f48
	static float quat[4];					// 0x10047f38
	DMatrix mat;
	float rot1q[4];
	float cosom;
	double omega, sinom, scale0, scale1;
	DMatrix *pNext;
	int i;

	g_pFromKey = &pFrom->m_KeyFrames[g_iFromKey];
	g_pToKey = &pTo->m_KeyFrames[g_iToKey];

	// The slerp (quat_Slerp).
	cosom = g_pFromKey->m_Quaternion[0]*g_pToKey->m_Quaternion[0] +
		g_pFromKey->m_Quaternion[1]*g_pToKey->m_Quaternion[1] +
		g_pFromKey->m_Quaternion[2]*g_pToKey->m_Quaternion[2] +
		g_pFromKey->m_Quaternion[3]*g_pToKey->m_Quaternion[3];

	if (cosom < 0.0f)
	{
		cosom = -cosom;
		for (i=0; i < 4; i++)
			rot1q[i] = -g_pToKey->m_Quaternion[i];
	}
	else
	{
		for (i=0; i < 4; i++)
			rot1q[i] = g_pToKey->m_Quaternion[i];
	}

	if ((1.0 - cosom) > 0.00001f)
	{
		omega = acos(cosom);
		sinom = sin((float)omega);
		scale0 = sin((1.0 - g_fPercent) * omega) / sinom;
		scale1 = sin((float)(g_fPercent * omega)) / sinom;
	}
	else
	{
		scale0 = 1.0f - g_fPercent;
		scale1 = g_fPercent;
	}

	for (i=0; i < 4; i++)
		quat[i] = (float)(scale0 * g_pFromKey->m_Quaternion[i] + scale1 * rot1q[i]);

	quat_ConvertToMatrix(quat, mat.m);

	mat.m[0][3] = g_pFromKey->m_Translation.x + (g_pToKey->m_Translation.x - g_pFromKey->m_Translation.x) * g_fPercent;
	mat.m[1][3] = g_pFromKey->m_Translation.y + (g_pToKey->m_Translation.y - g_pFromKey->m_Translation.y) * g_fPercent;
	mat.m[2][3] = g_pFromKey->m_Translation.z + (g_pToKey->m_Translation.z - g_pFromKey->m_Translation.z) * g_fPercent;

	MatMul(pOut, pParent, &mat);

	pNext = pOut + 1;
	for (i=0; i < pFrom->m_pNode->m_nChildren; i++)
		pNext = d3d_TransformNode(&pFrom->m_Children[i], &pTo->m_Children[i], pOut, pNext);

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
#endif // BLOOD2


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetupModelTransforms   [0x10030dd0]
//
//	PURPOSE:	Makes the transforms of all the nodes of a model, between
//				key frame iFromKey of pFromAnim and key frame iToKey of
//				pToAnim.
//
//	The callers (drawmodel.cpp, drawmodelshadows.cpp) give
//	ModelInstance +0x20 (pFromAnim), +0x30 (pToAnim), +0x2c (iFromKey),
//	+0x3c (iToKey) and +0x40 (fPercent).
//
//	Blood II: identical. The note below is for Shogo.
//	NEAR: 2848 vs 2816. It has the inline copy of d3d_TransformNode (with
//		acos, sin, quat_ConvertToMatrix and MatMul inline), as in retail.
//		Retail compares cosom with "fcomp st(1)" (a 0.0 that it loads
//		early); the register of pAnimNode and some stack slots differ.
// ----------------------------------------------------------------------- //

void d3d_SetupModelTransforms(Model *pModel, ModelAnim *pFromAnim, ModelAnim *pToAnim,
	DWORD iFromKey, DWORD iToKey, float fPercent, DMatrix *pMat, DMatrix *pNodes)
{
	g_iFromKey = iFromKey;
	g_iToKey = iToKey;
	g_fPercent = fPercent;

	d3d_TransformNode(&pFromAnim->m_RootNode, &pToAnim->m_RootNode, pMat, pNodes);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetupNodeTransforms   [0x100318e0]
//
//	PURPOSE:	The vertex animation: puts the positions of each vertex,
//				between frame iFromFrame of pFromAnim and frame iToFrame of
//				pToAnim, into the model's vertices.
//
//	The callers give the same ModelInstance fields as for
//	d3d_SetupModelTransforms.
//
//	NEAR: same size (400 bytes), 3 blocks of 5 instructions. Retail
//		stores pos[2] (mov [esi+8], edx) before the fild of the
//		temporary. Tried: the percent outside the loop, the order of
//		the vertex stores, interleaved stores, other expression forms,
//		the order of the declarations, a scale local.
// ----------------------------------------------------------------------- //

void d3d_SetupNodeTransforms(Model *pModel, ModelAnim *pFromAnim, ModelAnim *pToAnim,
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
