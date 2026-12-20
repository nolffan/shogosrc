// server_interface.cpp -- STAND-IN: partly written (src/engine/SPLIT.md, package P8).
// server.dll 0x100205eb..0x10020f1a (43 functions).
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
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "server_interface_impl.h"


// Defined in other files (to headers at integration)
int		dsi_InitResources();	// server 0x1000a8c9 (dsys_interface.cpp; name ours)
void	dsi_TermResources();	// server 0x1000a92c (dsys_interface.cpp; name ours)


// server 0x1004e4a8 (static constructor 0x10020605, atexit 0x10020628).
MyServerInterface g_ServerInterface;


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


// ---------------------------------------------------------------- //
// STAND-IN: the 27 ServerInterface functions (server_interface_impl.h),
// empty so that server.dll links. Four of them are written and
// identical in out/engine/lead-cs/ht/b/b_smgr2.cpp: SetAppHandler
// 0x100208ee, SendToServerShell 0x10020937, GetErrorCode 0x10020acc,
// Update 0x10020afb. Replace each one; keep the vtable order of the header.
// ---------------------------------------------------------------- //

DRESULT MyServerInterface::SetAppHandler(ServerAppHandler *pHandler) {return DE_OK;}
DRESULT MyServerInterface::RunConsoleString(char *pStr) {return DE_OK;}
DRESULT MyServerInterface::GetConsoleVar(char *pName, HCONSOLEVAR *hVar, char *pDefaultVal) {return DE_OK;}
DRESULT MyServerInterface::GetVarValueFloat(HCONSOLEVAR hVar, float *val) {return DE_OK;}
DRESULT MyServerInterface::GetVarValueString(HCONSOLEVAR hVar, char *pStr, DDWORD maxLen) {return DE_OK;}
DRESULT MyServerInterface::LoadConfigFile(char *pFilename) {return DE_OK;}
DRESULT MyServerInterface::SaveConfigFile(char *pFilename) {return DE_OK;}
DRESULT MyServerInterface::SendToServerShell(char *pInfo) {return DE_OK;}
DBOOL MyServerInterface::AddResources(char **pResources, DDWORD nResources) {return FALSE;}
FileEntry* MyServerInterface::GetFileList(char *pDirName) {return DNULL;}
void MyServerInterface::FreeFileList(FileEntry *pList) {}
DBOOL MyServerInterface::StartWorld(StartGameRequest *pRequest) {return FALSE;}
int MyServerInterface::GetNumClients() {return 0;}
DBOOL MyServerInterface::GetClientName(int index, char *pName, int maxChars) {return FALSE;}
DBOOL MyServerInterface::GetClientInfo(int index, ClientInfo* pInfo) {return FALSE;}
DBOOL MyServerInterface::BootClient(DDWORD dwClientID) {return FALSE;}
int MyServerInterface::GetErrorCode() {return 0;}
void MyServerInterface::GetErrorString(char *pString, int maxLen) {}
DBOOL MyServerInterface::Update(long flags) {return FALSE;}
DBOOL MyServerInterface::InitNetworking(char *pDriver, DDWORD dwFlags) {return FALSE;}
DBOOL MyServerInterface::GetServiceList(NetService *&pListHead) {return FALSE;}
DBOOL MyServerInterface::FreeServiceList(NetService *pListHead) {return FALSE;}
DBOOL MyServerInterface::SelectService(HNETSERVICE hNetService) {return FALSE;}
DBOOL MyServerInterface::UpdateSessionName(const char* sName) {return FALSE;}
DBOOL MyServerInterface::HostGame(NetHost* pHostInfo) {return FALSE;}
DBOOL MyServerInterface::GetTcpIpAddress(char* sAddress, DDWORD dwBufferSize, unsigned short &hostPort) {return FALSE;}
DRESULT MyServerInterface::SendTo(const void *pData, DDWORD len, const char *sAddr, DDWORD port) {return DE_OK;}
