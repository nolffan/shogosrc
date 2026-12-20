//------------------------------------------------------------------
//
//	FILE	  : consolecommands.cpp
//
//	PURPOSE	  : The client console commands, the client console
//              state and the console command handler.
//
//	NOTE	  : Client.exe only, 0x416240..0x4170a3. The name and the
//              con_ names are from the LithTech 3.x engine
//              (client/src/consolecommands.cpp). The command table
//              (0x4815f0, 30 entries) gives the name of each command.
//              "BlastServer" is an empty function: the linker folds it
//              with the other empty functions (Client 0x402a70).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "console.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "filemgr.h"
#include "../d3d/renderstruct.h"


// Defined in other files (to headers at integration)

	// The input manager (input.cpp). The 3.x InputMgr without
	// GetDeviceObjectName. clientde_impl.cpp has the same struct up to
	// +0x54. ScaleTrigger has the 3.x range arguments (Client 0x416913
	// removes 0x1c bytes).
	struct InputMgr
	{
		DBOOL			(*Init)(InputMgr *pMgr, ConsoleState *pState);			// +0x00
		void			(*Term)(InputMgr *pMgr);								// +0x04
		DBOOL			(*IsInitted)(InputMgr *pMgr);							// +0x08
		void			(*ListDevices)(InputMgr *pMgr);							// +0x0c (Client 0x416cfc)
		long			(*PlayJoystickEffect)(InputMgr *pMgr, char *pEffectName, float x, float y);	// +0x10
		void			(*ReadInput)(InputMgr *pMgr, DBYTE *pActionsOn, float axisOffsets[3]);	// +0x14
		DBOOL			(*FlushInputBuffers)(InputMgr *pMgr);					// +0x18
		DRESULT			(*ClearInput)();										// +0x1c
		void			(*AddAction)(InputMgr *pMgr, char *pActionName, int actionCode);	// +0x20 (Client 0x416a71)
		BOOL			(*EnableDevice)(InputMgr *pMgr, char *pDeviceName);	// +0x24 (Client 0x41676d)
		DBOOL			(*ClearBindings)(InputMgr *pMgr, char *pDeviceName, char *pTriggerName);	// +0x28 (Client 0x4167b2)
		BOOL			(*AddBinding)(InputMgr *pMgr, char *pDeviceName, char *pTriggerName, char *pActionName, float rangeLow, float rangeHigh);	// +0x2c (Client 0x4167de)
		BOOL			(*ScaleTrigger)(InputMgr *pMgr, char *pDeviceName, char *pTriggerName, float scale, float rangeScaleMin, float rangeScaleMax, float rangeScalePreCenterOffset);	// +0x30 (Client 0x416910)
		DeviceBinding*	(*GetDeviceBindings)(DDWORD nDevice);					// +0x34
		void			(*FreeDeviceBindings)(DeviceBinding *pBindings);		// +0x38
		BOOL			(*StartDeviceTrack)(InputMgr *pMgr, DDWORD nDevices, DDWORD nBufferSize);	// +0x3c
		BOOL			(*TrackDevice)(DeviceInput *pInputArray, DDWORD *pInOut);	// +0x40
		BOOL			(*EndDeviceTrack)();									// +0x44
		DeviceObject*	(*GetDeviceObjects)(DDWORD nDeviceFlags);				// +0x48
		void			(*FreeDeviceObjects)(DeviceObject *pList);				// +0x4c
		BOOL			(*GetDeviceName)(DDWORD nDeviceType, char *pStrBuffer, DDWORD nBufferSize);	// +0x50
		BOOL			(*IsDeviceEnabled)(char *pDeviceName);					// +0x54
		BOOL			(*ShowDeviceObjects)(char *pDeviceName);				// +0x58 (Client 0x4169ec)
		BOOL			(*ShowInputDevices)();									// +0x5c (Client 0x416a1b)
	};

	// Writes the input bindings into a config file (input.cpp; the
	// 3.x name).
	void input_SaveBindings(FILE *fp);							// Client 0x42cfa0

	// The engine variables (the 3.x names).
	LTEngineVar* GetEngineVars();								// Client 0x421eb0
	int GetNumEngineVars();										// Client 0x421ec0

	// The memory functions of the console state (s_client.cpp's range).
	// They call dalloc and dfree. SPLIT.md calls them the operator new
	// and the operator delete of Client.exe.
	void* operator new(size_t size);							// Client 0x446510
	void operator delete(void *ptr);							// Client 0x446520

	// The render struct (renderstruct.h). m_Data3C is the "initialized"
	// flag, m_DataDC is the environment map.
	extern RenderStruct g_RenderStruct;							// Client 0x48c0d8

	// The screen size (names from 3.x).
	extern int g_ScreenWidth;									// Client 0x482778
	extern int g_ScreenHeight;									// Client 0x48277c
	// "UpdateServer" (3.x: g_bUpdateServer).
	extern int g_bUpdateServer;									// Client 0x48276c
	// The screen shot file name. "Screenshot" at the start (3.x: g_SSFile).
	extern char g_SSFile[];										// Client 0x482784

	// The model lighting additions (3.x: g_ConsoleModelAdd).
	extern DVector g_ConsoleModelAdd;							// Client 0x48b1b8
	extern DVector g_ConsoleModelDirAdd;						// Client 0x48b1a8

	// The client file manager (client_filemgr.cpp; name ours, the 3.x
	// GetFileIdentifier). Not NULL if it finds the file.
	void* cfm_GetFileIdentifier(ClientFileMgr *pMgr, FileRef *pRef, int typeCode);	// Client 0x4044e0

	// c_unknown.cpp (names ours, from the 3.x CClientMgr).
	DRESULT c_ProcessError(CClientMgr *pClientMgr, DRESULT theError);	// Client 0x401dd0
	class SharedTexture;
	SharedTexture* cm_GetSharedTexture(CClientMgr *pClientMgr, FileRef *pRef);	// Client 0x401fa0

	// clientmgr.cpp (cdecl; names ours, from the 3.x CClientMgr).
	DRESULT cm_StartRenderFromGlobals(CClientMgr *pClientMgr);	// Client 0x40f410
	void cm_RebindTextures(CClientMgr *pClientMgr);				// Client 0x40f780
	void cm_SetMasterPalette(CClientMgr *pClientMgr, char *pFilename);	// Client 0x40fab0

	// render.cpp (the 3.x name).
	DRESULT r_TermRender(CClientMgr *pClientMgr, int bFull);		// Client 0x442910

	// The memory manager (the 3.x name).
	void dm_HeapCompact();										// Client 0x41b6e0

	// dsys_interface.cpp (the 3.x name).
	void dsi_OnClientShutdown(char *pMsg);						// Client 0x4211f0

	// The hash table (dplaydriver.cpp's range; names from 3.x).
	class HHashIterator;
	void*			hs_GetElementUserData(HHashElement *hElement);	// Client 0x41d900
	HHashIterator*	hs_GetFirstElement(HHashTable *hTable);			// Client 0x41d920
	HHashElement*	hs_GetNextElement(HHashIterator *&pIterator);	// Client 0x41d970


// The input manager of the client manager.
#define INPUTMGR	g_pConClientMgr->m_InputMgr

// The color of the error messages.
#define CON_WHITE	CONRGB(255, 255, 255)


// Prototypes...

void c_CommandHandler(char *pCommand);

static void con_BlastServer(int argc, char *argv[]);
static void con_ModelAdd(int argc, char *argv[]);
static void con_ModelDirAdd(int argc, char *argv[]);
static void con_World(int argc, char *argv[]);
static void con_DoWorldCommand(char *pWorldName, char *pRecordFilename);
static void con_TimeDemo(int argc, char *argv[]);
static void con_EnableDevice(int argc, char *argv[]);
static void con_Bind(int argc, char *argv[]);
static void con_RangeBind(int argc, char *argv[]);
static void con_Scale(int argc, char *argv[]);
static void con_RangeScale(int argc, char *argv[]);
static void con_ShowDeviceObjects(int argc, char *argv[]);
static void con_ShowInputDevices(int argc, char *argv[]);
static void con_AddAction(int argc, char *argv[]);
static void con_SSFile(int argc, char *argv[]);
static void con_UpdateServer(int argc, char *argv[]);
static void con_RenderCommand(int argc, char *argv[]);
static void con_RestartConsole(int argc, char *argv[]);
static void con_RestartRender(int argc, char *argv[]);
static void con_ResizeScreen(int argc, char *argv[]);
static void con_ServerCommand(int argc, char *argv[]);
static void con_Quit(int argc, char *argv[]);
static void con_ListInputDevices(int argc, char *argv[]);
static void con_EnvMap(int argc, char *argv[]);
static void con_RebindTextures(int argc, char *argv[]);
static void con_MasterPalette(int argc, char *argv[]);
static void con_SoftSky(int argc, char *argv[]);
static void con_SetSkyTexture(CClientMgr *pClientMgr, int iTexture, char *pBaseName, char *pPostfix);
static void con_HeapCompact(int argc, char *argv[]);
static void SaveModelAdd(FILE *fp);
static void con_ListCommands(int argc, char *argv[]);
static void con_Set(int argc, char *argv[]);


// ------------------------------------------------------------------ //
// Globals..
// ------------------------------------------------------------------ //

// The main console state. Client 0x48af78.
ConsoleState g_ClientConsoleState;

// The client manager that the commands use. Client 0x48afc4.
CClientMgr *g_pConClientMgr;

// The save functions. Client 0x4815e8.
static LTSaveFn g_SaveFns[] =
{
	input_SaveBindings,
	SaveModelAdd
};

#define NUM_SAVEFNS	(sizeof(g_SaveFns) / sizeof(LTSaveFn))

// The command handlers. Client 0x4815f0.
LTCommandStruct g_ClientConsoleCommands[] =
{
	"BlastServer", con_BlastServer, 0,
	"ListInputDevices", con_ListInputDevices, 0,
	"quit", con_Quit, 0,
	"serv", con_ServerCommand, 0,
	"ModelAdd", con_ModelAdd, 0,
	"ModelDirAdd", con_ModelDirAdd, 0,
	"World", con_World, 0,
	"TimeDemo", con_TimeDemo, 0,
	"EnableDevice", con_EnableDevice, 0,
	"RangeBind", con_RangeBind, 0,
	"Bind", con_Bind, 0,
	"Scale", con_Scale, 0,
	"RangeScale", con_RangeScale, 0,
	"AddAction", con_AddAction, 0,
	"SSFile", con_SSFile, 0,
	"UpdateServer", con_UpdateServer, 0,
	"RenderCommand", con_RenderCommand, 0,
	"RCom", con_RenderCommand, 0,
	"Set", con_Set, 0,
	"ListCommands", con_ListCommands, 0,
	"RestartConsole", con_RestartConsole, 0,
	"RestartRender", con_RestartRender, 0,
	"ResizeScreen", con_ResizeScreen, 0,
	"EnvMap", con_EnvMap, 0,
	"RebindTextures", con_RebindTextures, 0,
	"MasterPalette", con_MasterPalette, 0,
	"SoftSky", con_SoftSky, 0,
	"HeapCompact", con_HeapCompact, 0,
	"ShowDeviceObjects", con_ShowDeviceObjects, 0,
	"ShowInputDevices", con_ShowInputDevices, 0
};

#define NUM_COMMANDSTRUCTS	(sizeof(g_ClientConsoleCommands) / sizeof(LTCommandStruct))



// ------------------------------------------------------------------ //
// The command handlers.
// ------------------------------------------------------------------ //

// Client 0x402a70 (one empty function for all the empty functions).
static void con_BlastServer(int argc, char *argv[])
{
}


// Client 0x416240.
static void con_ModelAdd(int argc, char *argv[])
{
	if(argc >= 3)
	{
		g_ConsoleModelAdd.x = (float)atof(argv[0]);
		g_ConsoleModelAdd.y = (float)atof(argv[1]);
		g_ConsoleModelAdd.z = (float)atof(argv[2]);

		if(g_ConsoleModelAdd.x < 0.0f)
			g_ConsoleModelAdd.x = 0.0f;
		else if(g_ConsoleModelAdd.x > 250.0f)
			g_ConsoleModelAdd.x = 250.0f;

		if(g_ConsoleModelAdd.y < 0.0f)
			g_ConsoleModelAdd.y = 0.0f;
		else if(g_ConsoleModelAdd.y > 250.0f)
			g_ConsoleModelAdd.y = 250.0f;

		if(g_ConsoleModelAdd.z < 0.0f)
			g_ConsoleModelAdd.z = 0.0f;
		else if(g_ConsoleModelAdd.z > 250.0f)
			g_ConsoleModelAdd.z = 250.0f;
	}
}


// Client 0x416340.
static void con_ModelDirAdd(int argc, char *argv[])
{
	if(argc >= 3)
	{
		g_ConsoleModelDirAdd.x = (float)atof(argv[0]);
		g_ConsoleModelDirAdd.y = (float)atof(argv[1]);
		g_ConsoleModelDirAdd.z = (float)atof(argv[2]);

		if(g_ConsoleModelDirAdd.x < 0.0f)
			g_ConsoleModelDirAdd.x = 0.0f;
		else if(g_ConsoleModelDirAdd.x > 250.0f)
			g_ConsoleModelDirAdd.x = 250.0f;

		if(g_ConsoleModelDirAdd.y < 0.0f)
			g_ConsoleModelDirAdd.y = 0.0f;
		else if(g_ConsoleModelDirAdd.y > 250.0f)
			g_ConsoleModelDirAdd.y = 250.0f;

		if(g_ConsoleModelDirAdd.z < 0.0f)
			g_ConsoleModelDirAdd.z = 0.0f;
		else if(g_ConsoleModelDirAdd.z > 250.0f)
			g_ConsoleModelDirAdd.z = 250.0f;
	}
}


// Client 0x416440.
static void con_World(int argc, char *argv[])
{
	if(argc >= 1)
	{
		con_DoWorldCommand(argv[0], DNULL);
	}
	else
	{
		dsi_ConsolePrint("World <world name>");
	}
}


// Starts a world. If a local game runs and pRecordFilename is set,
// it tells the server to load the world. Client 0x416470.
static void con_DoWorldCommand(char *pWorldName, char *pRecordFilename)
{
	CClientShell *pShell;
	FileRef ref;
	char testName[200], str[200];
	StartGameRequest request;

	memset(&request, 0, sizeof(request));

	// Is the world in the worlds directory?
	sprintf(testName, "%s.dat", pWorldName);
	ref.m_pFilename = testName;
	ref.m_FileType = FILE_ANYFILE;
	if(!cfm_GetFileIdentifier(g_pConClientMgr->m_hFileMgr, &ref, 0))
	{
		sprintf(testName, "worlds\\%s.dat", pWorldName);
		ref.m_pFilename = testName;
		if(cfm_GetFileIdentifier(g_pConClientMgr->m_hFileMgr, &ref, 0))
		{
			sprintf(testName, "worlds\\%s", pWorldName);
			pWorldName = testName;
		}
	}

	if(pRecordFilename)
	{
		strncpy(request.m_RecordFilename, pRecordFilename, MAX_SGR_STRINGLEN-1);
		request.m_RecordFilename[MAX_SGR_STRINGLEN-1] = 0;
	}

	pShell = g_pConClientMgr->m_pCurShell;
	if(pShell && (pShell->m_StartType == STARTGAME_NORMAL || pShell->m_StartType == STARTGAME_HOST) &&
		request.m_RecordFilename[0] != 0)
	{
		sprintf(str, "world %s", pWorldName);
		pShell->SendCommandToServer(str);
	}
	else
	{
		request.m_Type = STARTGAME_NORMAL;
		strncpy(request.m_WorldName, pWorldName, MAX_SGR_STRINGLEN);
		g_pConClientMgr->StartShell(&request);
	}
}


// Client 0x416630.
static void con_TimeDemo(int argc, char *argv[])
{
	char str[256];
	StartGameRequest request;

	if(argc >= 1)
	{
		if(!g_pConClientMgr->m_pCurShell)
		{
			memset(&request, 0, sizeof(request));
			request.m_Type = STARTGAME_NORMAL;
			g_pConClientMgr->StartShell(&request);

			if(!g_pConClientMgr->m_pCurShell)
			{
				dsi_ConsolePrint("Unable to start a server to run demo.");
				return;
			}
		}

		sprintf(str, "timedemo %s", argv[0]);
		g_pConClientMgr->m_pCurShell->SendCommandToServer(str);
	}
	else
	{
		dsi_ConsolePrint("TimeDemo <record filename (w/o extension)>");
	}
}


// Client 0x416750.
static void con_EnableDevice(int argc, char *argv[])
{
	if(argc >= 1)
	{
		if(!INPUTMGR->EnableDevice(INPUTMGR, argv[0]))
			con_Printf(CON_WHITE, 1, "Error enabling device: %s", argv[0]);
	}
}


// Client 0x416790.
static void con_Bind(int argc, char *argv[])
{
	int i;

	if(argc >= 2)
	{
		INPUTMGR->ClearBindings(INPUTMGR, argv[0], argv[1]);

		for(i=2; i < argc; i++)
		{
			if(!INPUTMGR->AddBinding(INPUTMGR, argv[0], argv[1], argv[i], 0.0f, 0.0f))
			{
				con_Printf(CON_WHITE, 1, "Error binding device: %s, trigger: %s",
					argv[0], argv[1]);
			}
		}
	}
}


// Client 0x416810.
static void con_RangeBind(int argc, char *argv[])
{
	int i, nActions;

	if(argc >= 4)
	{
		INPUTMGR->ClearBindings(INPUTMGR, argv[0], argv[1]);

		nActions = (argc - 2) / 3;
		for(i=0; i < nActions; i++)
		{
			if(!INPUTMGR->AddBinding(INPUTMGR, argv[0], argv[1],
				argv[i*3+4], (float)atof(argv[i*3+2]), (float)atof(argv[i*3+3])))
			{
				con_Printf(CON_WHITE, 1, "Error binding device: %s, trigger: %s",
					argv[0], argv[1]);
			}
		}
	}
}


// Client 0x4168d0.
static void con_Scale(int argc, char *argv[])
{
	if(argc >= 3)
	{
		if(!INPUTMGR->ScaleTrigger(INPUTMGR, argv[0], argv[1], (float)atof(argv[2]), 0.0f, 0.0f, 0.0f))
			con_Printf(CON_WHITE, 1, "Error finding device: %s, trigger: %s",
				argv[0], argv[1]);
	}
}


// Client 0x416940.
// RETAIL BUG: it accepts 5 arguments but it reads argv[5] (6 arguments).
static void con_RangeScale(int argc, char *argv[])
{
	if(argc >= 5)
	{
		if(!INPUTMGR->ScaleTrigger(INPUTMGR, argv[0], argv[1], (float)atof(argv[2]),
				(float)atof(argv[3]), (float)atof(argv[4]), (float)atof(argv[5])))
			con_Printf(CON_WHITE, 1, "Error finding device: %s, trigger: %s",
				argv[0], argv[1]);
	}
}


// Client 0x4169d0.
static void con_ShowDeviceObjects(int argc, char *argv[])
{
	if(argc >= 1)
	{
		if(!INPUTMGR->ShowDeviceObjects(argv[0]))
			con_Printf(CON_WHITE, 1, "Error finding device: %s", argv[0]);
	}
}


// Client 0x416a10.
static void con_ShowInputDevices(int argc, char *argv[])
{
	if(!INPUTMGR->ShowInputDevices())
		con_Printf(CON_WHITE, 1, "Error unable to display input devices");
}


// Client 0x416a40.
static void con_AddAction(int argc, char *argv[])
{
	if(argc >= 2)
	{
		INPUTMGR->AddAction(INPUTMGR, argv[0], atoi(argv[1]));
	}
}


// Client 0x416a80.
static void con_SSFile(int argc, char *argv[])
{
	if(argc >= 1)
	{
		strcpy(g_SSFile, argv[0]);
	}
}


// Client 0x416ac0.
static void con_UpdateServer(int argc, char *argv[])
{
	// This is a command because you never really want to save this variable in the config file.
	if(argc >= 1)
	{
		g_bUpdateServer = atoi(argv[0]);
	}
}


// Client 0x416ae0.
static void con_RenderCommand(int argc, char *argv[])
{
	RenderStruct *pStruct;

	pStruct = &g_RenderStruct;
	if(pStruct)
	{
		pStruct->RenderCommand(argc, argv);
	}
}


// Client 0x416b00.
static void con_RestartConsole(int argc, char *argv[])
{
	g_pConClientMgr->InitConsole();
}


// Client 0x416b10.
static void con_RestartRender(int argc, char *argv[])
{
	char str[245];
	DRESULT dResult;

	// Set renderdll automatically.
	if(argc > 0)
	{
		sprintf(str, "renderDLL %s", argv[0]);
		c_CommandHandler(str);
	}

	r_TermRender(g_pConClientMgr, 1);

	if((dResult = cm_StartRenderFromGlobals(g_pConClientMgr)) != DE_OK)
	{
		c_ProcessError(g_pConClientMgr, dResult | ERROR_SHUTDOWN);
	}
}


// Client 0x416b80.
static void con_ResizeScreen(int argc, char *argv[])
{
	int oldScreenWidth, oldScreenHeight;
	DRESULT dResult;

	if(argc >= 2)
	{
		oldScreenWidth = g_ScreenWidth;
		oldScreenHeight = g_ScreenHeight;

		g_ScreenWidth = atoi(argv[0]);
		g_ScreenHeight = atoi(argv[1]);

		con_Printf(CONRGB(0,255,0), 1, "Setting screen to %dx%d", g_ScreenWidth, g_ScreenHeight);

		r_TermRender(g_pConClientMgr, 1);

		if(cm_StartRenderFromGlobals(g_pConClientMgr) != DE_OK)
		{
			g_ScreenWidth = oldScreenWidth;
			g_ScreenHeight = oldScreenHeight;

			if((dResult = cm_StartRenderFromGlobals(g_pConClientMgr)) != DE_OK)
			{
				c_ProcessError(g_pConClientMgr, dResult | ERROR_SHUTDOWN);
			}
		}
	}
}


// Client 0x416c30.
static void con_ServerCommand(int argc, char *argv[])
{
	char tempStr[300], fullCommand[500];
	int i;

	if(argc >= 1 && g_pConClientMgr->m_pCurShell)
	{
		// 'unparse' the string to send it to the server.
		fullCommand[0] = 0;
		for(i=0; i < argc; i++)
		{
			sprintf(tempStr, "\"%s\" ", argv[i]);
			strcat(fullCommand, tempStr);
		}

		g_pConClientMgr->m_pCurShell->SendCommandToServer(fullCommand);
	}
}


// Client 0x416ce0.
static void con_Quit(int argc, char *argv[])
{
	dsi_OnClientShutdown(DNULL);
}


// Client 0x416cf0.
static void con_ListInputDevices(int argc, char *argv[])
{
	INPUTMGR->ListDevices(INPUTMGR);
}


// Client 0x416d10.
static void con_EnvMap(int argc, char *argv[])
{
	FileRef ref;

	if(g_pConClientMgr && argc >= 1)
	{
		ref.m_FileType = FILE_CLIENTFILE;
		ref.m_pFilename = argv[0];
		g_RenderStruct.m_DataDC = (DWORD)cm_GetSharedTexture(g_pConClientMgr, &ref);
		if(g_RenderStruct.m_DataDC)
		{
			dsi_ConsolePrint("Environment map set to %s.", argv[0]);
		}
		else
		{
			dsi_ConsolePrint("Couldn't find texture %s.", argv[0]);
		}
	}
}


// Client 0x416d80.
static void con_RebindTextures(int argc, char *argv[])
{
	if(g_pConClientMgr)
	{
		cm_RebindTextures(g_pConClientMgr);
	}
}


// Client 0x416da0.
static void con_MasterPalette(int argc, char *argv[])
{
	if(g_pConClientMgr)
	{
		if(argc == 0)
			cm_SetMasterPalette(g_pConClientMgr, DNULL);
		else
			cm_SetMasterPalette(g_pConClientMgr, argv[0]);
	}
}


// Client 0x416dd0.
static void con_SoftSky(int argc, char *argv[])
{
	CClientMgr *pClientMgr;

	pClientMgr = g_pConClientMgr;
	if(pClientMgr)
	{
		memset(pClientMgr->m_Unknown_0x101c, 0, sizeof(pClientMgr->m_Unknown_0x101c));

		if(argc > 0)
		{
			con_SetSkyTexture(pClientMgr, 0, argv[0], "_lf.dtx");
			con_SetSkyTexture(pClientMgr, 1, argv[0], "_rt.dtx");
			con_SetSkyTexture(pClientMgr, 2, argv[0], "_dn.dtx");
			con_SetSkyTexture(pClientMgr, 3, argv[0], "_up.dtx");
			con_SetSkyTexture(pClientMgr, 4, argv[0], "_bk.dtx");
			con_SetSkyTexture(pClientMgr, 5, argv[0], "_fr.dtx");
		}

		if(g_RenderStruct.m_Data3C)
		{
			((void (*)(DDWORD*))g_RenderStruct.Unknown58)(pClientMgr->m_Unknown_0x101c);
		}
	}
}


// Client 0x416e80.
static void con_SetSkyTexture(CClientMgr *pClientMgr, int iTexture, char *pBaseName, char *pPostfix)
{
	char fullName[256];
	FileRef ref;

	sprintf(fullName, "%s%s", pBaseName, pPostfix);
	ref.m_FileType = FILE_ANYFILE;
	ref.m_pFilename = fullName;
	pClientMgr->m_Unknown_0x101c[iTexture] = (DDWORD)cm_GetSharedTexture(pClientMgr, &ref);
	if(!pClientMgr->m_Unknown_0x101c[iTexture])
	{
		dsi_ConsolePrint("Unable to find sky texture '%s'", fullName);
	}
}


// Client 0x416f00.
static void con_HeapCompact(int argc, char *argv[])
{
	dm_HeapCompact();
}



// ------------------------------------------------------------------ //
// Save functions
// ------------------------------------------------------------------ //

// Client 0x416f10.
static void SaveModelAdd(FILE *fp)
{
	fprintf(fp, "ModelAdd %f %f %f\n", g_ConsoleModelAdd.x, g_ConsoleModelAdd.y, g_ConsoleModelAdd.z);
	fprintf(fp, "ModelDirAdd %f %f %f\n", g_ConsoleModelDirAdd.x, g_ConsoleModelDirAdd.y, g_ConsoleModelDirAdd.z);
}



// ------------------------------------------------------------------ //
// The commands that use the console state.
// ------------------------------------------------------------------ //

// Client 0x416f80.
static void con_ListCommands(int argc, char *argv[])
{
	int i;

	for(i=0; i < g_ClientConsoleState.m_nCommandStructs; i++)
	{
		con_WhitePrintf(g_ClientConsoleState.m_pCommandStructs[i].pCmdName);
	}
}


// Client 0x416fb0.
static void con_Set(int argc, char *argv[])
{
	LTCommandVar *pCurVar;
	HHashIterator *hIterator;
	HHashElement *hElement;

	hIterator = hs_GetFirstElement(g_ClientConsoleState.m_VarHash);
	while(hIterator)
	{
		hElement = hs_GetNextElement(hIterator);
		if(!hElement)
			continue;

		pCurVar = (LTCommandVar*)hs_GetElementUserData(hElement);
		cc_PrintVarDescription(&g_ClientConsoleState, pCurVar);
	}
}



// ------------------------------------------------------------------ //
// Main parsing / command handler
// ------------------------------------------------------------------ //

// Client 0x417000.
void c_InitConsoleCommands()
{
	memset(&g_ClientConsoleState, 0, sizeof(g_ClientConsoleState));

	g_ClientConsoleState.m_SaveFns = g_SaveFns;
	g_ClientConsoleState.m_nSaveFns = NUM_SAVEFNS;

	g_ClientConsoleState.m_pEngineVars = GetEngineVars();
	g_ClientConsoleState.m_nEngineVars = GetNumEngineVars();

	g_ClientConsoleState.m_pCommandStructs = g_ClientConsoleCommands;
	g_ClientConsoleState.m_nCommandStructs = NUM_COMMANDSTRUCTS;

	g_ClientConsoleState.ConsolePrint = con_WhitePrintf;

	g_ClientConsoleState.Alloc = (void* (*)(unsigned long))(void* (*)(size_t))operator new;
	g_ClientConsoleState.Free = (void (*)(void*))operator delete;

	cc_InitState(&g_ClientConsoleState);
}


// Client 0x417080.
void c_TermConsoleCommands()
{
	cc_TermState(&g_ClientConsoleState);
}


// Client 0x417090.
void c_CommandHandler(char *pCommand)
{
	cc_HandleCommand(&g_ClientConsoleState, pCommand);
}
