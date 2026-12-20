// d3d_draw.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10010900 .. 0x100126a0: 16 functions, 7584 bytes.
//
// The world draw and the scene: world polygons (0x10010900, 0x10010e20),
// 0x10011570, Clear (0x74) and RenderScene (0x90, with the frame
// statistics strings).
//
// Evidence: Register entries 0x10010904, 0x10010e24, 0x100119c4,
// 0x10011a44 and 0x10011ab8: 0x10010e20 .. 0x10011520 and 0x100119c0 ..
// 0x10011c50 are one TU. The strings of RenderScene come before the new
// pool of 0x100126a0.
//
// Related source: PH d3d_draw.cpp
//
// Functions (retail address, size, probable name):
//   0x10010900  1312  ?
//   0x10010e20  1424  ?
//   0x100113b0    32  ?
//   0x100113d0   256  ?
//   0x100114d0    80  ?
//   0x10011520    80  ?
//   0x10011570   960  ?
//   0x10011930   144  d3d_Clear (RenderStruct 0x74)
//   0x100119c0   128  ?
//   0x10011a40   112  ?
//   0x10011ab0   208  ?
//   0x10011b80   208  ?
//   0x10011c50  2400  d3d_RenderScene (RenderStruct 0x90)
//   0x100125b0    80  ?
//   0x10012600    32  dynamic initializer
//   0x10012620   128  ?

// Includes...

#include <windows.h>


// STUBS for the link test only. Remove each one when its function is
// written. They are not retail code.

void d3d_Clear(RECT *pRect, DWORD flags) {}					// 0x10011930
int d3d_RenderScene(void *pContext) {return(0);}				// 0x10011c50
