// drawmodel_tri.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10001000 .. 0x10007a00: 17 functions, 27136 bytes.
//
// Draws the model triangles: the big triangle setup and draw functions,
// and six near-plane/side clippers (0x10005f20 .. 0x10006d10) that 17
// functions use. 0x10001000 and 0x10001020 are small thiscall helpers
// that the draw code passes as callbacks.
//
// Evidence: One TU (the register entry 0x10001034 is called from all over
// the range; the .data1 pool 0x1004a000 is in function order). It ends
// with 0x10007530 (releases a COM object) and 0x10007560.
//
// Related source: PH d3d_modelvb.cpp, drawmodel_clip.cpp
//
// Functions (retail address, size, probable name):
//   0x10001000    32  ?
//   0x10001020    16  ?
//   0x10001030    64  ?
//   0x10001070   336  ?
//   0x100011c0  6816  ?
//   0x10002c60  6288  ?
//   0x100044f0  2112  ?
//   0x10004d30  4592  ?
//   0x10005f20   720  ?
//   0x100061f0   720  ?
//   0x100064c0   704  ?
//   0x10006780   704  ?
//   0x10006a40   720  ?
//   0x10006d10   720  ?
//   0x10006fe0  1360  ?
//   0x10007530    48  ?
//   0x10007560  1184  ?
