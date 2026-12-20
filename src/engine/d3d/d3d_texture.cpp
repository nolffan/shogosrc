// d3d_texture.cpp -- STAND-IN: nothing written yet.
//
// d3d.ren 0x10016be0 .. 0x1001a180: 31 functions, 13728 bytes.
//
// Pixel formats and textures: the DDPIXELFORMAT print, the format
// selection, texture upload, BindTexture, UnbindTexture, ReleaseTexture,
// SetMasterTexture, 0x10019c80 (selects the formats). Ends with the
// initializer 0x1001a020.
//
// Evidence: Register entries 0x100175e8 and 0x1001969c are called across
// 0x10016be0 .. 0x10019c80. The pixel-format tables (pool 0x1004b5d0 ..
// 0x1004b740) belong here.
//
// Related source: PH d3d_texture.cpp, pixelformat.cpp
//
// Functions (retail address, size, probable name):
//   0x10016be0    80  ?
//   0x10016c30   560  ?
//   0x10016e60   160  ?
//   0x10016f00   256  ?
//   0x10017000   592  ?
//   0x10017250   176  ?
//   0x10017300   176  ?
//   0x100173b0   384  ?
//   0x10017530   176  ?
//   0x100175e0  1120  ?
//   0x10017a40   112  free texture data (?)
//   0x10017ab0  1872  ?
//   0x10018200   960  ?
//   0x100185c0  1152  ?
//   0x10018a40  1232  ?
//   0x10018f10   368  ?
//   0x10019080   848  ?
//   0x100193d0   240  ?
//   0x100194c0    32  ?
//   0x100194e0   160  ?
//   0x10019580   272  ?
//   0x10019690   160  ?
//   0x10019730   864  ?
//   0x10019a90    48  ?
//   0x10019ac0    32  d3d_BindTexture (0x5c)
//   0x10019ae0   240  d3d_UnbindTexture (0x60)
//   0x10019bd0    64  d3d_ReleaseTexture (0x64) (?)
//   0x10019c10   112  d3d_SetMasterTexture (0x68) (?)
//   0x10019c80   928  select texture formats (?)
//   0x1001a020   160  dynamic initializer
//   0x1001a0c0   192  ?

// STUBS for the link test only. Remove each one when its function is
// written. They are not retail code.

void d3d_BindTexture(void *pTexture) {}						// 0x10019ac0
void d3d_UnbindTexture(void *pTexture) {}					// 0x10019ae0
int d3d_ReleaseTexture(void *pTexture) {return(0);}			// 0x10019bd0
int d3d_SetMasterTexture(void *pTexture) {return(0);}			// 0x10019c10
