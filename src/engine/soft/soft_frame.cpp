// soft_frame.cpp -- the span draw functions and the frame draw.
//
// soft.ren 0x10014f50 .. 0x10015d30: 8 functions, 3552 bytes.
//
// Two span callbacks (0x10014f50: one color; 0x10015050: textured, with
// the perspective correction every 16 pixels). The sprite, poly grid and
// world model code give them by address to the polygon fill of
// soft_context.cpp (0x10014780). Then the world draw of one BSP
// 0x10015a80, the frame draw 0x10015ac0 (called by RenderScene; EH,
// funclet 0x10015cad, handler 0x10015cc0) and the dynamic initializer
// 0x10015cd0 (.CRT$XCU 0x10037060; it constructs the globals .bss
// 0x1005be68 and 0x1005be20 and registers the atexit destructors
// 0x10015d10, 0x10015d20).
//
// Evidence: The atexit destructors end the file at 0x10015d30 (the stack
// entry of 0x10015d38 is at 0x10015d30). The pool .data1 0x10064030 ..
// 0x10064063, then the FuncInfo of 0x10015ac0 at 0x10064070.
//
// FLAGS: /Qip. Without /Qip the .data gets a record of the dynamic
// initializer (___link, 16 bytes) that retail does not have. The code is
// the same with and without /Qip.
//
// Related source: d3d.ren d3d_draw.cpp
//
// Functions (retail address, size, name):
//   0x10014f50   256  soft_DrawSolidSpans (callback)
//   0x10015050  2608  soft_DrawTexturedSpans (callback)
//   0x10015a80    64  soft_DrawWorldPoly
//   0x10015ac0   512  soft_DrawFrame (EH, funclet 0x10015cad)
//   0x10015cc0    16  EH handler of 0x10015ac0
//   0x10015cd0    64  dynamic initializer
//   0x10015d10    16  atexit destructor (g_SpanDrawer)
//   0x10015d20    16  atexit destructor (g_Rasterizer)


// Includes...

#include "common_stuff.h"
#include "rast_draw.h"



// Structures...

// One line of a polygon: the left and the right edge, with the light at
// each edge (the static span array of soft_context.cpp, 16 bytes).
struct SpanEdge
{
	float			m_Left;				// +0x00
	float			m_LeftLight;		// +0x04
	float			m_Right;			// +0x08
	float			m_RightLight;		// +0x0c
};

// The gradients of a polygon (soft_context.cpp .bss 0x10043ed0). The
// value at (x, y) is x*dX + base + y*dY. The "16" values are the steps
// for 16 pixels.
struct SpanGradients
{
	float			m_dZdX;				// +0x00
	float			m_dZdY;				// +0x04
	float			m_Z;				// +0x08
	long			m_dZ;				// +0x0c (the Z step of one pixel, fixed point)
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



// Defined in other files (to headers at integration)

// A mipmap description (12 bytes) of the texture data.
struct TextureMip
{
	int				m_Width;
	int				m_Height;
	BYTE			*m_pData;
};

struct TextureData
{
	BYTE			m_Pad00[0x10];
	WORD			*m_pPalette;		// 0x10 (256 colors for each light level)
	TextureMip		m_Mipmaps[4];		// 0x14
	DWORD			m_AlphaLevel;		// 0x44 (0-15)
};

// The texture that soft_texture.cpp selected (.data 0x10037b20).
struct SoftTexture
{
	TextureData		*m_pData;			// 0x00
	DWORD			m_iMipmap;			// 0x04
};

// The engine object (de_objects.h): only the fields used here.
struct LTObject
{
	BYTE			m_Pad00[0x6e];
	char			m_ObjectType;		// +0x6e
};

// The world (de_world.h), as this file reads it.
struct Surface
{
	BYTE			m_Pad00[0x50];
	DWORD			m_Flags;			// +0x50
};

struct WorldPoly
{
	BYTE			m_Pad00[0x10];
	Surface			*m_pSurface;		// +0x10
};

// common_draw.cpp.
struct SceneDesc
{
	long			m_DrawMode;			// +0x00
	BYTE			m_Pad04[0xe0 - 0x04];
	LTObject		**m_pObjectList;	// +0xe0
	int				m_ObjectListSize;	// +0xe4
};

#define DRAWMODE_OBJECTLIST		2

// common_draw.cpp: the view state (only the fields used here).
struct ViewParams
{
	BYTE			m_Pad00[0x1c];
	int				m_Left;				// +0x1c
	int				m_Top;				// +0x20
	int				m_Right;			// +0x24
	int				m_Bottom;			// +0x28
};

// drawobjects.cpp: the object module table.
struct ObjectHandler
{
	void		(*m_ModuleInit)();
	void		(*m_ModuleTerm)();
	DWORD		m_bModuleInitted;
	void		(*m_PreFrameFn)();
	void		(*m_ProcessObjectFn)(LTObject *pObject);
};

#define NUM_OBJECTTYPES		10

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

// tagnodes.cpp: the edges of the polygons of a frame, by scanline.
class CEdgeTable
{
public:

					CEdgeTable();									// 0x10011350
	virtual			~CEdgeTable();

	void			Reset();										// 0x10011450
	BOOL			AddPoly(WorldPoly *pPoly, ViewParams *pParams, DWORD flags);	// 0x100114a0
	BOOL			Init(int nScanlines);							// 0x10013590

	BYTE			m_Data[0x320dc - 4];
};

// soft_context.cpp: draws the spans of the edge table.
class CSpanDrawer
{
public:

					CSpanDrawer();									// 0x10013650
	virtual			~CSpanDrawer();									// 0x10013660

	int				Begin();										// 0x100141c0
	void			DrawSpans(CEdgeTable *pTable);					// 0x10013680

	BOOL			m_bInitted;			// +0x04
	WORD			*m_pScreen;			// +0x08
	DWORD			*m_pZBuffer;		// +0x0c
};

#include "common_draw.h"
extern ObjectHandler	g_ObjectHandlers[NUM_OBJECTTYPES];	// 0x100379e0 (drawobjects.cpp)
#include "soft_texture.h"
#include "soft_context.h"
extern unsigned char	*g_DitherMasks[];			// 0x10060660 (soft_dither.cpp)

// The frame buffers (common).

void	soft_UpdatePaletteLookups();					// 0x10025880 (soft_texture.cpp)
void	soft_ObjectsPreFrame();						// 0x10019a20 (drawobjects.cpp)
void	soft_InitSkyPortals();								// 0x10007490 (drawsky.cpp)
void	soft_InitWorldModelList();					// 0x100227a0 (drawworldmodel.cpp)
void	soft_DrawWorld();							// 0x10024c00 (soft_clip.cpp)
void	soft_DrawWorldModels();						// 0x10021a80 (drawworldmodel.cpp (?))
void	soft_FreeWorldModelList();			// 0x10022740 (drawworldmodel.cpp)
void	soft_DrawObjects();							// 0x100199f0 (drawobjects.cpp)
void	soft_FreeWorldBankList();							// 0x10001920 (common_draw.cpp)



// Functions of this file.

// Fills count DWORDs at pDest with val.
inline void FillDWords(DWORD *pDest, DWORD val, int count)
{
	__asm
	{
		mov		ecx, count
		mov		edi, pDest
		mov		eax, val
		repne stosd
	}
}



// Globals...

// .data 0x100379b0 .. 0x100379db: 11 values with no use in the code.
// They are between the vtable of soft_context.cpp and the module table of
// drawobjects.cpp. The object, the name and the type are not known.
DWORD			g_Unused100379b0[11] = {2, 0, 1, 1, 2, 0, 2, 0, 1, 0, 0};	// 0x100379b0

// The banks of the edge table (soft_display.cpp makes them, tagnodes.cpp
// uses them, soft_context.cpp frees them). No code of this file uses them:
// their addresses put them here. 0x1005beb4 .. 0x1005bebf: no code uses
// these bytes.
StructBank		g_EdgeBank;					// 0x1005be98 (the SEdge structures, 0x44 bytes)
StructBank		g_SurfBank;					// 0x1005be7c (the SSurf structures, 0x48 bytes)
CEdgeTable		*g_pEdgeTable;				// 0x1005be78 (made in soft_DrawFrame)
CSpanDrawer		g_SpanDrawer;				// 0x1005be68
CRasterizer		g_Rasterizer;				// 0x1005be20



// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawSolidSpans   [0x10014f50]
//
//	PURPOSE:	Draws the lines y .. yEnd-1 of a polygon with one color,
//				with the Z test.
// ----------------------------------------------------------------------- //

void soft_DrawSolidSpans(SpanEdge *pSpans, int y, int yEnd, WORD color, BYTE alpha,
	int bAlpha, SpanGradients *pGrad)
{
	SpanEdge *pSpan;
	int left, right, n;
	DWORD z, *pZ;
	WORD *pScreen;
	long dz;

	pSpan = (SpanEdge*)&((float*)pSpans)[y*4];
	for(; y < yEnd; pSpan++, y++)
	{
		left = (int)pSpan->m_Left;
		right = (int)pSpan->m_Right;
		if(right > left)
		{
			z = (DWORD)(((float)left * pGrad->m_dZdX + pGrad->m_Z + (float)y * pGrad->m_dZdY) * 4294901760.0f);
			pZ = &g_pZBuffer[y*g_ZPitch + left];
			dz = pGrad->m_dZ;
			pScreen = &g_pScreen[y*g_ScreenPitch + left];

			n = right - left;
			while(n--)
			{
				if(z < *pZ)
				{
					*pZ = z;
					*pScreen = color;
				}

				z += dz;
				pScreen++;
				pZ++;
			}
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawTexturedSpans   [0x10015050]
//
//	PURPOSE:	Draws the lines y .. yEnd-1 of a polygon with the current
//				texture, with the Z test and the light. U and V are
//				correct for the perspective every 16 pixels. If bAlpha
//				is set and the alpha (with the alpha of the texture) is
//				less than 255, a dither mask draws only some pixels.
// ----------------------------------------------------------------------- //
// NEAR: same size (2608 bytes). Retail makes the palette row pointer with
// "shl 6; lea [base+x*8]", ours with "shl 9; add" (3 places). The first
// "u = fU * q" loads the FPU operands in the other order. The dither row
// load uses cl, ours dl. The alignment fill bytes differ. Tried for the
// row pointer: "<< 8", "pPalette + ... * 256", "((light >> 14) << 6) * 4",
// an __int64 index (icl makes "shl 9" of each one).

void soft_DrawTexturedSpans(SpanEdge *pSpans, int y, int yEnd, WORD color, BYTE alpha,
	int bAlpha, SpanGradients *pGrad)
{
	float dWdX, dWdY, dWdX16, dZdX, dZdY, fZ, fW0, dUdX, dUdY, fU0, dVdX, dVdY, fV0;
	float dUdX16, dVdX16;
	long dz;
	TextureData *pData;
	TextureMip *pMip;
	WORD *pPalette, *pPal;
	BYTE *pTexels;
	DWORD *pRows;
	int wMask, hMask, bTranslucent;
	SpanEdge *pSpan;
	float fLeft, fRight, fx, fy, fW, fU, fV, q, lightStepF;
	int iy, left, right, n, nSegs, nRem, i, x;
	DWORD z, *pZ;
	WORD *pScreen;
	long u, v, du, dv, light, lightStep, lightStep4, lightStep8;

	dWdX = pGrad->m_dWdX;
	dWdY = pGrad->m_dWdY;
	dWdX16 = pGrad->m_dWdX16;
	dZdX = pGrad->m_dZdX;
	dZdY = pGrad->m_dZdY;
	fZ = pGrad->m_Z;
	fW0 = pGrad->m_W;
	dUdX = pGrad->m_dUdX;
	dUdY = pGrad->m_dUdY;
	fU0 = pGrad->m_U;
	dVdX = pGrad->m_dVdX;
	dVdY = pGrad->m_dVdY;
	fV0 = pGrad->m_V;
	dUdX16 = pGrad->m_dUdX16;
	dVdX16 = pGrad->m_dVdX16;
	dz = pGrad->m_dZ;

	if(!g_pCurTexture || !g_pCurTexture->m_pData)
		return;

	pData = g_pCurTexture->m_pData;
	pMip = &pData->m_Mipmaps[g_pCurTexture->m_iMipmap];
	pPalette = pData->m_pPalette;
	pRows = g_TexRowOffsets[(BYTE)g_TexWidthShift[pMip->m_Width]];
	wMask = pMip->m_Width - 1;
	hMask = pMip->m_Height - 1;
	pTexels = pMip->m_pData;

	bTranslucent = FALSE;
	if(bAlpha)
	{
		alpha = (BYTE)(alpha * (pData->m_AlphaLevel * (1.0f / 15.0f)));
		if(alpha < 255)
		{
			bTranslucent = TRUE;
			g_pDitherMask = g_DitherMasks[(alpha * 100) / 256];
		}
	}

	pSpan = (SpanEdge*)&((float*)pSpans)[y*4];
	for(iy=y; iy < yEnd; pSpan++, iy++)
	{
		fLeft = pSpan->m_Left;
		fRight = pSpan->m_Right;
		left = (int)fLeft;
		right = (int)fRight;
		n = right - left;
		if(n <= 0)
			continue;

		lightStepF = (pSpan->m_RightLight - pSpan->m_LeftLight) / (fRight - fLeft);
		fx = (float)left;
		fy = (float)iy;

		z = (DWORD)((fx * dZdX + fZ + fy * dZdY) * 4294901760.0f);
		light = (long)(2048.0f * pSpan->m_LeftLight);
		lightStep = (long)(lightStepF * 2048.0f);
		lightStep4 = lightStep * 4;
		lightStep8 = lightStep4 * 2;

		nSegs = n >> 4;
		nRem = n & 15;

		fW = fx * dWdX + fW0 + fy * dWdY;
		q = 65536.0f / fW;
		fU = fx * dUdX + fU0 + fy * dUdY;
		fV = fx * dVdX + fV0 + fy * dVdY;
		u = (long)(fU * q);
		v = (long)(fV * q);

		fU += dUdX16;
		fV += dVdX16;
		fW += dWdX16;
		q = 65536.0f / fW;
		du = ((long)(fU * q) - u) >> 4;
		dv = ((long)(fV * q) - v) >> 4;

		pZ = &g_pZBuffer[iy*g_ZPitch + left];
		pScreen = &g_pScreen[iy*g_ScreenPitch + left];

		if(bTranslucent)
		{
			g_DitherRow = g_pDitherMask[iy & 7];
			x = left;

			while(nSegs--)
			{
				fW += dWdX16;
				q = 65536.0f / fW;

				for(i=16; i; i--)
				{
					if(z < *pZ && ((1 << (x & 7)) & g_DitherRow))
					{
						*pZ = z;
						*pScreen = pPalette[pTexels[g_TexColOffsets[(u >> 16) & wMask] + pRows[(v >> 16) & hMask]] + ((light >> 14) << 8)];
					}

					x++;
					z += dz;
					v += dv;
					light += lightStep;
					pScreen++;
					u += du;
					pZ++;
				}

				fU += dUdX16;
				fV += dVdX16;
				du = ((long)(fU * q) - u) >> 4;
				dv = ((long)(fV * q) - v) >> 4;
			}

			while(nRem--)
			{
				if(z < *pZ && ((1 << (x & 7)) & g_DitherRow))
				{
					*pZ = z;
					*pScreen = pPalette[pTexels[g_TexColOffsets[(u >> 16) & wMask] + pRows[(v >> 16) & hMask]] + ((light >> 14) << 8)];
				}

				light += lightStep;
				x++;
				z += dz;
				u += du;
				pZ++;
				v += dv;
				pScreen++;
			}
		}
		else
		{
			while(nSegs--)
			{
				fW += dWdX16;
				q = 65536.0f / fW;

				pPal = &pPalette[(light >> 14) * 256];
				for(i=8; i; i--)
				{
					if(z < *pZ)
					{
						*pZ = z;
						*pScreen = pPal[pTexels[g_TexColOffsets[(u >> 16) & wMask] + pRows[(v >> 16) & hMask]]];
					}

					z += dz;
					u += du;
					v += dv;
					pScreen++;
					pZ++;
				}

				light += lightStep4 * 2;
				pPal = &pPalette[(light >> 14) * 256];
				for(i=8; i; i--)
				{
					if(z < *pZ)
					{
						*pZ = z;
						*pScreen = pPal[pTexels[g_TexColOffsets[(u >> 16) & wMask] + pRows[(v >> 16) & hMask]]];
					}

					z += dz;
					u += du;
					v += dv;
					pScreen++;
					pZ++;
				}

				fU += dUdX16;
				fV += dVdX16;
				du = ((long)(fU * q) - u) >> 4;
				dv = ((long)(fV * q) - v) >> 4;
				light += lightStep8;
			}

			pPal = &pPalette[(light >> 14) * 256];
			while(nRem--)
			{
				if(z < *pZ)
				{
					*pZ = z;
					*pScreen = pPal[pTexels[g_TexColOffsets[(u >> 16) & wMask] + pRows[(v >> 16) & hMask]]];
				}

				pScreen++;
				z += dz;
				pZ++;
				u += du;
				v += dv;
			}
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawWorldPoly   [0x10015a80]
//
//	PURPOSE:	Puts a world polygon in the edge table (not the polygons
//				of a surface with the flags 0x14). soft_clip.cpp calls it.
// ----------------------------------------------------------------------- //

void soft_DrawWorldPoly(WorldPoly *pPoly)
{
	if(!(pPoly->m_pSurface->m_Flags & 0x14))
		g_pEdgeTable->AddPoly(pPoly, &g_ViewParams, 1);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawFrame   [0x10015ac0]
//
//	PURPOSE:	Draws the scene: the world (or the object list), the
//				spans of the edge table, then the objects.
// ----------------------------------------------------------------------- //
// NEAR: the body is identical. Retail has no "constructed" flag for the
// new expression: its EH funclet gives the address of the pointer local
// (ebp-0x20) to operator delete. Our icl adds the flag (3 stores) and a
// test in the funclet (+48 bytes). Variants tried: a local pointer, ctor
// and dtor throw(), class operator new/delete, no virtual dtor, "new X()".

void soft_DrawFrame()
{
	int y, left, width;
	LTObject **pList, *pObj;
	int i, nObjects, type;

	if(!g_pEdgeTable)
	{
		g_pEdgeTable = new CEdgeTable;
		g_pEdgeTable->Init(g_BufHeight);
	}

	g_pEdgeTable->Reset();
	g_Rasterizer.SetBuffer(g_pScreen, g_BufWidth, g_BufHeight, g_ScreenPitch);

	soft_UpdatePaletteLookups();
	soft_ObjectsPreFrame();
	soft_InitSkyPortals();
	soft_ClearWorldBankList();
	soft_InitWorldModelList();

	if(g_pSceneDesc->m_DrawMode == DRAWMODE_OBJECTLIST)
	{
		left = g_ViewParams.m_Left;
		width = g_ViewParams.m_Right - left;
		for(y=g_ViewParams.m_Top; y < g_ViewParams.m_Bottom; y++)
		{
			FillDWords(g_pZBuffer + y*g_BufWidth + left, 0xFFFFFFFF, width);
		}

		pList = g_pSceneDesc->m_pObjectList;
		nObjects = g_pSceneDesc->m_ObjectListSize;
		for(i=0; i < nObjects; i++)
		{
			pObj = pList[i];
			if(pObj)
			{
				type = pObj->m_ObjectType;
				if(type >= 0 && type < NUM_OBJECTTYPES && g_ObjectHandlers[type].m_ProcessObjectFn)
					g_ObjectHandlers[type].m_ProcessObjectFn(pObj);
			}
		}
	}
	else
	{
		soft_DrawWorld();
	}

	g_SpanDrawer.Begin();
	g_SpanDrawer.DrawSpans(g_pEdgeTable);

	soft_DrawWorldModels();
	soft_FreeWorldModelList();
	soft_DrawObjects();
	soft_FreeWorldBankList();
}










