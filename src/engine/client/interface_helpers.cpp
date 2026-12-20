//------------------------------------------------------------------
//
//	FILE	  : interface_helpers.cpp
//
//	PURPOSE	  : The rectangle and 2D clip helpers of the interface
//              surfaces (ClientDE's surface functions), and the scan
//              line functions of the warps.
//
//	NOTE	  : Client.exe only: 0x42e1a0..0x42f520 (11 functions).
//              SPLIT.md gave 0x42e190..0x42f521: 0x42e190 is
//              in_CreateInputMgr of input.cpp. 0x42e856 is not a
//              function (a row inside cr_ClipWarpPoly).
//
//              The code is the code of the LithTech 3.x engine
//              (kernel/src/sys/win/interface_helpers.cpp), with 16-bit
//              pixels only. The names in the RETURN_ERROR strings are
//              the 3.x names (cis_DrawWarp, ...). The names of the
//              functions here are the names that clientde_impl.cpp
//              (P2) declares, so that Client.exe links. The 3.x names
//              are in the comment of each function. Rename them both
//              at integration.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "../d3d/renderstruct.h"


// Defined in other files (to headers at integration)

	// The surface record (clientde_impl.cpp).
	struct CisSurface : public CGLLNode		// +0x00 m_pGPrev, +0x04 m_pGNext
	{
		DWORD			*m_pBackup;			// +0x08 the pixels when the renderer is away
		void			*m_hBuffer;			// +0x0c the buffer of the renderer
		DDWORD			m_Width;			// +0x10
		DDWORD			m_Height;			// +0x14
		DDWORD			m_Pitch;			// +0x18 in pixels
		DDWORD			m_Flags;			// +0x1c
		HDECOLOR		m_TransparentColor;	// +0x20
		void			*m_pUserData;		// +0x24
	};

	// clientde_impl.cpp declares the destination point of cr_ClipRect
	// with this type. The function writes a whole DRect into it.
	struct CisPoint
	{
		int x, y;
	};

	extern CisSurface	g_ScreenSurface;		// Client 0x48a730 (clientde_impl.cpp)
	extern RenderStruct	*g_pCisRender;			// Client 0x48a870 (clientde_impl.cpp)
	extern D_WORD		g_TransparentColor16;	// Client 0x48a72c (clientde_impl.cpp)
	extern D_WORD		g_FillColor16;			// Client 0x48a85a (clientde_impl.cpp)


// LockScreen returns a byte (Client 0x42eb9a: test al,al).
typedef DBOOL (*LockScreenFn)(int left, int top, int right, int bottom, void **pData, long *pPitch);


// Lock a surface or the screen. The pitch is in pixels. The same
// inline function as in clientde_impl.cpp.
inline D_WORD* cis_Lock(CisSurface *pSurface, DDWORD *pPitch)
{
	void *pData;
	long pitch;

	if (!g_pCisRender)
		return DNULL;

	if (pSurface == &g_ScreenSurface)
	{
		if (!((LockScreenFn)g_pCisRender->LockScreen)(0, 0, g_ScreenSurface.m_Width, g_ScreenSurface.m_Height, &pData, &pitch))
			return DNULL;

		*pPitch = (DDWORD)pitch >> 1;
		return (D_WORD*)pData;
	}
	else
	{
		*pPitch = pSurface->m_Pitch;
		return (D_WORD*)g_pCisRender->LockSurface(pSurface->m_hBuffer);
	}
}

inline void cis_Unlock(CisSurface *pSurface)
{
	if (pSurface == &g_ScreenSurface)
		g_pCisRender->UnlockScreen();
	else
		g_pCisRender->UnlockSurface(pSurface->m_hBuffer);
}


// The edge tables of a warp: one entry for each line.
#define WARP_FIXED				long
#define WARP_FIXED_SHIFT		16
#define FLOAT_TO_WARP_FIXED(x)	(WARP_FIXED)(x * (float)(1<<WARP_FIXED_SHIFT))

struct WarpCoords
{
	short		m_DestX;
	WARP_FIXED	m_SourceX, m_SourceY;	// Fixed point source X and Y.
};

#define MAX_WARP_POINTS		10


// ---------------------------------------------------------------------------------------- //
// Functions.
// ---------------------------------------------------------------------------------------- //

// Client 0x42e1a0. 3.x: cis_RectIntersection.
int cr_ClipFillRect(DRect *pDest, int *pRect1In, DRect *pRect2)
{
	DRect *pRect1 = (DRect*)pRect1In;

	pDest->left = DMAX(pRect1->left, pRect2->left);
	pDest->top = DMAX(pRect1->top, pRect2->top);
	pDest->right = DMIN(pRect1->right, pRect2->right);
	pDest->bottom = DMIN(pRect1->bottom, pRect2->bottom);

	// Test for rejection..
	if(pDest->left >= pDest->right) return FALSE;
	if(pDest->top >= pDest->bottom) return FALSE;

	return TRUE;
}


// Client 0x42e210. 3.x: cis_ClipRectsScaled.
int cr_ClipScaleRects(
	int srcWidth, int srcHeight, int sLeft, int sTop, int sRight, int sBottom,
	int destWidth, int destHeight, int dLeft, int dTop, int dRight, int dBottom,
	DRect *pSrcRect, DRect *pDestRect)
{
	int diff;
	float xRatio, yRatio;

	if(sLeft < 0) sLeft = 0;
	if(sRight > srcWidth) sRight = srcWidth;
	if(sTop < 0) sTop = 0;
	if(sBottom > srcHeight) sBottom = srcHeight;

	if(sRight < sLeft) return FALSE;
	if(sBottom < sTop) return FALSE;

	xRatio = (float)(sRight - sLeft) / (dRight - dLeft);
	yRatio = (float)(sBottom - sTop) / (dBottom - dTop);

	if(dLeft < 0)
	{
		sLeft -= (int)((float)dLeft * xRatio);
		dLeft = 0;
	}

	if(dTop < 0)
	{
		sTop -= (int)((float)dTop * yRatio);
		dTop = 0;
	}

	diff = dRight - destWidth;
	if(diff > 0)
	{
		sRight -= (int)((float)diff * xRatio);
		dRight = destWidth;
	}

	diff = dBottom - destHeight;
	if(diff > 0)
	{
		sBottom -= (int)((float)diff * yRatio);
		dBottom = destHeight;
	}

	if(sRight > srcWidth) sRight = srcWidth;
	if(sBottom > srcHeight) sBottom = srcHeight;

	if(sLeft >= sRight) return FALSE;
	if(sTop >= sBottom) return FALSE;

	if(dLeft >= destWidth)	return FALSE;
	if(dTop >= destHeight)	return FALSE;

	pSrcRect->left = sLeft;
	pSrcRect->top = sTop;
	pSrcRect->right = sRight;
	pSrcRect->bottom = sBottom;

	pDestRect->left = dLeft;
	pDestRect->top = dTop;
	pDestRect->right = dRight;
	pDestRect->bottom = dBottom;

	if(pDestRect->right < 0) return FALSE;
	if(pDestRect->bottom < 0) return FALSE;

	return TRUE;
}


// Client 0x42e3d0. 3.x: cis_ClipRectsNonScaled.
int cr_ClipRect(
	int srcWidth, int srcHeight, int sLeft, int sTop, int sRight, int sBottom,
	int destWidth, int destHeight, int dLeft, int dTop, DRect *pSrcRect, CisPoint *pDestPt)
{
	DRect *pDestRect = (DRect*)pDestPt;
	int diff;

	if(sLeft < 0)
	{
		dLeft -= sLeft;
		sLeft = 0;
	}

	if(sTop < 0)
	{
		dTop -= sTop;
		sTop = 0;
	}

	if(dLeft < 0)
	{
		sLeft -= dLeft;
		dLeft = 0;
	}

	if(dTop < 0)
	{
		sTop -= dTop;
		dTop = 0;
	}

	diff = (dLeft + (sRight - sLeft)) - destWidth;
	if(diff > 0)
	{
		sRight -= diff;
	}

	diff = (dTop + (sBottom - sTop)) - destHeight;
	if(diff > 0)
	{
		sBottom -= diff;
	}

	if(sRight > srcWidth) sRight = srcWidth;
	if(sBottom > srcHeight) sBottom = srcHeight;

	if(sLeft >= sRight) return FALSE;
	if(sTop >= sBottom) return FALSE;

	if(dLeft >= destWidth)	return FALSE;
	if(dTop >= destHeight)	return FALSE;

	pSrcRect->left = sLeft;
	pSrcRect->top = sTop;
	pSrcRect->right = sRight;
	pSrcRect->bottom = sBottom;

	pDestRect->left = dLeft;
	pDestRect->top = dTop;
	pDestRect->right = dLeft + (sRight - sLeft);
	pDestRect->bottom = dTop + (sBottom - sTop);

	if(pDestRect->right < 0) return FALSE;
	if(pDestRect->bottom < 0) return FALSE;

	return TRUE;
}


// Client 0x42e4c0. 3.x: cis_GetWarpCoordinates.
void cr_SetupWarp(void *pLeftEdges, void *pRightEdges,
	DWarpPt *pCoords, int nCoords, int *pMinY, int *pMaxY)
{
	WarpCoords *pLeftCoords = (WarpCoords*)pLeftEdges;
	WarpCoords *pRightCoords = (WarpCoords*)pRightEdges;
	int i;
	DWarpPt *pPrevPt, *pCurPt, *pMinPt, *pMaxPt;
	WarpCoords *pWarpCoordPos, *pWarpCoordEndPos;
	DDWORD y1, y2, minY, maxY;

	float curDestX, destXInc;

	WARP_FIXED curSourceX, curSourceY;
	WARP_FIXED sourceXInc, sourceYInc;


	*pMinY = 5000;
	*pMaxY = 0;

	pPrevPt = &pCoords[nCoords - 1];
	for(i=0; i < nCoords; i++)
	{
		pCurPt = &pCoords[i];

		y1 = (DDWORD)pPrevPt->dest_y;
		y2 = (DDWORD)pCurPt->dest_y;

		if(y1 < y2)
		{
			// Right edge.
			minY = y1;
			maxY = y2;
			pMinPt = pPrevPt;
			pMaxPt = pCurPt;
			pWarpCoordPos = &pRightCoords[minY];
		}
		else
		{
			// Left edge.
			minY = y2;
			maxY = y1;
			pMinPt = pCurPt;
			pMaxPt = pPrevPt;
			pWarpCoordPos = &pLeftCoords[minY];
		}

		if(minY < (DDWORD)*pMinY) *pMinY = minY;
		if(maxY > (DDWORD)*pMaxY) *pMaxY = maxY;

		if((maxY - minY) > 0)
		{
			// Setup the increments.
			curDestX = pMinPt->dest_x;
			destXInc = (pMaxPt->dest_x - pMinPt->dest_x) / (pMaxPt->dest_y - pMinPt->dest_y);

			curSourceX = FLOAT_TO_WARP_FIXED(pMinPt->source_x);
			curSourceY = FLOAT_TO_WARP_FIXED(pMinPt->source_y);
			sourceXInc = FLOAT_TO_WARP_FIXED((pMaxPt->source_x - pMinPt->source_x) / (pMaxPt->dest_y - pMinPt->dest_y));
			sourceYInc = FLOAT_TO_WARP_FIXED((pMaxPt->source_y - pMinPt->source_y) / (pMaxPt->dest_y - pMinPt->dest_y));

			pWarpCoordEndPos = pWarpCoordPos + (maxY - minY);
			while(pWarpCoordPos < pWarpCoordEndPos)
			{
				pWarpCoordPos->m_DestX = (short)curDestX;
				pWarpCoordPos->m_SourceX = curSourceX;
				pWarpCoordPos->m_SourceY = curSourceY;

				++pWarpCoordPos;
				curDestX += destXInc;
				curSourceX += sourceXInc;
				curSourceY += sourceYInc;
			}
		}

		pPrevPt = pCurPt;
	}
}



// All the clipping macros and data..

static float g_RectTop;													// Client 0x48b608
static DWarpPt g_WPClipBuckets[2][MAX_WARP_POINTS+50];					// Client 0x48b610
static float g_RectLeft, g_RectRight;									// Client 0x48bd90, 0x48bd94
static int g_CurClipBucket;												// Client 0x48bd98
static float g_RectBottom;												// Client 0x48bd9c

class CLeftWarpTest		{ public: BOOL operator()(DWarpPt &pt) {return pt.dest_x >= g_RectLeft;} };
class CTopWarpTest		{ public: BOOL operator()(DWarpPt &pt) {return pt.dest_y >= g_RectTop;} };
class CRightWarpTest	{ public: BOOL operator()(DWarpPt &pt) {return pt.dest_x < g_RectRight;} };
class CBottomWarpTest	{ public: BOOL operator()(DWarpPt &pt) {return pt.dest_y < g_RectBottom;} };

#define DO_WARPCLIP(pt1, pt2, destCoord1, destCoord2, coord) \
	float t = (coord - pt1.destCoord1) / (pt2.destCoord1 - pt1.destCoord1);\
	pOut->destCoord1 = coord;\
	pOut->destCoord2 = pt1.destCoord2 + (pt2.destCoord2 - pt1.destCoord2) * t;\
	pOut->source_x = pt1.source_x + (pt2.source_x - pt1.source_x) * t;\
	pOut->source_y = pt1.source_y + (pt2.source_y - pt1.source_y) * t;

class CLeftWarpClip {
	public:
		void operator()(DWarpPt &pPt1, DWarpPt &pPt2, DWarpPt *pOut)
		{
			DO_WARPCLIP(pPt1, pPt2, dest_x, dest_y, g_RectLeft);
		}
};

// The retail code does not expand these two in line (Client
// 0x42ea90, 0x42eaf0): they are not defined in the class.
class CRightWarpClip {
	public:
		void operator()(DWarpPt &pPt1, DWarpPt &pPt2, DWarpPt *pOut);
};

class CTopWarpClip {
	public:
		void operator()(DWarpPt &pPt1, DWarpPt &pPt2, DWarpPt *pOut);
};

class CBottomWarpClip {
	public:
		void operator()(DWarpPt &pPt1, DWarpPt &pPt2, DWarpPt *pOut)
		{
			DO_WARPCLIP(pPt1, pPt2, dest_y, dest_x, g_RectBottom);
		}
};


// The instance of the bottom edge is not inline: Client 0x42f390.
template<class test, class clip>
inline BOOL WarpPolyClip(test tester, clip clipper, DWarpPt* &pVerts, int &nVerts)
{
	int i;
	int bInside[50];
	int nInside=0;
	DWarpPt *pPrev, *pCur, *pOldOut, *pOut;
	int iPrev, iCur;

	for( i=0; i < nVerts; i++ )
	{
		bInside[i] = !!(tester(pVerts[i]));
		nInside += bInside[i];
	}

	if( nInside == 0 )
	{
		return FALSE;
	}
	else if( nInside != nVerts )
	{
		pOldOut = pOut = g_WPClipBuckets[g_CurClipBucket];
		g_CurClipBucket = !g_CurClipBucket;

		iPrev = nVerts - 1;
		pPrev = pVerts + iPrev;
		for( iCur=0; iCur < nVerts; iCur++ )
		{
			pCur = pVerts + iCur;

			if( bInside[iPrev] )
				*pOut++ = *pPrev;

			if( bInside[iPrev] != bInside[iCur] )
			{
				clipper(*pPrev, *pCur, pOut);
				++pOut;
			}

			iPrev = iCur;
			pPrev = pCur;
		}

		nVerts = pOut - pOldOut;
		pVerts = pOldOut;
	}

	return TRUE;
}


// Client 0x42e620. 3.x: cis_Clip2dPoly.
int cr_ClipWarpPoly(DWarpPt **ppVerts, int *pnVerts, float rectLeft, float rectTop,
	float rectRight, float rectBottom)
{
	g_RectLeft = rectLeft;
	g_RectTop = rectTop;
	g_RectRight = rectRight;
	g_RectBottom = rectBottom;

	g_CurClipBucket = 0;

	if(!WarpPolyClip(CLeftWarpTest(), CLeftWarpClip(), *ppVerts, *pnVerts)) return FALSE;
	if(!WarpPolyClip(CTopWarpTest(), CTopWarpClip(), *ppVerts, *pnVerts)) return FALSE;
	if(!WarpPolyClip(CRightWarpTest(), CRightWarpClip(), *ppVerts, *pnVerts)) return FALSE;
	if(!WarpPolyClip(CBottomWarpTest(), CBottomWarpClip(), *ppVerts, *pnVerts)) return FALSE;

	return TRUE;
}


// Client 0x42ea90.
void CRightWarpClip::operator()(DWarpPt &pPt1, DWarpPt &pPt2, DWarpPt *pOut)
{
	DO_WARPCLIP(pPt1, pPt2, dest_x, dest_y, g_RectRight);
}


// Client 0x42eaf0.
void CTopWarpClip::operator()(DWarpPt &pPt1, DWarpPt &pPt2, DWarpPt *pOut)
{
	DO_WARPCLIP(pPt1, pPt2, dest_y, dest_x, g_RectTop);
}


// The pixel functions of the three warps.
class DrawerCopy
{
public:
	static void Process(D_WORD *pDest, D_WORD src)
	{
		*pDest = src;
	}
};

class DrawerTransparent
{
public:
	static void Process(D_WORD *pDest, D_WORD src)
	{
		if(src != g_TransparentColor16)
			*pDest = src;
	}
};

class DrawerTransparentSolidColor
{
public:
	static void Process(D_WORD *pDest, D_WORD src)
	{
		if(src != g_TransparentColor16)
			*pDest = g_FillColor16;
	}
};


// The body of the three warps. Returns TRUE if there is an error.
template<class Drawer>
inline BOOL cis_DrawWarp_T(CisSurface *pDest, CisSurface *pSrc,
	WarpCoords *pLeftCoords, WarpCoords *pRightCoords, DDWORD minY, DDWORD maxY,
	Drawer *drawerType)
{
	WarpCoords *pLeft, *pRight, *pTempLeft, *pTempRight;
	D_WORD *pSrcData, *pDestData, *pDestPos, *pDestEnd;
	DDWORD y;
	WARP_FIXED curSourceX, curSourceY, sourceXInc, sourceYInc;
	long spanWidth;
	DDWORD srcPitch, destPitch;
	BOOL bError;


	bError = TRUE;
	pSrcData = cis_Lock(pSrc, &srcPitch);
	if(pSrcData)
	{
		pDestData = cis_Lock(pDest, &destPitch);
		if(pDestData)
		{
			bError = FALSE;

			pLeft = pLeftCoords + minY;
			pRight = pRightCoords + minY;

			for(y=minY; y < maxY; y++)
			{
				if(pRight->m_DestX != pLeft->m_DestX)
				{
					spanWidth = pRight->m_DestX - pLeft->m_DestX;

					if(spanWidth > 0)
					{
						pTempLeft = pLeft;
						pTempRight = pRight;
					}
					else
					{
						pTempLeft = pRight;
						pTempRight = pLeft;
						spanWidth = -spanWidth;
					}

					curSourceX = pTempLeft->m_SourceX;
					curSourceY = pTempLeft->m_SourceY;
					sourceXInc = (pTempRight->m_SourceX - curSourceX) / spanWidth;
					sourceYInc = (pTempRight->m_SourceY - curSourceY) / spanWidth;

					pDestPos = &pDestData[y*destPitch + pTempLeft->m_DestX];
					pDestEnd = pDestPos + spanWidth;
					while(pDestPos < pDestEnd)
					{
						Drawer::Process(pDestPos, pSrcData[(curSourceY>>WARP_FIXED_SHIFT)*srcPitch + (curSourceX>>WARP_FIXED_SHIFT)]);
						++pDestPos;
						curSourceX += sourceXInc;
						curSourceY += sourceYInc;
					}
				}

				++pLeft;
				++pRight;
			}

			cis_Unlock(pDest);
		}

		cis_Unlock(pSrc);
	}

	return bError;
}


// Client 0x42eb50. 3.x: cis_DrawWarp.
DRESULT cr_WarpNormal(CisSurface *pDest, CisSurface *pSrc, void *pLeftCoords, void *pRightCoords, int minY, int maxY)
{
	if(cis_DrawWarp_T(pDest, pSrc, (WarpCoords*)pLeftCoords, (WarpCoords*)pRightCoords,
		minY, maxY, (DrawerCopy*)DNULL))
		RETURN_ERROR(1, cis_DrawWarp, LT_ERROR)
	else
		return LT_OK;
}


// Client 0x42ee10. 3.x: cis_DrawWarpTransparent.
DRESULT cr_WarpTransparent(CisSurface *pDest, CisSurface *pSrc, void *pLeftCoords, void *pRightCoords, int minY, int maxY)
{
	if(cis_DrawWarp_T(pDest, pSrc, (WarpCoords*)pLeftCoords, (WarpCoords*)pRightCoords,
		minY, maxY, (DrawerTransparent*)DNULL))
		RETURN_ERROR(1, cis_DrawWarpTransparent, LT_ERROR)
	else
		return LT_OK;
}


// Client 0x42f0d0. 3.x: cis_DrawWarpSolidColor.
DRESULT cr_WarpSolidColor(CisSurface *pDest, CisSurface *pSrc, void *pLeftCoords, void *pRightCoords, int minY, int maxY)
{
	if(cis_DrawWarp_T(pDest, pSrc, (WarpCoords*)pLeftCoords, (WarpCoords*)pRightCoords,
		minY, maxY, (DrawerTransparentSolidColor*)DNULL))
		RETURN_ERROR(1, cis_DrawWarpSolidColor, LT_ERROR)
	else
		return LT_OK;
}
