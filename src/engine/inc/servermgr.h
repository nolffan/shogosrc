//------------------------------------------------------------------
//
//	FILE	  : servermgr.h
//
//	PURPOSE	  : CServerMgr: the server (servermgr.cpp). server.dll
//              makes one in CreateServer; Client.exe makes one in
//              CClientShell::CreateServerMgr (Client 0x410080). Both
//              copies have the same layout.
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (server/src/servermgr.h); the member order is almost
//              the same. The layout is from the retail code (the proof
//              is at each field: a server.dll address, the Client.exe
//              copy is at the same offset).
//
//------------------------------------------------------------------

#ifndef __SERVERMGR_H__
#define __SERVERMGR_H__


	#include "bdefs.h"
	#include "dlink.h"
	#include "dstream.h"
	#include "server_de.h"
	#include "servershell_de.h"
	#include "server_interface.h"
	#include "struct_bank.h"
	#include "object_bank.h"
	#include "StringHolder.h"
	#include "MemoryIO.h"
	#include "Dynarray.h"
	#include "netmgr.h"			// CNetMgr.
	#include "console.h"		// ConsoleState.
	#include "motion.h"			// MotionInfo.
	#include "classmgr.h"		// CClassMgr.
	#include "de_objects.h"		// LTObject, SObjData.
	#include "objectmgr.h"		// ObjectMgr.
	#include "filemgr.h"		// ServerFileMgr, UsedFile.


#ifdef LITHTECH_MODERN
// M-23 (docs/MODERN.md): the flag of CServerMgr::Update for an extra tick of
// a cutscene that the player skips, and the game time of that tick.
#define UPDATEFLAG_FASTFORWARD	2
#define FASTFORWARD_TICKTIME	0.03f
#define FASTFORWARD_MAXTICKS	50
#endif

	class CServerMgr;
	class MainWorld;			// de_mainworld.cpp.
	class SMoveAbstract;		// smoveabstract.cpp.
	class CollisionInfo;
	class CCompressTable;
	class CMessageObjectHelper;
	class HHashTable;
	struct Client;
	struct UsedFile;


	// The base of CServerMgr and CClientShell (clientshell.h has the
	// same class behind the same guard). Vtables: CNetHandler Client
	// 0x47b680 / server 0x10042640, CServerMgr Client 0x47b690 /
	// server 0x10042630. DisconnectNotify has ONE argument: `ret 4` in
	// server 0x1001d993 and Client 0x455c4a.
	// CNetHandler (the base class) is in netmgr.h.
	#include "netmgr.h"


	#define MAX_ERRORSTRING_LEN		300		// sm_SetupError formats 0x12c chars (server 0x10027df2).
	#define MAX_SKYOBJECTS			30		// Init sets 0x3c bytes of m_SkyObjects to 0xFF (server 0x10025d40).


	// CServerMgr::m_ObjectMap: one record for each object ID. 8 bytes:
	// the CMoArray allocation is (n + cache) * 8 (server 0x10020ef2).
	struct LTRecord
	{
		DBYTE		m_nRecordType;		// +0x00 1 = an object (server 0x1001ee98)
		DBYTE		m_Unknown_0x01[3];	// +0x01 not known
		void		*m_pRecordData;		// +0x04 (server 0x1001eea3)
	};

	typedef char __check_LTRecord[(sizeof(LTRecord) == 0x8) ? 1 : -1];


	// One property of the object that the server makes now (a list:
	// CServerMgr::m_pCurProps; the NOLF name and layout). 0xc0 bytes.
	class ObjectProp
	{
	public:
		DDWORD		m_Type;				// +0x00 PT_ (si_GetPropString server 0x10023626)
		char		m_Name[0x50];		// +0x04 (si_FindProp server 0x1002365c)
		ObjectProp	*m_pNext;			// +0x54 (si_FindProp server 0x1002366b)
		union								// +0x58
		{
			char	m_String[0x68];
			float	m_Float;
			DBOOL	m_Bool;
			float	m_Vec[3];			// also the euler angles of PT_ROTATION
		};
	};

	typedef char __check_ObjectProp[(sizeof(ObjectProp) == 0xc0) ? 1 : -1];


	// The sky definition is SkyDef (basetypes_de.h, 0x30 bytes). Init
	// sets m_Min to -10 and m_Max to 10, the view box to 0 (server
	// 0x10025ed5..0x10025f47).


	// The server. 0x820 bytes: CreateServer allocates 0x820 bytes
	// (server 0x10020c28, Client 0x410088).
	//
	// The vtable (server 0x10042630, Client 0x47b690): the CNetHandler
	// functions. Server 0x10042640 / Client 0x47b680 is the
	// vtable of CNetHandler, which the constructor sets first. The three
	// functions are at the start of a file after s_concommand.cpp
	// (probably s_net.cpp, as in LithTech 3.x).
	//   0 scalar deleting destructor  server 0x10020db8
	//   1 NewConnectionNotify         server 0x1001d973
	//   2 DisconnectNotify            server 0x1001d993
	//   3 HandleUnknownPacket         server 0x1001d9ab
	class CServerMgr : public CNetHandler
	{
	public:

		// The constructor is inline: server 0x10020c96 (an out of line
		// copy in the object of CreateServer), Client 0x4100a2 (inline
		// in CClientShell::CreateServerMgr). It has no code of its own:
		// all of it is the constructors of the members.
							CServerMgr() {}

		// Server 0x10020dd4 (inline, like the constructor).
							~CServerMgr() {Term();}

		BOOL				Init();				// Server 0x10025c89, Client 0x451fd0 (32-bit: CreateServer 0x10020c52 `test eax,eax`).
		void				Term();				// Server 0x100260a2, Client 0x452410.

		// Sets g_pServerMgr and g_pClassMgr (server 0x10026d1a,
		// Client 0x4532b0). Init, Term and Update call it first.
		void				SetupGlobals();

		// Server 0x100269b7, Client 0x452ef0. The time is in seconds
		// (ServerInterface::Update gives timeGetTime()/1000).
		BOOL				Update(long flags, float curTime);

		BOOL				AddResources(char **pResources, DDWORD nResources);	// Server 0x100263be.
		void				SetGameInfo(void *pData, DDWORD dataLen);			// Server 0x10026432.
		int					GetNumClients();									// Server 0x10026474.
		BOOL				GetClientName(int index, char *pName, int maxChars);	// BOOL: `push 1; pop eax` (server 0x100264b5).	// Server 0x1002647b.
		BOOL				GetClientInfo(int index, ClientInfo *pInfo);		// Server 0x100264c0.
		BOOL				BootClient(DDWORD dwClientID);						// Server 0x1002652d.

		int					GetErrorCode();						// Server 0x10026d2d.
		void				GetErrorString(char *pStr, int maxLen);	// Server 0x10026d31.

		DRESULT				LoadWorld(DStream *pStream, char *pWorldName);	// Server 0x10026d48.
		DRESULT				DoStartWorld(char *pWorldName, DDWORD flags, float curTime);	// Server 0x100275ae.
		DRESULT				DoRunWorld();			// Server 0x10027830, Client 0x4540d0 (the NOLF name; ServerDE::RunWorld).

		// A packet with one reference, for a new message (packet_Get,
		// AddRef; m_Msg.m_pObjectIO = m_pMessageHelper). Server 0x10028555,
		// Client 0x455460. The ServerDE StartMessage functions call it
		// (server 0x10021d29). Name ours.
		CPacket*			CreatePacket();

		// Plays a sound for the game (FALSE on an error). Server
		// 0x10027a45, Client 0x454390. ServerDE::PlaySound calls it
		// (server 0x1002444c).
		DBOOL				PlaySound(PlaySoundInfo *pPlaySoundInfo);

		// More functions of servermgr.cpp (names from 3.x or ours).
		BOOL				Listen(char *pDriverInfo, char *pListenInfo);			// Client 0x452790 only (3.x name).
		BOOL				TransferNetDriver(CBaseDriver *pDriver);	// Client 0x4527e0 only (3.x name).
		CBaseDriver*		GetLocalDriver();					// Client 0x454310 only (3.x name).
		void				ResizeUpdateInfos(DDWORD nAllocatedIDs);	// Server 0x10026e2c, Client 0x453410.
		void				UpdateObjects();					// Server 0x100265c2, Client 0x452a90.
		void				UpdateSounds(float frameTime);		// Server 0x100268e2, Client 0x452e20.
		void				RemoveSounds();						// Server 0x1002691c, Client 0x452e60.
		void				DoEndWorld(BOOL bKeepGeometryAround);	// Server 0x100278ae, Client 0x454160.
		void				SendCommandChanges(struct Client *pClient, DBYTE *pCommands, int nCommands);	// Server 0x100279d6, Client 0x4542b0.
		void				InternalGetClientName(struct Client *pClient, char *pName, int maxLen);	// Server 0x10027a28, Client 0x454310.
		class CSoundData*	FindSoundData(struct UsedFile *pFile);	// Server 0x10027bfd, Client 0x4545c0.
		class CSoundData*	GetSoundData(struct UsedFile *pFile);	// Server 0x10027c1f, Client 0x4545f0.
		void				UntouchAllSoundData();				// Server 0x10027e80, Client 0x454a90.
		void				SetPacketObjectIO(CPacket *pPacket);	// Server 0x100285a7, Client 0x4554b0 (s_net.cpp calls it).

	// CNetHandler.
		virtual int			NewConnectionNotify(CBaseConn *id, int bIsLocal);	// Server 0x1001d973 (returns 1).
		virtual void		DisconnectNotify(CBaseConn *id);					// Server 0x1001d993.
		virtual void		HandleUnknownPacket(CPacket *pPacket, DBYTE senderAddr[4], D_WORD senderPort);	// Server 0x1001d9ab: to m_pServerAppHandler->ProcessPacket.

	public:

		// The sounds.
		StructBank			m_SoundDataBank;		// +0x004 0x18 bytes (server 0x10025e2b Init)
		StructBank			m_SoundTrackBank;		// +0x020 0x58 bytes (server 0x10025e38 Init, 0x10026982 frees to it)
		DList				m_SoundDataList;		// +0x03c (server 0x10025eb7 Init)
		DList				m_SoundTrackList;		// +0x04c (server 0x100268e2, 0x1002691c)

		// The last error.
		int					m_LastErrorCode;		// +0x05c (server 0x10026d2d GetErrorCode, 0x10027e04 sm_SetupError)
		char				m_ErrorString[MAX_ERRORSTRING_LEN+1];	// +0x060 (server 0x10026d35 GetErrorString)

		DDWORD				m_State;				// +0x190 1 after Init (server 0x10025d73; 0x10026ab2 Update)
		DDWORD				m_ServerFlags;			// +0x194 SS_ (server 0x10023c81 SetServerFlags)
		DDWORD				m_InternalFlags;		// +0x198 bit 1: a local client (server 0x1001b922), bits 2..4 (server 0x10023c59 GetServerFlags, 0x10026bb0 Update)

		MainWorld			*m_pWorldData;			// +0x19c the world (21 functions; server 0x10026179 Term frees it, 0x1001d950 IntersectSegment)
		DDWORD				m_Unknown_0x1a0;		// +0x1a0 (server 0x1001eeb4: with m_pWorldData)
		DDWORD				m_Unknown_0x1a4;		// +0x1a4 (server 0x10025ef3 Init)

		// Physics.
		MotionInfo			m_MotionInfo;			// +0x1a8 (server 0x10020ca5 the constructor)
		SMoveAbstract		*m_MoveAbstract;		// +0x1e8 8 bytes, vtable 0x10042920 (server 0x10025d02 Init, 0x10026292 Term)
		CollisionInfo		*m_pCollisionInfo;		// +0x1ec (server 0x1002608e Init, 0x1002434d)

		// The time.
		float				m_FrameTime;			// +0x1f0 (server 0x10023c4c GetFrameTime, 0x10026b9c Update)
		float				m_LastServerFPS;		// +0x1f4 the ServerFPS of the last update (server 0x10026adb Update)
		float				m_TimeOffset;			// +0x1f8 added to the time (server 0x10026a35 Update)
		float				m_TargetTimeBase;		// +0x1fc (server 0x10026afe Update)
		float				m_TargetTime;			// +0x200 base + steps / ServerFPS (server 0x10026b45 Update)
		DDWORD				m_nTargetTimeSteps;		// +0x204 (server 0x10026c77 Update)
		float				m_GameTimeBase;			// +0x208 the game time at the last FPS change (server 0x10026af2 Update)
		float				m_GameTime;				// +0x20c (server 0x10023c40 GetTime, 0x10026bae Update)
		DDWORD				m_FrameCode;			// +0x210 +1 each frame (server 0x10026c58 Update)
		float				m_TrueFrameTime;		// +0x214 (server 0x10026a48 Update)
		float				m_TrueLastTime;			// +0x218 (server 0x10026a4e Update, 0x10022445 LoadWorld)
		DDWORD				m_Unknown_0x21c;		// +0x21c a frame count (server 0x10026c17 Update)

		// The network. The CNetMgr constructor is at server 0x1001840b.
		CNetMgr				m_NetMgr;				// +0x220 (server 0x10020cc8, 0x10025cdf Init; +0x2c0 is its handler: 0x10025ce5)
		DList				m_Clients;				// +0x2f4 Client::m_Link (server 0x1002407e GetNextClient, 0x1001ba55)

		CMemoryIO			m_MemoryIO;				// +0x304 cache size 5000 (server 0x10020cda, 0x10025d89 Init)
		DDWORD				m_Unknown_0x324;		// +0x324 (server 0x10025da9 Init)
		DDWORD				m_Unknown_0x328;		// +0x328 (server 0x10025da2 Init)
		CMessageObjectHelper	*m_pMessageHelper;	// +0x32c 8 bytes, vtable 0x10042954 (server 0x10025cc5 Init, 0x10026323 Term)

		// The packet compression tables: Net_G.tbl and Net_UG.tbl
		// (server 0x10048eac; Init 0x10025ffb..0x10026088).
		DStream				*m_pCompressStreams[2];	// +0x330 (server 0x10026016 Init, 0x100262d5 Term: Release)
		CCompressTable		*m_pCompressTables[2];	// +0x338 0x814 bytes (server 0x10026037 Init, 0x100269cc Update)
		DStream				*m_pUnknownStream;		// +0x340 (server 0x10025f0d Init, 0x1002630c Term: Release)

		CClassMgr			m_ClassMgr;				// +0x344 (server 0x10020ce5, 0x10025fe6 Init; 0x10020970 m_ClassMgr.m_pServerShell)
		DDWORD				m_Unknown_0x378;		// +0x378 (server 0x10025d2e Init)
		DLink				m_RemovedObjectHead;	// +0x37c (server 0x10025d08 Init)

		StructBank			m_InterLinkBank;		// +0x388 0x14 bytes (server 0x10025df7 Init; 0x10011033 frees to it)
		StructBank			m_MessageNodeBank;		// +0x3a4 0x18 bytes (server 0x10025e1e Init, 0x1001e08d)
		StructBank			m_PropBank;				// +0x3c0 0xc0 bytes, GenericProp (server 0x10025e4b Init, 0x10023bb7)
		StructBank			m_FileIDInfoBank;		// +0x3dc 0xa bytes (server 0x10025e5e Init, 0x1001c137)

		// The objects.
		DDWORD				m_nObjInfos;			// +0x3f8 200 after Init (server 0x10025d57; 0x1001ba5b)
		DDWORD				m_nAllocatedIDs;		// +0x3fc (server 0x10025d61 Init, 0x1002615e Term)
		HHashTable			*m_hNameTable;			// +0x400 500 entries (server 0x10025fa5 Init, 0x10022dff FindNamedObjects)
		DLink				m_FreeIDs;				// +0x404 (server 0x10025e63 Init, 0x10026128 Term)
		DLink				m_IDs;					// +0x410 (server 0x10025e7e Init)
		DList				m_Objects;				// +0x41c SObjData::m_ListNode (server 0x10024bf4 GetNextObject, 0x10027070)
		DList				m_ClientReferences;		// +0x42c ClientRef (server 0x100240c1 GetNextClientRef)
		DDWORD				m_Unknown_0x43c;		// +0x43c (server 0x10025ecf Init)
		CMoArray<LTRecord>	m_ObjectMap;			// +0x440 (server 0x10020cf0; 0x1001ee92)
		LTObject			*m_ChangedObjectHead;	// +0x44c (server 0x1001eec4)
		DDWORD				m_Unknown_0x450;		// +0x450 (server 0x100275ae DoStartWorld)
		HHashTable			*m_hUnknownTable;		// +0x454 100 entries (server 0x10025fb0 Init, 0x1001bbe9)

		// The cache list.
		void				*m_CacheList;			// +0x458 dalloc (server 0x10026271 Term)
		DDWORD				m_CacheListSize;		// +0x45c (server 0x10026287 Term)
		DDWORD				m_CacheListAllocedSize;	// +0x460 (server 0x10026280 Term)

		// The ServerDE that the game sees (0x2b0 bytes; server
		// 0x10021382 makes it, Term calls its destructor through
		// vtable +0x80).
		ServerDE			*m_pServerDE;			// +0x464 (server 0x10025fc9 Init, 0x10001728 LoadServerBinaries)

		SkyDef				m_SkyDef;				// +0x468 (server 0x10025ed5 Init)
		D_WORD				m_SkyObjects[MAX_SKYOBJECTS];	// +0x498 0xFFFF if not used (server 0x10025d52 Init)

		StructBank			m_ObjectListBank;		// +0x4d4 8 bytes (server 0x10025dd0 Init, 0x1002221a RelinquishList)
		StructBank			m_ObjectLinkBank;		// +0x4f0 8 bytes (server 0x10025de4 Init, 0x10022202 RelinquishList)
		StructBank			m_MessageBank;			// +0x50c 0x158 bytes (server 0x10025e0b Init, 0x1001e039)
		ObjectBank<SObjData>	m_SObjBank;			// +0x528 (server 0x10020cfd, 0x10026236 Term, 0x10027083)

		ObjectMgr			m_ObjectMgr;			// +0x548 (server 0x10025c96 Init: om_Init, 0x1002627a Term; m_ObjectLists: 0x1002880a)

		CStringHolder		m_StringHolder;			// +0x760 (server 0x10020d0e; Init 0x10025ff6 SetAllocSize(300))
		ServerFileMgr		m_FileMgr;				// +0x770 (server 0x10025fd7 Init: sfm_Init, 0x100261cb Term)

		ObjectProp			*m_pCurProps;			// +0x7a8 the props of the object being made, a list (server 0x10023a9f CreateObjectProps, 0x1002364e)
		void				*m_pGameInfo;			// +0x7ac dalloc (server 0x10022b67, 0x100260c1 Term)
		DDWORD				m_GameInfoLen;			// +0x7b0 (server 0x10022b78)

		ConsoleState		m_ConsoleState;			// +0x7b4 (server 0x10025fbe Init, 0x10020683 RunConsoleString)
		DDWORD				m_Unknown_0x800[2];		// +0x800 not known

		// Demo recording (serverdemo.cpp).
		DStream				*m_pDemoStream;			// +0x808 (server 0x1001f76d, 0x1001f7dd)
		DDWORD				m_Unknown_0x80c;		// +0x80c (server 0x1001f966)
		DDWORD				m_Unknown_0x810;		// +0x810 (server 0x1001f736, 0x1001f97e)
		DDWORD				m_Unknown_0x814;		// +0x814 (server 0x1001f73c, 0x1001f978)
		float				m_Unknown_0x818;		// +0x818 (server 0x1001f9ee)

		ServerAppHandler	*m_pServerAppHandler;	// +0x81c (server 0x1002092c SetAppHandler, 0x1000ad2f dsi_PrintToConsole)
	};

	typedef char __check_CServerMgr[(sizeof(CServerMgr) == 0x820) ? 1 : -1];


	// An outgoing message (name ours). 0x158 bytes: the bank at
	// CServerMgr::m_MessageBank (server 0x1001e039). Each client that
	// gets it has a node (0x18 bytes, m_MessageNodeBank): +0x00 is the
	// link in the client's list (m_pData = the message), +0x0c the link
	// in m_Clients (m_pData = the node) (server 0x1001e094..0x1001e0d8).
	struct SMessage
	{
		// Gives back a reference; the last one frees the message
		// (Client 0x451dd0, server 0x10025a97; serverde_impl.cpp).
		void				Release();

		void				*m_pUnknown_0x0;		// +0x000 (server 0x1001e0f6)
		struct UsedFile		*m_pFile;				// +0x004 the sound file (server 0x10027bf1 PlaySound)
		PlaySoundInfo		m_PlaySoundInfo;		// +0x008 0x130 bytes (server 0x10027be6 PlaySound)
		DList				m_Clients;				// +0x138 the nodes (server 0x1001e06a)
		DDWORD				m_RefCount;				// +0x148 one for each client (server 0x1001e0d8)
		DBYTE				m_Unknown_0x14c[0xc];	// +0x14c not known
	};

	typedef char __check_SMessage[(sizeof(SMessage) == 0x158) ? 1 : -1];

	// The node of a message in a client's list (name ours; 0x18 bytes:
	// the bank at CServerMgr::m_MessageNodeBank).
	struct SMessageNode
	{
		DLink		m_ClientLink;		// +0x00 in Client::m_Messages, m_pData = the message
		DLink		m_MessageLink;		// +0x0c in SMessage::m_Clients, m_pData = this
	};


	// Client 0x48c6a8, server 0x1004e570 (servermgr.cpp by the .bss
	// order). SetupGlobals sets it; Term clears it.
	extern CServerMgr *g_pServerMgr;

	// The DLink bank of the server (the 3.x g_DLinkBank). server.dll:
	// 0x1004e550, servermgr.cpp. Client.exe: 0x48a878, clientde_impl.cpp
	// (by its static initializer, Client 0x40d910).
	extern ObjectBank<DLink> g_DLinkBank;


	// Server 0x10027de1: sets m_LastErrorCode and puts the message of
	// the code (with the arguments) in m_ErrorString (0x1000a804, max
	// 0x12c chars). For example LoadServerBinaries (server 0x100016d5):
	// sm_SetupError(pServerMgr, 0x34, "%s", "BaseClass").
	DRESULT sm_SetupError(CServerMgr *pServerMgr, int errorCode, ...);	// Returns the dsi_SetupMessage result (eax, server 0x10027df8).

	// Prints the formatted message on the console of each client.
	// Client 0x4546b0, server 0x10027cb2.
	void	sm_BroadcastPrint(char *pMsg, ...);

	// Sends the packet to the clients that can see the position.
	// Client 0x455030, server 0x10028278.
	class CPacket;
	DRESULT	sm_SendToVisibleClients(CServerMgr *pServerMgr, int packetID, CPacket *pPacket,
		BOOL bUnknown, DVector &pos, DDWORD flags);


#endif  // __SERVERMGR_H__
