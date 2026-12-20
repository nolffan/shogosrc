// modelanim.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10008080 .. 0x100096a0: 7 functions, 5664 bytes.
//
// A COMDAT member (0x10008080: "mov eax,ecx; ret"; its user is
// 0x1000ebe0), the node transform recursion 0x100084e0 (with the
// quaternion to matrix 0x100083e0), the model transform setup 0x10008920
// (called from the model draw 0x1000f770) and the vertex animation
// 0x10009410.
//
// Evidence: The function sizes are those of d3d.ren modelanim.cpp:
// quat_ConvertToMatrix 256, d3d_TransformNode 1120 (here 1088),
// d3d_SetupModelTransforms 2832 (here 2800), d3d_SetupNodeTransforms 400.
// The start (0x10008080 or 0x10008090) and the end (0x100095a0 or
// 0x100096a0) are not certain. The .bss 0x1003ccd0 .. 0x1003cd5f.
//
// Related source: d3d.ren modelanim.cpp; PH modelanim.cpp
//
// Functions (retail address, size, probable name):
//   0x10008080    16  COMDAT member (mov eax,ecx; ret)
//   0x10008090   848  ?
//   0x100083e0   256  quat_ConvertToMatrix (?)
//   0x100084e0  1088  TransformNode (?) (recursive)
//   0x10008920  2800  SetupModelTransforms (?)
//   0x10009410   400  SetupNodeTransforms (?)
//   0x100095a0   256  ?


// Includes...

