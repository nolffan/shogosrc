// drawpolygrid.cpp -- poly grids.
//
// d3d.ren 0x10021bf0 .. 0x10023c50: 8 functions, 8288 bytes.
//
// Flags: /Qip /Ot /Oi (not the /O1 of the project). /Qip gives the
// register entry 0x10021d5c and puts the out-of-line COMDAT Mat_Identity
// before the first function. /Oi gives the inline fsqrt.
//
// Poly grids (the module table type 7: 0x10023c30, 0x10023bf0,
// 0x10021c30, 0x10021c60) and their draw.
//
// Evidence: Register entries 0x10021d5c called in 0x10021cf0 ..
// 0x10023b90. The module table functions are at both ends.
//
// Related source: PH drawpolygrid.cpp
//
// Functions (retail address, size, name):
//   0x10021bf0    64  Mat_Identity (COMDAT: the SDK matrix_ops.h __inline,
//                     not inlined in d3d_DrawPolyGrid)
//   0x10021c30    48  d3d_PolyGridPreFrame (module table type 7)
//   0x10021c60   144  d3d_ProcessPolyGrid (module table type 7)
//   0x10021cf0    96  d3d_DrawPolyGrids
//   0x10021d50  7744  d3d_DrawPolyGrid (register entry 0x10021d5c)
//   0x10023b90    96  d3d_DrawTranslucentPolyGrids
//   0x10023bf0    64  d3d_PolyGridModuleTerm (module table type 7)
//   0x10023c30    32  d3d_PolyGridModuleInit (module table type 7)
//
// 0x10023c50 is the first function of drawsky.cpp (it uses the sky list
// 0x1004777c).


// Includes...

#include <math.h>
#include "d3d_state.h"
#include "common_stuff.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The engine types (src/engine/inc/de_objects.h), as d3d.ren uses them.
struct LTObject
{
	BYTE		m_Pad00[0x28];
	DWORD		m_Flags;			// +0x28
	BYTE		m_Pad2C[0x33 - 0x2c];
	BYTE		m_ColorA;			// +0x33
	BYTE		m_Pad34[0x38 - 0x34];
	DVector		m_Pos;				// +0x38
	DRotation	m_Rotation;			// +0x44
	DVector		m_Scale;			// +0x54
	BYTE		m_Pad60[0x128 - 0x60];
};

// StdLith struct_bank.h.
typedef struct StructLink_t
{
	struct StructLink_t *m_pSLNext;
} StructLink;

typedef struct StructBank_t
{
	unsigned long	m_StructSize;
	unsigned long	m_AlignedStructSize;
	unsigned long	m_CacheSize;
	unsigned long	m_nPages;
	unsigned long	m_nTotalObjects;
	void			*m_PageHead;
	StructLink		*m_FreeListHead;
} StructBank;

int sb_AllocateNewStructPage(StructBank *pBank, unsigned long nAllocations);	// 0x100339b0 (StdLith)

inline void* sb_Allocate(StructBank *pBank)
{
	StructLink *pRet;

	pRet = pBank->m_FreeListHead;
	if(!pRet)
	{
		sb_AllocateNewStructPage(pBank, pBank->m_CacheSize);
		pRet = pBank->m_FreeListHead;
		if(!pRet)
			return 0;
	}

	pBank->m_FreeListHead = pRet->m_pSLNext;
	return pRet;
}

inline void sb_Free(StructBank *pBank, void *pObj)
{
	((StructLink*)pObj)->m_pSLNext = pBank->m_FreeListHead;
	pBank->m_FreeListHead = (StructLink*)pObj;
}

// A link of an object queue (0x10 bytes, from g_ObjectLinkBank).
struct ObjectLink
{
	DLink		m_Link;
	LTObject	*m_pObject;
};

// The view parameters of the frame (common_draw.cpp).
struct ViewParams
{
	BYTE		m_Pad000[0x88];
	float		m_NearZ;			// +0x88 (0x100455a4)
	BYTE		m_Pad08c[0x90 - 0x8c];
	float		m_FarZ;				// +0x90 (0x100455ac)
	BYTE		m_Pad094[0x11c - 0x94];
	DMatrix		m_mWorldToCamera;	// +0x11c
	DMatrix		m_mProjection;		// +0x15c (camera space to the screen; 0x10045678)
	BYTE		m_Pad19c[0x1dc - 0x19c];
	DMatrix		m_mFullTransform;	// +0x1dc (world space to the screen)
	float		m_ProjX;			// +0x21c (0x10045738)
	float		m_ProjXZ;			// +0x220
	float		m_ProjY;			// +0x224
	float		m_ProjYZ;			// +0x228
	float		m_ProjZZ;			// +0x22c
	float		m_ProjZ;			// +0x230
	BYTE		m_Pad234[0x2d0 - 0x234];
	DPlane		m_ClipPlanes[6];	// +0x2d0
};

// The engine's texture (only the fields used here).
struct SharedTexture
{
	BYTE		m_Pad00[8];
	RTexture	*m_pRenderData;		// +0x08
};

// A frame of a sprite animation.
struct SpriteEntry
{
	SharedTexture	*m_pTex;		// +0x00
};

// The sprite animation state of an object (0x14 bytes).
struct SpriteTracker
{
	void		*m_pSprite;			// +0x00
	void		*m_pCurAnim;		// +0x04
	SpriteEntry	*m_pCurFrame;		// +0x08
	DWORD		m_MsFrameRate;		// +0x0c
	DWORD		m_CurTime;			// +0x10
};

// OT_POLYGRID (de_objects.h PolyGrid), as this file uses it.
struct LTPolyGrid : public LTObject
{
	char			*m_Data;			// +0x128 (the heights: Width * Height bytes)
	WORD			*m_Indices;			// +0x12c (triangle list)
	void			*m_pSprite;			// +0x130
	SpriteTracker	m_SpriteTracker;	// +0x134
	SharedTexture	*m_pEnvMap;			// +0x148
	float			m_xPan;				// +0x14c
	float			m_yPan;				// +0x150
	float			m_xScale;			// +0x154
	float			m_yScale;			// +0x158
	DWORD			m_Unknown15c;		// +0x15c
	DWORD			m_nIndices;			// +0x160
	BYTE			m_Pad164[0x170 - 0x164];
	DWORD			m_Width;			// +0x170
	DWORD			m_Height;			// +0x174
	PGColor			m_ColorTable[256];	// +0x178
};

// The 32-byte TL vertex (D3DTLVERTEX, FVF 0x1c4).
#include "clipvert.h"

#define CPLANE_NEAR				0x01
#define CPLANE_FAR				0x02
#define CPLANE_LEFT				0x04
#define CPLANE_TOP				0x08
#define CPLANE_RIGHT			0x10
#define CPLANE_BOTTOM			0x20
#define CPLANE_ALL				0x3F

extern long			g_CV_DrawPolyGrids;			// 0x10041160 (common_stuff.cpp)
extern StructBank	g_ObjectLinkBank;			// 0x10045a98 (common_init.cpp (?))
extern BYTE			g_LightTableB[256];			// 0x10045eb0 (d3d_draw.cpp)
extern BYTE			g_LightTableG[256];			// 0x10045db0 (d3d_draw.cpp)
extern BYTE			g_LightTableR[256];			// 0x10045cb0 (d3d_draw.cpp)

int		d3d_SetTextureStage(SharedTexture *pTexture, DWORD iStage);			// 0x10007d10 (drawpsys_tri.cpp)
void	d3d_SetupTransform(DVector *pPos, float *pRot, DVector *pScale, DMatrix *pMat);	// 0x10007b20 (drawpsys_tri.cpp)

#ifndef BLOOD2
// drawmodel_tri.cpp: the six clippers.
int ClipNear(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10005f20
int ClipLeft(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100061f0
int ClipTop(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100064c0
int ClipRight(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006780
int ClipBottom(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006a40
int ClipFar(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006d10
#endif

// The shared header (0x1001d5f0, a COMDAT of an earlier object): takes the
// texture off the current texture stage.
inline void d3d_UnsetTexture()
{
	if(g_pCurTexture[g_CurTextureStage])
	{
		g_pD3DDevice->SetTexture(0, NULL);
		g_pCurTexture[g_CurTextureStage] = NULL;
	}
}


// Globals...

// The globals are static: .bss is then in the order of definition.
static DLink			g_SolidPolyGrids;				// 0x100466e0
static DLink			g_TranslucentPolyGrids;			// 0x100466ec
static float			g_fPolyGridAlphaScale;			// 0x100466f8
static float			g_fPolyGridVScale;				// 0x100466fc
#ifdef BLOOD2
// icl 3.0 puts .bss in the order of use. The order of these definitions
// gives the order of the stores in d3d_PolyGridModuleInit (0x1002cd40).
static ClipVert		*g_pPolyGridVerts;				// 0x10053730
static DWORD			g_nPolyGridVerts;				// 0x1005372c
static WORD			*g_pPolyGridIndices;			// 0x10053738
static DWORD			g_nPolyGridIndices;				// 0x10053734
#else
static DWORD			g_nPolyGridVerts;				// 0x10046700
#endif
static float			g_fPolyGridUScale;				// 0x10046704
static float			g_fPolyGridVOffset;				// 0x10046708
static float			g_fPolyGridUOffset;				// 0x1004670c
#ifndef BLOOD2
static ClipVert		*g_pPolyGridVerts;				// 0x10046710
static DWORD			g_nPolyGridIndices;				// 0x10046714
static WORD			*g_pPolyGridIndices;			// 0x10046718
#endif


// Inline functions...

// Returns FALSE if the sphere is outside a view plane. Clears the bit of
// each plane that the sphere is fully inside of.
inline BOOL d3d_ClipSphere(DVector *pPos, float radius, DPlane *pPlanes, DWORD *pClipFlags)
{
	int i;
	float dist;

	*pClipFlags = 0x3f;
	for(i=0; i < 6; pPlanes++, i++)
	{
		dist = DIST_TO_PLANE(*pPos, *pPlanes);
		if(dist < -radius)
			return FALSE;

		if(dist > radius)
			*pClipFlags &= ~(1 << i);
	}

	return TRUE;
}

// The texture of the stage in the chain of texture copies.
inline RTexture* d3d_FindStageTexture(RTexture *pTexture, DWORD iStage)
{
	while(pTexture)
	{
		if(pTexture->m_Stage == (BYTE)iStage)
			return pTexture;

		pTexture = pTexture->m_pNext;
	}

	return NULL;
}

// The same as d3d_SetTextureDirect (0x10007c60, texstage.cpp): puts the
// texture on its stage.
inline void d3d_SetStageTextureDirect(RTexture *pTexture)
{
	float *pScale;
	float fInvWidth, fInvHeight;

	g_pCurTexture[pTexture->m_Stage] = pTexture;
	if(pTexture->m_FrameCode != g_CurFrameCode)
	{
		dl_Remove(&pTexture->m_Link);
		dl_Insert(g_TextureList.m_pPrev, &pTexture->m_Link);
		g_pStruct->m_nTrisDrawn += pTexture->m_MemoryUse;
		pTexture->m_FrameCode = g_CurFrameCode;
	}

	g_pD3DDevice->SetTexture(pTexture->m_Stage, pTexture->m_pD3DTexture);

	fInvWidth = pTexture->m_fInvWidth;
	pScale = g_TextureScale[pTexture->m_Stage];
	fInvHeight = pTexture->m_fInvHeight;
	pScale[0] = fInvWidth;
	pScale[1] = fInvHeight;
	g_nTextureBinds++;
}

// The same as d3d_SetTextureStage (0x10007d10, texstage.cpp): puts the
// texture on the stage. Returns FALSE if it cannot make the RTexture.
inline BOOL d3d_SetStageTexture(SharedTexture *pTexture, DWORD iStage)
{
	RTexture *pRenderData, *pCur, *pNew;

	pRenderData = pTexture->m_pRenderData;
	if(pRenderData && (pCur = d3d_FindStageTexture(pRenderData, iStage)))
	{
		if(pCur == g_pCurTexture[iStage])
			return(TRUE);
	}
	else if(pRenderData = pTexture->m_pRenderData)
	{
		pNew = (RTexture*)d3d_SetTexture(pTexture, iStage, TRUE);
		if(!pNew)
			return(FALSE);

		pNew->m_pNext = pRenderData->m_pNext;
		pRenderData->m_pNext = pNew;
		pCur = pNew;
	}
	else
	{
		pCur = (RTexture*)d3d_SetTexture(pTexture, iStage, FALSE);
		if(!pCur)
			return(FALSE);
	}

	d3d_SetStageTextureDirect(pCur);
	return(TRUE);
}

#ifdef BLOOD2

// Blood II: the clippers are inline functions.
#include "clippoly.h"

#else

// Which frustum planes a triangle is fully outside of (1), cuts (2, with
// the planes that are still to clip in *pOutMask), or is inside of (0).
#define CLIP_TEST(bit, test, remaining) \
	if(nClipMask & (bit)) \
	{ \
		nInside = test(pV0) + test(pV1) + test(pV2); \
		if(nInside == 0) \
			return 1; \
		if(nInside != 3) \
		{ \
			*pOutMask = nClipMask & (remaining); \
			return 2; \
		} \
	}

#define INSIDE_NEAR(v)		((v)->m_vPos.z >= g_ViewParams.m_NearZ)
#define INSIDE_LEFT(v)		(-(v)->m_vPos.z < (v)->m_vPos.x)
#define INSIDE_TOP(v)		((v)->m_vPos.y < (v)->m_vPos.z)
#define INSIDE_RIGHT(v)		((v)->m_vPos.x < (v)->m_vPos.z)
#define INSIDE_BOTTOM(v)	(-(v)->m_vPos.z < (v)->m_vPos.y)
#define INSIDE_FAR(v)		((v)->m_vPos.z <= g_ViewParams.m_FarZ)

inline BYTE d3d_ClassifyTriangle(DWORD nClipMask, DWORD *pOutMask,
	ClipVert *pV0, ClipVert *pV1, ClipVert *pV2)
{
	int nInside;

	CLIP_TEST(CPLANE_NEAR,		INSIDE_NEAR,	0x3f)
	CLIP_TEST(CPLANE_LEFT,		INSIDE_LEFT,	0x3e)
	CLIP_TEST(CPLANE_TOP,		INSIDE_TOP,		0x3a)
	CLIP_TEST(CPLANE_RIGHT,		INSIDE_RIGHT,	0x32)
	CLIP_TEST(CPLANE_BOTTOM,	INSIDE_BOTTOM,	0x22)
	CLIP_TEST(CPLANE_FAR,		INSIDE_FAR,		0x02)

	return 0;
}

// Clips a polygon against the planes in nClipFlags, into the clip
// scratch buffer. FALSE when nothing is left.
inline BOOL ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
{
	ClipVert *pOut;
	ClipVert *pVerts;
	int nVerts;
	BYTE nearPlane, leftPlane, topPlane, rightPlane, bottomPlane, farPlane;

	pOut = g_pClipScratch;
	nVerts = *pnVerts;
	pVerts = *ppVerts;

	if(nClipFlags & CPLANE_NEAR)
	{
		if(!ClipNear(&nearPlane, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_LEFT)
	{
		if(!ClipLeft(&leftPlane, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_TOP)
	{
		if(!ClipTop(&topPlane, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_RIGHT)
	{
		if(!ClipRight(&rightPlane, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_BOTTOM)
	{
		if(!ClipBottom(&bottomPlane, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}
	if(nClipFlags & CPLANE_FAR)
	{
		if(!ClipFar(&farPlane, &pVerts, &nVerts, &pOut))
			return(FALSE);
	}

	*pnVerts = nVerts;
	*ppVerts = pVerts;
	return(TRUE);
}

#endif

// A camera-space vertex to the screen.
#ifdef LITHTECH_MODERN
inline void d3d_ProjectVert(ClipVert *pVert, ViewParams *pParams)
{
	float rhw;

	rhw = 1.0f / pVert->m_vPos.z;
	pVert->m_fRHW = rhw;
	pVert->m_vPos.x = (pVert->m_vPos.x*pParams->m_ProjX + pVert->m_vPos.z*pParams->m_ProjXZ) * rhw;
	pVert->m_vPos.y = (pVert->m_vPos.y*pParams->m_ProjY + pVert->m_vPos.z*pParams->m_ProjYZ) * rhw;
	pVert->m_vPos.z = rhw * (pVert->m_vPos.z*pParams->m_ProjZZ + pParams->m_ProjZ);
}
#else
inline void d3d_ProjectVert(ClipVert *pVert)
{
	float rhw;

	rhw = 1.0f / pVert->m_vPos.z;
	pVert->m_fRHW = rhw;
	pVert->m_vPos.x = (pVert->m_vPos.x*g_ViewParams.m_ProjX + pVert->m_vPos.z*g_ViewParams.m_ProjXZ) * rhw;
	pVert->m_vPos.y = (pVert->m_vPos.y*g_ViewParams.m_ProjY + pVert->m_vPos.z*g_ViewParams.m_ProjYZ) * rhw;
	pVert->m_vPos.z = rhw * (pVert->m_vPos.z*g_ViewParams.m_ProjZZ + g_ViewParams.m_ProjZ);
}
#endif

// Transforms the positions of the vertices in place.
inline void d3d_TransformVerts(ClipVert *pVerts, DWORD nVerts, DMatrix *pMat)
{
	if(nVerts)
	{
		do
		{
			MatVMul_InPlace_H(pMat, &pVerts->m_vPos);
			pVerts++;
		}
		while(--nVerts);
	}
}


// Functions...

void d3d_DrawPolyGrid(LTObject *pObject, ViewParams *pParams, DWORD bForceClip);

static void MakeVertUnsigned(LTPolyGrid *pGrid, ClipVert *pVert, float fU, float fV, DWORD height);
static void MakeVertSigned(LTPolyGrid *pGrid, ClipVert *pVert, float fU, float fV, int height);
static void MakeEnvMapCoords(LTPolyGrid *pGrid);


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_PolyGridPreFrame   [0x10021c30]
// ----------------------------------------------------------------------- //

void d3d_PolyGridPreFrame()
{
	dl_TieOff(&g_TranslucentPolyGrids);
	dl_TieOff(&g_SolidPolyGrids);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProcessPolyGrid   [0x10021c60]
//
//	PURPOSE:	Puts a visible poly grid in one of the two queues.
// ----------------------------------------------------------------------- //

void d3d_ProcessPolyGrid(LTObject *pObject)
{
	DLink *pList;
	ObjectLink *pLink;

	if(g_CV_DrawPolyGrids)
	{
		if(pObject->m_ColorA == 255)
			pList = &g_SolidPolyGrids;
		else
			pList = &g_TranslucentPolyGrids;

		pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
		pLink->m_pObject = pObject;
		pLink->m_Link.m_pData = pLink;
		dl_Insert(pList, &pLink->m_Link);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawPolyGrids   [0x10021cf0]
// ----------------------------------------------------------------------- //

void d3d_DrawPolyGrids()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;

	if(g_SolidPolyGrids.m_pNext == &g_SolidPolyGrids)
		return;

	pCur = g_SolidPolyGrids.m_pNext;
	while(pCur != &g_SolidPolyGrids)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		d3d_DrawPolyGrid(pLink->m_pObject, &g_ViewParams, 0);
		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(&g_SolidPolyGrids);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawPolyGrid   [0x10021d50]
//
//	PURPOSE:	Draws one poly grid. A second pass draws it with its
//				environment map. bForceClip is 1 from 0x10013057 (the sky
//				view), 0 from the queues.
//
// NEAR (Blood II, 0x1002a360): 9427 of 9444 bytes, 58 different mnemonics.
// The calls and the flow are the same. The schedule of the scale and the
// stack slots of the arguments of ClipPoly are different.
//
// NEAR (Shogo, with /Qip /Ot /Oi): 7267 bytes, retail 7732 (from the
// register entry). The inlining is different. Retail calls Mat_Identity
// (0x10021bf0) and d3d_UnsetTexture (0x1001d5f0), and calls MatMul
// (0x100093b0) three times but expands the last MatMul inline. Retail
// expands the texture bind of the environment map in full. Ours expands
// Mat_Identity and d3d_UnsetTexture, calls all four MatMul, and calls
// dl_Insert and d3d_SetTextureDirectInline out of line.
//
// Measured: the inliner has a size budget for the caller. When the three
// MatVMul_InPlace_H expansions are removed (a test only), the compiler
// expands the mFull MatMul, calls the other three MatMul and calls
// Mat_Identity, as retail does. Then the Mat_Identity COMDAT is the first
// code section of the object and is identical at 0x10021bf0. With two of
// the three removed, nothing changes. Thus the retail source is smaller
// in the inliner's measure, but the difference is not known. The flags
// (/Oi, /O2, /Ob1, /Ob2, no /Ot) do not change it.
// ----------------------------------------------------------------------- //

void d3d_DrawPolyGrid(LTObject *pObject, ViewParams *pParams, DWORD bForceClip)
{
	LTPolyGrid *pGrid;
	DMatrix mCentre, mTransform, mTemp, mCamera, mTemp2, mFull;
	ClipVert tri[3];
	ClipVert *pClipVerts, *pVert, *pVerts;
	int nClipVerts;
	DWORD clipFlags, outMask;
	DVector vDims, vScale;
	float fDimX, fDimZ, fU, fV;
	DWORD nHeight, nVerts, i, x, y, nTris, nIndicesPerRow;
	BOOL bClip;
	BOOL bEnvPass;
	int status;
	char *pRow, *pData;
	BYTE *pURow, *pUData;
	WORD *pRowIndices, *pIndices, *pOut;

	pGrid = (LTPolyGrid*)pObject;
	if(!pGrid->m_Data)
		return;

	// The bounding sphere.
	fDimX = (float)pGrid->m_Width * 0.5f;
	fDimZ = (float)pGrid->m_Height * 0.5f;
	vDims.x = fDimX * pGrid->m_Scale.x;
	vDims.y = 128.0f * pGrid->m_Scale.y;
	vDims.z = fDimZ * pGrid->m_Scale.z;
	if(!d3d_ClipSphere(&pGrid->m_Pos, VEC_MAG(vDims) + 1.0f, pParams->m_ClipPlanes, &clipFlags))
		return;

	// The texture.
	if(!pGrid->m_pSprite || !pGrid->m_SpriteTracker.m_pCurFrame ||
		!pGrid->m_SpriteTracker.m_pCurFrame->m_pTex ||
		!d3d_SetStageTexture(pGrid->m_SpriteTracker.m_pCurFrame->m_pTex, g_CurTextureStage))
	{
		d3d_UnsetTexture();
	}

	g_fPolyGridUScale = g_TextureScale[0][0] / pGrid->m_xScale;
	g_fPolyGridVScale = g_TextureScale[0][1] / pGrid->m_yScale;
	g_fPolyGridUOffset = pGrid->m_xPan * g_TextureScale[0][0];
	g_fPolyGridVOffset = g_TextureScale[0][1] * pGrid->m_yPan;
	g_fPolyGridVScale *= pGrid->m_Scale.z;
	pGrid->m_Flags |= FLAG_INTERNAL1;
	bClip = (clipFlags & CPLANE_ALL) != 0;
	g_fPolyGridUScale *= pGrid->m_Scale.x;
	bEnvPass = FALSE;
	g_fPolyGridUScale *= (float)pGrid->m_Width / (float)(pGrid->m_Width - 1);
	g_fPolyGridVScale *= (float)pGrid->m_Height / (float)(pGrid->m_Height - 1);
	vScale.x = ((float)(pGrid->m_Width + 1) * pGrid->m_Scale.x) / (float)pGrid->m_Width;
	vScale.y = pGrid->m_Scale.y;
	g_fPolyGridAlphaScale = (float)pGrid->m_ColorA * (1.0f / 255.0f);
	vScale.z = ((float)(pGrid->m_Height + 1) * pGrid->m_Scale.z) / (float)pGrid->m_Height;
	// The transformation. The grid is centred on the object.
	d3d_SetupTransform(&pGrid->m_Pos, (float*)&pGrid->m_Rotation, &vScale, &mTransform);
	Mat_Identity(&mCentre);
	mCentre.m[0][3] = -((float)(pGrid->m_Width - 1) * 0.5f);
	mCentre.m[2][3] = -((float)(pGrid->m_Height - 1) * 0.5f);
	if(pGrid->m_Flags & 2)
		mCentre.m[1][3] = -128.0f;

	MatMul(&mTemp, &pParams->m_mWorldToCamera, &mTransform);
	MatMul(&mCamera, &mTemp, &mCentre);

	// The vertex buffer.
	nVerts = pGrid->m_Width * pGrid->m_Height;
	if(nVerts > g_nPolyGridVerts)
	{
		dfree(g_pPolyGridVerts);
		g_pPolyGridVerts = (ClipVert*)dalloc(nVerts * sizeof(ClipVert));
		if(!g_pPolyGridVerts)
		{
			g_nPolyGridVerts = 0;
			return;
		}

		g_nPolyGridVerts = nVerts;
	}

	for(;;)
	{
		if(!(pGrid->m_Flags & 0x20) || bEnvPass)
		{
			// Make the vertices.
			nHeight = pGrid->m_Height;
			fV = 0.0f;
			pVert = pVerts = g_pPolyGridVerts;
			if(pGrid->m_Flags & 2)
			{
				// Unsigned heights.
				pURow = (BYTE*)pGrid->m_Data;
				for(y=nHeight; y; y--)
				{
					fU = 0.0f;
					pUData = pURow;
					for(x=pGrid->m_Width; x; x--)
					{
						MakeVertUnsigned(pGrid, pVert, fU, fV, *pUData);
						fU += 1.0f;
						pUData++;
						pVert++;
					}

					fV += 1.0f;
					pURow += pGrid->m_Width;
				}
			}
			else
			{
				// Signed heights.
				pRow = pGrid->m_Data;
				for(y=nHeight; y; y--)
				{
					fU = 0.0f;
					pData = pRow;
					for(x=pGrid->m_Width; x; x--)
					{
						MakeVertSigned(pGrid, pVert, fU, fV, *pData);
						fU += 1.0f;
						pData++;
						pVert++;
					}

					fV += 1.0f;
					pRow += pGrid->m_Width;
				}
			}

			// The environment map coordinates of the inner vertices.
			if(bEnvPass)
				MakeEnvMapCoords(pGrid);

			if(bForceClip || bClip)
			{
				// RETAIL BUG: the old index buffer is not freed.
				if(pGrid->m_nIndices > g_nPolyGridIndices)
				{
#ifdef LITHTECH_MODERN
					dfree(g_pPolyGridIndices);
#endif
					g_pPolyGridIndices = (WORD*)dalloc(pGrid->m_nIndices * sizeof(WORD));
					if(!g_pPolyGridIndices)
					{
						g_nPolyGridIndices = 0;
						return;
					}

					g_nPolyGridIndices = pGrid->m_nIndices;
				}

				// The vertices to camera space.
				d3d_TransformVerts(pVerts, nVerts, &mCamera);

				// Clip and draw the triangles that the frustum cuts. Keep
				// the others.
				nIndicesPerRow = (pGrid->m_Width * 3 - 3) * 2;
				nTris = (pGrid->m_Width - 1) * 2;
				pRowIndices = pGrid->m_Indices;
				pOut = g_pPolyGridIndices;
				for(y=pGrid->m_Height - 1; y; y--)
				{
					pIndices = pRowIndices;
					for(i=nTris; i; i--)
					{
						status = d3d_ClassifyTriangle(clipFlags, &outMask,
							&pVerts[pIndices[0]], &pVerts[pIndices[1]], &pVerts[pIndices[2]]);
						if(status == 0)
						{
							pOut[0] = pIndices[0];
							pOut[1] = pIndices[1];
							pOut[2] = pIndices[2];
							pOut += 3;
						}
						else if(status != 1)
						{
							tri[0] = pVerts[pIndices[0]];
							tri[1] = pVerts[pIndices[1]];
							tri[2] = pVerts[pIndices[2]];

							pClipVerts = tri;
							nClipVerts = 3;
							if(ClipPoly(outMask, &pClipVerts, &nClipVerts))
							{
								pVert = pClipVerts;
								x = nClipVerts;
								while(x)
								{
									x--;
#ifdef LITHTECH_MODERN
									d3d_ProjectVert(pVert, pParams);
#else
									d3d_ProjectVert(pVert);
#endif
									pVert++;
								}

								g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN,
									D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_SPECULAR|D3DFVF_TEX1,
									pClipVerts, nClipVerts,
									D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
							}
						}

						pIndices += 3;
					}

					pRowIndices += nIndicesPerRow;
				}

				// The kept triangles. RETAIL BUG (?): this projection and the
				// one of the clipped triangles use g_ViewParams, not pParams.
				if(pOut - g_pPolyGridIndices > 0)
				{
					pVert = pVerts;
					for(i=nVerts; i; i--)
					{
#ifdef LITHTECH_MODERN
						pVert->m_fRHW = MatVMul_InPlace_H(&pParams->m_mProjection, &pVert->m_vPos);
#else
						pVert->m_fRHW = MatVMul_InPlace_H(&g_ViewParams.m_mProjection, &pVert->m_vPos);
#endif
						pVert++;
					}

					g_pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST,
						D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_SPECULAR|D3DFVF_TEX1,
						pVerts, nVerts, g_pPolyGridIndices, pOut - g_pPolyGridIndices,
						D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
				}
			}
			else
			{
				// Nothing to clip: project all the vertices and draw the
				// grid with one call.
				MatMul(&mTemp2, &pParams->m_mFullTransform, &mTransform);
				MatMul(&mFull, &mTemp2, &mCentre);

				pVert = pVerts;
				for(i=nVerts; i; i--)
				{
					pVert->m_fRHW = MatVMul_InPlace_H(&mFull, &pVert->m_vPos);
					pVert++;
				}

				if(pGrid->m_nIndices)
				{
					g_pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST,
						D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_SPECULAR|D3DFVF_TEX1,
						pVerts, nVerts, pGrid->m_Indices, pGrid->m_nIndices,
						D3DDP_DONOTCLIP|D3DDP_DONOTUPDATEEXTENTS|D3DDP_DONOTLIGHT);
				}
			}
		}

		// A second pass with the environment map.
		if(!pGrid->m_pEnvMap || bEnvPass ||
			!d3d_SetStageTexture(pGrid->m_pEnvMap, g_CurTextureStage))
			return;

		bEnvPass = TRUE;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	MakeVertUnsigned (static)
//
//	PURPOSE:	Makes the vertex of an unsigned height.
// ----------------------------------------------------------------------- //

static void MakeVertUnsigned(LTPolyGrid *pGrid, ClipVert *pVert, float fU, float fV, DWORD height)
{
	PGColor *pColor;
	float u, v;

	pColor = &pGrid->m_ColorTable[height];
	pVert->m_vPos.y = (float)height;
	pVert->m_vPos.x = fU;
	pVert->m_vPos.z = fV;
	u = (fU + g_fPolyGridUOffset) * g_fPolyGridUScale;
	v = (fV + g_fPolyGridVOffset) * g_fPolyGridVScale;
	pVert->m_Color[2] = g_LightTableR[(BYTE)pColor->x];
	pVert->m_Color[1] = g_LightTableG[(BYTE)pColor->y];
	pVert->m_Color[0] = g_LightTableB[(BYTE)pColor->z];
	pVert->m_Color[3] = (BYTE)(pColor->a * g_fPolyGridAlphaScale);
	pVert->m_fU = u;
	pVert->m_fV = v;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	MakeVertSigned (static)
//
//	PURPOSE:	Makes the vertex of a signed height.
// ----------------------------------------------------------------------- //

static void MakeVertSigned(LTPolyGrid *pGrid, ClipVert *pVert, float fU, float fV, int height)
{
	PGColor *pColor;
	float u, v;

	pColor = &pGrid->m_ColorTable[height + 128];
	pVert->m_vPos.y = (float)height;
	pVert->m_vPos.x = fU;
	pVert->m_vPos.z = fV;
	u = (fU + g_fPolyGridUOffset) * g_fPolyGridUScale;
	v = (fV + g_fPolyGridVOffset) * g_fPolyGridVScale;
	pVert->m_Color[2] = g_LightTableR[(BYTE)pColor->x];
	pVert->m_Color[1] = g_LightTableG[(BYTE)pColor->y];
	pVert->m_Color[0] = g_LightTableB[(BYTE)pColor->z];
	pVert->m_Color[3] = (BYTE)(pColor->a * g_fPolyGridAlphaScale);
	pVert->m_fU = u;
	pVert->m_fV = v;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	MakeEnvMapCoords (static)
//
//	PURPOSE:	Makes the environment map coordinates of the inner vertices.
// ----------------------------------------------------------------------- //

static void MakeEnvMapCoords(LTPolyGrid *pGrid)
{
	ClipVert *pRowVerts, *pVert;
	char *pRow, *pData;
	DWORD x, y;
	int nHeight;
	float fDX, fDZ, fScale;

	pRowVerts = g_pPolyGridVerts + pGrid->m_Width + 1;
	pRow = pGrid->m_Data + pGrid->m_Width + 1;
	for(y=pGrid->m_Height - 2; y; y--)
	{
		pVert = pRowVerts;
		pData = pRow;
		for(x=pGrid->m_Width - 2; x; x--)
		{
			// RETAIL BUG: these are sums of the heights, not
			// differences. Thus they do not give the slope.
			nHeight = *pData;
			fDX = (float)(nHeight + pData[-1]);
			fDZ = (float)(*pData + *(pData - pGrid->m_Width));
			fScale = 1.0f / (float)sqrt(fDX*fDX + fDZ*fDZ);
			pVert->m_fU = fDX * fScale + 0.5f;
			pVert->m_fV = fDZ * fScale + 0.5f;
			pData++;
			pVert++;
		}

		pRowVerts += pGrid->m_Width;
		pRow += pGrid->m_Width;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawTranslucentPolyGrids   [0x10023b90]
// ----------------------------------------------------------------------- //

void d3d_DrawTranslucentPolyGrids()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;

	if(g_TranslucentPolyGrids.m_pNext == &g_TranslucentPolyGrids)
		return;

	pCur = g_TranslucentPolyGrids.m_pNext;
	while(pCur != &g_TranslucentPolyGrids)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		d3d_DrawPolyGrid(pLink->m_pObject, &g_ViewParams, 0);
		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(&g_TranslucentPolyGrids);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_PolyGridModuleTerm   [0x10023bf0]
// ----------------------------------------------------------------------- //
//
// The order of the four stores is the retail order of the statements
// (the order of PolyGridModuleInit): icl writes them in the reverse
// order. With the other order each zero went to another of the four
// globals first (the data-table check, 2026-12-22); the result is the
// same.

void d3d_PolyGridModuleTerm()
{
	dfree(g_pPolyGridVerts);
	dfree(g_pPolyGridIndices);
	g_pPolyGridVerts = NULL;
	g_nPolyGridVerts = 0;
	g_pPolyGridIndices = NULL;
	g_nPolyGridIndices = 0;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_PolyGridModuleInit   [0x10023c30]
// ----------------------------------------------------------------------- //

void d3d_PolyGridModuleInit()
{
	g_pPolyGridVerts = NULL;
	g_nPolyGridVerts = 0;
	g_pPolyGridIndices = NULL;
	g_nPolyGridIndices = 0;
}
