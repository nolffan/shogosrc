//------------------------------------------------------------------
//
//	FILE	  : client_ticks.cpp
//
//	PURPOSE	  : The tick counters of the client (the ShowTickCounts
//              console variable).
//
//	CREATED	  : Client.exe 0x404840..0x404a6e.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (client/src/client_ticks.cpp). The function at Client
//              0x404800 (in the survey's range of this file) is in
//              client_filemgr.cpp.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "console.h"


// Defined in other files (to headers at integration)

	// counter.cpp (the 3.x name). Client 0x4170b0.
	unsigned long	cnt_NumTicksPerSecond();

	// The console variable ShowTickCounts (consolecommands.cpp).
	extern int		g_CV_ShowTickCounts;			// Client 0x48b240

	// moveobject.cpp's counters (names ours).
	extern DDWORD	g_Ticks_MoveObject;				// Client 0x48be88
	extern DDWORD	g_nMoveObjectCalls;				// Client 0x48be8c

	// servermgr.cpp's intersection counters (names ours).
	extern DDWORD	g_Ticks_Intersect;				// Client 0x48c69c
	extern DDWORD	g_nIntersectCalls;				// Client 0x48c6a0
	extern float	g_SphereFindTime;				// Client 0x48c6a4 (the total segment length)

	// Client 0x489d18 (owner not known).
	extern char		g_EmptyString[];


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

DDWORD	g_Ticks_NetUpdate;					// Client 0x48a648
DDWORD	g_Ticks_Render_WorldModels;			// Client 0x48a64c
DDWORD	g_Ticks_Render_Models;				// Client 0x48a650
DDWORD	g_Ticks_Total;						// Client 0x48a654
DDWORD	g_Ticks_Sound;						// Client 0x48a658
DDWORD	g_Ticks_Lighting;					// Client 0x48a65c (name ours)
DDWORD	g_Ticks_ServerUpdate;				// Client 0x48a660
DDWORD	g_Ticks_Render_ParticleSystems;		// Client 0x48a664
DDWORD	g_Ticks_Render_Sprites;				// Client 0x48a668
DDWORD	g_Ticks_Render;						// Client 0x48a66c
DDWORD	g_Ticks_ClientShell;				// Client 0x48a670
DDWORD	g_Ticks_Render_Objects;				// Client 0x48a674


// The part of the total, in percent.
#define TICK_PERCENT(ticks)	(((ticks) * 100) / g_Ticks_Total)


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x404840.
void ctik_ResetCounters()
{
	g_Ticks_Total = 0;
	g_Ticks_ServerUpdate = 0;
	g_Ticks_ClientShell = 0;
	g_Ticks_NetUpdate = 0;
	g_Ticks_Render = 0;
	g_Ticks_Render_Objects = 0;
	g_Ticks_Render_ParticleSystems = 0;
	g_Ticks_Render_Sprites = 0;
	g_Ticks_Render_WorldModels = 0;
	g_Ticks_Render_Models = 0;
	g_Ticks_Lighting = 0;
	g_Ticks_Sound = 0;
}


// Client 0x404880.
void ctik_ShowTickStatus()
{
	if (g_CV_ShowTickCounts <= 0)
		return;

	con_WhitePrintf("--------- Tick Counts (percent / ticks) (%lu ticks per second) ----------",
		cnt_NumTicksPerSecond());

	con_WhitePrintf("- Render: (%d%% / %lu)  Net: (%d%% / %lu)",
		TICK_PERCENT(g_Ticks_Render), g_Ticks_Render,
		TICK_PERCENT(g_Ticks_NetUpdate), g_Ticks_NetUpdate);

	con_WhitePrintf("- Client Shell: (%d%% / %lu)  Server: (%d%% / %lu)",
		TICK_PERCENT(g_Ticks_ClientShell), g_Ticks_ClientShell,
		TICK_PERCENT(g_Ticks_ServerUpdate), g_Ticks_ServerUpdate);

	con_WhitePrintf("- Sound: %d%%, %lu ticks  Object Render: (%d%% / %lu)",
		TICK_PERCENT(g_Ticks_Sound), g_Ticks_Sound,
		TICK_PERCENT(g_Ticks_Render_Objects), g_Ticks_Render_Objects);

	if (g_CV_ShowTickCounts > 2)
	{
		con_WhitePrintf("- Model Render: (%d%% / %lu)  Sprite Render: (%d%% / %lu)",
			TICK_PERCENT(g_Ticks_Render_Models), g_Ticks_Render_Models,
			TICK_PERCENT(g_Ticks_Render_Sprites), g_Ticks_Render_Sprites);

		con_WhitePrintf("- Particle Render: (%d%% / %lu)  WorldModel Render: (%d%% / %lu)",
			TICK_PERCENT(g_Ticks_Render_ParticleSystems), g_Ticks_Render_ParticleSystems,
			TICK_PERCENT(g_Ticks_Render_WorldModels), g_Ticks_Render_WorldModels);
	}

	if (g_CV_ShowTickCounts > 3)
	{
		con_WhitePrintf("- Lighting: (%d%% / %lu)",
			TICK_PERCENT(g_Ticks_Lighting), g_Ticks_Lighting);
	}

	if (g_CV_ShowTickCounts > 4)
	{
		con_WhitePrintf("- MoveObject: (%d%% / %lu) (%d calls)",
			TICK_PERCENT(g_Ticks_MoveObject), g_Ticks_MoveObject, g_nMoveObjectCalls);

		con_WhitePrintf("- Intersect: ticks=%d, calls=%d, avg. length=%.2f",
			g_Ticks_Intersect, g_nIntersectCalls, g_SphereFindTime / (float)g_nIntersectCalls);
	}

	con_WhitePrintf(g_EmptyString);
}
