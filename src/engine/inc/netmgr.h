//------------------------------------------------------------------
//
//	FILE	  : netmgr.h
//
//	PURPOSE	  : CNetMgr, the network manager of the engine, with the
//              driver base class CBaseDriver and the connection
//              CBaseConn. The three drivers (localdriver.cpp,
//              dplaydriver.cpp, tcpdriver.cpp) derive from
//              CBaseDriver. CClientMgr and CServerMgr each own one
//              CNetMgr (CServerMgr: +0x220, Client 0x4100ca and
//              server 0x10020cc8).
//
//	NOTE	  : Ours. Names from the LithTech 3.x source
//              (kernel/net/src/netmgr.h: CNetMgr, CBaseDriver,
//              CBaseConn, CNetHandler), NOLF's reconstruction
//              (server/servermgr.h: CRateTracker, slot names) and the retail
//              strings ("TCPDriver::HostSession",
//              "DPlayDriver2::HostSession", "CLocalDriver::Disconnect").
//              netmgr.cpp: Client 0x43bea0..0x43ee10, server
//              0x1001823f..0x1001a0f2.
//
//------------------------------------------------------------------

#ifndef __NETMGR_H__
#define __NETMGR_H__


	// Includes....
	#include "bdefs.h"
	#include "packet.h"
	#include "counter.h"


	class CNetMgr;
	class CBaseDriver;
	class CBaseConn;


	// A net service handle (HNETSERVICE) points to one: the base of
	// the services of the drivers (CDPlayService, and TCPDriver's
	// m_Service). Its driver is at +4. One class: one vtable in retail
	// (Client 0x47b87c, server 0x100423d4) and one scalar deleting
	// destructor (Client 0x41e610). Name ours.
	class CBaseService
	{
	public:

		virtual			~CBaseService() {}

		CBaseDriver		*m_pDriver;		// +0x04 (Client 0x43c385)
	};


	// Error code of the CNetMgr functions when no driver is selected
	// (Client 0x43c3ea `mov eax,49h`).
	// LT_NOTINITIALIZED (73) is in de_codes.h.


	// ---------------------------------------------------------------- //
	// CRateTracker: a rate over a time period (name from NOLF).
	// The functions are Client 0x4418f0 (constructor), 0x441910
	// (Update), 0x441950 (the rate calculation). They are in the range
	// that the survey gives to render.cpp. Size 0xc (the four trackers
	// of CBaseConn are 0xc apart, Client 0x43bf54..0x43bf6c).
	// ---------------------------------------------------------------- //

	class CRateTracker
	{
	public:

				CRateTracker();						// Client 0x4418f0
		void	Update(float timeDelta);			// Client 0x441910
		void	CalcRate();							// Client 0x441950 (name ours)

		// Inline in netmgr.cpp (names ours): the sum (Client 0x43d4bb
		// IncRecvCounter) and the rate (Client 0x43c7e3 Update).
		void	Add(float val)	{m_Total += val;}
		float	GetRate()		{return m_Total / m_Time;}

	public:

		float	m_Total;		// +0x00 the sum; the rate after CalcRate (Client 0x441900)
		float	m_Time;			// +0x04 the time of this period; 0.0001 at the start (Client 0x4418f2)
		float	m_Period;		// +0x08 the length of a period; 2.0 (Client 0x4418f9)
	};

	typedef char __check_CRateTracker[(sizeof(CRateTracker) == 0xc) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// The data queues of the net manager and the connections.
	//
	// A circular list: m_pHead->m_pPrev is the tail. Cleared by
	// CNetMgr::TermQueue (Client 0x43e8d0), which frees each node and
	// its data, and subtracts m_AllocSize from CNetMgr::m_nQueuedBytes.
	// Names ours.
	// ---------------------------------------------------------------- //

	// The nodes are a CGLinkedList (StdLith GoodLinkList.h): Client
	// 0x43ed20 is its InsertAfter, 0x43eda0 its AddHead. Size 0x20:
	// CNetMgr::AllocQueueNode does `new` with 0x20 (Client 0x43e845).
	// +0x00 m_pGPrev, +0x04 m_pGNext (CGLLNode).
	class CNetQueueNode : public CGLLNode
	{
	public:

		DBYTE			*m_pData;		// +0x08 (Client 0x43e8f3 TermQueue)
		int				m_AllocSize;	// +0x0c (an int: signed compares, Client 0x43e83d) counted in CNetMgr::m_nQueuedBytes (Client 0x43e900)
		int				m_DataLen;		// +0x10 (Client 0x43d1fc; an int: Client 0x43db63 `jge`)
		DDWORD			m_nResends;		// +0x14 the resend count (Client 0x43e2d0 `inc`); 0 from AllocQueueNode (Client 0x43e8b6)
		DDWORD			m_PacketID;		// +0x18 the queue of guaranteed packets is in this order
		DDWORD			m_bDelayed;		// +0x1c not sent yet: ReallySendPacket sends it later (Client 0x43d9da, 0x43db37)
	};

	typedef char __check_CNetQueueNode[(sizeof(CNetQueueNode) == 0x20) ? 1 : -1];

	class CNetQueue : public CGLinkedList<CNetQueueNode*>
	{
	public:

		// m_nElements +0x00 (Client 0x43e924 TermQueue), m_pHead +0x04
		// (Client 0x43e8d7 TermQueue). Public for the callers (an
		// access declaration).
		CGLinkedList<CNetQueueNode*>::m_nElements;
		CGLinkedList<CNetQueueNode*>::m_pHead;
	};


	// A packet that waits for the LatencySim time (the console variable)
	// before it goes: the nodes of CBaseConn::m_Latent (name from
	// LithTech 3.x). They come from CNetMgr::m_LatentPacketBank (0x68
	// bytes, Client 0x43c0f7). CNetMgr::LagOrSend (Client 0x43d230) adds
	// them; CNetMgr::Update (Client 0x43c5dc) sends them when the timer
	// is past LatencySim.
	class LatentPacket : public CGLLNode
	{
	public:

		// +0x00 m_pGPrev, +0x04 m_pGNext (CGLLNode).
		float			m_SendTimeCounter;	// +0x08 (Client 0x43c5e8)
		CPacket			m_Packet;			// +0x0c (Client 0x43c616; the destructor Client 0x43c890 on +0xc)
	};

	typedef char __check_LatentPacket[(sizeof(LatentPacket) == 0x68) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// CNetHandler: what the net manager tells its owner. CClientShell
	// and CServerMgr derive from it. Names as LithTech 3.x (NOLF's
	// reconstruction calls it CBaseMgr).
	// Vtables: base Client 0x47b680, server 0x10042640 (slot 0 the
	// destructor, slots 1..3 purecall); CClientShell Client 0x47b670
	// (0x40fd40, 0x455bf0, 0x455c10, 0x455c50); CServerMgr server
	// 0x10042630 (0x10020db8, 0x1001d973, 0x1001d993, 0x1001d9ab).
	// The same guard is in clientshell.h until integration.
	// ---------------------------------------------------------------- //

#ifndef __CNETHANDLER_DEFINED__
#define __CNETHANDLER_DEFINED__

	class CNetHandler
	{
	public:

		virtual			~CNetHandler() {}

		// Slot 1: CNetMgr::NewConnectionNotify (Client 0x43d63b) passes
		// the connection and its CONNFLAG_LOCAL bit. FALSE refuses the
		// connection. 2 arguments (Client 0x455bf0 and server
		// 0x1001d973 `ret 8`).
		virtual int		NewConnectionNotify(CBaseConn *id, int bIsLocal)=0;

		// Slot 2: CNetMgr::DisconnectNotify (Client 0x43d7bb pushes
		// one argument). 1 argument: Client 0x455c10 and server
		// 0x1001d993 end with `ret 4`.
		virtual void	DisconnectNotify(CBaseConn *id)=0;

		// Slot 3: a packet that the net layer does not know. CServerMgr
		// gives the data to the server app handler (server 0x1001d9ab).
		// The client does nothing (Client 0x455c50 `ret 0ch`).
		virtual void	HandleUnknownPacket(CPacket *pPacket, DBYTE senderAddr[4], D_WORD senderPort)=0;
	};

#endif  // __CNETHANDLER_DEFINED__


	// ---------------------------------------------------------------- //
	// CBaseConn: one connection (name from LithTech 3.x).
	//
	// No vtable: CBaseConn::~CBaseConn (Client 0x43bfb0) is called
	// directly before `delete` (Client 0x433a74). The constructor is
	// Client 0x43bf50. Size 0xa0: CLocalDriver does `new` with 0xa0
	// (Client 0x433e22). DPlayDriver2 adds a DPID (size 0xa4, Client
	// 0x41f455, +0xa0); TCPDriver adds an address (size 0xc4, Client
	// 0x4625d6, +0xa0 sockaddr_in, +0xbc, +0xc0).
	// ---------------------------------------------------------------- //

	// CBaseConn::m_ConnFlags (names ours).
	#define CONNFLAG_LOCAL			1	// no acks, no timeout (Client 0x43c5f6, 0x43d633)
	#define CONNFLAG_LONGHEADER		2	// the guaranteed header is 6 bytes, not 4 (Client 0x43d0db)
	#define CONNFLAG_DISCONNECTING	4	// CNetMgr::Update sends the disconnect packet (Client 0x43c51f)

	class CBaseConn
	{
	public:

						CBaseConn();		// Client 0x43bf50
						~CBaseConn();		// Client 0x43bfb0 ("Conn %p closing - ...")

		// Client 0x43c0a0: TRUE if the connection is not local and the
		// ack time is more than the AckTimeout console variable
		// (Client 0x482740) (name ours). It returns a full int: the
		// callers test eax (Client 0x401794, 0x445757).
		BOOL			IsAckTimedOut();

	public:

		CRateTracker	m_SendBytes;		// +0x00 (Client 0x43d4f0 adds the length)
		CRateTracker	m_SendPackets;		// +0x0c (Client 0x43d4f0 adds 1.0)
		CRateTracker	m_RecvBytes;		// +0x18 (Client 0x43d4b0 adds the length)
		CRateTracker	m_RecvPackets;		// +0x24 (Client 0x43d4b4 adds 1.0)

		CBaseDriver		*m_pDriver;			// +0x30 (Client 0x433e5e, 0x43cee0 Disconnect)
		CNetQueue		m_Queue34;			// +0x34 the sent guaranteed packets that wait for an ack (Client 0x43d9a3 ReallySendPacket)
		CNetQueue		m_GuaranteedIn;		// +0x3c received guaranteed packets, in m_PacketID order (Client 0x43d530)
		CGLinkedList<LatentPacket*>	m_Latent;	// +0x44 (Client 0x43d318 LagOrSend, 0x43c5cb Update)
		CNetQueue		m_UnguaranteedIn;	// +0x4c received packets that need no ack: the subpackets of a group (Client 0x43e55e, 0x43d02c GetPacket)
		DDWORD			m_Unknown54;		// +0x54 not known
		DDWORD			m_Unknown58;		// +0x58 not known
		DDWORD			m_Unknown5c;		// +0x5c zero at NewConnectionNotify (Client 0x43d58f)
		DDWORD			m_ConnFlags;		// +0x60 CONNFLAG_ (Client 0x43c51f)
		DDWORD			m_nTotalSent;		// +0x64 "total sent" (Client 0x43c03e ~CBaseConn); incremented by SendPacket (Client 0x43d9cb), written in the ack (Client 0x43c9b8)
		DDWORD			m_nResent;			// +0x68 "resent" (Client 0x43c03b ~CBaseConn)
		DDWORD			m_NextRecvID;		// +0x6c the next guaranteed id to give out (Client 0x43d530)
		DDWORD			m_RemoteRecvID;		// +0x70 the next id that the other side waits for (Client 0x43e128 the ack, 0x43cae7 WriteAck)
		float			m_IdleTime;			// +0x74 killed when more than m_pDriver->m_Timeout (Client 0x43c61c)
		float			m_SendWait;			// +0x78 "Send - Wait" (Client 0x43c833); 0 at each send (Client 0x43cf58)
		DDWORD			m_nPacketsIn;		// +0x7c the received packets (Client 0x43dde9)
		DDWORD			m_Unknown80;		// +0x80 not known
		float			m_AckTimer;			// +0x84 an ack goes when it is more than a constant (Client 0x43c5f9)
		float			m_AckTimeout;		// +0x88 (Client 0x43c0a6 IsAckTimedOut); 0 at each ack (Client 0x43e096)
		float			m_Unknown8c;		// +0x8c the ping: "Ping: %.2f" (Client 0x43c7cb, 0x43e45a). The old name stays: servermgr.cpp and serverde_impl.cpp use it
		Counter			m_PingCounter;		// +0x90 started at each ping (Client 0x43c95d), read at the ping reply (Client 0x43e443)
		float			m_PingTimer;		// +0x98 (Client 0x43c93a)
		D_WORD			m_PingID;			// +0x9c (Client 0x43c947)
		D_WORD			m_Unknown9e;		// +0x9e not known
	};

	typedef char __check_CBaseConn[(sizeof(CBaseConn) == 0xa0) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// CBaseDriver.
	//
	// Vtable Client 0x47b810, server 0x1004235c (26 slots). The base
	// bodies are small shared stubs (Client 0x41db60..0x41dbb0,
	// 0x418210, 0x45fe80; slots 1, 2, 3, 23, 24, 25 are purecall).
	//
	//   slot  function                Local     DPlay2    TCP
	//    0    ~CBaseDriver            0x433980  0x41dc40  0x461130
	//    1    Init                    0x4339f0  0x41e180  0x4611a0
	//    2    Term                    0x433a30  0x41e200  0x4612f0
	//    3    Update                  0x433b80  0x446920  0x446920
	//    4    ConnectLocal            0x433c30  base      base
	//    5    GetServiceList          base      0x41e630  0x4613f0
	//    6    SelectService           base      0x41e6f0  0x45fe80
	//    7    GetSessionList          base      0x41eab0  0x462050
	//    8    StartQuery              base      base      0x461470
	//    9    UpdateQuery             base      base      0x461970
	//   10    GetQueryResults         base      base      0x461e50
	//   11    EndQuery                base      base      0x461fe0
	//   12    HostSession             base      0x41eb10  0x462290
	//   13    JoinSession             base      0x41eeb0  0x4623c0
	//   14    UpdateSessionName       base      0x41efa0  0x462110
	//   15    GetSessionName          base      0x41f030  0x4620d0
	//   16    IsLobbyLaunched         base      0x41fa40  base
	//   17    GetLobbyLaunchInfo      base      0x41fa60  base
	//   18    HostLobbyLaunchSession  base      0x41fb80  base
	//   19    _v4c                    base      0x41fd10  base
	//   20    GetTcpIpAddress         base      base      0x462a90
	//   21    ConnectTCP              base      0x41fe50  0x4633e0
	//   22    SendTo                  base      base      0x463450
	//   23    Disconnect              0x433c70  0x41f220  0x4621a0
	//   24    SendPacket              0x433cb0  0x41f0d0  0x462a50
	//   25    GetPacket               0x433cf0  0x41f120  0x462960
	//
	// CLocalDriver (vtable Client 0x47b910, server 0x1004243c) has four
	// more slots: 26 0x433dc0, 27 0x433de0, 28 0x433e10, 29 0x433e80
	// (the peer link; see localdriver.cpp).
	//
	// Slot names: NOLF (servermgr.h) for 1, 2, 3, 5, 6, 12, 14, 15, 16,
	// 17, 20, 22, 23; the retail strings for 8, 9, 12, 18, 21
	// ("TCPDriver::StartQuery", "UpdateQuery", "HostSession",
	// "DPlayDriver2::HostLobbyLaunchSession", "ConnectTCP"); ours for
	// the others. The argument counts are from the `ret` of the
	// overrides.
	//
	// Base size 0x50: the derived members start at +0x50 (Client
	// 0x4610ad TCPDriver, 0x433880 CLocalDriver).
	// Sizes: CLocalDriver 0xa0 (Client 0x4337d0), DPlayDriver2 0x11bc
	// (Client 0x41d9a2), TCPDriver 0xa8 (Client 0x4634d0).
	// ---------------------------------------------------------------- //

	// CBaseDriver::m_DriverFlags.
	#define NETDRIVER_TCPIP		1	// TCPDriver (Client 0x46111e)

	class CBaseDriver
	{
	public:

		// Inline in each driver constructor (Client 0x41d9c0, 0x433880,
		// 0x46108a). m_pNetMgr is set by CNetMgr::AddDriver (Client
		// 0x43ccd1).
						CBaseDriver()
						{
							m_Timeout = 120.0f;
							m_DriverFlags = 0;
						}

		virtual			~CBaseDriver() {}											// 0x00 Client 0x41dbc0

		virtual BOOL	Init()=0;													// 0x04 FALSE: AddDriver deletes the driver (Client 0x43ccd7)
		virtual void	Term()=0;													// 0x08
		virtual void	Update()=0;													// 0x0c CNetMgr::Update (Client 0x43c85d)
		virtual void	ConnectLocal(CBaseDriver *pDriver) {}						// 0x10 base Client 0x41db60
		virtual DRESULT	GetServiceList(NetService* &pListHead) {return 1;}			// 0x14 CNetMgr::GetServiceList (Client 0x43c321)
		virtual DRESULT	SelectService(HNETSERVICE hNetService) {return 1;}			// 0x18 CNetMgr::SelectService (Client 0x43c3b2)
		virtual DRESULT	GetSessionList(NetSession* &pListHead, char *pInfo) {return 1;}	// 0x1c CNetMgr (Client 0x43c3fe)
		virtual DRESULT	StartQuery(char *pInfo) {return 1;}							// 0x20
		virtual DRESULT	UpdateQuery() {return 1;}									// 0x24
		virtual DRESULT	GetQueryResults(NetSession* &pListHead) {return 1;}			// 0x28
		virtual DRESULT	EndQuery() {return 1;}										// 0x2c
		virtual DRESULT	HostSession(NetHost *pHostInfo) {return 1;}					// 0x30
		virtual DRESULT	JoinSession(NetSession *pSession) {return 1;}				// 0x34
		virtual DRESULT	UpdateSessionName(char *pName) {return 1;}					// 0x38 CNetMgr (Client 0x43c489)
		virtual DRESULT	GetSessionName(char *pName, DDWORD bufferSize) {return 1;}	// 0x3c CNetMgr (Client 0x43c464)
		virtual BOOL	IsLobbyLaunched() {return FALSE;}							// 0x40
		virtual BOOL	GetLobbyLaunchInfo(void **ppLobbyLaunchData) {return FALSE;}	// 0x44
		virtual DRESULT	HostLobbyLaunchSession(void *pInfo) {return 1;}				// 0x48
		virtual BOOL	_v4c() {return FALSE;}										// 0x4c
		virtual DRESULT	GetTcpIpAddress(char *pAddress, DDWORD bufferSize, D_WORD &hostPort) {return 0;}	// 0x50 CNetMgr (Client 0x43c4b9)
		virtual DRESULT	ConnectTCP(char *pAddress) {return 0;}						// 0x54
		virtual DRESULT	SendTo(void *pData, DDWORD len, char *pAddr, DDWORD port) {return 1;}	// 0x58
		virtual void	Disconnect(CBaseConn *pConn, DDWORD reason)=0;				// 0x5c CNetMgr::Disconnect (Client 0x43cf03)

		// 0x60: send the data of a packet. extraSpace is the free room
		// after the data in the packet buffer (m_nElements - m_DataLen,
		// Client 0x43dccd).
		// It returns a value: TRUE if DirectPlay sent it (Client 0x41f10c),
		// 0 from CLocalDriver (Client 0x433ce0), the send result from
		// TCPDriver (Client 0x462a80).
		virtual BOOL	SendPacket(void *pData, DDWORD dataLen, DDWORD extraSpace, CBaseConn *pConn)=0;

		// 0x64: copy the next received packet into pPacket; set
		// m_DataLen and m_pSender (Client 0x433d8c). FALSE if there is
		// none.
		virtual BOOL	GetPacket(CPacket *pPacket)=0;

	public:

		// +0x00 vptr.
		char			m_Name[64];			// +0x04 "local", "dplay2", "internet" (Client 0x4339f0, 0x4610ce strncpy 0x3f)
		DDWORD			m_DriverFlags;		// +0x44 NETDRIVER_ (Client 0x46111e)
		CNetMgr			*m_pNetMgr;			// +0x48 (Client 0x43ccd1 AddDriver)
		float			m_Timeout;			// +0x4c connection idle time limit; 120.0 (Client 0x41d9c6)
	};

	typedef char __check_CBaseDriver[(sizeof(CBaseDriver) == 0x50) ? 1 : -1];


	// The driver makers (names ours).
	CBaseDriver* CreateLocalDriver();		// Client 0x4337d0 (new 0xa0)
	CBaseDriver* CreateTCPDriver();			// Client 0x4634d0 (new 0xa8)
	CBaseDriver* CreateDPlayDriver();		// Client 0x41d9a0 (new 0x11bc)


	// ---------------------------------------------------------------- //
	// CNetMgr.
	//
	// No vtable. Constructor Client 0x43c0f0, server 0x1001840b;
	// destructor Client 0x43c1a0, server 0x10018463.
	// Size 0xd4: CServerMgr::m_NetMgr is +0x220, the next field +0x2f4;
	// CClientMgr has 0xd4 bytes for it (clientmgr.h).
	// ---------------------------------------------------------------- //

	// CNetMgr::m_Flags.
	#define NETMGR_GETTINGPACKETS	1	// Client 0x43cf90, 0x43cfa0 (name ours)

	class CNetMgr
	{
	public:

						CNetMgr();									// Client 0x43c0f0, server 0x1001840b
						~CNetMgr();									// Client 0x43c1a0, server 0x10018463

		BOOL			Init(char *pName);							// Client 0x43c200, server 0x100184a2
		void			Term();										// Client 0x43c270, server 0x100184fa

		// TermDrivers, then AddDriver("dplay2") and
		// AddDriver("internet"). Returns LT_OK (name ours).
		DRESULT			InitDrivers();								// Client 0x43c2a0, server 0x10018523
		void			TermDrivers();								// Client 0x43c2d0, server 0x10018547

		DRESULT			GetServiceList(NetService* &pListHead);		// Client 0x43c300, server 0x1001856a
		DRESULT			FreeServiceList(NetService *pListHead);		// Client 0x43c340, server 0x10018596
		DRESULT			SelectService(HNETSERVICE hNetService);		// Client 0x43c370, server 0x100185b8
		DRESULT			GetSessionList(NetSession* &pListHead, char *pInfo);	// Client 0x43c3e0 (not in server.dll)
		DRESULT			FreeSessionList(NetSession *pListHead);		// Client 0x43c410 (not in server.dll)
		DRESULT			GetSessionName(char *pName, DDWORD bufferSize);	// Client 0x43c440, server 0x10018607
		DRESULT			UpdateSessionName(char *pName);				// Client 0x43c470, server 0x1001862c
		DRESULT			GetTcpIpAddress(char *pAddress, DDWORD bufferSize, D_WORD &hostPort);	// Client 0x43c490, server 0x10018647

		// pTraceName goes to m_pTraceName (Client 0x43c4c0).
		void			Update(char *pTraceName, float curTime, BOOL bAllowTimeout);	// Client 0x43c4c0, server 0x10018670

		CBaseDriver*	AddDriver(char *pDriverName);				// Client 0x43cbe0, server 0x10018ae4 ("local", "internet", "dplay2")
		CBaseDriver*	GetDriver(char *pDriverName);				// Client 0x43ebe0 (name from 3.x; the driver with this name, or NULL)
		void			RemoveDriver(CBaseDriver *pDriver);			// Client 0x43cdb0, server 0x10018b7c
		void			Disconnect(CBaseConn *pConn, DDWORD reason);	// Client 0x43cee0, server 0x10018bd2

		// Sends a packet with the MESSAGE_ flags (the flags go into the
		// top 2 bits of the id byte). FALSE if pConn is NULL; TRUE without
		// a send if the connection is in trouble (ConnTroubleCount2).
		BOOL			SendPacket(CPacket *pPacket, CBaseConn *pConn, DDWORD flags);	// Client 0x43cf10, server 0x10018bfd
		BOOL			SendPacketFlags(CPacket *pPacket, CBaseConn *pConn, DDWORD flags)	// the old name of SendPacket (c_net.cpp)
						{
							return SendPacket(pPacket, pConn, flags);
						}

		// Out of line (Client 0x43cf90, 0x43cfa0; server 0x10018c5b, 0x10018c5f).
		void			StartGettingPackets();
		void			EndGettingPackets();

		// TRUE if it put a packet into pPacket. An int: the callers test
		// eax.
		int				GetPacket(CPacket *pPacket);				// Client 0x43cfb0, server 0x10018c63

		// Called by the drivers.
		BOOL			NewConnectionNotify(CBaseConn *pConn);		// Client 0x43d550 ("NewConnectionNotify"); BOOL: Client 0x41f494 tests eax
		void			DisconnectNotify(CBaseConn *pConn);			// Client 0x43d770 ("DisconnectNotify")

		// The internal functions (names ours, or from LithTech 3.x).
		void			ResendQueue(CBaseConn *pConn);				// Client 0x43d1e0, server 0x10018ddc
		BOOL			LagOrSend(CPacket *pPacket, CBaseConn *pConn, DBYTE packetID);	// Client 0x43d230, server 0x10018e21
		void			IncRecvCounter(CBaseConn *pConn, DDWORD packetLen);	// Client 0x43d4b0, server 0x10018ed2
		void			IncSendCounter(CBaseConn *pConn, DDWORD packetLen);	// Client 0x43d4f0, server 0x10018f01
		void			NextRecvID(CBaseConn *pConn);				// Client 0x43d530, server 0x10018f2e
		BOOL			ReallySendPacket(CPacket *pPacket, CBaseConn *pConn);	// Client 0x43d8a0, server 0x1001906b
		BOOL			HandleReceivedPacket(CPacket *pPacket, CBaseConn *pConn, BOOL bMaybeDrop);	// Client 0x43dd20, server 0x100193f2
		BOOL			HandleInternalPacket(CBaseConn *pConn, CPacket *pPacket);	// Client 0x43e050, server 0x1001968f
		BOOL			HandleSpecialPacket(CBaseConn *pConn, CPacket *pPacket);	// Client 0x43e600, server 0x10019aac (returns FALSE)
		void			WriteAck(CBaseConn *pConn, CPacket *pPacket);	// Client 0x43c910, server 0x100189b4
		void			RemoveQueueUpTo(CNetQueue *pQueue, DDWORD packetID);	// Client 0x43e610, server 0x10019ab1
		void			InsertQueueSorted(CNetQueue *pQueue, CNetQueueNode *pNode);	// Client 0x43e690, server 0x10019af7
		void			FreeQueueNode(CNetQueueNode *pNode);		// Client 0x43e720, server 0x10019b4f
		CNetQueueNode*	FindQueuedPacket(CNetQueue *pQueue, DDWORD packetID);	// Client 0x43e7d0, server 0x10019bb4
		CNetQueueNode*	AllocQueueNode(int dataLen);				// Client 0x43e810, server 0x10019be2
		void			TermQueue(CNetQueue *pQueue);				// Client 0x43e8d0, server 0x10019c53
		void			MakeGroupPacket(CPacketRef &groupPacket);	// Client 0x43e940, server 0x10019caa
		void			AddToGroup(CPacket *pGroup, CPacket *pPacket);	// Client 0x43eac0, server 0x10019ce6
		void			AddRawToGroup(CPacket *pGroup, void *pData, DDWORD dataLen);	// Client 0x43eae0, server 0x10019cfe
		void			SetGuid(DGUID *pGuid);						// Client 0x43eba0, server 0x10019d1e
		DGUID*			GetGuid()	{return &m_Guid;}			// the 3.x GetAppGuid (Client 0x410165 inline)
		void			NetDebugOut(int debugLevel, char *pMsg, ...);	// Client 0x43ec30, server 0x10019d4d
		void			NetDebugOut2(CBaseConn *pConn, int debugLevel, char *pMsg, ...);	// Client 0x43eca0, server 0x10019da1

		// The 3.x name (CServerMgr::TransferNetDriver). Inline.
		void			SetMainDriver(CBaseDriver *pDriver)	{m_pMainDriver = pDriver;}

	public:

		DDWORD			m_Flags;			// +0x00 NETMGR_ (Client 0x43cf90; 0x43c19a constructor)
		ObjectBank<LatentPacket>	m_LatentPacketBank;	// +0x04 0x68 bytes, cache 0x20 (Client 0x43c0fd sb_Init); the StructBank free list is +0x1c (Client 0x43c5b0); +0x20 the NullCS
		CMoArray<CBaseConn*>	m_Connections;	// +0x24 (Client 0x43c4f0 Update, 0x43d559 NewConnectionNotify)
		CMoArray<CBaseDriver*>	m_Drivers;		// +0x30 (Client 0x43c2d4 TermDrivers)
		char			m_Name[100];		// +0x3c (Client 0x43c207 Init: strncpy 0x64)
		CNetHandler		*m_pHandler;		// +0xa0 (Client 0x43d63b NewConnectionNotify)
		CNetQueue		m_QueueA4;			// +0xa4 the free queue nodes, small to large (Client 0x43e720 FreeQueueNode, 0x43e810 AllocQueueNode)
		char			*m_pTraceName;		// +0xac "" after Init (Client 0x43c22c), the Update argument (Client 0x43c4cc)
		float			m_FrameTime;		// +0xb0 the Update time delta, 0.001..0.3 (Client 0x43c4f7)
		DDWORD			m_nQueuedBytes;		// +0xb4 the bytes in the queues (Client 0x43e903 TermQueue)
		DDWORD			m_UnknownB8;		// +0xb8 the dropped packets (DropRate, Client 0x43dd9a); zero after Init (Client 0x43c222)
		float			m_LastTime;			// +0xbc (Client 0x43c243 Init, 0x43c4f1 Update)
		DGUID			m_Guid;				// +0xc0 (Client 0x43c16d constructor; server 0x10018446 memset 0x10)
		CBaseDriver		*m_pMainDriver;		// +0xd0 the selected driver (Client 0x43c3bc SelectService)
	};

	typedef char __check_CNetMgr[(sizeof(CNetMgr) == 0xd4) ? 1 : -1];


	// The checksum of a packet: the sum of its words, then of its last
	// byte. netmgr.cpp: Client 0x43bec0, server 0x10018251 (name ours;
	// game_serialize.cpp also calls it).
	D_WORD	net_Checksum(DBYTE *pData, D_WORD len);


#endif  // __NETMGR_H__
