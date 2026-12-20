/****************************************************************************
;
;	 MODULE:		PREVIEW (.CPP)
;
;	PURPOSE:		The game previews on the CD: a list of movies and a
;					list of demos. An .ini file gives the entries: each
;					section has the name of the entry and the file to
;					give to the shell
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Shogo.exe 0x4040d0 .. 0x404799. The copy of CPreview::GetName is at
// 0x403ab0, before this file (see the end of dlgdisplay.cpp). The out-of-line copy of
// CPreview::~CPreview (for CPreviewList::Term) is the last function
// (0x404720). NOLF's preview.cpp is a descendant of this file.


// Includes...

#include "StdAfx.h"
#include "preview.h"


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CPreview::Init
//
//	PURPOSE:	Initializes the preview (0x4040d0)
//
// ----------------------------------------------------------------------- //

BOOL CPreview::Init(const char* sName, const char* sFile, const char* sDir)
{
	m_csName = sName;
	m_csFile = sFile;
	m_csDir  = sDir;

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CPreview::GetPath
//
//	PURPOSE:	Gets the full path of the preview file: the directory, a
//				backslash if necessary, and the file (0x404100)
//
// ----------------------------------------------------------------------- //

CString CPreview::GetPath()
{
	CString csPath = m_csDir;

	int  nLen   = csPath.GetLength();
	BOOL bSlash = FALSE;

	if (nLen > 0 && csPath[nLen - 1] == '\\')
	{
		bSlash = TRUE;
	}

	if (!bSlash)
	{
		csPath += "\\";
	}

	csPath += m_csFile;

	return(csPath);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CPreview::Run
//
//	PURPOSE:	Gives the preview file to the shell (0x4041b0)
//
// ----------------------------------------------------------------------- //

BOOL CPreview::Run()
{
	CString csPath = GetPath();

	if (csPath.IsEmpty())
	{
		return(FALSE);
	}

	if (ShellExecute(NULL, NULL, csPath, NULL, NULL, SW_SHOWNORMAL) <= (HINSTANCE)32)
	{
		return(FALSE);
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CPreviewList::Init
//
//	PURPOSE:	Reads each section of the .ini file (in sDir, or in the
//				current directory) into the list (0x404260)
//
// ----------------------------------------------------------------------- //

BOOL CPreviewList::Init(const char* sIniFile, const char* sDir)
{
	if (!sIniFile) return(FALSE);

	m_csName = sIniFile;
	m_csDir  = sDir;

	char sCurDir[256];
	if (m_csDir.IsEmpty())
	{
		GetCurrentDirectory(250, sCurDir);
		m_csDir = sCurDir;
	}

	CString csPath;
	csPath = m_csDir;

	int nLen = csPath.GetLength();
	if (nLen > 0 && csPath[nLen - 1] != '\\')
	{
		csPath += "\\";
	}

	csPath += m_csName;

	char sSections[1024];
	if (GetPrivateProfileSectionNames(sSections, 1020, csPath) <= 1)
	{
		return(FALSE);
	}

	char sName[64];
	char sFile[64];

	char* pPos = sSections;
	while (pPos)
	{
		if (!*pPos) break;

		CString csSection = pPos;

		GetPrivateProfileString(csSection, "Name", "", sName, 60, csPath);
		GetPrivateProfileString(csSection, "File", "", sFile, 60, csPath);

		if (!AddPreview(sName, sFile))
		{
			return(FALSE);
		}

		pPos += csSection.GetLength() + 1;
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CPreviewList::Term
//
//	PURPOSE:	Deletes the previews and clears the list (0x404460)
//
// ----------------------------------------------------------------------- //

void CPreviewList::Term()
{
	POSITION pos = m_list.GetHeadPosition();
	while (pos)
	{
		CPreview* pPreview = (CPreview*)m_list.GetNext(pos);
		if (pPreview)
		{
			delete pPreview;
		}
	}

	m_list.RemoveAll();

	m_csName.Empty();
	m_csDir.Empty();
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CPreviewList::AddPreview
//
//	PURPOSE:	Makes a preview and adds it to the list (0x4044b0)
//
// ----------------------------------------------------------------------- //

CPreview* CPreviewList::AddPreview(const char* sName, const char* sFile)
{
	if (!sName) return(NULL);
	if (!sFile) return(NULL);

	CPreview* pPreview = new CPreview;

	if (!pPreview->Init(sName, sFile, m_csDir))
	{
		delete pPreview;
		return(NULL);
	}

	m_list.AddTail(pPreview);

	return(pPreview);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CPreviewList::FillListBox
//
//	PURPOSE:	Puts the names of the previews in the list box. The item
//				data is the preview (0x4045f0)
//
// ----------------------------------------------------------------------- //

BOOL CPreviewList::FillListBox(HWND hList)
{
	if (!hList) return(FALSE);

	SendMessage(hList, LB_RESETCONTENT, 0, 0);

	POSITION pos = m_list.GetHeadPosition();
	while (pos)
	{
		CPreview* pPreview = (CPreview*)m_list.GetNext(pos);

		int nIndex = SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)(const char*)pPreview->GetName());

		if (nIndex != LB_ERR)
		{
			SendMessage(hList, LB_SETITEMDATA, nIndex, (LPARAM)pPreview);
		}
	}

	return(TRUE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CPreviewList::RunSelected
//
//	PURPOSE:	Runs the preview that is selected in the list box
//				(0x4046b0)
//
// ----------------------------------------------------------------------- //

BOOL CPreviewList::RunSelected(HWND hList)
{
	if (!hList) return(FALSE);

	int nIndex = SendMessage(hList, LB_GETCURSEL, 0, 0);
	if (nIndex == LB_ERR) return(FALSE);

	CPreview* pPreview = (CPreview*)SendMessage(hList, LB_GETITEMDATA, nIndex, 0);
	if ((int)pPreview == LB_ERR) return(FALSE);

	if (!pPreview) return(FALSE);

	return(pPreview->Run() != 0);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CPreview::~CPreview   [0x404720]
//
//	PURPOSE:	The inline destructor of CPreview
//
//	COMMENT:	The definition must be the last item of this file. The
//				compiler writes the out-of-line copy (for
//				CPreviewList::Term) where the definition is. In the
//				retail object it is the last function.
//
// ----------------------------------------------------------------------- //

inline CPreview::~CPreview()
{
	m_csName.Empty();
	m_csFile.Empty();
	m_csDir.Empty();
}


// EOF...
