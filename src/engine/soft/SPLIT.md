# soft.ren: the module map and the work split

This file divides the application code of soft.ren (0x10001000 ..
0x100284b0, 161968 bytes) into source files and into three ranges for
parallel work. Each source file in this directory starts with a comment
that gives its range, its functions, the evidence and the related source.
The file names that are not in d3d.ren are ours (soft_*.cpp, rast_*.cpp).

## 1. Facts about the image

- Compiler: Intel C/C++ 3.0 (build 98309), `/O2`, with the VC5 SP3
  headers and `-Qvc5` (build/icl30.cfg). Linker: VC5 (5.10).
- The code is byte-identical to the SOFT.REN of Blood II.
- There are 270 function starts in the application code. This number
  includes the EH handler thunks and the atexit destructors. The list of
  the survey (soft-functions.csv) has errors: see section 5.
- The libraries follow the application code: 0x100284b0 the DDRAW
  thunks, 0x100284c0 StdLith struct_bank (VC5,
  src/lithshared/StdLith), 0x10028630 Intel's libm (floor, ceil, modf,
  sin, cos), 0x10028810 LIBCMT.
- There is no MASM object. The CONST section (0x10065000, 0x16 bytes: a
  TBYTE 2*pi) belongs to the sin and cos of libm. The .data1 section has
  the constant pools and the strings of icl.
- Exports (soft.def): the DLL name is "Soft.ren"; FreeModeList @1,
  GetSupportedModes @2, RenderDLLSetup @3 (alphabetical order).
  Imports: DDRAW (DirectDrawEnumerateA, DirectDrawCreate), KERNEL32,
  USER32. No WINMM.
- Resources (soft.rc): one string table, string 5 = "LithTech Software
  Renderer" (RDLL_DESCRIPTION_STRINGID).
- The linker folds identical functions (ICF). Four of the eight
  .CRT$XCU entries (0x10037010 .. 0x10037080) point to one empty
  function 0x1000f180. The other four are the initializers 0x10005940,
  0x10010e90, 0x10014ef0, 0x10015cd0. A second empty function
  (0x10027c00) is RenderStruct 0x94 and 0xc0. GetInfoFlags (0x100142a0)
  is also 0xbc, wt_ReturnTrue (0x10027c10) is also 0x68.
- The object module table (.data 0x100379e0, 11 entries of Init, Term,
  0, PreFrame, Process) gives the module functions of each object type.
  The console variable table is .data 0x10037184 (95 entries of 0x14
  bytes); the values are .data 0x100370f0 .. 0x10037180.

## 2. icl 3.0 rules that help to find the files

Tests with icl 3.0 `/O2` (out/engine/survey-ren/t/softlead/) show these
rules. Rules 1, 3 and 6 of d3d.ren (icl 2.4) are also true here.

1. Each function is in its own COMDAT .text section (16-byte aligned,
   lea fill), in source order.
2. The float constants of an object are in ONE .data1 pool (16-byte
   aligned, its size padded to 16). The entries are in function order.
   icl 3.0 does NOT merge equal constants: each use gets a new entry,
   also a constant that becomes an immediate. Thus: if the first
   constant of a function is in the 16-byte block of the last constant
   of the function before it, the two functions are in one object.
   This test is definitive.
3. The EH FuncInfo (magic 0x19930520) of a function is inside the pool,
   at the position of the function. The EH handler thunk
   (`mov eax,FuncInfo; jmp __CxxFrameHandler`) comes after the funclets
   of the function.
4. The strings are COMDAT .data1 sections after the pool of the object.
5. `.bss` is one section for each object (16-byte aligned): the statics
   first, in the reverse order of definition, then the globals in the
   reverse order. The common symbols (globals of a file that has no
   initialized data) come after the .bss of all the objects.
6. Vtables are COMDAT .data sections (16-byte aligned) at the end of the
   .data of the object.
7. The dynamic initializer (`___sti__<file>`) normally comes after all
   the functions, then its atexit destructors. The atexit destructor of a
   function-local static comes right after its function. But a function
   can follow the initializer (InitModels 0x10010eb0, as in d3d.ren
   drawmodel.cpp): an initializer is not always the end of a file.
8. Without `/Qip` the COMDAT class members (scalar deleting destructor,
   constructor, destructor) come at the END of the object. With `/Qip`
   they come FIRST, in source order (where the class is defined), and
   the static helpers are inline. rast_spans1.cpp, rast_spans2.cpp,
   tagnodes.cpp and soft_context.cpp start with class members: they are
   probably `/Qip` (not proven yet).
9. A structure copy of 6 DWORDs is 6 mov pairs without a stack slot.
   `memcpy` of the same size gives the same pairs and a stack slot for
   the call that icl removed (Unknown58 0x10014350).
10. icl 3.0 gives a stack entry to some `thiscall` members
    (CBaseCounter::CountTicks 0x10004e80) that our build does not give
    (the source form is not known; d3d.ren has the same difference).

## 3. The module map

"Proof" gives the strongest evidence for each file. "Start" and "end" are
not certain when the comment of the file says so.

| Range | File | Fns | What it does | Proof |
|---|---|---|---|---|
| 0x10001000 .. 0x10003ee0 | common_draw.cpp | 14 | the common frame code | register entry 0x100018d4; d3d.ren order and sizes |
| 0x10003ee0 .. 0x10004b40 | common_init.cpp | 11 | the DLL interface (exports, Init, Term) | strings; exports; written functions identical |
| 0x10004b40 .. 0x10004d90 | common_stuff.cpp | 6 | memory, debug output and the console variables | strings, cvar table; written functions identical |
| 0x10004d90 .. 0x10004e10 | conparse.cpp | 2 | string and bit helpers | d3d.ren pair; CountBits identical |
| 0x10004e10 .. 0x10004eb0 | counter.cpp | 4 | QueryPerformanceCounter counters | register entry 0x10004e84; identical |
| 0x10004eb0 .. 0x100059e0 | soft_surface.cpp | 13 | 2D surfaces and the screen | RenderStruct slots; register entry 0x10005214; initializer |
| 0x100059e0 .. 0x10005e50 | drawlight.cpp | 2 | light objects | module table (OT_LIGHT); own EH FuncInfo |
| 0x10005e50 .. 0x100074a0 | drawsky.cpp | 5 | the sky portals and the sky | d3d.ren sizes; .bss used only here |
| 0x100074a0 .. 0x10007730 | gdenum.cpp | 3 | DirectDraw device enumeration | strings; register entry 0x100074ac |
| 0x10007730 .. 0x10008080 | rast_spans1.cpp | 16 | rasterizer helper classes, set 1 (name not known) | vtables 0x10037900 .. 0x10037920; /Qip class order |
| 0x10008080 .. 0x100096a0 | modelanim.cpp | 7 | the model node transforms | d3d.ren sizes |
| 0x100096a0 .. 0x1000a0b0 | rast_spans2.cpp | 14 | rasterizer helper classes, set 2 (name not known) | vtables 0x10037940 .. 0x10037960; same form as set 1 |
| 0x1000a0b0 .. 0x1000e2a0 | rast_draw.cpp | 17 | the polygon rasterizer (name not known) | one pool with the FuncInfo of 0x1000a2d0; register entry 0x1000c684 |
| 0x1000e2a0 .. 0x10010ff0 | soft_model.cpp | 19 | the model draw and the model light | one pool 0x1000ebe0 .. 0x10010eb0; module table |
| 0x10010ff0 .. 0x10013620 | tagnodes.cpp | 17 | the visibility pass and the world draw (name not certain) | vtables 0x10037980, 0x10037990; register entries |
| 0x10013620 .. 0x10014f50 | soft_context.cpp | 25 | the 3D state, the contexts and the dynamic lights (name not known) | vtable 0x100379a0 first; register entries; slots; atexit thunks at the end |
| 0x10014f50 .. 0x10015d30 | soft_frame.cpp | 8 | the frame draw (name not known) | initializer and atexit thunks at the end |
| 0x10015d30 .. 0x10015f70 | drawmodel.cpp | 4 | the model setup and queue (/Qip) | register entry 0x10015d38 |
| 0x10015f70 .. 0x100199b0 | drawmodel_tri.cpp | 4 | the model triangles and the clipper (no /Qip) | the second half of the old drawmodel.cpp; .bss 0x1005becc .. 0x1005bedf |
| 0x100199b0 .. 0x10019a80 | drawobjects.cpp | 4 | the object module table | module table; d3d.ren sizes |
| 0x10019a80 .. 0x1001ac30 | drawparticles.cpp | 5 | particle systems | module table (OT_PARTICLESYSTEM) |
| 0x1001ac30 .. 0x1001d770 | drawpolygrid.cpp | 15 | poly grids | module table; register entries; one pool |
| 0x1001d770 .. 0x1001dbf0 | drawskyobjects.cpp | 2 | the sky objects | .data 0x10037ab0; caller DrawSky |
| 0x1001dbf0 .. 0x10021a20 | drawsprite.cpp | 9 | sprites | module table (OT_SPRITE); d3d.ren order |
| 0x10021a20 .. 0x10023ea0 | drawworldmodel.cpp | 8 | world models | module table; register entries |
| 0x10023ea0 .. 0x10024840 | soft_display.cpp | 7 | the display mode and RenderScene (name not known) | strings end the pool; RenderScene, Clear |
| 0x10024840 .. 0x10024f20 | soft_clip.cpp | 4 | the portal and view clipping (name not known) | new pool 0x100644f0; register entry 0x10024aa8 |
| 0x10024f20 .. 0x10025f20 | soft_texture.cpp | 12 | textures and palette lookups | texture slots; register entry 0x100255c4; string |
| 0x10025f20 .. 0x10027b90 | soft_dither.cpp | 8 | the dither and palette tables (name not known) | vtables 0x10037b90, 0x10037ba0; dither strings |
| 0x10027b90 .. 0x100284b0 | worldtree.cpp | 5 | the world tree walk | d3d.ren sizes; 3 of 5 identical |

The .data order agrees with this map: the vtables of rast_spans1.cpp
(0x10037900 .. 0x10037920), the .data of modelanim.cpp (0x10037930),
the vtables of rast_spans2.cpp (0x10037940 .. 0x10037960), the .data of
soft_model.cpp (0x10037970), the vtables of tagnodes.cpp and
soft_context.cpp (0x10037980 .. 0x100379a0), the module table
(0x100379e0), drawskyobjects.cpp (0x10037ab0), drawsprite.cpp
(0x10037ad0), soft_texture.cpp (0x10037af0 .. 0x10037b20) and
soft_dither.cpp (0x10037b30 .. 0x10037ba0).

## 4. The work split

Do the ranges in parallel. The shared headers are ready: renderstruct.h
(the soft.ren slots), common_stuff.h, counter.h. Each agent adds to
common_stuff.h only (do not change what is there). The link stubs at the
end of some files (marked "Link stubs (not retail code)") keep
RenderDLLSetup linking: remove each stub when its function is written.

### Range A: 0x10001000 .. 0x1000e2a0 (13 files, 114 functions, 53920 bytes)

- Files: common_draw.cpp, common_init.cpp, common_stuff.cpp,
  conparse.cpp, counter.cpp, soft_surface.cpp, drawlight.cpp,
  drawsky.cpp, gdenum.cpp, rast_spans1.cpp, modelanim.cpp,
  rast_spans2.cpp, rast_draw.cpp.
- What they do: the frame and view setup, Init and Term, the console
  variables, the 2D surfaces and the screen, the sky, the device list,
  the model node transforms and the polygon rasterizer with its helper
  classes.
- Work: common_draw.cpp, common_init.cpp, common_stuff.cpp,
  drawsky.cpp, gdenum.cpp and modelanim.cpp have d3d.ren source to start
  from. rast_draw.cpp (0x1000a2d0: 7728 bytes, EH) and the classes are
  new code.
- Written: see section 6.

### Range B: 0x1000e2a0 .. 0x1001ac30 (7 files, 86 functions, 51600 bytes)

- Files: soft_model.cpp, tagnodes.cpp, soft_context.cpp, soft_frame.cpp,
  drawmodel.cpp, drawobjects.cpp, drawparticles.cpp.
- What they do: the model light and draw, the visibility pass and the
  world draw, the 3D state and the contexts, the dynamic lights, the
  frame draw, the model triangles, the object module table and the
  particles.
- Work: large float functions (0x1000f770 5120 bytes, 0x100114a0 5520,
  0x10015f70 7744, 0x10018130 5888).
- Links: soft_frame.cpp constructs an object of the class of
  rast_draw.cpp (0x1000a0f0, range A). soft_context.cpp constructs two
  objects of the classes of soft_dither.cpp (range C). Put these classes
  in a header first.

### Range C: 0x1001ac30 .. 0x100284b0 (9 files, 70 functions, 55424 bytes)

- Files: drawpolygrid.cpp, drawskyobjects.cpp, drawsprite.cpp,
  drawworldmodel.cpp, soft_display.cpp, soft_clip.cpp, soft_texture.cpp,
  soft_dither.cpp, worldtree.cpp.
- What they do: poly grids, sky objects, sprites, world models, the
  display mode and RenderScene, the clipping, textures and palette
  lookups, the dither tables and the world tree walk.
- Work: the sprite draw 0x1001f540 (8976 bytes) and the poly grid draw
  0x1001b240 (8896 bytes) are the largest functions.

## 5. Notes and open questions

- The survey list (soft-functions.csv) gives 24 register entries as
  function starts. The true start is the stack entry, 4 bytes before (for
  example 0x100018d4 -> 0x100018d0, 0x10004e84 -> 0x10004e80). It counts
  15 EH funclets as functions (0x10005de9, 0x1000780d, 0x10007898,
  0x10007bfd, 0x10007c88, 0x10009ced, 0x10009d78, 0x1000a14a, 0x1000a1d5,
  0x1000c0c3, 0x1000c100, 0x1000c10c, 0x1000c118, 0x10013786,
  0x10015cad) and 6 labels inside functions (0x100040c7, 0x10007607,
  0x10008d77, 0x10012944, 0x10020600, 0x10020bb9). It does not have the
  callbacks and atexit destructors 0x10007630, 0x1000a0b0 .. 0x1000a0e0,
  0x1000f190, 0x1000f230, 0x1000f300, 0x10014f30, 0x10014f40, 0x10015d10,
  0x10015d20. The "unreferenced" functions are callbacks, vtable members,
  module table entries and initializers.
- The .data1 groups of the survey are too many: icl 3.0 does not merge
  equal constants, so one object has many entries for one value.
- The boundaries that are not certain: 0x10008080 (modelanim.cpp or
  rast_spans1.cpp), 0x1000a0b0 (the statics of rast_draw.cpp),
  0x1000e2a0, 0x10013620, 0x10014f50, 0x10024f20, 0x10025f20. Use the
  pool rule (section 2, rule 2) to decide.
- 0x1000f180 (1 byte, empty) and 0x10027c00 (empty) are two copies of an
  empty function. ICF did not fold them: perhaps one is a static
  initializer of a different COMDAT selection.
- The `/Qip` files (rule 8) are not proven. Test them when the classes
  are written: the dsp can set `# ADD CPP /Qip` for each file.

## 6. Written functions (the toolchain proof)

These are identical to retail (fndiff, the tree build `build/one.sh`):

| File | Functions |
|---|---|
| common_stuff.cpp | dalloc, dalloc_z, dfree, AddDebugMessage |
| conparse.cpp | CountBits (int counters) |
| counter.cpp | cnt_StartCounter, cnt_EndCounter, CBaseCounter::CBaseCounter |
| common_init.cpp | soft_FreeDeviceList, soft_IsNullRender, soft_GetHook, FreeModeList, RenderDLLSetup |
| soft_surface.cpp | soft_DeleteSurface, soft_GetSurfaceInfo, soft_LockSurface, soft_UnlockSurface, soft_GetScreenFormat |
| soft_context.cpp | soft_DeleteContext, soft_GetInfoFlags, soft_Start3D, soft_End3D, soft_IsIn3D, soft_StartOptimized2D, soft_EndOptimized2D, soft_IsInOptimized2D, Unknown58 |
| worldtree.cpp | wt_AddNodeObjects, soft_DoNothing, wt_ReturnTrue |

NEAR (see the comments): MyStrUpr (one lea encoding),
CBaseCounter::CountTicks (no stack entry), wt_FindObjectsInVisibleArea
(1248 vs 1280 bytes), wt_RecurseTree (896 vs 912 bytes). Not written
yet: AddConsoleVariables, ReadConsoleVariables (link stubs).

## 7. Data layout notes (integration)

- The `.bss` of each object is 16-byte aligned and its size is padded to
  16 bytes. The render state flags (0x1003b9b0 .. 0x1003b9f3) are thus in
  common_stuff.cpp, not in common_init.cpp.
- Objects with a dynamic initializer and without `/Qip` get a `___link`
  record (16 bytes) in `.data`. Retail has none, so drawsky.cpp and
  soft_frame.cpp have `/Qip`.
- Unused initialized blocks: common_draw.cpp 0x100370c0 (32 bytes),
  modelanim.cpp 0x10037930 (8 bytes), soft_frame.cpp 0x100379b0
  (44 bytes); unused .bss: soft_surface.cpp 0x1003bb84 (12 bytes).
- Open: the common symbols (worldtree.cpp 0x10061564 .. 0x1006156f,
  tagnodes.cpp 0x10061570). icl 3.0 C++ gives .bss, not COMMON, for
  every form that we tried. The .bss of modelanim.cpp (a static array at
  0x1003cd50 and 0x20 bytes before 0x1003ccd0) is not the same.
