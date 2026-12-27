//------------------------------------------------------------------
//
//	FILE	  : server_interface.cpp
//
//	PURPOSE	  : server.dll only: the ServerInterface that ShogoSrv.exe
//              gets from CreateServer (src/Shogo/Misc/server_interface.h),
//              and the two exports CreateServer and DeleteServer.
//              CServerMgr's inline constructor and destructor
//              (servermgr.h) are emitted in this file (server 0x10020c96,
//              0x10020dd4).
//
//	RANGES	  : server.dll 0x10020605..0x10020f1a. The static
//              constructor and destructor of g_ServerInterface, the 27
//              ServerInterface functions, CreateServer, the CServerMgr
//              constructor and destructor, DeleteServer, then the
//              CMoArray<LTRecord> functions of the constructor
//              (Dynarray.h). Server 0x100205eb..0x10020605 is
//              sfm_GetUsedFilename (server_filemgr.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "server_interface_impl.h"
#include "console.h"
#include "filemgr.h"
#include "netmgr.h"


// Defined in other files (to headers at integration)
int		dsi_InitResources();	// server 0x1000a8c9 (dsys_interface.cpp; name ours)
void	dsi_TermResources();	// server 0x1000a92c (dsys_interface.cpp; name ours)
float	time_GetTime();			// server 0x1002b537 (timemgr.cpp; name ours)
void	ci_FreeFileList(FileEntry *pHead);	// server 0x10010918 (impl_common.cpp)
DRESULT	sm_HandleCommand(ConsoleState *pState, char *pCommand);	// server 0x1001d92b (s_concommand.cpp)


// server 0x1004e4a8 (static constructor 0x10020605, atexit 0x10020628).
MyServerInterface g_ServerInterface;


// ---------------------------------------------------------------- //
// The ServerInterface functions, in vtable order
// (server_interface_impl.h).
// ---------------------------------------------------------------- //

// Server 0x100208ee.
DRESULT MyServerInterface::SetAppHandler(ServerAppHandler *pHandler)
{
	if (!m_pServerMgr)
		RETURN_ERROR(1, ServerInterface::SetAppHandler, LT_NOTINITIALIZED);

	m_pServerMgr->m_pServerAppHandler = pHandler;
	return DE_OK;
}


// Server 0x1002063f.
DRESULT MyServerInterface::RunConsoleString(char *pStr)
{
	if (!m_pServerMgr)
		RETURN_ERROR(1, ServerInterface::RunConsoleString, LT_NOTINITIALIZED);

	return sm_HandleCommand(&m_pServerMgr->m_ConsoleState, pStr);
}


// If the variable does not exist and pDefaultVal is set, it makes the
// variable (it then returns DE_FINISHED). Server 0x1002068d.
DRESULT MyServerInterface::GetConsoleVar(char *pName, HCONSOLEVAR *hVar, char *pDefaultVal)
{
	LTCommandVar *pVar;
	char tempStr[256];

	if (!hVar)
		RETURN_ERROR(1, ServerInterface::GetConsoleVar, DE_INVALIDPARAMS);

	*hVar = DNULL;

	if (!m_pServerMgr)
		RETURN_ERROR(1, ServerInterface::GetConsoleVar, LT_NOTINITIALIZED);

	pVar = cc_FindConsoleVar(&m_pServerMgr->m_ConsoleState, pName);
	if (pVar)
	{
		*hVar = (HCONSOLEVAR)pVar;
		return DE_OK;
	}

	else if (pDefaultVal)
	{
		sprintf(tempStr, "%s \"%s\"", pName, pDefaultVal);
		cc_HandleCommand2(&m_pServerMgr->m_ConsoleState, tempStr, CC_NOCOMMANDS);

		pVar = cc_FindConsoleVar(&m_pServerMgr->m_ConsoleState, pName);
		if (pVar)
		{
			*hVar = (HCONSOLEVAR)pVar;
			return DE_FINISHED;
		}

		return DE_ERROR;
	}
	else
	{
		return DE_NOTFOUND;
	}
}


// Server 0x1002078d.
DRESULT MyServerInterface::GetVarValueFloat(HCONSOLEVAR hVar, float *val)
{
	LTCommandVar *pVar;

	pVar = (LTCommandVar*)hVar;
	if (!pVar || !val)
		RETURN_ERROR(1, ServerInterface::GetVarValueFloat, DE_INVALIDPARAMS);

	*val = pVar->floatVal;
	return DE_OK;
}


// Server 0x100207da.
DRESULT MyServerInterface::GetVarValueString(HCONSOLEVAR hVar, char *pStr, DDWORD maxLen)
{
	LTCommandVar *pVar;

	pVar = (LTCommandVar*)hVar;
	if (!pVar || !pStr || !maxLen)
		RETURN_ERROR(1, ServerInterface::GetVarValueString, DE_INVALIDPARAMS);

	strncpy(pStr, pVar->pStringVal, maxLen-1);
	pStr[maxLen-1] = 0;
	return DE_OK;
}


// Server 0x10020843.
DRESULT MyServerInterface::LoadConfigFile(char *pFilename)
{
	if (!m_pServerMgr)
		RETURN_ERROR(1, ServerInterface::LoadConfigFile, LT_NOTINITIALIZED);

	return cc_RunConfigFile(&m_pServerMgr->m_ConsoleState, pFilename, 0, VARFLAG_SAVE) ? DE_OK : DE_ERROR;
}


// Server 0x1002089b.
DRESULT MyServerInterface::SaveConfigFile(char *pFilename)
{
	if (!m_pServerMgr)
		RETURN_ERROR(1, ServerInterface::SaveConfigFile, LT_NOTINITIALIZED);

	return cc_SaveConfigFile(&m_pServerMgr->m_ConsoleState, pFilename) ? DE_OK : DE_ERROR;
}


// Server 0x10020937.
DRESULT MyServerInterface::SendToServerShell(char *pInfo)
{
	ServerShellDE *pShell;

	if (!m_pServerMgr)
		RETURN_ERROR(1, ServerInterface::SendToServerShell, LT_NOTINITIALIZED);

	pShell = m_pServerMgr->m_ClassMgr.m_pServerShell;
	if (pShell)
		return pShell->ServerAppMessageFn(pShell, pInfo);

	return DE_NOTFOUND;
}


// Server 0x1002098c.
DBOOL MyServerInterface::AddResources(char **pResources, DDWORD nResources)
{
	if (!m_pServerMgr)
		return FALSE;

	return m_pServerMgr->AddResources(pResources, nResources);
}


// Server 0x100209a7.
FileEntry* MyServerInterface::GetFileList(char *pDirName)
{
	if (!m_pServerMgr)
		return DNULL;

	return sfm_GetFileList(&m_pServerMgr->m_FileMgr, pDirName);
}


// Server 0x100209c2.
void MyServerInterface::FreeFileList(FileEntry *pList)
{
	ci_FreeFileList(pList);
}


// Server 0x100209cf.
DBOOL MyServerInterface::StartWorld(StartGameRequest *pRequest)
{
	if (!m_pServerMgr)
		return FALSE;

	m_pServerMgr->SetGameInfo(pRequest->m_pGameInfo, pRequest->m_GameInfoLen);
	return m_pServerMgr->DoStartWorld(pRequest->m_WorldName, 3, time_GetTime()) == DE_OK;
}


// Server 0x10020a42.
int MyServerInterface::GetNumClients()
{
	if (!m_pServerMgr)
		return 0;

	return m_pServerMgr->GetNumClients();
}


// Server 0x10020a51.
DBOOL MyServerInterface::GetClientName(int index, char *pName, int maxChars)
{
	if (!m_pServerMgr)
		return FALSE;

	return m_pServerMgr->GetClientName(index, pName, maxChars);
}


// Server 0x10020a70.
DBOOL MyServerInterface::GetClientInfo(int index, ClientInfo* pInfo)
{
	if (!m_pServerMgr)
		return FALSE;

	return m_pServerMgr->GetClientInfo(index, pInfo);
}


// Server 0x10020a8b.
DBOOL MyServerInterface::BootClient(DDWORD dwClientID)
{
	if (!m_pServerMgr)
		return FALSE;

	return m_pServerMgr->BootClient(dwClientID);
}


// Server 0x10020acc.
int MyServerInterface::GetErrorCode()
{
	if (!m_pServerMgr)
		return -1;

	return m_pServerMgr->GetErrorCode();
}


// Server 0x10020adc.
void MyServerInterface::GetErrorString(char *pString, int maxLen)
{
	if (!m_pServerMgr)
		pString[0] = 0;
	else
		m_pServerMgr->GetErrorString(pString, maxLen);
}


// Server 0x10020afb.
DBOOL MyServerInterface::Update(long flags)
{
	DBOOL bRet;

	if (!m_pServerMgr)
		return FALSE;

	m_bInUpdate = 1;
	bRet = m_pServerMgr->Update(flags, time_GetTime());
	m_bInUpdate = 0;
	return bRet;
}


// The arguments are not used. Server 0x10020b2c.
DBOOL MyServerInterface::InitNetworking(char *pDriver, DDWORD dwFlags)
{
	if (!m_pServerMgr)
		return FALSE;

	m_pServerMgr->m_NetMgr.InitDrivers();
	return TRUE;
}


// RETAIL BUG: this function and the next three do not check
// m_pServerMgr. Server 0x10020b47.
DBOOL MyServerInterface::GetServiceList(NetService *&pListHead)
{
#ifdef LITHTECH_MODERN
	// M-B45.
	if (!m_pServerMgr)
		return FALSE;

#endif
	return m_pServerMgr->m_NetMgr.GetServiceList(pListHead) == DE_OK;
}


// Server 0x10020b61.
DBOOL MyServerInterface::FreeServiceList(NetService *pListHead)
{
#ifdef LITHTECH_MODERN
	// M-B45.
	if (!m_pServerMgr)
		return FALSE;

#endif
	return m_pServerMgr->m_NetMgr.FreeServiceList(pListHead) == DE_OK;
}


// Server 0x10020b7b.
DBOOL MyServerInterface::SelectService(HNETSERVICE hNetService)
{
#ifdef LITHTECH_MODERN
	// M-B45.
	if (!m_pServerMgr)
		return FALSE;

#endif
	return m_pServerMgr->m_NetMgr.SelectService(hNetService) == DE_OK;
}


// Server 0x10020b95.
DBOOL MyServerInterface::UpdateSessionName(const char* sName)
{
#ifdef LITHTECH_MODERN
	// M-B45.
	if (!m_pServerMgr)
		return FALSE;

#endif
	return m_pServerMgr->m_NetMgr.UpdateSessionName((char*)sName) == DE_OK;
}


// Server 0x10020a14.
// The 3.x form: the result of HostSession is tested with an if.
DBOOL MyServerInterface::HostGame(NetHost* pHostInfo)
{
	CBaseDriver *pDriver;

	if (!m_pServerMgr)
		return FALSE;

	if (!pHostInfo)
		return FALSE;

	pDriver = m_pServerMgr->m_NetMgr.m_pMainDriver;
	if (!pDriver)
		return FALSE;

	if (pDriver->HostSession(pHostInfo) != DE_OK)
		return FALSE;

	return TRUE;
}


// Server 0x10020aa2.
DBOOL MyServerInterface::GetTcpIpAddress(char* sAddress, DDWORD dwBufferSize, unsigned short &hostPort)
{
	if (!m_pServerMgr)
		return FALSE;

	return m_pServerMgr->m_NetMgr.GetTcpIpAddress(sAddress, dwBufferSize, hostPort) == DE_OK;
}


// Sends data with the TCP/IP driver. RETAIL BUG: it does not check
// m_pServerMgr. Server 0x10020baf.
DRESULT MyServerInterface::SendTo(const void *pData, DDWORD len, const char *sAddr, DDWORD port)
{
	DDWORD i;
	CBaseDriver *pDriver;

#ifdef LITHTECH_MODERN
	// M-B45.
	if (!m_pServerMgr)
		return LT_NOTINITIALIZED;

#endif
	for (i=0; i < m_pServerMgr->m_NetMgr.m_Drivers.GetSize(); i++)
	{
		pDriver = m_pServerMgr->m_NetMgr.m_Drivers[i];
		if (pDriver->m_DriverFlags & NETDRIVER_TCPIP)
			return pDriver->SendTo((void*)pData, len, (char*)sAddr, port);
	}

	return LT_NOTINITIALIZED;
}


// Server 0x10020bf3. Exported.
extern "C" __declspec(dllexport) SI_CREATESTATUS CreateServer(int version, DGUID &appGuid, ServerInterface **ppServer)
{
	int status;

	*ppServer = DNULL;

	if (g_ServerInterface.m_pServerMgr)
		return SI_ALREADYINSTANCED;

	if (version != SI_VERSION)
		return SI_INVALIDVERSION;

	status = dsi_InitResources();
	if (status != 0)
		return (status == 1) ? SI_CANTLOADRESOURCEMODULE : SI_ERRORINITTING;

	g_ServerInterface.m_pServerMgr = new CServerMgr;
	if (g_ServerInterface.m_pServerMgr)
	{
		if (g_ServerInterface.m_pServerMgr->Init())
		{
			g_ServerInterface.m_pServerMgr->m_NetMgr.m_Guid = appGuid;
			*ppServer = &g_ServerInterface;
			return SI_OK;
		}

		delete g_ServerInterface.m_pServerMgr;
		g_ServerInterface.m_pServerMgr = DNULL;
	}

	dsi_TermResources();
	return SI_ERRORINITTING;
}


// Server 0x10020e51. Exported.
extern "C" __declspec(dllexport) void DeleteServer()
{
	if (g_ServerInterface.m_pServerMgr)
	{
		g_ServerInterface.m_pServerMgr->Term();
		delete g_ServerInterface.m_pServerMgr;
		g_ServerInterface.m_pServerMgr = DNULL;
		dsi_TermResources();
	}
}
