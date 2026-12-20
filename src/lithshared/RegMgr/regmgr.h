// Source: nolfsrc, src/LT2/lithshared/incs/regmgr.h (NOLF, 2000).
// The class layout is the same in Shogo.exe (1998).

#ifndef RegMgr_H
#define RegMgr_H


// Includes...

// lith.h is not in this tree: regmgr.h needs only UINT32 from it.
#ifndef UINT32
typedef unsigned int UINT32;
#endif
#include "winreg.h"


// Libs...

// The library comes to the link as a default library, after the C run
// time, as in retail. Retail named it by Monolith's path
// (\\proj\\libs\\release\\regmgr.lib); the name is only in the object's
// linker directives, not in the image. Ours is found on LIB.

#ifndef NO_PRAGMA_LIBS
	#pragma comment (lib, "regmgr.lib")
#endif


// Classes...

class CRegMgr {
public:

  // public functions
  CRegMgr() { m_bInitialized = FALSE; };
  ~CRegMgr() { Term(); };
  BOOL Init(const char* sCompany, const char* sApp, const char* sVersion, const char* sSubKey = NULL, HANDLE hRootKey = HKEY_LOCAL_MACHINE, char* sRoot2 = NULL);
  void Term();
  BOOL SetSubKey(const char* sSubKey);
  BOOL Set(const char* sKey, const char* sValue);
  BOOL Set(const char* sKey, void* pValue, int nLen);
  BOOL Set(const char* sKey, DWORD nValue);
  char* Get(const char* sKey, char* sBuf, UINT32& nBufSize, const char* sDef = NULL);
  DWORD Get(const char* sKey, DWORD nDef = 0);
  void* Get(const char* sKey, void* pBuf, UINT32& nBufSize, void* pDef = NULL, UINT32 nDefSize = 0);
  BOOL Delete(const char* sKey);
  BOOL DeleteApp();
  BOOL DeleteSubKey();
  BOOL DeleteUnderSubKey(const char* sKey);
  BOOL IsValid() { return (this != NULL); };

private:

  // private member functions
  BOOL CreateKey(HKEY hKey, const char* sSubkey, HKEY& hNewKey);

  // private member variables
  BOOL m_bInitialized;
  HKEY m_hRootKey;
  HKEY m_hSoftwareKey;
  HKEY m_hCompanyKey;
  HKEY m_hAppKey;
  HKEY m_hVersionKey;
  HKEY m_hSubKey;
  char m_sApp[256];
  char m_sSubKey[256];
};            

#endif
