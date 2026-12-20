// tagnodes.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10010ff0 .. 0x10013620: 17 functions, 9776 bytes.
//
// Two classes with vtables (.data 0x10037980: 0x10010ff0 .. 0x10011060;
// .data 0x10037990: 0x10011310, 0x100113c0), the leaf and node functions,
// the world draw 0x100114a0 (5520 bytes; register entries 0x10012b34,
// 0x10012f64 are its helpers) and the poly helpers 0x10012a30, 0x10012aa0
// (also called from drawsprite.cpp and drawworldmodel.cpp).
//
// Evidence: Register entries 0x10011064 (from 0x10010ff0, 0x10011040),
// 0x100113c4 (from 0x10011310), 0x10012b34 and 0x10012f64 (from
// 0x100114a0). The pool .data1 0x10063f40 .. 0x10063f67 is continuous for
// 0x100114a0 .. 0x10012f60. The sizes of 0x10011080 (592), 0x10012b30
// (1072) and 0x10012f60 (1584) are near those of d3d.ren tagnodes.cpp
// (ProcessLeafCB 640, TagAndDrawWorld 1024, DrawNodes 1536). The end
// (0x10013620) is not certain.
//
// Related source: d3d.ren tagnodes.cpp; PH tagnodes.cpp
//
// Functions (retail address, size, probable name):
//   0x10010ff0    64  G1::`scalar deleting destructor' (vtable .data 0x10037980)
//   0x10011030    16  G1 member
//   0x10011040    32  G1 member
//   0x10011060    32  ? (register entry 0x10011064)
//   0x10011080   592  ?
//   0x100112d0    64  ?
//   0x10011310    64  G2::`scalar deleting destructor' (vtable .data 0x10037990)
//   0x10011350   112  ?
//   0x100113c0   144  ? (register entry 0x100113c4)
//   0x10011450    80  ?
//   0x100114a0  5520  ? (the world draw)
//   0x10012a30   112  ?
//   0x10012aa0   144  ?
//   0x10012b30  1072  ? (register entry 0x10012b34)
//   0x10012f60  1584  ? (register entry 0x10012f64)
//   0x10013590   112  ?
//   0x10013600    32  ?


// Includes...

