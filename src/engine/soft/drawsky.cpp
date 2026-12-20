// drawsky.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10005e50 .. 0x100074a0: 5 functions, 5712 bytes.
//
// A COMDAT member (0x10005e50: "mov eax,ecx; ret 4", the first object
// that uses it), the sky portal list (.bss 0x1003cc5c, a DLink head), the
// sky portal box, DrawSky (calls the view setup 0x10002340) and the list
// init.
//
// Evidence: The function sizes are those of d3d.ren drawsky.cpp:
// AddSkyPortal 112, DrawSky 464, InitSkyPortals 16. The .bss 0x1003cc5c
// .. 0x1003cc63 is used only here. DrawSky uses the cvar DrawSky.
//
// Related source: d3d.ren drawsky.cpp; PH d3d_drawsky.cpp, d3d_portal.cpp
//
// Functions (retail address, size, probable name):
//   0x10005e50    16  COMDAT member (mov eax,ecx; ret 4)
//   0x10005e60   112  AddSkyPortal
//   0x10005ed0  5104  GetSkyPortalBox (?)
//   0x100072c0   464  DrawSky
//   0x10007490    16  InitSkyPortals


// Includes...

