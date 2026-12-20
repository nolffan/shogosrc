// Lith.lib member, Client.exe 0x479d00..0x479eed, server.dll 0x10040bb0..0x10040d8d.
// The source is NOLF's lithshared/lith/basehash.cpp, unchanged.
// "Retail:" gives the address of each function.


#ifdef _WINDOWS
#include "windows.h"
#endif

#include "basehash.h"


// Retail: Client.exe 0x479d00, server.dll 0x10040bb0
CBaseHashItem* CBaseHashItem::Next() {
  CBaseHashItem* pItem;
  pItem = (CBaseHashItem*)CBaseListItem::Next();
  if (pItem == NULL) {
    unsigned int Bin = m_nCurBin + 1;
    while (Bin < m_pParentHash->m_nNumBins) {
	  pItem = (CBaseHashItem*)m_pParentHash->m_pBinAry[Bin].m_lstItems.GetFirst();
	  if (pItem != NULL) break;
	  Bin++;
    };
  }
  return pItem;
};

// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
CBaseHashItem* CBaseHashItem::Prev() {
  CBaseHashItem* pItem;
  pItem = (CBaseHashItem*)CBaseListItem::Prev();
  if (pItem == NULL) {
    unsigned int Bin = m_nCurBin;
    while (Bin > 0) {
	  Bin --;
	  pItem = (CBaseHashItem*)m_pParentHash->m_pBinAry[Bin].m_lstItems.GetLast();
	  if (pItem != NULL) break;
    };
  }
  return pItem;
};

// Retail: Client.exe 0x479d50, server.dll 0x10040c00
CBaseHash::CBaseHash() {
  m_nNumBins = 0;
  m_pBinAry = NULL;
};

// Retail: Client.exe 0x479d60, server.dll 0x10040c10
CBaseHash::CBaseHash(unsigned int NumBins) {
  m_nNumBins = NumBins;
  m_pBinAry = new CHashBin[m_nNumBins];
  ASSERT(m_pBinAry != NULL);
};	

// Retail: Client.exe 0x479e00, server.dll 0x10040ca0
CBaseHash::~CBaseHash() {
  if (m_pBinAry != NULL) delete [] m_pBinAry;
};

// Retail: Client.exe 0x479e30, server.dll 0x10040cd0
void CBaseHash::Insert(CBaseHashItem* pItem) {
  pItem->m_pParentHash = this;
  unsigned int CurBin = pItem->HashFunc();
  ASSERT(CurBin < m_nNumBins);
  pItem->m_nCurBin = CurBin;
  m_pBinAry[CurBin].m_lstItems.InsertFirst(pItem);
};

// Retail: Client.exe 0x479e70, server.dll 0x10040d10
void CBaseHash::Delete(CBaseHashItem* pItem) {
  ASSERT(pItem->m_nCurBin < m_nNumBins);
  m_pBinAry[pItem->m_nCurBin].m_lstItems.Delete(pItem);
};

// Retail: Client.exe 0x479ea0, server.dll 0x10040d40
CBaseHashItem* CBaseHash::GetFirst() {
  unsigned int Bin = 0;
  CBaseHashItem* pElem;
  do {
    pElem = (CBaseHashItem*)m_pBinAry[Bin].m_lstItems.GetFirst();
	Bin++;
  } while ((pElem == NULL) && (Bin < m_nNumBins));
  return pElem;
};

// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
CBaseHashItem* CBaseHash::GetLast() {
  unsigned int Bin = m_nNumBins-1;
  CBaseHashItem* pElem;
  do {
    pElem = (CBaseHashItem*)m_pBinAry[Bin].m_lstItems.GetLast();
	if (Bin > 0) Bin--;
	else break;
  } while (pElem == NULL);
  return pElem;
};

// Retail: Client.exe 0x479ed0, server.dll 0x10040d70
CBaseHashItem*  CBaseHash::GetFirstInBin(unsigned int Bin) {
  ASSERT(Bin < m_nNumBins);
  return (CBaseHashItem*)m_pBinAry[Bin].m_lstItems.GetFirst();
};
