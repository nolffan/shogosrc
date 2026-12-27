//------------------------------------------------------------------
//
//	FILE	  : de_file.cpp
//
//	PURPOSE	  : The file trees (a directory or a rez file) and the
//              file streams of the engine (the df_ functions).
//
//	CREATED	  : Client.exe 0x417bb0..0x41891e, server.dll
//              0x100050ff..0x10005b56.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (kernel/io/src/sys/win/de_file.cpp) where 3.x has the
//              same function. 1.0 has no df_GetDirInfo,
//              df_FindClose and df_GetRawInfo.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include <io.h>
#include "filemgr.h"


// Defined in other files (to headers at integration)

	// de_memory.cpp.
	void*	dalloc_z(unsigned long size);		// Client 0x41b880, server 0x10007ea5

	// The console variable "ShowFileAccess" (the name is from 3.x):
	// 1 shows the open calls, 2 also the close calls, 4 also the reads.
	// Client 0x48b1f8, server 0x1004de00.
	extern int g_CV_ShowFileAccess;


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// The rez item and the position of the last read. A read at that
// position does not seek (CRezItm::Read with no position).
CRezItm		*g_pDeFileLastRezItm;		// Client 0x48b010, server 0x1004dc58
DDWORD		g_nDeFileLastRezPos;		// Client 0x48afc8, server 0x1004dc10



// ------------------------------------------------------------------ //
// The stream functions (inline).
// ------------------------------------------------------------------ //

// Client 0x4181c0, server 0x100058f5.
inline BaseFileStream::BaseFileStream()
{
	m_FileLen = 0;
	m_SeekOffset = 0;
	m_pFile = NULL;
	m_pTree = NULL;
	m_ErrorStatus = 0;
	m_pRezItem = NULL;
	m_nReads = 0;
	m_nBytesRead = 0;
}

// Client 0x4188c0 (in the deleting destructor), server 0x10005951.
inline BaseFileStream::~BaseFileStream()
{
	if(g_CV_ShowFileAccess >= 2)
	{
		dsi_ConsolePrint("close stream %p num reads = %u bytes read = %u", this, m_nReads, m_nBytesRead);
	}

	if(m_pTree->m_TreeType == DosTree && m_pFile)
	{
		fclose(m_pFile);
	}
}

// Client 0x4181f0, server 0x10005918.
inline DRESULT BaseFileStream::ErrorStatus()
{
	return m_ErrorStatus ? DE_ERROR : DE_OK;
}

// Client 0x418200, server 0x10005921.
inline DRESULT BaseFileStream::GetLen(unsigned long *len)
{
	*len = m_FileLen;
	return DE_OK;
}

// Client 0x418210, server 0x1000592f.
inline DRESULT BaseFileStream::Write(void *pData, unsigned long dataLen)
{
	// Can't write to these streams.
	return DE_ERROR;
}


// Client 0x418240, server 0x100059b2.
inline DRESULT DosFileStream::GetPos(unsigned long *pos)
{
	*pos = (unsigned long)ftell(m_pFile) - m_SeekOffset;
	return DE_OK;
}

// Client 0x418260, server 0x100059cd.
inline DRESULT DosFileStream::SeekTo(unsigned long offset)
{
	if(fseek(m_pFile, m_SeekOffset + offset, SEEK_SET) == 0)
	{
		return DE_OK;
	}
	else
	{
		m_ErrorStatus = 1;
		return DE_ERROR;
	}
}

// Client 0x418290, server 0x100059f3.
inline DRESULT DosFileStream::Read(void *pData, unsigned long size)
{
	unsigned long sizeRead;

	if(g_CV_ShowFileAccess >= 4)
	{
		dsi_ConsolePrint("read %u bytes from stream %p", size, this);
	}

	if(m_ErrorStatus == 1)
	{
		memset(pData, 0, size);
		return DE_ERROR;
	}

	if(size != 0)
	{
		sizeRead = fread(pData, 1, size, m_pFile);
		if(sizeRead == size)
		{
			m_nReads++;
			m_nBytesRead += sizeRead;
		}
		else
		{
			// Encountered an error while reading.
			memset(pData, 0, size);
			m_ErrorStatus = 1;
			return DE_ERROR;
		}
	}

	return DE_OK;
}


// Client 0x418330, server: a shared copy (0x10029284).
inline DRESULT RezFileStream::GetPos(unsigned long *pos)
{
	*pos = m_SeekOffset;
	return DE_OK;
}

// Client 0x418340, server 0x10005a89.
inline DRESULT RezFileStream::SeekTo(unsigned long offset)
{
	if(m_pRezItem->Seek(offset))
	{
		m_SeekOffset = offset;
		return DE_OK;
	}
	else
	{
		m_ErrorStatus = 1;
		return DE_ERROR;
	}
}

// Client 0x418370, server 0x10005ab0.
inline DRESULT RezFileStream::Read(void *pData, unsigned long size)
{
	unsigned long sizeRead;

	// RETAIL BUG: the format has two arguments (%p, %u) but the size is
	// not given. dsi_PrintToConsole reads a random value for %u.
	if(g_CV_ShowFileAccess >= 4)
	{
#ifdef LITHTECH_MODERN
		dsi_ConsolePrint("read from stream %p size %u", this, size);	// M-B51
#else
		dsi_ConsolePrint("read from stream %p size %u", this);
#endif
	}

	if(size != 0)
	{
		EnterCriticalSection((CRITICAL_SECTION*)m_pTree->m_CS);

		if(g_pDeFileLastRezItm == m_pRezItem)
		{
			if(g_nDeFileLastRezPos == m_SeekOffset)
				sizeRead = m_pRezItem->Read(pData, size);
			else
				sizeRead = m_pRezItem->Read(pData, size, m_SeekOffset);
		}
		else
		{
			sizeRead = m_pRezItem->Read(pData, size, m_SeekOffset);
		}

		LeaveCriticalSection((CRITICAL_SECTION*)m_pTree->m_CS);

		m_SeekOffset += sizeRead;
		g_pDeFileLastRezItm = m_pRezItem;
		g_nDeFileLastRezPos = m_SeekOffset;
		if(sizeRead != size)
		{
			memset(pData, 0, size);
			m_ErrorStatus = 1;
			return DE_ERROR;
		}

		m_nReads++;
		m_nBytesRead += sizeRead;
	}

	return DE_OK;
}


static ObjectBank<DosFileStream> g_DosFileStreamBank(8, 8);	// Client 0x48afd0, server 0x1004dc18
static ObjectBank<RezFileStream> g_RezFileStreamBank(8, 8);	// Client 0x48aff0, server 0x1004dc38


// LTFindInfo::m_pInternal.
struct LTFindData
{
	FileTree		*m_pTree;		// +0x000
	_finddata_t		m_Data;			// +0x004
	long			m_Handle;		// +0x11c
	CRezDir			*m_pCurDir;		// +0x120
	CRezTyp			*m_pCurTyp;		// +0x124
	CRezItm			*m_pCurItm;		// +0x128
	CRezDir			*m_pCurSubDir;	// +0x12c
};

typedef char __check_LTFindData[(sizeof(LTFindData) == 0x130) ? 1 : -1];


#define SAVEBUFSIZE		1024*16


// ------------------------------------------------------------------ //
// The streams.
// ------------------------------------------------------------------ //

// Client 0x417c50, server 0x10005171.
void DosFileStream::Release()
{
	g_DosFileStreamBank.Free(this);
}

// Client 0x417c70, server 0x10005189.
void RezFileStream::Release()
{
	g_RezFileStreamBank.Free(this);
}


// ------------------------------------------------------------------ //
// Interface functions.
// ------------------------------------------------------------------ //

// Client 0x417c90, server 0x100051a1.
void df_Init()
{
	g_pDeFileLastRezItm = NULL;
	g_nDeFileLastRezPos = 0;
}


// dsi_TermResources calls it. It is empty: the call goes to the shared
// `ret` of all the empty functions (Client 0x446920, server
// 0x1001d6f4), thus its place in the file is not known.
void df_Term()
{
}


// Client 0x417ca0, server 0x100051b0.
int df_OpenTree(char *pName, HLTFileTree &pTreePointer)
{
	_finddata_t data;
	long handle, allocSize;
	FileTree *pTree;


	pTreePointer = NULL;

	// See if it exists..
	handle = _findfirst(pName, &data);
	if(handle == -1)
		return -1;

	_findclose(handle);


	allocSize = sizeof(FileTree) + strlen(pName);
	if(data.attrib & _A_SUBDIR)
	{
		// Ok, setup a dos tree.
		pTree = (FileTree*)dalloc_z(allocSize);
		pTree->m_TreeType = DosTree;
		pTree->m_pRezMgr = NULL;
	}
	else
	{
		pTree = (FileTree*)dalloc_z(allocSize);

		pTree->m_TreeType = RezFileTree;

		pTree->m_pRezMgr = new CRezMgr;
		if(pTree->m_pRezMgr == NULL)
			return -2;

		if(!pTree->m_pRezMgr->Open(pName))
		{
			delete pTree->m_pRezMgr;
			dfree(pTree);
			return -2;
		}

		pTree->m_pRezMgr->SetDirSeparators("\\/");
		g_pDeFileLastRezItm = NULL;
		g_nDeFileLastRezPos = 0;

		InitializeCriticalSection((CRITICAL_SECTION*)pTree->m_CS);
	}

	strcpy(pTree->m_BaseName, pName);
	pTreePointer = pTree;

	return 0;
}


// Client 0x417e00, server 0x100052aa.
void df_CloseTree(HLTFileTree hTree)
{
	FileTree *pTree;

	pTree = hTree;
	if(!pTree)
		return;

	if(pTree->m_pRezMgr != NULL)
	{
		delete pTree->m_pRezMgr;
		pTree->m_pRezMgr = NULL;
		DeleteCriticalSection((CRITICAL_SECTION*)pTree->m_CS);
	}
	g_pDeFileLastRezItm = NULL;
	g_nDeFileLastRezPos = 0;

	dfree(pTree);
}


// Client 0x417e60, server 0x100052ef.
TreeType df_GetTreeType(HLTFileTree hTree)
{
	if(!hTree)
		return DosTree;

	return hTree->m_TreeType;
}


// Client 0x417e80, server 0x100052fe.
int df_GetFileInfo(HLTFileTree hTree, char *pName, LTFindInfo *pInfo)
{
	FileTree *pTree;
	_finddata_t data;
	long handle, curRet;
	char fullName[500];
	CRezItm *pRezItm;

	pTree = hTree;
	if(!pTree)
		return 0;

	if(pTree->m_TreeType == DosTree)
	{
		sprintf(fullName, "%s\\%s", pTree->m_BaseName, pName);

		handle = _findfirst(fullName, &data);
		curRet = handle;
		while(curRet != -1)
		{
			if(!(data.attrib & _A_SUBDIR))
			{
				strncpy(pInfo->m_Name, data.name, sizeof(pInfo->m_Name)-1);
				pInfo->m_Type = FILE_TYPE;
				pInfo->m_Size = data.size;
				memcpy(&pInfo->m_Date, &data.time_write, 4);

				_findclose(handle);
				return 1;
			}

			curRet = _findnext(handle, &data);
		}

		// Didn't find any files...
		_findclose(handle);
		return 0;
	}
	else
	{
		pRezItm = pTree->m_pRezMgr->GetRezFromDosPath(pName);
		if(pRezItm != NULL)
		{
			strncpy(pInfo->m_Name, pRezItm->GetName(), sizeof(pInfo->m_Name)-1);
			pInfo->m_Type = FILE_TYPE;
			pInfo->m_Size = pRezItm->GetSize();
			pInfo->m_Date = pRezItm->GetTime();
			return 1;
		}
		else
		{
			return 0;
		}
	}
}


// Client 0x417fb0, server 0x10005400. The callers give the size of
// pOutName too; the function does not use it.
int df_GetFullFilename(HLTFileTree hTree, char *pName, char *pOutName, int maxLen)
{
	FileTree *pTree;

	pTree = hTree;
	if(!pTree)
		return 0;

	if(pTree->m_TreeType != DosTree)
		return 0;

	sprintf(pOutName, "%s\\%s", pTree->m_BaseName, pName);
	return 1;
}


// Client 0x417ff0, server 0x1000542d.
DStream* df_Open(HLTFileTree hTree, char *pName, int openMode)
{
	FileTree *pTree = hTree;
	if(!pTree)
		return NULL;

	if(pTree->m_TreeType == DosTree)
	{
		char fullName[500];
		sprintf(fullName, "%s\\%s", pTree->m_BaseName, pName);

		FILE *fp = fopen(fullName, "rb");
		if(!fp)
			return NULL;

		fseek(fp, 0, SEEK_END);
		DDWORD fileLen = ftell(fp);
		fseek(fp, 0, SEEK_SET);

		// Use fp to setup the stream.
		DosFileStream *pDosStream = g_DosFileStreamBank.Allocate();
		pDosStream->m_pFile = fp;
		pDosStream->m_pTree = pTree;
		pDosStream->m_FileLen = fileLen;
		pDosStream->m_SeekOffset = 0;

		if(g_CV_ShowFileAccess >= 1)
		{
			dsi_ConsolePrint("stream %p open file %s size = %u", pDosStream, pName, fileLen);
		}

		return pDosStream;
	}
	else
	{
		CRezItm *pRezItm = pTree->m_pRezMgr->GetRezFromDosPath(pName);
		if(pRezItm == NULL)
			return NULL;

		DDWORD fileLen = pRezItm->GetSize();

		// Setup the stream.
		RezFileStream *pRezStream = g_RezFileStreamBank.Allocate();
		pRezStream->m_pRezItem = pRezItm;
		pRezStream->m_pTree = pTree;
		pRezStream->m_FileLen = fileLen;
		pRezStream->m_SeekOffset = 0;

		if(g_CV_ShowFileAccess >= 1)
		{
			dsi_ConsolePrint("stream %p open rez %s size = %u", pRezStream, pName, fileLen);
		}

		return pRezStream;
	}
}


// Client 0x418440, server 0x10005524.
int df_FindNext(HLTFileTree hTree, char *pDirName, LTFindInfo *pInfo)
{
	LTFindData *pFindData;
	char filter[400];
	FileTree *pTree;
	long curRet;
	CRezItm *pRezItm;
	CRezDir *pRezDir;
	CRezTyp *pRezTyp;
	CRezDir *pRezSubDir;
	char sItemType[5];

	if(!hTree)
		return 0;

	pTree = hTree;
	if(pTree->m_TreeType == DosTree)
	{
		if(!pInfo->m_pInternal)
		{
			sprintf(filter, "%s\\%s\\*.*", pTree->m_BaseName, pDirName);

			pFindData = (LTFindData*)dalloc(sizeof(LTFindData));
			pFindData->m_pTree = pTree;
			pFindData->m_Handle = _findfirst(filter, &pFindData->m_Data);
			curRet = pFindData->m_Handle;

			pInfo->m_pInternal = pFindData;
		}
		else
		{
			pFindData = (LTFindData*)pInfo->m_pInternal;
			curRet = _findnext(pFindData->m_Handle, &pFindData->m_Data);
		}

		// Find a valid name..
		while(1)
		{
			if(curRet == -1)
			{
				pInfo->m_pInternal = NULL;

				if(pFindData->m_Handle != -1)
					_findclose(pFindData->m_Handle);

				dfree(pFindData);
				return 0;
			}

			if(pFindData->m_Data.name[0] == '.')
			{
				curRet = _findnext(pFindData->m_Handle, &pFindData->m_Data);
			}
			else
			{
				break;
			}
		}

		// Ok, found a valid one.
		strncpy(pInfo->m_Name, pFindData->m_Data.name, sizeof(pInfo->m_Name)-1);
		memcpy(&pInfo->m_Date, &pFindData->m_Data.time_write, 4);
		pInfo->m_Size = pFindData->m_Data.size;
		pInfo->m_Type = (pFindData->m_Data.attrib & _A_SUBDIR) ? DIRECTORY_TYPE : FILE_TYPE;

		return 1;
	}
	else
	{
		// If this is the first call to FindNext then set everything up.
		if(pInfo->m_pInternal == NULL)
		{
			// Find the directory.
			pRezDir = pTree->m_pRezMgr->GetDirFromPath(pDirName);
			if(pRezDir == NULL)
				return 0;

			// Get the first type.
			pRezTyp = pRezDir->GetFirstType();
			if(pRezTyp != NULL)
				pRezItm = pRezDir->GetFirstItem(pRezTyp);
			else
				pRezItm = NULL;

			// If there were no files then get the first sub directory.
			if(pRezItm == NULL)
			{
				pRezSubDir = pRezDir->GetFirstSubDir();
				if(pRezSubDir == NULL)
					return 0;
			}
			else
			{
				pRezSubDir = NULL;
			}

			pFindData = (LTFindData*)dalloc(sizeof(LTFindData));
			pInfo->m_pInternal = pFindData;

			pFindData->m_pTree = pTree;
			pFindData->m_pCurDir = pRezDir;
			pFindData->m_pCurTyp = pRezTyp;
			pFindData->m_pCurItm = pRezItm;
			pFindData->m_pCurSubDir = pRezSubDir;
		}
		// If this is not the first call then get the next entry.
		else
		{
			pFindData = (LTFindData*)pInfo->m_pInternal;

			// Are we searching for items?
			if(pFindData->m_pCurItm != NULL)
			{
				pFindData->m_pCurItm = pFindData->m_pCurDir->GetNextItem(pFindData->m_pCurItm);

				// At the end of the items of this type, go to the next type.
				while(pFindData->m_pCurItm == NULL)
				{
					pFindData->m_pCurTyp = pFindData->m_pCurDir->GetNextType(pFindData->m_pCurTyp);

					// At the end of the types, go to the sub directories.
					if(pFindData->m_pCurTyp == NULL)
					{
						pFindData->m_pCurSubDir = pFindData->m_pCurDir->GetFirstSubDir();
						if(pFindData->m_pCurSubDir == NULL)
						{
							dfree(pInfo->m_pInternal);
							pInfo->m_pInternal = NULL;
							return 0;
						}
						break;
					}
					else
					{
						pFindData->m_pCurItm = pFindData->m_pCurDir->GetFirstItem(pFindData->m_pCurTyp);
					}
				}
			}
			// Otherwise we are searching for sub directories.
			else
			{
				pFindData->m_pCurSubDir = pFindData->m_pCurDir->GetNextSubDir(pFindData->m_pCurSubDir);
				if(pFindData->m_pCurSubDir == NULL)
				{
					dfree(pInfo->m_pInternal);
					pInfo->m_pInternal = NULL;
					return 0;
				}
			}
		}

		// Is this a resource item?
		if(pFindData->m_pCurItm != NULL)
		{
			strncpy(pInfo->m_Name, pFindData->m_pCurItm->GetName(), sizeof(pInfo->m_Name)-4);
			pTree->m_pRezMgr->TypeToStr(pFindData->m_pCurItm->GetType(), sItemType);
			strcat(pInfo->m_Name, ".");
			strcat(pInfo->m_Name, sItemType);
			pInfo->m_Date = pFindData->m_pCurItm->GetTime();
			pInfo->m_Type = FILE_TYPE;
			pInfo->m_Size = pFindData->m_pCurItm->GetSize();
		}
		// Is this a sub directory?
		else if(pFindData->m_pCurSubDir != NULL)
		{
			strncpy(pInfo->m_Name, pFindData->m_pCurSubDir->GetDirName(), sizeof(pInfo->m_Name)-1);
			pInfo->m_Date = pFindData->m_pCurSubDir->GetTime();
			pInfo->m_Type = DIRECTORY_TYPE;
			pInfo->m_Size = 0;
		}
		else
		{
			return 0;
		}

		return 1;
	}
}


// Saves the contents of a stream to a file. Returns 1 if it saved all
// of it.
// Client 0x4187e0, server 0x10005800.
int df_Save(DStream *hFile, char *pName)
{
	unsigned char *pSaveBuf;
	DDWORD nBytesSaved;
	DDWORD nAmountToRead, fileLen;
	FILE *pSaveFile;

	if(!hFile || hFile->ErrorStatus() != DE_OK)
		return 0;

	// Open the save file for writing.
	pSaveFile = fopen(pName, "wb");
	if(pSaveFile == NULL)
		return 0;

	// Allocate memory for a temp buffer.
	pSaveBuf = new unsigned char[SAVEBUFSIZE];
	if(pSaveBuf == NULL)
	{
		fclose(pSaveFile);
		return 0;
	}

	// Set to the start of the stream.
	hFile->SeekTo(0);

	nBytesSaved = 0;

	// Copy the entire file.
	hFile->GetLen(&fileLen);
	while(nBytesSaved < fileLen)
	{
		nAmountToRead = fileLen - nBytesSaved;
		if(nAmountToRead > SAVEBUFSIZE)
			nAmountToRead = SAVEBUFSIZE;

		hFile->Read(pSaveBuf, nAmountToRead);
		if(hFile->ErrorStatus() != DE_OK)
			break;

		if(fwrite(pSaveBuf, nAmountToRead, 1, pSaveFile) != 1)
			break;
		else
			nBytesSaved += nAmountToRead;
	}

	delete [] pSaveBuf;

	fclose(pSaveFile);

	if(nBytesSaved != fileLen)
		return 0;
	else
		return 1;
}
