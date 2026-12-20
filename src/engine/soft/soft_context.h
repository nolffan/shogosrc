// soft_context.h -- the frame buffers, the lookup tables and the polygon
// fill of soft_context.cpp (soft.ren 0x10013620 .. 0x10014f50, .bss
// 0x10040000 .. 0x1005be1f).
//
// The files give their own (partial) layouts to the structures here. Only
// the tag names must agree: they are in the mangled names.

#ifndef __SOFT_CONTEXT_H__
#define __SOFT_CONTEXT_H__

	#include <windows.h>


	struct ClipVert;
	struct SpanEdge;
	struct SpanGradients;
	struct SkyTextures;


	// ------------------------------------------------------------------ //
	// The globals (from the highest address to the lowest).
	// ------------------------------------------------------------------ //

	// The frame buffers (the 3D context of the frame).
	extern int				g_ScreenBytePitch;		// 0x1005be1c
	extern int				g_ScreenPitch;			// 0x1005be18 (in WORDs)
	extern WORD				*g_pScreen;				// 0x1005be14
	extern int				g_BufHeight;			// 0x1005be10
	extern int				g_BufWidth;				// 0x1005be0c
	extern long				g_BufWidthFixed;		// 0x1005be08 (16.16)
	extern DWORD			g_ZBytePitch;			// 0x1005be04 (the pitch of the z buffer in bytes)
	extern int				g_ZPitch;				// 0x1005be00 (in DWORDs)
	extern DWORD			*g_pZBuffer;			// 0x1005bdfc

	// The dither of the translucent spans (soft_dither.cpp).
	extern unsigned char	g_DitherRow;			// 0x1005bdf8 (the mask row of the line)
	extern unsigned char	*g_pDitherMask;			// 0x1005bdf4 (the 8x8 mask of the alpha)

	// The lookup tables (soft_display.cpp fills them).
	extern BOOL				g_bOddFrame;			// 0x1005bddc (drawmodel.cpp changes it at each model)
	extern DWORD			g_TexWidthShift[];		// 0x10057dd8 (the low byte of entry w is the shift of width w)
	extern float			g_InvTable[];			// 0x1004fdd4 (1 / i)
	extern float			g_InvZTable[];			// 0x10047dd0 (65535 / i)

	// The z buffer memory (soft_display.cpp allocates it).
	extern DWORD			g_ZBufferBytePitch;		// 0x10040044
	extern void				*g_pZBufferMem;			// 0x10040040

	extern BOOL				g_bIn3D;				// 0x1004003c
	extern BOOL				g_bInOptimized2D;		// 0x10040038

	// The six textures of the sky box (RenderStruct 0x58).
	extern SkyTextures		g_SkyTextures;			// 0x10040020


	// ------------------------------------------------------------------ //
	// The functions.
	// ------------------------------------------------------------------ //

	// The span callback of soft_DrawPoly (soft_dither.cpp, soft_frame.cpp).
	typedef void (*PolyFillFn)(SpanEdge *pSpans, int yMin, int yMax, WORD id,
		BYTE alpha, int bAlpha, SpanGradients *pGrad);

	// Draws a convex polygon in screen space with the span callback.
	void	soft_DrawPoly(ClipVert *pVerts, int nVerts, WORD id, BYTE alpha,
				int bAlpha, PolyFillFn fn);											// 0x10014780

#endif  // __SOFT_CONTEXT_H__
