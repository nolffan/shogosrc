// soft_display.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10023ea0 .. 0x10024840: 7 functions, 2464 bytes.
//
// A blit helper 0x10023ea0, RenderScene (0x90), Clear (0x74), 0x100240b0
// (Init calls it), the display mode setup 0x100240d0 ("DirectDrawCreate
// failed.", "Tripple buffering enabled!", ...) and two callbacks
// 0x100246f0, 0x10024790.
//
// Evidence: The strings .data1 0x10064360 .. 0x100644e0 end the file: a
// new pool starts at 0x100644f0 (0x10024840).
//
// Related source: d3d.ren d3d_draw.cpp, d3d_init.cpp
//
// Functions (retail address, size, probable name):
//   0x10023ea0    32  ?
//   0x10023ec0   320  RenderScene (0x90)
//   0x10024000   176  Clear (0x74)
//   0x100240b0    32  ?
//   0x100240d0  1568  ? (the display mode setup)
//   0x100246f0   160  ? (callback)
//   0x10024790   176  ? (callback)


// Includes...

#include "common_stuff.h"


// Link stubs (not retail code): RenderDLLSetup needs these functions.
// Remove each stub when its function is written.

void soft_Clear(RECT *pRect, DWORD flags) {}
int soft_RenderScene(void *pContext) {return(0);}
