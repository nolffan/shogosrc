//------------------------------------------------------------------
//
//	FILE	  : tcpdriver.cpp
//
//	PURPOSE	  : TCPDriver, the TCP/IP net driver ("internet"). It
//              sends UDP datagrams through WinSock 1.1 (wsock32.dll).
//              It finds the sessions (queries), hosts a session and
//              joins a session.
//
//	CREATED	  : Client.exe 0x460eb0..0x463830; server.dll
//              0x10029650..0x1002b526.
//
//	NOTE	  : The names are from the retail strings
//              ("TCPDriver::StartQuery", "TCPDriver::HostSession",
//              "TCPDriver::JoinSession", "Got TCPSUB_DISCONNECT ...",
//              "tcp_BuildSockaddrFromString") and from NOLF's
//              reconstruction (server/tcpdriver.cpp). Other names are
//              ours.
//
//              winsock2.h comes first: its functions are dllimport
//              (`call [__imp_x]`, as retail). winsock.h, which
//              windows.h includes, declares them without dllimport.
//              The functions are in wsock32.dll by ordinal: the
//              projects link wsock32.lib.
//
//------------------------------------------------------------------

// Includes....
#include <winsock2.h>
#include "bdefs.h"
#include "netmgr.h"


// Defined in other files (to headers at integration)

	// engine_vars.cpp.
	extern char		*g_CV_BindIP;						// Client 0x48b1d0, server 0x1004ddd8 "BindIP"
	extern char		*g_CV_IP;							// Client 0x48b1d4, server 0x1004dddc "IP"
	extern long		g_CV_IPDebug;						// Client 0x48b1e4, server 0x1004ddec "IPDebug"
	extern float	g_CV_IPQueryTimeout;				// Client 0x482748, server 0x10046c28

	// debugging.cpp.

	// timemgr.cpp (name ours).
	float			time_GetTime();						// Client 0x464310, server 0x1002b537



// ------------------------------------------------------------------ //
// Defines.
// ------------------------------------------------------------------ //

// The port of a session when the caller gives no port.
#define TCP_DEFAULTPORT			27888

// The first byte of a datagram is 0 for a driver message (a
// "connectionless" packet). The second byte is the TCPSUB_ type.
// Names ours (except TCPSUB_DISCONNECT, from the retail string).
#define TCPSUB_DISCONNECT		0	// A connection closes (SendDisconnect).
#define TCPSUB_QUERY			1	// GUID, query id: is there a session? (UpdateQuery)
#define TCPSUB_QUERYRESPONSE	2	// Session name, query id (HandleConnPacket).
#define TCPSUB_CONNREQUEST		3	// 0, GUID: connect me (JoinSession).
#define TCPSUB_CONNACCEPTED		5	// The host accepts the connection.
#define TCPSUB_CONNREJECTED		6	// The session is full, or the server refuses.
#define TCPSUB_WRONGGUID		7	// The host runs a different game.

// The number of send times in a query response.
#define TCP_NUMQUERYTIMES		32

// A query response with this counter is a broadcast ("*" address).
#define TCP_BROADCASTCOUNTER	0xFF


class TCPDriver;


// ------------------------------------------------------------------ //
// TCPQueryResponse: one address of a query (0xa4 bytes).
//
// The constructor is out of line where the array allocator uses it
// (Client 0x4617e0, server 0x10029c6d). The destructor: Client
// 0x462030 (the vector destructors call it).
// ------------------------------------------------------------------ //

class TCPQueryResponse
{
public:

					TCPQueryResponse()
					{
						m_pData = DNULL;
						m_Unknown9c = 0;
						m_Counter = 0;
						memset(m_SendTimes, 0, sizeof(m_SendTimes));
						m_Ping = 0;
						m_Time = 0;
					}

					~TCPQueryResponse()
					{
						if(m_pData)
							delete m_pData;
					}

					// A flat copy: the two responses then share m_pData.
					void operator=(const TCPQueryResponse &other)
					{
						memcpy(this, &other, sizeof(TCPQueryResponse));
					}

public:

	float			m_SendTimes[TCP_NUMQUERYTIMES];	// +0x00 the send time of each query id
	DDWORD			m_Counter;			// +0x80 the next query id; TCP_BROADCASTCOUNTER for a broadcast
	float			m_Time;				// +0x84 the time of the last response
	sockaddr_in		m_Addr;				// +0x88
	char			*m_pData;			// +0x98 the session name (NULL: no response)
	float			m_Unknown9c;		// +0x9c not used
	float			m_Ping;				// +0xa0 in seconds
};

typedef char __check_TCPQueryResponse[(sizeof(TCPQueryResponse) == 0xa4) ? 1 : -1];


// ------------------------------------------------------------------ //
// TCPConnection: a connection (0xc4 bytes, Client 0x4625d6).
// ------------------------------------------------------------------ //

class TCPConnection : public CBaseConn
{
public:

					TCPConnection()
					{
						m_Socket = 0;
					}

					// server 0x1002a46a (the scalar deleting destructor).
					~TCPConnection()
					{
						if(m_Socket)
							closesocket(m_Socket);
					}

public:

	sockaddr_in		m_Addr;				// +0xa0
	CMLLNode		m_Link;				// +0xb0 in TCPDriver::m_Connections
	SOCKET			m_Socket;			// +0xbc always 0
	DDWORD			m_bConnected;		// +0xc0 SendPacket sends only when it is TRUE
};

typedef char __check_TCPConnection[(sizeof(TCPConnection) == 0xc4) ? 1 : -1];


// ------------------------------------------------------------------ //
// The sessions that GetQueryResults gives (0x10b0 bytes).
// Vtable Client 0x47bf64, server 0x10042a1c (the destructor is
// NetSession's).
// ------------------------------------------------------------------ //

class TCPNetSession : public NetSession
{
public:

					TCPNetSession(TCPDriver *pDriver)
					{
						m_pDriver = pDriver;
					}

public:

	TCPDriver		*m_pDriver;			// +0x109c
};

class TCPSession : public TCPNetSession
{
public:

					TCPSession(TCPDriver *pDriver) : TCPNetSession(pDriver)
					{
					}

public:

	sockaddr_in		m_Addr;				// +0x10a0 JoinSession connects to it
};

typedef char __check_TCPSession[(sizeof(TCPSession) == 0x10b0) ? 1 : -1];


// ------------------------------------------------------------------ //
// TCPDriver (0xa8 bytes, Client 0x4634d0).
// Vtable Client 0x47befc, server 0x100429b4.
// ------------------------------------------------------------------ //

class TCPDriver : public CBaseDriver
{
public:

					TCPDriver();
	virtual			~TCPDriver();

	virtual BOOL	Init();
	virtual void	Term();
	virtual void	Update() {}
	virtual DRESULT	GetServiceList(NetService* &pListHead);
	virtual DRESULT	SelectService(HNETSERVICE hNetService) {return LT_OK;}
	virtual DRESULT	GetSessionList(NetSession* &pListHead, char *pInfo);
	virtual DRESULT	StartQuery(char *pInfo);
	virtual DRESULT	UpdateQuery();
	virtual DRESULT	GetQueryResults(NetSession* &pListHead);
	virtual DRESULT	EndQuery();
	virtual DRESULT	HostSession(NetHost *pHostInfo);
	virtual DRESULT	JoinSession(NetSession *pSession);
	virtual DRESULT	UpdateSessionName(char *pName);
	virtual DRESULT	GetSessionName(char *pName, DDWORD bufferSize);
	virtual DRESULT	GetTcpIpAddress(char *pAddress, DDWORD bufferSize, D_WORD &hostPort);
	virtual DRESULT	ConnectTCP(char *pAddress);
	virtual DRESULT	SendTo(void *pData, DDWORD len, char *pAddr, DDWORD port);
	virtual void	Disconnect(CBaseConn *pConn, DDWORD reason);
	virtual BOOL	SendPacket(void *pData, DDWORD dataLen, DDWORD extraSpace, CBaseConn *pConn);
	virtual BOOL	GetPacket(CPacket *pPacket);

	void			CloseSockets(BOOL bTerm);
	BOOL			SendTo(SOCKET sock, void *pData, DDWORD len, sockaddr_in *pAddr);
	void			SendDisconnect(TCPConnection *pConn);
	TCPConnection*	FindConnection(sockaddr_in *pAddr);
	DRESULT			JoinSession(sockaddr_in *pHostAddr);
	void			HandleConnPacket(CPacket *pPacket, sockaddr_in *pFrom);

public:

	CMoArray<TCPQueryResponse>	m_Query;	// +0x50 the addresses of the query
	SOCKET			m_QuerySocket;		// +0x5c
	float			m_QueryTime;		// +0x60 the time of the last query send
	sockaddr_in		m_QueryAddr;		// +0x64
	BOOL			m_bHosting;			// +0x74
	sockaddr_in		m_HostAddr;			// +0x78
	SOCKET			m_Socket;			// +0x88 the socket of the session
	DDWORD			m_MaxPlayers;		// +0x8c
	char			*m_pSessionName;	// +0x90
	CMultiLinkList<TCPConnection*>	m_Connections;	// +0x94
	BOOL			m_bWinsockUp;		// +0x9c WSAStartup was successful
	CBaseService	m_Service;			// +0xa0 the HNETSERVICE (m_pDriver set by GetServiceList)
};

typedef char __check_TCPDriver[(sizeof(TCPDriver) == 0xa8) ? 1 : -1];


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

int tcp_MakeAddr(sockaddr_in *pAddr, unsigned short port);
SOCKET tcp_OpenSocket(TCPDriver *pDriver, sockaddr_in *pBindAddr, sockaddr_in *pBoundAddr);
char* tcp_GetLastErrorString();


// Client 0x460eb0, server 0x10029650. Makes an address from
// "address[:port]". The address is a dotted number or a host name.
// The byte loop is the 3.x form (udp_BuildSockaddrFromString): a
// curPart local, shifted by (3 - i) * 8, then put into the address.
BOOL tcp_BuildSockaddrFromString(char *pString, sockaddr_in *pAddr)
{
	char hostName[256];
	char *pPort;
	int port;
	unsigned long addr, curPart, i;
	DBYTE *pAddrList;
	hostent *pEnt;

	pPort = strchr(pString, ':');
	if(pPort)
	{
#ifdef LITHTECH_MODERN
		// M-B37: a name that is too long for the buffer.
		if(pPort - pString >= (int)sizeof(hostName))
			return FALSE;

#endif
		memcpy(hostName, pString, pPort - pString);
		hostName[pPort - pString] = 0;
		port = atoi(pPort + 1);
	}
	else
	{
		port = TCP_DEFAULTPORT;
		strncpy(hostName, pString, sizeof(hostName) - 1);
		hostName[sizeof(hostName) - 1] = 0;
	}

	if(hostName[0] >= '0' && hostName[0] <= '9')
	{
		addr = ntohl(inet_addr(hostName));
	}
	else
	{
		pEnt = gethostbyname(hostName);
		if(!pEnt)
		{
			DebugOut("gethostbyname() returned NULL in tcp_BuildSockaddrFromString\n");
			return FALSE;
		}

		pAddrList = (DBYTE*)pEnt->h_addr_list[0];
		addr = 0;
		for(i=0; i < 4; i++)
		{
			curPart = pAddrList[i];
			curPart <<= (3-i) * 8;
			addr |= curPart;
		}
	}

	memset(pAddr, 0, sizeof(sockaddr_in));
	pAddr->sin_family = AF_INET;
	pAddr->sin_addr.s_addr = htonl(addr);
	pAddr->sin_port = htons((unsigned short)port);
	return TRUE;
}


// Client 0x460fd0, server 0x10029757. Reads one datagram if there is
// one. Returns the length, or -1.
int tcp_RecvFrom(TCPDriver *pDriver, SOCKET sock, void *pData, int maxLen, sockaddr_in *pFrom)
{
	fd_set readSet;
	timeval timeout;
	int ret, fromLen;

#ifdef LITHTECH_MODERN
	int err, nTries;

	nTries = 0;
readAgain:
#endif
	readSet.fd_count = 1;
	readSet.fd_array[0] = sock;
	timeout.tv_usec = 0;
	timeout.tv_sec = 0;

	ret = select(0, &readSet, NULL, NULL, &timeout);
	if(ret == 0 || ret == SOCKET_ERROR)
		return -1;

	fromLen = sizeof(sockaddr_in);
	ret = recvfrom(sock, (char*)pData, maxLen, 0, (sockaddr*)pFrom, &fromLen);
#ifdef LITHTECH_MODERN
	// M-B37: these are about one datagram (empty, too large, or refused by
	// one of the other sides). The ones after it must not wait for the
	// next update. The limit: a flood must not hold the game here.
	if(ret == 0 && ++nTries < 100)
		goto readAgain;

	if(ret == SOCKET_ERROR)
	{
		err = WSAGetLastError();
		if((err == WSAEMSGSIZE || err == WSAECONNRESET) && ++nTries < 100)
			goto readAgain;
	}
#endif
	if(ret == 0 || ret == SOCKET_ERROR)
	{
		if(g_CV_IPDebug > 1)
			dsi_ConsolePrint("recvfrom returned error %d", ret);

		return -1;
	}

	return ret;
}


// Client 0x461080, server 0x100297dc.
TCPDriver::TCPDriver()
{
	m_bHosting = FALSE;
	m_bWinsockUp = FALSE;
	m_Socket = 0;
	m_pSessionName = DNULL;
	m_MaxPlayers = 0;
	m_QuerySocket = 0;

	strncpy(m_Name, "internet", sizeof(m_Name) - 1);
	m_Name[sizeof(m_Name) - 1] = 0;
	m_DriverFlags = NETDRIVER_TCPIP;
}


// Client 0x461150, server 0x10029876.
TCPDriver::~TCPDriver()
{
	Term();
}


// Client 0x4611a0, server 0x100298ac.
BOOL TCPDriver::Init()
{
	WSADATA wsaData;
	int err;

	err = WSAStartup(MAKEWORD(1, 1), &wsaData);
	if(err == 0)
	{
		m_bWinsockUp = TRUE;

		if(g_CV_IPDebug)
		{
			dsi_ConsolePrint("TCP/IP initialized");
			dsi_ConsolePrint("Description: %s", wsaData.szDescription);
			dsi_ConsolePrint("Status: %s", wsaData.szSystemStatus);
		}

		return TRUE;
	}
	else
	{
		DebugOut("WSAStartup() returned %d\n", err);
		return FALSE;
	}
}


// Client 0x461230, server 0x10029926. Frees the connections and
// closes the sockets. bTerm also stops WinSock.
void TCPDriver::CloseSockets(BOOL bTerm)
{
	MDeleteAndRemoveElements(m_Connections);

	if(m_Socket)
	{
		closesocket(m_Socket);
		m_Socket = 0;
	}

	EndQuery();

	if(m_pSessionName)
	{
		delete m_pSessionName;
		m_pSessionName = DNULL;
	}

	if(bTerm && m_bWinsockUp)
	{
		WSACleanup();
		m_bWinsockUp = FALSE;
	}
}


// Client 0x4612f0, server 0x10029991.
void TCPDriver::Term()
{
	MPOS pos;

	for(pos=m_Connections; pos; )
	{
		SendDisconnect(m_Connections.GetNext(pos));
	}

	CloseSockets(TRUE);
}


// Client 0x461330, server 0x100299c9. TRUE if all the data went.
BOOL TCPDriver::SendTo(SOCKET sock, void *pData, DDWORD len, sockaddr_in *pAddr)
{
	return sendto(sock, (char*)pData, len, 0, (sockaddr*)pAddr, sizeof(sockaddr_in)) == (int)len;
}


// Client 0x461360, server 0x100299ee. Tells the other side that the
// connection closes. The datagram goes 4 times: it can get lost.
void TCPDriver::SendDisconnect(TCPConnection *pConn)
{
	char data[3];
	int i;

	// RETAIL BUG: the datagram has 3 bytes, but only 2 are set. The
	// third byte is not initialized.
	data[0] = 0;
	data[1] = TCPSUB_DISCONNECT;
#ifdef LITHTECH_MODERN
	data[2] = 0;	// M-B37
#endif

	for(i=0; i < 4; i++)
	{
		SendTo(m_Socket, data, 3, &pConn->m_Addr);
	}
}


// Client 0x4613a0, server 0x10029a29. The connection with this address
// and port, or NULL.
TCPConnection* TCPDriver::FindConnection(sockaddr_in *pAddr)
{
	MPOS pos;
	TCPConnection *pConn;

	for(pos=m_Connections; pos; )
	{
		pConn = m_Connections.GetNext(pos);

		if(pConn->m_Addr.sin_port == pAddr->sin_port &&
			pConn->m_Addr.sin_addr.s_addr == pAddr->sin_addr.s_addr)
		{
			return pConn;
		}
	}

	return DNULL;
}


// Client 0x4613f0, server 0x10029a70.
DRESULT TCPDriver::GetServiceList(NetService* &pListHead)
{
	NetService *pService;

	pService = new NetService;
	if(!pService)
		return LT_ERROR;

	m_Service.m_pDriver = this;
	pService->m_handle = (HNETSERVICE)&m_Service;
	pService->m_dwFlags = NETSERVICE_TCPIP;
	memset(&pService->m_guidService, 0, sizeof(pService->m_guidService));
	strncpy(pService->m_sName, "Internet TCP/IP", MAX_NETSERVICENAME_LEN - 1);
	pService->m_sName[MAX_NETSERVICENAME_LEN - 1] = 0;

	pService->m_pNext = pListHead;
	pListHead = pService;
	return LT_OK;
}


// Client 0x461470, server 0x10029adb. Opens the query socket and makes
// a response for each address of pInfo. "*" or "*:port" is a broadcast.
DRESULT TCPDriver::StartQuery(char *pInfo)
{
	TCPQueryResponse response;
	ConParse parse;
	char *pPort;
	int port;
	DDWORD val;

	EndQuery();

	if(!tcp_MakeAddr(&m_QueryAddr, 0) ||
		!(m_QuerySocket = tcp_OpenSocket(this, &m_QueryAddr, &m_QueryAddr)))
	{
		RETURN_ERROR_PARAM(2, TCPDriver::StartQuery, LT_ERROR, "Can't bind to port");
	}

	parse.Init(pInfo);
	while(parse.Parse())
	{
		if(parse.m_nArgs > 0)
		{
			memset(&response, 0, sizeof(response));

			if(parse.m_Args[0][0] == '*')
			{
				pPort = strchr(parse.m_Args[0], ':');
				if(pPort)
					port = atoi(pPort + 1);
				else
					port = TCP_DEFAULTPORT;

				response.m_Addr.sin_family = AF_INET;
				response.m_Addr.sin_port = htons((unsigned short)port);
				response.m_Addr.sin_addr.s_addr = INADDR_BROADCAST;
				response.m_Counter = TCP_BROADCASTCOUNTER;
				response.m_Time = time_GetTime();
				m_Query.Append(response);
			}
			else if(tcp_BuildSockaddrFromString(parse.m_Args[0], &response.m_Addr))
			{
				response.m_Time = time_GetTime();
				m_Query.Append(response);
			}
		}
	}

	val = 1;
	setsockopt(m_QuerySocket, SOL_SOCKET, SO_BROADCAST, (char*)&val, sizeof(val));

	// The first UpdateQuery sends at once.
	m_QueryTime = time_GetTime() - 2.0f;
	UpdateQuery();
	return LT_OK;
}


// Client 0x461820, server 0x10029ca9. The address to bind to: the
// BindIP console variable, or any address.
int tcp_MakeAddr(sockaddr_in *pAddr, unsigned short port)
{
	memset(pAddr, 0, sizeof(sockaddr_in));
	pAddr->sin_family = AF_INET;
	pAddr->sin_port = htons(port);

	if(g_CV_BindIP)
		pAddr->sin_addr.s_addr = inet_addr(g_CV_BindIP);
	else
		pAddr->sin_addr.s_addr = INADDR_ANY;

	return TRUE;
}


// Client 0x461870, server 0x10029cec. Makes a nonblocking datagram
// socket and binds it. pBoundAddr gets the address of the socket.
// Returns 0 if there is an error.
SOCKET tcp_OpenSocket(TCPDriver *pDriver, sockaddr_in *pBindAddr, sockaddr_in *pBoundAddr)
{
	SOCKET sock;
	unsigned long val;
	int ret, nameLen;

	sock = socket(AF_INET, SOCK_DGRAM, 0);
	if(sock == INVALID_SOCKET)
	{
		DebugOut("socket() returned SOCKET_ERROR.  Last error: %s\n", tcp_GetLastErrorString());
		return 0;
	}

	val = 1;
	ret = ioctlsocket(sock, FIONBIO, &val);
	if(ret != 0)
	{
		dsi_ConsolePrint("ioctlsocket FIONBIO (nonblocking) returned %d", ret);
		closesocket(sock);
		return 0;
	}

	ret = bind(sock, (sockaddr*)pBindAddr, sizeof(sockaddr_in));
	if(ret == 0)
	{
		if(pBoundAddr)
		{
			nameLen = sizeof(sockaddr_in);
			getsockname(sock, (sockaddr*)pBoundAddr, &nameLen);
		}

		return sock;
	}
	else
	{
		DebugOut("bind() returned %d.  Last error: %s.\n", ret, tcp_GetLastErrorString());
		closesocket(sock);
		return 0;
	}
}


// The names of the WinSock errors (Client 0x485820, server 0x10049340).
struct TCPErrorString
{
	int		m_Code;
	char	*m_pString;
};

#define WSA_ERR(x)	{x, #x}

TCPErrorString g_TCPErrorStrings[] =
{
	WSA_ERR(WSAEINTR),
	WSA_ERR(WSAEBADF),
	WSA_ERR(WSAEACCES),
	WSA_ERR(WSAEFAULT),
	WSA_ERR(WSAEINVAL),
	WSA_ERR(WSAEMFILE),
	WSA_ERR(WSAEWOULDBLOCK),
	WSA_ERR(WSAEINPROGRESS),
	WSA_ERR(WSAEALREADY),
	WSA_ERR(WSAENOTSOCK),
	WSA_ERR(WSAEDESTADDRREQ),
	WSA_ERR(WSAEMSGSIZE),
	WSA_ERR(WSAEPROTOTYPE),
	WSA_ERR(WSAENOPROTOOPT),
	WSA_ERR(WSAEPROTONOSUPPORT),
	WSA_ERR(WSAESOCKTNOSUPPORT),
	WSA_ERR(WSAEOPNOTSUPP),
	WSA_ERR(WSAEPFNOSUPPORT),
	WSA_ERR(WSAEAFNOSUPPORT),
	WSA_ERR(WSAEADDRINUSE),
	WSA_ERR(WSAEADDRNOTAVAIL),
	WSA_ERR(WSAENETDOWN),
	WSA_ERR(WSAENETUNREACH),
	WSA_ERR(WSAENETRESET),
	WSA_ERR(WSAECONNABORTED),
	WSA_ERR(WSAECONNRESET),
	WSA_ERR(WSAENOBUFS),
	WSA_ERR(WSAEISCONN),
	WSA_ERR(WSAENOTCONN),
	WSA_ERR(WSAESHUTDOWN),
	WSA_ERR(WSAETOOMANYREFS),
	WSA_ERR(WSAETIMEDOUT),
	WSA_ERR(WSAECONNREFUSED),
	WSA_ERR(WSAELOOP),
	WSA_ERR(WSAENAMETOOLONG),
	WSA_ERR(WSAEHOSTDOWN),
	WSA_ERR(WSAEHOSTUNREACH),
	WSA_ERR(WSAENOTEMPTY),
	WSA_ERR(WSAEPROCLIM),
	WSA_ERR(WSAEUSERS),
	WSA_ERR(WSAEDQUOT),
	WSA_ERR(WSAESTALE),
	WSA_ERR(WSAEREMOTE),
	WSA_ERR(WSAEDISCON),
	WSA_ERR(WSASYSNOTREADY),
	WSA_ERR(WSAVERNOTSUPPORTED),
	WSA_ERR(WSANOTINITIALISED)
};

#define NUM_TCPERRORSTRINGS	(sizeof(g_TCPErrorStrings) / sizeof(g_TCPErrorStrings[0]))


// Client 0x461940, server 0x10029d95. The name of WSAGetLastError.
char* tcp_GetLastErrorString()
{
	int err;
	DDWORD i;

	err = WSAGetLastError();
	for(i=0; i < NUM_TCPERRORSTRINGS; i++)
	{
		if(g_TCPErrorStrings[i].m_Code == err)
			return g_TCPErrorStrings[i].m_pString;
	}

	return "<unknown>";
}


DDWORD tcp_FindResponse(sockaddr_in *pAddr, CMoArray<TCPQueryResponse> *pArray);


// Client 0x461970, server 0x10029dc0. Sends the queries again each
// second, and reads the responses. A response that is older than the
// IPQueryTimeout console variable loses its session name.
// NEAR (server, same size, 3 blocks): the operand order of
// `m_pArray + offset` at three places (retail loads m_pArray first).
// Tried: GetArray() + i, &GetArray()[i], &Get(i), int i, a second loop
// variable, the local order, the pointer in the loop scope. NOLF's copy
// has the same near.
DRESULT TCPDriver::UpdateQuery()
{
	CPacketRef sendPacket, recvPacket;
	TCPQueryResponse response;
	TCPQueryResponse *pResponse;
	sockaddr_in from;
	DDWORD i, index, type;
	int len;
	DBYTE id;
	char *pName;

	if(!m_QuerySocket)
		RETURN_ERROR(1, UpdateQuery, LT_NOTINITIALIZED);

	// Send the queries.
	if(time_GetTime() - m_QueryTime >= 1.0f)
	{
		sendPacket = packet_Get();
		sendPacket->m_Data[0] = 0;

		for(i=0; i < m_Query.GetSize(); i++)
		{
			pResponse = &m_Query[i];

			sendPacket->Reset();
			sendPacket->WriteType((DBYTE)TCPSUB_QUERY);
			sendPacket->WriteRaw(&m_pNetMgr->m_Guid, sizeof(DGUID));

			if(pResponse->m_Counter == TCP_BROADCASTCOUNTER)
			{
				id = TCP_BROADCASTCOUNTER;
			}
			else
			{
				id = (DBYTE)(pResponse->m_Counter & (TCP_NUMQUERYTIMES - 1));
				pResponse->m_Counter++;
				pResponse->m_SendTimes[id] = time_GetTime();
			}

			sendPacket->WriteType(id);
			SendTo(m_QuerySocket, sendPacket->m_Data.GetArray(), sendPacket->m_DataLen, &m_Query[i].m_Addr);
		}

		m_QueryTime = time_GetTime();
	}

	// Read the responses.
	recvPacket = packet_Get();
	while((len = tcp_RecvFrom(this, m_QuerySocket, recvPacket->m_Data.GetArray(), recvPacket->m_Data.GetSize(), &from)) != -1)
	{
		recvPacket->m_DataLen = (D_WORD)len;
#ifdef LITHTECH_MODERN
		recvPacket->m_Flags &= ~PACKETFLAG_READOVERFLOW;	// M-B35
#endif
		recvPacket->m_Pos = 1;

		type = recvPacket->ReadType((DBYTE)0);
		if(recvPacket->m_Flags & PACKETFLAG_READOVERFLOW)
			continue;

		if(type != TCPSUB_QUERYRESPONSE)
			continue;

		pName = recvPacket->ReadStringPtr();
		id = recvPacket->ReadType((DBYTE)0);
		if(recvPacket->m_Flags & PACKETFLAG_READOVERFLOW)
			continue;

		index = tcp_FindResponse(&from, &m_Query);
		if(index == BAD_INDEX)
		{
			// A response from an address that is not in the list (a
			// broadcast response).
			memset(&response, 0, sizeof(response));
			response.m_Addr = from;
			if(m_Query.Append(response))
				index = m_Query.GetSize() - 1;
		}

		if(index == BAD_INDEX)
			continue;

		pResponse = &m_Query[index];
		pResponse->m_Time = time_GetTime();

		if(pResponse->m_pData)
			delete pResponse->m_pData;

		pResponse->m_pData = new char[strlen(pName) + 1];
		if(pResponse->m_pData)
			strcpy(pResponse->m_pData, pName);

		if(id < TCP_NUMQUERYTIMES && id != TCP_BROADCASTCOUNTER)
		{
			if(pResponse->m_SendTimes[id] == 0.0f)
				pResponse->m_Ping = 0.0f;
			else
				pResponse->m_Ping = time_GetTime() - pResponse->m_SendTimes[id];
		}
	}

	// Remove the old responses.
	for(i=0; i < m_Query.GetSize(); i++)
	{
		pResponse = &m_Query[i];

		if(time_GetTime() - pResponse->m_Time > g_CV_IPQueryTimeout)
		{
			if(pResponse->m_pData)
			{
				delete pResponse->m_pData;
				pResponse->m_pData = DNULL;
			}
		}
	}

	return LT_OK;
}


// Client 0x461e10, server 0x1002a147. The index of the response with
// this address, or BAD_INDEX.
DDWORD tcp_FindResponse(sockaddr_in *pAddr, CMoArray<TCPQueryResponse> *pArray)
{
	DDWORD i;

	for(i=0; i < pArray->GetSize(); i++)
	{
		if(memcmp(pAddr, &(*pArray)[i].m_Addr, sizeof(sockaddr_in)) == 0)
			return i;
	}

	return BAD_INDEX;
}


// Client 0x461e50, server 0x1002a18a. Makes a session for each
// response that has a session name.
DRESULT TCPDriver::GetQueryResults(NetSession* &pListHead)
{
	TCPQueryResponse *pResponse;
	TCPSession *pSession;
	DDWORD i;

	pListHead = DNULL;

	for(i=0; i < m_Query.GetSize(); i++)
	{
		pResponse = &m_Query[i];
		if(!pResponse->m_pData)
			continue;

		pSession = new TCPSession(this);
		if(!pSession)
			continue;

		pSession->m_Addr = pResponse->m_Addr;
		strncpy(pSession->m_sName, pResponse->m_pData, MAX_NETSESSIONNAME_LEN - 1);
		pSession->m_sName[MAX_NETSESSIONNAME_LEN - 1] = 0;
		pSession->m_Ping = (DDWORD)(pResponse->m_Ping * 1000.0f);

		memset(&pSession->m_guidInst, 0, sizeof(pSession->m_guidInst));
		*((TCPQueryResponse**)&pSession->m_guidInst) = pResponse;
		memset(&pSession->m_guidApp, 0, sizeof(pSession->m_guidApp));

		sprintf(pSession->m_HostIP, "%d.%d.%d.%d",
			pResponse->m_Addr.sin_addr.S_un.S_un_b.s_b1,
			pResponse->m_Addr.sin_addr.S_un.S_un_b.s_b2,
			pResponse->m_Addr.sin_addr.S_un.S_un_b.s_b3,
			pResponse->m_Addr.sin_addr.S_un.S_un_b.s_b4);
		pSession->m_HostPort = ntohs(pSession->m_Addr.sin_port);

		pSession->m_pNext = pListHead;
		pListHead = pSession;
	}

	return LT_OK;
}


// Client 0x461fe0, server 0x1002a2cf.
DRESULT TCPDriver::EndQuery()
{
	if(m_QuerySocket)
	{
		closesocket(m_QuerySocket);
		m_QuerySocket = 0;
	}

	m_Query.Term();
	return LT_OK;
}


// Client 0x462050, server 0x1002a2f2. Queries for 3.5 seconds.
DRESULT TCPDriver::GetSessionList(NetSession* &pListHead, char *pInfo)
{
	DRESULT dResult;
	float startTime;

	pListHead = DNULL;

	dResult = StartQuery(pInfo);
	if(dResult != LT_OK)
		return dResult;

	startTime = time_GetTime();
	while(time_GetTime() - startTime < 3.5f)
	{
		dResult = UpdateQuery();
		if(dResult != LT_OK)
			return dResult;
	}

	GetQueryResults(pListHead);
	EndQuery();
	return LT_OK;
}


// Client 0x4620d0, server 0x1002a348.
DRESULT TCPDriver::GetSessionName(char *pName, DDWORD bufferSize)
{
	pName[0] = 0;

	if(m_pSessionName)
	{
		strncpy(pName, m_pSessionName, bufferSize);
		pName[bufferSize - 1] = 0;
	}

	return LT_OK;
}


// Client 0x462110, server 0x1002a376.
DRESULT TCPDriver::UpdateSessionName(char *pName)
{
	DRESULT dResult;

	if(m_pSessionName && strlen(m_pSessionName) >= strlen(pName))
	{
		strcpy(m_pSessionName, pName);
		dResult = LT_OK;
	}
	else
	{
		delete m_pSessionName;

		m_pSessionName = new char[strlen(pName) + 1];
		if(m_pSessionName)
		{
			strcpy(m_pSessionName, pName);
			dResult = LT_OK;
		}
		else
		{
			dResult = LT_ERROR;
		}
	}

	return dResult;
}


// Client 0x4621a0, server 0x1002a3e1.
void TCPDriver::Disconnect(CBaseConn *pBaseConn, DDWORD reason)
{
	TCPConnection *pConn;

	pConn = (TCPConnection*)pBaseConn;
	if(!pConn)
		return;

	if(g_CV_IPDebug)
	{
		dsi_ConsolePrint("TCPDriver::Disconnect (%d) on %d.%d.%d.%d:%d", reason,
			pConn->m_Addr.sin_addr.S_un.S_un_b.s_b1,
			pConn->m_Addr.sin_addr.S_un.S_un_b.s_b2,
			pConn->m_Addr.sin_addr.S_un.S_un_b.s_b3,
			pConn->m_Addr.sin_addr.S_un.S_un_b.s_b4,
			ntohs(pConn->m_Addr.sin_port));
	}

	m_pNetMgr->DisconnectNotify(pConn);
	SendDisconnect(pConn);
	m_Connections.RemoveAt(&pConn->m_Link);
	delete pConn;
}


// Client 0x462290, server 0x1002a499.
DRESULT TCPDriver::HostSession(NetHost *pHostInfo)
{
	sockaddr_in boundAddr;
	char portStr[64];
	unsigned short port;

	CloseSockets(FALSE);

	port = (unsigned short)pHostInfo->m_Port;
	if(!port)
		port = TCP_DEFAULTPORT;

	if(!tcp_MakeAddr(&m_HostAddr, port))
		return LT_ERROR;

	m_Socket = tcp_OpenSocket(this, &m_HostAddr, &boundAddr);
	if(!m_Socket)
	{
		sprintf(portStr, "%d", port);
		RETURN_ERROR_PARAM(2, TCPDriver::HostSession, LT_CANTBINDTOPORT, portStr);
	}

	if(g_CV_IPDebug)
	{
		dsi_ConsolePrint("Hosting on %d.%d.%d.%d:%d",
			boundAddr.sin_addr.S_un.S_un_b.s_b1,
			boundAddr.sin_addr.S_un.S_un_b.s_b2,
			boundAddr.sin_addr.S_un.S_un_b.s_b3,
			boundAddr.sin_addr.S_un.S_un_b.s_b4,
			ntohs(boundAddr.sin_port));
	}

	m_bHosting = TRUE;
	m_MaxPlayers = pHostInfo->m_dwMaxPlayers;
	UpdateSessionName(pHostInfo->m_sName);
	return LT_OK;
}


// Client 0x4623c0, server 0x1002a58b.
DRESULT TCPDriver::JoinSession(NetSession *pSession)
{
	return JoinSession(&((TCPSession*)pSession)->m_Addr);
}


// Client 0x462910, server 0x1002a935. The connection with this
// address, or NULL.
TCPConnection* tcp_FindConnection(TCPDriver *pDriver, sockaddr_in *pAddr);


// Client 0x4623e0, server 0x1002a59d. A driver message (the first byte
// is 0). The host answers the queries and the connection requests.
// Each side handles TCPSUB_DISCONNECT.
// NEAR (Client): the calls and the expanded copies of ReadType and
// WriteType are at the retail sites (the wrappers of packet.h), but
// other code is different. server.dll is identical.
void TCPDriver::HandleConnPacket(CPacket *pPacket, sockaddr_in *pFrom)
{
	CPacketRef response;
	DBYTE type, id;
	DGUID guid;
	TCPConnection *pConn;
	BOOL bWrongGuid;
	int i;

	pPacket->m_Pos = 1;
	type = pPacket->ReadType((DBYTE)0);
	if(pPacket->m_Flags & PACKETFLAG_READOVERFLOW)
		return;

	if(m_bHosting)
	{
		// RETAIL BUG: the host ignores all driver messages from a
		// connected address, also TCPSUB_DISCONNECT.
#ifdef LITHTECH_MODERN
		// M-B37: a disconnect goes to the test at the end.
		if(type != TCPSUB_DISCONNECT && tcp_FindConnection(this, pFrom))
			return;
#else
		if(tcp_FindConnection(this, pFrom))
			return;
#endif

		if(type == TCPSUB_QUERY)
		{
			pPacket->ReadRaw(&guid, sizeof(guid));
			if(memcmp(&guid, &m_pNetMgr->m_Guid, sizeof(guid)) != 0)
				return;

			if(g_CV_IPDebug)
			{
				dsi_ConsolePrint("IP: Received query from %d.%d.%d.%d:%d, sending response",
					pFrom->sin_addr.S_un.S_un_b.s_b1,
					pFrom->sin_addr.S_un.S_un_b.s_b2,
					pFrom->sin_addr.S_un.S_un_b.s_b3,
					pFrom->sin_addr.S_un.S_un_b.s_b4,
					ntohs(pFrom->sin_port));
			}

			id = pPacket->ReadType((DBYTE)0);

			response = packet_Get();
			response->m_Data[0] = 0;
			response->WriteType((DBYTE)TCPSUB_QUERYRESPONSE);
			response->WriteString(m_pSessionName ? m_pSessionName : g_EmptyString);
			response->WriteType(id);
			SendTo(m_Socket, response->m_Data.GetArray(), response->m_DataLen, pFrom);
			return;
		}
		else if(type == TCPSUB_CONNREQUEST)
		{
			if(g_CV_IPDebug)
			{
				dsi_ConsolePrint("IP: Received conn request from %d.%d.%d.%d:%d, sending response",
					pFrom->sin_addr.S_un.S_un_b.s_b1,
					pFrom->sin_addr.S_un.S_un_b.s_b2,
					pFrom->sin_addr.S_un.S_un_b.s_b3,
					pFrom->sin_addr.S_un.S_un_b.s_b4,
					ntohs(pFrom->sin_port));
			}

			pPacket->ReadType((DBYTE)0);
			pPacket->ReadRaw(&guid, sizeof(guid));
			if(pPacket->m_Flags & PACKETFLAG_READOVERFLOW)
				return;

			bWrongGuid = FALSE;
			if(memcmp(&m_pNetMgr->m_Guid, &guid, sizeof(guid)) != 0)
			{
				bWrongGuid = TRUE;
			}
			else if(m_Connections.GetCount() < m_MaxPlayers)
			{
				pConn = new TCPConnection;
				pConn->m_Addr = *pFrom;
				pConn->m_pDriver = this;
				pConn->m_bConnected = FALSE;

				if(m_pNetMgr->NewConnectionNotify(pConn))
				{
					response = packet_Get();
					response->m_Data[0] = 0;
					response->WriteType((DBYTE)TCPSUB_CONNACCEPTED);
					for(i=0; i < 5; i++)
					{
						SendTo(m_Socket, response->m_Data.GetArray(), response->m_DataLen, pFrom);
					}

					pConn->m_bConnected = TRUE;
					m_pNetMgr->ResendQueue(pConn);
					m_Connections.AddHead(pConn, &pConn->m_Link);
					return;
				}

				delete pConn;
			}

			response = packet_Get();
			response->m_Data[0] = 0;
			if(bWrongGuid)
				response->WriteType((DBYTE)TCPSUB_WRONGGUID);
			else
				response->WriteType((DBYTE)TCPSUB_CONNREJECTED);

			SendTo(m_Socket, response->m_Data.GetArray(), response->m_DataLen, pFrom);
		}
	}

	if(type == TCPSUB_DISCONNECT)
	{
		pConn = FindConnection(pFrom);
		if(pConn)
		{
			if(g_CV_IPDebug)
			{
				dsi_ConsolePrint("Got TCPSUB_DISCONNECT from %d.%d.%d.%d:%d",
					pFrom->sin_addr.S_un.S_un_b.s_b1,
					pFrom->sin_addr.S_un.S_un_b.s_b2,
					pFrom->sin_addr.S_un.S_un_b.s_b3,
					pFrom->sin_addr.S_un.S_un_b.s_b4,
					ntohs(pFrom->sin_port));
			}

			m_pNetMgr->DisconnectNotify(pConn);
			m_Connections.RemoveAt(&pConn->m_Link);
			delete pConn;
		}
	}
}


// Client 0x462910, server 0x1002a935.
TCPConnection* tcp_FindConnection(TCPDriver *pDriver, sockaddr_in *pAddr)
{
	MPOS pos;
	TCPConnection *pConn;

	for(pos=pDriver->m_Connections; pos; )
	{
		pConn = pDriver->m_Connections.GetNext(pos);
		if(memcmp(&pConn->m_Addr, pAddr, sizeof(sockaddr_in)) == 0)
			return pConn;
	}

	return DNULL;
}


// Client 0x462960, server 0x1002a97d. Reads the datagrams until one
// comes from a connection. The driver messages go to
// HandleConnPacket, the datagrams from other addresses to the net
// handler.
BOOL TCPDriver::GetPacket(CPacket *pPacket)
{
	sockaddr_in from;
	TCPConnection *pConn;
	DBYTE senderAddr[4];
	D_WORD senderPort;
	int len;

	if(!m_Socket)
		return FALSE;

	while(1)
	{
		len = tcp_RecvFrom(this, m_Socket, pPacket->m_Data.GetArray(), pPacket->m_Data.GetSize(), &from);
		if(len == -1 || len == 0)
			break;

#ifdef LITHTECH_MODERN
		// M-B35: a new message. An overrun of the one before must not stay
		// in the flags.
		pPacket->m_Flags &= ~(PACKETFLAG_READOVERFLOW | PACKETFLAG_WRITEOVERFLOW);
#endif
		pPacket->m_DataLen = (D_WORD)len;

		if(pPacket->m_Data[0] == 0)
		{
			HandleConnPacket(pPacket, &from);
			continue;
		}

		pConn = FindConnection(&from);
		if(pConn)
		{
			pPacket->m_pSender = pConn;
			return TRUE;
		}

		if(m_pNetMgr->m_pHandler)
		{
			senderAddr[0] = from.sin_addr.S_un.S_un_b.s_b1;
			senderAddr[1] = from.sin_addr.S_un.S_un_b.s_b2;
			senderAddr[2] = from.sin_addr.S_un.S_un_b.s_b3;
			senderAddr[3] = from.sin_addr.S_un.S_un_b.s_b4;
			senderPort = ntohs(from.sin_port);
			m_pNetMgr->m_pHandler->HandleUnknownPacket(pPacket, senderAddr, senderPort);
		}
	}

	return FALSE;
}


// Client 0x462a50, server 0x1002aa36.
BOOL TCPDriver::SendPacket(void *pData, DDWORD dataLen, DDWORD extraSpace, CBaseConn *pBaseConn)
{
	TCPConnection *pConn;

	pConn = (TCPConnection*)pBaseConn;
	if(!pConn || !m_Socket || !pConn->m_bConnected)
		return FALSE;

	return SendTo(m_Socket, pData, dataLen, &pConn->m_Addr);
}


// Client 0x462a90, server 0x1002aa6c. The IP address of this computer:
// the IP console variable, or the first address of the host name.
// The byte loop is the 3.x form, as in tcp_BuildSockaddrFromString, with
// the int i of the device loop as its index.
DRESULT TCPDriver::GetTcpIpAddress(char *pAddress, DDWORD bufferSize, D_WORD &hostPort)
{
	sockaddr_in localAddr;
	char hostName[256];
	hostent *pEnt;
	int nDevices, i, ret;
	unsigned long addr, curPart;
	DBYTE *pDevice, *pAddrList;

	if(m_bHosting)
		hostPort = ntohs(m_HostAddr.sin_port);
	else
		hostPort = NO_HOST_PORT;

	if(g_CV_IP && g_CV_IP[0])
	{
		strncpy(pAddress, g_CV_IP, bufferSize);
		pAddress[bufferSize - 1] = 0;
		return TRUE;
	}

	ret = gethostname(hostName, sizeof(hostName));
	if(ret != 0)
	{
		DebugOut("gethostname() returned %d\n", ret);
		return FALSE;
	}

	pEnt = gethostbyname(hostName);
	if(!pEnt)
	{
		DebugOut("gethostbyname() returned NULL in tcp_BuildSockaddrFromString\n");
		return FALSE;
	}

	for(nDevices=0; nDevices < 10000; nDevices++)
	{
		if(!pEnt->h_addr_list[nDevices])
			break;
	}

	if(nDevices == 0)
	{
		dsi_ConsolePrint("No IP devices found!");
		return FALSE;
	}

	if(g_CV_IPDebug)
	{
		dsi_ConsolePrint("---- %d IP device%s ----", nDevices, nDevices > 1 ? "s" : g_EmptyString);
		for(i=0; i < nDevices; i++)
		{
			pDevice = (DBYTE*)pEnt->h_addr_list[i];
			dsi_ConsolePrint("%d.%d.%d.%d", pDevice[0], pDevice[1], pDevice[2], pDevice[3]);
		}
	}

	pAddrList = (DBYTE*)pEnt->h_addr_list[0];
	addr = 0;
	for(i=0; i < 4; i++)
	{
		curPart = pAddrList[i];
		curPart <<= (3-i) * 8;
		addr |= curPart;
	}

	localAddr.sin_addr.s_addr = htonl(addr);
	localAddr.sin_port = m_HostAddr.sin_port;

	sprintf(pAddress, "%d.%d.%d.%d",
		localAddr.sin_addr.S_un.S_un_b.s_b1,
		localAddr.sin_addr.S_un.S_un_b.s_b2,
		localAddr.sin_addr.S_un.S_un_b.s_b3,
		localAddr.sin_addr.S_un.S_un_b.s_b4);

	if(g_CV_IPDebug)
	{
		dsi_ConsolePrint("SetupLocalSockaddr: %d.%d.%d.%d:%d",
			localAddr.sin_addr.S_un.S_un_b.s_b1,
			localAddr.sin_addr.S_un.S_un_b.s_b2,
			localAddr.sin_addr.S_un.S_un_b.s_b3,
			localAddr.sin_addr.S_un.S_un_b.s_b4,
			ntohs(localAddr.sin_port));
	}

	return TRUE;
}


// Client 0x462cb0, server 0x1002ac18. Sends connection requests to the
// host until it answers, for 10 seconds.
DRESULT TCPDriver::JoinSession(sockaddr_in *pHostAddr)
{
	CPacketRef request, answer;
	sockaddr_in hostAddr, fromAddr, bindAddr, sockName;
	char addrStr[128];
	SOCKET sock;
	DWORD startTime, lastSendTime, curTime;
	int len, nameLen, ret;
	DBYTE type;
	TCPConnection *pConn;

	hostAddr = *pHostAddr;

	CloseSockets(FALSE);

	if(!tcp_MakeAddr(&bindAddr, 0))
		return LT_ERROR;

	sprintf(addrStr, "%d.%d.%d.%d:%d",
		pHostAddr->sin_addr.S_un.S_un_b.s_b1,
		pHostAddr->sin_addr.S_un.S_un_b.s_b2,
		pHostAddr->sin_addr.S_un.S_un_b.s_b3,
		pHostAddr->sin_addr.S_un.S_un_b.s_b4,
		ntohs(pHostAddr->sin_port));

	sock = tcp_OpenSocket(this, &bindAddr, &bindAddr);
	if(!sock)
		RETURN_ERROR_PARAM(2, TCPDriver::JoinSession, LT_CANTBINDTOPORT, addrStr);

	if(g_CV_IPDebug)
		dsi_ConsolePrint("Joining on port %d", ntohs(bindAddr.sin_port));

	request = packet_Get();
	request->m_Data[0] = 0;
	request->WriteType((DBYTE)TCPSUB_CONNREQUEST);
	request->WriteType((DBYTE)0);
	request->WriteRaw(&m_pNetMgr->m_Guid, sizeof(DGUID));

	answer = packet_Get();

	startTime = timeGetTime();
	lastSendTime = startTime - 300;

	do
	{
		curTime = timeGetTime();
		if(curTime - lastSendTime >= 300)
		{
			// RETAIL BUG: the format has 6 numbers, but only 5 are
			// given. The last number is not defined.
			if(g_CV_IPDebug)
			{
#ifdef LITHTECH_MODERN
				dsi_ConsolePrint("IP: Sending conn request to %d.%d.%d.%d:%d",	// M-B37
#else
				dsi_ConsolePrint("IP: Sending conn request to %d.%d.%d.%d:%d:%d",
#endif
					hostAddr.sin_addr.S_un.S_un_b.s_b1,
					hostAddr.sin_addr.S_un.S_un_b.s_b2,
					hostAddr.sin_addr.S_un.S_un_b.s_b3,
					hostAddr.sin_addr.S_un.S_un_b.s_b4,
					ntohs(hostAddr.sin_port));
			}

			SendTo(sock, request->m_Data.GetArray(), request->m_DataLen, &hostAddr);
			lastSendTime = curTime;
		}

		len = tcp_RecvFrom(this, sock, answer->m_Data.GetArray(), answer->m_Data.GetSize(), &fromAddr);
		if(len != -1 && len != 0)
		{
			if(g_CV_IPDebug)
				dsi_ConsolePrint("IP: Got PacketID %d (len %d) while connecting", answer->m_Data[0], len);

			answer->m_DataLen = (D_WORD)len;
#ifdef LITHTECH_MODERN
			answer->m_Flags &= ~PACKETFLAG_READOVERFLOW;	// M-B35
#endif
			answer->m_Pos = 1;

			if(answer->m_Data[0] == 0)
			{
				type = answer->ReadType((DBYTE)0);
				if(!(answer->m_Flags & PACKETFLAG_READOVERFLOW))
				{
					if(type == TCPSUB_CONNACCEPTED)
					{
						if(g_CV_IPDebug)
						{
							dsi_ConsolePrint("IP: Connection to %d.%d.%d.%d:%d accepted",
								hostAddr.sin_addr.S_un.S_un_b.s_b1,
								hostAddr.sin_addr.S_un.S_un_b.s_b2,
								hostAddr.sin_addr.S_un.S_un_b.s_b3,
								hostAddr.sin_addr.S_un.S_un_b.s_b4,
								ntohs(hostAddr.sin_port));
							dsi_ConsolePrint("recvfrom addr: %d.%d.%d.%d:%d",
								fromAddr.sin_addr.S_un.S_un_b.s_b1,
								fromAddr.sin_addr.S_un.S_un_b.s_b2,
								fromAddr.sin_addr.S_un.S_un_b.s_b3,
								fromAddr.sin_addr.S_un.S_un_b.s_b4,
								ntohs(fromAddr.sin_port));
						}

						if(!(answer->m_Flags & PACKETFLAG_READOVERFLOW))
						{
							pConn = new TCPConnection;
							if(pConn)
							{
								pConn->m_Addr = fromAddr;
								pConn->m_bConnected = TRUE;
								pConn->m_pDriver = this;

								if(m_pNetMgr->NewConnectionNotify(pConn))
								{
									m_Connections.AddHead(pConn, &pConn->m_Link);
									m_Socket = sock;

									if(g_CV_IPDebug)
									{
										nameLen = sizeof(sockName);
										ret = getsockname(sock, (sockaddr*)&sockName, &nameLen);
										if(ret == 0)
										{
											dsi_ConsolePrint("getsockname() returned %d.%d.%d.%d:%d",
												sockName.sin_addr.S_un.S_un_b.s_b1,
												sockName.sin_addr.S_un.S_un_b.s_b2,
												sockName.sin_addr.S_un.S_un_b.s_b3,
												sockName.sin_addr.S_un.S_un_b.s_b4,
												ntohs(sockName.sin_port));
										}
										else
										{
											dsi_ConsolePrint("getsockname() returned error %d", ret);
										}
									}

									return LT_OK;
								}

								delete pConn;
							}
						}
					}
					else if(type == TCPSUB_CONNREJECTED)
					{
						if(g_CV_IPDebug)
						{
							dsi_ConsolePrint("IP: Connection to %d.%d.%d.%d:%d rejected",
								hostAddr.sin_addr.S_un.S_un_b.s_b1,
								hostAddr.sin_addr.S_un.S_un_b.s_b2,
								hostAddr.sin_addr.S_un.S_un_b.s_b3,
								hostAddr.sin_addr.S_un.S_un_b.s_b4,
								ntohs(hostAddr.sin_port));
						}

						closesocket(sock);
						RETURN_ERROR_PARAM(2, TCPDriver::JoinSession, LT_REJECTED, addrStr);
					}
					else if(type == TCPSUB_WRONGGUID)
					{
						if(g_CV_IPDebug)
						{
							dsi_ConsolePrint("IP: %d.%d.%d.%d:%d not using same app DGUID",
								hostAddr.sin_addr.S_un.S_un_b.s_b1,
								hostAddr.sin_addr.S_un.S_un_b.s_b2,
								hostAddr.sin_addr.S_un.S_un_b.s_b3,
								hostAddr.sin_addr.S_un.S_un_b.s_b4,
								ntohs(hostAddr.sin_port));
						}

						closesocket(sock);
						RETURN_ERROR_PARAM(2, TCPDriver::JoinSession, LT_NOTSAMEGUID, addrStr);
					}
				}
			}
		}
	}
	while(curTime - startTime < 10000);

#ifdef LITHTECH_MODERN
	closesocket(sock);	// M-B37
#endif
	// RETAIL BUG: the socket stays open after the time-out.
	RETURN_ERROR_PARAM(2, TCPDriver::JoinSession, LT_TIMEOUT, addrStr);
}


// Client 0x4633e0, server 0x1002b194.
DRESULT TCPDriver::ConnectTCP(char *pAddress)
{
	sockaddr_in addr;

	if(!tcp_BuildSockaddrFromString(pAddress, &addr))
		RETURN_ERROR(1, ConnectTCP, LT_CANTBINDTOPORT);

	return JoinSession(&addr);
}


// Client 0x463450, server 0x1002b1f2. Sends data to an address that is
// not a connection.
DRESULT TCPDriver::SendTo(void *pData, DDWORD len, char *pAddr, DDWORD port)
{
	sockaddr_in addr;

	if(!m_Socket)
		return LT_NOTINITIALIZED;

	if(!tcp_BuildSockaddrFromString(pAddr, &addr))
		return LT_ERROR;

	addr.sin_port = htons((unsigned short)port);
	SendTo(m_Socket, pData, len, &addr);
	return LT_OK;
}


// Client 0x4634d0, server 0x1002b24a.
CBaseDriver* CreateTCPDriver()
{
	return new TCPDriver;
}
