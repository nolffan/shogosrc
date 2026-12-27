//------------------------------------------------------------------
//
//	FILE	  : packet.cpp
//
//	PURPOSE	  : The free list of the packets (packet_Get gives a
//              packet, CPacket::Free gives it back) and the raw and
//              string reads and writes of CPacket.
//
//	CREATED	  : Client.exe 0x43fc40..0x4401f2; server.dll
//              0x1001ad5f..0x1001affb. Then the packet measure and the
//              packet compression: Client 0x440200..0x440420, server
//              0x1001affc..0x1001b11c (see the note at that code).
//
//	NOTE	  : Ours (packet.h). The file starts with the static
//              constructor of g_FreePackets (the .CRT$XCU entries:
//              Client 0x43fc40, server 0x1001ad5f). Server 0x1001afb3
//              is CMultiLinkList<CPacket*>::AddHead (a COMDAT of
//              MultiLinkList.h). server.dll has no AddPacket (no
//              caller).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "packet.h"
#include "huffman.h"
#include "streamsim.h"


// ------------------------------------------------------------------ //
// The packet measure (names ours).
// ------------------------------------------------------------------ //

// The byte counts of the packets that the server sends, for a new
// compression table (the console variable MeasurePackets). s_client.cpp
// has its own copy of this class (to a header at integration).
class CPacketMeasure
{
public:
					CPacketMeasure(char *pFilename);
					~CPacketMeasure();
	void			MeasurePacket(CPacket *pPacket);
	void			AddData(DBYTE *pData, DDWORD len);
	void			Init();
	void			Save();

	CHuffCounter	*m_pTable;		// +0x00
	char			*m_pFilename;	// +0x04
};


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// Client 0x48bf08, server 0x1004e078.
CMultiLinkList<CPacket*> g_FreePackets;

// Client 0x48bf10, server 0x1004e080.
int g_PacketInitCount;

// Client 0x48bf14, server 0x1004e084.
DDWORD g_nPacketsAllocated;


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x43fc80, server 0x1001ad93.
void packet_Init()
{
	++g_PacketInitCount;
}


// Client 0x43fc90, server 0x1001ad9a.
void packet_Term()
{
	MPOS pos;
	CPacket *pPacket;

	if (g_PacketInitCount > 0)
	{
		--g_PacketInitCount;
		if (g_PacketInitCount == 0)
		{
			pos = g_FreePackets.GetHeadPosition();
			while (pos)
			{
				pPacket = g_FreePackets.GetNext(pos);
				delete pPacket;
			}

			g_FreePackets.RemoveAll();
			g_nPacketsAllocated = 0;
		}
	}
}


// Client 0x43fcf0, server 0x1001aded.
CPacketRef packet_Get()
{
	CPacket *pPacket;

	if (g_FreePackets.GetSize() > 0)
	{
		pPacket = g_FreePackets.GetHead();
		g_FreePackets.RemoveAt(&pPacket->m_FreeLink);
	}
	else
	{
		pPacket = new CPacket;
		if (pPacket)
			++g_nPacketsAllocated;
	}

	if (pPacket)
		pPacket->Init(PACKET_DEFAULTSIZE, PACKET_DEFAULTSIZE);

	return CPacketRef(pPacket);
}


// Client 0x43fee0, server 0x1001ae5b. The packet goes back to the free
// list.
void CPacket::Free()
{
	g_FreePackets.AddHead(this, &m_FreeLink);
}


// Client 0x43ff40. Adds the data of pPacket (without its id byte).
BOOL CPacket::AddPacket(CPacket *pPacket)
{
	if (GetSpaceLeft() >= (pPacket->m_DataLen - 1))
	{
		WriteRaw(&pPacket->m_Data.GetArray()[1], pPacket->m_DataLen - 1);
		return TRUE;
	}

	return FALSE;
}


// Client 0x43ff90, server 0x1001ae6b. The string at the read position.
// The position moves past its terminator.
char* CPacket::ReadStringPtr()
{
#ifdef LITHTECH_MODERN
	// M-B35: the string must stop in the data of the message.
	char *pRet;
	DDWORD end;

	end = m_DataLen;
	if (end > m_Data.GetSize())
		end = m_Data.GetSize();

	if (m_Pos >= end)
	{
		m_Flags |= PACKETFLAG_READOVERFLOW;
		return g_EmptyString;
	}

	pRet = (char*)&m_Data.GetArray()[m_Pos];
	while (m_Pos < end && m_Data.GetArray()[m_Pos] != 0)
		m_Pos++;

	if (m_Pos < end)
	{
		m_Pos++;
	}
	else
	{
		// No terminator: put one after the data, or on its last byte.
		m_Flags |= PACKETFLAG_READOVERFLOW;
		if (end < m_Data.GetSize())
			m_Data.GetArray()[end] = 0;
		else
			m_Data.GetArray()[end - 1] = 0;
	}

	return pRet;
#else
	char *pRet;

	pRet = (char*)&m_Data.GetArray()[m_Pos];
	while (m_Pos < m_MaxDataLen && m_Pos < m_Data.GetSize() && m_Data.GetArray()[m_Pos] != 0)
		m_Pos++;

	m_Pos++;
	return pRet;
#endif
}


// Client 0x43ffe0, server 0x1001aea6.
// RETAIL BUG: the read stops at m_MaxDataLen, not at m_DataLen: it can
// read bytes that nobody wrote.
void CPacket::ReadRaw(void *pData, D_WORD len)
{
#ifdef LITHTECH_MODERN
	// M-B35: only the bytes of the message. The bytes that are not there
	// are 0, but never more bytes than retail copied (the caller can have
	// a buffer of the size of a packet).
	int nBytes, nLeft, nMax;

	nLeft = (int)m_DataLen - m_Pos;
	if (nLeft > (int)m_Data.GetSize() - m_Pos)
		nLeft = (int)m_Data.GetSize() - m_Pos;
	if (nLeft < 0)
		nLeft = 0;

	nBytes = len;
	if (nBytes > nLeft)
	{
		nMax = (int)m_MaxDataLen - m_Pos;
		if (nMax > nBytes)
			nMax = nBytes;

		nBytes = nLeft;
		if (nMax > nBytes)
			memset((DBYTE*)pData + nBytes, 0, nMax - nBytes);

		m_Flags |= PACKETFLAG_READOVERFLOW;
	}

	memcpy(pData, &m_Data.GetArray()[m_Pos], nBytes);
	m_Pos += (D_WORD)nBytes;
#else
	D_WORD nBytes;

	nBytes = len;
	if ((m_Pos + len) >= m_MaxDataLen)
		nBytes = m_MaxDataLen - m_Pos;

	if ((m_Pos + nBytes) >= (D_WORD)m_Data.GetSize())
		nBytes = (D_WORD)m_Data.GetSize() - m_Pos;

	memcpy(pData, &m_Data.GetArray()[m_Pos], nBytes);
	m_Pos += nBytes;
#endif
}


// Client 0x440060, server 0x1001af04.
void CPacket::WriteString(char *pStr)
{
	char zero;

	if (pStr)
	{
		WriteRaw(pStr, strlen(pStr) + 1);
	}
	else
	{
		zero = 0;
		WriteRaw(&zero, 1);
	}
}


// Client 0x4400a0, server 0x1001af37.
void CPacket::WriteRaw(void *pData, D_WORD len)
{
	D_WORD nBytes;

	nBytes = len;
	if ((m_Pos + len) >= m_MaxDataLen)
		nBytes = m_MaxDataLen - m_Pos;

	while ((m_Pos + nBytes) >= (D_WORD)m_Data.GetSize())
		m_Data.Append(0);

	memcpy(&m_Data.GetArray()[m_Pos], pData, nBytes);
	m_Pos += nBytes;
	m_DataLen += nBytes;
}



// ------------------------------------------------------------------ //
// The packet measure and the packet compression (names ours). Client
// 0x440200..0x440420, server 0x1001affc..0x1001b11c. Possibly a
// separate file in retail (between packet.cpp and parse_world_info.cpp
// in the link order); nothing in the binaries shows the boundary.
// ------------------------------------------------------------------ //

// Client 0x440200, server 0x1001affc.
CPacketMeasure::CPacketMeasure(char *pFilename)
{
	m_pTable = NULL;
	m_pFilename = pFilename;
}


// The destructor. Its place in the file is not the same in the two
// binaries: server.dll has it after the constructor, Client.exe after
// Init. The same source does not give both orders (the compiler keeps
// the source order), thus the body is a macro and each build has its own
// copy in the correct place.
#define CPM_DESTRUCTOR_BODY \
	if (m_pTable) \
	{ \
		delete m_pTable; \
		m_pTable = NULL; \
	}

#ifndef LT_CLIENT_BUILD
// Server 0x1001b00b.
CPacketMeasure::~CPacketMeasure()
{
	CPM_DESTRUCTOR_BODY
}
#endif


// Client 0x440220, server 0x1001b020. Counts the bytes of the packet
// (without its id byte).
void CPacketMeasure::MeasurePacket(CPacket *pPacket)
{
	if (pPacket->m_DataLen > 1)
		AddData(&pPacket->m_Data.GetArray()[1], pPacket->m_DataLen - 1);
}


// Client 0x440250, server 0x1001b040.
void CPacketMeasure::AddData(DBYTE *pData, DDWORD len)
{
	if (m_pTable)
		m_pTable->AddData(pData, len);
}


// Client 0x440270, server 0x1001b056.
void CPacketMeasure::Init()
{
	if (!m_pTable)
	{
		m_pTable = new CHuffCounter;
		if (m_pTable)
			m_pTable->Clear();
	}
}


#ifdef LT_CLIENT_BUILD
// Client 0x4402a0.
CPacketMeasure::~CPacketMeasure()
{
	CPM_DESTRUCTOR_BODY
}
#endif


// Client 0x4402c0, server 0x1001b078. Writes the tree of the counts to
// m_pFilename.
void CPacketMeasure::Save()
{
	DStream *pStream;

	if (m_pTable)
	{
		pStream = streamsim_Open(m_pFilename, "wb");
		if (pStream)
		{
			m_pTable->SaveTree(pStream);
			pStream->Release();
		}
	}
}


// Client 0x440300, server 0x1001b0a8. Compresses the data of the packet
// (without its id byte) if the result is smaller.
BOOL ct_CompressPacket(CCompressTable *pTable, CPacket *pPacket)
{
	DBYTE outData[0x2000];
	DDWORD outLen;
	DBYTE *pData;
	DDWORD dataLen;

	if (pPacket->m_DataLen > 1)
	{
		pData = &pPacket->m_Data.GetArray()[1];
		dataLen = pPacket->m_DataLen - 1;

		outLen = sizeof(outData);
		if (pTable->Compress(pData, dataLen, outData, &outLen) && outLen < dataLen)
		{
			memcpy(pData, outData, outLen);
			pPacket->m_Pos = pPacket->m_DataLen = (D_WORD)(outLen + 1);
			return TRUE;
		}
	}

	return FALSE;
}


#ifdef LT_CLIENT_BUILD

// Client 0x440390. Uncompresses the data of the packet (without its id
// byte). Then the read position is at the start.
// RETAIL BUG: the return value of Uncompress is not examined.
BOOL ct_UncompressPacket(CCompressTable *pTable, CPacket *pPacket)
{
	DBYTE outData[0x2000];
	DDWORD outLen;
	DBYTE *pData;

	if (pPacket->m_DataLen > 1)
	{
		pData = &pPacket->m_Data.GetArray()[1];

		outLen = sizeof(outData);
#ifdef LITHTECH_MODERN
		// M-B36: a damaged packet.
		if (!pTable->Uncompress(pData, pPacket->m_DataLen - 1, outData, &outLen))
			return FALSE;

#else
		pTable->Uncompress(pData, pPacket->m_DataLen - 1, outData, &outLen);
#endif
		if ((outLen + 1) <= pPacket->m_Data.GetSize())
		{
			memcpy(pData, outData, outLen);
			pPacket->m_Pos = 1;
			pPacket->m_DataLen = (D_WORD)(outLen + 1);
			return TRUE;
		}
	}

	return FALSE;
}

#endif
