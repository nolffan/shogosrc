// soft_context.cpp -- the span drawer of the world, the contexts and the
// small RenderStruct functions.
//
// soft.ren 0x10013620 .. 0x10014f50: 25 functions, 6448 bytes.
//
// The span drawer class (CSpanDrawer, vtable .data 0x100379a0; soft_frame.cpp
// has the one object, .bss 0x1005be68) draws the visible spans of the world
// polygons line by line: 0x10013680 -> 0x100137b0 (the edges of one line)
// -> 0x10013b20 (one span, perspective texture mapping with the light
// table). Then the term helpers 0x100141d0 and 0x10014210, the RenderStruct
// slots 0x58, 0x6c .. 0x8c, 0xa0 (DeleteContext, GetInfoFlags, Start3D,
// End3D, IsIn3D, the optimized 2D functions, CreateContext), a matrix
// transform 0x10014700, the polygon draw 0x10014780 (the gradients and the
// edges; the sprites, the poly grids and the world models call it) and the
// dynamic initializer 0x10014ef0 (.CRT$XCU 0x10037050; it constructs the
// two dither objects of soft_dither.cpp, 0x1005bdf0 and 0x1005bde0, and
// registers the atexit destructors 0x10014f30, 0x10014f40).
//
// Evidence: Register entries 0x10013664 (from 0x10013620), 0x100137b4
// (from 0x10013680), 0x10013b24 (from 0x100137b0): /Qip. The scalar
// deleting destructor is first (COMDAT, /Qip). The pool .data1 0x10063f70
// .. 0x10064010 (the FuncInfo of 0x10013680 first). The atexit destructors
// at 0x10014f30, 0x10014f40 end the file.
//
// Related source: Quake r_edge.c (the span walk); d3d.ren d3d_init.cpp
//
// Compiler flags: /O2 /Qip /Qrcd (/Qrcd: the float to int conversions
// are fistp with no fldcw).
//
// Function order: our icl puts the members of CSpanDrawer after the
// functions that are not members, and soft_CreateContext after the dynamic
// initializer. Retail has the order of this list. We did not find the
// source form that gives the retail order.
//
// Functions (retail address, size, name; NEAR: see the ROUTINE comment):
//   0x10013620    48  CSpanDrawer::`scalar deleting destructor'
//   0x10013650    16  CSpanDrawer::CSpanDrawer
//   0x10013660    32  CSpanDrawer::~CSpanDrawer (register entry 0x10013664)
//   0x10013680   304  CSpanDrawer::DrawSpans (EH; the EH handler is at 0x100137a0)
//   0x100137b0   880  CSpanDrawer::DrawLine (register entry 0x100137b4)
//   0x10013b20  1696  CSpanDrawer::DrawSpan (register entry 0x10013b24) (NEAR)
//   0x100141c0    16  CSpanDrawer::Begin
//   0x100141d0    64  soft_TermD3D
//   0x10014210   112  soft_TermSubsystems
//   0x10014280    32  soft_DeleteContext (0x70)
//   0x100142a0    16  soft_GetInfoFlags (0xa0; also 0xbc)
//   0x100142b0    48  soft_Start3D (0x78)
//   0x100142e0    48  soft_End3D (0x7c)
//   0x10014310    16  soft_IsIn3D (0x80)
//   0x10014320    16  soft_StartOptimized2D (0x84)
//   0x10014330    16  soft_EndOptimized2D (0x88)
//   0x10014340    16  soft_IsInOptimized2D (0x8c)
//   0x10014350    64  soft_SetSkyTextures (0x58)
//   0x10014390   880  soft_CreateContext (0x6c) (NEAR)
//   0x10014700   128  soft_MatVMul_H
//   0x10014780  1904  soft_DrawPoly (NEAR)
//   0x10014ef0    64  dynamic initializer
//   0x10014f30    16  atexit destructor (0x1005bdf0)
//   0x10014f40    16  atexit destructor (0x1005bde0)


// Includes...

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "common_stuff.h"
#include "soft_dither.h"
#include "soft_context.h"
#include "../../Shogo/AppHeaders/matrix_ops.h"



// Defines...

#define W_SCALE				268435456.0f	// 2^28: the scale of the fixed point 1/z values.
#define FIX_ONE				65535.0f		// Retail uses 65535, not 65536.

// The six textures of the sky box (.bss 0x10040020). soft_SetSkyTextures
// copies them; drawskyobjects.cpp draws the sky box with them. The names
// of the function and of the structure are ours.
struct SkyTextures
{
	void	*m_pTextures[6];
};



// Defined in other files (to headers at integration)

// StdLith struct_bank.h.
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
void	sb_Term(StructBank *pBank);													// 0x100285c0 (StdLith)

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

inline void sb_Free(StructBank *pBank, void *pObj)
{
	((StructLink*)pObj)->m_pSLNext = pBank->m_FreeListHead;
	pBank->m_FreeListHead = (StructLink*)pObj;
}

// soft_texture.cpp.
struct PaletteLookup
{
	WORD			m_Colors[32][256];	// 0x0000 (shade 31 is the brightest)
};

struct RMip
{
	DWORD			m_Width;			// 0x00
	DWORD			m_Height;			// 0x04
	BYTE			*m_pData;			// 0x08 (the texels are in 4x4 tiles)
};

struct RTexture
{
	DLink			m_Link;				// 0x00
	void			*m_pTexture;		// 0x0c
	PaletteLookup	*m_pLookup;			// 0x10
	RMip			m_Mips[3];			// 0x14
};

struct SoftTexture
{
	RTexture		*m_pRTexture;		// 0x00
	DWORD			m_iMip;				// 0x04
	float			m_Scale;			// 0x08
	float			m_Scale2;			// 0x0c
};

#include "soft_texture.h"


// The vertex of the software rasterizer (32 bytes, the layout of a
// D3DTLVERTEX).
struct ClipVert
{
	DVector			m_vPos;				// +0x00
	float			m_fRHW;				// +0x0c
	BYTE			m_Color[4];			// +0x10 (b, g, r, a)
	DWORD			m_Unused;			// +0x14
	float			m_fU;				// +0x18 (in texels)
	float			m_fV;				// +0x1c (in texels)
};

// soft_frame.cpp: one line of a polygon (16 bytes).
struct SpanEdge
{
	float			m_Left;				// +0x00
	float			m_LeftLight;		// +0x04
	float			m_Right;			// +0x08
	float			m_RightLight;		// +0x0c
};

// soft_frame.cpp: the gradients of a polygon. The value at (x, y) is
// x*dX + base + y*dY. The "16" values are the steps for 16 pixels.
struct SpanGradients
{
	float			m_dZdX;				// +0x00
	float			m_dZdY;				// +0x04
	float			m_Z;				// +0x08
	long			m_dZ;				// +0x0c (the z step of one pixel, fixed point)
	float			m_dWdX;				// +0x10
	float			m_dWdY;				// +0x14
	float			m_dWdX16;			// +0x18
	float			m_W;				// +0x1c
	float			m_dUdX;				// +0x20
	float			m_dUdY;				// +0x24
	float			m_U;				// +0x28
	float			m_dVdX;				// +0x2c
	float			m_dVdY;				// +0x30
	float			m_V;				// +0x34
	float			m_dUdX16;			// +0x38
	float			m_dVdX16;			// +0x3c
};

// The fill functions of soft_DrawPoly (soft_frame.cpp, soft_dither.cpp).
typedef void (*PolyFillFn)(SpanEdge *pSpans, int yMin, int yMax, WORD id, BYTE alpha, int bAlpha, SpanGradients *pGrad);

// tagnodes.cpp.
struct SEdge;

struct SSurf
{
	int				m_Key;				// +0x00 (a larger key is in front)
	SEdge			*m_pEdges[2];		// +0x04 the left and the right edge
	void			*m_pPoly;			// +0x0c
	DLink			*m_pActiveLink;		// +0x10 (DrawLine: the link in the list of the surfaces at x)
	float			m_ZIStepU;			// +0x14
	float			m_ZIStepV;			// +0x18
	int				m_ZIStepUFixed;		// +0x1c
	float			m_SStepV;			// +0x20
	float			m_SStepU;			// +0x24
	float			m_SStepU8;			// +0x28
	float			m_TStepV;			// +0x2c
	float			m_TStepU;			// +0x30
	float			m_TStepU8;			// +0x34
	DWORD			m_bInside;			// +0x38 (DrawLine: the line is inside the surface at x)
	DWORD			m_bGradients;		// +0x3c
	SoftTexture		m_Texture;			// +0x40
};

struct SEdge
{
	SEdge			*m_pPrev;			// +0x00
	SEdge			*m_pNext;			// +0x04
	int				m_YEnd;				// +0x08
	int				m_DX;				// +0x0c
	int				m_X;				// +0x10 (16.16)
	int				m_Index;			// +0x14
	int				m_W;				// +0x18 (1/z * 2^28)
	int				m_DW;				// +0x1c
	float			m_U;				// +0x20 (u/z)
	float			m_V;				// +0x24 (v/z)
	float			m_DU;				// +0x28
	float			m_DV;				// +0x2c
	int				m_Light;			// +0x30 (16.16)
	int				m_DLight;			// +0x34
	int				m_Z;				// +0x38 (the z-buffer value)
	int				m_DZ;				// +0x3c
	SSurf			*m_pSurf;			// +0x40
};

class CEdgeTable;

class CActiveEdgeList
{
public:

					CActiveEdgeList();									// 0x10011030
	virtual			~CActiveEdgeList();									// 0x10011040

	void			Term();												// 0x10011060
	BOOL			NextScanline(CEdgeTable *pTable, int y, int unused);	// 0x10011080
	BOOL			Init();												// 0x100112d0


public:

	BOOL			m_bInitted;			// +0x04
	SEdge			m_Head;				// +0x08
	SEdge			m_Tail;				// +0x4c
};

class CEdgeTable
{
public:

	virtual			~CEdgeTable();
	void			Term();												// 0x100113c0


public:

	BOOL			m_bInitted;			// +0x04
	int				m_nScanlines;		// +0x08
};

// The world (the engine's WorldData and WorldBsp: only the fields used
// here).
struct SoftVert
{
	void			*m_pVec;			// 0x00
	float			m_Data04;			// 0x04
	float			m_Data08;			// 0x08
	BYTE			m_Pad0C[0x14 - 0x0c];
	BYTE			m_Color[4];			// 0x14
};

struct SoftPoly
{
	BYTE			m_Pad00[0x10];
	void			*m_pSurface;		// 0x10
	BYTE			m_Pad14[0x40 - 0x14];
	WORD			m_nVerts;			// 0x40
	WORD			m_Pad42;
	SoftVert		m_Verts[1];			// 0x44
};

struct SoftWorldBsp
{
	BYTE			m_Pad00[0x4c];
	SoftPoly		**m_Polies;			// 0x4c
	unsigned long	m_nPolies;			// 0x50
};

struct SoftWorldModel
{
	SoftWorldBsp	*m_pBsp;			// 0x00
};

struct SoftWorldData
{
	BYTE			m_Pad00[0x04];
	SoftWorldBsp	*m_pWorldBsp;		// 0x04
	BYTE			m_Pad08[0xa0 - 0x08];
	SoftWorldModel	**m_WorldModels;	// 0xa0
	unsigned long	m_nWorldModels;		// 0xa4
};

// The argument of CreateContext.
struct SoftContextInit
{
	SoftWorldData	*m_pWorld;
};

// A sky surface of the context (0x5c bytes).
struct SoftSkySurface
{
	BYTE			m_Pad00[0x4c];
	DPlane			*m_pPlane;			// 0x4c
	BYTE			m_Pad50[0x5c - 0x50];
};

// The render context (0x430 bytes).
struct SoftRenderContext
{
	DWORD			m_Data00;
	DWORD			m_Data04;
	SoftWorldData	*m_pWorld;			// 0x008
	WORD			m_wCurFrameCode;	// 0x00c
	WORD			m_Pad0E;
	SoftPoly		*m_pSkyPolies[6];	// 0x010
	SoftSkySurface	m_SkySurfaces[6];	// 0x028
	DPlane			m_SkyPlanes[6];		// 0x250
	float			m_SkyVerts[6][4][4];// 0x2b0
};

#include "common_draw.h"
extern StructBank		g_EdgeBank;		// 0x1005be98 (soft_frame.cpp; the SEdge structures, soft_display.cpp makes it)
extern StructBank		g_SurfBank;			// 0x1005be7c (soft_frame.cpp)
extern CEdgeTable		*g_pEdgeTable;		// 0x1005be78 (soft_frame.cpp makes it)

void	soft_TermObjectModules();			// 0x100199b0 (drawobjects.cpp)
void	soft_DoNothing();					// 0x10027c00 (worldtree.cpp)
void	soft_FreeTextures();				// 0x10025800 (soft_texture.cpp)



// Globals...
//
// icl puts .bss in the reverse order of definition: the statics first,
// then the globals.

// The frame buffers and the dither objects. Retail has these as common
// symbols (0x1005bde0 .. 0x1005be1f, after the .bss of all the objects);
// our icl puts them in the .bss of this object (defined first, they come
// after g_Grad, and the other .bss offsets stay as in retail). soft_display.cpp,
// soft_dither.cpp, soft_frame.cpp and drawparticles.cpp use them.
int				g_ScreenBytePitch;			// 0x1005be1c
int				g_ScreenPitch;				// 0x1005be18 (in WORDs)
WORD			*g_pScreen;					// 0x1005be14
int				g_BufHeight;				// 0x1005be10
int				g_BufWidth;					// 0x1005be0c
long			g_BufWidthFixed;			// 0x1005be08 (16.16)
DWORD			g_ZBytePitch;				// 0x1005be04: the pitch of the z buffer in bytes (soft_display.cpp)
int				g_ZPitch;					// 0x1005be00 (in DWORDs)
DWORD			*g_pZBuffer;				// 0x1005bdfc
unsigned char	g_DitherRow;				// 0x1005bdf8: the mask row of the line
unsigned char	*g_pDitherMask;				// 0x1005bdf4: the 8x8 mask of the alpha
CDitherTables	g_DitherTablesObj;			// 0x1005bdf0
CRunTables		g_DitherRunsObj;			// 0x1005bde0

// The lookup tables of the rasterizer (soft_display.cpp fills them in
// soft_InitDevice). Each table has one more entry than the code uses: the
// tables are 4 bytes apart in retail.
BOOL			g_bOddFrame;				// 0x1005bddc: changes at each model (drawmodel.cpp)
DWORD			g_TexWidthShift[0x1001];	// 0x10057dd8: byte (1 << i) is i (the low byte of entry w is the shift of width w)
float			g_InvTable[0x2001];			// 0x1004fdd4: 1 / i
float			g_InvZTable[0x2001];		// 0x10047dd0: 65535 / i
// 0x3ec0 bytes that no code uses (1004 entries of 16 bytes, the size of
// a SpanEdge (?)).
BYTE			g_Unused10043f10[0x3ec0];	// 0x10043f10

SpanGradients	g_Grad;						// 0x10043ed0: the gradients of the polygon of soft_DrawPoly
SpanEdge		g_Spans[1000];				// 0x10040050: the edges of the lines of the polygon of soft_DrawPoly
DWORD			g_ZBufferBytePitch;			// 0x10040044
void			*g_pZBufferMem;				// 0x10040040: the z-buffer (soft_display.cpp allocates it)
BOOL			g_bIn3D;					// 0x1004003c
BOOL			g_bInOptimized2D;			// 0x10040038
SkyTextures	g_SkyTextures;				// 0x10040020


// The state of the span that DrawSpan draws.
static RMip		*s_pSpanMip;				// 0x10040014
static DWORD	s_iSpanMip;					// 0x10040010
static SoftTexture	*s_pSpanTexture;		// 0x1004000c

// The state of the line that DrawLine draws.
//
// NEAR: our icl puts these statics in the order of their first use in the
// code (s_SpanStart 0x00, s_pSpanSurf 0x04, ..., s_iSpanMip 0x0c,
// s_pSpanTexture 0x10). Retail has the addresses in these comments.
static long		s_ClearStart;				// 0x10040008: the start of the part to clear (16.16)
static long		s_SpanStart;				// 0x10040004: the start of the span (16.16)
static SSurf	*s_pSpanSurf;				// 0x10040000: the surface of the span



// Classes...


// ----------------------------------------------------------------------- //
//	ROUTINE:	StoreDWords (inline)
//
//	PURPOSE:	Fills count DWORDs at pDest with val.
// ----------------------------------------------------------------------- //

inline void StoreDWords(void *pDest, DWORD val, int count)
{
	__asm
	{
		mov		ecx, count
		mov		edi, pDest
		mov		eax, val
		repne stosd
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	FillDWords (inline)
//
//	PURPOSE:	The fill of the z-buffer. Two inline levels: retail gives
//				the first copy in CSpanDrawer::DrawLine the highest stack
//				slots (0x1001380d). With one level icl gives it the lowest.
// ----------------------------------------------------------------------- //

inline void FillDWords(void *pDest, DWORD val, int count)
{
	StoreDWords(pDest, val, count);
}


// Draws the visible spans of the world. soft_frame.cpp has the object
// (.bss 0x1005be68). The scalar deleting destructor is COMDAT: with /Qip
// icl puts it first.
class CSpanDrawer
{
public:

					CSpanDrawer();
	virtual			~CSpanDrawer();

	void			DrawSpans(CEdgeTable *pTable);


protected:

	void			DrawLine(CActiveEdgeList *pList, int y);
	void			DrawSpan(long xStart, long xEnd, int y, SSurf *pSurf);


public:

	int				Begin();
	void			End() {m_bInFrame = FALSE;}	// inline only (no retail copy)



public:

	int				m_bInFrame;			// 0x04
	WORD			*m_pScreenLine;		// 0x08
	DWORD			*m_pZLine;			// 0x0c
};



// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	CSpanDrawer::CSpanDrawer   [0x10013650]
// ----------------------------------------------------------------------- //

CSpanDrawer::CSpanDrawer()
{
	m_bInFrame = FALSE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CSpanDrawer::~CSpanDrawer   [0x10013660]
//
//	NOTES:		Retail has a stack entry (mov eax,[esp+4]) before the
//				register entry 0x10013664, and the scalar deleting
//				destructor calls the register entry. The call of the inline
//				End makes the destructor too large for the icl inliner
//				(mcpcom -mIPOPT_trace=8: no INLINE of ??1 into ??_G). With
//				"m_bInFrame = FALSE" here, icl put the destructor in line
//				in the scalar deleting destructor (64 bytes, retail 48).
// ----------------------------------------------------------------------- //

CSpanDrawer::~CSpanDrawer()
{
	if(m_bInFrame)
		End();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CSpanDrawer::DrawSpans   [0x10013680]
//
//	PURPOSE:	Draws the spans of all the lines of the screen.
// ----------------------------------------------------------------------- //

void CSpanDrawer::DrawSpans(CEdgeTable *pTable)
{
	CActiveEdgeList list, *pList;
	int y;

	pList = &list;
	list.Init();

	m_pScreenLine = g_pScreen;
	m_pZLine = g_pZBuffer;

	for(y=0; y < pTable->m_nScanlines; y++)
	{
		list.NextScanline(pTable, y, TRUE);
		DrawLine(pList, y);

		m_pScreenLine += g_ScreenPitch;
		m_pZLine += g_ZPitch;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CSpanDrawer::DrawLine   [0x100137b0]
//
//	PURPOSE:	Walks the edges of one line. The surface with the highest
//				key is in front. Draws each span of the front surface and
//				clears the z-buffer where there is no surface.
// ----------------------------------------------------------------------- //

void CSpanDrawer::DrawLine(CActiveEdgeList *pList, int y)
{
	DLink activeList, *pHead, *pCur, *pAfter, *pLink;
	SEdge *pEdge, *pEnd, *pNext;
	SSurf *pTop;
	long x;
	int key;

	activeList.m_pData = 0;
	activeList.m_pNext = activeList.m_pPrev = &activeList;
	pHead = &activeList;

	pEdge = pList->m_Head.m_pNext;
	pEnd = &pList->m_Tail;
	if(pEdge == pEnd)
		return;

	s_SpanStart = pEdge->m_X;
	pTop = s_pSpanSurf = pEdge->m_pSurf;
	FillDWords(m_pZLine, 0xFFFFFFFF, s_SpanStart >> 16);

	while(pEdge != pEnd)
	{
		pEdge->m_pSurf->m_bInside = !pEdge->m_pSurf->m_bInside;
		if(pEdge->m_pSurf->m_bInside)
		{
			// It starts here: put it in the active list (sorted by key).
			pLink = (DLink*)sb_Allocate(&g_WorldBank12);
			pLink->m_pData = pEdge->m_pSurf;
			pEdge->m_pSurf->m_pActiveLink = pLink;

			key = pEdge->m_pSurf->m_Key;
			pAfter = activeList.m_pPrev;
			for(pCur=activeList.m_pNext; pCur != pHead; pCur=pCur->m_pNext)
			{
				if(key < ((SSurf*)pCur->m_pData)->m_Key)
				{
					pAfter = pCur->m_pPrev;
					break;
				}
			}

			dl_Insert(pAfter, pLink);
		}
		else
		{
			// It ends here.
			dl_Remove(pEdge->m_pSurf->m_pActiveLink);
			sb_Free(&g_WorldBank12, pEdge->m_pSurf->m_pActiveLink);
			pEdge->m_pSurf->m_pActiveLink = NULL;
		}

		if(!pTop->m_bInside)
		{
			if(activeList.m_pPrev != &activeList)
				pTop = (SSurf*)activeList.m_pPrev->m_pData;
		}
		else
		{
			if(pEdge->m_pSurf->m_bInside && pEdge->m_pSurf != pTop && pEdge->m_pSurf->m_Key > pTop->m_Key)
				pTop = pEdge->m_pSurf;
		}

		pNext = pEdge->m_pNext;
		if(pTop->m_bInside)
		{
			if(pTop != s_pSpanSurf)
			{
				if(s_ClearStart < s_SpanStart)
					FillDWords(&m_pZLine[s_ClearStart >> 16], 0xFFFFFFFF, (s_SpanStart - s_ClearStart) >> 16);

				s_ClearStart = pEdge->m_X;
				DrawSpan(s_SpanStart, pEdge->m_X, y, s_pSpanSurf);
				s_pSpanSurf = pTop;
				s_SpanStart = s_ClearStart;
			}
			else
			{
				s_ClearStart = pEdge->m_X;
			}
		}
		else
		{
			// No surface after this edge.
			if(s_ClearStart < s_SpanStart)
				FillDWords(&m_pZLine[s_ClearStart >> 16], 0xFFFFFFFF, (s_SpanStart - s_ClearStart) >> 16);

			s_ClearStart = pEdge->m_X;
			DrawSpan(s_SpanStart, pEdge->m_X, y, s_pSpanSurf);

			if(pEdge->m_pNext != pEnd)
				s_SpanStart = pNext->m_X;

			s_pSpanSurf = pTop;
		}

		pEdge = pEdge->m_pNext;
	}

	x = s_ClearStart >> 16;
	if(x < g_BufWidth)
		FillDWords(&m_pZLine[x], 0xFFFFFFFF, (DWORD)(g_BufWidthFixed - s_ClearStart) >> 16);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CSpanDrawer::DrawSpan   [0x10013b20]
//
//	PURPOSE:	Draws one span of a surface (xStart .. xEnd, 16.16) with
//				perspective texture mapping: the divide is done once for
//				each 8 pixels. Each pixel gets the shade of the light
//				value. Writes the z values of the span (or clears them if
//				the surface has no gradients).
//
//	NEAR:		1664 bytes, retail 1696. The blocks are in the retail
//				order. The order of the integer instructions in the setup
//				before the pixel loops, the x87 schedule and the register
//				choices differ. Found (ren-rows): "if(m_bGradients) ...
//				else ..." (not "if(!m_bGradients)") puts the blocks in the
//				retail order; the z values with a running z; the steps
//				and 8-pixel values are float (icl keeps them in x87
//				registers and spills them as QWORDs). Tried with no
//				change: the order of count/fInv; the edges read through
//				pSurf->m_pEdges[] in place of the pLeft/pRight locals; 40
//				orders of the statements of the no-gradients block (this
//				order is one of the best).
// ----------------------------------------------------------------------- //

void CSpanDrawer::DrawSpan(long xStart, long xEnd, int y, SSurf *pSurf)
{
	SEdge *pLeft, *pRight;
	RMip *pMip;
	DWORD *pTileY, uMask, vMask;
	BYTE *pTexels;
	PaletteLookup *pLookup;
	WORD *pColors, *pColors2;
	WORD *pLine, *pBlock, *pTail, *pDest, *pEnd;
	DWORD *pZ;
	long x, dx, count, nBlocks, nLeft, n;
	long w, wStep, wNext, wStep8;
	long light, lightStep, z, zStep;
	long u, v, du, dv, u2, v2;
	DWORD t1, t2;
	float fDX, fInv, fU, fV;
	float fUStep8, fVStep8, fU8, fV8, fUNext, fVNext, fZ8;
	float fZ;

	if(((xEnd - xStart) >> 16) <= 0)
		return;

	pLeft = pSurf->m_pEdges[0];
	pRight = pSurf->m_pEdges[1];

	x = xStart >> 16;
	count = (xEnd >> 16) - x + 1;
	dx = (xStart - pLeft->m_X) >> 16;
	fDX = (float)dx;
	fInv = 1.0f / ((float)((pRight->m_X >> 16) - (pLeft->m_X >> 16)) + 1.0f);

	// The texture.
	s_pSpanTexture = &pSurf->m_Texture;
	s_iSpanMip = pSurf->m_Texture.m_iMip;
	pMip = &pSurf->m_Texture.m_pRTexture->m_Mips[s_iSpanMip];
	s_pSpanMip = pMip;
	pTileY = g_TexRowOffsets[(BYTE)g_TexWidthShift[pMip->m_Width]];
	uMask = pMip->m_Width - 1;
	vMask = pMip->m_Height - 1;
	pTexels = pMip->m_pData;
	pLookup = pSurf->m_Texture.m_pRTexture->m_pLookup;

	pLine = &m_pScreenLine[x];
	pBlock = pLine;

	if(fInv > 1.0f)
		return;

	// The values at the start of the span and their steps.
	if(pSurf->m_bGradients)
	{
		wStep = pSurf->m_ZIStepUFixed;
		w = x * wStep + pLeft->m_W;
		fUStep8 = pSurf->m_SStepU8;
		fVStep8 = pSurf->m_TStepU8;
		fV = (float)x * pSurf->m_TStepU + pLeft->m_V;
		fU = (float)x * pSurf->m_SStepU + pLeft->m_U;
	}
	else
	{
		wStep = (long)((float)(pRight->m_W - pLeft->m_W) * fInv);
		fU = (pRight->m_U - pLeft->m_U) * fInv;
		fV = (pRight->m_V - pLeft->m_V) * fInv;
		w = pLeft->m_W + wStep * dx;
		fUStep8 = fU * 8.0f;
		fVStep8 = fV * 8.0f;
		fV = pLeft->m_V + fV * fDX;
		fU = pLeft->m_U + fU * fDX;
	}

	fUNext = fU8 = fU + fUStep8;
	fVNext = fV8 = fV + fVStep8;

	lightStep = (long)((float)(pRight->m_Light - pLeft->m_Light) * fInv);
	fZ = W_SCALE / (float)w;
	wNext = w + wStep * 8;
	wStep8 = wStep * 8;
	fZ8 = W_SCALE / (float)wNext;
	u = (long)(fU * fZ * FIX_ONE);
	v = (long)(fV * fZ * FIX_ONE);
	zStep = (long)((float)(pRight->m_Z - pLeft->m_Z) * fInv);
	z = pLeft->m_Z + dx * zStep;
	light = pLeft->m_Light + lightStep * dx;

	// The z values.
	if(pSurf->m_bGradients)
	{
		pZ = &m_pZLine[x];
		n = count >> 2;
		nLeft = count - (n << 2);
		while(n)
		{
			pZ[0] = z;
			z += zStep;
			pZ[1] = z;
			z += zStep;
			pZ[2] = z;
			z += zStep;
			pZ[3] = z;
			z += zStep;
			pZ += 4;
			n--;
		}

		while(nLeft)
		{
			nLeft--;
			*pZ = z;
			z += zStep;
			pZ++;
		}
	}
	else
	{
		FillDWords(&m_pZLine[x], 0xFFFFFFFF, count);
	}

	// The pixels: 8 for each divide.
	du = ((long)(fU8 * fZ8 * FIX_ONE) - u) >> 3;
	dv = ((long)(fZ8 * fV8 * FIX_ONE) - v) >> 3;

	nBlocks = count >> 3;
	pTail = &pLine[nBlocks << 3];
	nLeft = count & 7;
	wNext += wStep8;

	while(nBlocks)
	{
		fZ = W_SCALE / (float)wNext;
		nBlocks--;

		pEnd = pBlock + 8;
		pColors = pLookup->m_Colors[light >> 16];
		pDest = pBlock;
		do
		{
			v2 = v + dv;
			u2 = u + du;
			t1 = pTexels[pTileY[(v >> 16) & vMask] + g_TexColOffsets[(u >> 16) & uMask]];
			t2 = pTexels[pTileY[(v2 >> 16) & vMask] + g_TexColOffsets[(u2 >> 16) & uMask]];
			v = v2 + dv;
			u = u2 + du;

			light += lightStep * 2;
			pColors2 = pLookup->m_Colors[light >> 16];
			*((DWORD*)pDest) = pColors[t1] | (pColors2[t2] << 16);
			pColors = pColors2;
			pDest += 2;
		}
		while(pEnd > pDest);

		fUNext += fUStep8;
		fVNext += fVStep8;
		du = ((long)(fUNext * fZ * FIX_ONE) - u) >> 3;
		dv = ((long)(fVNext * fZ * FIX_ONE) - v) >> 3;
		pBlock += 8;
		wNext += wStep8;
	}

	if(nLeft > 0)
	{
		pDest = pTail;
		pEnd = pTail + nLeft;
		do
		{
			t1 = pTexels[pTileY[(v >> 16) & vMask] + g_TexColOffsets[(u >> 16) & uMask]];
			*pDest = pLookup->m_Colors[light >> 16][t1];
			light += lightStep;
			u += du;
			v += dv;
			pDest++;
		}
		while(pDest < pEnd);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CSpanDrawer::Begin   [0x100141c0]
// ----------------------------------------------------------------------- //

int CSpanDrawer::Begin()
{
	m_bInFrame = TRUE;
	return(TRUE);
}





// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TermD3D   [0x100141d0]
//
//	PURPOSE:	Frees the z-buffer and the textures.
// ----------------------------------------------------------------------- //

void soft_TermD3D()
{
	if(g_pZBufferMem)
	{
		free(g_pZBufferMem);
		g_pZBufferMem = NULL;
	}

	g_ZBufferBytePitch = 0;
	soft_FreeTextures();
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_TermSubsystems   [0x10014210]
// ----------------------------------------------------------------------- //

void soft_TermSubsystems()
{
	soft_TermObjectModules();
	soft_TermWorldBanks();
	soft_DoNothing();

	if(g_pEdgeTable)
	{
		g_pEdgeTable->Term();
		delete g_pEdgeTable;
		g_pEdgeTable = NULL;
	}

	sb_Term(&g_WorldBank12);
	sb_Term(&g_EdgeBank);
	sb_Term(&g_SurfBank);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DeleteContext   [0x10014280] (RenderStruct 0x70)
// ----------------------------------------------------------------------- //

void soft_DeleteContext(void *pContext)
{
	if(pContext)
		dfree(pContext);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetInfoFlags   [0x100142a0] (RenderStruct 0xa0)
//
// The linker folds the OptimizeSurface function (0xbc) into this one: it
// also returns 0.
// ----------------------------------------------------------------------- //

DWORD soft_GetInfoFlags()
{
	return(0);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_Start3D   [0x100142b0] (RenderStruct 0x78)
// ----------------------------------------------------------------------- //

int soft_Start3D()
{
	if(g_bIn3D)
		return(FALSE);

	g_bIn3D = TRUE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_End3D   [0x100142e0] (RenderStruct 0x7c)
// ----------------------------------------------------------------------- //

int soft_End3D()
{
	if(!g_bIn3D)
		return(FALSE);

	g_bIn3D = FALSE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_IsIn3D   [0x10014310] (RenderStruct 0x80)
//
// The engine gets a DBOOL (char): retail sign-extends the low byte.
// ----------------------------------------------------------------------- //

int soft_IsIn3D()
{
	return((char)g_bIn3D);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_StartOptimized2D   [0x10014320] (RenderStruct 0x84)
// ----------------------------------------------------------------------- //

int soft_StartOptimized2D()
{
	g_bInOptimized2D = TRUE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_EndOptimized2D   [0x10014330] (RenderStruct 0x88)
// ----------------------------------------------------------------------- //

void soft_EndOptimized2D()
{
	g_bInOptimized2D = FALSE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_IsInOptimized2D   [0x10014340] (RenderStruct 0x8c)
// ----------------------------------------------------------------------- //

int soft_IsInOptimized2D()
{
	return((char)g_bInOptimized2D);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SetSkyTextures   [0x10014350] (RenderStruct 0x58)
//
//	PURPOSE:	Keeps a copy of the six textures of the sky box.
//
// memcpy gives the retail code (icl puts it inline, with a stack slot
// for the call that it removed). A structure copy does not.
// ----------------------------------------------------------------------- //

void soft_SetSkyTextures(SkyTextures *pData)
{
	memcpy(&g_SkyTextures, pData, sizeof(g_SkyTextures));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SetVertBrightness (inline)
//
//	PURPOSE:	Puts the brightness of the color of each vertex of a BSP
//				in the third color byte.
// ----------------------------------------------------------------------- //

static void soft_SetVertBrightness(SoftWorldBsp *pBsp)
{
	SoftPoly *pPoly;
	SoftVert *pVert;
	unsigned long i, j;

	for(i=0; i < pBsp->m_nPolies; i++)
	{
		pPoly = pBsp->m_Polies[i];
		for(j=0; j < pPoly->m_nVerts; j++)
		{
			pVert = &pPoly->m_Verts[j];
			pVert->m_Color[2] = (BYTE)(pVert->m_Color[2] * 0.2968 + pVert->m_Color[1] * 0.585 + pVert->m_Color[0] * 0.109);
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_CreateContext   [0x10014390] (RenderStruct 0x6c)
//
//	PURPOSE:	Makes the render context of a world. Changes the vertex
//				colors of the world polygons to one brightness value
//				(in the third byte), and makes the six sky polygons.
//
//	NEAR:		896 bytes, retail 880. Retail multiplies the color bytes
//				in the order of the source (m_Color[2] first) and keeps
//				pContext in a stack slot. Our icl starts with m_Color[0]. The
//				pool has an unused copy of the three constants before the
//				used ones (0x10063fb0): evidence of an inline helper as
//				soft_SetVertBrightness.
// ----------------------------------------------------------------------- //

void* soft_CreateContext(SoftContextInit *pParams)
{
	SoftRenderContext *pContext;
	SoftPoly *pPoly;
	SoftVert *pVert;
	float *pVec;
	unsigned long i, j, k;

	pContext = (SoftRenderContext*)dalloc_z(sizeof(SoftRenderContext));
	if(!pContext)
		return(NULL);

	soft_SetVertBrightness(pParams->m_pWorld->m_pWorldBsp);
	for(k=0; k < pParams->m_pWorld->m_nWorldModels; k++)
		soft_SetVertBrightness(pParams->m_pWorld->m_WorldModels[k]->m_pBsp);

	pContext->m_pWorld = pParams->m_pWorld;
	pContext->m_wCurFrameCode = 0xFFFF;

	// The sky polygons.
	pVec = pContext->m_SkyVerts[0][0];
	for(i=0; i < 6; i++)
	{
		pContext->m_pSkyPolies[i] = (SoftPoly*)dalloc_z(sizeof(SoftPoly) - sizeof(SoftVert) + sizeof(SoftVert)*4);
		if(pContext->m_pSkyPolies[i])
		{
			pPoly = pContext->m_pSkyPolies[i];
			pPoly->m_nVerts = 4;
			for(j=0; j < 4; j++)
			{
				pVert = &pPoly->m_Verts[j];
				pVert->m_pVec = pVec;
				pVec += 4;
				pVert->m_Color[0] = pVert->m_Color[1] = pVert->m_Color[2] = 0xFF;
				pVert->m_Data08 = 0.0f;
				pVert->m_Data04 = 0.0f;
			}

			pPoly->m_pSurface = &pContext->m_SkySurfaces[i];
			pContext->m_SkySurfaces[i].m_pPlane = &pContext->m_SkyPlanes[i];
		}
	}

	pContext->m_SkyPlanes[0].m_Normal.x = 1.0f;
	pContext->m_SkyPlanes[0].m_Normal.y = 0.0f;
	pContext->m_SkyPlanes[0].m_Normal.z = 0.0f;

	pContext->m_SkyPlanes[1].m_Normal.x = -1.0f;
	pContext->m_SkyPlanes[1].m_Normal.y = 0.0f;
	pContext->m_SkyPlanes[1].m_Normal.z = 0.0f;

	pContext->m_SkyPlanes[2].m_Normal.x = 0.0f;
	pContext->m_SkyPlanes[2].m_Normal.y = 1.0f;
	pContext->m_SkyPlanes[2].m_Normal.z = 0.0f;

	pContext->m_SkyPlanes[3].m_Normal.x = 0.0f;
	pContext->m_SkyPlanes[3].m_Normal.y = -1.0f;
	pContext->m_SkyPlanes[3].m_Normal.z = 0.0f;

	pContext->m_SkyPlanes[4].m_Normal.x = 0.0f;
	pContext->m_SkyPlanes[4].m_Normal.y = 0.0f;
	pContext->m_SkyPlanes[4].m_Normal.z = 1.0f;

	pContext->m_SkyPlanes[5].m_Normal.x = 0.0f;
	pContext->m_SkyPlanes[5].m_Normal.y = 0.0f;
	pContext->m_SkyPlanes[5].m_Normal.z = -1.0f;

	return(pContext);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_MatVMul_H   [0x10014700]
//
//	PURPOSE:	The matrix multiply with the homogenous divide (the SDK's
//				MatVMul_H as a function). Returns 1/w.
// ----------------------------------------------------------------------- //

float soft_MatVMul_H(DVector *pDest, DMatrix *pMat, DVector *pSrc)
{
	float one_over_w = 1.0f / (pMat->m[3][0]*pSrc->x + pMat->m[3][1]*pSrc->y + pMat->m[3][2]*pSrc->z + pMat->m[3][3]);

	pDest->x = one_over_w * (pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3]);
	pDest->y = one_over_w * (pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3]);
	pDest->z = one_over_w * (pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3]);
	return one_over_w;
}


// Walks one edge of the polygon of soft_DrawPoly into the span array.
static void soft_ScanEdge(ClipVert *pTop, ClipVert *pBottom, int top, int bottom,
	float *pDest, int *pYMin, int *pYMax)
{
	int n;
	float x, xStep, light, lightStep, invDY, topY, topX;

	if(top < *pYMin)
		*pYMin = top;

	if(bottom > *pYMax)
		*pYMax = bottom;

	invDY = 1.0f / (pBottom->m_vPos.y - pTop->m_vPos.y);
	xStep = (pBottom->m_vPos.x - pTop->m_vPos.x) * invDY;
	topY = pTop->m_vPos.y;
	topX = pTop->m_vPos.x;
	x = (ceil(topY) - topY) * xStep + topX;

	light = (BYTE)(((pTop->m_Color[2] + pTop->m_Color[1] + pTop->m_Color[0]) >> 2) + 32);
	lightStep = ((BYTE)(((pBottom->m_Color[2] + pBottom->m_Color[1] + pBottom->m_Color[0]) >> 2) + 32) - light) * invDY;

	if(bottom >= g_BufHeight)
		bottom = g_BufHeight - 1;

	n = bottom - top;
	while(n--)
	{
		pDest[0] = (float)DMIN(DMAX(0.0f, x), (float)(g_ScreenWidth - 1));
		x += xStep;
		pDest[1] = (float)light;
		light += lightStep;
		pDest += 4;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawPoly   [0x10014780]
//
//	PURPOSE:	Draws a convex polygon (screen space vertices). Makes the
//				gradients of z, 1/z, u/z and v/z from the first three
//				vertices (plane equations), walks the edges into the left
//				and the right span arrays (x and the light at each line)
//				and calls the fill function for the lines.
//
//	NEAR:		The same size (1904 bytes). Retail loads the vertex
//				values again for each subtraction and keeps N in memory
//				(it reloads N.z and divides two times, where our icl
//				multiplies by 1/N.z); our icl keeps the values of vertex 0
//				in registers. The formulas give the values of an x87 model
//				of the retail code (random vertices). Found (ren-rows):
//				retail reads and writes yMin and yMax through pointers
//				(lea of the stack slot at each use), thus the edge walk is
//				an inline helper with &yMin, &yMax (soft_ScanEdge); its
//				values are float (the 0.0f of the clamp is a DWORD
//				constant); DMAX(0.0f, x) gives the retail branch order.
//				Tried with no gain: a helper for the gradients (static:
//				not inlined; inline: 2240 bytes); NormVec(&N).
// ----------------------------------------------------------------------- //

void soft_DrawPoly(ClipVert *pVerts, int nVerts, WORD id, BYTE alpha, int bAlpha, PolyFillFn fn)
{
	DVector e1, e2, N, t1, t2;
	float uw[3], vw[3];
	ClipVert *pPrev, *pCur, *pTop, *pBottom;
	float *pDest;
	int i, k, yMin, yMax, y1, y2, top, bottom;

	// The z gradients.
	VEC_SUB(e1, pVerts[1].m_vPos, pVerts[0].m_vPos);
	VEC_SUB(e2, pVerts[2].m_vPos, pVerts[0].m_vPos);
	VEC_CROSS(N, e1, e2);
	VEC_NORM(N);
	g_Grad.m_dZdX = -N.x / N.z;
	g_Grad.m_dZdY = -N.y / N.z;
	g_Grad.m_dZ = (long)(g_Grad.m_dZdX * 65536.0f * 65535.0f);
	g_Grad.m_Z = pVerts[0].m_vPos.z - g_Grad.m_dZdX*pVerts[0].m_vPos.x - g_Grad.m_dZdY*pVerts[0].m_vPos.y;

	// The 1/z gradients.
	VEC_SET(t1, e1.x, e1.y, pVerts[1].m_fRHW - pVerts[0].m_fRHW);
	VEC_SET(t2, e2.x, e2.y, pVerts[2].m_fRHW - pVerts[0].m_fRHW);
	VEC_CROSS(N, t1, t2);
	VEC_NORM(N);
	g_Grad.m_dWdX = -N.x / N.z;
	g_Grad.m_dWdY = -N.y / N.z;
	g_Grad.m_dWdX16 = g_Grad.m_dWdX * 16.0f;
	g_Grad.m_W = pVerts[0].m_fRHW - g_Grad.m_dWdX*pVerts[0].m_vPos.x - g_Grad.m_dWdY*pVerts[0].m_vPos.y;

	// The u/z gradients.
	for(k=0; k < 3; k++)
		uw[k] = pVerts[k].m_fU * g_CurTexture.m_Scale2 * pVerts[k].m_fRHW;

	VEC_SET(t1, e1.x, e1.y, uw[1] - uw[0]);
	VEC_SET(t2, e2.x, e2.y, uw[2] - uw[0]);
	VEC_CROSS(N, t1, t2);
	VEC_NORM(N);
	g_Grad.m_dUdX = -N.x / N.z;
	g_Grad.m_dUdY = -N.y / N.z;
	g_Grad.m_dUdX16 = g_Grad.m_dUdX * 16.0f;
	g_Grad.m_U = uw[0] - g_Grad.m_dUdX*pVerts[0].m_vPos.x - g_Grad.m_dUdY*pVerts[0].m_vPos.y;

	// The v/z gradients.
	for(k=0; k < 3; k++)
		vw[k] = pVerts[k].m_fV * g_CurTexture.m_Scale * pVerts[k].m_fRHW;

	VEC_SET(t1, e1.x, e1.y, vw[1] - vw[0]);
	VEC_SET(t2, e2.x, e2.y, vw[2] - vw[0]);
	VEC_CROSS(N, t1, t2);
	VEC_NORM(N);
	g_Grad.m_dVdX = -N.x / N.z;
	g_Grad.m_dVdY = -N.y / N.z;
	g_Grad.m_dVdX16 = g_Grad.m_dVdX * 16.0f;
	g_Grad.m_V = vw[0] - g_Grad.m_dVdX*pVerts[0].m_vPos.x - g_Grad.m_dVdY*pVerts[0].m_vPos.y;

	// The edges.
	yMax = -300000;
	yMin = 300000;

	pPrev = &pVerts[nVerts-1];
	for(i=0; i < nVerts; i++)
	{
		pCur = &pVerts[i];

		y1 = (int)ceil(pPrev->m_vPos.y);
		y2 = (int)ceil(pCur->m_vPos.y);
		if(y1 < y2)
		{
			// A right edge (it goes down).
			top = y1;
			bottom = y2;
			pDest = &g_Spans[y1].m_Right;
			pTop = pPrev;
			pBottom = pCur;
		}
		else if(y2 < y1)
		{
			// A left edge (it goes up).
			top = y2;
			bottom = y1;
			pDest = &g_Spans[y2].m_Left;
			pTop = pCur;
			pBottom = pPrev;
		}
		else
		{
			pPrev = pCur;
			continue;
		}

		soft_ScanEdge(pTop, pBottom, top, bottom, pDest, &yMin, &yMax);

		pPrev = pCur;
	}

	if(yMax > yMin)
		fn(g_Spans, yMin, yMax, id, alpha, bAlpha, &g_Grad);
}
