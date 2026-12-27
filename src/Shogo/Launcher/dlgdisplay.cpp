/****************************************************************************
;
;	 MODULE:		DLGDISPLAY (.CPP)
;
;	PURPOSE:		The display modes: renderers, cards and modes
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Shogo.exe 0x401f30 .. 0x403ad0. Each *.REN in the game directory is a
// renderer DLL. Its GetSupportedModes gives a list of RMode structures.
// The launcher puts the list in a tree: one CCard for each card and one
// CDisplayMode for each mode of the card. ReadDisplayConfig reads the
// current selection back from autoexec.cfg, and GetCommands gives the
// command line for the current selection. NOLF's launcher
// (nolfsrc, src/engine/launcher/dlgdisplay.cpp) is a descendant.


// Includes...

#include "StdAfx.h"
#include "Io.h"
#include "Stdio.h"
#include "dlgdisplay.h"
#include "preview.h"
#ifdef SHOGOSRC_MODERN
#include "Utils.h"
#endif


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayMode::Init (0x401f30)
//
// ----------------------------------------------------------------------- //

BOOL CDisplayMode::Init(int nWidth, int nHeight, int nDepth)
{
	m_nWidth  = nWidth;
	m_nHeight = nHeight;
	m_nDepth  = nDepth;

	m_csName.Format("%i x %i x %i", nWidth, nHeight, nDepth);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayMode::GetDisplayName (0x401f70)
//
// ----------------------------------------------------------------------- //

CString CDisplayMode::GetDisplayName()
{
	return(GetName());
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCard::Init (0x401f90)
//
// ----------------------------------------------------------------------- //

BOOL CCard::Init(const char* sName, const char* sDesc, int bHardware)
{
	m_csName    = sName;
	m_csDesc    = sDesc;
	m_bHardware = bHardware;

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCard::Term (0x401fc0)
//
// ----------------------------------------------------------------------- //

void CCard::Term()
{
	POSITION pos = m_modes.GetHeadPosition();
	while (pos)
	{
		CDisplayMode* pMode = (CDisplayMode*)m_modes.GetNext(pos);
		if (pMode)
		{
			delete pMode;
		}
	}

	m_modes.RemoveAll();

	m_csName.Empty();

	m_bHardware = 0;
	m_pCurMode  = NULL;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCard::GetDisplayName (0x402010)
//
//	PURPOSE:	"<description> (<internal name>)"
//
// ----------------------------------------------------------------------- //

CString CCard::GetDisplayName()
{
	CString csName;
	csName.Format("%s (%s)", GetDesc(), GetName());

	return(csName);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCard::AddMode (0x4020e0)
//
// ----------------------------------------------------------------------- //

CDisplayMode* CCard::AddMode(int nWidth, int nHeight, int nDepth)
{
	CDisplayMode* pMode = new CDisplayMode;

	if (!pMode->Init(nWidth, nHeight, nDepth))
	{
		delete pMode;
		return(NULL);
	}

	m_modes.AddTail(pMode);

	return(pMode);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCard::FindMode (0x4021a0)
//
// ----------------------------------------------------------------------- //

CDisplayMode* CCard::FindMode(int nWidth, int nHeight, int nDepth)
{
	POSITION pos = m_modes.GetHeadPosition();
	while (pos)
	{
		CDisplayMode* pMode = (CDisplayMode*)m_modes.GetNext(pos);

		if (pMode->m_nWidth == nWidth && pMode->m_nHeight == nHeight && pMode->m_nDepth == nDepth)
		{
			return(pMode);
		}
	}

	return(NULL);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCard::SetCurMode (0x4021e0)
//
// ----------------------------------------------------------------------- //

BOOL CCard::SetCurMode(int nWidth, int nHeight, int nDepth)
{
	CDisplayMode* pMode = FindMode(nWidth, nHeight, nDepth);
	if (!pMode) return(FALSE);

	m_pCurMode = pMode;

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCard::SelectCurMode (0x402210)
//
//	PURPOSE:	Selects the list box item of m_pCurMode
//
// ----------------------------------------------------------------------- //

BOOL CCard::SelectCurMode(HWND hList)
{
	if (!hList) return(FALSE);
	if (!m_pCurMode) return(FALSE);

	int nCount = SendMessage(hList, LB_GETCOUNT, 0, 0);
	if (nCount <= 0) return(FALSE);

	for (int i = 0; i < nCount; i++)
	{
		LRESULT nData = SendMessage(hList, LB_GETITEMDATA, i, 0);
		if (nData == LB_ERR) continue;

		if (nData == (LRESULT)m_pCurMode)
		{
			SendMessage(hList, LB_SETCURSEL, i, 0);
			return(TRUE);
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCard::FillModeList (0x402290)
//
// ----------------------------------------------------------------------- //

BOOL CCard::FillModeList(HWND hList)
{
	if (!hList) return(FALSE);

	SendMessage(hList, LB_RESETCONTENT, 0, 0);

	POSITION pos = m_modes.GetHeadPosition();
	while (pos)
	{
		CDisplayMode* pMode = (CDisplayMode*)m_modes.GetNext(pos);

		int nIndex = SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)(const char*)pMode->GetDisplayName());

		if (nIndex != LB_ERR)
		{
			SendMessage(hList, LB_SETITEMDATA, nIndex, (LPARAM)pMode);
		}
	}

	if (!SelectCurMode(hList))
	{
		SendMessage(hList, LB_SETCURSEL, 0, 0);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::Init (0x402380)
//
//	PURPOSE:	Loads one renderer DLL, gets its description (string 5)
//				and puts its modes in cards
//
// ----------------------------------------------------------------------- //

BOOL CRenderer::Init(const char* sDll)
{
	m_csDll = sDll;

	UINT nOldMode = SetErrorMode(SEM_NOOPENFILEERRORBOX);
	HMODULE hModule = LoadLibrary(sDll);
	SetErrorMode(nOldMode);

	if (!hModule) return(FALSE);

	FARPROC pfnGetSupportedModes = GetProcAddress(hModule, "GetSupportedModes");
	if (!pfnGetSupportedModes)
	{
		FreeLibrary(hModule);
		return(FALSE);
	}

	FARPROC pfnFreeModeList = GetProcAddress(hModule, "FreeModeList");
	if (!pfnFreeModeList)
	{
		FreeLibrary(hModule);
		return(FALSE);
	}

	char sDesc[256];
	sDesc[0] = '\0';
	if (LoadString(hModule, RDLL_DESCRIPTION_STRINGID, sDesc, 255) > 0)
	{
		m_csDesc = sDesc;
	}

	RMode* pModes = ((RMode* (*)())pfnGetSupportedModes)();
	if (!pModes)
	{
		FreeLibrary(hModule);
		return(FALSE);
	}

	RMode* pMode = pModes;
	do
	{
		CCard* pCard = FindCard(pMode);
		if (!pCard)
		{
			pCard = AddCard(pMode);
		}

		if (pCard)
		{
			pCard->AddMode(pMode->m_Width, pMode->m_Height, pMode->m_BitDepth);
		}

		pMode = pMode->m_pNext;
	}
	while (pMode);

	((void (*)(RMode*))pfnFreeModeList)(pModes);

	FreeLibrary(hModule);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::Term (0x4024d0)
//
// ----------------------------------------------------------------------- //

void CRenderer::Term()
{
	POSITION pos = m_cards.GetHeadPosition();
	while (pos)
	{
		CCard* pCard = (CCard*)m_cards.GetNext(pos);
		if (pCard)
		{
			delete pCard;
		}
	}

	m_cards.RemoveAll();

	m_csDll.Empty();
	m_csDesc.Empty();

	m_pCurCard = NULL;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::GetDisplayName (0x402520)
//
//	PURPOSE:	"<description> (<dll>)", or the DLL name if the DLL has
//				no description string
//
// ----------------------------------------------------------------------- //

CString CRenderer::GetDisplayName()
{
	CString csName;

	if (m_csDesc.IsEmpty())
	{
		csName = m_csDll;
	}
	else
	{
		csName.Format("%s (%s)", GetDesc(), GetName());
	}

	return(csName);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::AddCard (0x402600)
//
// ----------------------------------------------------------------------- //

CCard* CRenderer::AddCard(const char* sName, const char* sDesc, int bHardware)
{
	if (!sName) return(NULL);
	if (!sDesc) return(NULL);

	CCard* pCard = new CCard;

	if (!pCard->Init(sName, sDesc, bHardware))
	{
		delete pCard;
		return(NULL);
	}

	m_cards.AddTail(pCard);

	return(pCard);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::AddCard (0x402720)
//
// ----------------------------------------------------------------------- //

CCard* CRenderer::AddCard(RMode* pMode)
{
	if (!pMode) return(NULL);

	return(AddCard(pMode->m_InternalName, pMode->m_Description, pMode->m_bHardware));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::FindCard (0x402750)
//
// ----------------------------------------------------------------------- //

CCard* CRenderer::FindCard(const char* sName)
{
	POSITION pos = m_cards.GetHeadPosition();
	while (pos)
	{
		CCard* pCard = (CCard*)m_cards.GetNext(pos);

		if (strcmp(pCard->GetName(), sName) == 0)
		{
			return(pCard);
		}
	}

	return(NULL);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::FindCard (0x4027e0)
//
// ----------------------------------------------------------------------- //

CCard* CRenderer::FindCard(RMode* pMode)
{
	if (!pMode) return(NULL);

	return(FindCard(pMode->m_InternalName));
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::SetCurCard (0x402800)
//
// ----------------------------------------------------------------------- //

BOOL CRenderer::SetCurCard(const char* sName)
{
	CCard* pCard = FindCard(sName);
	if (!pCard) return(FALSE);

	m_pCurCard = pCard;

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::SelectCurCard (0x402830)
//
// ----------------------------------------------------------------------- //

BOOL CRenderer::SelectCurCard(HWND hList)
{
	if (!hList) return(FALSE);
	if (!m_pCurCard) return(FALSE);

	int nCount = SendMessage(hList, LB_GETCOUNT, 0, 0);
	if (nCount <= 0) return(FALSE);

	for (int i = 0; i < nCount; i++)
	{
		LRESULT nData = SendMessage(hList, LB_GETITEMDATA, i, 0);
		if (nData == LB_ERR) continue;

		if (nData == (LRESULT)m_pCurCard)
		{
			SendMessage(hList, LB_SETCURSEL, i, 0);
			return(TRUE);
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::FillCardList (0x4028b0)
//
//	PURPOSE:	Fills the card list. If there is no current card, it
//				selects the last card
//
// ----------------------------------------------------------------------- //

BOOL CRenderer::FillCardList(HWND hList)
{
	if (!hList) return(FALSE);

	SendMessage(hList, LB_RESETCONTENT, 0, 0);

	POSITION pos = m_cards.GetHeadPosition();
	while (pos)
	{
		CCard* pCard = (CCard*)m_cards.GetNext(pos);

		int nIndex = SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)(const char*)pCard->GetDisplayName());

		if (nIndex != LB_ERR)
		{
			SendMessage(hList, LB_SETITEMDATA, nIndex, (LPARAM)pCard);
		}
	}

	if (!SelectCurCard(hList))
	{
		int nCount = SendMessage(hList, LB_GETCOUNT, 0, 0);
		if (nCount > 0 && SendMessage(hList, LB_SETCURSEL, nCount - 1, 0) == LB_ERR)
		{
			SendMessage(hList, LB_SETCURSEL, 0, 0);
		}
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::Init (0x4029c0)
//
// ----------------------------------------------------------------------- //

BOOL CDisplayModes::Init(const char* sDir, const char* sFile)
{
	m_csRenderDll = sDir;

	CWaitCursor wait;

	if (FindRenderers(sDir) < 0)
	{
		return(FALSE);
	}

	SetDefaultModes();

	ReadDisplayConfig(sFile);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::Term (0x402a70)
//
// ----------------------------------------------------------------------- //

void CDisplayModes::Term()
{
	POSITION pos = m_renderers.GetHeadPosition();
	while (pos)
	{
		CRenderer* pRenderer = (CRenderer*)m_renderers.GetNext(pos);
		if (pRenderer)
		{
			delete pRenderer;
		}
	}

	m_renderers.RemoveAll();

	m_pCurRenderer = NULL;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::AddRenderer (0x402ab0)
//
// ----------------------------------------------------------------------- //

CRenderer* CDisplayModes::AddRenderer(const char* sDll)
{
	if (!sDll) return(NULL);

	CRenderer* pRenderer = new CRenderer;

	if (!pRenderer->Init(sDll))
	{
		delete pRenderer;
		return(NULL);
	}

	m_renderers.AddTail(pRenderer);

	return(pRenderer);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::FindRenderer (0x402be0)
//
// ----------------------------------------------------------------------- //

CRenderer* CDisplayModes::FindRenderer(const char* sDll)
{
	if (!sDll) return(NULL);

	POSITION pos = m_renderers.GetHeadPosition();
	while (pos)
	{
		CRenderer* pRenderer = (CRenderer*)m_renderers.GetNext(pos);
		if (pRenderer)
		{
			if (strcmp(sDll, pRenderer->GetName()) == 0)
			{
				return(pRenderer);
			}
		}
	}

	return(NULL);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::FillRendererList (0x402c80)
//
// ----------------------------------------------------------------------- //

BOOL CDisplayModes::FillRendererList(HWND hList)
{
	if (!hList) return(FALSE);

	SendMessage(hList, LB_RESETCONTENT, 0, 0);

	POSITION pos = m_renderers.GetHeadPosition();
	while (pos)
	{
		CRenderer* pRenderer = (CRenderer*)m_renderers.GetNext(pos);

		int nIndex = SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)(const char*)pRenderer->GetDisplayName());

		if (nIndex != LB_ERR)
		{
			SendMessage(hList, LB_SETITEMDATA, nIndex, (LPARAM)pRenderer);
		}
	}

	if (!SelectCurRenderer(hList))
	{
		SendMessage(hList, LB_SETCURSEL, 0, 0);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::SelectCurRenderer (0x402d70)
//
// ----------------------------------------------------------------------- //

BOOL CDisplayModes::SelectCurRenderer(HWND hList)
{
	if (!hList) return(FALSE);
	if (!m_pCurRenderer) return(FALSE);

	int nCount = SendMessage(hList, LB_GETCOUNT, 0, 0);
	if (nCount <= 0) return(FALSE);

	for (int i = 0; i < nCount; i++)
	{
		LRESULT nData = SendMessage(hList, LB_GETITEMDATA, i, 0);
		if (nData == LB_ERR) continue;

		if (nData == (LRESULT)m_pCurRenderer)
		{
			SendMessage(hList, LB_SETCURSEL, i, 0);
			return(TRUE);
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCard::GetListSelData (folded with 0x402df0)
//
// ----------------------------------------------------------------------- //

LRESULT CCard::GetListSelData(HWND hList)
{
	LRESULT nIndex;
	LRESULT nData;

	if (hList &&
		(nIndex = SendMessage(hList, LB_GETCURSEL, 0, 0)) != LB_ERR &&
		(nData = SendMessage(hList, LB_GETITEMDATA, nIndex, 0)) != LB_ERR)
	{
		return(nData);
	}

	return(0);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CRenderer::GetListSelData (folded with 0x402df0)
//
// ----------------------------------------------------------------------- //

LRESULT CRenderer::GetListSelData(HWND hList)
{
	LRESULT nIndex;
	LRESULT nData;

	if (hList &&
		(nIndex = SendMessage(hList, LB_GETCURSEL, 0, 0)) != LB_ERR &&
		(nData = SendMessage(hList, LB_GETITEMDATA, nIndex, 0)) != LB_ERR)
	{
		return(nData);
	}

	return(0);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::GetListSelData (0x402df0)
//
//	PURPOSE:	Gets the item data of the selection of a list box, or 0
//
// ----------------------------------------------------------------------- //

LRESULT CDisplayModes::GetListSelData(HWND hList)
{
	LRESULT nIndex;
	LRESULT nData;

	if (hList &&
		(nIndex = SendMessage(hList, LB_GETCURSEL, 0, 0)) != LB_ERR &&
		(nData = SendMessage(hList, LB_GETITEMDATA, nIndex, 0)) != LB_ERR)
	{
		return(nData);
	}

	return(0);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::FindRenderers (0x402e30)
//
//	PURPOSE:	Adds one renderer for each *.REN in sDir. Returns the
//				number of renderers that it added
//
// ----------------------------------------------------------------------- //

int CDisplayModes::FindRenderers(const char* sDir)
{
	char sSpec[256];
	struct _finddata_t fileinfo;

	if (!sDir || strlen(sDir) == 0)
	{
		strcpy(sSpec, "*.REN");
	}
	else if (sDir[strlen(sDir) - 1] != '\\')
	{
		sprintf(sSpec, "%s\\*.REN", sDir);
	}
	else
	{
		sprintf(sSpec, "%s*.REN", sDir);
	}

	int nCount = 0;

	long hFind = _findfirst(sSpec, &fileinfo);

	BOOL bMore = (hFind != -1);
	while (bMore)
	{
		CRenderer* pRenderer = AddRenderer(fileinfo.name);
		if (pRenderer)
		{
			nCount++;
		}

		if (_findnext(hFind, &fileinfo) == -1) bMore = FALSE;
	}

	return(nCount);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::ReadDisplayConfig (0x402f20)
//
//	PURPOSE:	Reads the renderer, card and mode back from the console
//				variables in autoexec.cfg
//
// ----------------------------------------------------------------------- //

BOOL CDisplayModes::ReadDisplayConfig(const char* sFile)
{
	if (!sFile) return(FALSE);

	OFSTRUCT of;
	if (OpenFile(sFile, &of, OF_EXIST) == HFILE_ERROR) return(FALSE);

	FILE* pFile = fopen(sFile, "r");
	if (!pFile) return(FALSE);

	char sLine[512];
	char sRenderer[128];
	char sRenderDll[128];
	char sCardDesc[128];
	char sWidth[64];
	char sHeight[64];
	char sDepth[64];

	BOOL bRenderDll = FALSE;
	BOOL bRenderer  = FALSE;
	BOOL bCardDesc  = FALSE;
	BOOL bWidth     = FALSE;
	BOOL bHeight    = FALSE;
	BOOL bDepth     = FALSE;

	strcpy(sWidth,  "640");
	strcpy(sHeight, "480");
#ifdef SHOGOSRC_MODERN
	strcpy(sDepth,  "32");		// M-4: 32-bit colour by default
#else
	strcpy(sDepth,  "16");
#endif

	// RETAIL BUG: a line can have 511 characters, but the value buffers
	// have only 128 or 64. strcpy does not examine the length, so a long
	// value in autoexec.cfg overflows the stack. If a value is empty,
	// pEnd starts one character before the buffer.

	while (fgets(sLine, 512, pFile))
	{
		char* pPos = sLine;
		if (sLine[0] == '"')
		{
			pPos = &sLine[1];
		}

		if (strnicmp(pPos, "RenderDll", 9) == 0)
		{
			pPos += 9;
			while (*pPos == '"' || *pPos == ' ') pPos++;

#ifdef SHOGOSRC_MODERN
			CopyConfigValue(sRenderDll, sizeof(sRenderDll), pPos);	// M-B20
#else
			strcpy(sRenderDll, pPos);

			char* pEnd = &sRenderDll[strlen(sRenderDll) - 1];
			while ((*pEnd == '"' || *pEnd == '\n') && pEnd > sRenderDll) pEnd--;
			pEnd[1] = '\0';
#endif

			bRenderDll = TRUE;
		}
		else if (strnicmp(pPos, "Renderer", 8) == 0)
		{
			pPos += 8;
			while (*pPos == '"' || *pPos == ' ') pPos++;

#ifdef SHOGOSRC_MODERN
			CopyConfigValue(sRenderer, sizeof(sRenderer), pPos);	// M-B20
#else
			strcpy(sRenderer, pPos);

			char* pEnd = &sRenderer[strlen(sRenderer) - 1];
			while ((*pEnd == '"' || *pEnd == '\n') && pEnd > sRenderer) pEnd--;
			pEnd[1] = '\0';
#endif

			bRenderer = TRUE;
		}
		else if (strnicmp(pPos, "CardDesc", 8) == 0)
		{
			pPos += 8;
			while (*pPos == '"' || *pPos == ' ') pPos++;

#ifdef SHOGOSRC_MODERN
			CopyConfigValue(sCardDesc, sizeof(sCardDesc), pPos);	// M-B20
#else
			strcpy(sCardDesc, pPos);

			char* pEnd = &sCardDesc[strlen(sCardDesc) - 1];
			while ((*pEnd == '"' || *pEnd == '\n') && pEnd > sCardDesc) pEnd--;
			pEnd[1] = '\0';
#endif

			bCardDesc = TRUE;
		}
		else if (strnicmp(pPos, "ScreenWidth", 11) == 0)
		{
			pPos += 11;
			while (*pPos == '"' || *pPos == ' ') pPos++;

#ifdef SHOGOSRC_MODERN
			CopyConfigValue(sWidth, sizeof(sWidth), pPos);	// M-B20
#else
			strcpy(sWidth, pPos);

			char* pEnd = &sWidth[strlen(sWidth) - 1];
			while ((*pEnd == '"' || *pEnd == '\n') && pEnd > sWidth) pEnd--;
			pEnd[1] = '\0';
#endif

			bWidth = TRUE;
		}
		else if (strnicmp(pPos, "ScreenHeight", 12) == 0)
		{
			pPos += 12;
			while (*pPos == '"' || *pPos == ' ') pPos++;

#ifdef SHOGOSRC_MODERN
			CopyConfigValue(sHeight, sizeof(sHeight), pPos);	// M-B20
#else
			strcpy(sHeight, pPos);

			char* pEnd = &sHeight[strlen(sHeight) - 1];
			while ((*pEnd == '"' || *pEnd == '\n') && pEnd > sHeight) pEnd--;
			pEnd[1] = '\0';
#endif

			bHeight = TRUE;
		}
		else if (strnicmp(pPos, "ScreenDepth", 11) == 0)
		{
			pPos += 11;
			while (*pPos == '"' || *pPos == ' ') pPos++;

#ifdef SHOGOSRC_MODERN
			CopyConfigValue(sDepth, sizeof(sDepth), pPos);	// M-B20
#else
			strcpy(sDepth, pPos);

			char* pEnd = &sDepth[strlen(sDepth) - 1];
			while ((*pEnd == '"' || *pEnd == '\n') && pEnd > sDepth) pEnd--;
			pEnd[1] = '\0';
#endif

			bDepth = TRUE;
		}

		if (bRenderDll && bRenderer && bCardDesc && bWidth && bHeight && bDepth)
		{
			break;
		}
	}

#ifdef SHOGOSRC_MODERN
	// M-21 (docs/MODERN.md): the name "d3d.ren" (the retail configuration
	// files) is the Direct3D 9 renderer, d3d9.ren, as in the engine. The
	// DirectX 6 renderer is d3d6.ren.
	if (bRenderDll && stricmp(sRenderDll, "d3d.ren") == 0)
	{
		strcpy(sRenderDll, "d3d9.ren");
	}

#endif
	if (bRenderDll)
	{
		m_pCurRenderer = FindRenderer(sRenderDll);

		if (m_pCurRenderer)
		{
			if (bCardDesc)
			{
				m_pCurRenderer->SetCurCard(sCardDesc);
			}

			CCard* pCard = m_pCurRenderer->m_pCurCard;
			if (pCard)
			{
				pCard->SetCurMode(atoi(sWidth), atoi(sHeight), atoi(sDepth));
			}
		}
	}

	fclose(pFile);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::UpdateLists (0x403460)
//
//	PURPOSE:	Updates the current renderer, card and mode from the
//				selections of the three lists. A change at a higher level
//				fills the lists below it again
//
// ----------------------------------------------------------------------- //

BOOL CDisplayModes::UpdateLists(HWND hRenderer, HWND hCard, HWND hMode)
{
	if (!hRenderer) return(FALSE);
	if (!hCard) return(FALSE);
	if (!hMode) return(FALSE);

	BOOL bChanged = FALSE;

	CRenderer* pCurRenderer = m_pCurRenderer;
	CRenderer* pRenderer = (CRenderer*)GetListSelData(hRenderer);
	if (pCurRenderer != pRenderer)
	{
		m_pCurRenderer = pRenderer;

		if (!SelectCurRenderer(hRenderer)) return(FALSE);

		if (pRenderer)
		{
			pRenderer->FillCardList(hCard);
		}

		bChanged = TRUE;
	}

	if (!pRenderer) return(FALSE);

	CCard* pCurCard = pRenderer->m_pCurCard;
	CCard* pCard = (CCard*)pRenderer->GetListSelData(hCard);
	if (pCurCard != pCard || bChanged)
	{
		pRenderer->m_pCurCard = pCard;

		if (!pRenderer->SelectCurCard(hCard)) return(FALSE);

		if (pCard)
		{
			pCard->FillModeList(hMode);
		}

		bChanged = TRUE;
	}

	if (!pCard) return(FALSE);

	CDisplayMode* pCurMode = pCard->m_pCurMode;
	CDisplayMode* pMode = (CDisplayMode*)pCard->GetListSelData(hMode);
	if (pCurMode != pMode || bChanged)
	{
		pCard->m_pCurMode = pMode;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::FillLists (0x403580)
//
//	PURPOSE:	Fills the renderer list, then the card list of the
//				selected renderer, then the mode list of the selected card
//
// ----------------------------------------------------------------------- //

BOOL CDisplayModes::FillLists(HWND hRenderer, HWND hCard, HWND hMode)
{
	if (!hRenderer) return(FALSE);
	if (!hCard) return(FALSE);
	if (!hMode) return(FALSE);

	FillRendererList(hRenderer);

	CRenderer* pRenderer = (CRenderer*)GetListSelData(hRenderer);
	if (!pRenderer) return(FALSE);

	pRenderer->FillCardList(hCard);

	CCard* pCard = (CCard*)pRenderer->GetListSelData(hCard);
	if (!pCard) return(FALSE);

	pCard->FillModeList(hMode);

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::GetCommands (0x403610)
//
//	PURPOSE:	Gives the console variable commands of the current
//				selection
//
// ----------------------------------------------------------------------- //

CString CDisplayModes::GetCommands()
{
	if (!m_pCurRenderer) return(CString(""));

	CString csRenderDll = m_pCurRenderer->GetName();
	if (csRenderDll.IsEmpty()) return(CString(""));

	CCard* pCard = m_pCurRenderer->m_pCurCard;
	if (!pCard) return(CString(""));

	CString csDesc = pCard->GetDesc();
	if (csDesc.IsEmpty()) return(CString(""));

	CString csName = pCard->GetName();

	CString csCommands;

	csCommands  = "++RenderDll ";
	csCommands += csRenderDll;
	csCommands += " ++CardDesc ";
	csCommands += csName;
	csCommands += " ++Renderer ";
	csCommands += "\"";
	csCommands += csDesc;
	csCommands += "\"";

	CDisplayMode* pMode = pCard->m_pCurMode;
	if (pMode)
	{
		CString csMode;
		csMode.Format(" ++screenwidth %i ++screenheight %i ++screendepth %i", pMode->m_nWidth, pMode->m_nHeight, pMode->m_nDepth);

		csCommands += csMode;
	}

	return(csCommands);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDisplayModes::SetDefaultModes (0x403820)
//
//	PURPOSE:	Gives a mode to each card that has no current mode
//
// ----------------------------------------------------------------------- //

// The iteration uses the inline GetFirst and GetNext functions of the
// classes (dlgdisplay.h): the retail code reads m_pos again in each
// expansion. Hardware cards start at 640 x 480, software cards at the
// lowest mode.

#ifdef SHOGOSRC_MODERN
// M-4 (docs/MODERN.md): the mode of this size with 32 bits for each pixel
// if the card has one, else the mode with 16 bits
static CDisplayMode* FindMode32(CCard* pCard, int nWidth, int nHeight)
{
	CDisplayMode* pMode = pCard->FindMode(nWidth, nHeight, 32);
	if (!pMode) pMode = pCard->FindMode(nWidth, nHeight, 16);
	return(pMode);
}

#endif
void CDisplayModes::SetDefaultModes()
{
	CRenderer* pRenderer = GetFirstRenderer();

	while (pRenderer)
	{
		CCard* pCard = pRenderer->GetFirstCard();

		while (pCard)
		{
			if (!pCard->m_pCurMode)
			{
				CDisplayMode* pMode;

#ifdef SHOGOSRC_MODERN
				// M-4: the same sizes, at 32 bits when the card has them
				if (!pCard->m_bHardware)
				{
					pMode = FindMode32(pCard, 320, 200);
					if (!pMode) pMode = FindMode32(pCard, 320, 240);
					if (!pMode) pMode = FindMode32(pCard, 512, 384);
					if (!pMode) pMode = FindMode32(pCard, 640, 400);
					if (!pMode) pMode = FindMode32(pCard, 640, 480);
				}
				else
				{
					pMode = FindMode32(pCard, 640, 480);
					if (!pMode) pMode = FindMode32(pCard, 512, 384);
					if (!pMode) pMode = FindMode32(pCard, 800, 600);
				}
#else
				if (!pCard->m_bHardware)
				{
					pMode = pCard->FindMode(320, 200, 16);
					if (!pMode) pMode = pCard->FindMode(320, 240, 16);
					if (!pMode) pMode = pCard->FindMode(512, 384, 16);
					if (!pMode) pMode = pCard->FindMode(640, 400, 16);
					if (!pMode) pMode = pCard->FindMode(640, 480, 16);
				}
				else
				{
					pMode = pCard->FindMode(640, 480, 16);
					if (!pMode) pMode = pCard->FindMode(512, 384, 16);
					if (!pMode) pMode = pCard->FindMode(800, 600, 16);
				}
#endif

				pCard->m_pCurMode = pMode;
			}

			pCard = pRenderer->GetNextCard();
		}

		pRenderer = GetNextRenderer();
	}
}


// ----------------------------------------------------------------------- //
//
//	The inline functions of CDisplayMode, CCard and CRenderer
//	(0x403970 .. 0x403acd)
//
//	The order of the definitions gives the retail order of the copies.
//	The linker folds identical functions into one copy (CCard::GetName,
//	CRenderer::GetName and CPreview::GetName, below; CCard::GetDesc and
//	CRenderer::GetDesc). It keeps one function of the group, at the
//	position of that function. Thus the two GetDesc functions are
//	between ~CCard and ~CRenderer (0x403a20), and the two GetName
//	functions are after ~CRenderer (0x403ab0).
//
// ----------------------------------------------------------------------- //

inline CDisplayMode::~CDisplayMode()						// 0x403970
{
	m_nWidth  = 0;
	m_nHeight = 0;
}

inline CString CDisplayMode::GetName()						// 0x403990
{
	return(m_csName);
}

inline CCard::~CCard()										// 0x4039b0
{
	Term();
}

inline CString CCard::GetDesc()								// folded with 0x403a20
{
	return(m_csDesc);
}

inline CString CRenderer::GetDesc()							// 0x403a20
{
	return(m_csDesc);
}

inline CRenderer::~CRenderer()								// 0x403a40
{
	Term();
}

// The three GetName functions are not inline. In retail they were
// probably inline (CPreview::GetName in preview.h), and the linker kept
// the copy of dlgdisplay.obj. Our linker (link 5.10.7303, not 7287) keeps
// one copy of a group of identical inline functions by an order that
// changes when other symbols of the link change: sometimes it kept the
// copy of preview.obj, and dlghelp.obj and preview.obj moved by 0x20
// bytes. It folds identical functions only when all are inline or all
// are not inline. Here all three are not inline and in this object, after
// ~CRenderer, thus the copy is at 0x403ab0 always. The code is the same.

CString CCard::GetName()									// folded with 0x403ab0
{
	return(m_csName);
}

CString CRenderer::GetName()								// 0x403ab0
{
	return(m_csDll);
}

CString CPreview::GetName()									// folded with 0x403ab0
{
	return(m_csName);
}


// EOF
