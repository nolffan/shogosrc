//------------------------------------------------------------------
//
//	FILE	  : client_filemgr.cpp
//
//	PURPOSE	  : The client file manager: the client file trees, the
//              files of the server (by file ID) and the file cache.
//
//	CREATED	  : Client.exe 0x403ea0..0x40483c.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (client/src/client_filemgr.cpp, a class there). The 1.0
//              engine uses C functions with the prefix cfm_ (ours).
//              The last function (Client 0x404800) is not file manager
//              code, but it is before client_ticks.cpp's first function
//              and it has no data of its own: it can be a file of its
//              own.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "filemgr.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "de_world.h"
#include "console.h"
#include "soundmgr.h"


// Defined in other files (to headers at integration)

	// filetransfer.cpp: the file transfer client (names from 3.x).
	struct FTCInitStruct
	{
		int			(*m_NewFileFn)(FTClient *hClient, char *pFilename, DDWORD fileSize, DDWORD fileID);	// +0x00
		int			(*m_Fn_0x04)();						// +0x04 (Client 0x4042d0 here)
		void		(*m_Fn_0x08)();						// +0x08
		void		(*m_Fn_0x0c)();						// +0x0c
		void		(*m_Fn_0x10)();						// +0x10
		void		*m_pNetMgr;							// +0x14 &CClientMgr::m_NetMgr
		void		*m_ConnID;							// +0x18
	};

	FTClient*	ftc_Init(FTCInitStruct *pStruct);					// Client 0x421f90
	void		ftc_Term(FTClient *hClient);						// Client 0x421fd0
	void*		ftc_GetUserData(FTClient *hClient);					// Client 0x422010
	void		ftc_SetUserData(FTClient *hClient, void *pUser);	// Client 0x422020
	void		ftc_ProcessPacket(FTClient *hClient, void *pPacket);	// Client 0x422030

	// impl_common.cpp (the 3.x name). Client 0x42a600.
	FileEntry*	ic_GetFileList(HLTFileTree *pTrees, int nTrees, char *pDirName);

	// game_serialize.cpp's range (name ours). Client 0x422dbc.
	DBOOL		i_IntersectSegment(IntersectQuery *pQuery, IntersectInfo *pInfo, WorldBsp *pWorldBsp, DBOOL bServer);

	// Client 0x489d18 (owner not known).
	extern char	g_EmptyString[];


// ------------------------------------------------------------------ //
// Definitions.
// ------------------------------------------------------------------ //

// The most trees that cfm_GetFileList gives to ic_GetFileList.
#define MAX_FILELIST_TREES		40

// The longest name that the hash of the client files uses.
#define MAX_HASHNAME_LEN		32000


// ------------------------------------------------------------------ //
// Internal functions.
// ------------------------------------------------------------------ //

// Client 0x404220. Gives the tree link of the first tree that has the
// file, or NULL.
static FileTreeLink* cfm_FindInFileTrees(ClientFileMgr *pMgr, char *pFilename)
{
	DLink *pCur;
	FileTreeLink *pTreeLink;
	LTFindInfo info;

	for (pCur=pMgr->m_FileTrees.m_pNext; pCur != &pMgr->m_FileTrees; pCur=pCur->m_pNext)
	{
		pTreeLink = (FileTreeLink*)pCur->m_pData;
		if (df_GetFileInfo(pTreeLink->m_hTree, pFilename, &info))
			return pTreeLink;
	}

	return DNULL;
}


// Client 0x404100. The file transfer client calls it for each file
// that the server uses.
static int cfm_OnNewFile(FTClient *hClient, char *pFilename, DDWORD fileSize, DDWORD fileID)
{
	ClientFileMgr *pMgr;
	FileTreeLink *pTreeLink;
	FileIdentifier *pIdent;
	char fixedName[512];

	pMgr = (ClientFileMgr*)ftc_GetUserData(hClient);

	pTreeLink = cfm_FindInFileTrees(pMgr, pFilename);
	if (!pTreeLink)
	{
		con_WhitePrintf("Unable to find server file: %s", pFilename);
		return 0;
	}

	cfm_FixFilename(pFilename, fixedName, 512);

	// Is it already there?
	if (cfm_FindServerFile(pMgr, (WORD)fileID))
		return 0;

	pIdent = pMgr->m_FileIDBank.Allocate();
	memset(pIdent, 0, sizeof(FileIdentifier));

	pIdent->m_Unknown_0x18 = pIdent->m_Filename = pIdent->m_Unknown_0x24 =
		pMgr->m_FilenameHolder.AddString(fixedName, TRUE);
	pIdent->m_FileID = (WORD)fileID;
	pIdent->m_hFileTree = pTreeLink->m_hTree;
	pIdent->m_NameLen = (WORD)strlen(fixedName);
	pIdent->m_Link.m_pData = pIdent;

	dl_Insert(&pMgr->m_ServerFiles[fileID % CFM_NUM_SERVERFILE_BUCKETS], &pIdent->m_Link);
	return 0;
}


// Client 0x4042d0 (a file transfer callback).
static int cfm_ReturnZero()
{
	return 0;
}


// Three empty file transfer callbacks. The linker shares one `ret` for
// them (Client 0x402a70), but cfm_OnConnect uses three addresses: they
// are three functions.
static void cfm_NullFn1()
{
}

static void cfm_NullFn2()
{
}

static void cfm_NullFn3()
{
}


// ------------------------------------------------------------------ //
// Interface functions.
// ------------------------------------------------------------------ //

// Client 0x403ea0.
void cfm_FixFilename(char *pSrc, char *pDest, int maxLen)
{
	strncpy(pDest, pSrc, maxLen);
	pDest[maxLen-1] = 0;
	strupr(pDest);

	while (*pDest)
	{
		if (*pDest == '/')
			*pDest = '\\';

		pDest++;
	}
}


// Client 0x403ee0.
ClientFileMgr* cfm_Init(CClientMgr *pClientMgr)
{
	ClientFileMgr *pMgr;
	DDWORD i;

	pMgr = new ClientFileMgr;

	pMgr->m_hCacheTree = DNULL;
	pMgr->m_pFTClient = DNULL;

	pMgr->m_FilenameHolder.SetAllocSize(4096);
	pMgr->m_FileDataBank.Init(64, 1024);
	pMgr->m_FileIDBank.Init(128, 1024);

	for (i=0; i < CFM_NUM_SERVERFILE_BUCKETS; i++)
		dl_TieOff(&pMgr->m_ServerFiles[i]);

	pMgr->m_pClientMgr = pClientMgr;
	dl_TieOff(&pMgr->m_FileTrees);

	for (i=0; i < CFM_NUM_CLIENTFILE_BUCKETS; i++)
		dl_TieOff(&pMgr->m_ClientFiles[i]);

	return pMgr;
}


// Client 0x403fb0.
void cfm_Term(ClientFileMgr *pMgr)
{
	DLink *pCur, *pNext;
	DDWORD i;

	if (!pMgr)
		return;

	cfm_OnDisconnect(pMgr);

	// Free the file trees.
	pCur = pMgr->m_FileTrees.m_pNext;
	while (pCur != &pMgr->m_FileTrees)
	{
		pNext = pCur->m_pNext;
		df_CloseTree(((FileTreeLink*)pCur->m_pData)->m_hTree);
		dfree(pCur->m_pData);
		pCur = pNext;
	}

	// Free the client files.
	for (i=0; i < CFM_NUM_CLIENTFILE_BUCKETS; i++)
	{
		pCur = pMgr->m_ClientFiles[i].m_pNext;
		while (pCur != &pMgr->m_ClientFiles[i])
		{
			pNext = pCur->m_pNext;
			pMgr->m_FileDataBank.Free((ClientFileIdent*)pCur->m_pData);
			pCur = pNext;
		}
	}

	delete pMgr;
}


// Client 0x404050.
void cfm_ProcessPacket(ClientFileMgr *pMgr, void *pPacket)
{
	if (pMgr)
		ftc_ProcessPacket(pMgr->m_pFTClient, pPacket);
}


// Client 0x404070.
void cfm_OnConnect(ClientFileMgr *pMgr, void *pConnID)
{
	FTCInitStruct initStruct;
	DDWORD i;

	if (!pMgr)
		return;

	// Set up the server file list.
	for (i=0; i < CFM_NUM_SERVERFILE_BUCKETS; i++)
		dl_TieOff(&pMgr->m_ServerFiles[i]);

	// Set up the cache tree.
	df_OpenTree("c:\\de_cache", pMgr->m_hCacheTree);

	// Start the file transfer client.
	initStruct.m_pNetMgr = pMgr->m_pClientMgr->m_NetMgr;
	initStruct.m_ConnID = pConnID;
	initStruct.m_NewFileFn = cfm_OnNewFile;
	initStruct.m_Fn_0x04 = cfm_ReturnZero;
	initStruct.m_Fn_0x08 = cfm_NullFn1;
	initStruct.m_Fn_0x0c = cfm_NullFn2;
	initStruct.m_Fn_0x10 = cfm_NullFn3;

	pMgr->m_pFTClient = ftc_Init(&initStruct);
	ftc_SetUserData(pMgr->m_pFTClient, pMgr);
}


// Client 0x404280.
FileIdentifier* cfm_FindServerFile(ClientFileMgr *pMgr, WORD fileID)
{
	DLink *pList, *pCur;
	FileIdentifier *pIdent;
	WORD index;

	index = fileID % CFM_NUM_SERVERFILE_BUCKETS;
	pList = &pMgr->m_ServerFiles[index];
	for (pCur=pList->m_pNext; pCur != pList; pCur=pCur->m_pNext)
	{
		pIdent = (FileIdentifier*)pCur->m_pData;
		if (pIdent->m_FileID == fileID)
			return pIdent;
	}

	return DNULL;
}


// Client 0x4042e0.
void cfm_OnDisconnect(ClientFileMgr *pMgr)
{
	DLink *pList, *pCur, *pNext;
	FileIdentifier *pIdent;
	DDWORD i;

	if (!pMgr)
		return;

	if (pMgr->m_hCacheTree)
	{
		df_CloseTree(pMgr->m_hCacheTree);
		pMgr->m_hCacheTree = DNULL;
	}

	// Free the server files.
	pList = pMgr->m_ServerFiles;
	for (i=CFM_NUM_SERVERFILE_BUCKETS; i; i--)
	{
		pCur = pList->m_pNext;
		while (pCur != pList)
		{
			pIdent = (FileIdentifier*)pCur->m_pData;
			pNext = pCur->m_pNext;

			if (pIdent->m_pData)
				pMgr->m_FileDataBank.Free((ClientFileIdent*)pIdent->m_pData);

			dl_Remove(pCur);
			pMgr->m_FileIDBank.Free(pIdent);

			pCur = pNext;
		}

		pList++;
	}

	if (pMgr->m_pFTClient)
	{
		ftc_Term(pMgr->m_pFTClient);
		pMgr->m_pFTClient = DNULL;
	}
}


// Client 0x404380.
void cfm_AddResourceTrees(ClientFileMgr *pMgr, char **pTreeNames, int nTrees, TreeType *pTreeTypes, int *nTreesLoaded)
{
	FileTreeLink *pTreeLink;
	HLTFileTree hTree;
	int nLoaded, i;

	if (!pMgr)
		return;

	nLoaded = 0;
	for (i=0; i < nTrees; i++)
	{
		df_OpenTree(pTreeNames[i], hTree);
		if (hTree)
		{
			pTreeLink = (FileTreeLink*)dalloc(sizeof(FileTreeLink));
			pTreeLink->m_hTree = hTree;
			pTreeLink->m_Link.m_pData = pTreeLink;
			dl_Insert(&pMgr->m_FileTrees, &pTreeLink->m_Link);

			if (pTreeTypes)
				pTreeTypes[nLoaded] = df_GetTreeType(hTree);

			nLoaded++;
		}
	}

	if (nTreesLoaded)
		*nTreesLoaded = nLoaded;
}


// Client 0x404430.
char* cfm_GetFilename(ClientFileMgr *pMgr, FileRef *pFileRef)
{
	FileIdentifier *pIdent;

	if (!pMgr)
		return g_EmptyString;

	if (pFileRef->m_FileType == FILE_SERVERFILE)
	{
		pIdent = cfm_FindServerFile(pMgr, (WORD)pFileRef->m_FileID);
		if (pIdent)
			return pIdent->m_Filename;

		return g_EmptyString;
	}

	return pFileRef->m_pFilename;
}


// Client 0x404470.
FileEntry* cfm_GetFileList(ClientFileMgr *pMgr, char *pDirName)
{
	HLTFileTree trees[MAX_FILELIST_TREES];
	DLink *pCur;
	int nTrees;

	if (!pMgr)
		return DNULL;

	nTrees = 0;
	for (pCur=pMgr->m_FileTrees.m_pNext; pCur != &pMgr->m_FileTrees; pCur=pCur->m_pNext)
	{
		trees[nTrees] = ((FileTreeLink*)pCur->m_pData)->m_hTree;
		nTrees++;
		if (nTrees >= MAX_FILELIST_TREES)
			break;
	}

	return ic_GetFileList(trees, nTrees, pDirName);
}


// Client 0x4044e0. Finds or makes the file record of a file.
void* cfm_GetFileIdentifier(ClientFileMgr *pMgr, FileRef *pFileRef, int typeCode)
{
	FileIdentifier *pIdent;
	ClientFileIdent *pFile;
	FileTreeLink *pTreeLink;
	DLink *pList, *pCur;
	char *pFilename;
	char fixedName[256];
	char *pChar;
	DDWORD hashCode, i;
	DDWORD nameLen;

	if (!pMgr)
		return DNULL;

	if (pFileRef->m_FileType == FILE_SERVERFILE)
	{
		pIdent = cfm_FindServerFile(pMgr, (WORD)pFileRef->m_FileID);
		if (!pIdent)
			return DNULL;

		if (pIdent->m_hFileTree == pMgr->m_hCacheTree)
		{
			// RETAIL BUG: when the cached file has no record of this type,
			// pFilename is used without a value (it is not set on this
			// path).
			pFile = (ClientFileIdent*)pIdent->m_pData;
			if (pFile && pFile->m_TypeCode == (DBYTE)typeCode)
				return pFile;
		}
		else
		{
			pFilename = pIdent->m_Filename;
		}
	}
	else
	{
		pFilename = pFileRef->m_pFilename;
	}

	cfm_FixFilename(pFilename, fixedName, 256);

	// Get the hash code of the name.
	hashCode = 0;
	nameLen = 0;
	pChar = fixedName;
	for (i=0; i < MAX_HASHNAME_LEN; i++)
	{
		if (!*pChar)
			break;

		hashCode += *pChar * i;
		pChar++;
		nameLen++;
	}

	// Is it already there?
	// NEAR: retail computes the bucket address as `lea 0x144(%edx,%edx,2)`;
	// ours is `add $0x6c,%edx; lea (%edx,%edx,2)` (one byte less).
	pList = &pMgr->m_ClientFiles[hashCode % CFM_NUM_CLIENTFILE_BUCKETS];
	for (pCur=pList->m_pNext; pCur != pList; pCur=pCur->m_pNext)
	{
		pFile = (ClientFileIdent*)pCur->m_pData;
		if (pFile->m_NameLen == (D_WORD)nameLen &&
			strcmp(pFile->m_Filename, fixedName) == 0 &&
			pFile->m_TypeCode == (DBYTE)typeCode)
		{
			return pFile;
		}
	}

	pTreeLink = cfm_FindInFileTrees(pMgr, fixedName);
	if (!pTreeLink)
		return DNULL;

	pFile = pMgr->m_FileDataBank.Allocate();
	memset(pFile, 0, sizeof(ClientFileIdent));

	pFile->m_hFileTree = pTreeLink->m_hTree;
	pFile->m_NameLen = (D_WORD)nameLen;
	pFile->m_FileID = 0xFFFF;
	pFile->m_Link.m_pData = pFile;
	pFile->m_TypeCode = (DBYTE)typeCode;
	pFile->m_Filename = pMgr->m_FilenameHolder.AddString(fixedName, TRUE);

	dl_Insert(pList, &pFile->m_Link);
	return pFile;
}


// Client 0x4046d0.
DStream* cfm_OpenFileIdent(ClientFileMgr *pMgr, ClientFileIdent *pIdent)
{
	if (!pMgr)
		return DNULL;

	return df_Open(pIdent->m_hFileTree, pIdent->m_Filename, DFOPEN_READ);
}


// Client 0x404700.
DStream* cfm_OpenFile(ClientFileMgr *pMgr, FileRef *pFileRef)
{
	FileIdentifier *pIdent;
	FileTreeLink *pTreeLink;
	DLink *pCur;
	DStream *pStream;

	if (!pMgr)
		return DNULL;

	if (pFileRef->m_FileType == FILE_SERVERFILE)
	{
		pIdent = cfm_FindServerFile(pMgr, (WORD)pFileRef->m_FileID);
		if (!pIdent)
			return DNULL;

		return df_Open(pIdent->m_hFileTree, pIdent->m_Filename, DFOPEN_READ);
	}

	// Look in the client file trees.
	for (pCur=pMgr->m_FileTrees.m_pNext; pCur != &pMgr->m_FileTrees; pCur=pCur->m_pNext)
	{
		pTreeLink = (FileTreeLink*)pCur->m_pData;
		pStream = df_Open(pTreeLink->m_hTree, pFileRef->m_pFilename, DFOPEN_READ);
		if (pStream)
			return pStream;
	}

	// Look in the cache.
	if (pFileRef->m_FileType == FILE_ANYFILE)
	{
		pStream = df_Open(pMgr->m_hCacheTree, pFileRef->m_pFilename, DFOPEN_READ);
		if (pStream)
			return pStream;
	}

	return DNULL;
}


// Client 0x404790. Copies a file of the client file trees to a file.
DRESULT cfm_CopyFile(ClientFileMgr *pMgr, char *pSrc, char *pDest)
{
	DLink *pCur;
	FileTreeLink *pTreeLink;
	DStream *pStream;
	int status;

	if (!pMgr)
		return DE_ERROR;

	for (pCur=pMgr->m_FileTrees.m_pNext; pCur != &pMgr->m_FileTrees; pCur=pCur->m_pNext)
	{
		pTreeLink = (FileTreeLink*)pCur->m_pData;
		pStream = df_Open(pTreeLink->m_hTree, pSrc, DFOPEN_READ);
		if (pStream)
		{
			status = df_Save(pStream, pDest);
			pStream->Release();
			return status ? DE_OK : DE_ERROR;
		}
	}

	return DE_NOTFOUND;
}


// Client 0x404800 (name ours): ClientDE::IntersectSegment (the ClientDE
// table, Client 0x406ea3). FALSE when there is no world.
DBOOL ci_IntersectSegment(ClientIntersectQuery *pQuery, ClientIntersectInfo *pInfo)
{
	if (g_pClientMgr && g_pClientMgr->m_pCurShell &&
		g_pClientMgr->m_pCurShell->m_pWorld && g_pClientMgr->m_pCurShell->m_pWorld->m_pWorldBsp)
	{
		return i_IntersectSegment(pQuery, pInfo, g_pClientMgr->m_pCurShell->m_pWorld->m_pWorldBsp, FALSE);
	}

	return FALSE;
}
