// drawsprite.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x1001dbf0 .. 0x10021a20: 9 functions, 15920 bytes.
//
// Three helpers of 0x1001de80, the rotatable sprite draw (?) 0x1001de80,
// the sprite draw 0x1001f540 (8976 bytes; the csv row 0x10020600 is a
// block inside it), and the module table functions (preframe 0x10021850,
// process 0x10021880) and the two sprite queue draws.
//
// Evidence: The module table (OT_SPRITE). The cvars DrawSprites and
// DrawFlat. The order is that of d3d.ren drawsprite.cpp.
//
// Related source: d3d.ren drawsprite.cpp; PH drawsprite.cpp
//
// Functions (retail address, size, probable name):
//   0x1001dbf0    96  ?
//   0x1001dc50    64  ?
//   0x1001dc90   496  ?
//   0x1001de80  5824  DrawRotatableSprite (?)
//   0x1001f540  8976  DrawSprite (?)
//   0x10021850    48  SpritePreFrame (module table)
//   0x10021880   128  ProcessSprite (module table)
//   0x10021900   144  DrawSprites (?)
//   0x10021990   144  ?


// Includes...

