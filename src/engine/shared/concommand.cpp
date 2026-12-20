//------------------------------------------------------------------
//
//	FILE	  : concommand.cpp
//
//	PURPOSE	  : The console variables and commands (the console
//              state), and the console line parser (ConParse).
//
//	NOTE	  : In both binaries. Client.exe 0x414440..0x415180,
//              server.dll 0x10003e38..0x100047b5. The name is from the
//              LithTech 3.x engine (shared/src/concommand.cpp): the
//              functions have its cc_ names. In 3.x the parser is in
//              conparse.cpp; here it is in the same object (it is
//              between cc_PrintVarDescription and the client console
//              in Client.exe, and it ends server.dll's range).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "console.h"
#include <ctype.h>


// Defined in other files (to headers at integration)

	// The hash table of the engine (dplaydriver.cpp's range in both
	// binaries; names from the 3.x engine, shared/src/dhashtable.h).
	class HHashIterator;
	HHashTable*		hs_CreateHashTable(DDWORD mapSize, int hashType);				// Client 0x41d3a0, server 0x10008926
	void			hs_DestroyHashTable(HHashTable *hTable);						// Client 0x41d640, server 0x10008b52
	HHashElement*	hs_AddElement(HHashTable *hTable, void *pKey, DDWORD keyLen);	// Client 0x41d6b0, server 0x10008bb4
	HHashElement*	hs_FindElement(HHashTable *hTable, void *pKey, DDWORD keyLen);	// Client 0x41d7f0, server 0x10008ca5
	void*			hs_GetElementKey(HHashElement *hElement, DDWORD *pKeyLen);		// Client 0x41d8e0, server 0x10008d68
	void*			hs_GetElementUserData(HHashElement *hElement);					// Client 0x41d900, server 0x10008d83
	void			hs_SetElementUserData(HHashElement *hElement, void *pUser);		// server 0x10008d90
	HHashIterator*	hs_GetFirstElement(HHashTable *hTable);							// Client 0x41d920, server 0x10008da0
	HHashElement*	hs_GetNextElement(HHashIterator *&pIterator);					// Client 0x41d970, server 0x10008de3

	// Makes the LASM machine. Not zero if it fails. (lasm.cpp; name ours)
	int				lasm_CreateMachine(LasmMachine **ppMachine);					// Client 0x4307e0, server 0x10011eae


// The hash type of the two hash tables (3.x: HASH_STRING_NOCASE).
#define HASH_STRING_NOCASE	1

// What cp_GetNextToken finds.
#define GNT_NoToken			0
#define GNT_GotToken		1
#define GNT_GotSemicolon	2


// Prototypes...

static char* cc_AddString(ConsoleState *pState, char *pName);
static LTCommandVar* cc_AddConsoleVar(ConsoleState *pState, char *pName);
static void cc_SetEngineVar(ConsoleState *pState, LTCommandVar *pVar);
static LTEngineVar* cc_FindEngineVar(ConsoleState *pState, char *pName);

int cp_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs);
static int cp_GetNextToken(char *&pCurPos, char *&pTokenPos);


// ------------------------------------------------------------------ //
// Helpers..
// ------------------------------------------------------------------ //

inline char cc_Toupper(char theChar)
{
	if(theChar >= 'a' && theChar <= 'z')
		return 'A' + (theChar - 'a');
	else
		return theChar;
}

// Client.exe expands it in each caller. server.dll calls one copy
// (0x1000412d).
inline int cc_UpperStrcmp(char *pStr1, char *pStr2)
{
	for(;;)
	{
		if(cc_Toupper(*pStr1) != cc_Toupper(*pStr2))
			return 0;

		if(*pStr1 == 0)
			return 1;

		++pStr1;
		++pStr2;
	}
}


// ------------------------------------------------------------------ //
// Main functions.
// ------------------------------------------------------------------ //

// Client 0x414440, server 0x10003e38. The print function of the LASM
// machine. server.dll formats the message and does not print it.
void cc_PrintStringColor(DBYTE r, DBYTE g, DBYTE b, char *pMsg, ...)
{
	va_list marker;
	char msg[256];

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	#ifdef LT_CLIENT_BUILD
		con_PrintString(CONRGB(r,g,b), 0, msg);
	#endif
}


// Client 0x4144a0, server 0x10003e59.
void cc_HandleCommand(ConsoleState *pState, char *pCommand)
{
	cc_HandleCommand2(pState, pCommand, 0);
}


// Client 0x4144c0, server 0x10003e6c.
void cc_HandleCommand2(ConsoleState *pState, char *pCommand, DDWORD flags)
{
	cc_HandleCommand3(pState, pCommand, flags, 0);
}


// Client 0x4144e0, server 0x10003e83.
void cc_HandleCommand3(ConsoleState *pState, char *pCommand, DDWORD flags, DDWORD varFlags)
{
	int bNew, bChanged;
	LTCommandVar *pVar;
	DLink *pCur;
	LTExtraCommandStruct *pExtraCommand;
	char tempNumString[50];
	int tempNum;
	char *pVarName, *pString;
	int bForceNoSave;
	DDWORD newFlags;
	ConParse parse;


	if(pCommand[0] == '#')
	{
		// Run this line in normal mode.
		++pCommand;
	}
	else if(pCommand[0] == '$')
	{
		// Toggle LASM mode.
		pState->m_bLasmMode = !pState->m_bLasmMode;
		if(pState->m_bLasmMode)
			pState->ConsolePrint("---- Entering LASM mode ----");
		else
			pState->ConsolePrint("---- Exiting LASM mode ----");

		return;
	}
	else if(pState->m_bLasmMode)
	{
		// Give the line to the LASM machine.
		if(!pState->m_pLasm)
		{
			if(lasm_CreateMachine(&pState->m_pLasm))
			{
				pState->ConsolePrint("Unable to create LASM manager");
				return;
			}

			pState->m_pLasm->ConsolePrint = pState->ConsolePrint;
			pState->m_pLasm->PrintStringColor = cc_PrintStringColor;
			pState->m_pLasm->m_pConsoleState = pState;
		}

		pState->m_pLasm->Execute(pState->m_pLasm, pCommand);
		return;
	}

	parse.Init(pCommand);
	while(parse.Parse())
	{
		if(parse.m_nArgs > 0)
		{
			// Forward the command to command structs.
			if(!(flags & CC_NOCOMMANDS))
			{
				pCur = pState->m_ExtraCommands.m_pNext;
				while(pCur != &pState->m_ExtraCommands)
				{
					pExtraCommand = (LTExtraCommandStruct*)pCur->m_pData;

					if(cc_UpperStrcmp(pExtraCommand->pCmdName, parse.m_Args[0]))
					{
						pExtraCommand->fn(parse.m_nArgs-1, &parse.m_Args[1]);
						goto NextCommand;
					}

					pCur = pCur->m_pNext;
				}
			}

			// Treat it like a variable.
			if(parse.m_nArgs == 2)
			{
				if(flags & CC_NOVARS)
					continue;

				bChanged = 0;
				bNew = 0;

				newFlags = varFlags;
				pVarName = parse.m_Args[0];
				bForceNoSave = FALSE;
				if(pVarName[0] == '+')
				{
					newFlags |= VARFLAG_SAVE;
					++pVarName;
				}
				else if(pVarName[0] == '-')
				{
					bForceNoSave = TRUE;
					++pVarName;
				}

				// Add the variable if not already there.
				pVar = cc_FindConsoleVar(pState, pVarName);
				if(!pVar)
				{
					bNew = bChanged = 1;
					pVar = cc_AddConsoleVar(pState, pVarName);
				}

				pVar->m_VarFlags |= newFlags;
				if(bForceNoSave)
					pVar->m_VarFlags &= ~VARFLAG_SAVE;

				// Check the negation syntax.
				if(parse.m_Args[1][0] == '!' && parse.m_Args[1][1] == 0)
				{
					if(pVar->pStringVal)
					{
						if(isdigit(pVar->pStringVal[0]) || pVar->pStringVal[0] == '-')
						{
							tempNum = !((int)pVar->floatVal);
							sprintf(tempNumString, "%d", tempNum);
							parse.m_Args[1] = tempNumString;
						}
					}
					else
					{
						parse.m_Args[1] = "1";
					}
				}

				// Check if it changed..
				if(pVar->pStringVal && strcmp(pVar->pStringVal, parse.m_Args[1])==0)
				{
				}
				else
				{
					if(strlen(parse.m_Args[1]) < VARBUF_LEN)
					{
						// Put it in its own buffer so we don't have to allocate or search.
						strcpy(pVar->m_Buffer, parse.m_Args[1]);
						pString = pVar->m_Buffer;
					}
					else
					{
						pString = cc_AddString(pState, parse.m_Args[1]);
					}

					pVar->pStringVal = pString;
					pVar->floatVal = (float)atof(parse.m_Args[1]);
					bChanged = 1;
				}

				cc_SetEngineVar(pState, pVar);

				// Call the appropriate callback.
				if(bChanged)
				{
					if(bNew)
					{
						if(pState->NewVar)
							pState->NewVar(pState, pVar);
					}
					else
					{
						if(pState->VarChange)
							pState->VarChange(pState, pVar);
					}
				}
			}
			else if(parse.m_nArgs == 1)
			{
				pVar = cc_FindConsoleVar(pState, parse.m_Args[0]);
				if(pVar)
					cc_PrintVarDescription(pState, pVar);
			}
		}

		NextCommand:;
	}
}


// Client 0x4148a0, server 0x1000416e.
static char* cc_AddString(ConsoleState *pState, char *pName)
{
	HHashElement *hElement;
	int nStrLen;

	nStrLen = strlen(pName);

	// See if it's in the hash table.
	hElement = hs_FindElement(pState->m_StringHash, pName, nStrLen + 1);
	if(!hElement)
	{
		// Make a new one...
		hElement = hs_AddElement(pState->m_StringHash, pName, nStrLen + 1);
		if(!hElement)
			return NULL;
	}

	return (char*)hs_GetElementKey(hElement, NULL);
}


// Client 0x414900, server 0x100041b5.
static LTCommandVar* cc_AddConsoleVar(ConsoleState *pState, char *pName)
{
	LTCommandVar *pVar;
	HHashElement *hElement;
	int nStrLen;

	nStrLen = strlen(pName);

	// See if it's in the hash table.
	hElement = hs_FindElement(pState->m_VarHash, pName, nStrLen + 1);
	if(hElement)
		return (LTCommandVar*)hs_GetElementUserData(hElement);

	// Make a new one...
	pVar = (LTCommandVar*)pState->Alloc(sizeof(LTCommandVar));
	if(!pVar)
		return NULL;
	memset(pVar, 0, sizeof(LTCommandVar));

	// Add to the var hash table...
	hElement = hs_AddElement(pState->m_VarHash, pName, nStrLen + 1);
	if(!hElement)
	{
		pState->Free(pVar);
		return NULL;
	}

	// Setup member variables...
	pVar->pVarName = (char*)hs_GetElementKey(hElement, NULL);
	pVar->hElement = hElement;
	hs_SetElementUserData(hElement, pVar);

	return pVar;
}


// Client 0x4149b0, server 0x10004238.
static void cc_SetEngineVar(ConsoleState *pState, LTCommandVar *pVar)
{
	LTEngineVar *pEngineVar = cc_FindEngineVar(pState, pVar->pVarName);

	if(pEngineVar)
	{
		if(pEngineVar->pCommandVarAddress)
			*pEngineVar->pCommandVarAddress = pVar;

		if(pEngineVar->pValueAddressFloat)
			*pEngineVar->pValueAddressFloat = pVar->floatVal;

		if(pEngineVar->pValueAddressLong)
			*pEngineVar->pValueAddressLong = (long)pVar->floatVal;

		if(pEngineVar->pValueAddressString)
			*pEngineVar->pValueAddressString = pVar->pStringVal;
	}
}


// Client 0x414a10, server 0x10004289.
static LTEngineVar* cc_FindEngineVar(ConsoleState *pState, char *pName)
{
	int i;

	for(i=0; i < pState->m_nEngineVars; i++)
	{
		if(cc_UpperStrcmp(pState->m_pEngineVars[i].pVarName, pName))
			return &pState->m_pEngineVars[i];
	}

	return NULL;
}


// Client 0x414a90, server 0x100042c8. Sets a specific variable without
// having to parse it...
void cc_SetConsoleVariable(ConsoleState *pState, char *pName, char *pValue)
{
	int bNew, bChanged;
	LTCommandVar *pVar;
	char *pString;

	bChanged = 0;
	bNew = 0;

	// This also ends LASM mode (both binaries).
	pState->m_bLasmMode = FALSE;

	// Add the variable if not already there.
	pVar = cc_FindConsoleVar(pState, pName);
	if(!pVar)
	{
		bNew = bChanged = 1;
		pVar = cc_AddConsoleVar(pState, pName);
	}

	// Try to add the string.  If it returns the same pointer var
	// already has, then the string didn't change.
	pString = cc_AddString(pState, pValue);
	if(pString != pVar->pStringVal)
	{
		// RETAIL BUG: bChanged is not set here. Thus VarChange is never
		// called for a variable that exists (only NewVar for a new one).
		pVar->pStringVal = pString;
		pVar->floatVal = (float)atof(pValue);
	}

	cc_SetEngineVar(pState, pVar);

	// Call the appropriate callback.
	if(bChanged)
	{
		if(bNew)
		{
			if(pState->NewVar)
				pState->NewVar(pState, pVar);
		}
		else
		{
			if(pState->VarChange)
				pState->VarChange(pState, pVar);
		}
	}
}


// Client 0x414b30, server 0x10004347.
void cc_InitState(ConsoleState *pState)
{
	int i;

	pState->m_StringHash = hs_CreateHashTable(500, HASH_STRING_NOCASE);
	pState->m_VarHash = hs_CreateHashTable(500, HASH_STRING_NOCASE);
	dl_TieOff(&pState->m_ExtraCommands);

	// Register the commands.
	for(i=0; i < pState->m_nCommandStructs; i++)
	{
		cc_AddCommand(pState, pState->m_pCommandStructs[i].pCmdName, pState->m_pCommandStructs[i].fn,
			pState->m_pCommandStructs[i].flags);
	}
}


// Client 0x414ba0, server 0x100043a0.
void cc_TermState(ConsoleState *pState)
{
	LTCommandVar *pVar;
	char *pString;
	HHashIterator *hIterator;
	HHashElement *hElement;
	DLink *pCur, *pNext;
	int i;


	// Clear the console variable strings.
	for(i=0; i < pState->m_nEngineVars; i++)
	{
		if(pState->m_pEngineVars[i].pValueAddressString)
			*pState->m_pEngineVars[i].pValueAddressString = NULL;
	}

	// Remove the extra commands.
	pCur = pState->m_ExtraCommands.m_pNext;
	while(pCur && pCur != &pState->m_ExtraCommands)
	{
		pNext = pCur->m_pNext;
		cc_RemoveCommand(pState, (LTExtraCommandStruct*)pCur->m_pData);
		pCur = pNext;
	}

	// Delete the strings...
	hIterator = hs_GetFirstElement(pState->m_StringHash);
	while(hIterator)
	{
		hElement = hs_GetNextElement(hIterator);
		if(!hElement)
			continue;

		pString = (char*)hs_GetElementUserData(hElement);
		pState->Free(pString);
	}
	hs_DestroyHashTable(pState->m_StringHash);

	// Delete the vars...
	hIterator = hs_GetFirstElement(pState->m_VarHash);
	while(hIterator)
	{
		hElement = hs_GetNextElement(hIterator);
		if(!hElement)
			continue;

		pVar = (LTCommandVar*)hs_GetElementUserData(hElement);
		pState->Free(pVar);
	}
	hs_DestroyHashTable(pState->m_VarHash);

	memset(pState, 0, sizeof(ConsoleState));
}


// Client 0x414c90, server 0x1000446d.
LTExtraCommandStruct* cc_AddCommand(ConsoleState *pState, char *pCmdName, LTCommandFn fn, DDWORD flags)
{
	LTExtraCommandStruct *pCommand;

	pCommand = (LTExtraCommandStruct*)pState->Alloc(sizeof(LTExtraCommandStruct));
	if(!pCommand)
		return 0;

	pCommand->link.m_pData = pCommand;
	pCommand->fn = fn;
	pCommand->pCmdName = pCmdName;
	pCommand->flags = flags;
	dl_Insert(&pState->m_ExtraCommands, &pCommand->link);

	return pCommand;
}


// Client 0x414ce0, server 0x100044ac.
void cc_RemoveCommand(ConsoleState *pState, LTExtraCommandStruct *pCommand)
{
	dl_Remove(&pCommand->link);
	pState->Free(pCommand);
}


// Client 0x414d00 (server.dll does not use it).
LTExtraCommandStruct* cc_FindCommand(ConsoleState *pState, char *pName)
{
	DLink *pCur;
	LTExtraCommandStruct *pCommand;

	pCur = pState->m_ExtraCommands.m_pNext;
	while(pCur != &pState->m_ExtraCommands)
	{
		pCommand = (LTExtraCommandStruct*)pCur->m_pData;
		if(cc_UpperStrcmp(pCommand->pCmdName, pName))
			return pCommand;

		pCur = pCur->m_pNext;
	}

	return 0;
}


// Client 0x414d70, server 0x100044cb.
LTCommandVar* cc_FindConsoleVar(ConsoleState *pState, char *pName)
{
	HHashElement *hElement;

	// See if it's in the hash table.
	hElement = hs_FindElement(pState->m_VarHash, pName, strlen(pName) + 1);
	if(hElement)
		return (LTCommandVar*)hs_GetElementUserData(hElement);

	return NULL;
}


// Client 0x414db0, server 0x100044f8.
int cc_RunConfigFile(ConsoleState *pState, char *pFilename, DDWORD flags, DDWORD varFlags)
{
	FILE *fp;
	char line[500];

	fp = fopen(pFilename, "rt");
	if(fp)
	{
		while(fgets(line, 500, fp))
		{
			cc_HandleCommand3(pState, line, flags, varFlags);
		}

		fclose(fp);
		return TRUE;
	}

	return FALSE;
}


// Client 0x414e50, server 0x1000456c.
int cc_SaveConfigFile(ConsoleState *pState, char *pFilename)
{
	FILE *fp;
	int i;
	LTCommandVar *pVar;
	HHashIterator *hIterator;
	HHashElement *hElement;

	fp = fopen(pFilename, "wt");
	if(fp)
	{
		// Save the vars.
		hIterator = hs_GetFirstElement(pState->m_VarHash);
		while(hIterator)
		{
			hElement = hs_GetNextElement(hIterator);
			if(!hElement)
				continue;

			pVar = (LTCommandVar*)hs_GetElementUserData(hElement);
			if(pVar->m_VarFlags & VARFLAG_SAVE)
			{
				fprintf(fp, "\"%s\" \"%s\"\n", pVar->pVarName, pVar->pStringVal);
			}
		}

		// Call the save functions.
		for(i=0; i < pState->m_nSaveFns; i++)
		{
			pState->m_SaveFns[i](fp);
		}

		fclose(fp);
		return TRUE;
	}

	return FALSE;
}


// Client 0x414f00, server 0x100045f5.
void cc_PrintVarDescription(ConsoleState *pState, LTCommandVar *pVar)
{
	if(pVar->pStringVal)
	{
		pState->ConsolePrint("%s = %s", pVar->pVarName, pVar->pStringVal);
	}
}



// ------------------------------------------------------------------ //
// ConParse (basedefs_de.h).
// ------------------------------------------------------------------ //

// Client 0x414f20, server 0x10004614.
DBOOL ConParse::Parse()
{
	if(!m_pCommandPos)
		return FALSE;

	if(!cp_Parse(m_pCommandPos, &m_pCommandPos, m_ArgBuffer, m_Args, &m_nArgs))
	{
		m_pCommandPos = NULL;
	}

	return TRUE;
}


// Client 0x414f60, server 0x1000464c.
DBOOL ConParse::ParseFind(char *pLookFor, DBOOL bCaseSensitive, DDWORD minTokens)
{
	int equal;

	// Must have at least one token, otherwise it can't find anything.
	if(minTokens == 0)
		minTokens = 1;

	while(Parse())
	{
		if(m_nArgs >= (int)minTokens)
		{
			if(bCaseSensitive)
				equal = (strcmp(m_Args[0], pLookFor) == 0);
			else
				equal = (stricmp(m_Args[0], pLookFor) == 0);

			if(equal)
			{
				return TRUE;
			}
		}
	}

	return FALSE;
}


// Client 0x415010, server 0x1000469d. Set pNewCommandPos to pCommand
// to start. Returns 1 if there are more strings to parse (after a
// semicolon): then pNewCommandPos is the position of the next one.
int cp_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs)
{
	int status;
	char *pCurArgBufferPos, *pToken;
	char *pCurPos;

	// Parse.
	pCurPos = pCommand;
	pCurArgBufferPos = argBuffer;
	*nArgs = 0;

	while(1)
	{
		pToken = pCurArgBufferPos;
		status = cp_GetNextToken(pCurPos, pCurArgBufferPos);
		if(status == GNT_NoToken)
		{
			// All done..
			return 0;
		}
		else if(status == GNT_GotToken)
		{
			argPointers[*nArgs] = pToken;
			++(*nArgs);

			if(*nArgs >= PARSE_MAXARGS)
				break;
		}
		else if(status == GNT_GotSemicolon)
		{
			// Got a semicolon.. finish up and tell them that there are more.
			*pNewCommandPos = pCurPos;
			return 1;
		}
	}

	return 0;
}


// Client 0x415090, server 0x100046f9.
static int cp_GetNextToken(char *&pCurPos, char *&pTokenPos)
{
	char *pToken;
	char curChar;
	int bInQuotes, bEnd, status;

	bInQuotes = 0;

	// Skip spaces.
	while(pCurPos[0] == ' ')
		pCurPos++;

	// Is there even a string?
	if(pCurPos[0] == 0)
		return GNT_NoToken;

	// A quoted token ends at the next quote.
	if(pCurPos[0] == '\"')
	{
		bInQuotes = 1;
		pCurPos++;
	}

	pToken = pTokenPos;
	while(1)
	{
		// Get the char.
		curChar = *pCurPos;
		bEnd = 0;

		if((curChar == ';' || iscntrl(curChar)) && !bInQuotes)
		{
			// If this is the first character, then return the fact that it's a semicolon.
			*pTokenPos = 0;
			++pTokenPos;
			if(pToken[0] == 0)
			{
				// Only increment it if it's a full semicolon delimiter, so that
				// next time around parsing, it'll skip past the semicolon.
				++pCurPos;
				status = GNT_GotSemicolon;
			}
			else
			{
				status = GNT_GotToken;
			}

			return status;
		}
		else if(curChar == 0 || (curChar == ' ' && !bInQuotes))
		{
			bEnd = 1;
		}
		else if(curChar == '\"' && bInQuotes)
		{
			++pCurPos;
			bEnd = 1;
		}
		else
		{
			*pTokenPos = curChar;
			if((pTokenPos - pToken) >= PARSE_MAXARGLEN)
			{
				*pTokenPos = 0; // Just truncate it.
				--pTokenPos; // Decrement it so it doesn't overflow but it eats up the rest of the token.
			}
			++pTokenPos;
		}

		// Are we done?
		if(bEnd)
		{
			*pTokenPos = 0;
			++pTokenPos;
			return pToken[0] != 0;
		}

		++pCurPos;
	}
}
