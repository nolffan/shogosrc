//------------------------------------------------------------------
//
//	FILE	  : console.cpp
//
//	PURPOSE	  : The client console: the text lines, the command
//              line, the command history, the font and the drawing.
//
//	NOTE	  : Client.exe only, 0x415180..0x416238. The names are from
//              the LithTech 3.x engine (client/src/console.h and
//              client/src/sys/win/winconsole_impl.cpp: CConsole,
//              CConCommandBox, the con_ functions). Here the console is
//              one global object (g_Console, 0x48abe0) with an inline
//              constructor, and the functions take it as an argument:
//              only the command box has member functions.
//
//------------------------------------------------------------------

// Includes....
#define CLIENTGLOB_COMPAT_NAMES
#include "bdefs.h"
#include "console.h"
#include "clientmgr.h"
#include "client_de.h"
#include "render.h"
#include "GoodLinkList.h"
#include "load_pcx.h"
#include "clientsurface.h"
#include "clientglob.h"


// Defined in other files (to headers at integration)

	// g_pClientMgrWin (Client 0x489d74): the client manager of
	// g_ClientGlob (clientglob.h). Its m_pClientDE draws the console
	// background.

	// The console variable TraceConsole (3.x: g_CV_TraceConsole).
	extern int g_CV_TraceConsole;								// Client 0x48b1f4

	// The main window (dsys_interface.cpp).
	void* dsi_GetMainWindow();									// Client 0x421290

	// The file streams (names ours).
	DStream* streamsim_Open(char *pFilename, char *pMode);		// Client 0x460500
	DStream* streamsim_MemStream();								// Client 0x460720

	// load_pcx.cpp: load_pcx.h.

	// cis_CreateSurfaceFromBitmap: clientsurface.h.
	// ClientDE::DeleteSurface (clientde_impl.cpp).
	DRESULT		ci_DeleteSurface(HSURFACE hSurface);			// Client 0x40aff0


// The number of characters in the console font.
#define CON_NUMCHARS		127

// The number of text lines.
#define CON_NUMTEXTLINES	90

// The number of commands in the history.
#define CON_HISTORYSIZE		20

// The default resource of the console font (the ConsoleFont variable
// can give another).
#define CON_DEFAULTFONT		140


// A line of text in the console.
class CConTextLine : public CGLLNode
{
public:
	CONCOLOR	m_Color;				// +0x08
	char		m_Text[256];			// +0x0c
};

typedef char __check_CConTextLine[(sizeof(CConTextLine) == 0x10c) ? 1 : -1];


// A command in the history.
struct CConHistoryEntry
{
	DDWORD		m_Unknown_0x0[2];		// +0x00 not used
	char		m_Text[256];			// +0x08
};

typedef char __check_CConHistoryEntry[(sizeof(CConHistoryEntry) == 0x108) ? 1 : -1];


class CConsole;

// The command line.
class CConCommandBox
{
public:

				CConCommandBox();

	void		Term();
	void		Draw();
	void		AddChar(char key);

	CONCOLOR	m_TextColor;			// +0x000
	DRect		m_Rect;					// +0x004
	char		m_CurCommand[256];		// +0x014
	DDWORD		m_Unknown_0x114;		// +0x114
	CONCOLOR	m_BackColor;			// +0x118
	CONCOLOR	m_BorderColor;			// +0x11c
	CConsole	*m_pConsole;			// +0x120
	DDWORD		m_FlashTime;			// +0x124 the cursor flashes in this time (ms)
};

typedef char __check_CConCommandBox[(sizeof(CConCommandBox) == 0x128) ? 1 : -1];


// The console.
class CConsole
{
public:

	CConsole()
	{
		m_Unknown_0x24 = 0;
		m_Unknown_0x28 = 0;
		m_pFontBitmapData = NULL;
		m_hWnd = 0;
		m_CommandHandler = NULL;
		m_FilterLevel = 1;
		m_BackColor = CONRGB(0, 0, 0);
		m_BorderColor = CONRGB(255, 255, 255);
		m_nHistory = 0;
		m_iHistory = 0;
		m_pHistory = NULL;
		m_LineHeight = 1;
		m_pStruct = NULL;
		m_ErrorLogFn = NULL;
		m_hBackground = NULL;
	}

	DDWORD			m_Unknown_0x0;			// +0x000
	int				m_FilterLevel;			// +0x004
	CONCOLOR		m_BackColor;			// +0x008
	CONCOLOR		m_BorderColor;			// +0x00c
	RenderStruct	*m_pStruct;				// +0x010
	DDWORD			m_Unknown_0x14[4];		// +0x014
	DDWORD			m_Unknown_0x24;			// +0x024
	DDWORD			m_Unknown_0x28;			// +0x028

	// The font: all the characters in one line of pixels (16 bits).
	D_WORD			*m_pFontBitmapData;		// +0x02c
	DDWORD			m_FontPitch;			// +0x030 bytes
	HSURFACE		m_hBackground;			// +0x034
	D_WORD			m_CharOffsets[CON_NUMCHARS];	// +0x038 pixels
	D_WORD			m_CharWidths[CON_NUMCHARS];		// +0x136 pixels
	D_WORD			m_LineHeight;			// +0x234
	D_WORD			m_FontHeight;			// +0x236

	ErrorLogFn		m_ErrorLogFn;			// +0x238
	DRect			m_ScrRect;				// +0x23c
	HWND			m_hWnd;					// +0x24c

	CGLinkedList<CConTextLine*>	m_TextLines;	// +0x250
	int				m_nVisibleLines;		// +0x258

	CConHistoryEntry	*m_pHistory;		// +0x25c
	int				m_iHistory;				// +0x260
	int				m_nHistory;				// +0x264

	CConCommandBox	m_CommandBox;			// +0x268
	CommandHandler	m_CommandHandler;		// +0x390
};

typedef char __check_CConsole[(sizeof(CConsole) == 0x394) ? 1 : -1];


// Prototypes...

static int		con_GetTextWidth(char *pStr, D_WORD *pWidths);
static void		con_DrawText(RenderStruct *pStruct, char *pStr, DRect *pRect, CONCOLOR color,
	D_WORD *pFontData, DDWORD fontPitch, D_WORD *pOffsets, D_WORD *pWidths, D_WORD fontHeight);
static void		con_TermFont(CConsole *pConsole);
static void		con_FreeHistory(CConsole *pConsole);
static void		con_InitTextLines(CConsole *pConsole);
static void		con_FreeBackground(CConsole *pConsole);
static BOOL		con_InitFont(CConsole *pConsole);
static void		con_InitHistory(CConsole *pConsole);
static void		con_DrawBox(RenderStruct *pStruct, CONCOLOR fillColor, CONCOLOR borderColor, DRect rect);
static void		con_DrawTextLines(CConsole *pConsole, int nLines);
static void		con_AddHistory(CConsole *pConsole, char *pCommand);


// Globals...

// Client 0x48abe0. The initializer: Client 0x415180 (the constructor
// 0x415190, the destructor 0x415220).
CConsole g_Console;


// Converts a color to the 16-bit pixel format of the screen (each part
// is a D_WORD: this stops the compiler from joining the two right shifts).
#define CON_CONVERTCOLOR(pStruct, color) \
	(((pStruct)->GetScreenFormat() == 1) ? \
		(D_WORD)((D_WORD)(((color) >> 6) & 0x3e0) | (D_WORD)(((color) >> 19) & 0x1f) | (D_WORD)(((color) & 0xf8) << 7)) : \
		(D_WORD)((D_WORD)(((color) >> 5) & 0x7e0) | (D_WORD)(((color) >> 19) & 0x1f) | (D_WORD)(((color) & 0xf8) << 8)))


// ------------------------------------------------------------------ //
// CConCommandBox.
// ------------------------------------------------------------------ //

// Client 0x415230.
CConCommandBox::CConCommandBox()
{
	m_CurCommand[0] = 0;
	m_TextColor = CONRGB(180, 180, 255);
	m_BackColor = CONRGB(30, 30, 30);
	m_BorderColor = CONRGB(255, 255, 255);
	m_pConsole = NULL;
	m_FlashTime = 500;
}


// Client 0x415270.
void CConCommandBox::Term()
{
	m_pConsole = NULL;
}


// Client 0x415280.
void CConCommandBox::Draw()
{
	DRect rect;
	DDWORD flashTime, curTime;

	if(!m_pConsole || !m_pConsole->m_pStruct)
		return;

	rect = m_Rect;
	con_DrawText(m_pConsole->m_pStruct, m_CurCommand, &rect, m_TextColor, m_pConsole->m_pFontBitmapData,
		m_pConsole->m_FontPitch, m_pConsole->m_CharOffsets, m_pConsole->m_CharWidths, m_pConsole->m_FontHeight);

	// Draw the cursor after the text.
	rect.left += con_GetTextWidth(m_CurCommand, m_pConsole->m_CharWidths) + 2;

	flashTime = m_FlashTime;
	curTime = timeGetTime() % (flashTime * 2);
	if(curTime > flashTime)
		curTime = (flashTime * 2) - curTime;

	con_DrawText(m_pConsole->m_pStruct, "_", &rect, CONRGB((DBYTE)((curTime * 255) / flashTime), 100, 100),
		m_pConsole->m_pFontBitmapData, m_pConsole->m_FontPitch, m_pConsole->m_CharOffsets,
		m_pConsole->m_CharWidths, m_pConsole->m_FontHeight);
}


// ------------------------------------------------------------------ //
// Text drawing.
// ------------------------------------------------------------------ //

// Client 0x415380.
static int con_GetTextWidth(char *pStr, D_WORD *pWidths)
{
	int width;

	width = 0;
	while(*pStr)
	{
		width += pWidths[*pStr];
		++pStr;
	}

	return width;
}


// Client 0x4153b0.
// The pitch is unsigned: retail halves it with shr.
// NEAR: 435 bytes, retail 446. The color conversion agrees (a D_WORD
// result in a D_WORD local). Retail keeps fontHeight in ebx and reloads
// pStruct from the stack after the m_Data38 test; ours keeps pStruct in
// ebx and spills i to the fontHeight slot. Tried: fontHeight + top in
// both orders, a DDWORD copy of fontHeight, a count-down y loop, no
// newX, one test for the three bounds, (int) casts on fontHeight.
static void con_DrawText(RenderStruct *pStruct, char *pStr, DRect *pRect, CONCOLOR color,
	D_WORD *pFontData, DDWORD fontPitch, D_WORD *pOffsets, D_WORD *pWidths, D_WORD fontHeight)
{
	D_WORD *pScreen, *pLine, *pDest, *pSrc;
	D_WORD wColor;
	DDWORD pitch;
	long screenPitch, srcPitch;
	int len, i, x, y, xx, charWidth, newX, srcOffset;
	char c;

	wColor = CON_CONVERTCOLOR(pStruct, color);
	len = strlen(pStr);

	if(pRect->top < 0 || pRect->bottom >= (int)pStruct->m_Data38)
		return;

	if((fontHeight + pRect->top) >= (int)pStruct->m_Data38)
		return;

	if(!pStruct->LockScreen(pRect->left, pRect->top, pRect->right, pRect->bottom, (void**)&pScreen, (long*)&pitch))
		return;

	screenPitch = pitch >> 1;
	x = 0;
	for(i=0; i < len; i++)
	{
		c = pStr[i];
		if(c < 0)
			continue;

		charWidth = pWidths[c];
		if(x < 0)
			continue;

		newX = x + charWidth;
		if(newX >= (int)pStruct->m_Data34)
			continue;

		pLine = &pScreen[x];
		srcOffset = 0;
		srcPitch = fontPitch >> 1;
		for(y=0; y < fontHeight; y++)
		{
			pSrc = &pFontData[pOffsets[c] + srcOffset];
			pDest = pLine;
			for(xx=0; xx < charWidth; xx++)
			{
				if(*pSrc)
					*pDest = wColor;

				++pDest;
				++pSrc;
			}

			srcOffset += srcPitch;
			pLine += screenPitch;
		}

		x = newX;
	}

	pStruct->UnlockScreen();
}


// Client 0x415570.
void CConCommandBox::AddChar(char key)
{
	int len;

	len = strlen(m_CurCommand);
	if(key == '\b')
	{
		if(len > 0)
			m_CurCommand[len-1] = 0;
	}
	else if(len < 255)
	{
		m_CurCommand[len] = key;
		m_CurCommand[len+1] = 0;
	}
}


// ------------------------------------------------------------------ //
// Init and term.
// ------------------------------------------------------------------ //

// Client 0x4155b0.
// NEAR: 125 bytes, retail 129: retail loads m_pHead once before the
// loop and jumps over the load in the first pass (the GDeleteAndRemoveElements
// form, the for form and the while form give the same 125 bytes; also
// if + do-while, the GPOS operator of the list, and GetNext written
// out, which is smaller). Also tried: a CConsole pointer local, the
// delete in the for increment, a second `if(!pos) break;` test in the
// loop. Ours loads the head into esi (pos) only; retail loads it into
// ecx, tests ecx and copies it to esi, then uses ecx as the head in
// the first pass. Tried (cs-near-7): a named loop test (DBOOL bMore),
// a GPOS head local copied to pos, GetNext written out in a for loop.
void con_Term(int bDeleteTextLines)
{
	GPOS pos;
	CConTextLine *pLine;

	if(bDeleteTextLines)
	{
		pos = g_Console.m_TextLines.GetHeadPosition();
		while(pos)
		{
			pLine = g_Console.m_TextLines.GetNext(pos);
			delete pLine;
		}
		g_Console.m_TextLines.RemoveAll();

		con_FreeHistory(&g_Console);
	}

	con_TermFont(&g_Console);
	g_Console.m_CommandBox.Term();

	g_Console.m_hWnd = 0;
	g_Console.m_CommandHandler = NULL;
	g_Console.m_pStruct = NULL;
}


// Client 0x415640.
static void con_TermFont(CConsole *pConsole)
{
	if(pConsole->m_pFontBitmapData)
	{
		delete pConsole->m_pFontBitmapData;
		pConsole->m_pFontBitmapData = NULL;
	}
}


// Client 0x415660.
static void con_FreeHistory(CConsole *pConsole)
{
	if(pConsole->m_pHistory)
	{
		delete pConsole->m_pHistory;
		pConsole->m_pHistory = NULL;
	}

	pConsole->m_nHistory = 0;
	pConsole->m_iHistory = 0;
}


// Client 0x415690.
BOOL con_InitBare()
{
	con_InitTextLines(&g_Console);
	return TRUE;
}


// Client 0x4156b0.
static void con_InitTextLines(CConsole *pConsole)
{
	CConTextLine *pLine;
	int i;

	if(!pConsole->m_TextLines.GetCount())
	{
		for(i=0; i < CON_NUMTEXTLINES; i++)
		{
			pLine = new CConTextLine;
			memset(pLine, 0, sizeof(CConTextLine));
			pConsole->m_TextLines.AddHead(pLine);
		}
	}
}


// Client 0x415740.
DRESULT con_LoadBackground()
{
	DStream *pStream;
	LoadedBitmap *pPcx;
	DRESULT dResult;

	con_FreeBackground(&g_Console);

	dResult = DE_ERROR;
	pStream = streamsim_Open("console.pcx", "rb");
	if(pStream)
	{
		pPcx = pcx_Create(pStream);
		if(pPcx)
		{
			g_Console.m_hBackground = (HSURFACE)cis_CreateSurfaceFromBitmap(pPcx);
			pcx_Destroy(pPcx);
			dResult = DE_OK;
		}

		pStream->Release();
	}

	return dResult;
}


// Client 0x4157b0.
static void con_FreeBackground(CConsole *pConsole)
{
	if(pConsole->m_hBackground)
	{
		ci_DeleteSurface(pConsole->m_hBackground);
		pConsole->m_hBackground = NULL;
	}
}


// Client 0x4157d0.
BOOL con_Init(DRect *pRect, CommandHandler handler, RenderStruct *pStruct)
{
	HWND hWnd;

	hWnd = (HWND)dsi_GetMainWindow();
	con_Term(FALSE);

	g_Console.m_hWnd = hWnd;
	g_Console.m_ScrRect = *pRect;
	g_Console.m_CommandHandler = handler;
	g_Console.m_pStruct = pStruct;

	if(!con_InitFont(&g_Console))
	{
		con_Term(TRUE);
		return FALSE;
	}

	con_InitTextLines(&g_Console);

	g_Console.m_nVisibleLines = ((g_Console.m_ScrRect.bottom - g_Console.m_ScrRect.top) / g_Console.m_LineHeight) - 2;

	// Setup the command box.
	g_Console.m_CommandBox.m_pConsole = &g_Console;
	g_Console.m_CommandBox.m_Rect.top = (g_Console.m_nVisibleLines * g_Console.m_LineHeight) + g_Console.m_ScrRect.top + 5;
	g_Console.m_CommandBox.m_Rect.bottom = ((g_Console.m_nVisibleLines + 1) * g_Console.m_LineHeight) + g_Console.m_ScrRect.top + 1;
	g_Console.m_CommandBox.m_Rect.left = g_Console.m_ScrRect.left + 8;
	g_Console.m_CommandBox.m_Rect.right = g_Console.m_ScrRect.right - 1;

	if(!g_Console.m_pHistory)
		con_InitHistory(&g_Console);

	return TRUE;
}


// NEAR: 587 bytes, retail 592: the register choice differs (retail:
// bRet in esi, pPcx in ebx, pConsole in edi, the m_pFontBitmapData
// base and its charWidth << 5 step in stack slots). The chained height
// store gives the retail order (m_FontHeight first). Tried: pitch * y,
// bRet = FALSE at three places, no fontID local, pDestBase +=
// charWidth * 16, pDest as an index of the base (four forms; nearer in
// the first half, but larger).
// Client 0x4158d0. Loads the font from a resource of Client.exe (type
// "#12345"): a PCX image with 16 x 16 characters.
static BOOL con_InitFont(CConsole *pConsole)
{
	LTCommandVar *pVar;
	int fontID;
	HRSRC hResource;
	HGLOBAL hGlobal;
	void *pData;
	DStream *pStream;
	LoadedBitmap *pPcx;
	HDC hDC;
	BOOL bRet;
	DDWORD charWidth, charHeight, i, offset, xChar, yChar, y, x;
	D_WORD *pDestBase, *pDest, *pOut;
	DBYTE *pSrcBase, *pSrc;

	fontID = CON_DEFAULTFONT;
	pVar = cc_FindConsoleVar(&g_ClientConsoleState, "ConsoleFont");
	if(pVar)
		fontID = atoi(pVar->pStringVal);

	hResource = FindResource(NULL, MAKEINTRESOURCE(fontID), "#12345");
	if(!hResource)
	{
		hResource = FindResource(NULL, MAKEINTRESOURCE(CON_DEFAULTFONT), "#12345");
		if(!hResource)
			return FALSE;
	}

	hGlobal = LoadResource(NULL, hResource);
	if(!hGlobal)
		return FALSE;

	pData = LockResource(hGlobal);
	if(!pData)
		return FALSE;

	pStream = streamsim_MemStream();
	if(!pStream)
		return FALSE;

	pStream->Write(pData, SizeofResource(NULL, hResource));
	pStream->SeekTo(0);

	bRet = FALSE;
	pPcx = pcx_Create(pStream);
	if(pPcx)
	{
		hDC = GetDC(pConsole->m_hWnd);
		if(hDC)
		{
			pConsole->m_pFontBitmapData = new D_WORD[pPcx->m_Width * pPcx->m_Height];
			if(pConsole->m_pFontBitmapData)
			{
				charWidth = pPcx->m_Width >> 4;
				charHeight = pPcx->m_Height >> 4;

				pConsole->m_FontPitch = charWidth << 9;
				pConsole->m_LineHeight = pConsole->m_FontHeight = (D_WORD)charHeight;

				offset = 0;
				for(i=0; i < CON_NUMCHARS; i++)
				{
					pConsole->m_CharWidths[i] = (D_WORD)charWidth;
					pConsole->m_CharOffsets[i] = (D_WORD)offset;
					offset += pConsole->m_CharWidths[i];
				}

				// Put the characters in one line.
				pDestBase = pConsole->m_pFontBitmapData;
				for(yChar=0; yChar < 16; yChar++)
				{
					pDest = pDestBase;
					pSrcBase = &pPcx->m_Data[yChar * charHeight * pPcx->m_Pitch];
					for(xChar=0; xChar < 16; xChar++)
					{
						for(y=0; y < charHeight; y++)
						{
							pSrc = &pSrcBase[y * pPcx->m_Pitch];
							pOut = &pDest[(pConsole->m_FontPitch >> 1) * y];
							for(x=0; x < charWidth; x++)
							{
								*pOut = *pSrc;
								++pOut;
								++pSrc;
							}
						}

						pDest += charWidth;
						pSrcBase += charWidth;
					}

					pDestBase += charWidth << 4;
				}

				bRet = TRUE;
			}

			ReleaseDC(pConsole->m_hWnd, hDC);
		}

		pcx_Destroy(pPcx);
	}

	pStream->Release();
	return bRet;
}


// Client 0x415b20.
static void con_InitHistory(CConsole *pConsole)
{
	pConsole->m_nHistory = CON_HISTORYSIZE;
	pConsole->m_iHistory = 0;
	pConsole->m_pHistory = new CConHistoryEntry[CON_HISTORYSIZE];
	memset(pConsole->m_pHistory, 0, sizeof(CConHistoryEntry) * pConsole->m_nHistory);
}


// Client 0x415b80.
void con_SetErrorLog(ErrorLogFn theFunction)
{
	g_Console.m_ErrorLogFn = theFunction;
}


// Client 0x415b90. Puts the previous command of the history in the
// command line.
void con_CycleCommandsBack()
{
	g_Console.m_iHistory--;
	if(g_Console.m_iHistory < 0)
		g_Console.m_iHistory = g_Console.m_nHistory - 1;

	strncpy(g_Console.m_CommandBox.m_CurCommand, g_Console.m_pHistory[g_Console.m_iHistory].m_Text, 256);
}


// Client 0x415bd0. Puts the next command of the history in the command
// line.
void con_CycleCommandsForward()
{
	g_Console.m_iHistory++;
	if(g_Console.m_iHistory >= g_Console.m_nHistory)
		g_Console.m_iHistory = 0;

	strncpy(g_Console.m_CommandBox.m_CurCommand, g_Console.m_pHistory[g_Console.m_iHistory].m_Text, 256);
}


// ------------------------------------------------------------------ //
// Drawing.
// ------------------------------------------------------------------ //

// Client 0x415c20.
void con_Draw()
{
	ClientDE *pClientDE;

	pClientDE = g_pClientMgrWin->m_pClientDE;
	if(!g_Console.m_pFontBitmapData || !g_Console.m_pStruct)
		return;

	if(g_Console.m_hBackground)
	{
		pClientDE->ScaleSurfaceToSurface(pClientDE->GetScreenSurface(), g_Console.m_hBackground,
			&g_Console.m_ScrRect, NULL);
	}
	else
	{
		con_DrawBox(g_Console.m_pStruct, g_Console.m_BackColor, g_Console.m_BorderColor, g_Console.m_ScrRect);
	}

	con_DrawTextLines(&g_Console, g_Console.m_nVisibleLines);
	g_Console.m_CommandBox.Draw();
}


// Client 0x415cc0. Fills the rectangle and draws its border.
// The stack slots of retail need separate variables for the two border
// patterns (top, bottom) and the half pitch.
static void con_DrawBox(RenderStruct *pStruct, CONCOLOR fillColor, CONCOLOR borderColor, DRect rect)
{
	D_WORD *pScreen, *pLine, *pLast;
	DDWORD pitch, linePitch;
	DDWORD width, height, nWords, fillDWord, topDWord, borderDWord, rowBytes, y, fillMod;
	D_WORD wFill, wBorder;

	wFill = CON_CONVERTCOLOR(pStruct, fillColor);
	wBorder = CON_CONVERTCOLOR(pStruct, borderColor);

	if(!pStruct->LockScreen(rect.left, rect.top, rect.right, rect.bottom, (void**)&pScreen, (long*)&pitch))
		return;

	linePitch = pitch >> 1;
	width = rect.right - rect.left;
	height = rect.bottom - rect.top;

	// The top line.
	fillMod = width & 3;
	nWords = width;
	if(fillMod == 0)
	{
		nWords = width >> 1;
		topDWord = wBorder | (wBorder << 16);
		__asm
		{
			mov ecx, nWords
			mov eax, topDWord
			mov edi, pScreen
			repnz stosd
		}
	}
	else
	{
		__asm
		{
			mov ecx, nWords
			mov ax, wBorder
			mov edi, pScreen
			repnz stosw
		}
	}

	// The bottom line.
	nWords = width;
	pLast = &pScreen[(height - 1) * linePitch];
	if(fillMod == 0)
	{
		nWords = width >> 1;
		borderDWord = wBorder | (wBorder << 16);
		__asm
		{
			mov ecx, nWords
			mov eax, borderDWord
			mov edi, pLast
			repnz stosd
		}
	}
	else
	{
		__asm
		{
			mov ecx, nWords
			mov ax, wBorder
			mov edi, pLast
			repnz stosw
		}
	}

	// The lines between: the border at each side, the fill between.
	rowBytes = linePitch * 2;
	pScreen += linePitch;
	for(y=height-2; y > 0; y--)
	{
		pScreen[0] = wBorder;
		pScreen[width-1] = wBorder;

		nWords = width - 2;
		pLine = pScreen + 1;
		if((nWords & 3) == 0)
		{
			nWords >>= 1;
			fillDWord = wFill | (wFill << 16);
			__asm
			{
				mov ecx, nWords
				mov eax, fillDWord
				mov edi, pLine
				repnz stosd
			}
		}
		else
		{
			__asm
			{
				mov ecx, nWords
				mov ax, wFill
				mov edi, pLine
				repnz stosw
			}
		}

		pScreen = (D_WORD*)((DBYTE*)pScreen + rowBytes);
	}

	pStruct->UnlockScreen();
}


// Client 0x415ed0. Draws the last nLines text lines.
static void con_DrawTextLines(CConsole *pConsole, int nLines)
{
	GPOS pos;
	CConTextLine *pLine;
	DRect rect;
	int iLine;

	iLine = 0;
	if(nLines > (int)pConsole->m_TextLines.GetCount())
		nLines = pConsole->m_TextLines.GetCount();

	if(!pConsole->m_pStruct)
		return;

	pos = pConsole->m_TextLines.FindIndex(pConsole->m_TextLines.GetCount() - nLines);
	while(pos)
	{
		pLine = pConsole->m_TextLines.GetNext(pos);

		rect.top = (iLine * pConsole->m_LineHeight) + pConsole->m_ScrRect.top + 5;
		rect.bottom = ((iLine+1) * pConsole->m_LineHeight) + pConsole->m_ScrRect.top + 1;
		rect.left = pConsole->m_ScrRect.left + 8;
		rect.right = pConsole->m_ScrRect.right - 1;

		if((rect.bottom - rect.top) > 0 && (rect.right - rect.left) > 0)
		{
			con_DrawText(pConsole->m_pStruct, pLine->m_Text, &rect, pLine->m_Color, pConsole->m_pFontBitmapData,
				pConsole->m_FontPitch, pConsole->m_CharOffsets, pConsole->m_CharWidths, pConsole->m_FontHeight);
		}

		iLine++;
	}
}


// Client 0x415fe0. Draws the last nLines text lines without the
// console (the console is not down).
void con_DrawTextOnly(int nLines)
{
	if(g_Console.m_pFontBitmapData)
		con_DrawTextLines(&g_Console, nLines);
}


// ------------------------------------------------------------------ //
// Printing.
// ------------------------------------------------------------------ //

// Client 0x416000.
// NEAR: 230 bytes, retail 233: retail keeps pMsg in ebx and
// &pLine->m_pGNext in edi (three saved registers, ours two). Tried:
// RemoveHead, the color stored after the strncpy. Also (cs-near-7):
// &pLine->m_Text[0], the head through GetHeadPosition, a char* copy
// of pMsg. retail's edi is &pLine->m_pGNext (RemoveAt and AddTail).
void con_PrintString(CONCOLOR theColor, int filterLevel, char *pMsg)
{
	CConTextLine *pLine;

	if(filterLevel > g_Console.m_FilterLevel)
		return;

	if(g_Console.m_ErrorLogFn)
		g_Console.m_ErrorLogFn(pMsg);

	if(g_CV_TraceConsole)
	{
		OutputDebugString(pMsg);
		OutputDebugString("\n");
	}

	if(g_Console.m_TextLines.GetCount() > 0)
	{
		// Use the oldest line for the new text.
		pLine = g_Console.m_TextLines.GetHead();
		g_Console.m_TextLines.RemoveAt(pLine);

		pLine->m_Color = theColor;
		strncpy(pLine->m_Text, pMsg, 255);

		g_Console.m_TextLines.AddTail(pLine);
	}
}


// Client 0x4160f0.
void con_Printf(CONCOLOR theColor, int filterLevel, char *pMsg, ...)
{
	va_list marker;
	char msg[500];

	if(filterLevel > g_Console.m_FilterLevel)
		return;

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	con_PrintString(theColor, filterLevel, msg);
}


// Client 0x416140.
void con_WhitePrintf(char *pMsg, ...)
{
	va_list marker;
	char msg[500];

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	con_PrintString(CONRGB(255, 255, 255), 0, msg);
}


// Client 0x416180.
void con_OnKeyPress(char key)
{
	if(key == VK_RETURN)
	{
		if(g_Console.m_CommandBox.m_CurCommand[0])
		{
			con_PrintString(g_Console.m_CommandBox.m_TextColor, 0, g_Console.m_CommandBox.m_CurCommand);
			con_AddHistory(&g_Console, g_Console.m_CommandBox.m_CurCommand);

			if(g_Console.m_CommandHandler)
				g_Console.m_CommandHandler(g_Console.m_CommandBox.m_CurCommand);

			g_Console.m_CommandBox.m_CurCommand[0] = 0;
		}
	}
	else
	{
		g_Console.m_CommandBox.AddChar(key);
	}
}


// Client 0x4161e0.
static void con_AddHistory(CConsole *pConsole, char *pCommand)
{
	if(pConsole->m_pHistory)
	{
		strncpy(pConsole->m_pHistory[pConsole->m_iHistory].m_Text, pCommand, 256);

		pConsole->m_iHistory++;
		if(pConsole->m_iHistory >= pConsole->m_nHistory)
			pConsole->m_iHistory = 0;
	}
}
