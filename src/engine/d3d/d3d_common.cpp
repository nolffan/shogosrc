// d3d_common.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x100104b0 .. 0x10010900: 5 functions, 1104 bytes.
//
// Small Direct3D helpers: 0x100104b0, render-state groups (0x10010660,
// 0x100107a0, 0x10010830), and 0x10010890 (allocates 32-byte vertices).
//
// Evidence: No strings. Between the counter (known end) and the first
// string of d3d_draw. The start of d3d_draw (0x10010900) is not certain:
// these 5 functions can be part of d3d_draw.
//
// Related source: -
//
// Functions (retail address, size, probable name):
//   0x100104b0   432  ?
//   0x10010660   320  render states for one pass (?)
//   0x100107a0   144  render states (?)
//   0x10010830    96  render states (?)
//   0x10010890   112  vertex buffer alloc (?)
