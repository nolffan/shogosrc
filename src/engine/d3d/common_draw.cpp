// common_draw.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x1000c8f0 .. 0x1000f6c0: 14 functions, 11728 bytes.
//
// Common frame code: model light calc (0x1000c8f0 .. 0x1000cf80), the
// world struct banks (0x1000d130 InitWorldBanks, 0x1000d190
// TermWorldBanks), the frame init 0x1000d230 (calls
// ReadConsoleVariables), the view setup 0x1000daf0 and the perspective
// matrix 0x1000f590.
//
// Evidence: Register entry 0x1000d0e4 is called from 0x1000daf0:
// 0x1000d0e0 .. 0x1000daf0 is one TU. The initializer 0x1000d1c0 is NOT
// the last function (see the contradictions in SPLIT.md). The pool at
// 0x1004a1xx .. 0x1004a23f is in function order.
//
// Related source: PH common_draw.cpp
//
// Functions (retail address, size, probable name):
//   0x1000c8f0   304  ?
//   0x1000ca20   992  ?
//   0x1000ce00   160  ?
//   0x1000cea0   224  ?
//   0x1000cf80   352  ?
//   0x1000d0e0    80  ?
//   0x1000d130    96  InitWorldBanks (?)
//   0x1000d190    48  TermWorldBanks (?)
//   0x1000d1c0    16  dynamic initializer
//   0x1000d1d0    80  ?
//   0x1000d220    16  ?
//   0x1000d230  2240  d3d_InitFrame (?)
//   0x1000daf0  6816  view setup (?)
//   0x1000f590   304  SetupPerspectiveMatrix (?)
