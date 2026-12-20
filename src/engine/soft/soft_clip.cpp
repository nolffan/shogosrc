// soft_clip.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10024840 .. 0x10024f20: 4 functions, 1760 bytes.
//
// A callback 0x10024840, the recursive function 0x10024aa0 (register
// entry 0x10024aa8, also from 0x10024c00) with 0x10024980, and 0x10024c00
// (called from the frame draw; it calls the sky portal code).
//
// Evidence: The pool starts at .data1 0x100644f0 after the strings of
// soft_display.cpp. Register entry 0x10024aa8. The end (0x10024f20) is
// not certain: the pool is continuous to 0x10064523.
//
// Related source: Blood II SOFT.REN
//
// Functions (retail address, size, probable name):
//   0x10024840   320  ? (callback)
//   0x10024980   288  ?
//   0x10024aa0   352  ? (register entry 0x10024aa8; recursive)
//   0x10024c00   800  ?


// Includes...

