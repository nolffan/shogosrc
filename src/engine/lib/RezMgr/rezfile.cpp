/****************************************************************************
;
;	MODULE:		REZFILE (.CPP)
;
;	PURPOSE:	RezMgr.lib: CBaseRezFile, CRezFile, CRezFileDirectoryEmulation and CRezFileSingleFile
;
;	NOTICE:		Copyright (c) 1995-1998, MONOLITH, Inc.
;
****************************************************************************/

// RezMgr.lib member, Client.exe 0x478420..0x478d7c, server.dll 0x1003f2c0..0x1003fc2c.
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
#include <sys/stat.h>

// -----------------------------------------------------------------------------------------
// CBaseRezFileList

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x446920, server.dll 0x1002c060
void CBaseRezFileList::VirtualFoo() {
};


// -----------------------------------------------------------------------------------------
// CRezFileSingleFileList

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x446920, server.dll 0x1002c060
void CRezFileSingleFileList::VirtualFoo() {
};


// -----------------------------------------------------------------------------------------
// CBaseRezFile

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478420, server.dll 0x1003f2c0
CBaseRezFile::CBaseRezFile(CRezMgr* pRezMgr) {
  ASSERT(pRezMgr != NULL);
  m_pRezMgr = pRezMgr;
};


// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478460, server.dll 0x1003f300
CBaseRezFile::~CBaseRezFile() {
  m_pRezMgr = NULL;
};


// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x446920, server.dll 0x1002c060
void CBaseRezFile::VirtualFoo() {
};

// -----------------------------------------------------------------------------------------
// CRezFile

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478470, server.dll 0x1003f310
CRezFile::CRezFile(CRezMgr* pRezMgr) : CBaseRezFile(pRezMgr) {
  ASSERT(pRezMgr != NULL);
  m_pFile = NULL;
  m_sFileName = NULL;
  m_nLastSeekPos = 0xFFFFFFFF;
};


// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x4784c0, server.dll 0x1003f360
CRezFile::~CRezFile() {
  if (m_pFile != NULL) Close();
  if (m_sFileName != NULL) delete [] m_sFileName;
};


// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478520, server.dll 0x1003f3c0
DWORD CRezFile::Read(DWORD nItemPos, DWORD nItemOffset, DWORD nSize, void* pData) {
  ASSERT(m_pFile != NULL);
  ASSERT(pData != NULL);
  ASSERT(m_pRezMgr != NULL);

  // if size is zero just return
  if (nSize <= 0) return 0;

  DWORD nSeekPos = nItemPos+nItemOffset;
  if (m_nLastSeekPos != nSeekPos)
  {
		while (fseek(m_pFile, nSeekPos, SEEK_SET) != 0) {
			if (!m_pRezMgr->DiskError()) {
				m_nLastSeekPos = 0xFFFFFFFF;
				ASSERT(FALSE); // Seek Failed!
				return 0;
			}
		}
  }

  DWORD nRetVal;
  while ((nRetVal = fread(pData, 1, nSize, m_pFile)) != nSize) {
		if (!m_pRezMgr->DiskError()) {
			m_nLastSeekPos = 0xFFFFFFFF;
			ASSERT(FALSE); // Read Failed!
			return 0;
		};
  };

  m_nLastSeekPos = nSeekPos+nRetVal;

  return nRetVal;
};


// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x4785d0, server.dll 0x1003f470
DWORD CRezFile::Write(DWORD nItemPos, DWORD nItemOffset, DWORD nSize, void* pData) {
  ASSERT(m_pFile != NULL);
  ASSERT(pData != NULL);
  ASSERT(m_bReadOnly != TRUE);
  ASSERT(m_pRezMgr != NULL);

  m_nLastSeekPos = 0xFFFFFFFF;

  // if size is zero just return
  if (nSize <= 0) return 0;

  while (fseek(m_pFile, nItemPos+nItemOffset, SEEK_SET) != 0) {
    if (!m_pRezMgr->DiskError()) {
      ASSERT(FALSE); // Seek Failed!
      return 0;
    }
  }

  DWORD nRetVal;
  while ((nRetVal = fwrite(pData, 1, nSize, m_pFile)) != nSize) {
    if (!m_pRezMgr->DiskError()) {
      ASSERT(FALSE); // Write Failed!
      return 0;
    };
  };

  return nRetVal;
};


// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478670, server.dll 0x1003f510
BOOL CRezFile::Open(const char* sFileName, BOOL bReadOnly, BOOL bCreateNew) {
  do {
    if (bCreateNew) {
      if (bReadOnly) return FALSE;
      else m_pFile = fopen(sFileName,"w+b");
    }
    else {
      if (bReadOnly) m_pFile = fopen(sFileName,"rb");
      else m_pFile = fopen(sFileName,"r+b");
    }
    if (m_pFile == NULL) {
      if (!m_pRezMgr->DiskError()) return FALSE;
    }
  } while (m_pFile == NULL);
  m_bReadOnly = bReadOnly;

  if (m_sFileName != NULL) delete [] m_sFileName;
  m_sFileName = new char[strlen(sFileName)+1];
  if (m_sFileName != NULL) strcpy(m_sFileName,sFileName);

  m_nLastSeekPos = 0xFFFFFFFF;
  return TRUE;
};


// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478740, server.dll 0x1003f5e0
BOOL CRezFile::Close() {
  ASSERT(m_pRezMgr != NULL);
  BOOL bRetVal;
  int nCheck;
  if (m_pFile != NULL) {
	do 
	{
	  nCheck = fclose(m_pFile);
 	  if (nCheck == 0) bRetVal = TRUE;
	  else 
	  {
	    bRetVal = FALSE;
        if (!m_pRezMgr->DiskError()) return FALSE;
	  }
    }
    while (bRetVal == FALSE);
  }
  else return FALSE;
  m_pFile = NULL;
  if (m_sFileName != NULL) delete [] m_sFileName;
  m_sFileName = NULL;
  m_nLastSeekPos = 0xFFFFFFFF;
  return bRetVal;
};


// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x4787a0, server.dll 0x1003f640
BOOL CRezFile::Flush() {
  ASSERT(m_pFile != NULL);
  ASSERT(m_pRezMgr != NULL);
  m_nLastSeekPos = 0xFFFFFFFF;
  if (m_pFile != NULL) {
    BOOL bRetVal;
    int nCheck;
	do 
	{
	  nCheck = fflush(m_pFile);
 	  if (nCheck == 0) bRetVal = TRUE;
	  else 
	  {
	    bRetVal = FALSE;
        if (!m_pRezMgr->DiskError()) return FALSE;
	  }
    }
    while (bRetVal == FALSE);
    return bRetVal;
  }
  else return FALSE;
};


// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x4787e0, server.dll 0x1003f680
BOOL CRezFile::VerifyFileOpen() {
  m_nLastSeekPos = 0xFFFFFFFF;

  // check if the files is even supposed to be open
  if (m_pFile == NULL) return FALSE;

  // test to see if the file is open
  if (ftell(m_pFile) != -1L) return TRUE;
  else {

    // try to open the file again
    if (!Open(m_sFileName,m_bReadOnly,FALSE)) return FALSE;
  }
  
  return TRUE;
};




// -----------------------------------------------------------------------------------------
// CRezFileDirectory

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478830, server.dll 0x1003f6d0
CRezFileDirectoryEmulation::CRezFileDirectoryEmulation(CRezMgr* pRezMgr, int nMaxOpenFiles) : CBaseRezFile(pRezMgr) {
  ASSERT(nMaxOpenFiles > 0);
  m_nNumOpenFiles = 0;
  m_nMaxOpenFiles = nMaxOpenFiles;
  m_bReadOnly = TRUE;
  m_bCreateNew = FALSE;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x4788a0, server.dll 0x1003f740
CRezFileDirectoryEmulation::~CRezFileDirectoryEmulation() {
  CRezFileSingleFile* pItm;

  // delete all the open single files
  while ((pItm = lstOpenFiles.GetFirst()) != NULL) {
	delete pItm;
  }; 

  // delete all the closed single files
  while ((pItm = lstClosedFiles.GetFirst()) != NULL) {
	delete pItm;
  }; 
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478920, server.dll 0x1003f7d0
DWORD CRezFileDirectoryEmulation::Read(DWORD nItemPos, DWORD nItemOffset, DWORD nSize, void* pData) {
  ASSERT(FALSE); // this should never be called!
  return 0;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478920, server.dll 0x1003f7d0
DWORD CRezFileDirectoryEmulation::Write(DWORD nItemPos, DWORD nItemOffset, DWORD nSize, void* pData) {
  ASSERT(FALSE); // this should never be called!
  return 0;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478930, server.dll 0x1003f7e0
BOOL CRezFileDirectoryEmulation::Open(const char* sFileName, BOOL bReadOnly, BOOL bCreateNew) {
  m_bReadOnly = bReadOnly;
  m_bCreateNew = bCreateNew;
  return TRUE;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478950, server.dll 0x1003f800
BOOL CRezFileDirectoryEmulation::Close() {
 CRezFileSingleFile* pItm;
 while ((pItm = lstOpenFiles.GetFirst()) != NULL) {
	pItm->ReallyClose();
  }; 
  return TRUE;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x402940, server.dll 0x1003f820
BOOL CRezFileDirectoryEmulation::Flush() {
  return TRUE;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x402940, server.dll 0x1003f820
BOOL CRezFileDirectoryEmulation::VerifyFileOpen() {
  return TRUE;
};



// -----------------------------------------------------------------------------------------
// CRezFileSingleFile

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478970, server.dll 0x1003f830
CRezFileSingleFile::CRezFileSingleFile(CRezMgr* pRezMgr, const char* sFileName, CRezFileDirectoryEmulation* pDirEmulation) : CBaseRezFile(pRezMgr) {
  ASSERT(sFileName != NULL);
  ASSERT(pDirEmulation != NULL);

  m_pDirEmulation = pDirEmulation;
  m_pFile = NULL;

  m_sFileName = new char[strlen(sFileName)+1];
  ASSERT(m_sFileName != NULL);
  strcpy(m_sFileName,sFileName);

  m_pDirEmulation->lstClosedFiles.Insert(this);
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478a30, server.dll 0x1003f8f0
CRezFileSingleFile::~CRezFileSingleFile() {
  if (m_pFile != NULL) ReallyClose();
  if (m_sFileName != NULL) delete [] m_sFileName;
  m_pDirEmulation->lstClosedFiles.Delete(this);
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478aa0, server.dll 0x1003f960
DWORD CRezFileSingleFile::Read(DWORD nItemPos, DWORD nItemOffset, DWORD nSize, void* pData) {
  ASSERT(pData != NULL);
  ASSERT(m_pDirEmulation != NULL);
  ASSERT(m_pDirEmulation->m_pRezMgr != NULL);

  // if size is zero just return
  if (nSize <= 0) return 0;

  // make sure this file is open
  if (m_pFile == NULL) ReallyOpen();

  while (fseek(m_pFile, nItemOffset, SEEK_SET) != 0) {
    if (!m_pDirEmulation->m_pRezMgr->DiskError()) {
      ASSERT(FALSE); // Seek Failed!
      return 0;
    }
  }

  DWORD nRetVal;
  while ((nRetVal = fread(pData, 1, nSize, m_pFile)) != nSize) {
    if (!m_pDirEmulation->m_pRezMgr->DiskError()) {
      ASSERT(FALSE); // Read Failed!
      return 0;
    };
  };

  return nRetVal;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478b40, server.dll 0x1003fa00
DWORD CRezFileSingleFile::Write(DWORD nItemPos, DWORD nItemOffset, DWORD nSize, void* pData) {
  ASSERT(pData != NULL);
  ASSERT(m_pDirEmulation != NULL);
  ASSERT(m_pDirEmulation->m_bReadOnly != TRUE);
  ASSERT(m_pDirEmulation->m_pRezMgr != NULL);

  // if size is zero just return
  if (nSize <= 0) return 0;

  // make sure this file is open
  if (m_pFile == NULL) ReallyOpen();

  while (fseek(m_pFile, nItemOffset, SEEK_SET) != 0) {
    if (!m_pDirEmulation->m_pRezMgr->DiskError()) {
      ASSERT(FALSE); // Seek Failed!
      return 0;
    }
  }

  DWORD nRetVal;
  while ((nRetVal = fwrite(pData, 1, nSize, m_pFile)) != nSize) {
    if (!m_pDirEmulation->m_pRezMgr->DiskError()) {
      ASSERT(FALSE); // Write Failed!
      return 0;
    };
  };

  return nRetVal;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478be0, server.dll 0x1003faa0
BOOL CRezFileSingleFile::Open(const char* sFileName, BOOL bReadOnly, BOOL bCreateNew) {
  ASSERT(FALSE); // this should never be called!
  return FALSE;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478c40, server.dll 0x10037440
BOOL CRezFileSingleFile::Close() {
  ASSERT(FALSE); // this should never be called!
  return FALSE;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478bf0, server.dll 0x1003fab0
BOOL CRezFileSingleFile::Flush() {
  ASSERT(m_pDirEmulation->m_pRezMgr != NULL);
  if (m_pFile != NULL) {
    BOOL bRetVal;
    while ((bRetVal = (fflush(m_pFile) == 0)) == FALSE) {
      if (!m_pDirEmulation->m_pRezMgr->DiskError()) return FALSE;
    };
    return bRetVal;
  }
  else return TRUE;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478c40, server.dll 0x10037440
BOOL CRezFileSingleFile::VerifyFileOpen() {
  ASSERT(FALSE); // this should never be called!
  return FALSE;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478c50, server.dll 0x1003fb00
BOOL CRezFileSingleFile::ReallyOpen() {
  ASSERT(m_sFileName != NULL);
  ASSERT(m_pDirEmulation != NULL);
  ASSERT(m_pDirEmulation->m_pRezMgr != NULL);
  if (m_pFile != NULL) return TRUE;

  // check if we need to close another file because we have too many open
  if (m_pDirEmulation->m_nNumOpenFiles > m_pDirEmulation->m_nMaxOpenFiles) {
    CRezFileSingleFile* pItm = m_pDirEmulation->lstOpenFiles.GetLast();
	ASSERT(pItm != NULL);
    if (pItm != NULL) pItm->ReallyClose();
  }

  do {
    if (m_pDirEmulation->m_bCreateNew) {
      if (m_pDirEmulation->m_bReadOnly) return FALSE;
      else m_pFile = fopen(m_sFileName,"w+b");
    }
    else {
      if (m_pDirEmulation->m_bReadOnly) m_pFile = fopen(m_sFileName,"rb");
      else m_pFile = fopen(m_sFileName,"r+b");
    }
    if (m_pFile == NULL) {
      if (!m_pDirEmulation->m_pRezMgr->DiskError()) return FALSE;
    }
  } while (m_pFile == NULL);

  m_pDirEmulation->lstClosedFiles.Delete(this);
  m_pDirEmulation->lstOpenFiles.InsertFirst(this);
  m_pDirEmulation->m_nNumOpenFiles++;

  return TRUE;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x478d00, server.dll 0x1003fbb0
BOOL CRezFileSingleFile::ReallyClose() {
  ASSERT(m_pDirEmulation != NULL);
  ASSERT(m_pDirEmulation->m_pRezMgr != NULL);
  if (m_pFile == NULL) return TRUE;

  BOOL bRetVal;
  while ((bRetVal = (fclose(m_pFile) == 0)) == FALSE) {
    if (!m_pDirEmulation->m_pRezMgr->DiskError()) return FALSE;
  };

  m_pDirEmulation->m_nNumOpenFiles--;
  m_pDirEmulation->lstOpenFiles.Delete(this);
  m_pDirEmulation->lstClosedFiles.Insert(this);

  m_pFile = NULL;

  return bRetVal;
};

// -----------------------------------------------------------------------------------------
// Retail: Client.exe 0x446920, server.dll 0x1002c060
void CRezFileSingleFile::VirtualFoo() {
};



