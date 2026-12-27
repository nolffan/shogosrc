//------------------------------------------------------------------
//
//	FILE	  : de_smacker.cpp
//
//	PURPOSE	  : The video playback (ClientDE::StartVideo and the
//              others). It loads smackw32.dll at run time and copies
//              each frame to the back buffer of the renderer with
//              DirectDraw.
//
//	CREATED	  : Client.exe 0x41c500..0x41caf5.
//
//	NOTE	  : The names of the functions are ours.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include <ddraw.h>
#include "soundmgr.h"
#include "render.h"
#include "de_smacker.h"


// Defined in other files (to headers at integration)

	// The render struct. Client 0x48c0d8. m_Data34 and m_Data38 are the
	// screen width and height, m_Data3C the "initialized" flag.
	extern RenderStruct g_RenderStruct;


// ------------------------------------------------------------------ //
// The parts of the Smacker SDK (smack.h) that the engine uses.
// ------------------------------------------------------------------ //

#define SMACKTRACKS			0xFE000L	// Play all the sound tracks.
#define SMACKYINTERLACE		0x100000L	// Interlace the output lines.

#define SMACKBUFFER555		0x80000000L
#define SMACKBUFFER565		0xC0000000L

struct Smack
{
	DDWORD		Version;				// +0x00
	DDWORD		Width;					// +0x04 (Client 0x41c753)
	DDWORD		Height;					// +0x08 (Client 0x41c75c)
	DDWORD		Frames;					// +0x0c (Client 0x41caba)
	DBYTE		m_Unknown_0x10[0x364];	// +0x10 not used here
	DDWORD		FrameNum;				// +0x374 (Client 0x41cabd)
};

typedef void	(__stdcall *SmackSoundUseMSSFn)(void *pDigDriver);
typedef Smack*	(__stdcall *SmackOpenFn)(char *pName, DDWORD flags, DDWORD extraBuf);
typedef void	(__stdcall *SmackCloseFn)(Smack *pSmack);
typedef DDWORD	(__stdcall *SmackWaitFn)(Smack *pSmack);
typedef void	(__stdcall *SmackToBufferFn)(Smack *pSmack, DDWORD left, DDWORD top,
	DDWORD pitch, DDWORD destHeight, void *pBuf, DDWORD flags);
typedef DDWORD	(__stdcall *SmackDoFrameFn)(Smack *pSmack);
typedef void	(__stdcall *SmackNextFrameFn)(Smack *pSmack);


// ------------------------------------------------------------------ //
// Globals (Client 0x48b110..0x48b14c).
// ------------------------------------------------------------------ //

static SmackWaitFn			g_SmackWait;			// 0x48b110
static HINSTANCE			g_hSmackDLL;			// 0x48b114
static SmackOpenFn			g_SmackOpen;			// 0x48b118
static SmackSoundUseMSSFn	g_SmackSoundUseMSS;		// 0x48b11c
static LPDIRECTDRAWSURFACE4	g_pBackBuffer;			// 0x48b120
static SmackNextFrameFn		g_SmackNextFrame;		// 0x48b124
static int					g_VideoLeft;			// 0x48b128
static int					g_VideoTop;				// 0x48b12c
static int					g_VideoRight;			// 0x48b130
static int					g_VideoBottom;			// 0x48b134
static SmackDoFrameFn		g_SmackDoFrame;			// 0x48b138
static DDWORD				g_VideoFlags;			// 0x48b13c PLAYBACK_ flags
static SmackToBufferFn		g_SmackToBuffer;		// 0x48b140
static LPDIRECTDRAWSURFACE4	g_pVideoSurface;		// 0x48b144
static SmackCloseFn			g_SmackClose;			// 0x48b148
static Smack				*g_pSmack;				// 0x48b14c


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

void smk_StopVideo();


// Client 0x41c500. The client manager calls it at startup.
BOOL smk_Init()
{
	g_pSmack = 0;
	g_pVideoSurface = 0;
	g_pBackBuffer = 0;
	g_SmackSoundUseMSS = 0;
	g_SmackOpen = 0;
	g_SmackClose = 0;
	g_SmackWait = 0;
	g_SmackToBuffer = 0;
	g_SmackDoFrame = 0;
	g_SmackNextFrame = 0;
	g_hSmackDLL = 0;
	return TRUE;
}


// Client 0x41c540. The client manager calls it at shutdown.
void smk_Term()
{
	smk_StopVideo();
}


// Client 0x41c550.
BOOL smk_StartVideo(char *pFilename, DDWORD flags)
{
	LPDIRECTDRAW4 pDirectDraw;
	LPDIRECTDRAWSURFACE4 pBackBuffer;
	Smack *pSmack;
	DDSURFACEDESC2 ddsd;
	DDBLTFX fx;

	if (!g_RenderStruct.m_Data3C || g_pSmack)
		return FALSE;

	pDirectDraw = (LPDIRECTDRAW4)g_RenderStruct.GetHook("LPDIRECTDRAW");
	pBackBuffer = (LPDIRECTDRAWSURFACE4)g_RenderStruct.GetHook("BACKBUFFER");
	if (!pDirectDraw || !pBackBuffer)
		return FALSE;

	g_hSmackDLL = LoadLibrary("smackw32.dll");
	if (!g_hSmackDLL)
	{
		dsi_PrintToConsole("Unable to find smackw32.dll, video playback disabled.");
		return FALSE;
	}

	g_SmackSoundUseMSS = (SmackSoundUseMSSFn)GetProcAddress(g_hSmackDLL, "_SmackSoundUseMSS@4");
	g_SmackOpen = (SmackOpenFn)GetProcAddress(g_hSmackDLL, "_SmackOpen@12");
	g_SmackClose = (SmackCloseFn)GetProcAddress(g_hSmackDLL, "_SmackClose@4");
	g_SmackWait = (SmackWaitFn)GetProcAddress(g_hSmackDLL, "_SmackWait@4");
	g_SmackToBuffer = (SmackToBufferFn)GetProcAddress(g_hSmackDLL, "_SmackToBuffer@28");
	g_SmackDoFrame = (SmackDoFrameFn)GetProcAddress(g_hSmackDLL, "_SmackDoFrame@4");
	g_SmackNextFrame = (SmackNextFrameFn)GetProcAddress(g_hSmackDLL, "_SmackNextFrame@4");

	if (!g_SmackSoundUseMSS || !g_SmackOpen || !g_SmackClose || !g_SmackWait ||
		!g_SmackToBuffer || !g_SmackDoFrame || !g_SmackNextFrame)
	{
		// RETAIL BUG: g_hSmackDLL keeps the handle of the freed library.
		// The next smk_StopVideo frees it again.
		dsi_PrintToConsole("Invalid smackw32.dll, video playback disabled.");
		FreeLibrary(g_hSmackDLL);
#ifdef LITHTECH_MODERN
		g_hSmackDLL = 0;	// M-B27 (docs/MODERN.md)
#endif
		return FALSE;
	}

	g_SmackSoundUseMSS(GetSoundMgr()->m_bValid ? GetSoundMgr()->m_hDigDriver : 0);

	pSmack = g_SmackOpen(pFilename, SMACKTRACKS | ((flags & PLAYBACK_YINTERLACE) ? SMACKYINTERLACE : 0), (DDWORD)-1);
	if (!pSmack)
	{
		dsi_PrintToConsole("de_video: SmackOpen failed");
#ifdef LITHTECH_MODERN
		smk_StopVideo();	// M-B27: free the library
#endif
		return FALSE;
	}

	// The video surface.
	memset(&ddsd, 0, sizeof(ddsd));
	ddsd.dwSize = sizeof(ddsd);
	if (pDirectDraw->GetDisplayMode(&ddsd) != DD_OK)
	{
		g_SmackClose(pSmack);
#ifdef LITHTECH_MODERN
		smk_StopVideo();	// M-B27
#endif
		return FALSE;
	}

	ddsd.dwWidth = pSmack->Width;
	ddsd.dwHeight = pSmack->Height;
	ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
	ddsd.ddsCaps.dwCaps = DDSCAPS_SYSTEMMEMORY;
	if (pDirectDraw->CreateSurface(&ddsd, &g_pVideoSurface, NULL) != DD_OK)
	{
		dsi_PrintToConsole("de_video: CreateSurface failed");
		g_SmackClose(pSmack);
#ifdef LITHTECH_MODERN
		g_pVideoSurface = 0;
		smk_StopVideo();	// M-B27
#endif
		return FALSE;
	}

	memset(&fx, 0, sizeof(fx));
	fx.dwSize = sizeof(fx);
	g_pVideoSurface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_DDFX, &fx);

	// RETAIL BUG: the subtraction is unsigned. When the video is larger
	// than the screen, the offset is very large, not negative, and
	// smk_UpdateVideo does not clip it.
#ifdef LITHTECH_MODERN
	g_VideoLeft = ((int)g_RenderStruct.m_Data34 - (int)pSmack->Width) >> 1;		// M-B27
	g_VideoTop = ((int)g_RenderStruct.m_Data38 - (int)pSmack->Height) >> 1;
#else
	g_VideoLeft = (g_RenderStruct.m_Data34 - pSmack->Width) >> 1;
	g_VideoTop = (g_RenderStruct.m_Data38 - pSmack->Height) >> 1;
#endif
	g_VideoRight = pSmack->Width + g_VideoLeft;
	g_VideoBottom = pSmack->Height + g_VideoTop;

	g_pSmack = pSmack;
	g_pBackBuffer = pBackBuffer;
	g_VideoFlags = flags;
	return TRUE;
}


// Client 0x41c870.
void smk_StopVideo()
{
	if (g_pSmack)
	{
		g_SmackClose(g_pSmack);
		g_pSmack = 0;
	}

	if (g_pVideoSurface)
	{
		g_pVideoSurface->Release();
		g_pVideoSurface = 0;
	}

	if (g_hSmackDLL)
	{
		FreeLibrary(g_hSmackDLL);
		g_hSmackDLL = 0;
	}

	g_pBackBuffer = 0;
}


// Client 0x41c8c0.
BOOL smk_IsVideoPlaying()
{
	return !!g_pSmack;
}


// Client 0x41c8d0. Draws the current frame and goes to the next one.
// It returns TRUE when no video plays.
BOOL smk_UpdateVideo()
{
	DDWORD waitResult;
	DDSURFACEDESC2 ddsd;
	RECT srcRect, destRect;

	if (!g_pSmack || !g_pVideoSurface || !g_pBackBuffer || !g_RenderStruct.m_Data3C)
		return TRUE;

	waitResult = g_SmackWait(g_pSmack);
	if (!waitResult)
	{
		ddsd.dwSize = sizeof(ddsd);
		if (g_pVideoSurface->Lock(NULL, &ddsd, DDLOCK_WRITEONLY, NULL) == DD_OK)
		{
			g_SmackToBuffer(g_pSmack, 0, 0, ddsd.lPitch, g_pSmack->Height, ddsd.lpSurface,
				g_RenderStruct.GetScreenFormat() ? SMACKBUFFER555 : SMACKBUFFER565);
			g_SmackDoFrame(g_pSmack);
			g_pVideoSurface->Unlock(NULL);
		}
	}

	if (g_VideoFlags & PLAYBACK_FULLSCREEN)
	{
		srcRect.left = srcRect.top = 0;
		srcRect.right = g_pSmack->Width;
		srcRect.bottom = g_pSmack->Height;

		destRect.left = destRect.top = 0;
		destRect.right = g_RenderStruct.m_Data34;
		destRect.bottom = g_RenderStruct.m_Data38;

		g_pBackBuffer->Blt(&destRect, g_pVideoSurface, &srcRect, 0, NULL);
	}
	else
	{
		srcRect.left = srcRect.top = 0;
		srcRect.right = g_pSmack->Width;
		srcRect.bottom = g_pSmack->Height;

		destRect.left = g_VideoLeft;
		destRect.top = g_VideoTop;

		// Clip the video to the screen.
		if (destRect.left < 0)
		{
			srcRect.left -= destRect.left;
			srcRect.right -= destRect.left;
			destRect.left = 0;
		}

		if (destRect.top < 0)
		{
			srcRect.top -= destRect.top;
			srcRect.bottom -= destRect.top;
			destRect.top = 0;
		}

		destRect.right = destRect.left + (srcRect.right - srcRect.left);
		if (destRect.right > (int)g_RenderStruct.m_Data34)
			srcRect.right += g_RenderStruct.m_Data34 - destRect.right;

		destRect.bottom = destRect.top + (srcRect.bottom - srcRect.top);
		if (destRect.bottom > (int)g_RenderStruct.m_Data38)
			srcRect.bottom += g_RenderStruct.m_Data38 - destRect.bottom;

		g_pBackBuffer->BltFast(destRect.left, destRect.top, g_pVideoSurface, &srcRect, DDBLTFAST_NOCOLORKEY);
	}

	if (!waitResult)
	{
		if (g_pSmack->FrameNum == g_pSmack->Frames - 1)
		{
			smk_StopVideo();
			return FALSE;
		}

		g_SmackNextFrame(g_pSmack);
	}

	return FALSE;
}
