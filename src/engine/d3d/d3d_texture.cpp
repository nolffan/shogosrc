// d3d_texture.cpp -- pixel formats, palettes and textures.
//
// d3d.ren 0x10016be0 .. 0x1001a0c0: 30 functions (with the initializer).
//
// The texture formats of the device (EnumTextureFormats, the selection of
// the formats), the palettes, the upload of the mipmaps, the RTextures,
// the lightmap textures, BindTexture, UnbindTexture, ReleaseTexture and
// SetMasterTexture. The initializer 0x1001a020 is the last function.
// 0x1001a0c0 is after the initializer, so it is in the next file
// (drawgouraud.cpp).
//
// Flags: /Qip /O2 (the register entries and the inlined strcat).
//
// Related source: PH d3d_texture.cpp
//
// Functions (retail address, size, name, status):
//   0x10016be0    80  d3d_AddFlagString           same
//   0x10016c30   560  d3d_GetPFFlagString         same
//   0x10016e60   160  d3d_PrintTextureFormat      same
//   0x10016f00   256  d3d_GetShift                same
//   0x10017000   592  d3d_EnumTextureFormatsCB    same
//   0x10017250   176  d3d_FindAlphaFormat         same
//   0x10017300   176  d3d_FindInterfaceFormat     same
//   0x100173b0   384  d3d_FindNormalFormat        same
//   0x10017530   176  d3d_FindLightmapFormat      same
//   0x100175e0  1120  d3d_GetPaletteData          NEAR
//   0x10017a40   112  d3d_FreePaletteData         same
//   0x10017ab0  1872  d3d_UploadTexture           NEAR
//   0x10018200   960  d3d_CreateTextureSurface    NEAR
//   0x100185c0  1152  d3d_CreateRTexture          NEAR
//   0x10018a40  1232  d3d_CreateLMTextures        NEAR
//   0x10018f10   368  d3d_TermTextureData         same
//   0x10019080   848  d3d_FreeTextures            same
//   0x100193d0   240  d3d_FreeTexture             same
//   0x100194c0    32  d3d_ClearUploadCounts       same
//   0x100194e0   160  d3d_PrintUploadCounts       same
//   0x10019580   272  d3d_ListTextureFormats      same
//   0x10019690   160  d3d_SetTexture              NEAR
//   0x10019730   864  d3d_UpdateLightmap          NEAR
//   0x10019a90    48  d3d_GetTextureFullbrite     same
//   0x10019ac0    32  d3d_BindTexture (0x5c)      same
//   0x10019ae0   240  d3d_UnbindTexture (0x60)    same
//   0x10019bd0    64  d3d_ReleaseTexture (0x64)   same
//   0x10019c10   112  d3d_SetMasterTexture (0x68)
//   0x10019c80   928  d3d_SelectTextureFormats
//   0x1001a020   160  dynamic initializer         NEAR


// Includes...

#include <string.h>
#include "d3d_state.h"
#define ASSERT(x)		// struct_bank.h needs it.
#include "../lib/StdLith/struct_bank.h"


// Defines...

// The texture format groups (TF_, g_TextureFormats) are in d3d_state.h.

#define NUM_TEXTURE_SIZES	7
#define NUM_LM_SIZES		3


// Structures...

// A texture format that the device can use (0x9c bytes).
struct TextureFormat
{
	DLink			m_Link;				// 0x00 (in g_TextureFormatList)
	DDPIXELFORMAT	m_PF;				// 0x0c
	DWORD			m_nRBits;			// 0x2c
	DWORD			m_nGBits;			// 0x30
	DWORD			m_nBBits;			// 0x34
	DWORD			m_nABits;			// 0x38
	DWORD			m_8888Shifts[4][2];	// 0x3c (right, left)
	DWORD			m_565Shifts[3][2];	// 0x5c
	DWORD			m_555Shifts[3][2];	// 0x74
	WORD			m_Masks[4];			// 0x8c
	DWORD			m_b1555;			// 0x94
	DWORD			m_b565;				// 0x98
};

// What a texture format must have to be selected (0x18 bytes).
struct FormatSpec
{
	DWORD			m_nRBits;
	DWORD			m_nGBits;
	DWORD			m_nBBits;
	DWORD			m_nABits;			// Not compared.
	DWORD			m_FlagsOn;			// One of these flags must be set.
	DWORD			m_FlagsOff;			// None of these flags must be set.
};


// The palette of a palettized texture (0x414 bytes).
struct PaletteData
{
	WORD					m_Colors[2][256];	// 0x000 (without, with the alpha bits)
	LPDIRECTDRAWPALETTE		m_pDDPalette;		// 0x400
	DLink					m_Link;				// 0x404 (in g_PaletteList)
	void					*m_pSharedTexture;	// 0x410
};


// The engine's texture (SharedTexture), as this file uses it.
struct SharedTexture
{
	DWORD			m_Unknown00[2];		// 0x00
	RTexture		*m_pRTexture;		// 0x08
	PaletteData		*m_pPaletteData;	// 0x0c (GetTextureRenderData)
};

// One mipmap of the engine's texture data (0x14 bytes).
struct TextureMip
{
	DWORD			m_Width;			// 0x00
	DWORD			m_Height;			// 0x04
	long			m_Pitch;			// 0x08 (?)
	BYTE			*m_Data;			// 0x0c
	BYTE			*m_AlphaData;		// 0x10 (?)
};

// The engine's texture data (GetTexture returns it), as this file uses it.
struct TextureData
{
	BYTE			m_Unknown00[0x10];	// 0x00
	WORD			m_nMipmaps;			// 0x10
	WORD			m_Pad12;			// 0x12
	DWORD			m_Flags;			// 0x14 (TD_ flags)
	DWORD			m_Unknown18;		// 0x18
	BYTE			m_Group;			// 0x1c (index of the GroupOffset console variables)
	BYTE			m_nMipsWanted;		// 0x1d (0: 4)
	BYTE			m_Unknown1E[0x38 - 0x1e];
	void			*m_pSharedTexture;	// 0x38
	DWORD			m_Unknown3C[2];		// 0x3c
	DWORD			m_Flags44;			// 0x44 (?)
	TextureMip		m_Mips[4];			// 0x48
};

// TextureData m_Flags.
#define TD_FULLBRITE	1		// The texture has fullbrite colors.
#define TD_ALPHA		2		// The texture has alpha.
#define TD_NOPALETTE	0x20	// Do not use the master palette.

// What d3d_CreateTextureSurface makes (the first fields of an RTexture).
struct TextureSurfaceInfo
{
	float					m_fInvWidth;		// 0x00
	float					m_fInvHeight;		// 0x04
	LPDIRECT3DTEXTURE2		m_pD3DTexture;		// 0x08
	LPDIRECTDRAWSURFACE4	m_pSurface;			// 0x0c
	DWORD					m_MemoryUse;		// 0x10
	WORD					m_FrameCode;		// 0x14
	WORD					m_Pad16;			// 0x16
	DWORD					m_Unknown18;		// 0x18
};

// The lightmap surface of a polygon (lmworld.cpp), as this file uses it.
struct LMTexture
{
	BYTE					m_Pad00[0x10];
	LPDIRECTDRAWSURFACE4	m_pSurface;			// 0x10 (the lightmap with the static lights)
};

// A world polygon with a lightmap (lmworld.cpp), as this file uses it.
struct LMWorldPoly
{
	BYTE					m_Pad00[0x2c];
	LMTexture				*m_pLMTexture;		// 0x2c
	BYTE					m_LMX;				// 0x30 (the rectangle in m_pLMTexture)
	BYTE					m_LMY;				// 0x31
	BYTE					m_LMWidth;			// 0x32
	BYTE					m_LMHeight;			// 0x33
};

// The scene description of the engine, as this file uses it.
struct SceneDesc
{
	long					m_DrawMode;			// 0x00
	DWORD					*m_pTicks[6];		// 0x04
};

// Adds the ticks from its construction to its destruction to a count.
class CountAdder
{
public:
					CountAdder(DWORD *pCount)
					{
						m_pCount = pCount;
						cnt_StartCounter(&m_Counter);
					}

					~CountAdder()
					{
						*m_pCount += cnt_EndCounter(&m_Counter);
					}

	CBaseCounter	m_Counter;
	DWORD			*m_pCount;
};

// RenderStruct GetTexture, as d3d_SetTexture calls it.
typedef void* (*GetTextureFn)(void *pTexture, DWORD *pUnknown);

// RTexture m_Flags.
#define RT_KEEP			1		// UnbindTexture does not free it.


// Defined in other files (to headers at integration)

#include "common_draw.h"


struct LMPoly;
BOOL	lm_AddDynamicLights(LMPoly *pPoly, WORD *pSrc, long srcPitch,
	DWORD width, DWORD height, WORD *pDest, long destPitch);	// 0x1002a3d0 (lightmap.cpp)
void	lm_InitClampTable();									// 0x1002ab70 (lightmap.cpp)


// Globals...

// .data
DWORD				g_TextureSizes[NUM_TEXTURE_SIZES] = {4, 8, 16, 32, 64, 128, 256};	// 0x10041920
DECLARE_DLINK(g_TextureFormatList);		// 0x1004193c
DECLARE_DLIST(g_PaletteList);			// 0x10041948
DECLARE_DLINK(g_TextureList);			// 0x10041958
DWORD				g_LMSizes[NUM_LM_SIZES] = {4, 8, 16};						// 0x10041964
float				g_LMInvSizes[NUM_LM_SIZES] = {0.25f, 0.125f, 0.0625f};		// 0x10041970
DWORD				g_LMCounts[NUM_LM_SIZES] = {125, 72, 24};					// 0x1004197c

// .bss (in the reverse order of the addresses: the linker reverses them)
DWORD				g_UploadCounts[NUM_TEXTURE_SIZES][NUM_TEXTURE_SIZES];	// 0x10046540
TextureFormat		*g_TextureFormats[NUM_TF];			// 0x1004652c
PaletteData			*g_pMasterPalette;					// 0x10046528 (?)
RTexture			*g_pCurTexture[2];					// 0x10046520
float				g_TextureScale[2][2];				// 0x10046510
StructBank			g_RTextureBank;						// 0x100464f4
DLink				g_LMTextureLists[NUM_LM_SIZES];		// 0x100464d0 (?)
RTexture			*g_pLMTextures[NUM_LM_SIZES];		// 0x100464c4 (?)
char				g_FlagString[140];					// 0x10046438
// The next three are static (see d3d_SelectTextureFormats). Thus icl puts
// them below g_TexObjUnknown in .bss, not between g_PaletteRemap and
// g_FlagString as in retail. Also the g_TexObj variables are not at
// their retail addresses (retail puts them above g_UploadCounts).
static DWORD		g_HDToSysTicks;						// 0x10046434 (?)
static DWORD		g_bTexturesInitted;					// 0x10046430 (?)
static DWORD		g_SysToVidTicks;					// 0x1004642c (?)
BYTE				g_PaletteRemap[256];				// 0x1004632c (?)
DWORD				g_bRemapPalette;					// 0x10046328 (g_PaletteRemap maps the colors of the next texture)
BYTE				g_SizeIndex[257];					// 0x10046224 (?)
DWORD				g_bUseMasterPalette;				// 0x10046220 (the next texture uses the master palette)


// Functions...

static void d3d_FreeTexture(RTexture *pTexture, BOOL bForce);


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_AddFlagString   [0x10016be0]
//
//	PURPOSE:	Adds a flag name and a space to pStr.
// ----------------------------------------------------------------------- //

static char* d3d_AddFlagString(char *pStr, char *pFlag)
{
	strcat(pStr, pFlag);
	strcat(pStr, " ");
	return(pStr + strlen(pStr));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetPFFlagString   [0x10016c30]
//
//	PURPOSE:	Returns the name of the first DDPF_ flag that is set.
// ----------------------------------------------------------------------- //

static char* d3d_GetPFFlagString(DWORD flags)
{
	char *pCur;

	g_FlagString[0] = 0;
	pCur = g_FlagString;

	if(flags & DDPF_ALPHA)
		pCur = d3d_AddFlagString(pCur, "DDPF_ALPHA");
	else if(flags & DDPF_ALPHAPIXELS)
		pCur = d3d_AddFlagString(pCur, "DDPF_ALPHAPIXELS");
	else if(flags & DDPF_ALPHAPREMULT)
		pCur = d3d_AddFlagString(pCur, "DDPF_ALPHAPREMULT");
	else if(flags & DDPF_BUMPLUMINANCE)
		pCur = d3d_AddFlagString(pCur, "DDPF_BUMPLUMINANCE");
	else if(flags & DDPF_BUMPDUDV)
		pCur = d3d_AddFlagString(pCur, "DDPF_BUMPDUDV");
	else if(flags & DDPF_COMPRESSED)
		pCur = d3d_AddFlagString(pCur, "DDPF_COMPRESSED");
	else if(flags & DDPF_FOURCC)
		pCur = d3d_AddFlagString(pCur, "DDPF_FOURCC");
	else if(flags & DDPF_LUMINANCE)
		pCur = d3d_AddFlagString(pCur, "DDPF_LUMINANCE");
	else if(flags & DDPF_PALETTEINDEXED1)
		pCur = d3d_AddFlagString(pCur, "DDPF_PALETTEINDEXED1");
	else if(flags & DDPF_PALETTEINDEXED2)
		pCur = d3d_AddFlagString(pCur, "DDPF_PALETTEINDEXED2");
	else if(flags & DDPF_PALETTEINDEXED4)
		pCur = d3d_AddFlagString(pCur, "DDPF_PALETTEINDEXED4");
	else if(flags & DDPF_PALETTEINDEXED8)
		pCur = d3d_AddFlagString(pCur, "DDPF_PALETTEINDEXED8");
	else if(flags & DDPF_PALETTEINDEXEDTO8)
		pCur = d3d_AddFlagString(pCur, "DDPF_PALETTEINDEXEDTO8");
	else if(flags & DDPF_RGB)
		pCur = d3d_AddFlagString(pCur, "DDPF_RGB");
	else if(flags & DDPF_RGBTOYUV)
		pCur = d3d_AddFlagString(pCur, "DDPF_RGBTOYUV");
	else if(flags & DDPF_STENCILBUFFER)
		pCur = d3d_AddFlagString(pCur, "DDPF_STENCILBUFFER");
	else if(flags & DDPF_ZBUFFER)
		pCur = d3d_AddFlagString(pCur, "DDPF_ZBUFFER");
	else if(flags & DDPF_ZPIXELS)
		pCur = d3d_AddFlagString(pCur, "DDPF_ZPIXELS");
	else
		pCur = d3d_AddFlagString(pCur, "UNKNOWN");

	return(g_FlagString);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_PrintTextureFormat   [0x10016e60]
// ----------------------------------------------------------------------- //

static void d3d_PrintTextureFormat(char *pPrefix, TextureFormat *pFormat)
{
	if(!pFormat)
	{
		g_pStruct->ConsolePrint("%sNONE", pPrefix);
		return;
	}

	g_pStruct->ConsolePrint("%s%s - %d bits (%d %d %d %d) (%x %x %x %x)", pPrefix,
		d3d_GetPFFlagString(pFormat->m_PF.dwFlags), pFormat->m_PF.dwRGBBitCount,
		pFormat->m_nRBits, pFormat->m_nGBits, pFormat->m_nBBits, pFormat->m_nABits,
		pFormat->m_PF.dwRBitMask, pFormat->m_PF.dwGBitMask, pFormat->m_PF.dwBBitMask,
		pFormat->m_PF.dwRGBAlphaBitMask);
}


static void d3d_GetMaskRange(DWORD mask, DWORD *pEnd, DWORD *pStart)
{
	DWORD i, bit;

	*pStart = 0;
	bit = 1;
	for(i=0; i < 32; i++)
	{
		if(bit & mask)
			break;

		bit <<= 1;
		(*pStart)++;
	}

	*pEnd = *pStart;
	for(i=0; i < 32; i++)
	{
		if(!(bit & mask))
			break;

		bit <<= 1;
		(*pEnd)++;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetShift   [0x10016f00]
//
//	PURPOSE:	Gets the shifts that move the bits of srcMask to the bits
//				of destMask.
// ----------------------------------------------------------------------- //

static void d3d_GetShift(DWORD srcMask, DWORD destMask, DWORD *pRight, DWORD *pLeft)
{
	DWORD srcStart, srcEnd, destStart, destEnd;

	d3d_GetMaskRange(srcMask, &srcEnd, &srcStart);
	d3d_GetMaskRange(destMask, &destEnd, &destStart);

	if(srcEnd > destEnd)
	{
		*pRight = srcEnd - destEnd;
		*pLeft = 0;
	}
	else
	{
		*pRight = 0;
		*pLeft = destEnd - srcEnd;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_EnumTextureFormatsCB   [0x10017000]
// ----------------------------------------------------------------------- //

HRESULT CALLBACK d3d_EnumTextureFormatsCB(LPDDPIXELFORMAT pPF, LPVOID pUser)
{
	TextureFormat *pFormat;

	pFormat = (TextureFormat*)dalloc(sizeof(TextureFormat));
	if(pFormat)
	{
		pFormat->m_PF = *pPF;

		pFormat->m_nRBits = (WORD)CountBits(pPF->dwRBitMask);
		pFormat->m_nGBits = (WORD)CountBits(pPF->dwGBitMask);
		pFormat->m_nBBits = (WORD)CountBits(pPF->dwBBitMask);
		pFormat->m_nABits = (WORD)CountBits(pPF->dwRGBAlphaBitMask);

		d3d_GetShift(0xFF, pPF->dwRBitMask, &pFormat->m_8888Shifts[0][0], &pFormat->m_8888Shifts[0][1]);
		d3d_GetShift(0xFF, pPF->dwGBitMask, &pFormat->m_8888Shifts[1][0], &pFormat->m_8888Shifts[1][1]);
		d3d_GetShift(0xFF, pPF->dwBBitMask, &pFormat->m_8888Shifts[2][0], &pFormat->m_8888Shifts[2][1]);
		d3d_GetShift(0xFF, pPF->dwRGBAlphaBitMask, &pFormat->m_8888Shifts[3][0], &pFormat->m_8888Shifts[3][1]);

		d3d_GetShift(0xF800, pPF->dwRBitMask, &pFormat->m_565Shifts[0][0], &pFormat->m_565Shifts[0][1]);
		d3d_GetShift(0x07E0, pPF->dwGBitMask, &pFormat->m_565Shifts[1][0], &pFormat->m_565Shifts[1][1]);
		d3d_GetShift(0x001F, pPF->dwBBitMask, &pFormat->m_565Shifts[2][0], &pFormat->m_565Shifts[2][1]);

		d3d_GetShift(0x7C00, pPF->dwRBitMask, &pFormat->m_555Shifts[0][0], &pFormat->m_555Shifts[0][1]);
		d3d_GetShift(0x03E0, pPF->dwGBitMask, &pFormat->m_555Shifts[1][0], &pFormat->m_555Shifts[1][1]);
		d3d_GetShift(0x001F, pPF->dwBBitMask, &pFormat->m_555Shifts[2][0], &pFormat->m_555Shifts[2][1]);

		pFormat->m_Masks[0] = (WORD)pPF->dwRBitMask;
		pFormat->m_Masks[1] = (WORD)pPF->dwGBitMask;
		pFormat->m_Masks[2] = (WORD)pPF->dwBBitMask;
		pFormat->m_Masks[3] = (WORD)pPF->dwRGBAlphaBitMask;

		if(pPF->dwRBitMask == 0x7C00 && pPF->dwGBitMask == 0x3E0 &&
			pPF->dwBBitMask == 0x1F && pPF->dwRGBAlphaBitMask == 0x8000)
		{
			pFormat->m_b1555 = TRUE;
		}
		else
		{
			pFormat->m_b1555 = FALSE;
		}

		if(pPF->dwRBitMask == 0xF800 && pPF->dwGBitMask == 0x7E0 &&
			pPF->dwBBitMask == 0x1F && pPF->dwRGBAlphaBitMask == 0)
		{
			pFormat->m_b565 = TRUE;
		}
		else
		{
			pFormat->m_b565 = FALSE;
		}

		pFormat->m_Link.m_pData = pFormat;
		dl_Insert(&g_TextureFormatList, &pFormat->m_Link);
	}

	return(DDENUMRET_OK);
}


// Returns the first 16-bit format that fits one of the specs (in order).
static inline TextureFormat* d3d_FindFormat(FormatSpec *pSpecs, DWORD nSpecs)
{
	DWORD i;
	DLink *pCur;
	TextureFormat *pFormat;

	for(i=0; i < nSpecs; i++)
	{
		for(pCur=g_TextureFormatList.m_pNext; pCur != &g_TextureFormatList; pCur=pCur->m_pNext)
		{
			pFormat = (TextureFormat*)pCur->m_pData;

			if(pFormat->m_PF.dwRGBBitCount == 16 &&
				pFormat->m_nRBits == pSpecs[i].m_nRBits &&
				pFormat->m_nGBits == pSpecs[i].m_nGBits &&
				pFormat->m_nBBits == pSpecs[i].m_nBBits &&
				(pFormat->m_PF.dwFlags & pSpecs[i].m_FlagsOn) &&
				!(pFormat->m_PF.dwFlags & pSpecs[i].m_FlagsOff))
			{
				return(pFormat);
			}
		}
	}

	return(NULL);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FindAlphaFormat   [0x10017250]
// ----------------------------------------------------------------------- //

static TextureFormat* d3d_FindAlphaFormat()
{
	FormatSpec specs[3] =
	{
		{4, 4, 4, 4, DDPF_ALPHAPIXELS, DDPF_LUMINANCE},
		{5, 5, 5, 1, DDPF_ALPHAPIXELS, DDPF_LUMINANCE},
		{8, 3, 3, 2, DDPF_ALPHAPIXELS, DDPF_LUMINANCE}
	};

	return(d3d_FindFormat(specs, 3));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FindInterfaceFormat   [0x10017300]
// ----------------------------------------------------------------------- //

static TextureFormat* d3d_FindInterfaceFormat()
{
	FormatSpec specs[3] =
	{
		{5, 5, 5, 1, DDPF_ALPHAPIXELS, DDPF_LUMINANCE|DDPF_PALETTEINDEXED8},
		{4, 4, 4, 4, DDPF_ALPHAPIXELS, DDPF_LUMINANCE|DDPF_PALETTEINDEXED8},
		{8, 3, 3, 2, DDPF_ALPHAPIXELS, DDPF_LUMINANCE|DDPF_PALETTEINDEXED8}
	};

	return(d3d_FindFormat(specs, 3));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FindNormalFormat   [0x100173b0]
// ----------------------------------------------------------------------- //

static TextureFormat* d3d_FindNormalFormat()
{
	FormatSpec specs[4] =
	{
		{5, 5, 5, 1, DDPF_ALPHAPIXELS, DDPF_LUMINANCE},
		{5, 6, 5, 0, DDPF_RGB, DDPF_LUMINANCE},
		{4, 4, 4, 4, DDPF_ALPHAPIXELS, DDPF_LUMINANCE},
		{8, 3, 3, 2, DDPF_ALPHAPIXELS, DDPF_LUMINANCE}
	};
	FormatSpec powerVRSpecs[2] =
	{
		{5, 5, 5, 0, DDPF_RGB, DDPF_FOURCC},
		{4, 4, 4, 1, DDPF_LUMINANCE, 0}
	};

	if(g_bPowerVR)
		return(d3d_FindFormat(powerVRSpecs, 2));
	else
		return(d3d_FindFormat(specs, 4));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FindLightmapFormat   [0x10017530]
// ----------------------------------------------------------------------- //

static TextureFormat* d3d_FindLightmapFormat()
{
	FormatSpec specs[4] =
	{
		{5, 6, 5, 0, DDPF_RGB, DDPF_LUMINANCE},
		{5, 5, 5, 1, DDPF_ALPHAPIXELS, DDPF_LUMINANCE},
		{4, 4, 4, 4, DDPF_ALPHAPIXELS, DDPF_LUMINANCE},
		{8, 3, 3, 2, DDPF_ALPHAPIXELS, DDPF_LUMINANCE}
	};

	return(d3d_FindFormat(specs, 4));
}


// One color of the engine's texture palette (4 bytes).
struct PaletteColor
{
	BYTE	a, r, g, b;
};

// Round to the nearest integer in the mode of the FPU.
inline long RoundF(float f)
{
	long n;
	__asm fld f
	__asm fistp n
	return n;
}


// RoundF, but the result is a WORD. The DirectDraw palette loop of
// d3d_GetPaletteData uses it: then icl compares the WORD without the
// extra "and eax,0xffff" (as retail). The 16-bit loop uses RoundF.
inline WORD RoundW(float f)
{
	long n;
	__asm fld f
	__asm fistp n
	return (WORD)n;
}

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetPaletteData   [0x100175e0]
//
//	PURPOSE:	Returns the palette data of a texture. Makes it if the
//				texture does not have it. If bCreateDDPalette is TRUE, it
//				also makes the DirectDraw palette.
// ----------------------------------------------------------------------- //

// Blood II: identical (the forms under BLOOD2). The notes below are for
// Shogo.
// NEAR: same size (1112 bytes), 4 small blocks. Only the zero of peFlags
// differs: here icl uses one "xor ecx,ecx" for peFlags and for the high
// word of the next fild, and stores peFlags after peGreen. Retail stores
// peFlags with "xor dl,dl" at the end of the loop. Tried: peFlags at the
// end, first, before or after each color (at the end or first, icl keeps
// the zero in bh for all of the loop and the registers change).
// The "if" around the palette part and RoundW give the retail block
// order and registers (pPalette in edi, i in ebx).
PaletteData* d3d_GetPaletteData(void *pTexture, BOOL bCreateDDPalette)
{
	PaletteData *pData;
	PaletteColor *pPalette, *pCur;
	TextureFormat *pFormat;
	DWORD i, j;
#ifdef BLOOD2
	WORD rAdd, gAdd, bAdd, wAlpha;
#else
	WORD rAdd, gAdd, bAdd;
#endif
	WORD r, g, b;
	WORD rBits, gBits, bBits;
	WORD *pColor;
	WORD val;
	PALETTEENTRY entries[256];

	pData = (PaletteData*)g_pStruct->GetTextureRenderData(pTexture);
	if(!pData)
	{
		pPalette = (PaletteColor*)g_pStruct->GetTextureRect(pTexture);
		if(!pPalette)
			return(NULL);

		pData = (PaletteData*)dalloc(sizeof(PaletteData));
		if(!pData)
			return(NULL);

		pData->m_Link.m_pData = pData;
		pData->m_pSharedTexture = pTexture;
		pData->m_pDDPalette = NULL;
		dl_Insert(&g_PaletteList.m_Head, &pData->m_Link);
		g_PaletteList.m_nElements++;

		for(i=0; i < 2; i++)
		{
			pFormat = g_TextureFormats[i];

			rAdd = (WORD)(1 << (pFormat->m_nRBits - 1));
			gAdd = (WORD)(1 << (pFormat->m_nGBits - 1));
			bAdd = (WORD)(1 << (pFormat->m_nBBits - 1));

			pColor = pData->m_Colors[i];
			pCur = pPalette;
			for(j=0; j < 256; j++)
			{
				r = (WORD)RoundF((float)((WORD)pCur->r + rAdd) * g_CV_ColorScale);
				if(r > 255)
					r = 255;
				rBits = (WORD)(((r >> pFormat->m_8888Shifts[0][0]) << pFormat->m_8888Shifts[0][1]) & pFormat->m_Masks[0]);

				g = (WORD)RoundF((float)((WORD)pCur->g + gAdd) * g_CV_ColorScale);
				if(g > 255)
					g = 255;
				gBits = (WORD)(((g >> pFormat->m_8888Shifts[1][0]) << pFormat->m_8888Shifts[1][1]) & pFormat->m_Masks[1]);

				b = (WORD)RoundF((float)((WORD)pCur->b + bAdd) * g_CV_ColorScale);
				if(b > 255)
					b = 255;
				bBits = (WORD)(((b >> pFormat->m_8888Shifts[2][0]) << pFormat->m_8888Shifts[2][1]) & pFormat->m_Masks[2]);

				*pColor++ = rBits | gBits | bBits;

				pCur++;
			}

			// The last colors are the transparent ones.
#ifdef BLOOD2
			wAlpha = (WORD)pFormat->m_PF.dwRGBAlphaBitMask;
#endif
			for(j=246; j < 256; j++)
			{
#ifdef BLOOD2
				pData->m_Colors[i][j] |= wAlpha;
#else
				pData->m_Colors[i][j] |= (WORD)pFormat->m_PF.dwRGBAlphaBitMask;
#endif
			}
		}

		g_pStruct->SetTextureRenderData(pTexture, pData);
	}

	if(bCreateDDPalette && !pData->m_pDDPalette)
	{
		pPalette = (PaletteColor*)g_pStruct->GetTextureRect(pTexture);
		if(!pPalette)
			return(NULL);

#ifdef BLOOD2
		for(i=0; i < 256; i++)
		{
			val = RoundW((float)(DWORD)pPalette[i].r * g_CV_ColorScale);
			entries[i].peRed = (BYTE)(val > 255 ? 255 : val);
			val = RoundW((float)(DWORD)pPalette[i].g * g_CV_ColorScale);
			entries[i].peGreen = (BYTE)(val > 255 ? 255 : val);
			val = RoundW((float)(DWORD)pPalette[i].b * g_CV_ColorScale);
			entries[i].peBlue = (BYTE)(val > 255 ? 255 : val);
			entries[i].peFlags = 0;
		}
#else
		for(i=0; i < 256; i++)
		{
			val = RoundW((float)(DWORD)pPalette[i].r * g_CV_ColorScale);
			if(val > 255)
				val = 255;
			entries[i].peRed = (BYTE)val;

			val = RoundW((float)(DWORD)pPalette[i].g * g_CV_ColorScale);
			if(val > 255)
				val = 255;
			entries[i].peGreen = (BYTE)val;
			entries[i].peFlags = 0;

			val = RoundW((float)(DWORD)pPalette[i].b * g_CV_ColorScale);
			if(val > 255)
				val = 255;
			entries[i].peBlue = (BYTE)val;
		}
#endif

		// RETAIL BUG: If CreatePalette fails, the palette data stays on
		// the texture and in g_PaletteList, but this returns NULL.
		if(g_pDirectDraw->CreatePalette(DDPCAPS_8BIT|DDPCAPS_ALLOW256, entries, &pData->m_pDDPalette, NULL) != DD_OK)
			return(NULL);
	}

	return(pData);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FreePaletteData   [0x10017a40]
// ----------------------------------------------------------------------- //

static void d3d_FreePaletteData(PaletteData *pData)
{
	// RETAIL BUG: This does not decrement g_PaletteList.m_nElements.
	dl_Remove(&pData->m_Link);
#ifdef LITHTECH_MODERN
	g_PaletteList.m_nElements--;
#endif

	if(pData->m_pDDPalette)
		pData->m_pDDPalette->Release();

	if(pData->m_pSharedTexture)
		g_pStruct->SetTextureRenderData(pData->m_pSharedTexture, NULL);

	dfree(pData);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_UploadTexture   [0x10017ab0]
//
//	PURPOSE:	Copies the mipmaps of a texture to its surface.
// ----------------------------------------------------------------------- //

// Converts 8-bit pixels to 16-bit pixels with a palette of 16-bit colors.
// Write "loopnz", not "loopne": the icl 2.4 inline assembler encodes
// "loopne" as loope (0xe1). Retail has loopne (0xe0).
#ifdef BLOOD2
inline void d3d_Convert8To16(DWORD width, DWORD height, WORD *pDest, DWORD pitch,
	BYTE *pSrc, WORD *pColors)
{
	DWORD destAdd;

	__asm
	{
			mov		eax, width
			and		eax, 3
			jz		Aligned
			mov		edi, pDest
			mov		esi, pSrc
			mov		ecx, pitch
			sub		ecx, width
			mov		destAdd, ecx
			shl		destAdd, 1
			xor		ebx, ebx

			mov		edx, pColors
		YLoop1:
			mov		ecx, width

		XLoop1:
			mov		ebx, 0
			mov		bl, [esi]
			inc		esi
			shl		ebx, 1
			mov		ax, [edx+ebx]
			stosw
			loopnz	XLoop1

			add		edi, destAdd
			dec		height
			jne		YLoop1
			jmp		Done

		Aligned:
			mov		edi, pDest
			mov		esi, pSrc
			mov		ecx, pitch
			sub		ecx, width
			mov		destAdd, ecx
			shl		destAdd, 1
			xor		ebx, ebx
			xor		edx, edx
			shr		width, 2

		YLoop2:
			mov		ecx, width
			push	ebp
			mov		ebp, pColors

		XLoop2:
			mov		ebx, [esi]
			mov		dl, bh
			inc		esi
			mov		ax, [ebp+edx*2]
			shl		eax, 16
			mov		dl, bl
			inc		esi
			mov		ax, [ebp+edx*2]
			stosd
			shr		ebx, 16
			mov		dl, bh
			inc		esi
			mov		ax, [ebp+edx*2]
			shl		eax, 16
			mov		dl, bl
			inc		esi
			mov		ax, [ebp+edx*2]
			stosd
			loopnz	XLoop2

			pop		ebp
			add		edi, destAdd
			dec		height
			jne		YLoop2
		Done:
	}
}
#else
inline void d3d_Convert8To16(DWORD width, DWORD height, WORD *pDest, DWORD pitch,
	BYTE *pSrc, WORD *pColors)
{
	DWORD destAdd;

	if(width & 3)
	{
		__asm
		{
			mov		edi, pDest
			mov		esi, pSrc
			mov		ecx, pitch
			sub		ecx, width
			mov		destAdd, ecx
			shl		destAdd, 1
			xor		ebx, ebx

		YLoop1:
			mov		edx, pColors
			mov		ecx, width

		XLoop1:
			mov		ebx, 0
			mov		bl, [esi]
			inc		esi
			shl		ebx, 1
			mov		ax, [edx+ebx]
			stosw
			loopnz	XLoop1

			add		edi, destAdd
			dec		height
			jne		YLoop1
		}
	}
	else
	{
		__asm
		{
			mov		edi, pDest
			mov		esi, pSrc
			mov		ecx, pitch
			sub		ecx, width
			mov		destAdd, ecx
			shl		destAdd, 1
			xor		ebx, ebx
			xor		edx, edx
			shr		width, 2

		YLoop2:
			mov		ecx, width
			push	ebp
			mov		ebp, pColors

		XLoop2:
			mov		ebx, [esi]
			mov		dl, bh
			inc		esi
			mov		ax, [ebp+edx*2]
			shl		eax, 16
			mov		dl, bl
			inc		esi
			mov		ax, [ebp+edx*2]
			stosd
			shr		ebx, 16
			mov		dl, bh
			inc		esi
			mov		ax, [ebp+edx*2]
			shl		eax, 16
			mov		dl, bl
			inc		esi
			mov		ax, [ebp+edx*2]
			stosd
			loopnz	XLoop2

			pop		ebp
			add		edi, destAdd
			dec		height
			jne		YLoop2
		}
	}
}
#endif // BLOOD2

// Blood II: identical (the forms under BLOOD2). The notes below are for
// Shogo.
// NEAR: same size and instruction count; other registers and a
// smaller frame (0x158, retail 0x160).
#ifdef BLOOD2
static BOOL d3d_UploadTexture(TextureData *pData, LPDIRECTDRAWSURFACE4 pSurface,
	DWORD iFormat, DWORD startMip, DWORD nMips)
{
	CBaseCounter counter;
	TextureFormat *pFormat;
	PaletteData *pPalData;
	DDSURFACEDESC2 desc;
	DDSCAPS2 caps;
	LPDIRECTDRAWSURFACE4 pCur;
	TextureMip *pMip;
	DWORD w, h, width, height, mipWidth, mipHeight;
	DWORD iMip, i, nTilesX, nTilesY, count, ticks;
	DWORD sizeIndexX, sizeIndexY;
	long pitch;
	WORD *pDest, *pDestEnd, *pTileSrc, *pTileDest, *pTileEnd;
	BYTE *pAlpha, *pCurAlpha, *pSrc, *pSrcByte, *pDestByte, *pDestByteEnd, *pCurDestByte;
	WORD *pCurDest;
	HRESULT hResult;

	pFormat = g_TextureFormats[iFormat];
	pPalData = NULL;

	if(pData->m_Flags44 & 2)
	{
		if(g_pMasterPalette && g_bUseMasterPalette)
		{
			pPalData = g_pMasterPalette;
		}
		else
		{
			pPalData = d3d_GetPaletteData(pData->m_pSharedTexture, FALSE);
			if(!pPalData)
				return(FALSE);
		}

		if((pFormat->m_PF.dwFlags & DDPF_PALETTEINDEXED8) && pPalData->m_pDDPalette)
		{
			hResult = pSurface->SetPalette(pPalData->m_pDDPalette);
			if(hResult != DD_OK)
				return(FALSE);
		}
	}

	desc.dwSize = sizeof(desc);
	desc.dwFlags = DDSD_WIDTH | DDSD_HEIGHT;
	pSurface->GetSurfaceDesc(&desc);

	width = desc.dwWidth;
	height = desc.dwHeight;
	w = width;
	h = height;
	AddDebugMessage(4, "Uploading a (%dx%d) texture", w, h);
	g_UploadCounts[g_SizeIndex[w]][g_SizeIndex[h]]++;

	caps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;
	pCur = pSurface;

	for(iMip=startMip; iMip < startMip+nMips; iMip++)
	{
		pMip = &pData->m_Mips[iMip];

		if(!pCur)
			return(FALSE);

		mipWidth = pMip->m_Width;
		mipHeight = pMip->m_Height;
		sizeIndexX = g_SizeIndex[width];
		sizeIndexY = g_SizeIndex[height];

		cnt_StartCounter(&counter);

		desc.dwSize = sizeof(desc);
		hResult = pCur->Lock(NULL, &desc, DDLOCK_WRITEONLY, NULL);
		if(hResult != DD_OK)
			return(FALSE);

		pitch = desc.lPitch >> 1;

		if(pFormat->m_PF.dwFlags & DDPF_PALETTEINDEXED8)
		{
			// 8-bit to 8-bit.
			pSrc = pMip->m_Data;
			pDestByte = (BYTE*)desc.lpSurface;
			pDestByteEnd = pDestByte + mipHeight * desc.lPitch;

			if(g_bRemapPalette)
			{
				while(pDestByte != pDestByteEnd)
				{
					pCurDestByte = pDestByte;
					pSrcByte = pSrc;
					count = mipWidth;
					while(count--)
					{
						*pCurDestByte = g_PaletteRemap[*pSrcByte];
						pCurDestByte++;
						pSrcByte++;
					}

					pSrc += mipWidth;
					pDestByte += desc.lPitch;
				}
			}
			else
			{
				while(pDestByte != pDestByteEnd)
				{
					memcpy(pDestByte, pSrc, mipWidth);
					pSrc += mipWidth;
					pDestByte += desc.lPitch;
				}
			}
		}
		else if(pData->m_Flags44 & 2)
		{
			// 8-bit to 16-bit.
			pDest = (WORD*)desc.lpSurface;
			pDestEnd = pDest + mipHeight * pitch;
			pSrc = pMip->m_Data;
			d3d_Convert8To16(mipWidth, mipHeight, pDest, pitch, pSrc, pPalData->m_Colors[iFormat]);

			// Add the 4-bit alpha (two pixels in each byte).
			if(pData->m_Flags & TD_ALPHA)
			{
				pAlpha = pMip->m_AlphaData;
				pDest = (WORD*)desc.lpSurface;
				pDestEnd = pDest + mipHeight * pitch;

				while(pDest != pDestEnd)
				{
					pCurAlpha = pAlpha;
					pCurDest = pDest;
					count = mipWidth >> 1;
					while(count--)
					{
						pCurDest[0] |= *pCurAlpha << 12;
						pCurDest[1] |= (*pCurAlpha & 0xF0) << 8;
						pCurDest += 2;
						pCurAlpha++;
					}

					pAlpha += mipWidth >> 1;
					pDest += pitch;
				}
			}
		}

		// Repeat the mipmap if the surface is larger (square textures).
		// RETAIL BUG: This uses 16-bit pixels for 8-bit formats too.
		nTilesX = width / mipWidth;
		for(i=1; i < nTilesX; i++)
		{
			pTileSrc = (WORD*)desc.lpSurface;
			pTileDest = (WORD*)desc.lpSurface + i * mipWidth;
			pTileEnd = pTileDest + mipHeight * pitch;
			while(pTileDest != pTileEnd)
			{
				memcpy(pTileDest, pTileSrc, mipWidth * 2);
				pTileSrc += pitch;
				pTileDest += pitch;
			}
		}

		nTilesY = height / mipHeight;
		for(i=1; i < nTilesY; i++)
		{
			pTileSrc = (WORD*)desc.lpSurface;
			pTileDest = (WORD*)desc.lpSurface + i * pitch * mipHeight;
			pTileEnd = pTileDest + pitch * mipHeight;
			while(pTileDest != pTileEnd)
			{
				memcpy(pTileDest, pTileSrc, width * 2);
				pTileSrc += pitch;
				pTileDest += pitch;
			}
		}

		pCur->Unlock(NULL);
		ticks = cnt_EndCounter(&counter);
		g_SysToVidTicks += ticks;

		pCur->GetAttachedSurface(&caps, &pCur);

		width >>= 1;
		height >>= 1;
	}

	return(TRUE);
}
#else
static BOOL d3d_UploadTexture(TextureData *pData, LPDIRECTDRAWSURFACE4 pSurface,
	DWORD iFormat, DWORD startMip, DWORD nMips)
{
	CBaseCounter counter;
	CBaseCounter *pCounter;
	TextureFormat *pFormat;
	PaletteData *pPalData;
	DDSURFACEDESC2 desc, *pDesc;
	DDSCAPS2 caps;
	LPDIRECTDRAWSURFACE4 pCur;
	TextureMip *pMip;
	DWORD width, height, mipWidth, mipHeight;
	DWORD iMip, i, nTiles, count;
	DWORD sizeIndexX, sizeIndexY;
	long pitch;
	WORD *pDest, *pDestEnd, *pTileSrc, *pTileDest, *pTileEnd;
	BYTE *pAlpha, *pCurAlpha, *pSrc, *pSrcByte, *pDestByte, *pDestByteEnd, *pCurDestByte;
	WORD *pCurDest;
	HRESULT hResult;

	pCounter = &counter;
	pPalData = NULL;
	pFormat = g_TextureFormats[iFormat];

	if(pData->m_Flags44 & 2)
	{
		if(g_pMasterPalette && g_bUseMasterPalette)
		{
			pPalData = g_pMasterPalette;
		}
		else
		{
			pPalData = d3d_GetPaletteData(pData->m_pSharedTexture, FALSE);
			if(!pPalData)
				return(FALSE);
		}

		if((pFormat->m_PF.dwFlags & DDPF_PALETTEINDEXED8) && pPalData->m_pDDPalette)
		{
			hResult = pSurface->SetPalette(pPalData->m_pDDPalette);
			if(hResult != DD_OK)
				return(FALSE);
		}
	}

	pDesc = &desc;
	desc.dwSize = sizeof(desc);
	desc.dwFlags = DDSD_WIDTH | DDSD_HEIGHT;
	pSurface->GetSurfaceDesc(pDesc);

	width = desc.dwWidth;
	height = desc.dwHeight;
	AddDebugMessage(4, "Uploading a (%dx%d) texture", width, height);
	g_UploadCounts[g_SizeIndex[width]][g_SizeIndex[height]]++;

	pCur = pSurface;
	caps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;

	for(iMip=startMip; iMip < startMip+nMips; iMip++)
	{
		pMip = &pData->m_Mips[iMip];

		if(!pCur)
			return(FALSE);

		mipWidth = pMip->m_Width;
		mipHeight = pMip->m_Height;
		sizeIndexX = g_SizeIndex[width];
		sizeIndexY = g_SizeIndex[height];

		cnt_StartCounter(pCounter);

		desc.dwSize = sizeof(desc);
		hResult = pCur->Lock(NULL, pDesc, DDLOCK_WRITEONLY, NULL);
		if(hResult != DD_OK)
			return(FALSE);

		pitch = desc.lPitch >> 1;

		if(pFormat->m_PF.dwFlags & DDPF_PALETTEINDEXED8)
		{
			// 8-bit to 8-bit.
			pDestByte = (BYTE*)desc.lpSurface;
			pDestByteEnd = pDestByte + desc.lPitch * mipHeight;
			pSrc = pMip->m_Data;

			if(!g_bRemapPalette)
			{
				while(pDestByte != pDestByteEnd)
				{
					memcpy(pDestByte, pSrc, mipWidth);
					pDestByte += desc.lPitch;
					pSrc += mipWidth;
				}
			}
			else
			{
				while(pDestByte != pDestByteEnd)
				{
					pSrcByte = pSrc;
					pCurDestByte = pDestByte;
					count = mipWidth;
					while(count--)
					{
						*pCurDestByte++ = g_PaletteRemap[*pSrcByte++];
					}

					pDestByte += desc.lPitch;
					pSrc += mipWidth;
				}
			}
		}
		else if(pData->m_Flags44 & 2)
		{
			// 8-bit to 16-bit.
			pDest = (WORD*)desc.lpSurface;
			pDestEnd = pDest + mipHeight * pitch;
			pSrc = pMip->m_Data;
			d3d_Convert8To16(mipWidth, mipHeight, pDest, pitch, pSrc, pPalData->m_Colors[iFormat]);

			// Add the 4-bit alpha (two pixels in each byte).
			if(pData->m_Flags & TD_ALPHA)
			{
				pDest = (WORD*)desc.lpSurface;
				pDestEnd = pDest + pitch * mipHeight;
				pAlpha = pMip->m_AlphaData;

				while(pDest != pDestEnd)
				{
					pCurAlpha = pAlpha;
					pCurDest = pDest;
					count = mipWidth >> 1;
					while(count--)
					{
						pCurDest[0] |= *pCurAlpha << 12;
						pCurDest[1] |= (*pCurAlpha & 0xF0) << 8;
						pCurAlpha++;
						pCurDest += 2;
					}

					pAlpha += mipWidth >> 1;
					pDest += pitch;
				}
			}
		}

		// Repeat the mipmap if the surface is larger (square textures).
#ifdef LITHTECH_MODERN
		// The size of a pixel is that of the format (1 or 2 bytes).
		{
			BYTE *pByteSrc, *pByteDest;
			DWORD pixelSize, line;

			pixelSize = (pFormat->m_PF.dwFlags & DDPF_PALETTEINDEXED8) ? 1 : 2;

			nTiles = width / mipWidth;
			for(i=1; i < nTiles; i++)
			{
				pByteSrc = (BYTE*)desc.lpSurface;
				pByteDest = pByteSrc + i * mipWidth * pixelSize;
				for(line=0; line < mipHeight; line++)
				{
					memcpy(pByteDest, pByteSrc, mipWidth * pixelSize);
					pByteSrc += desc.lPitch;
					pByteDest += desc.lPitch;
				}
			}

			nTiles = height / mipHeight;
			for(i=1; i < nTiles; i++)
			{
				pByteSrc = (BYTE*)desc.lpSurface;
				pByteDest = pByteSrc + i * mipHeight * desc.lPitch;
				for(line=0; line < mipHeight; line++)
				{
					memcpy(pByteDest, pByteSrc, width * pixelSize);
					pByteSrc += desc.lPitch;
					pByteDest += desc.lPitch;
				}
			}
		}

#else
		// RETAIL BUG: This uses 16-bit pixels for 8-bit formats too.
		nTiles = width / mipWidth;
		for(i=1; i < nTiles; i++)
		{
			pTileSrc = (WORD*)desc.lpSurface;
			pTileDest = (WORD*)desc.lpSurface + i * mipWidth;
			pTileEnd = pTileDest + pitch * mipHeight;
			while(pTileDest != pTileEnd)
			{
				memcpy(pTileDest, pTileSrc, mipWidth * 2);
				pTileSrc += pitch;
				pTileDest += pitch;
			}
		}

		nTiles = height / mipHeight;
		for(i=1; i < nTiles; i++)
		{
			pTileSrc = (WORD*)desc.lpSurface;
			pTileDest = (WORD*)desc.lpSurface + i * pitch * mipHeight;
			pTileEnd = pTileDest + pitch * mipHeight;
			while(pTileDest != pTileEnd)
			{
				memcpy(pTileDest, pTileSrc, width * 2);
				pTileSrc += pitch;
				pTileDest += pitch;
			}
		}

#endif
		pCur->Unlock(NULL);
		g_SysToVidTicks += cnt_EndCounter(pCounter);

		pCur->GetAttachedSurface(&caps, &pCur);

		height >>= 1;
		width >>= 1;
	}

	return(TRUE);
}
#endif // BLOOD2


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_CreateTextureSurface   [0x10018200]
//
//	PURPOSE:	Makes the surface and the Direct3D texture of a texture and
//				copies the mipmaps to it.
// ----------------------------------------------------------------------- //

// Blood II: identical (the forms under BLOOD2). The notes below are for
// Shogo.
// Blood II asks for DDSCAPS2_OPAQUE, Shogo for DDSCAPS2_HINTSTATIC. The
// modern build keeps HINTSTATIC.
// NEAR: retail keeps pointers to the width and the height of mipmap 0
// and puts the two counters at other frame offsets. Retail gets the
// local addresses with "lea" before the "add esp" of the call (ours:
// "mov reg,N; add reg,esp"). The memcpy of the pixel format gives the
// retail copy (through a pointer register); a struct copy does not.
static BOOL d3d_CreateTextureSurface(TextureData *pData, TextureSurfaceInfo *pInfo,
	DWORD iFormat, DWORD startMip, long nMips, DWORD stage)
{
	CBaseCounter createCounter, uploadCounter;
	DDSURFACEDESC2 desc;
	LPDIRECTDRAWSURFACE4 pSurface;
	LPDIRECT3DTEXTURE2 pD3DTexture;
	DWORD createTicks, uploadTicks;

	if(startMip >= 4)
		return(FALSE);

	if(nMips <= 0)
		nMips = 1;

	if(startMip + nMips > 4)
		nMips = 4 - startMip;

	cnt_StartCounter(&createCounter);

	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT |
		DDSD_MIPMAPCOUNT | DDSD_TEXTURESTAGE;
#ifdef BLOOD2
	desc.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
#ifdef LITHTECH_MODERN
	desc.ddsCaps.dwCaps2 = DDSCAPS2_TEXTUREMANAGE | DDSCAPS2_HINTSTATIC;
#else
	desc.ddsCaps.dwCaps2 = DDSCAPS2_TEXTUREMANAGE | DDSCAPS2_OPAQUE;
#endif
#endif
	desc.dwWidth = pData->m_Mips[startMip].m_Width;
	desc.dwHeight = pData->m_Mips[startMip].m_Height;
	desc.dwMipMapCount = nMips;
#ifndef BLOOD2
	desc.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
	desc.ddsCaps.dwCaps2 = DDSCAPS2_TEXTUREMANAGE | DDSCAPS2_HINTSTATIC;
#endif
	desc.dwTextureStage = stage;
	memcpy(&desc.ddpfPixelFormat, &g_TextureFormats[iFormat]->m_PF, sizeof(DDPIXELFORMAT));

	if(g_D3DCaps.m_TriCaps.dwTextureCaps & D3DPTEXTURECAPS_SQUAREONLY)
	{
		desc.dwWidth = desc.dwWidth > desc.dwHeight ? desc.dwWidth : desc.dwHeight;
		desc.dwHeight = desc.dwWidth > desc.dwHeight ? desc.dwWidth : desc.dwHeight;
	}

	if(g_pDirectDraw->CreateSurface(&desc, &pSurface, NULL) != DD_OK)
	{
		AddDebugMessage(4, "Unable to create (%dx%d) texture surface.", desc.dwWidth, desc.dwHeight);
		return(FALSE);
	}

	if(pSurface->QueryInterface(IID_IDirect3DTexture2, (void**)&pD3DTexture) != DD_OK)
	{
		pSurface->Release();
		AddDebugMessage(4, "Unable to get IDirect3DTexture2 interface from surface.");
		return(FALSE);
	}

	createTicks = cnt_EndCounter(&createCounter);

	cnt_StartCounter(&uploadCounter);
	if(!d3d_UploadTexture(pData, pSurface, iFormat, startMip, nMips))
	{
		pD3DTexture->Release();
		pSurface->Release();
		AddDebugMessage(4, "Unable to transfer texture data to video memory.");
		return(FALSE);
	}
	uploadTicks = cnt_EndCounter(&uploadCounter);

	if(g_D3DCaps.m_TriCaps.dwTextureCaps & D3DPTEXTURECAPS_SQUAREONLY)
	{
		pInfo->m_fInvWidth = pInfo->m_fInvHeight = 1.0f / (float)(pData->m_Mips[0].m_Width > pData->m_Mips[0].m_Height ?
			pData->m_Mips[0].m_Width : pData->m_Mips[0].m_Height);
	}
	else
	{
		pInfo->m_fInvWidth = 1.0f / (float)pData->m_Mips[0].m_Width;
		pInfo->m_fInvHeight = 1.0f / (float)pData->m_Mips[0].m_Height;
	}

	pInfo->m_pSurface = pSurface;
	pInfo->m_pD3DTexture = pD3DTexture;

	AddDebugMessage(2, "(%dx%d): Create: %d, Upload: %d", desc.dwWidth, desc.dwHeight,
		createTicks, uploadTicks);
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_CreateRTexture   [0x100185c0]
//
//	PURPOSE:	Selects the format of a texture, makes its surface and
//				its RTexture.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
// Blood II (0x10020fb0, 1,114 bytes): the same size; 12 instructions
// differ. Retail clears the two palette flags after the first test, and
// it reads g_bUseMasterPalette before the store of m_pSelf.
static RTexture* d3d_CreateRTexture(void *pSharedTexture, TextureData *pData,
	DWORD stage, DWORD flags)
{
	TextureSurfaceInfo info;
	RTexture *pTexture;
	DWORD iFormat;
	PaletteColor *pSrcColors, *pMasterColors;
	DWORD i, j, best;
	long r, g, b, dist, bestDist;
	long mipOffset, startMip, nMips, nMipsLeft;
	long group;
	DWORD shift;
	void *pMasterTex;
	TextureSurfaceInfo *pInfo;
	DWORD mem, dataFlags;

	dataFlags = pData->m_Flags;
	g_bUseMasterPalette = g_bRemapPalette = FALSE;
	if(dataFlags & TD_ALPHA)
	{
		iFormat = TF_ALPHA;
	}
	else if(pData->m_Flags & TD_FULLBRITE)
	{
		if(g_bPowerVR)
			iFormat = TF_NORMAL;
		else if(g_TextureFormats[TF_NORMAL] && g_TextureFormats[TF_NORMAL]->m_nABits > 0)
			iFormat = TF_NORMAL;
		else
			iFormat = TF_ALPHA;
	}
	else if(pData->m_Flags & TD_NOPALETTE)
	{
		iFormat = TF_NORMAL;
	}
	else
	{
		iFormat = TF_NORMAL;

		if(g_TextureFormats[TF_PALETTIZED] && g_pMasterPalette)
		{
			pMasterTex = g_pMasterPalette->m_pSharedTexture;
			if(pData->m_pSharedTexture == pMasterTex)
			{
				iFormat = TF_PALETTIZED;
				g_bUseMasterPalette = TRUE;
			}
			else if(g_CV_MasterPaletteMode == 1)
			{
				pSrcColors = (PaletteColor*)g_pStruct->GetTextureRect(pData->m_pSharedTexture);
				if(pSrcColors)
				{
					pMasterColors = (PaletteColor*)g_pStruct->GetTextureRect(pMasterTex);
					if(pMasterColors)
					{
						// Find the nearest master palette color for each color.
						for(i=0; i < 256; i++)
						{
							r = pSrcColors[i].r;
							g = pSrcColors[i].g;
							b = pSrcColors[i].b;

							bestDist = 0x50000;
							best = 0;
							for(j=0; j < 256; j++)
							{
								dist = (pMasterColors[j].r - r) * (pMasterColors[j].r - r) +
									(pMasterColors[j].g - g) * (pMasterColors[j].g - g) +
									(pMasterColors[j].b - b) * (pMasterColors[j].b - b);

								if(dist < bestDist)
								{
									best = j;
									bestDist = dist;
								}
							}

							g_PaletteRemap[i] = (BYTE)best;
						}

						iFormat = TF_PALETTIZED;
						g_bRemapPalette = g_bUseMasterPalette = TRUE;
					}
				}
			}
		}
	}

	memset(&info, 0, sizeof(info));

	// The first mipmap to use.
	group = pData->m_Group;
	if(group > 9)
		group = 9;

	mipOffset = (&g_CV_GroupOffset0)[group] + g_CV_MipmapOffset;
	if(mipOffset < 0)
		startMip = 0;
	else if(mipOffset > 3)
		startMip = 3;
	else
		startMip = mipOffset;

	if(startMip < 0)
		startMip = 0;
	else if(startMip > pData->m_nMipmaps - 1)
		startMip = pData->m_nMipmaps - 1;

	nMips = pData->m_nMipsWanted;
	if(!nMips)
		nMips = 4;

	nMipsLeft = pData->m_nMipmaps - startMip;
	if(!nMipsLeft)
		return(NULL);

	if(nMips <= 0)
		nMips = 1;
	else if(nMips > nMipsLeft)
		nMips = nMipsLeft;

	if(!d3d_CreateTextureSurface(pData, &info, iFormat, startMip, nMips, stage))
		return(NULL);

	pTexture = (RTexture*)sb_Allocate(&g_RTextureBank);
	if(!pTexture)
	{
		info.m_pSurface->Release();
		info.m_pD3DTexture->Release();
		return(NULL);
	}

	pTexture->m_pNext = NULL;
	pTexture->m_Flags = flags;
	pTexture->m_Stage = (BYTE)stage;
	pInfo = &info;
	pTexture->m_fInvWidth = pInfo->m_fInvWidth;
	pTexture->m_fInvHeight = pInfo->m_fInvHeight;
	pTexture->m_pD3DTexture = pInfo->m_pD3DTexture;
	pTexture->m_pSurface = pInfo->m_pSurface;
	pTexture->m_MemoryUse = pInfo->m_MemoryUse;
	pTexture->m_FrameCode = pInfo->m_FrameCode;
	pTexture->m_pSelf = pTexture;
	pTexture->m_bMasterPalette = (WORD)g_bUseMasterPalette;

	// 16-bit formats use two bytes for each pixel.
	// 16-bit formats use two bytes for each pixel.
	shift = !(g_TextureFormats[iFormat]->m_PF.dwFlags & DDPF_PALETTEINDEXED8);
	pTexture->m_MemoryUse = 0;
	for(i=startMip; i < (DWORD)(startMip + nMips); i++)
	{
		pTexture->m_MemoryUse += (pData->m_Mips[i].m_Width * pData->m_Mips[i].m_Height) << shift;
	}

	pTexture->m_pSharedTexture = pSharedTexture;
	if(!(flags & RT_KEEP))
		((SharedTexture*)pSharedTexture)->m_pRTexture = pTexture;

	pTexture->m_bFullbrite = (pData->m_Flags & TD_FULLBRITE) != 0;
	pTexture->m_Width = (WORD)pData->m_Mips[0].m_Width;
	pTexture->m_Height = (WORD)pData->m_Mips[0].m_Height;

	pTexture->m_Link.m_pData = pTexture;
	dl_Insert(&g_TextureList, &pTexture->m_Link);

	mem = pTexture->m_MemoryUse;
	g_pStruct->m_Data48 += mem;
	if(pTexture->m_bMasterPalette)
		g_pStruct->m_Data4C += mem;

	return(pTexture);
}
#else
static RTexture* d3d_CreateRTexture(void *pSharedTexture, TextureData *pData,
	DWORD stage, DWORD flags)
{
	TextureSurfaceInfo info;
	RTexture *pTexture;
	DWORD iFormat;
	PaletteColor *pSrcColors, *pMasterColors;
	DWORD i, j, best;
	long r, g, b, dist, bestDist;
	long mipOffset, startMip, nMips, nMipsLeft;
	long group;
	DWORD shift;
	DWORD *pWidth, *pHeight;

	g_bRemapPalette = FALSE;
	g_bUseMasterPalette = FALSE;

	if(pData->m_Flags & TD_ALPHA)
	{
		iFormat = TF_ALPHA;
	}
	else if(pData->m_Flags & TD_FULLBRITE)
	{
		if(g_bPowerVR)
			iFormat = TF_NORMAL;
		else if(g_TextureFormats[TF_NORMAL] && g_TextureFormats[TF_NORMAL]->m_nABits > 0)
			iFormat = TF_NORMAL;
		else
			iFormat = TF_ALPHA;
	}
	else if(pData->m_Flags & TD_NOPALETTE)
	{
		iFormat = TF_NORMAL;
	}
	else
	{
		iFormat = TF_NORMAL;

		if(g_TextureFormats[TF_PALETTIZED] && g_pMasterPalette)
		{
			if(pData->m_pSharedTexture == g_pMasterPalette->m_pSharedTexture)
			{
				iFormat = TF_PALETTIZED;
				g_bUseMasterPalette = TRUE;
			}
			else if(g_CV_MasterPaletteMode == 1)
			{
				pSrcColors = (PaletteColor*)g_pStruct->GetTextureRect(pData->m_pSharedTexture);
				if(pSrcColors)
				{
					pMasterColors = (PaletteColor*)g_pStruct->GetTextureRect(g_pMasterPalette->m_pSharedTexture);
					if(pMasterColors)
					{
						// Find the nearest master palette color for each color.
						for(i=0; i < 256; i++)
						{
							r = pSrcColors[i].r;
							g = pSrcColors[i].g;
							b = pSrcColors[i].b;

							bestDist = 0x50000;
							best = 0;
							for(j=0; j < 256; j++)
							{
								dist = (pMasterColors[j].r - r) * (pMasterColors[j].r - r) +
									(pMasterColors[j].g - g) * (pMasterColors[j].g - g) +
									(pMasterColors[j].b - b) * (pMasterColors[j].b - b);

								if(dist < bestDist)
								{
									best = j;
									bestDist = dist;
								}
							}

							g_PaletteRemap[i] = (BYTE)best;
						}

						g_bUseMasterPalette = TRUE;
						g_bRemapPalette = TRUE;
						iFormat = TF_PALETTIZED;
					}
				}
			}
		}
	}

	memset(&info, 0, sizeof(info));

	// The first mipmap to use.
	group = pData->m_Group;
	if(group > 9)
		group = 9;

	mipOffset = (&g_CV_GroupOffset0)[group] + g_CV_MipmapOffset;
	if(mipOffset < 0)
		startMip = 0;
	else if(mipOffset > 3)
		startMip = 3;
	else
		startMip = mipOffset;

	if(startMip < 0)
		startMip = 0;
	else if(startMip > pData->m_nMipmaps - 1)
		startMip = pData->m_nMipmaps - 1;

	nMips = pData->m_nMipsWanted;
	if(!nMips)
		nMips = 4;

	nMipsLeft = pData->m_nMipmaps - startMip;
	if(!nMipsLeft)
		return(NULL);

	if(nMips <= 0)
		nMips = 1;
	else if(nMips > nMipsLeft)
		nMips = nMipsLeft;

	if(!d3d_CreateTextureSurface(pData, &info, iFormat, startMip, nMips, stage))
		return(NULL);

	pTexture = (RTexture*)sb_Allocate(&g_RTextureBank);
	if(!pTexture)
	{
		info.m_pSurface->Release();
		info.m_pD3DTexture->Release();
		return(NULL);
	}

	pTexture->m_Stage = (BYTE)stage;
	pTexture->m_Flags = flags;
	pTexture->m_pNext = NULL;
	pTexture->m_fInvWidth = info.m_fInvWidth;
	pTexture->m_fInvHeight = info.m_fInvHeight;
	pTexture->m_pD3DTexture = info.m_pD3DTexture;
	pTexture->m_pSurface = info.m_pSurface;
	pTexture->m_MemoryUse = info.m_MemoryUse;
	pTexture->m_FrameCode = info.m_FrameCode;
	pTexture->m_pSelf = pTexture;
	pTexture->m_bMasterPalette = (WORD)g_bUseMasterPalette;

	// 16-bit formats use two bytes for each pixel.
	pTexture->m_MemoryUse = 0;
	shift = !(g_TextureFormats[iFormat]->m_PF.dwFlags & DDPF_PALETTEINDEXED8);
	pWidth = &pData->m_Mips[0].m_Width;
	pHeight = &pData->m_Mips[0].m_Height;
	for(i=startMip; i < (DWORD)(startMip + nMips); i++)
	{
		pTexture->m_MemoryUse += (pData->m_Mips[i].m_Width * pData->m_Mips[i].m_Height) << shift;
	}

	pTexture->m_pSharedTexture = pSharedTexture;
	if(!(flags & RT_KEEP))
		((SharedTexture*)pSharedTexture)->m_pRTexture = pTexture;

	pTexture->m_bFullbrite = (pData->m_Flags & TD_FULLBRITE) != 0;
	pTexture->m_Width = (WORD)*pWidth;
	pTexture->m_Height = (WORD)*pHeight;

	pTexture->m_Link.m_pData = pTexture;
	dl_Insert(&g_TextureList, &pTexture->m_Link);

	g_pStruct->m_Data48 += pTexture->m_MemoryUse;
	if(pTexture->m_bMasterPalette)
		g_pStruct->m_Data4C += pTexture->m_MemoryUse;

	return(pTexture);
}
#endif // BLOOD2


// Makes one lightmap texture. iSize indexes g_LMSizes: retail reads the
// size after the format test. pFormat is the pointer of the test and of
// the copy (retail does not read g_TextureFormats again).
static inline RTexture* d3d_CreateLMTexture(DWORD iSize, DWORD caps)
{
	DDSURFACEDESC2 desc;
	LPDIRECTDRAWSURFACE4 pSurface;
	LPDIRECT3DTEXTURE2 pD3DTexture;
	RTexture *pTexture;
	TextureFormat *pFormat;
	long size;

	pFormat = g_TextureFormats[TF_LIGHTMAP];
	if(!pFormat)
		return(NULL);

	size = g_LMSizes[iSize];
	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_TEXTURESTAGE;
	desc.ddsCaps.dwCaps = caps;
#ifndef BLOOD2
	desc.dwTextureStage = g_b1PassLightmaps;
#endif
	desc.dwWidth = size;
	desc.dwHeight = size;
#ifdef BLOOD2
	desc.dwTextureStage = g_b1PassLightmaps;
#endif
	memcpy(&desc.ddpfPixelFormat, &pFormat->m_PF, sizeof(DDPIXELFORMAT));

	if(g_pDirectDraw->CreateSurface(&desc, &pSurface, NULL) != DD_OK)
		return(NULL);

	if(pSurface->QueryInterface(IID_IDirect3DTexture2, (void**)&pD3DTexture) != DD_OK)
	{
		pSurface->Release();
		return(NULL);
	}

	pTexture = (RTexture*)sb_Allocate_z(&g_RTextureBank);
	if(!pTexture)
	{
		pSurface->Release();
		pD3DTexture->Release();
		return(NULL);
	}

	pTexture->m_pSurface = pSurface;
#ifdef BLOOD2
	pTexture->m_pD3DTexture = pD3DTexture;
#endif
	pTexture->m_pSelf = pTexture;
#ifdef BLOOD2
	pTexture->m_pSharedTexture = NULL;
#else
	pTexture->m_pD3DTexture = pD3DTexture;
#endif
	pTexture->m_Width = (WORD)size;
#ifndef BLOOD2
	pTexture->m_pSharedTexture = NULL;
#endif
	pTexture->m_Link.m_pData = NULL;
	pTexture->m_bFullbrite = FALSE;
	pTexture->m_FrameCode = 0;
	pTexture->m_Height = (WORD)size;
	pTexture->m_fInvHeight = pTexture->m_fInvWidth = 1.0f / (float)size;
	return(pTexture);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_CreateLMTextures   [0x10018a40]
//
//	PURPOSE:	Makes the lightmap textures in video memory and the
//				lightmap textures in system memory.
// ----------------------------------------------------------------------- //

// Blood II: identical (the forms under BLOOD2). The notes below are for
// Shogo.
// NEAR: 1184 bytes, retail 1232. The two inline d3d_CreateLMTexture have
// the retail code for the most part. The differences: (1) retail does
// not thread the NULL returns of the inline code to the end of
// "if(pTexture)": each failure path sets eax and jumps to one test.
// Here icl jumps past the test. A form with one return at the end
// (nested ifs) is worse. (2) Retail puts pSurface of the first copy
// after its desc on the stack (0x110); here it is at 0x10. (3) The
// stores of the zero members of the RTexture are in source order in
// retail; icl puts them in another order here, and the source order
// has no effect.
static void d3d_CreateLMTextures()
{
	DWORD i, j;
	RTexture *pTexture;

	if(!g_TextureFormats[TF_LIGHTMAP])
		return;

	for(i=0; i < NUM_LM_SIZES; i++)
	{
		for(j=0; j < g_LMCounts[i]; j++)
		{
#ifdef BLOOD2
			if((pTexture = d3d_CreateLMTexture(i, DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY)) != NULL)
#else
			pTexture = d3d_CreateLMTexture(i, DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY);
			if(pTexture)
#endif
			{
				pTexture->m_Link.m_pData = pTexture;
				dl_Insert(&g_LMTextureLists[i], &pTexture->m_Link);
			}

#ifndef LITHTECH_MODERN
			// RETAIL BUG: This is in the loop. It makes g_LMCounts[i]
			// system memory textures and keeps only the last one. The
			// others are not freed.
			g_pLMTextures[i] = d3d_CreateLMTexture(i, DDSCAPS_TEXTURE | DDSCAPS_SYSTEMMEMORY);
#endif
		}
#ifdef LITHTECH_MODERN

		// One system memory texture for each size (the updates go through it).
		g_pLMTextures[i] = d3d_CreateLMTexture(i, DDSCAPS_TEXTURE | DDSCAPS_SYSTEMMEMORY);
#endif
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_TermTextureData   [0x10018f10]
//
//	PURPOSE:	Frees all the textures, the palettes and the texture
//				formats.
// ----------------------------------------------------------------------- //

void d3d_TermTextureData()
{
	DLink *pCur, *pNext;

	if(!g_bTexturesInitted)
		return;

	d3d_FreeTextures();
	sb_Term(&g_RTextureBank);

	g_pMasterPalette = NULL;

	for(pCur=g_PaletteList.m_Head.m_pNext; pCur != &g_PaletteList.m_Head; pCur=pNext)
	{
		pNext = pCur->m_pNext;
		d3d_FreePaletteData((PaletteData*)pCur->m_pData);
	}
	dl_InitList(&g_PaletteList);

	for(pCur=g_TextureFormatList.m_pNext; pCur != &g_TextureFormatList; pCur=pNext)
	{
		pNext = pCur->m_pNext;
		dfree(pCur->m_pData);
	}
	dl_TieOff(&g_TextureFormatList);

	memset(g_TextureFormats, 0, sizeof(g_TextureFormats));
	g_bTexturesInitted = FALSE;

	AddDebugMessage(1, "HD to system ticks: %d", g_HDToSysTicks);
	AddDebugMessage(1, "Sys to vid mem ticks: %d", g_SysToVidTicks);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FreeTextures   [0x10019080]
//
//	PURPOSE:	Frees all the RTextures that do not have RT_KEEP.
// ----------------------------------------------------------------------- //

void d3d_FreeTextures()
{
	DLink *pCur, *pNext;
	DWORD i;

	for(pCur=g_TextureList.m_pNext; pCur != &g_TextureList; pCur=pNext)
	{
		pNext = pCur->m_pNext;
		d3d_FreeTexture((RTexture*)pCur->m_pData, FALSE);
	}
	dl_TieOff(&g_TextureList);

	for(i=0; i < NUM_LM_SIZES; i++)
	{
		for(pCur=g_LMTextureLists[i].m_pNext; pCur != &g_LMTextureLists[i]; pCur=pNext)
		{
			pNext = pCur->m_pNext;
			d3d_FreeTexture((RTexture*)pCur->m_pData, FALSE);
		}
		dl_TieOff(&g_LMTextureLists[i]);

		if(g_pLMTextures[i])
		{
			d3d_FreeTexture(g_pLMTextures[i], FALSE);
			g_pLMTextures[i] = NULL;
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FreeTexture   [0x100193d0]
//
//	PURPOSE:	Frees an RTexture and the RTextures after it. A texture with
//				RT_KEEP is only freed if bForce is TRUE.
// ----------------------------------------------------------------------- //

static void d3d_FreeTexture(RTexture *pTexture, BOOL bForce)
{
	RTexture *pCur, *pNext;
	DWORD memUse;
	int i;

	if(pTexture->m_Flags & RT_KEEP)
	{
		if(!bForce)
			return;
	}
	else
	{
		pCur = pTexture->m_pNext;
		while(pCur)
		{
			pNext = pCur->m_pNext;
			d3d_FreeTexture(pCur, TRUE);
			pCur = pNext;
		}
	}

	if(pTexture->m_pSharedTexture)
	{
		((SharedTexture*)pTexture->m_pSharedTexture)->m_pRTexture = NULL;
		pTexture->m_pSharedTexture = NULL;
	}

	memUse = pTexture->m_MemoryUse;
	g_pStruct->m_Data48 -= memUse;
	if(pTexture->m_bMasterPalette)
		g_pStruct->m_Data4C -= memUse;

	for(i=0; i < 2; i++)
	{
		if(pTexture == g_pCurTexture[i])
			g_pCurTexture[i] = NULL;
	}

	if(pTexture->m_pD3DTexture)
		pTexture->m_pD3DTexture->Release();

	if(pTexture->m_pSurface)
		pTexture->m_pSurface->Release();

	if(pTexture->m_Link.m_pData)
		dl_Remove(&pTexture->m_Link);

	sb_Free(&g_RTextureBank, pTexture);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ClearUploadCounts   [0x100194c0]
// ----------------------------------------------------------------------- //

void d3d_ClearUploadCounts()
{
	if(g_CV_ShowTextureUpload)
		memset(g_UploadCounts, 0, sizeof(g_UploadCounts));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_PrintUploadCounts   [0x100194e0]
// ----------------------------------------------------------------------- //

void d3d_PrintUploadCounts()
{
	DWORD i, j;

	if(!g_CV_ShowTextureUpload)
		return;

	g_pStruct->ConsolePrint("- Texture uploads ------");
	g_pStruct->ConsolePrint("- ");

	for(i=0; i < NUM_TEXTURE_SIZES; i++)
	{
		for(j=0; j < NUM_TEXTURE_SIZES; j++)
		{
			if(g_UploadCounts[i][j])
			{
				g_pStruct->ConsolePrint("- Uploaded %d (%dx%d) textures",
					g_UploadCounts[i][j], g_TextureSizes[i], g_TextureSizes[j]);
			}
		}
	}

	g_pStruct->ConsolePrint("------------------------");
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ListTextureFormats   [0x10019580]
//
//	PURPOSE:	Prints all the texture formats and the selected ones.
// ----------------------------------------------------------------------- //

void d3d_ListTextureFormats()
{
	DLink *pCur;

	for(pCur=g_TextureFormatList.m_pNext; pCur != &g_TextureFormatList; pCur=pCur->m_pNext)
	{
		d3d_PrintTextureFormat("", (TextureFormat*)pCur->m_pData);
	}

	d3d_PrintTextureFormat("[ALPHA] - ", g_TextureFormats[TF_ALPHA]);
	d3d_PrintTextureFormat("[NORMAL] - ", g_TextureFormats[TF_NORMAL]);
	d3d_PrintTextureFormat("[PALETTIZED] - ", g_TextureFormats[TF_PALETTIZED]);
	d3d_PrintTextureFormat("[INTERFACE] - ", g_TextureFormats[TF_INTERFACE]);
	d3d_PrintTextureFormat("[LIGHTMAP] - ", g_TextureFormats[TF_LIGHTMAP]);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetTexture   [0x10019690]
//
//	PURPOSE:	Makes the RTexture of a texture. Returns it, or NULL.
// ----------------------------------------------------------------------- //

// It returns the RTexture as an int (other files declare it so).
// NEAR: retail gets the address of the counter with lea before the
// argument push; ours uses mov and add.
int d3d_SetTexture(void *pTexture, DWORD stage, DWORD flags)
{
	DWORD dummy;
	TextureData *pData;
	RTexture *pRet;
	CBaseCounter counter;

	cnt_StartCounter(&counter);

	// The second argument of GetTexture is a pointer (renderstruct.h says
	// DBOOL).
	pData = (TextureData*)((GetTextureFn)g_pStruct->GetTexture)(pTexture, &dummy);
	if(!pData)
		return(NULL);

	g_HDToSysTicks += cnt_EndCounter(&counter);

	pRet = d3d_CreateRTexture(pTexture, pData, stage, flags);
	g_pStruct->FreeTexture(pTexture);
	return((int)pRet);
}



// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_UpdateLightmap   [0x10019730]
//
//	PURPOSE:	Copies the lightmap of a polygon to a system memory
//				texture, adds the dynamic lights and loads it into the
//				least recently used lightmap texture. Then sets that
//				texture on the lightmap stage. Returns FALSE if no
//				dynamic light changed the lightmap.
// ----------------------------------------------------------------------- //

// Blood II: identical (the forms under BLOOD2). The notes below are for
// Shogo.
// NEAR: 32 bytes smaller; the order of the rectangle code and the
// CountAdder frame differ.
#ifdef BLOOD2
int d3d_UpdateLightmap(LMWorldPoly *pPoly)
{
	float fScale, *pScale;
	DWORD i;
	DLink *pList;
	RTexture *pTexture, *pSysTexture;
	LPDIRECTDRAWSURFACE4 pSurface;
	LMTexture *pLMTexture;
	DDSURFACEDESC2 desc;
	RECT srcRect, destRect;
	BOOL bChanged, bRet;

	if(!pPoly->m_pLMTexture)
		return(FALSE);

	// The smallest lightmap size that it fits in.
	pList = NULL;
	for(i=0; i < NUM_LM_SIZES; i++)
	{
		if(pPoly->m_LMWidth <= g_LMSizes[i] && pPoly->m_LMHeight <= g_LMSizes[i])
		{
			pList = &g_LMTextureLists[i];
			break;
		}
	}

	if(!pList || pList->m_pNext == pList)
		return(FALSE);

	{
		CountAdder counter(g_pSceneDesc->m_pTicks[5]);

		bRet = FALSE;
		pLMTexture = pPoly->m_pLMTexture;

		memset(&desc, 0, sizeof(desc));
		desc.dwSize = sizeof(desc);

		srcRect.left = pPoly->m_LMX;
		srcRect.top = pPoly->m_LMY;
		srcRect.right = pPoly->m_LMX + pPoly->m_LMWidth;
		srcRect.bottom = pPoly->m_LMY + pPoly->m_LMHeight;

		g_nLitPoliesUploaded++;

		pSysTexture = g_pLMTextures[i];
		pSurface = pSysTexture->m_pSurface;

		destRect.top = 0;
		destRect.left = 0;
		destRect.right = pPoly->m_LMWidth;
		destRect.bottom = pPoly->m_LMHeight;

		if(pSurface->BltFast(0, 0, pLMTexture->m_pSurface, &srcRect, DDBLTFAST_WAIT) == DD_OK)
		{
			if(pSurface->Lock(&destRect, &desc, DDLOCK_WAIT | DDLOCK_NOSYSLOCK, NULL) == DD_OK)
			{
				bChanged = lm_AddDynamicLights((LMPoly*)pPoly,
					(WORD*)desc.lpSurface, desc.lPitch, pPoly->m_LMWidth, pPoly->m_LMHeight,
					(WORD*)desc.lpSurface, desc.lPitch);

				pSurface->Unlock(&destRect);

				if(bChanged)
				{
					// Use the least recently used texture.
					pTexture = (RTexture*)pList->m_pNext->m_pData;

					if(pTexture->m_FrameCode == g_CurFrameCode)
						g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FLUSHBATCH, 0);
					else
						pTexture->m_FrameCode = g_CurFrameCode;

					if(pTexture->m_pD3DTexture->Load(pSysTexture->m_pD3DTexture) == DD_OK)
					{
						dl_Remove(&pTexture->m_Link);
						dl_Insert(pList->m_pPrev, &pTexture->m_Link);

						g_pCurTexture[g_b1PassLightmaps] = pTexture;
						g_pD3DDevice->SetTexture(g_b1PassLightmaps, pTexture->m_pD3DTexture);

						fScale = g_LMInvSizes[i];
						pScale = g_TextureScale[g_b1PassLightmaps];
						pScale[0] = fScale;
						pScale[1] = fScale;
						bRet = TRUE;
					}
				}
				else
				{
					g_nTextureUploadSaves++;
				}
			}
		}
	}

	return(bRet);
}
#else
int d3d_UpdateLightmap(LMWorldPoly *pPoly)
{
	DWORD i;
	DLink *pList;
	RTexture *pTexture, *pSysTexture;
	LPDIRECTDRAWSURFACE4 pSurface;
	DDSURFACEDESC2 desc;
	RECT srcRect, destRect;
	BOOL bChanged, bRet;

	if(!pPoly->m_pLMTexture)
		return(FALSE);

	// The smallest lightmap size that it fits in.
	for(i=0; i < NUM_LM_SIZES; i++)
	{
		if(pPoly->m_LMWidth <= g_LMSizes[i] && pPoly->m_LMHeight <= g_LMSizes[i])
			break;
	}

	if(i == NUM_LM_SIZES)
		return(FALSE);

	pList = &g_LMTextureLists[i];
	if(!pList || pList->m_pNext == pList)
		return(FALSE);

	{
		CountAdder counter(g_pSceneDesc->m_pTicks[5]);

		bRet = FALSE;

		memset(&desc, 0, sizeof(desc));
		desc.dwSize = sizeof(desc);

		srcRect.left = pPoly->m_LMX;
		srcRect.top = pPoly->m_LMY;
		srcRect.right = pPoly->m_LMX + pPoly->m_LMWidth;
		srcRect.bottom = pPoly->m_LMY + pPoly->m_LMHeight;

		g_nLitPoliesUploaded++;

		pSysTexture = g_pLMTextures[i];
		pSurface = pSysTexture->m_pSurface;

		destRect.left = 0;
		destRect.top = 0;
		destRect.right = pPoly->m_LMWidth;
		destRect.bottom = pPoly->m_LMHeight;

		if(pSurface->BltFast(0, 0, pPoly->m_pLMTexture->m_pSurface, &srcRect, DDBLTFAST_WAIT) == DD_OK)
		{
			if(pSurface->Lock(&destRect, &desc, DDLOCK_WAIT | DDLOCK_NOSYSLOCK, NULL) == DD_OK)
			{
				bChanged = lm_AddDynamicLights((LMPoly*)pPoly,
					(WORD*)desc.lpSurface, desc.lPitch, pPoly->m_LMWidth, pPoly->m_LMHeight,
					(WORD*)desc.lpSurface, desc.lPitch);

				pSurface->Unlock(&destRect);

				if(!bChanged)
				{
					g_nTextureUploadSaves++;
				}
				else
				{
					// Use the least recently used texture.
					pTexture = (RTexture*)pList->m_pNext->m_pData;

					if(pTexture->m_FrameCode != g_CurFrameCode)
						pTexture->m_FrameCode = g_CurFrameCode;
					else
						g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FLUSHBATCH, 0);

					if(pTexture->m_pD3DTexture->Load(pSysTexture->m_pD3DTexture) == DD_OK)
					{
						dl_Remove(&pTexture->m_Link);
						dl_Insert(pList->m_pPrev, &pTexture->m_Link);

						g_pCurTexture[g_b1PassLightmaps] = pTexture;
						g_pD3DDevice->SetTexture(g_b1PassLightmaps, pTexture->m_pD3DTexture);

						g_TextureScale[g_b1PassLightmaps][0] = g_LMInvSizes[i];
						g_TextureScale[g_b1PassLightmaps][1] = g_LMInvSizes[i];
						bRet = TRUE;
					}
				}
			}
		}
	}

	return(bRet);
}
#endif // BLOOD2


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetTextureFullbrite   [0x10019a90]
//
//	PURPOSE:	Returns TRUE if the texture has fullbrite colors. Makes
//				the RTexture if the texture does not have it.
// ----------------------------------------------------------------------- //

DWORD d3d_GetTextureFullbrite(void *pTexture, DWORD stage)
{
	SharedTexture *pShared = (SharedTexture*)pTexture;

	if(!pShared->m_pRTexture)
	{
		if(!d3d_SetTexture(pTexture, stage, 0))
			return(0);
	}

	return(pShared->m_pRTexture->m_bFullbrite);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_BindTexture   [0x10019ac0]
// ----------------------------------------------------------------------- //

void d3d_BindTexture(void *pTexture)
{
	if(!((SharedTexture*)pTexture)->m_pRTexture)
		d3d_SetTexture(pTexture, g_CurTextureStage, 0);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_UnbindTexture   [0x10019ae0]
// ----------------------------------------------------------------------- //

void d3d_UnbindTexture(void *pTexture)
{
	RTexture *pRTexture;

	pRTexture = ((SharedTexture*)pTexture)->m_pRTexture;
	if(pRTexture)
		d3d_FreeTexture(pRTexture, FALSE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ReleaseTexture   [0x10019bd0]
//
//	PURPOSE:	Frees the palette data of a texture. Returns FALSE if it
//				is the master palette.
// ----------------------------------------------------------------------- //

int d3d_ReleaseTexture(void *pTexture)
{
	PaletteData *pData;

	pData = (PaletteData*)g_pStruct->GetTextureRenderData(pTexture);
	if(pData)
	{
		if(pData == g_pMasterPalette)
			return(FALSE);

		d3d_FreePaletteData(pData);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetMasterTexture   [0x10019c10]
//
//	PURPOSE:	Sets the texture whose palette the palettized textures
//				use.
// ----------------------------------------------------------------------- //

int d3d_SetMasterTexture(void *pTexture)
{
	TextureData *pData;

	g_pMasterPalette = NULL;

	if(pTexture)
	{
		pData = (TextureData*)g_pStruct->GetTexture(pTexture, FALSE);
		if(pData)
		{
			g_pMasterPalette = d3d_GetPaletteData(pData->m_pSharedTexture, TRUE);
			if(g_pMasterPalette)
				return(TRUE);

			g_pStruct->FreeTexture(pTexture);
		}

		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SelectTextureFormats   [0x10019c80]
//
//	PURPOSE:	Clears the texture state, gets the texture formats of the
//				device and selects the formats to use.
// ----------------------------------------------------------------------- //

// The three counters (g_HDToSysTicks, g_bTexturesInitted and
// g_SysToVidTicks) are static: with them static, icl puts their stores
// after the arguments of EnumTextureFormats, as retail does. The stores
// of g_pCurTexture, g_pMasterPalette and g_PaletteList come in the
// reverse order of the statements.
int d3d_SelectTextureFormats()
{
	DWORD i;
	DLink *pCur;
	TextureFormat *pFormat;
	BYTE *pSizeIndex;

	memset(g_TextureFormats, 0, sizeof(g_TextureFormats));
	g_pCurTexture[0] = g_pCurTexture[1] = NULL;
	g_pMasterPalette = NULL;
	dl_InitList(&g_PaletteList);
	dl_TieOff(&g_TextureFormatList);
	dl_TieOff(&g_TextureList);

	for(i=0; i < NUM_LM_SIZES; i++)
	{
		dl_TieOff(&g_LMTextureLists[i]);
		g_pLMTextures[i] = NULL;
	}

	sb_Init(&g_RTextureBank, sizeof(RTexture), 80);

	// g_SizeIndex[size] is the index of the smallest texture size that
	// is not less than size.
	// RETAIL BUG: The compiler does not set the destination of the
	// memset again on each pass. The passes after the first write after
	// the end of g_SizeIndex (into g_bRemapPalette and g_PaletteRemap),
	// and g_SizeIndex gets 6 for all sizes.
	pSizeIndex = g_SizeIndex;
	for(i=0; i < NUM_TEXTURE_SIZES; i++)
	{
#ifdef LITHTECH_MODERN
		// A loop, not memset: see above.
		DWORD iSize;

		for(iSize=0; iSize <= g_TextureSizes[NUM_TEXTURE_SIZES-1-i]; iSize++)
			pSizeIndex[iSize] = (BYTE)(NUM_TEXTURE_SIZES-1-i);
#else
		memset(pSizeIndex, NUM_TEXTURE_SIZES-1-i, g_TextureSizes[NUM_TEXTURE_SIZES-1-i] + 1);
#endif
	}

	g_bTexturesInitted = TRUE;
	g_SysToVidTicks = 0;
	g_HDToSysTicks = 0;

	g_pD3DDevice->EnumTextureFormats(d3d_EnumTextureFormatsCB, NULL);

	g_TextureFormats[TF_ALPHA] = d3d_FindAlphaFormat();
	g_TextureFormats[TF_NORMAL] = d3d_FindNormalFormat();
	g_TextureFormats[TF_LIGHTMAP] = d3d_FindLightmapFormat();
	g_TextureFormats[TF_INTERFACE] = d3d_FindInterfaceFormat();

	g_TextureFormats[TF_PALETTIZED] = NULL;
	pFormat = NULL;
	for(pCur=g_TextureFormatList.m_pNext; pCur != &g_TextureFormatList; pCur=pCur->m_pNext)
	{
		if(((TextureFormat*)pCur->m_pData)->m_PF.dwFlags & DDPF_PALETTEINDEXED8)
		{
			pFormat = (TextureFormat*)pCur->m_pData;
			break;
		}
	}

	if(pFormat)
	{
		g_TextureFormats[TF_PALETTIZED] = pFormat;
		g_pStruct->ConsolePrint("Selected 8 bit texture format.");
	}
	else
	{
		g_pStruct->ConsolePrint("Couldn't find suitable 8 bit texture format.");
	}

	if(!g_TextureFormats[TF_LIGHTMAP])
	{
		AddDebugMessage(0, "Warning: device not lightmap capable.");
		g_bLightmapCapable = FALSE;
	}

	if(!g_TextureFormats[TF_ALPHA] && !g_TextureFormats[TF_NORMAL])
	{
		AddDebugMessage(1, "Couldn't find a usable texture format.");
		d3d_TermTextureData();
		return(FALSE);
	}

	if(!g_TextureFormats[TF_ALPHA])
		g_TextureFormats[TF_ALPHA] = g_TextureFormats[TF_NORMAL];

	if(!g_TextureFormats[TF_NORMAL])
		g_TextureFormats[TF_NORMAL] = g_TextureFormats[TF_ALPHA];

	d3d_CreateLMTextures();
	lm_InitClampTable();
	return(TRUE);
}


// Two objects that only the initializer uses (?).
// NEAR (initializer 0x1001a020): the order of the zero stores. Retail
// stores g_TexObj1 0x04-0x14, 0x28, 0x30, 0x2c, then g_TexObj2 0x04-0x14,
// 0x28, 0x2c, 0x30, 0x24, 0x18-0x20, then g_TexObj1 0x24, 0x18-0x20.
// The order of the statements in the constructor has no effect (icl
// sorts them). Tried: the reverse order, m_Type last, members at
// 0x18 and 0x28 as structures with constructors (with these, the
// statement order has an effect, but no order gave the retail order),
// the two definitions in the other order.
class CUnknownTexObj
{
public:
				CUnknownTexObj(DWORD type)
				{
					m_Type = type;
					m_04 = 0;
					m_08 = 0;
					m_0C = 0;
					m_10 = 0;
					m_14 = 0;
					m_18 = 0;
					m_1C = 0;
					m_20 = 0;
					m_24 = 0;
					m_28 = 0;
					m_2C = 0;
					m_30 = 0;
				}

	DWORD		m_Type;		// 0x00
	DWORD		m_04;		// 0x04
	DWORD		m_08;		// 0x08
	WORD		m_0C;		// 0x0c
	DWORD		m_10;		// 0x10
	DWORD		m_14;		// 0x14
	DWORD		m_18;		// 0x18
	DWORD		m_1C;		// 0x1c
	DWORD		m_20;		// 0x20
	DWORD		m_24;		// 0x24
	DWORD		m_28;		// 0x28
	DWORD		m_2C;		// 0x2c
	DWORD		m_30;		// 0x30
};

// The initializer constructs g_TexObj1 first, so it is defined last.
CUnknownTexObj		g_TexObj2(2);			// 0x10046610
CUnknownTexObj		g_TexObj1(1);			// 0x10046644
DWORD				g_TexObjUnknown[2] = {0, 0};				// 0x10041988 (?)
CUnknownTexObj		*g_pTexObjs[2] = {&g_TexObj1, &g_TexObj2};	// 0x10041990
