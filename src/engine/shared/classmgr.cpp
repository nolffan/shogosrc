//------------------------------------------------------------------
//
//	FILE	  : classmgr.cpp
//
//	PURPOSE	  : CClassMgr: loads the object DLL and the server shell,
//              makes the data of each class (its object bank) and the
//              static objects.
//
//	CREATED	  : Client.exe 0x402b50..0x4030dc; server.dll
//              0x100015bb..0x10001a2f.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (server/src/classmgr.cpp) where 3.x has the function.
//              Other names are ours. Client.exe 0x4030e0 is not in this
//              file (it is client.cpp's).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "bindmgr.h"
#include "servermgr.h"
#include "classmgr.h"
#include "dhashtable.h"
#include "shellbind.h"


// Defined in other files (to headers at integration)

	// bindmgr.cpp: bindmgr.h.

	// dsys_interface.cpp. Binds object.lto, sres.dll and the server
	// shell into the class manager.
	DRESULT	dsi_LoadServerObjects(CClassMgr *pClassMgr);			// Client 0x4205d0, server 0x1000aa44

	// servermgr.cpp.
	DRESULT	sm_SetupError(CServerMgr *pServerMgr, int errorCode, ...);	// Client 0x4549d0, server 0x10027de1
	DRESULT	sm_AddObjectToWorld(CServerMgr *pServerMgr, LPBASECLASS pBaseClass, ClassDef *pClass,
		ObjectCreateStruct *pStruct, D_WORD objectID, float initialUpdateReason, LTObject **ppOut);	// Client 0x453770, server 0x100270ca



// A new object of the class from the object bank of the class, with
// the constructor of the class. Name ours. Inline: server.dll keeps
// the out of line copy at 0x100019d6 (this file is its first user),
// Client.exe expands it. serverde_impl.cpp has the same inline (to a
// header at integration).
inline LPBASECLASS sm_AllocateObjectOfClass(CServerMgr *pServerMgr, ClassDef *pClass)
{
	CClassData *pClassData;
	LPBASECLASS pObject;

	pClassData = (CClassData*)pClass->m_pInternal[pServerMgr->m_ClassMgr.m_ClassIndex];
	pObject = (LPBASECLASS)sb_Allocate(&pClassData->m_ObjectBank);
	pObject->m_hObject = DNULL;
	pObject->m_pFirstAggregate = DNULL;
	pClass->m_ConstructFn(pObject);
	return pObject;
}


static DRESULT InitExtraClassData(CClassMgr *pClassMgr);
static void cm_InheritClassFunctions(CClassMgr *pClassMgr);
static void cm_InheritFunction(ClassDef *pClass, DDWORD fnOffset);
static DRESULT cm_CreateStaticObjects(CClassMgr *pClassMgr);


// The empty string of bdefs.h. Client 0x489d18, server 0x1004d8d4: the
// .bss order puts it after c_util.cpp (Client 0x489d14) and before
// client.cpp (Client 0x489d20) and collision.cpp (server 0x1004d8d8).
// classbind.cpp is also possible.
char g_EmptyString[4];


// ------------------------------------------------------------------ //
// CClassMgr.
// ------------------------------------------------------------------ //

// Client 0x402b50, server 0x100015bb.
CClassMgr::CClassMgr()
{
	memset(this, 0, sizeof(*this));
}


// Client 0x402b70, server 0x100015cf.
CClassMgr::~CClassMgr()
{
	Term();
}


// Client 0x402b80, server 0x100015d4.
BOOL CClassMgr::Init(CServerMgr *pServerMgr)
{
	memset(this, 0, sizeof(*this));
	m_pServerMgr = pServerMgr;
	return TRUE;
}


// Client 0x402ba0, server 0x100015f2.
void CClassMgr::Term()
{
	int i;

	if(m_hClassNameHash)
	{
		hs_DestroyHashTable(m_hClassNameHash);
		m_hClassNameHash = DNULL;
	}

	if(m_ClassDatas)
	{
		for(i=0; i < m_nClassDatas; i++)
		{
			sb_Term(&m_ClassDatas[i].m_ObjectBank);
			m_ClassDatas[i].m_pClass->m_pInternal[m_ClassIndex] = DNULL;
		}

		delete m_ClassDatas;
		m_ClassDatas = DNULL;
	}

	if(m_pServerShell)
		m_DeleteShellFn(m_pServerShell);

	if(m_hShellModule)
		shb_UnloadModule((ShellBinding*)m_hShellModule);

	if(m_pClassModule)
		cb_UnloadModule(m_pClassModule);

	if(m_hServerResourceModule)
	{
		bm_UnbindModule(m_hServerResourceModule);
		m_hServerResourceModule = DNULL;
	}

	m_hShellModule = DNULL;
	m_pClassModule = DNULL;
	m_pServerShell = DNULL;
}


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x402c50, server 0x1000168f.
DRESULT LoadServerBinaries(CClassMgr *pClassMgr)
{
	DRESULT dResult;
	ClassBindModule *pModule;

	dResult = dsi_LoadServerObjects(pClassMgr);
	if(dResult != DE_OK)
		return dResult;

	InitExtraClassData(pClassMgr);

	// Get the classes that the engine needs.
	pModule = pClassMgr->m_pServerMgr->m_ClassMgr.m_pClassModule;
	pClassMgr->m_pBaseClass = cb_FindClass(pModule, "BaseClass");
	if(!pClassMgr->m_pBaseClass)
	{
		sm_SetupError(pClassMgr->m_pServerMgr, DE_MISSINGCLASS, "%s", "BaseClass");
		RETURN_ERROR_PARAM(1, LoadServerBinaries, DE_MISSINGCLASS, "BaseClass");
	}

	pClassMgr->m_pWorldClass = cb_FindClass(pModule, "World");
	if(!pClassMgr->m_pWorldClass)
	{
		sm_SetupError(pClassMgr->m_pServerMgr, DE_MISSINGCLASS, "%s", "World");
		RETURN_ERROR_PARAM(1, LoadServerBinaries, DE_MISSINGCLASS, "World");
	}

	cm_InheritClassFunctions(pClassMgr);

	// Create the server shell.
	pClassMgr->m_pServerShell = pClassMgr->m_CreateShellFn(pClassMgr->m_pServerMgr->m_pServerDE);
	if(!pClassMgr->m_pServerShell)
	{
		sm_SetupError(pClassMgr->m_pServerMgr, DE_CANTCREATESERVERSHELL, g_EmptyString);
		RETURN_ERROR(1, LoadServerBinaries, DE_ERROR);
	}

	return cm_CreateStaticObjects(pClassMgr);
}


// Client 0x402dc0, server 0x10001789.
static DRESULT InitExtraClassData(CClassMgr *pClassMgr)
{
	ClassDef **pClassDefs, *pClass;
	int nClassDefs, i;
	CClassData *pClassData;
	HHashElement *hElement;

	pClassDefs = cb_GetClassDefs(pClassMgr->m_pClassModule);
	nClassDefs = cb_GetNumClassDefs(pClassMgr->m_pClassModule);
	if(nClassDefs > 0)
	{
		// Which m_pInternal slot is ours? (The client and the server can
		// use the same object DLL.)
		if(pClassDefs[0]->m_pInternal[0])
		{
			if(pClassDefs[0]->m_pInternal[1])
			{
				RETURN_ERROR(1, InitExtraClassData, DE_ERROR);
			}

			pClassMgr->m_ClassIndex = 1;
		}
		else
		{
			pClassMgr->m_ClassIndex = 0;
		}

		pClassMgr->m_hClassNameHash = hs_CreateHashTable(50, HASH_RAW);
		pClassMgr->m_ClassDatas = new CClassData[nClassDefs];
		pClassMgr->m_nClassDatas = nClassDefs;
		memset(pClassMgr->m_ClassDatas, 0, sizeof(CClassData) * nClassDefs);

		for(i=0; i < nClassDefs; i++)
		{
			pClass = pClassDefs[i];
			pClassData = &pClassMgr->m_ClassDatas[i];

			sb_Init2(&pClassData->m_ObjectBank, pClass->m_ClassObjectSize, 32, 8);
			pClassData->m_ClassID = (D_WORD)i;
			pClassData->m_pClass = pClass;
			pClass->m_pInternal[pClassMgr->m_ClassIndex] = pClassData;

			hElement = hs_AddElement(pClassMgr->m_hClassNameHash, pClass->m_ClassName, strlen(pClass->m_ClassName));
			if(!hElement)
			{
				RETURN_ERROR(1, InitExtraClassData, DE_ERROR);
			}

			hs_SetElementUserData(hElement, pClassData);
		}
	}

	// RETAIL BUG: the success return is DE_ERROR (1), the same as the
	// errors. LoadServerBinaries does not look at it.
	return DE_ERROR;
}


// Client 0x402f60, server 0x100018ad.
// A class without a function gets the function of its parent class.
static void cm_InheritClassFunctions(CClassMgr *pClassMgr)
{
	ClassDef **pClassDefs, *pClass;
	int nClassDefs, i;

	pClassDefs = cb_GetClassDefs(pClassMgr->m_pClassModule);
	nClassDefs = cb_GetNumClassDefs(pClassMgr->m_pClassModule);
	for(i=0; i < nClassDefs; i++)
	{
		pClass = pClassDefs[i];

		cm_InheritFunction(pClass, (DDWORD)&((ClassDef*)0)->m_ConstructFn);
		cm_InheritFunction(pClass, (DDWORD)&((ClassDef*)0)->m_DestructFn);
		cm_InheritFunction(pClass, (DDWORD)&((ClassDef*)0)->m_EngineMessageFn);
		cm_InheritFunction(pClass, (DDWORD)&((ClassDef*)0)->m_ObjectMessageFn);
	}
}


// Client 0x402fc0, server 0x100018fb.
static void cm_InheritFunction(ClassDef *pClass, DDWORD fnOffset)
{
	if(!*(void**)((DBYTE*)pClass + fnOffset) && pClass->m_ParentClass)
	{
		cm_InheritFunction(pClass->m_ParentClass, fnOffset);
		*(void**)((DBYTE*)pClass + fnOffset) = *(void**)((DBYTE*)pClass->m_ParentClass + fnOffset);
	}
}


// Client 0x402ff0, server 0x1000192b.
// Makes one object of each CF_STATIC class.
static DRESULT cm_CreateStaticObjects(CClassMgr *pClassMgr)
{
	int i;
	ObjectCreateStruct theStruct;
	ClassDef *pClass;
	LPBASECLASS pObject;

	for(i=0; i < pClassMgr->m_nClassDatas; i++)
	{
		INIT_OBJECTCREATESTRUCT(theStruct);

		pClass = pClassMgr->m_ClassDatas[i].m_pClass;
		if(pClass->m_ClassFlags & CF_STATIC)
		{
			pObject = sm_AllocateObjectOfClass(pClassMgr->m_pServerMgr, pClass);
			sm_AddObjectToWorld(pClassMgr->m_pServerMgr, pObject, pClass, &theStruct,
				0xFFFF, 0.0f, &pClassMgr->m_ClassDatas[i].m_pStaticObject);
		}
	}

	return DE_OK;
}
