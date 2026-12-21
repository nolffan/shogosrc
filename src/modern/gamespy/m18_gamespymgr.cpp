// ----------------------------------------------------------------------- //
//
// MODULE  : m18_gamespymgr.cpp
//
// PURPOSE : The modern build's CGameSpyMgr (docs/MODERN.md M-18), in place
//           of the prebuilt GameSpyMgr.lib that the legacy build links.
//           The interface is the one of src/Shogo/Misc/GameSpyMgr.h; the
//           servers derive CMyGameSpyMgr from it. MyGameSpyMgr.cpp includes
//           this file in its SHOGOSRC_MODERN block (so the dedicated
//           servers' projects stay as they are).
//
//           What the retail library does (ShogoSrv.exe; blood2src B-10 has
//           the same library):
//           Init opens a UDP query port (the game port + 149) and names the
//           master "master<location>.gamespy.com" (master0.gamespy.com).
//           Update sends a heartbeat each minute, through the game's sender
//           (the engine's socket on the game port), and answers the queries
//           of the query port. The game gives it the queries that reach the
//           game port (CGameServDlg::OnProcessNetPacket -> OnQuery). GameSpy
//           closed its masters in 2014, so the retail servers are listed
//           nowhere.
//
//           What this one does in addition, or in another way:
//           * The master is the setting the game gives with SetGameSpyAddr
//             (MasterServer: M18_ReadServerMaster below), a list of up to
//             four hosts; "none" sends no heartbeat. The names are resolved
//             at the first heartbeat and again each 30 minutes, here, not by
//             the engine at each send.
//           * \secure\ is answered first in a reply (the master reads
//             \validate\ as the first key) and the challenge is cut to its
//             buffer: the retail library copies it with strcpy into 64 bytes
//             on the stack (docs/RETAIL_BUGS.md).
//           * Each reply goes back through the port that the query came in
//             on, in packets of at most 1400 bytes.
//           * When the server stops, the masters get \statechanged\2, so the
//             server leaves their lists at once.
//
// ----------------------------------------------------------------------- //

#include "m18_master.h"
#include <stdio.h>

#define M18_PACKET_LIMIT		1400				// flush a reply before it grows past this
#define M18_RESOLVE_INTERVAL	(30 * 60 * 1000)


// ----------------------------------------------------------------------- //
//	The setting
// ----------------------------------------------------------------------- //

// M18_ReadServerMaster: the dedicated server's MasterServer setting.
// "-MasterServer <hosts>" on the command line comes first, and is kept in the
// console variable (so the configuration file saves it); then the console
// variable MasterServer (from ShogoSrv.cfg
// or the -CONFIG file); then the default.
void M18_ReadServerMaster(ServerInterface* pServerMgr, char* sOut, int nOutSize)
{
	int i;

	sOut[0] = '\0';
	if (!pServerMgr) return;

	for (i = 1; i < __argc - 1; i++)
	{
		if (stricmp(__argv[i], "-MasterServer") == 0)
		{
			char sCmd[M18_MASTER_LEN + 32];
			_snprintf(sCmd, sizeof(sCmd) - 1, "\"+MasterServer\" \"%.200s\"", __argv[i+1]);
			sCmd[sizeof(sCmd) - 1] = '\0';
			pServerMgr->RunConsoleString(sCmd);
			break;
		}
	}

	HCONSOLEVAR hVar = NULL;
	if (pServerMgr->GetConsoleVar("MasterServer", &hVar, NULL) == LT_OK && hVar)
	{
		char sValue[M18_MASTER_LEN] = { "" };
		if (pServerMgr->GetVarValueString(hVar, sValue, sizeof(sValue)) == LT_OK)
		{
			strncpy(sOut, sValue, nOutSize - 1);
			sOut[nOutSize - 1] = '\0';
		}
	}

	if (!sOut[0])
	{
		strncpy(sOut, M18_DEFAULT_MASTER, nOutSize - 1);
		sOut[nOutSize - 1] = '\0';
	}

	// Mark the variable to be saved: the configuration file then shows the
	// setting, where an operator can change it.
	char sCmd[M18_MASTER_LEN + 32];
	_snprintf(sCmd, sizeof(sCmd) - 1, "\"+MasterServer\" \"%.200s\"", sOut);
	sCmd[sizeof(sCmd) - 1] = '\0';
	pServerMgr->RunConsoleString(sCmd);
}


// ----------------------------------------------------------------------- //
//	Init, Term, Update
// ----------------------------------------------------------------------- //

void CGameSpySocket::OnReceive(int nErrorCode)
{
	// Not used: the modern build polls its query port in Update.
	CAsyncSocket::OnReceive(nErrorCode);
}

BOOL CGameSpyMgr::Init(const char* sGameName, const char* sGameVer, const char* sGameKey, int nGameLoc, int nGamePort, int nSpyPort, DWORD dwFlags)
{
	Term();

	if (!sGameName || !sGameVer || !sGameKey) return(FALSE);

	m_sGameName = sGameName;
	m_sGameVer  = sGameVer;
	m_sGameKey  = sGameKey;
	m_sGameLoc.Format("%i", nGameLoc);
	m_sGameSpyAddr = M18_DEFAULT_MASTER;

	m_dwGamePort = (DWORD)nGamePort;
	m_dwSpyPort  = (DWORD)nSpyPort;
	m_dwFlags    = dwFlags;

	WSADATA wsaData;
	if (WSAStartup(MAKEWORD(1, 1), &wsaData) != 0) return(FALSE);

	// The query port. The server works without it: the master queries the
	// game port, which the heartbeat names.
	m_hM18Spy = socket(AF_INET, SOCK_DGRAM, 0);
	if (m_hM18Spy != INVALID_SOCKET)
	{
		struct sockaddr_in addr;
		u_long             nNonBlocking = 1;

		memset(&addr, 0, sizeof(addr));
		addr.sin_family      = AF_INET;
		addr.sin_port        = htons((u_short)nSpyPort);
		addr.sin_addr.s_addr = INADDR_ANY;

		if (bind(m_hM18Spy, (struct sockaddr*)&addr, sizeof(addr)) != 0 ||
		    ioctlsocket(m_hM18Spy, FIONBIO, &nNonBlocking) != 0)
		{
			closesocket(m_hM18Spy);
			m_hM18Spy = INVALID_SOCKET;
		}
	}

	m_bM18Init = TRUE;
	return(TRUE);
}

void CGameSpyMgr::Term()
{
	if (m_bM18Init)
	{
		// Tell the masters that the server is gone.
		if (m_bM18Beat && m_pSender)
		{
			char sBeat[160];
			int  i;

			sprintf(sBeat, "\\heartbeat\\%lu\\gamename\\%.64s\\statechanged\\2",
			        UseGamePortForHeartbeat() ? m_dwGamePort : m_dwSpyPort,
			        (const char*)m_sGameName);
			for (i = 0; i < m_nM18Masters; i++)
			{
				struct in_addr in;
				in.s_addr = m_aM18IP[i];
				m_pSender->SendTo(sBeat, strlen(sBeat), inet_ntoa(in), m_aM18Port[i]);
			}
		}

		if (m_hM18Spy != INVALID_SOCKET) closesocket(m_hM18Spy);
		m_hM18Spy = INVALID_SOCKET;
		WSACleanup();
	}

	Clear();
}

int CGameSpyMgr::Update()
{
	if (!m_bM18Init) return(0);

	UpdateHeartbeat();

	// The queries that reach the query port.
	int nQueries = 0;
	if (m_hM18Spy != INVALID_SOCKET)
	{
		char               sData[MAX_RESPONSE];
		struct sockaddr_in addr;
		int                nAddrLen;
		int                nLen;

		while (nQueries < 32)
		{
			nAddrLen = sizeof(addr);
			nLen = recvfrom(m_hM18Spy, sData, sizeof(sData) - 1, 0, (struct sockaddr*)&addr, &nAddrLen);
			if (nLen <= 0) break;

			m_bM18OnSpy = TRUE;
			if (OnQuery(inet_ntoa(addr.sin_addr), ntohs(addr.sin_port), sData, nLen)) nQueries++;
			m_bM18OnSpy = FALSE;
		}
	}

	return(nQueries);
}

BOOL CGameSpyMgr::UpdateHeartbeat()
{
	DWORD timeNow = timeGetTime();

	if (m_bM18Beat && (timeNow - m_timeM18Beat) < TIMER_HEARTBEAT) return(FALSE);
	if (!m_pSender) return(FALSE);

	m_timeM18Beat = timeNow;

	// Resolve the masters when the setting changes, and each 30 minutes.
	if (strcmp(m_sM18Resolved, m_sGameSpyAddr) != 0 ||
	    (timeNow - m_timeM18Resolve) > M18_RESOLVE_INTERVAL)
	{
		char sHost[M18_MASTER_LEN];
		int  n;

		strncpy(m_sM18Resolved, m_sGameSpyAddr, sizeof(m_sM18Resolved) - 1);
		m_sM18Resolved[sizeof(m_sM18Resolved) - 1] = '\0';
		m_timeM18Resolve = timeNow;
		m_nM18Masters    = 0;

		for (n = 0; n < M18_MAX_MASTERS && M18_GetMaster(m_sM18Resolved, n, sHost, sizeof(sHost)); n++)
		{
			if (M18_Resolve(sHost, M18_HEARTBEAT_PORT, &m_aM18IP[m_nM18Masters], &m_aM18Port[m_nM18Masters]))
			{
				m_nM18Masters++;
			}
		}

		// Try again at the next heartbeat when no name could be resolved.
		if (m_nM18Masters == 0) m_sM18Resolved[0] = '\0';
	}

	if (m_nM18Masters == 0) return(FALSE);

	// From the game port (through the engine), which the master then
	// queries.
	char sBeat[160];
	int  i;

	sprintf(sBeat, "\\heartbeat\\%lu\\gamename\\%.64s",
	        UseGamePortForHeartbeat() ? m_dwGamePort : m_dwSpyPort,
	        (const char*)m_sGameName);

	for (i = 0; i < m_nM18Masters; i++)
	{
		struct in_addr in;
		in.s_addr = m_aM18IP[i];
		m_pSender->SendTo(sBeat, strlen(sBeat), inet_ntoa(in), m_aM18Port[i]);
	}

	m_bM18Beat = TRUE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	Queries
// ----------------------------------------------------------------------- //

BOOL CGameSpyMgr::OnQuery(CGameSpyQueryInfo* pQueryInfo)
{
	if (!pQueryInfo || !pQueryInfo->IsValid()) return(FALSE);

	CString sAddr = pQueryInfo->GetAddr();
	CString sData = pQueryInfo->GetData();

	return(OnQuery((char*)(LPCTSTR)sAddr, pQueryInfo->GetPort(), (char*)(LPCTSTR)sData, sData.GetLength()));
}

BOOL CGameSpyMgr::OnQuery(char* sAddr, DWORD dwPort, char* sData, int nLen)
{
	if (!m_bM18Init || !sAddr || !sData || nLen <= 0) return(FALSE);

	// A packet is not terminated on the network.
	char sQuery[MAX_RESPONSE];
	if (nLen > (int)sizeof(sQuery) - 1) nLen = sizeof(sQuery) - 1;
	memcpy(sQuery, sData, nLen);
	sQuery[nLen] = '\0';

	StartResponse(sAddr, dwPort);

	BOOL bAnswered = FALSE;

	// The master reads \validate\ as the first key of the reply.
	char sChallenge[80];
	if (M18_FindKey(sQuery, "secure", sChallenge, sizeof(sChallenge)))
	{
		bAnswered |= OnSecureQuery(sChallenge);
	}

	// The other queries, in their order. "\echo\<text>" has a value; the
	// others do not.
	char* p = sQuery;
	while (*p)
	{
		while (*p == '\\') p++;
		if (!*p) break;

		char* pToken = p;
		while (*p && *p != '\\') p++;
		char cEnd = *p;
		*p = '\0';

		if      (stricmp(pToken, "basic")   == 0) bAnswered |= OnBasicQuery();
		else if (stricmp(pToken, "info")    == 0) bAnswered |= OnInfoQuery();
		else if (stricmp(pToken, "rules")   == 0) bAnswered |= OnRulesQuery();
		else if (stricmp(pToken, "players") == 0) bAnswered |= OnPlayersQuery();
		else if (stricmp(pToken, "status")  == 0) bAnswered |= OnStatusQuery();
		else if (stricmp(pToken, "echo") == 0 || stricmp(pToken, "secure") == 0)
		{
			BOOL bEcho = (stricmp(pToken, "echo") == 0);

			// the value
			char* pValue = "";
			if (cEnd == '\\')
			{
				p++;
				pValue = p;
				while (*p && *p != '\\') p++;
				cEnd = *p;
				*p = '\0';
			}
			if (bEcho) bAnswered |= OnEchoQuery(pValue);
		}

		*p = cEnd;
	}

	if (bAnswered) SendResponse();

	return(bAnswered);
}

BOOL CGameSpyMgr::OnEchoQuery(const char* sQuery)
{
	char sEcho[128];
	strncpy(sEcho, sQuery ? sQuery : "", sizeof(sEcho) - 1);
	sEcho[sizeof(sEcho) - 1] = '\0';

	SendResponseInfo("echo", sEcho);
	return(TRUE);
}

BOOL CGameSpyMgr::OnSecureQuery(const char* sValue)
{
	if (!sValue || !sValue[0] || m_sGameKey.IsEmpty()) return(FALSE);

	char sResponse[96];
	M18_Validate(sValue, m_sGameKey, sResponse);
	SendResponseInfo("validate", sResponse);
	return(TRUE);
}

BOOL CGameSpyMgr::OnBasicQuery()
{
	SendResponseInfo("gamename", m_sGameName);
	SendResponseInfo("gamever", m_sGameVer);
	SendResponseInfo("location", m_sGameLoc);
	return(TRUE);
}

BOOL CGameSpyMgr::OnStatusQuery()
{
	OnBasicQuery();
	OnInfoQuery();
	OnRulesQuery();
	OnPlayersQuery();
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	Replies
// ----------------------------------------------------------------------- //

void CGameSpyMgr::StartResponse(const char* sAddr, DWORD dwPort)
{
	m_sResponseAddr  = sAddr;
	m_dwResponsePort = dwPort;
	m_sResponse[0]   = '\0';
	m_nPacket        = 0;

	m_dwQueryID++;
	if (m_dwQueryID > 1000) m_dwQueryID = 1;
}

void CGameSpyMgr::SendResponseInfo(const char* sKey, const char* sValue)
{
	if (!sKey || !sValue) return;

	// A key or a value cannot hold the separator.
	char sCleanKey[64];
	char sCleanValue[256];
	int  i;

	strncpy(sCleanKey, sKey, sizeof(sCleanKey) - 1);
	sCleanKey[sizeof(sCleanKey) - 1] = '\0';
	strncpy(sCleanValue, sValue, sizeof(sCleanValue) - 1);
	sCleanValue[sizeof(sCleanValue) - 1] = '\0';
	for (i = 0; sCleanKey[i]; i++)   if (sCleanKey[i] == '\\')   sCleanKey[i] = '/';
	for (i = 0; sCleanValue[i]; i++) if (sCleanValue[i] == '\\') sCleanValue[i] = '/';

	int nAdd = 2 + (int)strlen(sCleanKey) + (int)strlen(sCleanValue);
	if ((int)strlen(m_sResponse) + nAdd > M18_PACKET_LIMIT - 32) FlushResponse();

	strcat(m_sResponse, "\\");
	strcat(m_sResponse, sCleanKey);
	strcat(m_sResponse, "\\");
	strcat(m_sResponse, sCleanValue);
}

void CGameSpyMgr::SendResponseInfo(const char* sKey, int nValue)
{
	char sValue[32];
	sprintf(sValue, "%i", nValue);
	SendResponseInfo(sKey, sValue);
}

void CGameSpyMgr::AddResponseQueryID()
{
	char sID[48];
	sprintf(sID, "\\queryid\\%lu.%i", m_dwQueryID, m_nPacket + 1);
	strcat(m_sResponse, sID);
}

// One packet of a reply that has more to come.
void CGameSpyMgr::FlushResponse()
{
	if (!m_sResponse[0]) return;

	AddResponseQueryID();
	SendSocketString(m_sResponseAddr, m_dwResponsePort, m_sResponse);
	m_sResponse[0] = '\0';
	m_nPacket++;
}

// The last packet of a reply.
void CGameSpyMgr::SendResponse()
{
	strcat(m_sResponse, "\\final\\");
	AddResponseQueryID();
	SendSocketString(m_sResponseAddr, m_dwResponsePort, m_sResponse);
	m_sResponse[0] = '\0';
	m_nPacket = 0;
}

BOOL CGameSpyMgr::SendSocketString(const char* sAddr, DWORD dwPort, const char* sText, int nLength)
{
	if (!sAddr || !sText) return(FALSE);
	if (nLength < 0) nLength = (int)strlen(sText);

	// A query that came in on the query port goes back from it.
	if (m_bM18OnSpy && m_hM18Spy != INVALID_SOCKET)
	{
		struct sockaddr_in addr;
		memset(&addr, 0, sizeof(addr));
		addr.sin_family      = AF_INET;
		addr.sin_port        = htons((u_short)dwPort);
		addr.sin_addr.s_addr = inet_addr(sAddr);
		return(sendto(m_hM18Spy, sText, nLength, 0, (struct sockaddr*)&addr, sizeof(addr)) == nLength);
	}

	if (!m_pSender) return(FALSE);
	m_pSender->SendTo(sText, (unsigned long)nLength, sAddr, dwPort);
	return(TRUE);
}
