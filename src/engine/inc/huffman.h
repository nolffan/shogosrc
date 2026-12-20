//------------------------------------------------------------------
//
//	FILE	  : huffman.h
//
//	PURPOSE	  : The Huffman compression of the update packets
//              (huffman.cpp). The server compresses the packets that
//              it sends with one of two tables (Net_G.tbl for the
//              guaranteed packets, Net_U.tbl for the unguaranteed
//              packets), and the client uncompresses them with the
//              same tables. CHuffCounter counts the bytes of the
//              packets and writes a new table (MeasurePackets).
//
//	NOTE	  : LithTech 1.5 and later do not have this code. All the
//              names are ours. The addresses are Client.exe and
//              server.dll.
//
//------------------------------------------------------------------

#ifndef __HUFFMAN_H__
#define __HUFFMAN_H__


	class DStream;
	class CCompressTable;


	// The code of one byte value (8 bytes). The first bit of the code is
	// bit 0 of m_Bits[0].
	struct HuffCode
	{
		DBYTE			m_Bits[6];		// +0x00 up to 48 bits
		DBYTE			m_nBits;		// +0x06 the number of bits
		DBYTE			m_Unused;		// +0x07
	};


	// A node of the decoder tree (0x10 bytes). CCompressTable::Load
	// reads the tree into one array (CCompressTable::m_Nodes); node 0 is
	// the root.
	class CHuffNode
	{
	public:

						CHuffNode();	// Client 0x4260e0, server 0x1000e2f1

		// Reads this node and its children (pre-order). *pIndex is the
		// index of the last node that is in use.
		BOOL			Load(CCompressTable *pTable, DStream *pStream, DDWORD *pIndex);	// Client 0x4260f0, server 0x1000e2ff

		// Puts the code of each leaf into the table of the codes.
		void			FillTable(CCompressTable *pTable, HuffCode code);	// Client 0x4261a0, server 0x1000e384

	public:

		DBYTE			m_Value;		// +0x00 the byte value (leaves)
		CHuffNode		*m_pParent;		// +0x04
		CHuffNode		*m_pChildren[2];	// +0x08 bit 0, bit 1
	};


	// The compression table of one kind of packet (0x814 bytes).
	// servermgr.cpp and shellnet.cpp load one for the guaranteed and
	// one for the unguaranteed packets.
	class CCompressTable
	{
	public:

						CCompressTable();						// Client 0x426250, server 0x1000e401

		// Reads the tree (a D_WORD node count, then the nodes) and makes
		// the table of the codes.
		BOOL			Load(DStream *pStream);					// Client 0x4262f0, server 0x1000e41b

		// The first 3 bits of the output are the number of unused bits in
		// the last byte. *pOutLen is the size of pOut on input. Returns
		// FALSE if the codes do not fit.
		BOOL			Compress(DBYTE *pIn, DDWORD inLen, DBYTE *pOut, DDWORD *pOutLen);	// Client 0x4263e0, server 0x1000e48d

		// Server.dll does not have it.
		BOOL			Uncompress(DBYTE *pIn, DDWORD inLen, DBYTE *pOut, DDWORD *pOutLen);	// Client 0x426500

	public:

		// The statistics (ShowCompressionRatios: m_nCompressedBytes /
		// m_nUncompressedBytes). Both start at 1.
		DDWORD			m_nCompressedBytes;		// +0x000 the smaller of the two sizes
		DDWORD			m_nUncompressedBytes;	// +0x004
		HuffCode		m_Codes[256];			// +0x008
		CMoArray<CHuffNode>	m_Nodes;			// +0x808 (server: the destructor SetSize(0), 0x100262f3)
	};


	// A node of the tree that CHuffCounter makes (0x10 bytes).
	class CHuffBuildNode
	{
	public:

						CHuffBuildNode();							// Client 0x426580, server 0x1000e578
						CHuffBuildNode(DDWORD count, DBYTE value);	// Client 0x426590, server 0x1000e588

		// Writes this node and its children in the format of
		// CHuffNode::Load.
		void			Save(DStream *pStream);						// Client 0x4265b0, server 0x1000e5a2

		// This node and all the nodes below it.
		DDWORD			CountNodes();								// Client 0x426620, server 0x1000e5fb

	public:

		DDWORD			m_Count;		// +0x00 the number of bytes
		DBYTE			m_Value;		// +0x04
		CHuffBuildNode	*m_pChildren[2];	// +0x08
	};


	// The byte counts of the packets (0x400 bytes; CPacketMeasure).
	class CHuffCounter
	{
	public:

		DRESULT			Clear();									// Client 0x426650, server 0x1000e624
		DRESULT			AddData(DBYTE *pData, DDWORD len);			// Client 0x426660, server 0x1000e637

		// Makes the tree of the counts and writes it.
		BOOL			SaveTree(DStream *pStream);					// Client 0x4266a0, server 0x1000e65d

	public:

		DDWORD			m_Counts[256];	// +0x000
	};


	// The size checks.
	typedef char HUFFMAN_SIZE_CHECK1[(sizeof(HuffCode) == 8) ? 1 : -1];
	typedef char HUFFMAN_SIZE_CHECK2[(sizeof(CHuffNode) == 0x10) ? 1 : -1];
	typedef char HUFFMAN_SIZE_CHECK3[(sizeof(CCompressTable) == 0x814) ? 1 : -1];
	typedef char HUFFMAN_SIZE_CHECK4[(sizeof(CHuffBuildNode) == 0x10) ? 1 : -1];
	typedef char HUFFMAN_SIZE_CHECK5[(sizeof(CHuffCounter) == 0x400) ? 1 : -1];


#endif  // __HUFFMAN_H__
