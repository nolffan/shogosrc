//------------------------------------------------------------------
//
//	FILE	  : clientshell.h
//
//	PURPOSE	  : CClientShell: the connection of the client to one
//              server, local or remote (clientshell.cpp, Client
//              0x40ff30..0x4111ea; shellnet.cpp has its packet
//              handlers). For a local game it makes the server manager
//              (CClientShell::CreateServerMgr).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (client/src/clientshell.h, kernel/net/src/netmgr.h)
//              where the use agrees. The layout is from the retail code
//              (the proof is at each field). 0xb4 bytes (Client
//              0x40de61 CClientMgr::StartShell).
//
//------------------------------------------------------------------

#ifndef __CLIENTSHELL_H__
#define __CLIENTSHELL_H__


	#include "bdefs.h"


	class CClientMgr;
	class CServerMgr;
	class CBaseConn;
	class CPacket;
	class HHashTable;
	class WorldData;			// de_world.h
	class MainWorld;			// de_world.h


	// ---------------------------------------------------------------- //
	// CNetHandler: the receiver of the connection events of CNetMgr.
	// CClientShell (vtable Client 0x47b670) and CServerMgr (Client
	// 0x47b690) derive from it. Its own vtable: Client 0x47b680 (the
	// destructor 0x40fd80, then three _purecall). netmgr.h defines it.
	// ---------------------------------------------------------------- //

	#include "netmgr.h"


	// ---------------------------------------------------------------- //
	// CClientShell.
	// ---------------------------------------------------------------- //

	class CClientShell : public CNetHandler
	{
	public:

		// The client object (name ours; ClientDE::GetClientObject,
		// Client 0x4090df). Client 0x459910.
		LTObject*		GetClientObject();

		// shellnet.cpp: reads the packets from the server and calls
		// g_ShellHandlers (Client 0x459710); sends CMSG_GOODBYE
		// (Client 0x459800).
		DRESULT			ProcessPackets();
		void			SendGoodbye();

		// Loads the world of the SMSG_LOADWORLD packet (name ours;
		// thiscall, `ret 8`). Client 0x410690.
		DRESULT			DoLoadWorld(CPacket *pPacket, DBOOL bLocal);
		// The saved sound info of a file ID (the 3.x name; `ret 4`).
		// Client 0x4110a0.
		struct FileIDInfo*	GetClientFileIDInfo(D_WORD wFileID);


		// 16 bytes that the constructor makes from a table (Client
		// 0x40fcf3 .. 0x40fd18).
		DBYTE			m_Unknown_0x04[16];		// +0x04
		DDWORD			m_Unknown_0x14;			// +0x14 (Client 0x40fcea constructor)
		DLink			m_List_0x18;			// +0x18 (Client 0x40fce2 constructor)

		// The game time: Update sets m_FrameTime = m_GameTime -
		// m_LastGameTime, then m_LastGameTime = m_GameTime (Client
		// 0x410424 .. 0x410430).
		float			m_LastGameTime;			// +0x24 (Client 0x40fcb4 constructor)
		float			m_GameTime;				// +0x28 (Client 0x408fff clientde_impl)
		float			m_FrameTime;			// +0x2c (Client 0x4103e1 Update, 0x401c00)

		DDWORD			m_Unknown_0x30[4];		// +0x30 not known

		// The net driver of the connection (CNetMgr gives it: Client
		// 0x41003a StartupLocal; 0x40ff20 sets it).
		void			*m_pDriver;				// +0x40 (Client 0x40fcc9 constructor, 0x40fe58)
		// The connection to the server (NewConnectionNotify sets it).
		CBaseConn		*m_pServerConn;			// +0x44 (Client 0x455c00, 0x4105d0 SendToServer, 0x40fe0b)
		D_WORD			m_ClientID;				// +0x48 0xffff at the start (Client 0x40fc91 constructor)
		D_WORD			m_Unknown_0x4a;			// +0x4a
		DDWORD			m_bLocal;				// +0x4c TRUE for a local game (Client 0x40fffa StartupLocal)

		// The server manager of a local game (CreateServerMgr allocates
		// 0x820 bytes: Client 0x410088).
		CServerMgr		*m_pServerMgr;			// +0x50 (Client 0x41014d CreateServerMgr, 0x40fe2d)

		// Two objects with a vtable (Release at +0x04: Client 0x40fece).
		void			*m_Unknown_0x54[2];		// +0x54 (Client 0x40fd22 constructor)
		// Two 0x814-byte records (Client 0x40fed3 .. 0x40ff09).
		void			*m_Unknown_0x5c[2];		// +0x5c (Client 0x40fd25 constructor)

		CheapDLink		m_List_0x64;			// +0x64 a list head (Client 0x40fcd5 constructor)
		DDWORD			m_Unknown_0x6c;			// +0x6c not known
		CheapDLink		m_List_0x70;			// +0x70 a list head (Client 0x40fcdd constructor)
		DDWORD			m_Unknown_0x78;			// +0x78 not known
		DDWORD			m_Unknown_0x7c;			// +0x7c 1 when connected (Client 0x455c08)
		DDWORD			m_Unknown_0x80[3];		// +0x80 not known
		D_WORD			m_Unknown_0x8c;			// +0x8c 0xffff (Client 0x40fc95 constructor, 0x40fe5c)
		D_WORD			m_Unknown_0x8e;			// +0x8e
		DDWORD			m_Unknown_0x90;			// +0x90 (Client 0x40fca5 constructor)

		// The world of the server (+0x04: the WorldBsp; Client 0x404813,
		// 0x4119f7).
		MainWorld		*m_pWorld;				// +0x94 (Client 0x40fcc0 constructor; a MainWorld:
												//       ClientDE GetPolyTextureFlags Client 0x405295 reads +0xa4)
		DDWORD			m_Unknown_0x98;			// +0x98 (Client 0x40fcba constructor)

		CClientMgr		*m_pClientMgr;			// +0x9c (Client 0x40fda7 Init)
		DDWORD			m_Unknown_0xa0;			// +0xa0 (Client 0x40fcab constructor, 0x40ea83)
		DDWORD			m_Unknown_0xa4;			// +0xa4 (Client 0x40fccc constructor)
		// The type of the start request (StartGameRequest::m_Type:
		// Client 0x40de8b StartShell).
		DDWORD			m_StartType;			// +0xa8
		DDWORD			m_Unknown_0xac;			// +0xac (Client 0x40fced constructor, 0x4104d5 Update)
		// A hash table (100 entries, HASH_2BYTENUMBER: Client 0x40fdc8).
		HHashTable		*m_hTable_0xb0;			// +0xb0 (Client 0x40fdd0 Init, 0x40feaf Term)

	public:

		// Client 0x40fc80 (the constructor).
		CClientShell();
		// Client 0x40fd60 (calls Term).
		virtual			~CClientShell();

		// Client 0x40fda0.
		int				Init(CClientMgr *pClientMgr);
		// Client 0x40fde0.
		void			Term();
		// Client 0x40ff20.
		DRESULT			SetDriver(void *pDriver);
		// Client 0x40ff30.
		DRESULT			StartupLocal(void *pRequest, int bHost, void *pDriver);
		// Client 0x410080.
		DRESULT			CreateServerMgr();
		// Client 0x4102a0.
		DRESULT			Update();
		// Client 0x4105d0.
		void			SendToServer(CPacket *pPacket);
		// Sends a console command to the server (name ours, from 3.x).
		// Client 0x410570.
		void			SendCommandToServer(char *pCommand);
		// Binds / unbinds the world to the renderer (the 3.x names;
		// CClientMgr::BindClientShellWorlds calls them, Client 0x40e58a).
		// BindWorlds returns a 32-bit value (Client 0x410e9d `mov eax,1`).
		BOOL			BindWorlds();						// Client 0x410e40
		void			UnbindWorlds();						// Client 0x410eb0
		// Removes the server objects (the 3.x name). Client 0x4105f0.
		void			RemoveAllObjects();
		// Tells the client shell DLL that the world closes (the 3.x
		// name). Client 0x410d00.
		void			NotifyWorldClosing();
		// Takes the objects out of the worlds and deletes the worlds
		// (the 3.x name). Client 0x410d30.
		void			CloseWorlds();

		virtual int		NewConnectionNotify(CBaseConn *id, int bIsLocal);
		virtual void	DisconnectNotify(CBaseConn *id);	// one argument: `ret 4` at Client 0x455c10
		virtual void	HandleUnknownPacket(CPacket *pPacket, DBYTE senderAddr[4], D_WORD senderPort);
	};

	typedef char __check_CClientShell[(sizeof(CClientShell) == 0xb4) ? 1 : -1];


	// The current client shell. Init sets it, Term clears it (Client
	// 0x40fdc2, 0x40ff14). Client 0x48a8a0.
	extern CClientShell *g_pCurClientShell;

	// The main world of the local server. The client takes it over (it
	// does not load the world again). sm_ConnectClientToWorld sets it
	// for a local client (Client 0x444405). Client 0x48a89c (name ours).
	class MainWorld;
	extern MainWorld *g_pServerMainWorld;


	// clientshell.cpp. Client 0x410ce0 (the 3.x name).
	void cs_UnloadWorld(CClientShell *pShell);

	// The functions that the local server calls (clientshell.cpp; the
	// 3.x clienthack_ functions, names ours where 3.x has none).
	class Model;
	void clienthack_PreLoadWorld(char *pWorldName);			// Client 0x410f00
	void clienthack_UnloadWorld();							// Client 0x410f30
	DDWORD cm_GetUnknown_0xd28();							// Client 0x410f50
	void clienthack_InheritModel(Model *pModel);			// Client 0x410f60
	void cm_LoadWorldHook(int percent);						// Client 0x411040
	void cm_TouchClientModels();							// Client 0x411060


#endif  // __CLIENTSHELL_H__
