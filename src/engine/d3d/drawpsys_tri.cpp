// drawpsys_tri.cpp -- the particle system draw.
//
// d3d.ren 0x10007dc0 .. 0x10009390: 3 functions, 5584 bytes.
//
// The particle system draw (d3d_DrawParticleSystem) and its batch drawer
// d3d_DrawParticleBatch. The batch drawer is static: it has only a
// register entry (eax, edx, ecx and st0).
//
// Evidence: The register entry of 0x10008ce0 shows /Qip. The functions
// before 0x10007dc0 are in another file (texstage.cpp: see the evidence
// there). The .data1 pool of this file starts at 0x1004a090. The dynamic
// initializer 0x10009380 (only ret) is the last function: icl puts the
// initializer after the functions of its file. The initializer is the
// empty constructor of the global DVector g_PSColorScale (0x100452f0).
//
// Related source: the SDK's matrix_ops.h (MatMul).
//
// Functions (retail address, size, name):
//   0x10007dc0  3872  d3d_DrawParticleSystem
//   0x10008ce0  1696  d3d_DrawParticleBatch (static)
//   0x10009380    16  dynamic initializer (only ret)
//   (0x10009380)       NullVertFn (empty; folded with the initializer)


// Includes...

#include <windows.h>
#include <ddraw.h>
#include <d3d.h>
#include "counter.h"
#include "../lib/StdLith/Dynarray.h"


// The SDK types (basetypes_de.h, dlink.h, matrix_ops.h), as d3d.ren uses
// them. The empty constructor of DVector gives the empty initializer.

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

typedef struct DPlane_t
{
	DVector		m_Normal;
	float		m_Dist;
} DPlane;

class DLink
{
public:
	DLink		*m_pPrev, *m_pNext;
	void		*m_pData;
};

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

struct LTParticleSystem
{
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
struct Node;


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

#include "common_draw.h"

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

struct WorldBsp
{
	char		m_Pad00[0x44];
	Node		*m_pRootNode;		// +0x44
};

extern "C" float		g_100459dc;						// common_draw.cpp: the light scale (r)
extern "C" float		g_100459e0;						// common_draw.cpp: (g)
extern "C" float		g_100459e4;						// common_draw.cpp: (b)

extern RenderStruct			*g_pStruct;					// 0x10045c84 (common_stuff.cpp)
extern LPDIRECT3DDEVICE3	g_pD3DDevice;				// 0x100461f8 (d3d_init.cpp)
extern DWORD				g_CurTextureStage;			// 0x1004603c (d3d_init.cpp)
extern RTexture				*g_pCurTexture[2];			// 0x10046520 (d3d_texture.cpp)
extern float				g_TextureScale[2][2];		// 0x10046510 (d3d_texture.cpp)
extern CMoArray<WORD>		g_ParticleIndices;			// 0x100466c0 (drawparticles.cpp): the quad indices

void	d3d_SetupTransform(DVector *pPos, float *pRot, DVector *pScale, DMatrix *pMat);	// 0x10007b20 (texstage.cpp)
int		d3d_SetTextureStage(SharedTexture *pTexture, DWORD iStage);	// 0x10007d10 (texstage.cpp)
Node*	i_IntersectLine(Node *pRoot, DVector *pPoint1, DVector *pPoint2,
			DVector *pIPos, DPlane *pIPlane, void (*fn)(Node *pNode));	// 0x1002a0a0 (intersect_line.cpp)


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
//	ROUTINE:	d3d_DrawParticleSystem   [0x10007dc0]
//
//	PURPOSE:	Draws a particle system, and its shadow on the world
//				polygon under it (PS_SHADOWS).
//
//	Blood II: identical (the form under BLOOD2). The note is for Shogo.
//
//	NEAR: 1092 instructions, retail 1088. This file is compiled with
//		-mIPOPT_inline_max_total_stats=2100 (d3d.dsp): with the default
//		limit (about 2000) icl stops inlining before the third MatMul
//		and the CountAdder constructor. With the higher limit all three
//		MatMul calls and the constructor are inline, as in retail. The
//		texture test is "if(m_pCurTexture && d3d_SetTextureStage(...))"
//		with the texture block first (the retail block order). The
//		differences that remain are the x87 order in the inline MatMul
//		code and some register choices.
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
void d3d_DrawParticleSystem(LTParticleSystem *pSystem)
{
	CountAdder cntAdd(g_pSceneDesc->m_pTicks_Render_Particles);
	DMatrix mObj, mShadow, mTemp, mFull;
	DVector vFrom, vTo, vIPos;
	DPlane iPlane;
	RTexture *pTex;
	SharedTexture *pTexture;
	float fRadius;
	DMatrix *pFull;
	PSParticle *pParticle;
	int i, nBatches, nLeft;

	pTexture = (SharedTexture*)pSystem->m_pCurTexture;
	if(pTexture && d3d_SetTextureStage(pTexture, g_CurTextureStage))
	{
		pTex = g_pCurTexture[g_CurTextureStage];
		g_PSUMin = g_TextureScale[0][0] * 2.0f;
		g_PSUMax = ((float)pTex->m_pSelf->m_Width - 2.0f) * g_TextureScale[0][0];
		g_PSVMin = 2.0f * g_TextureScale[0][1];
		g_PSVMax = ((float)pTex->m_pSelf->m_Height - 2.0f) * g_TextureScale[0][1];
	}
	else
	{
		g_PSUMin = g_PSVMin = g_PSUMax = g_PSVMax = 0.0f;

		if(g_pCurTexture[g_CurTextureStage])
		{
			g_pD3DDevice->SetTexture(0, NULL);
			g_pCurTexture[g_CurTextureStage] = NULL;
		}
	}

	d3d_SetupTransform(&pSystem->m_Pos, pSystem->m_Rotation, &pSystem->m_Scale, &mObj);
	pFull = &mFull;
	MatMul(pFull, &g_ViewParams.m_mProjection, &mObj);

	vFrom = pSystem->m_Pos;

	g_PSColorScale.x = g_100459dc;
	g_PSColorScale.y = g_100459e0;
	g_PSColorScale.z = g_100459e4;

	fRadius = pSystem->m_ParticleRadius;
	pParticle = pSystem->m_ParticleHead.m_pNext;
	nBatches = pSystem->m_nParticles / MAX_PS_BATCH;
	nLeft = pSystem->m_nParticles - nBatches * MAX_PS_BATCH;
	for(i=0; i < nBatches; i++)
	{
		pParticle = d3d_DrawParticleBatch(pSystem, pParticle, MAX_PS_BATCH, pFull,
			PSDRAW_NORMAL, fRadius);
	}

	if(nLeft)
	{
		d3d_DrawParticleBatch(pSystem, pParticle, nLeft, pFull,
			PSDRAW_NORMAL, fRadius);
	}

	// The shadow: the particles projected along -y on the first world
	// polygon under the system.
	if(pSystem->m_psFlags & PS_SHADOWS)
	{
		vTo.x = vFrom.x;
		vTo.y = vFrom.y - 200.0f;
		vTo.z = vFrom.z;

		if(i_IntersectLine(g_pWorldBsp->m_pRootNode, &vFrom, &vTo, &vIPos, &iPlane, NULL))
		{
			mShadow.m[0][0] = iPlane.m_Normal.y;
			mShadow.m[0][1] = 0.0f;
			mShadow.m[0][2] = 0.0f;
			mShadow.m[0][3] = 0.0f;

			mShadow.m[1][0] = -iPlane.m_Normal.x;
			mShadow.m[1][1] = 0.0f;
			mShadow.m[1][2] = -iPlane.m_Normal.z;
			mShadow.m[1][3] = iPlane.m_Dist;

			mShadow.m[2][0] = 0.0f;
			mShadow.m[2][1] = 0.0f;
			mShadow.m[2][2] = iPlane.m_Normal.y;
			mShadow.m[2][3] = 0.0f;

			mShadow.m[3][0] = 0.0f;
			mShadow.m[3][1] = 0.0f;
			mShadow.m[3][2] = 0.0f;
			mShadow.m[3][3] = iPlane.m_Normal.y;

			g_PSColorScale.z = g_PSColorScale.y = g_PSColorScale.x = 0.0f;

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
#else
void d3d_DrawParticleSystem(LTParticleSystem *pSystem)
{
	CountAdder cntAdd(g_pSceneDesc->m_pTicks_Render_Particles);
	DMatrix mObj, mShadow, mTemp, mFull;
	DMatrix *pShadow;
	DVector vFrom, vTo, vIPos;
	DPlane iPlane;
	RTexture *pTex;
	PSParticle *pParticle;
	int i, nBatches, nLeft;

	if(pSystem->m_pCurTexture && d3d_SetTextureStage((SharedTexture*)pSystem->m_pCurTexture, g_CurTextureStage))
	{
		pTex = g_pCurTexture[g_CurTextureStage];
		g_PSUMin = g_TextureScale[0][0] * 2.0f;
		g_PSVMin = 2.0f * g_TextureScale[0][1];
		g_PSUMax = ((float)pTex->m_pSelf->m_Width - 2.0f) * g_TextureScale[0][0];
		g_PSVMax = ((float)pTex->m_pSelf->m_Height - 2.0f) * g_TextureScale[0][1];
	}
	else
	{
		g_PSVMax = g_PSUMax = g_PSVMin = g_PSUMin = 0.0f;

		if(g_pCurTexture[g_CurTextureStage])
		{
			g_pD3DDevice->SetTexture(0, NULL);
			g_pCurTexture[g_CurTextureStage] = NULL;
		}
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

		if(i_IntersectLine(g_pWorldBsp->m_pRootNode, &vFrom, &vTo, &vIPos, &iPlane, NULL))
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
#endif // BLOOD2


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawParticleBatch   [0x10008ce0]
//
//	PURPOSE:	Draws at most MAX_PS_BATCH particles of a system, starting at
//				pParticle. Returns the next particle.
//
//	RETAIL BUG:	only PSDRAW_NORMAL draws. The shadow pass (PSDRAW_SHADOW)
//				walks no particle and draws nothing.
//
//	Blood II: identical (the form under BLOOD2). The note is for Shogo.
//
//	NEAR: 1680 vs 1696 bytes. The x87 order of the corner and UV math,
//		and the order of the clamp compares (fcomp against fcom).
// ----------------------------------------------------------------------- //

#ifdef BLOOD2
static PSParticle* d3d_DrawParticleBatch(LTParticleSystem *pSystem, PSParticle *pParticle,
	int nParticles, DMatrix *pMat, int drawMode, float fParticleSize)
{
	D3DTLVERTEX verts[MAX_PS_BATCH * 4];
	D3DTLVERTEX *pVert;
	DVector vColor;
	D3DTLVERTEX vPt;
	float fSizeScale, fSize;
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

	pVert = verts;
	fUMin = g_PSUMin;
	fVMin = g_PSVMin;
	fUMax = g_PSUMax;
	fVMax = g_PSVMax;

	if(drawMode == PSDRAW_NORMAL)
	{
		while(nParticles)
		{
			vPt.rhw = MatVMul_H((DVector*)&vPt.sx, pMat, &pParticle->m_Pos);

			if(vPt.sz > g_ViewParams.m_NearZ && vPt.sz < g_ViewParams.m_FarZ &&
				vPt.sx > -vPt.sz && vPt.sx < vPt.sz && vPt.sy < vPt.sz && vPt.sy > -vPt.sz)
			{
				vPt.rhw = MatVMul_InPlace_H(&g_ViewParams.m_mDevice, (DVector*)&vPt.sx);
				fSize = fSizeScale * vPt.rhw;

				r = RoundFloatToLong(vColor.x * pParticle->m_Color.x);
				g = RoundFloatToLong(vColor.y * pParticle->m_Color.y);
				b = RoundFloatToLong(vColor.z * pParticle->m_Color.z);
				color = (r << 16) | (g << 8) | b | alpha;

				u0 = fUMin;
				v0 = fVMin;
				u1 = fUMax;
				v1 = fVMax;

				x0 = vPt.sx - fSize;
				x1 = vPt.sx + fSize;
				y0 = vPt.sy - fSize;
				y1 = vPt.sy + fSize;

				if(x0 < g_ViewParams.m_fScreenMinX)
				{
					u0 += ((g_ViewParams.m_fScreenMinX - x0) / (x1 - x0)) * (u1 - u0);
					x0 = g_ViewParams.m_fScreenMinX;
				}

				if(y0 < g_ViewParams.m_fScreenMinY)
				{
					v0 += ((g_ViewParams.m_fScreenMinY - y0) / (y1 - y0)) * (v1 - v0);
					y0 = g_ViewParams.m_fScreenMinY;
				}

				if(g_ViewParams.m_fScreenMaxX < x1)
				{
					u1 = u0 + ((g_ViewParams.m_fScreenMaxX - x0) / (x1 - x0)) * (u1 - u0);
					x1 = g_ViewParams.m_fScreenMaxX;
				}

				if(y1 > g_ViewParams.m_fScreenMaxY)
				{
					v1 = v0 + ((g_ViewParams.m_fScreenMaxY - y0) / (y1 - y0)) * (v1 - v0);
					y1 = g_ViewParams.m_fScreenMaxY;
				}

				pVert[0].sx = x0;
				pVert[0].sy = y0;
				pVert[0].sz = vPt.sz;
				pVert[0].rhw = vPt.rhw;
				pVert[0].color = color;
				pVert[0].tu = u0;
				pVert[0].tv = v0;

				pVert[1].sx = x1;
				pVert[1].sy = y0;
				pVert[1].sz = vPt.sz;
				pVert[1].rhw = vPt.rhw;
				pVert[1].color = color;
				pVert[1].tu = u1;
				pVert[1].tv = v0;

				pVert[2].sx = x1;
				pVert[2].sy = y1;
				pVert[2].sz = vPt.sz;
				pVert[2].rhw = vPt.rhw;
				pVert[2].color = color;
				pVert[2].tu = u1;
				pVert[2].tv = v1;

				pVert[3].sx = x0;
				pVert[3].sy = y1;
				pVert[3].sz = vPt.sz;
				pVert[3].rhw = vPt.rhw;
				pVert[3].color = color;
				pVert[3].tu = u0;
				pVert[3].tv = v1;
				pVert += 4;

			}

			pParticle = pParticle->m_pNext;
			nParticles--;
		}

		if(pVert != verts)
		{
			nVerts = pVert - verts;
			nQuads = nVerts >> 2;
			g_nParticlesDrawn += nQuads;

			g_pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX,
				verts, nVerts, g_ParticleIndices.GetArray(), nQuads * 6,
				D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
		}
	}

	return(pParticle);
}
#else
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
			g_nParticlesDrawn += nQuads;

			g_pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_TLVERTEX,
				pStart, nVerts, g_ParticleIndices.GetArray(), nQuads * 6,
				D3DDP_DONOTCLIP | D3DDP_DONOTUPDATEEXTENTS | D3DDP_DONOTLIGHT);
		}
	}

	return(pParticle);
}
#endif // BLOOD2


// ----------------------------------------------------------------------- //
//	ROUTINE:	NullVertFn   [0x10009380]
//
//	PURPOSE:	The vertex callback that does nothing. d3d_DrawModelTris
//				(drawmodel_tri.cpp) gives it to the draw functions.
//
//	In retail, the linker (ICF) folds it with the empty dynamic
//	initializer of this file: both are at 0x10009380. Which file of retail
//	has the source of this function is not certain.
//
//	LAYOUT: our link makes two groups of empty functions. The static ones
//	(the initializer, d3d_NullPre, d3d_NullPost) fold into the
//	initializer. The external ones (this function, Unknown58 and the
//	wt_Default callbacks of worldtree.cpp) fold into the first of them in
//	link order, this one. Retail keeps Unknown58 apart at 0x10032fa0 and
//	this function with the initializer.
// ----------------------------------------------------------------------- //

struct ClipVert;

void __fastcall NullVertFn(ClipVert *pDest, ClipVert *pSrc)
{
}
