// gdenum.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x100074a0 .. 0x10007730: 3 functions, 656 bytes.
//
// The enumeration callbacks and EnumDevices ("DDRAW.DLL",
// "DirectDrawEnumerateExA").
//
// Evidence: Register entry 0x100074ac is called from 0x10007630. The
// strings .data1 0x10063990 .. 0x10063a70. 0x10007607 (a row of the csv)
// is a block of 0x100074a0.
//
// Related source: d3d.ren gdenum.cpp; PH gdenum.cpp
//
// Functions (retail address, size, probable name):
//   0x100074a0   400  EnumDDrawCallback (register entry 0x100074ac)
//   0x10007630    48  EnumDDrawCallbackEx
//   0x10007660   208  EnumDevices


// Includes...

