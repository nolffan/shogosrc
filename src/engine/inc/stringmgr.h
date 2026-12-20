//------------------------------------------------------------------
//
//	FILE	  : stringmgr.h
//
//	PURPOSE	  : The HSTRING strings of the engine and the string
//              resources of a module. The functions are in
//              shared/stringmgr.cpp.
//
//	NOTE	  : The names are from LithTech 3.x (where they are the
//              same) or ours. Client.exe 0x460b00..0x460ea0, server.dll
//              0x1002937f..0x1002964f.
//
//------------------------------------------------------------------

#ifndef __STRINGMGR_H__
#define __STRINGMGR_H__


	// The function that str_ShowAllStringsAllocated calls for each
	// string.
	typedef void (*StringShowFn)(char *pString, void *pUser);


	void	str_Init();															// Client 0x460b00, server 0x1002937f
	void	str_Term();															// Client 0x460b20, server 0x1002939e
	void	str_ShowAllStringsAllocated(StringShowFn fn, void *pUser);			// Client 0x460b70, server 0x100293d6

	// Loads string resource stringCode of the module (a pointer to an
	// HINSTANCE) and formats it with the arguments. Free the result
	// with str_FreeString. Client 0x460bb0, server 0x100293ff.
	void*	str_FormatString(void *hModule, int stringCode, va_list *marker, int *bufferLen);
	void	str_FreeString(void *pBuffer);										// Client 0x460c70, server 0x1002948e

	HSTRING	str_CreateStringAnsi(char *pBuffer);								// Client 0x460c80, server 0x100294a0
	HSTRING	str_CreateString(char *pStringData);								// Client 0x460d10, server 0x1002951f
	HSTRING	str_CopyString(HSTRING hString);									// Client 0x460db0, server 0x10029593
	void	str_DeleteString(HSTRING hString);									// Client 0x460dc0, server 0x100295a0
	BOOL	str_CompareStrings(HSTRING hString1, HSTRING hString2);				// Client 0x460df0, server 0x100295cb
	BOOL	str_CompareStringsUpper(HSTRING hString1, HSTRING hString2);		// Client 0x460e20, server 0x100295f3
	char*	str_GetStringData(HSTRING hString);									// Client 0x460e50, server 0x1002961b
	int		str_GetNumStringCharacters(HSTRING hString);						// Client 0x460e60 (not in server.dll)
	DBYTE*	str_GetStringBytes(HSTRING hString, int *pNumBytes);				// Client 0x460e80, server 0x10029628


#endif  // __STRINGMGR_H__
