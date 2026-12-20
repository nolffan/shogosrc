// common_draw.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10001000 .. 0x10003ee0: 14 functions, 12000 bytes.
//
// The common frame code (the same layer as d3d.ren common_draw.cpp): the
// dynamic light colour at a point, the fog, the perspective and
// projection setup, the world struct banks, the frame init 0x10001a40
// (calls ReadConsoleVariables), the view setup 0x10002340 and the frustum
// setup 0x10003dc0.
//
// Evidence: Register entry 0x100018d4 is called from 0x10002340. The
// function sizes and the order are those of d3d.ren common_draw.cpp
// (0x1000c8f0 .. 0x1000f6c0). The first .CRT$XCU entry (0x10037010)
// points to the folded empty function 0x1000f180: it is probably the
// (empty) dynamic initializer of this file, as d3d.ren has one
// (0x1000d1c0). The pool .data1 0x10063000 .. 0x100630cf.
//
// Related source: d3d.ren common_draw.cpp; PH common_draw.cpp
//
// Functions (retail address, size, probable name):
//   0x10001000   288  GetDynamicLightColor (?)
//   0x10001120   688  GetFogValue (?)
//   0x100013d0   544  ? (a matrix/vector helper: many callers)
//   0x100015f0   160  SetupPerspectiveMatrix (?)
//   0x10001690   208  SetupSkyStuff (?)
//   0x10001760   368  NodeFilter (?) (callback)
//   0x100018d0    80  SetupProjectionTerms (?) (register entry 0x100018d4)
//   0x10001920   112  FreeWorldBankList (?)
//   0x10001990    48  TermWorldBanks (?)
//   0x100019c0   112  InitWorldBanks (?)
//   0x10001a30    16  ClearWorldBankList (?)
//   0x10001a40  2304  InitFrame
//   0x10002340  6784  InitViewParams
//   0x10003dc0   288  InitFrustum


// Includes...

