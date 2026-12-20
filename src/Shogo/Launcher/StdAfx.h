// StdAfx.h -- the precompiled header of the launcher (static MFC 4.2)

#if !defined(_STDAFX_H_)
#define _STDAFX_H_

#define VC_EXTRALEAN

#include <afxwin.h>
#include <afxext.h>
#ifndef _AFX_NO_AFXCMN_SUPPORT
#include <afxcmn.h>
#endif

// The registry managers are in the precompiled header. The compiler
// writes the out-of-line copies of the inline functions of the
// precompiled header at the end of the object, in the order of their
// definitions. The retail objects show this order: in cdcheck.obj,
// ~CWaitCursor (0x401390) comes before ~CRegMgr (0x4013a0); in
// launcher.obj, ~CRegMgr32 (0x407ae0) is the last function. If the
// headers are not in the precompiled header, the compiler writes each
// copy after the first function that uses it.

#include "..\..\lithshared\RegMgr\regmgr.h"
#include "..\..\lithshared\RegMgr32\regmgr32.h"

#endif
