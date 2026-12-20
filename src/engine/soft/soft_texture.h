// soft_texture.h -- the current texture and the texel tables of
// soft_texture.cpp (soft.ren 0x10024f20 .. 0x10025f20).
//
// The files give their own (partial) layouts to SoftTexture. Only the tag
// name must agree: it is in the mangled names.

#ifndef __SOFT_TEXTURE_H__
#define __SOFT_TEXTURE_H__

	#include <windows.h>


	struct SoftTexture;
	struct SSurf;


	// ------------------------------------------------------------------ //
	// The globals.
	// ------------------------------------------------------------------ //

	extern SoftTexture		*g_pCurTexture;			// 0x10037b20 (&g_CurTexture, or NULL)
	extern SoftTexture		g_CurTexture;			// 0x1005c640
	extern DWORD			g_TexRowOffsets[15][256];	// 0x1005c654 ([width shift][y]: the texel offset of a row)
	extern DWORD			g_TexColOffsets[256];	// 0x10060254 (the texel offset of a column)


	// ------------------------------------------------------------------ //
	// The functions.
	// ------------------------------------------------------------------ //

	// Makes a texture the current texture (g_pCurTexture). FALSE if the
	// texture has no data.
	BOOL	soft_SetTexture(void *pTexture, int iStage, int iMipmap);					// 0x10025720
	// Gives the texture to a surface of the span rasterizer (tagnodes.cpp).
	BOOL	soft_SetSurfTexture(SSurf *pSurf, void *pTexture, DWORD flags, int iMipmap);	// 0x10025790
	void	soft_UnsetTexture();															// 0x100257f0

#endif  // __SOFT_TEXTURE_H__
