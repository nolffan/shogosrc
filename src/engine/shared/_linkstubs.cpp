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
#endif

int		g_DebugLevel;												// Client 0x489d10, server 0x1004d8d0
char	*g_ReturnErrString = "DE ERROR: %s returned %s (%s)";		// Client 0x4800d0, server 0x100460d0

char	g_EmptyString[4];										// Client 0x489d18, server 0x1004d8d4 (csbase.cpp uses it; owner not known)


// netmgr.cpp (the inline CServerMgr constructor and destructor need
// these).
CNetMgr::CNetMgr() {}										// netmgr.cpp
CNetMgr::~CNetMgr() {}										// netmgr.cpp
