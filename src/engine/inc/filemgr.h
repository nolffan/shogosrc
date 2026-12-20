//------------------------------------------------------------------
//
//	FILE	  : filemgr.h
//
//	PURPOSE	  : The file managers of the engine:
//              - de_file.cpp (Client.exe and server.dll): the file
//                trees (a directory or a rez file) and the file
//                streams (df_ functions).
//              - server_filemgr.cpp (Client.exe and server.dll): the
//                server file manager (the files that the server uses,
//                with IDs for the clients).
//              - client_filemgr.cpp (Client.exe only): the client file
//                manager (the client trees, the server files and the
//                file cache).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (kernel/io/src/sys/win/de_file.h,
//              server/src/server_filemgr.h, client/src/client_filemgr.h)
//              where they agree with the code; the 1.0 engine uses C
//              functions, not interface classes. The function names
//              with the prefixes sfm_ and cfm_ are ours. The layouts are
//              from the retail code (the proof is at each field).
//
//------------------------------------------------------------------

#ifndef __FILEMGR_H__
#define __FILEMGR_H__


	#include "bdefs.h"
	#include "rezmgr.h"
	#include "object_bank.h"
	#include "dhashtable.h"


	class HHashTable;
	class HHashElement;
	class CServerMgr;
	class CClientMgr;
	struct FTClient;
	struct FileIdentifier;
	struct ClientFileIdent;		// client/soundmgr.h (0x20 bytes)


	// ---------------------------------------------------------------- //
	// de_file.cpp: file trees and file streams.
	// ---------------------------------------------------------------- //

	enum TreeType
	{
		RezFileTree=0,		// A rez file (CRezMgr).
		DosTree=1			// A directory.
	};

	#define DIRECTORY_TYPE	0
	#define FILE_TYPE		1

	#define DFOPEN_READ		0


	// A file tree. df_OpenTree allocates strlen(name) + 0x24 bytes
	// (server 0x100051ef).
	struct FileTree
	{
		TreeType			m_TreeType;		// +0x00 (server 0x10005205 df_OpenTree, 0x100052fb df_GetTreeType)
		CRezMgr				*m_pRezMgr;		// +0x04 0xd4 bytes (server 0x10005239 df_OpenTree)
		// A CRITICAL_SECTION (0x18 bytes). Not that type here: windows.h
		// does not compile after the SDK headers of bdefs.h.
		DBYTE				m_CS[0x18];		// +0x08 (Client df_OpenTree 0x417ca0 InitializeCriticalSection)
		char				m_BaseName[4];	// +0x20 the name of the tree, more bytes follow (server 0x10005296 df_OpenTree)
	};

	typedef FileTree* HLTFileTree;


	// The file information of df_GetFileInfo and df_FindNext.
	struct LTFindInfo
	{
		int				m_Type;			// +0x000 DIRECTORY_TYPE / FILE_TYPE (server 0x10005394 df_GetFileInfo)
		char			m_Name[256];	// +0x004 (server 0x10005385 df_GetFileInfo)
		DDWORD			m_Date;			// +0x104 (server 0x100053f1 df_GetFileInfo)
		DDWORD			m_Size;			// +0x108 (server 0x100053e5 df_GetFileInfo)
		void			*m_pInternal;	// +0x10c the find state (0x130 bytes; server 0x10005541 df_FindNext)
	};

	typedef char __check_LTFindInfo[(sizeof(LTFindInfo) == 0x110) ? 1 : -1];


	// The file stream of a tree (the SDK DStream). DosFileStream and
	// RezFileStream derive from it. 0x24 bytes: the StructBanks of the
	// two streams (server 0x10005109 and 0x10005142: sb_Init2(.., 0x24,
	// 8, 8)). The constructor (server 0x100058f5) clears +0x04 .. +0x20.
	// The vtables: BaseFileStream server 0x1004224c, DosFileStream
	// server 0x10042224, RezFileStream server 0x1004229c; DStream server
	// 0x10042274.
	class BaseFileStream : public DStream
	{
	public:
						BaseFileStream();				// server 0x100058f5, Client 0x4181c0
		virtual			~BaseFileStream();				// server 0x10005951 (Client: in 0x4188c0)

		DRESULT			ErrorStatus();					// server 0x10005918, Client 0x4181f0
		DRESULT			GetLen(unsigned long *len);		// server 0x10005921, Client 0x418200
		DRESULT			Write(void *pData, unsigned long dataLen);	// server 0x1000592f, Client 0x418210

		DDWORD			m_FileLen;		// +0x04 (server 0x100054b6 df_Open, 0x10005921 GetLen)
		DDWORD			m_SeekOffset;	// +0x08 the start of the data in the file (server 0x100059d2 SeekTo, 0x100059bd GetPos)
		FILE			*m_pFile;		// +0x0c DosFileStream (server 0x100054b0 df_Open)
		FileTree		*m_pTree;		// +0x10 (server 0x100054b3 df_Open)
		DDWORD			m_ErrorStatus;	// +0x14 (server 0x10005918 ErrorStatus)
		CRezItm			*m_pRezItem;	// +0x18 RezFileStream (server 0x100054f9 df_Open)
		DDWORD			m_nReads;		// +0x1c (server 0x10005a46 DosFileStream::Read)
		DDWORD			m_nBytesRead;	// +0x20 (server 0x10005a49 DosFileStream::Read)
	};

	class DosFileStream : public BaseFileStream
	{
	public:
		void			Release();							// server 0x10005171, Client 0x417c50
		DRESULT			GetPos(unsigned long *pos);			// server 0x100059b2, Client 0x418240
		DRESULT			SeekTo(unsigned long offset);		// server 0x100059cd, Client 0x418260
		DRESULT			Read(void *pData, unsigned long size);	// server 0x100059f3, Client 0x418290
	};

	class RezFileStream : public BaseFileStream
	{
	public:
		void			Release();							// server 0x10005189, Client 0x417c70
		DRESULT			GetPos(unsigned long *pos);			// a shared copy (server 0x10029284), Client 0x418330
		DRESULT			SeekTo(unsigned long offset);		// server 0x10005a89, Client 0x418340
		DRESULT			Read(void *pData, unsigned long size);	// server 0x10005ab0, Client 0x418370
	};


	// Client 0x417c90, server 0x100051a1.
	void df_Init();
	// Returns 0, -1 (no file or directory) or -2 (the rez file did not
	// open). Client 0x417ca0, server 0x100051b0.
	int df_OpenTree(char *pName, HLTFileTree &pTree);
	// Client 0x417e00, server 0x100052aa.
	void df_CloseTree(HLTFileTree hTree);
	// DosTree for a NULL tree. Client 0x417e60, server 0x100052ef.
	TreeType df_GetTreeType(HLTFileTree hTree);
	// Client 0x417e80, server 0x100052fe.
	int df_GetFileInfo(HLTFileTree hTree, char *pName, LTFindInfo *pInfo);
	// "%s\%s" of a DosTree only. maxLen is not used. Client 0x417fb0,
	// server 0x10005400.
	int df_GetFullFilename(HLTFileTree hTree, char *pName, char *pOutName, int maxLen);
	// Client 0x417ff0, server 0x1000542d.
	DStream* df_Open(HLTFileTree hTree, char *pName, int openMode);
	// Client 0x418440, server 0x10005524.
	int df_FindNext(HLTFileTree hTree, char *pDirName, LTFindInfo *pInfo);
	// Writes the whole stream to a file. Client 0x4187e0, server
	// 0x10005800.
	int df_Save(DStream *hFile, char *pName);


	// ---------------------------------------------------------------- //
	// server_filemgr.cpp: the server file manager.
	// ---------------------------------------------------------------- //

	// A link in the tree list of a file manager. 0x10 bytes (Client
	// 0x4043c7, server 0x100202c4).
	struct FileTreeLink
	{
		DLink			m_Link;			// +0x00 m_pData = this (server 0x100202cc)
		HLTFileTree		m_hTree;		// +0x0c (server 0x100202d6)
	};


	#define UF_DEPENDENCIES		(1<<0)

	// A file that the server uses. 0x14 bytes (the StructBank of
	// sfm_Init, server 0x1002023c).
	struct UsedFile
	{
		// Inline in sfm_AddUsedFile (Client 0x44b3fc, server 0x10020571).
		char*			GetFilename() {return (char*)hs_GetElementKey(m_hElement, DNULL);}

		HHashElement	*m_hElement;	// +0x00 the hash table element of the file name (server 0x10020551 sfm_AddUsedFile)
		DDWORD			m_FileSize;		// +0x04 (server 0x10020536 sfm_AddUsedFile)
		DDWORD			m_FileID;		// +0x08 (server 0x1002053d sfm_AddUsedFile)
		short			m_Flags;		// +0x0c (server 0x10020529 sfm_AddUsedFile)
		FileTreeLink	*m_pTreeLink;	// +0x10 the link of the tree (server 0x10020530 sfm_AddUsedFile, 0x10020354 sfm_OpenFile2)
	};

	typedef char __check_UsedFile[(sizeof(UsedFile) == 0x14) ? 1 : -1];


	// The server file manager. sfm_Init clears 0x38 bytes (server
	// 0x10020205).
	struct ServerFileMgr
	{
		DLink			m_FileTrees;		// +0x00 FileTreeLink (server 0x10020222 sfm_Init, 0x10020407 sfm_DoesFileExist)
		DDWORD			m_CurrentFileID;	// +0x0c (server 0x10020540 sfm_AddUsedFile, 0x100205e4 sfm_ClearUsedFiles)
		HHashTable		*m_hFileTable;		// +0x10 UsedFile by name (server 0x1002021b sfm_Init)
		CServerMgr		*m_pServerMgr;		// +0x14 (server 0x10020227 sfm_Init, 0x10020557 sfm_AddUsedFile)
		ObjectBank<UsedFile> m_UsedFileBank;	// +0x18 0x20 bytes: a StructBank and the
										//       empty NullCS (server 0x1002022a sfm_Init does
										//       Init(0x40, 0x200); CServerMgr's constructor
										//       0x10020d19 sb_Init(+0x788, 0x14, 0x20), its
										//       destructor sb_Term2(.., 1))
	};

	typedef char __check_ServerFileMgr[(sizeof(ServerFileMgr) == 0x38) ? 1 : -1];


	// Client 0x44af90, server 0x10020200.
	void sfm_Init(ServerFileMgr *pMgr, CServerMgr *pServerMgr);
	// Server 0x10020249.
	void sfm_Term(ServerFileMgr *pMgr);
	// Server 0x10020295.
	void sfm_AddResources(ServerFileMgr *pMgr, char **pTrees, int nTrees, TreeType *pTreeTypes, int *nTreesLoaded);
	// sfm_OpenFile2(pMgr, pFilename, 0, 0). Server 0x10020310.
	DStream* sfm_OpenFile(ServerFileMgr *pMgr, char *pFilename);
	// Server 0x10020325.
	DStream* sfm_OpenFile2(ServerFileMgr *pMgr, char *pFilename, int bAddUsedFile, short flags);
	// Releases the stream. Server 0x100203ac.
	void sfm_CloseFile(ServerFileMgr *pMgr, DStream *pStream);
	// Server 0x100203b5.
	DRESULT sfm_CopyFile(ServerFileMgr *pMgr, char *pSrc, char *pDest);
	// Client 0x44b220, server 0x10020407.
	// Gives the link of the tree, not the tree (server 0x10020445).
	int sfm_DoesFileExist(ServerFileMgr *pMgr, char *pFilename, FileTreeLink **ppTree, DDWORD *pFileSize);
	// Server 0x1002045f.
	FileEntry* sfm_GetFileList(ServerFileMgr *pMgr, char *pDirName);
	// Returns 0 (no file), 1 (in the table) or 2 (added). Client
	// 0x44b300, server 0x100204aa.
	int sfm_AddUsedFile(ServerFileMgr *pMgr, char *pFilename, short flags, UsedFile **ppFile);
	// Server 0x100205a0.
	void sfm_ClearUsedFiles(ServerFileMgr *pMgr);
	// The file name of a used file ("" for NULL). Client 0x44b490,
	// server 0x100205eb.
	char* sfm_GetUsedFilename(ServerFileMgr *pMgr, UsedFile *pFile);


	// ---------------------------------------------------------------- //
	// client_filemgr.cpp: the client file manager (Client.exe only).
	// ---------------------------------------------------------------- //

#ifdef LT_CLIENT_BUILD

	#define FILE_ANYFILE	0			// A file in the client file trees or in the cache.
	#define FILE_CLIENTFILE	1			// A file from the client file trees.
	#define FILE_SERVERFILE	2			// A file from the server's file set (Client 0x404442).

	// The hash buckets of the client file manager.
	#define CFM_NUM_SERVERFILE_BUCKETS	100		// Client 0x404287 (file ID % 100)
	#define CFM_NUM_CLIENTFILE_BUCKETS	200		// Client 0x403f98


	// A reference to a file (the same as the 3.x FileRef).
	class FileRef
	{
	public:
		int			m_FileType;		// +0x00 FILE_ (Client 0x404442)
		char		*m_pFilename;	// +0x04 (Client 0x40445d)
		DWORD		m_FileID;		// +0x08 a WORD is used (Client 0x404447)
	};


	// A file of the client file manager. 0x28 bytes (the StructBank at
	// ClientFileMgr+0x3c; Client 0x4041a0 clears 10 dwords).
	struct FileIdentifier
	{
		DLink			m_Link;			// +0x00 m_pData = this (Client 0x4041ec)
		HLTFileTree		m_hFileTree;	// +0x0c (Client 0x4041ce)
		WORD			m_FileID;		// +0x10 (Client 0x4041c7, 0x4042b2)
		WORD			m_Unknown_0x12;	// +0x12 not known
		void			*m_pData;		// +0x14 a 0x20-byte record of the bank at +0x1c (Client 0x40431f)
		char			*m_Unknown_0x18;	// +0x18 the name (Client 0x4041c4)
		char			*m_Filename;	// +0x1c the name (Client 0x4041c1, 0x404459)
		WORD			m_NameLen;		// +0x20 strlen of the name (Client 0x4041e1)
		WORD			m_Unknown_0x22;	// +0x22 not known
		char			*m_Unknown_0x24;	// +0x24 the name (Client 0x4041be)
	};

	typedef char __check_FileIdentifier[(sizeof(FileIdentifier) == 0x28) ? 1 : -1];


	// The client file manager. 0xe78 bytes (Client 0x403ee2
	// cfm_Init). CClientMgr keeps it at +0x1044.
	struct ClientFileMgr
	{
		DLink			m_FileTrees;		// +0x000 FileTreeLink (Client 0x403f87 cfm_Init, 0x4043da cfm_AddResourceTrees)
		// +0x00c StringHolder (StdLith; Client 0x403ef7 constructor
		// 0x464fd0, 0x403f31 SetAllocSize(0x1000), 0x4041b5 AddString,
		// 0x404038 destructor in cfm_Term).
		CStringHolder	m_FilenameHolder;	// +0x00c
		// The two banks are ObjectBanks (a StructBank and the empty
		// NullCS): `new ClientFileMgr` calls sb_Init(.., size, 32) for
		// each (Client 0x403f07, 0x403f14), Init is sb_Term2 and
		// sb_Init2 (0x403f3c, 0x403f4b), `delete` calls sb_Term2(.., 1)
		// (0x404022, 0x40402d).
		ObjectBank<ClientFileIdent>	m_FileDataBank;	// +0x01c 0x20-byte records (soundmgr.h has ClientFileIdent)
		ObjectBank<FileIdentifier>	m_FileIDBank;	// +0x03c
		HLTFileTree		m_hCacheTree;		// +0x05c "c:\de_cache" (Client 0x404098 cfm_OnConnect)
		DLink			m_ServerFiles[CFM_NUM_SERVERFILE_BUCKETS];	// +0x060 (Client 0x403f70 cfm_Init, 0x4042a4)
		DLink			m_ClientFiles[CFM_NUM_CLIENTFILE_BUCKETS];	// +0x510 (Client 0x403f92 cfm_Init)
		FTClient		*m_pFTClient;		// +0xe70 the file transfer client (Client 0x4040e6 cfm_OnConnect)
		CClientMgr		*m_pClientMgr;		// +0xe74 (Client 0x403f89 cfm_Init)
	};

	typedef char __check_ClientFileMgr[(sizeof(ClientFileMgr) == 0xe78) ? 1 : -1];


	// Copies the name with a length limit, makes it upper case and
	// changes '/' to '\'. Client 0x403ea0.
	void cfm_FixFilename(char *pSrc, char *pDest, int maxLen);
	// Client 0x403ee0.
	ClientFileMgr* cfm_Init(CClientMgr *pClientMgr);
	// Client 0x403fb0.
	void cfm_Term(ClientFileMgr *pMgr);
	// Gives a packet to the file transfer client. Client 0x404050.
	void cfm_ProcessPacket(ClientFileMgr *pMgr, void *pPacket);
	// Client 0x404070.
	void cfm_OnConnect(ClientFileMgr *pMgr, void *pConnID);
	// Client 0x404280.
	FileIdentifier* cfm_FindServerFile(ClientFileMgr *pMgr, WORD fileID);
	// Client 0x4042e0.
	void cfm_OnDisconnect(ClientFileMgr *pMgr);
	// Client 0x404380.
	void cfm_AddResourceTrees(ClientFileMgr *pMgr, char **pTreeNames, int nTrees, TreeType *pTreeTypes, int *nTreesLoaded);
	// Client 0x404430.
	char* cfm_GetFilename(ClientFileMgr *pMgr, FileRef *pFileRef);
	// Client 0x404470.
	FileEntry* cfm_GetFileList(ClientFileMgr *pMgr, char *pDirName);
	// Finds or makes the ClientFileIdent of a file (typeCode is
	// compared as a byte). Client 0x4044e0.
	void* cfm_GetFileIdentifier(ClientFileMgr *pMgr, FileRef *pFileRef, int typeCode);
	// Client 0x4046d0.
	DStream* cfm_OpenFileIdent(ClientFileMgr *pMgr, ClientFileIdent *pIdent);
	// Client 0x404700.
	DStream* cfm_OpenFile(ClientFileMgr *pMgr, FileRef *pFileRef);
	// DE_OK, DE_ERROR or DE_NOTFOUND. Client 0x404790.
	DRESULT cfm_CopyFile(ClientFileMgr *pMgr, char *pSrc, char *pDest);

#endif  // LT_CLIENT_BUILD


#endif  // __FILEMGR_H__
