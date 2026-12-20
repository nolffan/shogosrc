// _linkstubs.cpp -- NOT A RETAIL FILE (src/engine/SPLIT.md).
//
// Stand-in definitions of functions and globals that the written
// functions use but whose own files are not written yet. With them,
// Client.exe and server.dll link while most sources are stand-ins. It is
// the last source of Client.dsp and server.dsp.
//
// When you write the real definition in its own file, remove its stand-in
// here (the link then fails with a duplicate symbol if you forget). Delete
// this file and its two .dsp entries when it is empty.

// Includes....
#include "bdefs.h"
#include "servermgr.h"


#ifdef LT_CLIENT_BUILD
	int		g_bBreakOnError;										// Client 0x489d7c (a console variable)
	void	con_PrintString(unsigned long color, int filterLevel, char *pMsg) {}	// Client 0x416000 (console.cpp)
#endif

int		g_DebugLevel;												// Client 0x489d10, server 0x1004d8d0
char	*g_ReturnErrString = "DE ERROR: %s returned %s (%s)";		// Client 0x4800d0, server 0x100460d0

CServerMgr	*g_pServerMgr;										// Client 0x48c6a8, server 0x1004e570 (servermgr.cpp)

void*	dalloc(unsigned long size) {return malloc(size);}		// Client 0x41b800, server 0x10007e4a (de_memory.cpp)
void	dfree(void *ptr) {free(ptr);}						// Client 0x41b8b0, server 0x10007ec9 (de_memory.cpp)

#ifdef LT_SERVER_BUILD
	int		dsi_InitResources() {return 0;}					// server 0x1000a8c9 (dsys_interface.cpp)
	void	dsi_TermResources() {}							// server 0x1000a92c (dsys_interface.cpp)
#endif

// servermgr.cpp (CServerMgr's constructor and destructor are inline in
// servermgr.h; they need these).
int		CServerMgr::Init() {return FALSE;}					// server 0x10025c89
void	CServerMgr::Term() {}								// server 0x100260a2
int		CServerMgr::NewConnectionNotify(CBaseConn *id, int bIsLocal) {return FALSE;}	// server 0x1001d973
void	CServerMgr::DisconnectNotify(CBaseConn *id) {}		// server 0x1001d993
void	CServerMgr::HandleUnknownPacket(CPacket *pPacket, DBYTE senderAddr[4], D_WORD senderPort) {}	// server 0x1001d9ab
CClassMgr::CClassMgr() {}									// server 0x100015bb (classmgr.cpp)
CClassMgr::~CClassMgr() {}									// server 0x100015cf (classmgr.cpp)
CNetMgr::CNetMgr() {}										// netmgr.cpp
CNetMgr::~CNetMgr() {}										// netmgr.cpp
