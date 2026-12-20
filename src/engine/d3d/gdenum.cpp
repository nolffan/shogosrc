// gdenum.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10029e50 .. 0x1002a0a0: 3 functions, 592 bytes.
//
// DirectDraw device enumeration: the callback 0x10029e50 and 0x1002a000
// (fills the device list at .data 0x100410f0).
//
// Evidence: Register entry 0x10029e5c. GetSupportedModes and Init call
// 0x1002a000.
//
// Related source: PH gdenum.cpp
//
// Functions (retail address, size, probable name):
//   0x10029e50   368  DirectDraw enumeration callback (?)
//   0x10029fc0    64  ?
//   0x1002a000   160  enumerate DirectDraw devices (?)
