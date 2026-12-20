// drawsprite.cpp -- sprites: the queues and the draw.
//
// soft.ren 0x1001dbf0 .. 0x10021a20: 9 functions, 15920 bytes.
//
// Sprites (the module table type 3: 0x10021850, 0x10021880) and their
// draw: the two sprite queues (FLAG_SPRITECHROMAKEY, drawn with the solid
// objects, and the others, drawn after the poly grids), the flat sprite
// draw 0x1001f540 and the rotatable sprite draw 0x1001de80.
//
// Evidence: The module table (OT_SPRITE). The cvars DrawSprites and the
// mipmap distances. The order is that of d3d.ren drawsprite.cpp.
// 0x1001de80, 0x1001dc90 and 0x1001f540 have only a register entry: they
// are static, and the file is compiled with /Qip (icl's register calling
// convention). The .bss 0x1005c1d0 .. 0x1005c1eb is used only here.
//
// The csv rows 0x10020600 and 0x10020bb9 are blocks inside 0x1001f540.
//
// Flags: /Qip (register entry of the static functions) and /Qrcd (the
// float-to-int conversions are a plain fistp, without fldcw). Without
// /Qip the static functions get a stack entry and the inline helpers are
// not expanded.
//
// NEAR: 0x1001de80 (ours 5728 bytes) and 0x1001f540 (ours 9232 bytes)
// have the retail structure, but the register allocation and the x87
// schedule are different. The other 7 functions are identical
// (0x1001dc90 is one alignment byte shorter: identical code).
//
// Related source: d3d.ren drawsprite.cpp; PH drawsprite.cpp
//
// Functions (retail address, size, name):
//   0x1001dbf0    96  MatVMul (SDK matrix_ops.h, COMDAT)
//   0x1001dc50    64  soft_GetMipmapLevel
//   0x1001dc90   496  soft_GetSpriteColor (static)
//   0x1001de80  5824  soft_DrawRotatableSprite (static)     NEAR
//   0x1001f540  8976  soft_DrawSprite (static)              NEAR
//   0x10021850    48  soft_SpritePreFrame (module table type 3)
//   0x10021880   128  soft_ProcessSprite (module table type 3)
//   0x10021900   144  soft_DrawChromakeySprites
//   0x10021990   144  soft_DrawSprites


// Includes...

#include <windows.h>
#include <math.h>


#include "../../Shogo/AppHeaders/basetypes_de.h"


// Inline functions of the SDK...


inline long RoundFloatToLong(float val)
{
	long ret;

	__asm
	{
		fld		val
		fistp	ret
	}

	return(ret);
}


// Defines...

#define FLAG_ROTATEABLESPRITE	(1<<3)
#define FLAG_SPRITECHROMAKEY	(1<<4)
#define FLAG_GLOWSPRITE			(1<<5)
#define FLAG_SPRITEBIAS			(1<<6)
#define FLAG_NOLIGHT			(1<<9)

#define INVALID_HPOLY			0xFFFFFFFF

// The clip planes of g_ClipFlags.
#define CPLANE_NEAR				0x01
#define CPLANE_FAR				0x02
#define CPLANE_LEFT				0x04
#define CPLANE_TOP				0x08
#define CPLANE_RIGHT			0x10
#define CPLANE_BOTTOM			0x20
#define CPLANE_ALL				0x3F

#define SPRITE_RADIUS_SCALE		362.03867f		// 256 * sqrt(2)
#define SPRITE_MINZ				7.0f
#define SPRITE_POSITION_ZBIAS	-20.0f

#define MAX_SPRITE_CLIPVERTS	300

#define CLR(p, i)	(((unsigned char*)&(p)->m_Color)[i])


// Structures...

// The engine's texture (only the address is used here).
struct SharedTexture;

// A frame of a sprite animation.
struct SpriteEntry
{
	SharedTexture	*m_pTex;		// +0x00
};

// The engine object (de_objects.h), as this file uses it.
struct LTObject
{
	char		m_Pad00[0x28];
	DWORD		m_Flags;			// +0x28
	DWORD		m_UserFlags;		// +0x2c
	BYTE		m_ColorR;			// +0x30
	BYTE		m_ColorG;			// +0x31
	BYTE		m_ColorB;			// +0x32
	BYTE		m_ColorA;			// +0x33
	void		*m_Attachments;		// +0x34
	DVector		m_Pos;				// +0x38
	float		m_Rotation[4];		// +0x44
	DVector		m_Scale;			// +0x54
	char		m_Pad60[0x128 - 0x60];
};

// OT_SPRITE (de_objects.h SpriteInstance).
struct SpriteInstance : public LTObject
{
	void		*m_pSprite;			// +0x128 (SpriteTracker)
	void		*m_pCurAnim;		// +0x12c
	SpriteEntry	*m_pCurFrame;		// +0x130
	DWORD		m_MsFrameRate;		// +0x134
	DWORD		m_CurTime;			// +0x138
	DWORD		m_ClipperPoly;		// +0x13c (HPOLY)
};

// The vertex of the software rasterizer (32 bytes). It has the layout of
// a D3DTLVERTEX, but +0x14 is not used.
struct ClipVert
{
	DVector			m_vPos;				// +0x00
	float			m_fRHW;				// +0x0c
	DWORD			m_Color;			// +0x10 (b, g, r, a)
	DWORD			m_Unused;			// +0x14
	float			m_fU;				// +0x18 (in texels)
	float			m_fV;				// +0x1c (in texels)
};

// A fixed array of clip vertices. The constructor is not defined in this
// file: the calls go to 0x10005e50, the empty constructor of drawsky.cpp
// (ICF folds the instances). With /Qip, a definition here is inline.
template<class T, int N>
class CFixedArray
{
public:
				CFixedArray(int nElements);

	T			m_Array[N];
};

// A color as the vertices use it.
struct SpriteColor
{
	BYTE		b, g, r, a;
};

// A mipmap of a software texture (12 bytes).
struct SoftMip
{
	DWORD		m_Width;			// +0x00
	DWORD		m_Height;			// +0x04
	void		*m_pData;			// +0x08
};

struct SoftTextureData
{
	char		m_Pad00[0x14];
	SoftMip		m_Mips[1];			// +0x14
};

// The current texture of soft_texture.cpp.
struct SoftTexture
{
	SoftTextureData	*m_pData;		// +0x00
	DWORD			m_iMip;			// +0x04
};

// common_draw.cpp: the view state (only the fields used here).
struct ViewParams
{
	char		m_Pad00[0x88];
	float		m_NearZ;			// +0x88
	float		m_Pad8C;
	float		m_FarZ;				// +0x90
	char		m_Pad94[0x11c - 0x94];
	DMatrix		m_mWorldToCamera;	// +0x11c
	DMatrix		m_mProjection;		// +0x15c (camera space to the screen)
	char		m_Pad19c[0x1dc - 0x19c];
	DMatrix		m_mFullTransform;	// +0x1dc (world space to the screen)
	float		m_ProjX;			// +0x21c
	float		m_ProjXZ;			// +0x220
	float		m_ProjY;			// +0x224
	float		m_ProjYZ;			// +0x228
	float		m_ProjZZ;			// +0x22c
	float		m_ProjZ;			// +0x230
	char		m_Pad234[0x2d0 - 0x234];
	DPlane		m_ClipPlanes[6];	// +0x2d0
	char		m_Pad330[0x3b4 - 0x330];
	DVector		m_Pos;				// +0x3b4
};

// The world's light grid (one sample of 4 bytes per cell: b, g, r, a).
struct LightGridInfo
{
	BYTE			*m_pData;		// +0x00
	unsigned long	m_n04;			// +0x04
	int				m_nYStride;		// +0x08
	unsigned long	m_n0c;			// +0x0c
	unsigned long	m_n10;			// +0x10
	int				m_nMaxX;		// +0x14
	int				m_nMaxY;		// +0x18
	int				m_nMaxZ;		// +0x1c
	int				m_nZStride;		// +0x20
	DVector			m_vCellSize;	// +0x24
	DVector			m_vScale;		// +0x30
	DVector			m_vBase;		// +0x3c
};

// The world of the scene (common_draw.cpp g_pRenderWorld).
struct RenderWorld
{
	char				m_Pad00[0x2c];
	LightGridInfo		m_LightGrid;	// +0x2c
};

// The scene description of the engine (only +0x0c here).
struct SceneDesc
{
	char		m_Pad00[0x0c];
	DWORD		*m_pTicks_Render_Sprites;	// +0x0c
};

// A link of an object queue (0x10 bytes, from g_ObjectLinkBank).
struct ObjectLink
{
	DLink		m_Link;
	LTObject	*m_pObject;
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

// The counters (counter.h). m_Data is two DWORDs: the counter of the
// sprite queue draws is at a 4-byte (not 8-byte) frame offset.
class CBaseCounter
{
public:
					CBaseCounter(DWORD startMode=0);	// 0x10004e40
	DWORD			m_Data[2];		// LARGE_INTEGER
};

void	cnt_StartCounter(CBaseCounter *pCounter);		// 0x10004e10
DWORD	cnt_EndCounter(CBaseCounter *pCounter);			// 0x10004e30

int sb_AllocateNewStructPage(StructBank *pBank, unsigned long nAllocations);	// 0x100285d0 (StdLith)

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


// Defined in other files (to headers at integration)

// The polygon fill callbacks of soft_DrawPoly.
struct SpanEdge;
struct SpanGradients;
typedef void (*PolyFillFn)(SpanEdge *pSpans, int yMin, int yMax, WORD id, BYTE alpha, int bAlpha, SpanGradients *pGrad);

extern long				g_CV_DrawSprites;			// 0x1003714c (common_stuff.cpp)
extern float			g_CV_MipMapDist[3];			// 0x10037130 (common_stuff.cpp)
extern SoftTexture	*g_pCurTexture;				// 0x10037b20 (soft_texture.cpp)
extern DWORD			g_ClipFlags;				// 0x1003b3f4 (common_draw.cpp)
extern ClipVert			*g_pClipScratch;			// 0x1003b3f8 (common_draw.cpp)
extern ViewParams		g_ViewParams;				// 0x1003b3fc (common_draw.cpp)
extern DWORD			g_nClipTests;				// 0x1003b898 (common_draw.cpp)
extern DVector			g_vLightScale;				// 0x1003b8d4 (common_draw.cpp)
extern RenderWorld		*g_pRenderWorld;			// 0x1003b900 (common_draw.cpp)
extern SceneDesc		*g_pSceneDesc;				// 0x1003b908 (common_draw.cpp)
extern StructBank		g_ObjectLinkBank;			// 0x1003b978 (common_init.cpp)
extern long				g_CV_DrawFlat;				// 0x1003ba00 (common_stuff.cpp ?)

void	soft_GetDynamicLightColor(LTObject *pObject, DVector *pColor);		// 0x10001000 (common_draw.cpp)
void	soft_GetLightGridColor(LightGridInfo *pGrid, DVector *pPos, BYTE *pColor);	// 0x1000e300 (soft_model.cpp)
void	MatVMul_InPlace_3x3(DMatrix *pMat, DVector *pSrc);					// 0x1000eb50 (soft_model.cpp)
void	soft_ProjectVert(ClipVert *pVert, ViewParams *pParams);			// 0x10012a30 (tagnodes.cpp)
void	soft_TransformVert(ClipVert *pVert, ViewParams *pParams);				// 0x10012aa0 (tagnodes.cpp)
void	soft_DrawPoly(ClipVert *pVerts, int nVerts, WORD id, BYTE alpha, int bAlpha, PolyFillFn fn);	// 0x10014780 (soft_context.cpp)
void	soft_DrawSolidSpans(SpanEdge *pSpans, int yMin, int yMax, WORD id, BYTE alpha, int bAlpha, SpanGradients *pGrad);	// 0x10014f50 (soft_frame.cpp)
int		soft_SetTexture(void *pTexture, int iStage, int iMipmap);		// 0x10025720 (soft_texture.cpp)
void	soft_DrawDitheredSpans(SpanEdge *pSpans, int yMin, int yMax, WORD id, BYTE alpha, int bAlpha, SpanGradients *pGrad);	// 0x10025f20 (soft_dither.cpp)

// drawpolygrid.cpp: the COMDAT copies of the header functions.
int		soft_ClipSphere(DVector *pPos, float fRadius, DPlane *pPlanes, DWORD *pClipFlags);	// 0x1001ac70
void	soft_SetupTransform(DVector *pPos, float *pRot, DVector *pScale, DMatrix *pMat);		// 0x1001acf0
void	soft_TransformVerts(ClipVert *pVerts, DWORD nVerts, DMatrix *pMat);					// 0x1001ae20


// Globals...

// The corners of the rotatable sprite in the order that the view sees
// them, from the front and from the back.
DWORD		g_SpriteFrontOrder[4] = {0, 1, 2, 3};	// 0x10037ad0
DWORD		g_SpriteBackOrder[4] = {3, 2, 1, 0};	// 0x10037ae0

// The sprite queues (.bss is in the reverse order of definition).
DWORD		g_bChromakeySprites;	// 0x1005c1e8 (written, not read)
DLink		g_Sprites;				// 0x1005c1dc
DLink		g_ChromakeySprites;		// 0x1005c1d0 (FLAG_SPRITECHROMAKEY)


// Inline functions...

// A clipper: clips the polygon *ppVerts (*pnVerts vertices) against one
// plane into *ppOut. Returns FALSE when nothing is left.
#define CLIP_PLANE(INSIDE, EDGE) \
{ \
	unsigned long inside[50]; \
	ClipVert *pV, *pEnd, *pPrev, *pCur, *pOutStart, *pOut; \
	unsigned long *pFlag; \
	long nInside, i, iPrev; \
	float t; \
 \
	nInside = 0; \
	++g_nClipTests; \
 \
	pV = *ppV; \
	pEnd = pV + *pnV; \
	pFlag = inside; \
	for (; pV != pEnd; ++pV) \
	{ \
		unsigned long bIn = INSIDE; \
 \
		*pFlag = bIn; \
		nInside += bIn; \
		pFlag++; \
	} \
 \
	if (nInside == 0) \
		return; \
 \
	if (nInside != *pnV) \
	{ \
		pOutStart = *ppO; \
		iPrev = *pnV - 1; \
		pPrev = &(*ppV)[iPrev]; \
		for (i = 0; i < *pnV; i++) \
		{ \
			pCur = &(*ppV)[i]; \
 \
			if (inside[iPrev]) \
				*(*ppO)++ = *pPrev; \
 \
			if (inside[iPrev] != inside[i]) \
			{ \
				pOut = *ppO; \
				EDGE \
				pOut->m_fU = (pCur->m_fU - pPrev->m_fU) * t + pPrev->m_fU; \
				pOut->m_fV = (pCur->m_fV - pPrev->m_fV) * t + pPrev->m_fV; \
				CLR(pOut, 2) = (unsigned char)RoundFloatToLong(CLR(pPrev, 2) + (CLR(pCur, 2) - CLR(pPrev, 2)) * t); \
				CLR(pOut, 1) = (unsigned char)RoundFloatToLong(CLR(pPrev, 1) + (CLR(pCur, 1) - CLR(pPrev, 1)) * t); \
				CLR(pOut, 0) = (unsigned char)RoundFloatToLong(CLR(pPrev, 0) + (CLR(pCur, 0) - CLR(pPrev, 0)) * t); \
				CLR(pOut, 3) = (unsigned char)RoundFloatToLong(CLR(pPrev, 3) + (CLR(pCur, 3) - CLR(pPrev, 3)) * t); \
				++(*ppO); \
			} \
 \
			iPrev = i; \
			pPrev = pCur; \
		} \
 \
		*pnV = *ppO - pOutStart; \
		*ppV = pOutStart; \
		*ppO += *pnV; \
	} \
}

#define EDGE_NEAR \
	t = (g_ViewParams.m_NearZ - pPrev->m_vPos.z) / (pCur->m_vPos.z - pPrev->m_vPos.z); \
	pOut->m_vPos.x = (pCur->m_vPos.x - pPrev->m_vPos.x) * t + pPrev->m_vPos.x; \
	pOut->m_vPos.y = (pCur->m_vPos.y - pPrev->m_vPos.y) * t + pPrev->m_vPos.y; \
	pOut->m_vPos.z = g_ViewParams.m_NearZ;

#define EDGE_FAR \
	t = (g_ViewParams.m_FarZ - pPrev->m_vPos.z) / (pCur->m_vPos.z - pPrev->m_vPos.z); \
	pOut->m_vPos.x = (pCur->m_vPos.x - pPrev->m_vPos.x) * t + pPrev->m_vPos.x; \
	pOut->m_vPos.y = (pCur->m_vPos.y - pPrev->m_vPos.y) * t + pPrev->m_vPos.y; \
	pOut->m_vPos.z = g_ViewParams.m_FarZ;

#define EDGE_LEFT \
	{ \
		float fZ; \
		t = -(pPrev->m_vPos.x + pPrev->m_vPos.z) / (pCur->m_vPos.x - pPrev->m_vPos.x + pCur->m_vPos.z - pPrev->m_vPos.z); \
		pOut->m_vPos.y = (pCur->m_vPos.y - pPrev->m_vPos.y) * t + pPrev->m_vPos.y; \
		fZ = (pCur->m_vPos.z - pPrev->m_vPos.z) * t + pPrev->m_vPos.z; \
		pOut->m_vPos.z = fZ; \
		pOut->m_vPos.x = -fZ; \
	}

#define EDGE_TOP \
	{ \
		float fZ; \
		t = -(pPrev->m_vPos.y - pPrev->m_vPos.z) / ((pCur->m_vPos.y - pPrev->m_vPos.y) - pCur->m_vPos.z + pPrev->m_vPos.z); \
		pOut->m_vPos.x = (pCur->m_vPos.x - pPrev->m_vPos.x) * t + pPrev->m_vPos.x; \
		fZ = (pCur->m_vPos.z - pPrev->m_vPos.z) * t + pPrev->m_vPos.z; \
		pOut->m_vPos.z = fZ; \
		pOut->m_vPos.y = fZ; \
	}

#define EDGE_RIGHT \
	{ \
		float fZ; \
		t = -(pPrev->m_vPos.x - pPrev->m_vPos.z) / ((pCur->m_vPos.x - pPrev->m_vPos.x) - pCur->m_vPos.z + pPrev->m_vPos.z); \
		pOut->m_vPos.y = (pCur->m_vPos.y - pPrev->m_vPos.y) * t + pPrev->m_vPos.y; \
		fZ = (pCur->m_vPos.z - pPrev->m_vPos.z) * t + pPrev->m_vPos.z; \
		pOut->m_vPos.z = fZ; \
		pOut->m_vPos.x = fZ; \
	}

#define EDGE_BOTTOM \
	{ \
		float fZ; \
		t = -(pPrev->m_vPos.y + pPrev->m_vPos.z) / (pCur->m_vPos.y - pPrev->m_vPos.y + pCur->m_vPos.z - pPrev->m_vPos.z); \
		pOut->m_vPos.x = (pCur->m_vPos.x - pPrev->m_vPos.x) * t + pPrev->m_vPos.x; \
		fZ = (pCur->m_vPos.z - pPrev->m_vPos.z) * t + pPrev->m_vPos.z; \
		pOut->m_vPos.z = fZ; \
		pOut->m_vPos.y = -fZ; \
	}

// Clips the polygon pVerts (nVerts vertices) against the planes in
// nClipFlags, into the clip scratch buffer. When nothing is left, it
// returns from the function that uses it. (An inline ClipPoly as in
// d3d.ren, with its clippers inline.)
#define CLIP_POLY(nClipFlags, ppVerts, pnVerts) \
	{ \
		ClipVert *pOut; \
		ClipVert *pVerts; \
		int nVerts; \
		ClipVert **ppV = &pVerts; \
		int *pnV = &nVerts; \
		ClipVert **ppO = &pOut; \
 \
		pOut = g_pClipScratch; \
		nVerts = *(pnVerts); \
		pVerts = *(ppVerts); \
 \
		if((nClipFlags) & CPLANE_NEAR) \
			CLIP_PLANE((pV->m_vPos.z >= g_ViewParams.m_NearZ), EDGE_NEAR) \
		if((nClipFlags) & CPLANE_LEFT) \
			CLIP_PLANE((-pV->m_vPos.z < pV->m_vPos.x), EDGE_LEFT) \
		if((nClipFlags) & CPLANE_TOP) \
			CLIP_PLANE((pV->m_vPos.y < pV->m_vPos.z), EDGE_TOP) \
		if((nClipFlags) & CPLANE_RIGHT) \
			CLIP_PLANE((pV->m_vPos.x < pV->m_vPos.z), EDGE_RIGHT) \
		if((nClipFlags) & CPLANE_BOTTOM) \
			CLIP_PLANE((-pV->m_vPos.z < pV->m_vPos.y), EDGE_BOTTOM) \
		if((nClipFlags) & CPLANE_FAR) \
			CLIP_PLANE((pV->m_vPos.z <= g_ViewParams.m_FarZ), EDGE_FAR) \
 \
		*(pnVerts) = nVerts; \
		*(ppVerts) = pVerts; \
	}

__inline float soft_Floor(float val)
{
	return((float)floor(val));
}

// The light of the world's light grid at a point (the eight cells around
// it). pColor gets b, g, r. (soft_model.cpp 0x1000e300 is the same code.)
#define GET_LIGHTGRID_COLOR(pGrid, pPos, pColor) \
{ \
	LightGridInfo *pGrid_ = (pGrid); \
	DVector *pPos_ = (pPos); \
	BYTE *pColor_ = (pColor); \
	int iCell[3]; \
	DVector v; \
	DVector vSample[8]; \
	DVector vLeft, vRight, vNear, vFar; \
	DVector vInv; \
	DVector vColor; \
	BYTE *pCell; \
 \
	v.x = pPos_->x - pGrid_->m_vBase.x; \
	v.y = pPos_->y - pGrid_->m_vBase.y; \
	v.z = pPos_->z - pGrid_->m_vBase.z; \
	v.x *= pGrid_->m_vScale.x; \
	v.y *= pGrid_->m_vScale.y; \
	v.z *= pGrid_->m_vScale.z; \
 \
	iCell[0] = (int)v.x; \
	iCell[1] = (int)v.y; \
	iCell[2] = (int)v.z; \
 \
	iCell[0] = (iCell[0] < 0) ? 0 : ((iCell[0] > pGrid_->m_nMaxX) ? pGrid_->m_nMaxX : iCell[0]); \
	iCell[1] = (iCell[1] < 0) ? 0 : ((iCell[1] > pGrid_->m_nMaxY) ? pGrid_->m_nMaxY : iCell[1]); \
	iCell[2] = (iCell[2] < 0) ? 0 : ((iCell[2] > pGrid_->m_nMaxZ) ? pGrid_->m_nMaxZ : iCell[2]); \
 \
	v.x -= soft_Floor(v.x); \
	v.y -= soft_Floor(v.y); \
	v.z -= soft_Floor(v.z); \
 \
	vInv.y = 1.0f - v.y; \
	vInv.x = 1.0f - v.x; \
	vInv.z = 1.0f - v.z; \
 \
	pCell = pGrid_->m_pData + (iCell[0] + pGrid_->m_nYStride * iCell[1] + pGrid_->m_nZStride * iCell[2]) * 4; \
 \
	vSample[0].x = pCell[pGrid_->m_nYStride*4 + 2]; \
	vSample[0].y = pCell[pGrid_->m_nYStride*4 + 1]; \
	vSample[0].z = pCell[pGrid_->m_nYStride*4 + 0]; \
	vSample[1].x = pCell[pGrid_->m_nYStride*4 + 6]; \
	vSample[1].y = pCell[pGrid_->m_nYStride*4 + 5]; \
	vSample[1].z = pCell[pGrid_->m_nYStride*4 + 4]; \
	vSample[2].x = pCell[2]; \
	vSample[2].y = pCell[1]; \
	vSample[2].z = pCell[0]; \
	vSample[3].x = pCell[6]; \
	vSample[3].y = pCell[5]; \
	vSample[3].z = pCell[4]; \
 \
	pCell += pGrid_->m_nZStride * 4; \
 \
	vSample[4].x = pCell[pGrid_->m_nYStride*4 + 2]; \
	vSample[4].y = pCell[pGrid_->m_nYStride*4 + 1]; \
	vSample[4].z = pCell[pGrid_->m_nYStride*4 + 0]; \
	vSample[5].x = pCell[pGrid_->m_nYStride*4 + 6]; \
	vSample[5].y = pCell[pGrid_->m_nYStride*4 + 5]; \
	vSample[5].z = pCell[pGrid_->m_nYStride*4 + 4]; \
	vSample[6].x = pCell[2]; \
	vSample[6].y = pCell[1]; \
	vSample[6].z = pCell[0]; \
	vSample[7].x = pCell[6]; \
	vSample[7].y = pCell[5]; \
	vSample[7].z = pCell[4]; \
 \
	vLeft.x = v.y * vSample[0].x + vInv.y * vSample[2].x; \
	vLeft.y = v.y * vSample[0].y + vInv.y * vSample[2].y; \
	vLeft.z = v.y * vSample[0].z + vInv.y * vSample[2].z; \
 \
	vRight.x = v.y * vSample[1].x + vInv.y * vSample[3].x; \
	vRight.y = v.y * vSample[1].y + vInv.y * vSample[3].y; \
	vRight.z = v.y * vSample[1].z + vInv.y * vSample[3].z; \
 \
	vNear.x = v.x * vRight.x + vInv.x * vLeft.x; \
	vNear.y = v.x * vRight.y + vInv.x * vLeft.y; \
	vNear.z = v.x * vRight.z + vInv.x * vLeft.z; \
 \
	vLeft.x = v.y * vSample[4].x + vInv.y * vSample[6].x; \
	vLeft.y = v.y * vSample[4].y + vInv.y * vSample[6].y; \
	vLeft.z = v.y * vSample[4].z + vInv.y * vSample[6].z; \
 \
	vRight.x = v.y * vSample[5].x + vInv.y * vSample[7].x; \
	vRight.y = v.y * vSample[5].y + vInv.y * vSample[7].y; \
	vRight.z = v.y * vSample[5].z + vInv.y * vSample[7].z; \
 \
	vFar.x = v.x * vRight.x + vInv.x * vLeft.x; \
	vFar.y = v.x * vRight.y + vInv.x * vLeft.y; \
	vFar.z = v.x * vRight.z + vInv.x * vLeft.z; \
 \
	vColor.x = v.z * vFar.x + vInv.z * vNear.x; \
	vColor.y = v.z * vFar.y + vInv.z * vNear.y; \
	vColor.z = v.z * vFar.z + vInv.z * vNear.z; \
 \
	pColor_[2] = (BYTE)vColor.x; \
	pColor_[1] = (BYTE)vColor.y; \
	pColor_[0] = (BYTE)vColor.z; \
}

// soft_GetSpriteColor with the light grid inline (soft_DrawSprite).
// The light of a sprite: the light grid, the object's color and the
// dynamic lights, or (FLAG_NOLIGHT) only the object's color.
#define GET_SPRITE_COLOR(pObject, pColor) \
{ \
	LTObject *pObject_ = (pObject); \
	SpriteColor *pColor_ = (pColor); \
	BYTE lightColor[3]; \
	DVector vAdd; \
	float r, g, b; \
 \
	pColor_->a = pObject_->m_ColorA; \
	if(pObject_->m_Flags & FLAG_NOLIGHT) \
	{ \
		pColor_->r = (BYTE)((float)pObject_->m_ColorR * g_vLightScale.x); \
		pColor_->g = (BYTE)((float)pObject_->m_ColorG * g_vLightScale.y); \
		pColor_->b = (BYTE)((float)pObject_->m_ColorB * g_vLightScale.z); \
	} \
	else \
	{ \
		GET_LIGHTGRID_COLOR(&g_pRenderWorld->m_LightGrid, &pObject_->m_Pos, lightColor); \
		soft_GetDynamicLightColor(pObject_, &vAdd); \
 \
		r = (float)pObject_->m_ColorR * g_vLightScale.x + (float)lightColor[2] + vAdd.x; \
		if(r < 0.0f) \
			r = 0.0f; \
		else if(r > 255.0f) \
			r = 255.0f; \
 \
		g = (float)pObject_->m_ColorG * g_vLightScale.y + (float)lightColor[1] + vAdd.y; \
		if(g < 0.0f) \
			g = 0.0f; \
		else if(g > 255.0f) \
			g = 255.0f; \
 \
		b = (float)pObject_->m_ColorB * g_vLightScale.z + (float)lightColor[0] + vAdd.z; \
		if(b < 0.0f) \
			b = 0.0f; \
		else if(b > 255.0f) \
			b = 255.0f; \
 \
		pColor_->r = (BYTE)r; \
		pColor_->g = (BYTE)g; \
		pColor_->b = (BYTE)b; \
	} \
}

// MatVMul, MatVMul_H and soft_GetMipmapLevel as soft_DrawSprite has them
// (inline: the functions are not inline there).
#define MAT_VMUL(_pDest, _pMat, _pSrc) \
	{ \
		DVector *pDest = (_pDest); \
		DMatrix *pMat = (_pMat); \
		DVector *pSrc = (_pSrc); \
 \
		pDest->x = pSrc->x*pMat->m[0][0] + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3]; \
		pDest->y = pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3]; \
		pDest->z = pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3]; \
	}

#define MAT_VMUL_H(ret, pDest, pMat, pSrc) \
	{ \
		float one_over_w = 1.0f / ((pMat)->m[3][0]*(pSrc)->x + (pMat)->m[3][1]*(pSrc)->y + (pMat)->m[3][2]*(pSrc)->z + (pMat)->m[3][3]); \
 \
		(pDest)->x = one_over_w * ((pMat)->m[0][0]*(pSrc)->x + (pMat)->m[0][1]*(pSrc)->y + (pMat)->m[0][2]*(pSrc)->z + (pMat)->m[0][3]); \
		(pDest)->y = one_over_w * ((pMat)->m[1][0]*(pSrc)->x + (pMat)->m[1][1]*(pSrc)->y + (pMat)->m[1][2]*(pSrc)->z + (pMat)->m[1][3]); \
		(pDest)->z = one_over_w * ((pMat)->m[2][0]*(pSrc)->x + (pMat)->m[2][1]*(pSrc)->y + (pMat)->m[2][2]*(pSrc)->z + (pMat)->m[2][3]); \
		ret = one_over_w; \
	}

#define GET_MIPMAP_LEVEL(iLevel, fDist) \
	{ \
		float fMipDist = (fDist); \
 \
		if(fMipDist > g_CV_MipMapDist[2]) \
			iLevel = 3; \
		else if(fMipDist > g_CV_MipMapDist[1]) \
			iLevel = 2; \
		else if(fMipDist > g_CV_MipMapDist[0]) \
			iLevel = 1; \
		else \
			iLevel = 0; \
	}

// A camera-space vertex to the screen.
inline void soft_ProjectVert(ClipVert *pVert)
{
	float rhw;

	rhw = 1.0f / pVert->m_vPos.z;
	pVert->m_fRHW = rhw;
	pVert->m_vPos.x = (pVert->m_vPos.x*g_ViewParams.m_ProjX + pVert->m_vPos.z*g_ViewParams.m_ProjXZ) * rhw;
	pVert->m_vPos.y = (pVert->m_vPos.y*g_ViewParams.m_ProjY + pVert->m_vPos.z*g_ViewParams.m_ProjYZ) * rhw;
	pVert->m_vPos.z = rhw * (pVert->m_vPos.z*g_ViewParams.m_ProjZZ + g_ViewParams.m_ProjZ);
}

// A camera-space vertex to the screen, its z (and its 1/w) moved by
// fZBias: x and y project where the vertex is, so it keeps its size.
#define PROJECT_BIASED_VERT(pVert, fZBias) \
	{ \
		DVector vTemp, vBiased, vBiasedOut; \
		float fRHW; \
 \
		MAT_VMUL_H(fRHW, &vTemp, &g_ViewParams.m_mProjection, &(pVert)->m_vPos); \
 \
		vBiased.x = (pVert)->m_vPos.x; \
		vBiased.y = (pVert)->m_vPos.y; \
		vBiased.z = (pVert)->m_vPos.z + (fZBias); \
		MAT_VMUL_H((pVert)->m_fRHW, &vBiasedOut, &g_ViewParams.m_mProjection, &vBiased); \
 \
		(pVert)->m_vPos.x = vTemp.x; \
		(pVert)->m_vPos.y = vTemp.y; \
		(pVert)->m_vPos.z = vBiasedOut.z; \
	}

// Gives the polygon to the rasterizer. The dithered fill is for the
// translucent sprites when dithering is on and a texture is set.
#define DRAW_SPRITE_POLY(pObject, pVerts, nVerts) \
	{ \
		if(!g_CV_DrawFlat && g_pCurTexture) \
			soft_DrawPoly(pVerts, nVerts, (WORD)(DWORD)(pObject), (pObject)->m_ColorA, 1, soft_DrawDitheredSpans); \
		else \
			soft_DrawPoly(pVerts, nVerts, (WORD)(DWORD)(pObject), (pObject)->m_ColorA, 1, soft_DrawSolidSpans); \
	}


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetMipmapLevel   [0x1001dc50]
//
//	PURPOSE:	The mipmap of a distance (the cvars MipMapDist0 .. 2 (?)).
// ----------------------------------------------------------------------- //

inline int soft_GetMipmapLevel(float fDist)
{
	if(fDist > g_CV_MipMapDist[2])
		return 3;
	else if(fDist > g_CV_MipMapDist[1])
		return 2;
	else if(fDist > g_CV_MipMapDist[0])
		return 1;
	else
		return 0;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_GetSpriteColor   [0x1001dc90]
//
//	PURPOSE:	The light of a sprite: the light grid, the object's color
//				and the dynamic lights, or (FLAG_NOLIGHT) only the object's
//				color.
// ----------------------------------------------------------------------- //

static void soft_GetSpriteColor(LTObject *pObject, SpriteColor *pColor)
{
	SpriteColor lightColor;
	DVector vAdd;
	float r, g, b;

	pColor->a = pObject->m_ColorA;
	if(!(pObject->m_Flags & FLAG_NOLIGHT))
	{
		soft_GetLightGridColor(&g_pRenderWorld->m_LightGrid, &pObject->m_Pos, (BYTE*)&lightColor);
		soft_GetDynamicLightColor(pObject, &vAdd);

		r = (float)pObject->m_ColorR * g_vLightScale.x + (float)lightColor.r + vAdd.x;
		r = (r < 0.0f) ? 0.0f : ((r > 255.0f) ? 255.0f : r);

		g = (float)pObject->m_ColorG * g_vLightScale.y + (float)lightColor.g + vAdd.y;
		g = (g < 0.0f) ? 0.0f : ((g > 255.0f) ? 255.0f : g);

		b = (float)pObject->m_ColorB * g_vLightScale.z + (float)lightColor.b + vAdd.z;
		b = (b < 0.0f) ? 0.0f : ((b > 255.0f) ? 255.0f : b);

		pColor->r = (BYTE)r;
		pColor->g = (BYTE)g;
		pColor->b = (BYTE)b;
	}
	else
	{
		pColor->r = (BYTE)((float)pObject->m_ColorR * g_vLightScale.x);
		pColor->g = (BYTE)((float)pObject->m_ColorG * g_vLightScale.y);
		pColor->b = (BYTE)((float)pObject->m_ColorB * g_vLightScale.z);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawRotatableSprite   [0x1001de80]
//
//	PURPOSE:	Draws a sprite as a quad in the object's rotation and
//				scale, facing the way that the view sees it.
//
//	NOTE:		scaleX and scaleY are not used. A sprite with a
//				ClipperPoly is not drawn.
// ----------------------------------------------------------------------- //

// NEAR: register allocation and x87 schedule differ (5728 vs 5824 bytes).
// RETAIL BUG: scaleX and scaleY are not used, thus the sprite size is
// always the texture size. A sprite with a ClipperPoly is not drawn (the
// d3d driver clips it to the poly).
static void soft_DrawRotatableSprite(LTObject *pObject, DVector *pPos,
	float scaleX, float scaleY, SharedTexture *pTex)
{
	CFixedArray<ClipVert, 4> verts(4);
	CFixedArray<ClipVert, MAX_SPRITE_CLIPVERTS> clippedVerts(MAX_SPRITE_CLIPVERTS);
	DMatrix mTransform;
	DVector vForward, vToView, vCamPos;
	ClipVert *pVerts, *pVert;
	int nVerts, i;
	DWORD *pOrder;
	SpriteColor color;
	float fWidth, fHeight;
	float uMax, vMax;
	SpriteInstance *pSprite;

	pSprite = (SpriteInstance*)pObject;

	if(soft_SetTexture(pTex, 3, soft_GetMipmapLevel(VEC_DIST(g_ViewParams.m_Pos, pObject->m_Pos))))
	{
		fWidth = (float)g_pCurTexture->m_pData->m_Mips[0].m_Width;
		fHeight = (float)g_pCurTexture->m_pData->m_Mips[0].m_Height;
	}
	else
	{
		fWidth = 64.0f;
		fHeight = 64.0f;
	}

	uMax = fWidth - 2.0f;
	vMax = fHeight - 2.0f;

	soft_SetupTransform(&pObject->m_Pos, pObject->m_Rotation, &pObject->m_Scale, &mTransform);

	vForward.x = 0.0f;
	vForward.y = 0.0f;
	vForward.z = -1.0f;
	MatVMul_InPlace_3x3(&mTransform, &vForward);

	VEC_SUB(vToView, g_ViewParams.m_Pos, pObject->m_Pos);
	if(VEC_DOT(vToView, vForward) < 0.0f)
		pOrder = g_SpriteBackOrder;
	else
		pOrder = g_SpriteFrontOrder;

	MatVMul(&vCamPos, &g_ViewParams.m_mWorldToCamera, &pObject->m_Pos);

	soft_GetSpriteColor(pObject, &color);

	// The quad, in the sprite's own space.
	pVert = &verts.m_Array[pOrder[0]];
	pVert->m_Color = *(DWORD*)&color;
	pVert->m_fV = 2.0f;
	pVert->m_fU = 2.0f;
	pVert->m_vPos.z = 0.0f;
	pVert->m_vPos.y = fHeight;
	pVert->m_vPos.x = -fWidth;

	pVert = &verts.m_Array[pOrder[1]];
	pVert->m_Color = *(DWORD*)&color;
	pVert->m_fU = uMax;
	pVert->m_fV = 2.0f;
	pVert->m_vPos.z = 0.0f;
	pVert->m_vPos.y = fHeight;
	pVert->m_vPos.x = fWidth;

	pVert = &verts.m_Array[pOrder[2]];
	pVert->m_Color = *(DWORD*)&color;
	pVert->m_fU = uMax;
	pVert->m_fV = vMax;
	pVert->m_vPos.z = 0.0f;
	pVert->m_vPos.y = -fHeight;
	pVert->m_vPos.x = fWidth;

	pVert = &verts.m_Array[pOrder[3]];
	pVert->m_Color = *(DWORD*)&color;
	pVert->m_fU = 2.0f;
	pVert->m_fV = vMax;
	pVert->m_vPos.z = 0.0f;
	pVert->m_vPos.y = -fHeight;
	pVert->m_vPos.x = -fWidth;

	// Into world space.
	soft_TransformVerts(verts.m_Array, 4, &mTransform);

	nVerts = 4;
	pVerts = verts.m_Array;
	if(pSprite->m_ClipperPoly != INVALID_HPOLY)
		return;

	if(g_ClipFlags)
	{
		// To camera space, clip, and project.
		pVert = pVerts;
		for(i=nVerts; i; i--)
		{
			soft_TransformVert(pVert, &g_ViewParams);
			pVert++;
		}

		CLIP_POLY(g_ClipFlags, &pVerts, &nVerts);

		pVert = pVerts;
		for(i=nVerts; i; i--)
		{
			soft_ProjectVert(pVert, &g_ViewParams);
			pVert++;
		}
	}
	else
	{
		// Directly to the screen.
		pVert = pVerts;
		for(i=nVerts; i; i--)
		{
			pVert->m_fRHW = MatVMul_InPlace_H(&g_ViewParams.m_mFullTransform, &pVert->m_vPos);
			pVert++;
		}
	}

	DRAW_SPRITE_POLY(pObject, pVerts, nVerts);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawSprite   [0x1001f540]
//
//	PURPOSE:	Draws one sprite: a flat quad that faces the view, or (with
//				FLAG_ROTATEABLESPRITE) soft_DrawRotatableSprite.
// ----------------------------------------------------------------------- //

// NEAR: register allocation and x87 schedule differ (9232 vs 8976 bytes).
static void soft_DrawSprite(LTObject *pObject)
{
	ClipVert verts[4], *pVerts, *pVert;
	SpriteInstance *pSprite;
	SpriteEntry *pFrame;
	DVector vCamPos, *pPos;
	SpriteColor color;
	float fBias, scaleX, scaleY;
	float fWidth, fHeight, fSizeX, fSizeY, fFactor;
	float uMax, vMax;
	int nVerts, i, iMipmap;

	pVerts = verts;
	pSprite = (SpriteInstance*)pObject;

	pFrame = pSprite->m_pCurFrame;
	if(!pSprite->m_pCurAnim || !pFrame || !pFrame->m_pTex)
		return;

	// Is it in the view frustum?
	pPos = &pObject->m_Pos;
	if(!soft_ClipSphere(pPos,
		((pObject->m_Scale.x > pObject->m_Scale.y) ? pObject->m_Scale.x : pObject->m_Scale.y) * SPRITE_RADIUS_SCALE,
		g_ViewParams.m_ClipPlanes, &g_ClipFlags))
	{
		return;
	}

	if(pObject->m_Flags & FLAG_ROTATEABLESPRITE)
	{
		soft_DrawRotatableSprite(pObject, pPos, pObject->m_Scale.x, pObject->m_Scale.y, pFrame->m_pTex);
		return;
	}

	scaleY = pObject->m_Scale.y;
	scaleX = pObject->m_Scale.x;

	MAT_VMUL(&vCamPos, &g_ViewParams.m_mWorldToCamera, &pObject->m_Pos);
	if(vCamPos.z <= SPRITE_MINZ)
		return;

	GET_MIPMAP_LEVEL(iMipmap, VEC_MAG(vCamPos));
	if(!soft_SetTexture(pFrame->m_pTex, 3, iMipmap))
		return;

	fWidth = (float)g_pCurTexture->m_pData->m_Mips[0].m_Width;
	fHeight = (float)g_pCurTexture->m_pData->m_Mips[0].m_Height;

	fSizeX = scaleX * fWidth;
	uMax = fWidth - 2.0f;
	fSizeY = scaleY * fHeight;
	vMax = fHeight - 2.0f;

	// A glow sprite gets smaller when the view comes near.
	if(pObject->m_Flags & FLAG_GLOWSPRITE)
	{
		fFactor = (vCamPos.z - 10.0f) * (1.0f / 490.0f);
		if(fFactor < 0.0f)
			fFactor = 0.0f;
		else if(fFactor > 1.0f)
			fFactor = 1.0f;

		fFactor = fFactor * 1.9f + 0.1f;
		fSizeY = fFactor * fHeight;
		fSizeX = fFactor * fWidth;
	}

	GET_SPRITE_COLOR(pObject, &color);

	pVerts[0].m_vPos.x = vCamPos.x - fSizeX;
	pVerts[0].m_vPos.y = vCamPos.y + fSizeY;
	pVerts[0].m_vPos.z = vCamPos.z;
	pVerts[0].m_Color = *(DWORD*)&color;
	pVerts[0].m_fU = 2.0f;
	pVerts[0].m_fV = 2.0f;

	pVerts[1].m_vPos.x = vCamPos.x + fSizeX;
	pVerts[1].m_vPos.y = vCamPos.y + fSizeY;
	pVerts[1].m_vPos.z = vCamPos.z;
	pVerts[1].m_Color = *(DWORD*)&color;
	pVerts[1].m_fU = uMax;
	pVerts[1].m_fV = 2.0f;

	pVerts[2].m_vPos.x = vCamPos.x + fSizeX;
	pVerts[2].m_vPos.y = vCamPos.y - fSizeY;
	pVerts[2].m_vPos.z = vCamPos.z;
	pVerts[2].m_Color = *(DWORD*)&color;
	pVerts[2].m_fU = uMax;
	pVerts[2].m_fV = vMax;

	pVerts[3].m_vPos.x = vCamPos.x - fSizeX;
	pVerts[3].m_vPos.y = vCamPos.y - fSizeY;
	pVerts[3].m_vPos.z = vCamPos.z;
	pVerts[3].m_Color = *(DWORD*)&color;
	pVerts[3].m_fU = 2.0f;
	pVerts[3].m_fV = vMax;

	nVerts = 4;
	CLIP_POLY(g_ClipFlags, &pVerts, &nVerts);

	if(pObject->m_Flags & FLAG_SPRITEBIAS)
	{
		// Move it to the view, but not past the near Z.
		fBias = SPRITE_POSITION_ZBIAS;
		if(fBias + vCamPos.z < SPRITE_MINZ)
			fBias = SPRITE_MINZ - vCamPos.z;

		for(i=0; i < nVerts; i++)
			PROJECT_BIASED_VERT(&pVerts[i], fBias);
	}
	else
	{
		pVert = pVerts;
		for(i=nVerts; i; i--)
		{
			soft_ProjectVert(pVert);
			pVert++;
		}
	}

	DRAW_SPRITE_POLY(pObject, pVerts, nVerts);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SpritePreFrame   [0x10021850]
// ----------------------------------------------------------------------- //

void soft_SpritePreFrame()
{
	dl_TieOff(&g_Sprites);
	dl_TieOff(&g_ChromakeySprites);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ProcessSprite   [0x10021880]
//
//	PURPOSE:	Puts a visible sprite in one of the two sprite queues.
// ----------------------------------------------------------------------- //

void soft_ProcessSprite(LTObject *pObject)
{
	DLink *pList;
	ObjectLink *pLink;

	if(g_CV_DrawSprites)
	{
		if(pObject->m_Flags & FLAG_SPRITECHROMAKEY)
			pList = &g_ChromakeySprites;
		else
			pList = &g_Sprites;

		pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
		pLink->m_pObject = pObject;
		pLink->m_Link.m_pData = pLink;
		dl_Insert(pList, &pLink->m_Link);
	}
}


// Draws the sprites of a queue and empties it. The time goes into the
// sprite counter of the scene.
#define DRAW_SPRITE_LIST(pList) \
	{ \
		DLink *pCur, *pNext; \
		ObjectLink *pLink; \
		CBaseCounter cnt; \
 \
		cnt_StartCounter(&cnt); \
 \
		pCur = (pList)->m_pNext; \
		while(pCur != (pList)) \
		{ \
			pLink = (ObjectLink*)pCur->m_pData; \
			pNext = pCur->m_pNext; \
			soft_DrawSprite(pLink->m_pObject); \
			sb_Free(&g_ObjectLinkBank, pLink); \
			pCur = pNext; \
		} \
 \
		dl_TieOff(pList); \
 \
		*g_pSceneDesc->m_pTicks_Render_Sprites += cnt_EndCounter(&cnt); \
	}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawChromakeySprites   [0x10021900]
//
//	PURPOSE:	Draws the FLAG_SPRITECHROMAKEY queue (with the solid
//				objects).
// ----------------------------------------------------------------------- //

void soft_DrawChromakeySprites()
{
	g_bChromakeySprites = TRUE;
	DRAW_SPRITE_LIST(&g_ChromakeySprites);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawSprites   [0x10021990]
//
//	PURPOSE:	Draws the other sprites.
// ----------------------------------------------------------------------- //

void soft_DrawSprites()
{
	g_bChromakeySprites = FALSE;
	DRAW_SPRITE_LIST(&g_Sprites);
}

