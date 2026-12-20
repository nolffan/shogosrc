//------------------------------------------------------------------
//
//	FILE	  : text_mgr.cpp
//
//	PURPOSE	  : The fonts and the text of ClientDE. GDI draws the
//              text into a 16-bit DIB section, and the code copies
//              the pixels into the surface.
//
//	NOTE	  : Client.exe only: 0x463830..0x4642ee (18 functions).
//              0x463830..0x46386c is the static initializer of the
//              font list (the .CRT$XCU entry). The names are ours
//              (cf_: the client fonts).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "client_de.h"
#include "../d3d/renderstruct.h"


// Defined in other files (to headers at integration)

	// The surface record (clientde_impl.cpp).
	struct CisSurface : public CGLLNode		// +0x00 m_pGPrev, +0x04 m_pGNext
	{
		DWORD			*m_pBackup;			// +0x08 the pixels when the renderer is away
		void			*m_hBuffer;			// +0x0c the buffer of the renderer
		DDWORD			m_Width;			// +0x10
		DDWORD			m_Height;			// +0x14
		DDWORD			m_Pitch;			// +0x18 in pixels
		DDWORD			m_Flags;			// +0x1c
		HDECOLOR		m_TransparentColor;	// +0x20
		void			*m_pUserData;		// +0x24
	};

	struct CisPoint
	{
		int x, y;
	};

	extern CisSurface	g_ScreenSurface;		// Client 0x48a730 (clientde_impl.cpp)
	extern RenderStruct	*g_pCisRender;			// Client 0x48a870 (clientde_impl.cpp)

	CisSurface*	cis_CreateSurface(DDWORD width, DDWORD height);		// Client 0x40ac50 (clientde_impl.cpp)
	int			cr_ClipRect(int srcWidth, int srcHeight, int left, int top, int right, int bottom,
					int destWidth, int destHeight, int destX, int destY, DRect *pSrcOut, CisPoint *pDestOut);	// Client 0x42e3d0 (interface_helpers.cpp)

	DBYTE*		str_GetStringBytes(HSTRING hString, int *pNumBytes);	// Client 0x460e80 (stringmgr.cpp)
	int			str_GetNumStringCharacters(HSTRING hString);			// Client 0x460e60 (stringmgr.cpp)


// LockScreen returns a byte (Client 0x463e4c: test al,al).
typedef DBOOL (*LockScreenFn)(int left, int top, int right, int bottom, void **pData, long *pPitch);


// A font: the GDI font in the list of fonts. 0xc bytes (malloc,
// Client 0x46397f).
struct FontNode : public CGLLNode	// +0x00 m_pGPrev, +0x04 m_pGNext
{
	HFONT		m_hFont;			// +0x08
};


// ---------------------------------------------------------------------------- //
// Globals.
// ---------------------------------------------------------------------------- //

static CGLinkedList<FontNode*>	g_FontList;			// Client 0x48caf8
static HDC						g_hTextDC;			// Client 0x48cb00
static HBITMAP					g_hTextBitmap;		// Client 0x48cb04 the DIB section
static HBITMAP					g_hOldBitmap;		// Client 0x48cb08
static HGDIOBJ					g_hOldBrush;		// Client 0x48cb0c
static int						g_TextWidth;		// Client 0x48cb10 of the DIB section
static int						g_TextHeight;		// Client 0x48cb14
static int						g_TextPitch;		// Client 0x48cb18 bytes for each line
static DBYTE					*g_pTextBits;		// Client 0x48cb1c the pixels of the DIB section


// ---------------------------------------------------------------------------- //
// Helpers.
// ---------------------------------------------------------------------------- //

// GetScreenFormat returns 0 for 5-6-5 and 1 for 5-5-5.
inline D_WORD cf_To16(DDWORD color)
{
	if (g_pCisRender->GetScreenFormat() == 0)
		return (D_WORD)(((color >> 8) & 0xf800) | ((color >> 5) & 0x7e0) | ((color >> 3) & 0x1f));
	else
		return (D_WORD)(((color >> 9) & 0x7c00) | ((color >> 6) & 0x3e0) | ((color >> 3) & 0x1f));
}


// Lock a surface or the screen. The pitch is in pixels.
inline D_WORD* cf_Lock(CisSurface *pSurface, DDWORD *pPitch)
{
	void *pData;
	long pitch;

	if (!g_pCisRender)
		return DNULL;

	if (pSurface == &g_ScreenSurface)
	{
		if (!((LockScreenFn)g_pCisRender->LockScreen)(0, 0, g_ScreenSurface.m_Width, g_ScreenSurface.m_Height, &pData, &pitch))
			return DNULL;

		*pPitch = (DDWORD)pitch >> 1;
		return (D_WORD*)pData;
	}
	else
	{
		*pPitch = pSurface->m_Pitch;
		return (D_WORD*)g_pCisRender->LockSurface(pSurface->m_hBuffer);
	}
}

inline void cf_Unlock(CisSurface *pSurface)
{
	if (pSurface == &g_ScreenSurface)
		g_pCisRender->UnlockScreen();
	else
		g_pCisRender->UnlockSurface(pSurface->m_hBuffer);
}


// ---------------------------------------------------------------------------- //
// Functions.
// ---------------------------------------------------------------------------- //

// ClientDE::CreateFont. Client 0x463930.
HDEFONT cf_CreateFont(char *pFontName, int width, int height, DBOOL bItalic, DBOOL bUnderline, DBOOL bBold)
{
	HFONT hFont;
	FontNode *pFont;

	hFont = CreateFont(height, width, 0, 0, bBold ? FW_BOLD : FW_NORMAL, bItalic, bUnderline,
		FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
		DEFAULT_PITCH, pFontName);
	if (!hFont)
		return DNULL;

	// RETAIL BUG: the code does not test the malloc result.
	pFont = (FontNode*)malloc(sizeof(FontNode));
	pFont->m_hFont = hFont;
	g_FontList.AddHead(pFont);
	return (HDEFONT)pFont;
}


// Client 0x4639f0.
void cf_FreeFont(FontNode *pFont)
{
	DeleteObject(pFont->m_hFont);
	g_FontList.RemoveAt(pFont);
	free(pFont);
}


// ClientDE::DeleteFont. Client 0x4639e0.
void cf_DeleteFont(HDEFONT hFont)
{
	if (hFont)
		cf_FreeFont((FontNode*)hFont);
}


// ClientDE::GetStringDimensions. Client 0x463a50.
void cf_GetStringDimensions(HDEFONT hFont, HSTRING hString, int *sizeX, int *sizeY)
{
	FontNode *pFont;
	HGDIOBJ hOldFont;
	int nChars;
	SIZE size;

	pFont = (FontNode*)hFont;
	if (pFont && hString)
	{
		hOldFont = SelectObject(g_hTextDC, pFont->m_hFont);
		nChars = str_GetNumStringCharacters(hString);
		GetTextExtentPoint32(g_hTextDC, (char*)str_GetStringBytes(hString, DNULL), nChars, &size);
		SelectObject(g_hTextDC, hOldFont);

		*sizeX = size.cx;
		*sizeY = size.cy;
	}
	else
	{
		*sizeX = *sizeY = 0;
	}
}


// Makes the DIB section large enough for the text. The width is a
// multiple of 32 pixels. Client 0x463cc0.
void cf_SetupTextBitmap(SIZE *pSize)
{
	BITMAPINFOHEADER bi;
	int width;

	if (pSize->cx <= g_TextWidth && pSize->cy <= g_TextHeight)
		return;

	if (g_hOldBitmap)
		SelectObject(g_hTextDC, g_hOldBitmap);

	if (g_hTextBitmap)
		DeleteObject(g_hTextBitmap);

	width = pSize->cx;
	if (width % 32)
		width += 32 - (width % 32);

	memset(&bi, 0, sizeof(bi));
	bi.biSize = sizeof(bi);
	bi.biWidth = width;
	bi.biHeight = -pSize->cy;
	bi.biBitCount = 16;
	bi.biPlanes = 1;
	bi.biCompression = BI_RGB;

	g_hTextBitmap = CreateDIBSection(g_hTextDC, (BITMAPINFO*)&bi, DIB_RGB_COLORS, (void**)&g_pTextBits, NULL, 0);
	g_hOldBitmap = (HBITMAP)SelectObject(g_hTextDC, g_hTextBitmap);
	g_TextWidth = width;
	g_TextHeight = pSize->cy;
	g_TextPitch = width * 2;
}


// Copies the text pixels into the surface. A pixel of the text that is
// not 0 gets the fore color; a pixel that is 0 gets the back color. A
// color with the high bit set is transparent. Client 0x463db0.
//
// NEAR: (933 of 938 bytes) the register allocation differs. Retail
// keeps the destination line in memory and addresses the source
// pixel relative to the destination pointer (one induction variable,
// a compare with the end pointer); this source gives a counted loop.
// Ten forms of the inner loop (index, pointer, pointer difference)
// and of the color type were tried.
void cf_CopyText(CisSurface *pDest, DRect *pSrcRect, DRect *pDestRect, HDECOLOR hForeColor, HDECOLOR hBackColor)
{
	DRect srcRect;
	DRect destRect;
	D_WORD *pData, *pDestLine, *pSrc;
	DBYTE *pSrcLine;
	DDWORD pitch, width, height, x, y;
	D_WORD foreColor, backColor;

	if (!g_pTextBits)
		return;

	if (!cr_ClipRect(g_TextWidth, g_TextHeight, pSrcRect->left, pSrcRect->top, pSrcRect->right, pSrcRect->bottom,
		pDest->m_Width, pDest->m_Height, pDestRect->left, pDestRect->top, &srcRect, (CisPoint*)&destRect))
		return;

	pData = cf_Lock(pDest, &pitch);
	if (!pData)
		return;

	pSrcLine = g_pTextBits + g_TextPitch * srcRect.top;
	pDestLine = &pData[destRect.top * pitch + destRect.left];

	if ((hForeColor & 0x80000000) && (hBackColor & 0x80000000))
	{
	}
	else if (hForeColor & 0x80000000)
	{
		// Only the back color.
		backColor = cf_To16(hBackColor);

		width = srcRect.right - srcRect.left;
		height = srcRect.bottom - srcRect.top;
		for (y=0; y < height; y++)
		{
			pSrc = (D_WORD*)pSrcLine + srcRect.left;
			for (x=0; x < width; x++)
			{
				if (pSrc[x] == 0)
					pDestLine[x] = backColor;
			}

			pSrcLine += g_TextPitch;
			pDestLine += pitch;
		}
	}
	else if (hBackColor & 0x80000000)
	{
		// Only the fore color.
		foreColor = cf_To16(hForeColor);

		width = srcRect.right - srcRect.left;
		height = srcRect.bottom - srcRect.top;
		for (y=0; y < height; y++)
		{
			pSrc = (D_WORD*)pSrcLine + srcRect.left;
			for (x=0; x < width; x++)
			{
				if (pSrc[x] != 0)
					pDestLine[x] = foreColor;
			}

			pSrcLine += g_TextPitch;
			pDestLine += pitch;
		}
	}
	else
	{
		backColor = cf_To16(hBackColor);
		foreColor = cf_To16(hForeColor);

		width = srcRect.right - srcRect.left;
		height = srcRect.bottom - srcRect.top;
		for (y=0; y < height; y++)
		{
			pSrc = (D_WORD*)pSrcLine + srcRect.left;
			for (x=0; x < width; x++)
			{
				if (pSrc[x] != 0)
					pDestLine[x] = foreColor;
				else
					pDestLine[x] = backColor;
			}

			pSrcLine += g_TextPitch;
			pDestLine += pitch;
		}
	}

	cf_Unlock(pDest);
}


// Draws the string into the DIB section, then copies it into the
// surface. pSize is the size of the string. Client 0x463b80.
void cf_DrawString(CisSurface *pDest, FontNode *pFont, HSTRING hString, DRect *pRect,
	HDECOLOR hForeColor, HDECOLOR hBackColor, SIZE *pSize)
{
	HGDIOBJ hOldFont;
	int nChars;
	DRect destRect, textRect;

	if (!hString || !pFont || !pDest)
		return;

	cf_SetupTextBitmap(pSize);
	if (!g_hTextBitmap || !g_pTextBits)
		return;

	hOldFont = SelectObject(g_hTextDC, pFont->m_hFont);
	nChars = str_GetNumStringCharacters(hString);
	Rectangle(g_hTextDC, 0, 0, pSize->cx, pSize->cy);
	TextOut(g_hTextDC, 0, 0, (char*)str_GetStringBytes(hString, DNULL), nChars);
	SelectObject(g_hTextDC, hOldFont);

	if (pRect)
	{
		destRect = *pRect;
	}
	else
	{
		destRect.left = destRect.top = 0;
		destRect.right = pDest->m_Width;
		destRect.bottom = pDest->m_Height;
	}

	textRect.right = pSize->cx;
	textRect.bottom = pSize->cy;
	textRect.left = textRect.top = 0;
	cf_CopyText(pDest, &textRect, &destRect, hForeColor, hBackColor);
}


// ClientDE::DrawStringToSurface. Client 0x463ae0.
void cf_DrawStringToSurface(HSURFACE hDest, HDEFONT hFont, HSTRING hString,
	DRect *pRect, HDECOLOR hForeColor, HDECOLOR hBackColor)
{
	FontNode *pFont;
	HGDIOBJ hOldFont;
	int nChars;
	SIZE size;

	pFont = (FontNode*)hFont;
	if (pFont && hString && hDest && g_hTextDC)
	{
		hOldFont = SelectObject(g_hTextDC, pFont->m_hFont);
		nChars = str_GetNumStringCharacters(hString);
		GetTextExtentPoint32(g_hTextDC, (char*)str_GetStringBytes(hString, DNULL), nChars, &size);
		SelectObject(g_hTextDC, hOldFont);

		cf_DrawString((CisSurface*)hDest, pFont, hString, pRect, hForeColor, hBackColor, &size);
	}
}


// ClientDE::CreateSurfaceFromString. Client 0x464180.
HSURFACE cf_CreateSurfaceFromString(HDEFONT hFont, HSTRING hString,
	HDECOLOR hForeColor, HDECOLOR hBackColor, int extraPixelsX, int extraPixelsY)
{
	FontNode *pFont;
	HGDIOBJ hOldFont;
	int nChars;
	SIZE size;
	CisSurface *pSurface;

	pFont = (FontNode*)hFont;
	if (!pFont || !g_hTextDC)
		return DNULL;

	if (hString)
	{
		hOldFont = SelectObject(g_hTextDC, pFont->m_hFont);
		nChars = str_GetNumStringCharacters(hString);
		GetTextExtentPoint32(g_hTextDC, (char*)str_GetStringBytes(hString, DNULL), nChars, &size);
		SelectObject(g_hTextDC, hOldFont);
	}
	else
	{
		size.cx = size.cy = 1;
	}

	size.cx += extraPixelsX;
	size.cy += extraPixelsY;

	pSurface = cis_CreateSurface(size.cx, size.cy);
	if (!pSurface)
		return DNULL;

	cf_DrawString(pSurface, pFont, hString, DNULL, hForeColor, hBackColor, &size);
	return (HSURFACE)pSurface;
}


// Sets the font functions of ClientDE and makes the DC of the text.
// Client 0x463870.
void cf_SetupFontFunctions(ClientDE *pClientDE)
{
	pClientDE->CreateFont = cf_CreateFont;
	pClientDE->DeleteFont = cf_DeleteFont;
	pClientDE->GetStringDimensions = cf_GetStringDimensions;
	pClientDE->DrawStringToSurface = cf_DrawStringToSurface;
	pClientDE->CreateSurfaceFromString = cf_CreateSurfaceFromString;

	g_hTextDC = CreateCompatibleDC(NULL);
	g_hOldBrush = SelectObject(g_hTextDC, GetStockObject(BLACK_BRUSH));
	SetTextColor(g_hTextDC, RGB(255,255,255));
	SetBkMode(g_hTextDC, OPAQUE);
	SetTextColor(g_hTextDC, RGB(255,255,255));
	SetBkColor(g_hTextDC, RGB(0,0,0));

	g_hTextBitmap = DNULL;
	g_hOldBitmap = DNULL;
	g_TextHeight = 0;
	g_TextWidth = 0;
	g_pTextBits = DNULL;
}


// Frees all the fonts. Client 0x4642c0.
void cf_FreeAllFonts()
{
	GPOS pos;

	for (pos=g_FontList.GetHeadPosition(); pos; )
		cf_FreeFont(g_FontList.GetNext(pos));
}


// Frees the fonts and the GDI objects of the text. Client 0x464250.
void cf_Term()
{
	cf_FreeAllFonts();

	if (g_hTextDC)
	{
		SelectObject(g_hTextDC, g_hOldBrush);
		SelectObject(g_hTextDC, g_hOldBitmap);
		DeleteDC(g_hTextDC);
	}

	if (g_hTextBitmap)
		DeleteObject(g_hTextBitmap);

	g_hOldBitmap = DNULL;
	g_hTextBitmap = DNULL;
	g_hTextDC = DNULL;
}
