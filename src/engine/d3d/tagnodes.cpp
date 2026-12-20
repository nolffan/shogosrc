// tagnodes.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10031a70 .. 0x10032fa0: 14 functions, 5424 bytes.
//
// The visibility pass over the world nodes: 0x10031a70 (calls the object
// module table), 0x10031b00, 0x10031b80, 0x10031e00, 0x10032300,
// 0x10032900 (sets up the tree walk of worldtree.cpp with callbacks),
// 0x10032d00; the initializer 0x10032d40 of a CMoArray at 0x10047fd4
// (cache 500), its atexit destructor 0x10032d90 and the CMoArray members
// 0x10032db0 .. 0x10032f60 (COMDAT functions).
//
// Evidence: Register entries 0x10031e04 and 0x10032304: 0x10031e00 ..
// 0x10032900 is one TU. The initializer and then the COMDAT template
// members end the object.
//
// Related source: PH tagnodes.cpp
//
// Functions (retail address, size, probable name):
//   0x10031a70   144  ?
//   0x10031b00   128  ?
//   0x10031b80   640  ?
//   0x10031e00  1280  ?
//   0x10032300  1536  ?
//   0x10032900  1024  ?
//   0x10032d00    64  ?
//   0x10032d40    80  dynamic initializer: CMoArray at 0x10047fd4, cache 500
//   0x10032d90    32  atexit destructor of 0x10047fd4
//   0x10032db0    32  CMoArray<DWORD>::_AllocateTArray (COMDAT)
//   0x10032dd0    32  CMoArray::SetCacheSize (COMDAT)
//   0x10032df0   112  CMoArray::SetSize (COMDAT)
//   0x10032e60   256  CMoArray::Append/Insert (COMDAT)
//   0x10032f60    64  CMoArray::Init (COMDAT)
