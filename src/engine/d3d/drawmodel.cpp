// drawmodel.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10009f30 .. 0x1000c8f0: 21 functions, 10688 bytes.
//
// Draws one model: allocates the vertex buffers (0x10009f30), lights the
// model, the main model draw 0x1000aea0, the timing 0x1000c260. Ends with
// the dynamic initializer 0x1000c7a0 and the model module init 0x1000c7c0
// (the first entry of the object module table 0x100419a0).
//
// Evidence: Register entry 0x1000aa9c is called from 0x1000aea0.
// Initializer 0x1000c7a0. 0x1000c7c0 is in the module table with the
// other model functions (0x1000c6c0, 0x1000c3f0) of this file.
//
// Related source: PH drawmodel.cpp
//
// Functions (retail address, size, probable name):
//   0x10009f30   624  ?
//   0x1000a1a0    80  ?
//   0x1000a1f0   464  ?
//   0x1000a3c0  1104  ?
//   0x1000a810    16  ?
//   0x1000a820   160  ?
//   0x1000a8c0    64  ?
//   0x1000a900   240  ?
//   0x1000a9f0   160  ?
//   0x1000aa90  1008  ?
//   0x1000ae80    32  ?
//   0x1000aea0  4800  model draw (main) (?)
//   0x1000c160   256  ?
//   0x1000c260    96  ?
//   0x1000c2c0   112  ?
//   0x1000c330   192  ?
//   0x1000c3f0   544  ?
//   0x1000c610   176  ?
//   0x1000c6c0   224  ?
//   0x1000c7a0    32  dynamic initializer
//   0x1000c7c0   304  model module init (?)
