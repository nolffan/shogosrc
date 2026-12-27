//------------------------------------------------------------------
//
//	FILE	  : dplaydriver.cpp
//
//	PURPOSE	  : The DirectPlay net driver ("dplay2"). The net manager
//              uses it for the DirectPlay services (IPX, modem,
//              serial) and the lobby launch. TCP/IP goes through the
//              "internet" driver (tcpdriver.cpp).
//
//	CREATED	  : Client.exe 0x41d9a0..0x4201a2; server.dll
//              0x10008e0a..0x1000a713.
//
//	NOTE	  : No later engine has this file. The class name is from
//              the retail strings ("CDPlayDriver2::Disconnect",
//              "DPlayDriver2::HostSession"). Other names are ours.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "netmgr.h"
#include <dplay.h>
#include <dplobby.h>


// Defined in other files (to headers at integration)

	// debugging.cpp: DebugOut (bdefs.h).


// ------------------------------------------------------------------ //
// The GUIDs.
// ------------------------------------------------------------------ //

// The service provider GUIDs of dplay.h. The engine has its own copies
// in .data (Client 0x482218..0x482257), in this order.
GUID g_DPSPGuid_IPX		= {0x685bc400, 0x9d2c, 0x11cf, {0xa9, 0xcd, 0x0, 0xaa, 0x0, 0x68, 0x86, 0xe3}};
GUID g_DPSPGuid_TCPIP	= {0x36e95ee0, 0x8577, 0x11cf, {0x96, 0xc, 0x0, 0x80, 0xc7, 0x53, 0x4e, 0x82}};
GUID g_DPSPGuid_Modem	= {0x44eaa760, 0xcb68, 0x11cf, {0x9c, 0x4e, 0x0, 0xa0, 0xc9, 0x5, 0x42, 0x5e}};
GUID g_DPSPGuid_Serial	= {0x0f1d6860, 0x88d9, 0x11cf, {0x9c, 0x4e, 0x0, 0xa0, 0xc9, 0x5, 0x42, 0x5e}};

// The interface GUIDs IID_IDirectPlay3A, IID_IDirectPlayLobby3A and
// DPAID_INet come from dxguid.lib (Client.dsp and server.dsp link it).
// In the retail images they are library data in .rdata (Client
// 0x47cb10, 0x47cbf0, 0x47ccc0; server 0x100435c8 and on).
//
// The null GUID is also in .rdata (Client 0x47d720; uuid.lib has
// GUID_NULL). The projects do not link uuid.lib, thus it is here.
static const GUID s_NullGuid					= {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};


// ------------------------------------------------------------------ //
// Classes.
// ------------------------------------------------------------------ //

class CDPlayDriver2;


// A connection: a DirectPlay player. Size 0xa4 (Client 0x41f455).
class CDPlayConn : public CBaseConn
{
public:

	DPID			m_PlayerID;			// +0xa0 (Client 0x41f47a)
};


// A session that the driver found (or hosts). Its NetSession part goes
// to the caller of GetSessionList (Client 0x41eab0).
// Vtable Client 0x47b808 (the destructor is NetSession's).
class CDPlayNetSession : public NetSession
{
public:

					CDPlayNetSession()
					{
						m_pDriver = DNULL;
					}

					CDPlayNetSession(CDPlayDriver2 *pDriver)
					{
						m_pDriver = pDriver;
					}

public:

	CDPlayDriver2	*m_pDriver;			// +0x109c (Client 0x41e946)
};


// Vtable Client 0x47b804, server 0x100423c4. Size 0x10fc (Client 0x41e8fb).
class CDPlaySession : public CDPlayNetSession
{
public:

					CDPlaySession() {}

					CDPlaySession(CDPlayDriver2 *pDriver) : CDPlayNetSession(pDriver)
					{
						ClearDesc();
					}

	virtual			~CDPlaySession()
					{
						FreeStrings();
					}

	// Client 0x41dcf0, server 0x10009020.
	void			ClearDesc()
					{
						memset(&m_Desc, 0, sizeof(m_Desc));
						m_Array.Term();
					}

	BOOL			SetDesc(DPSESSIONDESC2 *pDesc);
	BOOL			CopyStrings(CDPlaySession *pOther);
	void			FreeStrings();
	BOOL			FillNetSession(NetSession *pSession);
	BOOL			SetName(char *pName);

public:

	DPSESSIONDESC2	m_Desc;				// +0x10a0 (Client 0x41dd46)
	CMoArray<DDWORD>	m_Array;		// +0x10f0 not known: nothing adds to it
};


// A DirectPlay service provider. HNETSERVICE is a pointer to one.
// Vtable Client 0x47b878. Size 0x98 (Client 0x41e478).
class CDPlayService : public CBaseService
{
public:

					CDPlayService()
					{
						m_Name[0] = 0;
					}

	virtual			~CDPlayService()
					{
						m_Name[0] = 0;
					}

	BOOL			Init(GUID *pGuid, char *pName, CDPlayDriver2 *pDriver);
	BOOL			FillNetService(NetService *pService);
	BOOL			IsTCP();

public:

	// +0x04 m_pDriver (CBaseService), the CDPlayDriver2 (Client 0x41e70f)
	char			m_Name[MAX_NETSERVICENAME_LEN];	// +0x08
	GUID			m_Guid;				// +0x88
};


// Vtable Client 0x47b79c. Size 0x11bc (Client 0x41d9a2).
class CDPlayDriver2 : public CBaseDriver
{
public:

					CDPlayDriver2()
					{
						InitVars();
					}

	virtual			~CDPlayDriver2()
					{
						Term();
					}

	// Server 0x10008fb9 (inline in Client.exe).
	void			InitVars()
					{
						m_pDP1 = DNULL;
						m_pLobbyDP = DNULL;
						m_pDP = DNULL;
						m_pLobby1 = DNULL;
						m_pLobby = DNULL;
						m_pCurService = DNULL;
						m_bSessionSet = FALSE;
						m_Session.ClearDesc();
						m_pLobbyConnection = DNULL;
						m_bHost = FALSE;
						strcpy(m_Name, "dplay2");
						memset(&m_ServiceGuid, 0, sizeof(m_ServiceGuid));
					}

	// The CBaseDriver functions.
	virtual BOOL	Init();
	virtual void	Term();
	virtual void	Update() {}
	virtual DRESULT	GetServiceList(NetService* &pListHead);
	virtual DRESULT	SelectService(HNETSERVICE hNetService);
	virtual DRESULT	GetSessionList(NetSession* &pListHead, char *pInfo);
	virtual DRESULT	HostSession(NetHost *pHostInfo);
	virtual DRESULT	JoinSession(NetSession *pSession);
	virtual DRESULT	UpdateSessionName(char *pName);
	virtual DRESULT	GetSessionName(char *pName, DDWORD bufferSize);
	virtual BOOL	IsLobbyLaunched();
	virtual BOOL	GetLobbyLaunchInfo(void **ppLobbyLaunchData);
	virtual DRESULT	HostLobbyLaunchSession(void *pInfo);
	virtual BOOL	_v4c();			// joins the session of the lobby launch
	virtual DRESULT	ConnectTCP(char *pAddress);
	virtual void	Disconnect(CBaseConn *pConn, DDWORD reason);
	virtual BOOL	SendPacket(void *pData, DDWORD dataLen, DDWORD extraSpace, CBaseConn *pConn);
	virtual BOOL	GetPacket(CPacket *pPacket);

	void			ClearServices();
	int				EnumServices();
	void			SetServiceGuid(GUID *pGuid);
	CDPlayService*	AddService(GUID *pGuid, char *pName);
	BOOL			IsValidService(CDPlayService *pService);
	int				EnumSessions();
	CDPlaySession*	AddSession(DPSESSIONDESC2 *pDesc);
	void			ClearConnections();
	CDPlayConn*		FindConnection(DPID id, DDWORD *pIndex);
	BOOL			HostGetPacket(CPacket *pPacket);
	BOOL			ClientGetPacket(CPacket *pPacket);
	BOOL			ConnectToServer();
	BOOL			ConnectWithAddress(void *pAddress, DDWORD addressSize);

public:

	CMoArray<CDPlaySession*>	m_Sessions;		// +0x50 the result of EnumSessions
	CDPlaySession	m_Session;					// +0x5c the session that we host or joined
	BOOL			m_bSessionSet;				// +0x1158
	CMoArray<CDPlayService*>	m_Services;		// +0x115c
	CMoArray<CDPlayConn*>		m_Connections;	// +0x1168
	LPDIRECTPLAY	m_pDP1;						// +0x1174 from DirectPlayCreate
	LPDIRECTPLAY2	m_pLobbyDP;					// +0x1178 from IDirectPlayLobby::Connect
	LPDIRECTPLAY3A	m_pDP;						// +0x117c
	LPDIRECTPLAYLOBBYA	m_pLobby1;				// +0x1180
	LPDIRECTPLAYLOBBY3A	m_pLobby;				// +0x1184
	DPLCONNECTION	*m_pLobbyConnection;		// +0x1188 the lobby launch settings
	GUID			m_AppGuid;					// +0x118c (CNetMgr::m_Guid)
	GUID			m_ServiceGuid;				// +0x119c
	CDPlayService	*m_pCurService;				// +0x11ac
	BOOL			m_bHost;					// +0x11b0
	DPID			m_PlayerID;					// +0x11b4
	DPID			m_ServerID;					// +0x11b8
};

typedef char __check_CDPlayDriver2[(sizeof(CDPlayDriver2) == 0x11bc) ? 1 : -1];
typedef char __check_CDPlaySession[(sizeof(CDPlaySession) == 0x10fc) ? 1 : -1];
typedef char __check_CDPlayService[(sizeof(CDPlayService) == 0x98) ? 1 : -1];
typedef char __check_CDPlayConn[(sizeof(CDPlayConn) == 0xa4) ? 1 : -1];


// ------------------------------------------------------------------ //
// The driver maker.
// ------------------------------------------------------------------ //

// Client 0x41d9a0, server 0x10008e0a.
CBaseDriver* CreateDPlayDriver()
{
	return new CDPlayDriver2;
}


// ------------------------------------------------------------------ //
// CDPlaySession.
// ------------------------------------------------------------------ //

// Client 0x41dd30, server 0x10009045.
BOOL CDPlaySession::SetDesc(DPSESSIONDESC2 *pDesc)
{
	if(!pDesc)
		return FALSE;

	memcpy(&m_Desc, pDesc, sizeof(m_Desc));
	m_Desc.dwSize = sizeof(m_Desc);
	m_Desc.lpszSessionNameA = DNULL;
	m_Desc.lpszPasswordA = DNULL;

	if(pDesc->lpszSessionNameA && strlen(pDesc->lpszSessionNameA) > 0)
	{
		m_Desc.lpszSessionNameA = new char[strlen(pDesc->lpszSessionNameA) + 8];
		strcpy(m_Desc.lpszSessionNameA, pDesc->lpszSessionNameA);
	}

	if(pDesc->lpszPasswordA && strlen(pDesc->lpszPasswordA) > 0)
	{
		m_Desc.lpszPasswordA = new char[strlen(pDesc->lpszPasswordA) + 8];
		strcpy(m_Desc.lpszPasswordA, pDesc->lpszPasswordA);
	}

	return TRUE;
}


// Client 0x41de20, server 0x100090f2. Only the two strings: the rest of
// the description stays.
BOOL CDPlaySession::CopyStrings(CDPlaySession *pOther)
{
	char *pStr;

	FreeStrings();

	pStr = pOther->m_Desc.lpszSessionNameA;
	if(pStr)
	{
		m_Desc.lpszSessionNameA = new char[strlen(pStr) + 1];
		strcpy(m_Desc.lpszSessionNameA, pStr);
	}

	pStr = pOther->m_Desc.lpszPasswordA;
	if(pStr)
	{
		m_Desc.lpszPasswordA = new char[strlen(pStr) + 1];
		strcpy(m_Desc.lpszPasswordA, pStr);
	}

	return TRUE;
}


// Client 0x41ded0, server 0x10009157.
void CDPlaySession::FreeStrings()
{
	if(m_Desc.lpszSessionNameA)
	{
		delete [] m_Desc.lpszSessionNameA;
		m_Desc.lpszSessionNameA = DNULL;
	}

	if(m_Desc.lpszPasswordA)
	{
		delete [] m_Desc.lpszPasswordA;
		m_Desc.lpszPasswordA = DNULL;
	}

	m_Desc.dwSize = 0;
}


// Client 0x41df20, server 0x10009199.
BOOL CDPlaySession::FillNetSession(NetSession *pSession)
{
	if(!pSession)
		return FALSE;

	pSession->Clear();
	pSession->m_dwMaxPlayers = m_Desc.dwMaxPlayers;
	pSession->m_dwCurPlayers = m_Desc.dwCurrentPlayers;
	memcpy(&pSession->m_guidApp, &m_Desc.guidApplication, sizeof(GUID));
	memcpy(&pSession->m_guidInst, &m_Desc.guidInstance, sizeof(GUID));

	if(m_Desc.lpszSessionNameA)
	{
		strncpy(pSession->m_sName, m_Desc.lpszSessionNameA, MAX_NETSESSIONNAME_LEN-1);
		pSession->m_sName[MAX_NETSESSIONNAME_LEN-1] = 0;
	}

	if(m_Desc.lpszPasswordA)
	{
		strncpy(pSession->m_sPassword, m_Desc.lpszPasswordA, MAX_NETPASSWORD_LEN-1);
		pSession->m_sPassword[MAX_NETPASSWORD_LEN-1] = 0;
	}

	return TRUE;
}


// Client 0x41e000, server 0x1000923a.
BOOL CDPlaySession::SetName(char *pName)
{
	if(!pName)
		return FALSE;

	if(m_Desc.lpszSessionNameA)
	{
		delete [] m_Desc.lpszSessionNameA;
		m_Desc.lpszSessionNameA = DNULL;
	}

	m_Desc.lpszSessionNameA = new char[strlen(pName) + 8];
	strcpy(m_Desc.lpszSessionNameA, pName);
	return TRUE;
}


// ------------------------------------------------------------------ //
// CDPlayService.
// ------------------------------------------------------------------ //

// Client 0x41e080, server 0x10009289.
BOOL CDPlayService::Init(GUID *pGuid, char *pName, CDPlayDriver2 *pDriver)
{
	if(!pGuid)
		return FALSE;

	if(!pName)
		return FALSE;

	memcpy(&m_Guid, pGuid, sizeof(GUID));
	strcpy(m_Name, pName);
	m_pDriver = pDriver;
	return TRUE;
}


// Client 0x41e0f0, server 0x100092cd.
BOOL CDPlayService::FillNetService(NetService *pService)
{
	if(!pService)
		return FALSE;

	memset(pService, 0, sizeof(NetService));
	pService->m_handle = (HNETSERVICE)this;
	memcpy(&pService->m_guidService, &m_Guid, sizeof(GUID));
	strcpy(pService->m_sName, m_Name);
	return TRUE;
}


// Client 0x41e160, server 0x10009316.
BOOL CDPlayService::IsTCP()
{
	return IsEqualGUID(m_Guid, g_DPSPGuid_TCPIP);
}


// ------------------------------------------------------------------ //
// CDPlayDriver2.
// ------------------------------------------------------------------ //

// Client 0x41e180, server 0x10009332.
BOOL CDPlayDriver2::Init()
{
	if(!m_pNetMgr)
		return FALSE;

	memcpy(&m_AppGuid, &m_pNetMgr->m_Guid, sizeof(GUID));
	m_bSessionSet = FALSE;
	m_Session.ClearDesc();
	return TRUE;
}


// Client 0x41e200, server 0x10009369.
void CDPlayDriver2::Term()
{
	ClearConnections();
	DeleteAndClearArray(m_Sessions);

	if(m_pCurService)
	{
		delete m_pCurService;
		m_pCurService = DNULL;
	}

	ClearServices();

	if(m_pLobbyConnection)
	{
		delete [] (char*)m_pLobbyConnection;
		m_pLobbyConnection = DNULL;
	}

	if(m_pLobby1)
	{
		m_pLobby1->Release();
		m_pLobby1 = DNULL;
	}

	if(m_pLobby)
	{
		m_pLobby->Release();
		m_pLobby = DNULL;
	}

	if(m_pDP1)
	{
		m_pDP1->Release();
		m_pDP1 = DNULL;
	}

	if(m_pLobbyDP)
	{
		m_pLobbyDP->Release();
		m_pLobbyDP = DNULL;
	}

	if(m_pDP)
	{
		m_pDP->Close();
		m_pDP->Release();
		m_pDP = DNULL;
	}
}


// Client 0x41e300, server 0x1000943b.
void CDPlayDriver2::ClearServices()
{
	DDWORD i;

	for(i=0; i < m_Services.GetSize(); i++)
		delete m_Services[i];

	m_Services.SetSize(0);
}


// The DirectPlayEnumerate callback. Client 0x41e390, server 0x10009498.
static BOOL FAR PASCAL dp_EnumServicesCallback(LPGUID lpguidSP, LPSTR lpSPName,
	DWORD dwMajorVersion, DWORD dwMinorVersion, LPVOID lpContext)
{
	CDPlayDriver2 *pDriver;
	CDPlayService *pService;
	LPDIRECTPLAY pDP;

	pDriver = (CDPlayDriver2*)lpContext;
	if(!pDriver)
		return FALSE;

	// TCP/IP is the "internet" driver.
	if(strstr(lpSPName, "TCP"))
		return TRUE;

	// Is the service provider there?
	pDP = DNULL;
	if(DirectPlayCreate(lpguidSP, &pDP, DNULL) != DP_OK || !pDP)
		return TRUE;

	pDP->Release();

	pService = pDriver->AddService(lpguidSP, lpSPName);
	if(!pService)
		return FALSE;

	if(pService->IsTCP())
		pDriver->SetServiceGuid(&pService->m_Guid);

	return TRUE;
}


// Client 0x41e360, server 0x10009475. Returns the number of services.
int CDPlayDriver2::EnumServices()
{
	ClearServices();

	if(DirectPlayEnumerate(dp_EnumServicesCallback, this) != DP_OK)
		return 0;

	return m_Services.GetSize();
}


// Client 0x41e420, server 0x10009511.
void CDPlayDriver2::SetServiceGuid(GUID *pGuid)
{
	if(pGuid)
		memcpy(&m_ServiceGuid, pGuid, sizeof(GUID));
}


// Client 0x41e450, server 0x10009530.
CDPlayService* CDPlayDriver2::AddService(GUID *pGuid, char *pName)
{
	CDPlayService *pService;

	if(!pGuid)
		return DNULL;

	if(!pName)
		return DNULL;

	pService = new CDPlayService;
	if(!pService->Init(pGuid, pName, this))
	{
		delete pService;
		return DNULL;
	}

	m_Services.Append(pService);
	return pService;
}


// Client 0x41e630, server 0x100095e1.
DRESULT CDPlayDriver2::GetServiceList(NetService* &pListHead)
{
	CDPlayService *pService;
	NetService *pNetService;
	DDWORD i, nServices;

	EnumServices();

	pListHead = DNULL;
	nServices = m_Services.GetSize();
	for(i=0; i < nServices; i++)
	{
		pService = m_Services[i];
		pNetService = new NetService;

		if(pNetService && pService)
		{
			pService->FillNetService(pNetService);
			pNetService->m_pNext = pListHead;
			pListHead = pNetService;
		}
	}

	return LT_OK;
}


// Client 0x41e6b0, server 0x10009652.
BOOL CDPlayDriver2::IsValidService(CDPlayService *pService)
{
	DDWORD i;

	if(!pService)
		return FALSE;

	for(i=0; i < m_Services.GetSize(); i++)
	{
		if(m_Services[i] && m_Services[i] == pService)
			return TRUE;
	}

	return FALSE;
}


// Client 0x41e6f0, server 0x1000968b.
DRESULT CDPlayDriver2::SelectService(HNETSERVICE hNetService)
{
	CDPlayService *pService, *pTest;
	GUID *pGuid;
	DDWORD i;

	pService = (CDPlayService*)hNetService;
	if(pService && IsValidService(pService) && pService->m_pDriver == this)
	{
		pGuid = &pService->m_Guid;
		if(pGuid && DirectPlayCreate(pGuid, &m_pDP1, DNULL) == DP_OK && m_pDP1)
		{
			if(m_pDP1->QueryInterface(IID_IDirectPlay3A, (void**)&m_pDP) == DP_OK && m_pDP)
			{
				// Keep only the selected service.
				for(i=0; i < m_Services.GetSize(); i++)
				{
					pTest = m_Services[i];
					if(pTest && pTest != pService)
						delete pTest;
				}

				m_Services.Term();
				m_pCurService = pService;
				return LT_OK;
			}
		}
	}

	return LT_ERROR;
}


// The EnumSessions callback. Client 0x41e8b0, server 0x100097ad.
static BOOL FAR PASCAL dp_EnumSessionsCallback(LPCDPSESSIONDESC2 lpThisSD,
	LPDWORD lpdwTimeOut, DWORD dwFlags, LPVOID lpContext)
{
	if(lpContext && !(dwFlags & DPESC_TIMEDOUT) && lpThisSD)
	{
		((CDPlayDriver2*)lpContext)->AddSession((DPSESSIONDESC2*)lpThisSD);
		return TRUE;
	}

	return FALSE;
}


// Client 0x41e7e0, server 0x1000973f. Returns the number of sessions.
int CDPlayDriver2::EnumSessions()
{
	DPSESSIONDESC2 desc;

	if(!m_pDP)
		return 0;

	if(!m_pNetMgr)
		return 0;

	DeleteAndClearArray(m_Sessions);

	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.guidApplication = m_AppGuid;

	if(m_pDP->EnumSessions(&desc, 0, dp_EnumSessionsCallback, this, 0) != DP_OK)
		return 0;

	return m_Sessions.GetSize();
}


// Client 0x41e8e0, server 0x100097d6.
CDPlaySession* CDPlayDriver2::AddSession(DPSESSIONDESC2 *pDesc)
{
	CDPlaySession *pSession;

	if(!pDesc)
		return DNULL;

	pSession = new CDPlaySession(this);
	if(!pSession->SetDesc(pDesc))
	{
		delete pSession;
		return DNULL;
	}

	m_Sessions.Append(pSession);
	return pSession;
}


// Client 0x41eab0, server 0x10009876. The sessions themselves go to the
// caller (CNetMgr::FreeSessionList deletes them).
DRESULT CDPlayDriver2::GetSessionList(NetSession* &pListHead, char *pInfo)
{
	CDPlaySession *pSession;
	DDWORD i;

	pListHead = DNULL;
	EnumSessions();

	for(i=0; i < m_Sessions.GetSize(); i++)
	{
		pSession = m_Sessions[i];
		pSession->FillNetSession(pSession);
		pSession->m_pNext = pListHead;
		pListHead = pSession;
	}

	m_Sessions.SetSize(0);
	return LT_OK;
}


// Client 0x41eb10, server 0x100098cb.
DRESULT CDPlayDriver2::HostSession(NetHost *pHostInfo)
{
	DPSESSIONDESC2 desc;
	DPNAME name;
	DWORD size;
	void *pData;

	if(!pHostInfo)
		RETURN_ERROR(1, DPlayDriver2::HostSession, DE_INVALIDPARAMS);

	if(!m_pDP || !m_pNetMgr)
		RETURN_ERROR(1, DPlayDriver2::HostSession, LT_NOTINITIALIZED);

	if(!m_pCurService && !m_pLobbyConnection)
		RETURN_ERROR(1, DPlayDriver2::HostSession, LT_NOTINITIALIZED);

	memset(&desc, 0, sizeof(desc));
	desc.dwMaxPlayers = pHostInfo->m_dwMaxPlayers + 1;
	desc.lpszSessionNameA = pHostInfo->m_sName;
	desc.dwFlags = pHostInfo->m_dwFlags | DPSESSION_KEEPALIVE | DPSESSION_CLIENTSERVER;
	desc.dwSize = sizeof(desc);
	memcpy(&desc.guidApplication, &m_AppGuid, sizeof(desc.guidApplication));
	if(pHostInfo->m_sPassword && pHostInfo->m_sPassword[0])
		desc.lpszPasswordA = pHostInfo->m_sPassword;

	// A lobby launch has the session already.
	if(!m_pLobbyConnection)
	{
		if(m_pDP->Open(&desc, DPOPEN_CREATE) != DP_OK)
			RETURN_ERROR_PARAM(1, DPlayDriver2::HostSession, LT_ERROR, "IDirectPlay::Open() failed");
	}

	// Get the session description that DirectPlay made.
	size = 0;
	m_pDP->GetSessionDesc(DNULL, &size);
	if(!size)
		RETURN_ERROR_PARAM(1, DPlayDriver2::HostSession, LT_ERROR, "IDirectPlay::GetSessionDesc() failed");

	pData = new char[size];
	if(!pData)
		RETURN_ERROR_PARAM(1, DPlayDriver2::HostSession, LT_ERROR, "Out of memory");

	if(m_pDP->GetSessionDesc(pData, &size) != DP_OK)
	{
		delete [] (char*)pData;
		RETURN_ERROR_PARAM(1, DPlayDriver2::HostSession, LT_ERROR, "IDirectPlay::GetSessionDesc() (second call) failed");
	}

	m_bSessionSet = m_Session.SetDesc((DPSESSIONDESC2*)pData);
	delete [] (char*)pData;

	if(!m_bSessionSet)
		RETURN_ERROR_PARAM(1, DPlayDriver2::HostSession, LT_ERROR, "AddSession() failed");

	// Make the server player.
	memset(&name, 0, sizeof(name));
	name.dwSize = sizeof(name);
	name.lpszShortNameA = m_pNetMgr->m_Name;
	if(m_pDP->CreatePlayer(&m_ServerID, &name, DNULL, DNULL, 0, DPPLAYER_SERVERPLAYER) != DP_OK)
		RETURN_ERROR_PARAM(1, DPlayDriver2::HostSession, LT_ERROR, "IDirectPlay::CreatePlayer() failed");

	m_bHost = TRUE;
	m_PlayerID = m_ServerID;
	return LT_OK;
}


// Client 0x41eeb0, server 0x10009b66. The session is one of
// GetSessionList. One if/else chain in which each arm returns: server.dll
// then puts each shared error return at its first test, as retail.
DRESULT CDPlayDriver2::JoinSession(NetSession *pNetSession)
{
	CDPlaySession *pSession;
	DPNAME name;

	pSession = (CDPlaySession*)pNetSession;
	if(!pSession)
	{
		return LT_ERROR;
	}
	else if(!m_pDP)
	{
		return LT_ERROR;
	}
	else if(!m_pNetMgr)
	{
		return LT_ERROR;
	}
	else if(m_pDP->Open(&pSession->m_Desc, DPOPEN_JOIN) != DP_OK)
	{
		return LT_ERROR;
	}
	else
	{
		m_Session.CopyStrings(pSession);
		m_bSessionSet = TRUE;
		m_bHost = FALSE;

		if(!ConnectToServer())
		{
			return LT_ERROR;
		}
		else
		{
			memset(&name, 0, sizeof(name));
			name.dwSize = sizeof(name);
			name.lpszShortNameA = m_pNetMgr->m_Name;
			return m_pDP->CreatePlayer(&m_PlayerID, &name, DNULL, DNULL, 0, 0) != DP_OK;
		}
	}
}


// Client 0x41efa0, server 0x10009c11.
// One if/else chain in which each arm returns: server.dll then puts the
// shared error return after the first test, as retail.
DRESULT CDPlayDriver2::UpdateSessionName(char *pName)
{
	if(!pName)
		return LT_ERROR;
	else if(!m_bSessionSet)
		return LT_ERROR;
	else if(!m_pDP)
		return LT_ERROR;
	else if(!m_bHost)
		return LT_ERROR;
	else if(!m_Session.SetName(pName))
		return LT_ERROR;
	else
		return m_pDP->SetSessionDesc(&m_Session.m_Desc, 0) != DP_OK;
}


// Client 0x41f030, server 0x10009c69.
DRESULT CDPlayDriver2::GetSessionName(char *pName, DDWORD bufferSize)
{
	if(!pName)
		return LT_ERROR;

	if(!m_bSessionSet)
		return LT_ERROR;

	if(!m_pDP)
		return LT_ERROR;

	if(!bufferSize)
		return LT_ERROR;

	if(strlen(m_Session.m_Desc.lpszSessionNameA) >= bufferSize)
		return LT_ERROR;

	strcpy(pName, m_Session.m_Desc.lpszSessionNameA);
	return LT_OK;
}


// Client 0x41f0d0, server 0x10009cb8.
BOOL CDPlayDriver2::SendPacket(void *pData, DDWORD dataLen, DDWORD extraSpace, CBaseConn *pConn)
{
	if(!m_pDP)
		return FALSE;

	if(!pConn)
		return FALSE;

	return m_pDP->Send(m_PlayerID, ((CDPlayConn*)pConn)->m_PlayerID, 0, pData, dataLen) == DP_OK;
}


// Client 0x41f120, server 0x10009cf4.
BOOL CDPlayDriver2::GetPacket(CPacket *pPacket)
{
	if(!m_pDP)
		return FALSE;

	if(m_bHost)
		return HostGetPacket(pPacket);
	else
		return ClientGetPacket(pPacket);
}


// Client 0x41f160, server 0x10009d1d.
void CDPlayDriver2::ClearConnections()
{
	DDWORD i;

	for(i=0; i < m_Connections.GetSize(); i++)
		delete m_Connections[i];

	m_Connections.SetSize(0);
}


// Client 0x41f1d0, server 0x10009d61.
CDPlayConn* CDPlayDriver2::FindConnection(DPID id, DDWORD *pIndex)
{
	DDWORD i;

	for(i=0; i < m_Connections.GetSize(); i++)
	{
		if(m_Connections[i]->m_PlayerID == id)
		{
			if(pIndex)
				*pIndex = i;

			return m_Connections[i];
		}
	}

	return DNULL;
}


// Client 0x41f220, server 0x10009da7.
void CDPlayDriver2::Disconnect(CBaseConn *pConn, DDWORD reason)
{
	DDWORD i;

	if(m_pDP && pConn)
		m_pDP->DestroyPlayer(((CDPlayConn*)pConn)->m_PlayerID);

	DebugOut("CDPlayDriver2::Disconnect\n");
	m_pNetMgr->DisconnectNotify(pConn);

	for(i=0; i < m_Connections.GetSize(); i++)
	{
		if(m_Connections[i] == pConn)
		{
			delete m_Connections[i];
			m_Connections.Remove(i);
		}
	}
}


#ifdef LITHTECH_MODERN
// M-B43. Takes a message that is too large for a packet out of the queue.
// FALSE if that is not possible.
static BOOL dp_DropMessage(LPDIRECTPLAY3A pDP, DPID fromID, DPID toID, DWORD flags, DWORD size)
{
	char *pData;
	HRESULT hResult;

	pData = new char[size];
	if(!pData)
		return FALSE;

	hResult = pDP->Receive(&fromID, &toID, flags, pData, &size);
	delete [] pData;
	return hResult == DP_OK;
}


#endif
// Client 0x41f3d0, server 0x10009e27. The host gets the system messages
// of the players.
// NEAR (Client): retail keeps pConn in a stack slot of its own; ours
// puts it in the dead slot of pPacket, and some registers move. Tried: a
// second pointer for the new connection (server goes near).
BOOL CDPlayDriver2::HostGetPacket(CPacket *pPacket)
{
	DPMSG_CREATEPLAYERORGROUP *pCreate;
	DPMSG_DESTROYPLAYERORGROUP *pDestroy;
	CDPlayConn *pConn;
	DWORD dataSize;
	DPID fromID, toID;
	DDWORD index;
#ifdef LITHTECH_MODERN
	HRESULT hResult;
#endif

	// RETAIL BUG: the size is set one time only. Receive changes it to the
	// size of each message, thus a larger message after a small one gives
	// DPERR_BUFFERTOOSMALL. Then the size is the size that DirectPlay
	// asks for, which can be more than the 1024 bytes of the packet.
	dataSize = 1024;
	while(1)
	{
#ifdef LITHTECH_MODERN
		dataSize = PACKET_DEFAULTSIZE;	// M-B43: for each message
#endif
		toID = m_PlayerID;
#ifdef LITHTECH_MODERN
		// M-B43: a message that is too large for the packet goes away.
		hResult = m_pDP->Receive(&fromID, &toID, DPRECEIVE_TOPLAYER, pPacket->m_Data.GetArray(), &dataSize);
		if(hResult == DPERR_BUFFERTOOSMALL &&
			dp_DropMessage(m_pDP, m_ServerID, m_PlayerID, DPRECEIVE_TOPLAYER, dataSize))
		{
			continue;
		}

		if(hResult != DP_OK)
			break;
#else
		if(m_pDP->Receive(&fromID, &toID, DPRECEIVE_TOPLAYER, pPacket->m_Data.GetArray(), &dataSize) != DP_OK)
			break;
#endif

		if(fromID == DPID_SYSMSG)
		{
			if(((DPMSG_GENERIC*)pPacket->m_Data.GetArray())->dwType == DPSYS_CREATEPLAYERORGROUP)
			{
				DebugOut("DPSYS_CREATEPLAYERORGROUP\n");

				pCreate = (DPMSG_CREATEPLAYERORGROUP*)pPacket->m_Data.GetArray();
				if(pCreate->dwPlayerType == DPPLAYERTYPE_PLAYER && pCreate->dpId != m_PlayerID)
				{
					pConn = new CDPlayConn;
					pConn->m_PlayerID = pCreate->dpId;
					pConn->m_pDriver = this;

					if(m_pNetMgr->NewConnectionNotify(pConn))
						m_Connections.Append(pConn);
					else
						delete pConn;
				}
			}
			else if(((DPMSG_GENERIC*)pPacket->m_Data.GetArray())->dwType == DPSYS_DESTROYPLAYERORGROUP)
			{
				DebugOut("DPSYS_DESTROYPLAYERORGROUP\n");

				pDestroy = (DPMSG_DESTROYPLAYERORGROUP*)pPacket->m_Data.GetArray();
				if(pDestroy->dpId != m_PlayerID)
				{
					pConn = FindConnection(pDestroy->dpId, &index);
					if(pConn)
					{
						m_pNetMgr->DisconnectNotify(pConn);
						delete pConn;
						m_Connections.Remove(index);
					}
				}
			}
		}
		else
		{
			pConn = FindConnection(fromID, DNULL);
			if(pConn)
			{
				pPacket->m_pSender = pConn;
				pPacket->m_DataLen = (D_WORD)dataSize;
				return TRUE;
			}
		}
	}

	return FALSE;
}


// Client 0x41f6a0, server 0x10009fb5. A client gets packets from the
// server player only.
BOOL CDPlayDriver2::ClientGetPacket(CPacket *pPacket)
{
	DPMSG_DESTROYPLAYERORGROUP *pDestroy;
	DPMSG_GENERIC *pMsg;
	CDPlayConn *pConn;
	DWORD dataSize;
	DPID fromID, toID;
	DDWORD index;
#ifdef LITHTECH_MODERN
	HRESULT hResult;
#endif

	// RETAIL BUG: the size is set one time only. Receive changes it to the
	// size of each message, thus a larger message after a small one gives
	// DPERR_BUFFERTOOSMALL. Then the size is the size that DirectPlay
	// asks for, which can be more than the 1024 bytes of the packet.
	dataSize = 1024;
	while(1)
	{
#ifdef LITHTECH_MODERN
		dataSize = PACKET_DEFAULTSIZE;	// M-B43: for each message
#endif
		toID = m_PlayerID;
		fromID = m_ServerID;
#ifdef LITHTECH_MODERN
		// M-B43: a message that is too large for the packet goes away.
		hResult = m_pDP->Receive(&fromID, &toID, DPRECEIVE_TOPLAYER | DPRECEIVE_FROMPLAYER,
			pPacket->m_Data.GetArray(), &dataSize);
		if(hResult == DPERR_BUFFERTOOSMALL &&
			dp_DropMessage(m_pDP, m_ServerID, m_PlayerID, DPRECEIVE_TOPLAYER | DPRECEIVE_FROMPLAYER, dataSize))
		{
			continue;
		}

		if(hResult != DP_OK)
			break;
#else
		if(m_pDP->Receive(&fromID, &toID, DPRECEIVE_TOPLAYER | DPRECEIVE_FROMPLAYER,
			pPacket->m_Data.GetArray(), &dataSize) != DP_OK)
		{
			break;
		}
#endif

		if(fromID == DPID_SYSMSG)
		{
			pMsg = (DPMSG_GENERIC*)pPacket->m_Data.GetArray();

			// RETAIL BUG: the message is printed for each system
			// message, before the test of its type.
#ifndef LITHTECH_MODERN
			DebugOut("DPSYS_DESTROYPLAYERORGROUP\n");
#endif

			if(pMsg->dwType == DPSYS_DESTROYPLAYERORGROUP)
			{
#ifdef LITHTECH_MODERN
				DebugOut("DPSYS_DESTROYPLAYERORGROUP\n");	// M-B43
#endif
				pDestroy = (DPMSG_DESTROYPLAYERORGROUP*)pPacket->m_Data.GetArray();
				if(pDestroy->dpId != m_PlayerID)
				{
					pConn = FindConnection(pDestroy->dpId, &index);
					if(pConn)
					{
						m_pNetMgr->DisconnectNotify(pConn);
						delete pConn;
						m_Connections.Remove(index);
					}
				}
			}
		}
		else
		{
			pConn = FindConnection(fromID, DNULL);
			if(pConn)
			{
				pPacket->m_DataLen = (D_WORD)dataSize;
				pPacket->m_pSender = pConn;
				return TRUE;
			}
		}
	}

	return FALSE;
}


// Client 0x41f8b0, server 0x1000a091. Makes the connection to the
// server player.
BOOL CDPlayDriver2::ConnectToServer()
{
	CDPlayConn *pConn;

	if(!m_pDP || !m_pNetMgr)
		return FALSE;

	m_ServerID = DPID_SERVERPLAYER;

	pConn = new CDPlayConn;
	pConn->m_PlayerID = m_ServerID;
	pConn->m_pDriver = this;

	if(m_pNetMgr->NewConnectionNotify(pConn))
	{
		m_Connections.Append(pConn);
		return TRUE;
	}

	delete pConn;
	return FALSE;
}


// Client 0x41fa40, server 0x1000a124.
BOOL CDPlayDriver2::IsLobbyLaunched()
{
	void *pData;

	pData = DNULL;
	return GetLobbyLaunchInfo(&pData);
}


// Client 0x41fa60, server 0x1000a137.
// NEAR (both): the server copy has one Release block for both failures
// and the success return at the end; the Client copy has two Release
// blocks. Ours merges them and puts the success return first. Tried: an
// early return for a bad hResult, a failure-first test of the second
// call, a local for the new buffer. Also tried (srv-near-2): one Release
// after the hResult block with a local for the new buffer (server: the
// layout is right, but ebx and edi change places); an if/else chain in
// which each arm returns; nested tests of the buffer and the second
// call. The Client copy always merges the two Release blocks.
// Retail Client keeps them apart because their registers differ (edx
// and ecx for the vtable); in ours both use edx. Also tried
// (srv-near-4): the early return for a bad hResult before the new
// buffer, the failure test first with the success return at the end
// (at function level and inside the hResult block): no change.
// Also tried (srv-near-5): early returns for each failure, with a local
// for the new buffer and a separate Release for a bad hResult, at
// function level or inside `if(ppLobbyLaunchData)` (server: the same 3
// blocks, now with retail's registers; the success block still comes
// before the Release block, retail puts it after the shared exit);
// the success test first with one Release after it (same); a BOOL
// result variable (worse in both).
BOOL CDPlayDriver2::GetLobbyLaunchInfo(void **ppLobbyLaunchData)
{
	HRESULT hResult;
	DWORD size;

	if(ppLobbyLaunchData)
	{
		m_pLobby1 = DNULL;
		if(DirectPlayLobbyCreate(DNULL, &m_pLobby1, DNULL, DNULL, 0) == DP_OK && m_pLobby1)
		{
			m_pLobby = DNULL;
			if(m_pLobby1->QueryInterface(IID_IDirectPlayLobby3A, (void**)&m_pLobby) == DP_OK && m_pLobby)
			{
				if(m_pLobbyConnection)
				{
					delete [] (char*)m_pLobbyConnection;
					m_pLobbyConnection = DNULL;
				}

				size = 0;
				hResult = m_pLobby->GetConnectionSettings(0, DNULL, &size);
				if(hResult == DP_OK || hResult == DPERR_BUFFERTOOSMALL)
				{
					m_pLobbyConnection = (DPLCONNECTION*)new char[size];
					if(m_pLobbyConnection && m_pLobby->GetConnectionSettings(0, m_pLobbyConnection, &size) == DP_OK)
					{
						*ppLobbyLaunchData = m_pLobbyConnection;
						return TRUE;
					}

					m_pLobby->Release();
					m_pLobby = DNULL;
				}
				else
				{
					m_pLobby->Release();
					m_pLobby = DNULL;
					return FALSE;
				}
			}
		}
	}

	return FALSE;
}


// Client 0x41fb80, server 0x1000a20b.
DRESULT CDPlayDriver2::HostLobbyLaunchSession(void *pInfo)
{
	void *pData;

	if(!m_pLobby)
	{
		GetLobbyLaunchInfo(&pData);
		if(!m_pLobby)
			RETURN_ERROR(1, DPlayDriver2::HostLobbyLaunchSession, DE_ERROR);
	}

	if(!(m_pLobbyConnection->dwFlags & DPLCONNECTION_CREATESESSION))
		RETURN_ERROR(1, DPlayDriver2::HostLobbyLaunchSession, DE_INVALIDPARAMS);

	m_pLobbyDP = DNULL;
	if(m_pLobby->Connect(0, &m_pLobbyDP, DNULL) != DP_OK)
		RETURN_ERROR(1, DPlayDriver2::HostLobbyLaunchSession, DE_CANTINITDIRECTPLAY);

	if(!m_pLobbyDP)
		RETURN_ERROR(1, DPlayDriver2::HostLobbyLaunchSession, DE_CANTINITDIRECTPLAY);

	// RETAIL BUG: these two failures return LT_OK.
	m_pDP = DNULL;
#ifdef LITHTECH_MODERN
	// M-B43.
	if(m_pLobbyDP->QueryInterface(IID_IDirectPlay3A, (void**)&m_pDP) != DP_OK || !m_pDP)
		RETURN_ERROR(1, DPlayDriver2::HostLobbyLaunchSession, DE_CANTINITDIRECTPLAY);
#else
	if(m_pLobbyDP->QueryInterface(IID_IDirectPlay3A, (void**)&m_pDP) != DP_OK)
		return LT_OK;

	if(!m_pDP)
		return LT_OK;
#endif

	return HostSession((NetHost*)pInfo);
}


// Client 0x41fd10, server 0x1000a328. CBaseDriver slot 19: joins the
// session of a lobby launch (name ours: JoinLobbyLaunchSession).
BOOL CDPlayDriver2::_v4c()
{
	DPNAME name;

	if(m_pNetMgr && m_pLobby && m_pLobbyConnection &&
		(m_pLobbyConnection->dwFlags & DPLCONNECTION_JOINSESSION))
	{
		m_pLobbyDP = DNULL;
		if(m_pLobby->Connect(0, &m_pLobbyDP, DNULL) == DP_OK && m_pLobbyDP)
		{
			m_pDP = DNULL;
			if(m_pLobbyDP->QueryInterface(IID_IDirectPlay3A, (void**)&m_pDP) == DP_OK && m_pDP)
			{
				DeleteAndClearArray(m_Sessions);
				m_bSessionSet = m_Session.SetDesc(m_pLobbyConnection->lpSessionDesc);
				m_bHost = FALSE;

				if(ConnectToServer())
				{
					memset(&name, 0, sizeof(name));
					name.dwSize = sizeof(name);
					name.lpszShortNameA = m_pNetMgr->m_Name;
					return m_pDP->CreatePlayer(&m_PlayerID, &name, DNULL, DNULL, 0, 0) == DP_OK;
				}
			}
		}
	}

	return FALSE;
}


// Client 0x41fe50, server 0x1000a418.
DRESULT CDPlayDriver2::ConnectTCP(char *pAddress)
{
	LPDIRECTPLAYLOBBYA pLobby;
	char address[2048];
	DWORD size;
	HRESULT hResult;

	if(!pAddress)
		return DE_INVALIDPARAMS;

	if(EnumServices() <= 0)
		RETURN_ERROR(1, ConnectTCP, DE_NOTFOUND);

	pLobby = DNULL;
	if(DirectPlayLobbyCreate(DNULL, &pLobby, DNULL, DNULL, 0) == DP_OK && pLobby)
	{
		size = sizeof(address);
		hResult = pLobby->CreateAddress(m_ServiceGuid, DPAID_INet, pAddress, strlen(pAddress), address, &size);
		pLobby->Release();

		// RETAIL BUG: ConnectWithAddress gives the JoinSession code (LT_OK
		// when it joins), but this test takes it as a BOOL.
		if(hResult != DP_OK)
			RETURN_ERROR(1, ConnectTCP, LT_CANTBINDTOPORT);

		if(!ConnectWithAddress(address, size))
			RETURN_ERROR(1, ConnectTCP, LT_CANTBINDTOPORT);

		return LT_OK;
	}

	RETURN_ERROR(1, ConnectTCP, DE_ERROR);
}


// Client 0x41ffe0, server 0x1000a55c. Joins the first session at the
// address.
BOOL CDPlayDriver2::ConnectWithAddress(void *pAddress, DDWORD addressSize)
{
	GUID guid;

	if(pAddress)
	{
		memcpy(&guid, &s_NullGuid, sizeof(GUID));
		if(DirectPlayCreate(&guid, &m_pDP1, DNULL) == DP_OK && m_pDP1)
		{
			if(m_pDP1->QueryInterface(IID_IDirectPlay3A, (void**)&m_pDP) == DP_OK && m_pDP)
			{
				if(m_pDP->InitializeConnection(pAddress, 0) == DP_OK)
				{
					if(EnumSessions() > 0 && m_Sessions[0])
#ifdef LITHTECH_MODERN
						return JoinSession(m_Sessions[0]) == LT_OK;	// M-B43
#else
						return JoinSession(m_Sessions[0]);
#endif
				}
			}
		}
	}

	return FALSE;
}
