//------------------------------------------------------------------
//
//	FILE	  : de_memory.cpp
//
//	PURPOSE	  : The engine's memory functions (dalloc, dfree) and the
//              memory handlers that free memory when an allocation
//              fails.
//
//	CREATED	  : Client.exe 0x41b6e0..0x41b8da; server.dll
//              0x10007dc3..0x10007ee7. (The functions before them,
//              Client 0x41b670 and server 0x10007d84, are
//              de_mainworld.cpp code.)
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (kernel/mem/src/sys/win/de_memory.cpp). LithTech 1.0
//              does not keep the size of each block. Its memory
//              handlers (a list that dalloc calls before it tries a
//              second time) are not in 3.x: those names are ours.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include <new.h>


// Defined in other files (to headers at integration)

	// dsys_interface.cpp.
	void	dsi_OnMemoryFailure();		// Client 0x4210b0, server 0x1000ad67


// ------------------------------------------------------------------ //
// Structures.
// ------------------------------------------------------------------ //

typedef void (*MemHandlerFn)(void *pUser);

// One memory handler (name ours). 12 bytes (Client 0x41b7d0).
struct MemHandler
{
	MemHandlerFn	m_Fn;		// +0x00
	void			*m_pUser;	// +0x04
	MemHandler		*m_pNext;	// +0x08
};


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

static DDWORD		g_MemoryUsage;			// Client 0x48b050, server 0x1004dc98
static _PNH			g_OldNewHandler;		// Client 0x48b054, server 0x1004dc9c
DDWORD				g_nTotalFrees;			// Client 0x48b058, server 0x1004dca0
static MemHandler	*g_pMemHandlers;		// Client 0x48b05c, server 0x1004dca4
DDWORD				g_nTotalAllocations;	// Client 0x48b060, server 0x1004dca8
static DDWORD		g_nAllocations;			// Client 0x48b064, server 0x1004dcac
static int			g_MemRefCount=0;		// Client 0x48b068, server 0x1004dcb0


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x41b6e0 (server.dll has no copy: no caller).
void dm_HeapCompact()
{
	HANDLE hHeap;

	if(hHeap = GetProcessHeap())
	{
		HeapCompact(hHeap, 0);
	}
}


// Client 0x41b750, server 0x10007e04.
static int dm_NewHandler(size_t size)
{
	dsi_OnMemoryFailure();
	return 0;
}


// Client 0x41b700, server 0x10007dc3.
void dm_Init()
{
	if(g_MemRefCount == 0)
	{
		g_pMemHandlers = NULL;
		g_OldNewHandler = _set_new_handler(dm_NewHandler);

		g_MemoryUsage = 0;
		g_nAllocations = 0;
		g_nTotalAllocations = g_nTotalFrees = 0;
	}

	g_MemRefCount++;
}


// Client 0x41b760, server 0x10007e0c.
void dm_Term()
{
	MemHandler *pCur, *pNext;

	g_MemRefCount--;
	if(g_MemRefCount == 0)
	{
		// Free the memory handlers.
		pCur = g_pMemHandlers;
		while(pCur)
		{
			pNext = pCur->m_pNext;
			free(pCur);
			pCur = pNext;
		}

		// Restore the old new handler.
		_set_new_handler(g_OldNewHandler);

		g_MemoryUsage = 0;
		g_nAllocations = 0;
	}
}


// Client 0x41b7b0 (server.dll has no copy).
DDWORD dm_GetBytesAllocated()
{
	return g_MemoryUsage;
}


// Client 0x41b7c0 (server.dll has no copy).
DDWORD dm_GetNumAllocations()
{
	return g_nAllocations;
}


// Client 0x41b7d0 (server.dll has no copy). Adds a function that
// dalloc calls when an allocation fails (name ours). CClientMgr adds
// one (Client 0x40ecee).
void dm_AddMemoryHandler(MemHandlerFn fn, void *pUser)
{
	MemHandler *pHandler;

	pHandler = (MemHandler*)malloc(sizeof(MemHandler));
	if(pHandler)
	{
		pHandler->m_Fn = fn;
		pHandler->m_pUser = pUser;
		pHandler->m_pNext = g_pMemHandlers;
		g_pMemHandlers = pHandler;
	}
}


// Client 0x41b860, server 0x10007e8d (name ours).
static void dm_CallMemoryHandlers()
{
	MemHandler *pCur;

	for(pCur=g_pMemHandlers; pCur; pCur=pCur->m_pNext)
	{
		pCur->m_Fn(pCur->m_pUser);
	}
}


// Client 0x41b800, server 0x10007e4a.
void* dalloc(unsigned long size)
{
	char *ptr;

	if(size == 0)
		return NULL;

	ptr = (char*)malloc(size);
	if(!ptr)
	{
		// Let the memory handlers free memory, then try again.
		dm_CallMemoryHandlers();

		ptr = (char*)malloc(size);
		if(!ptr)
		{
			dsi_OnMemoryFailure();
		}
	}

	++g_nAllocations;
	++g_nTotalAllocations;

	return ptr;
}


// Client 0x41b880, server 0x10007ea5.
void* dalloc_z(unsigned long size)
{
	void *ret;

	ret = dalloc(size);
	if(ret)
	{
		memset(ret, 0, size);
	}

	return ret;
}


// Client 0x41b8b0, server 0x10007ec9.
void dfree(void *ptr)
{
	if(!ptr)
		return;

	--g_nAllocations;
	++g_nTotalFrees;

	free(ptr);
}
