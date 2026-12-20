//------------------------------------------------------------------
//
//	FILE	  : shellbind.h
//
//	PURPOSE	  : The binding to a shell DLL (cshell.dll, the server
//              shell, sres.dll): the module and its two functions
//              (shellbind.cpp).
//
//	NOTE	  : Ours. The file name is the survey's. The names are
//              ours (the shb_ prefix: sb_ is the struct bank's).
//
//------------------------------------------------------------------

#ifndef __SHELLBIND_H__
#define __SHELLBIND_H__


	#include "bdefs.h"


	// A loaded shell DLL. shb_LoadModule allocates 12 bytes (server
	// 0x1002876f: malloc(0xc), not dalloc).
	struct ShellBinding
	{
		void		*m_hModule;		// +0x00 the bindmgr module (server 0x1002877a)
		void		*m_pCreateFn;	// +0x04 the first output of Get<name>Functions (server 0x1002877f)
		void		*m_pDeleteFn;	// +0x08 the second output (server 0x10028785)
	};

	typedef char __check_ShellBinding[(sizeof(ShellBinding) == 0xc) ? 1 : -1];


	// The status codes of shb_LoadModule (the CB_ codes of classbind.h).
	#define SHB_OK				-1
	#define SHB_CANTFINDMODULE	0	// From bm_BindModule (server 0x100286eb).
	#define SHB_NOTSHELLMODULE	1	// No Get<name>Functions or Get<name>Version (server 0x10028743).
	#define SHB_VERSIONMISMATCH	2	// (server 0x10028753)


	// Client 0x455a70, server 0x100286d4. Binds pModuleName and calls
	// its "Get<pShellName>Version" and "Get<pShellName>Functions".
	// The version that the DLL gives goes to *pVersion.
	int		shb_LoadModule(char *pModuleName, char *pShellName, ShellBinding **ppBinding,
				int version, int *pVersion);

	// Client 0x455ba0, server 0x10028793.
	void	shb_UnloadModule(ShellBinding *pBinding);

	// Client 0x455bc0, server 0x100287a9.
	void	shb_GetFunctions(ShellBinding *pBinding, void **ppCreateFn, void **ppDeleteFn);

	// Client 0x455be0, server 0x100287c0. The bindmgr module.
	void*	shb_GetModule(ShellBinding *pBinding);


#endif  // __SHELLBIND_H__
