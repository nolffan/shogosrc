// d3d_init.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10013240 .. 0x10015480: 19 functions, 8768 bytes.
//
// Device setup: gamma (0x10013240), the caps dump (0x10013850), the
// chipset detection (0x100142f0), DeleteContext, RenderCommand,
// GetInfoFlags, Start3D, End3D, IsIn3D, CreateContext, InitDevice
// (0x10014780: DirectDrawCreate, IDirect3D3, the device, the viewport,
// the material) and the texture stage setup.
//
// Evidence: Register entries 0x100142a8 (called in the range). The
// strings of InitDevice end before the pool of the surfaces. 0x10014530
// .. 0x10014780 is one TU.
//
// Related source: PH d3d_init.cpp
//
// Functions (retail address, size, probable name):
//   0x10013240  1552  gamma update (?)
//   0x10013850  1024  caps dump (?)
//   0x10013c50   736  ?
//   0x10013f30    16  ?
//   0x10013f40   752  ?
//   0x10014230   112  ?
//   0x100142a0    80  ?
//   0x100142f0   304  chipset detection (?)
//   0x10014420    48  d3d_DeleteContext (0x70)
//   0x10014450   192  ?
//   0x10014510    32  ?
//   0x10014530   288  d3d_RenderCommand (0x94)
//   0x10014650    16  d3d_GetInfoFlags (0xa0)
//   0x10014660    64  d3d_Start3D (0x78)
//   0x100146a0    64  d3d_End3D (0x7c)
//   0x100146e0    16  d3d_IsIn3D (0x80)
//   0x100146f0    32  ?
//   0x10014710   112  d3d_CreateContext (0x6c)
//   0x10014780  3328  d3d_InitDevice (?)

// Includes...

#include <windows.h>


// STUBS for the link test only. Remove each one when its function is
// written. They are not retail code.

void d3d_SetGamma() {}										// 0x10013240
void* d3d_CreateContext(void *pParams) {return(0);}			// 0x10014710
void d3d_DeleteContext(void *pContext) {}					// 0x10014420
int d3d_Start3D() {return(0);}								// 0x10014660
int d3d_End3D() {return(0);}								// 0x100146a0
int d3d_IsIn3D() {return(0);}								// 0x100146e0
void d3d_RenderCommand(int argc, char **argv) {}			// 0x10014530
DWORD d3d_GetInfoFlags() {return(0);}						// 0x10014650
