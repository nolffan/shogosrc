// clippoly.h -- Blood II's polygon clip: the six clippers and the clip of
// a polygon, the test of a triangle against the view planes
// (d3d_ClassifyTriangle, 0x10008610) and the projection with a depth bias,
// all as inline functions.
//
// The files that use it need -mIPOPT_inline_max_total_stats=2300 (icl's
// budget for the statements that it expands into one function): then the
// same calls are in line as in retail.
//
// Only Blood II's D3D.REN uses this header (#ifdef BLOOD2). Shogo's
// d3d.ren calls the six clippers of drawmodel_tri.cpp in all files. Blood
// II's D3D.REN has them in line in d3d_GetSkyPortalBox (0x1002ce30),
// d3d_DrawPolyGrid (0x1002a360) and the other functions that clip.
// SOFT.REN has the same form (src/engine/soft/drawsky.cpp).
//
// Include this header after the definitions of ClipVert (m_vPos,
// m_Diffuse, m_fU, m_fV) and ViewParams (m_NearZ, m_FarZ), and after
// common_draw.h.

#ifndef __CLIPPOLY_H__
#define __CLIPPOLY_H__

#ifndef CPLANE_NEAR
	#define CPLANE_NEAR		0x01
	#define CPLANE_FAR		0x02
	#define CPLANE_LEFT		0x04
	#define CPLANE_TOP		0x08
	#define CPLANE_RIGHT	0x10
	#define CPLANE_BOTTOM	0x20
#endif

#define CLIPCLR(p, i)	(((unsigned char*)&(p)->m_Diffuse)[i])

// The modern build skips a polygon of more than CLIP_INSIDE vertices
// (common_draw.h). RETAIL BUG: retail has no such test.
#ifdef LITHTECH_MODERN
	#define CLIPPOLY_TESTCOUNT(n)	if ((n) > CLIP_INSIDE) return(FALSE);
#else
	#define CLIPPOLY_TESTCOUNT(n)
#endif


// Round to the nearest integer in the mode of the FPU.
inline long ClipRoundF(float f)
{
	long n;
	__asm fld f
	__asm fistp n
	return n;
}

inline void LerpClipVert(ClipVert *a, ClipVert *b, ClipVert *dst, float t)
{
	dst->m_fU = (b->m_fU - a->m_fU) * t + a->m_fU;
	dst->m_fV = (b->m_fV - a->m_fV) * t + a->m_fV;
	CLIPCLR(dst, 2) = (unsigned char)ClipRoundF(CLIPCLR(a, 2) + (CLIPCLR(b, 2) - CLIPCLR(a, 2)) * t);
	CLIPCLR(dst, 1) = (unsigned char)ClipRoundF(CLIPCLR(a, 1) + (CLIPCLR(b, 1) - CLIPCLR(a, 1)) * t);
	CLIPCLR(dst, 0) = (unsigned char)ClipRoundF(CLIPCLR(a, 0) + (CLIPCLR(b, 0) - CLIPCLR(a, 0)) * t);
	CLIPCLR(dst, 3) = (unsigned char)ClipRoundF(CLIPCLR(a, 3) + (CLIPCLR(b, 3) - CLIPCLR(a, 3)) * t);
}

inline float ClipEdgeNear(DVector *a, DVector *b, DVector *dst)
{
	float t;

	t = (g_ViewParams.m_NearZ - a->z) / (b->z - a->z);
	dst->x = (b->x - a->x) * t + a->x;
	dst->y = (b->y - a->y) * t + a->y;
	dst->z = g_ViewParams.m_NearZ;
	return(t);
}

inline float ClipEdgeLeft(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->x + a->z) / (b->x - a->x + b->z - a->z);
	dst->y = (b->y - a->y) * t + a->y;
	fZ = (b->z - a->z) * t + a->z;
	dst->z = fZ;
	dst->x = -fZ;
	return(t);
}

inline float ClipEdgeTop(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->y - a->z) / ((b->y - a->y) - b->z + a->z);
	dst->x = (b->x - a->x) * t + a->x;
	fZ = (b->z - a->z) * t + a->z;
	dst->z = fZ;
	dst->y = fZ;
	return(t);
}

inline float ClipEdgeRight(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->x - a->z) / ((b->x - a->x) - b->z + a->z);
	dst->y = (b->y - a->y) * t + a->y;
	fZ = (b->z - a->z) * t + a->z;
	dst->z = fZ;
	dst->x = fZ;
	return(t);
}

inline float ClipEdgeBottom(DVector *a, DVector *b, DVector *dst)
{
	float t, fZ;

	t = -(a->y + a->z) / (b->y - a->y + b->z - a->z);
	dst->x = (b->x - a->x) * t + a->x;
	fZ = (b->z - a->z) * t + a->z;
	dst->z = fZ;
	dst->y = -fZ;
	return(t);
}

inline float ClipEdgeFar(DVector *a, DVector *b, DVector *dst)
{
	float t;

	t = (g_ViewParams.m_FarZ - a->z) / (b->z - a->z);
	dst->x = (b->x - a->x) * t + a->x;
	dst->y = (b->y - a->y) * t + a->y;
	dst->z = g_ViewParams.m_FarZ;
	return(t);
}


// A clipper: clips the polygon *ppVerts (*pnVerts vertices) against one
// plane into *ppOut. Returns FALSE when nothing is left.
#define CLIPPOLY_PLANE(NAME, INSIDE, EDGE) \
inline int NAME(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut) \
{ \
	unsigned long inside[CLIP_INSIDE]; \
	ClipVert *pV, *pEnd, *pPrev, *pCur, *pOutStart; \
	unsigned long *pFlag; \
	long nInside, i, iPrev; \
	float t; \
 \
	CLIPPOLY_TESTCOUNT(*pnVerts) \
	++g_nClipTests; \
	nInside = 0; \
 \
	pV = *ppVerts; \
	pEnd = pV + *pnVerts; \
	pFlag = inside; \
	for (; pV != pEnd; ++pV) \
	{ \
		unsigned long bIn = INSIDE; \
 \
		*pFlag = bIn; \
		nInside += bIn; \
		pFlag++; \
	} \
 \
	if (nInside == 0) \
		return(FALSE); \
 \
	if (nInside != *pnVerts) \
	{ \
		pOutStart = *ppOut; \
		iPrev = *pnVerts - 1; \
		pPrev = &(*ppVerts)[iPrev]; \
		for (i = 0; i < *pnVerts; i++) \
		{ \
			pCur = &(*ppVerts)[i]; \
 \
			if (inside[iPrev]) \
			{ \
				*((*ppOut)++) = *pPrev; \
			} \
 \
			if (inside[iPrev] != inside[i]) \
			{ \
				t = EDGE(&pPrev->m_vPos, &pCur->m_vPos, &(*ppOut)->m_vPos); \
				LerpClipVert(pPrev, pCur, *ppOut, t); \
				++(*ppOut); \
			} \
 \
			iPrev = i; \
			pPrev = pCur; \
		} \
 \
		*pnVerts = *ppOut - pOutStart; \
		*ppVerts = pOutStart; \
		*ppOut += *pnVerts; \
	} \
 \
	return(TRUE); \
}

CLIPPOLY_PLANE(ClipNear,	(pV->m_vPos.z >= g_ViewParams.m_NearZ),	ClipEdgeNear)
CLIPPOLY_PLANE(ClipLeft,	(-pV->m_vPos.z < pV->m_vPos.x),			ClipEdgeLeft)
CLIPPOLY_PLANE(ClipTop,		(pV->m_vPos.y < pV->m_vPos.z),			ClipEdgeTop)
CLIPPOLY_PLANE(ClipRight,	(pV->m_vPos.x < pV->m_vPos.z),			ClipEdgeRight)
CLIPPOLY_PLANE(ClipBottom,	(-pV->m_vPos.z < pV->m_vPos.y),			ClipEdgeBottom)
CLIPPOLY_PLANE(ClipFar,		(pV->m_vPos.z <= g_ViewParams.m_FarZ),	ClipEdgeFar)


// Clips a polygon against the planes in nClipFlags, into the clip scratch
// buffer. FALSE when nothing is left.
inline BOOL ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	int nVerts;
	BYTE cNear, cLeft, cTop, cRight, cBottom, cFar;

	pOut = g_pClipScratch;
	pVerts = *ppVerts;
	nVerts = *pnVerts;

	if(nClipFlags & CPLANE_NEAR)
	{
		if(!ClipNear(&cNear, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_LEFT)
	{
		if(!ClipLeft(&cLeft, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_TOP)
	{
		if(!ClipTop(&cTop, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_RIGHT)
	{
		if(!ClipRight(&cRight, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_BOTTOM)
	{
		if(!ClipBottom(&cBottom, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_FAR)
	{
		if(!ClipFar(&cFar, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}

	*ppVerts = pVerts;
	*pnVerts = nVerts;
	return(TRUE);
}


// Which frustum planes a triangle is fully outside of (1), cuts (2, with
// the planes that are still to clip in *pOutMask), or is inside of (0).
#define CLIP_TEST(bit, test, remaining) \
	if(nClipMask & (bit)) \
	{ \
		nInside = test(pV0) + test(pV1) + test(pV2); \
		if(nInside == 0) \
			return 1; \
		if(nInside != 3) \
		{ \
			*pOutMask = nClipMask & (remaining); \
			return 2; \
		} \
	}

#define INSIDE_NEAR(v)		((v)->m_vPos.z >= g_ViewParams.m_NearZ)
#define INSIDE_LEFT(v)		(-(v)->m_vPos.z < (v)->m_vPos.x)
#define INSIDE_TOP(v)		((v)->m_vPos.y < (v)->m_vPos.z)
#define INSIDE_RIGHT(v)		((v)->m_vPos.x < (v)->m_vPos.z)
#define INSIDE_BOTTOM(v)	(-(v)->m_vPos.z < (v)->m_vPos.y)
#define INSIDE_FAR(v)		((v)->m_vPos.z <= g_ViewParams.m_FarZ)

inline int d3d_ClassifyTriangle(DWORD nClipMask, DWORD *pOutMask,
	ClipVert *pV0, ClipVert *pV1, ClipVert *pV2)
{
	int nInside;

	CLIP_TEST(CPLANE_NEAR,		INSIDE_NEAR,	0x3f)
	CLIP_TEST(CPLANE_LEFT,		INSIDE_LEFT,	0x3e)
	CLIP_TEST(CPLANE_TOP,		INSIDE_TOP,		0x3a)
	CLIP_TEST(CPLANE_RIGHT,		INSIDE_RIGHT,	0x32)
	CLIP_TEST(CPLANE_BOTTOM,	INSIDE_BOTTOM,	0x22)
	CLIP_TEST(CPLANE_FAR,		INSIDE_FAR,		0x02)

	return 0;
}

// The projection with a depth bias. A file that uses it defines, before it
// includes this header, CLIPPOLY_PROJECTION (a float (*)[4]: the view to
// screen matrix) and CLIPPOLY_PROJECTBIASED (the name of its own function).
#ifdef CLIPPOLY_PROJECTION

struct ProjVec
{
	float		x, y, z;
};

inline float d3d_ProjectVec(ProjVec *pDest, float (*m)[4], ProjVec *pSrc)
{
	float rhw;

	rhw = 1.0f / (m[3][0]*pSrc->x + m[3][1]*pSrc->y + m[3][2]*pSrc->z + m[3][3]);
	pDest->x = (m[0][0]*pSrc->x + m[0][1]*pSrc->y + m[0][2]*pSrc->z + m[0][3]) * rhw;
	pDest->y = (m[1][0]*pSrc->x + m[1][1]*pSrc->y + m[1][2]*pSrc->z + m[1][3]) * rhw;
	pDest->z = (m[2][0]*pSrc->x + m[2][1]*pSrc->y + m[2][2]*pSrc->z + m[2][3]) * rhw;
	return(rhw);
}

// Projects a view space position (0x100050f0 for drawmodel_tri.cpp,
// 0x1002e6d0 for drawsprite.cpp: each file has its own copy, with external
// linkage, thus the names must be different). x and y come
// from the position, z and rhw from the position moved by fZBias. The last
// argument is not used. The expression with its address makes no code: it
// keeps the arguments on the stack, as retail has them.
void CLIPPOLY_PROJECTBIASED(ClipVert *pDest, DVector *pSrc, float fZBias, DWORD nUnused)
{
	ProjVec vPos, vBiased, vOut;
	float rhw;

	if(0) (void)&nUnused;
	d3d_ProjectVec(&vPos, CLIPPOLY_PROJECTION, (ProjVec*)pSrc);
	vBiased.x = pSrc->x;
	vBiased.y = pSrc->y;
	vBiased.z = pSrc->z + fZBias;
	rhw = d3d_ProjectVec(&vOut, CLIPPOLY_PROJECTION, &vBiased);
	pDest->m_vPos.x = vPos.x;
	pDest->m_vPos.y = vPos.y;
	pDest->m_vPos.z = vOut.z;
	pDest->m_fRHW = rhw;
}

#endif

#endif  // __CLIPPOLY_H__
