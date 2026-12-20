// soft_model.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x1000e2a0 .. 0x10010ff0: 19 functions, 11600 bytes.
//
// The model light (0x1000ed60 calls GetDynamicLightColor), the transform
// callbacks 0x1000f190 .. 0x1000f390 (register entry 0x1000f39c), the
// model draw 0x1000f770 (5120 bytes), the model queue, and the model
// module functions: preframe 0x10010cc0, term 0x10010db0, init
// 0x10010eb0. The empty function 0x1000f180 is the copy that the linker
// keeps of an empty function (ICF): four .CRT$XCU entries point to it.
// The dynamic initializer 0x10010e90 (.CRT$XCU 0x10037040) is NOT the
// last function: 0x10010eb0 comes after it, as in d3d.ren drawmodel.cpp.
//
// Evidence: The pool is continuous from 0x1000ebe0 to 0x10010eb0 (.data1
// 0x10063e18 .. 0x10063ee4; the constants of 0x1000f190 at 0x10063e34
// follow those of 0x1000ed60 at 0x10063e30): one object. Register entry
// 0x1000f39c is called from 0x1000f770. The module table (.data
// 0x100379f4). The start (0x1000e2a0 or 0x1000e300) is not certain.
//
// Related source: d3d.ren drawmodel.cpp; PH drawmodel.cpp
//
// Functions (retail address, size, probable name):
//   0x1000e2a0    96  ?
//   0x1000e300  2128  ?
//   0x1000eb50    64  ?
//   0x1000eb90    80  ?
//   0x1000ebe0   384  ?
//   0x1000ed60  1056  LightModel (?)
//   0x1000f180    16  empty function (ICF copy; four .CRT$XCU entries)
//   0x1000f190   128  ? (callback)
//   0x1000f210    32  ? (callback)
//   0x1000f230   208  ? (callback)
//   0x1000f300   144  ? (callback)
//   0x1000f390   992  ? (register entry 0x1000f39c)
//   0x1000f770  5120  DrawModelInstance (?)
//   0x10010b70   240  ?
//   0x10010c60    96  ? (the model queue)
//   0x10010cc0   240  ModelPreFrame (module table)
//   0x10010db0   224  TermModels (module table)
//   0x10010e90    32  dynamic initializer
//   0x10010eb0   320  InitModels (module table)


// Includes...

