// drawpolygrid.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x1001ac30 .. 0x1001d770: 15 functions, 11072 bytes.
//
// Header functions that this file is the first to use (0x1001ac30
// Mat_Identity (?), 0x1001ac70, 0x1001acf0, 0x1001ae20; also called from
// drawsprite.cpp), the poly grid draw 0x1001b240 (8896 bytes) with its
// helpers, and the module table functions (preframe 0x1001b120, process
// 0x1001b150, term 0x1001d710, init 0x1001d750).
//
// Evidence: Register entry 0x1001b24c is called from 0x1001b1d0 and
// 0x1001d6a0; 0x1001aeec and 0x1001d66c from 0x1001b240. The order and
// the sizes are those of d3d.ren drawpolygrid.cpp. The pool .data1
// 0x10064178 .. 0x1006418f is continuous.
//
// Related source: d3d.ren drawpolygrid.cpp; PH drawpolygrid.cpp
//
// Functions (retail address, size, probable name):
//   0x1001ac30    64  Mat_Identity (?) (COMDAT)
//   0x1001ac70   128  ?
//   0x1001acf0   304  ?
//   0x1001ae20   192  ?
//   0x1001aee0   576  ? (register entry 0x1001aeec)
//   0x1001b120    48  PolyGridPreFrame (module table)
//   0x1001b150   128  ProcessPolyGrid (module table)
//   0x1001b1d0   112  DrawPolyGrids (?)
//   0x1001b240  8896  DrawPolyGrid (register entry 0x1001b24c)
//   0x1001d500   176  ?
//   0x1001d5b0   176  ?
//   0x1001d660    64  ? (register entry 0x1001d66c)
//   0x1001d6a0   112  DrawTranslucentPolyGrids (?)
//   0x1001d710    64  PolyGridModuleTerm (module table)
//   0x1001d750    32  PolyGridModuleInit (module table)


// Includes...

