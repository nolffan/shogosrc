// dtxmgr.cpp -- loads DTX textures (src/engine/SPLIT.md, package P5).
// Client.exe 0x421300..0x421812 (3 functions).
//
// dtx_Create reads a DTX file into one block of memory: the TextureData
// header, the mipmap descriptions, the texture data and the alpha data.
// The 3.x file is runtime/shared/src/dtxmgr.cpp (its code is different).

// Includes....
#include "bdefs.h"


// ------------------------------------------------------------------ //
// Structures (to a header at integration: d3d/d3d_texture.cpp has a
// part of TextureData too). Names from LithTech 3.x where they agree.
// ------------------------------------------------------------------ //

#define DTX_VERSION			-2		// m_Version in the DTX header (Client 0x4214a3).
#define MAX_DTX_MIPMAPS		15		// Client 0x4214f7.

// DtxHeader m_IFlags.
#define DTX_ALPHAMASKS		(1<<1)	// The file has 4-bit alpha data after the texture data.
#define DTX_MIPSALLOCED		(1<<2)	// Each mipmap has its own allocation (dtx_Destroy frees it).
#define DTX_SECTIONSFIXED	(1<<3)	// m_nSections is correct (older files have a bad count).
#define DTX_ALPHAALLOCED	(1<<4)	// Each alpha mask has its own allocation (dtx_Destroy frees it).

// The header of a DTX file (0x24 bytes: Client 0x421479 reads 0x24 bytes).
struct DtxHeader
{
	DDWORD		m_ResType;			// +0x00 Must be 0.
	long		m_Version;			// +0x04 DTX_VERSION.
	D_WORD		m_BaseWidth;		// +0x08
	D_WORD		m_BaseHeight;		// +0x0a
	D_WORD		m_nMipmaps;			// +0x0c
	D_WORD		m_nSections;		// +0x0e
	DDWORD		m_IFlags;			// +0x10 DTX_ flags.
	DDWORD		m_UserFlags;		// +0x14
	DDWORD		m_Extra[3];			// +0x18
};

typedef char __check_DtxHeader[(sizeof(DtxHeader) == 0x24) ? 1 : -1];

// The header of a section of a DTX file (0x20 bytes: Client 0x42167a).
struct SectionHeader
{
	char		m_Type[15];			// +0x00
	char		m_Name[10];			// +0x0f
	DDWORD		m_DataLen;			// +0x1c
};

typedef char __check_SectionHeader[(sizeof(SectionHeader) == 0x20) ? 1 : -1];

// A section in memory (dalloc'd: sizeof - 1 + m_DataLen, Client 0x421686).
struct DtxSection
{
	SectionHeader	m_Header;		// +0x00
	DtxSection		*m_pNext;		// +0x20
	char			m_Data[1];		// +0x24
};

// One mipmap (0x14 bytes).
struct TextureMipData
{
	DDWORD		m_Width;			// +0x00
	DDWORD		m_Height;			// +0x04
	long		m_Pitch;			// +0x08
	DBYTE		*m_Data;			// +0x0c
	DBYTE		*m_AlphaData;		// +0x10 4 bits for each pixel.
};

// A texture in memory. The mipmaps come after the header, then the
// texture data, then the alpha data (dtx_Alloc).
struct TextureData
{
	DDWORD			m_Unknown00;	// +0x00
	DtxHeader		m_Header;		// +0x04
	DLink			m_Link;			// +0x28 m_pData is the texture.
	DDWORD			m_AllocSize;	// +0x34
	void			*m_pPalette;	// +0x38 r_FindOrAddPalette.
	DtxSection		*m_pSections;	// +0x3c
	void			*m_pSharedTexture;	// +0x40
	DDWORD			m_Unknown44;	// +0x44
	TextureMipData	m_Mips[1];		// +0x48 m_Header.m_nMipmaps of them.
};

#define TEXTUREDATA_HEADERSIZE	0x48	// TextureData without m_Mips.


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration).
// ------------------------------------------------------------------ //

// render.cpp (name ours). Finds the palette with this key (8 bytes) in
// the palette table of the renderer, or adds a copy of pColors (0x400
// bytes) to it.
void*	r_FindOrAddPalette(void *pPaletteTable, DDWORD *pKey, DDWORD *pColors);	// Client 0x4404b0

void	dtx_Destroy(TextureData *pData);


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x421300. Allocates a TextureData and sets up its mipmaps. The
// sizes of the allocation, the texture data and the alpha data go to
// pAllocSize, pTextureDataSize and pAlphaDataSize (each can be NULL).
TextureData* dtx_Alloc(DDWORD baseWidth, DDWORD baseHeight, DDWORD bAlphaMasks, DDWORD nMipmaps,
	DDWORD *pAllocSize, DDWORD *pTextureDataSize, DDWORD *pAlphaDataSize)
{
	TextureData *pRet;
	DDWORD i, size, width, height;
	DDWORD textureDataSize, alphaDataSize, allocSize;
	DBYTE *pOutData, *pOutAlpha;

	textureDataSize = 0;
	alphaDataSize = 0;
	width = baseWidth;
	height = baseHeight;
	for(i=0; i < nMipmaps; i++)
	{
		size = width * height;
		textureDataSize += size;

		if(bAlphaMasks)
		{
			if(size > 1)
				size >>= 1;

			alphaDataSize += size;
		}

		width >>= 1;
		height >>= 1;
	}

	allocSize = TEXTUREDATA_HEADERSIZE + nMipmaps*sizeof(TextureMipData) + alphaDataSize + textureDataSize;
	pRet = (TextureData*)dalloc(allocSize);
	if(!pRet)
		return NULL;

	pRet->m_AllocSize = allocSize;
	pRet->m_Link.m_pData = pRet;
	pRet->m_Unknown00 = 0;
	pRet->m_Header.m_IFlags = DTX_SECTIONSFIXED;
	pRet->m_Header.m_UserFlags = 0;
	pRet->m_Header.m_nMipmaps = (D_WORD)nMipmaps;
	pRet->m_Header.m_BaseWidth = (D_WORD)baseWidth;
	pRet->m_Header.m_BaseHeight = (D_WORD)baseHeight;
	pRet->m_Header.m_Version = DTX_VERSION;
	pRet->m_pSections = NULL;
	pRet->m_Header.m_nSections = 0;
	pRet->m_Header.m_Extra[0] = pRet->m_Header.m_Extra[1] = pRet->m_Header.m_Extra[2] = 0;

	// Set up the mipmaps.
	pOutData = (DBYTE*)&pRet->m_Mips[nMipmaps];
	if(bAlphaMasks)
		pOutAlpha = pOutData + textureDataSize;
	else
		pOutAlpha = NULL;

	width = baseWidth;
	height = baseHeight;
	for(i=0; i < nMipmaps; i++)
	{
		pRet->m_Mips[i].m_Width = width;
		pRet->m_Mips[i].m_Height = height;
		pRet->m_Mips[i].m_Pitch = width;
		pRet->m_Mips[i].m_Data = pOutData;
		pRet->m_Mips[i].m_AlphaData = pOutAlpha;

		size = width * height;
		pOutData += size;

		if(bAlphaMasks)
		{
			if(size > 1)
				size >>= 1;

			pOutAlpha += size;
		}

		width >>= 1;
		height >>= 1;
	}

	if(pAllocSize)
		*pAllocSize = allocSize;

	if(pTextureDataSize)
		*pTextureDataSize = textureDataSize;

	if(pAlphaDataSize)
		*pAlphaDataSize = alphaDataSize;

	return pRet;
}


// NEAR: 800 bytes, retail 794: the registers of pStream and pRet are
// swapped (retail: pStream in ebx, pRet in ebp).
// Client 0x421460. Reads a DTX file. pPaletteTable is the palette table
// of the renderer. If bLoadSections is FALSE, the sections are not read.
DRESULT dtx_Create(DStream *pStream, void *pPaletteTable, TextureData **ppOut, DBOOL bLoadSections)
{
	DtxHeader hdr;
	DDWORD palette[0x408 / 4];
	void *pPalette;
	DDWORD i, allocSize, textureDataSize, alphaDataSize;
	SectionHeader sectionHeader;
	DtxSection *pSection;
	DBYTE *pData;
	TextureData *pRet;

	pStream->Read(&hdr, sizeof(hdr));
	if(hdr.m_ResType != 0)
		RETURN_ERROR(1, dtx_Create, DE_INVALIDDATA);

	if(hdr.m_Version != DTX_VERSION)
		RETURN_ERROR(1, dtx_Create, DE_INVALIDVERSION);

	if(hdr.m_nMipmaps == 0 || hdr.m_nMipmaps > MAX_DTX_MIPMAPS)
		RETURN_ERROR(1, dtx_Create, DE_INVALIDDATA);

	// Get the palette.
	pStream->Read(palette, sizeof(palette));
	pPalette = r_FindOrAddPalette(pPaletteTable, &palette[0], &palette[2]);
	if(!pPalette)
		RETURN_ERROR(1, dtx_Create, DE_MISSINGPALETTE);

	pRet = dtx_Alloc(hdr.m_BaseWidth, hdr.m_BaseHeight, hdr.m_IFlags & DTX_ALPHAMASKS, hdr.m_nMipmaps,
		&allocSize, &textureDataSize, &alphaDataSize);
	if(pRet == NULL)
		RETURN_ERROR(1, dtx_Create, DE_OUTOFMEMORY);

	pRet->m_pPalette = pPalette;
	pRet->m_pSharedTexture = NULL;
	memcpy(&pRet->m_Header, &hdr, sizeof(hdr));

	// Read the texture data and the alpha data.
	pData = (DBYTE*)&pRet->m_Mips[hdr.m_nMipmaps];
	pStream->Read(pData, textureDataSize);

	if(hdr.m_IFlags & DTX_ALPHAMASKS)
		pStream->Read(pData + textureDataSize, alphaDataSize);

	// Read the sections.
	if(hdr.m_IFlags & DTX_SECTIONSFIXED)
	{
		if(bLoadSections)
		{
			for(i=0; i < hdr.m_nSections; i++)
			{
				pStream->Read(&sectionHeader, sizeof(sectionHeader));

				pSection = (DtxSection*)dalloc(sizeof(DtxSection) - 1 + sectionHeader.m_DataLen);
				memcpy(&pSection->m_Header, &sectionHeader, sizeof(sectionHeader));
				pStream->Read(pSection->m_Data, sectionHeader.m_DataLen);

				pSection->m_pNext = pRet->m_pSections;
				pRet->m_pSections = pSection;
			}
		}
	}
	else
	{
		pRet->m_Header.m_nSections = 0;
		pRet->m_Header.m_IFlags |= DTX_SECTIONSFIXED;
	}

	if(pStream->ErrorStatus())
	{
		dtx_Destroy(pRet);
		RETURN_ERROR(1, dtx_Create, DE_INVALIDDATA);
	}

	*ppOut = pRet;
	return LT_OK;
}


// Client 0x421780. Frees a TextureData.
void dtx_Destroy(TextureData *pData)
{
	DDWORD i;
	DtxSection *pSection, *pNext;

	if(!pData)
		return;

	if(pData->m_Header.m_IFlags & DTX_MIPSALLOCED)
	{
		for(i=0; i < pData->m_Header.m_nMipmaps; i++)
		{
			if(pData->m_Mips[i].m_Data)
				dfree(pData->m_Mips[i].m_Data);
		}
	}

	if(pData->m_Header.m_IFlags & DTX_ALPHAALLOCED)
	{
		for(i=0; i < pData->m_Header.m_nMipmaps; i++)
		{
			if(pData->m_Mips[i].m_AlphaData)
				dfree(pData->m_Mips[i].m_AlphaData);
		}
	}

	pSection = pData->m_pSections;
	while(pSection)
	{
		pNext = pSection->m_pNext;
		dfree(pSection);
		pSection = pNext;
	}

	dfree(pData);
}
