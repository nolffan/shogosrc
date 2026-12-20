// StdLith's StructBank, as SoftSnd.dll links it: 0x1000eac0 .. 0x1000ebf0
// (five functions, VC5 /O2), and soft.ren: 0x100284c0 .. 0x10028630 (six
// functions: also sb_FreeAll, which SoftSnd.dll does not call). It is
// nolfsrc's lithshared/stdlith/struct_bank.cpp without
// sb_IsObjectAllocated, and with dalloc/dfree in place of g_DefAlloc.


// Includes...

#include "struct_bank.h"


// Functions...

// 0x1000eac0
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


// 0x1000eb10
int sb_Init2(StructBank *pBank, DWORD structSize, DWORD cacheSize, DWORD nPreallocations)
{
	sb_Init(pBank, structSize, cacheSize);
	return sb_AllocateNewStructPage(pBank, nPreallocations);
}


// soft.ren 0x10028540 (SoftSnd.dll does not call it: its link removes it)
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


// 0x1000eb40
void sb_Term2(StructBank *pBank, int bCheckObjects)
{
	StructBankPage *pPage;
	StructBankPage *pNext;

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


// 0x1000eb80
void sb_Term(StructBank *pBank)
{
	sb_Term2(pBank, 0);
}


// 0x1000eb90 (soft.ren 0x100285d0)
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
