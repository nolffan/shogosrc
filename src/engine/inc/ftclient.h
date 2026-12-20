//------------------------------------------------------------------
//
//	FILE	  : ftclient.h
//
//	PURPOSE	  : The file transfer client (ftclient.cpp). It gets the
//              file descriptions from the file transfer server
//              (ftserv.h) and tells the server which files it has.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (shared/src/ftclient.h). The structure is older: it
//              has the callbacks that 3.x replaced with
//              IClientFileMgr.
//
//------------------------------------------------------------------

#ifndef __FTCLIENT_H__
#define __FTCLIENT_H__


	class CNetMgr;
	class CBaseConn;
	class CPacket;


	// The return values of FTCInitStruct::m_OnNewFileFn.
	#define NF_HAVEFILE			0	// The client has this file.
	#define NF_DONTHAVEFILE		1	// Send the file.


	struct FTClient;

	// 0x1c bytes (ftc_Init copies it: Client 0x421fb9 `rep movs` 7).
	// cfm_OnConnect (Client 0x4040b7) fills it in.
	struct FTCInitStruct
	{
		// A new file (Client 0x4220c9). Returns NF_.
		int		(*m_OnNewFileFn)(FTClient *hClient, char *pFilename, DDWORD fileSize, DDWORD fileID);	// +0x00
		void	*m_Unknown_0x4;		// +0x04 a function (Client 0x4042d0); not called here
		void	*m_Unknown_0x8;		// +0x08 a function (an empty one); not called here
		void	*m_Unknown_0xc;		// +0x0c a function (an empty one); not called here

		// ftc_Term calls it for the current file (Client 0x421fe8).
		void	(*m_CloseFileFn)(FTClient *hClient, void *pFile, DDWORD fileID);	// +0x10

		CNetMgr		*m_pNetMgr;		// +0x14 (Client 0x422100)
		CBaseConn	*m_ConnID;		// +0x18 the server (Client 0x4220fc)
	};


	FTClient*	ftc_Init(FTCInitStruct *pStruct);					// Client 0x421f90
	void		ftc_Term(FTClient *hClient);						// Client 0x421fd0

	void*		ftc_GetUserData(FTClient *hClient);				// Client 0x422010
	void		ftc_SetUserData(FTClient *hClient, void *pUser);	// Client 0x422020

	void		ftc_ProcessPacket(FTClient *hClient, CPacket *pPacket);	// Client 0x422030

	// The server tells the local client about a new file without a
	// packet (fts_AddFile with FTSFLAG_LOCAL). Name ours. Client
	// 0x422170; empty in server.dll (the shared `ret` 0x1001d6f4).
	void		clienthack_OnNewFile(D_WORD fileID, DDWORD fileSize, char *pFilename);


#endif  // __FTCLIENT_H__
