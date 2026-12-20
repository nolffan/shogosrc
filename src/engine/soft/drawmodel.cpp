// drawmodel.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10015d30 .. 0x100199b0: 8 functions, 15488 bytes.
//
// The model draw dispatch 0x10015de0 (called from 0x1000f770), the model
// process function of the module table (0x10015e90), 0x10015f10, and
// three model draw functions 0x10015f70 (7744 bytes), 0x10018130 (5888
// bytes), 0x10019830 with the helper 0x10017db0.
//
// Evidence: Register entry 0x10015d38 is called from 0x10015de0.
// 0x10015de0 calls all the draw functions. The pool .data1 0x100640e0 ..
// 0x10064113 is continuous. The two last .CRT$XCU entries (0x10037070,
// 0x10037080, empty, folded to 0x1000f180) are of this file or of the
// files that follow.
//
// Related source: d3d.ren drawmodel_tri.cpp, drawmodel.cpp
//
// Functions (retail address, size, probable name):
//   0x10015d30   176  ? (register entry 0x10015d38)
//   0x10015de0   176  DrawModel (?)
//   0x10015e90   128  ProcessModel (module table)
//   0x10015f10    96  ?
//   0x10015f70  7744  ?
//   0x10017db0   896  ?
//   0x10018130  5888  ?
//   0x10019830   384  ?


// Includes...

