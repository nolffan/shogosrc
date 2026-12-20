/****************************************************************************
;
;	 MODULE:		PREVIEW (.H)
;
;	PURPOSE:		The preview classes: one movie or demo, and the list
;					of the entries of one .ini file
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

#ifndef _PREVIEW_H_
#define _PREVIEW_H_


// Classes...

class CPreview
{
	// Member functions...

public:
	CPreview() { m_csName.Empty(); m_csFile.Empty(); m_csDir.Empty(); }
	~CPreview();						// inline, at the end of preview.cpp

	BOOL		Init(const char* sName, const char* sFile, const char* sDir);
	CString		GetPath();
	BOOL		Run();

	CString		GetName();					// in dlgdisplay.cpp (see there)


	// Member variables...

public:
	CString		m_csName;			// +0
	CString		m_csFile;			// +4
	CString		m_csDir;			// +8
};

class CPreviewList
{
	// Member functions...

public:
	CPreviewList() { m_csName.Empty(); m_csDir.Empty(); }
	~CPreviewList() { Term(); }

	BOOL		Init(const char* sIniFile, const char* sDir);
	void		Term();
	CPreview*	AddPreview(const char* sName, const char* sFile);
	BOOL		FillListBox(HWND hList);
	BOOL		RunSelected(HWND hList);


	// Member variables...

public:
	CString		m_csName;			// +0
	CString		m_csDir;			// +4
	CPtrList	m_list;				// +8
};


#endif
