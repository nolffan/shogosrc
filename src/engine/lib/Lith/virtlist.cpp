/****************************************************************************
;
;	MODULE:		VIRTBASELIST (.CPP)
;
;	PURPOSE:
;
;	HISTORY:	05/29/95 [m]
;
;	NOTICE:		Copyright (c) 1995, MONOLITH, Inc.
;
****************************************************************************/

// Lith.lib member, Client.exe 0x479f50..0x479fb4, server.dll 0x10040df0..0x10040e54.
// The source is NOLF's lithshared/lith/virtlist.cpp, unchanged.
// "Retail:" gives the address of each function.

#ifdef _WINDOWS
#include "windows.h"
#endif

#include "virtlist.h"

// Retail: Client.exe 0x479f50, server.dll 0x10040df0
void CVirtBaseList::InsertFirst(CVirtBaseListItem* pItem) {
  ASSERT(pItem != NULL);
  pItem->m_pNext = m_pFirst;
  pItem->m_pPrev = NULL;
  if (m_pFirst != NULL) m_pFirst->m_pPrev = pItem;
  else m_pLast = pItem;
  m_pFirst = pItem;
};

// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
void CVirtBaseList::InsertLast(CVirtBaseListItem* pItem) {
  ASSERT(pItem != NULL);
  pItem->m_pNext = NULL;
  pItem->m_pPrev = m_pLast;
  if (m_pLast != NULL) m_pLast->m_pNext = pItem;
  else m_pFirst = pItem;
  m_pLast = pItem;
};

// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
void CVirtBaseList::InsertAfter(CVirtBaseListItem* pBeforeItem, CVirtBaseListItem* pNewItem) {
  ASSERT(pNewItem != NULL);
  if (pBeforeItem == NULL) InsertFirst(pNewItem); // Insert at start of list if pBeforeItem is NULL
  if (pBeforeItem->m_pNext != NULL) pBeforeItem->m_pNext->m_pPrev = pNewItem;
  else m_pLast = pNewItem;
  pNewItem->m_pPrev = pBeforeItem;
  pNewItem->m_pNext = pBeforeItem->m_pNext;
  pBeforeItem->m_pNext = pNewItem;
};

// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
void CVirtBaseList::InsertBefore(CVirtBaseListItem* pAfterItem, CVirtBaseListItem* pNewItem) {
  ASSERT(pNewItem != NULL);
  if (pAfterItem == NULL) InsertLast(pNewItem); // Insert at end of list if pAfterItem is NULL
  if (pAfterItem->m_pPrev != NULL) pAfterItem->m_pPrev->m_pNext = pNewItem;
  else m_pFirst = pNewItem;
  pNewItem->m_pNext= pAfterItem;
  pNewItem->m_pPrev = pAfterItem->m_pPrev;
  pAfterItem->m_pPrev = pNewItem;
};

// Retail: Client.exe 0x479f80, server.dll 0x10040e20
void CVirtBaseList::Delete(CVirtBaseListItem* pItem) {
  ASSERT(pItem != NULL);
  if (pItem->m_pPrev != NULL) pItem->m_pPrev->m_pNext = pItem->m_pNext;
  else m_pFirst = pItem->m_pNext;
  if (pItem->m_pNext != NULL) pItem->m_pNext->m_pPrev = pItem->m_pPrev;
  else m_pLast = pItem->m_pPrev;
#ifdef _debug
  pItem->m_pNext = NULL;
  pItem->m_pPrev = NULL;
#endif
};
