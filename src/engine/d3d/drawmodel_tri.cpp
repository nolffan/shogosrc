// drawmodel_tri.cpp -- model triangle setup, draw and clip. PARTLY WRITTEN.
//
// COMPILER FLAGS: this file needs icl 2.4 /O2 /Qip (not /O1). /O2 gives the
// load/inc/store of the globals and the code of the clippers; /Qip gives
// the register entry of GetTextureLOD (0x10001034). The .dsp has /O1.
//
// d3d.ren 0x10001000 .. 0x10007a20: 18 functions, 27168 bytes.
//
// Draws the model triangles: the big triangle setup and draw functions,
// and six near-plane/side clippers (0x10005f20 .. 0x10006d10) that 17
// functions use. 0x10001000 and 0x10001020 are small __fastcall helpers
// that the draw code passes as callbacks (they set the texture
// coordinates of a vertex).
//
// Evidence: One TU (the register entry 0x10001034 is called from all over
// the range; the .data1 pool 0x1004a000 is in function order). It ends
// with 0x10007530 (releases a COM object) and 0x10007560.
//
// Related source: PH d3d_modelvb.cpp, drawmodel_clip.cpp, d3d_clip.h
//
// Functions (retail address, size, probable name):
//   0x10001000    32  SetUV_FromPair (__fastcall callback; ICF with SetUV2_FromPair)
//   0x10001020    16  SetUV_FromVert (__fastcall callback; ICF with SetUV2_FromVert)
//   0x10001030    64  GetTextureLOD (a color shift; register entry 0x10001034)
//   0x10001070   336  d3d_DrawModelTris
//   0x100011c0  6816  DrawModelTris_11C0 (not written; stub)
//   0x10002c60  6288  DrawModelTris_2C60 (not written; stub; with clipping)
//   0x100044f0  2112  DrawModelTris_44F0 (NEAR; no clipping)
//   0x10004d30  4592  d3d_DrawModelShadowClip (not written; stub)
//   0x10005f20   720  ClipNear
//   0x100061f0   720  ClipLeft
//   0x100064c0   704  ClipTop
//   0x10006780   704  ClipRight
//   0x10006a40   720  ClipBottom
//   0x10006d10   720  ClipFar
//   0x10006fe0  1360  d3d_DrawModelShadow (NEAR)
//   0x10007530    48  d3d_ReleaseModelVB
//   0x10007560  1184  DrawModelIndexed (NEAR)
//   0x10007a00    32  dl_Insert (the SDK's dlink.h: the extern __inline copy)


// Includes...

#include <windows.h>
#include <ddraw.h>
#include <d3d.h>


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The view state (common_draw.cpp). Only the fields that this file uses.
struct ViewParams
{
	char		m_Pad00[0x88];
	float		m_NearZ;				// +0x88 (0x100455a4)
	float		m_Unknown8C;			// +0x8c
	float		m_FarZ;					// +0x90 (0x100455ac)
	char		m_Pad94[0x15c - 0x94];
	float		m_mTransform[4][4];		// +0x15c (0x10045678): world to screen (?)
};



extern LPDIRECT3DDEVICE3	g_pD3DDevice;	// 0x100461f8 (d3d_init.cpp (?))
extern long		g_CV_FogEnable;			// 0x10045b98 (common_stuff.cpp)
extern float	g_CV_ShadowZRange;		// 0x10041108 (common_stuff.cpp)

void*	dalloc(unsigned long size);		// 0x10010150 (common_stuff.cpp)
void	dfree(void *ptr);				// 0x100101e0 (common_stuff.cpp)

// The model draw state (drawmodel.cpp).
struct ClipVert;
struct ModelTri;
struct ModelPiece;
struct ModelInstanceData;

extern "C" ClipVert			**g_10045334;	// the transformed vertex of each model vertex (?)
extern "C" ClipVert			*g_10045354;	// the transformed vertices
extern "C" DWORD			g_10045358;		// the size of the index buffer (in indices)
extern "C" WORD				*g_1004535c;	// the index buffer
extern "C" unsigned char	*g_10045364;	// a flag for each node: draw its triangles
extern "C" long				g_100453bc;		// draw a second (added light) pass (?)
extern "C" long				g_100453c0;		// use DrawIndexedPrimitive
extern "C" long				g_100453d0;		// the first triangle pair (the LOD (?))
extern "C" ModelInstanceData	*g_100453d8;	// the model instance
extern "C" ModelPiece		*g_100453dc;	// the model piece (?)
// The model hook data (drawmodel.cpp, .data 0x100410c0). Only the fields
// that this file uses.
typedef struct ModelHookData_t
{
	void			*m_hObject;			// +0x00
	unsigned long	m_Flags;			// +0x04
	unsigned long	m_ObjectFlags;		// +0x08 (0x100410c8; 0x40: ...)
} ModelHookData;

extern ModelHookData	g_ModelHookData;	// 0x100410c0 (drawmodel.cpp)


// Types...

// Round to the nearest integer in the mode of the FPU.
inline long RoundF(float f)
{
	long n;
	__asm fld f
	__asm fistp n
	return n;
}

template<class T> class _CVector
{
public:
	float x, y, z;
};

#define DVector _CVector<float>

#define CLR(p, i)	(((unsigned char*)&(p)->m_Diffuse)[i])

// The 32-byte TL vertex (D3DTLVERTEX) as the clippers see it.
struct ClipVert
{
	DVector			m_vPos;				// +0x00
	float			m_fRHW;				// +0x0c
	DWORD			m_Diffuse;			// +0x10 (b, g, r, a)
	DWORD			m_Specular;			// +0x14
	float			m_fU;				// +0x18
	float			m_fV;				// +0x1c
};


// A model triangle (10 bytes).
struct ModelTri
{
	WORD			m_Indices[3];		// +0x00
	unsigned char	m_Pad06[3];
	unsigned char	m_iNode;			// +0x09
};

struct UVPair
{
	float			u, v;
};

struct ModelPiece
{
	char			m_Pad00[0x9c];
	DWORD			m_nVerts;			// +0x9c
	DWORD			m_nTris;			// +0xa0
	ModelTri		*m_pTris;			// +0xa4
	UVPair			*m_pUVs;			// +0xa8 (3 for each triangle)
	char			m_PadAC[0xc4 - 0xac];
	WORD			*m_pLODVerts;		// +0xc4
};

struct ModelInstanceData
{
	char			m_Pad00[0x30];
	unsigned char	m_ColorR;			// +0x30
	unsigned char	m_ColorG;			// +0x31
	unsigned char	m_ColorB;			// +0x32
};


// The vertex callbacks of the triangle draw functions.
typedef void (__fastcall *SetUVFn)(ClipVert *pDest, ClipVert *pSrc, UVPair *pUV);
typedef void (__fastcall *VertFn)(ClipVert *pDest, ClipVert *pSrc);

void	__fastcall NullVertFn(ClipVert *pDest, ClipVert *pSrc);
void	DrawModelTris_11C0(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch);
void	DrawModelTris_2C60(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch);
void	DrawModelTris_44F0(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch);
int		DrawModelIndexed(int bFullbright, ClipVert *pScratch);


// Globals...

DWORD					g_nModelVBVerts;	// 0x100452d0
LPDIRECT3DVERTEXBUFFER	g_pModelVB;			// 0x100452d4


// The first 0x14 bytes of a ClipVert (the position, rhw and diffuse).
struct ClipVertHead
{
	DVector			m_vPos;
	float			m_fRHW;
	DWORD			m_Diffuse;
};


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	SetUV_FromPair   [0x10001000]
// ----------------------------------------------------------------------- //

void __fastcall SetUV_FromPair(ClipVert *pDest, ClipVert *pSrc, UVPair *pUV)
{
	float u, v;

	u = pUV->u;
	v = pUV->v;
	pDest->m_fU = u;
	pDest->m_fV = v;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	SetUV_FromVert   [0x10001020]
// ----------------------------------------------------------------------- //

void __fastcall SetUV_FromVert(ClipVert *pDest, ClipVert *pSrc, UVPair *pUV)
{
	float u, v;

	u = pSrc->m_fU;
	v = pSrc->m_fV;
	pDest->m_fU = u;
	pDest->m_fV = v;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	SetUV2_FromPair, SetUV2_FromVert
//
//	The second texture coordinate callbacks. Their code is the same as
//	SetUV_FromPair and SetUV_FromVert: the linker folds them (ICF), and
//	only 0x10001000 and 0x10001020 stay in the image.
// ----------------------------------------------------------------------- //

void __fastcall SetUV2_FromPair(ClipVert *pDest, ClipVert *pSrc, UVPair *pUV)
{
	float u, v;

	u = pUV->u;
	v = pUV->v;
	pDest->m_fU = u;
	pDest->m_fV = v;
}

void __fastcall SetUV2_FromVert(ClipVert *pDest, ClipVert *pSrc, UVPair *pUV)
{
	float u, v;

	u = pSrc->m_fU;
	v = pSrc->m_fV;
	pDest->m_fU = u;
	pDest->m_fV = v;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	GetTextureLOD   [0x10001030]
// ----------------------------------------------------------------------- //

int GetTextureLOD(int size)
{
	if (size >= 253)
		return(0);
	else if (size >= 126)
		return(1);
	else if (size >= 62)
		return(2);
	else if (size >= 30)
		return(3);
	else
		return(7);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModelTris   [0x10001070]
//
//	PURPOSE:	Draws the triangles of the model piece with the draw
//				function for the current flags.
// ----------------------------------------------------------------------- //

void d3d_DrawModelTris(int bFullbright, int bVertUV)
{
	ClipVert scratch;

	if (g_ModelHookData.m_ObjectFlags & 0x40)
	{
		if (bVertUV)
			DrawModelTris_11C0(bFullbright, SetUV_FromVert, SetUV2_FromVert, NullVertFn, &scratch);
		else
			DrawModelTris_11C0(bFullbright, SetUV_FromPair, SetUV2_FromPair, NullVertFn, &scratch);
	}
	else if (g_ClipFlags & 0x3f)
	{
		if (bVertUV)
			DrawModelTris_2C60(bFullbright, SetUV_FromVert, SetUV2_FromVert, NullVertFn, &scratch);
		else
			DrawModelTris_2C60(bFullbright, SetUV_FromPair, SetUV2_FromPair, NullVertFn, &scratch);
	}
	else
	{
		if (bVertUV)
			DrawModelTris_44F0(bFullbright, SetUV_FromVert, SetUV2_FromVert, NullVertFn, &scratch);
		else
			DrawModelTris_44F0(bFullbright, SetUV_FromPair, SetUV2_FromPair, NullVertFn, &scratch);
	}
}


// The draw of a batch of model triangles: the base pass, and the light
// pass or the fullbright pass.
#define DRAW_MODEL_BATCH(pVerts, nVerts) \
	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, (pVerts), (nVerts), \
		D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT)


// Copies a model vertex to the draw buffer and sets its texture
// coordinates.
inline void SetupModelVert(ClipVert *pOut, ClipVert *pSrc, UVPair *pUV, SetUVFn fnUV, VertFn fnVert)
{
	pOut->m_vPos.x = pSrc->m_vPos.x;
	pOut->m_vPos.y = pSrc->m_vPos.y;
	pOut->m_vPos.z = pSrc->m_vPos.z;
	pOut->m_fRHW = pSrc->m_fRHW;
	pOut->m_Diffuse = pSrc->m_Diffuse;
	fnUV(pOut, pSrc, pUV);
	fnVert(pOut, pSrc);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	DrawModelTris_44F0   [0x100044f0]
//
//	PURPOSE:	Draws the visible front triangles of the model piece
//				without clipping.
//
//	NEAR: same size (/O2); the stack slots of the UV pointers and the
//	register of pTriVerts differ, and the arguments of the flush are
//	scheduled in a different order. /Qip inlines GetTextureLOD here (retail
//	calls the register entry 0x10001034).
// ----------------------------------------------------------------------- //

void DrawModelTris_44F0(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch)
{
	ClipVert *pTriVerts[3];
	ClipVert verts[1500];
	ClipVert *pOut, *pEnd, *pVert, **ppVerts;
	ModelTri *pTri;
	UVPair *pUV;
	long nTris, nVerts, i;
	DWORD shiftR, shiftG, shiftB;

	if (g_100453c0)
	{
		if (DrawModelIndexed(bFullbright, pScratch))
			return;
	}

	pUV = &g_100453dc->m_pUVs[g_100453d0 * 6];
	pTri = &g_100453dc->m_pTris[g_100453d0 * 2];
	nTris = g_100453dc->m_nTris - g_100453d0 * 2;
	pOut = verts;
	pEnd = &verts[1500];
	ppVerts = g_10045334;
	while (nTris--)
	{
		if (g_10045364[pTri->m_iNode])
		{
			pTriVerts[0] = ppVerts[pTri->m_Indices[0]];
			pTriVerts[1] = ppVerts[pTri->m_Indices[1]];
			pTriVerts[2] = ppVerts[pTri->m_Indices[2]];

			if ((pTriVerts[1]->m_vPos.x - pTriVerts[0]->m_vPos.x) * (pTriVerts[2]->m_vPos.y - pTriVerts[0]->m_vPos.y) -
				(pTriVerts[1]->m_vPos.y - pTriVerts[0]->m_vPos.y) * (pTriVerts[2]->m_vPos.x - pTriVerts[0]->m_vPos.x) > 0.7f)
			{
				SetupModelVert(&pOut[0], pTriVerts[0], &pUV[0], fnUV, fnVert);

				SetupModelVert(&pOut[1], pTriVerts[1], &pUV[1], fnUV, fnVert);

				SetupModelVert(&pOut[2], pTriVerts[2], &pUV[2], fnUV, fnVert);

				pOut += 3;

				if (pOut == pEnd)
				{
					nVerts = pOut - verts;
					g_nModelTrisDrawn += nVerts / 3;
					DRAW_MODEL_BATCH(verts, nVerts);

					if (bFullbright)
					{
						g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_DECAL);
						g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
						if (g_CV_FogEnable)
							g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);

						DRAW_MODEL_BATCH(verts, nVerts);

						g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE);
						g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
						if (g_CV_FogEnable)
							g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
					}
					else
					{
						if (g_100453bc)
						{
							nVerts = pOut - verts;
							pVert = verts;
							shiftR = (unsigned char)GetTextureLOD(g_100453d8->m_ColorR);
							shiftG = (unsigned char)GetTextureLOD(g_100453d8->m_ColorG);
							shiftB = (unsigned char)GetTextureLOD(g_100453d8->m_ColorB);
							for (i = nVerts; i; i--)
							{
								CLR(pVert, 2) = (unsigned char)((DWORD)CLR(pVert, 2) >> shiftR);
								CLR(pVert, 1) = (unsigned char)((DWORD)CLR(pVert, 1) >> shiftG);
								CLR(pVert, 0) = (unsigned char)((DWORD)CLR(pVert, 0) >> shiftB);
								pVert++;
							}

							g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
							DRAW_MODEL_BATCH(verts, pOut - verts);
							g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
						}
					}

					pOut = verts;
				}
			}
		}

		pTri++;
		pUV += 3;
	}

	if (pOut != verts)
	{
		nVerts = pOut - verts;
		g_nModelTrisDrawn += nVerts / 3;
		DRAW_MODEL_BATCH(verts, nVerts);

		if (bFullbright)
		{
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_DECAL);
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
			if (g_CV_FogEnable)
				g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);

			DRAW_MODEL_BATCH(verts, nVerts);

			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE);
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
			if (g_CV_FogEnable)
				g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
		}
		else
		{
			if (g_100453bc)
			{
				pVert = verts;
				shiftR = (unsigned char)GetTextureLOD(g_100453d8->m_ColorR);
				shiftG = (unsigned char)GetTextureLOD(g_100453d8->m_ColorG);
				shiftB = (unsigned char)GetTextureLOD(g_100453d8->m_ColorB);
				for (i = nVerts; i; i--)
				{
					CLR(pVert, 2) = (unsigned char)((DWORD)CLR(pVert, 2) >> shiftR);
					CLR(pVert, 1) = (unsigned char)((DWORD)CLR(pVert, 1) >> shiftG);
					CLR(pVert, 0) = (unsigned char)((DWORD)CLR(pVert, 0) >> shiftB);
					pVert++;
				}

				g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
				DRAW_MODEL_BATCH(verts, pOut - verts);
				g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
			}
		}
	}
}


// The clip helpers (as PH d3d_clip.h, without the epsilon test).

inline void LerpClipVert(ClipVert *a, ClipVert *b, ClipVert *dst, float t)
{
	dst->m_fU = (b->m_fU - a->m_fU) * t + a->m_fU;
	dst->m_fV = (b->m_fV - a->m_fV) * t + a->m_fV;
	CLR(dst, 2) = (unsigned char)RoundF(CLR(a, 2) + (CLR(b, 2) - CLR(a, 2)) * t);
	CLR(dst, 1) = (unsigned char)RoundF(CLR(a, 1) + (CLR(b, 1) - CLR(a, 1)) * t);
	CLR(dst, 0) = (unsigned char)RoundF(CLR(a, 0) + (CLR(b, 0) - CLR(a, 0)) * t);
	CLR(dst, 3) = (unsigned char)RoundF(CLR(a, 3) + (CLR(b, 3) - CLR(a, 3)) * t);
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
#define CLIP_PLANE(NAME, ADDR, INSIDE, EDGE) \
int NAME(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut) \
{ \
	unsigned long inside[50]; \
	ClipVert *pV, *pEnd, *pPrev, *pCur, *pOutStart; \
	unsigned long *pFlag; \
	long nInside, i, iPrev; \
	float t; \
 \
	nInside = 0; \
	++g_nClipTests; \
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
				ClipVert *pCopy = (*ppOut)++; \
 \
				pCopy->m_vPos.x = pPrev->m_vPos.x; \
				pCopy->m_vPos.y = pPrev->m_vPos.y; \
				pCopy->m_vPos.z = pPrev->m_vPos.z; \
				pCopy->m_fRHW = pPrev->m_fRHW; \
				pCopy->m_Diffuse = pPrev->m_Diffuse; \
				pCopy->m_Specular = pPrev->m_Specular; \
				pCopy->m_fU = pPrev->m_fU; \
				pCopy->m_fV = pPrev->m_fV; \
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

// ----------------------------------------------------------------------- //
//	ROUTINE:	ClipNear .. ClipFar   [0x10005f20 .. 0x10006d10]
// ----------------------------------------------------------------------- //

CLIP_PLANE(ClipNear,	0x10005f20, (pV->m_vPos.z >= g_ViewParams.m_NearZ),	ClipEdgeNear)
CLIP_PLANE(ClipLeft,	0x100061f0, (-pV->m_vPos.z < pV->m_vPos.x),			ClipEdgeLeft)
CLIP_PLANE(ClipTop,		0x100064c0, (pV->m_vPos.y < pV->m_vPos.z),			ClipEdgeTop)
CLIP_PLANE(ClipRight,	0x10006780, (pV->m_vPos.x < pV->m_vPos.z),			ClipEdgeRight)
CLIP_PLANE(ClipBottom,	0x10006a40, (-pV->m_vPos.z < pV->m_vPos.y),			ClipEdgeBottom)
CLIP_PLANE(ClipFar,		0x10006d10, (pV->m_vPos.z <= g_ViewParams.m_FarZ),	ClipEdgeFar)


// Transforms a model vertex to the screen for the shadow draw. The z
// for the depth gets an offset (fZOffset).
inline void ProjectShadowVert(ClipVert *pDest, DVector *pPos, double fZOffset, DWORD color)
{
	float (*m)[4] = g_ViewParams.m_mTransform;
	float z, rhw;

	rhw = 1.0f / (m[3][0]*pPos->x + pPos->y*m[3][1] + pPos->z*m[3][2] + m[3][3]);
	pDest->m_fRHW = rhw;
	pDest->m_vPos.x = (m[0][0]*pPos->x + m[0][1]*pPos->y + m[0][2]*pPos->z + m[0][3]) * rhw;
	pDest->m_vPos.y = (m[1][0]*pPos->x + m[1][1]*pPos->y + m[1][2]*pPos->z + m[1][3]) * rhw;
	z = (float)(pPos->z + fZOffset);
	rhw = 1.0f / (m[3][0]*pPos->x + m[3][1]*pPos->y + z*m[3][2] + m[3][3]);
	pDest->m_fRHW = rhw;
	pDest->m_vPos.z = (m[2][0]*pPos->x + m[2][1]*pPos->y + z*m[2][2] + m[2][3]) * rhw;
	pDest->m_Diffuse = color;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModelShadow   [0x10006fe0]
//
//	PURPOSE:	Draws the visible front triangles of the model piece flat in
//				one color, with a z offset that grows for each triangle.
//
//	NEAR: the float code is the same; retail puts pTriVerts after verts
//	on the stack (ours before) and keeps the triangle count in a stack
//	slot; the flush arguments are scheduled in a different order.
// ----------------------------------------------------------------------- //

void d3d_DrawModelShadow(DWORD color)
{
	ClipVert verts[1500];
	ClipVert *pOut, *pEnd, **ppVerts;
	ModelTri *pTri, *pTriEnd;
	long nTris, nVerts;
	double fZOffset, fZStep;

	pTri = &g_100453dc->m_pTris[g_100453d0 * 2];
	pTriEnd = &g_100453dc->m_pTris[g_100453dc->m_nTris];
	pEnd = &verts[1500];
	nTris = pTriEnd - pTri;
	pOut = verts;
	ppVerts = g_10045334;
	fZStep = g_CV_ShadowZRange / (double)((DWORD)(nTris * 3) / 4);
	fZOffset = -g_CV_ShadowZRange;

	while (nTris--)
	{
		if (g_10045364[pTri->m_iNode])
		{
			ClipVert *pTriVerts[3];

			pTriVerts[0] = ppVerts[pTri->m_Indices[0]];
			pTriVerts[1] = ppVerts[pTri->m_Indices[1]];
			pTriVerts[2] = ppVerts[pTri->m_Indices[2]];

			if ((pTriVerts[1]->m_vPos.x - pTriVerts[0]->m_vPos.x) * (pTriVerts[2]->m_vPos.y - pTriVerts[0]->m_vPos.y) -
				(pTriVerts[1]->m_vPos.y - pTriVerts[0]->m_vPos.y) * (pTriVerts[2]->m_vPos.x - pTriVerts[0]->m_vPos.x) > 0.7f)
			{
				ProjectShadowVert(&pOut[0], &pTriVerts[0]->m_vPos, fZOffset, color);
				ProjectShadowVert(&pOut[1], &pTriVerts[1]->m_vPos, fZOffset, color);
				ProjectShadowVert(&pOut[2], &pTriVerts[2]->m_vPos, fZOffset, color);
				fZOffset += fZStep;
				pOut += 3;

				if (pOut == pEnd)
				{
					nVerts = pOut - verts;
					g_nModelTrisDrawn += nVerts / 3;
					g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, verts, nVerts,
						D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
					pOut = verts;
				}
			}
		}

		pTri++;
	}

	if (pOut != verts)
	{
		nVerts = pOut - verts;
		g_nModelTrisDrawn += nVerts / 3;
		g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, verts, nVerts,
			D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ReleaseModelVB   [0x10007530]
// ----------------------------------------------------------------------- //

void d3d_ReleaseModelVB()
{
	if (g_pModelVB)
	{
		g_pModelVB->Release();
		g_pModelVB = NULL;
	}

	g_nModelVBVerts = 0;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	DrawModelIndexed   [0x10007560]
//
//	PURPOSE:	Draws the visible triangles of the model piece with one
//				DrawIndexedPrimitive.
//
//	NEAR: retail stores the arguments nIndices and pVerts of the first
//	DrawIndexedPrimitive before the idiv of the triangle counter and keeps
//	g_100453dc in ebp; the rest has the same shape.
// ----------------------------------------------------------------------- //

int DrawModelIndexed(int bFullbright, ClipVert *pScratch)
{
	DWORD nIndices, nNewSize, nTris, nVerts;
	ModelTri *pTri;
	WORD *pOut;
	ClipVert *pVerts, *pVert, **ppVerts;
	unsigned char *pNodeFlags;
	DWORD i, shiftR, shiftG, shiftB;

	nIndices = g_100453dc->m_nTris * 3;
	if (nIndices > g_10045358)
	{
		nNewSize = nIndices + 1000;

		dfree(g_1004535c);
		g_1004535c = (WORD*)dalloc(nNewSize * sizeof(WORD));
		if (!g_1004535c)
		{
			g_10045358 = 0;
			return(FALSE);
		}

		g_10045358 = nNewSize;
	}

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_CCW);

	pNodeFlags = g_10045364;
	pTri = &g_100453dc->m_pTris[g_100453d0 * 2];
	nTris = g_100453dc->m_nTris - g_100453d0 * 2;
	pOut = g_1004535c;
	pVerts = g_10045354;
	ppVerts = g_10045334;
	while (nTris)
	{
		if (pNodeFlags[pTri->m_iNode])
		{
			pOut[0] = (WORD)(ppVerts[pTri->m_Indices[0]] - pVerts);
			pOut[1] = (WORD)(ppVerts[pTri->m_Indices[1]] - pVerts);
			pOut[2] = (WORD)(ppVerts[pTri->m_Indices[2]] - pVerts);
			pOut += 3;
		}

		pTri++;
		nTris--;
	}

	if (pOut != g_1004535c)
	{
		nIndices = pOut - g_1004535c;
		g_nModelTrisDrawn += (long)nIndices / 3;

		g_pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, pVerts,
			g_100453d0 + (g_100453dc->m_nVerts - g_100453dc->m_pLODVerts[g_100453d0]), g_1004535c, nIndices, D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);

		if (bFullbright)
		{
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_DECAL);
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
			if (g_CV_FogEnable)
				g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);

			g_pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, pVerts,
				g_100453d0 + (g_100453dc->m_nVerts - g_100453dc->m_pLODVerts[g_100453d0]),
				g_1004535c, nIndices, D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);

			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE);
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
			if (g_CV_FogEnable)
				g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
		}
		else
		{
			if (g_100453bc)
			{
				nVerts = g_100453d0 + (g_100453dc->m_nVerts - g_100453dc->m_pLODVerts[g_100453d0]);
				pVert = pVerts;
				shiftR = (unsigned char)GetTextureLOD(g_100453d8->m_ColorR);
				shiftG = (unsigned char)GetTextureLOD(g_100453d8->m_ColorG);
				shiftB = (unsigned char)GetTextureLOD(g_100453d8->m_ColorB);
				for (i = nVerts; i; i--)
				{
					CLR(pVert, 2) = (unsigned char)((DWORD)CLR(pVert, 2) >> shiftR);
					CLR(pVert, 1) = (unsigned char)((DWORD)CLR(pVert, 1) >> shiftG);
					CLR(pVert, 0) = (unsigned char)((DWORD)CLR(pVert, 0) >> shiftB);
					pVert++;
				}

				g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
				g_pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, pVerts,
					g_100453d0 + (g_100453dc->m_nVerts - g_100453dc->m_pLODVerts[g_100453d0]),
					g_1004535c, nIndices, D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
				g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
			}
		}
	}

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	dl_Insert   [0x10007a00]
//
//	PURPOSE:	The SDK's dl_Insert (dlink.h, INLINE_FN). Retail has one
//				out-of-line copy at the end of this object, and only
//				d3d_SetTextureDirect (drawpsys_tri.cpp) calls it. icl puts
//				an "extern __inline" copy after the other functions of the
//				object. It is the first copy in link order, thus the linker
//				keeps it. (Which object of retail made this copy is not
//				certain: no function of this file uses dl_Insert.)
// ----------------------------------------------------------------------- //

class DLink
{
public:
	DLink		*m_pPrev, *m_pNext;
	void		*m_pData;
};

extern __inline void dl_Insert(DLink *pAfter, DLink *pLink)
{
	pLink->m_pPrev = pAfter;
	pLink->m_pNext = pAfter->m_pNext;
	pLink->m_pPrev->m_pNext = pLink->m_pNext->m_pPrev = pLink;
}


// STUBS for the link test only. Remove each one when its function is
// written.

void DrawModelTris_11C0(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch) {}		// 0x100011c0
void DrawModelTris_2C60(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch) {}		// 0x10002c60
void __fastcall NullVertFn(ClipVert *pDest, ClipVert *pSrc) {}		// 0x10009380 (ICF)
void d3d_DrawModelShadowClip(DWORD color) {}		// 0x10004d30 (the shadow with clipping; drawmodelshadows.cpp calls it)
