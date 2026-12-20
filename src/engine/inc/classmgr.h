//------------------------------------------------------------------
//
//	FILE	  : classmgr.h
//
//	PURPOSE	  : CClassMgr: the classes of the object DLL, their
//              object banks and the server shell (classmgr.cpp).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (server/src/classmgr.h). The layout is from the retail
//              code (the proof is at each field). CServerMgr has one
//              (+0x344); g_pClassMgr points to it.
//
//------------------------------------------------------------------

#ifndef __CLASSMGR_H__
#define __CLASSMGR_H__


	#include "bdefs.h"
	#include "struct_bank.h"
	#include "servershell_de.h"
	#include "classbind.h"


	class CServerMgr;
	class HHashTable;


	// The data of one class. The array CClassMgr::m_ClassDatas has
	// 0x3c bytes for each class (server 0x100017e3 InitExtraClassData:
	// `imul esi,esi,0x3c`). ClassDef::m_pInternal[m_ClassIndex] points
	// to it.
	struct CClassData
	{
		DDWORD		m_Unknown_0x00[2];	// +0x00 not known (LithTech 3.x: a CGLLNode)
		StructBank	m_ObjectBank;		// +0x08 the objects of the class (server 0x10001829 InitExtraClassData, 0x10001a08)
		ClassDef	*m_pClass;			// +0x24 (server 0x10001832 InitExtraClassData)
		D_WORD		m_ClassID;			// +0x28 the index (server 0x10001835 InitExtraClassData)
		D_WORD		m_Unknown_0x2a;		// +0x2a not known
		DDWORD		m_Unknown_0x2c[3];	// +0x2c not known
		LTObject	*m_pStaticObject;	// +0x38 for CF_STATIC classes (server 0x1000199b: its address goes to sm_AddObjectToWorld)
	};

	typedef char __check_CClassData[(sizeof(CClassData) == 0x3c) ? 1 : -1];


	// 0x34 bytes: the constructor and Init clear 0x34 bytes (server
	// 0x100015bb, 0x100015d4).
	class CClassMgr
	{
	public:

						CClassMgr();			// Server 0x100015bb.
						~CClassMgr();			// Server 0x100015cf (jmp Term).

		BOOL			Init(CServerMgr *pServerMgr);	// Server 0x100015d4 (returns TRUE: `push 1; pop eax`).
		void			Term();					// Server 0x100015f2.

	public:

		ClassBindModule	*m_pClassModule;		// +0x00 object.lto (server 0x1000166d Term: cb_UnloadModule)
		void			*m_hServerResourceModule;	// +0x04 sres.dll, a bindmgr module (server 0x1000167b Term)
		void			*m_hShellModule;		// +0x08 (server 0x10001660 Term: the shellbind unload, 0x10028793)
		CreateServerShellFn	m_CreateShellFn;	// +0x0c (server 0x1000172e LoadServerBinaries)
		DeleteServerShellFn	m_DeleteShellFn;	// +0x10 (server 0x10001654 Term)
		ServerShellDE	*m_pServerShell;		// +0x14 (server 0x10001732 LoadServerBinaries; CServerMgr+0x358)
		ClassDef		*m_pBaseClass;			// +0x18 "BaseClass" (server 0x100016c3 LoadServerBinaries)
		ClassDef		*m_pWorldClass;			// +0x1c "World" (server 0x10001717 LoadServerBinaries)
		CClassData		*m_ClassDatas;			// +0x20 (server 0x100017f1 InitExtraClassData, 0x10001609 Term)
		int				m_nClassDatas;			// +0x24 (server 0x100017f4 InitExtraClassData)
		HHashTable		*m_hClassNameHash;		// +0x28 name -> CClassData (server 0x100017e0 InitExtraClassData, 0x10022b96 GetClass)
		int				m_ClassIndex;			// +0x2c the m_pInternal index, 0 or 1 (server 0x100017c9 InitExtraClassData, 0x10022c76 GetObjectClass)
		CServerMgr		*m_pServerMgr;			// +0x30 (server 0x100015e8 Init)
	};

	typedef char __check_CClassMgr[(sizeof(CClassMgr) == 0x34) ? 1 : -1];


	// CServerMgr::SetupGlobals sets it to &g_pServerMgr->m_ClassMgr
	// (server 0x10026d26, Client 0x4532bc).
	// Client 0x48c6ac, server 0x1004e574.
	extern CClassMgr *g_pClassMgr;


	// Server 0x1000168f: binds object.lto, finds BaseClass and World,
	// makes the class data and the server shell, and the static objects.
	DRESULT		LoadServerBinaries(CClassMgr *pClassMgr);


#endif  // __CLASSMGR_H__
