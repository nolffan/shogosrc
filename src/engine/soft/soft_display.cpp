// soft_display.cpp -- the display mode, RenderScene and Clear.
//
// soft.ren 0x10023ea0 .. 0x10024840: 7 functions, 2464 bytes.
//
// A blit helper 0x10023ea0, RenderScene (0x90), Clear (0x74), 0x100240b0
// (Init calls it), the display mode setup 0x100240d0 ("DirectDrawCreate
// failed.", "Tripple buffering enabled!", ...) and two callbacks
// 0x100246f0, 0x10024790.
//
// Evidence: The strings .data1 0x10064360 .. 0x100644e0 end the file: a
// new pool starts at 0x100644f0 (0x10024840).
//
// Related source: d3d.ren d3d_draw.cpp, d3d_init.cpp
//
// The two callbacks at the end are those of d3d.ren tagnodes.cpp (the
// first two functions there). The pool and the strings put them here.
//
// Functions (retail address, size, name):
//   0x10023ea0    32  soft_BlitOptimized
//   0x10023ec0   320  soft_RenderScene (RenderStruct 0x90)
//   0x10024000   176  soft_Clear (RenderStruct 0x74)
//   0x100240b0    32  soft_InitSubsystems
//   0x100240d0  1568  soft_InitDevice (the display mode setup)
//   0x100246f0   160  soft_ProcessObjectCB (FindObjInfo object callback)
//   0x10024790   176  soft_AddNodeObjects (FindObjInfo object list callback)


// Includes...

#include <string.h>
#include <stdlib.h>
#include "common_stuff.h"
#define ASSERT(x)		// struct_bank.h needs it.
#include "../../lithshared/StdLith/struct_bank.h"


// Defines...

#define CLEARSCREEN_SCREEN		1

#define FLAG_UNKNOWN400			0x400
#define FLAG_UNKNOWN1000		0x1000

#define FRAME_SCRATCH_SIZE		0x2580		// The scratch buffer of soft_InitFrame.


// Defined in other files (to headers at integration)

struct DLinkNode
{
	DLinkNode	*m_pPrev, *m_pNext;
	void		*m_pData;
};

struct Attachment
{
	BYTE		m_Pad00[0x24];
	Attachment	*m_pNext;			// +0x24
};

// The engine's object (de_objects.h), as this file reads it.
struct LTObject
{
	BYTE		m_Pad00[0x28];
	DWORD		m_Flags;			// +0x28
	BYTE		m_Pad2C[0x34 - 0x2c];
	Attachment	*m_Attachments;		// +0x34
	BYTE		m_Pad38[0x6c - 0x38];
	WORD		m_FrameCode;		// +0x6c
	char		m_ObjectType;		// +0x6e
	BYTE		m_Pad6F[0x124 - 0x6f];
	void		*sd;				// +0x124 (the server data: 0 on the client)
};

// The object tree node of the world tree walk (worldtree.cpp).
struct ObjectTreeNode
{
	DLinkNode	m_Objects;			// +0x00
};

// The walk state of worldtree.cpp, as this file reads it.
struct FindObjInfo
{
	BYTE		m_Pad00[0x1c];
	WORD		m_FrameCode;		// +0x1c
};

// The object module table (drawobjects.cpp).
struct ObjectHandler
{
	void		(*m_ModuleInit)();
	void		(*m_ModuleTerm)();
	DWORD		m_bModuleInitted;
	void		(*m_PreFrameFn)();
	void		(*m_ProcessObjectFn)(LTObject *pObject);
};

// The first function of the RenderStruct gives the object of an attachment.
typedef LTObject* (*ProcessAttachmentFn)(LTObject *pObject, Attachment *pAttachment);

struct SceneDesc;

extern ObjectHandler	g_ObjectHandlers[];			// 0x100379e0 (drawobjects.cpp)
extern WORD				g_CurObjectFrameCode;		// 0x1003b8f8 (common_draw.cpp)
extern FindObjInfo		*g_pFindInfo;				// 0x10060f94 (worldtree.cpp)

extern StructBank		g_WorldBank12;				// 0x1003b914 (common_draw.cpp)
extern StructBank		g_Bank1005be98;				// 0x1005be98 (tagnodes.cpp)
extern StructBank		g_Bank1005be7c;				// 0x1005be7c (tagnodes.cpp)

// The frame buffers.
extern void				*g_pZBufferMem;				// 0x10040040 (soft_context.cpp)
extern DWORD			g_ZBufferBytePitch;			// 0x10040044 (soft_context.cpp)
extern DWORD			*g_pZBuffer;				// 0x1005bdfc (soft_context.cpp)
extern int				g_ZPitch;					// 0x1005be00 (soft_context.cpp, in DWORDs)
extern DWORD			g_ZBytePitch;				// 0x1005be04 (soft_context.cpp)
extern long				g_BufWidthFixed;			// 0x1005be08 (soft_context.cpp, 16.16)
extern int				g_BufWidth;					// 0x1005be0c (soft_context.cpp)
extern int				g_BufHeight;				// 0x1005be10 (soft_context.cpp)
extern WORD				*g_pScreen;					// 0x1005be14 (soft_context.cpp)
extern int				g_ScreenPitch;				// 0x1005be18 (soft_context.cpp, in WORDs)
extern int				g_ScreenBytePitch;			// 0x1005be1c (soft_context.cpp)

// The lookup tables of the rasterizer.
extern float			g_InvZTable[0x2000];		// 0x10047dd0: 65535 / i
extern float			g_InvTable[0x2000];			// 0x1004fdd4: 1 / i
extern DWORD			g_TexWidthShift[];			// 0x10057dd8: byte (1 << i) is i

struct BlitRequest;

void	soft_BlitNormal(BlitRequest *pRequest);		// 0x10005210 (soft_surface.cpp)
void	soft_TermDirectDraw();						// 0x10004000 (common_init.cpp)
int		soft_InitFrame(SceneDesc *pDesc, void *pClipScratch);	// 0x10001a40 (common_draw.cpp)
void	soft_InitWorldBanks();						// 0x100019c0 (common_draw.cpp)
void	soft_InitObjectModules();					// 0x10019a40 (drawobjects.cpp)
void	soft_DoNothing();							// 0x10027c00 (worldtree.cpp)
void	soft_DrawFrame();							// 0x10015ac0 (soft_frame.cpp)
BOOL	soft_InitTextures();						// 0x10025e50 (soft_texture.cpp)

struct D3DDeviceInfo;


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// 0x10023ea0: the blit of an optimized surface (in 3D: the normal blit).
void soft_BlitOptimized(BlitRequest *pRequest)
{
	soft_BlitNormal(pRequest);
}


// 0x10023ec0 (RenderStruct 0x90): draws the scene into the back buffer.
int soft_RenderScene(void *pContext)
{
	DDSURFACEDESC2 ddsd;
	BYTE frameScratch[FRAME_SCRATCH_SIZE];

	if(pContext && g_pFrontBuffer && g_pDirectDraw)
	{
		if(soft_InitFrame((SceneDesc*)pContext, frameScratch))
		{
			memset(&ddsd, 0, sizeof(ddsd));
			ddsd.dwSize = sizeof(ddsd);
			if(g_pBackBuffer->Lock(NULL, &ddsd, DDLOCK_WAIT, NULL) == DD_OK)
			{
				g_ZBytePitch = g_ZBufferBytePitch;
				g_ScreenBytePitch = ddsd.lPitch;
				g_ScreenPitch = ddsd.lPitch >> 1;
				g_BufWidth = ddsd.dwWidth;
				g_ZPitch = (int)g_ZBufferBytePitch / 4;
				g_BufWidthFixed = ddsd.dwWidth << 16;
				g_pScreen = (WORD*)ddsd.lpSurface;
				g_BufHeight = ddsd.dwHeight;
				g_pZBuffer = (DWORD*)g_pZBufferMem;

				soft_DrawFrame();

				g_pBackBuffer->Unlock(NULL);
			}
		}
	}

	return(0);
}


// 0x10024000 (RenderStruct 0x74): fills a rectangle of the back buffer
// with black.
void soft_Clear(RECT *pRect, DWORD flags)
{
	DDBLTFX fx;
	RECT rect;

	if(!g_pBackBuffer)
		return;

	if(flags & CLEARSCREEN_SCREEN)
	{
		memset(&fx, 0, sizeof(fx));
		fx.dwSize = sizeof(fx);
		rect = *pRect;
		g_pBackBuffer->Blt(&rect, NULL, NULL, DDBLT_COLORFILL|DDBLT_WAIT, &fx);
	}
}


// 0x100240b0
int soft_InitSubsystems()
{
	soft_InitObjectModules();
	soft_InitWorldBanks();
	soft_DoNothing();
	return(0);
}


// 0x100240d0: sets the display mode and makes the surfaces, the z-buffer
// and the tables.
BOOL soft_InitDevice(D3DDeviceInfo *pDevice, RenderStructInit *pInit)
{
	LPDIRECTDRAW pDD;
	DDCAPS caps;
	DDSURFACEDESC2 ddsd;
	DDSCAPS2 ddsCaps;
	BOOL bOverlay, bStretch;
	int i;

	ShowCursor(FALSE);

	// The shift for a texture width w is byte w*4 of the table: log2(w*4).
	for(i=0; i < 14; i++)
		((BYTE*)g_TexWidthShift)[1 << i] = (BYTE)i;

	for(i=0; i < 0x2000; i++)
		g_InvTable[i] = 1.0f / i;

	for(i=0; i < 0x2000; i++)
		g_InvZTable[i] = 65535.0f / i;

	sb_Init(&g_WorldBank12, 12, 500);
	sb_Init(&g_Bank1005be98, 0x44, 500);
	sb_Init(&g_Bank1005be7c, 0x48, 300);

	g_pDirectDraw = NULL;
	if(DirectDrawCreate(pDevice->m_pDriverGUID, &pDD, NULL) != DD_OK)
	{
		AddDebugMessage(1, "DirectDrawCreate failed.");
		soft_TermDirectDraw();
		return(FALSE);
	}

	if(pDD->QueryInterface(IID_IDirectDraw4, (void**)&g_pDirectDraw) != DD_OK)
	{
		AddDebugMessage(1, "Couldn't get IDirectDraw4 interface.");
		soft_TermDirectDraw();
		return(FALSE);
	}

	if(g_pDirectDraw->SetCooperativeLevel(pInit->m_hWnd,
		g_bWindowed ? DDSCL_NORMAL : (DDSCL_FULLSCREEN|DDSCL_EXCLUSIVE|DDSCL_ALLOWMODEX)) != DD_OK)
	{
		AddDebugMessage(1, "SetCooperativeLevel failed.");
		soft_TermDirectDraw();
		return(FALSE);
	}

	if(!g_bWindowed)
	{
		if(g_pDirectDraw->SetDisplayMode(pInit->m_Mode.m_Width, pInit->m_Mode.m_Height,
			g_ScreenBitDepth, 0, 0) != DD_OK)
		{
			AddDebugMessage(1, "SetDisplayMode failed.");
			soft_TermDirectDraw();
			return(FALSE);
		}
	}

	caps.dwSize = sizeof(caps);
	g_pDirectDraw->GetCaps(&caps, NULL);
	bOverlay = (caps.dwCaps & DDCAPS_OVERLAY) != 0;
	bStretch = (caps.dwCaps & DDCAPS_OVERLAYSTRETCH) != 0;
	if(bOverlay)
		AddDebugMessage(0, "This device supports %s overlays!", bStretch ? "scaled" : "unscaled");

	if(g_bWindowed || g_bSysMem || g_ScreenScaleX != 1 || g_ScreenScaleY != 1)
	{
		// A primary surface and an offscreen surface to draw into.
		memset(&ddsd, 0, sizeof(ddsd));
		ddsd.dwSize = sizeof(ddsd);
		ddsd.dwFlags = DDSD_CAPS;
		ddsd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
		if(g_pDirectDraw->CreateSurface(&ddsd, &g_pWindowPrimary, NULL) != DD_OK)
		{
			AddDebugMessage(1, "Unable to create a primary surface.");
			soft_TermDirectDraw();
			return(FALSE);
		}

		memset(&ddsd, 0, sizeof(ddsd));
		ddsd.dwSize = sizeof(ddsd);
		ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
		ddsd.dwBackBufferCount = 0;
		ddsd.ddsCaps.dwCaps = g_SurfaceMemFlag;
		ddsd.dwWidth = pInit->m_Mode.m_Width;
		ddsd.dwHeight = pInit->m_Mode.m_Height;
		if(g_pDirectDraw->CreateSurface(&ddsd, &g_pFrontBuffer, NULL) != DD_OK)
		{
			AddDebugMessage(1, "Failed to make rendering surface.");
			soft_TermDirectDraw();
			return(FALSE);
		}

		g_pBackBuffer = g_pFrontBuffer;
	}

	else
	{
		// A flipping chain: try 2 back buffers, then 1.
		memset(&ddsd, 0, sizeof(ddsd));
		ddsd.dwSize = sizeof(ddsd);
		ddsd.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
		ddsd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
		ddsd.dwBackBufferCount = 2;
		if(g_pDirectDraw->CreateSurface(&ddsd, &g_pFrontBuffer, NULL) == DD_OK)
		{
			AddDebugMessage(0, "Tripple buffering enabled!");
		}
		else
		{
			ddsd.dwBackBufferCount = 1;
			if(g_pDirectDraw->CreateSurface(&ddsd, &g_pFrontBuffer, NULL) != DD_OK)
			{
				AddDebugMessage(1, "Unable to create a primary surface.");
				soft_TermDirectDraw();
				return(FALSE);
			}
		}

		ddsCaps.dwCaps = DDSCAPS_BACKBUFFER;
		g_pBackBuffer = NULL;
		g_pFrontBuffer->GetAttachedSurface(&ddsCaps, &g_pBackBuffer);
		if(!g_pBackBuffer)
		{
			AddDebugMessage(1, "Couldn't get pointer to offscreen surface.");
			soft_TermDirectDraw();
			return(FALSE);
		}
	}
	g_pZBufferMem = malloc(pInit->m_Mode.m_Width * 4 * pInit->m_Mode.m_Height);
	g_ZBufferBytePitch = pInit->m_Mode.m_Width * 4;

	if(!soft_InitTextures())
	{
		soft_TermDirectDraw();
		return(FALSE);
	}

	return(TRUE);
}


// 0x100246f0 (FindObjInfo object callback): processes a visible object
// and its attachments.
void soft_ProcessObjectCB(LTObject *pObject, void *pUser)
{
	Attachment *pAttachment;
	LTObject *pAttached;

	if((pObject->m_Flags & FLAG_VISIBLE) && !(pObject->m_Flags & FLAG_UNKNOWN400))
	{
		if(g_ObjectHandlers[pObject->m_ObjectType].m_ProcessObjectFn)
		{
			g_ObjectHandlers[pObject->m_ObjectType].m_ProcessObjectFn(pObject);

			for(pAttachment=pObject->m_Attachments; pAttachment; pAttachment=pAttachment->m_pNext)
			{
				pAttached = ((ProcessAttachmentFn)g_pStruct->GetSharedTexture)(pObject, pAttachment);
				if(pAttached && (pAttached->m_Flags & FLAG_VISIBLE) &&
					pAttached->m_FrameCode != g_CurObjectFrameCode)
				{
					g_ObjectHandlers[pAttached->m_ObjectType].m_ProcessObjectFn(pAttached);
					pAttached->m_FrameCode = g_CurObjectFrameCode;
				}
			}
		}
	}
}


// 0x10024790 (FindObjInfo object list callback): adds the objects of a
// node that an object module draws.
void soft_AddNodeObjects(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects)
{
	DLinkNode *pCur;
	LTObject *pObject;

	for(pCur=pNode->m_Objects.m_pPrev; pCur != &pNode->m_Objects; pCur=pCur->m_pPrev)
	{
		pObject = (LTObject*)pCur->m_pData;
		if(pObject->sd)
			return;

		if((pObject->m_Flags & FLAG_VISIBLE) &&
			!(pObject->m_Flags & FLAG_UNKNOWN400) &&
			pObject->m_FrameCode != g_pFindInfo->m_FrameCode &&
			g_ObjectHandlers[pObject->m_ObjectType].m_ProcessObjectFn &&
			!(pObject->m_Flags & FLAG_UNKNOWN1000))
		{
			(*pppList)[(*pnObjects)++] = pObject;
		}
	}
}
