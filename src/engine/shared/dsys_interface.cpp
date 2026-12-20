// dsys_interface.cpp -- package P5 (src/engine/SPLIT.md).
// Client.exe 0x4201b0..0x4212fa (38 functions); server.dll 0x1000a713..0x1000ada6 (11 functions).
//------------------------------------------------------------------
//
//	FILE	  : dsys_interface.cpp
//
//	PURPOSE	  : The system-dependent functions of the engine (dsi_):
//              start up, shut down, error output, the load of the
//              shell DLLs, the render modes and the input state. One
//              file for both binaries: the client build
//              (LT_CLIENT_BUILD) prints to the console, the server build
//              to the server app.
//
//	NOTE	  : The names and the order are those of the LithTech 3.x
//              engine (kernel/src/sys/win/dsys_interface.cpp). The
//              functions dsi_InitResources and dsi_TermResources are the
//              3.x dsi_Init and dsi_Term (names ours: server_interface.cpp
//              uses them). server.dll has only the functions that it
//              uses (the linker removes the others).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include <io.h>
#include <setjmp.h>
#include "servermgr.h"
#include "classmgr.h"
#include "classbind.h"
#include "shellbind.h"
#include "filemgr.h"

#ifdef LT_CLIENT_BUILD
	#define CLIENTGLOB_COMPAT_NAMES
	#include "clientglob.h"
	#include "clientmgr.h"
	#include "../d3d/renderstruct.h"
	#include "../client/soundmgr.h"		// ClientFileIdent
#endif


// Defined in other files (to headers at integration)

	// de_memory.cpp. Client 0x41b700, server 0x10007dc3; Client 0x41b760,
	// server 0x10007e0c.
	void	dm_Init();
	void	dm_Term();

	// objectmgr.cpp: the init and the term of the model reference bank
	// (Client 0x48bee8). Names ours. Client 0x43ee40, server 0x1001a11e;
	// Client 0x43ee60, server 0x1001a134.
	DRESULT	om_InitModelRefBank();
	DRESULT	om_TermModelRefBank();

	// stringmgr.cpp (the 3.x names). Client 0x460b00, server 0x1002937f;
	// Client 0x460b20, server 0x1002939e.
	void	str_Init();
	void	str_Term();

	// de_file.cpp. Client 0x417c90, server 0x100051a1. df_Term is empty:
	// the linker shares its `ret` (Client 0x446920, server 0x1001d6f4).
	void	df_Term();

	// de_objects.cpp. Client 0x41b9a0, server 0x10007f45; Client
	// 0x41b9d0, server 0x10007f66.
	void	obj_InitLeafLinkBank();
	void	obj_TermLeafLinkBank();

	// packet.cpp (packet.h). Server 0x1001ad93, 0x1001ad9a.
	void	packet_Init();
	void	packet_Term();

	// bindmgr.cpp. Client 0x4014e0, server 0x100013ad. Gives -1 if it
	// loads the module.
	int		bm_BindModule(char *pModuleName, void **pModule);

	// console.cpp. Client 0x416000.
	void	con_PrintString(unsigned long color, int filterLevel, char *pMsg);

#ifdef LT_CLIENT_BUILD

	// render.cpp (the 3.x names). Client 0x442910, 0x442510.
	DRESULT	r_TermRender(CClientMgr *pClientMgr, int bFull);
	DRESULT	r_InitRender(CClientMgr *pClientMgr, RMode *pMode);

	// The mode of the renderer (render.cpp, the 3.x g_RMode). Client
	// 0x48bf30.
	extern RMode g_RMode;

	// The render struct (renderstruct.h). Client 0x48c0d8. m_Data3C is
	// the "initialized" flag (the 3.x g_Render.m_bInitted).
	extern RenderStruct g_RenderStruct;

	// client_filemgr.cpp (names ours). Client 0x4044e0: the FileData of
	// the file or NULL. Client 0x404790: copies the file out of the
	// file trees.
	void*	cfm_GetFileIdentifier(ClientFileMgr *pMgr, FileRef *pRef, int typeCode);
	DRESULT	cfm_CopyFile(ClientFileMgr *pMgr, char *pSrc, char *pDest);

	// c_util.cpp (name ours). Client 0x401da0.
	void	cm_SetupError(CClientMgr *pClientMgr, DRESULT theError, ...);

	// dutil.cpp: adds the surface effects of the engine (name ours).
	// Client 0x421df0.
	void	du_AddSurfaceEffects(CClientMgr *pClientMgr);

	// The globals of client.cpp (the 3.x g_ClientGlob members) come
	// from clientglob.h with CLIENTGLOB_COMPAT_NAMES (the include is at
	// the top of this file).

#endif


// The type code of a DLL in the client file trees (the 3.x TYPECODE_DLL).
#define TYPECODE_DLL	5

void dsi_TermResources();
void dsi_OnClientShutdown(char *pMsg);


// The functions of the type of a render DLL (the 3.x rdll_ names).
typedef RMode* (*GetSupportedModesFn)();
typedef void (*FreeModeListFn)(RMode *pModes);

#ifdef LT_CLIENT_BUILD
	// The functions of the client shell DLL.
	typedef ClientShellDE_t* (*CreateClientShellFn)(ClientDE *pClientDE);
	typedef void (*DeleteClientShellFn)(ClientShellDE_t *pShell);
#endif


static BOOL dsi_LoadResourceModule();
static void dsi_UnloadResourceModule();


// ----------------------------------------------------------------------- //
// DStream (dstream.h): the two string helpers of the stream base class.
// A string is a 16-bit length and the characters (no terminator).
// ----------------------------------------------------------------------- //

// NEAR (server only): 183 bytes, retail 186. Retail sets "xor eax,eax"
// for the "len == 0" return in its own block; ours shares it. The Client
// copy is identical.
// Client 0x4201b0, server 0x1000a713.
DRESULT DStream::ReadString(char *pStr, unsigned long maxBytes)
{
	DRESULT result;
	unsigned long i, maxChars;
	D_WORD len;
	char dummy;

	*this >> len;
	if(len == 0)
	{
		pStr[0] = 0;
		return LT_OK;
	}

	if(maxBytes == 0)
	{
		for(i=0; i < len; i++)
			*this >> dummy;

		return LT_OK;
	}
	else
	{
		maxChars = maxBytes - 1;

		if(len > maxChars)
		{
			result = Read(pStr, maxChars);
			pStr[maxChars] = 0;
			len -= (D_WORD)maxChars;
			while(len--)
			{
				*this >> dummy;
			}
		}
		else
		{
			result = Read(pStr, len);
			pStr[len] = 0;
		}
	}

	return result;
}


// Client 0x4202a0, server 0x1000a7cd.
DRESULT DStream::WriteString(char *pStr)
{
	D_WORD len;

	len = (D_WORD)strlen(pStr);
	(*this) << len;
	return Write(pStr, len);
}


// Client 0x4202e0. In server.dll the body is empty: the linker shares its
// bare `ret` (server 0x1001d6f4) with other empty functions.
void dsi_OnReturnError(int err)
{
#ifdef LT_CLIENT_BUILD
	if (g_bBreakOnError)
		DebugBreak();
#endif
}


int g_bComInitialized = FALSE;			// Client 0x48b19c, server 0x1004dda4
HINSTANCE g_hResourceModule = DNULL;	// Client 0x48b1a0, server 0x1004dda8

// The string ids of de_msg.dll (the 3.x IDS_ names; the values are
// from the table).
#define IDS_GENERIC_ERROR				1
#define IDS_MISSINGWORLDMODEL			2
#define IDS_CANTLOADGAMERESOURCES		3
#define IDS_CANTINITIALIZEINPUT			4
#define IDS_UNABLETORESTOREVIDEO		5
#define IDS_USERCANCELED				6
#define IDS_INVALIDWORLDFILE			7
#define IDS_MISSINGMODELFILE			8
#define IDS_INVALIDMODELFILE			9
#define IDS_MISSINGSPRITEFILE			10
#define IDS_INVALIDSPRITEFILE			11
#define IDS_NOGAMERESOURCES				12
#define IDS_MISSINGWORLDFILE			13
#define IDS_CANTRESTOREOBJECT			14
#define IDS_SERVERERROR					15
#define IDS_ERRORLOADINGRENDERDLL		16
#define IDS_ERRORCOPYINGFILE			17
#define IDS_CANTCREATESERVERSHELL		42
#define IDS_INVALIDOBJECTDLLVERSION		66
#define IDS_INVALIDSHELLDLL				76
#define IDS_INVALIDSHELLDLLVERSION		77
#define IDS_MISSINGSHELLDLL				78
#define IDS_CANTCREATECLIENTSHELL		82
#define IDS_UNABLETOINITSOUND			89
#define IDS_INVALIDSERVERPACKET			92
#define IDS_MISSINGCLASS				93
#define IDS_ERRORINITTINGNETDRIVER		94
#define IDS_INVALIDNETVERSION			95

#define DO_CODE(x)	DE_##x, IDS_##x
#define DO_LTCODE(x)	LT_##x, IDS_##x

struct LTSysResultString
{
	unsigned long dResult;
	unsigned long stringID;
};

// Client 0x4823f0, server 0x10046a10.
LTSysResultString g_StringMap[] =
{
	DO_CODE(SERVERERROR),
	DO_CODE(ERRORLOADINGRENDERDLL),
	DO_CODE(MISSINGWORLDMODEL),
	DO_CODE(CANTLOADGAMERESOURCES),
	DO_CODE(CANTINITIALIZEINPUT),
	DO_CODE(MISSINGSHELLDLL),
	DO_CODE(INVALIDSHELLDLL),
	DO_CODE(INVALIDSHELLDLLVERSION),
	DO_CODE(CANTCREATECLIENTSHELL),
	DO_CODE(UNABLETOINITSOUND),
	DO_CODE(MISSINGWORLDFILE),
	DO_CODE(INVALIDWORLDFILE),
	DO_CODE(INVALIDSERVERPACKET),
	DO_CODE(MISSINGSPRITEFILE),
	DO_CODE(INVALIDSPRITEFILE),
	DO_CODE(MISSINGMODELFILE),
	DO_CODE(INVALIDMODELFILE),
	DO_CODE(UNABLETORESTOREVIDEO),
	DO_CODE(MISSINGCLASS),
	DO_CODE(CANTCREATESERVERSHELL),
	DO_CODE(INVALIDOBJECTDLLVERSION),
	DO_CODE(ERRORINITTINGNETDRIVER),
	DO_CODE(USERCANCELED),
	DO_CODE(CANTRESTOREOBJECT),
	DO_LTCODE(NOGAMERESOURCES),
	DO_LTCODE(ERRORCOPYINGFILE),
	DO_LTCODE(INVALIDNETVERSION)
};

#define STRINGMAP_SIZE (sizeof(g_StringMap) / sizeof(g_StringMap[0]))



// --------------------------------------------------------------- //
// External functions.
// --------------------------------------------------------------- //

// Puts the message of the code in pMsg (from the string table of
// de_msg.dll, formatted with the arguments).
// Client 0x4202f0, server 0x1000a804.
DRESULT dsi_SetupMessage(char *pMsg, int maxMsgLen, DRESULT dResult, va_list marker)
{
	int i;
	unsigned long resultCode, stringID;
	DBOOL bFound;
	unsigned long args[4], nBytes;
	char tempBuffer[500];

	pMsg[0] = 0;

	if(!g_hResourceModule)
	{
		sprintf(pMsg, "<missing resource DLL>");
		return LT_ERROR;
	}

	// Try to find the error code.
	bFound = FALSE;
	resultCode = ERROR_CODE(dResult);
	for(i=0; i < STRINGMAP_SIZE; i++)
	{
		if(g_StringMap[i].dResult == resultCode)
		{
			bFound = TRUE;
			stringID = g_StringMap[i].stringID;
			break;
		}
	}

	if(bFound)
	{
		nBytes = LoadString(g_hResourceModule, stringID, tempBuffer, sizeof(tempBuffer)-1);
		if(nBytes > 0)
		{
			// Format it.
			nBytes = FormatMessage(FORMAT_MESSAGE_FROM_STRING, tempBuffer, 0, 0, pMsg, maxMsgLen, &marker);
			if(nBytes > 0)
				return LT_OK;
		}
	}

	// Ok, format the default message.
	args[0] = resultCode;
	nBytes = FormatMessage(FORMAT_MESSAGE_FROM_HMODULE|FORMAT_MESSAGE_ARGUMENT_ARRAY,
		g_hResourceModule, IDS_GENERIC_ERROR, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
		pMsg, maxMsgLen, (va_list*)args);

	if(nBytes > 0)
	{
		return LT_OK;
	}
	else
	{
		sprintf(pMsg, "<invalid resource DLL>");
		return LT_ERROR;
	}
}


// Gives 0 if all is good, 1 for an error.
// Client 0x4203f0, server 0x1000a8c9.
int dsi_InitResources()
{
	HRESULT hResult;

	hResult = CoInitialize(DNULL);
	if(SUCCEEDED(hResult))
	{
		g_bComInitialized = TRUE;
	}
	else
	{
		return 1;
	}

	dm_Init();					// Memory manager.
	om_InitModelRefBank();
	str_Init();					// String manager.
	df_Init();					// File manager.
	obj_InitLeafLinkBank();
	packet_Init();

	if(dsi_LoadResourceModule())
	{
		return 0;
	}
	else
	{
		dsi_TermResources();
		return 1;
	}
}


// Client 0x420440, server 0x1000a912.
static BOOL dsi_LoadResourceModule()
{
	g_hResourceModule = LoadLibrary("de_msg.dll");
	return !!g_hResourceModule;
}


// Client 0x420460, server 0x1000a92c.
void dsi_TermResources()
{
	packet_Term();
	obj_TermLeafLinkBank();
	df_Term();
	str_Term();
	om_TermModelRefBank();
	dm_Term();

	dsi_UnloadResourceModule();

	if(g_bComInitialized)
	{
		CoUninitialize();
		g_bComInitialized = FALSE;
	}
}


// Client 0x4204a0, server 0x1000a966.
static void dsi_UnloadResourceModule()
{
	if(g_hResourceModule)
	{
		FreeLibrary(g_hResourceModule);
		g_hResourceModule = DNULL;
	}
}


// Gives the name of a file that LoadLibrary can open: the file itself
// if it is in a directory tree, else a copy in the temp directory.
// NEAR (server only): same size (198 bytes); only the block order of the
// "return LT_OK" (xor eax,eax) is different. The Client copy is identical.
// Client 0x4204c0, server 0x1000a97e.
static DRESULT GetOrCopyFile(CServerMgr *pServerMgr, char *pTempPath, char *pFilename,
	char *pOutName, int outNameLen)
{
	FileTreeLink *pTreeLink;
	DRESULT dResult;
	char tempName[MAX_PATH];

	if(sfm_DoesFileExist(&pServerMgr->m_FileMgr, pFilename, &pTreeLink, DNULL) &&
		df_GetTreeType(pTreeLink->m_hTree) == DosTree)
	{
		// The caller gives the size too; df_GetFullFilename does not use it.
		((int (*)(HLTFileTree, char*, char*, int))df_GetFullFilename)(pTreeLink->m_hTree, pFilename, pOutName, outNameLen);
		return LT_OK;
	}

	// Copy it to the temp directory.
	sprintf(pOutName, "%s%s", pTempPath, pFilename);
	dResult = sfm_CopyFile(&pServerMgr->m_FileMgr, pFilename, pOutName);
	if(dResult == LT_OK)
		return dResult;

	// Try a temp file name.
	if(GetTempFileName(pTempPath, pFilename, 0, tempName))
	{
		DRESULT dResult2 = sfm_CopyFile(&pServerMgr->m_FileMgr, pFilename, tempName);
		if(dResult2 == LT_OK)
		{
			strncpy(pOutName, tempName, outNameLen-1);
			return LT_OK;
		}

		return dResult2;
	}

	return dResult;
}


// Loads object.lto (the classes and the server shell) and sres.dll.
// Client 0x4205d0, server 0x1000aa44.
DRESULT dsi_LoadServerObjects(CClassMgr *pClassMgr)
{
	char fileName[256];
	char tempPath[200];
	int status, version;
	char *pDLLName;
	CServerMgr *pServerMgr;

	pServerMgr = pClassMgr->m_pServerMgr;

	if(!GetTempPath(sizeof(tempPath), tempPath))
		strcpy(tempPath, ".\\");

	pDLLName = "object.lto";

	// Copy the object.lto file out of the rez file so we can run it.
	if(GetOrCopyFile(pServerMgr, tempPath, pDLLName, fileName, sizeof(fileName)) == LT_OK)
	{
		// Load the classes.
		status = cb_LoadModule(fileName, pServerMgr->m_pServerDE, &pClassMgr->m_pClassModule, &version);
		if(status == CB_OK)
		{
			// Load the server shell (it is in object.lto too).
			status = shb_LoadModule(fileName, "ServerShell", (ShellBinding**)&pClassMgr->m_hShellModule, 3, &version);
			if(status == SHB_CANTFINDMODULE)
			{
				sm_SetupError(pServerMgr, DE_MISSINGSHELLDLL, fileName);
				RETURN_ERROR_PARAM(1, LoadServerObjects, DE_MISSINGSHELLDLL, pDLLName);
			}
			else if(status == SHB_NOTSHELLMODULE)
			{
				sm_SetupError(pServerMgr, DE_INVALIDSHELLDLL, fileName);
				RETURN_ERROR_PARAM(1, LoadServerObjects, DE_INVALIDSHELLDLL, pDLLName);
			}
			else if(status == SHB_VERSIONMISMATCH)
			{
				sm_SetupError(pServerMgr, DE_INVALIDSHELLDLLVERSION, fileName, version, 3);
				RETURN_ERROR_PARAM(1, LoadServerObjects, DE_INVALIDSHELLDLLVERSION, pDLLName);
			}

			shb_GetFunctions((ShellBinding*)pClassMgr->m_hShellModule,
				(void**)&pClassMgr->m_CreateShellFn, (void**)&pClassMgr->m_DeleteShellFn);

			// Get sres.dll.
			pDLLName = "sres.dll";
			if(GetOrCopyFile(pServerMgr, tempPath, pDLLName, fileName, sizeof(fileName)) == LT_OK &&
				bm_BindModule(fileName, &pClassMgr->m_hServerResourceModule) == -1)
			{
				return LT_OK;
			}

			shb_UnloadModule((ShellBinding*)pClassMgr->m_hShellModule);
			pClassMgr->m_hShellModule = DNULL;

			sm_SetupError(pServerMgr, LT_ERRORCOPYINGFILE, pDLLName);
			RETURN_ERROR_PARAM(1, LoadServerObjects, LT_ERRORCOPYINGFILE, pDLLName);
		}
		else if(status == CB_CANTFINDMODULE)
		{
			sm_SetupError(pServerMgr, DE_INVALIDOBJECTDLL, pDLLName);
			RETURN_ERROR_PARAM(1, LoadObjectsInDirectory, DE_INVALIDOBJECTDLL, pDLLName);
		}
		else if(status == CB_NOTCLASSMODULE)
		{
			sm_SetupError(pServerMgr, DE_INVALIDOBJECTDLL, pDLLName);
			RETURN_ERROR_PARAM(1, LoadObjectsInDirectory, DE_INVALIDOBJECTDLL, pDLLName);
		}
		else
		{
			sm_SetupError(pServerMgr, DE_INVALIDOBJECTDLLVERSION, pDLLName, version, 1);
			RETURN_ERROR_PARAM(1, LoadObjectsInDirectory, DE_INVALIDOBJECTDLLVERSION, pDLLName);
		}
	}
	else
	{
		sm_SetupError(pServerMgr, LT_ERRORCOPYINGFILE, pDLLName);
		RETURN_ERROR_PARAM(1, LoadServerObjects, LT_ERRORCOPYINGFILE, pDLLName);
	}
}



#ifdef LT_CLIENT_BUILD

// ----------------------------------------------------------------------- //
// The client functions.
// ----------------------------------------------------------------------- //

static void dsi_GetDLLModes(char *pDLLName, RMode **pMyList);


// The modes of all the render DLLs (*.ren) in the directory.
// Client 0x420980.
RMode* dsi_GetRenderModes()
{
	RMode *pList = DNULL;
	long handle;
	struct _finddata_t fileInfo;

	// RETAIL BUG: the search handle is not closed (no _findclose).
	handle = _findfirst("*.ren", &fileInfo);
	if(handle != -1)
	{
		do
		{
			if(!(fileInfo.attrib & _A_SUBDIR))
			{
				dsi_GetDLLModes(fileInfo.name, &pList);
			}
		} while(_findnext(handle, &fileInfo) != -1);
	}

	return pList;
}


// Adds a copy of each mode of the render DLL to the list.
// Client 0x4209e0.
static void dsi_GetDLLModes(char *pDLLName, RMode **pMyList)
{
	HINSTANCE hInstance;
	GetSupportedModesFn getModes;
	FreeModeListFn freeModes;
	RMode *pMyMode;
	RMode *pListHead, *pCur;

	hInstance = LoadLibrary(pDLLName);
	if(hInstance)
	{
		getModes = (GetSupportedModesFn)GetProcAddress(hInstance, "GetSupportedModes");
		freeModes = (FreeModeListFn)GetProcAddress(hInstance, "FreeModeList");

		if(getModes && freeModes)
		{
			pListHead = getModes();

			// Copy the mode list.
			pCur = pListHead;
			while(pCur)
			{
				pMyMode = (RMode*)dalloc(sizeof(RMode));
				memcpy(pMyMode, pCur, sizeof(RMode));
				strncpy(pMyMode->m_RenderDLL, pDLLName, sizeof(pMyMode->m_RenderDLL)-1);

				pMyMode->m_pNext = *pMyList;
				*pMyList = pMyMode;

				pCur = pCur->m_pNext;
			}

			freeModes(pListHead);
		}

		FreeLibrary(hInstance);
	}
}


// Client 0x420aa0.
void dsi_RelinquishRenderModes(RMode *pMode)
{
	RMode *pCur, *pNext;

	pCur = pMode;
	while(pCur)
	{
		pNext = pCur->m_pNext;
		dfree(pCur);
		pCur = pNext;
	}
}


// Client 0x420ac0.
DRESULT dsi_GetRenderMode(RMode *pMode)
{
	memcpy(pMode, &g_RMode, sizeof(RMode));
	return LT_OK;
}


// Client 0x420ae0.
DRESULT dsi_SetRenderMode(RMode *pMode)
{
	RMode currentMode;
	char message[256];

	if(r_TermRender(g_pClientMgr, 1) != LT_OK)
	{
		dsi_SetupMessage(message, sizeof(message)-1, DE_UNABLETORESTOREVIDEO, DNULL);
		dsi_OnClientShutdown(message);
		RETURN_ERROR(0, SetRenderMode, DE_UNABLETORESTOREVIDEO);
	}

	memcpy(&currentMode, &g_RMode, sizeof(RMode));

	// Try to set the new mode.
	if(r_InitRender(g_pClientMgr, pMode) != LT_OK)
	{
		// Ok, try to restore the old mode.
		if(r_InitRender(g_pClientMgr, &currentMode) != LT_OK)
		{
			RETURN_ERROR(0, SetRenderMode, DE_UNABLETORESTOREVIDEO);
		}

		RETURN_ERROR(1, SetRenderMode, LT_KEPTSAMEMODE);
	}

	g_bRendererShutdown = FALSE;
	return LT_OK;
}


// Client 0x420c40.
DRESULT dsi_ShutdownRender(DDWORD flags)
{
	r_TermRender(g_pClientMgr, 1);

	if(flags & RSHUTDOWN_MINIMIZEWINDOW)
	{
		ShowWindow(g_hMainWnd, SW_MINIMIZE);
	}

	if(flags & RSHUTDOWN_HIDEWINDOW)
	{
		ShowWindow(g_hMainWnd, SW_HIDE);
	}

	g_bRendererShutdown = TRUE;
	return LT_OK;
}


// The client version of GetOrCopyFile: the file is in the client file
// trees.
// Client 0x420c90.
static DRESULT GetOrCopyClientFile(CClientMgr *pClientMgr, char *pTempPath, char *pFilename,
	char *pOutName, int outNameLen)
{
	ClientFileIdent *pIdent;
	FileRef ref;
	DRESULT dResult;
	char tempName[MAX_PATH];

	ref.m_FileType = FILE_ANYFILE;
	ref.m_pFilename = pFilename;
	pIdent = (ClientFileIdent*)cfm_GetFileIdentifier(pClientMgr->m_hFileMgr, &ref, TYPECODE_DLL);
	if(pIdent && df_GetTreeType(pIdent->m_hFileTree) == DosTree)
	{
		// The caller gives the size too; df_GetFullFilename does not use it.
		((int (*)(HLTFileTree, char*, char*, int))df_GetFullFilename)(pIdent->m_hFileTree, pFilename, pOutName, outNameLen);
		return LT_OK;
	}

	// Copy it to the temp directory.
	sprintf(pOutName, "%s%s", pTempPath, pFilename);
	dResult = cfm_CopyFile(pClientMgr->m_hFileMgr, pFilename, pOutName);
	if(dResult == LT_OK)
		return dResult;

	// Try a temp file name.
	if(GetTempFileName(pTempPath, pFilename, 0, tempName))
	{
		DRESULT dResult2 = cfm_CopyFile(pClientMgr->m_hFileMgr, pFilename, tempName);
		if(dResult2 == LT_OK)
		{
			strncpy(pOutName, tempName, outNameLen-1);
			return LT_OK;
		}

		return dResult2;
	}

	return dResult;
}


// Loads cshell.dll and cres.dll and makes the client shell.
// Client 0x420db0.
DRESULT dsi_InitClientShellDE(CClientMgr *pClientMgr)
{
	char fileName[256];
	char tempPath[200];
	int status, version;
	CreateClientShellFn createFn;
	DeleteClientShellFn deleteFn;

	pClientMgr->m_hClientResourceModule = DNULL;
	pClientMgr->m_hShellModule = DNULL;

	if(!GetTempPath(sizeof(tempPath), tempPath))
		strcpy(tempPath, ".\\");

	// Setup the cshell.dll file.
	if(GetOrCopyClientFile(pClientMgr, tempPath, "cshell.dll", fileName, sizeof(fileName)) != LT_OK)
	{
		cm_SetupError(pClientMgr, LT_ERRORCOPYINGFILE, "cshell.dll");
		RETURN_ERROR_PARAM(1, InitClientShellDE, LT_ERRORCOPYINGFILE, "cshell.dll");
	}

	// Load the DLL.
	status = shb_LoadModule(fileName, "ClientShell", (ShellBinding**)&pClientMgr->m_hShellModule, 3, &version);
	if(status == SHB_OK)
	{
		// Try to setup cres.dll.
		if(GetOrCopyClientFile(pClientMgr, tempPath, "cres.dll", fileName, sizeof(fileName)) == LT_OK &&
			bm_BindModule(fileName, &pClientMgr->m_hClientResourceModule) == -1)
		{
			shb_GetFunctions((ShellBinding*)pClientMgr->m_hShellModule, (void**)&createFn, (void**)&deleteFn);
			pClientMgr->m_pClientShell = createFn(pClientMgr->m_pClientDE);
			if(!pClientMgr->m_pClientShell)
			{
				RETURN_ERROR(1, InitClientShellDE, DE_CANTCREATECLIENTSHELL);
			}

			du_AddSurfaceEffects(pClientMgr);
			return LT_OK;
		}

		// Unload cshell.dll.
		shb_UnloadModule((ShellBinding*)pClientMgr->m_hShellModule);
		pClientMgr->m_hShellModule = DNULL;

		cm_SetupError(pClientMgr, LT_ERRORCOPYINGFILE, "cres.dll");
		RETURN_ERROR_PARAM(1, InitClientShellDE, LT_ERRORCOPYINGFILE, "cres.dll");
	}
	else if(status == SHB_CANTFINDMODULE)
	{
		cm_SetupError(pClientMgr, DE_MISSINGSHELLDLL, "cshell.dll");
		RETURN_ERROR(1, InitClientShellDE, DE_MISSINGSHELLDLL);
	}
	else if(status == SHB_NOTSHELLMODULE)
	{
		cm_SetupError(pClientMgr, DE_INVALIDSHELLDLL, "cshell.dll");
		RETURN_ERROR(1, InitClientShellDE, DE_INVALIDSHELLDLL);
	}
	else
	{
		cm_SetupError(pClientMgr, DE_INVALIDSHELLDLLVERSION, "cshell.dll", version, 3);
		RETURN_ERROR(1, InitClientShellDE, DE_INVALIDSHELLDLLVERSION);
	}
}


// Client 0x4210b0.
void dsi_OnMemoryFailure()
{
	longjmp(g_MemoryJmp, 1);
}


// Client-only functions.

// Client 0x4210c0.
void dsi_ClientSleep(DDWORD ms)
{
	Sleep(ms);
}


// Client 0x4210d0.
BOOL dsi_IsInputEnabled()
{
	return g_bInputEnabled;
}


// Client 0x4210e0.
D_WORD dsi_NumKeyDowns()
{
	return g_nKeyDowns;
}


// Client 0x4210f0.
D_WORD dsi_NumKeyUps()
{
	return g_nKeyUps;
}


// Client 0x421100.
DDWORD dsi_GetKeyDown(DDWORD i)
{
	return g_KeyDowns[i];
}


// Client 0x421110.
DDWORD dsi_GetKeyDownRep(DDWORD i)
{
	return g_KeyDownReps[i];
}


// Client 0x421120.
DDWORD dsi_GetKeyUp(DDWORD i)
{
	return g_KeyUps[i];
}


// Client 0x421130.
void dsi_ClearKeyDowns()
{
	g_nKeyDowns = 0;
}


// Client 0x421140.
void dsi_ClearKeyUps()
{
	g_nKeyUps = 0;
}


// Client 0x421150.
void dsi_ClearKeyMessages()
{
	MSG msg;
	int i;

	for(i=0; i < 500; i++)
	{
		if(!PeekMessage(&msg, g_hMainWnd, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE))
			break;
	}

	for(i=0; i < 500; i++)
	{
		if(!PeekMessage(&msg, g_hMainWnd, WM_KEYUP, WM_KEYUP, PM_REMOVE))
			break;
	}
}


// Client 0x4211c0.
BOOL dsi_IsConsoleUp()
{
	return g_bIsConsoleUp;
}


// Client 0x4211d0.
void dsi_SetConsoleUp(BOOL bUp)
{
	g_bIsConsoleUp = bUp;
}


// Client 0x4211e0.
BOOL dsi_IsClientActive()
{
	return g_bClientActive;
}


// Client 0x4211f0.
void dsi_OnClientShutdown(char *pMsg)
{
	if(pMsg && pMsg[0])
	{
		strncpy(g_ExitMessage, pMsg, sizeof(g_ExitMessage)-1);
		g_ExitMessage[sizeof(g_ExitMessage)-1] = 0;
	}
	else
	{
		g_ExitMessage[0] = 0;
	}

	if(g_bProcessWindowMessages)
	{
		PostQuitMessage(0);
	}
}


// Client 0x421240.
void dsi_PrintToConsole(char *pMsg, ...)
{
	va_list marker;
	char msg[500];

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	con_PrintString(0xFFFF, 0, msg);
}


// Client 0x421280.
void* dsi_GetInstanceHandle()
{
	return (void*)g_hInstance;
}


// Client 0x421290.
void* dsi_GetMainWindow()
{
	return (void*)g_hMainWnd;
}


// Client 0x4212a0.
DRESULT dsi_DoErrorMessage(char *pMessage)
{
	con_PrintString(0xFFFFFF, 0, pMessage);

	if(!g_RenderStruct.m_Data3C)
	{
		MessageBox(g_hMainWnd, pMessage, g_pWndCaption, MB_OK);
	}

	return LT_OK;
}


// Client 0x4212e0.
void dsi_MessageBox(char *pMessage, char *pTitle)
{
	MessageBox(g_hMainWnd, pMessage, pTitle, MB_OK);
}


#else // LT_SERVER_BUILD

// ----------------------------------------------------------------------- //
// The server functions.
// ----------------------------------------------------------------------- //

// Server 0x1000ad1d.
void dsi_PrintToConsole(char *pMsg, ...)
{
	va_list marker;
	char msg[1000];

	if (g_pServerMgr && g_pServerMgr->m_pServerAppHandler)
	{
		va_start(marker, pMsg);
		vsprintf(msg, pMsg, marker);
		va_end(marker);

		g_pServerMgr->m_pServerAppHandler->ConsoleOutputFn(msg);
	}
}


// Server 0x1000ad67.
void dsi_OnMemoryFailure()
{
	// Let the server app shutdown.
	if(g_pServerMgr && g_pServerMgr->m_pServerAppHandler)
	{
		g_pServerMgr->m_pServerAppHandler->OutOfMemory();
	}

	// They better have exited.. make sure.
	MessageBox(GetDesktopWindow(), "Out of memory", "LithTech", MB_OK);
	exit(2222);
}

#endif
