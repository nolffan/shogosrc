//------------------------------------------------------------------
//
//	FILE	  : struct_bank.cpp
//
//	PURPOSE	  : Implements the StructBank functions.
//
//	COPYRIGHT : Monolith 1997 All Rights Reserved
//
//------------------------------------------------------------------

// StdLith.lib member. Client.exe 0x464e10..0x464f3e, server.dll 0x1002b950..0x1002ba7e
// (the first member of the library).
// The source is NOLF's stdlith/struct_bank.cpp. This version uses dalloc
// and dfree of the engine (not g_DefAlloc).
// The compiler (/O2 includes /Gy) puts each function in its own COMDAT.
// The linker removes the functions that nothing calls: sb_FreeAll is not
// in the retail binaries.

// Includes....
#include "StdLith.h"


int g_bDebugStructBanks = 0;



// ----------------------------------------------------------------------- //
//	sb_Init   [Client 0x464e10]
// ----------------------------------------------------------------------- //

void sb_Init(StructBank *pBank, DWORD structSize, DWORD cacheSize)
{
	pBank->m_StructSize = structSize;
	
	pBank->m_AlignedStructSize = structSize;
	if(pBank->m_AlignedStructSize < sizeof(StructLink))
		pBank->m_AlignedStructSize = sizeof(StructLink);

	if(pBank->m_AlignedStructSize % 4 != 0)
	{
		pBank->m_AlignedStructSize += (4 - (pBank->m_AlignedStructSize % 4));
 	}
	
	pBank->m_nPages = 0;
	pBank->m_nTotalObjects = 0;
	pBank->m_CacheSize = cacheSize;
	pBank->m_PageHead = NULL;
	pBank->m_FreeListHead = NULL;
}


// ----------------------------------------------------------------------- //
//	sb_Init2   [Client 0x464e60]
// ----------------------------------------------------------------------- //

int sb_Init2(StructBank *pBank, DWORD structSize, DWORD cacheSize, DWORD nPreallocations)
{
	sb_Init(pBank, structSize, cacheSize);

	#ifdef _DEBUG
		// No preallocations if debugging..
		if(g_bDebugStructBanks)
			return 1;
	#endif

	return sb_AllocateNewStructPage(pBank, nPreallocations);
}


// ----------------------------------------------------------------------- //
//	sb_FreeAll   [not in the retail binaries: nothing calls it]
// ----------------------------------------------------------------------- //

void sb_FreeAll(StructBank *pBank)
{
	StructBankPage *pPage;
	StructLink *pStruct;
	BYTE *pDataPos;
	DWORD count;

	pBank->m_FreeListHead = NULL;

	pPage = pBank->m_PageHead;
	while(pPage)
	{
		#ifdef _DEBUG
			memset(pPage->m_Data, 0xEA, pBank->m_AlignedStructSize * pPage->m_nObjects);
		#endif

		pDataPos = (BYTE*)pPage->m_Data;
		count = pPage->m_nObjects;
		while(count--)
		{
			pStruct = (StructLink*)pDataPos;
			pStruct->m_pSLNext = pBank->m_FreeListHead;
			pBank->m_FreeListHead = pStruct;
			pDataPos += pBank->m_AlignedStructSize;
		}
		
		pPage = pPage->m_pNext;
	}
}


// ----------------------------------------------------------------------- //
//	sb_Term2   [Client 0x464e90]
// ----------------------------------------------------------------------- //

void sb_Term2(StructBank *pBank, int bCheckObjects)
{
	StructBankPage *pPage;
	StructBankPage *pNext;

	#ifdef _DEBUG
		DWORD freeListCount;
		StructLink *pCur;

		if(bCheckObjects)
		{
			// Make sure everything is freed.
			freeListCount = 0;
			for(pCur=pBank->m_FreeListHead; pCur; pCur=pCur->m_pSLNext)
			{
				++freeListCount;
			}

			ASSERT(freeListCount == pBank->m_nTotalObjects);
		}
	#endif

	pPage = pBank->m_PageHead;
	while(pPage)
	{
		pNext = pPage->m_pNext;
		dfree(pPage);
		pPage = pNext;
	}

	pBank->m_PageHead = NULL;
	pBank->m_FreeListHead = NULL;
	pBank->m_nPages = 0;
	pBank->m_nTotalObjects = 0;
}


// ----------------------------------------------------------------------- //
//	sb_Term   [Client 0x464ed0]
// ----------------------------------------------------------------------- //

void sb_Term(StructBank *pBank)
{
	sb_Term2(pBank, 0);
}


// ----------------------------------------------------------------------- //
//	sb_AllocateNewStructPage   [Client 0x464ee0]
// ----------------------------------------------------------------------- //

int sb_AllocateNewStructPage(StructBank *pBank, DWORD nAllocations)
{
	StructLink *pStruct;
	StructBankPage *pPage;
	BYTE *pDataPos;
	DWORD count;

	
	if(nAllocations == 0)
		return 1;

	// Allocate a new page.
	pPage = (StructBankPage*)dalloc((pBank->m_AlignedStructSize*nAllocations) + (sizeof(StructBankPage)-sizeof(DWORD)));
	if(!pPage)
		return 0;

	pPage->m_pNext = pBank->m_PageHead;
	pPage->m_nObjects = nAllocations;

	pBank->m_PageHead = pPage;

	++pBank->m_nPages;
	pBank->m_nTotalObjects += nAllocations;

	// Put its contents into the free list.
	pDataPos = (BYTE*)pPage->m_Data;
	count = nAllocations;
	while(count--)
	{
		pStruct = (StructLink*)pDataPos;
		pStruct->m_pSLNext = pBank->m_FreeListHead;
		pBank->m_FreeListHead = pStruct;
		pDataPos += pBank->m_AlignedStructSize;
	}

	return 1;
}
