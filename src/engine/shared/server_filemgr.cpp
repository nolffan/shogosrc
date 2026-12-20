//------------------------------------------------------------------
//
//	FILE	  : server_filemgr.cpp
//
//	PURPOSE	  : The server file manager: the file trees of the server,
//              and the table of the files that the server uses (the
//              clients get these files with the file transfer).
//
//	RANGES	  : Client.exe 0x44af90..0x44b4ac (12 functions),
//              server.dll 0x10020200..0x10020600 (12 functions).
//              The last function (sfm_GetUsedFilename, Client 0x44b490,
//              server 0x100205eb) is in the SPLIT.md range of
//              serverde_impl.cpp (P9) and server_interface.cpp.
//
//	NOTE	  : The survey's name for this file is ?server_filemgr.cpp.
//              The name is LithTech 3.x's (IServerFileMgr). The sfm_
//              names are ours.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "filemgr.h"
#include "servermgr.h"
#include "s_client.h"
#include "dhashtable.h"
#include "ftserv.h"


// Defined in other files (to headers at integration)
extern char	g_EmptyString[];		// Client 0x489d18, server 0x1004d8d4 (owner not known)

// The file list of the trees (Client 0x42a600, server 0x100107c0;
// impl_common.cpp; the 3.x name).
FileEntry*	ic_GetFileList(HLTFileTree *pTrees, int nTrees, char *pDirName);


#define MAX_FILETREES_TO_SEARCH	30


// Client 0x44af90, server 0x10020200.
void sfm_Init(ServerFileMgr *pMgr, CServerMgr *pServerMgr)
{
	memset(pMgr, 0, sizeof(ServerFileMgr));

	pMgr->m_hFileTable = hs_CreateHashTable(500, HASH_FILENAME);
	dl_TieOff(&pMgr->m_FileTrees);
	pMgr->m_pServerMgr = pServerMgr;
	pMgr->m_UsedFileBank.Init(64, 512);
}


// Client 0x44afe0, server 0x10020249.
void sfm_Term(ServerFileMgr *pMgr)
{
	FileTreeLink *pLink;
	DLink *pCur, *pNext;

	sfm_ClearUsedFiles(pMgr);

	if (pMgr->m_hFileTable)
	{
		hs_DestroyHashTable(pMgr->m_hFileTable);
		pMgr->m_hFileTable = DNULL;
	}

	pCur = pMgr->m_FileTrees.m_pNext;
	while (pCur != &pMgr->m_FileTrees)
	{
		pNext = pCur->m_pNext;
		pLink = (FileTreeLink*)pCur->m_pData;

		df_CloseTree(pLink->m_hTree);
		dfree(pLink);

		pCur = pNext;
	}

	dl_TieOff(&pMgr->m_FileTrees);
}


// Opens each tree and adds it to the list. pTreeTypes can be NULL.
// Client 0x44b040, server 0x10020295.
void sfm_AddResources(ServerFileMgr *pMgr, char **pTrees, int nTrees, TreeType *pTreeTypes, int *nTreesLoaded)
{
	int i;
	int nLoaded;
	HLTFileTree hTree;
	FileTreeLink *pLink;

	nLoaded = 0;
	for (i=0; i < nTrees; i++)
	{
		if (df_OpenTree(pTrees[i], hTree) == 0)
		{
			pLink = (FileTreeLink*)dalloc(sizeof(FileTreeLink));
			pLink->m_Link.m_pData = pLink;
			pLink->m_hTree = hTree;
			dl_Insert(&pMgr->m_FileTrees, &pLink->m_Link);

			if (pTreeTypes)
			{
				pTreeTypes[nLoaded] = df_GetTreeType(hTree);
			}

			++nLoaded;
		}
	}

	*nTreesLoaded = nLoaded;
}


// Client 0x44b0f0, server 0x10020310.
DStream* sfm_OpenFile(ServerFileMgr *pMgr, char *pFilename)
{
	return sfm_OpenFile2(pMgr, pFilename, 0, 0);
}


// Opens a file: first from the tree of a used file, then from the first
// tree that has it. Client 0x44b110, server 0x10020325.
DStream* sfm_OpenFile2(ServerFileMgr *pMgr, char *pFilename, int bAddUsedFile, short flags)
{
	HHashElement *hElement;
	UsedFile *pFile;
	DLink *pCur;
	FileTreeLink *pLink;
	DStream *pStream;

	hElement = hs_FindElement(pMgr->m_hFileTable, pFilename, strlen(pFilename)+1);
	if (hElement)
	{
		pFile = (UsedFile*)hs_GetElementUserData(hElement);
		if (pFile)
		{
			return df_Open(pFile->m_pTreeLink->m_hTree, pFilename, 0);
		}
	}

	for (pCur=pMgr->m_FileTrees.m_pNext; pCur != &pMgr->m_FileTrees; pCur=pCur->m_pNext)
	{
		pLink = (FileTreeLink*)pCur->m_pData;
		pStream = df_Open(pLink->m_hTree, pFilename, 0);
		if (pStream)
		{
			if (bAddUsedFile)
			{
				sfm_AddUsedFile(pMgr, pFilename, flags, DNULL);
			}

			return pStream;
		}
	}

	return DNULL;
}


// Client 0x44b1b0, server 0x100203ac.
void sfm_CloseFile(ServerFileMgr *pMgr, DStream *pStream)
{
	pStream->Release();
}


// Copies a file of the trees to a file on the disk.
// Client 0x44b1c0, server 0x100203b5.
DRESULT sfm_CopyFile(ServerFileMgr *pMgr, char *pSrc, char *pDest)
{
	DLink *pCur;
	FileTreeLink *pLink;
	DStream *pStream;
	int status;

	for (pCur=pMgr->m_FileTrees.m_pNext; pCur != &pMgr->m_FileTrees; pCur=pCur->m_pNext)
	{
		pLink = (FileTreeLink*)pCur->m_pData;
		pStream = df_Open(pLink->m_hTree, pSrc, 0);
		if (pStream)
		{
			status = df_Save(pStream, pDest);
			pStream->Release();
			return status ? DE_OK : DE_ERROR;
		}
	}

	return DE_NOTFOUND;
}


// Client 0x44b220, server 0x10020407.
int sfm_DoesFileExist(ServerFileMgr *pMgr, char *pFilename, FileTreeLink **ppTree, DDWORD *pFileSize)
{
	DLink *pCur;
	FileTreeLink *pLink;
	LTFindInfo info;

	for (pCur=pMgr->m_FileTrees.m_pNext; pCur != &pMgr->m_FileTrees; pCur=pCur->m_pNext)
	{
		pLink = (FileTreeLink*)pCur->m_pData;
		if (df_GetFileInfo(pLink->m_hTree, pFilename, &info))
		{
			if (ppTree)
				*ppTree = pLink;

			if (pFileSize)
				*pFileSize = info.m_Size;

			return 1;
		}
	}

	return 0;
}


// The files of a directory, in the first 30 trees.
// Client 0x44b2a0, server 0x1002045f.
FileEntry* sfm_GetFileList(ServerFileMgr *pMgr, char *pDirName)
{
	HLTFileTree trees[MAX_FILETREES_TO_SEARCH];
	int nTrees;
	DLink *pCur;

	if (!pMgr)
		return DNULL;

	nTrees = 0;
	for (pCur=pMgr->m_FileTrees.m_pNext; pCur != &pMgr->m_FileTrees; pCur=pCur->m_pNext)
	{
		trees[nTrees] = ((FileTreeLink*)pCur->m_pData)->m_hTree;
		++nTrees;

		if (nTrees >= MAX_FILETREES_TO_SEARCH)
			break;
	}

	return ic_GetFileList(trees, nTrees, pDirName);
}


// Client 0x44b300, server 0x100204aa.
int sfm_AddUsedFile(ServerFileMgr *pMgr, char *pFilename, short flags, UsedFile **ppFile)
{
	UsedFile *pFile;
	HHashElement *hElement;
	DDWORD strLen, fileSize;
	FileTreeLink *pTreeLink;
	DLink *pCur, *pListHead;
	Client *pClient;

	if (ppFile)
		*ppFile = DNULL;

	strLen = strlen(pFilename);

	hElement = hs_FindElement(pMgr->m_hFileTable, pFilename, strLen+1);
	if (hElement)
	{
		pFile = (UsedFile*)hs_GetElementUserData(hElement);
		if (ppFile)
			*ppFile = pFile;

		return 1;
	}

	if (!sfm_DoesFileExist(pMgr, pFilename, &pTreeLink, &fileSize))
		return 0;

	// Set up the new file.
	pFile = pMgr->m_UsedFileBank.Allocate();

	hElement = hs_AddElement(pMgr->m_hFileTable, pFilename, strlen(pFilename)+1);
	pFile->m_Flags = flags;
	pFile->m_pTreeLink = pTreeLink;
	pFile->m_FileSize = fileSize;
	pFile->m_FileID = pMgr->m_CurrentFileID++;
	hs_SetElementUserData(hElement, pFile);
	pFile->m_hElement = hElement;

	if (ppFile)
		*ppFile = pFile;

	// Tell the file transfer servers of the clients about the file.
	pListHead = &pMgr->m_pServerMgr->m_Clients.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pClient = (Client*)pCur->m_pData;
		fts_AddFile((FTServ*)pClient->m_hFTServ, pFile->GetFilename(),
			pFile->m_FileSize, pFile->m_FileID, pFile->m_Flags);
	}

	return 2;
}


// Client 0x44b430, server 0x100205a0.
void sfm_ClearUsedFiles(ServerFileMgr *pMgr)
{
	HHashIterator *hIterator;
	HHashElement *hElement;
	UsedFile *pFile;

	hIterator = hs_GetFirstElement(pMgr->m_hFileTable);
	while (hIterator)
	{
		hElement = hs_GetNextElement(hIterator);

		pFile = (UsedFile*)hs_GetElementUserData(hElement);
		pMgr->m_UsedFileBank.Free(pFile);
		hs_RemoveElement(pMgr->m_hFileTable, hElement);
	}

	pMgr->m_CurrentFileID = 0;
}


// Client 0x44b490, server 0x100205eb.
char* sfm_GetUsedFilename(ServerFileMgr *pMgr, UsedFile *pFile)
{
	if (pFile)
		return (char*)hs_GetElementKey(pFile->m_hElement, DNULL);
	else
		return g_EmptyString;
}
