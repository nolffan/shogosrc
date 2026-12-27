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
//   0x1002b280  1664  d3d_PageInPolyLM (register entry 0x1002b28c; it
//                     has the inline d3d_FindLMSpace: retail keeps x, y
//                     and the page in frame slots next to the surface
//                     description, because their addresses go to the
//                     inline)
//   0x1002b900   240  d3d_FreeContextLightmaps


// Includes...

#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "d3d_state.h"
#include "common_stuff.h"


// Defined in other files (to headers at integration)

// The pixel format of the lightmap pages (d3d_texture.cpp).
struct TextureFormat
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


// The world tree walk (worldtree.cpp).
#include "worldtree.h"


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

struct Leaf
{
	BYTE			m_Unknown0[0x20];
	LMPoly			**m_Polies;			// 0x20
	WORD			m_nPolies;			// 0x24
	WORD			m_FrameCode;		// 0x26
	BYTE			m_Unknown28[8];
};

struct WorldBsp
{
	BYTE			m_Unknown0[0x2c];
	DWORD			m_nLeafLists;		// 0x2c
	Leaf			*m_Leafs;			// 0x30
	DWORD			m_nLeafs;			// 0x34
	BYTE			m_Unknown38[0x4c-0x38];
	LMPoly			**m_Polies;			// 0x4c
	DWORD			m_nPolies;			// 0x50
};

struct LMWorldData
{
	WorldBsp		*m_pOriginalBsp;	// 0x00
	WorldBsp		*m_pWorldBsp;		// 0x04
};

struct LMMainWorld
{
	BYTE			m_Unknown0[4];
	WorldBsp		*m_pWorldBsp;		// 0x04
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
	memcpy(&ddsd.ddpfPixelFormat, &g_TextureFormats[TF_LIGHTMAP]->m_PF, sizeof(DDPIXELFORMAT));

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

void d3d_PageLeafPolies(Leaf *pLeaf, void *pUser)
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

__inline void d3d_ResetLMPaging(WorldBsp *pBsp)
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
//
//	Blood II: identical (the forms under BLOOD2). The note below is for Shogo.
//	NEAR:		The size is the same (1104 bytes). Only the schedule of the
//				FindObjInfo stores in the leaf loop is different. Retail
//				keeps the stores of m_pWorld and m_ObjListCB after the
//				stores of g_pPageContext and g_pPageDummy (source order),
//				and gives the two frame slots of &info and &dummy in the
//				opposite order. Tried: all orders of the six statements,
//				the leaf pointer in a local (kept: it puts the leaf load
//				first, as retail), an inline helper for the loop body,
//				the declaration order of dummy, volatile globals.
// Also tried: info at function scope, before and after dummy.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
// Pages in the polygons that the viewer can see from pLeaf.
__inline void d3d_PageLeaf(LMContext *pContext, DWORD *pDummy, WorldBsp *pBsp, Leaf *pLeaf)
{
	FindObjInfo info;

	g_pPageContext = pContext;
	g_pPageDummy = pDummy;
	info.m_pViewLeaf = pLeaf;
	info.m_pWorld = pBsp;
	info.m_LeafCB = d3d_PageLeafPolies;
	info.m_ObjListCB = wt_AddNodeObjects;
	wt_FindObjectsInVisibleArea(&info);
}
#endif

int d3d_CreateLightmapPages(void *pContextIn)
{
	DWORD dummy;
	LMContext *pContext = (LMContext*)pContextIn;
	WorldBsp *pBsp;
	DLink *pCur, *pHead;
	LMWorldData *pData;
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
#ifdef BLOOD2
			d3d_PageLeaf(pContext, &dummy, pBsp, &pBsp->m_Leafs[i]);
#else
			Leaf *pLeaf = &pBsp->m_Leafs[i];
			FindObjInfo info;

			info.m_pViewLeaf = pLeaf;
			g_pPageContext = pContext;
			info.m_pWorld = pBsp;
			g_pPageDummy = &dummy;
			info.m_ObjListCB = wt_AddNodeObjects;
			info.m_LeafCB = d3d_PageLeafPolies;
			wt_FindObjectsInVisibleArea(&info);
#endif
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
		pData = (LMWorldData*)pCur->m_pData;

		d3d_ResetLMPaging(pData->m_pWorldBsp);

		for (i=0; i < pData->m_pWorldBsp->m_nPolies; i++)
		{
			if (!d3d_PageInPolyLM(pContext, &dummy, pData->m_pWorldBsp->m_Polies[i]))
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
//	Finds room for a width x height lightmap on one of the pages, in steps
//	of 4 pixels.
// ----------------------------------------------------------------------- //

__inline BOOL d3d_FindLMSpace(LMPage **ppPages, DWORD width, DWORD height,
	int *pX, int *pY, LMPage **ppPage)
{
	LMPage *pPage;
	DWORD x, y, testX, testY, size;
	char bFits;

	size = width * height;
	for (pPage=*ppPages; pPage; pPage=pPage->m_pNext)
	{
		// RETAIL BUG: this skips a page when its USED pixel count is
		// less than the size of the lightmap. Thus it does not look at a
		// new page until something else is on it.
#ifdef LITHTECH_MODERN
		if (size > LMPAGE_SIZE*LMPAGE_SIZE - pPage->m_nUsed)
#else
		if (size > pPage->m_nUsed)
#endif
			continue;

		for (y=0; y < (LMPAGE_SIZE+1) - height; y += 4)
		{
			for (x=0; x < (LMPAGE_SIZE+1) - width; x += 4)
			{
				if (!LMPAGE_TEST(pPage->m_pBits, x, y))
				{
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
					{
						*pX = x;
						*pY = y;
						*ppPage = pPage;
						return(TRUE);
					}
				}
			}
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_PageInPolyLM   [0x1002b280]
//
//	PURPOSE:	Finds room for the lightmap of a polygon, copies it to the
//				page and maps the vertices of the polygon into the page.
//
//	Blood II: identical (the forms under BLOOD2). The note below is for Shogo.
//	NEAR:		The size is the same (1652 bytes, register entry
//				0x1002b28c). Two small differences: retail calculates pEnd
//				as nVertices*24 with shl/sub and then adds the polygon
//				(ours folds nVertices*3 into one lea), and one register
//				load before the format conversion loop is in a different
//				position. Tried: pEnd as one sum, in two steps, and as an
//				index loop.
// ----------------------------------------------------------------------- //

BOOL d3d_PageInPolyLM(LMContext *pContext, DWORD *pDummy, LMPoly *pPoly)
{
	TextureFormat *pFormat;
	BYTE *pData;
	LMPage *pPage;
	int y, x;
	DWORD i, j, count;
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

	pFormat = g_TextureFormats[TF_LIGHTMAP];

	pData = pPoly->m_pLMData;
	if (!pData)
	{
		pPoly->m_pSurface->m_Flags &= ~SURF_LIGHTMAP;
		pPoly->m_pSurface->m_Flags |= SURF_NOLIGHTMAP;
		return(TRUE);
	}

	if (!d3d_FindLMSpace(&pContext->m_pPages, pData[0], pData[1], &x, &y, &pPage))
	{
		pPage = d3d_AddLMPage(pContext);
		if (!pPage)
			return(FALSE);

#ifdef BLOOD2
		y = 0;
#endif
		x = 0;
#ifndef BLOOD2
		y = 0;
#endif
	}

	memset(&ddsd, 0, sizeof(ddsd));
	ddsd.dwSize = sizeof(ddsd);
	if (pPage->m_pSurface->Lock(NULL, &ddsd, DDLOCK_WAIT | DDLOCK_WRITEONLY, NULL) != DD_OK)
		return(FALSE);

	pLine = (WORD*)ddsd.lpSurface + ((ddsd.lPitch >> 1) * y + x);
	pSrc = (WORD*)&pData[2];
	pSrcEnd = (WORD*)&pData[2] + pData[0] * pData[1];

	if (pFormat->m_bIs565)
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
	else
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
#ifdef BLOOD2
	pEnd = (LMPolyVertex*)((BYTE*)pPoly->m_Vertices + pPoly->m_nVertices*sizeof(LMPolyVertex) + pPoly->m_nExtraVertices*sizeof(LMPolyVertex));
#else
	pEnd = &pPoly->m_Vertices[pPoly->m_nVertices] + pPoly->m_nExtraVertices;
#endif
	for (pVert=pPoly->m_Vertices; pVert != pEnd; pVert++)
	{
		VEC_SUB(vec, *pVert->m_Vec, pPoly->m_LMOrigin);

		pVert->m_LMU = VEC_DOT(pPoly->m_pSurface->P, vec) * (1.0f / 20.0f) + 0.5f;
		pVert->m_LMV = VEC_DOT(pPoly->m_pSurface->Q, vec) * (1.0f / 20.0f) + 0.5f;
		pVert->m_LMU += x;
		pVert->m_LMV += y;
		pVert->m_LMU *= (1.0f / LMPAGE_SIZE);
		pVert->m_LMV *= (1.0f / LMPAGE_SIZE);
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

__inline void d3d_ClearLMPages(WorldBsp *pBsp)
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
