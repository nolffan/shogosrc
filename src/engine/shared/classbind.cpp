//------------------------------------------------------------------
//
//	FILE	  : classbind.cpp
//
//	PURPOSE	  : Binds the object DLL (object.lto) and gets its
//              ClassDefs.
//
//	CREATED	  : Client.exe 0x402950..0x402b4a; server.dll
//              0x1000145f..0x100015bb.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (shared/src/classbind.cpp). The survey puts the start
//              of this file at Client 0x402830, but 0x402830, 0x402890
//              and 0x402940 are object code of the file before
//              (c_unknown.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "classbind.h"


// Defined in other files (to headers at integration)

	// bindmgr.cpp.
	int			bm_BindModule(char *pModuleName, void **pModule);		// Client 0x4014e0, server 0x100013ad
	void		bm_UnbindModule(void *hModule);							// Client 0x401520, server 0x100013dc
	void*		bm_GetFunctionPointer(void *hModule, char *pFunctionName);	// Client 0x4015f0, server 0x1000144e


typedef ClassDef** (*ObjectDLLSetupFn)(int *nDefs, void *pServer, int *version);


static void cb_VerifyClassDefProperties(ClassBindModule *pModule);
static void cb_CheckClassDefs(ClassBindModule *pModule);


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x402950, server 0x1000145f.
int cb_LoadModule(char *pModuleName, void *pSetupParam, ClassBindModule **ppModule, int *pVersion)
{
	void *hModule;
	ObjectDLLSetupFn theFunction;
	ClassBindModule *pModule;

	if(!bm_BindModule(pModuleName, &hModule))
		return CB_CANTFINDMODULE;

	// Get the function.
	theFunction = (ObjectDLLSetupFn)bm_GetFunctionPointer(hModule, "ObjectDLLSetup");
	if(!theFunction)
	{
		bm_UnbindModule(hModule);
		return CB_NOTCLASSMODULE;
	}

	// Ok.. setup the classbindmodule.
	pModule = (ClassBindModule*)malloc(sizeof(ClassBindModule));
	pModule->m_hModule = hModule;
	pModule->m_pClassDefs = theFunction(&pModule->m_nClassDefs, pSetupParam, pVersion);

	if(*pVersion != SERVEROBJ_VERSION)
	{
		free(pModule);
		bm_UnbindModule(hModule);
		return CB_VERSIONMISMATCH;
	}

	// Verify all properties!
	cb_VerifyClassDefProperties(pModule);
	cb_CheckClassDefs(pModule);

	*ppModule = pModule;
	return CB_OK;
}


// Client 0x402a00, server 0x100014e8.
static void cb_VerifyClassDefProperties(ClassBindModule *pModule)
{
	int i, j;
	PropDef *pProp;

	for(i=0; i < pModule->m_nClassDefs; i++)
	{
		for(j=0; j < pModule->m_pClassDefs[i]->m_nProps; j++)
		{
			pProp = &pModule->m_pClassDefs[i]->m_Props[j];

			if(pProp->m_PropType >= NUM_PROPERTYTYPES || pProp->m_PropType < 0)
				pProp->m_PropType = NUM_PROPERTYTYPES;
		}
	}
}


// Client 0x402a70 (an empty function; name ours). The linker folds all
// the empty functions of Client.exe into this one (/OPT:ICF): its
// address is also the callback of other files (Client 0x4040c7,
// 0x4189a5). server.dll calls the folded copy at 0x10007a17.
static void cb_CheckClassDefs(ClassBindModule *pModule)
{
}


// Client 0x402a80, server 0x10001544.
void cb_UnloadModule(ClassBindModule *hModule)
{
	bm_UnbindModule(hModule->m_hModule);
	free(hModule);
}


// Client 0x402aa0, server 0x1000155b.
int cb_GetNumClassDefs(ClassBindModule *hModule)
{
	return hModule->m_nClassDefs;
}


// Client 0x402ab0, server 0x10001563.
ClassDef** cb_GetClassDefs(ClassBindModule *hModule)
{
	return hModule->m_pClassDefs;
}


// Client 0x402ac0, server 0x1000156b.
ClassDef* cb_FindClass(ClassBindModule *hModule, char *pClassName)
{
	int i;

	for(i=0; i < hModule->m_nClassDefs; i++)
	{
		if(strcmp(hModule->m_pClassDefs[i]->m_ClassName, pClassName) == 0)
			return hModule->m_pClassDefs[i];
	}

	return DNULL;
}


// Client 0x402b30, server 0x100015a2.
// Finds if class flags are set in this or any parent class...
ClassDef* cb_IsClassFlagSet(ClassBindModule *hModule, ClassDef *pClass, DDWORD flags)
{
	while(pClass)
	{
		if(pClass->m_ClassFlags & flags)
			return pClass;

		pClass = pClass->m_ParentClass;
	}

	return DNULL;
}
