// ftclient.cpp -- package P5 (src/engine/SPLIT.md).
// Client.exe 0x421f90..0x4223ed (6 functions and the packet COMDATs
// ReadType<D_WORD> 0x4221a0, ReadType<DDWORD> 0x422220,
// WriteType<D_WORD> 0x4222a0). server.dll has only the empty
// clienthack_OnNewFile.
//------------------------------------------------------------------
//
//	FILE	  : ftclient.cpp
//
//	PURPOSE	  : The file transfer client. It gets the file
//              descriptions from the server and answers with the
//              status of each file.
//
//	NOTE	  : The survey's ?ftclient-ftserv range is two files:
//              the packet COMDATs of this file (Client 0x4221a0..
//              0x4223ed) come before ftserv.cpp's first function
//              (fts_Init, Client 0x4223f0). The function names are
//              from the LithTech 3.x engine (shared/src/ftclient.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "packet.h"
#include "netmgr.h"
#include "ftclient.h"
#include "ftbase.h"


#ifdef LT_CLIENT_BUILD


// ----------------------------------------------------------------------- //
// Structures.
// ----------------------------------------------------------------------- //

// 0x28 bytes (ftc_Init, Client 0x421f90).
struct FTClient
{
	// The current file.
	void			*m_pCurFile;		// +0x00
	D_WORD			m_CurFileID;		// +0x04

	FTCInitStruct	m_Init;				// +0x08

	void			*m_pUserData1;		// +0x24
};


// The last client that ftc_Init made. Client 0x48b288.
static FTClient *g_pFTClient = DNULL;


// ----------------------------------------------------------------------- //
// Interface functions.
// ----------------------------------------------------------------------- //

// Client 0x421f90.
FTClient* ftc_Init(FTCInitStruct *pStruct)
{
	FTClient *pClient;

	pClient = (FTClient*)dalloc(sizeof(FTClient));
	if (pClient)
	{
		memset(pClient, 0, sizeof(FTClient));
		memcpy(&pClient->m_Init, pStruct, sizeof(FTCInitStruct));
		g_pFTClient = pClient;
	}

	return pClient;
}


// Client 0x421fd0.
void ftc_Term(FTClient *pClient)
{
	if (!pClient)
		return;

	if (pClient->m_pCurFile)
		pClient->m_Init.m_CloseFileFn(pClient, pClient->m_pCurFile, pClient->m_CurFileID);

	dfree(pClient);
	g_pFTClient = DNULL;
}


// Client 0x422010.
void* ftc_GetUserData(FTClient *pClient)
{
	if (!pClient)
		return DNULL;

	return pClient->m_pUserData1;
}


// Client 0x422020.
void ftc_SetUserData(FTClient *pClient, void *pUser)
{
	if (pClient)
		pClient->m_pUserData1 = pUser;
}


// Client 0x422030. Reads the file descriptions (STC_FILEDESC) and
// answers with one CTS_FILESTATUS word for each file. The answer
// goes out in parts when the packet is full.
void ftc_ProcessPacket(FTClient *pClient, CPacket *pPacket)
{
	DDWORD i, fileID, fileSize;
	char *pFilename;

	// NEAR: retail calls ReadType<D_WORD>, ReadType<DDWORD> and
	// WriteType<D_WORD> out of line (the COMDATs at 0x4221a0, 0x422220,
	// 0x4222a0); ours expands them (the inline budget).

	if (!pClient)
		return;

	if ((pPacket->m_Data[0] & 0x3F) != STC_FILEDESC)
		return;

	CPacketRef cResponse = (CPacket*)packet_Get();

	for (i=0; i < 5000; i++)
	{
		if (pPacket->BytesLeft() == 0)
			break;

		fileID = pPacket->ReadType((D_WORD)0);
		fileSize = pPacket->ReadType((DDWORD)0);
		pFilename = pPacket->ReadStringPtr();

		if (pClient->m_Init.m_OnNewFileFn(pClient, pFilename, fileSize, fileID) == NF_HAVEFILE)
			fileID |= 0x8000;

		// Send the full packet.
		if (cResponse->GetSpaceLeft() < sizeof(D_WORD)*2)
		{
			cResponse->m_Data[0] = CTS_FILESTATUS;
			pClient->m_Init.m_pNetMgr->SendPacket(cResponse, pClient->m_Init.m_ConnID, 0x80);
			cResponse->Reset();
		}

		cResponse->WriteType((D_WORD)fileID);
	}

	if ((cResponse->m_DataLen - 1) > 0)
	{
		cResponse->m_Data[0] = CTS_FILESTATUS;
		pClient->m_Init.m_pNetMgr->SendPacket(cResponse, pClient->m_Init.m_ConnID, 0x80);
	}
}


// Client 0x422170.
void clienthack_OnNewFile(D_WORD fileID, DDWORD fileSize, char *pFilename)
{
	if (g_pFTClient)
		g_pFTClient->m_Init.m_OnNewFileFn(g_pFTClient, pFilename, fileSize, fileID);
}


#else	// LT_SERVER_BUILD


// server.dll: the server has no local client. The linker shares this
// empty body (server 0x1001d6f4) with the other empty functions.
void clienthack_OnNewFile(D_WORD fileID, DDWORD fileSize, char *pFilename)
{
}


#endif
