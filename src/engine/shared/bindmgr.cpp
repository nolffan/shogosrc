//------------------------------------------------------------------
//
//	FILE	  : bindmgr.cpp
//
//	PURPOSE	  : Loads and frees the DLLs of the engine (the shells,
//              object.lto, the resource DLLs).
//
//	CREATED	  : Client.exe 0x4014e0..0x401603; server.dll
//              0x100013ad..0x1000145f.
//
//	NOTE	  : The names are from the retail strings and the LithTech
//              3.x engine (kernel/src/sys/win/bindmgr.cpp).
//
//              Client.exe 0x401470 and 0x4014a0 are not in this file:
//              they are the vector constructor and destructor iterators
//              that the compiler makes (`ret 0x10`, a thiscall callback).
//              Blood II's CLIENT.EXE has them at the same place.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "bindmgr.h"


#define BINDTYPE_SERVER	0
#define BINDTYPE_DLL	1


typedef struct
{
	HINSTANCE	m_hInstance;
	int			m_Type;
	DDWORD		m_Unknown_0x8;	// not used (malloc(0xc): Client 0x4014f4)
} WinBind;

typedef void (*SetInstanceHandleFn)(void *handle);


// ------------------------------------------------------------------ //
// The error globals of bdefs.h. The order of .data and .bss gives the
// object (the owner is not certain):
//  - g_ReturnErrString is the first item of the engine .data (Client
//    0x4800d0, server 0x100460d0). Its string follows it, then the
//    strings of this file (server 0x100460f4 "SetInstanceHandle").
//  - g_DebugLevel is the first item of the engine .bss (Client
//    0x489d10, server 0x1004d8d0), before the .bss of c_util.cpp
//    (Client 0x489d14).
// animtracker.cpp (the first object) has no other data: it can also
// be the owner.
// ------------------------------------------------------------------ //

char	*g_ReturnErrString = "DE ERROR: %s returned %s (%s)";
int		g_DebugLevel;


// --------------------------------------------------------- //
// Main interface functions.
// --------------------------------------------------------- //

// Client 0x4014e0, server 0x100013ad.
int bm_BindModule(char *pModuleName, void **pModule)
{
	HINSTANCE hModule;
	WinBind *pBind;

	hModule = LoadLibrary(pModuleName);
	if(!hModule)
		return BIND_CANTFINDMODULE;

	pBind = (WinBind*)malloc(sizeof(WinBind));
	pBind->m_hInstance = hModule;
	pBind->m_Type = BINDTYPE_DLL;

	*pModule = pBind;
	return BIND_NOERROR;
}


// Client 0x401520, server 0x100013dc.
void bm_UnbindModule(void *hModule)
{
	WinBind *pBind = (WinBind*)hModule;

	if(pBind->m_Type == BINDTYPE_DLL)
	{
		FreeLibrary(pBind->m_hInstance);
	}

	free(pBind);
}


// Client 0x401540, server 0x100013f8.
DRESULT bm_SetInstanceHandle(void *hModule)
{
	SetInstanceHandleFn fn;
	WinBind *pBind;

	pBind = (WinBind*)hModule;
	if(!pBind)
	{
		RETURN_ERROR(1, bm_SetInstanceHandle, DE_INVALIDPARAMS);
	}

	fn = (SetInstanceHandleFn)GetProcAddress(pBind->m_hInstance, "SetInstanceHandle");
	if(fn)
	{
		fn((void*)pBind->m_hInstance);
	}

	return DE_OK;
}


// Client 0x4015a0. Not in server.dll (no user: the linker removes it).
DRESULT bm_GetInstanceHandle(void *hModule, void **pHandle)
{
	WinBind *pBind;

	pBind = (WinBind*)hModule;
	if(!pBind)
	{
		// RETAIL BUG: the error message gives the name
		// bm_SetInstanceHandle, not bm_GetInstanceHandle (the same
		// string, Client 0x480114).
#ifdef LITHTECH_MODERN
		RETURN_ERROR(1, bm_GetInstanceHandle, DE_INVALIDPARAMS);	// M-B51
#else
		RETURN_ERROR(1, bm_SetInstanceHandle, DE_INVALIDPARAMS);
#endif
	}

	*pHandle = (void*)pBind->m_hInstance;
	return DE_OK;
}


// Client 0x4015f0, server 0x1000144e.
void* bm_GetFunctionPointer(void *hModule, char *pFunctionName)
{
	WinBind *pBind = (WinBind*)hModule;

	return (void*)GetProcAddress(pBind->m_hInstance, pFunctionName);
}
