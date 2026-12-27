// d9.h -- the Direct3D 9 device of d3d9.ren (d9_device.cpp).
//
// docs/MODERN.md, M-21. d3d9.ren is the drawing code of d3d.ren
// (src/engine/d3d/), compiled again with LITHTECH_D3D9, over DirectDraw 6
// and Direct3D 6 objects of our own (ddemu.cpp). These objects call the
// functions of this header. Only d9_device.cpp includes the Direct3D 9
// headers: the Direct3D 6 headers and the Direct3D 9 headers define the
// same names (D3DPRIMITIVETYPE, D3DRENDERSTATETYPE...), and one file
// cannot include both. Thus this header uses only Windows types, and the
// states and values have the numbers of Direct3D 9 (D9RS_..., D9SAMP_...).
//
// Engine-generic: shared with blood2src. No game code here.

#ifndef __D9_H__
#define __D9_H__

#include <windows.h>

// The pixel formats of the textures and the 2D surfaces.
#define D9F_NONE		0
#define D9F_565			1		// D3DFMT_R5G6B5
#define D9F_X555		2		// D3DFMT_X1R5G5B5
#define D9F_1555		3		// D3DFMT_A1R5G5B5
#define D9F_4444		4		// D3DFMT_A4R4G4B4
#define D9F_X888		5		// D3DFMT_X8R8G8B8
#define D9F_8888		6		// D3DFMT_A8R8G8B8
#define D9F_COUNT		7

// Direct3D 9 render states (D3DRENDERSTATETYPE) that d3d9.ren uses.
#define D9RS_ZENABLE			7
#define D9RS_FILLMODE			8
#define D9RS_SHADEMODE			9
#define D9RS_ZWRITEENABLE		14
#define D9RS_ALPHATESTENABLE	15
#define D9RS_LASTPIXEL			16
#define D9RS_SRCBLEND			19
#define D9RS_DESTBLEND			20
#define D9RS_CULLMODE			22
#define D9RS_ZFUNC				23
#define D9RS_ALPHAREF			24
#define D9RS_ALPHAFUNC			25
#define D9RS_DITHERENABLE		26
#define D9RS_ALPHABLENDENABLE	27
#define D9RS_FOGENABLE			28
#define D9RS_SPECULARENABLE		29
#define D9RS_FOGCOLOR			34
#define D9RS_FOGTABLEMODE		35
#define D9RS_FOGSTART			36
#define D9RS_FOGEND				37
#define D9RS_FOGDENSITY			38
#define D9RS_RANGEFOGENABLE		48
#define D9RS_STENCILENABLE		52
#define D9RS_TEXTUREFACTOR		60
#define D9RS_WRAP0				128
#define D9RS_CLIPPING			136
#define D9RS_LIGHTING			137
#define D9RS_FOGVERTEXMODE		140
#define D9RS_COLORWRITEENABLE	168
#define D9RS_SCISSORTESTENABLE	174
#define D9RS_MULTISAMPLEANTIALIAS	161
#define D9RS_COUNT				210

// Direct3D 9 texture stage states (D3DTEXTURESTAGESTATETYPE): 1..11 are
// those of Direct3D 6 (COLOROP .. TEXCOORDINDEX).
#define D9TSS_COLOROP			1
#define D9TSS_COLORARG1			2
#define D9TSS_COLORARG2			3
#define D9TSS_ALPHAOP			4
#define D9TSS_ALPHAARG1			5
#define D9TSS_ALPHAARG2			6
#define D9TSS_TEXCOORDINDEX		11
#define D9TSS_COUNT				33

// Direct3D 9 sampler states (D3DSAMPLERSTATETYPE).
#define D9SAMP_ADDRESSU			1
#define D9SAMP_ADDRESSV			2
#define D9SAMP_BORDERCOLOR		4
#define D9SAMP_MAGFILTER		5
#define D9SAMP_MINFILTER		6
#define D9SAMP_MIPFILTER		7
#define D9SAMP_MIPMAPLODBIAS	8
#define D9SAMP_MAXMIPLEVEL		9
#define D9SAMP_MAXANISOTROPY	10
#define D9SAMP_COUNT			14

// D3DTEXTUREFILTERTYPE
#define D9TEXF_NONE				0
#define D9TEXF_POINT			1
#define D9TEXF_LINEAR			2
#define D9TEXF_ANISOTROPIC		3

#define D9_STAGES				8

// d9_Clear flags (D3DCLEAR_...).
#define D9CLEAR_TARGET			1
#define D9CLEAR_ZBUFFER			2

// What the device can do (d9_GetCaps).
struct D9Caps
{
	DWORD		m_MaxTextureWidth;
	DWORD		m_MaxTextureHeight;
	DWORD		m_MaxAnisotropy;		// 1: none
	DWORD		m_MaxStages;			// MaxSimultaneousTextures
	BOOL		m_bFormats[D9F_COUNT];	// the texture formats of the device
	DWORD		m_TextureMemory;		// bytes (an estimate)
	DWORD		m_VendorId;
	DWORD		m_DeviceId;
	DWORD		m_SubSysId;
	DWORD		m_Revision;
	LARGE_INTEGER	m_DriverVersion;
	char		m_Driver[512];
	char		m_Description[512];
};

// The settings of a device, read from the engine's console variables
// when the screen is made (ddemu.cpp).
struct D9Settings
{
	HWND		m_hWnd;
	DWORD		m_Width;				// the screen (the mode)
	DWORD		m_Height;
	BOOL		m_bFullScreen;			// the window covers the display
	DWORD		m_VSync;				// 0: present at once
	DWORD		m_Samples;				// 0, 2, 4 or 8 (antialiasing)
};

// A texture of the device (managed pool).
struct D9Tex;

// The adapter, without a device (the mode list, the device identifier).
BOOL	d9_GetAdapterCaps(D9Caps *pCaps);

// The device. d9_Create makes it on the window, with a screen (a render
// target, multisampled when m_Samples asks for it) of the mode's size.
BOOL	d9_Create(const D9Settings *pSettings);
void	d9_Destroy();
BOOL	d9_IsReady();
void	d9_GetCaps(D9Caps *pCaps);
DWORD	d9_GetSamples();			// the antialiasing in use (0: none)
const char*	d9_Describe();

// Textures.
D9Tex*	d9_TexCreate(DWORD width, DWORD height, DWORD nLevels, DWORD format);
void	d9_TexFree(D9Tex *pTex);
BOOL	d9_TexLock(D9Tex *pTex, DWORD level, const RECT *pRect, void **ppBits, long *pPitch, BOOL bReadOnly);
void	d9_TexUnlock(D9Tex *pTex, DWORD level);
BOOL	d9_TexValid(D9Tex *pTex);		// FALSE after d9_Destroy

// The state the drawing code asks for (Direct3D 9 numbers). The device
// gets it at the next draw; d9_Blit and the present change the device's
// own state between.
void	d9_SetRenderState(DWORD state, DWORD value);
void	d9_SetTextureStageState(DWORD stage, DWORD state, DWORD value);
void	d9_SetSamplerState(DWORD stage, DWORD state, DWORD value);
void	d9_SetTexture(DWORD stage, D9Tex *pTex);
BOOL	d9_Validate(DWORD *pPasses);

// Linear fog of each pixel (d9_device.cpp, "The fog stage"). index: the
// texture coordinate set of the next draws that has the fog amount of
// each vertex in u, (w - start) / (end - start) without a clamp (w: 1 /
// rhw). D9_FOGCOORD_NONE: no such set (no fog, or the fog of the
// specular alpha of the vertices). The fog color is D9RS_FOGCOLOR.
#define D9_FOGCOORD_NONE		0xFFFFFFFF
void	d9_SetFogCoord(DWORD index);

// Drawing to the screen. The vertices are pre-transformed (XYZRHW); fvf
// has the Direct3D 6 bits, which are those of Direct3D 9.
void	d9_Draw(DWORD primType, DWORD fvf, const void *pVerts, DWORD nVerts);
void	d9_DrawIndexed(DWORD primType, DWORD fvf, const void *pVerts, DWORD nVerts,
			const WORD *pIndices, DWORD nIndices);
void	d9_Clear(DWORD nRects, const RECT *pRects, DWORD flags, DWORD color, float z);

// A 2D draw of the rectangle pSrc of a texture (A8R8G8B8, width x height)
// to the rectangle pDest of the screen. bKey: texels with alpha 0 are not
// drawn (the color key). Point sampling, as a DirectDraw blit; bLinear:
// linear filtering (a scaled blit: the HUD and menu scale of M-22).
void	d9_Blit(D9Tex *pTex, DWORD texWidth, DWORD texHeight, const RECT *pSrc, const RECT *pDest, BOOL bKey, BOOL bLinear);

// Reads a rectangle of the screen (X8R8G8B8) into pDest. Resolves the
// multisampled screen first.
BOOL	d9_ReadScreen(const RECT *pRect, DWORD *pDest, long destPitch);

// Shows the screen in the window: scaled to the client area with its
// shape kept (black bars), and with the vertical sync of the settings.
void	d9_Present();
void	d9_SetVSync(DWORD vsync);	// from the next present on
void	d9_SetGamma(float exponent);	// color ^ exponent in the present (1: no change)
DWORD	d9_Generation();			// changes when the screen loses its picture (a reset)

#endif  // __D9_H__
