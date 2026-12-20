//------------------------------------------------------------------
//
//	FILE	  : ftserv.h
//
//	PURPOSE	  : The file transfer server (ftserv.cpp). The server
//              makes one for each client. It tells the client about
//              the files that the client must have, and sends the
//              files that the client does not have.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (shared/src/ftserv.h). The addresses are Client.exe
//              and server.dll.
//
//------------------------------------------------------------------

#ifndef __FTSERV_H__
#define __FTSERV_H__


	class CNetMgr;
	class CBaseConn;
	class CPacket;
	class DStream;


	// The file flags (FTFile::m_Flags).
	#define FFLAG_NEEDED		(1<<0)	// The client must have this file.
	#define FFLAG_SENDWAIT		(1<<1)	// fts_FlushAddedFiles sends the description.
	#define FFLAG_CLIENTWANTS	(1<<1)	// The client asked for the file (the same bit).
	#define FFLAG_TRANSFERRING	(1<<2)	// The server sends this file now.

	// The return values of FTSInitStruct::m_CantOpenFileFn.
	#define TODO_RETURN			0	// Try again later.
	#define TODO_REMOVEFILE		1	// Forget the file.

	// The server flags (fts_Init).
	#define FTSFLAG_ONLYSENDNEEDED		(1<<0)	// Send only the FFLAG_NEEDED files.
	#define FTSFLAG_DONTSENDANYTHING	(1<<1)	// Do not send files now.
	#define FTSFLAG_LOCAL				(1<<2)	// The client is local (clienthack_OnNewFile).


	struct FTServ;

	// 0x14 bytes (fts_Init copies it: server 0x1000ae9f memcpy 0x14).
	struct FTSInitStruct
	{
		DStream*	(*m_OpenFn)(FTServ *hServ, char *pFilename);		// +0x00 (server 0x1000b324)
		void		(*m_CloseFn)(FTServ *hServ, DStream *pStream);	// +0x04 (server 0x1000b212)
		int			(*m_CantOpenFileFn)(FTServ *hServ, char *pFilename);	// +0x08 TODO_ (server 0x1000b34a)
		CNetMgr		*m_pNetMgr;										// +0x0c
		CBaseConn	*m_ConnID;										// +0x10 the client
	};


	FTServ*	fts_Init(FTSInitStruct *pStruct, DDWORD flags);		// Client 0x4223f0, server 0x1000ae2d
	void	fts_Term(FTServ *hServ);							// Client 0x4224a0, server 0x1000aede

	void*	fts_GetUserData(FTServ *hServ);						// Client 0x4224e0, server 0x1000af2b
	void	fts_SetUserData(FTServ *hServ, void *pUser);		// Client 0x4224f0, server 0x1000af3a

	DDWORD	fts_GetNumNeededFiles(FTServ *hServ);				// Client 0x422500, server 0x1000af4a
	DDWORD	fts_GetNumTotalFiles(FTServ *hServ);				// Client 0x422510, server 0x1000af59

	// Keeps the pointer pFilename (it does not copy the string).
	// Returns 1, or 0 if hServ is NULL.
	int		fts_AddFile(FTServ *hServ, char *pFilename, DDWORD fileSize, DDWORD fileID, D_WORD flags);	// Client 0x422520, server 0x1000af68

	void	fts_FlushAddedFiles(FTServ *hServ);					// Client 0x4226f0, server 0x1000b07c
	void	fts_ClearFiles(FTServ *hServ);						// Client 0x422800, server 0x1000b15f
	void	fts_StopTransfer(FTServ *hServ);					// Client 0x422880, server 0x1000b1bd

	// TRUE if the packet was a file transfer packet.
	BOOL	fts_ProcessPacket(FTServ *hServ, CPacket *pPacket);	// Client 0x422910, server 0x1000b23b

	void	fts_Update(FTServ *hServ, float timeDelta);			// Client 0x422a50, server 0x1000b2e5


#endif  // __FTSERV_H__
