// drawparticles.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10021860 .. 0x10021c30: 10 functions, 976 bytes.
//
// Particle systems (the module table type 6: 0x10021860, 0x100218e0), the
// initializer 0x10021a80 of a CMoArray at 0x100466c0 and its destructor,
// the CMoArray members, and Mat_Identity.
//
// Evidence: The initializer ends the file's functions; the CMoArray
// members are COMDAT functions after it. 0x10021c30 is the polygrid
// module (next file).
//
// Related source: PH drawparticles.cpp
//
// Functions (retail address, size, probable name):
//   0x10021860   128  ?
//   0x100218e0   336  ?
//   0x10021a30    80  ?
//   0x10021a80    80  dynamic initializer: CMoArray<WORD> at 0x100466c0, cache 5
//   0x10021ad0    32  atexit destructor of 0x100466c0
//   0x10021af0    32  CMoArray<WORD>::_AllocateTArray (COMDAT)
//   0x10021b10    48  CMoArray::Term part (COMDAT, shared by ICF)
//   0x10021b40   112  CMoArray::SetSize (COMDAT)
//   0x10021bb0    64  CMoArray::Init (COMDAT)
//   0x10021bf0    64  Mat_Identity (inline, out of line)
