// drawpsys_tri.cpp -- texture stages and the particle system draw.
//
// d3d.ren 0x10007a00 .. 0x10009390: 8 functions, 6544 bytes.
//
// The texture stage code (dl_Insert, d3d_SetTextureDirect,
// d3d_SetTextureStage), the object transform (quat_ConvertToMatrix,
// d3d_SetupTransform) and the particle system draw (d3d_DrawParticleSystem
// and its batch drawer d3d_DrawParticleBatch). The batch drawer is static:
// it has only a register entry (eax, edx, ecx and st0).
//
// Evidence: A new .data1 pool. The dynamic initializer 0x10009380 (only
// ret) is the last function: icl puts the initializer after the functions
// of its file. The initializer is the empty constructor of the global
// DVector g_PSColorScale (0x100452f0).
//
// Related source: PH drawmodel_clip.cpp (d3d_SetTexture,
// d3d_SetTextureDirect), NOLF ltquatbase.cpp (quat_ConvertToMatrix),
// the SDK's dlink.h and matrix_ops.h.
//
// Functions (retail address, size, name):
//   0x10007a00    32  dl_Insert (SDK dlink.h, not inline here)
//   0x10007a20   256  quat_ConvertToMatrix
//   0x10007b20   320  d3d_SetupTransform
//   0x10007c60   176  d3d_SetTextureDirect
//   0x10007d10   176  d3d_SetTextureStage
//   0x10007dc0  3872  d3d_DrawParticleSystem
//   0x10008ce0  1696  d3d_DrawParticleBatch (static)
//   0x10009380    16  dynamic initializer (only ret)


// Includes...

#include <windows.h>
#include <ddraw.h>
#include <d3d.h>
#include "counter.h"


// The SDK types (basetypes_de.h, dlink.h, matrix_ops.h), as d3d.ren uses
// them. The empty constructor of DVector gives the empty initializer.

struct DVector
{
	DVector() {}

	float x, y, z;
};

typedef struct
{
	float m[4][4];
} DMatrix;

struct DPlane
{
	DVector		m_Normal;
	float		m_Dist;
};

class DLink
{
public:
	DLink		*m_pPrev, *m_pNext;
	void		*m_pData;
};

__inline void dl_Remove(DLink *pLink)
{
	pLink->m_pPrev->m_pNext = pLink->m_pNext;
	pLink->m_pNext->m_pPrev = pLink->m_pPrev;
}

static __inline void MatMul(DMatrix *pDest, DMatrix *pMat1, DMatrix *pMat2)
{
	pDest->m[0][0] = pMat1->m[0][0]*pMat2->m[0][0] + pMat1->m[0][1]*pMat2->m[1][0] + pMat1->m[0][2]*pMat2->m[2][0] + pMat1->m[0][3]*pMat2->m[3][0];
	pDest->m[1][0] = pMat1->m[1][0]*pMat2->m[0][0] + pMat1->m[1][1]*pMat2->m[1][0] + pMat1->m[1][2]*pMat2->m[2][0] + pMat1->m[1][3]*pMat2->m[3][0];
	pDest->m[2][0] = pMat1->m[2][0]*pMat2->m[0][0] + pMat1->m[2][1]*pMat2->m[1][0] + pMat1->m[2][2]*pMat2->m[2][0] + pMat1->m[2][3]*pMat2->m[3][0];
	pDest->m[3][0] = pMat1->m[3][0]*pMat2->m[0][0] + pMat1->m[3][1]*pMat2->m[1][0] + pMat1->m[3][2]*pMat2->m[2][0] + pMat1->m[3][3]*pMat2->m[3][0];

	pDest->m[0][1] = pMat1->m[0][0]*pMat2->m[0][1] + pMat1->m[0][1]*pMat2->m[1][1] + pMat1->m[0][2]*pMat2->m[2][1] + pMat1->m[0][3]*pMat2->m[3][1];
	pDest->m[1][1] = pMat1->m[1][0]*pMat2->m[0][1] + pMat1->m[1][1]*pMat2->m[1][1] + pMat1->m[1][2]*pMat2->m[2][1] + pMat1->m[1][3]*pMat2->m[3][1];
	pDest->m[2][1] = pMat1->m[2][0]*pMat2->m[0][1] + pMat1->m[2][1]*pMat2->m[1][1] + pMat1->m[2][2]*pMat2->m[2][1] + pMat1->m[2][3]*pMat2->m[3][1];
	pDest->m[3][1] = pMat1->m[3][0]*pMat2->m[0][1] + pMat1->m[3][1]*pMat2->m[1][1] + pMat1->m[3][2]*pMat2->m[2][1] + pMat1->m[3][3]*pMat2->m[3][1];

	pDest->m[0][2] = pMat1->m[0][0]*pMat2->m[0][2] + pMat1->m[0][1]*pMat2->m[1][2] + pMat1->m[0][2]*pMat2->m[2][2] + pMat1->m[0][3]*pMat2->m[3][2];
	pDest->m[1][2] = pMat1->m[1][0]*pMat2->m[0][2] + pMat1->m[1][1]*pMat2->m[1][2] + pMat1->m[1][2]*pMat2->m[2][2] + pMat1->m[1][3]*pMat2->m[3][2];
	pDest->m[2][2] = pMat1->m[2][0]*pMat2->m[0][2] + pMat1->m[2][1]*pMat2->m[1][2] + pMat1->m[2][2]*pMat2->m[2][2] + pMat1->m[2][3]*pMat2->m[3][2];
	pDest->m[3][2] = pMat1->m[3][0]*pMat2->m[0][2] + pMat1->m[3][1]*pMat2->m[1][2] + pMat1->m[3][2]*pMat2->m[2][2] + pMat1->m[3][3]*pMat2->m[3][2];

	pDest->m[0][3] = pMat1->m[0][0]*pMat2->m[0][3] + pMat1->m[0][1]*pMat2->m[1][3] + pMat1->m[0][2]*pMat2->m[2][3] + pMat1->m[0][3]*pMat2->m[3][3];
	pDest->m[1][3] = pMat1->m[1][0]*pMat2->m[0][3] + pMat1->m[1][1]*pMat2->m[1][3] + pMat1->m[1][2]*pMat2->m[2][3] + pMat1->m[1][3]*pMat2->m[3][3];
	pDest->m[2][3] = pMat1->m[2][0]*pMat2->m[0][3] + pMat1->m[2][1]*pMat2->m[1][3] + pMat1->m[2][2]*pMat2->m[2][3] + pMat1->m[2][3]*pMat2->m[3][3];
	pDest->m[3][3] = pMat1->m[3][0]*pMat2->m[0][3] + pMat1->m[3][1]*pMat2->m[1][3] + pMat1->m[3][2]*pMat2->m[2][3] + pMat1->m[3][3]*pMat2->m[3][3];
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
	float one_over_w = 1.0f / (pMat->m[3][0]*pSrc->x + pMat->m[3][1]*pSrc->y + pMat->m[3][2]*pSrc->z + pMat->m[3][3]);
	DVector temp;

	temp.x = one_over_w * (pMat->m[0][0]*pSrc->x + pMat->m[0][1]*pSrc->y + pMat->m[0][2]*pSrc->z + pMat->m[0][3]);
	temp.y = one_over_w * (pMat->m[1][0]*pSrc->x + pMat->m[1][1]*pSrc->y + pMat->m[1][2]*pSrc->z + pMat->m[1][3]);
	temp.z = one_over_w * (pMat->m[2][0]*pSrc->x + pMat->m[2][1]*pSrc->y + pMat->m[2][2]*pSrc->z + pMat->m[2][3]);

	pSrc->x = temp.x;
	pSrc->y = temp.y;
	pSrc->z = temp.z;
	return one_over_w;
}


// The engine structures that this file reads (de_objects.h).

struct PSParticle
{
	DVector		m_Velocity;			// +0x00
	DVector		m_Color;			// +0x0c 0-255
	PSParticle	*m_pNext;			// +0x18
	DVector		m_Pos;				// +0x1c
	float		m_Unknown28;		// +0x28
	PSParticle	*m_pPrev;			// +0x2c
};

class LTParticleSystem
{
public:
	char		m_Pad00[0x30];
	BYTE		m_ColorR;			// +0x30
	BYTE		m_ColorG;			// +0x31
	BYTE		m_ColorB;			// +0x32
	BYTE		m_ColorA;			// +0x33
	void		*m_Attachments;		// +0x34
	DVector		m_Pos;				// +0x38
	float		m_Rotation[4];		// +0x44 (a quaternion)
	DVector		m_Scale;			// +0x54
	char		m_Pad60[0x128 - 0x60];
	PSParticle	m_ParticleHead;		// +0x128 (m_pNext at +0x140)
	void		*m_pParticleBank;	// +0x158
	void		*m_pCurTexture;		// +0x15c (a SharedTexture)
	char		m_Pad160[0x19c - 0x160];
	int			m_nParticles;		// +0x19c
	char		m_Pad1a0[0x1c0 - 0x1a0];
	float		m_ParticleRadius;	// +0x1c0
	DWORD		m_psFlags;			// +0x1c4
};

// PS_ flags (m_psFlags).
#define PS_SHADOWS			2

// The engine's texture (only the render data is used here).
struct SharedTexture
{
	char		m_Pad00[8];
	struct RTexture	*m_pRenderData;	// +0x08
};

// The BSP node (de_world.h): only a pointer here.
class Node;


// A counter that adds its time to a DWORD at the end of its scope.
class CountAdder : public CBaseCounter
{
public:
				CountAdder(DWORD *pCount)
				{
					m_pCount = pCount;
					cnt_StartCounter(this);
				}

				~CountAdder()
				{
					*m_pCount += cnt_EndCounter(this);
				}

	DWORD		*m_pCount;
};


// Defined in other files (to headers at integration)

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
	char		m_Pad00[0x1c];
	int			m_Left;				// +0x1c
	int			m_Top;				// +0x20
	int			m_Right;			// +0x24
	int			m_Bottom;			// +0x28
	float		m_fScreenMinX;		// +0x2c
	float		m_fScreenMaxX;		// +0x30
	float		m_fScreenMinY;		// +0x34
	float		m_fScreenMaxY;		// +0x38
	char		m_Pad3c[0x88 - 0x3c];
	float		m_NearZ;			// +0x88
	float		m_FarZ;				// +0x8c
	float		m_Unknown90;		// +0x90
	float		m_fFovXScale;		// +0x94
	char		m_Pad98[0x11c - 0x98];
	DMatrix		m_mProjection;		// +0x11c (camera to clip space)
	DMatrix		m_mDevice;			// +0x15c (clip space to the screen)
};

// common_draw.cpp: the scene description (only +0x14 here).
struct SceneDesc
{
	char		m_Pad00[0x14];
	DWORD		*m_pTicks_Render_Particles;	// +0x14
};

struct WorldBspInfo
{
	char		m_Pad00[0x44];
	Node		*m_pRootNode;		// +0x44
};

extern ViewParams		g_ViewParams;					// 0x1004551c (common_draw.cpp)
extern "C" WORD			g_10045a1c;						// common_draw.cpp: the frame code
extern "C" DWORD		g_100458f4;						// common_draw.cpp: texture changes
extern "C" SceneDesc	*g_10045a28;					// common_draw.cpp: the scene
extern "C" WorldBspInfo	*g_10045a24;					// common_draw.cpp: the world BSP
extern "C" float		g_100459dc;						// common_draw.cpp: the light scale (r)
extern "C" float		g_100459e0;						// common_draw.cpp: (g)
extern "C" float		g_100459e4;						// common_draw.cpp: (b)
extern "C" DWORD		g_100459c0;						// common_draw.cpp: particles drawn

extern RenderStruct			*g_pStruct;					// 0x10045c84 (common_stuff.cpp)
extern LPDIRECT3DDEVICE3	g_pD3DDevice;				// 0x100461f8 (d3d_init.cpp)
extern DWORD				g_CurTextureStage;			// 0x1004603c (d3d_init.cpp)
extern RTexture				*g_pCurTexture[2];			// 0x10046520 (d3d_texture.cpp)
extern float				g_TextureScale[2][2];		// 0x10046510 (d3d_texture.cpp)
extern DLink				g_TextureList;				// 0x10041958 (d3d_texture.cpp)
extern "C" WORD				*g_100466c0;				// drawparticles.cpp: the m_pArray of the
														// CMoArray<WORD> of the quad indices

int		d3d_SetTexture(void *pTexture, DWORD stage, DWORD flags);	// 0x10019690 (d3d_texture.cpp):
																	// makes the RTexture of a texture
Node*	IntersectLine(Node *pRoot, DVector *pPoint1, DVector *pPoint2,
			DVector *pIPos, DPlane *pIPlane, void *pUnknown);		// 0x1002a0a0 (intersect_line.cpp)


// Globals...

DVector		g_PSColorScale;			// 0x100452f0 (the light scale of the particles)
float		g_PSUMin;				// 0x100452ec
float		g_PSVMin;				// 0x100452e8
float		g_PSUMax;				// 0x100452e4
float		g_PSVMax;				// 0x100452e0


#define MAX_PS_BATCH		128

#define PSDRAW_NORMAL		1
#define PSDRAW_SHADOW		2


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


static PSParticle* d3d_DrawParticleBatch(LTParticleSystem *pSystem, PSParticle *pParticle,
	int nParticles, DMatrix *pMat, int drawMode, float fParticleSize);


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	dl_Insert   [0x10007a00]
//
//	PURPOSE:	The SDK's dl_Insert (dlink.h). Here it is not inline: it is
//				the first function of the file, before its caller.
// ----------------------------------------------------------------------- //

void dl_Insert(DLink *pAfter, DLink *pLink)
{
	pLink->m_pPrev = pAfter;
	pLink->m_pNext = pAfter->m_pNext;
	pLink->m_pPrev->m_pNext = pLink->m_pNext->m_pPrev = pLink;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	quat_ConvertToMatrix   [0x10007a20]
// ----------------------------------------------------------------------- //

void quat_ConvertToMatrix(float *pQuat, float mat[4][4])
{
	float s, xs, ys, zs, wx, wy, wz, xx, xy, xz, yy, yz, zz;

	s = 2.0f / ((pQuat[0] * pQuat[0]) + (pQuat[1] * pQuat[1]) +
		(pQuat[2] * pQuat[2]) + (pQuat[3] * pQuat[3]));

	xs = pQuat[0] * s;
	ys = pQuat[1] * s;
	zs = pQuat[2] * s;

	wx = pQuat[3] * xs;
	wy = pQuat[3] * ys;
	wz = pQuat[3] * zs;

	xx = pQuat[0] * xs;
	xy = pQuat[0] * ys;
	xz = pQuat[0] * zs;

	yy = pQuat[1] * ys;
	yz = pQuat[1] * zs;

	zz = pQuat[2] * zs;

	mat[0][0] = 1.0f - (yy + zz);
	mat[0][1] = xy - wz;
	mat[0][2] = xz + wy;

	mat[1][0] = xy + wz;
	mat[1][1] = 1.0f - (xx + zz);
	mat[1][2] = yz - wx;

	mat[2][0] = xz - wy;
	mat[2][1] = yz + wx;
	mat[2][2] = 1.0f - (xx + yy);

	mat[0][3] = mat[1][3] = mat[2][3] = mat[3][0] = mat[3][1] = mat[3][2] = 0.0f;
	mat[3][3] = 1.0f;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetupTransform   [0x10007b20]
//
//	PURPOSE:	Makes the transform of an object from its position, rotation
//				and scale. A rotation value out of range becomes 0 (w: 1).
// ----------------------------------------------------------------------- //

void d3d_SetupTransform(DVector *pPos, float *pRot, DVector *pScale, DMatrix *pMat)
{
	if(pRot[0] > 100000.0f || pRot[0] < -100000.0f)
		pRot[0] = 0.0f;

	if(pRot[1] > 100000.0f || pRot[1] < -100000.0f)
		pRot[1] = 0.0f;

	if(pRot[2] > 100000.0f || pRot[2] < -100000.0f)
		pRot[2] = 0.0f;

	if(pRot[3] > 100000.0f || pRot[3] < -100000.0f)
		pRot[3] = 1.0f;

	quat_ConvertToMatrix(pRot, pMat->m);

	pMat->m[0][0] *= pScale->x;
	pMat->m[1][0] *= pScale->x;
	pMat->m[2][0] *= pScale->x;

	pMat->m[0][1] *= pScale->y;
	pMat->m[1][1] *= pScale->y;
	pMat->m[2][1] *= pScale->y;

	pMat->m[0][2] *= pScale->z;
	pMat->m[1][2] *= pScale->z;
	pMat->m[2][2] *= pScale->z;

	pMat->m[0][3] = pPos->x;
	pMat->m[1][3] = pPos->y;
	pMat->m[2][3] = pPos->z;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetTextureDirect   [0x10007c60]
//
//	PURPOSE:	Puts a texture on its stage. The first use in a frame moves
//				it to the end of the texture list (most recently used) and
//				counts its memory.
// ----------------------------------------------------------------------- //

void d3d_SetTextureDirect(RTexture *pTexture)
{
	DWORD iStage;
	float fInvWidth, fInvHeight;

	g_pCurTexture[pTexture->m_Stage] = pTexture;

	if(pTexture->m_FrameCode != g_10045a1c)
	{
		dl_Remove(&pTexture->m_Link);
		dl_Insert(g_TextureList.m_pPrev, &pTexture->m_Link);
		g_pStruct->m_nTrisDrawn += pTexture->m_MemoryUse;
		pTexture->m_FrameCode = g_10045a1c;
	}

	g_pD3DDevice->SetTexture(pTexture->m_Stage, pTexture->m_pD3DTexture);

	fInvWidth = pTexture->m_fInvWidth;
	iStage = pTexture->m_Stage;
	fInvHeight = pTexture->m_fInvHeight;
	g_100458f4++;
	g_TextureScale[iStage][0] = fInvWidth;
	g_TextureScale[iStage][1] = fInvHeight;
}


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


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_SetTextureStage   [0x10007d10]
//
//	PURPOSE:	Binds a texture to a stage: its copy for that stage, made
//				(and chained to the others) if there is none yet.
// ----------------------------------------------------------------------- //

int d3d_SetTextureStage(SharedTexture *pTexture, DWORD iStage)
{
	RTexture *pRenderData, *pCur;

	pRenderData = pTexture->m_pRenderData;

	if(pRenderData && (pCur = d3d_FindStageTexture(pRenderData, iStage)))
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

	d3d_SetTextureDirect(pCur);
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawParticleSystem   [0x10007dc0]
// ----------------------------------------------------------------------- //

void d3d_DrawParticleSystem(LTParticleSystem *pSystem)
{
	CountAdder cntAdd(g_10045a28->m_pTicks_Render_Particles);
	DMatrix mObj, mShadow, mTemp, mFull;
	DMatrix *pShadow;
	DVector vFrom, vTo, vIPos;
	DPlane iPlane;
	RTexture *pTex;
	PSParticle *pParticle;
	int i, nBatches, nLeft;

	if(!pSystem->m_pCurTexture || !d3d_SetTextureStage((SharedTexture*)pSystem->m_pCurTexture, g_CurTextureStage))
	{
		g_PSVMax = g_PSUMax = g_PSVMin = g_PSUMin = 0.0f;

		if(g_pCurTexture[g_CurTextureStage])
		{
			g_pD3DDevice->SetTexture(0, NULL);
			g_pCurTexture[g_CurTextureStage] = NULL;
		}
	}
	else
	{
		pTex = g_pCurTexture[g_CurTextureStage];
		g_PSUMin = g_TextureScale[0][0] * 2.0f;
		g_PSVMin = 2.0f * g_TextureScale[0][1];
		g_PSUMax = ((float)pTex->m_pSelf->m_Width - 2.0f) * g_TextureScale[0][0];
		g_PSVMax = ((float)pTex->m_pSelf->m_Height - 2.0f) * g_TextureScale[0][1];
	}

	d3d_SetupTransform(&pSystem->m_Pos, pSystem->m_Rotation, &pSystem->m_Scale, &mObj);
	MatMul(&mFull, &g_ViewParams.m_mProjection, &mObj);

	vFrom = pSystem->m_Pos;

	g_PSColorScale.x = g_100459dc;
	g_PSColorScale.y = g_100459e0;
	g_PSColorScale.z = g_100459e4;

	pParticle = pSystem->m_ParticleHead.m_pNext;
	nBatches = pSystem->m_nParticles / MAX_PS_BATCH;
	nLeft = pSystem->m_nParticles - nBatches * MAX_PS_BATCH;
	for(i=0; i < nBatches; i++)
	{
		pParticle = d3d_DrawParticleBatch(pSystem, pParticle, MAX_PS_BATCH, &mFull,
			PSDRAW_NORMAL, pSystem->m_ParticleRadius);
	}

	if(nLeft)
	{
		d3d_DrawParticleBatch(pSystem, pParticle, nLeft, &mFull,
			PSDRAW_NORMAL, pSystem->m_ParticleRadius);
	}

	// The shadow: the particles projected along -y on the first world
	// polygon under the system.
	if(pSystem->m_psFlags & PS_SHADOWS)
	{
		vTo.x = vFrom.x;
		vTo.y = vFrom.y - 200.0f;
		vTo.z = vFrom.z;

		if(IntersectLine(g_10045a24->m_pRootNode, &vFrom, &vTo, &vIPos, &iPlane, NULL))
		{
			pShadow = &mShadow;
			pShadow->m[0][0] = iPlane.m_Normal.y;
			pShadow->m[0][1] = 0.0f;
			pShadow->m[0][2] = 0.0f;
			pShadow->m[0][3] = 0.0f;

			pShadow->m[1][0] = -iPlane.m_Normal.x;
			pShadow->m[1][1] = 0.0f;
			pShadow->m[1][2] = -iPlane.m_Normal.z;
			pShadow->m[1][3] = iPlane.m_Dist;

			pShadow->m[2][0] = 0.0f;
			pShadow->m[2][1] = 0.0f;
			pShadow->m[2][2] = iPlane.m_Normal.y;
			pShadow->m[2][3] = 0.0f;

			pShadow->m[3][0] = 0.0f;
			pShadow->m[3][1] = 0.0f;
			pShadow->m[3][2] = 0.0f;
			pShadow->m[3][3] = iPlane.m_Normal.y;

			g_PSColorScale.x = g_PSColorScale.y = g_PSColorScale.z = 0.0f;

			MatMul(&mTemp, &g_ViewParams.m_mProjection, &mShadow);
			MatMul(&mShadow, &mTemp, &mObj);

			pParticle = pSystem->m_ParticleHead.m_pNext;
			nBatches = pSystem->m_nParticles / MAX_PS_BATCH;
			nLeft = pSystem->m_nParticles - nBatches * MAX_PS_BATCH;
			for(i=0; i < nBatches; i++)
			{
				pParticle = d3d_DrawParticleBatch(pSystem, pParticle, MAX_PS_BATCH, &mShadow,
					PSDRAW_SHADOW, 1.0f);
			}

			if(nLeft)
			{
				d3d_DrawParticleBatch(pSystem, pParticle, nLeft, &mShadow,
					PSDRAW_SHADOW, 1.0f);
			}
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawParticleBatch   [0x10008ce0]
//
//	PURPOSE:	Draws at most MAX_PS_BATCH particles of a system, starting at
//				pParticle. Returns the next particle.
//
//	RETAIL BUG:	only PSDRAW_NORMAL draws. The shadow pass (PSDRAW_SHADOW)
//				walks no particle and draws nothing.
// ----------------------------------------------------------------------- //

static PSParticle* d3d_DrawParticleBatch(LTParticleSystem *pSystem, PSParticle *pParticle,
	int nParticles, DMatrix *pMat, int drawMode, float fParticleSize)
{
	D3DTLVERTEX verts[MAX_PS_BATCH * 4];
	D3DTLVERTEX *pVert, *pStart;
	DVector vColor;
	DVector vPt;
	float fRHW, fSizeScale, fSize;
	float fUMin, fVMin, fUMax, fVMax;
	float x0, y0, x1, y1;
	float u0, v0, u1, v1;
	DWORD alpha, color;
	long r, g, b;
	int nVerts, nQuads;

	vColor.x = pSystem->m_ColorR * g_PSColorScale.x;
	vColor.y = pSystem->m_ColorG * g_PSColorScale.y;
	vColor.z = pSystem->m_ColorB * g_PSColorScale.z;
	fSizeScale = g_ViewParams.m_fFovXScale * fParticleSize * (float)(g_ViewParams.m_Right - g_ViewParams.m_Left);
	alpha = (DWORD)pSystem->m_ColorA << 24;

	pVert = pStart = verts;
	fUMin = g_PSUMin;
	fVMin = g_PSVMin;
	fUMax = g_PSUMax;
	fVMax = g_PSVMax;

	if(drawMode == PSDRAW_NORMAL)
	{
		while(nParticles)
		{
			MatVMul_H(&vPt, pMat, &pParticle->m_Pos);

			if(vPt.z > g_ViewParams.m_NearZ && vPt.z < g_ViewParams.m_FarZ &&
				vPt.x > -vPt.z && vPt.x < vPt.z && vPt.y < vPt.z && vPt.y > -vPt.z)
			{
				fRHW = MatVMul_InPlace_H(&g_ViewParams.m_mDevice, &vPt);
				fSize = fSizeScale * fRHW;

				r = RoundFloatToLong(vColor.x * pParticle->m_Color.x);
				g = RoundFloatToLong(vColor.y * pParticle->m_Color.y);
				b = RoundFloatToLong(vColor.z * pParticle->m_Color.z);
				color = alpha | (r << 16) | (g << 8) | b;

				u0 = fUMin;
				v0 = fVMin;
				u1 = fUMax;
				v1 = fVMax;

				x0 = vPt.x - fSize;
				x1 = vPt.x + fSize;
				y0 = vPt.y - fSize;
				y1 = vPt.y + fSize;

				if(x0 < g_ViewParams.m_fScreenMinX)
				{
					u0 += (u1 - u0) * (g_ViewParams.m_fScreenMinX - x0) / (x1 - x0);
					x0 = g_ViewParams.m_fScreenMinX;
				}

				if(y0 < g_ViewParams.m_fScreenMinY)
				{
					v0 += (v1 - v0) * (g_ViewParams.m_fScreenMinY - y0) / (y1 - y0);
					y0 = g_ViewParams.m_fScreenMinY;
				}

				if(x1 > g_ViewParams.m_fScreenMaxX)
				{
					u1 = u0 + (u1 - u0) * (g_ViewParams.m_fScreenMaxX - x0) / (x1 - x0);
					x1 = g_ViewParams.m_fScreenMaxX;
				}

				if(y1 > g_ViewParams.m_fScreenMaxY)
				{
					v1 = v0 + (v1 - v0) * (g_ViewParams.m_fScreenMaxY - y0) / (y1 - y0);
					y1 = g_ViewParams.m_fScreenMaxY;
				}

				pVert[0].sx = x0;
				pVert[0].sy = y0;
				pVert[0].sz = vPt.z;
				pVert[0].rhw = fRHW;
				pVert[0].color = color;
				pVert[0].tu = u0;
				pVert[0].tv = v0;

				pVert[1].sx = x1;
				pVert[1].sy = y0;
				pVert[1].sz = vPt.z;
				pVert[1].rhw = fRHW;
				pVert[1].color = color;
				pVert[1].tu = u1;
				pVert[1].tv = v0;

				pVert[2].sx = x1;
				pVert[2].sy = y1;
				pVert[2].sz = vPt.z;
				pVert[2].rhw = fRHW;
				pVert[2].color = color;
				pVert[2].tu = u1;
				pVert[2].tv = v1;

				pVert[3].sx = x0;
				pVert[3].sy = y1;
				pVert[3].sz = vPt.z;
				pVert[3].rhw = fRHW;
				pVert[3].color = color;
				pVert[3].tu = u0;
				pVert[3].tv = v1;

				pVert += 4;
			}

			pParticle = pParticle->m_pNext;
			nParticles--;
		}

		if(pVert != pStart)
		{
			nVerts = pVert - pStart;
			nQuads = nVerts >> 2;
			g_100459c0 += nQuads;

			g_pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX,
				pStart, nVerts, g_100466c0, nQuads * 6,
				D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
		}
	}

	return(pParticle);
}
