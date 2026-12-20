// soft_dither.cpp -- the dithered span fill and the dither tables.
//
// soft.ren 0x10025f20 .. 0x10027b90: 8 functions, 7280 bytes.
//
// A callback 0x10025f20 (given by drawsprite.cpp), two classes with
// vtables (.data 0x10037b90: 0x10026820 .. 0x10026b60; .data 0x10037ba0:
// 0x10026b70 .. 0x10026ea0; their global objects are .bss 0x1005bdf0 and
// 0x1005bde0) and the dither table builder 0x10026eb0 (the 4x4 pattern
// strings .data1 0x10064570 .. 0x10064670).
//
// Evidence: The pool .data1 0x10064560 .. 0x1006456f, then the strings.
// .data 0x10037b30 .. 0x10037baf. The start (0x10025f20) is not certain:
// 0x10025f20 can be the last function of soft_texture.cpp.
//
// Related source: Blood II SOFT.REN
//
// The file needs /Qip: with /Qip the destructor of CDitherTables is
// inline in its scalar deleting destructor, and the class members come
// in the order of retail.
//
// Functions (retail address, size, name):
//   0x10025f20  2304  soft_DrawDitheredSpans (the span callback of soft_DrawPoly)
//   0x10026820    48  CDitherTables::`scalar deleting destructor' (vtable .data 0x10037b90)
//   0x10026850   784  CDitherTables::CDitherTables
//   0x10026b60    16  CDitherTables::~CDitherTables
//   0x10026b70    48  CDitherRuns::`scalar deleting destructor' (vtable .data 0x10037ba0) NEAR: the destructor is not inline in ours (17 instructions, retail 13)
//   0x10026ba0   768  CDitherRuns::CDitherRuns
//   0x10026ea0    16  CDitherRuns::~CDitherRuns
//   0x10026eb0  3296  CDitherRuns::MakeRuns


// Includes...

#include <windows.h>
#include <string.h>
#include "soft_dither.h"


// Defined in other files (to headers at integration)

// The edge of a polygon on one line (soft_DrawPoly fills an array of them).
struct SpanEdge
{
	float			m_XLeft;			// 0x00
	float			m_LightLeft;		// 0x04 (0 .. 255)
	float			m_XRight;			// 0x08
	float			m_LightRight;		// 0x0c
};

// The gradients of a textured polygon (soft_context.cpp, .bss 0x10043ed0).
// W is 1/z, U and V are u/z and v/z.
struct SpanGradients
{
	float			m_dZdX;				// 0x00
	float			m_dZdY;				// 0x04
	float			m_Z0;				// 0x08
	long			m_dZdXFixed;		// 0x0c
	float			m_dWdX;				// 0x10
	float			m_dWdY;				// 0x14
	float			m_dWdX16;			// 0x18
	float			m_W0;				// 0x1c
	float			m_dUdX;				// 0x20
	float			m_dUdY;				// 0x24
	float			m_U0;				// 0x28
	float			m_dVdX;				// 0x2c
	float			m_dVdY;				// 0x30
	float			m_V0;				// 0x34
	float			m_dUdX16;			// 0x38
	float			m_dVdX16;			// 0x3c
};

// The texture state of soft_texture.cpp.
struct PaletteLookup
{
	WORD			m_Colors[32][256];
};

struct RMip
{
	DWORD			m_Width;
	DWORD			m_Height;
	BYTE			*m_pData;
};

struct RTexture
{
	BYTE			m_Pad00[0x10];
	PaletteLookup	*m_pLookup;			// 0x10
	RMip			m_Mips[3];			// 0x14
};

struct SoftTexture
{
	RTexture		*m_pRTexture;		// 0x00
	DWORD			m_iMip;				// 0x04
};

extern SoftTexture		*g_pCurTexture;			// 0x10037b20 (soft_texture.cpp)
extern DWORD			g_TileY[15][256];		// 0x1005c654 (soft_texture.cpp)
extern DWORD			g_TileX[256];			// 0x10060254 (soft_texture.cpp)
extern DWORD			g_TexWidthShift[];		// 0x10057dd8 (the low byte is the shift)

extern BOOL				g_bOddFrame;			// 0x1005bddc (soft_context.cpp)
extern unsigned char	*g_pDitherMask;			// 0x1005bdf4 (soft_context.cpp)
extern unsigned char	g_DitherRow;			// 0x1005bdf8 (soft_context.cpp)
extern DWORD			*g_pZBuffer;			// 0x1005bdfc (soft_context.cpp)
extern int				g_ZPitch;				// 0x1005be00 (soft_context.cpp, in DWORDs)
extern WORD				*g_pScreen;				// 0x1005be14 (soft_context.cpp)
extern int				g_ScreenPitch;			// 0x1005be18 (soft_context.cpp, in WORDs)


// Globals...

DitherRun		g_DitherRunData[NUM_DITHER_PATTERNS];	// 0x10060990
DitherRun		*g_DitherRuns[NUM_DITHER_LEVELS];		// 0x10060800
unsigned char	*g_DitherMasks[NUM_DITHER_LEVELS];		// 0x10060660


// The 8x8 bit masks of the levels (.data 0x10037b30). Each byte is one
// row of the mask.
unsigned char g_MaskPatterns[11][8] =		// 0x10037b30
{
	{0x00, 0x20, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00},
	{0x20, 0x00, 0x02, 0x00, 0x80, 0x00, 0x08, 0x00},
	{0x20, 0x02, 0x80, 0x08, 0x20, 0x02, 0x80, 0x08},
	{0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11},
	{0xaa, 0x44, 0xaa, 0x11, 0xaa, 0x44, 0xaa, 0x11},
	{0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa},
	{0x55, 0xbb, 0x55, 0xee, 0xbb, 0xee, 0xbb, 0xee},
	{0xbb, 0xee, 0xbb, 0xee, 0xbb, 0xee, 0xbb, 0xee},
	{0xdf, 0xfd, 0x7f, 0xf7, 0xdf, 0xfd, 0x7f, 0xf7},
	{0xff, 0xdf, 0xff, 0xff, 0xff, 0xfd, 0xff, 0xff},
	{0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff}
};


// Counts the runs of one pattern.
#define MAKE_RUN(run) \
	for(y=0; y < 64; y += 8) \
	{ \
		pRow = &pattern[y]; \
		for(x=0; x < 8; x++) \
		{ \
			pSolid = &run.m_Solid[y+x]; \
			pClear = &run.m_Clear[y+x]; \
			count = 0; \
			i = x; \
			while(i < 8 && pRow[i] != ' ') \
			{ \
				i++; \
				count++; \
			} \
			*pSolid = count; \
			count = 0; \
			while(i < 8 && pRow[i] == ' ') \
			{ \
				i++; \
				count++; \
			} \
			*pClear = count; \
		} \
	}

#define SET_MASKS(from, to, iPattern) \
	for(i=from; i < to; i++) \
		g_DitherMasks[i] = g_MaskPatterns[iPattern];

#define SET_RUNS(from, to, iPattern) \
	for(i=from; i < to; i++) \
		g_DitherRuns[i] = &g_DitherRunData[iPattern];


// One pixel of a span: the z test, the texel (0 is transparent), the
// shade of the palette lookup.
#define DRAW_SPAN_PIXEL() \
	if(z < *pZ) \
	{ \
		texel = pTexels[pTileY[(v >> 16) & vMask] + g_TileX[(u >> 16) & uMask]]; \
		if(texel) \
		{ \
			*pScreen = pColors[((light >> 14) << 8) + texel]; \
			*pZ = z; \
		} \
	}

#define DRAW_DITHER_PIXEL() \
	bit = (1 << (x & 7)) & g_DitherRow; \
	if(z < *pZ && bit) \
	{ \
		texel = pTexels[pTileY[(v >> 16) & vMask] + g_TileX[(u >> 16) & uMask]]; \
		if(texel) \
		{ \
			*pScreen = pColors[((light >> 14) << 8) + texel]; \
			*pZ = z; \
		} \
	}


// ------------------------------------------------------------------ //
// The span fill.
// ------------------------------------------------------------------ //

// 0x10025f20: fills the lines yStart .. yEnd-1 of a polygon with the
// current texture (perspective correct every 16 pixels). With bDither and
// an alpha below 255, the pixels go through the 8x8 mask of the alpha.
// NEAR: ours 2320 bytes, retail 2304. The structure and the FPU code
// are the same; the register use in the two dithered loops is different.
// The locals are float: icl keeps float locals in 8-byte stack slots.
void soft_DrawDitheredSpans(SpanEdge *pEdges, int yStart, int yEnd, WORD color,
	BYTE alpha, int bDither, SpanGradients *pGrad)
{
	RTexture *pRTex;
	WORD *pColors, *pScreen;
	DWORD *pTileY, *pZ;
	BYTE *pTexels;
	DWORD uMask, vMask, z;
	float dWdX, dWdX16, dWdY, dZ0, dZdY, dZdX, dW0, dUdX, dUdY, dU0;
	float dVdX, dVdY, dV0, dUdX16, dVdX16;
	float xLeft, xRight, w, uw, vw, invW;
	long dz, light, dLight, u, v, du, dv;
	float fx, fy, lightSlope;
	int y, x, count, nSpans, nLeft, i;
	BOOL bDitherSpan;
	DWORD bit;
	SpanEdge *pEdge;
	BYTE texel;

	pRTex = g_pCurTexture->m_pRTexture;
	dz = pGrad->m_dZdXFixed;
	pColors = pRTex->m_pLookup->m_Colors[0];
	pTileY = g_TileY[(BYTE)g_TexWidthShift[pRTex->m_Mips[g_pCurTexture->m_iMip].m_Width]];
	uMask = pRTex->m_Mips[g_pCurTexture->m_iMip].m_Width - 1;
	vMask = pRTex->m_Mips[g_pCurTexture->m_iMip].m_Height - 1;
	pTexels = pRTex->m_Mips[g_pCurTexture->m_iMip].m_pData;

	dWdX = pGrad->m_dWdX;
	dWdX16 = pGrad->m_dWdX16;
	dWdY = pGrad->m_dWdY;
	dZ0 = pGrad->m_Z0;
	dZdY = pGrad->m_dZdY;
	dZdX = pGrad->m_dZdX;
	dW0 = pGrad->m_W0;
	dUdX = pGrad->m_dUdX;
	dUdY = pGrad->m_dUdY;
	dU0 = pGrad->m_U0;
	dVdX = pGrad->m_dVdX;
	dVdY = pGrad->m_dVdY;
	dV0 = pGrad->m_V0;
	dUdX16 = pGrad->m_dUdX16;
	dVdX16 = pGrad->m_dVdX16;

	bDitherSpan = FALSE;
	if(bDither && alpha < 255)
	{
		bDitherSpan = TRUE;
		g_pDitherMask = g_DitherMasks[(alpha * 100) / 256];
	}

	for(y=yStart, pEdge=&pEdges[yStart]; y < yEnd; y++, pEdge++)
	{
		xLeft = pEdge->m_XLeft;
		xRight = pEdge->m_XRight;
		x = (int)xLeft;
		count = (int)xRight - x;
		if(count <= 0)
			continue;

		lightSlope = (pEdge->m_LightRight - pEdge->m_LightLeft) / (xRight - xLeft);
		fx = (float)x;
		fy = (float)y;

		z = (DWORD)((fx*dZdX + dZ0 + fy*dZdY) * 4294901760.0f);
		light = (long)(pEdge->m_LightLeft * 2048.0f);
		dLight = (long)(lightSlope * 2048.0f);
		nLeft = count & 15;
		nSpans = count >> 4;

		w = fx*dWdX + dW0 + fy*dWdY;
		invW = 65536.0f / w;
		uw = fx*dUdX + dU0 + fy*dUdY;
		vw = fx*dVdX + dV0 + fy*dVdY;
		u = (long)(uw * invW);
		v = (long)(vw * invW);

		w += dWdX16;
		uw += dUdX16;
		vw += dVdX16;
		invW = 65536.0f / w;
		du = ((long)(uw * invW) - u) >> 4;
		dv = ((long)(vw * invW) - v) >> 4;

		pZ = &g_pZBuffer[y*g_ZPitch + x];
		pScreen = &g_pScreen[y*g_ScreenPitch + x];

		if(!bDitherSpan)
		{
			for(; nSpans; nSpans--)
			{
				w += dWdX16;
				invW = 65536.0f / w;

				for(i=16; i; i--)
				{
					DRAW_SPAN_PIXEL();
					pScreen++;
					light += dLight;
					z += dz;
					u += du;
					v += dv;
					pZ++;
				}

				uw += dUdX16;
				vw += dVdX16;
				du = ((long)(uw * invW) - u) >> 4;
				dv = ((long)(vw * invW) - v) >> 4;
			}

			for(; nLeft; nLeft--)
			{
				DRAW_SPAN_PIXEL();
				pZ++;
				pScreen++;
				v += dv;
				u += du;
				z += dz;
				light += dLight;
			}
		}
		else
		{
			x += g_bOddFrame;
			g_DitherRow = g_pDitherMask[(y + g_bOddFrame) & 7];

			for(; nSpans; nSpans--)
			{
				w += dWdX16;
				invW = 65536.0f / w;

				for(i=16; i; i--)
				{
					DRAW_DITHER_PIXEL();
					light += dLight;
					pZ++;
					pScreen++;
					z += dz;
					u += du;
					v += dv;
					x++;
				}

				uw += dUdX16;
				vw += dVdX16;
				du = ((long)(uw * invW) - u) >> 4;
				dv = ((long)(vw * invW) - v) >> 4;
			}

			for(; nLeft; nLeft--)
			{
				DRAW_DITHER_PIXEL();
				light += dLight;
				pZ++;
				x++;
				v += dv;
				pScreen++;
				u += du;
				z += dz;
			}
		}
	}
}


// ------------------------------------------------------------------ //
// CDitherTables
// ------------------------------------------------------------------ //

// 0x10026850
CDitherTables::CDitherTables()
{
	int i;

	SET_MASKS(0, 4, 0);
	SET_MASKS(4, 9, 1);
	SET_MASKS(9, 19, 2);
	SET_MASKS(19, 31, 3);
	SET_MASKS(31, 44, 4);
	SET_MASKS(44, 56, 5);
	SET_MASKS(56, 68, 6);
	SET_MASKS(68, 81, 7);
	SET_MASKS(81, 90, 8);
	SET_MASKS(90, 96, 9);
	SET_MASKS(96, 100, 10);
}


// 0x10026b60
CDitherTables::~CDitherTables()
{
}


// ------------------------------------------------------------------ //
// CDitherRuns
// ------------------------------------------------------------------ //

// 0x10026ba0
CDitherRuns::CDitherRuns()
{
	int i;

	SET_RUNS(0, 3, 11);
	SET_RUNS(3, 6, 10);
	SET_RUNS(6, 12, 9);
	SET_RUNS(12, 25, 8);
	SET_RUNS(25, 37, 7);
	SET_RUNS(37, 50, 6);
	SET_RUNS(50, 62, 5);
	SET_RUNS(62, 75, 4);
	SET_RUNS(75, 87, 3);
	SET_RUNS(87, 93, 2);
	SET_RUNS(93, 100, 1);

	MakeRuns();
}


// 0x10026ea0
CDitherRuns::~CDitherRuns()
{
}


// 0x10026eb0: makes the run lengths of the 12 patterns. A '*' is a set
// pixel. Each strcpy writes 9 bytes into a row of 8 bytes: the
// terminator goes into the first byte of the next row (the next strcpy
// writes it again). The buffer has 72 bytes, thus the terminator of the
// last row stays in the buffer.
// NEAR: 24 byte loads use the registers in the other order (base and
// index are swapped). The size is the same.
void CDitherRuns::MakeRuns()
{
	unsigned char pattern[72];
	unsigned char *pRow, *pSolid, *pClear;
	int x, y, i, count;

	strcpy((char*)&pattern[0], "        ");
	strcpy((char*)&pattern[8], "        ");
	strcpy((char*)&pattern[16], "        ");
	strcpy((char*)&pattern[24], "        ");
	strcpy((char*)&pattern[32], "        ");
	strcpy((char*)&pattern[40], "        ");
	strcpy((char*)&pattern[48], "        ");
	strcpy((char*)&pattern[56], "        ");
	MAKE_RUN(g_DitherRunData[11]);

	strcpy((char*)&pattern[0], "        ");
	strcpy((char*)&pattern[8], "        ");
	strcpy((char*)&pattern[16], "  *     ");
	strcpy((char*)&pattern[24], "        ");
	strcpy((char*)&pattern[32], "        ");
	strcpy((char*)&pattern[40], "      * ");
	strcpy((char*)&pattern[48], "        ");
	strcpy((char*)&pattern[56], "        ");
	MAKE_RUN(g_DitherRunData[10]);

	strcpy((char*)&pattern[0], "  *     ");
	strcpy((char*)&pattern[8], "        ");
	strcpy((char*)&pattern[16], "      * ");
	strcpy((char*)&pattern[24], "        ");
	strcpy((char*)&pattern[32], "*       ");
	strcpy((char*)&pattern[40], "        ");
	strcpy((char*)&pattern[48], "    *   ");
	strcpy((char*)&pattern[56], "        ");
	MAKE_RUN(g_DitherRunData[9]);

	strcpy((char*)&pattern[0], "  *     ");
	strcpy((char*)&pattern[8], "      * ");
	strcpy((char*)&pattern[16], "*       ");
	strcpy((char*)&pattern[24], "    *   ");
	strcpy((char*)&pattern[32], "  *     ");
	strcpy((char*)&pattern[40], "      * ");
	strcpy((char*)&pattern[48], "*       ");
	strcpy((char*)&pattern[56], "     *  ");
	MAKE_RUN(g_DitherRunData[8]);

	strcpy((char*)&pattern[0], " *   *  ");
	strcpy((char*)&pattern[8], "   *   *");
	strcpy((char*)&pattern[16], " *   *  ");
	strcpy((char*)&pattern[24], "   *   *");
	strcpy((char*)&pattern[32], " *   *  ");
	strcpy((char*)&pattern[40], "   *   *");
	strcpy((char*)&pattern[48], " *   *  ");
	strcpy((char*)&pattern[56], "   *   *");
	MAKE_RUN(g_DitherRunData[7]);

	strcpy((char*)&pattern[0], "* * * * ");
	strcpy((char*)&pattern[8], " *   *  ");
	strcpy((char*)&pattern[16], "* * * * ");
	strcpy((char*)&pattern[24], "   *   *");
	strcpy((char*)&pattern[32], "* * * * ");
	strcpy((char*)&pattern[40], " *   *  ");
	strcpy((char*)&pattern[48], "* * * * ");
	strcpy((char*)&pattern[56], "   *   *");
	MAKE_RUN(g_DitherRunData[6]);

	strcpy((char*)&pattern[0], "* * * * ");
	strcpy((char*)&pattern[8], " * * * *");
	strcpy((char*)&pattern[16], "* * * * ");
	strcpy((char*)&pattern[24], " * * * *");
	strcpy((char*)&pattern[32], "* * * * ");
	strcpy((char*)&pattern[40], " * * * *");
	strcpy((char*)&pattern[48], "* * * * ");
	strcpy((char*)&pattern[56], " * * * *");
	MAKE_RUN(g_DitherRunData[5]);

	strcpy((char*)&pattern[0], " * * * *");
	strcpy((char*)&pattern[8], "* *** **");
	strcpy((char*)&pattern[16], " * * * *");
	strcpy((char*)&pattern[24], "*** *** ");
	strcpy((char*)&pattern[32], " * * * *");
	strcpy((char*)&pattern[40], "* *** **");
	strcpy((char*)&pattern[48], " * * * *");
	strcpy((char*)&pattern[56], "*** *** ");
	MAKE_RUN(g_DitherRunData[4]);

	strcpy((char*)&pattern[0], "* *** **");
	strcpy((char*)&pattern[8], "*** *** ");
	strcpy((char*)&pattern[16], "* *** **");
	strcpy((char*)&pattern[24], "*** *** ");
	strcpy((char*)&pattern[32], "* *** **");
	strcpy((char*)&pattern[40], "*** *** ");
	strcpy((char*)&pattern[48], "* *** **");
	strcpy((char*)&pattern[56], "*** *** ");
	MAKE_RUN(g_DitherRunData[3]);

	strcpy((char*)&pattern[0], "** *****");
	strcpy((char*)&pattern[8], "****** *");
	strcpy((char*)&pattern[16], " *******");
	strcpy((char*)&pattern[24], "**** ***");
	strcpy((char*)&pattern[32], "** *****");
	strcpy((char*)&pattern[40], "****** *");
	strcpy((char*)&pattern[48], " *******");
	strcpy((char*)&pattern[56], "**** ***");
	MAKE_RUN(g_DitherRunData[2]);

	strcpy((char*)&pattern[0], "********");
	strcpy((char*)&pattern[8], "** *****");
	strcpy((char*)&pattern[16], "********");
	strcpy((char*)&pattern[24], "********");
	strcpy((char*)&pattern[32], "********");
	strcpy((char*)&pattern[40], "****** *");
	strcpy((char*)&pattern[48], "********");
	strcpy((char*)&pattern[56], "********");
	MAKE_RUN(g_DitherRunData[1]);

	strcpy((char*)&pattern[0], "********");
	strcpy((char*)&pattern[8], "********");
	strcpy((char*)&pattern[16], "********");
	strcpy((char*)&pattern[24], "********");
	strcpy((char*)&pattern[32], "********");
	strcpy((char*)&pattern[40], "********");
	strcpy((char*)&pattern[48], "********");
	strcpy((char*)&pattern[56], "********");
	MAKE_RUN(g_DitherRunData[0]);
}
