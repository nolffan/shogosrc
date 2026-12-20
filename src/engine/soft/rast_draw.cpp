// rast_draw.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x1000a0b0 .. 0x1000e2a0: 17 functions, 16880 bytes.
//
// The atexit destructors of four function-static objects (0x1000a0b0 ..
// 0x1000a0e0, one of class B, three of class E; .bss 0x1003cd90,
// 0x1003cdd0, 0x1003ce14, 0x1003ce58), a class with EH constructor and
// destructor (0x1000a0f0, 0x1000a170: the class of the global 0x1005be20
// that soft_frame.cpp constructs), the big draw functions 0x1000a2d0
// (7728 bytes, EH, funclets 0x1000c0c3 .. 0x1000c118, handler 0x1000c130)
// and 0x1000c140 (it constructs the function statics), 0x1000c680
// (register entry 0x1000c684) and two helpers.
//
// Evidence: Register entry 0x1000c684 is called from 0x1000a2d0. The
// FuncInfo of 0x1000a2d0 (.data1 0x10063da0) is inside the pool of the
// constants of 0x1000a2d0 and 0x1000c140: one object. The atexit
// destructors are referenced from 0x1000c680. The start is not certain
// (0x1000a0b0: the statics belong to this file).
//
// Related source: Blood II SOFT.REN
//
// Functions (retail address, size, probable name):
//   0x1000a0b0    16  atexit destructor (static B, .bss 0x1003cd90)
//   0x1000a0c0    16  atexit destructor (static E, .bss 0x1003cdd0)
//   0x1000a0d0    16  atexit destructor (static E, .bss 0x1003ce14)
//   0x1000a0e0    16  atexit destructor (static E, .bss 0x1003ce58)
//   0x1000a0f0   112  constructor of the class of .bss 0x1005be20 (EH)
//   0x1000a160    16  EH handler of 0x1000a0f0
//   0x1000a170   128  destructor of that class (EH)
//   0x1000a1f0    16  EH handler of 0x1000a170
//   0x1000a200    48  ?
//   0x1000a230    96  ?
//   0x1000a290    64  ?
//   0x1000a2d0  7776  ? (EH; funclets 0x1000c0c3 .. 0x1000c118)
//   0x1000c130    16  EH handler of 0x1000a2d0
//   0x1000c140  1344  ? (makes the function statics)
//   0x1000c680  6608  ? (register entry 0x1000c684)
//   0x1000e050   128  ?
//   0x1000e0d0   464  ?


// Includes...

