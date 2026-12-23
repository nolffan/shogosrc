//------------------------------------------------------------------
//
//	FILE	  : engine_vars.h
//
//	PURPOSE	  : The console variables of the engine and the table that
//              gives their names (g_EngineVars). They are defined in
//              shared/engine_vars.cpp, in the order of the retail data.
//
//	NOTE	  : The type of each variable is the type that its users
//              have in the retail code (int, long or DDWORD).
//
//------------------------------------------------------------------

#ifndef __ENGINE_VARS_H__
#define __ENGINE_VARS_H__


	struct LTCommandVar;

	// Initialized variables.
	extern int		g_CV_CacheFiles;	// Client 0x482738, server 0x10046c18
	extern long	g_CV_DelimitPackets;	// Client 0x48273c, server 0x10046c1c
	extern float	g_CV_AckTimeout;	// Client 0x482740, server 0x10046c20
	extern long	g_CV_SCompressPackets;	// Client 0x482744, server 0x10046c24
	extern float	g_CV_IPQueryTimeout;	// Client 0x482748, server 0x10046c28 (not in the table; tcpdriver.cpp uses it)
	extern int		g_CV_UpdateRate;	// Client 0x48274c, server 0x10046c2c
	extern long	g_CV_ConnTroubleCount;	// Client 0x482750, server 0x10046c30
	extern long	g_CV_ConnTroubleCount2;	// Client 0x482754, server 0x10046c34
	extern long	g_CV_ConnTroubleCount3;	// Client 0x482758, server 0x10046c38
	extern long	g_CV_AllowTimeout;	// Client 0x48275c, server 0x10046c3c
	extern int		g_CV_MasterPaletteMode;	// Client 0x482760, server 0x10046c40
	extern long	g_CV_ModelTransitionMS;	// Client 0x482764, server 0x10046c44
	extern float	g_LightTableRes;	// Client 0x482768, server 0x10046c48
	extern int		g_bUpdateServer;	// Client 0x48276c, server 0x10046c4c (not in the table)
	extern float	g_CV_FarZ;	// Client 0x482770, server 0x10046c50
	extern long	g_CV_BitDepth;	// Client 0x482774, server 0x10046c54
	extern int		g_ScreenWidth;	// Client 0x482778, server 0x10046c58
	extern int		g_ScreenHeight;	// Client 0x48277c, server 0x10046c5c
	extern int		g_CV_NumConsoleLines;	// Client 0x482780, server 0x10046c60
	extern char	g_SSFile[];	// Client 0x482784, server 0x10046c64 (not in the table)
	extern int		g_bMusicEnable;	// Client 0x4827e8, server 0x10046cc8
	extern int		g_bSoundEnable;	// Client 0x4827ec, server 0x10046ccc
	extern float	g_fLodScale;	// Client 0x4827f0, server 0x10046cd0
	extern float	g_ServerFPS;	// Client 0x4827f4, server 0x10046cd4 (not in the table)
	extern float	g_ServerTimeScale;	// Client 0x4827f8, server 0x10046cd8 ("TimeScale")
	extern float	g_DebugMaxDims;	// Client 0x4827fc, server 0x10046cdc

	// Zero variables.
	extern DVector	g_ConsoleModelAdd;	// Client 0x48b1b8, server 0x1004ddc0 (not in the table)
	extern DVector	g_ConsoleModelDirAdd;	// Client 0x48b1a8, server 0x1004ddb0 (not in the table)
	extern long	g_CV_STracePackets;	// Client 0x48b1c4, server 0x1004ddcc
	extern long	g_CV_MeasurePackets;	// Client 0x48b1c8, server 0x1004ddd0
	extern int		g_CV_ShowCompressionRatios;	// Client 0x48b1cc, server 0x1004ddd4 ("ShowCompression")
	extern char	*g_CV_BindIP;	// Client 0x48b1d0, server 0x1004ddd8
	extern char	*g_CV_IP;	// Client 0x48b1d4, server 0x1004dddc
	extern long	g_CV_SendBandwidth;	// Client 0x48b1d8, server 0x1004dde0
	extern int		g_CV_ForceConsole;	// Client 0x48b1dc, server 0x1004dde4
	extern long	g_CV_IPDevice;	// Client 0x48b1e0, server 0x1004dde8
	extern long	g_CV_IPDebug;	// Client 0x48b1e4, server 0x1004ddec
	extern float	g_CV_MaxFPS;	// Client 0x48b1e8, server 0x1004ddf0
#ifdef LITHTECH_MODERN
	extern long	g_CV_FramerateLimit;	// M-10 (docs/MODERN.md): "FramerateLimit", modern build only
	extern long	g_CV_FastForward;		// M-23 (docs/MODERN.md): "FastForward", modern build only
#endif
	extern long	g_CV_InputDebug;	// Client 0x48b1ec, server 0x1004ddf4
	extern long	g_CV_JoystickDisable;	// Client 0x48b1f0, server 0x1004ddf8
	extern int		g_CV_TraceConsole;	// Client 0x48b1f4, server 0x1004ddfc
	extern int		g_CV_ShowFileAccess;	// Client 0x48b1f8, server 0x1004de00
	extern long	g_CV_ShowConnStats;	// Client 0x48b1fc, server 0x1004de04
	extern int		g_CV_FullLightScale;	// Client 0x48b200, server 0x1004de08
	extern DDWORD	g_CV_ForceClear;	// Client 0x48b204, server 0x1004de0c
	extern float	g_CV_LatencySim;	// Client 0x48b208, server 0x1004de10
	extern float	g_CV_DropRate;	// Client 0x48b20c, server 0x1004de14
	extern long	g_CV_InputRate;	// Client 0x48b210, server 0x1004de18
	extern long	g_bForceRemote;	// Client 0x48b214, server 0x1004de1c
	extern int		g_CV_ShowRunningTime;	// Client 0x48b218, server 0x1004de20
	extern int		g_CV_NullRender;	// Client 0x48b21c, server 0x1004de24
	extern int		g_CV_HighPriority;	// Client 0x48b220, server 0x1004de28
	extern long	g_CV_Unknown_0x48b224;	// Client 0x48b224, server 0x1004de2c (not in the table; no code uses it)
	extern long	g_CV_ShowPing;	// Client 0x48b228, server 0x1004de30
	extern long	g_CV_ShowThruput;	// Client 0x48b22c, server 0x1004de34
	extern long	g_bLocalDebug;	// Client 0x48b230, server 0x1004de38
	extern long	g_bPrediction;	// Client 0x48b234, server 0x1004de3c
	extern long	g_TransportDebug;	// Client 0x48b238, server 0x1004de40
	extern int		g_ClientSleepMS;	// Client 0x48b23c, server 0x1004de44
	extern int		g_CV_ShowTickCounts;	// Client 0x48b240, server 0x1004de48
	extern int		g_bShowMemStats;	// Client 0x48b244, server 0x1004de4c
	extern long	g_bDebugStrings;	// Client 0x48b248, server 0x1004de50
	extern int		g_CV_DebugPackets;	// Client 0x48b24c, server 0x1004de54
	extern LTCommandVar	*g_pNameVar;	// Client 0x48b250, server 0x1004de58 ("Name")
	extern int		g_CV_DebugNumSounds;	// Client 0x48b254, server 0x1004de5c
	extern long	g_CV_DebugSound;	// Client 0x48b258, server 0x1004de60
	extern long	g_CV_ErrorLog;	// Client 0x48b25c, server 0x1004de64
	extern long	g_CV_AlwaysFlushLog;	// Client 0x48b260, server 0x1004de68
	extern long	g_bSoftware;	// Client 0x48b264, server 0x1004de6c
	extern int		g_CV_ShowFrameRate;	// Client 0x48b268, server 0x1004de70
	extern long	g_bDoExtraObjectStuff;	// Client 0x48b26c, server 0x1004de74
	extern int		g_CV_AutoDeactivate;	// Client 0x48b270, server 0x1004de78
	extern float	g_DebugMaxPos;	// Client 0x48b274, server 0x1004de7c
	extern int		g_CV_ShowGameTime;	// Client 0x48b278, server 0x1004de80
	extern int		g_CV_ShowClassTicks;	// Client 0x48b27c, server 0x1004de84
	extern int		g_CV_ShowSphereFindTicks;	// Client 0x48b280, server 0x1004de88


#endif  // __ENGINE_VARS_H__
