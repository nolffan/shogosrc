// drawobjects.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10020a00 .. 0x10020d10: 7 functions, 784 bytes.
//
// The object queues and the object module table (.data 0x100419a0, 11 x 5
// functions by object type): the model queue 0x10020a00, 0x10020bd0,
// 0x10020c10, 0x10020cb0, 0x10020cd0.
//
// Evidence: The functions that index the module table. d3d-vtables.csv
// calls 0x10041a24 a vtable: it is this table.
//
// Related source: PH drawobjects.cpp
//
// Functions (retail address, size, probable name):
//   0x10020a00   160  model queue (?)
//   0x10020aa0   192  ?
//   0x10020b60   112  ?
//   0x10020bd0    64  object module: preframe for all types (?)
//   0x10020c10   160  object module call (?)
//   0x10020cb0    32  object module call (?)
//   0x10020cd0    64  object module call (?)
