// soft_texture.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10024f20 .. 0x10025f20: 12 functions, 4096 bytes.
//
// The texture functions (BindTexture 0x5c, UnbindTexture 0x60, 0x64), the
// palette data (.data 0x10037af0 .. 0x10037b2f), the palette lookups
// ("Created palette lookup %d in %lu ticks.") and 0x10025e50 (called by
// the display setup).
//
// Evidence: Register entry 0x100255c4 is called from 0x10025620. The
// string .data1 0x10064530 ends the pool of this file.
//
// Related source: d3d.ren d3d_texture.cpp
//
// Functions (retail address, size, probable name):
//   0x10024f20   176  ?
//   0x10024fd0  1520  BindTexture (0x5c)
//   0x100255c0    96  ? (register entry 0x100255c4)
//   0x10025620    32  UnbindTexture (0x60)
//   0x10025640   224  ReleaseTexture (?) (0x64)
//   0x10025720   112  ?
//   0x10025790    96  ?
//   0x100257f0    16  ?
//   0x10025800   128  ?
//   0x10025880   128  ?
//   0x10025900  1360  ? (makes a palette lookup)
//   0x10025e50   208  ?


// Includes...

#include "common_stuff.h"


// Link stubs (not retail code): RenderDLLSetup needs these functions.
// Remove each stub when its function is written.

void soft_BindTexture(void *pTexture) {}
void soft_UnbindTexture(void *pTexture) {}
int soft_ReleaseTexture(void *pTexture) {return(0);}
