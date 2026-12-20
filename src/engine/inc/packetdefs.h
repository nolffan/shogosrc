//------------------------------------------------------------------
//
//	FILE	  : packetdefs.h
//
//	PURPOSE	  : The ids of the engine packets between the client and
//              the server. Byte 0 of a CPacket (packet.h) is the id.
//
//	NOTE	  : Ours. The names are from the LithTech 3.x source
//              (shared/src/packetdefs.h, "Defines all the packets used
//              by DirectEngine", created November 1996). The numbers
//              are from the two handler tables of Shogo:
//
//              - Server to client: shellnet.cpp fills a table of 256
//                handler functions (Client 0x455c60; the table is
//                Client 0x48c6b0). Some strings in the handlers give
//                the names ("OnSkyDef", "OnPortalFlagsPacket",
//                "OnNetProtocolVersionPacket", "OnCTablePacket").
//              - Client to server: s_net.cpp fills a table of 256
//                handler functions (server 0x1001e6cd, table server
//                0x1004e0a4; Client 0x448c70, table Client 0x48c20c).
//
//              The ids that the game uses (STC_BPRINT and the game's
//              own ids) are in AppHeaders/basedefs_de.h. They travel
//              inside SMSG_MESSAGE and CMSG_MESSAGE.
//
//------------------------------------------------------------------

#ifndef __PACKETDEFS_H__
#define __PACKETDEFS_H__


	// Includes....
	#include "bdefs.h"


	// The low 6 bits of byte 0 are the packet id (Client 0x43bf39
	// `and cl,3fh`). The net manager uses the two high bits
	// (Client 0x43cf68 `and al,3fh`, then `or` with the flags).
	#define PACKETID_MASK			0x3F

	// Packet id 1 is for CNetMgr itself. Byte 1 is a sub-id
	// (Client 0x43bf41: sub-id 3). The ack packet starts with 0x41
	// (id 1 with the guaranteed bit, Client 0x43c932).
	#define PACKETID_NETMGR			1


	// ---------------------------------------------------------------- //
	// Server packets (server to client).
	// Client handler addresses are in the table at Client 0x48c6b0.
	// ---------------------------------------------------------------- //

	// This packet id must NOT change (LithTech 3.x comment).
	#define SMSG_NETPROTOCOLVERSION		4	// Client 0x459310 "OnNetProtocolVersionPacket"

	#define PACKETID_SERVERBASE			5

	#define SMSG_UNLOADWORLD			(PACKETID_SERVERBASE+0)		// 5  Client 0x455f70
	#define SMSG_LOADWORLD				(PACKETID_SERVERBASE+1)		// 6  Client 0x455e50 (DoLoadWorld, then CMSG_CONNECTSTAGE)
	#define SMSG_CLIENTOBJECTID			(PACKETID_SERVERBASE+2)		// 7  Client 0x458730 (D_WORD: object id)
	#define SMSG_UPDATE					(PACKETID_SERVERBASE+3)		// 8  Client 0x456170 "OnUpdatePacket"
	#define SMSG_UPDATE_C				(PACKETID_SERVERBASE+4)		// 9  Client 0x457e90 "OnUpdatePacket_C" (compressed; name ours)
	#define SMSG_UNGUARANTEEDUPDATE		(PACKETID_SERVERBASE+5)		// 10 Client 0x457f30
	#define SMSG_UNGUARANTEEDUPDATE_C	(PACKETID_SERVERBASE+6)		// 11 Client 0x458200 "OnUnguaranteedUpdatePacket_C" (name ours)
	#define SMSG_YOURID					(PACKETID_SERVERBASE+7)		// 12 Client 0x455d30 "Got ID packet (%d)"
	#define SMSG_MESSAGE				(PACKETID_SERVERBASE+8)		// 13 Client 0x4582a0 (the message id is the last byte)
	#define SMSG_PACKETGROUP			(PACKETID_SERVERBASE+9)		// 14 Client 0x455f90 "OnMessageGroupPacket"
	#define SMSG_CHANGEOBJECTFILENAMES	(PACKETID_SERVERBASE+10)	// 15 Client 0x458310 (object id, then the setupobject.cpp change 0x455a40; name probable)
	#define SMSG_CONSOLEVAR				(PACKETID_SERVERBASE+11)	// 16 Client 0x458510 (two strings: name, value)
	#define SMSG_SKYDEF					(PACKETID_SERVERBASE+12)	// 17 Client 0x458550 "OnSkyDef"
	#define SMSG_INSTANTSPECIALEFFECT	(PACKETID_SERVERBASE+13)	// 18 Client 0x4586f0 (client shell slot 0x30 with no object)
	#define SMSG_PORTALFLAGS			(PACKETID_SERVERBASE+14)	// 19 Client 0x4587e0 "OnPortalFlagsPacket" (name ours)
	#define SMSG_UNKNOWN20				(PACKETID_SERVERBASE+15)	// 20 Client 0x458960 (a position, then a walk of the grid at shell +0x94; name not known)
	#define SMSG_PRELOADLIST			(PACKETID_SERVERBASE+16)	// 21 Client 0x458e50 (a PRELOADTYPE switch)
	#define SMSG_CTABLE					(PACKETID_SERVERBASE+17)	// 22 Client 0x4593e0 "OnCTablePacket" (compression tables; name ours)


	// ---------------------------------------------------------------- //
	// Client packets (client to server).
	// Server handler addresses are in the table at server 0x1004e0a4.
	// The order of the names is the LithTech 3.x order; the numbers
	// are from the table.
	// ---------------------------------------------------------------- //

	#define PACKETID_CLIENTBASE			35

	#define CMSG_HELLO					(PACKETID_CLIENTBASE+0)		// 35 server 0x1001e99e
	#define CMSG_GOODBYE				(PACKETID_CLIENTBASE+1)		// 36 server 0x1001e8ce (calls the net manager, 0x10018bd2)
	#define CMSG_UPDATE					(PACKETID_CLIENTBASE+2)		// 37 server 0x1001e79c
	#define CMSG_SOUNDUPDATE			(PACKETID_CLIENTBASE+3)		// 38 server 0x1001e728 (name probable)
	#define CMSG_CONNECTSTAGE			(PACKETID_CLIENTBASE+4)		// 39 server 0x1001e972 (one byte; SMSG_LOADWORLD answers with stage 0, Client 0x455eaa and 0x455ef5)
	#define CMSG_COMMANDSTRING			(PACKETID_CLIENTBASE+5)		// 40 server 0x1001e8ee (a console string)
	#define CMSG_MESSAGE				(PACKETID_CLIENTBASE+6)		// 41 server 0x1001e91a (server shell slot 0x20)


	// ---------------------------------------------------------------- //
	// The handler tables (names ours).
	// ---------------------------------------------------------------- //

	class CPacket;
	class CClientShell;

	// shellnet.cpp: called with the client shell and the packet
	// (Client 0x458730 reads the packet from the second argument and
	// writes the shell +0x8c).
	typedef DRESULT (*ShellPacketHandler)(CClientShell *pShell, CPacket *pPacket);
	extern ShellPacketHandler g_ShellHandlers[256];		// Client 0x48c6b0
	void InitShellNetHandlers();							// Client 0x455c60

	// s_net.cpp: the server, the packet and the client that sent it
	// (or NULL). ProcessIncomingPackets (server 0x1001e66e) calls it
	// with these three; OnMessagePacket (server 0x1001e91a) gives the
	// third to the server shell as the HCLIENT.
	class CServerMgr;
	struct Client;
	typedef DRESULT (*ServerPacketHandler)(CServerMgr *pServerMgr, CPacket *pPacket, Client *pClient);
	extern ServerPacketHandler g_ServerHandlers[256];		// Client 0x48c20c, server 0x1004e0a4
	void InitServerNetHandlers();							// Client 0x448c70, server 0x1001e6cd


#endif  // __PACKETDEFS_H__
