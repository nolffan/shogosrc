// drawmodel_tri.cpp -- model triangle setup, draw and clip.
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
//   0x100011c0  6816  DrawModelTrisReallyClose (NEAR; FLAG_REALLYCLOSE models)
//   0x10002c60  6288  DrawModelTrisClip (NEAR; with clipping)
//   0x100044f0  2112  DrawModelTrisNoClip (NEAR; no clipping)
//   0x10004d30  4592  d3d_DrawModelShadowClip (NEAR; with clipping)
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
#ifdef BLOOD2
extern "C" char				*g_10045364;	// a flag for each node: draw its triangles
#else
extern "C" unsigned char	*g_10045364;	// a flag for each node: draw its triangles
#endif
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

// The SDK's _CVector (DVector.h). Only its default constructor is here:
// with it, icl keeps the vector locals in memory (as retail).
template<class T> class _CVector
{
public:
	_CVector() {}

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

#ifdef BLOOD2

// Blood II has its own copy in this file, and the draw functions are
// inline functions: d3d_DrawModelTris has DrawModelTrisNoClip (with
// DrawModelIndexed) in its body two times. The other two are too large for
// the inliner and stay calls with pushed arguments.
static void __fastcall ModelNullVertFn(ClipVert *pDest, ClipVert *pSrc);	// 0x10005200
#define NullVertFn		ModelNullVertFn
inline void DrawModelTrisReallyClose(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch);
inline void DrawModelTrisClip(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch);
inline void DrawModelTrisNoClip(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch);
#define g_pfnDrawNoClip	DrawModelTrisNoClip
#define TRI_INLINE		inline
inline int DrawModelIndexed(int bFullbright, ClipVert *pScratch);

#else

#define TRI_INLINE
void	__fastcall NullVertFn(ClipVert *pDest, ClipVert *pSrc);	// 0x10009380 (drawpsys_tri.cpp)
void	DrawModelTrisReallyClose(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch);
void	DrawModelTrisClip(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch);
void	DrawModelTrisNoClip(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch);
// A call through this pointer is a direct call with pushed arguments, and
// icl /Qip then makes no register entry for DrawModelTrisNoClip.
static void (* const g_pfnDrawNoClip)(int, SetUVFn, SetUVFn, VertFn, ClipVert*) = DrawModelTrisNoClip;
int		DrawModelIndexed(int bFullbright, ClipVert *pScratch);

#endif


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



// Retail has no /Qip register entry for the functions of this file that
// other functions of this file call before their definition (the draw
// functions, DrawModelIndexed and the clippers): their callers push the
// arguments. icl /Qip does not make a register entry for a function that
// takes the address of a parameter. This expression takes the address
// and makes no code.
#ifdef BLOOD2
	#define STACK_ENTRY_ONLY(param)
#else
	#define STACK_ENTRY_ONLY(param)		if (0) (void)&(param)
#endif

#ifdef BLOOD2

// The clippers, the clip of a polygon and the test of a triangle.
#define CLIPPOLY_PROJECTION	g_ViewParams.m_mTransform
#define CLIPPOLY_PROJECTBIASED	d3d_ProjectBiasedVert
#include "clippoly.h"

#else

// The clip planes (the bits of g_ClipFlags).
#define CPLANE_NEAR			0x01
#define CPLANE_FAR			0x02
#define CPLANE_LEFT			0x04
#define CPLANE_TOP			0x08
#define CPLANE_RIGHT		0x10
#define CPLANE_BOTTOM		0x20

// The tests "the vertex is on the inner side of the plane" (view space).
#define INSIDE_NEAR(v)		((v)->m_vPos.z >= g_ViewParams.m_NearZ)
#define INSIDE_LEFT(v)		(-(v)->m_vPos.z < (v)->m_vPos.x)
#define INSIDE_TOP(v)		((v)->m_vPos.y < (v)->m_vPos.z)
#define INSIDE_RIGHT(v)		((v)->m_vPos.x < (v)->m_vPos.z)
#define INSIDE_BOTTOM(v)	(-(v)->m_vPos.z < (v)->m_vPos.y)
#define INSIDE_FAR(v)		((v)->m_vPos.z <= g_ViewParams.m_FarZ)

#define CLASSIFY_PLANE(PLANE, INSIDE, REST) \
	if (nFlags & (PLANE)) \
	{ \
		n = INSIDE(pV0) + INSIDE(pV1) + INSIDE(pV2); \
		if (n == 0) \
			return(1); \
		if (n != 3) \
		{ \
			*pnClip = nFlags & (REST); \
			return(2); \
		} \
	}

// Classifies a view space triangle against the planes in nFlags.
// Returns 0 when the triangle is fully inside, 1 when it is fully
// outside one plane, and 2 when it crosses a plane. For 2, *pnClip gets
// that plane and the planes that are not tested yet.
inline char ClassifyTri(ClipVert *pV0, ClipVert *pV1, ClipVert *pV2, DWORD nFlags, DWORD *pnClip)
{
	long n;

	CLASSIFY_PLANE(CPLANE_NEAR, INSIDE_NEAR,
		CPLANE_NEAR|CPLANE_FAR|CPLANE_LEFT|CPLANE_TOP|CPLANE_RIGHT|CPLANE_BOTTOM)
	CLASSIFY_PLANE(CPLANE_LEFT, INSIDE_LEFT,
		CPLANE_FAR|CPLANE_LEFT|CPLANE_TOP|CPLANE_RIGHT|CPLANE_BOTTOM)
	CLASSIFY_PLANE(CPLANE_TOP, INSIDE_TOP,
		CPLANE_FAR|CPLANE_TOP|CPLANE_RIGHT|CPLANE_BOTTOM)
	CLASSIFY_PLANE(CPLANE_RIGHT, INSIDE_RIGHT,
		CPLANE_FAR|CPLANE_RIGHT|CPLANE_BOTTOM)
	CLASSIFY_PLANE(CPLANE_BOTTOM, INSIDE_BOTTOM,
		CPLANE_FAR|CPLANE_BOTTOM)
	CLASSIFY_PLANE(CPLANE_FAR, INSIDE_FAR,
		CPLANE_FAR)

	return(0);
}

#endif

// The facing of a view space triangle after the divide by z. It uses
// the locals fRHW[3], v0, v1 and v2 of the caller.
#define TRI_FACING(pV0, pV1, pV2) \
	fRHW[0] = 1.0f / (pV0)->m_vPos.z; \
	fRHW[1] = 1.0f / (pV1)->m_vPos.z; \
	fRHW[2] = 1.0f / (pV2)->m_vPos.z; \
	v0.x = (pV0)->m_vPos.x * fRHW[0]; \
	v0.y = (pV0)->m_vPos.y * fRHW[0]; \
	v1.x = (pV1)->m_vPos.x * fRHW[1] - v0.x; \
	v1.y = (pV1)->m_vPos.y * fRHW[1] - v0.y; \
	v2.x = (pV2)->m_vPos.x * fRHW[2] - v0.x; \
	v2.y = (pV2)->m_vPos.y * fRHW[2] - v0.y; \
	fFacing = v2.x * v1.y - v2.y * v1.x;

#ifndef BLOOD2

// The clippers (below).
int ClipNear(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10005f20
int ClipLeft(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100061f0
int ClipTop(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);			// 0x100064c0
int ClipRight(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006780
int ClipBottom(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006a40
int ClipFar(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);			// 0x10006d10

// Clips a polygon against the planes in nClipFlags, into the clip
// scratch buffer. Returns FALSE when nothing is left.
inline int ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut, *pVerts;
	int nVerts;
	unsigned char cNear, cLeft, cTop, cRight, cBottom, cFar;

	pOut = g_pClipScratch;
	pVerts = *ppVerts;
	nVerts = *pnVerts;

	if (nClipFlags & CPLANE_NEAR)
	{
		if (!ClipNear(&cNear, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if (nClipFlags & CPLANE_LEFT)
	{
		if (!ClipLeft(&cLeft, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if (nClipFlags & CPLANE_TOP)
	{
		if (!ClipTop(&cTop, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if (nClipFlags & CPLANE_RIGHT)
	{
		if (!ClipRight(&cRight, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if (nClipFlags & CPLANE_BOTTOM)
	{
		if (!ClipBottom(&cBottom, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if (!(nClipFlags & CPLANE_FAR) || ClipFar(&cFar, &pVerts, &nVerts, &pOut))
	{
		*ppVerts = pVerts;
		*pnVerts = nVerts;
		return(TRUE);
	}

	return(FALSE);
}

#endif

// Transforms a model vertex to the screen for the shadow draw. The z
// for the depth gets an offset (fZOffset).
#ifdef BLOOD2

inline void d3d_ProjectShadowVert(DVector *pPos, ClipVert *pDest, float fZOffset)
{
	float (*m)[4] = g_ViewParams.m_mTransform;
	float z, rhw;

	rhw = 1.0f / (m[3][0]*pPos->x + m[3][1]*pPos->y + m[3][2]*pPos->z + m[3][3]);
	pDest->m_fRHW = rhw;
	pDest->m_vPos.x = (m[0][0]*pPos->x + m[0][1]*pPos->y + m[0][2]*pPos->z + m[0][3]) * rhw;
	pDest->m_vPos.y = (m[1][0]*pPos->x + m[1][1]*pPos->y + m[1][2]*pPos->z + m[1][3]) * rhw;
	z = pPos->z + fZOffset;
	rhw = 1.0f / (m[3][0]*pPos->x + m[3][1]*pPos->y + m[3][2]*z + m[3][3]);
	pDest->m_fRHW = rhw;
	pDest->m_vPos.z = (m[2][0]*pPos->x + m[2][1]*pPos->y + m[2][2]*z + m[2][3]) * rhw;
}

// The same with a double offset, for d3d_DrawModelShadow: retail loads the
// double again for each vertex there.
inline void d3d_ProjectShadowVertInline(DVector *pPos, ClipVert *pDest, double fZOffset)
{
	float (*m)[4] = g_ViewParams.m_mTransform;
	float z, rhw;

	rhw = 1.0f / (m[3][0]*pPos->x + m[3][1]*pPos->y + m[3][2]*pPos->z + m[3][3]);
	pDest->m_fRHW = rhw;
	pDest->m_vPos.x = (m[0][0]*pPos->x + m[0][1]*pPos->y + m[0][2]*pPos->z + m[0][3]) * rhw;
	pDest->m_vPos.y = (m[1][0]*pPos->x + m[1][1]*pPos->y + m[1][2]*pPos->z + m[1][3]) * rhw;
	z = (float)(pPos->z + fZOffset);
	rhw = 1.0f / (m[3][0]*pPos->x + m[3][1]*pPos->y + m[3][2]*z + m[3][3]);
	pDest->m_fRHW = rhw;
	pDest->m_vPos.z = (m[2][0]*pPos->x + m[2][1]*pPos->y + m[2][2]*z + m[2][3]) * rhw;
}

#define PROJECT_SHADOW_VERT_INLINE(pDest, pPos, fZOffset, color) \
	d3d_ProjectShadowVertInline((pPos), (pDest), (fZOffset)); \
	(pDest)->m_Diffuse = (color);
#define PROJECT_SHADOW_VERT(pDest, pPos, fZOffset, color) \
	d3d_ProjectShadowVert((pPos), (pDest), (float)(fZOffset)); \
	(pDest)->m_Diffuse = (color);
#define CLASSIFY_TRI(pV0, pV1, pV2, nFlags, pnClip) \
	d3d_ClassifyTriangle((nFlags), (pnClip), (pV0), (pV1), (pV2))
typedef int TriClass;

#else

#define PROJECT_SHADOW_VERT(pDest, pPos, fZOffset, color) \
	ProjectShadowVert((pDest), (pPos), (fZOffset), (color));
#define PROJECT_SHADOW_VERT_INLINE	PROJECT_SHADOW_VERT
#define CLASSIFY_TRI(pV0, pV1, pV2, nFlags, pnClip) \
	ClassifyTri((pV0), (pV1), (pV2), (nFlags), (pnClip))
typedef char TriClass;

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

#endif


// Projects a clipped shadow vertex where it is (as ProjectShadowVert).
inline void ProjectShadowVertInPlace(ClipVert *p, double fZOffset, DWORD color)
{
	float (*m)[4] = g_ViewParams.m_mTransform;
	DVector vPos;
	float rhw;

	rhw = 1.0f / (m[3][0]*p->m_vPos.x + m[3][1]*p->m_vPos.y + m[3][2]*p->m_vPos.z + m[3][3]);
	p->m_fRHW = rhw;
	vPos.x = (m[0][0]*p->m_vPos.x + m[0][1]*p->m_vPos.y + m[0][2]*p->m_vPos.z + m[0][3]) * rhw;
	vPos.y = (m[1][0]*p->m_vPos.x + m[1][1]*p->m_vPos.y + m[1][2]*p->m_vPos.z + m[1][3]) * rhw;
	p->m_vPos.z = (float)(p->m_vPos.z + fZOffset);
	rhw = 1.0f / (m[3][0]*p->m_vPos.x + m[3][1]*p->m_vPos.y + p->m_vPos.z*m[3][2] + m[3][3]);
	p->m_fRHW = rhw;
	p->m_vPos.z = (m[2][0]*p->m_vPos.x + m[2][1]*p->m_vPos.y + p->m_vPos.z*m[2][2] + m[2][3]) * rhw;
	p->m_vPos.x = vPos.x;
	p->m_vPos.y = vPos.y;
	p->m_Diffuse = color;
}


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


#ifdef BLOOD2

// The empty vertex callback   [0x10005200]
static void __fastcall ModelNullVertFn(ClipVert *pDest, ClipVert *pSrc)
{
}

#endif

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
			DrawModelTrisReallyClose(bFullbright, SetUV_FromVert, SetUV2_FromVert, NullVertFn, &scratch);
		else
			DrawModelTrisReallyClose(bFullbright, SetUV_FromPair, SetUV2_FromPair, NullVertFn, &scratch);
	}
	else if (g_ClipFlags & 0x3f)
	{
		if (bVertUV)
			DrawModelTrisClip(bFullbright, SetUV_FromVert, SetUV2_FromVert, NullVertFn, &scratch);
		else
			DrawModelTrisClip(bFullbright, SetUV_FromPair, SetUV2_FromPair, NullVertFn, &scratch);
	}
	else
	{
		if (bVertUV)
			g_pfnDrawNoClip(bFullbright, SetUV_FromVert, SetUV2_FromVert, NullVertFn, &scratch);
		else
			g_pfnDrawNoClip(bFullbright, SetUV_FromPair, SetUV2_FromPair, NullVertFn, &scratch);
	}
}


// The draw of a batch of model triangles: the base pass, and the light
// pass or the fullbright pass.
#define DRAW_MODEL_BATCH(pVerts, nVerts) \
	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, (pVerts), (nVerts), \
		D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT)


// Copies a model vertex to the draw buffer and sets its texture
// coordinates. A macro: an inline function makes copies of fnUV and
// fnVert on the stack, retail calls them through the arguments.
#define SETUP_MODEL_VERT(pDst, pSrc, pTexUV) \
	(pDst)->m_vPos.x = (pSrc)->m_vPos.x; \
	(pDst)->m_vPos.y = (pSrc)->m_vPos.y; \
	(pDst)->m_vPos.z = (pSrc)->m_vPos.z; \
	(pDst)->m_fRHW = (pSrc)->m_fRHW; \
	(pDst)->m_Diffuse = (pSrc)->m_Diffuse; \
	fnUV((pDst), (pSrc), (pTexUV)); \
	fnVert((pDst), (pSrc));

// Draws a batch of model triangles (pVerts to pEnd): the base pass, then
// the fullbright pass or the added light pass.
#ifdef BLOOD2

// A draw vertex with the color as bytes.
struct ModelColorVert
{
	float			m_Pos[4];			// +0x00
	BYTE			m_B, m_G, m_R, m_A;	// +0x10
	DWORD			m_Specular;			// +0x14
	float			m_fU, m_fV;			// +0x18
};

// An inline function with the end of the batch as its argument (retail
// computes the count again for each use). With this text it has 226 counts
// in the measure of the compiler's inliner, whose limit is 230: the color
// as BYTE fields and BYTE shifts keep it below the limit.
#define MODEL_BATCH_BODY(COUNT) \
	ModelColorVert *pVert; \
	long i; \
	BYTE shiftR, shiftG, shiftB; \
 \
	g_nModelTrisDrawn += (COUNT) / 3; \
	DRAW_MODEL_BATCH(pVerts, (COUNT)); \
 \
	if (bFullbright) \
	{ \
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_DECAL); \
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE); \
		if (g_CV_FogEnable) \
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE); \
 \
		DRAW_MODEL_BATCH(pVerts, (COUNT)); \
 \
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATEALPHA); \
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE); \
		if (g_CV_FogEnable) \
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE); \
	} \
	else \
	{ \
		if (g_100453bc) \
		{ \
			pVert = (ModelColorVert*)pVerts; \
			i = (COUNT); \
			shiftR = GetTextureLOD(g_100453d8->m_ColorR); \
			shiftG = GetTextureLOD(g_100453d8->m_ColorG); \
			shiftB = GetTextureLOD(g_100453d8->m_ColorB); \
			for (; i; i--) \
			{ \
				pVert->m_R >>= shiftR; \
				pVert->m_G >>= shiftG; \
				pVert->m_B >>= shiftB; \
				pVert++; \
			} \
 \
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE); \
			DRAW_MODEL_BATCH(pVerts, (COUNT)); \
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE); \
		} \
	}

inline void DrawModelBatch(ClipVert *pVerts, ClipVert *pEnd, int bFullbright)
{
	MODEL_BATCH_BODY(pEnd - pVerts)
}

// The same for a full buffer: the count is a constant.
inline void DrawModelFullBatch(ClipVert *pVerts, long nVerts, int bFullbright)
{
	MODEL_BATCH_BODY(nVerts)
}

// The end of a batch, as DrawModelBatch gets it.
#define BATCH_END(p)	(p)

#else

// The retail code had this as a function that the compiler puts in line:
// /Qip does not put a function in line in a function that it puts in line,
// thus GetTextureLOD stays a call.
inline void DrawModelBatch(ClipVert *pVerts, long nVerts, int bFullbright)
{
	ClipVert *pVert;
	long i;
	DWORD shiftR, shiftG, shiftB;

	g_nModelTrisDrawn += nVerts / 3;
	DRAW_MODEL_BATCH(pVerts, nVerts);

	if (bFullbright)
	{
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_DECAL);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
		if (g_CV_FogEnable)
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);

		DRAW_MODEL_BATCH(pVerts, nVerts);

		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATEALPHA);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
		if (g_CV_FogEnable)
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
	}
	else
	{
		if (g_100453bc)
		{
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
			DRAW_MODEL_BATCH(pVerts, nVerts);
			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
		}
	}
}

#define BATCH_END(p)	((p) - verts)
#define DrawModelFullBatch	DrawModelBatch

#endif


// Projects a view space vertex into a draw vertex (PH PROJECT_VERT).
inline void ProjectVert(ClipVert *pOut, ClipVert *pIn)
{
	float (*m)[4] = g_ViewParams.m_mTransform;
	float rhw;

	rhw = 1.0f / (m[3][0]*pIn->m_vPos.x + m[3][1]*pIn->m_vPos.y + m[3][2]*pIn->m_vPos.z + m[3][3]);
	pOut->m_vPos.x = (m[0][0]*pIn->m_vPos.x + m[0][1]*pIn->m_vPos.y + m[0][2]*pIn->m_vPos.z + m[0][3]) * rhw;
	pOut->m_vPos.y = (m[1][0]*pIn->m_vPos.x + m[1][1]*pIn->m_vPos.y + m[1][2]*pIn->m_vPos.z + m[1][3]) * rhw;
	pOut->m_vPos.z = (m[2][0]*pIn->m_vPos.x + m[2][1]*pIn->m_vPos.y + m[2][2]*pIn->m_vPos.z + m[2][3]) * rhw;
	pOut->m_fRHW = rhw;
}

// Projects a model vertex and sets its color and texture coordinates.
#define PROJECT_MODEL_VERT(_pDest, _pSrc, _pTexUV) \
	{ \
		ClipVert *pDest = (_pDest), *pSrc = (_pSrc); \
 \
		ProjectVert(pDest, pSrc); \
		pDest->m_Diffuse = pSrc->m_Diffuse; \
		fnUV(pDest, pSrc, (_pTexUV)); \
		fnVert(pDest, pSrc); \
	}

// Projects a clipped vertex where it is.
inline void ProjectVertInPlace(ClipVert *pVert)
{
	float (*m)[4] = g_ViewParams.m_mTransform;
	DVector vPos;
	float rhw;

	rhw = 1.0f / (m[3][0]*pVert->m_vPos.x + m[3][1]*pVert->m_vPos.y + m[3][2]*pVert->m_vPos.z + m[3][3]);
	vPos.x = (m[0][0]*pVert->m_vPos.x + m[0][1]*pVert->m_vPos.y + m[0][2]*pVert->m_vPos.z + m[0][3]) * rhw;
	vPos.y = (m[1][0]*pVert->m_vPos.x + m[1][1]*pVert->m_vPos.y + m[1][2]*pVert->m_vPos.z + m[1][3]) * rhw;
	vPos.z = (m[2][0]*pVert->m_vPos.x + m[2][1]*pVert->m_vPos.y + m[2][2]*pVert->m_vPos.z + m[2][3]) * rhw;
	pVert->m_vPos.x = vPos.x;
	pVert->m_vPos.y = vPos.y;
	pVert->m_vPos.z = vPos.z;
	pVert->m_fRHW = rhw;
}

#ifdef BLOOD2

#define ProjectVertPushed(pOut, pIn, fPushZ)	d3d_ProjectBiasedVert((pOut), (pIn), (fPushZ), 0)

#else

// Projects a view space position. x and y come from the position, z and
// rhw from the position pushed back by fPushZ (the models that are really
// close to the view, such as the weapon of the player).
inline void ProjectVertPushed(ClipVert *pOut, DVector *pIn, float fPushZ)
{
	float (*m)[4] = g_ViewParams.m_mTransform;
	DVector vPos;
	float rhw, fZ;

	rhw = 1.0f / (m[3][0]*pIn->x + m[3][1]*pIn->y + m[3][2]*pIn->z + m[3][3]);
	vPos.x = (m[0][0]*pIn->x + m[0][1]*pIn->y + m[0][2]*pIn->z + m[0][3]) * rhw;
	vPos.y = (m[1][0]*pIn->x + m[1][1]*pIn->y + m[1][2]*pIn->z + m[1][3]) * rhw;
	fZ = fPushZ + pIn->z;
	rhw = 1.0f / (m[3][0]*pIn->x + m[3][1]*pIn->y + m[3][2]*fZ + m[3][3]);
	vPos.z = (m[2][0]*pIn->x + m[2][1]*pIn->y + m[2][2]*fZ + m[2][3]) * rhw;
	pOut->m_fRHW = rhw;
	pOut->m_vPos.x = vPos.x;
	pOut->m_vPos.y = vPos.y;
	pOut->m_vPos.z = vPos.z;
}

#endif

// The z push of the models that are really close to the view.
#define REALLYCLOSE_ZPUSH	7.0f

// Projects a model vertex with the z push and sets its color and texture
// coordinates.
#define PUSH_MODEL_VERT(_pDest, _pSrc, _pTexUV) \
	{ \
		ClipVert *pDest = (_pDest), *pSrc = (_pSrc); \
 \
		ProjectVertPushed(pDest, &pSrc->m_vPos, REALLYCLOSE_ZPUSH); \
		pDest->m_Diffuse = pSrc->m_Diffuse; \
		fnUV(pDest, pSrc, (_pTexUV)); \
		fnVert(pDest, pSrc); \
	}

// Copies the view space position, the color and the texture coordinates
// of a model vertex to a clip vertex. The clip vertex gets its texture
// coordinates from fnUV2.
#define SETUP_CLIP_VERT(pDst, pSrc, pTexUV) \
	(pDst)->m_vPos = (pSrc)->m_vPos; \
	(pDst)->m_Diffuse = (pSrc)->m_Diffuse; \
	fnUV2((pDst), (pSrc), (pTexUV)); \
	fnVert((pDst), (pSrc));


// ----------------------------------------------------------------------- //
//	ROUTINE:	DrawModelTrisReallyClose   [0x100011c0]
//
//	PURPOSE:	Draws the visible front triangles of a model that is really
//				close to the view (FLAG_REALLYCLOSE, the weapon of the
//				player). The triangles are clipped against the planes in
//				g_ClipFlags, and their depth is pushed back by
//				REALLYCLOSE_ZPUSH.
//
//	NEAR (Blood II, 0x10001000): 5840 bytes. All the instructions are the
//	same; the clip arguments and vPos have different stack slots. Tried:
//	the place and the type of vPos, a temporary, an inline function.
//
//	NEAR (Shogo): the frame, the calls and the control flow are the same.
//	The register allocation is different (retail keeps pTri in edi), and
//	retail loads the matrix again for the second rhw of
//	ProjectVertPushed (here the compiler uses the loaded values again).
// ----------------------------------------------------------------------- //

TRI_INLINE void DrawModelTrisReallyClose(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch)
{
	ClipVert verts[1500];
	ClipVert *pTriVerts[3];
	ClipVert *pOut, *pEnd, **ppVerts, *pVerts, *p, *pVertsEnd;
	ModelTri *pTri;
	UVPair *pUV;
	DWORD nClip;
	int nVerts, j;
	long nTris;
	TriClass nClass;
	float fRHW[3], fFacing;
	DVector v0, v1, v2;
	DVector vPos;

	STACK_ENTRY_ONLY(pScratch);

	pOut = verts;
	pEnd = &verts[1500];
	ppVerts = g_10045334;
	pUV = &g_100453dc->m_pUVs[g_100453d0 * 6];
	pTri = &g_100453dc->m_pTris[g_100453d0 * 2];
	nTris = g_100453dc->m_nTris - g_100453d0 * 2;
	while (nTris--)
	{
		if (g_10045364[pTri->m_iNode])
		{
			pTriVerts[0] = ppVerts[pTri->m_Indices[0]];
			pTriVerts[1] = ppVerts[pTri->m_Indices[1]];
			pTriVerts[2] = ppVerts[pTri->m_Indices[2]];

			nClass = CLASSIFY_TRI(pTriVerts[0], pTriVerts[1], pTriVerts[2], g_ClipFlags, &nClip);
			if (nClass == 0)
			{
				TRI_FACING(pTriVerts[0], pTriVerts[1], pTriVerts[2])
				if (fFacing > 0.0f)
				{
					PUSH_MODEL_VERT(&pOut[0], pTriVerts[0], &pUV[0])

					PUSH_MODEL_VERT(&pOut[1], pTriVerts[1], &pUV[1])

					PUSH_MODEL_VERT(&pOut[2], pTriVerts[2], &pUV[2])

					pOut += 3;

					if (pOut == pEnd)
					{
						DrawModelFullBatch(verts, 1500, bFullbright);
						pOut = verts;
					}
				}
			}
			else if (nClass == 2)
			{
				SETUP_CLIP_VERT(&pOut[0], pTriVerts[0], &pUV[0])
				SETUP_CLIP_VERT(&pOut[1], pTriVerts[1], &pUV[1])
				SETUP_CLIP_VERT(&pOut[2], pTriVerts[2], &pUV[2])
				pVerts = pOut;
				nVerts = 3;

				if (ClipPoly(nClip, &pVerts, &nVerts))
				{
					TRI_FACING(&pVerts[0], &pVerts[1], &pVerts[2])
					if (fFacing > 0.0f)
					{
						pVertsEnd = pVerts + nVerts;
						for (p = pVerts; p < pVertsEnd; p++)
						{
							vPos = p->m_vPos;
							ProjectVertPushed(p, &vPos, REALLYCLOSE_ZPUSH);
						}

						if (pOut + (nVerts - 2) * 3 >= pEnd)
						{
							DrawModelBatch(verts, BATCH_END(pOut), bFullbright);
							pOut = verts;
						}

						nVerts--;
						for (j = 1; j < nVerts; )
						{
							*pOut++ = pVerts[0];
							*pOut++ = pVerts[j];
							j++;
							*pOut++ = pVerts[j];
						}
					}
				}
			}
		}

		pUV += 3;
		pTri++;
	}

	if (pOut != verts)
	{
		DrawModelBatch(verts, BATCH_END(pOut), bFullbright);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	DrawModelTrisClip   [0x10002c60]
//
//	PURPOSE:	Draws the visible front triangles of the model piece and
//				clips them against the planes in g_ClipFlags.
//
//	Blood II (0x100026d0, 6608 bytes): identical.
//
//	NEAR (Shogo): the frame, the calls and the control flow are the same.
//	The register allocation is different (retail keeps pTri in edi and reads
//	pTriVerts through its address), and fRHW is at a different stack slot.
// ----------------------------------------------------------------------- //

TRI_INLINE void DrawModelTrisClip(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch)
{
	ClipVert verts[1500];
	ClipVert *pTriVerts[3];
	ClipVert *pOut, *pEnd, **ppVerts, *pVerts, *p, *pVertsEnd;
	ModelTri *pTri;
	UVPair *pUV;
	DWORD nClip;
	int nVerts, j;
	long nTris;
	TriClass nClass;
	float fRHW[3], fFacing;
	DVector v0, v1, v2;
	STACK_ENTRY_ONLY(pScratch);

	pOut = verts;
	pEnd = &verts[1500];
	ppVerts = g_10045334;
	pUV = &g_100453dc->m_pUVs[g_100453d0 * 6];
	pTri = &g_100453dc->m_pTris[g_100453d0 * 2];
	nTris = g_100453dc->m_nTris - g_100453d0 * 2;
	while (nTris--)
	{
		if (g_10045364[pTri->m_iNode])
		{
			pTriVerts[0] = ppVerts[pTri->m_Indices[0]];
			pTriVerts[1] = ppVerts[pTri->m_Indices[1]];
			pTriVerts[2] = ppVerts[pTri->m_Indices[2]];

			nClass = CLASSIFY_TRI(pTriVerts[0], pTriVerts[1], pTriVerts[2], g_ClipFlags, &nClip);
			if (nClass == 0)
			{
				TRI_FACING(pTriVerts[0], pTriVerts[1], pTriVerts[2])
				if (fFacing > 0.0f)
				{
					PROJECT_MODEL_VERT(&pOut[0], pTriVerts[0], &pUV[0])

					PROJECT_MODEL_VERT(&pOut[1], pTriVerts[1], &pUV[1])

					PROJECT_MODEL_VERT(&pOut[2], pTriVerts[2], &pUV[2])

					pOut += 3;

					if (pOut == pEnd)
					{
						DrawModelFullBatch(verts, 1500, bFullbright);
						pOut = verts;
					}
				}
			}
			else if (nClass == 2)
			{
				SETUP_CLIP_VERT(&pOut[0], pTriVerts[0], &pUV[0])
				SETUP_CLIP_VERT(&pOut[1], pTriVerts[1], &pUV[1])
				SETUP_CLIP_VERT(&pOut[2], pTriVerts[2], &pUV[2])
				pVerts = pOut;
				nVerts = 3;

				if (ClipPoly(nClip, &pVerts, &nVerts))
				{
					TRI_FACING(&pVerts[0], &pVerts[1], &pVerts[2])
					if (fFacing > 0.0f)
					{
						pVertsEnd = pVerts + nVerts;
						for (p = pVerts; p < pVertsEnd; p++)
						{
							ProjectVertInPlace(p);
						}

						if (pOut + (nVerts - 2) * 3 >= pEnd)
						{
							DrawModelBatch(verts, BATCH_END(pOut), bFullbright);
							pOut = verts;
						}

						nVerts--;
						for (j = 1; j < nVerts; )
						{
							*pOut++ = pVerts[0];
							*pOut++ = pVerts[j];
							j++;
							*pOut++ = pVerts[j];
						}
					}
				}
			}
		}

		pTri++;
		pUV += 3;
	}

	if (pOut != verts)
	{
		DrawModelBatch(verts, BATCH_END(pOut), bFullbright);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	DrawModelTrisNoClip   [0x100044f0]
//
//	PURPOSE:	Draws the visible front triangles of the model piece
//				without clipping.
//
//	Blood II: in line in d3d_DrawModelTris (0x10005250, 6848 bytes), which
//	is identical.
//
//	NEAR (Shogo): the same number of instructions (532). d3d_DrawModelTris calls
//	this function through a static const function pointer: then the call
//	pushes the arguments and icl makes no register entry (retail has
//	none), and the parameters are not taken by address. The differences
//	that remain: the order of the pTri and pUV setup, and retail's "lea"
//	of the stack address before "add esp" at the DrawPrimitive calls.
// ----------------------------------------------------------------------- //

TRI_INLINE void DrawModelTrisNoClip(int bFullbright, SetUVFn fnUV, SetUVFn fnUV2, VertFn fnVert, ClipVert *pScratch)
{
	ClipVert *pTriVerts[3];
	ClipVert verts[1500];
	ClipVert *pOut, *pEnd, **ppVerts;
	ModelTri *pTri;
	UVPair *pUV;
	long nTris;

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
				SETUP_MODEL_VERT(&pOut[0], pTriVerts[0], &pUV[0])

				SETUP_MODEL_VERT(&pOut[1], pTriVerts[1], &pUV[1])

				SETUP_MODEL_VERT(&pOut[2], pTriVerts[2], &pUV[2])

				pOut += 3;

				if (pOut == pEnd)
				{
					DrawModelBatch(verts, BATCH_END(pOut), bFullbright);
					pOut = verts;
				}
			}
		}

		pTri++;
		pUV += 3;
	}

	if (pOut != verts)
	{
		DrawModelBatch(verts, BATCH_END(pOut), bFullbright);
	}
}


// The draw of the shadow triangles in verts.
#define DRAW_SHADOW_BATCH(nVerts) \
	g_nModelTrisDrawn += (nVerts) / 3; \
	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, verts, (nVerts), \
		D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT)


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModelShadowClip   [0x10004d30]
//
//	PURPOSE:	Draws the shadow of the model piece (as d3d_DrawModelShadow)
//				and clips the triangles against the planes in g_ClipFlags.
//				The triangles are in view space here.
//
//	NEAR (Blood II, 0x10006d10): 6159 of 6160 bytes. The schedule of the
//	projection in place of the clipped vertices is different.
//
//	NEAR (Shogo): 48 bytes larger. The frame and the registers are the same. The
//	scheduling of the batch draw when verts is full, of the products of
//	the projection in place, and of the batch draw before the fan is
//	different.
// ----------------------------------------------------------------------- //

void d3d_DrawModelShadowClip(DWORD color)
{
	ClipVert verts[1500];
	ClipVert *pTriVerts[3];
	ClipVert *pOut, *pEnd, **ppVerts, *pVerts, *p, *pVertsEnd;
	ModelTri *pTri, *pTriEnd;
	DWORD nClip;
	int nVerts, i;
	long nTris;
	TriClass nClass;
	float fRHW[3], fFacing;
	DVector v0, v1, v2;
	double fZOffset, fZStep;

	pTri = &g_100453dc->m_pTris[g_100453d0 * 2];
	pTriEnd = &g_100453dc->m_pTris[g_100453dc->m_nTris];
	pOut = verts;
	ppVerts = g_10045334;
	nTris = pTriEnd - pTri;
	pEnd = &verts[1500];
	// For a piece with 1 triangle the divisor is 0 and fZStep is infinite
	// (the FPU exception is masked). This has no effect: only the first
	// triangle uses fZOffset before the step is added.
	fZStep = g_CV_ShadowZRange / (double)((DWORD)(nTris * 3) / 4);
	fZOffset = -g_CV_ShadowZRange;

	while (nTris--)
	{
		if (g_10045364[pTri->m_iNode])
		{
			// The view space is left handed: reverse the order.
			pTriVerts[0] = ppVerts[pTri->m_Indices[2]];
			pTriVerts[1] = ppVerts[pTri->m_Indices[1]];
			pTriVerts[2] = ppVerts[pTri->m_Indices[0]];

			nClass = CLASSIFY_TRI(pTriVerts[0], pTriVerts[1], pTriVerts[2], g_ClipFlags, &nClip);
			if (nClass == 0)
			{
				TRI_FACING(pTriVerts[0], pTriVerts[1], pTriVerts[2])
				if (fFacing > 0.0f)
				{
					PROJECT_SHADOW_VERT(&pOut[0], &pTriVerts[0]->m_vPos, fZOffset, color)
					PROJECT_SHADOW_VERT(&pOut[1], &pTriVerts[1]->m_vPos, fZOffset, color)
					PROJECT_SHADOW_VERT(&pOut[2], &pTriVerts[2]->m_vPos, fZOffset, color)
					fZOffset += fZStep;
					pOut += 3;

					if (pOut == pEnd)
					{
						g_nModelTrisDrawn += (pOut - verts) / 3;
						g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX, verts, 1500,
							D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
						pOut = verts;
					}
				}
			}
			else if (nClass == 2)
			{
				pOut[0].m_vPos = pTriVerts[0]->m_vPos;
				pOut[1].m_vPos = pTriVerts[1]->m_vPos;
				pOut[2].m_vPos = pTriVerts[2]->m_vPos;
				pVerts = pOut;
				nVerts = 3;

				if (ClipPoly(nClip, &pVerts, &nVerts))
				{
					TRI_FACING(&pVerts[0], &pVerts[1], &pVerts[2])
					if (fFacing > 0.0f)
					{
						pVertsEnd = pVerts + nVerts;
						for (p = pVerts; p < pVertsEnd; p++)
							ProjectShadowVertInPlace(p, fZOffset, color);

						fZOffset += fZStep;

						if (pOut + (nVerts - 2) * 3 >= pEnd)
						{
							DRAW_SHADOW_BATCH(pOut - verts);
							pOut = verts;
						}

						nVerts--;
						for (i = 1; i < nVerts; )
						{
							*pOut++ = pVerts[0];
							*pOut++ = pVerts[i];
							i++;
							*pOut++ = pVerts[i];
						}
					}
				}
			}
		}

		pTri++;
	}

	if (pOut != verts)
	{
		DRAW_SHADOW_BATCH(pOut - verts);
	}
}


#ifndef BLOOD2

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


// The modern build skips a polygon of more than CLIP_INSIDE vertices
// (common_draw.h): the array inside[] and the clip scratch buffer have
// room for such a polygon. RETAIL BUG: retail has no such test.
#ifdef LITHTECH_MODERN
	#define CLIP_TESTCOUNT(n)	if ((n) > CLIP_INSIDE) return(FALSE);
#else
	#define CLIP_TESTCOUNT(n)
#endif

// A clipper: clips the polygon *ppVerts (*pnVerts vertices) against one
// plane into *ppOut. Returns FALSE when nothing is left.
//
// The "if (0) { __asm nop }" makes no code. It stops the /Qip register
// entry (retail callers push the arguments). STACK_ENTRY_ONLY cannot be
// used here: an address of a parameter changes the code of the clipper.
#define CLIP_PLANE(NAME, ADDR, INSIDE, EDGE) \
int NAME(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut) \
{ \
	unsigned long inside[CLIP_INSIDE]; \
	ClipVert *pV, *pEnd, *pPrev, *pCur, *pOutStart; \
	unsigned long *pFlag; \
	long nInside, i, iPrev; \
	float t; \
 \
	if (0) { __asm nop } \
	CLIP_TESTCOUNT(*pnVerts) \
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

#endif

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModelShadow   [0x10006fe0]
//
//	PURPOSE:	Draws the visible front triangles of the model piece flat in
//				one color, with a z offset that grows for each triangle.
//
//	Blood II (0x10008990, 1279 bytes): identical.
//
//	NEAR (Shogo): the float code is the same; retail puts pTriVerts after verts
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

	pOut = verts;
	pEnd = &verts[1500];
	ppVerts = g_10045334;
	pTriEnd = &g_100453dc->m_pTris[g_100453dc->m_nTris];
	pTri = &g_100453dc->m_pTris[g_100453d0 * 2];
	nTris = pTriEnd - pTri;
	// For a piece with 1 triangle the divisor is 0 and fZStep is infinite
	// (the FPU exception is masked). This has no effect: only the first
	// triangle uses fZOffset before the step is added.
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
				PROJECT_SHADOW_VERT_INLINE(&pOut[0], &pTriVerts[0]->m_vPos, fZOffset, color)
				PROJECT_SHADOW_VERT_INLINE(&pOut[1], &pTriVerts[1]->m_vPos, fZOffset, color)
				PROJECT_SHADOW_VERT_INLINE(&pOut[2], &pTriVerts[2]->m_vPos, fZOffset, color)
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
//	Blood II: in line in d3d_DrawModelTris (0x10005250), identical.
//
//	NEAR (Shogo): retail stores the arguments nIndices and pVerts of the first
//	DrawIndexedPrimitive before the idiv of the triangle counter and keeps
//	g_100453dc in ebp; the rest has the same shape.
// ----------------------------------------------------------------------- //

TRI_INLINE int DrawModelIndexed(int bFullbright, ClipVert *pScratch)
{
	DWORD nIndices, nNewSize, nTris, nVerts;
	ModelTri *pTri;
	WORD *pOut;
	ClipVert *pVerts, *pVert, **ppVerts;
	char *pNodeFlags;
	DWORD i, shiftR, shiftG, shiftB;

	STACK_ENTRY_ONLY(bFullbright);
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

	pNodeFlags = (char*)g_10045364;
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

			g_pD3DDevice->SetRenderState(D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATEALPHA);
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
			i = nVerts;
			shiftR = (unsigned char)GetTextureLOD(g_100453d8->m_ColorR);
			shiftG = (unsigned char)GetTextureLOD(g_100453d8->m_ColorG);
			shiftB = (unsigned char)GetTextureLOD(g_100453d8->m_ColorB);
			for (; i; i--)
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
//				d3d_SetTextureDirect (texstage.cpp) calls it. This is the
//				first "extern __inline" copy in link order, thus the linker
//				keeps it. LAYOUT: icl puts the copy of an unused "extern
//				__inline" function at the START of the object (here
//				0x10001000), not at the end as retail has it. A definition
//				in texstage.cpp gives the start of that object (retail),
//				but there icl inlines it into d3d_SetTextureDirect, which
//				retail does not. Which object of retail made this copy is
//				not certain.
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
