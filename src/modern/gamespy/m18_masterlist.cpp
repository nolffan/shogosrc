// ----------------------------------------------------------------------- //
//
// MODULE  : m18_masterlist.cpp
//
// PURPOSE : The modern build's Internet server list (docs/MODERN.md M-18).
//           The client's NetStart.cpp includes this file in its
//           SHOGOSRC_MODERN block.
//
//           Retail Shogo has no Internet list of its own: its TCP/IP join
//           dialog asks the addresses that the player typed, and the local
//           network (a broadcast), and players found Internet servers with
//           GameSpy 3D. Here the dialog also asks the master servers
//           (MasterServer) for their "shogo" servers, in a thread, and adds
//           their addresses to the engine's query. The engine then queries
//           each server as it queries a typed address, and the dialog shows
//           the servers that answer.
//
// ----------------------------------------------------------------------- //

#include "m18_master.h"
#include <stdio.h>

#define M18_LIST_LEN			8192	// "a.b.c.d:port;" for each server
#define M18_MAX_SERVERS			256
#define M18_TIMEOUT				5		// seconds, for the connection and for each read


static char          s_sM18Masters[M18_MASTER_LEN];	// the setting the thread uses
static char          s_sM18List[M18_LIST_LEN];		// the result
static int           s_nM18Servers = 0;
static volatile LONG s_nM18State   = 0;				// 0: none, 1: running, 2: done
static volatile LONG s_bM18Abort   = FALSE;
static HANDLE        s_hM18Thread  = NULL;


// Waits for the socket to be readable (bRead) or writable. FALSE on a
// time-out, an error, or an abort.
static BOOL M18_Wait(SOCKET s, BOOL bRead)
{
	int i;

	// in steps of 100 ms, so that an abort stops it soon
	for (i = 0; i < M18_TIMEOUT * 10; i++)
	{
		fd_set         set;
		fd_set         errset;
		struct timeval tv;

		if (s_bM18Abort) return(FALSE);

		FD_ZERO(&set);
		FD_SET(s, &set);
		FD_ZERO(&errset);
		FD_SET(s, &errset);
		tv.tv_sec  = 0;
		tv.tv_usec = 100000;

		int n = select(0, bRead ? &set : NULL, bRead ? NULL : &set, &errset, &tv);
		if (n < 0) return(FALSE);
		if (FD_ISSET(s, &errset)) return(FALSE);
		if (n > 0) return(TRUE);
	}

	return(FALSE);
}

// Asks one master for its list and adds the servers to s_sM18List.
static void M18_FetchList(const char* sMaster)
{
	unsigned long nIP;
	int           nPort;

	if (!M18_Resolve(sMaster, M18_LIST_PORT, &nIP, &nPort)) return;

	SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
	if (s == INVALID_SOCKET) return;

	u_long nNonBlocking = 1;
	ioctlsocket(s, FIONBIO, &nNonBlocking);

	struct sockaddr_in addr;
	memset(&addr, 0, sizeof(addr));
	addr.sin_family      = AF_INET;
	addr.sin_port        = htons((u_short)nPort);
	addr.sin_addr.s_addr = nIP;

	char sData[M18_MAX_SERVERS * 6 + 512];
	int  nData = 0;
	int  n;

	sData[0] = '\0';
	connect(s, (struct sockaddr*)&addr, sizeof(addr));
	if (!M18_Wait(s, FALSE)) goto Done;

	// The master's challenge: \basic\\secure\<challenge>
	while (nData < 255 && !strstr(sData, "\\secure\\"))
	{
		if (!M18_Wait(s, TRUE)) goto Done;
		n = recv(s, sData + nData, 255 - nData, 0);
		if (n <= 0) goto Done;
		nData += n;
		sData[nData] = '\0';
	}

	// Short challenges come whole in a packet; give the rest of it time
	Sleep(100);
	n = recv(s, sData + nData, 255 - nData, 0);
	if (n > 0) nData += n;
	sData[nData] = '\0';

	{
		char sChallenge[80];
		char sValidate[96];
		char sRequest[512];

		if (!M18_FindKey(strstr(sData, "\\secure\\"), "secure", sChallenge, sizeof(sChallenge))) goto Done;
		M18_Validate(sChallenge, M18_GAMEKEY, sValidate);

		sprintf(sRequest,
		        "\\gamename\\%s\\gamever\\" M18_GAMEVER "\\location\\0\\validate\\%s\\final\\\\queryid\\1.1\\"
		        "\\list\\cmp\\gamename\\%s\\final\\",
		        M18_GAMENAME, sValidate, M18_GAMENAME);
		if (send(s, sRequest, strlen(sRequest), 0) != (int)strlen(sRequest)) goto Done;
	}

	// The list: 6 bytes for each server, then \final\ (the master closes
	// the connection after it)
	nData = 0;
	while (nData < (int)sizeof(sData) - 1)
	{
		if (!M18_Wait(s, TRUE)) break;
		n = recv(s, sData + nData, sizeof(sData) - 1 - nData, 0);
		if (n <= 0) break;
		nData += n;
		if (nData >= 7 && memcmp(sData + nData - 7, "\\final\\", 7) == 0) break;
	}

	if (nData >= 7 && memcmp(sData + nData - 7, "\\final\\", 7) == 0 && sData[0] != '\\')
	{
		int nEntries = (nData - 7) / 6;
		int i;

		for (i = 0; i < nEntries && s_nM18Servers < M18_MAX_SERVERS; i++)
		{
			unsigned char* e = (unsigned char*)sData + i * 6;
			char sEntry[32];

			sprintf(sEntry, "%u.%u.%u.%u:%u", e[0], e[1], e[2], e[3], (e[4] << 8) | e[5]);
			if (e[0] == 0 || ((e[4] << 8) | e[5]) == 0) continue;
			if (strstr(s_sM18List, sEntry)) continue;		// listed by two masters
			if (strlen(s_sM18List) + strlen(sEntry) + 2 >= sizeof(s_sM18List)) break;

			if (s_sM18List[0]) strcat(s_sM18List, ";");
			strcat(s_sM18List, sEntry);
			s_nM18Servers++;
		}
	}

Done:
	closesocket(s);
}

static DWORD WINAPI M18_ListThread(void*)
{
	WSADATA wsaData;
	char    sHost[M18_MASTER_LEN];
	int     n;

	if (WSAStartup(MAKEWORD(1, 1), &wsaData) == 0)
	{
		for (n = 0; n < M18_MAX_MASTERS && !s_bM18Abort && M18_GetMaster(s_sM18Masters, n, sHost, sizeof(sHost)); n++)
		{
			M18_FetchList(sHost);
		}
		WSACleanup();
	}

	InterlockedExchange((LONG*)&s_nM18State, 2);
	return(0);
}


// M18_StartMasterList: starts asking the masters of the setting (the
// client's console variable MasterServer; empty: the default). Nothing
// happens if a request runs already, or the setting is "none".
static void M18_StartMasterList(const char* sSetting)
{
	if (s_nM18State == 1) return;
	if (M18_IsDisabled(sSetting)) return;

	if (s_hM18Thread)
	{
		CloseHandle(s_hM18Thread);
		s_hM18Thread = NULL;
	}

	strncpy(s_sM18Masters, sSetting ? sSetting : "", sizeof(s_sM18Masters) - 1);
	s_sM18Masters[sizeof(s_sM18Masters) - 1] = '\0';
	s_sM18List[0] = '\0';
	s_nM18Servers = 0;
	s_bM18Abort   = FALSE;
	s_nM18State   = 1;

	DWORD dwID;
	s_hM18Thread = CreateThread(NULL, 0, M18_ListThread, NULL, 0, &dwID);
	if (!s_hM18Thread) s_nM18State = 0;
}

// M18_TakeMasterList: TRUE one time when a request has finished; sList then
// points to the servers ("a.b.c.d:port;..."; it can be empty).
static BOOL M18_TakeMasterList(const char** pList, int* pCount)
{
	if (s_nM18State != 2) return(FALSE);

	s_nM18State = 0;
	*pList  = s_sM18List;
	*pCount = s_nM18Servers;
	return(TRUE);
}

// M18_GetMasterList: the servers of the last request that finished (empty
// before the first one).
static const char* M18_GetMasterList()
{
	return((s_nM18State == 1) ? "" : s_sM18List);
}

// M18_StopMasterList: stops a request that runs, and waits for its thread
// (the DLL must not unload under it).
static void M18_StopMasterList()
{
	if (!s_hM18Thread) return;

	s_bM18Abort = TRUE;
	WaitForSingleObject(s_hM18Thread, 10000);
	CloseHandle(s_hM18Thread);
	s_hM18Thread = NULL;
	if (s_nM18State == 1) s_nM18State = 0;
}
