// drawsprite.cpp -- sprites: the queues and the draw.
//
// d3d.ren 0x100243f0 .. 0x10027640: 6 functions, 12880 bytes.
//
// Sprites (the module table type 3: 0x10025e70, 0x10025ea0) and their
// draw: the two sprite queues (normal, and FLAG_SPRITE_NOZ), the flat
// sprite draw 0x100260a0 and the rotatable sprite draw 0x10024460.
//
// Evidence: Register entry 0x100260a8 is called in 0x10025f30 ..
// 0x100260a0. 0x10024460 is static: it has only a register entry (eax,
// edx, ecx, st0 and two stack arguments), and only 0x100260a0 calls it.
// 0x100243f0 is the SDK's __inline MatVMul (matrix_ops.h). icl did not
// inline it in the large 0x10024460 (it inlined it in 0x100260a0), so it
// is a COMDAT copy of this file. Its only caller is 0x10024460. The .data
// 0x10041a70 and 0x10041a80 (the vertex orders) and the .bss 0x10047790 ..
// 0x100477a7 (the two queues) are used only here.
//
// Related source: PH drawsprite.cpp (d3d_DrawFlatSprite,
// d3d_DrawRotatableSprite, d3d_ClipSprite, d3d_ClipPoly)
//
// Functions (retail address, size, name):
//   0x100243f0   112  MatVMul (SDK matrix_ops.h, COMDAT)
//   0x10024460  6672  d3d_DrawRotatableSprite (static)
//   0x10025e70    48  d3d_SpritePreFrame (module table type 3)
//   0x10025ea0   144  d3d_ProcessSprite (module table type 3)
//   0x10025f30   368  d3d_DrawSprites
//   0x100260a0  5536  d3d_DrawSprite


// Includes...

#include <windows.h>
#include <math.h>
#include <ddraw.h>
#include <d3d.h>


// The SDK types (basetypes_de.h, dlink.h, matrix_ops.h), as d3d.ren uses them.

// The SDK class has an empty constructor. With it, the compiler keeps
// the vector locals in memory (retail stores them with "fsts").
template<class T> class _CVector
{
public:
	_CVector() {}
	float x, y, z;
};

#define DVector _CVector<float>

typedef struct
{
	float m[4][4];
} DMatrix;

// The tag is not the SDK's DPlane_t: with the empty constructor of
// DVector, icl makes an unused DPlane_t constructor here, and the one of
// drawmodel.cpp (0x1000a810) is not a COMDAT. The layout is the SDK's.
typedef struct DPlaneSprite_t
{
	DVector		m_Normal;
	float		m_Dist;
} DPlane;

class DLink
{
public:
	DLink	*m_pPrev, *m_pNext;
	void	*m_pData;
};

inline void dl_TieOff(DLink *pLink)
{
	pLink->m_pNext = pLink->m_pPrev = pLink;
}

inline void dl_Insert(DLink *pAfter, DLink *pLink)
{
	pLink->m_pPrev = pAfter;
	pLink->m_pNext = pAfter->m_pNext;
	pLink->m_pPrev->m_pNext = pLink->m_pNext->m_pPrev = pLink;
}

inline void dl_Remove(DLink *pLink)
{
	pLink->m_pPrev->m_pNext = pLink->m_pNext;
	pLink->m_pNext->m_pPrev = pLink->m_pPrev;
}

#define DIST_TO_PLANE(vec, plane) (VEC_DOT((plane).m_Normal, vec) - (plane).m_Dist)

#define VEC_DOT(v1, v2) ( (v1).x*(v2).x + (v1).y*(v2).y + (v1).z*(v2).z )

#define VEC_SUB(d, v1, v2) \
	{\
	(d).x = (v1).x - (v2).x;\
	(d).y = (v1).y - (v2).y;\
	(d).z = (v1).z - (v2).z;\
	}

#define VEC_CROSS(dest, v1, v2) \
	{\
	(dest).x = ((v2).y*(v1).z - (v2).z*(v1).y);\
	(dest).y = ((v2).z*(v1).x - (v2).x*(v1).z);\
	(dest).z = ((v2).x*(v1).y - (v2).y*(v1).x);\
	}

#define VEC_MAGSQR(v) ((v).x*(v).x + (v).y*(v).y + (v).z*(v).z)
#define VEC_MAG(v) ((float)sqrt(VEC_MAGSQR(v)))

#define VEC_NORM(v) \
	{\
		float __temp_normalizer_____;\
		__temp_normalizer_____ = 1.0f / VEC_MAG(v);\
		(v).x *= __temp_normalizer_____;\
		(v).y *= __temp_normalizer_____;\
		(v).z *= __temp_normalizer_____;\
	}

__inline void MatVMul(DVector *pDest, DMatrix *pMat, DVector *pSrc)
{
	pDest->x = pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3];
	pDest->y = pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3];
	pDest->z = pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3];
}

__inline void MatVMul_InPlace(DMatrix *pMat, DVector *pSrc)
{
	DVector temp;

	MatVMul(&temp, pMat, pSrc);
	pSrc->x = temp.x;
	pSrc->y = temp.y;
	pSrc->z = temp.z;
}

__inline float MatVMul_H(DVector *pDest, DMatrix *pMat, DVector *pSrc)
{
	float one_over_w = 1.0f / (pMat->m[3][0]*pSrc->x + pMat->m[3][1]*pSrc->y + pMat->m[3][2]*pSrc->z + pMat->m[3][3]);

	pDest->x = one_over_w * (pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3]);
	pDest->y = one_over_w * (pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3]);
	pDest->z = one_over_w * (pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3]);

	return one_over_w;
}

__inline float MatVMul_InPlace_H(DMatrix *pMat, DVector *pSrc)
{
	DVector temp;
	float w;

	w = 1.0f / (pMat->m[3][0]*pSrc->x + pMat->m[3][1]*pSrc->y + pMat->m[3][2]*pSrc->z + pMat->m[3][3]);
	temp.x = (pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3]) * w;
	temp.y = (pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3]) * w;
	temp.z = (pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3]) * w;
	pSrc->x = temp.x;
	pSrc->y = temp.y;
	pSrc->z = temp.z;
	return w;
}

__inline float d3d_Floor(float val)
{
	return((float)floor(val));
}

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
#define FLAG_GLOWSPRITE			(1<<5)
#define FLAG_SPRITEBIAS			(1<<6)
#define FLAG_SPRITE_NOZ			(1<<7)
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


// Structures...

// The engine's texture (only the render data is used here).
struct SharedTexture
{
	char		m_Pad00[8];
	struct RTexture	*m_pRenderData;	// +0x08
};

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

// The 32-byte TL vertex (D3DTLVERTEX, FVF 0x1c4) as the clippers see it.
// This file keeps its own copy of ClipVert (clipvert.h has the shared
// one). With clipvert.h (its color union) d3d_DrawRotatableSprite and
// d3d_DrawSprite change. The layout is the same.
struct ClipVert
{
	DVector			m_vPos;				// +0x00
	float			m_fRHW;				// +0x0c
	DWORD			m_Diffuse;			// +0x10 (b, g, r, a)
	DWORD			m_Specular;			// +0x14
	float			m_fU;				// +0x18
	float			m_fV;				// +0x1c
};

// A fixed array of clip vertices. Its constructor is not inline: the
// calls go to 0x1001b190 (an empty function that ICF shares with
// drawlight.cpp).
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

// A texture in video memory (d3d_state.h, range B).
struct RTexture
{
	float					m_fInvWidth;		// 0x00
	float					m_fInvHeight;		// 0x04
	LPDIRECT3DTEXTURE2		m_pD3DTexture;		// 0x08
	LPDIRECTDRAWSURFACE4	m_pSurface;			// 0x0c
	DWORD					m_MemoryUse;		// 0x10
	WORD					m_FrameCode;		// 0x14
	WORD					m_Pad16;			// 0x16
	RTexture				*m_pSelf;			// 0x18
	DLink					m_Link;				// 0x1c
	WORD					m_Width;			// 0x28
	WORD					m_Height;			// 0x2a
	void					*m_pSharedTexture;	// 0x2c
	BYTE					m_bFullbrite;		// 0x30
	BYTE					m_Stage;			// 0x31
	WORD					m_bMasterPalette;	// 0x32
	DWORD					m_Flags;			// 0x34
	RTexture				*m_pNext;			// 0x38
};

// The engine's RenderStruct (renderstruct.h): only +0x40 here.
struct RenderStruct
{
	char		m_Pad00[0x40];
	DWORD		m_nTrisDrawn;		// 0x40 (the texture memory used this frame)
};

// common_draw.cpp: the view state (only the fields used here).
struct ViewParams
{
	char		m_Pad00[0x88];
	float		m_NearZ;			// +0x88
	char		m_Pad8c[0x90 - 0x8c];
	float		m_FarZ;				// +0x90
	float		m_fFovXScale;		// +0x94
	float		m_fFovYScale;		// +0x98
	char		m_Pad9c[0x11c - 0x9c];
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

// A world polygon (only the fields used here).
struct SpritePolyVert
{
	DVector		*m_pVec;			// +0x00
	char		m_Pad04[0x18 - 0x04];
};

struct SpritePolySurface
{
	char		m_Pad00[0x4c];
	DPlane		*m_pPlane;			// +0x4c
};

struct SpriteWorldPoly
{
	char				m_Pad00[0x10];
	SpritePolySurface	*m_pSurface;	// +0x10
	char				m_Pad14[0x40 - 0x14];
	WORD				m_nVerts;		// +0x40
	WORD				m_Pad42;
	SpritePolyVert		m_Verts[1];		// +0x44
};

struct SpritePolyRef
{
	char				m_Pad00[4];
	SpriteWorldPoly		*m_pPoly;		// +0x04
	char				m_Pad08[0x34 - 0x08];
};

struct SpriteBsp
{
	char				m_Pad00[0x10];
	SpritePolyRef		*m_Polies;		// +0x10
	DWORD				m_nPolies;		// +0x14
};

// The world of the scene (common_draw.cpp g_pRenderWorld).
struct RenderWorld
{
	char				m_Pad00[4];
	SpriteBsp			*m_pMainBsp;	// +0x04
	char				m_Pad08[0x2c - 0x08];
	LightGridInfo		m_LightGrid;	// +0x2c
	char				m_Pad74[0xa0 - 0x74];
	SpriteBsp			***m_WorldModels;	// +0xa0
	DWORD				m_nWorldModels;	// +0xa4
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

// The counters (counter.h).
class CBaseCounter
{
public:
					CBaseCounter(DWORD startMode=0);	// 0x10010440
	DWORD			m_Data[2];		// LARGE_INTEGER
};

void	cnt_StartCounter(CBaseCounter *pCounter);		// 0x10010410
DWORD	cnt_EndCounter(CBaseCounter *pCounter);			// 0x10010430


// Defined in other files (to headers at integration)

#include "common_draw.h"

extern long				g_CV_DrawSprites;			// 0x1004115c (common_stuff.cpp)
extern RenderStruct		*g_pStruct;					// 0x10045c84 (common_stuff.cpp)
extern StructBank		g_ObjectLinkBank;			// 0x10045a98 (common_init.cpp)
extern DLink			g_TextureList;				// 0x10041958 (d3d_texture.cpp)
extern DWORD			g_CurTextureStage;			// 0x1004603c (d3d_init.cpp)
extern BOOL				g_bZBufferEnable;			// 0x100461f4 (d3d_init.cpp)
extern LPDIRECT3DDEVICE3	g_pD3DDevice;			// 0x100461f8 (d3d_init.cpp)
extern float			g_TextureScale[2][2];		// 0x10046510 (d3d_texture.cpp)
extern RTexture			*g_pCurTexture[2];			// 0x10046520 (d3d_texture.cpp)

int		d3d_SetTexture(void *pTexture, DWORD stage, DWORD flags);			// 0x10019690 (d3d_texture.cpp)
int		d3d_SetTextureStage(SharedTexture *pTexture, DWORD iStage);			// 0x10007d10 (drawpsys_tri.cpp)
void	d3d_SetupTransform(DVector *pPos, float *pRot, DVector *pScale, DMatrix *pMat);	// 0x10007b20 (drawpsys_tri.cpp)
void	MatVMul_InPlace_3x3(DMatrix *pMat, DVector *pSrc);					// 0x10009ef0 (d3d_matrix.cpp)

#ifdef BLOOD2
void	d3d_GetLightGridColor(LightGridInfo *pGrid, DVector *pPos, DVector *pColor);	// 0x1000fde0 (d3d_matrix.cpp)
void	d3d_ProjectTLVert(struct TLVertex *pVert, ViewParams *pParams);		// 0x1000aaf0 (drawlinesystem.cpp)
void	d3d_TransformToView(struct TLVec *pVert, ViewParams *pParams);		// 0x1003b010 (drawlightmaps_new.cpp)
#else
// drawmodel_tri.cpp: the six clippers.
int ClipNear(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10005f20
int ClipLeft(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100061f0
int ClipTop(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x100064c0
int ClipRight(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006780
int ClipBottom(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);	// 0x10006a40
int ClipFar(void *pUnused, ClipVert **ppVerts, int *pnVerts, ClipVert **ppOut);		// 0x10006d10
#endif


// Globals...

// The corners of the rotatable sprite in the order that the view sees
// them, from the front and from the back.
DWORD		g_SpriteFrontOrder[4] = {0, 1, 2, 3};	// 0x10041a70
DWORD		g_SpriteBackOrder[4] = {3, 2, 1, 0};	// 0x10041a80

// The sprite queues (.bss is in the reverse order of definition).
DLink		g_NoZSprites;		// 0x1004779c (FLAG_SPRITE_NOZ)
DLink		g_Sprites;			// 0x10047790


// Inline functions...

// A texture's copy for a stage.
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

#ifdef BLOOD2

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

#else

// d3d_SetTextureDirect (drawpsys_tri.cpp 0x10007c60), inline.
inline void d3d_SetTextureDirectInline(RTexture *pTexture)
{
	DWORD iStage;
	float fInvWidth, fInvHeight;

	g_pCurTexture[pTexture->m_Stage] = pTexture;

	if(pTexture->m_FrameCode != g_CurFrameCode)
	{
		pTexture->m_Link.m_pPrev->m_pNext = pTexture->m_Link.m_pNext;
		pTexture->m_Link.m_pNext->m_pPrev = pTexture->m_Link.m_pPrev;
		dl_Insert(g_TextureList.m_pPrev, &pTexture->m_Link);
		g_pStruct->m_nTrisDrawn += pTexture->m_MemoryUse;
		pTexture->m_FrameCode = g_CurFrameCode;
	}

	g_pD3DDevice->SetTexture(pTexture->m_Stage, pTexture->m_pD3DTexture);

	fInvWidth = pTexture->m_fInvWidth;
	iStage = pTexture->m_Stage;
	fInvHeight = pTexture->m_fInvHeight;
	g_nTextureBinds++;
	g_TextureScale[iStage][0] = fInvWidth;
	g_TextureScale[iStage][1] = fInvHeight;
}

// d3d_SetTextureStage (drawpsys_tri.cpp 0x10007d10), inline.
inline int d3d_SetTextureStageInline(SharedTexture *pTexture, DWORD iStage)
{
	RTexture *pRenderData, *pCur;

	pRenderData = pTexture->m_pRenderData;

	if(pRenderData)
		pCur = d3d_FindStageTexture(pRenderData, iStage);
	else
		pCur = NULL;

	if(pCur)
	{
		if(pCur == g_pCurTexture[iStage])
			return(TRUE);
	}
	else if(pRenderData)
	{
		pCur = (RTexture*)d3d_SetTexture(pTexture, iStage, TRUE);
		if(!pCur)
			return(FALSE);

		pCur->m_pNext = pRenderData->m_pNext;
		pRenderData->m_pNext = pCur;
	}
	else
	{
		pCur = (RTexture*)d3d_SetTexture(pTexture, iStage, FALSE);
		if(!pCur)
			return(FALSE);
	}

	d3d_SetTextureDirectInline(pCur);
	return(TRUE);
}

#endif

// The light of the world's light grid at a point (the eight cells around
// it). pColor gets b, g, r. (d3d_matrix.cpp 0x10009670 is the same code.)
// It is the text of a function: Blood II's d3d_DrawFlatSprite has it in its
// own body.
#define LIGHTGRID_COLOR_BODY \
	int iCell[3]; \
	DVector v; \
	DVector vSample[8]; \
	DVector vLeft, vRight, vNear, vFar; \
	DVector vInv; \
	DVector vColor; \
	SpriteColor *pCell; \
 \
	v.x = pPos->x - pGrid->m_vBase.x; \
	v.y = pPos->y - pGrid->m_vBase.y; \
	v.z = pPos->z - pGrid->m_vBase.z; \
	v.x *= pGrid->m_vScale.x; \
	v.y *= pGrid->m_vScale.y; \
	v.z *= pGrid->m_vScale.z; \
 \
	iCell[0] = (int)v.x; \
	iCell[1] = (int)v.y; \
	iCell[2] = (int)v.z; \
 \
	iCell[0] = (iCell[0] < 0) ? 0 : ((iCell[0] > pGrid->m_nMaxX) ? pGrid->m_nMaxX : iCell[0]); \
	iCell[1] = (iCell[1] < 0) ? 0 : ((iCell[1] > pGrid->m_nMaxY) ? pGrid->m_nMaxY : iCell[1]); \
	iCell[2] = (iCell[2] < 0) ? 0 : ((iCell[2] > pGrid->m_nMaxZ) ? pGrid->m_nMaxZ : iCell[2]); \
 \
	v.x -= d3d_Floor(v.x); \
	v.y -= d3d_Floor(v.y); \
	v.z -= d3d_Floor(v.z); \
 \
	vInv.x = 1.0f - v.x; \
	vInv.y = 1.0f - v.y; \
	vInv.z = 1.0f - v.z; \
 \
	pCell = &((SpriteColor*)pGrid->m_pData)[pGrid->m_nZStride * iCell[2] + pGrid->m_nYStride * iCell[1] + iCell[0]]; \
 \
	vSample[0].x = pCell[pGrid->m_nYStride].r; \
	vSample[0].y = pCell[pGrid->m_nYStride].g; \
	vSample[0].z = pCell[pGrid->m_nYStride].b; \
	vSample[1].x = pCell[pGrid->m_nYStride + 1].r; \
	vSample[1].y = pCell[pGrid->m_nYStride + 1].g; \
	vSample[1].z = pCell[pGrid->m_nYStride + 1].b; \
	vSample[2].x = pCell[0].r; \
	vSample[2].y = pCell[0].g; \
	vSample[2].z = pCell[0].b; \
	vSample[3].x = pCell[1].r; \
	vSample[3].y = pCell[1].g; \
	vSample[3].z = pCell[1].b; \
 \
	pCell += pGrid->m_nZStride; \
 \
	vSample[4].x = pCell[pGrid->m_nYStride].r; \
	vSample[4].y = pCell[pGrid->m_nYStride].g; \
	vSample[4].z = pCell[pGrid->m_nYStride].b; \
	vSample[5].x = pCell[pGrid->m_nYStride + 1].r; \
	vSample[5].y = pCell[pGrid->m_nYStride + 1].g; \
	vSample[5].z = pCell[pGrid->m_nYStride + 1].b; \
	vSample[6].x = pCell[0].r; \
	vSample[6].y = pCell[0].g; \
	vSample[6].z = pCell[0].b; \
	vSample[7].x = pCell[1].r; \
	vSample[7].y = pCell[1].g; \
	vSample[7].z = pCell[1].b; \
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
	pColor[2] = (BYTE)vColor.x; \
	pColor[1] = (BYTE)vColor.y; \
	pColor[0] = (BYTE)vColor.z;

inline void d3d_GetLightGridColorInline(LightGridInfo *pGrid, DVector *pPos, BYTE *pColor)
{
	LIGHTGRID_COLOR_BODY
}

#ifdef BLOOD2

// The light of a sprite: the light grid, the object's color and the
// dynamic lights, or (FLAG_NOLIGHT) only the object's color. The light
// grid is GETGRID: in line in d3d_DrawSprite, a call in the function.
#define SPRITE_COLOR_BODY(GETGRID) \
	SpriteColor light; \
	DVector vAdd, vColor; \
 \
	pColor->a = pObject->m_ColorA; \
	if(pObject->m_Flags & FLAG_NOLIGHT) \
	{ \
		pColor->r = (BYTE)RoundFloatToLong((float)pObject->m_ColorR * g_vLightScale.x); \
		pColor->g = (BYTE)RoundFloatToLong((float)pObject->m_ColorG * g_vLightScale.y); \
		pColor->b = (BYTE)RoundFloatToLong((float)pObject->m_ColorB * g_vLightScale.z); \
	} \
	else \
	{ \
		GETGRID(&g_pRenderWorld->m_LightGrid, &pObject->m_Pos, (BYTE*)&light); \
		d3d_GetDynamicLightColor(pObject, &vAdd); \
 \
		vColor.x = (float)pObject->m_ColorR * g_vLightScale.x + (float)light.r + vAdd.x; \
		vColor.x = (vColor.x < 0.0f) ? 0.0f : ((vColor.x > 255.0f) ? 255.0f : vColor.x); \
 \
		vColor.y = (float)pObject->m_ColorG * g_vLightScale.y + (float)light.g + vAdd.y; \
		vColor.y = (vColor.y < 0.0f) ? 0.0f : ((vColor.y > 255.0f) ? 255.0f : vColor.y); \
 \
		vColor.z = (float)pObject->m_ColorB * g_vLightScale.z + (float)light.b + vAdd.z; \
		vColor.z = (vColor.z < 0.0f) ? 0.0f : ((vColor.z > 255.0f) ? 255.0f : vColor.z); \
 \
		pColor->r = (BYTE)RoundFloatToLong(vColor.x); \
		pColor->g = (BYTE)RoundFloatToLong(vColor.y); \
		pColor->b = (BYTE)RoundFloatToLong(vColor.z); \
	}

// The light grid, in line.
#define GET_LIGHTGRID_COLOR(_pGrid, _pPos, _pColor) \
{ \
	LightGridInfo *pGrid = (_pGrid); \
	DVector *pPos = (_pPos); \
	BYTE *pColor = (_pColor); \
	LIGHTGRID_COLOR_BODY \
}

#else

// The light of a sprite: the light grid, the object's color and the
// dynamic lights, or (FLAG_NOLIGHT) only the object's color.
inline void d3d_GetSpriteColor(LTObject *pObject, SpriteColor *pColor)
{
	BYTE lightColor[3];
	DVector vAdd;
	float r, g, b;

	pColor->a = pObject->m_ColorA;
	if(!(pObject->m_Flags & FLAG_NOLIGHT))
	{
		d3d_GetLightGridColorInline(&g_pRenderWorld->m_LightGrid, &pObject->m_Pos, lightColor);
		d3d_GetDynamicLightColor(pObject, &vAdd);

		r = (float)lightColor[2] + (float)pObject->m_ColorR * g_vLightScale.x + vAdd.x;
		if(r < 0.0f)
			r = 0.0f;
		else if(r > 255.0f)
			r = 255.0f;

		g = (float)lightColor[1] + (float)pObject->m_ColorG * g_vLightScale.y + vAdd.y;
		if(g < 0.0f)
			g = 0.0f;
		else if(g > 255.0f)
			g = 255.0f;

		b = (float)lightColor[0] + (float)pObject->m_ColorB * g_vLightScale.z + vAdd.z;
		if(b < 0.0f)
			b = 0.0f;
		else if(b > 255.0f)
			b = 255.0f;

		pColor->r = (BYTE)RoundFloatToLong(r);
		pColor->g = (BYTE)RoundFloatToLong(g);
		pColor->b = (BYTE)RoundFloatToLong(b);
	}
	else
	{
		pColor->r = (BYTE)RoundFloatToLong((float)pObject->m_ColorR * g_vLightScale.x);
		pColor->g = (BYTE)RoundFloatToLong((float)pObject->m_ColorG * g_vLightScale.y);
		pColor->b = (BYTE)RoundFloatToLong((float)pObject->m_ColorB * g_vLightScale.z);
	}
}

#endif

#ifdef BLOOD2

// Blood II: the clippers are inline functions.
#define CLIPPOLY_PROJECTION	g_ViewParams.m_mProjection.m
#define CLIPPOLY_PROJECTBIASED	d3d_ProjectBiasedSpriteVert
#include "clippoly.h"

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

#else

// Clips a polygon against the planes in nClipFlags, into the clip
// scratch buffer. FALSE when nothing is left.
inline BOOL d3d_ClipPoly(DWORD nClipFlags, ClipVert **ppVerts, int *pnVerts)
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

#ifdef BLOOD2

// Transforms, clips and projects a polygon. FALSE when nothing is left.
inline BOOL d3d_XFormClip(ClipVert **ppVerts, int *pnVerts, ViewParams *pParams)
{
	ClipVert *pVert;
	int i;

	if(!g_ClipFlags)
	{
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			pVert->m_fRHW = MatVMul_InPlace_H(&pParams->m_mFullTransform, &pVert->m_vPos);
			pVert++;
		}
	}
	else
	{
		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			d3d_TransformToView((TLVec*)pVert, pParams);
			pVert++;
		}

		if(!ClipPoly(g_ClipFlags, ppVerts, pnVerts))
			return FALSE;

		pVert = *ppVerts;
		for(i=*pnVerts; i; i--)
		{
			d3d_ProjectTLVert((TLVertex*)pVert, pParams);
			pVert++;
		}
	}

	return TRUE;
}

#else

// A camera-space vertex to the screen.
inline void d3d_ProjectVert(ClipVert *pVert)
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
inline void d3d_ProjectBiasedVert(ClipVert *pVert, float fZBias)
{
	DVector vTemp, vBiased, vBiasedOut;

	MatVMul_H(&vTemp, &g_ViewParams.m_mProjection, &pVert->m_vPos);

	vBiased.x = pVert->m_vPos.x;
	vBiased.y = pVert->m_vPos.y;
	vBiased.z = pVert->m_vPos.z + fZBias;
	pVert->m_fRHW = MatVMul_H(&vBiasedOut, &g_ViewParams.m_mProjection, &vBiased);

	pVert->m_vPos.x = vTemp.x;
	pVert->m_vPos.y = vTemp.y;
	pVert->m_vPos.z = vBiasedOut.z;
}

#endif

// Clips the vertices of a sprite to the edges of the world polygon that
// it is clipped to (its ClipperPoly), when the viewer is in front of it.
// The vertices go into pOut.
inline BOOL d3d_ClipSprite(DWORD hPoly, ClipVert **ppPoints, int *pnPoints, ClipVert *pOut)
{
	DPlane thePlane;
	float dot, d1, d2, t;
	SpritePolyVert *pPrevPoint, *pCurPoint, *pEndPoint;
	DVector vecTo;
	ClipVert *pVerts;
	int nVerts;
	SpriteBsp *pBsp;
	SpriteWorldPoly *pPoly;
	DWORD iWorld, iPoly;
	int bInside[50], *pInside;
	int nInside, iPrev, iCur;
	ClipVert *pPrev, *pCur, *pEnd, *pOldOut;

	if(!g_pRenderWorld)
		return(FALSE);

	// Get the poly.
	iWorld = hPoly >> 16;
	iPoly = hPoly & 0xFFFF;
	if(iWorld == 0xFFFF)
	{
		pBsp = g_pRenderWorld->m_pMainBsp;
	}
	else
	{
		if(iWorld >= g_pRenderWorld->m_nWorldModels)
			return(FALSE);

		pBsp = *g_pRenderWorld->m_WorldModels[iWorld];
	}

	if(iPoly >= pBsp->m_nPolies)
		return(FALSE);

	pPoly = pBsp->m_Polies[iPoly].m_pPoly;
	if(!pPoly)
		return(FALSE);

	// First see if the viewer is on the front side of the poly.
	dot = VEC_DOT(g_ViewParams.m_Pos, pPoly->m_pSurface->m_pPlane->m_Normal) - pPoly->m_pSurface->m_pPlane->m_Dist;
	if(dot <= 0.01f)
		return(FALSE);

	pVerts = *ppPoints;
	nVerts = *pnPoints;

	// Clip on each edge plane.
	pEndPoint = &pPoly->m_Verts[pPoly->m_nVerts];
	pPrevPoint = pEndPoint - 1;
	for(pCurPoint=pPoly->m_Verts; pCurPoint != pEndPoint; )
	{
		VEC_SUB(vecTo, *pCurPoint->m_pVec, *pPrevPoint->m_pVec);
		VEC_CROSS(thePlane.m_Normal, vecTo, pPoly->m_pSurface->m_pPlane->m_Normal);
		VEC_NORM(thePlane.m_Normal);
		thePlane.m_Dist = VEC_DOT(thePlane.m_Normal, *pCurPoint->m_pVec);

		g_nClipTests++;

		nInside = 0;
		pCur = pVerts;
		pEnd = pCur + nVerts;
		pInside = bInside;
		while(pCur != pEnd)
		{
			*pInside = (VEC_DOT(thePlane.m_Normal, pCur->m_vPos) - thePlane.m_Dist > 0.0f);
			nInside += *pInside;
			++pInside;
			++pCur;
		}

		if(nInside == 0)
		{
			return(FALSE);
		}
		else if(nInside != nVerts)
		{
			pOldOut = pOut;

			iPrev = nVerts - 1;
			pPrev = pVerts + iPrev;
			for(iCur=0; iCur < nVerts; iCur++)
			{
				pCur = pVerts + iCur;

				if(bInside[iPrev])
					*pOut++ = *pPrev;

				if(bInside[iPrev] != bInside[iCur])
				{
					d1 = VEC_DOT(thePlane.m_Normal, pPrev->m_vPos) - thePlane.m_Dist;
					d2 = VEC_DOT(thePlane.m_Normal, pCur->m_vPos) - thePlane.m_Dist;
					t = -d1 / (d2 - d1);
					pOut->m_vPos.x = pPrev->m_vPos.x + ((pCur->m_vPos.x - pPrev->m_vPos.x) * t);
					pOut->m_vPos.y = pPrev->m_vPos.y + ((pCur->m_vPos.y - pPrev->m_vPos.y) * t);
					pOut->m_vPos.z = pPrev->m_vPos.z + ((pCur->m_vPos.z - pPrev->m_vPos.z) * t);
					pOut->m_fU = pPrev->m_fU + ((pCur->m_fU - pPrev->m_fU) * t);
					pOut->m_fV = pPrev->m_fV + ((pCur->m_fV - pPrev->m_fV) * t);
					((BYTE*)&pOut->m_Diffuse)[2] = (BYTE)RoundFloatToLong((float)(((BYTE*)&pPrev->m_Diffuse)[2]) + (float)(((BYTE*)&pCur->m_Diffuse)[2] - ((BYTE*)&pPrev->m_Diffuse)[2]) * t);
					((BYTE*)&pOut->m_Diffuse)[1] = (BYTE)RoundFloatToLong((float)(((BYTE*)&pPrev->m_Diffuse)[1]) + (float)(((BYTE*)&pCur->m_Diffuse)[1] - ((BYTE*)&pPrev->m_Diffuse)[1]) * t);
					((BYTE*)&pOut->m_Diffuse)[0] = (BYTE)RoundFloatToLong((float)(((BYTE*)&pPrev->m_Diffuse)[0]) + (float)(((BYTE*)&pCur->m_Diffuse)[0] - ((BYTE*)&pPrev->m_Diffuse)[0]) * t);
					((BYTE*)&pOut->m_Diffuse)[3] = (BYTE)RoundFloatToLong((float)(((BYTE*)&pPrev->m_Diffuse)[3]) + (float)(((BYTE*)&pCur->m_Diffuse)[3] - ((BYTE*)&pPrev->m_Diffuse)[3]) * t);
					++pOut;
				}

				iPrev = iCur;
				pPrev = pCur;
			}

			nVerts = pOut - pOldOut;
			pVerts = pOldOut;
			pOut += nVerts;
		}

		pPrevPoint = pCurPoint;
		++pCurPoint;
	}

	*ppPoints = pVerts;
	*pnPoints = nVerts;
	return(TRUE);
}


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawRotatableSprite   [0x10024460]
//
//	PURPOSE:	Draws a sprite as a quad in the object's rotation and
//				scale, facing the way that the view sees it, clipped to its
//				ClipperPoly.
//
//	NOTE:		scaleX and scaleY are not used. vCamPos is calculated but
//				not used.
//
// NEAR (Shogo): the same size (6672 bytes). Retail has an inline fsqrt in the
// normal of the clip plane; ours calls _sqrt (this file needs /Oi for
// fsqrt). The FPU schedule of the light grid and the clip is different.
// Tried: one exit label for some or all of the returns.
// Blood II (0x1002e7f0): identical.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2

// The light of a sprite. pCamPos is not used: the retail caller loads it
// in ecx.
static void d3d_GetSpriteColor(LTObject *pObject, SpriteColor *pColor, DVector *pCamPos)
{
	#define CALL_LIGHTGRID_COLOR(_pGrid, _pPos, _pColor)	d3d_GetLightGridColor((_pGrid), (_pPos), (DVector*)(_pColor))

	SPRITE_COLOR_BODY(CALL_LIGHTGRID_COLOR)
}


// Camera-space vertices to the screen. The last argument is not used.
extern __inline void d3d_ProjectVerts(ClipVert *pVerts, int nVerts, DWORD nUnused)
{
	while(nVerts)
	{
		nVerts--;
		d3d_ProjectTLVert((TLVertex*)pVerts, &g_ViewParams);
		pVerts++;
	}
}


static void d3d_DrawRotatableSprite(ViewParams *pParams, LTObject *pObject, DVector *pPos,
	float scaleX, float scaleY, SharedTexture *pTex)
{
	ClipVert verts[4];
	ClipVert clippedVerts[MAX_SPRITE_CLIPVERTS];
	DMatrix mTransform;
	DVector vForward, vToView, vCamPos;
	ClipVert *pVerts, *pVert;
	int nVerts;
	DWORD *pOrder;
	SpriteColor color;
	DWORD specular;
	float fWidth, fHeight;
	float uMin, uMax, vMin, vMax;
	SpriteInstance *pSprite;

	pSprite = (SpriteInstance*)pObject;

	if(!d3d_SetTextureStage(pTex, g_CurTextureStage))
		return;

	fWidth = (float)g_pCurTexture[g_CurTextureStage]->m_pSelf->m_Width;
	fHeight = (float)g_pCurTexture[g_CurTextureStage]->m_pSelf->m_Height;

	d3d_GetFogColor(&pObject->m_Pos, (BYTE*)&specular);

	uMin = 2.0f * g_TextureScale[0][0];
	uMax = (fWidth - 2.0f) * g_TextureScale[0][0];
	vMin = 2.0f * g_TextureScale[0][1];
	vMax = (fHeight - 2.0f) * g_TextureScale[0][1];

	d3d_SetupTransform(&pObject->m_Pos, pObject->m_Rotation, &pObject->m_Scale, &mTransform);

	vForward.x = 0.0f;
	vForward.y = 0.0f;
	vForward.z = -1.0f;
	MatVMul_InPlace_3x3(&mTransform, &vForward);

	VEC_SUB(vToView, pParams->m_Pos, *pPos);
	if(VEC_DOT(vToView, vForward) < 0.0f)
		pOrder = g_SpriteBackOrder;
	else
		pOrder = g_SpriteFrontOrder;

	MatVMul(&vCamPos, &pParams->m_mWorldToCamera, &pObject->m_Pos);

	d3d_GetSpriteColor(pObject, &color, &vCamPos);

	// The quad, in the sprite's own space.
	pVert = &verts[pOrder[0]];
	pVert->m_vPos.x = -fWidth;
	pVert->m_vPos.y = fHeight;
	pVert->m_vPos.z = 0.0f;
	pVert->m_fU = uMin;
	pVert->m_fV = vMin;
	pVert->m_Diffuse = *(DWORD*)&color;
	pVert->m_Specular = specular;

	pVert = &verts[pOrder[1]];
	pVert->m_vPos.x = fWidth;
	pVert->m_vPos.y = fHeight;
	pVert->m_vPos.z = 0.0f;
	pVert->m_fU = uMax;
	pVert->m_fV = vMin;
	pVert->m_Diffuse = *(DWORD*)&color;
	pVert->m_Specular = specular;

	pVert = &verts[pOrder[2]];
	pVert->m_vPos.x = fWidth;
	pVert->m_vPos.y = -fHeight;
	pVert->m_vPos.z = 0.0f;
	pVert->m_fU = uMax;
	pVert->m_fV = vMax;
	pVert->m_Diffuse = *(DWORD*)&color;
	pVert->m_Specular = specular;

	pVert = &verts[pOrder[3]];
	pVert->m_vPos.x = -fWidth;
	pVert->m_vPos.y = -fHeight;
	pVert->m_vPos.z = 0.0f;
	pVert->m_fU = uMin;
	pVert->m_fV = vMax;
	pVert->m_Diffuse = *(DWORD*)&color;
	pVert->m_Specular = specular;

	// Into world space.
	d3d_TransformVerts(verts, 4, &mTransform);

	pVerts = verts;
	nVerts = 4;
	if(pSprite->m_ClipperPoly != INVALID_HPOLY)
	{
		if(!d3d_ClipSprite(pSprite->m_ClipperPoly, &pVerts, &nVerts, clippedVerts))
			return;
	}

	if(!d3d_XFormClip(&pVerts, &nVerts, &g_ViewParams))
		goto ClipFailed;

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
		D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
ClipFailed:
	;
}

#else

static void d3d_DrawRotatableSprite(ViewParams *pParams, LTObject *pObject, DVector *pPos,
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
	DWORD specular;
	float fWidth, fHeight;
	float uMin, uMax, vMin, vMax;
	float fBias;
	SpriteInstance *pSprite;

	pSprite = (SpriteInstance*)pObject;

	if(!d3d_SetTextureStage(pTex, g_CurTextureStage))
		return;

	fWidth = (float)g_pCurTexture[g_CurTextureStage]->m_pSelf->m_Width;
	fHeight = (float)g_pCurTexture[g_CurTextureStage]->m_pSelf->m_Height;

	d3d_GetFogColor(&pObject->m_Pos, (BYTE*)&specular);

	uMax = (fWidth - 2.0f) * g_TextureScale[0][0];
	uMin = 2.0f * g_TextureScale[0][0];
	vMin = 2.0f * g_TextureScale[0][1];
	vMax = (fHeight - 2.0f) * g_TextureScale[0][1];

	d3d_SetupTransform(&pObject->m_Pos, pObject->m_Rotation, &pObject->m_Scale, &mTransform);

	vForward.x = 0.0f;
	vForward.y = 0.0f;
	vForward.z = -1.0f;
	MatVMul_InPlace_3x3(&mTransform, &vForward);

	VEC_SUB(vToView, pParams->m_Pos, *pPos);
	if(VEC_DOT(vToView, vForward) < 0.0f)
		pOrder = g_SpriteBackOrder;
	else
		pOrder = g_SpriteFrontOrder;

	MatVMul(&vCamPos, &pParams->m_mWorldToCamera, &pObject->m_Pos);

	d3d_GetSpriteColor(pObject, &color);

	// The quad, in the sprite's own space.
	pVert = &verts.m_Array[pOrder[0]];
	pVert->m_Specular = specular;
	pVert->m_Diffuse = *(DWORD*)&color;
	pVert->m_fV = (float)vMin;
	pVert->m_vPos.z = 0.0f;
	pVert->m_fU = (float)uMin;
	pVert->m_vPos.y = (float)fHeight;
	pVert->m_vPos.x = -(float)fWidth;

	pVert = &verts.m_Array[pOrder[1]];
	pVert->m_Specular = specular;
	pVert->m_Diffuse = *(DWORD*)&color;
	pVert->m_fU = (float)uMax;
	pVert->m_vPos.z = 0.0f;
	pVert->m_fV = (float)vMin;
	pVert->m_vPos.y = (float)fHeight;
	pVert->m_vPos.x = (float)fWidth;

	pVert = &verts.m_Array[pOrder[2]];
	pVert->m_Specular = specular;
	pVert->m_Diffuse = *(DWORD*)&color;
	pVert->m_fU = (float)uMax;
	pVert->m_vPos.x = (float)fWidth;
	pVert->m_vPos.z = 0.0f;
	pVert->m_vPos.y = -(float)fHeight;
	pVert->m_fV = (float)vMax;

	pVert = &verts.m_Array[pOrder[3]];
	pVert->m_fV = (float)vMax;
	pVert->m_fU = (float)uMin;
	pVert->m_vPos.y = -(float)fHeight;
	pVert->m_vPos.x = -(float)fWidth;
	pVert->m_Specular = specular;
	pVert->m_Diffuse = *(DWORD*)&color;
	pVert->m_vPos.z = 0.0f;

	// Into world space.
	pVert = verts.m_Array;
	for(i=4; i; i--)
	{
		MatVMul_InPlace_H(&mTransform, &pVert->m_vPos);
		pVert++;
	}

	nVerts = 4;
	pVerts = verts.m_Array;
	if(pSprite->m_ClipperPoly != INVALID_HPOLY)
	{
		if(!d3d_ClipSprite(pSprite->m_ClipperPoly, &pVerts, &nVerts, clippedVerts.m_Array))
			return;
	}

	if(!g_ClipFlags)
	{
		// Directly to the screen.
		pVert = pVerts;
		for(i=nVerts; i; i--)
		{
			pVert->m_fRHW = MatVMul_InPlace_H(&g_ViewParams.m_mFullTransform, &pVert->m_vPos);
			pVert++;
		}
	}
	else
	{
		// To camera space, clip, and project.
		pVert = pVerts;
		for(i=nVerts; i; i--)
		{
			MatVMul_InPlace(&g_ViewParams.m_mWorldToCamera, &pVert->m_vPos);
			pVert++;
		}

		if(!d3d_ClipPoly(g_ClipFlags, &pVerts, &nVerts))
			return;

		pVert = pVerts;
		for(i=nVerts; i; i--)
		{
			d3d_ProjectVert(pVert);
			pVert++;
		}
	}

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
		D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
}

#endif

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SpritePreFrame   [0x10025e70]
//
//	NEAR (data only): the bytes are the same as retail, but the scorer
//	maps the operands. Retail puts the higher list (g_NoZSprites,
//	0x1004779c) in eax. icl 2.4 always puts the list at the lower
//	address in eax (tests: the order of the calls, of the definitions,
//	extern declarations before, static, the dl_TieOff forms). The same
//	is true for drawpolygrid and drawworldmodel. Thus the retail .bss
//	order of these lists is not the reverse of the definition order,
//	or retail has another source form.
// ----------------------------------------------------------------------- //

void d3d_SpritePreFrame()
{
	dl_TieOff(&g_NoZSprites);
	dl_TieOff(&g_Sprites);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProcessSprite   [0x10025ea0]
//
//	PURPOSE:	Puts a visible sprite in one of the two sprite queues.
// ----------------------------------------------------------------------- //

void d3d_ProcessSprite(LTObject *pObject)
{
	DLink *pList;
	ObjectLink *pLink;

	if(g_CV_DrawSprites)
	{
		if(pObject->m_Flags & FLAG_SPRITE_NOZ)
			pList = &g_NoZSprites;
		else
			pList = &g_Sprites;

		pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
		pLink->m_pObject = pObject;
		pLink->m_Link.m_pData = pLink;
		dl_Insert(pList, &pLink->m_Link);
	}
}


void d3d_DrawSprite(ViewParams *pParams, LTObject *pObject);

// Draws the sprites of a queue and empties it. The time goes into the
// sprite counter of the scene.
inline void d3d_DrawSpriteList(DLink *pList)
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;
	CBaseCounter cnt;

	cnt_StartCounter(&cnt);

	pCur = pList->m_pNext;
	while(pCur != pList)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		d3d_DrawSprite(&g_ViewParams, pLink->m_pObject);
		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(pList);

	*g_pSceneDesc->m_pTicks_Render_Sprites += cnt_EndCounter(&cnt);
}

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawSprites   [0x10025f30]
//
//	PURPOSE:	Draws the two sprite queues. The FLAG_SPRITE_NOZ sprites
//				are drawn last, with the Z buffer off.
//
// NEAR: the same size. Retail gets the address of each counter with
// "lea edi,[esp+X]" before the argument push; ours uses "mov edi,esp;
// add edi,X" after it. Tried: a pointer to the counter, a ticks local,
// the member types of the counter, the code written out in this
// function, static and not inline list functions.
// ----------------------------------------------------------------------- //

void d3d_DrawSprites()
{
	if(g_Sprites.m_pNext == &g_Sprites && g_NoZSprites.m_pNext == &g_NoZSprites)
		return;

	d3d_DrawSpriteList(&g_Sprites);

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, FALSE);

	d3d_DrawSpriteList(&g_NoZSprites);

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, g_bZBufferEnable);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawSprite   [0x100260a0]
//
//	PURPOSE:	Draws one sprite: a flat quad that faces the view, or (with
//				FLAG_ROTATEABLESPRITE) d3d_DrawRotatableSprite.
//
//	All the exits go to one label: retail has one epilogue only.
//
// NEAR (Shogo): 5816 of 5528 bytes. The flow is the same. The FPU schedule
// and the spills (doubles) of the inline light grid code are different, and
// retail compares the constants of the clamps with "fld; fcomp st(1)".
// Tried: float or double sizes, the clamp forms of the glow factor.
//
// NEAR (Blood II, 0x100307b0): 9400 of 9384 bytes, 82 different
// mnemonics. Everything is the same but two schedules: retail loads the
// arguments of ClipPoly before it calculates the positions of the four
// vertices, and it uses other stack slots for the four temporary vectors of
// the light grid. The flat sprite is an inline function, because the
// inliner then expands d3d_SetStageTexture and MatVMul before the clippers
// use its budget. Tried: the order of the members of a vertex, one pointer
// or one for each vertex, pVerts before or after, the declaration order of
// the light grid.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2

inline void d3d_DrawFlatSprite(ViewParams *pParams, LTObject *pObject, DVector *pPos,
	float scaleX, float scaleY, SharedTexture *pTex)
{
	ClipVert verts[4], *pVerts;
	RTexture *pTexture;
	DVector vCamPos, *pCamPos;
	SpriteColor color;
	SpriteColor specular;
	float fFactor, fBias;
	float fWidth, fHeight, fSizeX, fSizeY;
	float uMin, uMax, vMin, vMax;
	int nVerts, i;

	MatVMul(&vCamPos, &pParams->m_mWorldToCamera, &pObject->m_Pos);
	d3d_GetFogColor(pPos, (BYTE*)&specular);

	if(vCamPos.z <= SPRITE_MINZ)
		return;

	if(!d3d_SetStageTexture(pTex, g_CurTextureStage))
		return;

	pTexture = g_pCurTexture[g_CurTextureStage];
	fWidth = (float)pTexture->m_pSelf->m_Width;
	fHeight = (float)pTexture->m_pSelf->m_Height;

	fSizeY = scaleY * fHeight * pParams->m_fFovYScale;
	uMin = g_TextureScale[0][0] * 2.0f;
	vMax = (fHeight - 2.0f) * g_TextureScale[0][1];
	fSizeX = scaleX * fWidth * pParams->m_fFovXScale;
	vMin = 2.0f * g_TextureScale[0][1];
	uMax = (fWidth - 2.0f) * g_TextureScale[0][0];

	// A glow sprite gets smaller when the view comes near.
	if(pObject->m_Flags & FLAG_GLOWSPRITE)
	{
		fFactor = (vCamPos.z - 10.0f) * (1.0f / 490.0f);
		fFactor = (fFactor < 0.0f) ? 0.0f : ((fFactor > 1.0f) ? 1.0f : fFactor);

		fFactor = fFactor * 1.9f + 0.1f;
		fSizeX *= fFactor;
		fSizeY *= fFactor;
	}

	{
		SpriteColor *pColor = &color;

		SPRITE_COLOR_BODY(GET_LIGHTGRID_COLOR)
	}

	pCamPos = &vCamPos;
	verts[0].m_fU = uMin;
	verts[0].m_fV = vMin;
	verts[0].m_vPos.x = pCamPos->x - fSizeX;
	verts[0].m_vPos.y = pCamPos->y + fSizeY;
	verts[0].m_vPos.z = pCamPos->z;
	verts[0].m_Diffuse = *(DWORD*)&color;
	verts[0].m_Specular = *(DWORD*)&specular;

	verts[1].m_fU = uMax;
	verts[1].m_fV = vMin;
	verts[1].m_vPos.x = pCamPos->x + fSizeX;
	verts[1].m_vPos.y = pCamPos->y + fSizeY;
	verts[1].m_vPos.z = pCamPos->z;
	verts[1].m_Diffuse = *(DWORD*)&color;
	verts[1].m_Specular = *(DWORD*)&specular;

	verts[2].m_fU = uMax;
	verts[2].m_fV = vMax;
	verts[2].m_vPos.x = pCamPos->x + fSizeX;
	verts[2].m_vPos.y = pCamPos->y - fSizeY;
	verts[2].m_vPos.z = pCamPos->z;
	verts[2].m_Diffuse = *(DWORD*)&color;
	verts[2].m_Specular = *(DWORD*)&specular;

	verts[3].m_fU = uMin;
	verts[3].m_fV = vMax;
	verts[3].m_vPos.x = pCamPos->x - fSizeX;
	verts[3].m_vPos.y = pCamPos->y - fSizeY;
	verts[3].m_vPos.z = pCamPos->z;
	verts[3].m_Diffuse = *(DWORD*)&color;
	verts[3].m_Specular = *(DWORD*)&specular;

	pVerts = verts;
	nVerts = 4;
	if(!ClipPoly(g_ClipFlags, &pVerts, &nVerts))
		return;

	if(pObject->m_Flags & FLAG_SPRITEBIAS)
	{
		// Move it to the view, but not past the near Z.
		fBias = SPRITE_POSITION_ZBIAS;
		if(fBias + pCamPos->z < SPRITE_MINZ)
			fBias = SPRITE_MINZ - pCamPos->z;

		for(i=0; i < nVerts; i++)
			d3d_ProjectBiasedSpriteVert(&pVerts[i], &pVerts[i].m_vPos, fBias, 0);
	}
	else
	{
		d3d_ProjectVerts(pVerts, nVerts, 0);
	}

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
		D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
}

void d3d_DrawSprite(ViewParams *pParams, LTObject *pObject)
{
	SpriteInstance *pSprite;
	SpriteEntry *pFrame;

	pSprite = (SpriteInstance*)pObject;
	pFrame = pSprite->m_pCurFrame;
	if(pSprite->m_pCurAnim && pFrame && pFrame->m_pTex)
	{
		// Is it in the view frustum?
		if(d3d_ClipSphere(&pObject->m_Pos,
			((pObject->m_Scale.x > pObject->m_Scale.y) ? pObject->m_Scale.x : pObject->m_Scale.y) * SPRITE_RADIUS_SCALE,
			pParams->m_ClipPlanes, &g_ClipFlags))
		{
			if(pObject->m_Flags & FLAG_ROTATEABLESPRITE)
				d3d_DrawRotatableSprite(pParams, pObject, &pObject->m_Pos, pObject->m_Scale.x, pObject->m_Scale.y, pFrame->m_pTex);
			else
				d3d_DrawFlatSprite(pParams, pObject, &pObject->m_Pos, pObject->m_Scale.x, pObject->m_Scale.y, pFrame->m_pTex);
		}
	}
}

#else

void d3d_DrawSprite(ViewParams *pParams, LTObject *pObject)
{
	ClipVert verts[4], *pVerts, *pVert;
	SpriteInstance *pSprite;
	SpriteEntry *pFrame;
	SharedTexture *pTex;
	RTexture *pTexture;
	DVector vCamPos, *pPos;
	SpriteColor color;
	DWORD specular;
	float fRadius, fDist, fFactor, fBias, scaleX, scaleY;
	float fWidth, fHeight, fSizeX, fSizeY;
	float uMin, uMax, vMin, vMax;
	DPlane *pPlane;
	int nVerts, i;

	pVerts = verts;
	pSprite = (SpriteInstance*)pObject;

	pFrame = pSprite->m_pCurFrame;
	if(!pSprite->m_pCurAnim || !pFrame || !pFrame->m_pTex)
		goto Done;

	// Is it in the view frustum?
	fRadius = ((pObject->m_Scale.y < pObject->m_Scale.x) ? pObject->m_Scale.x : pObject->m_Scale.y) * SPRITE_RADIUS_SCALE;
	pPos = &pObject->m_Pos;

	g_ClipFlags = CPLANE_ALL;
	pPlane = pParams->m_ClipPlanes;
	for(i=0; i < 6; i++)
	{
		fDist = VEC_DOT(pPlane->m_Normal, pObject->m_Pos) - pPlane->m_Dist;
		if(fDist < -fRadius)
			goto Done;

		if(fDist > fRadius)
			g_ClipFlags &= ~(1 << i);

		pPlane++;
	}

	if(pObject->m_Flags & FLAG_ROTATEABLESPRITE)
	{
		d3d_DrawRotatableSprite(pParams, pObject, pPos, pObject->m_Scale.x, pObject->m_Scale.y, pFrame->m_pTex);
		goto Done;
	}

	pTex = pFrame->m_pTex;
	scaleY = pObject->m_Scale.y;
	scaleX = pObject->m_Scale.x;

	MatVMul(&vCamPos, &pParams->m_mWorldToCamera, &pObject->m_Pos);
	d3d_GetFogColor(pPos, (BYTE*)&specular);

	if(vCamPos.z <= SPRITE_MINZ)
		goto Done;

	if(!d3d_SetTextureStageInline(pTex, g_CurTextureStage))
		goto Done;

	pTexture = g_pCurTexture[g_CurTextureStage];
	fWidth = (float)pTexture->m_pSelf->m_Width;
	fHeight = (float)pTexture->m_pSelf->m_Height;

	fSizeY = scaleY * fHeight * pParams->m_fFovYScale;
	uMin = g_TextureScale[0][0] * 2.0f;
	vMax = (fHeight - 2.0f) * g_TextureScale[0][1];
	fSizeX = scaleX * fWidth * pParams->m_fFovXScale;
	vMin = 2.0f * g_TextureScale[0][1];
	uMax = (fWidth - 2.0f) * g_TextureScale[0][0];

	// A glow sprite gets smaller when the view comes near.
	if(pObject->m_Flags & FLAG_GLOWSPRITE)
	{
		fFactor = (vCamPos.z - 10.0f) * (1.0f / 490.0f);
		if(fFactor < 0.0f)
			fFactor = 0.0f;
		else if(fFactor > 1.0f)
			fFactor = 1.0f;

		fFactor = fFactor * 1.9f + 0.1f;
		fSizeX *= fFactor;
		fSizeY *= fFactor;
	}

	d3d_GetSpriteColor(pObject, &color);

	pVerts[0].m_vPos.x = vCamPos.x - (float)fSizeX;
	pVerts[0].m_vPos.y = vCamPos.y + (float)fSizeY;
	pVerts[0].m_vPos.z = vCamPos.z;
	pVerts[0].m_Diffuse = *(DWORD*)&color;
	pVerts[0].m_Specular = specular;
	pVerts[0].m_fU = (float)uMin;
	pVerts[0].m_fV = (float)vMin;

	pVerts[1].m_vPos.x = vCamPos.x + (float)fSizeX;
	pVerts[1].m_vPos.y = vCamPos.y + (float)fSizeY;
	pVerts[1].m_vPos.z = vCamPos.z;
	pVerts[1].m_Diffuse = *(DWORD*)&color;
	pVerts[1].m_Specular = specular;
	pVerts[1].m_fU = (float)uMax;
	pVerts[1].m_fV = (float)vMin;

	pVerts[2].m_vPos.x = vCamPos.x + (float)fSizeX;
	pVerts[2].m_vPos.y = vCamPos.y - (float)fSizeY;
	pVerts[2].m_vPos.z = vCamPos.z;
	pVerts[2].m_Diffuse = *(DWORD*)&color;
	pVerts[2].m_Specular = specular;
	pVerts[2].m_fU = (float)uMax;
	pVerts[2].m_fV = (float)vMax;

	pVerts[3].m_vPos.x = vCamPos.x - (float)fSizeX;
	pVerts[3].m_vPos.y = vCamPos.y - (float)fSizeY;
	pVerts[3].m_vPos.z = vCamPos.z;
	pVerts[3].m_Diffuse = *(DWORD*)&color;
	pVerts[3].m_Specular = specular;
	pVerts[3].m_fU = (float)uMin;
	pVerts[3].m_fV = (float)vMax;

	nVerts = 4;
	if(!d3d_ClipPoly(g_ClipFlags, &pVerts, &nVerts))
		goto Done;

	if(pObject->m_Flags & FLAG_SPRITEBIAS)
	{
		// Move it to the view, but not past the near Z.
		fBias = SPRITE_POSITION_ZBIAS;
		if(fBias + vCamPos.z < SPRITE_MINZ)
			fBias = SPRITE_MINZ - vCamPos.z;

		for(i=0; i < nVerts; i++)
			d3d_ProjectBiasedVert(&pVerts[i], fBias);
	}
	else
	{
		pVert = pVerts;
		for(i=nVerts; i; i--)
		{
			d3d_ProjectVert(pVert);
			pVert++;
		}
	}

	g_pD3DDevice->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, pVerts, nVerts,
		D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
Done:
	;
}

#endif

// The constructor of the fixed array is at the end of the file: the
// compiler does not inline it (retail calls it).
template<class T, int N>
CFixedArray<T, N>::CFixedArray(int nElements)
{
}
