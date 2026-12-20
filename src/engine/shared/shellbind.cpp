//------------------------------------------------------------------
//
//	FILE	  : shellbind.cpp
//
//	PURPOSE	  : Binds a shell DLL and gets its two functions
//              ("Get<name>Functions") after a version check
//              ("Get<name>Version").
//
//	NOTE	  : In both binaries. Client.exe 0x455a70..0x455be7,
//              server.dll 0x100286d4..0x100287c7. The file name is
//              the survey's (?shellbind.cpp). Client.exe 0x455a40 is
//              not in this file (it is setupobject.cpp's), and
//              Client.exe 0x455be0 is in this file (it is not
//              shellnet.cpp's: its twin, server 0x100287c0, is
//              between this file and smoveabstract.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "shellbind.h"


// Defined in other files (to headers at integration)

	// bindmgr.cpp (names from the retail strings and the 3.x engine).
	int			bm_BindModule(char *pModuleName, void **pModule);		// Client 0x4014e0, server 0x100013ad
	void		bm_UnbindModule(void *hModule);							// Client 0x401520, server 0x100013dc
	DRESULT		bm_SetInstanceHandle(void *hModule);					// Client 0x401540, server 0x100013f8
	void*		bm_GetFunctionPointer(void *hModule, char *pFunctionName);	// Client 0x4015f0, server 0x1000144e


// The two functions of the shell DLL.
typedef void (*GetShellFunctionsFn)(void **ppCreateFn, void **ppDeleteFn);
typedef int (*GetShellVersionFn)();


// ----------------------------------------------------------------------- //
// Client 0x455a70, server 0x100286d4.
// ----------------------------------------------------------------------- //
int shb_LoadModule(char *pModuleName, char *pShellName, ShellBinding **ppBinding,
	int version, int *pVersion)
{
	void *hModule;
	char funcName[100];
	void *pCreateFn, *pDeleteFn;
	GetShellFunctionsFn pGetFunctions;
	GetShellVersionFn pGetVersion;
	ShellBinding *pBinding;

	if (!bm_BindModule(pModuleName, &hModule))
		return SHB_CANTFINDMODULE;

	bm_SetInstanceHandle(hModule);

	sprintf(funcName, "Get%sFunctions", pShellName);
	pGetFunctions = (GetShellFunctionsFn)bm_GetFunctionPointer(hModule, funcName);
	if (!pGetFunctions)
	{
		bm_UnbindModule(hModule);
		return SHB_NOTSHELLMODULE;
	}

	sprintf(funcName, "Get%sVersion", pShellName);
	pGetVersion = (GetShellVersionFn)bm_GetFunctionPointer(hModule, funcName);
	if (!pGetVersion)
	{
		bm_UnbindModule(hModule);
		return SHB_NOTSHELLMODULE;
	}

	*pVersion = pGetVersion();
	if (*pVersion != version)
	{
		bm_UnbindModule(hModule);
		return SHB_VERSIONMISMATCH;
	}

	pGetFunctions(&pCreateFn, &pDeleteFn);

	pBinding = (ShellBinding*)malloc(sizeof(ShellBinding));
	pBinding->m_hModule = hModule;
	pBinding->m_pCreateFn = pCreateFn;
	pBinding->m_pDeleteFn = pDeleteFn;
	*ppBinding = pBinding;

	return SHB_OK;
}


// Client 0x455ba0, server 0x10028793.
void shb_UnloadModule(ShellBinding *pBinding)
{
	bm_UnbindModule(pBinding->m_hModule);
	free(pBinding);
}


// Client 0x455bc0, server 0x100287a9.
void shb_GetFunctions(ShellBinding *pBinding, void **ppCreateFn, void **ppDeleteFn)
{
	*ppCreateFn = pBinding->m_pCreateFn;
	*ppDeleteFn = pBinding->m_pDeleteFn;
}


// Client 0x455be0, server 0x100287c0.
void* shb_GetModule(ShellBinding *pBinding)
{
	return pBinding->m_hModule;
}
