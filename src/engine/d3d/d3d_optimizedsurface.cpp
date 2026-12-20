// d3d_optimizedsurface.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10015480 .. 0x10016330: 8 functions, 3760 bytes.
//
// Optimized 2D surfaces: OptimizeSurface, UnoptimizeSurface,
// StartOptimized2D, EndOptimized2D, IsInOptimized2D and the blit
// 0x10015fc0.
//
// Evidence: Register entry 0x1001550c is called from 0x100159b0:
// 0x10015500 .. 0x100159b0 is one TU. The start 0x10015480 is not certain
// (it can be 0x10015500).
//
// Related source: PH d3d_optimizedsurface.cpp
//
// Functions (retail address, size, probable name):
//   0x10015480   128  ?
//   0x10015500  1072  ?
//   0x10015930   128  d3d_UnoptimizeSurface (0xc0)
//   0x100159b0  1120  d3d_OptimizeSurface (0xbc)
//   0x10015e10   224  d3d_StartOptimized2D (0x84)
//   0x10015ef0   192  d3d_EndOptimized2D (0x88)
//   0x10015fb0    16  d3d_IsInOptimized2D (0x8c)
//   0x10015fc0   880  ?

// Includes...

#include <windows.h>


// STUBS for the link test only. Remove each one when its function is
// written. They are not retail code.

int d3d_StartOptimized2D() {return(0);}						// 0x10015e10
void d3d_EndOptimized2D() {}								// 0x10015ef0
int d3d_IsInOptimized2D() {return(0);}						// 0x10015fb0
int d3d_OptimizeSurface(void *pSurface, DWORD transparentColor) {return(0);}	// 0x100159b0
void d3d_UnoptimizeSurface(void *pSurface) {}				// 0x10015930
