/****************************************************************************
;	library code: moves to src/lithshared/ later.
;	 MODULE:		DSLIST (.CPP)
;
;	PURPOSE:		The linked list of the DSndMgr library and the debug
;					output (dprintf) that the library uses
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// dslist.cpp -- library code: moves to src/lithshared/ later.
//
// SoftSnd.dll 0x10012380 .. 0x10012840 (VC5 /O2), between two parts of
// LIBCMT. The list is at 0x10012380 .. 0x10012410, the debug output at
// 0x10012410 .. 0x10012840. The static initializer of g_DPrintfInit
// (0x10012410) is between the two parts: they can be two object files
// of the same library.
//
// The DPRINTF environment variable selects the output device (MONO,
// FILE, FILEAPPEND, COM1, COM2, STDOUT, LPT1, LPT2, PRN) and the
// excluded levels ("X<min>-<max>" or "X<level>").


// Includes...

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "dsndmgr.h"


// Defines...

#define DPRINTF_UNINIT			0
#define DPRINTF_OFF				1
#define DPRINTF_MONO			2
#define DPRINTF_COM1			3
#define DPRINTF_COM2			4
#define DPRINTF_FILE			5
#define DPRINTF_FILEAPPEND		6
#define DPRINTF_STDOUT			7
#define DPRINTF_LPT1			8
#define DPRINTF_LPT2			9
#define DPRINTF_PRN				10

#define DPRINTF_MAXRANGES		16


// Classes...

// The levels that dprintf does not show.
class CDPrintfFilter
{
public:
	bool				IsExcluded(DWORD dwLevel);				// 0x10012450
	void				AddRange(DWORD dwMin, DWORD dwMax);		// 0x10012490
	void				Parse(char *pStr);						// 0x100124c0

public:
	DWORD				m_nRanges;
	struct
	{
		DWORD			m_dwMin;
		DWORD			m_dwMax;
	}					m_Ranges[DPRINTF_MAXRANGES];
};

// A global object: its constructor reads DPRINTF, its destructor closes
// the output file.
class CDPrintfInit
{
public:
						CDPrintfInit();							// 0x10012660
						~CDPrintfInit();						// 0x10012810
};


// Prototypes...

void		DPrintfOutput(char *pStr);


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDSLinkedList::AddHead   [0x10012380]
//
// ----------------------------------------------------------------------- //

void CDSLinkedList::AddHead(CDSLinkedListNode *pNode)
{
	pNode->m_pNext = m_pHead;
	pNode->m_pPrev = NULL;

	if (m_pHead)
		m_pHead->m_pPrev = pNode;
	else
		m_pTail = pNode;

	m_pHead = pNode;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDSLinkedList::AddTail   [0x100123b0]
//
// ----------------------------------------------------------------------- //

void CDSLinkedList::AddTail(CDSLinkedListNode *pNode)
{
	pNode->m_pNext = NULL;
	pNode->m_pPrev = m_pTail;

	if (m_pTail)
		m_pTail->m_pNext = pNode;
	else
		m_pHead = pNode;

	m_pTail = pNode;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDSLinkedList::Remove   [0x100123e0]
//
//	PURPOSE:	Removes a node. The node keeps its pointers.
//
// ----------------------------------------------------------------------- //

void CDSLinkedList::Remove(CDSLinkedListNode *pNode)
{
	if (pNode->m_pPrev)
		pNode->m_pPrev->m_pNext = pNode->m_pNext;
	else
		m_pHead = pNode->m_pNext;

	if (pNode->m_pNext)
		pNode->m_pNext->m_pPrev = pNode->m_pPrev;
	else
		m_pTail = pNode->m_pPrev;
}


// Globals...

CDPrintfInit		g_DPrintfInit;							// 0x10019758
CDPrintfFilter		g_DPrintfFilter;						// 0x10019760
int					g_nDPrintfMode;							// 0x100197ec
FILE				*g_pDPrintfFile;						// 0x100197f0


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDPrintfFilter::IsExcluded   [0x10012450]
//
// ----------------------------------------------------------------------- //

bool CDPrintfFilter::IsExcluded(DWORD dwLevel)
{
	DWORD i;

	for (i=0; i < m_nRanges; i++)
	{
		if (dwLevel >= m_Ranges[i].m_dwMin && dwLevel <= m_Ranges[i].m_dwMax)
			return(true);
	}

	return(false);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDPrintfFilter::AddRange   [0x10012490]
//
// ----------------------------------------------------------------------- //

void CDPrintfFilter::AddRange(DWORD dwMin, DWORD dwMax)
{
	// RETAIL BUG: the test uses m_nRanges + 1. Only 15 of the 16
	// ranges are used.
	if (m_nRanges + 1 < DPRINTF_MAXRANGES)
	{
		m_Ranges[m_nRanges].m_dwMin = dwMin;
		m_Ranges[m_nRanges].m_dwMax = dwMax;
		m_nRanges++;
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDPrintfFilter::Parse   [0x100124c0]
//
//	PURPOSE:	Reads the ranges ("X<min>-<max>" or "X<level>") of a
//				string
//
// ----------------------------------------------------------------------- //

void CDPrintfFilter::Parse(char *pStr)
{
	char szNum[256];
	char *p;
	DWORD dwMin, dwMax;

	while (*pStr)
	{
		pStr = strstr(pStr, "X");
		if (!pStr)
			return;

		pStr = strpbrk(pStr, "0123456789");
		if (!pStr)
			return;

		strcpy(szNum, pStr);
		p = szNum;
		while (*p)
		{
			if (*p >= '0' && *p <= '9')
			{
				p++;
				pStr++;
			}
			else
				*p = 0;
		}
		dwMin = atoi(szNum);

		if (*pStr == '-')
		{
			pStr = strpbrk(pStr, "0123456789");
			if (!pStr)
				return;

			strcpy(szNum, pStr);
			p = szNum;
			while (*p)
			{
				if (*p >= '0' && *p <= '9')
				{
					p++;
					pStr++;
				}
				else
					*p = 0;
			}
			dwMax = atoi(szNum);
		}
		else
			dwMax = dwMin;

		AddRange(dwMin, dwMax);
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	dprintf   [0x10012600]
//
//	PURPOSE:	Formats a debug string and sends it to the output
//
// ----------------------------------------------------------------------- //

void dprintf(char *pFormat, ...)
{
	char szBuf[256];
	va_list args;

	if (g_nDPrintfMode == DPRINTF_OFF || g_nDPrintfMode == DPRINTF_UNINIT)
		return;

	if (g_DPrintfFilter.IsExcluded(0))
		return;

	va_start(args, pFormat);
	vsprintf(szBuf, pFormat, args);
	va_end(args);

	DPrintfOutput(szBuf);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDPrintfInit::CDPrintfInit   [0x10012660]
//
//	PURPOSE:	Reads the DPRINTF environment variable
//
// ----------------------------------------------------------------------- //

CDPrintfInit::CDPrintfInit()
{
	char szEnv[256];
	char *pEnv;

	g_DPrintfFilter.m_nRanges = 0;
	g_nDPrintfMode = DPRINTF_OFF;

	pEnv = getenv("DPRINTF");
	if (pEnv)
	{
		strcpy(szEnv, pEnv);
		_strupr(szEnv);

		if (strstr(szEnv, "MONO"))
			g_nDPrintfMode = DPRINTF_MONO;
		if (strstr(szEnv, "FILE"))
			g_nDPrintfMode = DPRINTF_FILE;
		if (strstr(szEnv, "FILEAPPEND"))
			g_nDPrintfMode = DPRINTF_FILEAPPEND;
		if (strstr(szEnv, "COM1"))
			g_nDPrintfMode = DPRINTF_COM1;
		if (strstr(szEnv, "COM2"))
			g_nDPrintfMode = DPRINTF_COM2;
		if (strstr(szEnv, "STDOUT"))
			g_nDPrintfMode = DPRINTF_STDOUT;
		if (strstr(szEnv, "LPT1"))
			g_nDPrintfMode = DPRINTF_LPT1;

		// RETAIL BUG: LPT2 selects LPT1.
		if (strstr(szEnv, "LPT2"))
			g_nDPrintfMode = DPRINTF_LPT1;
		if (strstr(szEnv, "PRN"))
			g_nDPrintfMode = DPRINTF_PRN;

		g_DPrintfFilter.Parse(szEnv);
	}

	// RETAIL BUG: this overwrites the device that DPRINTF selected.
	g_nDPrintfMode = DPRINTF_MONO;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CDPrintfInit::~CDPrintfInit   [0x10012810]
//
// ----------------------------------------------------------------------- //

CDPrintfInit::~CDPrintfInit()
{
	if (g_nDPrintfMode == DPRINTF_FILE ||
		(g_nDPrintfMode > DPRINTF_STDOUT && g_nDPrintfMode <= DPRINTF_PRN))
	{
		fclose(g_pDPrintfFile);
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	DPrintfOutput
//
//	PURPOSE:	Sends a string to the output device. It is empty in this
//				build: the linker folds it into an empty LIBCMT function
//				(0x10003f20), thus it has no address in this range.
//
// ----------------------------------------------------------------------- //

void DPrintfOutput(char *pStr)
{
}
