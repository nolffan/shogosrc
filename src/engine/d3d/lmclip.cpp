// lmclip.cpp -- the clippers of the lightmapped world polygons.
//
// d3d.ren 0x1002e000 .. 0x1002f7b0: 7 functions, 6064 bytes.
//
// Six clippers, one for each view plane, for the 0x24-byte vertices of
// the lightmapped world (two texture coordinate pairs). They are the same
// as the model clippers of drawmodel_tri.cpp (32-byte vertices). Then the
// draw of a polygon with its texture only (0x1002f3c0), for the second
// pass of the multi-pass lightmaps.
//
// Evidence: lmworld.cpp (0x1002d460) and drawlightmaps.cpp (0x1002f7b0)
// call the clippers through the stack entries. lmworld.cpp is /Qip, but
// a clipper has four arguments, thus this is not a proof that the
// clippers are not in lmworld.cpp. The pool is the proof for 0x1002f3c0:
// this file makes the six clipper constants (unused, 40 bytes) and then
// the 1.0 of 0x1002f3c0 at +0x28. Retail has the same at .data1
// 0x1004c150 .. 0x1004c17b, and 0x1002f3c0 reads 0x1004c178. In
// drawlightmaps.cpp, the 1.0 of 0x1002f3c0 is at the start of the pool
// of 0x1002f7b0 (retail 0x1004c1a0). Only 0x10030070 calls 0x1002f3c0,
// through the stack: this file is not /Qip, or 0x1002f3c0 has no caller
// in it.
//
// Open: retail .data1 0x1004c17c .. 0x1004c1a3 (ten constants, the same
// as the six clipper constants) and 0x1004c110 .. 0x1004c134 (the same
// again, at the start of the pool of lmworld.cpp) have no source here.
// A header with the clippers as inline functions, that lmworld.cpp, this
// file and drawlightmaps.cpp include, can make them.
//
// Related source: drawmodel_tri.cpp (ClipNear .. ClipFar), PH
// drawmodel_clip.cpp, PH drawlightmaps.cpp (d3d_DrawLightmapOnly)
//
// Functions (retail address, size, name):
//   0x1002e000   832  ClipLMNear
//   0x1002e340   848  ClipLMLeft
//   0x1002e690   848  ClipLMTop
//   0x1002e9e0   848  ClipLMRight
//   0x1002ed30   848  ClipLMBottom
//   0x1002f080   832  ClipLMFar
//   0x1002f3c0  1008  d3d_DrawLMOnlyPoly
//
// Compiler flags: the defaults (/O1). The status of each function is in
// its ROUTINE comment (NEAR), or it is identical.


// Includes...

#include "d3d_state.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The view state (common_draw.cpp, 0x3c0 bytes). Only the fields that
// this file uses.
struct ViewParams
{
	BYTE			m_Pad000[0x88];
	float			m_NearZ;			// +0x88 (0x100455a4)
	float			m_Unknown8C;		// +0x8c
	float			m_FarZ;				// +0x90 (0x100455ac)
	BYTE			m_Pad094[0x11c - 0x94];
	DMatrix			m_mView;			// +0x11c (0x10045638)
	DMatrix			m_mProjection;		// +0x15c (0x10045678)
	BYTE			m_Pad19C[0x1dc - 0x19c];
	DMatrix			m_FullTransform;	// +0x1dc (0x100456f8)
	float			m_ProjXScale;		// +0x21c (0x10045738)
	float			m_ProjXAdd;			// +0x220
	float			m_ProjYScale;		// +0x224
	float			m_ProjYAdd;			// +0x228
	float			m_ProjZScale;		// +0x22c
	float			m_ProjZAdd;			// +0x230
	BYTE			m_Pad234[0x3c0 - 0x234];
};

// The vertex of a world polygon (0x18 bytes).
struct LMPolyVert
{
	float			*m_pVec;				// +0x00 (x, y, z)
	float			m_TexU, m_TexV;			// +0x04: the texture coordinates
	float			m_LMU, m_LMV;			// +0x0c: the lightmap coordinates (?)
	DWORD			m_Color;				// +0x14
};

struct LMWorldPoly
{
	BYTE			m_Pad00[0x40];
	WORD			m_nVertices;			// +0x40
	WORD			m_nExtraVertices;		// +0x42
	LMPolyVert		m_Vertices[1];			// +0x44
};

// The model clippers (drawmodel_tri.cpp): 32-byte vertices.
struct ClipVert;
int		ClipNear(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10005f20
int		ClipLeft(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x100061f0
int		ClipTop(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x100064c0
int		ClipRight(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006780
int		ClipBottom(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006a40
int		ClipFar(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006d10



// Types...

// The vertex of the lightmapped world (D3DFVF_XYZRHW | D3DFVF_DIFFUSE |
// D3DFVF_TEX2, 0x24 bytes).
struct LMVert
{
	float			x, y, z;			// +0x00
	float			rhw;				// +0x0c
	union
	{
		struct
		{
			unsigned char	b, g, r, a;
		};
		DWORD		color;
	};									// +0x10
	float			u1, v1;				// +0x14
	float			u2, v2;				// +0x1c
};


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMNear   [0x1002e000]
//
//	PURPOSE:	Clips a polygon to the near plane.
// ----------------------------------------------------------------------- //

int ClipLMNear(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[CLIP_INSIDE];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (pV->z >= g_ViewParams.m_NearZ);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = (g_ViewParams.m_NearZ - pPrev->z) / (pCur->z - pPrev->z);
				pDest = *ppOut;
				pDest->x = (pCur->x - pPrev->x) * t + pPrev->x;
				pDest->y = (pCur->y - pPrev->y) * t + pPrev->y;
				pDest->z = g_ViewParams.m_NearZ;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMLeft   [0x1002e340]
//
//	PURPOSE:	Clips a polygon to the left plane (x = -z).
// ----------------------------------------------------------------------- //

int ClipLMLeft(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[CLIP_INSIDE];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (-pV->z < pV->x);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = -(pPrev->z + pPrev->x) / ((pCur->x - pPrev->x) + pCur->z - pPrev->z);
				pDest = *ppOut;
				pDest->y = (pCur->y - pPrev->y) * t + pPrev->y;
				pDest->z = (pCur->z - pPrev->z) * t + pPrev->z;
				pDest->x = -pDest->z;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMTop   [0x1002e690]
//
//	PURPOSE:	Clips a polygon to the plane y = z.
// ----------------------------------------------------------------------- //

int ClipLMTop(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[CLIP_INSIDE];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (pV->y < pV->z);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = -(pPrev->y - pPrev->z) / ((pCur->y - pPrev->y) - pCur->z + pPrev->z);
				pDest = *ppOut;
				pDest->x = (pCur->x - pPrev->x) * t + pPrev->x;
				pDest->z = (pCur->z - pPrev->z) * t + pPrev->z;
				pDest->y = pDest->z;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMRight   [0x1002e9e0]
//
//	PURPOSE:	Clips a polygon to the plane x = z.
// ----------------------------------------------------------------------- //

int ClipLMRight(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[CLIP_INSIDE];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (pV->x < pV->z);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = -(pPrev->x - pPrev->z) / ((pCur->x - pPrev->x) - pCur->z + pPrev->z);
				pDest = *ppOut;
				pDest->y = (pCur->y - pPrev->y) * t + pPrev->y;
				pDest->z = (pCur->z - pPrev->z) * t + pPrev->z;
				pDest->x = pDest->z;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMBottom   [0x1002ed30]
//
//	PURPOSE:	Clips a polygon to the plane y = -z.
// ----------------------------------------------------------------------- //

int ClipLMBottom(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[CLIP_INSIDE];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (-pV->z < pV->y);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = -(pPrev->z + pPrev->y) / ((pCur->y - pPrev->y) + pCur->z - pPrev->z);
				pDest = *ppOut;
				pDest->x = (pCur->x - pPrev->x) * t + pPrev->x;
				pDest->z = (pCur->z - pPrev->z) * t + pPrev->z;
				pDest->y = -pDest->z;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipLMFar   [0x1002f080]
//
//	PURPOSE:	Clips a polygon to the far plane.
// ----------------------------------------------------------------------- //

int ClipLMFar(void *pUnused, LMVert **ppVerts, int *pnVerts, LMVert **ppOut)
{
	unsigned long inside[CLIP_INSIDE];
	LMVert *pV, *pEnd, *pPrev, *pCur, *pOutStart;
	unsigned long *pFlag;
	long nInside, i, iPrev;
	float t;

	nInside = 0;
	++g_nClipTests;

	pV = *ppVerts;
	pEnd = pV + *pnVerts;
	pFlag = inside;
	for (; pV != pEnd; ++pV)
	{
		unsigned long bIn = (pV->z <= g_ViewParams.m_FarZ);

		*pFlag = bIn;
		nInside += bIn;
		pFlag++;
	}

	if (nInside == 0)
		return(FALSE);

	if (nInside != *pnVerts)
	{
		pOutStart = *ppOut;
		iPrev = *pnVerts - 1;
		pPrev = &(*ppVerts)[iPrev];
		for (i = 0; i < *pnVerts; i++)
		{
			pCur = &(*ppVerts)[i];

			if (inside[iPrev])
			{
				*(*ppOut)++ = *pPrev;
			}

			if (inside[iPrev] != inside[i])
			{
				LMVert *pDest;

				t = (g_ViewParams.m_FarZ - pPrev->z) / (pCur->z - pPrev->z);
				pDest = *ppOut;
				pDest->x = (pCur->x - pPrev->x) * t + pPrev->x;
				pDest->y = (pCur->y - pPrev->y) * t + pPrev->y;
				pDest->z = g_ViewParams.m_FarZ;

				pDest = *ppOut;
				pDest->u1 = (pCur->u1 - pPrev->u1) * t + pPrev->u1;
				pDest->v1 = (pCur->v1 - pPrev->v1) * t + pPrev->v1;
				pDest->u2 = (pCur->u2 - pPrev->u2) * t + pPrev->u2;
				pDest->v2 = (pCur->v2 - pPrev->v2) * t + pPrev->v2;
				pDest->r = (unsigned char)(pPrev->r + (pCur->r - pPrev->r) * t);
				pDest->g = (unsigned char)(pPrev->g + (pCur->g - pPrev->g) * t);
				pDest->b = (unsigned char)(pPrev->b + (pCur->b - pPrev->b) * t);
				pDest->a = (unsigned char)(pPrev->a + (pCur->a - pPrev->a) * t);
				++(*ppOut);
			}

			iPrev = i;
			pPrev = pCur;
		}

		*pnVerts = *ppOut - pOutStart;
		*ppVerts = pOutStart;
		*ppOut += *pnVerts;
	}

	return(TRUE);
}


// Clips a polygon (32-byte vertices) to the planes in flags, into the
// clip scratch buffer. FALSE: nothing is left.
inline BOOL d3d_ClipTL(DWORD flags, D3DTLVERTEX **ppVerts, DWORD *pnVerts)
{
	DWORD nVerts;
	D3DTLVERTEX *pVerts, *pOut;

	pOut = (D3DTLVERTEX*)g_pClipScratch;
	pVerts = *ppVerts;
	nVerts = *pnVerts;
	if (flags & 1)
	{
		DWORD unused;
		if (!ClipNear(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}
	if (flags & 4)
	{
		DWORD unused;
		if (!ClipLeft(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}
	if (flags & 8)
	{
		DWORD unused;
		if (!ClipTop(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}
	if (flags & 0x10)
	{
		DWORD unused;
		if (!ClipRight(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}
	if (flags & 0x20)
	{
		DWORD unused;
		if (!ClipBottom(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}
	if (flags & 2)
	{
		DWORD unused;
		if (!ClipFar(&unused, (ClipVert**)&pVerts, (int*)&nVerts, (ClipVert**)&pOut))
			return(FALSE);
	}

	*ppVerts = pVerts;
	*pnVerts = nVerts;
	return(TRUE);
}

// Transforms a polygon (32-byte vertices) to the screen. With clip
// planes, it transforms it to the view, clips it and projects it. FALSE:
// the polygon is clipped away.
inline BOOL d3d_XFormClipTL(D3DTLVERTEX **ppVerts, DWORD *pnVerts)
{
	D3DTLVERTEX *pVert;
	DWORD i;

	if (!g_ClipFlags)
	{
		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			pVert->rhw = MatVMul_InPlace_H(&g_ViewParams.m_FullTransform, (DVector*)&pVert->sx);
			pVert++;
		}
	}
	else
	{
		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			float tx, ty, tz;

			tx = g_ViewParams.m_mView.m[0][0]*pVert->sx + g_ViewParams.m_mView.m[0][1]*pVert->sy + g_ViewParams.m_mView.m[0][2]*pVert->sz + g_ViewParams.m_mView.m[0][3];
			ty = g_ViewParams.m_mView.m[1][0]*pVert->sx + g_ViewParams.m_mView.m[1][1]*pVert->sy + g_ViewParams.m_mView.m[1][2]*pVert->sz + g_ViewParams.m_mView.m[1][3];
			tz = g_ViewParams.m_mView.m[2][0]*pVert->sx + g_ViewParams.m_mView.m[2][1]*pVert->sy + g_ViewParams.m_mView.m[2][2]*pVert->sz + g_ViewParams.m_mView.m[2][3];
			pVert->sx = tx;
			pVert->sy = ty;
			pVert->sz = tz;
			pVert++;
		}

		if (!d3d_ClipTL(g_ClipFlags, ppVerts, pnVerts))
			return(FALSE);

		pVert = *ppVerts;
		for (i=*pnVerts; i; i--)
		{
			float rhw;

			rhw = 1.0f / pVert->sz;
			pVert->rhw = rhw;
			pVert->sx = (pVert->sx*g_ViewParams.m_ProjXScale + pVert->sz*g_ViewParams.m_ProjXAdd) * rhw;
			pVert->sy = (pVert->sy*g_ViewParams.m_ProjYScale + pVert->sz*g_ViewParams.m_ProjYAdd) * rhw;
			pVert->sz = (pVert->sz*g_ViewParams.m_ProjZScale + g_ViewParams.m_ProjZAdd) * rhw;
			pVert++;
		}
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawLMOnlyPoly   [0x1002f3c0]
//
//	PURPOSE:	Draws a world polygon with only its texture (the texture
//				is bound) and the color of the lightmaps. FALSE: the
//				polygon is clipped away.
//
//	RETAIL BUG:	The vertices go to a 64-entry local array without a test
//				of the vertex count.
// ----------------------------------------------------------------------- //

BOOL d3d_DrawLMOnlyPoly(LMWorldPoly *pPoly)
{
	D3DTLVERTEX verts[64], *pVerts, *pOut;
	LMPolyVert *pVert;
	DWORD i, nVerts;
	float tu, tv;

#ifdef LITHTECH_MODERN
	// RETAIL BUG (common_draw.h): no test of the vertex count.
	if (pPoly->m_nVertices > CLIP_MAXVERTS)
		return(FALSE);
#endif

	pVert = pPoly->m_Vertices;
	pOut = verts;
	for (i=pPoly->m_nVertices; i; i--)
	{
		float *pVec = pVert->m_pVec;

		pOut->sx = pVec[0];
		pOut->sy = pVec[1];
		pOut->sz = pVec[2];
		pOut->color = g_LMColor;
		tu = g_TextureScale[0][0] * pVert->m_TexU;
		tv = g_TextureScale[0][1] * pVert->m_TexV;
		pOut->tu = tu;
		pOut->tv = tv;
		pVert++;
		pOut++;
	}

	pVerts = verts;
	nVerts = pPoly->m_nVertices;
	if (!d3d_XFormClipTL(&pVerts, &nVerts))
		return(FALSE);

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
		D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
	return(TRUE);
}
