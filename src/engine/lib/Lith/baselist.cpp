/****************************************************************************
;
;	MODULE:		BASELIST (.CPP)
;
;	PURPOSE:
;
;	HISTORY:	05/29/95 [m]
;
;	NOTICE:		Copyright (c) 1995, MONOLITH, Inc.
;
****************************************************************************/

// Lith.lib member, Client.exe 0x479ef0..0x479f4f, server.dll 0x10040d90..0x10040def.
// The source is NOLF's lithshared/lith/baselist.cpp, unchanged.
// "Retail:" gives the address of each function.

#ifdef _WINDOWS
#include "windows.h"
#endif

#include "baselist.h"

// Retail: Client.exe 0x479ef0, server.dll 0x10040d90
void CBaseList::InsertFirst(CBaseListItem* pItem) {
  ASSERT(pItem != NULL);
  pItem->m_pNext = m_pFirst;
  pItem->m_pPrev = NULL;
  if (m_pFirst != NULL) m_pFirst->m_pPrev = pItem;
  else m_pLast = pItem;
  m_pFirst = pItem;
};

// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
void CBaseList::InsertLast(CBaseListItem* pItem) {
  ASSERT(pItem != NULL);
  pItem->m_pNext = NULL;
  pItem->m_pPrev = m_pLast;
  if (m_pLast != NULL) m_pLast->m_pNext = pItem;
  else m_pFirst = pItem;
  m_pLast = pItem;
};

// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
void CBaseList::InsertAfter(CBaseListItem* pBeforeItem, CBaseListItem* pNewItem) {
  ASSERT(pNewItem != NULL);
  if (pBeforeItem == NULL) InsertFirst(pNewItem); // Insert at start of list if pBeforeItem is NULL
  if (pBeforeItem->m_pNext != NULL) pBeforeItem->m_pNext->m_pPrev = pNewItem;
  else m_pLast = pNewItem;
  pNewItem->m_pPrev = pBeforeItem;
  pNewItem->m_pNext = pBeforeItem->m_pNext;
  pBeforeItem->m_pNext = pNewItem;
};

// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
void CBaseList::InsertBefore(CBaseListItem* pAfterItem, CBaseListItem* pNewItem) {
  ASSERT(pNewItem != NULL);
  if (pAfterItem == NULL) InsertLast(pNewItem); // Insert at end of list if pAfterItem is NULL
  if (pAfterItem->m_pPrev != NULL) pAfterItem->m_pPrev->m_pNext = pNewItem;
  else m_pFirst = pNewItem;
  pNewItem->m_pNext= pAfterItem;
  pNewItem->m_pPrev = pAfterItem->m_pPrev;
  pAfterItem->m_pPrev = pNewItem;
};

// Retail: Client.exe 0x479f20, server.dll 0x10040dc0
void CBaseList::Delete(CBaseListItem* pItem) {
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
