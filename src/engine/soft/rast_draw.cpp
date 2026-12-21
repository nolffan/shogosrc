// rast_draw.cpp -- the polygon rasterizer.
//
// soft.ren 0x1000a0b0 .. 0x1000e2a0: 17 functions, 16880 bytes.
//
// CRasterizer (rast_draw.h). DrawTriangle makes the 28.4 vertices of a
// triangle and calls the affine mapper (DrawAffineTriangle). A small
// triangle (area < 2.5) is drawn as three points. The mappers are Chris
// Hecker's TextureMapTriangle and DrawScanLine (the subdivided affine
// mapper for the perspective) with a 32-bit z buffer, a 16-bit buffer, a
// light palette for each triangle and an 8x8 dither mask for the
// translucency. The perspective mapper is not used.
//
// Evidence: Register entry 0x1000c684 is called from 0x1000a2d0. The
// .data1 pool 0x10063d40 .. has the FuncInfo of the constructor, the
// destructor and 0x1000a650 and the constants of all the functions. The
// atexit destructors 0x1000a0b0 .. 0x1000a0e0 are those of the statics of
// 0x1000c680.
//
// Related source: Blood II SOFT.REN (the same code); Chris Hecker's
// texture mappers (Game Developer, 1995-96)
//
// Functions (retail address, size, name):
//   0x1000a0b0    16  atexit destructor (static gradients, .bss 0x1003cd90)
//   0x1000a0c0    16  atexit destructor (static edge, .bss 0x1003cdd0)
//   0x1000a0d0    16  atexit destructor (static edge, .bss 0x1003ce14)
//   0x1000a0e0    16  atexit destructor (static edge, .bss 0x1003ce58)
//   0x1000a0f0   112  CRasterizer::CRasterizer (EH)
//   0x1000a160    16  EH handler of 0x1000a0f0
//   0x1000a170   128  CRasterizer::~CRasterizer (EH)
//   0x1000a1f0    16  EH handler of 0x1000a170
//   0x1000a200    48  CRasterizer::SetBuffer
//   0x1000a230    96  CRasterizer::SetTexture
//   0x1000a290    64  CRasterizer::SetAlpha
//   0x1000a2d0   896  CRasterizer::DrawTriangle
//   0x1000a650  6880  CRasterizer::DrawPerspTriangle (EH; not used)
//   0x1000c130    16  EH handler of 0x1000a650
//   0x1000c140  1344  CRasterizer::DrawPerspSpanTrans (the copy that is not inline)
//   0x1000c680  6608  CRasterizer::DrawAffineTriangle (register entry 0x1000c684)
//   0x1000e050   128  CAffineEdge::Step (the copy that is not inline)
//   0x1000e0d0   464  CRasterizer::DrawAffineSpanTrans (the copy that is not inline)


// Includes...

#include <math.h>
#include "rast_draw.h"


// Defines...

#define AFFINE_LENGTH		16		// The length of an affine span (Hecker).

// The light level (0 .. 31) of a vertex.
#define VERT_LIGHT(pVert)	((BYTE)((((pVert)->r + (pVert)->g + (pVert)->b) >> 2) + 32) >> 3)


// Defined in other files (to headers at integration)

#include "soft_context.h"
// The part of ViewParams (common_draw.cpp) that this file uses.
struct ViewParams
{
	char		m_Pad00[0x1c];
	int			m_Left;							// +0x1c
	int			m_Top;							// +0x20 (0x1003b41c)
	int			m_Right;						// +0x24
	int			m_Bottom;						// +0x28 (0x1003b424)
};

#include "common_draw.h"
#include "soft_texture.h"


// Globals...

// (.bss is in the reverse order of definition)
long			g_TexUMask;						// 0x1003cf18
long			g_TexVMask;						// 0x1003cf14


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::CRasterizer   [0x1000a0f0]
// ----------------------------------------------------------------------- //

CRasterizer::CRasterizer()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::~CRasterizer   [0x1000a170]
// ----------------------------------------------------------------------- //

CRasterizer::~CRasterizer()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::SetBuffer   [0x1000a200]
// ----------------------------------------------------------------------- //

void CRasterizer::SetBuffer(WORD *pBuffer, int width, int height, int pitch)
{
	m_pBuffer = pBuffer;
	m_Width = width;
	m_Height = height;
	m_Pitch = pitch;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::SetTexture   [0x1000a230]
// ----------------------------------------------------------------------- //

void CRasterizer::SetTexture(void *hTexture)
{
	RastTexture *pTexture = (RastTexture*)hTexture;
	RastMip *pMip;

	pMip = &pTexture->m_pData->m_Mips[pTexture->m_iMip];
	m_pTexels = pMip->m_pData;
	m_TexWidth = pMip->m_Width;
	m_TexHeight = pMip->m_Height;

	g_TexUMask = m_TexWidth - 1;
	g_TexVMask = m_TexHeight - 1;

	m_pTexRows = g_TexRowOffsets[(BYTE)g_TexWidthShift[m_TexWidth]];
	m_pTexPalette = pTexture->m_pData->m_pPalette;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::SetAlpha   [0x1000a290]
// ----------------------------------------------------------------------- //

void CRasterizer::SetAlpha(BYTE alpha)
{
	m_pDitherMask = g_DitherMasks[(alpha * 100) / 256];

	if(alpha < 0xff)
		m_bTranslucent = TRUE;
	else
		m_bTranslucent = FALSE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::DrawTriangle   [0x1000a2d0]
//
//	PURPOSE:	Draws a triangle with the affine mapper. A triangle with a
//				small area is drawn as three points.
//	NEAR: 912 against 896 bytes. The x87 order of the area sum and the
//				registers of the point loop differ. Retail loads the three
//				vertex pointers first and adds the six products from left
//				to right. Tried: the factors of each product in the other
//				order, an inline GetTriArea.
// ----------------------------------------------------------------------- //

void CRasterizer::DrawTriangle(RastVert **ppVerts, RastUV *pUVs)
{
	static SpanVert verts[3];
	RastVert *pVert;
	RastVert **ppCur;
	RastUV *pUV;
	double uScale, vScale;
	DWORD z;
	int x, y, index;

	if(ppVerts[0]->x*ppVerts[1]->y - ppVerts[0]->y*ppVerts[1]->x +
		ppVerts[2]->x*ppVerts[0]->y - ppVerts[2]->y*ppVerts[0]->x +
		ppVerts[1]->x*ppVerts[2]->y - ppVerts[1]->y*ppVerts[2]->x < 2.5f)
	{
		// Draw the points.
		uScale = m_TexWidth - 1;
		vScale = m_TexHeight - 1;

		ppCur = ppVerts;
		for(pUV=pUVs; pUV < &pUVs[3]; pUV++)
		{
			pVert = *ppCur;
			z = (DWORD)(65535.0f * pVert->z * 65535.0f);
			ppCur++;

			y = (int)floor(pVert->y);
			if(y > g_ViewParams.m_Top && y < g_ViewParams.m_Bottom)
			{
				index = y*m_Width + (int)pVert->x;
				if(z < g_pZBuffer[index])
				{
					m_pBuffer[index] = m_pTexPalette[(VERT_LIGHT(pVert) << 8) +
						m_pTexels[m_pTexRows[(int)(pUV->v * vScale)] + g_TexColOffsets[(int)(pUV->u * uScale)]]];
					g_pZBuffer[index] = z;
				}
			}
		}
	}
	else
	{
		verts[0].X = (long)(ppVerts[0]->x * 16.0f);
		verts[0].Y = (long)(floor(ppVerts[0]->y) * 16.0f);
		verts[0].U = m_TexWidth * pUVs[0].u;
		verts[0].V = pUVs[0].v * m_TexHeight;
		verts[0].OneOverZ = ppVerts[0]->rhw;
		verts[0].Z = 65535.0f * ppVerts[0]->z;
		verts[0].Light = VERT_LIGHT(ppVerts[0]);

		verts[1].X = (long)(ppVerts[1]->x * 16.0f);
		verts[1].Y = (long)(floor(ppVerts[1]->y) * 16.0f);
		verts[1].U = m_TexWidth * pUVs[1].u;
		verts[1].V = m_TexHeight * pUVs[1].v;
		verts[1].OneOverZ = ppVerts[1]->rhw;
		verts[1].Z = 65535.0f * ppVerts[1]->z;
		verts[1].Light = VERT_LIGHT(ppVerts[1]);

		verts[2].X = (long)(ppVerts[2]->x * 16.0f);
		verts[2].Y = (long)(floor(ppVerts[2]->y) * 16.0f);
		verts[2].U = m_TexWidth * pUVs[2].u;
		verts[2].V = m_TexHeight * pUVs[2].v;
		verts[2].OneOverZ = ppVerts[2]->rhw;
		verts[2].Z = 65535.0f * ppVerts[2]->z;
		verts[2].Light = VERT_LIGHT(ppVerts[2]);

		DrawAffineTriangle(verts);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::DrawPerspSpan   (inline)
//
//	PURPOSE:	Draws one line of a perspective triangle (Hecker's
//				DrawScanLine with spans of AFFINE_LENGTH pixels).
// ----------------------------------------------------------------------- //

inline void CRasterizer::DrawPerspSpan(CPerspGradients &gradients,
	CPerspEdge *pLeft, CPerspEdge *pRight)
{
	int xStart, width, subdivisions, widthModLength, counter;
	WORD *pDest;
	DWORD *pZ;
	long u, v, deltaU, deltaV, z, dZdX;
	float zLeft, uLeft, vLeft, zRight, uRight, vRight;
	float oneOverZRight, uOverZRight, vOverZRight;
	float dOneOverZdXAff, dUOverZdXAff, dVOverZdXAff;

	xStart = pLeft->X;
	width = pRight->X - xStart;
	if(width <= 0)
		return;

	zLeft = 1.0f / pLeft->OneOverZ;
	dOneOverZdXAff = gradients.dOneOverZdX * AFFINE_LENGTH;
	dUOverZdXAff = AFFINE_LENGTH * gradients.dUOverZdX;
	uLeft = zLeft * pLeft->UOverZ;
	vLeft = zLeft * pLeft->VOverZ;
	oneOverZRight = dOneOverZdXAff + pLeft->OneOverZ;
	dVOverZdXAff = AFFINE_LENGTH * gradients.dVOverZdX;
	vOverZRight = dVOverZdXAff + pLeft->VOverZ;
	uOverZRight = dUOverZdXAff + pLeft->UOverZ;

	pZ = g_pZBuffer + pLeft->Y * m_Width + xStart;
	pDest = m_pBuffer + pLeft->Y * m_Pitch + xStart;
	dZdX = gradients.dZdX;
	z = pLeft->Z;

	subdivisions = width / AFFINE_LENGTH;
	widthModLength = width % AFFINE_LENGTH;
	if(!widthModLength)
	{
		subdivisions--;
		widthModLength = AFFINE_LENGTH;
	}

	while(subdivisions-- > 0)
	{
		zRight = 1.0f / oneOverZRight;
		uRight = zRight * uOverZRight;
		u = (long)(uLeft * 65536.0f) + gradients.URound;
		vRight = zRight * vOverZRight;
		deltaU = (long)((uRight - uLeft) * 65536.0f) / AFFINE_LENGTH;
		v = (long)(vLeft * 65536.0f) + gradients.VRound;
		deltaV = (long)((vRight - vLeft) * 65536.0f) / AFFINE_LENGTH;

		for(counter=0; counter < AFFINE_LENGTH; counter++)
		{
			if((DWORD)z < *pZ)
			{
				*pDest = m_pLightPal[m_pTexels[m_pTexRows[(v >> 16) & g_TexVMask] + g_TexColOffsets[(u >> 16) & g_TexUMask]]];
				*pZ = z;
			}

			pZ++;
			pDest++;
			u += deltaU;
			v += deltaV;
			z += dZdX;
		}

		uLeft = uRight;
		vLeft = vRight;

		oneOverZRight += dOneOverZdXAff;
		uOverZRight += dUOverZdXAff;
		vOverZRight += dVOverZdXAff;
	}

	if(widthModLength)
	{
		zRight = 1.0f / (pRight->OneOverZ - gradients.dOneOverZdX);
		uRight = zRight * (pRight->UOverZ - gradients.dUOverZdX);
		vRight = zRight * (pRight->VOverZ - gradients.dVOverZdX);

		u = (long)(uLeft * 65536.0f) + gradients.URound;
		v = (long)(vLeft * 65536.0f) + gradients.VRound;

		if(--widthModLength)
		{
			// Guard against a division by 0 for 1 pixel lines.
			deltaU = (long)((uRight - uLeft) * 65536.0f) / widthModLength;
			deltaV = (long)((vRight - vLeft) * 65536.0f) / widthModLength;
		}

		for(counter=0; counter <= widthModLength; counter++)
		{
			// RETAIL BUG: here the z buffer gets z >> 16. The other
			// spans write the full 16.16 value of z.
			if((DWORD)((z >> 16) & 0xffff) < *pZ)
			{
				*pDest = m_pLightPal[m_pTexels[m_pTexRows[(v >> 16) & g_TexVMask] + g_TexColOffsets[(u >> 16) & g_TexUMask]]];
				*pZ = (z >> 16) & 0xffff;
			}

			pZ++;
			pDest++;
			u += deltaU;
			v += deltaV;
			z += dZdX;
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::DrawPerspTriangle   [0x1000a650]
//
//	PURPOSE:	Draws a triangle with the perspective mapper (Hecker's
//				TextureMapTriangle). Nothing calls it.
//	NEAR: 7072 against 6880 bytes. DrawPerspSpanTrans is declared
//				inline (more than 230 statements+expressions: icl puts
//				it in line only if it is declared inline), and the file
//				has -mIPOPT_inline_max_total_stats=1900 (soft.dsp). icl
//				examines the call sites in the reverse order of the
//				source and leaves out the first call that does not fit
//				the budget: with "if(m_bTranslucent) ... else ..." (not
//				"if(!m_bTranslucent)") that is the first DrawPerspSpanTrans
//				call, as in retail (0x1000a901 calls 0x1000c140; both
//				DrawPerspSpan calls are inline). The x87 code of the
//				inline spans and the registers differ.
// ----------------------------------------------------------------------- //

void CRasterizer::DrawPerspTriangle(SpanVert *pVerts)
{
	int top, middle, bottom, middleForCompare, bottomForCompare;
	long y0, y1, y2;
	int height, middleIsLeft;
	CPerspEdge *pLeft, *pRight;

	y0 = pVerts[0].Y;
	y1 = pVerts[1].Y;
	y2 = pVerts[2].Y;

	// Sort the vertices in y.
	if(y0 < y1)
	{
		if(y2 < y0)
		{
			top = 2; middle = 0; bottom = 1;
			middleForCompare = 0; bottomForCompare = 1;
		}
		else
		{
			top = 0;
			if(y1 < y2)
			{
				middle = 1; bottom = 2;
				middleForCompare = 1; bottomForCompare = 2;
			}
			else
			{
				middle = 2; bottom = 1;
				middleForCompare = 2; bottomForCompare = 1;
			}
		}
	}
	else
	{
		if(y2 < y1)
		{
			top = 2; middle = 1; bottom = 0;
			middleForCompare = 1; bottomForCompare = 0;
		}
		else
		{
			top = 1;
			if(y0 < y2)
			{
				middle = 0; bottom = 2;
				middleForCompare = 3; bottomForCompare = 2;
			}
			else
			{
				middle = 2; bottom = 0;
				middleForCompare = 2; bottomForCompare = 3;
			}
		}
	}

	CPerspGradients gradients;
	gradients.Setup(pVerts);

	CPerspEdge topToBottom;
	topToBottom.Setup(gradients, pVerts, top, bottom);
	CPerspEdge topToMiddle;
	topToMiddle.Setup(gradients, pVerts, top, middle);
	CPerspEdge middleToBottom;
	middleToBottom.Setup(gradients, pVerts, middle, bottom);

	// The triangle is clockwise: if bottom > middle, middle is right.
	if(bottomForCompare > middleForCompare)
	{
		middleIsLeft = 0;
		pLeft = &topToBottom;
		pRight = &topToMiddle;
	}
	else
	{
		middleIsLeft = 1;
		pLeft = &topToMiddle;
		pRight = &topToBottom;
	}

	m_pLightPal = &m_pTexPalette[pVerts[top].Light << 8];

	height = topToMiddle.Height;
	if(m_bTranslucent)
	{
		while(height--)
		{
			DrawPerspSpanTrans(gradients, pLeft, pRight);
			topToMiddle.Step();
			topToBottom.Step();
		}
	}
	else
	{
		while(height--)
		{
			DrawPerspSpan(gradients, pLeft, pRight);
			topToMiddle.Step();
			topToBottom.Step();
		}
	}

	height = middleToBottom.Height;
	if(middleIsLeft)
	{
		pLeft = &middleToBottom;
		pRight = &topToBottom;
	}
	else
	{
		pLeft = &topToBottom;
		pRight = &middleToBottom;
	}

	if(m_bTranslucent)
	{
		while(height--)
		{
			DrawPerspSpanTrans(gradients, pLeft, pRight);
			middleToBottom.Step();
			topToBottom.Step();
		}
	}
	else
	{
		while(height--)
		{
			DrawPerspSpan(gradients, pLeft, pRight);
			middleToBottom.Step();
			topToBottom.Step();
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::DrawPerspSpanTrans   [0x1000c140]
//
//	PURPOSE:	DrawPerspSpan with the dither mask of the translucency.
//				Declared inline: DrawPerspTriangle puts one of its two
//				calls in line, and this is the copy of the other call
//				(icl gives the copy of an inline function no register
//				entry, as retail).
//	NEAR: 1328 against 1344 bytes. The register schedule of the setup and
//				of the pixel loop differs. The span values are float (retail
//				multiplies by DWORD constants); the order of the statements
//				of the subdivision loop is the best of 36 orders.
// ----------------------------------------------------------------------- //

inline void CRasterizer::DrawPerspSpanTrans(CPerspGradients &gradients,
	CPerspEdge *pLeft, CPerspEdge *pRight)
{
	int xStart, width, subdivisions, widthModLength, counter;
	WORD *pDest;
	DWORD *pZ;
	long u, v, deltaU, deltaV, z, dZdX;
	float zLeft, uLeft, vLeft, zRight, uRight, vRight;
	float oneOverZRight, uOverZRight, vOverZRight;
	float dOneOverZdXAff, dUOverZdXAff, dVOverZdXAff;

	xStart = pLeft->X;
	width = pRight->X - xStart;
	if(width <= 0)
		return;

	zLeft = 1.0f / pLeft->OneOverZ;
	uLeft = zLeft * pLeft->UOverZ;
	vLeft = zLeft * pLeft->VOverZ;

	pZ = g_pZBuffer + pLeft->Y * m_Width + xStart;
	pDest = m_pBuffer + pLeft->Y * m_Pitch + xStart;

	dOneOverZdXAff = gradients.dOneOverZdX * AFFINE_LENGTH;
	dUOverZdXAff = gradients.dUOverZdX * AFFINE_LENGTH;
	dVOverZdXAff = gradients.dVOverZdX * AFFINE_LENGTH;
	oneOverZRight = pLeft->OneOverZ + dOneOverZdXAff;
	uOverZRight = pLeft->UOverZ + dUOverZdXAff;
	vOverZRight = pLeft->VOverZ + dVOverZdXAff;

	z = pLeft->Z;
	dZdX = gradients.dZdX;
	m_DitherRow = m_pDitherMask[pLeft->Y & 7];

	subdivisions = width / AFFINE_LENGTH;
	widthModLength = width % AFFINE_LENGTH;
	if(!widthModLength)
	{
		subdivisions--;
		widthModLength = AFFINE_LENGTH;
	}

	while(subdivisions-- > 0)
	{
		zRight = 1.0f / oneOverZRight;
		uRight = zRight * uOverZRight;
		u = (long)(uLeft * 65536.0f) + gradients.URound;
		vRight = zRight * vOverZRight;
		deltaU = (long)((uRight - uLeft) * 65536.0f) / AFFINE_LENGTH;
		v = (long)(vLeft * 65536.0f) + gradients.VRound;
		deltaV = (long)((vRight - vLeft) * 65536.0f) / AFFINE_LENGTH;

		for(counter=0; counter < AFFINE_LENGTH; counter++)
		{
			if((m_DitherRow & (1 << (xStart & 7))) && (DWORD)z < *pZ)
			{
				*pDest = m_pLightPal[m_pTexels[m_pTexRows[(v >> 16) & g_TexVMask] + g_TexColOffsets[(u >> 16) & g_TexUMask]]];
				*pZ = z;
			}

			pZ++;
			pDest++;
			xStart++;
			u += deltaU;
			v += deltaV;
			z += dZdX;
		}

		uLeft = uRight;
		vLeft = vRight;

		oneOverZRight += dOneOverZdXAff;
		uOverZRight += dUOverZdXAff;
		vOverZRight += dVOverZdXAff;
	}

	if(widthModLength)
	{
		zRight = 1.0f / (pRight->OneOverZ - gradients.dOneOverZdX);
		uRight = zRight * (pRight->UOverZ - gradients.dUOverZdX);
		vRight = zRight * (pRight->VOverZ - gradients.dVOverZdX);

		u = (long)(uLeft * 65536.0f) + gradients.URound;
		v = (long)(vLeft * 65536.0f) + gradients.VRound;

		if(--widthModLength)
		{
			// Guard against a division by 0 for 1 pixel lines.
			deltaU = (long)((uRight - uLeft) * 65536.0f) / widthModLength;
			deltaV = (long)((vRight - vLeft) * 65536.0f) / widthModLength;
		}

		for(counter=0; counter <= widthModLength; counter++)
		{
			// RETAIL BUG: here the z buffer gets z >> 16 (see
			// DrawPerspSpan).
			if((DWORD)((z >> 16) & 0xffff) < *pZ && (m_DitherRow & (1 << (xStart & 7))))
			{
				*pDest = m_pLightPal[m_pTexels[m_pTexRows[(v >> 16) & g_TexVMask] + g_TexColOffsets[(u >> 16) & g_TexUMask]]];
				*pZ = (z >> 16) & 0xffff;
			}

			pDest++;
			u += deltaU;
			v += deltaV;
			z += dZdX;
			xStart++;
			pZ++;
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::DrawAffineSpan   (inline)
//
//	PURPOSE:	Draws one line of an affine triangle. The texture
//				coordinates of the last pixel are masked.
// ----------------------------------------------------------------------- //

inline void CRasterizer::DrawAffineSpan(CAffineGradients &gradients,
	CAffineEdge *pLeft, CAffineEdge *pRight)
{
	int width;
	DWORD *pZ, *pZLast;
	WORD *pDest;
	long u, v, z;
	long dUdX, dVdX, dZdX;

	width = pRight->X - pLeft->X;
	if(width > 0)
	{
		dUdX = gradients.dUdX;
		dVdX = gradients.dVdX;
		dZdX = gradients.dZdX;
		pZ = &m_pZRow[pLeft->X];
		pZLast = pZ + width - 1;
		pDest = &m_pDestRow[pLeft->X];
		u = pLeft->U;
		v = pLeft->V;
		z = pLeft->Z;

		while(pZ < pZLast)
		{
			if((DWORD)z < *pZ)
			{
				*pDest = m_pLightPal[m_pTexels[m_pTexRows[v >> 16] + g_TexColOffsets[u >> 16]]];
				*pZ = z;
			}

			pZ++;
			pDest++;
			u += dUdX;
			v += dVdX;
			z += dZdX;
		}

		if((DWORD)z < *pZ)
		{
			*pDest = m_pLightPal[m_pTexels[m_pTexRows[(v >> 16) & g_TexVMask] + g_TexColOffsets[(u >> 16) & g_TexUMask]]];
			*pZ = z;
		}
	}

	m_pZRow += m_Width;
	m_pDestRow += m_Pitch;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::DrawAffineSpanTrans   [0x1000e0d0]
//
//	PURPOSE:	DrawAffineSpan with the dither mask of the translucency.
// ----------------------------------------------------------------------- //

inline void CRasterizer::DrawAffineSpanTrans(CAffineGradients &gradients,
	CAffineEdge *pLeft, CAffineEdge *pRight)
{
	int x, width;
	DWORD *pZ;
	WORD *pDest;
	long u, v, z;

	width = pRight->X - pLeft->X;
	if(width > 0)
	{
		m_DitherRow = m_pDitherMask[pLeft->Y & 7];

		x = pLeft->X;
		pZ = &m_pZRow[x];
		pDest = &m_pDestRow[x];
		u = pLeft->U;
		v = pLeft->V;
		z = pLeft->Z;

		while(--width)
		{
			if((m_DitherRow & (1 << (x & 7))) && (DWORD)z < *pZ)
			{
				*pZ = z;
				*pDest = m_pLightPal[m_pTexels[m_pTexRows[v >> 16] + g_TexColOffsets[u >> 16]]];
			}

			pDest++;
			u += gradients.dUdX;
			v += gradients.dVdX;
			x++;
			z += gradients.dZdX;
			pZ++;
		}

		if((m_DitherRow & (1 << (x & 7))) && (DWORD)z < *pZ)
		{
			*pZ = z;
			*pDest = m_pLightPal[m_pTexels[m_pTexRows[(v >> 16) & g_TexVMask] + g_TexColOffsets[(u >> 16) & g_TexUMask]]];
		}
	}

	m_pZRow += m_Width;
	m_pDestRow += m_Pitch;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CRasterizer::DrawAffineTriangle   [0x1000c680]
//
//	PURPOSE:	Draws a triangle with the affine mapper. The edge on the
//				right side gets only its x values (SetupXY, StepXY).
//	NEAR: 6748 against 6608 bytes. Retail does not put one call of
//				DrawAffineSpanTrans and one call of CAffineEdge::Step
//				inline. Thus retail has the copies 0x1000e050 and 0x1000e0d0;
//				ours puts all calls inline and has no copies. The registers of
//				the spans also differ.
//				mcpcom -mIPOPT_trace=8: icl examines the call sites in the
//				reverse order of the source. The first pass leaves the last
//				Step and DrawAffineSpanTrans calls for the budget of the
//				caller, and the second pass then puts them in line. Retail
//				leaves out the DrawAffineSpanTrans call of the second loop
//				on the left side and the Step call of the first loop on the
//				right side (translucent). With
//				-mIPOPT_inline_max_total_stats=1700 .. 1850 icl leaves out
//				one or two calls, but not these two. Tried: dead statements
//				and real statements in the caller (no change: the budget
//				counts the inline bodies), DrawAffineSpanTrans not declared
//				inline, CAffineEdge::Step out of the class, local copies of
//				the gradients in DrawAffineSpanTrans (as in retail 0x1000e0d0).
// ----------------------------------------------------------------------- //

void CRasterizer::DrawAffineTriangle(SpanVert *pVerts)
{
	static long y0, y1, y2;
	static int top, middle, bottom, middleForCompare, bottomForCompare;

	y0 = pVerts[0].Y;
	y1 = pVerts[1].Y;
	y2 = pVerts[2].Y;

	// Sort the vertices in y.
	if(y0 < y1)
	{
		if(y2 < y0)
		{
			top = 2; middle = 0; bottom = 1;
			middleForCompare = 0; bottomForCompare = 1;
		}
		else
		{
			top = 0;
			if(y1 < y2)
			{
				middle = 1; bottom = 2;
				middleForCompare = 1; bottomForCompare = 2;
			}
			else
			{
				middle = 2; bottom = 1;
				middleForCompare = 2; bottomForCompare = 1;
			}
		}
	}
	else
	{
		if(y2 < y1)
		{
			top = 2; middle = 1; bottom = 0;
			middleForCompare = 1; bottomForCompare = 0;
		}
		else
		{
			top = 1;
			if(y0 < y2)
			{
				middle = 0; bottom = 2;
				middleForCompare = 3; bottomForCompare = 2;
			}
			else
			{
				middle = 2; bottom = 0;
				middleForCompare = 2; bottomForCompare = 3;
			}
		}
	}

	static CAffineGradients gradients;
	gradients.Setup(pVerts);

	static CAffineEdge topToBottom;
	static CAffineEdge topToMiddle;
	static CAffineEdge middleToBottom;

	m_pLightPal = &m_pTexPalette[pVerts[top].Light << 8];

	if(m_bTranslucent)
	{
		if(bottomForCompare > middleForCompare)
		{
			// The middle vertex is on the right side.
			topToBottom.Setup(gradients, pVerts, top, bottom);
			topToMiddle.SetupXY(gradients, pVerts, top, middle);

			m_pDestRow = &m_pBuffer[topToBottom.Y * m_Pitch];
			m_pZRow = &g_pZBuffer[topToBottom.Y * m_Width];

			while(topToMiddle.Height)
			{
				DrawAffineSpanTrans(gradients, &topToBottom, &topToMiddle);
				topToBottom.Step();
				topToMiddle.StepXY();
			}

			middleToBottom.SetupXY(gradients, pVerts, middle, bottom);
			while(middleToBottom.Height)
			{
				DrawAffineSpanTrans(gradients, &topToBottom, &middleToBottom);
				topToBottom.Step();
				middleToBottom.StepXY();
			}
		}
		else
		{
			// The middle vertex is on the left side.
			topToMiddle.Setup(gradients, pVerts, top, middle);
			topToBottom.SetupXY(gradients, pVerts, top, bottom);

			m_pDestRow = &m_pBuffer[topToMiddle.Y * m_Pitch];
			m_pZRow = &g_pZBuffer[topToMiddle.Y * m_Width];

			while(topToMiddle.Height)
			{
				DrawAffineSpanTrans(gradients, &topToMiddle, &topToBottom);
				topToMiddle.Step();
				topToBottom.StepXY();
			}

			middleToBottom.Setup(gradients, pVerts, middle, bottom);
			while(middleToBottom.Height)
			{
				DrawAffineSpanTrans(gradients, &middleToBottom, &topToBottom);
				middleToBottom.Step();
				topToBottom.StepXY();
			}
		}
	}
	else
	{
		if(bottomForCompare > middleForCompare)
		{
			// The middle vertex is on the right side.
			topToBottom.Setup(gradients, pVerts, top, bottom);
			topToMiddle.SetupXY(gradients, pVerts, top, middle);

			m_pDestRow = &m_pBuffer[topToBottom.Y * m_Pitch];
			m_pZRow = &g_pZBuffer[topToBottom.Y * m_Width];

			while(topToMiddle.Height)
			{
				DrawAffineSpan(gradients, &topToBottom, &topToMiddle);
				topToBottom.Step();
				topToMiddle.StepXY();
			}

			middleToBottom.SetupXY(gradients, pVerts, middle, bottom);
			while(middleToBottom.Height)
			{
				DrawAffineSpan(gradients, &topToBottom, &middleToBottom);
				topToBottom.Step();
				middleToBottom.StepXY();
			}
		}
		else
		{
			// The middle vertex is on the left side.
			topToMiddle.Setup(gradients, pVerts, top, middle);
			topToBottom.SetupXY(gradients, pVerts, top, bottom);

			m_pDestRow = &m_pBuffer[topToMiddle.Y * m_Pitch];
			m_pZRow = &g_pZBuffer[topToMiddle.Y * m_Width];

			while(topToMiddle.Height)
			{
				DrawAffineSpan(gradients, &topToMiddle, &topToBottom);
				topToMiddle.Step();
				topToBottom.StepXY();
			}

			middleToBottom.Setup(gradients, pVerts, middle, bottom);
			while(middleToBottom.Height)
			{
				DrawAffineSpan(gradients, &middleToBottom, &topToBottom);
				middleToBottom.Step();
				topToBottom.StepXY();
			}
		}
	}
}
