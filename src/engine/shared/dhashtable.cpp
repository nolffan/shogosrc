//------------------------------------------------------------------
//
//	FILE	  : dhashtable.cpp
//
//	PURPOSE	  : The hash table of the engine. The console, the class
//              manager, the file managers and the server use it.
//
//	CREATED	  : Client.exe 0x41d350..0x41d99a; server.dll
//              0x100088ed..0x10008e0a.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (shared/src/dhashtable.cpp), which has the same code.
//              SPLIT.md gives this range to dplaydriver.cpp; the
//              static initializer at the start (the element bank) is
//              the dplaydriver entry of the .CRT$XCU table.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "dlink.h"
#include "object_bank.h"
#include "dhashtable.h"


// ------------------------------------------------------------ //
// Structures.
// ------------------------------------------------------------ //

typedef DDWORD (*GetCodeFn)(void *pData, DDWORD dataLen);
typedef int (*CompareKeyFn)(void *pData1, void *pData2, DDWORD dataLen);

struct HashTable;

struct MapEntry
{
	HashTable		*m_pHashTable;		// +0x00
	DDWORD			m_Index;			// +0x04
	DDWORD			m_nElements;		// +0x08
	DLink			m_Elements;			// +0x0c
};

struct HashElement
{
	DLink			m_Link;				// +0x00
	MapEntry		*m_pMapEntry;		// +0x0c
	void			*m_pUser;			// +0x10
	unsigned short	m_KeySize;			// +0x14
	char			m_Key[2];			// +0x16
};

struct HashTable
{
	int				m_HashType;			// +0x00
	DDWORD			m_nCollisions;		// +0x04
	DDWORD			m_MapSize;			// +0x08
	MapEntry		m_Map[1];			// +0x0c
};


// ------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------ //

// The elements of the HASH_2BYTENUMBER tables (Client 0x48b150, server
// 0x1004dd58; the static initializer is Client 0x41d350).
static ObjectBank<HashElement> g_HashElementBank(32, 64);

static GetCodeFn g_GetHashCodeFns[NUM_HASH_TYPES];		// Client 0x48b170
static CompareKeyFn g_CompareKeyFns[NUM_HASH_TYPES];	// Client 0x48b180


// ------------------------------------------------------------ //
// Internal functions.
// ------------------------------------------------------------ //

inline char hs_Toupper(char theChar)
{
	if(theChar >= 'a' && theChar <= 'z')
		return 'A' + (theChar - 'a');
	else
		return theChar;
}


// Client 0x41d470.
static DDWORD hs_GetCode_2ByteNumber(void *pData, DDWORD dataLen)
{
	return *((unsigned short*)pData);
}


// Client 0x41d480.
static DDWORD hs_GetCode_StringNoCase(void *pData, DDWORD dataLen)
{
	char *pCurByte;
	DDWORD sum, i;

	sum = 0;

	pCurByte = (char*)pData;
	for(i=0; i < dataLen; i++)
	{
		sum += ((DDWORD)hs_Toupper(*pCurByte)) * i;
		++pCurByte;
	}

	return sum;
}


// Client 0x41d4c0.
static DDWORD hs_GetCode_Raw(void *pData, DDWORD dataLen)
{
	char *pCurByte;
	DDWORD sum, i;

	sum = 0;

	pCurByte = (char*)pData;
	for(i=0; i < dataLen; i++)
	{
		sum += ((DDWORD)*pCurByte) * i;
		++pCurByte;
	}

	return sum;
}


inline char hs_FilenameChar(char theChar)
{
	theChar = hs_Toupper(theChar);
	if(theChar == '/')
		theChar = '\\';

	return theChar;
}


// Client 0x41d4f0.
static DDWORD hs_GetCode_Filename(void *pData, DDWORD dataLen)
{
	char *pCurByte;
	DDWORD sum, i;

	sum = 0;

	pCurByte = (char*)pData;
	for(i=0; i < dataLen; i++)
	{
		sum += ((DDWORD)hs_FilenameChar(*pCurByte)) * i;
		++pCurByte;
	}

	return sum;
}


// Client 0x41d530.
static int hs_CompareKey_2ByteNumber(void *pData1, void *pData2, DDWORD dataLen)
{
	unsigned short num1, num2;

	num1 = *((unsigned short*)pData1);
	num2 = *((unsigned short*)pData2);

	return num1 == num2;
}


// Client 0x41d550.
static int hs_CompareKey_StringNoCase(void *pData1, void *pData2, DDWORD dataLen)
{
	char *pEndKey1, *pKey1, *pKey2;

	pKey1 = (char*)pData1;
	pKey2 = (char*)pData2;
	pEndKey1 = pKey1 + dataLen;

	while(pKey1 < pEndKey1)
	{
		if(hs_Toupper(*pKey1) != hs_Toupper(*pKey2))
			return 0;

		++pKey1;
		++pKey2;
	}

	return 1;
}


// Client 0x41d5a0.
static int hs_CompareKey_Raw(void *pData1, void *pData2, DDWORD dataLen)
{
	char *pEndKey1, *pKey1, *pKey2;

	pKey1 = (char*)pData1;
	pKey2 = (char*)pData2;
	pEndKey1 = pKey1 + dataLen;

	while(pKey1 < pEndKey1)
	{
		if(*pKey1 != *pKey2)
			return 0;

		++pKey1;
		++pKey2;
	}

	return 1;
}


// Client 0x41d5e0.
static int hs_CompareKey_Filename(void *pData1, void *pData2, DDWORD dataLen)
{
	char *pEndKey1, *pKey1, *pKey2;

	pKey1 = (char*)pData1;
	pKey2 = (char*)pData2;
	pEndKey1 = pKey1 + dataLen;

	while(pKey1 < pEndKey1)
	{
		if(hs_FilenameChar(*pKey1) != hs_FilenameChar(*pKey2))
			return 0;

		++pKey1;
		++pKey2;
	}

	return 1;
}


// Client 0x41d940, server 0x10008db9.
static DLink* hs_SeekToNext(MapEntry *pMapEntry, DLink *pCur)
{
	while(1)
	{
		pCur = pCur->m_pNext;

		// At the end of this entry, go to the next map entry.
		if(pCur == &pMapEntry->m_Elements)
		{
			if(pMapEntry->m_Index == (pMapEntry->m_pHashTable->m_MapSize-1))
			{
				// All thru..
				return 0;
			}
			else
			{
				++pMapEntry;
				pCur = &pMapEntry->m_Elements;
			}
		}
		else
			break;
	}

	return pCur;
}


inline int hs_CompareKeys(HashTable *pTable, char *pKey1, char *pKey2, DDWORD len)
{
	return g_CompareKeyFns[pTable->m_HashType](pKey1, pKey2, len);
}


// Client 0x41d770, server 0x10008c3f.
static DDWORD hs_GetMapEntryIndex(HashTable *pTable, void *pKey, DDWORD keyLen)
{
	DDWORD sum;

	sum = g_GetHashCodeFns[pTable->m_HashType](pKey, keyLen);
	sum %= pTable->m_MapSize - 1;
	return sum;
}


// ------------------------------------------------------------ //
// Interface functions.
// ------------------------------------------------------------ //

// Client 0x41d3a0, server 0x10008926.
HHashTable* hs_CreateHashTable(DDWORD mapSize, int hashType)
{
	HashTable *pTable;
	DDWORD size, i;

	if(mapSize == 0)
		return 0;

	if(hashType < 0 || hashType >= NUM_HASH_TYPES)
		return 0;

	size = sizeof(HashTable) + (sizeof(MapEntry) * (mapSize-1));
	pTable = (HashTable*)dalloc(size);
	memset(pTable, 0, size);
	pTable->m_HashType = hashType;

	pTable->m_MapSize = mapSize;
	for(i=0; i < mapSize; i++)
	{
		pTable->m_Map[i].m_pHashTable = pTable;
		pTable->m_Map[i].m_Index = i;
		dl_TieOff(&pTable->m_Map[i].m_Elements);
	}

	// Set up the function tables.
	g_GetHashCodeFns[HASH_2BYTENUMBER] = hs_GetCode_2ByteNumber;
	g_GetHashCodeFns[HASH_STRING_NOCASE] = hs_GetCode_StringNoCase;
	g_GetHashCodeFns[HASH_RAW] = hs_GetCode_Raw;
	g_GetHashCodeFns[HASH_FILENAME] = hs_GetCode_Filename;

	g_CompareKeyFns[HASH_2BYTENUMBER] = hs_CompareKey_2ByteNumber;
	g_CompareKeyFns[HASH_STRING_NOCASE] = hs_CompareKey_StringNoCase;
	g_CompareKeyFns[HASH_RAW] = hs_CompareKey_Raw;
	g_CompareKeyFns[HASH_FILENAME] = hs_CompareKey_Filename;

	return (HHashTable*)pTable;
}


// Client 0x41d640, server 0x10008b52.
void hs_DestroyHashTable(HHashTable *hTable)
{
	HashTable *pTable;
	HashElement *pElement;
	DLink *pCur, *pNext;
	DDWORD i;

	if(!hTable)
		return;

	pTable = (HashTable*)hTable;

	// Free all the elements.
	for(i=0; i < pTable->m_MapSize; i++)
	{
		pCur = pTable->m_Map[i].m_Elements.m_pNext;
		while(pCur != &pTable->m_Map[i].m_Elements)
		{
			pNext = pCur->m_pNext;
			pElement = (HashElement*)pCur->m_pData;

			if(pTable->m_HashType == HASH_2BYTENUMBER)
			{
				g_HashElementBank.Free(pElement);
			}
			else
			{
				dfree(pElement);
			}

			pCur = pNext;
		}
	}

	// Free the table.
	dfree(pTable);
}


// Not in the images (no caller).
DDWORD hs_GetNumCollisions(HHashTable *hTable)
{
	if(!hTable)
		return 0;

	return ((HashTable*)hTable)->m_nCollisions;
}


// Client 0x41d6b0, server 0x10008bb4.
HHashElement* hs_AddElement(HHashTable *hTable, void *pKey, DDWORD keyLen)
{
	HashTable *pTable;
	DDWORD mapEl;
	HashElement *pElement;
	MapEntry *pMapEntry;

	if(!hTable)
		return 0;

	pTable = (HashTable*)hTable;
	mapEl = hs_GetMapEntryIndex(pTable, pKey, keyLen);
	pMapEntry = &pTable->m_Map[mapEl];

	if(pTable->m_HashType == HASH_2BYTENUMBER)
	{
		pElement = g_HashElementBank.Allocate();
	}
	else
	{
		pElement = (HashElement*)dalloc(sizeof(HashElement) + (((int)keyLen)-2));
	}

	pElement->m_KeySize = (unsigned short)keyLen;
	memcpy(pElement->m_Key, pKey, keyLen);
	pElement->m_pUser = 0;
	pElement->m_pMapEntry = pMapEntry;
	pElement->m_Link.m_pData = pElement;

	dl_Insert(&pMapEntry->m_Elements, &pElement->m_Link);
	++pMapEntry->m_nElements;

	if(pMapEntry->m_nElements > 1)
	{
		++pTable->m_nCollisions;
	}

	return (HHashElement*)pElement;
}


// Client 0x41d7a0, server 0x10008c63.
void hs_RemoveElement(HHashTable *hTable, HHashElement *hElement)
{
	HashElement *pElement;
	HashTable *pTable;

	if(!hTable)
		return;
	if(!hElement)
		return;

	pTable = (HashTable*)hTable;

	pElement = (HashElement*)hElement;
	pElement->m_pMapEntry->m_nElements--;
	dl_Remove(&pElement->m_Link);
	if(pTable->m_HashType == HASH_2BYTENUMBER)
	{
		g_HashElementBank.Free(pElement);
	}
	else
	{
		dfree(pElement);
	}
}


// Client 0x41d7f0, server 0x10008ca5.
HHashElement* hs_FindElement(HHashTable *hTable, void *pKey, DDWORD keyLen)
{
	HashTable *pTable;
	DDWORD mapEl;
	MapEntry *pMapEntry;
	HashElement *pElement;
	DLink *pCur;

	if(!hTable)
		return 0;

	pTable = (HashTable*)hTable;

	mapEl = hs_GetMapEntryIndex(pTable, pKey, keyLen);
	pMapEntry = &pTable->m_Map[mapEl];

	pCur = pMapEntry->m_Elements.m_pNext;
	while(pCur != &pMapEntry->m_Elements)
	{
		pElement = (HashElement*)pCur->m_pData;

		if(pElement->m_KeySize == keyLen)
		{
			if(hs_CompareKeys(pTable, pElement->m_Key, (char*)pKey, keyLen))
				return (HHashElement*)pElement;
		}

		pCur = pCur->m_pNext;
	}

	return 0;
}


// Client 0x41d870, server 0x10008d0f.
HHashElement* hs_FindNextElement(HHashTable *hTable, HHashElement *hInElement, void *pKey, DDWORD keyLen)
{
	HashTable *pTable;
	MapEntry *pMapEntry;
	HashElement *pElement, *pInElement;
	DLink *pCur;

	if(!hTable || !hInElement)
		return 0;

	pInElement = (HashElement*)hInElement;
	pTable = (HashTable*)hTable;
	pMapEntry = pInElement->m_pMapEntry;

	pCur = pInElement->m_Link.m_pNext;
	while(pCur != &pMapEntry->m_Elements)
	{
		pElement = (HashElement*)pCur->m_pData;

		if(pElement->m_KeySize == keyLen)
		{
			if(hs_CompareKeys(pTable, pElement->m_Key, (char*)pKey, keyLen))
				return (HHashElement*)pElement;
		}

		pCur = pCur->m_pNext;
	}

	return 0;
}


// Client 0x41d8e0, server 0x10008d68.
void* hs_GetElementKey(HHashElement *hElement, DDWORD *pKeyLen)
{
	if(!hElement)
		return 0;

	if(pKeyLen)
		*pKeyLen = ((HashElement*)hElement)->m_KeySize;

	return ((HashElement*)hElement)->m_Key;
}


// Client 0x41d900, server 0x10008d83.
void* hs_GetElementUserData(HHashElement *hElement)
{
	if(!hElement)
		return 0;

	return ((HashElement*)hElement)->m_pUser;
}


// Client 0x41d910, server 0x10008d90.
void hs_SetElementUserData(HHashElement *hElement, void *pUser)
{
	if(!hElement)
		return;

	((HashElement*)hElement)->m_pUser = pUser;
}


// Client 0x41d920, server 0x10008da0.
HHashIterator* hs_GetFirstElement(HHashTable *hTable)
{
	DLink *pIterator;
	HashTable *pTable;

	if(!hTable)
		return 0;

	pTable = (HashTable*)hTable;
	pIterator = &pTable->m_Map[0].m_Elements;
	return (HHashIterator*)hs_SeekToNext(&pTable->m_Map[0], pIterator);
}


// Client 0x41d970, server 0x10008de3.
HHashElement* hs_GetNextElement(HHashIterator *&pIterator)
{
	DLink *pRet;

	// The retail code tests the address of the reference too.
	if(!&pIterator || !pIterator)
		return 0;

	pRet = (DLink*)(pIterator);

	pIterator = (HHashIterator*)hs_SeekToNext(((HashElement*)pRet)->m_pMapEntry, pRet);
	return (HHashElement*)pRet->m_pData;
}
