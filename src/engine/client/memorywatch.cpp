//------------------------------------------------------------------
//
//	FILE	  : memorywatch.cpp
//
//	PURPOSE	  : The memory watch: when the console variable
//              "ShowMemStats" is set, it prints how much memory each
//              part of the engine uses.
//
//	NOTE	  : Client.exe only: 0x434100..0x43426b (3 functions).
//              SPLIT.md gave 0x433f01..0x43426c: 0x433f01..0x43402b is
//              the tail of the localdriver.cpp function 0x433e80 (a
//              wrong row of the function list), and 0x434030..0x4340f7
//              is lttimer.cpp. The names are from the LithTech 3.x
//              engine (client/src/memorywatch.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "console.h"
#include "../d3d/renderstruct.h"


// Defined in other files (to headers at integration)
	extern int			g_bShowMemStats;			// Client 0x48b244 "ShowMemStats" (engine_vars.cpp)
	extern DDWORD		g_nTotalFrees;				// Client 0x48b058 (de_memory.cpp)
	extern DDWORD		g_nTotalAllocations;		// Client 0x48b060 (de_memory.cpp)
	extern DDWORD		g_ObjectMemory;				// Client 0x48c690 (servermgr.cpp)
	extern DDWORD		g_WorldMemory;				// Client 0x48b018 (de_mainworld.cpp)
	extern DDWORD		g_ModelGeometryMemory;		// Client 0x48bde0 (model.cpp)
	extern DDWORD		g_ModelAnimationMemory;		// Client 0x48bde4 (model.cpp)
	extern RenderStruct	g_RenderStruct;				// Client 0x48c0d8 (render.cpp)

	DDWORD	cis_GetMemoryUsage();					// Client 0x40d8d0 (clientde_impl.cpp)
	DDWORD	GetInternalTextureMemory();				// Client 0x442150 (render.cpp)
	DDWORD	GetRendererTextureMemory();				// Client 0x442160 (render.cpp)

	// The memory of the sound buffers. Client 0x48bddc. Its address is
	// between lasm.cpp's globals (0x48bdd8) and model.cpp's (0x48bde0),
	// thus this file defines it (in LithTech 3.x it is g_dwSoundMemory
	// of memorywatch.cpp). soundbuffer.cpp (P10) defines it now: move
	// the definition here at integration.
	extern DDWORD		g_SoundBufferMemory;


// Client 0x434100.
void mw_ResetWatches()
{
	g_SoundBufferMemory = 0;
}


// Client 0x434110.
unsigned long mw_BytesToK(unsigned long bytes)
{
	return (bytes + 512) >> 10;
}


// Client 0x434120.
void mw_ShowMemoryWatches()
{
	if(g_bShowMemStats > 0)
	{
		con_WhitePrintf("--------- Memory Watch ----------");
		con_WhitePrintf("Total allocations: %d, total frees: %d", g_nTotalAllocations, g_nTotalFrees);

		con_WhitePrintf("-              Sound: %luk", mw_BytesToK(g_SoundBufferMemory));
		con_WhitePrintf("-     Server Objects: %luk", mw_BytesToK(g_ObjectMemory));
		con_WhitePrintf("-     World Geometry: %luk", mw_BytesToK(g_WorldMemory));
		con_WhitePrintf("-     Model Geometry: %luk", mw_BytesToK(g_ModelGeometryMemory));
		con_WhitePrintf("-    Model Animation: %luk", mw_BytesToK(g_ModelAnimationMemory));
		con_WhitePrintf("- Interface surfaces: %luk", mw_BytesToK(cis_GetMemoryUsage()));
		con_WhitePrintf("-  Internal Textures: %luk", mw_BytesToK(GetInternalTextureMemory()));
		con_WhitePrintf("-  Renderer Textures: %luk", mw_BytesToK(GetRendererTextureMemory()));
		con_WhitePrintf("-    MP Memory Saved: %luk", mw_BytesToK(g_RenderStruct.m_Data4C));
	}

	if(g_bShowMemStats > 1)
	{
		con_WhitePrintf("--------- Scene Watch ----------");
		con_WhitePrintf("- Textures:  %luk", mw_BytesToK(g_RenderStruct.m_nTrisDrawn));
		con_WhitePrintf("- Lightmaps: %luk", mw_BytesToK(g_RenderStruct.m_nPolysDrawn));
		con_WhitePrintf("");
	}
}
