// soft_dither.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10025f20 .. 0x10027b90: 8 functions, 7280 bytes.
//
// A callback 0x10025f20 (given by drawsprite.cpp), two classes with
// vtables (.data 0x10037b90: 0x10026820 .. 0x10026b60; .data 0x10037ba0:
// 0x10026b70 .. 0x10026ea0; their global objects are .bss 0x1005bdf0 and
// 0x1005bde0) and the dither table builder 0x10026eb0 (the 4x4 pattern
// strings .data1 0x10064570 .. 0x10064670).
//
// Evidence: The pool .data1 0x10064560 .. 0x1006456f, then the strings.
// .data 0x10037b30 .. 0x10037baf. The start (0x10025f20) is not certain:
// 0x10025f20 can be the last function of soft_texture.cpp.
//
// Related source: Blood II SOFT.REN
//
// Functions (retail address, size, probable name):
//   0x10025f20  2304  ? (callback)
//   0x10026820    48  P1::`scalar deleting destructor' (vtable .data 0x10037b90)
//   0x10026850   784  P1::P1
//   0x10026b60    16  P1::~P1
//   0x10026b70    48  P2::`scalar deleting destructor' (vtable .data 0x10037ba0)
//   0x10026ba0   768  P2::P2
//   0x10026ea0    16  P2::~P2
//   0x10026eb0  3296  ? (the dither table)


// Includes...

