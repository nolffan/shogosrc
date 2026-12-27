// lightmap.cpp -- the dynamic lights on the lightmaps.
//
// d3d.ren 0x1002a3d0 .. 0x1002ac50: 3 functions, 2176 bytes.
//
// The dynamic lights of a polygon added to its 16-bit (565) lightmap
// (0x1002a3d0), the clamp table init 0x1002ab70 and the light scale
// table 0x1002abb0 (from the console variable LightSaturate).
//
// Evidence: The .bss 0x100477f0 .. 0x10047ef0 is used only here. The pool
// 0x1004c070 .. 0x1004c08f.
//
// Related source: PH lmdynamic.cpp (names only)
//
// Functions (retail address, size, name):
//   0x1002a3d0  1952  lm_AddDynamicLights
//   0x1002ab70    64  lm_InitClampTable
//   0x1002abb0   160  lm_SetLightSaturate


// Includes...

#include <math.h>
#include <string.h>
#include "common_stuff.h"


// Defined in other files (to headers at integration)

// A dynamic light object (the engine's DynamicLight object).
struct LMLight
{
	unsigned char	m_Unknown0[0x28];
	DWORD			m_Flags;			// 0x28 (0x10: show the light area (?))
	unsigned char	m_Unknown2C[4];
	unsigned char	m_ColorR;			// 0x30
	unsigned char	m_ColorG;			// 0x31
	unsigned char	m_ColorB;			// 0x32
	unsigned char	m_Unknown33[5];
	DVector		m_Pos;				// 0x38
	unsigned char	m_Unknown44[0x128-0x44];
	float			m_LightRadius;		// 0x128
};

// One link of the list of the lights that touch a polygon.
struct LMLightLink
{
	LMLightLink		*m_pNext;			// 0x00
	LMLight			*m_pLight;			// 0x04
};

struct LMSurface
{
	unsigned char	m_Unknown0[0x24];
	DVector		P;					// 0x24 (the lightmap X axis)
	DVector		Q;					// 0x30 (the lightmap Y axis)
};

struct LMPoly
{
	unsigned char	m_Unknown0[0x10];
	LMSurface		*m_pSurface;		// 0x10
	unsigned char	m_Unknown14[4];
	LMLightLink		*m_pLights;			// 0x18
	unsigned char	m_Unknown1C[4];
	DVector		m_LMOrigin;			// 0x20 (the world position of lightmap pixel 0,0)
};


// Defines...

// The world size of one lightmap pixel.
#define LM_PIXELSIZE	20.0f


// Globals...

// 0..255 at [256..511], 0 below, 255 above.
WORD	g_ClampTable[256*3];					// 0x100478f0
// The light scale (16.16) by the distance (63: at the light).
long	g_LMLightScale[64];						// 0x100477f0


// Functions...

// ----------------------------------------------------------------------- //
//	The high 32 bits of a * b.
// ----------------------------------------------------------------------- //

__inline long lm_FixedMul(long a, long b)
{
	long result;

	__asm
	{
		mov eax, a
		imul b
		mov result, edx
	}

	return result;
}


// ----------------------------------------------------------------------- //
//	The squared distance of pPos and of the next two steps on pStep: it
//	returns the first and gives the first and the second difference.
//	Retail writes d[] and delta[] to the frame, thus they are arrays.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
__inline void lm_InitDeltas(DVector *pPos, DVector *pStep, float *pDelta, float *pDeltaDelta)
{
	DVector v1, v2;
	float d[3], delta[2];

	VEC_ADD(v1, *pPos, *pStep);
	VEC_ADD(v2, v1, *pStep);
	d[1] = VEC_MAGSQR(v1);
	d[0] = VEC_MAGSQR(*pPos);
	d[2] = VEC_MAGSQR(v2);
	delta[0] = d[1] - d[0];
	delta[1] = d[2] - d[1];
	*pDelta = delta[0];
	*pDeltaDelta = delta[1] - delta[0];
}
#else
__inline float lm_InitDeltas(DVector *pPos, DVector *pStep, float *pDelta, float *pDeltaDelta)
{
	DVector v1, v2;
	float d[3], delta[2];

	VEC_ADD(v1, *pPos, *pStep);
	VEC_ADD(v2, v1, *pStep);
	d[2] = VEC_MAGSQR(v2);
	d[1] = VEC_MAGSQR(v1);
	delta[1] = d[2] - d[1];
	d[0] = VEC_MAGSQR(*pPos);
	delta[0] = d[1] - d[0];
	*pDelta = delta[0];
	*pDeltaDelta = delta[1] - delta[0];
	return d[0];
}
#endif // BLOOD2


// ----------------------------------------------------------------------- //
//	ROUTINE:	lm_AddDynamicLights   [0x1002a3d0]
//
//	PURPOSE:	Copies the lightmap of a polygon from pSrc to pDest and
//				adds its dynamic lights. Returns TRUE if a light changed
//				a pixel.
// ----------------------------------------------------------------------- //

// Blood II (the forms under BLOOD2): the same size and the same code.
// Retail calculates rowDist after the two calls of lm_InitDeltas. Some
// stack slots and the order of 16 instructions of the setup differ. The
// slots change with the order of the arguments of lm_InitDeltas (all
// orders tried). The note below is for Shogo.
// NEAR: The frame (0x140) and the two pixel loops are the same as retail.
// The x87 code of the setup is different: retail keeps the constants
// 20.0 (the lightmap axes) and 1.0 (the inverse of the radius) in FPU
// registers, and our build uses them as memory operands. Retail also
// schedules the two expansions of lm_InitDeltas in a different order
// (the arrays d[3] and delta[2] give the same frame slots). 1936 of
// 1952 bytes. The flags /O1, /Ot, /Ox, /Op, /G5, /G6, /Qprec,
// /Qprec_div, /Qpc32, /Qpc80, /Qmem, /Qxi and /Qrcd do not make it
// better than /O2.

BOOL lm_AddDynamicLights(LMPoly *pPoly, WORD *pSrc, long srcPitch,
	DWORD width, DWORD height, WORD *pDest, long destPitch)
{
	BOOL bChanged;
	LMLightLink *pLink;
	LMLight *pLight;
	DVector vRight, vUp, vDelta;
	float mag;
	float radiusSqr, invRadiusSqr;
	float rowDist, rowDelta, rowDeltaDelta;
	float curDist, xDelta, xDelta0, xDeltaDelta;
	DWORD r, g, b;
	long subColor[3], addColor[3];
	DWORD color;
	char bShow;
	DWORD x, y;
	WORD *pSrcLine, *pDestLine, *pSrcPixel, *pDestPixel;
	long scale, index;
	long outColor[3];

	bChanged = FALSE;

	if (!pPoly->m_pLights)
	{
		memcpy(pDest, pSrc, width*height*2);
#ifdef BLOOD2
		goto End;
#else
		return(bChanged);
#endif
	}

	mag = LM_PIXELSIZE / pPoly->m_pSurface->P.Mag() / pPoly->m_pSurface->P.Mag();
	vRight.x = pPoly->m_pSurface->P.x * mag;
	vRight.y = pPoly->m_pSurface->P.y * mag;
	vRight.z = pPoly->m_pSurface->P.z * mag;

	mag = LM_PIXELSIZE / pPoly->m_pSurface->Q.Mag() / pPoly->m_pSurface->Q.Mag();
	vUp.x = pPoly->m_pSurface->Q.x * mag;
	vUp.y = pPoly->m_pSurface->Q.y * mag;
	vUp.z = pPoly->m_pSurface->Q.z * mag;

	for (pLink=pPoly->m_pLights; pLink; pLink=pLink->m_pNext)
	{
		pLight = pLink->m_pLight;

		r = pLight->m_ColorR;
		g = pLight->m_ColorG;
		b = pLight->m_ColorB;

		invRadiusSqr = 1.0f / (pLight->m_LightRadius * pLight->m_LightRadius);
		radiusSqr = pLight->m_LightRadius * pLight->m_LightRadius;

		vDelta = pPoly->m_LMOrigin;
		vDelta.x -= pLight->m_Pos.x;
		vDelta.y -= pLight->m_Pos.y;
		vDelta.z -= pLight->m_Pos.z;

		color = ((((WORD)(BYTE)r) << 8) & 0xF800) | ((((WORD)(BYTE)g) << 3) & 0x7E0) | (((WORD)(BYTE)b) >> 3);

		subColor[0] = 0xFF0000 - (r << 16);
		addColor[0] = (r << 16) - subColor[0];
		subColor[1] = 0xFF0000 - (g << 16);
		addColor[1] = (g << 16) - subColor[1];
		subColor[2] = 0xFF0000 - (b << 16);
		addColor[2] = (b << 16) - subColor[2];

		bShow = g_CV_FastLight || (pLight->m_Flags & 0x10);

		// The squared distance and its first and second differences
		// on the Y axis and on the X axis of the lightmap.
#ifdef BLOOD2
		lm_InitDeltas(&vDelta, &vUp, &rowDelta, &rowDeltaDelta);
#else
		rowDist = lm_InitDeltas(&vDelta, &vUp, &rowDelta, &rowDeltaDelta);
#endif
		lm_InitDeltas(&vDelta, &vRight, &xDelta, &xDeltaDelta);
#ifdef BLOOD2
		rowDist = VEC_MAGSQR(vDelta);
#endif
		xDelta0 = xDelta;

		pSrcLine = pSrc;
		pDestLine = pDest;

		if (bShow)
		{
			y = height;
			while (y--)
			{
				curDist = rowDist;
				xDelta = xDelta0;
				pSrcPixel = pSrcLine;
				pDestPixel = pDestLine;

				x = width;
				while (x--)
				{
					if (curDist < radiusSqr)
					{
						*pDestPixel = (WORD)color;
						bChanged = TRUE;
					}
					else
					{
						*pDestPixel = *pSrcPixel;
					}

					curDist += xDelta;
					xDelta += xDeltaDelta;
					pDestPixel++;
					pSrcPixel++;
				}

				rowDist += rowDelta;
				rowDelta += rowDeltaDelta;
				pSrcLine += srcPitch >> 1;
				pDestLine += destPitch >> 1;
			}
		}
		else
		{
			y = height;
			while (y--)
			{
				curDist = rowDist;
				xDelta = xDelta0;
				pSrcPixel = pSrcLine;
				pDestPixel = pDestLine;

				x = width;
				while (x--)
				{
					if (curDist < radiusSqr)
					{
						index = (long)((1.0f - curDist*invRadiusSqr) * 63.0f);
						scale = g_LMLightScale[index];

						outColor[0] = (*pSrcPixel & 0xF800) >> 8;
						outColor[0] += lm_FixedMul(scale, addColor[0]);
						outColor[1] = (*pSrcPixel & 0x7E0) >> 3;
						outColor[1] += lm_FixedMul(scale, addColor[1]);
						outColor[2] = (*pSrcPixel & 0x1F) << 3;
						outColor[2] += lm_FixedMul(scale, addColor[2]);

						// RETAIL BUG: the clamp table gives 0..255 at
						// [256..511], thus [value + 255] is (value - 1).
#ifdef LITHTECH_MODERN
						*pDestPixel = ((g_ClampTable[outColor[0] + 256] << 8) & 0xF800) |
							((g_ClampTable[outColor[1] + 256] << 3) & 0x7E0) |
							(g_ClampTable[outColor[2] + 256] >> 3);
#else
						*pDestPixel = ((g_ClampTable[outColor[0] + 255] << 8) & 0xF800) |
							((g_ClampTable[outColor[1] + 255] << 3) & 0x7E0) |
							(g_ClampTable[outColor[2] + 255] >> 3);
#endif
						bChanged = TRUE;
					}
					else
					{
						*pDestPixel = *pSrcPixel;
					}

					curDist += xDelta;
					xDelta += xDeltaDelta;
					pDestPixel++;
					pSrcPixel++;
				}

				rowDist += rowDelta;
				rowDelta += rowDeltaDelta;
				pSrcLine += srcPitch >> 1;
				pDestLine += destPitch >> 1;
			}
		}

		// The next light adds to the result of this one.
		pSrc = pDest;
		srcPitch = destPitch;
	}

#ifdef BLOOD2
End:
#endif
	return(bChanged);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	lm_InitClampTable   [0x1002ab70]
// ----------------------------------------------------------------------- //

void lm_InitClampTable()
{
	WORD i;

	for (i=0; i < 256; i++)
	{
		g_ClampTable[i] = 0;
		g_ClampTable[i+256] = i;
		g_ClampTable[i+512] = 255;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	lm_SetLightSaturate   [0x1002abb0]
//
//	PURPOSE:	Makes the light scale table. ReadConsoleVariables gives
//				it LightSaturate.
// ----------------------------------------------------------------------- //

void lm_SetLightSaturate(float saturate)
{
	WORD i;
	float val;

	for (i=0; i < 64; i++)
	{
		val = (float)i * (1.0f / 63.0f) * saturate;
		if (val > 1.0f)
			val = 1.0f;

		g_LMLightScale[i] = (long)(val * 65536.0f);
	}
}
