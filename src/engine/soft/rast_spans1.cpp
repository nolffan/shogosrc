// rast_spans1.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10007730 .. 0x10008080: 16 functions, 2384 bytes.
//
// Three small classes with a virtual destructor (A: vtable .data
// 0x10037900; B derived from A: 0x10037910; C derived from A:
// 0x10037920), each as scalar deleting destructor, constructor,
// destructor; the B and C members have EH frames. Between them two
// functions that the rasterizer calls (0x100078c0 from 0x1000c140;
// 0x10007d30 from 0x1000a2d0).
//
// Evidence: The vtables .data 0x10037900 .. 0x1003792f. The order (class,
// class, function, class, function) is the /Qip order of a .cpp file that
// defines its classes (see SPLIT.md). Register entry 0x10007cb4 is called
// from 0x10007d30. rast_spans2.cpp has the same form.
//
// Related source: Blood II SOFT.REN (the same code); none in NOLF/AVP2
//
// Functions (retail address, size, probable name):
//   0x10007730    48  A::`scalar deleting destructor'
//   0x10007760    16  A::A
//   0x10007770    16  A::~A
//   0x10007780    48  B::`scalar deleting destructor'
//   0x100077b0   112  B::B (EH)
//   0x10007820    16  EH handler of 0x100077b0
//   0x10007830   128  B::~B (EH)
//   0x100078b0    16  EH handler of 0x10007830
//   0x100078c0   688  ?
//   0x10007b70    48  C::`scalar deleting destructor'
//   0x10007ba0   112  C::C (EH)
//   0x10007c10    16  EH handler of 0x10007ba0
//   0x10007c20   128  C::~C (EH)
//   0x10007ca0    16  EH handler of 0x10007c20
//   0x10007cb0   128  ? (static, register entry 0x10007cb4)
//   0x10007d30   848  ?


// Includes...

