//------------------------------------------------------------------
//
//	FILE	  : bindmgr.h
//
//	PURPOSE	  : The DLL binding of the engine (shared/bindmgr.cpp).
//              The 3.x names.
//
//------------------------------------------------------------------

#ifndef __BINDMGR_H__
#define __BINDMGR_H__


	// The return codes of bm_BindModule.
	#define BIND_NOERROR			-1
	#define BIND_CANTFINDMODULE		0

	// Loads the DLL. Gives BIND_. Client 0x4014e0, server 0x100013ad.
	int			bm_BindModule(char *pModuleName, void **pModule);

	// Client 0x401520, server 0x100013dc.
	void		bm_UnbindModule(void *hModule);

	// Gives the instance handle to the DLL. Client 0x401540, server
	// 0x100013f8.
	DRESULT		bm_SetInstanceHandle(void *hModule);

	// Gets the instance handle of the DLL. Client 0x4015a0 (not in
	// server.dll: no user, the linker removes it).
	DRESULT		bm_GetInstanceHandle(void *hModule, void **pHandle);

	// Client 0x4015f0, server 0x1000144e.
	void*		bm_GetFunctionPointer(void *hModule, char *pFunctionName);


#endif  // __BINDMGR_H__
