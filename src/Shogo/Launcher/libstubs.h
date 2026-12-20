/****************************************************************************
;
;	 MODULE:		LIBSTUBS (.H)
;
;	PURPOSE:		The library classes that the launcher uses: the
;					registry managers, the DIB manager and the music
;					manager
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// This header is temporary. The code of these classes is library code
// (Shogo.exe 0x4161f0 ..). It is not launcher code. Integration phase 2
// replaces this header with the headers in src/lithshared/ (RegMgr,
// RegMgr32, DibMgr, MusicMgr). Until then, each class has only the
// members that the launcher uses. The data members are complete, because
// the launcher code reads them or allocates the classes with new.
//
// The inline functions are important: the launcher code inlines them, or
// the compiler writes an out-of-line copy (~CRegistry at 0x407ae0). Do
// not change their bodies.

#ifndef _LIBSTUBS_H_
#define _LIBSTUBS_H_


// Classes...

// ----------------------------------------------------------------------- //
//
//	CRegMgr - the registry manager (RegMgr, 0x4161f0 ..)
//
// ----------------------------------------------------------------------- //

class CRegMgr
{
public:
	CRegMgr() { m_bInitialized = FALSE; };
	~CRegMgr() { Term(); };

	BOOL	Init(const char* sCompany, const char* sApp, const char* sVersion, const char* sSubKey = NULL, HANDLE hRootKey = HKEY_LOCAL_MACHINE, char* sRoot2 = NULL);	// 0x4161f0
	void	Term();																													// 0x416310
	BOOL	Set(const char* sKey, const char* sValue);																				// 0x416390
	BOOL	Set(const char* sKey, DWORD nValue);																					// 0x4163f0
	char*	Get(const char* sKey, char* sBuf, UINT& nBufSize, const char* sDef = NULL);												// 0x416430
	DWORD	Get(const char* sKey, DWORD nDef = 0);																					// 0x4164d0

private:
	BOOL	m_bInitialized;
	HKEY	m_hRootKey;
	HKEY	m_hSoftwareKey;
	HKEY	m_hCompanyKey;
	HKEY	m_hAppKey;
	HKEY	m_hVersionKey;
	HKEY	m_hSubKey;
	char	m_sApp[256];
	char	m_sSubKey[256];
};


// ----------------------------------------------------------------------- //
//
//	CRegistry - the second registry class (RegMgr32, 0x416560 ..).
//	src/lithshared/ calls it CRegMgr32.
//
//	The inline destructor is at the end of launcher.cpp, not here. The
//	compiler inlines it in RunUninstall, but it writes the out-of-line
//	copy (0x407ae0) where the definition is. In the retail object this
//	copy is the last function.
//
// ----------------------------------------------------------------------- //

class CRegistry
{
public:
	CRegistry() { m_bInitialized = FALSE; }
	~CRegistry();

	BOOL		Init();																// 0x416560
	void		Term();																// 0x416580
	BOOL		OpenKey(HKEY hRootKey, const char* sKey1, const char* sKey2 = NULL,
					const char* sKey3 = NULL, const char* sKey4 = NULL, const char* sKey5 = NULL,
					const char* sKey6 = NULL, const char* sKey7 = NULL, const char* sKey8 = NULL,
					const char* sKey9 = NULL);										// 0x416650
	BOOL		GetString(const char* sValue, char* sBuf, DWORD* pBufSize);			// 0x4165e0

private:
	BOOL		m_bInitialized;						// +0x00
	HKEY		m_hKey;								// +0x04
	CString		m_csKey;							// +0x08
};


// ----------------------------------------------------------------------- //
//
//	CDibPal, CDib, CDibMgr - the DIB manager (DibMgr, 0x4168b0 ..)
//
// ----------------------------------------------------------------------- //

class CDibPal
{
public:
	HPALETTE	GetHandle() { return(m_hPal); }

private:
	HPALETTE	m_hPal;								// +0x00
};

typedef struct DIB_BMI256_struct
{
	BITMAPINFOHEADER	hdr;
	RGBQUAD				colors[256];

} DIB_BMI256;

class CDib
{
public:
	int			Blt(HDC hDC, int xDst, int yDst, int cxWidth, int cyHeight);

private:
	DIB_BMI256	m_bmi;								// +0x000
	HBITMAP		m_hBmp;								// +0x428
	BYTE*		m_pBytes;							// +0x42c
	DWORD*		m_pLines;							// +0x430
	DWORD		m_dwFlags;							// +0x434
	int			m_nWidth;							// +0x438
	int			m_nHeight;							// +0x43c
	int			m_nDepth;							// +0x440
};

inline int CDib::Blt(HDC hDC, int xDst, int yDst, int cxWidth, int cyHeight)
{
	if (m_nDepth == 8)
	{
		return(StretchDIBits(hDC,
				 xDst, yDst, cxWidth, cyHeight,
				 0, 0, m_nWidth, m_nHeight,
				 m_pBytes, (BITMAPINFO*)&m_bmi, DIB_PAL_COLORS, SRCCOPY));
	}
	else
	{
		return(StretchDIBits(hDC,
				 xDst, yDst, cxWidth, cyHeight,
				 0, 0, m_nWidth, m_nHeight,
				 m_pBytes, (BITMAPINFO*)&m_bmi, DIB_RGB_COLORS, SRCCOPY));
	}
}

class CDibMgr
{
public:
	CDibMgr();
	~CDibMgr() { Term(); }

	BOOL		Init(HINSTANCE hInst, HWND hWnd, DWORD flags = 0);	// 0x4168b0
	void		Term();												// 0x4168d0

	void		SetCurPal(CDibPal* pPal) { m_pCurPal = pPal; }

	CDib*		AddDib(const char* sFile, DWORD flags = 0);			// 0x416970
	CDibPal*	AddPal(const char* sFile, DWORD flags = 0);			// 0x416a70

	HDC			GetDC(BOOL bPrep = TRUE, BOOL bBackPal = FALSE);
	void		ReleaseDC(HDC hDC);

private:
	HINSTANCE	m_hInst;							// +0x00
	HWND		m_hWnd;								// +0x04
	DWORD		m_dwFlags;							// +0x08
	HPALETTE	m_hOldPal;							// +0x0c
	CPtrList	m_collDibs;							// +0x10
	CPtrList	m_collPals;							// +0x2c
	CDibPal*	m_pCurPal;							// +0x48
};

inline CDibMgr::CDibMgr()
{
	m_hInst   = NULL;
	m_hWnd    = NULL;
	m_dwFlags = 0;
	m_pCurPal = NULL;
	m_hOldPal = NULL;
}

inline HDC CDibMgr::GetDC(BOOL bPrep, BOOL bBackPal)
{
	HDC hDC = ::GetDC(m_hWnd);
	if (bPrep && hDC && m_pCurPal)
	{
		m_hOldPal = SelectPalette(hDC, m_pCurPal->GetHandle(), bBackPal);
		RealizePalette(hDC);
	}
	return(hDC);
}

inline void CDibMgr::ReleaseDC(HDC hDC)
{
	if (m_hOldPal)
	{
		SelectPalette(hDC, m_hOldPal, FALSE);
		m_hOldPal = NULL;
	}
	::ReleaseDC(m_hWnd, hDC);
}


// ----------------------------------------------------------------------- //
//
//	CMusicMgr - the MIDI music manager (MusicMgr, 0x417f40 ..)
//
// ----------------------------------------------------------------------- //

class CMusicMgr
{
public:
	CMusicMgr() { m_n30 = 0; m_n34 = 0; }
	~CMusicMgr() { Term(); }

	BOOL		Init(HINSTANCE hInst, HWND hWnd, DWORD dwFlags);	// 0x417f40
	void		Term();												// 0x417f90
	void		OnNotify(WPARAM wParam, LPARAM lParam);				// 0x418050

	CObArray	m_aSongs;							// +0x00
	CMapPtrToPtr	m_map;							// +0x14
	int			m_n30;								// +0x30
	int			m_n34;								// +0x34
	int			m_n38;								// +0x38
	int			m_n3c;								// +0x3c
};


// EOF...

#endif
