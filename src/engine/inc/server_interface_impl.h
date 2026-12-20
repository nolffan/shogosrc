//------------------------------------------------------------------
//
//	FILE	  : server_interface_impl.h
//
//	PURPOSE	  : The class that implements ServerInterface
//              (src/Shogo/Misc/server_interface.h) in server.dll
//              (server_interface.cpp; not in Client.exe).
//
//	NOTE	  : Ours. The class name is from NOLF's reconstruction
//              (a "MyServerInterface::OpenFile" string in NOLF's
//              server.dll). Shogo's strings give only
//              "ServerInterface::<function>".
//
//------------------------------------------------------------------

#ifndef __SERVER_INTERFACE_IMPL_H__
#define __SERVER_INTERFACE_IMPL_H__


	#include "bdefs.h"
	#include "server_interface.h"


	class CServerMgr;


	// The vtable (server 0x100425c4) has 27 functions, in the order
	// of server_interface.h. There is no virtual destructor.
	//    0 SetAppHandler       0x100208ee    14 GetClientInfo     0x10020a70
	//    1 RunConsoleString    0x1002063f    15 BootClient        0x10020a8b
	//    2 GetConsoleVar       0x1002068d    16 GetErrorCode      0x10020acc
	//    3 GetVarValueFloat    0x1002078d    17 GetErrorString    0x10020adc
	//    4 GetVarValueString   0x100207da    18 Update            0x10020afb
	//    5 LoadConfigFile      0x10020843    19 InitNetworking    0x10020b2c
	//    6 SaveConfigFile      0x1002089b    20 GetServiceList    0x10020b47
	//    7 SendToServerShell   0x10020937    21 FreeServiceList   0x10020b61
	//    8 AddResources        0x1002098c    22 SelectService     0x10020b7b
	//    9 GetFileList         0x100209a7    23 UpdateSessionName 0x10020b95
	//   10 FreeFileList        0x100209c2    24 HostGame          0x10020a14
	//   11 StartWorld          0x100209cf    25 GetTcpIpAddress   0x10020aa2
	//   12 GetNumClients       0x10020a42    26 SendTo            0x10020baf
	//   13 GetClientName       0x10020a51
	//
	// 0xc bytes. The one instance is g_ServerInterface (server
	// 0x1004e4a8, .bss). Its static constructor is server 0x10020605
	// (0x1002060f clears the members and sets the vptr); 0x10020628
	// registers the destructor 0x10020634 (it sets the vptr only).
	class MyServerInterface : public ServerInterface
	{
	public:

						MyServerInterface()
						{
							m_bInUpdate = 0;
							m_pServerMgr = DNULL;
						}

						~MyServerInterface() {}

		virtual DRESULT	SetAppHandler(ServerAppHandler *pHandler);
		virtual DRESULT	RunConsoleString(char *pStr);
		virtual DRESULT GetConsoleVar(char *pName, HCONSOLEVAR *hVar, char *pDefaultVal);
		virtual DRESULT GetVarValueFloat(HCONSOLEVAR hVar, float *val);
		virtual DRESULT GetVarValueString(HCONSOLEVAR hVar, char *pStr, DDWORD maxLen);
		virtual DRESULT LoadConfigFile(char *pFilename);
		virtual DRESULT SaveConfigFile(char *pFilename);
		virtual DRESULT	SendToServerShell(char *pInfo);
		virtual DBOOL	AddResources(char **pResources, DDWORD nResources);
		virtual struct FileEntry_t*	GetFileList(char *pDirName);
		virtual void	FreeFileList(struct FileEntry_t *pList);
		virtual DBOOL	StartWorld(StartGameRequest *pRequest);
		virtual int		GetNumClients();
		virtual DBOOL	GetClientName(int index, char *pName, int maxChars);
		virtual DBOOL	GetClientInfo(int index, ClientInfo* pInfo);
		virtual	DBOOL	BootClient(DDWORD dwClientID);
		virtual int		GetErrorCode();
		virtual void	GetErrorString(char *pString, int maxLen);
		virtual DBOOL	Update(long flags);
		virtual DBOOL	InitNetworking(char *pDriver, DDWORD dwFlags);
		virtual DBOOL	GetServiceList(NetService *&pListHead);
		virtual DBOOL	FreeServiceList(NetService *pListHead);
		virtual DBOOL	SelectService(HNETSERVICE hNetService);
		virtual DBOOL	UpdateSessionName(const char* sName);
		virtual DBOOL	HostGame(NetHost* pHostInfo);
		virtual DBOOL	GetTcpIpAddress(char* sAddress, DDWORD dwBufferSize, unsigned short &hostPort);
		virtual DRESULT	SendTo(const void *pData, DDWORD len, const char *sAddr, DDWORD port);

	public:

		CServerMgr		*m_pServerMgr;		// +0x04 (server 0x100208ee and all the others; CreateServer 0x10020c44)
		DDWORD			m_bInUpdate;		// +0x08 1 in Update (server 0x10020b08, 0x10020b24)
	};

	typedef char __check_MyServerInterface[(sizeof(MyServerInterface) == 0xc) ? 1 : -1];


	// Server 0x1004e4a8 (server_interface.cpp).
	extern MyServerInterface g_ServerInterface;


#endif  // __SERVER_INTERFACE_IMPL_H__
