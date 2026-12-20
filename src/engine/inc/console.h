//------------------------------------------------------------------
//
//	FILE	  : console.h
//
//	PURPOSE	  : The console: the console state with its variable
//              list and command tables (concommand.cpp, in Client.exe
//              and server.dll), the client console commands
//              (consolecommands.cpp) and the client console
//              (console.cpp: con_PrintString and the others).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (shared/src/concommand.h, client/src/console.h). The
//              layouts are from the retail code (the proof is at each
//              field).
//
//------------------------------------------------------------------

#ifndef __CONSOLE_H__
#define __CONSOLE_H__


	#include "bdefs.h"


	// The hash table of the engine (Client 0x41d3a0.., server
	// 0x10008926..). Another header gives it.
	class HHashTable;
	class HHashElement;

	struct ConsoleState;

	// The LASM script machine (lasm.cpp). Only the fields that the
	// console uses (concommand.cpp). 0x108 bytes: lasm_CreateMachine
	// allocates 0x108 (server 0x10011eaf). lasm.cpp can add the others.
	struct LasmMachine
	{
		// Runs one console line (server 0x10003f68 cc_HandleCommand3).
		int		(*Execute)(LasmMachine *pMachine, char *pLine);			// +0x00 (server 0x10011f03)
		void	*m_Unknown_0x4;											// +0x04 (server 0x10011f15)
		void	*m_Unknown_0x8;											// +0x08 (server 0x10011f1c)
		// The console's functions (server 0x10003f4e cc_HandleCommand3).
		void	(*ConsolePrint)(char *pMsg, ...);						// +0x0c
		void	(*PrintStringColor)(DBYTE r, DBYTE g, DBYTE b, char *pMsg, ...);	// +0x10
		ConsoleState	*m_pConsoleState;								// +0x14
		DBYTE	m_Unknown_0x18[0x108 - 0x18];
	};

	typedef char __check_LasmMachine[(sizeof(LasmMachine) == 0x108) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// The console variables and commands (concommand).
	// ---------------------------------------------------------------- //

	// Flags of cc_HandleCommand2 (bit 0 and bit 1 of the flags:
	// cc_HandleCommand3, server 0x10003f93 / 0x10003ec6).
	#define CC_NOVARS		(1<<0)	// Do not set variables.
	#define CC_NOCOMMANDS	(1<<1)	// Do not run commands.

	// Variable flags. cc_SaveConfigFile (server 0x100045b0) writes only
	// the variables with this flag. "+name value" sets it, "-name value"
	// clears it (cc_HandleCommand3, server 0x10003fbb / 0x10004002).
	#define VARFLAG_SAVE	(1<<0)

	// A value shorter than this goes into m_Buffer, a longer value goes
	// into the string hash table (cc_HandleCommand3, server 0x1000408e).
	#define VARBUF_LEN		16

	// The most tokens on one console line (the parser stops at 30:
	// server 0x100046da).
	#define CC_MAX_TOKENS	30


	typedef void (*LTCommandFn)(int argc, char *argv[]);
	typedef void (*LTSaveFn)(FILE *fp);


	// A variable that the console made ("name value"). 0x24 bytes:
	// cc_AddConsoleVar allocates 0x24 and clears 0x24 (server 0x100041e5).
	struct LTCommandVar
	{
		char			m_Buffer[VARBUF_LEN];	// +0x00 (server 0x10004099 cc_HandleCommand3: strcpy to the var)
		char			*pVarName;				// +0x10 (server 0x10004224 cc_AddConsoleVar)
		char			*pStringVal;			// +0x14 (server 0x10004284 cc_SetEngineVar)
		float			floatVal;				// +0x18 (server 0x1000426f cc_SetEngineVar)
		HHashElement	*hElement;				// +0x1c (server 0x10004227 cc_AddConsoleVar)
		DDWORD			m_VarFlags;				// +0x20 VARFLAG_ (server 0x10003ff6 cc_HandleCommand3)
	};

	typedef char __check_LTCommandVar[(sizeof(LTCommandVar) == 0x24) ? 1 : -1];


	// An engine variable: the console variable with this name also sets
	// the globals at these addresses. 20 bytes: the stride of the table
	// (server 0x100042af cc_FindEngineVar). The tables: Client 0x482800,
	// server 0x10046ce0 (70 entries in both).
	struct LTEngineVar
	{
		char			*pVarName;				// +0x00 (server 0x100042a0 cc_FindEngineVar)
		float			*pValueAddressFloat;	// +0x04 (server 0x1000425b cc_SetEngineVar)
		long			*pValueAddressLong;		// +0x08 (server 0x10004268 cc_SetEngineVar)
		LTCommandVar	**pCommandVarAddress;	// +0x0c (server 0x10004252 cc_SetEngineVar)
		char			**pValueAddressString;	// +0x10 (server 0x10004279 cc_SetEngineVar)
	};

	typedef char __check_LTEngineVar[(sizeof(LTEngineVar) == 0x14) ? 1 : -1];

	// Helpers to define the engine variable tables.
	#define EV_FLOAT(name, addr)	{ name, addr, NULL, NULL, NULL }
	#define EV_LONG(name, addr)		{ name, NULL, (long*)(addr), NULL, NULL }
	#define EV_CVAR(name, addr)		{ name, NULL, NULL, addr, NULL }
	#define EV_STRING(name, addr)	{ name, NULL, NULL, NULL, addr }


	// A command of a command table. cc_InitState adds each one with
	// cc_AddCommand. 12 bytes: the stride (server 0x10004394
	// cc_InitState). The tables: the client commands Client 0x4815f0
	// (30 entries), the server commands Client 0x484330 and server
	// 0x10048258 (10 entries).
	struct LTCommandStruct
	{
		char			*pCmdName;				// +0x00 (server 0x10004388 cc_InitState)
		LTCommandFn		fn;						// +0x04 (server 0x10004385 cc_InitState)
		DDWORD			flags;					// +0x08 (server 0x10004382 cc_InitState)
	};

	typedef char __check_LTCommandStruct[(sizeof(LTCommandStruct) == 0xc) ? 1 : -1];


	// A command in the list of a console state (cc_AddCommand allocates
	// 0x18 bytes: server 0x10004472).
	struct LTExtraCommandStruct
	{
		char			*pCmdName;				// +0x00 (server 0x1000448c cc_AddCommand)
		LTCommandFn		fn;						// +0x04 (server 0x10004485 cc_AddCommand)
		DLink			link;					// +0x08 (server 0x10004495 cc_AddCommand: m_pData = this)
		DDWORD			flags;					// +0x14 (server 0x10004492 cc_AddCommand)
	};

	typedef char __check_LTExtraCommandStruct[(sizeof(LTExtraCommandStruct) == 0x18) ? 1 : -1];


	// A console state: the variables and the commands of one console.
	// 0x4c bytes: cc_TermState clears 0x4c bytes (server 0x1000445d) and
	// CClientMgr clears 0x13 dwords for its mirror (Client 0x40f2c2).
	// The client state: g_ClientConsoleState (Client 0x48af78). The
	// server state: CServerMgr (server 0x1001d8b7 sets it up).
	struct ConsoleState
	{
	// Initialize all these on entry.

		// Save functions, called when a config file is saved.
		LTSaveFn		*m_SaveFns;				// +0x00 (server 0x100045d5 cc_SaveConfigFile)
		int				m_nSaveFns;				// +0x04 (server 0x100045d0 cc_SaveConfigFile)

		// All the engine vars.
		LTEngineVar		*m_pEngineVars;			// +0x08 (server 0x1000429d cc_FindEngineVar)
		int				m_nEngineVars;			// +0x0c (server 0x10004294 cc_FindEngineVar)

		// Commands. cc_InitState calls cc_AddCommand for each one.
		LTCommandStruct	*m_pCommandStructs;		// +0x10 (server 0x1000437d cc_InitState)
		int				m_nCommandStructs;		// +0x14 (server 0x10004378 cc_InitState)

		// The added commands (LTExtraCommandStruct). cc_AddCommand adds
		// at the head.
		DLink			m_ExtraCommands;		// +0x18 (server 0x10004369 cc_InitState, 0x1000449c cc_AddCommand)

		// Function to print into the console.
		void			(*ConsolePrint)(char *pMsg, ...);	// +0x24 (server 0x10004608 cc_PrintVarDescription)

		// Functions to allocate and free memory.
		void*			(*Alloc)(unsigned long size);		// +0x28 (server 0x100041e7 cc_AddConsoleVar)
		void			(*Free)(void *ptr);					// +0x2c (server 0x100044c6 cc_RemoveCommand)

		// Called when a variable is added.
		void			(*NewVar)(ConsoleState *pState, LTCommandVar *pVar);	// +0x30 (server 0x10004330 cc_SetConsoleVariable)

		// Called when a variable is changed.
		void			(*VarChange)(ConsoleState *pState, LTCommandVar *pVar);	// +0x34 (server 0x10004335 cc_SetConsoleVariable)

		// The owner's data. The server puts its CServerMgr here
		// (server 0x1001d913).
		void			*m_pUser;				// +0x38

	// These are managed by concommand.
		HHashTable		*m_VarHash;				// +0x3c (server 0x10004366 cc_InitState)
		HHashTable		*m_StringHash;			// +0x40 (server 0x1000435e cc_InitState)

		// The LASM script machine and LASM mode ("$" toggles the mode,
		// "#" runs a line in normal mode: server 0x10003e9a ..
		// 0x10003f68 cc_HandleCommand3).
		LasmMachine		*m_pLasm;				// +0x44 (server 0x10003f30)
		int				m_bLasmMode;			// +0x48 (server 0x10003f02)
	};

	typedef char __check_ConsoleState[(sizeof(ConsoleState) == 0x4c) ? 1 : -1];


	// Client 0x414b30, server 0x10004347.
	void cc_InitState(ConsoleState *pState);
	// Client 0x414ba0, server 0x100043a0.
	void cc_TermState(ConsoleState *pState);

	// Client 0x414c90, server 0x1000446d.
	LTExtraCommandStruct* cc_AddCommand(ConsoleState *pState, char *pCmdName, LTCommandFn fn, DDWORD flags);
	// Client 0x414ce0, server 0x100044ac.
	void cc_RemoveCommand(ConsoleState *pState, LTExtraCommandStruct *pCommand);

	// Client 0x4144a0, server 0x10003e59.
	void cc_HandleCommand(ConsoleState *pState, char *pCommand);
	// Client 0x4144c0, server 0x10003e6c.
	void cc_HandleCommand2(ConsoleState *pState, char *pCommand, DDWORD flags);
	// The same, but ORs varFlags into the flags of each variable that
	// it sets. Client 0x4144e0, server 0x10003e83.
	void cc_HandleCommand3(ConsoleState *pState, char *pCommand, DDWORD flags, DDWORD varFlags);

	// Client 0x414a90, server 0x100042c8.
	void cc_SetConsoleVariable(ConsoleState *pState, char *pName, char *pValue);

	// Client 0x414d00 (not in server.dll).
	LTExtraCommandStruct* cc_FindCommand(ConsoleState *pState, char *pName);

	// The LASM machine's print function: it prints in the color r, g, b
	// (Client.exe only; server.dll formats and does not print).
	// Client 0x414440, server 0x10003e38.
	void cc_PrintStringColor(DBYTE r, DBYTE g, DBYTE b, char *pMsg, ...);

	// Client 0x414d70, server 0x100044cb.
	LTCommandVar* cc_FindConsoleVar(ConsoleState *pState, char *pName);

	// Runs each line of the file as a console command. Client 0x414db0,
	// server 0x100044f8.
	int cc_RunConfigFile(ConsoleState *pState, char *pFilename, DDWORD flags, DDWORD varFlags);

	// Writes the VARFLAG_SAVE variables, then calls the save functions.
	// Client 0x414e50, server 0x1000456c.
	int cc_SaveConfigFile(ConsoleState *pState, char *pFilename);

	// Prints "%s = %s". Client 0x414f00, server 0x100045f5.
	void cc_PrintVarDescription(ConsoleState *pState, LTCommandVar *pVar);


	// The tables of console.cpp's users.

	// The engine variables (70 entries). Client 0x482800, server
	// 0x10046ce0.
	extern LTEngineVar g_EngineVars[];

	// The server console commands (s_concommand.cpp, 10 entries).
	// Client 0x484330, server 0x10048258.
	extern LTCommandStruct g_ServerConsoleCommands[];


	// ---------------------------------------------------------------- //
	// The client console (Client.exe only).
	// ---------------------------------------------------------------- //

#ifdef LT_CLIENT_BUILD

	// 00 bb gg rr
	typedef DDWORD CONCOLOR;
	#define CONRGB(r, g, b)		((DDWORD)(((DDWORD)(b) << 16) | ((DDWORD)(g) << 8) | (DDWORD)(r)))

	// The client console state (consolecommands.cpp sets it up:
	// Client 0x417000). Client 0x48af78.
	extern ConsoleState g_ClientConsoleState;

	// The client console commands (30 entries). Client 0x4815f0.
	extern LTCommandStruct g_ClientConsoleCommands[];

	// The client manager that the console commands use. CClientMgr sets
	// it (Client 0x40e696, 0x40f3c5). Client 0x48afc4.
	class CClientMgr;
	extern CClientMgr *g_pConClientMgr;

	typedef void (*CommandHandler)(char *pCommand);
	typedef void (*ErrorLogFn)(char *pMsg);

	struct RenderStruct;

	// The client console (console.cpp). The names are from the 3.x
	// engine (client/src/console.h).

	// Makes the text lines. Client 0x415690.
	BOOL con_InitBare();
	// Client 0x4157d0.
	BOOL con_Init(DRect *pRect, CommandHandler handler, RenderStruct *pStruct);
	// Client 0x4155b0.
	void con_Term(int bDeleteTextLines);
	// Loads console.pcx as the background. Client 0x415740.
	DRESULT con_LoadBackground();
	// Client 0x415b80.
	void con_SetErrorLog(ErrorLogFn theFunction);
	// Client 0x416180.
	void con_OnKeyPress(char key);
	// Draws the console. Client 0x415c20.
	void con_Draw();
	// Draws the last nLines text lines only (name ours). Client 0x415fe0.
	void con_DrawTextOnly(int nLines);
	// The command history. Client 0x415b90, 0x415bd0.
	void con_CycleCommandsBack();
	void con_CycleCommandsForward();

	// Prints a line into the console if filterLevel is not more than the
	// console filter level. Client 0x416000.
	void con_PrintString(CONCOLOR theColor, int filterLevel, char *pMsg);
	// Client 0x4160f0.
	void con_Printf(CONCOLOR theColor, int filterLevel, char *pMsg, ...);
	// White text, filter level 0. Client 0x416140.
	void con_WhitePrintf(char *pMsg, ...);

#endif  // LT_CLIENT_BUILD


#endif  // __CONSOLE_H__
