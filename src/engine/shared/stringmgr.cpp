//------------------------------------------------------------------
//
//	FILE	  : stringmgr.cpp
//
//	PURPOSE	  : The engine's strings (HSTRING): reference counted
//              copies in one list, and the formatted strings of the
//              string resources.
//
//	NOTE	  : Client.exe 0x460b00..0x460ea8 (13 functions),
//              server.dll 0x1002937f..0x1002964f (12 functions; it
//              does not have str_GetNumStringCharacters). The survey
//              gave the end of this code to tcpdriver.cpp in both
//              binaries, and gave server 0x10029015..0x1002937f
//              (streamsim.cpp) to this file. The file name and the
//              code shape are from the LithTech 3.x engine
//              (kernel/src/sys/win/stringmgr.cpp).
//
//              Some function names are not the 3.x names: they are
//              the names that the callers in this tree use (see each
//              function).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include <mbstring.h>


// Defined in other files (to headers at integration)
extern long	g_bDebugStrings;	// Client 0x48b248, server 0x1004de50 (engine_vars.cpp)


// ----------------------------------------------------------------------- //
// Structures.
// ----------------------------------------------------------------------- //

// The function that str_ShowAllStringsAllocated calls for each string.
typedef void (*StringShowFn)(char *pString, void *pUser);

// A string. 0x18 bytes and the characters (Client 0x460cb4 allocates
// the length + 0x17).
struct StringWrapper
{
	GLink	m_GLink;		// +0x00 in g_StringHead (Client 0x460ce2)
	int		m_RefCount;		// +0x0c (Client 0x460ccb)
	D_WORD	m_StringLen;	// +0x10 the number of CHARACTERS in the string (Client 0x460cd2)
	D_WORD	m_DataLen;		// +0x12 the length of m_Bytes, with the 0 at the end (Client 0x460cbf)
	DBYTE	m_Bytes[1];		// +0x14
};


// ----------------------------------------------------------------------- //
// Globals.
// ----------------------------------------------------------------------- //

// The compiler puts the initialized global last in .bss: this gives
// the retail order (g_StringHead, g_StringMgrInitCount, then
// g_ZeroLengthStringWrapper).
static int		g_StringMgrInitCount;	// Client 0x48cadc, server 0x1004e584
static GLink	g_StringHead;			// Client 0x48cad0, server 0x1004e578. All the strings.

// Used for "" strings so we don't allocate lots of extra memory.
static StringWrapper g_ZeroLengthStringWrapper =	// Client 0x48cae0, server 0x1004e588
{
	DNULL, DNULL, DNULL,
	0, 0, 0, 0
};


// ----------------------------------------------------------------------- //
// Helpers.
// ----------------------------------------------------------------------- //

inline StringWrapper* AllocateStringWrapper(int nStringBytes)
{
	return (StringWrapper*)malloc(sizeof(StringWrapper) + (nStringBytes-1));
}

inline void FreeStringWrapper(StringWrapper *pString)
{
	free(pString);
}


// ----------------------------------------------------------------------- //
// Functions.
// ----------------------------------------------------------------------- //

// Client 0x460b00, server 0x1002937f.
void str_Init()
{
	if (g_StringMgrInitCount == 0)
	{
		gn_TieOff(&g_StringHead);
	}
	
	++g_StringMgrInitCount;
}


// Client 0x460b20, server 0x1002939e.
void str_Term()
{
	GLink *pCur, *pNext;

	--g_StringMgrInitCount;
	if (g_StringMgrInitCount == 0)
	{
		// Free all the allocated strings.
		pCur = g_StringHead.m_pNext;
		while (pCur != &g_StringHead)
		{
			pNext = pCur->m_pNext;
			FreeStringWrapper((StringWrapper*)pCur->m_pData);
			pCur = pNext;
		}

		gn_TieOff(&g_StringHead);
	}
}


// Client 0x460b70, server 0x100293d6.
void str_ShowAllStringsAllocated(StringShowFn fn, void *pUser)
{
	GLink *pCur;
	StringWrapper *pString;
	
	pCur = g_StringHead.m_pNext;
	while (pCur != &g_StringHead)
	{
		pString = (StringWrapper*)pCur->m_pData;
		fn((char*)pString->m_Bytes, pUser);

		pCur = pCur->m_pNext;
	}
}


// Client 0x460bb0, server 0x100293ff. Loads a string resource of the
// module and formats it with the arguments. Free the result with
// str_FreeString.
void* str_FormatString(void *hModule, int stringCode, va_list *marker, int *bufferLen)
{
	char tempBuffer[5000];
	DDWORD nBytes;
	char *pBuffer;

	*bufferLen = 0;

	// Load the string..
	nBytes = LoadString(*(HINSTANCE*)hModule, stringCode, tempBuffer, sizeof(tempBuffer));
	if (nBytes == 0)
	{
		if (g_bDebugStrings)
			dsi_ConsolePrint("Couldn't get string %d", stringCode);
		
		return DNULL;
	}

	// Format it.
	nBytes = FormatMessage(FORMAT_MESSAGE_FROM_STRING|FORMAT_MESSAGE_ALLOCATE_BUFFER,
						tempBuffer,
						0,
						0,
						(char*)&pBuffer,
						1,
						marker
						);

	if (nBytes == 0)
	{
		if (g_bDebugStrings)
			dsi_ConsolePrint("FormatMessage error on string %d", stringCode);

		return DNULL;
	}
	else
	{
		// FormatMessage does not tell how many bytes it uses for each
		// character.
		*bufferLen = (int)(nBytes * 3 + 1);
		return pBuffer;
	}
}


// Client 0x460c70, server 0x1002948e. The 3.x name is
// str_FreeStringBuffer.
void str_FreeString(void *pBuffer)
{
	if (pBuffer)
		LocalFree(pBuffer);
}


// Client 0x460c80, server 0x100294a0. Counts the characters with
// _mbsinc. The 3.x name is str_CreateString (DBYTE*).
HSTRING str_CreateStringAnsi(char *pBuffer)
{
	StringWrapper *pString;
	int nBytes, nChars;
	char *pCur;

	if (!pBuffer)
		return (HSTRING)DNULL;

	if (pBuffer[0] == 0)
	{
		return (HSTRING)&g_ZeroLengthStringWrapper;
	}

	nChars = 0;
	pCur = pBuffer;
	do
	{
		++nChars;
		pCur = (char*)_mbsinc((unsigned char*)pCur);
	}
	while (*pCur != 0);

	// Number of bytes we've traversed + 1 for null terminating character.
	nBytes = (pCur - pBuffer) + 1;

	pString = AllocateStringWrapper(nBytes);
	
	pString->m_RefCount = 1;
	pString->m_StringLen = (D_WORD)nChars;
	pString->m_DataLen = (D_WORD)nBytes;
	memcpy(pString->m_Bytes, pBuffer, nBytes);

	pString->m_GLink.m_pData = pString;
	gn_Insert(&g_StringHead, &pString->m_GLink);
	return (HSTRING)pString;
}


// Client 0x460d10, server 0x1002951f. Counts the characters with
// strlen. The 3.x name is str_CreateStringAnsi.
HSTRING str_CreateString(char *pStringData)
{
	StringWrapper *pString;
	int nBytes, nChars;

	if (!pStringData)
		return (HSTRING)DNULL;

	if (pStringData[0] == 0)
	{
		return (HSTRING)&g_ZeroLengthStringWrapper;
	}

	nChars = strlen(pStringData);
	nBytes = nChars+1;
	
	pString = AllocateStringWrapper(nBytes);

	pString->m_RefCount = 1;
	pString->m_StringLen = (D_WORD)nChars;
	pString->m_DataLen = (D_WORD)nBytes;
	strcpy((char*)pString->m_Bytes, pStringData);

	pString->m_GLink.m_pData = pString;
	gn_Insert(&g_StringHead, &pString->m_GLink);
	return (HSTRING)pString;
}


// Client 0x460db0, server 0x10029593.
HSTRING str_CopyString(HSTRING hString)
{
	StringWrapper *pString;

	pString = (StringWrapper*)hString;
	if (!pString)
		return DNULL;

	++pString->m_RefCount;
	return hString;
}


// Client 0x460dc0, server 0x100295a0. The 3.x name is str_FreeString.
void str_DeleteString(HSTRING hString)
{
	StringWrapper *pString;

	pString = (StringWrapper*)hString;
	if (pString == &g_ZeroLengthStringWrapper)
		return;

	if (pString)
	{
		--pString->m_RefCount;
		if (pString->m_RefCount == 0)
		{
			gn_Remove(&pString->m_GLink);
			FreeStringWrapper(pString);
		}
	}
}


// Client 0x460df0, server 0x100295cb.
BOOL str_CompareStrings(HSTRING hString1, HSTRING hString2)
{
	StringWrapper *pString1, *pString2;

	pString1 = (StringWrapper*)hString1;
	pString2 = (StringWrapper*)hString2;
	if (!pString1 || !pString2)
		return FALSE;

	return _mbscmp(pString1->m_Bytes, pString2->m_Bytes) == 0;
}


// Client 0x460e20, server 0x100295f3.
BOOL str_CompareStringsUpper(HSTRING hString1, HSTRING hString2)
{
	StringWrapper *pString1, *pString2;

	pString1 = (StringWrapper*)hString1;
	pString2 = (StringWrapper*)hString2;
	if (!pString1 || !pString2)
		return FALSE;

	return _mbsicmp(pString1->m_Bytes, pString2->m_Bytes) == 0;
}


// Client 0x460e50, server 0x1002961b.
char* str_GetStringData(HSTRING hString)
{
	StringWrapper *pString;

	pString = (StringWrapper*)hString;
	if (!pString)
		return DNULL;

	return (char*)pString->m_Bytes;
}


// Client 0x460e60 (server.dll does not have it).
int str_GetNumStringCharacters(HSTRING hString)
{
	StringWrapper *pString;

	pString = (StringWrapper*)hString;
	if (!pString)
		return 0;

	return pString->m_StringLen;
}


// Client 0x460e80, server 0x10029628.
DBYTE* str_GetStringBytes(HSTRING hString, int *pNumBytes)
{
	StringWrapper *pString;

	pString = (StringWrapper*)hString;
	if (!pString)
	{
		if (pNumBytes)
			*pNumBytes = 0;

		return DNULL;
	}

	if (pNumBytes)
		*pNumBytes = pString->m_DataLen;

	return pString->m_Bytes;
}
