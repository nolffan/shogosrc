// worldtree.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10032fa0 .. 0x100338c0: 5 functions, 2336 bytes.
//
// The world tree walk with callbacks: 0x10032fa0 (an empty callback;
// RenderStruct 0x58 also points to it), 0x10032fb0 (collects objects of a
// node), 0x10033020 (returns 1), 0x10033030 (walks the tree with a stack
// of 5000 nodes) and 0x10033530 (recursive walk).
//
// Evidence: These come after the initializer and the COMDAT members of
// tagnodes.cpp: a new object. .bss 0x10047fe0 .. 0x10047fec and
// 0x100485b8.
//
// Related source: PH: FindObjectsInVisibleArea / world tree code (names
// only)
//
// Functions (retail address, size, probable name):
//   0x10032fa0    16  Unknown58 (RenderStruct 0x58, empty)
//   0x10032fb0   112  ?
//   0x10033020    16  ?
//   0x10033030  1280  ?
//   0x10033530   912  ?

// STUBS for the link test only. Remove each one when its function is
// written. They are not retail code.

void Unknown58() {}										// 0x10032fa0
