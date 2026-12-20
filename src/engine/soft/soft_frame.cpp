// soft_frame.cpp -- STAND-IN: nothing written yet.
//
// soft.ren 0x10014f50 .. 0x10015d30: 8 functions, 3552 bytes.
//
// Two callbacks (0x10014f50 and 0x10015050: the poly draw functions that
// the sprite, poly grid and world model code give by address),
// 0x10015a80, the frame draw 0x10015ac0 (called by RenderScene; EH,
// funclet 0x10015cad, handler 0x10015cc0) and the dynamic initializer
// 0x10015cd0 (.CRT$XCU 0x10037060; it constructs the globals .bss
// 0x1005be68 and 0x1005be20 and registers the atexit destructors
// 0x10015d10, 0x10015d20).
//
// Evidence: The atexit destructors end the file at 0x10015d30 (the stack
// entry of 0x10015d38 is at 0x10015d30). The start is not certain
// (0x10014f50 can be the last function of soft_context.cpp).
//
// Related source: d3d.ren d3d_draw.cpp
//
// Functions (retail address, size, probable name):
//   0x10014f50   256  ? (callback)
//   0x10015050  2608  ? (callback)
//   0x10015a80    64  ?
//   0x10015ac0   512  ? (the frame draw; EH, funclet 0x10015cad)
//   0x10015cc0    16  EH handler of 0x10015ac0
//   0x10015cd0    64  dynamic initializer
//   0x10015d10    16  atexit destructor (.bss 0x1005be68)
//   0x10015d20    16  atexit destructor (.bss 0x1005be20)


// Includes...

