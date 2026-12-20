/****************************************************************************
;
;	MODULE:		REZHASH (.CPP)
;
;	PURPOSE:	RezMgr.lib: the hash tables of the resource manager
;
;	NOTICE:		Copyright (c) 1995-1998, MONOLITH, Inc.
;
****************************************************************************/

// RezMgr.lib member, Client.exe 0x4782c0..0x478411, server.dll 0x1003f160..0x1003f2b1.
// The source is Monolith's own RezMgr (the public No One Lives Forever 2
// source release, by way of avp2src/src/lithshared/rezmgr). The lines
// that the 1998 library does not have are removed and marked "Shogo (1998)".
// The headers come from LT2/lithshared (REZMGRLITE).
// "Retail:" gives the address of each function. The linker folds identical
// functions (/OPT:ICF), so some functions share one address, sometimes
// with an engine function (0x446920 is a "ret", 0x402940 "return TRUE").
// A function that nothing calls is not in the retail binaries.


#include "assert.h"
#include <stdio.h>
#include <stdlib.h>
#include "rezmgr.h"
#include <string.h>


// -----------------------------------------------------------------------------------------
// CRezItmHashByName

// Shogo (1998): an ASSERT, not a NULL test. The later source returns 0
// when m_pRezItm is NULL. Retail Client.exe folds this function and
// CRezDirHash::HashFunc into one copy (0x478350).
// Retail: Client.exe 0x478350, server.dll 0x1003f1f0
unsigned int CRezItmHashByName::HashFunc() {
  ASSERT(m_pRezItm != NULL);
  return GetParentHash()->HashFunc(m_pRezItm->GetName());
};


// -----------------------------------------------------------------------------------------
// CRezItmHashTableByName

// Retail: Client.exe 0x4782c0, server.dll 0x1003f160
unsigned int CRezItmHashTableByName::HashFunc(REZCNAME pStr) {
  if (pStr == NULL) return 0;
  unsigned int Count;
  for (Count = 0; *pStr != '\0'; pStr++) { Count++; };
  ASSERT(GetNumBins() > 0);
  return (Count % GetNumBins());
};

// Retail: Client.exe 0x478360, server.dll 0x1003f200
CRezItm* CRezItmHashTableByName::Find(REZCNAME sName, BOOL bIgnoreCase) {
  ASSERT(sName != NULL);
  if (sName == NULL) return NULL;
  CRezItmHashByName* pItm = GetFirstInBin(HashFunc(sName));
  if (bIgnoreCase) {
    while (pItm != NULL) {
      ASSERT(pItm->GetRezItm() != NULL);
      ASSERT(pItm->GetRezItm()->GetName() != NULL);
      if (stricmp(pItm->GetRezItm()->GetName(),sName) == 0) return pItm->GetRezItm();
      pItm = pItm->NextInBin();
    }
  }
  else {
    while (pItm != NULL) {
      ASSERT(pItm->GetRezItm() != NULL);
      ASSERT(pItm->GetRezItm()->GetName() != NULL);
      if (strcmp(pItm->GetRezItm()->GetName(),sName) == 0) return pItm->GetRezItm();
      pItm = pItm->NextInBin();
    }
  }
  return NULL;
};


// -----------------------------------------------------------------------------------------
// CRezTypeHash

// Retail: Client.exe 0x4782f0, server.dll 0x1003f190
unsigned int CRezTypeHash::HashFunc() {
  ASSERT(m_pRezTyp != NULL);
  return GetParentHash()->HashFunc(m_pRezTyp->GetType());
};


// -----------------------------------------------------------------------------------------
// CRezTypeHashTable

// Retail: Client.exe 0x478300, server.dll 0x1003f1a0
unsigned int CRezTypeHashTable::HashFunc(REZTYPE nType) {
  ASSERT(GetNumBins() > 0);
  return (nType % GetNumBins());
};

// Retail: Client.exe 0x478310, server.dll 0x1003f1b0
CRezTyp* CRezTypeHashTable::Find(REZTYPE nType) {
  CRezTypeHash* pItm = GetFirstInBin(HashFunc(nType));
  while (pItm != NULL) {
    ASSERT(pItm->GetRezTyp() != NULL);
    if (pItm->GetRezTyp()->GetType() == nType) return pItm->GetRezTyp();
    pItm = pItm->NextInBin();
  }
  return NULL;
};


// -----------------------------------------------------------------------------------------
// CRezDirHash

// Retail: Client.exe 0x478350, server.dll 0x1003f1f0
unsigned int CRezDirHash::HashFunc() {
  ASSERT(m_pRezDir != NULL);
  return GetParentHash()->HashFunc(m_pRezDir->GetDirName());
};


// -----------------------------------------------------------------------------------------
// CRezDirHashTable

// Retail: Client.exe 0x4782c0, server.dll 0x1003f160
unsigned int CRezDirHashTable::HashFunc(REZCDIRNAME pStr) {
  ASSERT(pStr != NULL);
  if (pStr == NULL) return 0;
  unsigned int Count;
  for (Count = 0; *pStr != '\0'; pStr++) { Count++; };
  ASSERT(GetNumBins() > 0);
  return (Count % GetNumBins());
};

// Retail: Client.exe 0x478360, server.dll 0x1003f200
CRezDir* CRezDirHashTable::Find(REZCDIRNAME sName, BOOL bIgnoreCase) {
  ASSERT(sName != NULL);
  if (sName == NULL) return NULL;
  CRezDirHash* pItm = GetFirstInBin(HashFunc(sName));
  if (bIgnoreCase) {
    while (pItm != NULL) {
      ASSERT(pItm->GetRezDir() != NULL);
      ASSERT(pItm->GetRezDir()->GetDirName() != NULL);
      if (stricmp(pItm->GetRezDir()->GetDirName(),sName) == 0) return pItm->GetRezDir();
      pItm = pItm->NextInBin();
    }
  }
  else {
    while (pItm != NULL) {
      ASSERT(pItm->GetRezDir() != NULL);
      ASSERT(pItm->GetRezDir()->GetDirName() != NULL);
      if (strcmp(pItm->GetRezDir()->GetDirName(),sName) == 0) return pItm->GetRezDir();
      pItm = pItm->NextInBin();
    }
  }
  return NULL;
};



