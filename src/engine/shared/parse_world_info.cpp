//------------------------------------------------------------------
//
//	FILE	  : parse_world_info.cpp
//
//	PURPOSE	  : The values of the world info string (the
//              "AmbientLight" key). Client.exe also has the palette
//              table of the renderer here.
//
//	CREATED	  : Client.exe 0x440430..0x440757; server.dll
//              0x1001b11d..0x1001b20b.
//
//	NOTE	  : Jupiter's parse_world_info.cpp has only the ambient
//              light (ParseAmbientLight). The palette table (Client
//              0x440430..0x440626, names ours, render.cpp and
//              dtxmgr.cpp use it) is in front of it in Client.exe. It
//              is not in server.dll. Possibly a client file of its own
//              in retail (the link order is by name: "pal..." is
//              between packet.cpp and parse_world_info.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"


#ifdef LT_CLIENT_BUILD

// ------------------------------------------------------------------ //
// The palette table (names ours). Client.exe only.
// ------------------------------------------------------------------ //

// Defined in other files (to headers at integration).
void*	dalloc_z(unsigned long size);	// Client 0x41b880


#define PALETTE_HASH_SIZE	30

// One palette of the table (0x418 bytes).
struct PaletteEntry
{
	DLink		m_Link;			// +0x000 the hash bucket
	DDWORD		m_Unknown_0xc;	// +0x00c (the users? set by dtxmgr.cpp)
	DDWORD		m_Key[2];		// +0x010
	DDWORD		m_Colors[256];	// +0x018
};

// The table (0x16c bytes).
struct PaletteTable
{
	DLink		m_Buckets[PALETTE_HASH_SIZE];	// +0x000
	DDWORD		m_nPalettes;					// +0x168
};

typedef char PALETTE_SIZE_CHECK1[(sizeof(PaletteEntry) == 0x418) ? 1 : -1];
typedef char PALETTE_SIZE_CHECK2[(sizeof(PaletteTable) == 0x16c) ? 1 : -1];


// Client 0x440430.
void* r_CreatePaletteTable()
{
	PaletteTable *pTable;
	DDWORD i;

	pTable = (PaletteTable*)dalloc(sizeof(PaletteTable));
	pTable->m_nPalettes = 0;

	for (i=0; i < PALETTE_HASH_SIZE; i++)
	{
		dl_TieOff(&pTable->m_Buckets[i]);
	}

	return pTable;
}


// Client 0x440460. Frees the palettes and the table.
void r_DestroyPaletteTable(void *pTableIn)
{
	PaletteTable *pTable;
	DLink *pListHead, *pCur, *pNext;
	DDWORD i;

	pTable = (PaletteTable*)pTableIn;
	if (!pTable)
		return;

	for (i=0; i < PALETTE_HASH_SIZE; i++)
	{
		pListHead = &pTable->m_Buckets[i];

		pCur = pListHead->m_pNext;
		while (pCur != pListHead)
		{
			pNext = pCur->m_pNext;
			dfree(pCur->m_pData);
			pCur = pNext;
		}
	}

	dfree(pTable);
}


// Client 0x440570. TRUE if the 256 colors are the same.
static BOOL r_ComparePalettes(DDWORD *pColors1, DDWORD *pColors2)
{
	DDWORD *p1, *p2;

	for (p1=pColors1, p2=pColors2; p1 < &pColors1[256]; p1++, p2++)
	{
		if (*p1 != *p2)
			return FALSE;
	}

	return TRUE;
}


// Client 0x4404b0. The palette with this key and these colors. If the
// table does not have it, adds a new one.
void* r_FindOrAddPalette(void *pTableIn, DDWORD *pKey, DDWORD *pColors)
{
	PaletteTable *pTable;
	PaletteEntry *pEntry;
	DLink *pListHead, *pCur;

	pTable = (PaletteTable*)pTableIn;
	if (!pTable)
		return NULL;

	pListHead = &pTable->m_Buckets[pKey[0] % PALETTE_HASH_SIZE];
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pEntry = (PaletteEntry*)pCur->m_pData;
		if (pEntry->m_Key[0] == pKey[0] && pEntry->m_Key[1] == pKey[1] &&
			r_ComparePalettes(pEntry->m_Colors, pColors))
		{
			return pEntry;
		}
	}

	pEntry = (PaletteEntry*)dalloc_z(sizeof(PaletteEntry));
	memcpy(pEntry->m_Colors, pColors, sizeof(pEntry->m_Colors));
	pEntry->m_Key[0] = pKey[0];
	pEntry->m_Key[1] = pKey[1];
	pEntry->m_Link.m_pData = pEntry;
	dl_Insert(pListHead, &pEntry->m_Link);
	pTable->m_nPalettes++;
	return pEntry;
}


// Client 0x4405b0. Calls fn for each palette (fn can remove it).
void r_ForEachPalette(void *pTableIn, void (*fn)(void *pPalette, void *pUser), void *pUser)
{
	PaletteTable *pTable;
	DLink *pListHead, *pCur, *pNext;
	DDWORD i;

	pTable = (PaletteTable*)pTableIn;
	if (!pTable)
		return;

	for (i=0; i < PALETTE_HASH_SIZE; i++)
	{
		pListHead = &pTable->m_Buckets[i];

		pCur = pListHead->m_pNext;
		while (pCur != pListHead)
		{
			pNext = pCur->m_pNext;
			fn(pCur->m_pData, pUser);
			pCur = pNext;
		}
	}
}


// Client 0x440600.
// RETAIL BUG: m_nPalettes does not decrease.
void r_RemovePalette(void *pTableIn, void *pPalette)
{
	PaletteEntry *pEntry;

	pEntry = (PaletteEntry*)pPalette;
	if (pTableIn && pEntry)
	{
#ifdef LITHTECH_MODERN
		dl_Remove(&pEntry->m_Link);
		dfree(pEntry);
		((PaletteTable*)pTableIn)->m_nPalettes--;	// M-B50
#else
		dl_Remove(&pEntry->m_Link);
		dfree(pEntry);
#endif
	}
}

#endif	// LT_CLIENT_BUILD



// ------------------------------------------------------------------ //
// The world info string.
// ------------------------------------------------------------------ //

// Client 0x440630, server 0x1001b11d. Reads "AmbientLight <r> <g> <b>"
// from the world info string. The values are clamped to 0..255. If the
// key is not there, the color is 0 and the return value is FALSE.
BOOL w_GetAmbientLight(char *pInfoString, DVector *pColor)
{
	ConParse parse;

	parse.Init(pInfoString);
	VEC_INIT(*pColor);

	if (parse.ParseFind("AmbientLight", FALSE, 4))
	{
		pColor->x = (float)atof(parse.m_Args[1]);
		pColor->y = (float)atof(parse.m_Args[2]);
		pColor->z = (float)atof(parse.m_Args[3]);
		VEC_CLAMP(*pColor, 0.0f, 255.0f);
		return TRUE;
	}

	return FALSE;
}
