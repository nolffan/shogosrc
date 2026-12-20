/****************************************************************************
;
;	 MODULE:		DLGDISPLAY (.H)
;
;	PURPOSE:		The display mode, card and renderer classes
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Shogo.exe 0x401f30 .. 0x403ad0. The renderer DLLs (*.REN) give a list
// of RMode structures. The launcher puts them in a tree: one CRenderer for
// each DLL, one CCard for each card of the DLL, one CDisplayMode for each
// mode of the card.


#ifndef _DLGDISPLAY_H_
#define _DLGDISPLAY_H_


// Structures...

// The mode descriptor of the renderer DLLs (Shogo's basedefs_de.h). The
// launcher does not include the engine headers, so it has its own copy.
// DBOOL is a char: AddCard (0x402720) reads m_bHardware with movsx.

typedef struct RMode_t
{
	char			m_bHardware;

	char			m_RenderDLL[200];		// What DLL this comes from.
	char			m_InternalName[100];	// This is what the DLLs use to identify a card.
	char			m_Description[100];		// This is a 'friendly' string describing the card.

	DWORD			m_Width, m_Height, m_BitDepth;
	struct RMode_t	*m_pNext;
} RMode;

// The ID of the description string contained in render DLLs.
#define RDLL_DESCRIPTION_STRINGID	5


// Classes...

// The destructors and the Get functions of CDisplayMode, CCard and
// CRenderer are inline (CCard::GetName and CRenderer::GetName are not:
// see dlgdisplay.cpp). Their definitions are at the end of
// dlgdisplay.cpp, because the compiler writes the out-of-line copy of an
// inline function where its definition is (or after its first user).
// In the retail object, these copies are the last functions.

class CDisplayMode
{
public:
	CDisplayMode() { m_nWidth = 0; m_nHeight = 0; }
	~CDisplayMode();

	BOOL		Init(int nWidth, int nHeight, int nDepth);
	CString		GetName();
	CString		GetDisplayName();

	int			m_nWidth;			// +0x00
	int			m_nHeight;			// +0x04
	int			m_nDepth;			// +0x08
	CString		m_csName;			// +0x0c
};

class CCard
{
public:
	CCard() { m_csName.Empty(); m_bHardware = 0; m_pCurMode = NULL; }
	~CCard();

	BOOL			Init(const char* sName, const char* sDesc, int bHardware);
	void			Term();
	CString			GetName();
	CString			GetDesc();
	CString			GetDisplayName();
	LRESULT			GetListSelData(HWND hList);
	CDisplayMode*	AddMode(int nWidth, int nHeight, int nDepth);
	CDisplayMode*	FindMode(int nWidth, int nHeight, int nDepth);
	BOOL			SetCurMode(int nWidth, int nHeight, int nDepth);
	BOOL			SelectCurMode(HWND hList);
	BOOL			FillModeList(HWND hList);

	CString			m_csName;		// +0x00
	CString			m_csDesc;		// +0x04
	int				m_bHardware;	// +0x08
	CPtrList		m_modes;		// +0x0c
	CDisplayMode*	m_pCurMode;		// +0x28
	POSITION		m_pos;			// +0x2c
};

class CRenderer
{
public:
	CRenderer() { m_csDll.Empty(); m_csDesc.Empty(); m_pCurCard = NULL; }
	~CRenderer();

	BOOL		Init(const char* sDll);
	void		Term();
	CString		GetName();
	CString		GetDesc();
	CString		GetDisplayName();
	LRESULT		GetListSelData(HWND hList);
	CCard*		AddCard(const char* sName, const char* sDesc, int bHardware);
	CCard*		AddCard(RMode* pMode);
	CCard*		FindCard(const char* sName);
	CCard*		FindCard(RMode* pMode);
	BOOL		SetCurCard(const char* sName);
	BOOL		SelectCurCard(HWND hList);
	BOOL		FillCardList(HWND hList);
	// SetDefaultModes (0x403820) iterates with these. GetFirst must not
	// call GetNext: the nested form does not give the retail registers.
	CCard*		GetFirstCard() { m_pos = m_cards.GetHeadPosition(); if (!m_pos) return(NULL); return((CCard*)m_cards.GetNext(m_pos)); }
	CCard*		GetNextCard() { if (!m_pos) return(NULL); return((CCard*)m_cards.GetNext(m_pos)); }

	CString		m_csDll;			// +0x00
	CString		m_csDesc;			// +0x04
	CPtrList	m_cards;			// +0x08
	CCard*		m_pCurCard;			// +0x24
	POSITION	m_pos;				// +0x28
};

class CDisplayModes
{
public:
	CDisplayModes() { m_pCurRenderer = NULL; }
	~CDisplayModes() { Term(); }

	BOOL		Init(const char* sDir, const char* sFile);
	void		Term();
	CRenderer*	AddRenderer(const char* sDll);
	CRenderer*	FindRenderer(const char* sDll);
	BOOL		FillRendererList(HWND hList);
	BOOL		SelectCurRenderer(HWND hList);
	LRESULT		GetListSelData(HWND hList);
	int			FindRenderers(const char* sDir);
	BOOL		ReadDisplayConfig(const char* sFile);
	BOOL		UpdateLists(HWND hRenderer, HWND hCard, HWND hMode);
	BOOL		FillLists(HWND hRenderer, HWND hCard, HWND hMode);
	CString		GetCommands();
	void		SetDefaultModes();
	CRenderer*	GetFirstRenderer() { m_pos = m_renderers.GetHeadPosition(); if (!m_pos) return(NULL); return((CRenderer*)m_renderers.GetNext(m_pos)); }
	CRenderer*	GetNextRenderer() { if (!m_pos) return(NULL); return((CRenderer*)m_renderers.GetNext(m_pos)); }

	CString		m_csRenderDll;		// +0x00
	CPtrList	m_renderers;		// +0x04
	CRenderer*	m_pCurRenderer;		// +0x20
	POSITION	m_pos;				// +0x24
};


// EOF

#endif
