//------------------------------------------------------------------
//
//	FILE	  : huffman.cpp
//
//	PURPOSE	  : The Huffman compression of the update packets: the
//              compression tables (CCompressTable) and the byte counter
//              that makes a new table (CHuffCounter).
//
//	CREATED	  : For the Shogo engine decompilation.
//
//	NOTE	  : In both binaries. Client.exe 0x4260e0..0x4269f6,
//              server.dll 0x1000e2f1..0x1000e937. LithTech 1.5 and
//              later do not have this code, thus the names (also the
//              name of the file) are ours. The link order puts this
//              file between geomroutines.cpp and impl_common.cpp.
//
//              The out of line CMoArray functions after
//              CHuffCounter::SaveTree are COMDATs of Dynarray.h (this
//              file is their first user): Client 0x426900
//              (CMoArray<CHuffBuildNode*>::Insert; the linker folds the
//              other pointer arrays into it), 0x4269e0 (_InitArray);
//              server 0x1000e78f..0x1000e937.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "huffman.h"


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// The masks that clear one bit of a byte. Client 0x483248, server
// 0x10047778. (Retail has three more copies of the 8 bytes after it,
// Client 0x483250..0x483267; nothing uses them.)
static DBYTE g_ClearBitMasks[8] = {0xFE, 0xFD, 0xFB, 0xF7, 0xEF, 0xDF, 0xBF, 0x7F};


// ------------------------------------------------------------------ //
// Prototypes.
// ------------------------------------------------------------------ //

static CHuffBuildNode* huf_RemoveSmallest(CMoArray<CHuffBuildNode*> &nodes);


// ------------------------------------------------------------------ //
// CHuffNode.
// ------------------------------------------------------------------ //

// Client 0x4260e0, server 0x1000e2f1.
CHuffNode::CHuffNode()
{
	m_pParent = m_pChildren[0] = m_pChildren[1] = DNULL;
}


// Client 0x4260f0, server 0x1000e2ff.
BOOL CHuffNode::Load(CCompressTable *pTable, DStream *pStream, DDWORD *pIndex)
{
	DBYTE bChildren;
	DDWORD i;
	CHuffNode *pChild;

	pStream->Read(&m_Value, 1);
	pStream->Read(&bChildren, 1);

	if (bChildren)
	{
		for (i=0; i < 2; i++)
		{
			(*pIndex)++;
			pChild = &pTable->m_Nodes[*pIndex];
			if (!pChild->Load(pTable, pStream, pIndex))
				return FALSE;

			pChild->m_pParent = this;
			m_pChildren[i] = pChild;
		}
	}
	else
	{
		m_pChildren[0] = m_pChildren[1] = DNULL;
	}

	return TRUE;
}


// Client 0x4261a0, server 0x1000e384.
void CHuffNode::FillTable(CCompressTable *pTable, HuffCode code)
{
	HuffCode newCode;

	if (m_pChildren[0] && m_pChildren[1])
	{
		// Bit 0 goes to the first child.
		newCode = code;
		newCode.m_nBits++;
		m_pChildren[0]->FillTable(pTable, newCode);

		// Bit 1 goes to the second child.
		newCode = code;
		newCode.m_Bits[code.m_nBits >> 3] |= (1 << (code.m_nBits & 7));
		newCode.m_nBits++;
		m_pChildren[1]->FillTable(pTable, newCode);
	}
	else
	{
		pTable->m_Codes[m_Value] = code;
	}
}


// ------------------------------------------------------------------ //
// CCompressTable.
// ------------------------------------------------------------------ //

// Client 0x426250, server 0x1000e401.
CCompressTable::CCompressTable()
{
	m_nCompressedBytes = m_nUncompressedBytes = 1;
}


// Client 0x4262f0, server 0x1000e41b.
BOOL CCompressTable::Load(DStream *pStream)
{
	D_WORD nNodes;
	DDWORD index;
	HuffCode code;

	pStream->Read(&nNodes, sizeof(nNodes));
	if (m_Nodes.SetSize(nNodes))
	{
		index = 0;
		if (m_Nodes[0].Load(this, pStream, &index))
		{
			memset(&code, 0, sizeof(code));
			m_Nodes[0].FillTable(this, code);
			return TRUE;
		}
	}

	return FALSE;
}


// Client 0x4263e0, server 0x1000e48d.
BOOL CCompressTable::Compress(DBYTE *pIn, DDWORD inLen, DBYTE *pOut, DDWORD *pOutLen)
{
	DDWORD count, iBit, curBit, maxBits;
	DBYTE *pCurIn;
	HuffCode *pCode;

	maxBits = *pOutLen << 3;
	pCurIn = pIn;
	curBit = 3;	// The first 3 bits are the number of unused bits.
	maxBits = *pOutLen << 3;

	count = inLen;
	while (count)
	{
		count--;
		pCode = &m_Codes[*pCurIn];
		if (curBit + pCode->m_nBits >= maxBits)
			return FALSE;

		for (iBit=0; iBit < pCode->m_nBits; iBit++)
		{
			pOut[curBit >> 3] = (((pCode->m_Bits[iBit >> 3] >> (iBit & 7)) & 1) << (curBit & 7)) |
				(pOut[curBit >> 3] & g_ClearBitMasks[curBit & 7]);
			curBit++;
		}

		pCurIn++;
	}

	pOut[0] &= 0xF8;
	*pOutLen = curBit >> 3;
	if (curBit & 7)
	{
		pOut[0] |= 8 - (curBit & 7);
		(*pOutLen)++;
	}

	m_nUncompressedBytes += inLen;
	m_nCompressedBytes += (*pOutLen < inLen) ? *pOutLen : inLen;
	return TRUE;
}


// Client 0x426500. Server.dll does not have it.
BOOL CCompressTable::Uncompress(DBYTE *pIn, DDWORD inLen, DBYTE *pOut, DDWORD *pOutLen)
{
	DDWORD curBit, nBits, bit;
	DBYTE *pOutPos;
	CHuffNode *pNode;

#ifdef LITHTECH_MODERN
	// M-B36: the size of the output buffer, and an empty table.
	DDWORD maxLen;

	maxLen = *pOutLen;
	if (!m_Nodes.GetSize() || !m_Nodes[0].m_pChildren[0])
		return FALSE;

#endif
	pOutPos = pOut;
	curBit = 3;
	nBits = (inLen << 3) - (pIn[0] & 7);

	while (curBit < nBits)
	{
		pNode = &m_Nodes[0];
		do
		{
			bit = (pIn[curBit >> 3] >> (curBit & 7)) & 1;
			curBit++;
#ifdef LITHTECH_MODERN
			pNode = pNode->m_pChildren[bit];
			if (!pNode)
				return FALSE;
		}
#else
			pNode = pNode->m_pChildren[bit];
		}
#endif
		while (pNode->m_pChildren[0]);

#ifdef LITHTECH_MODERN
		// M-B36.
		if ((DDWORD)(pOutPos - pOut) >= maxLen)
			return FALSE;

#endif
		*pOutPos = pNode->m_Value;
		pOutPos++;
	}

	*pOutLen = pOutPos - pOut;
	return TRUE;
}


// ------------------------------------------------------------------ //
// CHuffBuildNode.
// ------------------------------------------------------------------ //

// Client 0x426580, server 0x1000e578.
CHuffBuildNode::CHuffBuildNode()
{
	m_Count = 0;
	m_Value = 0;
	m_pChildren[0] = m_pChildren[1] = DNULL;
}


// Client 0x426590, server 0x1000e588.
CHuffBuildNode::CHuffBuildNode(DDWORD count, DBYTE value)
{
	m_Count = count;
	m_Value = value;
	m_pChildren[0] = m_pChildren[1] = DNULL;
}


// Client 0x4265b0, server 0x1000e5a2.
void CHuffBuildNode::Save(DStream *pStream)
{
	pStream->Write(&m_Value, 1);

	if (m_pChildren[0] && m_pChildren[1])
	{
		*pStream << (DBYTE)1;
		m_pChildren[0]->Save(pStream);
		m_pChildren[1]->Save(pStream);
	}
	else
	{
		*pStream << (DBYTE)0;
	}
}


// Client 0x426620, server 0x1000e5fb.
DDWORD CHuffBuildNode::CountNodes()
{
	DDWORD count;

	count = 1;
	if (m_pChildren[0])
		count += m_pChildren[0]->CountNodes();

	if (m_pChildren[1])
		count += m_pChildren[1]->CountNodes();

	return count;
}


// ------------------------------------------------------------------ //
// CHuffCounter.
// ------------------------------------------------------------------ //

// Client 0x426650, server 0x1000e624.
DRESULT CHuffCounter::Clear()
{
	memset(m_Counts, 0, sizeof(m_Counts));
	return DE_OK;
}


// Client 0x426660, server 0x1000e637.
DRESULT CHuffCounter::AddData(DBYTE *pData, DDWORD len)
{
	DBYTE *pCur;

	pCur = pData;
	while (len--)
	{
		m_Counts[*pCur]++;
		pCur++;
	}

	return DE_OK;
}


#ifdef LITHTECH_MODERN
// M-B51: frees a node and the nodes below it.
static void huf_FreeTree(CHuffBuildNode *pNode)
{
	if (pNode)
	{
		huf_FreeTree(pNode->m_pChildren[0]);
		huf_FreeTree(pNode->m_pChildren[1]);
		delete pNode;
	}
}


#endif
// Client 0x4266a0, server 0x1000e65d.
BOOL CHuffCounter::SaveTree(DStream *pStream)
{
	CMoArray<CHuffBuildNode*> nodes;
	CHuffBuildNode *pLeaf, *pNode, *pSmallest1, *pSmallest2;
	DDWORD i, nNodes;

	// One leaf for each byte value.
	for (i=0; i < 256; i++)
	{
		pLeaf = new CHuffBuildNode(m_Counts[i], (DBYTE)i);
		nodes.Append(pLeaf);
	}

	// Join the two smallest nodes until one node is left.
	while (nodes.GetSize() > 1)
	{
		pSmallest1 = huf_RemoveSmallest(nodes);
		pSmallest2 = huf_RemoveSmallest(nodes);

		pNode = new CHuffBuildNode;
		pNode->m_Count = pSmallest1->m_Count + pSmallest2->m_Count;
		pNode->m_pChildren[0] = pSmallest1;
		pNode->m_pChildren[1] = pSmallest2;
		nodes.Append(pNode);
	}

	// RETAIL BUG: the nodes are not freed (a memory leak each time it
	// saves a table).
	nNodes = nodes[0]->CountNodes();
	pStream->Write(&nNodes, sizeof(D_WORD));
	nodes[0]->Save(pStream);
#ifdef LITHTECH_MODERN
	huf_FreeTree(nodes[0]);	// M-B51
#endif
	return TRUE;
}


// Removes the node with the smallest count from the list and returns it.
// Client 0x4267e0, server 0x1000e741.
static CHuffBuildNode* huf_RemoveSmallest(CMoArray<CHuffBuildNode*> &nodes)
{
	DDWORD i, iSmallest;
	CHuffBuildNode *pRet;

	iSmallest = 0;
	for (i=0; i < nodes.GetSize(); i++)
	{
		if (nodes[i]->m_Count < nodes[iSmallest]->m_Count)
			iSmallest = i;
	}

	pRet = nodes[iSmallest];
	nodes.Remove(iSmallest);
	return pRet;
}
