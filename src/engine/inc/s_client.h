//------------------------------------------------------------------
//
//	FILE	  : s_client.h
//
//	PURPOSE	  : Client: the server's record of a connected client
//              (s_client.cpp). ClientRef: a client that was in the
//              world before a level change. ObjInfo: what one client
//              knows about one object.
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (server/src/s_client.h). The layout is from the retail
//              code (the proof is at each field). HCLIENT is a Client*.
//
//------------------------------------------------------------------

#ifndef __S_CLIENT_H__
#define __S_CLIENT_H__


	#include "bdefs.h"
	#include "packet.h"


	class CServerMgr;
	class CBaseConn;
	class HHashTable;


	// Client::m_State. The new client is CLIENT_WAITINGTOENTERWORLD
	// (server 0x1001b946). Server 0x1001e084 sends only to clients
	// that are CLIENT_INWORLD.
	#define CLIENT_CONNECTED			0
	#define CLIENT_WAITINGTOENTERWORLD	1
	#define CLIENT_PUTTINGINWORLD		2
	#define CLIENT_INWORLD				3


	// Client::m_ClientFlags. GetClientInfoFlags (server 0x100241b0)
	// gives CFLAG_LOCAL, CFLAG_TAGGED, 0x4, 0x8 and 0x10 to the game.
	#define CFLAG_WANTALLFILES		(1<<0)
	#define CFLAG_LOCAL				(1<<1)	// A local connection (server 0x1001b91b; CServerMgr::m_InternalFlags gets bit 1 too).
	#define CFLAG_FULLRES			(1<<2)	// (server 0x1002418a SetClientInfoFlags)
	#define CFLAG_SENDCOBJROTATION	(1<<3)	// (server 0x1002419a; set for each new client: 0x1001b93b)
	#define CFLAG_SENDSKYDEF		(1<<4)	// (server 0x100241a8)
	#define CFLAG_TAGGED			(1<<6)	// (server 0x100241cb GetClientInfoFlags)


	// ObjInfo: Client::m_ObjInfos has one for each object ID
	// (CServerMgr::m_nObjInfos of them, 4 bytes each: server 0x1001ba5d).
	#define OBJINFOSOUNDF_CLIENTDONE	(1<<0)	// The sound track is done on this client.

	struct ObjInfo
	{
		D_WORD		m_ChangeFlags;		// +0x00
		DBYTE		m_nSoundFlags;		// +0x02 OBJINFOSOUNDF_ (server 0x1001c017)
		DBYTE		m_Unknown_0x03;		// +0x03 not known
	};

	typedef char __check_ObjInfo[(sizeof(ObjInfo) == 0x4) ? 1 : -1];


	// One of the four packet slots in Client (+0x2c). The constructor
	// of Client clears the four packet pointers (server 0x1001be10).
	// The new client gives each slot a new packet, a time (two values)
	// and 0 or 0x80 in m_Flags (server 0x1001b991..0x1001b9e7).
	struct ClientPacketSlot
	{
		CPacketRef	m_pPacket;			// +0x00 (server 0x1001b9b2: the CPacketRef assignment)
		float		m_Time;				// +0x04 (server 0x1001b9e4)
		DDWORD		m_Flags;			// +0x08 (server 0x1001b9ca)
	};

	typedef char __check_ClientPacketSlot[(sizeof(ClientPacketSlot) == 0xc) ? 1 : -1];


	// 0x2d8 bytes: sm_OnNewConnection allocates 0x2d8 bytes, calls the
	// constructor (server 0x1001be05) and then clears 0x2d8 bytes
	// (server 0x1001b8eb). Client.exe: Client 0x443530.
	struct Client
	{
		DLink			m_Link;				// +0x00 in CServerMgr::m_Clients, m_pData = this (server 0x1001ba3d)
		DDWORD			m_Unknown_0x0c[2];	// +0x0c not known
		DBYTE			m_Unknown_0x14[0x10];	// +0x14 an object with a constructor (server 0x100135c3) and a float at +0x8 (server 0x100135db, 10.0 at 0x1001b936)
		float			m_Unknown_0x24;		// +0x24 35.0 at the start (server 0x1001ba96)
		DDWORD			m_Unknown_0x28;		// +0x28 not known
		ClientPacketSlot	m_PacketSlots[2][2];	// +0x2c (server 0x1001b99d)
		DLink			m_AttachmentLink;	// +0x5c in the parent's m_Attachments, m_pData = this (server 0x1001bec2 AttachClient, 0x1001b964)
		Client			*m_pAttachmentParent;	// +0x68 (server 0x1001bec6 AttachClient, 0x1001bf37 DetachClient)
		DVector			m_ViewPos;			// +0x6c (server 0x10024264 SetClientViewPos)
		DLink			m_Attachments;		// +0x78 the attached clients (server 0x1001bf9b)
		void			*m_hFTServ;			// +0x84 the file transfer server (server 0x1001ba2c, 0x1001c0ac)
		ObjInfo			*m_ObjInfos;		// +0x88 dalloc (server 0x1001ba66, 0x1001c0db)
		DDWORD			m_Unknown_0x8c;		// +0x8c not known
		void			*m_pUnknown_0x90;	// +0x90 dfree in sm_FreeClient (server 0x1001c0e6)
		DDWORD			m_Unknown_0x94;		// +0x94 not known
		void			*m_pUnknown_0x98;	// +0x98 dfree in sm_FreeClient (server 0x1001c0f1)
		DBYTE			m_Unknown_0x9c[0x208];	// +0x9c not known
		LTObject		*m_pObject;			// +0x2a4 the client's object (server 0x1001bedb, 0x1001bf4e)
		void			*m_pUserData;		// +0x2a8 (server 0x100241f4 SetClientUserData)
		D_WORD			m_ClientID;			// +0x2ac unique, below 30000 (server 0x1001bad8, 0x10024140 GetClientID)
		D_WORD			m_Unknown_0x2ae;	// +0x2ae 0xFFFF at the start (server 0x1001ba7e)
		DDWORD			m_State;			// +0x2b0 CLIENT_ (server 0x1001b946, 0x1001e084)
		DDWORD			m_Unknown_0x2b4;	// +0x2b4 not known
		DDWORD			m_ClientFlags;		// +0x2b8 CFLAG_ (server 0x1002416e, 0x100241bb)
		char			*m_pName;			// +0x2bc dalloc (server 0x1001b951, 0x10024159 GetClientName)
		CBaseConn		*m_ConnectionID;	// +0x2c0 the net connection (server 0x1001ba8a)
		DList			m_Messages;			// +0x2c4 nodes of the messages to send (server 0x1001e0bb, 0x1001c0b7)
		HHashTable		*m_hFileIDTable;	// +0x2d4 FileIDInfo of the files that the client has (server 0x1001bae4, 0x1001c107)
	};

	typedef char __check_Client[(sizeof(Client) == 0x2d8) ? 1 : -1];


	// A client that was in the world (CServerMgr::m_ClientReferences).
	// The size is not fixed: the name follows.
	struct ClientRef
	{
		DLink			m_Link;				// +0x00 (server 0x100240c7 GetNextClientRef)
		DDWORD			m_ClientFlags;		// +0x0c CFLAG_ (server 0x100240e3 GetClientRefInfoFlags)
		D_WORD			m_ObjectID;			// +0x10 (server 0x10024121 GetClientRefObject)
		char			m_ClientName[1];	// +0x12 (server 0x10024103 GetClientRefName)
	};


#endif  // __S_CLIENT_H__
