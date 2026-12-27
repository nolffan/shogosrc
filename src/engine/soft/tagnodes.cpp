// tagnodes.cpp -- the edge lists of the span rasterizer (name not certain).
//
// soft.ren 0x10010ff0 .. 0x10013620: 17 functions, 9776 bytes.
//
// The world polygons go to a scanline (span) rasterizer of the Quake
// kind. CEdgeTable (vtable .data 0x10037990, one global object in
// soft_frame.cpp) clips each polygon to the view, projects it, and puts
// its edges into one list for each scanline (the scanline of the top of
// the edge). It also makes a surface (SSurf, from a struct bank) with the
// texture and the gradients of the polygon. CActiveEdgeList (vtable .data
// 0x10037980, a local object of the span draw of soft_context.cpp) keeps
// the edges that cross the current scanline, sorted by x.
//
// Evidence: The pool .data1 0x10063ef0 .. 0x10063f67 is one object: the
// 16-byte block of the last unused constant before the CEdgeTable
// constructor (0x10063f18) has its first constant (0x10063f1c), and the
// constants of 0x100114a0 .. 0x10012f64 (0x10063f40 .. 0x10063f64)
// follow. The pool starts on a new 16-byte block after the pool of
// soft_model.cpp (0x10063ee4), and the EH FuncInfo of 0x10013680
// (soft_context.cpp) starts the next block 0x10063f70. Register entries
// 0x10011064 (from 0x10010ff0, 0x10011040), 0x100113c4 (from 0x10011310),
// 0x10012b34 and 0x10012f64 (from 0x100114a0). The .bss of the file is
// one array (0x1003d120 .. 0x10040000).
//
// The functions of d3d.ren tagnodes.cpp are not here (the sizes are near
// only by chance). The file name is not known.
//
// Related source: Quake's r_edge.c, r_draw.c (the same method).
//
// Functions (retail address, size, name):
//   0x10010ff0    64  CActiveEdgeList::`scalar deleting destructor'
//   0x10011030    16  CActiveEdgeList::CActiveEdgeList
//   0x10011040    32  CActiveEdgeList::~CActiveEdgeList
//   0x10011060    32  CActiveEdgeList::Term (register entry 0x10011064)
//   0x10011080   592  CActiveEdgeList::NextScanline
//   0x100112d0    64  CActiveEdgeList::Init
//   0x10011310    64  CEdgeTable::`scalar deleting destructor'
//   0x10011350   112  CEdgeTable::CEdgeTable
//   0x100113c0   144  CEdgeTable::Term (register entry 0x100113c4)
//   0x10011450    80  CEdgeTable::Reset
//   0x100114a0  5520  CEdgeTable::AddPoly
//   0x10012a30   112  soft_ProjectVert
//   0x10012aa0   144  soft_TransformVert
//   0x10012b30  1072  CEdgeTable::AddEdge (register entry 0x10012b34)
//   0x10012f60  1584  CEdgeTable::SetupSurf (register entry 0x10012f64)
//   0x10013590   112  CEdgeTable::Init
//   0x10013600    32  soft_InitSurf
//
// Flags: this file needs /Qip /Qrcd (the register entries and the plain
// fistp of the (int) casts), /Qmem and
// /Qoption,0,-mIPOPT_inline_max_total_stats=2200 (AddPoly). With the
// budget, the clippers and sb_Allocate are in line, but soft_ProjectVert
// and soft_TransformVert are not (at 2250 they are). Without /Qmem AddPoly
// has other registers.


// Includes...

#include <math.h>
#include "common_stuff.h"



// Defined in other files (to headers at integration)

// StdLith struct_bank.h (soft.ren 0x100284c0 ..).
typedef struct StructLink_t
{
	struct StructLink_t *m_pSLNext;
} StructLink;

typedef struct StructBank_t
{
	unsigned long	m_StructSize;
	unsigned long	m_AlignedStructSize;
	unsigned long	m_CacheSize;
	unsigned long	m_nPages;
	unsigned long	m_nTotalObjects;
	void			*m_PageHead;
	StructLink		*m_FreeListHead;
} StructBank;

int		sb_AllocateNewStructPage(StructBank *pBank, unsigned long nAllocations);	// 0x100285d0 (StdLith)
void	sb_FreeAll(StructBank *pBank);											// 0x10028540 (StdLith)

inline void* sb_Allocate(StructBank *pBank)
{
	StructLink *pRet;

	pRet = pBank->m_FreeListHead;
	if(!pRet)
	{
		sb_AllocateNewStructPage(pBank, pBank->m_CacheSize);
		pRet = pBank->m_FreeListHead;
		if(!pRet)
			return 0;
	}

	pBank->m_FreeListHead = pRet->m_pSLNext;
	return pRet;
}

// Round to the nearest in the FPU mode (LithTech's RoundFloatToInt).
__inline long RoundFloatToInt(float val)
{
	long ret;

	__asm
	{
		fld		val
		fistp	ret
	}

	return(ret);
}

// The bank of the surfaces (SSurf).
extern StructBank	g_SurfBank;				// 0x1005be7c (soft_frame.cpp)

// The width of the frame buffer in pixels.
#include "soft_context.h"

// The view parameters (common_draw.cpp, .bss 0x1003b3fc), as this file
// reads them.
struct ViewParams
{
	BYTE		m_Pad000[0x6c];
	float		m_fXCenter;					// +0x6c
	float		m_fYCenter;					// +0x70
	float		m_Unknown74;				// +0x74
	float		m_Unknown78;				// +0x78
	float		m_fXScaleInv;				// +0x7c
	float		m_fYScaleInv;				// +0x80
	float		m_Unknown84;				// +0x84
	float		m_NearZ;					// +0x88
	float		m_FarZ;						// +0x8c
	float		m_FarZ2;					// +0x90 (the far clip plane)
	BYTE		m_Pad94[0x9c - 0x94];
	float		m_mView[4][4];				// +0x9c (no perspective)
	BYTE		m_PadDC[0x11c - 0xdc];
	float		m_mWorldToView[4][4];		// +0x11c
	BYTE		m_Pad15C[0x1dc - 0x15c];
	float		m_mProjection[4][4];		// +0x1dc
	float		m_fScaleX;					// +0x21c
	float		m_fCenterX;					// +0x220
	float		m_fScaleY;					// +0x224
	float		m_fCenterY;					// +0x228
	float		m_fScaleZ;					// +0x22c
	float		m_fOffsetZ;					// +0x230
};

// The world (de_world.h), as this file reads it.
struct Surface
{
	DVector		m_O;				// +0x00 the texture origin
	DVector		m_P;				// +0x0c the texture u axis
	DVector		m_Q;				// +0x18 the texture v axis
	BYTE		m_Pad24[0x48 - 0x24];
	void		*m_pTexture;		// +0x48
	DPlane		*m_pPlane;			// +0x4c
};

struct SPolyVertex
{
	DVector		*m_pVec;			// +0x00
	float		u, v;				// +0x04
	DWORD		m_Unknown0C;		// +0x0c
	DWORD		m_Unknown10;		// +0x10
	BYTE		b, g, r, a;			// +0x14
};

struct WorldPoly
{
	BYTE		m_Pad00[0x10];
	Surface		*m_pSurface;		// +0x10
	BYTE		m_Pad14[0x40 - 0x14];
	WORD		m_nVertices;		// +0x40
	WORD		m_Pad42;
	SPolyVertex	m_Vertices[1];		// +0x44
};

struct ClipVert;
struct SSurf;

void	soft_LightWMPoly(WorldPoly *pPoly, ClipVert *pVerts, DWORD nVerts);			// 0x10022820 (drawworldmodel.cpp)
DWORD	soft_GetPolyMipmap(ClipVert *pVerts, DWORD nVerts);								// 0x100227b0 (drawworldmodel.cpp)
#include "soft_texture.h"

#include "common_draw.h"



// Defines...

#define MAX_CLIP_VERTS		30
#define MAX_EDGES			3000
#define NUM_MIP_SCALES		9

#define CLIP_NEAR			1
#define CLIP_FAR			2
#define CLIP_LEFT			4
#define CLIP_TOP			8
#define CLIP_RIGHT			0x10
#define CLIP_BOTTOM			0x20

#define FIX_ONE				65535.0f		// Retail uses 65535, not 65536.



// Structures...

// The position of a ClipVert as a DVector.
#define CV_POS(v)			(*(DVector*)&(v).x)

// A vertex of the clipper and the projection (0x20 bytes).
struct ClipVert
{
	float		x, y, z;			// +0x00
	float		w;					// +0x0c (1/z after the projection)
	BYTE		b, g, r, a;			// +0x10
	DWORD		m_Unknown14;		// +0x14
	float		u, v;				// +0x18
};

struct SEdge;

// A surface: one polygon in the span rasterizer.
struct SSurf
{
	int			m_Key;				// +0x00 (smaller is nearer (?))
	SEdge		*m_pEdges[2];		// +0x04 the left and the right edge
	void		*m_pPoly;			// +0x0c
	DWORD		m_Unknown10;		// +0x10
	float		m_ZIStepU;			// +0x14 1/z step for one pixel in x
	float		m_ZIStepV;			// +0x18 1/z step for one scanline
	int			m_ZIStepUFixed;		// +0x1c m_ZIStepU * 2^28
	float		m_SStepV;			// +0x20
	float		m_SStepU;			// +0x24
	float		m_SStepU8;			// +0x28 m_SStepU * 8
	float		m_TStepV;			// +0x2c
	float		m_TStepU;			// +0x30
	float		m_TStepU8;			// +0x34 m_TStepU * 8
	DWORD		m_Unknown38;		// +0x38
	DWORD		m_bGradients;		// +0x3c (SetupSurf made the gradients)
};

// An edge of a surface (0x44 bytes). The values step once for each
// scanline. The x and the integer values are fixed point.
struct SEdge
{
	SEdge		*m_pPrev;			// +0x00
	SEdge		*m_pNext;			// +0x04
	int			m_YEnd;				// +0x08
	int			m_DX;				// +0x0c
	int			m_X;				// +0x10
	int			m_Index;			// +0x14 (0 or 1: the side of the surface)
	int			m_W;				// +0x18
	int			m_DW;				// +0x1c
	float		m_U;				// +0x20
	float		m_V;				// +0x24
	float		m_DU;				// +0x28
	float		m_DV;				// +0x2c
	int			m_Light;			// +0x30
	int			m_DLight;			// +0x34
	int			m_Z;				// +0x38
	int			m_DZ;				// +0x3c
	SSurf		*m_pSurf;			// +0x40
};


inline void se_Remove(SEdge *pEdge)
{
	pEdge->m_pPrev->m_pNext = pEdge->m_pNext;
	pEdge->m_pNext->m_pPrev = pEdge->m_pPrev;
}

inline void se_Insert(SEdge *pAfter, SEdge *pEdge)
{
	pEdge->m_pPrev = pAfter;
	pEdge->m_pNext = pAfter->m_pNext;
	pEdge->m_pPrev->m_pNext = pEdge->m_pNext->m_pPrev = pEdge;
}

inline void se_TieOff(SEdge *pEdge)
{
	pEdge->m_pNext = pEdge->m_pPrev = pEdge;
}


class CEdgeTable;


// The edges that cross the current scanline, sorted by x. The head and
// the tail are sentinels.
class CActiveEdgeList
{
public:

					CActiveEdgeList();
	virtual			~CActiveEdgeList();

	void			Term();
	BOOL			NextScanline(CEdgeTable *pTable, int y, int unused);
	BOOL			Init();


public:

	BOOL			m_bInitted;		// +0x04
	SEdge			m_Head;			// +0x08
	SEdge			m_Tail;			// +0x4c
};


// The edges of the polygons of a frame, by scanline.
class CEdgeTable
{
public:

					CEdgeTable();
	virtual			~CEdgeTable()
					{
						if(m_bInitted)
							Term();
					}

	void			Term();
	void			Reset();
	BOOL			AddPoly(WorldPoly *pPoly, ViewParams *pParams, DWORD bGradients);
	BOOL			AddEdge(ClipVert *pV0, ClipVert *pV1, SSurf *pSurf, float w, float u, float v);
	void			SetupSurf(SSurf *pSurf, ClipVert *pVerts, int nVerts, ViewParams *pParams,
						float mipScale, float *pW, float *pU, float *pV);
	BOOL			Init(int nScanlines);


public:

	BOOL			m_bInitted;					// +0x04
	int				m_nScanlines;				// +0x08
	SEdge			*m_pScanEdges;				// +0x0c (a list head for each scanline)
	int				m_SurfKey;					// +0x10
	ClipVert		m_Verts[MAX_CLIP_VERTS];	// +0x14
	SEdge			m_Edges[MAX_EDGES];			// +0x3d4
	int				m_nEdges;					// +0x320b4
	float			m_MipScales[NUM_MIP_SCALES];	// +0x320b8
};



// Globals... (.bss is in the reverse order of definition)

static SEdge	*g_ActiveEdges[MAX_EDGES];		// 0x1003d120
SEdge			*g_pCurEdge;					// 0x10061570 (common)



// Functions...

void	soft_InitSurf(SSurf *pSurf, int nVerts);


// ----------------------------------------------------------------------- //
//	ROUTINE:	CActiveEdgeList::CActiveEdgeList   [0x10011030]
// ----------------------------------------------------------------------- //

CActiveEdgeList::CActiveEdgeList()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CActiveEdgeList::~CActiveEdgeList   [0x10011040]
// ----------------------------------------------------------------------- //

CActiveEdgeList::~CActiveEdgeList()
{
	if(m_bInitted)
		Term();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CActiveEdgeList::Term   [0x10011060]
// ----------------------------------------------------------------------- //

void CActiveEdgeList::Term()
{
	se_Remove(&m_Tail);
	m_bInitted = FALSE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CActiveEdgeList::NextScanline   [0x10011080]
//
//	PURPOSE:	Removes the edges that end above scanline y, steps the
//				other edges to y and sorts them again, and adds the
//				edges that start on y.
//
// NEAR: in the copy loop (two times unrolled) retail loads pEdge->m_pNext
// before the inc of the count; icl puts the inc first (4 bytes move).
// ----------------------------------------------------------------------- //

BOOL CActiveEdgeList::NextScanline(CEdgeTable *pTable, int y, int unused)
{
	SEdge *pEdge, *pNext, *pList;
	int nEdges, maxX;

	// Remove the edges that end.
	pEdge = m_Head.m_pNext;
	while(pEdge != &m_Tail)
	{
		if(y >= pEdge->m_YEnd)
		{
			pNext = pEdge->m_pNext;
			se_Remove(pEdge);
			pEdge = pNext;
		}
		else
		{
			pEdge = pEdge->m_pNext;
		}
	}

	nEdges = 0;
	pEdge = m_Head.m_pNext;
	while(pEdge != &m_Tail)
	{
		g_ActiveEdges[nEdges] = pEdge;
		nEdges++;
		pEdge = pEdge->m_pNext;
	}

	// Step the edges and keep them sorted.
	maxX = (g_BufWidth - 1) << 16;
	while(nEdges--)
	{
		pEdge = g_ActiveEdges[nEdges];

		pEdge->m_U += pEdge->m_DU;
		pEdge->m_X += pEdge->m_DX;
		if(pEdge->m_X < 0)
			pEdge->m_X = 0;
		if(pEdge->m_X > maxX)
			pEdge->m_X = maxX;

		pEdge->m_V += pEdge->m_DV;
		pEdge->m_W += pEdge->m_DW;
		pEdge->m_Z += pEdge->m_DZ;
		pEdge->m_Light += pEdge->m_DLight;

		g_pCurEdge = pEdge->m_pPrev;
		if(g_pCurEdge->m_X > pEdge->m_X)
		{
			do
			{
				g_pCurEdge = g_pCurEdge->m_pPrev;
			}
			while(g_pCurEdge->m_X > pEdge->m_X);

			se_Remove(pEdge);
			se_Insert(g_pCurEdge, pEdge);
		}
		else
		{
			g_pCurEdge = pEdge->m_pNext;
			if(g_pCurEdge->m_X < pEdge->m_X)
			{
				do
				{
					g_pCurEdge = g_pCurEdge->m_pNext;
				}
				while(g_pCurEdge->m_X < pEdge->m_X);

				se_Remove(pEdge);
				se_Insert(g_pCurEdge->m_pPrev, pEdge);
			}
		}
	}

	// Add the edges that start on this scanline.
	pList = &pTable->m_pScanEdges[y];
	for(pEdge=pList->m_pNext; pEdge != pList; pEdge=pList->m_pNext)
	{
		se_Remove(pEdge);
		pEdge->m_pSurf->m_pEdges[pEdge->m_Index] = pEdge;

		for(pNext=m_Head.m_pNext; pNext != &m_Tail; pNext=pNext->m_pNext)
		{
			if(pEdge->m_X < pNext->m_X)
			{
				se_Insert(pNext->m_pPrev, pEdge);
				goto Inserted;
			}
		}

		se_Insert(m_Tail.m_pPrev, pEdge);

Inserted:;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CActiveEdgeList::Init   [0x100112d0]
// ----------------------------------------------------------------------- //

BOOL CActiveEdgeList::Init()
{
	m_Head.m_pPrev = &m_Tail;
	m_Head.m_pNext = &m_Tail;
	m_Tail.m_pPrev = &m_Head;
	m_Tail.m_pNext = &m_Head;

	m_Head.m_X = -10000;
	m_Head.m_pSurf = NULL;
	m_Tail.m_X = 0x270fd900;

	m_bInitted = TRUE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CEdgeTable::CEdgeTable   [0x10011350]
// ----------------------------------------------------------------------- //

CEdgeTable::CEdgeTable()
{
	m_MipScales[0] = 1.0f;
	m_MipScales[1] = 0.5f;
	m_MipScales[2] = 0.25f;
	m_MipScales[3] = 0.125f;
	m_bInitted = FALSE;
	m_MipScales[4] = 0.0625f;
	m_MipScales[5] = 0.03125f;
	m_MipScales[6] = 0.015625f;
	m_MipScales[7] = 0.0078125f;
	m_MipScales[8] = 0.00390625f;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CEdgeTable::Term   [0x100113c0]
// ----------------------------------------------------------------------- //

void CEdgeTable::Term()
{
	if(!m_pScanEdges)
		return;

	Reset();

	if(m_pScanEdges)
	{
		delete [] m_pScanEdges;
		m_pScanEdges = NULL;
	}

	m_bInitted = FALSE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CEdgeTable::Reset   [0x10011450]
// ----------------------------------------------------------------------- //

void CEdgeTable::Reset()
{
	int i;

	for(i=0; i < m_nScanlines; i++)
	{
		m_pScanEdges[i].m_pNext = &m_pScanEdges[i];
		m_pScanEdges[i].m_pPrev = &m_pScanEdges[i];
	}

	sb_FreeAll(&g_SurfBank);
	m_SurfKey = 0xfffffff;
	m_nEdges = 0;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ProjectVert   [0x10012a30]
//
//	PURPOSE:	Projects a view space vertex to the screen.
// ----------------------------------------------------------------------- //

// Inline (COMDAT): AddPoly calls it with its arguments on the stack.
#ifdef LITHTECH_MODERN
// Not inline: drawworldmodel.cpp and drawsprite.cpp call this copy.
void soft_ProjectVert(ClipVert *pVert, ViewParams *pParams)
#else
inline void soft_ProjectVert(ClipVert *pVert, ViewParams *pParams)
#endif
{
	float invZ;

	invZ = 1.0f / pVert->z;
	pVert->w = invZ;
	pVert->x = (pVert->x * pParams->m_fScaleX + pVert->z * pParams->m_fCenterX) * invZ;
	pVert->y = (pVert->y * pParams->m_fScaleY + pVert->z * pParams->m_fCenterY) * invZ;
	pVert->z = (pVert->z * pParams->m_fScaleZ + pParams->m_fOffsetZ) * invZ;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TransformVert   [0x10012aa0]
//
//	PURPOSE:	Transforms a world space vertex to view space.
// ----------------------------------------------------------------------- //

inline void soft_TransformVert(ClipVert *pVert, ViewParams *pParams)
{
	float x, y, z;

	x = pVert->x*pParams->m_mWorldToView[0][0] + pVert->y*pParams->m_mWorldToView[0][1] +
		pVert->z*pParams->m_mWorldToView[0][2] + pParams->m_mWorldToView[0][3];
	y = pVert->x*pParams->m_mWorldToView[1][0] + pVert->y*pParams->m_mWorldToView[1][1] +
		pVert->z*pParams->m_mWorldToView[1][2] + pParams->m_mWorldToView[1][3];
	z = pVert->x*pParams->m_mWorldToView[2][0] + pVert->y*pParams->m_mWorldToView[2][1] +
		pVert->z*pParams->m_mWorldToView[2][2] + pParams->m_mWorldToView[2][3];
	pVert->x = x;
	pVert->y = y;
	pVert->z = z;
}


// The clip helpers below (LerpClipVert, ClipEdge*, the CLIP_PLANE
// clippers) give the retail code of the clip in AddPoly: the
// same registers and stack slots. The clip written in one function body
// gives other registers.

// The lerp of the u, v and color values of a new vertex of the clip.
inline void LerpClipVert(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch, float t)
{
	pScratch->u = pPrev->u + (pCur->u - pPrev->u) * t;
	pScratch->v = pPrev->v + (pCur->v - pPrev->v) * t;
	pScratch->r = (BYTE)RoundFloatToInt(pPrev->r + (int)(pCur->r - pPrev->r) * t);
	pScratch->g = (BYTE)RoundFloatToInt(pPrev->g + (int)(pCur->g - pPrev->g) * t);
	pScratch->b = (BYTE)RoundFloatToInt(pPrev->b + (int)(pCur->b - pPrev->b) * t);
	pScratch->a = (BYTE)RoundFloatToInt(pPrev->a + (int)(pCur->a - pPrev->a) * t);
}


// The new vertex on the edge pPrev, pCur of each plane.
inline float ClipEdgeNear(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = (g_ViewParams.m_NearZ - pPrev->z) / (pCur->z - pPrev->z);
	pScratch->x = pPrev->x + (pCur->x - pPrev->x) * t;
	pScratch->y = pPrev->y + (pCur->y - pPrev->y) * t;
	pScratch->z = g_ViewParams.m_NearZ;
	return t;
}

inline float ClipEdgeLeft(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = -(pPrev->z + pPrev->x) / (pCur->x - pPrev->x + pCur->z - pPrev->z);
	pScratch->y = pPrev->y + (pCur->y - pPrev->y) * t;
	pScratch->z = pPrev->z + (pCur->z - pPrev->z) * t;
	pScratch->x = -pScratch->z;
	return t;
}

inline float ClipEdgeTop(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = -(pPrev->y - pPrev->z) / (pCur->y - pPrev->y - pCur->z + pPrev->z);
	pScratch->x = pPrev->x + (pCur->x - pPrev->x) * t;
	pScratch->y = pScratch->z = pPrev->z + (pCur->z - pPrev->z) * t;
	return t;
}

inline float ClipEdgeRight(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = -(pPrev->x - pPrev->z) / (pCur->x - pPrev->x - pCur->z + pPrev->z);
	pScratch->y = pPrev->y + (pCur->y - pPrev->y) * t;
	pScratch->x = pScratch->z = pPrev->z + (pCur->z - pPrev->z) * t;
	return t;
}

inline float ClipEdgeBottom(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = -(pPrev->z + pPrev->y) / (pCur->y - pPrev->y + pCur->z - pPrev->z);
	pScratch->x = pPrev->x + (pCur->x - pPrev->x) * t;
	pScratch->z = pPrev->z + (pCur->z - pPrev->z) * t;
	pScratch->y = -pScratch->z;
	return t;
}

inline float ClipEdgeFar(ClipVert *pPrev, ClipVert *pCur, ClipVert *pScratch)
{
	float t;

	t = (g_ViewParams.m_FarZ2 - pPrev->z) / (pCur->z - pPrev->z);
	pScratch->x = pPrev->x + (pCur->x - pPrev->x) * t;
	pScratch->y = pPrev->y + (pCur->y - pPrev->y) * t;
	pScratch->z = g_ViewParams.m_FarZ2;
	return t;
}


// A clipper: clips the polygon *ppVerts (*pnVerts vertices) against one
// plane into *ppOut. FALSE when nothing is left (the form of d3d.ren's
// clippers).
#ifdef LITHTECH_MODERN
	// The new vertices moved the pointer already. RETAIL BUG: retail moves
	// it past them one time more.
	#define CLIP_ADVANCE(pOut, n)
#else
	#define CLIP_ADVANCE(pOut, n)	pOut += n;
#endif

#define CLIP_PLANE(NAME, INSIDE, EDGE) \
inline BOOL NAME(ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut) \
{ \
	DWORD bInside[50]; \
	ClipVert *pV, *pEnd, *pPrev, *pCur, *pOutStart; \
	DWORD *pFlag; \
	int nInside, i, iPrev; \
	float t; \
 \
	++g_nClipTests; \
 \
	nInside = 0; \
	pV = *ppVerts; \
	pEnd = pV + *pnVerts; \
	pFlag = bInside; \
	for(; pV != pEnd; ++pV) \
	{ \
		DWORD bIn = INSIDE; \
 \
		*pFlag = bIn; \
		nInside += bIn; \
		pFlag++; \
	} \
 \
	if(nInside == 0) \
		return FALSE; \
 \
	if(nInside != (int)*pnVerts) \
	{ \
		pOutStart = *ppOut; \
		iPrev = *pnVerts - 1; \
		pPrev = &(*ppVerts)[iPrev]; \
		for(i=0; i < (int)*pnVerts; i++) \
		{ \
			pCur = &(*ppVerts)[i]; \
 \
			if(bInside[iPrev]) \
			{ \
				*(*ppOut)++ = *pPrev; \
			} \
 \
			if(bInside[iPrev] != bInside[i]) \
			{ \
				t = EDGE(pPrev, pCur, *ppOut); \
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
		CLIP_ADVANCE(*ppOut, *pnVerts) \
	} \
 \
	return TRUE; \
}

CLIP_PLANE(ClipNear,	(pV->z >= g_ViewParams.m_NearZ),	ClipEdgeNear)
CLIP_PLANE(ClipLeft,	(-pV->z < pV->x),					ClipEdgeLeft)
CLIP_PLANE(ClipTop,		(pV->y < pV->z),					ClipEdgeTop)
CLIP_PLANE(ClipRight,	(pV->x < pV->z),					ClipEdgeRight)
CLIP_PLANE(ClipBottom,	(-pV->z < pV->y),					ClipEdgeBottom)
CLIP_PLANE(ClipFar,		(pV->z <= g_ViewParams.m_FarZ2),	ClipEdgeFar)


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ClipWMPoly
//
//	PURPOSE:	Clips a polygon (in camera space) to the planes of
//				g_ClipFlags. It gives FALSE when nothing is left. (Inline:
//				AddPoly has the only copy.)
//
//				The store of nVerts goes through its address. Retail has
//				nVerts in the lowest of the three stack slots, but loads
//				it last. The slots follow the first use, and the loads
//				follow the statements.
//
//	RETAIL BUG: each plane moves the scratch pointer two times past the
//				new vertices, so the clip uses two times the scratch
//				memory that it needs.
// ----------------------------------------------------------------------- //

inline BOOL soft_ClipWMPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	int nVerts;
	int *pnClipVerts;

	pnClipVerts = &nVerts;
	pOut = g_pClipScratch;
	pVerts = *ppVerts;
	*pnClipVerts = *pnVerts;

	if(nClipFlags & CLIP_NEAR)
	{
		if(!ClipNear(&pVerts, &nVerts, &pOut))
			return FALSE;
	}
	if(nClipFlags & CLIP_LEFT)
	{
		if(!ClipLeft(&pVerts, &nVerts, &pOut))
			return FALSE;
	}
	if(nClipFlags & CLIP_TOP)
	{
		if(!ClipTop(&pVerts, &nVerts, &pOut))
			return FALSE;
	}
	if(nClipFlags & CLIP_RIGHT)
	{
		if(!ClipRight(&pVerts, &nVerts, &pOut))
			return FALSE;
	}
	if(nClipFlags & CLIP_BOTTOM)
	{
		if(!ClipBottom(&pVerts, &nVerts, &pOut))
			return FALSE;
	}
	if(nClipFlags & CLIP_FAR)
	{
		if(!ClipFar(&pVerts, &nVerts, &pOut))
			return FALSE;
	}

	*ppVerts = pVerts;
	*pnVerts = nVerts;
	return TRUE;
}


// Transforms, clips and projects a polygon. It gives FALSE when nothing
// is left. (Inline: AddPoly has the only copy. d3d.ren has the same
// function: d3d_XFormClipTL.)
inline BOOL soft_XFormClip(ClipVert **ppVerts, int *pnVerts, ViewParams *pParams)
{
	ClipVert *pVert;
	int i;

	if(!g_ClipFlags)
	{
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			pVert->w = MatVMul_InPlace_H((DMatrix*)pParams->m_mProjection, (DVector*)&pVert->x);
			pVert++;
		}
	}
	else
	{
		// The transform, the clip and the projection.
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			soft_TransformVert(pVert, pParams);
			pVert++;
		}

		if(!soft_ClipWMPoly(g_ClipFlags, ppVerts, pnVerts))
			return FALSE;

		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			soft_ProjectVert(pVert, pParams);
			pVert++;
		}
	}

	return TRUE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CEdgeTable::AddPoly   [0x100114a0]
//
// RETAIL BUG: when sb_Allocate fails, the NULL surface goes to
// soft_InitSurf (no test).
//
//	PURPOSE:	Clips and projects a world polygon, makes its surface and
//				puts its edges in the table. Gives FALSE when the polygon
//				is not visible or the table is full.
// ----------------------------------------------------------------------- //

BOOL CEdgeTable::AddPoly(WorldPoly *pPoly, ViewParams *pParams, DWORD bGradients)
{
	ClipVert *pVerts, *pVert, *pOut;
	SPolyVertex *pPolyVert;
	SSurf *pSurf;
	int nVerts, i, iMipmap;
	float zOrigin, sOrigin, tOrigin;
	float x, y, z, invW, mipScale;
	DWORD flags;

	if(pPoly->m_nVertices < 3)
		return(FALSE);

	if(m_nEdges > MAX_EDGES - 10)
		return(FALSE);
#ifdef LITHTECH_MODERN
	// RETAIL BUG: no test of the vertex count against m_Verts.
	if(pPoly->m_nVertices > MAX_CLIP_VERTS)
		return(FALSE);
#endif

	nVerts = pPoly->m_nVertices;
	// Copy the vertices.
	pVert = m_Verts;
	pPolyVert = pPoly->m_Vertices;
	for(i=nVerts; i > 0; i--)
	{
		*(DVector*)&pVert->x = *pPolyVert->m_pVec;
		pVert->r = pPolyVert->r;
		pVert->u = pPolyVert->u;
		pVert->v = pPolyVert->v;
		pVert++;
		pPolyVert++;
	}

	soft_LightWMPoly(pPoly, m_Verts, nVerts);
	pVerts = m_Verts;

	if(!soft_XFormClip(&pVerts, &nVerts, pParams))
		return(FALSE);

	// Make the surface.
	pSurf = (SSurf*)sb_Allocate(&g_SurfBank);
#ifdef LITHTECH_MODERN
	if(!pSurf)
		return(FALSE);
#endif
	soft_InitSurf(pSurf, nVerts);
	pSurf->m_bGradients = bGradients;
	pSurf->m_Key = m_SurfKey;
	m_SurfKey--;
	pSurf->m_pPoly = pPoly;

	iMipmap = soft_GetPolyMipmap(pVerts, nVerts);
	if(!soft_SetSurfTexture(pSurf, pPoly->m_pSurface->m_pTexture, 0, iMipmap))
		return(FALSE);

	mipScale = m_MipScales[iMipmap];
	for(i=0; i < nVerts; i++)
	{
		pVerts[i].u *= mipScale;
		pVerts[i].v *= mipScale;
	}

	if(bGradients)
		SetupSurf(pSurf, pVerts, nVerts, pParams, mipScale, &zOrigin, &sOrigin, &tOrigin);

	// Add the edges.
	for(i=0; i < nVerts-1; i++)
		AddEdge(&pVerts[i], &pVerts[i+1], pSurf, zOrigin, sOrigin, tOrigin);

	AddEdge(&pVerts[nVerts-1], &pVerts[0], pSurf, zOrigin, sOrigin, tOrigin);
	return(TRUE);
}



// ----------------------------------------------------------------------- //
//	ROUTINE:	CEdgeTable::AddEdge   [0x10012b30]
//
//	PURPOSE:	Makes an edge of a surface and puts it in the list of its
//				top scanline. Returns FALSE for a horizontal edge.
// ----------------------------------------------------------------------- //

BOOL CEdgeTable::AddEdge(ClipVert *pV0, ClipVert *pV1, SSurf *pSurf, float w, float u, float v)
{
	ClipVert *pTop, *pBottom;
	int bLeft, iTop, iBottom;
	SEdge *pEdge;
	float invDY, dxdy, prestep, z0, dz, topY, bottomY;
	float topW, topU, dW, dU, dV;
	int light0, light1;

	if(pV0->y < pV1->y)
	{
		pTop = pV0;
		pBottom = pV1;
		bLeft = 1;
	}
	else
	{
		pTop = pV1;
		pBottom = pV0;
		bLeft = 0;
	}

	topY = pTop->y;
	bottomY = pBottom->y;
	iTop = (int)ceil(topY);
	iBottom = (int)ceil(bottomY);
	if(iTop == iBottom)
		return(FALSE);

	pEdge = &m_Edges[m_nEdges++];

	if(pTop->x == pBottom->x)
		pEdge->m_DX = 0;
	else
		pEdge->m_DX = (int)(FIX_ONE / ((pTop->y - pBottom->y) / (pTop->x - pBottom->x)));

	pEdge->m_Index = bLeft;
	pEdge->m_YEnd = iBottom;

	invDY = 1.0f / (pBottom->y - pTop->y);
	dxdy = (pBottom->x - pTop->x) * invDY;
	prestep = (float)ceil(pTop->y) - pTop->y;
	pEdge->m_X = (int)((pTop->x + prestep*dxdy) * FIX_ONE);

	if(pSurf->m_bGradients)
	{
		pEdge->m_DW = RoundFloatToInt(pSurf->m_ZIStepV * 268435456.0f);
		pEdge->m_W = RoundFloatToInt(((float)iTop * pSurf->m_ZIStepV + w) * 268435456.0f);
		pEdge->m_U = (float)iTop * pSurf->m_SStepV + u;
		pEdge->m_V = (float)iTop * pSurf->m_TStepV + v;
		pEdge->m_DU = pSurf->m_SStepV;
		pEdge->m_DV = pSurf->m_TStepV;
	}
	else
	{
		topU = pTop->u * pTop->w;
		topW = pTop->w * pTop->v;
		dU = (pBottom->u * pBottom->w - topU) * invDY;
		dV = (pBottom->w * pBottom->v - topW) * invDY;
		dW = (pBottom->w - pTop->w) * invDY;

		pEdge->m_DW = RoundFloatToInt(dW * 268435456.0f);
		pEdge->m_W = RoundFloatToInt((prestep*dW + pTop->w) * 268435456.0f);
		pEdge->m_U = topU + dU*prestep;
		pEdge->m_V = topW + dV*prestep;
		pEdge->m_DU = dU;
		pEdge->m_DV = dV;
	}

	z0 = pTop->z * FIX_ONE;
	dz = (pBottom->z * FIX_ONE - z0) * invDY;
	pEdge->m_DZ = (int)(dz * FIX_ONE);
	pEdge->m_Z = (int)((z0 + dz*prestep) * FIX_ONE);

	light0 = pTop->r >> 3;
	light1 = pBottom->r >> 3;
	pEdge->m_Light = (int)((float)light0 * FIX_ONE);
	pEdge->m_DLight = (int)(((float)light1 - (float)light0) * invDY * FIX_ONE);

	pEdge->m_pSurf = pSurf;
	se_Insert(&m_pScanEdges[iTop], pEdge);
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CEdgeTable::SetupSurf   [0x10012f60]
//
//	PURPOSE:	Makes the screen gradients of 1/z, s/z and t/z of a
//				surface (as Quake's D_CalcGradients), and gives their
//				values at the screen origin.
//
// NEAR: the order of the transform of vPos and the stack frame (0xbc in
// retail) are different; the operations are the same.
//
// RETAIL BUG: the normal of the projected polygon is made and then not
// used (the code is kept: it is in the retail function).
// ----------------------------------------------------------------------- //

void CEdgeTable::SetupSurf(SSurf *pSurf, ClipVert *pVerts, int nVerts, ViewParams *pParams,
	float mipScale, float *pZIOrigin, float *pSOrigin, float *pTOrigin)
{
	WorldPoly *pPoly;
	DMatrix *pMat;
	DVector e1, e2, normal;
	DVector vNormal, vPos, vO, vP, vQ;
	float dist, distInv, dotP, dotQ, negP, negQ;
	float t74, t78, t84, scale;

	pPoly = (WorldPoly*)pSurf->m_pPoly;
	pMat = (DMatrix*)pParams->m_mView;

	// The normal of the projected polygon (not used).
	VEC_SUB(e1, CV_POS(pVerts[1]), CV_POS(pVerts[0]));
	VEC_SUB(e2, CV_POS(pVerts[2]), CV_POS(pVerts[0]));
	VEC_CROSS(normal, e1, e2);
	VEC_NORM(normal);

	// The plane of the polygon in view space.
	MatVMul_3x3(&vNormal, pMat, &pPoly->m_pSurface->m_pPlane->m_Normal);
	MatVMul_H(&vPos, pMat, pPoly->m_Vertices[0].m_pVec);
	dist = VEC_DOT(vNormal, vPos);

	// The 1/z gradients.
	distInv = 1.0f / dist;
	pSurf->m_ZIStepU = pParams->m_fXScaleInv * vNormal.x * distInv;
	pSurf->m_ZIStepV = pParams->m_fYScaleInv * -vNormal.y * distInv;
	pSurf->m_ZIStepUFixed = RoundFloatToInt(pSurf->m_ZIStepU * 268435456.0f);
	*pZIOrigin = vNormal.z*distInv - pSurf->m_ZIStepU*pParams->m_fXCenter - pSurf->m_ZIStepV*pParams->m_fYCenter;

	// The texture vectors in view space.
	MatVMul_H(&vO, pMat, &pPoly->m_pSurface->m_O);
	MatVMul_3x3(&vP, pMat, &pPoly->m_pSurface->m_P);
	MatVMul_3x3(&vQ, pMat, &pPoly->m_pSurface->m_Q);

	dotP = VEC_DOT(vP, vO);
	negP = -dotP;
	dotQ = VEC_DOT(vQ, vO);
	negQ = -dotQ;

	// The s/z and t/z gradients.
	t84 = pParams->m_Unknown84 * dist;
	t74 = pParams->m_Unknown74 * dist;
	t78 = dist * pParams->m_Unknown78;
	scale = mipScale / t84;

	pSurf->m_SStepU = (vNormal.x*negP*pParams->m_Unknown78 + vP.x*t78) * scale;
	pSurf->m_SStepV = -(vNormal.y*negP*pParams->m_Unknown74 + vP.y*t74) * scale;
	*pSOrigin = ((vP.z*t84 - pParams->m_Unknown84*vNormal.z*dotP) * scale - pParams->m_fXCenter*pSurf->m_SStepU) -
		pParams->m_fYCenter*pSurf->m_SStepV;

	pSurf->m_TStepU = (pParams->m_Unknown78*vNormal.x*negQ + vQ.x*t78) * scale;
	pSurf->m_TStepV = -(vQ.y*t74 + pParams->m_Unknown74*vNormal.y*negQ) * scale;
	*pTOrigin = (scale*(vQ.z*t84 - pParams->m_Unknown84*vNormal.z*dotQ) - pParams->m_fXCenter*pSurf->m_TStepU) -
		pParams->m_fYCenter*pSurf->m_TStepV;

	pSurf->m_SStepU8 = pSurf->m_SStepU * 8.0f;
	pSurf->m_TStepU8 = 8.0f * pSurf->m_TStepU;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CEdgeTable::Init   [0x10013590]
// ----------------------------------------------------------------------- //

BOOL CEdgeTable::Init(int nScanlines)
{
	int i;

	m_nScanlines = nScanlines;
	m_pScanEdges = new SEdge[nScanlines];
	m_nEdges = 0;

	for(i=0; i < m_nScanlines; i++)
	{
		m_pScanEdges[i].m_pNext = &m_pScanEdges[i];
		m_pScanEdges[i].m_pPrev = &m_pScanEdges[i];
	}

	m_SurfKey = 0xfffffff;
	m_bInitted = TRUE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_InitSurf   [0x10013600]
// ----------------------------------------------------------------------- //

void soft_InitSurf(SSurf *pSurf, int nVerts)
{
	pSurf->m_Unknown38 = 0;
	pSurf->m_Unknown10 = 0;
	pSurf->m_pEdges[0] = NULL;
	pSurf->m_pEdges[1] = NULL;
}
