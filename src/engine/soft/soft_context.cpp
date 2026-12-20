// soft_context.cpp -- PARTLY WRITTEN (the small RenderStruct functions).
//
// soft.ren 0x10013620 .. 0x10014f50: 25 functions, 6448 bytes.
//
// A class with a vtable (.data 0x100379a0; its constructor and destructor
// are called by the initializer of soft_frame.cpp), a draw chain
// 0x10013680 -> 0x100137b0 -> 0x10013b20 (register entries), the term
// helpers 0x100141d0 and 0x10014210, the RenderStruct slots 0x58, 0x6c ..
// 0x8c, 0xa0 (DeleteContext, GetInfoFlags, Start3D, End3D, IsIn3D, the
// optimized 2D functions, CreateContext), 0x10014700, the dynamic lights
// 0x10014780 (1904 bytes, as lm_AddDynamicLights of d3d.ren lightmap.cpp)
// and the dynamic initializer 0x10014ef0 (.CRT$XCU 0x10037050; it
// constructs the globals .bss 0x1005bdf0 and 0x1005bde0, objects of the
// two classes of soft_dither.cpp, and registers the atexit destructors 0x10014f30,
// 0x10014f40).
//
// Evidence: Register entries 0x10013664 (from 0x10013620), 0x100137b4
// (from 0x10013680), 0x10013b24 (from 0x100137b0). The class vtable at
// .data 0x100379a0 is the first function: /Qip puts the COMDAT class
// members first. The atexit destructors at 0x10014f30, 0x10014f40 end the
// file.
//
// Related source: d3d.ren d3d_init.cpp, lightmap.cpp; PH d3d_init.cpp
//
// Functions (retail address, size, probable name; "*" = written):
//   0x10013620    48  G3::`scalar deleting destructor' (vtable .data 0x100379a0)
//   0x10013650    16  G3::G3
//   0x10013660    32  G3::~G3 (register entry 0x10013664)
//   0x10013680   288  ?
//   0x100137a0    16  EH handler of 0x10013680 (FuncInfo .data1 0x10063f70)
//   0x100137b0   880  ? (register entry 0x100137b4)
//   0x10013b20  1696  ? (register entry 0x10013b24)
//   0x100141c0    16  ?
//   0x100141d0    64  ?
//   0x10014210   112  ?
// * 0x10014280    32  DeleteContext (0x70)
// * 0x100142a0    16  GetInfoFlags (0xa0; also 0xbc)
// * 0x100142b0    48  Start3D (0x78)
// * 0x100142e0    48  End3D (0x7c)
// * 0x10014310    16  IsIn3D (0x80)
// * 0x10014320    16  StartOptimized2D (0x84)
// * 0x10014330    16  EndOptimized2D (0x88)
// * 0x10014340    16  IsInOptimized2D (0x8c)
// * 0x10014350    64  Unknown58 (0x58)
//   0x10014390   880  CreateContext (0x6c)
//   0x10014700   128  ?
//   0x10014780  1904  AddDynamicLights (?)
//   0x10014ef0    64  dynamic initializer
//   0x10014f30    16  atexit destructor (.bss 0x1005bdf0)
//   0x10014f40    16  atexit destructor (.bss 0x1005bde0)


// Includes...

#include <string.h>
#include "common_stuff.h"



// Defines...

// The block that Unknown58 copies (6 DWORDs, .bss 0x10040020). Its use is
// not known yet.
struct SoftUnknown58
{
	DWORD	m_Data[6];
};


// Globals...
//
// icl puts .bss in the reverse order of definition.

BOOL			g_bIn3D;					// 0x1004003c
BOOL			g_bInOptimized2D;			// 0x10040038
SoftUnknown58	g_Unknown58;				// 0x10040020


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DeleteContext   [0x10014280] (RenderStruct 0x70)
// ----------------------------------------------------------------------- //

void soft_DeleteContext(void *pContext)
{
	if(pContext)
		dfree(pContext);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetInfoFlags   [0x100142a0] (RenderStruct 0xa0)
//
// The linker folds the OptimizeSurface function (0xbc) into this one: it
// also returns 0.
// ----------------------------------------------------------------------- //

DWORD soft_GetInfoFlags()
{
	return(0);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_Start3D   [0x100142b0] (RenderStruct 0x78)
// ----------------------------------------------------------------------- //

int soft_Start3D()
{
	if(g_bIn3D)
		return(FALSE);

	g_bIn3D = TRUE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_End3D   [0x100142e0] (RenderStruct 0x7c)
// ----------------------------------------------------------------------- //

int soft_End3D()
{
	if(!g_bIn3D)
		return(FALSE);

	g_bIn3D = FALSE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_IsIn3D   [0x10014310] (RenderStruct 0x80)
//
// The engine gets a DBOOL (char): retail sign-extends the low byte.
// ----------------------------------------------------------------------- //

int soft_IsIn3D()
{
	return((char)g_bIn3D);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_StartOptimized2D   [0x10014320] (RenderStruct 0x84)
// ----------------------------------------------------------------------- //

int soft_StartOptimized2D()
{
	g_bInOptimized2D = TRUE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_EndOptimized2D   [0x10014330] (RenderStruct 0x88)
// ----------------------------------------------------------------------- //

void soft_EndOptimized2D()
{
	g_bInOptimized2D = FALSE;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_IsInOptimized2D   [0x10014340] (RenderStruct 0x8c)
// ----------------------------------------------------------------------- //

int soft_IsInOptimized2D()
{
	return((char)g_bInOptimized2D);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	Unknown58   [0x10014350] (RenderStruct 0x58)
//
//	PURPOSE:	Keeps a copy of a block of 6 DWORDs from the engine.
//
// memcpy gives the retail code (icl puts it inline, with a stack slot
// for the call that it removed). A structure copy does not.
// ----------------------------------------------------------------------- //

void Unknown58(SoftUnknown58 *pData)
{
	memcpy(&g_Unknown58, pData, sizeof(g_Unknown58));
}


// Link stubs (not retail code): RenderDLLSetup needs these functions.
// Remove each stub when its function is written.

void* soft_CreateContext(void *pParams) {return(0);}
