// engine_vars.cpp -- the console variables of the engine (src/engine/SPLIT.md, package P5).
// Client.exe 0x421e50..0x421ec5 (4 functions), server.dll 0x1000ade7..0x1000ae2c (4 functions).
//
// This file defines the global variables that the console can set
// ("name value") and the table that connects the names to them
// (g_EngineVars). The name of the file is from LithTech 3.x
// (runtime/shared/src/engine_vars.cpp). The two static initializers
// (the DVector constructors) are SPLIT.md's "errorlog (2)" (Client) and
// "filetransfer (2)" (server).
//
// The order of the definitions is the order of the retail data:
// initialized data Client 0x482738..0x4827fc / server 0x10046c18..0x10046cdc,
// then zero data Client 0x48b1c4..0x48b280 / server 0x1004ddcc..0x1004de88.
// The type of each variable is the type that its users declare (int, long
// or DDWORD: the type is part of the decorated name).

// Includes....
#include "bdefs.h"
#include "console.h"
#include "engine_vars.h"


// ------------------------------------------------------------------ //
// Initialized variables.
// ------------------------------------------------------------------ //

int		g_CV_CacheFiles = 1;						// Client 0x482738, server 0x10046c18
long	g_CV_DelimitPackets = 1;					// Client 0x48273c, server 0x10046c1c
float	g_CV_AckTimeout = 1.5f;						// Client 0x482740, server 0x10046c20
long	g_CV_SCompressPackets = 1;					// Client 0x482744, server 0x10046c24
float	g_CV_IPQueryTimeout = 30.0f;				// Client 0x482748, server 0x10046c28 (not in the table; tcpdriver.cpp uses it)
int		g_CV_UpdateRate = 10;						// Client 0x48274c, server 0x10046c2c
long	g_CV_ConnTroubleCount = 50;					// Client 0x482750, server 0x10046c30
long	g_CV_ConnTroubleCount2 = 70;				// Client 0x482754, server 0x10046c34
long	g_CV_ConnTroubleCount3 = 50;				// Client 0x482758, server 0x10046c38
long	g_CV_AllowTimeout = 1;						// Client 0x48275c, server 0x10046c3c
int		g_CV_MasterPaletteMode = 2;					// Client 0x482760, server 0x10046c40
long	g_CV_ModelTransitionMS = 200;				// Client 0x482764, server 0x10046c44
float	g_LightTableRes = 350.0f;					// Client 0x482768, server 0x10046c48
int		g_bUpdateServer = 1;						// Client 0x48276c, server 0x10046c4c (not in the table)
float	g_CV_FarZ = 10000.0f;						// Client 0x482770, server 0x10046c50
long	g_CV_BitDepth = 16;							// Client 0x482774, server 0x10046c54
int		g_ScreenWidth = 640;						// Client 0x482778, server 0x10046c58
int		g_ScreenHeight = 480;						// Client 0x48277c, server 0x10046c5c
int		g_CV_NumConsoleLines = 6;					// Client 0x482780, server 0x10046c60
char	g_SSFile[100] = "Screenshot";				// Client 0x482784, server 0x10046c64 (not in the table)
int		g_bMusicEnable = 1;							// Client 0x4827e8, server 0x10046cc8
int		g_bSoundEnable = 1;							// Client 0x4827ec, server 0x10046ccc
float	g_fLodScale = 1.0f;							// Client 0x4827f0, server 0x10046cd0
float	g_ServerFPS = 30.0f;						// Client 0x4827f4, server 0x10046cd4 (not in the table)
float	g_ServerTimeScale = 1.0f;					// Client 0x4827f8, server 0x10046cd8 ("TimeScale")
float	g_DebugMaxDims = 3000.0f;					// Client 0x4827fc, server 0x10046cdc
#ifdef LITHTECH_MODERN
// M-10 (docs/MODERN.md): the most frames a second that the client draws
// (0: no limit). The game's display options set 60, 120, 144, 240 or 0.
// MaxFPS (retail) also stays: the lower of the two limits applies.
long	g_CV_FramerateLimit = 240;

// M-23 (docs/MODERN.md): the extra game ticks that the local server runs in
// the next frame. The client shell sets it for each frame while it skips a
// cutscene; CClientShell::Update sets it back to 0.
long	g_CV_FastForward = 0;
#endif


// ------------------------------------------------------------------ //
// Zero variables.
// ------------------------------------------------------------------ //

DVector	g_ConsoleModelAdd(0.0f, 0.0f, 0.0f);		// Client 0x48b1b8, server 0x1004ddc0 (not in the table)
DVector	g_ConsoleModelDirAdd(0.0f, 0.0f, 0.0f);		// Client 0x48b1a8, server 0x1004ddb0 (not in the table)

long	g_CV_STracePackets;							// Client 0x48b1c4, server 0x1004ddcc
long	g_CV_MeasurePackets;						// Client 0x48b1c8, server 0x1004ddd0
int		g_CV_ShowCompressionRatios;					// Client 0x48b1cc, server 0x1004ddd4 ("ShowCompression")
char	*g_CV_BindIP;								// Client 0x48b1d0, server 0x1004ddd8
char	*g_CV_IP;									// Client 0x48b1d4, server 0x1004dddc
long	g_CV_SendBandwidth;							// Client 0x48b1d8, server 0x1004dde0
int		g_CV_ForceConsole;							// Client 0x48b1dc, server 0x1004dde4
long	g_CV_IPDevice;								// Client 0x48b1e0, server 0x1004dde8
long	g_CV_IPDebug;								// Client 0x48b1e4, server 0x1004ddec
float	g_CV_MaxFPS;								// Client 0x48b1e8, server 0x1004ddf0
long	g_CV_InputDebug;							// Client 0x48b1ec, server 0x1004ddf4
long	g_CV_JoystickDisable;						// Client 0x48b1f0, server 0x1004ddf8
int		g_CV_TraceConsole;							// Client 0x48b1f4, server 0x1004ddfc
int		g_CV_ShowFileAccess;						// Client 0x48b1f8, server 0x1004de00
long	g_CV_ShowConnStats;							// Client 0x48b1fc, server 0x1004de04
int		g_CV_FullLightScale;						// Client 0x48b200, server 0x1004de08
DDWORD	g_CV_ForceClear;							// Client 0x48b204, server 0x1004de0c
float	g_CV_LatencySim;							// Client 0x48b208, server 0x1004de10
float	g_CV_DropRate;								// Client 0x48b20c, server 0x1004de14
long	g_CV_InputRate;								// Client 0x48b210, server 0x1004de18
long	g_bForceRemote;								// Client 0x48b214, server 0x1004de1c
int		g_CV_ShowRunningTime;						// Client 0x48b218, server 0x1004de20
int		g_CV_NullRender;							// Client 0x48b21c, server 0x1004de24
int		g_CV_HighPriority;							// Client 0x48b220, server 0x1004de28
long	g_CV_Unknown_0x48b224;						// Client 0x48b224, server 0x1004de2c (not in the table; no code uses it)
long	g_CV_ShowPing;								// Client 0x48b228, server 0x1004de30
long	g_CV_ShowThruput;							// Client 0x48b22c, server 0x1004de34
long	g_bLocalDebug;								// Client 0x48b230, server 0x1004de38
long	g_bPrediction;								// Client 0x48b234, server 0x1004de3c
long	g_TransportDebug;							// Client 0x48b238, server 0x1004de40
int		g_ClientSleepMS;							// Client 0x48b23c, server 0x1004de44
int		g_CV_ShowTickCounts;						// Client 0x48b240, server 0x1004de48
int		g_bShowMemStats;							// Client 0x48b244, server 0x1004de4c
long	g_bDebugStrings;							// Client 0x48b248, server 0x1004de50
int		g_CV_DebugPackets;							// Client 0x48b24c, server 0x1004de54
LTCommandVar	*g_pNameVar;						// Client 0x48b250, server 0x1004de58 ("Name")
int		g_CV_DebugNumSounds;						// Client 0x48b254, server 0x1004de5c
long	g_CV_DebugSound;							// Client 0x48b258, server 0x1004de60
long	g_CV_ErrorLog;								// Client 0x48b25c, server 0x1004de64
long	g_CV_AlwaysFlushLog;						// Client 0x48b260, server 0x1004de68
long	g_bSoftware;								// Client 0x48b264, server 0x1004de6c
int		g_CV_ShowFrameRate;							// Client 0x48b268, server 0x1004de70
long	g_bDoExtraObjectStuff;						// Client 0x48b26c, server 0x1004de74
int		g_CV_AutoDeactivate;						// Client 0x48b270, server 0x1004de78
float	g_DebugMaxPos;								// Client 0x48b274, server 0x1004de7c
int		g_CV_ShowGameTime;							// Client 0x48b278, server 0x1004de80
int		g_CV_ShowClassTicks;						// Client 0x48b27c, server 0x1004de84
int		g_CV_ShowSphereFindTicks;					// Client 0x48b280, server 0x1004de88


// ------------------------------------------------------------------ //
// The table. Client 0x482800, server 0x10046ce0 (70 entries).
// ------------------------------------------------------------------ //

LTEngineVar g_EngineVars[] =
{
	EV_STRING("BindIP", &g_CV_BindIP),
	EV_STRING("IP", &g_CV_IP),
	EV_LONG("CacheFiles", &g_CV_CacheFiles),
	EV_LONG("MeasurePackets", &g_CV_MeasurePackets),
	EV_LONG("ShowCompression", &g_CV_ShowCompressionRatios),
	EV_LONG("SCompressPackets", &g_CV_SCompressPackets),
	EV_LONG("STracePackets", &g_CV_STracePackets),
	EV_LONG("DelimitPackets", &g_CV_DelimitPackets),
	EV_LONG("SendBandwidth", &g_CV_SendBandwidth),
	EV_LONG("ForceConsole", &g_CV_ForceConsole),
	EV_LONG("IPDevice", &g_CV_IPDevice),
	EV_LONG("IPDebug", &g_CV_IPDebug),
	EV_LONG("InputDebug", &g_CV_InputDebug),
	EV_LONG("UpdateRate", &g_CV_UpdateRate),
	EV_LONG("InputRate", &g_CV_InputRate),
	EV_LONG("ForceRemote", &g_bForceRemote),
	EV_LONG("DebugLevel", &g_DebugLevel),
	EV_LONG("ShowRunningTime", &g_CV_ShowRunningTime),
	EV_LONG("NullRender", &g_CV_NullRender),
	EV_LONG("LocalDebug", &g_bLocalDebug),
	EV_LONG("TransportDebug", &g_TransportDebug),
	EV_LONG("ClientSleepMS", &g_ClientSleepMS),
	EV_LONG("ShowTickCounts", &g_CV_ShowTickCounts),
	EV_LONG("ShowMemStats", &g_bShowMemStats),
	EV_LONG("Prediction", &g_bPrediction),
	EV_LONG("DebugStrings", &g_bDebugStrings),
	EV_LONG("DebugPackets", &g_CV_DebugPackets),
	EV_LONG("DoExtraObjectStuff", &g_bDoExtraObjectStuff),
	EV_LONG("DebugNumSounds", &g_CV_DebugNumSounds),
	EV_LONG("DebugSound", &g_CV_DebugSound),
	EV_LONG("ErrorLog", &g_CV_ErrorLog),
	EV_LONG("AlwaysFlushLog", &g_CV_AlwaysFlushLog),
	EV_LONG("ShowFrameRate", &g_CV_ShowFrameRate),
	EV_LONG("NumConsoleLines", &g_CV_NumConsoleLines),
	EV_LONG("ScreenWidth", &g_ScreenWidth),
	EV_LONG("ScreenHeight", &g_ScreenHeight),
	EV_LONG("Software", &g_bSoftware),
	EV_LONG("BitDepth", &g_CV_BitDepth),
	EV_LONG("MusicEnable", &g_bMusicEnable),
	EV_LONG("SoundEnable", &g_bSoundEnable),
	EV_LONG("AllowTimeout", &g_CV_AllowTimeout),
	EV_LONG("ShowSphereFindTicks", &g_CV_ShowSphereFindTicks),
	EV_LONG("ShowClassTicks", &g_CV_ShowClassTicks),
	EV_LONG("ShowGameTime", &g_CV_ShowGameTime),
	EV_LONG("AutoDeactivate", &g_CV_AutoDeactivate),
	EV_LONG("JoystickDisable", &g_CV_JoystickDisable),
	EV_LONG("ConnTroubleCount", &g_CV_ConnTroubleCount),
	EV_LONG("ConnTroubleCount2", &g_CV_ConnTroubleCount2),
	EV_LONG("ConnTroubleCount3", &g_CV_ConnTroubleCount3),
	EV_LONG("TraceConsole", &g_CV_TraceConsole),
	EV_LONG("ShowFileAccess", &g_CV_ShowFileAccess),
	EV_LONG("FullLightScale", &g_CV_FullLightScale),
	EV_LONG("ForceClear", &g_CV_ForceClear),
	EV_LONG("ModelTransitionMS", &g_CV_ModelTransitionMS),
	EV_LONG("HighPriority", &g_CV_HighPriority),
	EV_LONG("ShowConnStats", &g_CV_ShowConnStats),
	EV_LONG("ShowPing", &g_CV_ShowPing),
	EV_LONG("ShowThruput", &g_CV_ShowThruput),
	EV_LONG("MasterPaletteMode", &g_CV_MasterPaletteMode),
	EV_CVAR("Name", &g_pNameVar),
	EV_FLOAT("MaxFPS", &g_CV_MaxFPS),
#ifdef LITHTECH_MODERN
	EV_LONG("FramerateLimit", &g_CV_FramerateLimit),
	EV_LONG("FastForward", &g_CV_FastForward),
#endif
	EV_FLOAT("LightTableRes", &g_LightTableRes),
	EV_FLOAT("LatencySim", &g_CV_LatencySim),
	EV_FLOAT("DropRate", &g_CV_DropRate),
	EV_FLOAT("FarZ", &g_CV_FarZ),
	EV_FLOAT("LODScale", &g_fLodScale),
	EV_FLOAT("DebugMaxDims", &g_DebugMaxDims),
	EV_FLOAT("DebugMaxPos", &g_DebugMaxPos),
	EV_FLOAT("TimeScale", &g_ServerTimeScale),
	EV_FLOAT("AckTimeout", &g_CV_AckTimeout)
};

#define NUM_ENGINE_VARS (sizeof(g_EngineVars) / sizeof(g_EngineVars[0]))


// Client 0x421eb0, server 0x1000ae23.
LTEngineVar* GetEngineVars()
{
	return g_EngineVars;
}


// Client 0x421ec0, server 0x1000ae29.
int GetNumEngineVars()
{
	return NUM_ENGINE_VARS;
}
