// drawworldmodel.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10021a20 .. 0x10023ea0: 8 functions, 9344 bytes.
//
// The world model process function of the module table (0x10021a20; also
// OT_CONTAINER), the world model draw 0x10021a80 and its helpers
// (0x100227b0, 0x10022820, 0x10022a10, 0x10023e70).
//
// Evidence: Register entries 0x100227b8 and 0x1002282c are called from
// 0x10022a10; 0x10022a1c from 0x10023e70. .bss 0x1005c1f0 .. 0x1005c1f7
// is used by 0x10021a20 .. 0x100227a0.
//
// Related source: d3d.ren drawworldmodel.cpp; PH drawworldmodel.cpp
//
// Functions (retail address, size, probable name):
//   0x10021a20    96  ProcessWorldModel (module table)
//   0x10021a80  3264  DrawWorldModels (?)
//   0x10022740    96  ?
//   0x100227a0    16  ?
//   0x100227b0   112  ? (register entry 0x100227b8)
//   0x10022820   496  ? (register entry 0x1002282c)
//   0x10022a10  5216  ? (register entry 0x10022a1c)
//   0x10023e70    48  ?


// Includes...

