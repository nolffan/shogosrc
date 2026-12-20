//------------------------------------------------------------------
//
//	FILE	  : classbind.h
//
//	PURPOSE	  : The binding to the object DLL (object.lto): the
//              loaded module and its ClassDefs (classbind.cpp).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (shared/src/classbind.h). The layout is from the retail
//              code (the proof is at each field).
//
//              The cb_ functions are at server 0x1000145f..0x100015bb.
//              The survey puts the file boundary of classbind.cpp and
//              classmgr.cpp at 0x10001544, but the functions from
//              0x10001544 to 0x100015ba are cb_ functions too.
//
//------------------------------------------------------------------

#ifndef __CLASSBIND_H__
#define __CLASSBIND_H__


	#include "bdefs.h"
	#include "serverobj_de.h"


	// The loaded object DLL. cb_LoadModule allocates 0x14 bytes
	// (server 0x10001490: malloc(0x14), not dalloc).
	struct ClassBindModule
	{
		DDWORD		m_Unknown_0x00[2];	// +0x00 not known
		void		*m_hModule;			// +0x08 the bindmgr module (server 0x100014a3 cb_LoadModule, 0x10001549 cb_UnloadModule)
		ClassDef	**m_pClassDefs;		// +0x0c from ObjectDLLSetup (server 0x100014af cb_LoadModule, 0x10001563 cb_GetClassDefs)
		int			m_nClassDefs;		// +0x10 (server 0x100014a6 cb_LoadModule, 0x1000155b cb_GetNumClassDefs)
	};

	typedef char __check_ClassBindModule[(sizeof(ClassBindModule) == 0x14) ? 1 : -1];


	// The CB_ status codes of cb_LoadModule. -1 is OK (server
	// 0x100014e1); 1: no ObjectDLLSetup; 2: the version is wrong.
	#define CB_OK				-1
	#define CB_CANTFINDMODULE	0	// From bm_BindModule (server 0x10001474).
	#define CB_NOTCLASSMODULE	1	// (server 0x1000148b)
	#define CB_VERSIONMISMATCH	2	// (server 0x100014bf)


	// Server 0x1000145f. Loads the module and calls its ObjectDLLSetup.
	int			cb_LoadModule(char *pModuleName, void *pSetupParam, ClassBindModule **ppModule, int *pVersion);

	// Server 0x10001544.
	void		cb_UnloadModule(ClassBindModule *hModule);

	// Server 0x1000155b, 0x10001563.
	int			cb_GetNumClassDefs(ClassBindModule *hModule);
	ClassDef**	cb_GetClassDefs(ClassBindModule *hModule);

	// Server 0x1000156b: a strcmp on ClassDef::m_ClassName.
	ClassDef*	cb_FindClass(ClassBindModule *hModule, char *pClassName);

	// Client 0x402b30, server 0x100015a2: the first class of the parent
	// chain (pClass first) that has one of the flags, or NULL.
	ClassDef*	cb_IsClassFlagSet(ClassBindModule *hModule, ClassDef *pClass, DDWORD flags);


#endif  // __CLASSBIND_H__
