// ftserv.cpp -- package P5 (src/engine/SPLIT.md).
// Client.exe 0x4223f0..0x422d7b (15 functions and the COMDAT
// WriteType<DDWORD> 0x422c30); server.dll 0x1000ae2d..0x1000b6d2
// (17 functions and 6 COMDATs).
//------------------------------------------------------------------
//
//	FILE	  : ftserv.cpp
//
//	PURPOSE	  : The file transfer server. The server makes one for
//              each client. It tells the client about the files of
//              the world, and sends the files that the client does
//              not have.
//
//	NOTE	  : The function names are from the LithTech 3.x engine
//              (shared/src/ftserv.cpp). The functions are in the
//              retail order. The out-of-line copies of the inline
//              functions come after their first user (server.dll).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "packet.h"
#include "netmgr.h"
#include "ftserv.h"
#include "ftbase.h"
#include "ftclient.h"
#include "StringHolder.h"
#include "object_bank.h"


// ----------------------------------------------------------------------- //
// Defines.
// ----------------------------------------------------------------------- //

// The transfer states (FTServ::m_State).
#define FTSTATE_NONE			0
#define FTSTATE_TRANSFERRING	1

// The bytes in one data block (MAX_PACKET_LEN - 40).
#define FTS_BLOCKSIZE			(0x400 - 40)


// ----------------------------------------------------------------------- //
// Structures.
// ----------------------------------------------------------------------- //

// 0x1c bytes (ObjectBank<FTFile>: sb_Init 0x1c, server 0x1000aecf).
struct FTFile
{
	DLink		m_Link;			// +0x00 m_pData = this
	DDWORD		m_FileID;		// +0x0c
	DDWORD		m_FileSize;		// +0x10
	char		*m_Filename;	// +0x14 not a copy
	D_WORD		m_Flags;		// +0x18 FFLAG_
};


// 0x7c bytes (fts_Init: `new` 0x7c, server 0x1000ae30).
struct FTServ
{
	CStringHolder		m_Strings;				// +0x00 (not used)
	ObjectBank<FTFile>	m_FTFileBank;			// +0x10

	// All the files. A file goes out of the list when the client has it.
	DLink				m_Files;				// +0x30

	int					m_nNeededFiles;			// +0x3c
	int					m_nTotalFiles;			// +0x40

	int					m_State;				// +0x44 FTSTATE_
	DDWORD				m_ServerFlags;			// +0x48 FTSFLAG_
	float				m_BytesPerSecond;		// +0x4c
	float				m_TimeDelta;			// +0x50 the time since the last data block

	FTSInitStruct		m_InitStruct;			// +0x54

	void				*m_UserData1;			// +0x68

	// The current file transfer.
	DStream				*m_pCurFileStream;		// +0x6c
	FTFile				*m_pCurFile;			// +0x70
	DDWORD				m_nUnverifiedBlocks;	// +0x74
	DDWORD				m_nBytesLeft;			// +0x78
};

typedef char __check_FTServ[(sizeof(FTServ) == 0x7c) ? 1 : -1];


// ----------------------------------------------------------------------- //
// Internal helpers.
// ----------------------------------------------------------------------- //

static void fts_RemoveFile(FTServ *pServ, FTFile *pFile);
static FTFile* fts_FindFileByID(FTServ *pServ, D_WORD fileID);
static FTFile* fts_FindFileToSend(FTServ *pServ);
static void fts_MaybeSendDataBlock(FTServ *pServ);


// The bytes of the description of a file in a STC_FILEDESC packet.
inline int fts_FileDescLen(FTFile *pFile)
{
	return sizeof(D_WORD) + sizeof(DDWORD) + strlen(pFile->m_Filename);
}


// Sends a packet to the client of the file server (name ours). Only
// fts_FlushAddedFiles uses it, for its last send: in Client.exe the call
// out of this inline function takes one of the expansions of the inline
// budget, so the second WriteType of fts_WriteFileDesc stays a call, as
// retail (packet.h, the inline order).
inline void fts_SendPacket(FTServ *pServ, CPacket *pPacket)
{
	pServ->m_InitStruct.m_pNetMgr->SendPacket(pPacket, pServ->m_InitStruct.m_ConnID, 0x80);
}


// Server 0x1000b049 (out of line). Puts the packet id and the
// description of pFile in the packet.
inline void fts_WriteFileDesc(FTServ *pServ, FTFile *pFile, CPacket *pPacket)
{
	pPacket->m_Data[0] = STC_FILEDESC;
	pPacket->WriteType((D_WORD)pFile->m_FileID);
	pPacket->WriteType((DDWORD)pFile->m_FileSize);
	pPacket->WriteString(pFile->m_Filename);
}


// ----------------------------------------------------------------------- //
// Interface functions.
// ----------------------------------------------------------------------- //

// Client 0x4223f0, server 0x1000ae2d. The FTServ constructor is
// server 0x1000aec2 (out of line).
FTServ* fts_Init(FTSInitStruct *pStruct, DDWORD flags)
{
	FTServ *pRet;

	pRet = new FTServ;

	pRet->m_nNeededFiles = 0;
	pRet->m_nTotalFiles = 0;
	pRet->m_State = 0;
	pRet->m_ServerFlags = flags;
	pRet->m_TimeDelta = 0.0f;
	pRet->m_UserData1 = DNULL;
	pRet->m_pCurFileStream = DNULL;
	pRet->m_pCurFile = DNULL;
	pRet->m_nUnverifiedBlocks = 0;
	pRet->m_nBytesLeft = 0;

	pRet->m_Strings.SetAllocSize(4096);
	pRet->m_FTFileBank.Init(128, 128);

	memcpy(&pRet->m_InitStruct, pStruct, sizeof(FTSInitStruct));
	dl_TieOff(&pRet->m_Files);
	pRet->m_State = FTSTATE_NONE;

	// RETAIL BUG: this clears the flags that the caller gave, thus
	// FTSFLAG_LOCAL, FTSFLAG_ONLYSENDNEEDED and FTSFLAG_DONTSENDANYTHING
	// have no effect. LithTech 3.x removed this line ("models loaded
	// more than once in single player games").
	pRet->m_ServerFlags = 0;

	pRet->m_BytesPerSecond = 100000.0f;	// As fast as possible.

	return pRet;
}


// Client 0x4224a0, server 0x1000aede. The scalar deleting destructor
// is server 0x1000af00 (out of line).
void fts_Term(FTServ *pServ)
{
	fts_ClearFiles(pServ);
	fts_StopTransfer(pServ);
	delete pServ;
}


// Client 0x4224e0, server 0x1000af2b.
void* fts_GetUserData(FTServ *pServ)
{
	if (pServ)
		return pServ->m_UserData1;
	else
		return DNULL;
}


// Client 0x4224f0, server 0x1000af3a.
void fts_SetUserData(FTServ *pServ, void *pUser)
{
	if (pServ)
		pServ->m_UserData1 = pUser;
}


// Client 0x422500, server 0x1000af4a.
DDWORD fts_GetNumNeededFiles(FTServ *pServ)
{
	if (pServ)
		return pServ->m_nNeededFiles;
	else
		return 0;
}


// Client 0x422510, server 0x1000af59.
DDWORD fts_GetNumTotalFiles(FTServ *pServ)
{
	if (pServ)
		return pServ->m_nTotalFiles;
	else
		return 0;
}


// Client 0x422520, server 0x1000af68.
int fts_AddFile(FTServ *pServ, char *pFilename, DDWORD fileSize, DDWORD fileID, D_WORD flags)
{
	CPacketRef cPacket;
	FTFile *pFile;

	if (!pServ)
		return 0;

	pFile = pServ->m_FTFileBank.Allocate();
	pFile->m_FileID = fileID;
	pFile->m_Link.m_pData = pFile;
	pFile->m_Flags = flags;
	pFile->m_FileSize = fileSize;
	pFile->m_Filename = pFilename;

	if (pFile->m_Flags & FFLAG_NEEDED)
	{
		// The needed files go first in the list.
		dl_Insert(&pServ->m_Files, &pFile->m_Link);
		++pServ->m_nNeededFiles;
	}
	else
	{
		dl_Insert(pServ->m_Files.m_pPrev, &pFile->m_Link);
	}

	// Tell the client about this file.
	if (!(flags & FFLAG_SENDWAIT))
	{
		cPacket = packet_Get();
		CPacket *pPacket = cPacket;
		fts_WriteFileDesc(pServ, pFile, pPacket);
		pServ->m_InitStruct.m_pNetMgr->SendPacket(pPacket, pServ->m_InitStruct.m_ConnID, 0x80);
	}

	if (pServ->m_ServerFlags & FTSFLAG_LOCAL)
		clienthack_OnNewFile(fileID, fileSize, pFilename);

	++pServ->m_nTotalFiles;
	return 1;
}


// Client 0x4226f0, server 0x1000b07c. Sends the descriptions of the
// FFLAG_SENDWAIT files, as many in one packet as it can hold.
void fts_FlushAddedFiles(FTServ *pServ)
{
	CPacketRef cPacket;
	DLink *pCur;
	FTFile *pFile;

	if (!pServ)
		return;

	cPacket = packet_Get();

	for (pCur=pServ->m_Files.m_pNext; pCur != &pServ->m_Files; pCur=pCur->m_pNext)
	{
		pFile = (FTFile*)pCur->m_pData;
		if (pFile->m_Flags & FFLAG_SENDWAIT)
		{
			// Send the full packet.
			if (fts_FileDescLen(pFile) >= cPacket->GetSpaceLeft())
			{
				pServ->m_InitStruct.m_pNetMgr->SendPacket(cPacket, pServ->m_InitStruct.m_ConnID, 0x80);
				cPacket->Reset();
			}

			fts_WriteFileDesc(pServ, pFile, cPacket);
			pFile->m_Flags &= ~FFLAG_SENDWAIT;
		}
	}

	if ((cPacket->m_DataLen - 1) > 0)
	{
		fts_SendPacket(pServ, cPacket);
	}
}


// Client 0x422800, server 0x1000b15f. Does not remove the file that
// goes to the client now.
void fts_ClearFiles(FTServ *pServ)
{
	DLink *pCur, *pNext;
	FTFile *pFile;

	pCur = pServ->m_Files.m_pNext;
	while (pCur != &pServ->m_Files)
	{
		pNext = pCur->m_pNext;

		pFile = (FTFile*)pCur->m_pData;
		if (!(pFile->m_Flags & FFLAG_TRANSFERRING))
		{
			fts_RemoveFile(pServ, pFile);
		}

		pCur = pNext;
	}
}


// Client 0x422840, server 0x1000b18f. Removes the file and decrements
// the counts.
static void fts_RemoveFile(FTServ *pServ, FTFile *pFile)
{
	--pServ->m_nTotalFiles;
	if (pFile->m_Flags & FFLAG_NEEDED)
		--pServ->m_nNeededFiles;

	dl_Remove(&pFile->m_Link);
	pServ->m_FTFileBank.Free(pFile);
}


// Client 0x422880, server 0x1000b1bd.
void fts_StopTransfer(FTServ *pServ)
{
	CPacketRef cPacket;

	if (pServ && pServ->m_State == FTSTATE_TRANSFERRING)
	{
		cPacket = packet_Get();
		cPacket->m_Data[0] = STC_CANCELFILETRANSFER;
		pServ->m_InitStruct.m_pNetMgr->SendPacket(cPacket, pServ->m_InitStruct.m_ConnID, 0x80);

		pServ->m_InitStruct.m_CloseFn(pServ, pServ->m_pCurFileStream);
		pServ->m_pCurFile->m_Flags &= ~FFLAG_TRANSFERRING;
		pServ->m_pCurFile = DNULL;
		pServ->m_pCurFileStream = DNULL;
		pServ->m_State = FTSTATE_NONE;
	}
}


// Client 0x422910, server 0x1000b23b.
BOOL fts_ProcessPacket(FTServ *pServ, CPacket *pPacket)
{
	D_WORD fileID;
	FTFile *pFile;
	DBYTE packetID;

	// One if/else chain in which each arm returns, also the inner
	// test: the compiler then puts the shared `return TRUE` after the
	// loop, as retail.
	packetID = pPacket->m_Data[0] & 0x3F;
	if (packetID == CTS_FILESTATUS)
	{
		while (pPacket->BytesLeft() > 0)
		{
			fileID = pPacket->ReadType((D_WORD)0);

			pFile = fts_FindFileByID(pServ, (D_WORD)(fileID & ~0x8000));
			if (pFile)
			{
#ifdef LITHTECH_MODERN
				// M-B38: not the file that goes to the client now. The
				// transfer uses it.
				if (fileID & 0x8000)
				{
					if (pFile != pServ->m_pCurFile)
						fts_RemoveFile(pServ, pFile);
				}
#else
				if (fileID & 0x8000)
					fts_RemoveFile(pServ, pFile);
#endif
				else
					pFile->m_Flags |= FFLAG_CLIENTWANTS;
			}
		}

		return TRUE;
	}
	else if (packetID == CTS_DATARECEIVED)
	{
		if (pServ->m_State == FTSTATE_TRANSFERRING)
		{
			pServ->m_nUnverifiedBlocks = 0;
			return TRUE;
		}
		else
		{
			return TRUE;
		}
	}
	else
	{
		return FALSE;
	}
}


// Client 0x422a20, server 0x1000b2be.
static FTFile* fts_FindFileByID(FTServ *pServ, D_WORD fileID)
{
	DLink *pCur;
	FTFile *pFile;

	for (pCur=pServ->m_Files.m_pNext; pCur != &pServ->m_Files; pCur=pCur->m_pNext)
	{
		pFile = (FTFile*)pCur->m_pData;
		if (pFile->m_FileID == fileID)
			return pFile;
	}

	return DNULL;
}


// Client 0x422a50, server 0x1000b2e5.
void fts_Update(FTServ *pServ, float timeDelta)
{
	FTFile *pFile;
	DStream *pStream;
	int todo;

	if (!pServ)
		return;

	if (pServ->m_State == FTSTATE_NONE)
	{
		// Is there a file to send?
		pFile = fts_FindFileToSend(pServ);
		if (pFile)
		{
			pServ->m_TimeDelta = 0.0f;

			if (pServ->m_ServerFlags & FTSFLAG_DONTSENDANYTHING)
				return;

			if (pServ->m_ServerFlags & FTSFLAG_ONLYSENDNEEDED)
			{
				if (!(pFile->m_Flags & FFLAG_NEEDED))
				{
					return;
				}
			}

			pStream = pServ->m_InitStruct.m_OpenFn(pServ, pFile->m_Filename);
			if (pStream)
			{
				// Start the transfer.
				pFile->m_Flags |= FFLAG_TRANSFERRING;
				pServ->m_pCurFile = pFile;
				pServ->m_pCurFileStream = pStream;
				pServ->m_State = FTSTATE_TRANSFERRING;
				pServ->m_nUnverifiedBlocks = 0;
				pServ->m_nBytesLeft = pFile->m_FileSize;
			}
			else
			{
				todo = pServ->m_InitStruct.m_CantOpenFileFn(pServ, pFile->m_Filename);
				if (todo == TODO_REMOVEFILE)
				{
					// RETAIL BUG: this does not decrement m_nTotalFiles
					// and m_nNeededFiles (fts_RemoveFile does).
#ifdef LITHTECH_MODERN
					fts_RemoveFile(pServ, pFile);	// M-B38
#else
					dl_Remove(&pFile->m_Link);
					pServ->m_FTFileBank.Free(pFile);
#endif
				}
			}
		}
	}
	else if (pServ->m_State == FTSTATE_TRANSFERRING)
	{
		pServ->m_TimeDelta += timeDelta;
		fts_MaybeSendDataBlock(pServ);
	}
}


// Client 0x422b10, server 0x1000b386. The first file that the client
// asked for.
static FTFile* fts_FindFileToSend(FTServ *pServ)
{
	DLink *pCur;
	FTFile *pFile;

	for (pCur=pServ->m_Files.m_pNext; pCur != &pServ->m_Files; pCur=pCur->m_pNext)
	{
		pFile = (FTFile*)pCur->m_pData;
		if (pFile->m_Flags & FFLAG_CLIENTWANTS)
			return pFile;
	}

	return DNULL;
}


// Client 0x422b40, server 0x1000b3a5. Sends the next data block of the
// current file if the rate and the acknowledgements let it.
static void fts_MaybeSendDataBlock(FTServ *pServ)
{
	CPacketRef cPacket;
	DBYTE tempData[0x400];
	DDWORD sendSize;
	BOOL bDone;

	sendSize = FTS_BLOCKSIZE;

	if (pServ->m_nUnverifiedBlocks == NUM_UNVERIFIED_BLOCKS)
	{
		// Wait for the acknowledgement.
		return;
	}

	cPacket = packet_Get();

	if ((float)sendSize / pServ->m_TimeDelta <= pServ->m_BytesPerSecond)
	{
		cPacket->m_Data[0] = STC_FILEBLOCK;

		bDone = FALSE;
		if (sendSize >= pServ->m_nBytesLeft)
		{
			bDone = TRUE;
			sendSize = pServ->m_nBytesLeft;
		}

		// RETAIL BUG: m_nBytesLeft does not decrease. Thus a file of
		// more than FTS_BLOCKSIZE bytes never completes: each block
		// reads on, and the server sends data past the end of the
		// file.
		pServ->m_pCurFileStream->Read(tempData, sendSize);
		cPacket->WriteRaw(tempData, (D_WORD)sendSize);
		pServ->m_InitStruct.m_pNetMgr->SendPacket(cPacket, pServ->m_InitStruct.m_ConnID, 0x80);
#ifdef LITHTECH_MODERN
		pServ->m_nBytesLeft -= sendSize;	// M-B38
#endif

		if (bDone)
		{
			fts_RemoveFile(pServ, pServ->m_pCurFile);
			pServ->m_pCurFile = DNULL;

			pServ->m_InitStruct.m_CloseFn(pServ, pServ->m_pCurFileStream);
			pServ->m_pCurFileStream = DNULL;
#ifdef LITHTECH_MODERN

			// M-B38: the transfer is at its end. In retail the state stays
			// and the next update reads from the stream that is closed.
			pServ->m_State = FTSTATE_NONE;
#endif
		}

		++pServ->m_nUnverifiedBlocks;
		pServ->m_TimeDelta = 0.0f;
	}
}
