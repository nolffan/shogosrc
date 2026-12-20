// StdLith's StructBank, in the form that SoftSnd.dll and soft.ren link
// (1998). It is the form of nolfsrc's lithshared/stdlith/struct_bank.h
// without sb_IsObjectAllocated. The pages come from dalloc and go
// back to dfree; the binary that links this library defines them.
//
// VC5 /O2 is sensitive to the declarations that a file sees. With
// <string.h> and sb_Allocate_z here (as nolfsrc has them),
// sb_AllocateNewStructPage and SoftSnd's CSoundStream::Read are the same
// as retail. With sb_FreeAll only, CSoundStream::Read is not.

#ifndef __STRUCTBANK_H__
#define __STRUCTBANK_H__

	// For the memset of sb_Allocate_z.
	#include <string.h>

	#ifndef __STDLITH_DEFS__
	#define __STDLITH_DEFS__
		typedef unsigned long	DWORD;
		typedef unsigned char	BYTE;
		#ifndef NULL
			#define NULL 0
		#endif
	#endif

	// Defined by the binary that links StdLith.
	void*	dalloc(unsigned long size);
	void	dfree(void *ptr);


	typedef struct StructLink_t
	{
		struct StructLink_t *m_pSLNext;
	} StructLink;


	typedef struct StructBankPage_t
	{
		struct StructBankPage_t	*m_pNext;
		unsigned long	m_nObjects; // How many objects are in this page?
		DWORD			m_Data[1];
	} StructBankPage;


	typedef struct StructBank_t
	{
		// Struct size.
		unsigned long	m_StructSize;
		
		// The actual size we allocate with (aligned to 4 bytes and with 4 bytes
		// extra for the StructLink).
		unsigned long	m_AlignedStructSize;
		
		// How many structs per page.
		unsigned long	m_CacheSize;

		// How many pages have we allocated?
		unsigned long	m_nPages;
		
		// Total number of objects this StructBank has allocated.
		unsigned long	m_nTotalObjects;

		// The first page.
		StructBankPage	*m_PageHead;

		// The free list.
		StructLink		*m_FreeListHead;
	} StructBank;


	// Internal.. don't call this.
	int sb_AllocateNewStructPage(StructBank *pBank, unsigned long nAllocations);

	// Initialize.. pass in the size of your structure and how much to cache.
	void sb_Init(StructBank *pBank, unsigned long structSize, unsigned long cacheSize);
	
	// Initialize and preallocate some (to avoid allocation the first time).
	int sb_Init2(StructBank *pBank, unsigned long structSize, unsigned long cacheSize,
		unsigned long nPreallocations);

	// Puts all the structures of all the pages in the free list.
	void sb_FreeAll(StructBank *pBank);

	// Shutdown.
	void sb_Term(StructBank *pBank);
	void sb_Term2(StructBank *pBank, int bCheckObjects);

	// Allocate an instance.
	inline void* sb_Allocate(StructBank *pBank)
	{
		StructLink *pRet;

		pRet = pBank->m_FreeListHead;
		if(!pRet)
		{
			sb_AllocateNewStructPage(pBank, pBank->m_CacheSize);
			pRet = pBank->m_FreeListHead;
			if(!pRet)
				return 0;
		}

		pBank->m_FreeListHead = pRet->m_pSLNext;
		return pRet;
	}

	// Allocate a zero-initted instance.
	inline void* sb_Allocate_z(StructBank *pBank)
	{
		StructLink *pRet;

		pRet = pBank->m_FreeListHead;
		if(!pRet)
		{
			sb_AllocateNewStructPage(pBank, pBank->m_CacheSize);
			pRet = pBank->m_FreeListHead;
			if(!pRet)
				return 0;
		}

		pBank->m_FreeListHead = pRet->m_pSLNext;
		memset(pRet, 0, pBank->m_StructSize);
		return pRet;
	}

	inline void sb_Free(StructBank *pBank, void *pObj)
	{
		StructLink *pLink = (StructLink*)pObj;

		pLink->m_pSLNext = pBank->m_FreeListHead;
		pBank->m_FreeListHead = pLink;
	}

#endif
