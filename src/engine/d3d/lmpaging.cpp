// lmpaging.cpp -- lightmap paging.
//
// d3d.ren 0x1002ac50 .. 0x1002b9f0: 5 functions, 3488 bytes.
//
// The lightmaps of the world polygons go into 64x64 pages (16-bit
// textures). Each page keeps a bitmap of its 4x4 blocks that are in use.
// CreateContext calls d3d_CreateLightmapPages, DeleteContext calls
// d3d_FreeContextLightmaps.
//
// Evidence: Register entries 0x1002ac54 and 0x1002b28c: 0x1002ac50 ..
// 0x1002b900 is one TU. The strings 0x1004c0a0, 0x1004c0d0 and the pool
// 0x1004c090. d3d_CreateLightmapPages has two inline copies of
// d3d_FreeContextLightmaps (0x1002b900), thus 0x1002b900 is the last
// function of this file and not of lmsurfaces.cpp.
//
// This file needs /Qip (the register entries).
//
// Related source: PH lmpaging.cpp
//
// Functions (retail address, size, name):
//   0x1002ac50   400  d3d_AddLMPage (register entry 0x1002ac54)
//   0x1002ade0    80  d3d_PageLeafPolies (a callback of the tree walk; not
//                     in the csv)
//   0x1002ae30  1104  d3d_CreateLightmapPages
//   0x1002b280  1664  d3d_PageInPolyLM (register entry 0x1002b28c)
//   0x1002b900   240  d3d_FreeContextLightmaps


// Includes...

#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "d3d_state.h"
#include "common_stuff.h"


// Defined in other files (to headers at integration)

// The pixel format of the lightmap pages (d3d_texture.cpp).
struct LMPixelFormat
{
	BYTE			m_Unknown0[0xc];
	DDPIXELFORMAT	m_PF;				// 0x0c
	BYTE			m_Unknown2C[0x5c-0x2c];
	DWORD			m_RShiftR;			// 0x5c (565 to this format: >> then <<)
	DWORD			m_RShiftL;			// 0x60
	DWORD			m_GShiftR;			// 0x64
	DWORD			m_GShiftL;			// 0x68
	DWORD			m_BShiftR;			// 0x6c
	DWORD			m_BShiftL;			// 0x70
	BYTE			m_Unknown74[0x8c-0x74];
	WORD			m_RMask;			// 0x8c
	WORD			m_GMask;			// 0x8e
	WORD			m_BMask;			// 0x90
	WORD			m_Pad92;
	BYTE			m_Unknown94[4];
	DWORD			m_bIs565;			// 0x98 (copy the 565 data as it is)
};

extern LMPixelFormat	*g_pLMFormat;						// 0x1004653c (d3d_texture.cpp)

// The world tree walk (worldtree.cpp).
struct LMLeaf;
struct LMWorldBsp;

typedef void (*WalkFn)();
typedef void (*WalkLeafFn)(LMLeaf *pLeaf);

struct Leaf;
struct LTObject;
struct ObjectTreeNode;
struct WorldPortal;
void	Unknown58();										// 0x10032fa0 (worldtree.cpp)
void	wt_DefaultLeafFn(Leaf *pLeaf, void *pUser);			// 0x10032fa0 (worldtree.cpp: empty, the link folds it with Unknown58)
void	wt_AddNodeObjects(ObjectTreeNode *pNode, LTObject ***pppList, int *pnObjects);	// 0x10032fb0 (worldtree.cpp)
BOOL	wt_ReturnTrue(WorldPortal *pPortal);				// 0x10033020 (worldtree.cpp)

struct FindObjInfo
{
	FindObjInfo()
	{
		m_LeafFn = (WalkLeafFn)wt_DefaultLeafFn;
		m_StartFn = Unknown58;
		m_pBsp = NULL;
		m_NodeFn = (WalkFn)wt_AddNodeObjects;
		m_TestFn = (WalkFn)wt_ReturnTrue;
		m_Unknown18 = 0;
		m_pLeaf = NULL;
	}

	LMLeaf			*m_pLeaf;			// 0x00
	LMWorldBsp		*m_pBsp;			// 0x04
	WalkFn			m_StartFn;			// 0x08
	WalkLeafFn		m_LeafFn;			// 0x0c
	WalkFn			m_NodeFn;			// 0x10
	WalkFn			m_TestFn;			// 0x14
	DWORD			m_Unknown18;		// 0x18
	DWORD			m_Unknown1C;		// 0x1c (not set here)
	DWORD			m_Unknown20;		// 0x20 (not set here)
};

void	wt_FindObjectsInVisibleArea(FindObjInfo *pInfo);	// 0x10033030 (worldtree.cpp)


// The world as the lightmap code sees it.

struct LMSurface
{
	BYTE			m_Unknown0[0x24];
	DVector			P;					// 0x24 (the lightmap X axis)
	DVector			Q;					// 0x30 (the lightmap Y axis)
	BYTE			m_Unknown3C[0x50-0x3c];
	DWORD			m_Flags;			// 0x50
};

#define SURF_LIGHTMAP		0x80
#define SURF_NOLIGHTMAP		0x1000

struct LMPolyVertex
{
	DVector			*m_Vec;				// 0x00
	BYTE			m_Unknown4[8];
	float			m_LMU, m_LMV;		// 0x0c
	BYTE			m_Unknown14[4];
};

struct LMPage;

struct LMPoly
{
	BYTE			m_Unknown0[0x10];
	LMSurface		*m_pSurface;		// 0x10
	BYTE			m_Unknown14[0xc];
	DVector			m_LMOrigin;			// 0x20
	LMPage			*m_pLMPage;			// 0x2c
	BYTE			m_LMPageX;			// 0x30
	BYTE			m_LMPageY;			// 0x31
	BYTE			m_LMWidth;			// 0x32
	BYTE			m_LMHeight;			// 0x33
	BYTE			*m_pLMData;			// 0x34 (width, height, then 565 pixels)
	BYTE			m_Unknown38[4];
	DWORD			m_bPaged;			// 0x3c
	WORD			m_nVertices;		// 0x40
	WORD			m_nExtraVertices;	// 0x42
	LMPolyVertex	m_Vertices[1];		// 0x44
};

struct LMLeaf
{
	BYTE			m_Unknown0[0x20];
	LMPoly			**m_Polies;			// 0x20
	WORD			m_nPolies;			// 0x24
	WORD			m_FrameCode;		// 0x26
	BYTE			m_Unknown28[8];
};

struct LMWorldBsp
{
	BYTE			m_Unknown0[0x2c];
	DWORD			m_nLeafLists;		// 0x2c
	LMLeaf			*m_Leafs;			// 0x30
	DWORD			m_nLeafs;			// 0x34
	BYTE			m_Unknown38[0x4c-0x38];
	LMPoly			**m_Polies;			// 0x4c
	DWORD			m_nPolies;			// 0x50
};

struct LMWorldData
{
	LMWorldBsp		*m_pOriginalBsp;	// 0x00
	LMWorldBsp		*m_pWorldBsp;		// 0x04
};

struct LMMainWorld
{
	BYTE			m_Unknown0[4];
	LMWorldBsp		*m_pWorldBsp;		// 0x04
	BYTE			m_Unknown8[0xac-0x8];
	DLink			m_WorldModels;		// 0xac (the m_pData of a link is a LMWorldData)
};


// Defines...

#define LMPAGE_SIZE			64

// The bit of the 4x4 block that holds (x, y) of a page.
#define LMPAGE_BIT(x, y)		((((y) >> 2) << 6) + ((x) >> 2))
#define LMPAGE_TEST(pBits, x, y)	((pBits)[LMPAGE_BIT(x, y) >> 3] & (1 << (LMPAGE_BIT(x, y) & 7)))
#define LMPAGE_SET(pBits, x, y)	((pBits)[LMPAGE_BIT(x, y) >> 3] |= (1 << (LMPAGE_BIT(x, y) & 7)))


// Structures...

// One lightmap page (0x1c bytes).
struct LMPage
{
	BYTE					*m_pBits;		// 0x00 (the 4x4 blocks in use)
	DWORD					m_nUsed;		// 0x04 (pixels in use)
	DWORD					m_TextureSize;	// 0x08 (bytes of texture memory)
	DWORD					m_Unknown0C;	// 0x0c
	LPDIRECTDRAWSURFACE4	m_pSurface;		// 0x10
	LPDIRECT3DTEXTURE2		m_pTexture;		// 0x14
	LMPage					*m_pNext;		// 0x18
};

// The lightmap part of the render context.
struct LMContext
{
	LMPage			*m_pPages;			// 0x00
	DWORD			m_nPages;			// 0x04
	LMMainWorld		*m_pWorld;			// 0x08
};


// Globals...

// The texture sizes of the lightmaps (for the texture memory count).
DWORD	g_LMTextureSizes[4] = {2, 4, 8, 16};				// 0x10041a90

DWORD	g_LMTexelMemory;									// 0x10047f00
DWORD	g_LMPageMemory;										// 0x10047efc
DWORD	g_LMTextureMemory;									// 0x10047ef8
// The arguments of d3d_PageLeafPolies (it is a callback of the walk).
LMContext	*g_pPageContext;								// 0x10047ef4
DWORD		*g_pPageDummy;									// 0x10047ef0


// Functions...

BOOL d3d_PageInPolyLM(LMContext *pContext, DWORD *pDummy, LMPoly *pPoly);
void d3d_FreeContextLightmaps(void *pContext);


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_AddLMPage   [0x1002ac50]
//
//	PURPOSE:	Adds a new page to the list of the context.
// ----------------------------------------------------------------------- //

LMPage* d3d_AddLMPage(LMContext *pContext)
{
	LMPage *pPage;
	DDSURFACEDESC2 ddsd;
	DDSCAPS2 ddsCaps;

	pPage = (LMPage*)dalloc_z(sizeof(LMPage));
	if (!pPage)
		return(NULL);

	pPage->m_pBits = (BYTE*)dalloc_z((LMPAGE_SIZE * LMPAGE_SIZE) / 32);
	if (!pPage->m_pBits)
	{
		dfree(pPage);
		return(NULL);
	}

	pPage->m_TextureSize = LMPAGE_SIZE * LMPAGE_SIZE * 2;

	memset(&ddsd, 0, sizeof(ddsd));
	ddsd.dwWidth = LMPAGE_SIZE;
	ddsd.dwHeight = LMPAGE_SIZE;
	ddsd.dwSize = sizeof(ddsd);
	ddsd.dwTextureStage = g_b1PassLightmaps;
	ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_TEXTURESTAGE;
	ddsd.ddsCaps.dwCaps = DDSCAPS_TEXTURE;
	ddsd.ddsCaps.dwCaps2 = DDSCAPS2_TEXTUREMANAGE | DDSCAPS2_HINTDYNAMIC;
	memcpy(&ddsd.ddpfPixelFormat, &g_pLMFormat->m_PF, sizeof(DDPIXELFORMAT));

	if (g_pDirectDraw->CreateSurface(&ddsd, &pPage->m_pSurface, NULL) != DD_OK)
	{
		dfree(pPage->m_pBits);
		dfree(pPage);
		AddDebugMessage(4, "Unable to create (%dx%d) lightmap page.", LMPAGE_SIZE, LMPAGE_SIZE);
		return(NULL);
	}

	if (pPage->m_pSurface->QueryInterface(IID_IDirect3DTexture2, (void**)&pPage->m_pTexture) != DD_OK)
	{
		pPage->m_pSurface->Release();
		dfree(pPage->m_pBits);
		dfree(pPage);
		AddDebugMessage(4, "Unable to create (%dx%d) lightmap page.", LMPAGE_SIZE, LMPAGE_SIZE);
		return(NULL);
	}

	pPage->m_pNext = pContext->m_pPages;
	pContext->m_nPages++;
	pContext->m_pPages = pPage;

	g_LMPageMemory += LMPAGE_SIZE * LMPAGE_SIZE * 2;
	g_pStruct->m_Data48 += pPage->m_TextureSize;
	return(pPage);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_PageLeafPolies   [0x1002ade0]
//
//	PURPOSE:	The leaf callback of the tree walk: pages in the polygons
//				of a leaf.
// ----------------------------------------------------------------------- //

void d3d_PageLeafPolies(LMLeaf *pLeaf)
{
	DWORD i;

	for (i=0; i < pLeaf->m_nPolies; i++)
	{
		if (!d3d_PageInPolyLM(g_pPageContext, g_pPageDummy, pLeaf->m_Polies[i]))
			return;
	}
}


// ----------------------------------------------------------------------- //
//	Frees the bitmaps of the pages.
// ----------------------------------------------------------------------- //

__inline void d3d_FreeLMPageBits(LMContext *pContext)
{
	LMPage *pPage;

	for (pPage=pContext->m_pPages; pPage; pPage=pPage->m_pNext)
	{
		if (pPage->m_pBits)
		{
			dfree(pPage->m_pBits);
			pPage->m_pBits = NULL;
		}
	}
}


// ----------------------------------------------------------------------- //
//	Forgets the pages of the polygons of a BSP.
// ----------------------------------------------------------------------- //

__inline void d3d_ResetLMPaging(LMWorldBsp *pBsp)
{
	DWORD i;

	for (i=0; i < pBsp->m_nLeafs; i++)
		pBsp->m_Leafs[i].m_FrameCode = 0;

	for (i=0; i < pBsp->m_nPolies; i++)
		pBsp->m_Polies[i]->m_bPaged = 0;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_CreateLightmapPages   [0x1002ae30]
//
//	PURPOSE:	Pages in the lightmaps of all the world polygons.
// ----------------------------------------------------------------------- //

int d3d_CreateLightmapPages(void *pContextIn)
{
	DWORD dummy;
	LMContext *pContext = (LMContext*)pContextIn;
	LMWorldBsp *pBsp;
	DLink *pCur, *pHead;
	DWORD i, startTime;

	dummy = 0;
	pBsp = pContext->m_pWorld->m_pWorldBsp;
	g_LMTextureMemory = 0;
	g_LMPageMemory = 0;
	g_LMTexelMemory = 0;

	startTime = timeGetTime();

	d3d_ResetLMPaging(pBsp);

	if (pBsp->m_nLeafLists > 0)
	{
		for (i=0; i < pBsp->m_nLeafs; i++)
		{
			FindObjInfo info;

			info.m_pLeaf = &pBsp->m_Leafs[i];
			g_pPageContext = pContext;
			info.m_pBsp = pBsp;
			g_pPageDummy = &dummy;
			info.m_NodeFn = (WalkFn)wt_AddNodeObjects;
			info.m_LeafFn = d3d_PageLeafPolies;
			wt_FindObjectsInVisibleArea(&info);
		}
	}
	else
	{
		for (i=0; i < pBsp->m_nPolies; i++)
		{
			if (!d3d_PageInPolyLM(pContext, &dummy, pBsp->m_Polies[i]))
			{
				d3d_FreeContextLightmaps(pContext);
				return(FALSE);
			}
		}
	}

	pHead = &pContext->m_pWorld->m_WorldModels;
	for (pCur=pHead->m_pNext; pCur != pHead; pCur=pCur->m_pNext)
	{
		pBsp = ((LMWorldData*)pCur->m_pData)->m_pWorldBsp;

		d3d_ResetLMPaging(pBsp);

		for (i=0; i < pBsp->m_nPolies; i++)
		{
			if (!d3d_PageInPolyLM(pContext, &dummy, pBsp->m_Polies[i]))
			{
				d3d_FreeContextLightmaps(pContext);
				return(FALSE);
			}
		}
	}

	d3d_FreeLMPageBits(pContext);

	AddDebugMessage(0, "Lightmaps paged in %.1f seconds.", (float)(timeGetTime() - startTime) * 0.001f);
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	The texture size for a lightmap size.
// ----------------------------------------------------------------------- //

__inline DWORD d3d_GetLMTextureSize(DWORD size)
{
	DWORD i;

	for (i=0; i < 4; i++)
	{
		if (size <= g_LMTextureSizes[i])
			return(g_LMTextureSizes[i]);
	}

	return(g_LMTextureSizes[3]);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_PageInPolyLM   [0x1002b280]
//
//	PURPOSE:	Finds room for the lightmap of a polygon, copies it to the
//				page and maps the vertices of the polygon into the page.
// ----------------------------------------------------------------------- //

BOOL d3d_PageInPolyLM(LMContext *pContext, DWORD *pDummy, LMPoly *pPoly)
{
	LMPixelFormat *pFormat;
	BYTE *pData;
	LMPage *pPage;
	DWORD x, y, testX, testY, size, width, height;
	DWORD i, j, count;
	BOOL bFits;
	DDSURFACEDESC2 ddsd;
	WORD *pDest, *pSrc, *pSrcEnd, *pLine;
	WORD pixel;
	LMPolyVertex *pVert, *pEnd;
	DVector vec;

	if (!(pPoly->m_pSurface->m_Flags & SURF_LIGHTMAP))
		return(TRUE);

	if (pPoly->m_bPaged)
		return(TRUE);

	pPoly->m_bPaged = TRUE;

	pFormat = g_pLMFormat;

	pData = pPoly->m_pLMData;
	if (!pData)
	{
		pPoly->m_pSurface->m_Flags &= ~SURF_LIGHTMAP;
		pPoly->m_pSurface->m_Flags |= SURF_NOLIGHTMAP;
		return(TRUE);
	}

	// Find room on a page.
	width = pData[0];
	height = pData[1];
	size = width * height;
	for (pPage=pContext->m_pPages; pPage; pPage=pPage->m_pNext)
	{
		// RETAIL BUG: this skips a page when its USED pixel count is
		// less than the size of the lightmap. Thus it does not look at a
		// new page until something else is on it.
		if (size > pPage->m_nUsed)
			continue;

		for (y=0; y < (LMPAGE_SIZE+1) - height; y += 4)
		{
			for (x=0; x < (LMPAGE_SIZE+1) - width; x += 4)
			{
				if (LMPAGE_TEST(pPage->m_pBits, x, y))
					continue;

				bFits = TRUE;
				for (testX=0; testX < width; testX += 4)
				{
					for (testY=0; testY < height; testY += 4)
					{
						if (LMPAGE_TEST(pPage->m_pBits, x+testX, y+testY))
						{
							bFits = FALSE;
							break;
						}
					}

					if (!bFits)
						break;
				}

				if (bFits)
					goto FoundSpace;
			}
		}
	}

	pPage = d3d_AddLMPage(pContext);
	if (!pPage)
		return(FALSE);

	x = 0;
	y = 0;

FoundSpace:;
	memset(&ddsd, 0, sizeof(ddsd));
	ddsd.dwSize = sizeof(ddsd);
	if (pPage->m_pSurface->Lock(NULL, &ddsd, DDLOCK_WAIT | DDLOCK_WRITEONLY, NULL) != DD_OK)
		return(FALSE);

	pLine = (WORD*)ddsd.lpSurface + (ddsd.lPitch >> 1) * y + x;
	pSrc = (WORD*)&pData[2];
	pSrcEnd = (WORD*)&pData[2 + pData[0] * pData[1] * 2];

	if (!pFormat->m_bIs565)
	{
		while (pSrc < pSrcEnd)
		{
			pDest = pLine;
			count = pData[0];
			while (count--)
			{
				pixel = *pSrc;
				*pDest = (WORD)(((pixel >> pFormat->m_RShiftR) << pFormat->m_RShiftL) & pFormat->m_RMask) |
					(WORD)(((pixel >> pFormat->m_GShiftR) << pFormat->m_GShiftL) & pFormat->m_GMask) |
					(WORD)(((pixel >> pFormat->m_BShiftR) << pFormat->m_BShiftL) & pFormat->m_BMask);
				pDest++;
				pSrc++;
			}

			pLine += ddsd.lPitch >> 1;
		}
	}
	else
	{
		while (pSrc < pSrcEnd)
		{
			pDest = pLine;
			count = pData[0];
			while (count--)
			{
				*pDest++ = *pSrc++;
			}

			pLine += ddsd.lPitch >> 1;
		}
	}

	pPage->m_pSurface->Unlock(NULL);

	// Mark the blocks.
	for (j=0; j < pData[1]; j++)
	{
		for (i=0; i < pData[0]; i++)
		{
			LMPAGE_SET(pPage->m_pBits, x+i, y+j);
			pPage->m_nUsed++;
		}
	}

	// Map the vertices into the page.
	pEnd = &pPoly->m_Vertices[pPoly->m_nVertices + pPoly->m_nExtraVertices];
	for (pVert=pPoly->m_Vertices; pVert != pEnd; pVert++)
	{
		vec = *pVert->m_Vec - pPoly->m_LMOrigin;

		pVert->m_LMU = pPoly->m_pSurface->P.Dot(vec) * (1.0f / 20.0f) + 0.5f;
		pVert->m_LMV = pPoly->m_pSurface->Q.Dot(vec) * (1.0f / 20.0f) + 0.5f;
		pVert->m_LMU = (pVert->m_LMU + (float)(long)x) * (1.0f / LMPAGE_SIZE);
		pVert->m_LMV = (pVert->m_LMV + (float)(long)y) * (1.0f / LMPAGE_SIZE);
	}

	pPoly->m_LMPageX = (BYTE)x;
	pPoly->m_LMPageY = (BYTE)y;
	pPoly->m_LMWidth = pPoly->m_pLMData[0];
	pPoly->m_LMHeight = pPoly->m_pLMData[1];

	g_LMTexelMemory += pData[0] * pData[1] * 2;
	g_LMTextureMemory += d3d_GetLMTextureSize(pData[0]) * d3d_GetLMTextureSize(pData[1]) * 2;

	pPoly->m_pLMPage = pPage;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	Forgets the pages of the polygons of a BSP.
// ----------------------------------------------------------------------- //

__inline void d3d_ClearLMPages(LMWorldBsp *pBsp)
{
	DWORD i;

	for (i=0; i < pBsp->m_nPolies; i++)
		pBsp->m_Polies[i]->m_pLMPage = NULL;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_FreeContextLightmaps   [0x1002b900]
//
//	PURPOSE:	Frees the lightmap pages of a context.
// ----------------------------------------------------------------------- //

void d3d_FreeContextLightmaps(void *pContextIn)
{
	LMContext *pContext = (LMContext*)pContextIn;
	LMPage *pPage, *pNext;
	DLink *pCur, *pHead;

	d3d_FreeLMPageBits(pContext);

	for (pPage=pContext->m_pPages; pPage; pPage=pNext)
	{
		pNext = pPage->m_pNext;

		if (pPage->m_pTexture)
			pPage->m_pTexture->Release();

		if (pPage->m_pSurface)
		{
			pPage->m_pSurface->Release();
			g_pStruct->m_Data48 -= pPage->m_TextureSize;
		}

		dfree(pPage);
	}

	pContext->m_pPages = NULL;

	d3d_ClearLMPages(pContext->m_pWorld->m_pWorldBsp);

	pHead = &pContext->m_pWorld->m_WorldModels;
	for (pCur=pHead->m_pNext; pCur != pHead; pCur=pCur->m_pNext)
		d3d_ClearLMPages(((LMWorldData*)pCur->m_pData)->m_pWorldBsp);
}
