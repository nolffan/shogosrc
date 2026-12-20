// drawpsys_tri.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10007a00 .. 0x10009390: 8 functions, 6544 bytes.
//
// Dynamic lights and light lists for the model vertices (0x10007c60,
// 0x10007d10, 0x10007dc0 times with the counters and calls the line
// intersect 0x1002a0a0, 0x10008ce0).
//
// Evidence: A new .data1 pool. The dynamic initializer 0x10009380 (only
// ret) is the last function: icl puts the initializer after the functions
// of its file.
//
// Related source: PH drawlight.cpp, lmdynamic.cpp (names only)
//
// Functions (retail address, size, probable name):
//   0x10007a00    32  ?
//   0x10007a20   256  ?
//   0x10007b20   320  ?
//   0x10007c60   176  ?
//   0x10007d10   176  ?
//   0x10007dc0  3872  ?
//   0x10008ce0  1696  ?
//   0x10009380    16  dynamic initializer (only ret)
