// rast_draw.h -- the polygon rasterizer class of rast_draw.cpp (soft.ren
// 0x1000a0b0 .. 0x1000e2a0).
//
// The names are ours. soft_frame.cpp has the one object (.bss
// 0x1005be20, its initializer 0x10015cd0 calls the constructor and
// registers the destructor). drawmodel.cpp calls SetBuffer, SetTexture,
// SetAlpha and DrawTriangle.
//
// The layout is from the code of rast_draw.cpp. sizeof(CRasterizer) is
// 0x48 (the next global is .bss 0x1005be68). Do not change the layout and
// the member signatures: only add.

#ifndef __RAST_DRAW_H__
#define __RAST_DRAW_H__

	#include <windows.h>
	#include "soft_dither.h"
	#include "rast_spans.h"


	// A vertex of a triangle (screen space).
	struct RastVert
	{
		float			x;					// 0x00
		float			y;					// 0x04
		float			z;					// 0x08: the depth (0 .. 1)
		float			rhw;				// 0x0c: 1/z for the perspective
		BYTE			r, g, b;			// 0x10: the light
	};

	// The texture coordinates of a vertex (0 .. 1).
	struct RastUV
	{
		float			u;					// 0x00
		float			v;					// 0x04
	};

	// A mipmap of a texture (12 bytes).
	struct RastMip
	{
		long			m_Width;			// 0x00
		long			m_Height;			// 0x04
		BYTE			*m_pData;			// 0x08
	};

	// The texture data that SetTexture reads.
	struct RastTexData
	{
		DWORD			m_Data[4];			// 0x00
		WORD			*m_pPalette;		// 0x10: 32 light levels of 256 colors
		RastMip			m_Mips[1];			// 0x14
	};

	// The argument of SetTexture.
	struct RastTexture
	{
		RastTexData		*m_pData;			// 0x00
		long			m_iMip;				// 0x04
	};


	class CRasterizer
	{
	public:

						CRasterizer();										// 0x1000a0f0 (EH)
						~CRasterizer();										// 0x1000a170 (EH)

		// The destination: a 16-bit buffer, its size and its pitch (in
		// pixels).
		void			SetBuffer(WORD *pBuffer, int width, int height, int pitch);	// 0x1000a200

		// The texture of the next triangles (pTexture->0x00 is an array of
		// mipmap descriptions of 12 bytes, pTexture->0x04 is the index).
		void			SetTexture(void *pTexture);							// 0x1000a230

		// The alpha of the next triangles (0xff = opaque).
		void			SetAlpha(BYTE alpha);								// 0x1000a290

		// Draws one triangle: ppVerts is an array of three vertex pointers.
		void			DrawTriangle(RastVert **ppVerts, RastUV *pUVs);		// 0x1000a2d0

		// The perspective mapper (not used).
		void			DrawPerspTriangle(SpanVert *pVerts);					// 0x1000a650 (EH)
		inline void		DrawPerspSpan(CPerspGradients &gradients,
							CPerspEdge *pLeft, CPerspEdge *pRight);
		inline void		DrawPerspSpanTrans(CPerspGradients &gradients,
							CPerspEdge *pLeft, CPerspEdge *pRight);			// 0x1000c140 (the copy that is not inline)

		// The affine mapper.
		void			DrawAffineTriangle(SpanVert *pVerts);				// 0x1000c680 (register entry 0x1000c684)
		inline void		DrawAffineSpan(CAffineGradients &gradients,
							CAffineEdge *pLeft, CAffineEdge *pRight);
		inline void		DrawAffineSpanTrans(CAffineGradients &gradients,
							CAffineEdge *pLeft, CAffineEdge *pRight);		// 0x1000e0d0


	public:

		int				m_Width;			// 0x00: also the pitch of the z buffer
		int				m_Height;			// 0x04
		int				m_Pitch;			// 0x08
		int				m_TexWidth;			// 0x0c
		int				m_TexHeight;		// 0x10
		DWORD			*m_pTexRows;		// 0x14: the offsets of the texel rows
		DWORD			*m_pZRow;			// 0x18: the z buffer line of the span
		WORD			*m_pBuffer;			// 0x1c
		WORD			*m_pDestRow;		// 0x20: the buffer line of the span
		WORD			*m_pLightPal;		// 0x24: the palette of the light level
		DWORD			m_Data28;			// 0x28
		WORD			*m_pTexPalette;		// 0x2c
		DWORD			m_Data30;			// 0x30
		BYTE			*m_pTexels;			// 0x34
		BOOL			m_bTranslucent;		// 0x38
		CDitherTables	m_Dither;			// 0x3c
		BYTE			*m_pDitherMask;		// 0x40: 8 rows of 8 bits
		BYTE			m_DitherRow;		// 0x44: the mask of the span line
	};

#endif  // __RAST_DRAW_H__
