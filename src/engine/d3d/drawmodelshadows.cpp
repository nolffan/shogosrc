// drawmodelshadows.cpp -- model shadows, model boxes and parts of the
// model draw.
//
// d3d.ren 0x1001cc50 .. 0x10020a00: 8 functions (SPLIT.md: 0x1001cbb0, 10).
//
// 0x1001cbb0 (MatVMul_H) is not in this file: its 1.0 is in the float pool
// of the line system (0x1004bcb0); drawlinesystem.cpp has it. The
// functions 0x1001cc50 .. 0x1001d640 are the copies of the __inline
// functions of the shared header that the compiler did not inline here
// (MatVMul_InPlace_H, the line clipper and d3d_UnsetTexture). The same
// header gives the vertex projection, the array constructor and the vertex
// lerp; their retail copies are 0x1001b120, 0x1001b190 and 0x1001b1a0
// (in the line system).
//
// Compiler flags: retail is /Ot (or /O2) and /Qip for this file. /Qip
// gives the register-only static d3d_DrawLine (eax, edx; the color is a
// constant) and the out of line MatVMul_InPlace_H.
//
// The other functions start at 0x1001d640: the model box draw,
// the static line draw 0x1001f060, the model shadows 0x1001f130 (register
// entry 0x1001f134, called from 0x10020992), the model part draw
// 0x1001ffd0 (called from drawmodel.cpp 0x1000c128) and the alpha blend
// query 0x100209d0. 0x10020600 is not a function (it is in an
// instruction of 0x1001ffd0).
//
// Evidence: Register entry 0x1001f134 is called from 0x1001ffd0. The end
// (0x10020a00) is the model queue of drawobjects. The float pool of this
// file is .data1 0x1004bcc0 .. 0x1004bd08.
//
// Related source: PH drawmodelshadows.cpp
//
// Functions (retail address, size, name):
//   0x1001cc50   192  MatVMul_InPlace_H (SDK, out of line)
//   0x1001cd10  2272  d3d_ClipLine (shared header, out of line)
//   0x1001d5f0    80  d3d_UnsetTexture (shared header, out of line)
//   0x1001d640  6688  d3d_DrawModelBox
//   0x1001f060   208  d3d_DrawLine (static, register arguments)
//   0x1001f130  3744  d3d_DrawModelShadows (register entry 0x1001f134)
//   0x1001ffd0  2560  d3d_DrawModelPart (SPLIT.md: 1584 + 976 at 0x10020600)
//   0x100209d0    48  d3d_GetAlphaBlendEnable


// Includes...

#include "d3d_state.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The view parameters of the frame (.bss 0x1004551c (?)).
struct ViewParams
{
	BYTE		m_Pad000[0x88];
	float		m_NearZ;				// 0x088 (0x100455a4)
	float		m_Unknown08c;			// 0x08c
	float		m_FarZ;					// 0x090 (0x100455ac)
	BYTE		m_Pad094[0x11c - 0x94];
	DMatrix		m_FullTransform;		// 0x11c (0x10045638)
	BYTE		m_Pad15c[0x21c - 0x15c];
	float		m_fProjScaleX;			// 0x21c (0x10045738)
	float		m_fProjCenterX;			// 0x220
	float		m_fProjScaleY;			// 0x224
	float		m_fProjCenterY;			// 0x228
	float		m_fProjScaleZ;			// 0x22c
	float		m_fProjOffsetZ;			// 0x230
	BYTE		m_Pad234[0x2d0 - 0x234];
	DPlane		m_ClipPlanes[6];		// 0x2d0 (0x100457ec)
};


// The model draw data of drawmodel.cpp (the names of drawmodel.cpp).
struct ModelAnim
{
	BYTE		m_Pad00[8];
	DVector		m_vDims;				// 0x08
};

struct ModelInstance
{
	BYTE		m_Pad000[0x38];
	DVector		m_Pos;					// 0x038
	BYTE		m_Pad044[0x128 - 0x44];
	void		*m_pSkin;				// 0x128 (a SharedTexture)
	BYTE		m_Pad12c[0x15c - 0x12c];
	ModelAnim	*m_pCurAnim;			// 0x15c (m_AnimTracker + 0x30)
};

struct Model
{
	BYTE		m_Pad000[0xb0];
	long		m_nLODs;				// 0x0b0
	BYTE		m_Pad0b4[0xc8 - 0xb4];
	DMatrix		*m_Nodes;				// 0x0c8
};

struct ModelAnimTracker
{
	BYTE		m_Pad00[0x20];
	ModelAnim	*m_pFromAnim;			// 0x20
	BYTE		m_Pad24[0x2c - 0x24];
	DWORD		m_iFromKey;				// 0x2c
#ifdef LITHTECH_MODERN
	ModelAnim	*m_pToAnim;				// 0x30 (drawmodel.cpp)
	BYTE		m_Pad34[0x3c - 0x34];
#else
	BYTE		m_Pad30[0x3c - 0x30];
#endif
	DWORD		m_iToKey;				// 0x3c
	float		m_fPercent;				// 0x40
};

// The engine's texture (only the pointer to its RTexture).
struct SharedTexture
{
	BYTE		m_Pad00[8];
	RTexture	*m_pRenderData;			// 0x08
};

extern "C"
{
	extern ModelInstance	*g_100453d8;		// 0x100453d8 (drawmodel.cpp) the model instance
	extern Model			*g_100453dc;		// 0x100453dc (drawmodel.cpp) the model
	extern ModelAnimTracker	*g_100453d4;		// 0x100453d4 (drawmodel.cpp) its anim tracker
	extern long				g_100453d0;			// 0x100453d0 (drawmodel.cpp) the LOD
}
extern float		g_fModelDist;				// 0x100453cc (drawmodel.cpp)
extern long			g_bModelEnvMap;				// 0x100453c8 (drawmodel.cpp)
extern float		g_fModelRadius;				// 0x100453c4 (drawmodel.cpp)
extern DVector		g_ModelLightDirs[5];		// 0x10045368 (drawmodel.cpp)
extern ModelHookData g_ModelHookData;			// 0x100410c0 (drawmodel.cpp; m_Flags 0x100410c4, m_ObjectFlags 0x100410c8)
DWORD			g_SavedFillMode;			// 0x10046690: the fill mode before the wireframe model (the only .bss of this file)

void	d3d_DrawModelTris(int bFullbright, int bVertUV);	// 0x10001070 (drawmodel_tri.cpp)
void	d3d_DrawModelShadowClip(DWORD color);				// 0x10004d30 (drawmodel_tri.cpp, "?" there)
void	d3d_DrawModelShadow(DWORD color);					// 0x10006fe0 (drawmodel_tri.cpp)
void	d3d_TransformModelVertsDefault();					// 0x1000ae80 (drawmodel.cpp)
int		d3d_ModelLineTest(DVector *pPos, DPlane *pPlane);	// 0x1000c2c0 (drawmodel.cpp)
void	d3d_SetupShadowMatrix(DMatrix *pMat, DPlane *pPlane, DVector *pUnused, DVector *pDir);	// 0x1000c330 (drawmodel.cpp)
void	d3d_SetupModelTransforms(Model *pModel, ModelAnim *pFromAnim, ModelAnim *pToAnim,
	DWORD iFromKey, DWORD iToKey, float fPercent, DMatrix *pMat, DMatrix *pNodes);	// 0x10030dd0 (modelanim.cpp)

// Retail gives these functions one argument more than drawmodel.cpp and
// drawmodel_tri.cpp declare (the functions do not read it). The casts
// keep the retail calls.
typedef void	(*DrawModelTrisFn)(int bFullbright, int bVertUV, long bCoolFog);
typedef int		(*ModelLineTestFn)(DVector *pPos, DPlane *pPlane, DVector *pDir);


// ----------------------------------------------------------------------- //
// The shared header (d3d_clip.h (?)): TL vertices, the clipper and the
// helpers. The retail copies of the projection, the array constructor and
// the lerp are in the line system (0x1001b120, 0x1001b190, 0x1001b1a0).
// ----------------------------------------------------------------------- //

#define CLIP_NEAR		(1<<0)
#define CLIP_FAR		(1<<1)
#define CLIP_LEFT		(1<<2)
#define CLIP_TOP		(1<<3)
#define CLIP_RIGHT		(1<<4)
#define CLIP_BOTTOM		(1<<5)
#define CLIP_ALL		(CLIP_NEAR|CLIP_FAR|CLIP_LEFT|CLIP_TOP|CLIP_RIGHT|CLIP_BOTTOM)

// A D3DTLVERTEX.
struct TLVertex
{
	float		x, y, z;				// 0x00
	float		rhw;					// 0x0c
	union
	{
		DWORD	color;					// 0x10
		BYTE	rgba[4];				// 0x10 (b, g, r, a)
	};
	DWORD		specular;				// 0x14
	float		tu, tv;					// 0x18
};

void	d3d_ProjectTLVert(TLVertex *pVert, ViewParams *pParams);	// 0x1001b120 (drawlinesystem.cpp)

#ifdef BLOOD2

// 0x100246a0: the texture coordinates and the color of a clipped vertex.
inline long d3d_RoundFloatToLong(float f)
{
	long n;
	__asm fld f
	__asm fistp n
	return n;
}

inline void LerpClipVert(TLVertex *a, TLVertex *b, TLVertex *dst, float t)
{
	dst->tu = (b->tu - a->tu) * t + a->tu;
	dst->tv = (b->tv - a->tv) * t + a->tv;
	dst->rgba[2] = (BYTE)d3d_RoundFloatToLong(a->rgba[2] + (b->rgba[2] - a->rgba[2]) * t);
	dst->rgba[1] = (BYTE)d3d_RoundFloatToLong(a->rgba[1] + (b->rgba[1] - a->rgba[1]) * t);
	dst->rgba[0] = (BYTE)d3d_RoundFloatToLong(a->rgba[0] + (b->rgba[0] - a->rgba[0]) * t);
	dst->rgba[3] = (BYTE)d3d_RoundFloatToLong(a->rgba[3] + (b->rgba[3] - a->rgba[3]) * t);
}

// 0x10026120: clips a line (two vertices in camera space) against the
// planes in flags. Returns FALSE if the line is outside.
#define CLIPLINE_PLANE(FLAG, INSIDE, EDGE) \
	if(flags & FLAG) \
	{ \
		if(INSIDE(pVerts[0])) \
		{ \
			if(!(INSIDE(pVerts[1]))) \
			{ \
				EDGE(pVerts[0], pVerts[1], pVerts[1]) \
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t); \
			} \
		} \
		else \
		{ \
			if(!(INSIDE(pVerts[1]))) \
				return(FALSE); \
	 \
			EDGE(pVerts[0], pVerts[1], pVerts[0]) \
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t); \
		} \
	}

#define LINE_IN_NEAR(v)		((v).z >= g_ViewParams.m_NearZ)
#define LINE_IN_LEFT(v)		(-(v).z < (v).x)
#define LINE_IN_TOP(v)		((v).y < (v).z)
#define LINE_IN_RIGHT(v)	((v).x < (v).z)
#define LINE_IN_BOTTOM(v)	(-(v).z < (v).y)
#define LINE_IN_FAR(v)		((v).z <= g_ViewParams.m_FarZ)

#define LINE_EDGE_Z(a, b, dst, fPlaneZ) \
	t = (fPlaneZ - a.z) / (b.z - a.z); \
	dst.x = (b.x - a.x) * t + a.x; \
	dst.y = (b.y - a.y) * t + a.y; \
	dst.z = fPlaneZ;

#define LINE_EDGE_NEAR(a, b, dst)	LINE_EDGE_Z(a, b, dst, g_ViewParams.m_NearZ)
#define LINE_EDGE_FAR(a, b, dst)	LINE_EDGE_Z(a, b, dst, g_ViewParams.m_FarZ)

#define LINE_EDGE_LEFT(a, b, dst) \
	t = -(a.x + a.z) / (b.x - a.x + b.z - a.z); \
	dst.y = (b.y - a.y) * t + a.y; \
	dst.z = (b.z - a.z) * t + a.z; \
	dst.x = -dst.z;

#define LINE_EDGE_BOTTOM(a, b, dst) \
	t = -(a.y + a.z) / (b.y - a.y + b.z - a.z); \
	dst.x = (b.x - a.x) * t + a.x; \
	dst.z = (b.z - a.z) * t + a.z; \
	dst.y = -dst.z;

#define LINE_EDGE_TOP(a, b, dst) \
	t = -(a.y - a.z) / (b.y - a.y - b.z + a.z); \
	dst.x = (b.x - a.x) * t + a.x; \
	dst.y = dst.z = (b.z - a.z) * t + a.z;

#define LINE_EDGE_RIGHT(a, b, dst) \
	t = -(a.x - a.z) / (b.x - a.x - b.z + a.z); \
	dst.y = (b.y - a.y) * t + a.y; \
	dst.x = dst.z = (b.z - a.z) * t + a.z;

inline BOOL d3d_ClipLine(TLVertex *pVerts, DWORD flags)
{
	float t;

	CLIPLINE_PLANE(CLIP_NEAR,	LINE_IN_NEAR,	LINE_EDGE_NEAR)
	CLIPLINE_PLANE(CLIP_LEFT,	LINE_IN_LEFT,	LINE_EDGE_LEFT)
	CLIPLINE_PLANE(CLIP_TOP,	LINE_IN_TOP,	LINE_EDGE_TOP)
	CLIPLINE_PLANE(CLIP_RIGHT,	LINE_IN_RIGHT,	LINE_EDGE_RIGHT)
	CLIPLINE_PLANE(CLIP_BOTTOM,	LINE_IN_BOTTOM,	LINE_EDGE_BOTTOM)
	CLIPLINE_PLANE(CLIP_FAR,	LINE_IN_FAR,	LINE_EDGE_FAR)

	return(TRUE);
}

#else

// 0x1001b1a0: the texture coordinates and the color of a clipped vertex.
// The linker keeps the copy of drawlinesystem.cpp (identical there, with
// d3d_RoundFloatToLong). This form keeps d3d_DrawModelBox nearer (6528
// bytes against 6144 with the other form).
inline void LerpClipVert(TLVertex *pA, TLVertex *pB, TLVertex *pDest, float t)
{
	pDest->tu = (pB->tu - pA->tu) * t + pA->tu;
	pDest->tv = (pB->tv - pA->tv) * t + pA->tv;
	{
		DWORD a = pA->rgba[2], b = pB->rgba[2];
		float f = a + (int)(b - a) * t;
		long n;
		__asm
		{
			fld f
			fistp n
		}
		pDest->rgba[2] = n;
	}
	{
		DWORD a = pA->rgba[1], b = pB->rgba[1];
		float f = a + (int)(b - a) * t;
		long n;
		__asm
		{
			fld f
			fistp n
		}
		pDest->rgba[1] = n;
	}
	{
		DWORD a = pA->rgba[0], b = pB->rgba[0];
		float f = a + (int)(b - a) * t;
		long n;
		__asm
		{
			fld f
			fistp n
		}
		pDest->rgba[0] = n;
	}
	{
		DWORD a = pA->rgba[3], b = pB->rgba[3];
		float f = a + (int)(b - a) * t;
		long n;
		__asm
		{
			fld f
			fistp n
		}
		pDest->rgba[3] = n;
	}
}

// 0x1001cd10: clips a line (two vertices in camera space) against the
// planes in flags. Returns FALSE if the line is outside.
//
// NEAR: 2304 bytes, retail 2272. The float compares load the operands in
// the opposite order (retail "fld b; fld a; fcom st(1)", here "fld a;
// fld b; fxch; fcom [b]"). This adds 5 to 9 bytes to the near, top and
// right planes. The left and bottom planes have the retail size.
inline BOOL d3d_ClipLine(TLVertex *pVerts, DWORD flags)
{
	float t;

	if(flags & CLIP_NEAR)
	{
		if(g_ViewParams.m_NearZ <= pVerts[0].z)
		{
			if(g_ViewParams.m_NearZ > pVerts[1].z)
			{
				t = (g_ViewParams.m_NearZ - pVerts[0].z) / (pVerts[1].z - pVerts[0].z);
				pVerts[1].y = (pVerts[1].y - pVerts[0].y) * t + pVerts[0].y;
				pVerts[1].x = (pVerts[1].x - pVerts[0].x) * t + pVerts[0].x;
				pVerts[1].z = g_ViewParams.m_NearZ;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(g_ViewParams.m_NearZ > pVerts[1].z)
				return(FALSE);

			t = (g_ViewParams.m_NearZ - pVerts[0].z) / (pVerts[1].z - pVerts[0].z);
			pVerts[0].y = (pVerts[1].y - pVerts[0].y) * t + pVerts[0].y;
			pVerts[0].x = (pVerts[1].x - pVerts[0].x) * t + pVerts[0].x;
			pVerts[0].z = g_ViewParams.m_NearZ;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	if(flags & CLIP_LEFT)
	{
		if(-pVerts[0].z < pVerts[0].x)
		{
			if(-pVerts[1].z >= pVerts[1].x)
			{
				t = -(pVerts[0].z + pVerts[0].x) / (pVerts[1].x - pVerts[0].x + pVerts[1].z - pVerts[0].z);
				pVerts[1].z = (pVerts[1].z - pVerts[0].z) * t + pVerts[0].z;
				pVerts[1].x = -pVerts[1].z;
				pVerts[1].y = (pVerts[1].y - pVerts[0].y) * t + pVerts[0].y;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(-pVerts[1].z >= pVerts[1].x)
				return(FALSE);

			t = -(pVerts[0].z + pVerts[0].x) / (pVerts[1].x - pVerts[0].x + pVerts[1].z - pVerts[0].z);
			pVerts[0].z = (pVerts[1].z - pVerts[0].z) * t + pVerts[0].z;
			pVerts[0].x = -pVerts[0].z;
			pVerts[0].y = (pVerts[1].y - pVerts[0].y) * t + pVerts[0].y;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	if(flags & CLIP_TOP)
	{
		if(pVerts[0].z > pVerts[0].y)
		{
			if(pVerts[1].z <= pVerts[1].y)
			{
				t = -(pVerts[0].y - pVerts[0].z) / (pVerts[1].y - pVerts[0].y - pVerts[1].z + pVerts[0].z);
				pVerts[1].y = pVerts[1].z = (pVerts[1].z - pVerts[0].z) * t + pVerts[0].z;
				pVerts[1].x = (pVerts[1].x - pVerts[0].x) * t + pVerts[0].x;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(pVerts[1].z <= pVerts[1].y)
				return(FALSE);

			t = -(pVerts[0].y - pVerts[0].z) / (pVerts[1].y - pVerts[0].y - pVerts[1].z + pVerts[0].z);
			pVerts[0].y = pVerts[0].z = (pVerts[1].z - pVerts[0].z) * t + pVerts[0].z;
			pVerts[0].x = (pVerts[1].x - pVerts[0].x) * t + pVerts[0].x;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	if(flags & CLIP_RIGHT)
	{
		if(pVerts[0].z > pVerts[0].x)
		{
			if(pVerts[1].z <= pVerts[1].x)
			{
				t = -(pVerts[0].x - pVerts[0].z) / (pVerts[1].x - pVerts[0].x - pVerts[1].z + pVerts[0].z);
				pVerts[1].x = pVerts[1].z = (pVerts[1].z - pVerts[0].z) * t + pVerts[0].z;
				pVerts[1].y = (pVerts[1].y - pVerts[0].y) * t + pVerts[0].y;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(pVerts[1].z <= pVerts[1].x)
				return(FALSE);

			t = -(pVerts[0].x - pVerts[0].z) / (pVerts[1].x - pVerts[0].x - pVerts[1].z + pVerts[0].z);
			pVerts[0].x = pVerts[0].z = (pVerts[1].z - pVerts[0].z) * t + pVerts[0].z;
			pVerts[0].y = (pVerts[1].y - pVerts[0].y) * t + pVerts[0].y;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	if(flags & CLIP_BOTTOM)
	{
		if(-pVerts[0].z < pVerts[0].y)
		{
			if(-pVerts[1].z >= pVerts[1].y)
			{
				t = -(pVerts[0].z + pVerts[0].y) / (pVerts[1].y - pVerts[0].y + pVerts[1].z - pVerts[0].z);
				pVerts[1].z = (pVerts[1].z - pVerts[0].z) * t + pVerts[0].z;
				pVerts[1].y = -pVerts[1].z;
				pVerts[1].x = (pVerts[1].x - pVerts[0].x) * t + pVerts[0].x;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(-pVerts[1].z >= pVerts[1].y)
				return(FALSE);

			t = -(pVerts[0].z + pVerts[0].y) / (pVerts[1].y - pVerts[0].y + pVerts[1].z - pVerts[0].z);
			pVerts[0].z = (pVerts[1].z - pVerts[0].z) * t + pVerts[0].z;
			pVerts[0].y = -pVerts[0].z;
			pVerts[0].x = (pVerts[1].x - pVerts[0].x) * t + pVerts[0].x;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	if(flags & CLIP_FAR)
	{
		if(g_ViewParams.m_FarZ >= pVerts[0].z)
		{
			if(g_ViewParams.m_FarZ < pVerts[1].z)
			{
				t = (g_ViewParams.m_FarZ - pVerts[0].z) / (pVerts[1].z - pVerts[0].z);
				pVerts[1].y = (pVerts[1].y - pVerts[0].y) * t + pVerts[0].y;
				pVerts[1].x = (pVerts[1].x - pVerts[0].x) * t + pVerts[0].x;
				pVerts[1].z = g_ViewParams.m_FarZ;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(g_ViewParams.m_FarZ < pVerts[1].z)
				return(FALSE);

			t = (g_ViewParams.m_FarZ - pVerts[0].z) / (pVerts[1].z - pVerts[0].z);
			pVerts[0].y = (pVerts[1].y - pVerts[0].y) * t + pVerts[0].y;
			pVerts[0].x = (pVerts[1].x - pVerts[0].x) * t + pVerts[0].x;
			pVerts[0].z = g_ViewParams.m_FarZ;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	return(TRUE);
}

#endif  // BLOOD2

// 0x1001d5f0: takes the texture off the current texture stage.
inline void d3d_UnsetTexture()
{
	if(g_pCurTexture[g_CurTextureStage])
	{
		g_pD3DDevice->SetTexture(0, NULL);
		g_pCurTexture[g_CurTextureStage] = NULL;
	}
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

// 0x1002a1c0 (Blood II; it keeps the copy of drawpolygrid.cpp). Returns FALSE
// if the sphere is outside a view plane. Clears the bit of each plane that
// the sphere is fully inside of.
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


// Functions...

static inline void d3d_DrawLine(DVector *pPt1, DVector *pPt2, DWORD color);
void d3d_DrawModelShadows(DMatrix *pMat);
DWORD d3d_GetAlphaBlendEnable();


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModelBox   [0x1001d640]
//
//	PURPOSE:	Draws the box of the current model (ModelBoxes).
//
//	NEAR:		Shogo: 6528 bytes, retail 6688. Blood II (0x100269b0): 6400
//				bytes, retail 6592. The third d3d_DrawLine of the loop is
//				inline, as in retail, with 7 inline LerpClipVert and 5
//				calls. But retail also puts the two d3d_ProjectTLVert of
//				that line inline; here the inline limit of icl keeps them
//				as calls. For Blood II that is the only difference.
//				The inliner trace (-mIPOPT_trace=8, with an inline copy of
//				d3d_ProjectTLVert in this file) shows: in the copy of
//				d3d_DrawLine in this function, inline_max_total_stats
//				stops the two calls (stmt count 2227). The "minimum" pass
//				puts d3d_ClipLine and its LerpClipVert in line before it
//				gets to d3d_ProjectTLVert, and a higher limit (2200 to
//				2700) only puts more LerpClipVert in line. In
//				d3d_DrawLine itself, the calls stay out of line
//				(stmt 7 + expr 33 > inline_min_stats 15, no loops), as
//				retail. Tried also: inline_max_calls, inline_limit.
// ----------------------------------------------------------------------- //

void d3d_DrawModelBox()
{
	DVector corners[8];
	DVector *pPos, *pDims;
	int i;

	d3d_UnsetTexture();

	if(!g_100453d8->m_pCurAnim)
		return;

	pPos = &g_100453d8->m_Pos;
	pDims = &g_100453d8->m_pCurAnim->m_vDims;

	corners[0].x = pPos->x - pDims->x;
	corners[0].y = pPos->y + pDims->y;
	corners[0].z = pPos->z - pDims->z;

	corners[1].x = pPos->x + pDims->x;
	corners[1].y = pPos->y + pDims->y;
	corners[1].z = pPos->z - pDims->z;

	corners[2].x = pPos->x + pDims->x;
	corners[2].y = pPos->y + pDims->y;
	corners[2].z = pPos->z + pDims->z;

	corners[3].x = pPos->x - pDims->x;
	corners[3].y = pPos->y + pDims->y;
	corners[3].z = pPos->z + pDims->z;

	corners[4].x = pPos->x - pDims->x;
	corners[4].y = pPos->y - pDims->y;
	corners[4].z = pPos->z - pDims->z;

	corners[5].x = pPos->x + pDims->x;
	corners[5].y = pPos->y - pDims->y;
	corners[5].z = pPos->z - pDims->z;

	corners[6].x = pPos->x + pDims->x;
	corners[6].y = pPos->y - pDims->y;
	corners[6].z = pPos->z + pDims->z;

	corners[7].x = pPos->x - pDims->x;
	corners[7].y = pPos->y - pDims->y;
	corners[7].z = pPos->z + pDims->z;

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, FALSE);

	for(i=0; i < 4; i++)
	{
		d3d_DrawLine(&corners[i+4], &corners[((i+1)%4)+4], 0xFFFFFFFF);
		d3d_DrawLine(&corners[i], &corners[(i+1)%4], 0xFFFFFFFF);
		d3d_DrawLine(&corners[i], &corners[i+4], 0xFFFFFFFF);
	}

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZENABLE, g_bZBufferEnable);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawLine   [0x1001f060]
//
//	PURPOSE:	Draws a line between two points of the world. The
//				compiler gives the arguments in eax, edx and ecx.
// ----------------------------------------------------------------------- //

static void d3d_DrawLine(DVector *pPt1, DVector *pPt2, DWORD color)
{
	TLVertex verts[2];

	verts[1].color = color;
	verts[0].color = color;

	verts[0].x = pPt1->x;
	verts[0].y = pPt1->y;
	verts[0].z = pPt1->z;

	verts[1].x = pPt2->x;
	verts[1].y = pPt2->y;
	verts[1].z = pPt2->z;

	MatVMul_InPlace_H(&g_ViewParams.m_FullTransform, (DVector*)&verts[0]);
	MatVMul_InPlace_H(&g_ViewParams.m_FullTransform, (DVector*)&verts[1]);

	if(d3d_ClipLine(verts, CLIP_ALL))
	{
		d3d_ProjectTLVert(&verts[0], &g_ViewParams);
		d3d_ProjectTLVert(&verts[1], &g_ViewParams);

		g_pD3DDevice->DrawPrimitive(D3DPT_LINELIST, D3DFVF_TLVERTEX, verts, 2, D3DDP_DONOTCLIP);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModelShadows   [0x1001f130]
//
//	PURPOSE:	Draws the shadows of the current model: one for each light
//				direction (at most MaxModelShadows, at most 3) that hits a
//				floor below the model. The shadow is the model, flattened
//				onto the floor plane, in black with an alpha that gets
//				smaller with the distance.
//
//				The compiler gives pMat in eax at the register entry
//				0x1001f134 (d3d_DrawModelPart calls it).
//
//				Blood II: identical (0x10028440). Shogo: NEAR, the size is
//				the same (3740 bytes). The arguments of GetRenderState are
//				different: retail "lea edx,[esp+N]" before "add esp,-12",
//				here "mov edx,N; add edx,esp" after.
//
//	RETAIL BUG:	the light loop writes the light position nLights but
//				reads the position i. The draw loop uses the light
//				direction i with the plane and the position i of the
//				list of lights that hit. The indices are different when
//				a light before does not hit a floor.
// ----------------------------------------------------------------------- //

void d3d_DrawModelShadows(DMatrix *pMat)
{
	DVector vLightPos[8];
	DVector vCenter;
	DPlane planes[8];
	DMatrix mTemp, mFinal, mShadow;
	DWORD oldShadeMode, oldAlphaBlend, oldSrcBlend, oldDestBlend, oldZWrite;
	DWORD oldClipFlags;
	float fAlpha;
	float fDist, fTemp;
	int nShadows, nLights, i;
#ifdef LITHTECH_MODERN
	int iLightDir[3];
#endif

	nShadows = g_CV_MaxModelShadows < 3 ? g_CV_MaxModelShadows : 3;
	if(nShadows > 3)
		nShadows = 3;
	if(nShadows < 0)
		nShadows = 0;
	if(!nShadows || !g_bCanDoShadows)
		return;

	fDist = g_fModelDist < 1000.0f ? g_fModelDist : 1000.0f;
	fTemp = (1000.0f - fDist) * 0.001f * 255.0f;
	fAlpha = fTemp < 110.0f ? fTemp : 110.0f;

	if(fAlpha >= 254.4)
		return;

	// Find the lights that hit a floor below the model.
	nLights = 0;
	for(i=0; i < nShadows; i++)
	{
		if(((ModelLineTestFn)d3d_ModelLineTest)(&g_100453d8->m_Pos, &planes[nLights], &g_ModelLightDirs[i]) &&
			planes[nLights].m_Normal.y > 0.7f)
		{
#ifdef LITHTECH_MODERN
			vLightPos[nLights].x = g_100453d8->m_Pos.x - 200.0f * g_ModelLightDirs[i].x;
			vLightPos[nLights].y = g_100453d8->m_Pos.y - 200.0f * g_ModelLightDirs[i].y;
			vLightPos[nLights].z = g_100453d8->m_Pos.z - 200.0f * g_ModelLightDirs[i].z;
			iLightDir[nLights] = i;

#else
			vLightPos[nLights].x = -g_ModelLightDirs[i].x;
			vLightPos[nLights].y = -g_ModelLightDirs[i].y;
			vLightPos[nLights].z = -g_ModelLightDirs[i].z;

			vLightPos[nLights].x = 200.0f * vLightPos[i].x;
			vLightPos[nLights].y = 200.0f * vLightPos[i].y;
			vLightPos[nLights].z = 200.0f * vLightPos[i].z;

			vLightPos[nLights].x = vLightPos[i].x + g_100453d8->m_Pos.x;
			vLightPos[nLights].y = vLightPos[i].y + g_100453d8->m_Pos.y;
			vLightPos[nLights].z = vLightPos[i].z + g_100453d8->m_Pos.z;

#endif
			nLights++;
		}
	}

	// The shadows use a lower LOD.
	g_100453d0 += g_CV_ShadowLodOffset;
	g_100453d0 = g_100453d0 < 0 ? 0 : (g_100453d0 > g_100453dc->m_nLODs ? g_100453dc->m_nLODs : g_100453d0);

	oldClipFlags = g_ClipFlags;
	g_ClipFlags = 0x3f;

	d3d_UnsetTexture();

	if(g_CV_FogEnable)
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);

	g_pD3DDevice->GetRenderState(D3DRENDERSTATE_SHADEMODE, &oldShadeMode);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SHADEMODE, D3DSHADE_FLAT);
	g_pD3DDevice->GetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, &oldAlphaBlend);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
	g_pD3DDevice->GetRenderState(D3DRENDERSTATE_SRCBLEND, &oldSrcBlend);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);
	g_pD3DDevice->GetRenderState(D3DRENDERSTATE_DESTBLEND, &oldDestBlend);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA);
	g_pD3DDevice->GetRenderState(D3DRENDERSTATE_ZWRITEENABLE, &oldZWrite);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, TRUE);

	for(i=0; i < nLights; i++)
	{
#ifdef LITHTECH_MODERN
		d3d_SetupShadowMatrix(&mShadow, &planes[i], &vLightPos[i], &g_ModelLightDirs[iLightDir[i]]);
#else
		d3d_SetupShadowMatrix(&mShadow, &planes[i], &vLightPos[i], &g_ModelLightDirs[i]);
#endif

		MatMul(&mTemp, &g_ViewParams.m_FullTransform, &mShadow);
		MatMul(&mFinal, &mTemp, pMat);

		// RETAIL BUG: the from animation is also given as the to
		// animation (tracker +0x20 twice, not +0x20 and +0x30). The
		// shadow thus does not blend into the next animation as the
		// model does.
#ifdef LITHTECH_MODERN
		d3d_SetupModelTransforms(g_100453dc, g_100453d4->m_pFromAnim, g_100453d4->m_pToAnim,
#else
		d3d_SetupModelTransforms(g_100453dc, g_100453d4->m_pFromAnim, g_100453d4->m_pFromAnim,
#endif
			g_100453d4->m_iFromKey, g_100453d4->m_iToKey, g_100453d4->m_fPercent, &mFinal, g_100453dc->m_Nodes);

		// Clip the shadow sphere against the view planes.
		MatVMul_H(&vCenter, &mShadow, &g_100453d8->m_Pos);

		if(d3d_ClipSphere(&vCenter, g_fModelRadius, g_ViewParams.m_ClipPlanes, &g_ClipFlags))
		{
			d3d_TransformModelVertsDefault();

			if(g_ClipFlags)
				d3d_DrawModelShadowClip((DWORD)fAlpha << 24);
			else
				d3d_DrawModelShadow((DWORD)fAlpha << 24);
		}
	}

	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SHADEMODE, oldShadeMode);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, oldAlphaBlend);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, oldSrcBlend);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_DESTBLEND, oldDestBlend);
	g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, oldZWrite);

	if(g_CV_FogEnable)
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);

	g_ClipFlags = oldClipFlags;
}


// Sets the texture of the model (the skin) on the texture stage, or no
// texture. Then sets the fill mode and gives the fullbrite flag.
inline void d3d_SetupModelTexture(BOOL *pbFullbrite)
{
	DWORD bAlphaBlend;
	BOOL bFullbrite;

	if(g_100453d8->m_pSkin && g_CV_TextureModels && (g_ModelHookData.m_Flags & MHF_USETEXTURE))
	{
		if(!d3d_SetStageTexture((SharedTexture*)g_100453d8->m_pSkin, g_CurTextureStage))
			d3d_UnsetTexture();
	}
	else
	{
		d3d_UnsetTexture();
	}

	g_pD3DDevice->GetRenderState(D3DRENDERSTATE_FILLMODE, &g_SavedFillMode);
	if(g_ModelHookData.m_ObjectFlags & FLAG_MODELWIREFRAME)
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FILLMODE, D3DFILL_WIREFRAME);

	bAlphaBlend = d3d_GetAlphaBlendEnable();

	bFullbrite = FALSE;
	if(g_bModelFullbrites && g_CV_ModelFullbrite && g_pCurTexture[g_CurTextureStage] &&
		g_pCurTexture[g_CurTextureStage]->m_pSelf->m_bFullbrite && !bAlphaBlend)
	{
		bFullbrite = TRUE;
		if(g_CV_ShowFullbriteModels)
		{
			bFullbrite = FALSE;
			d3d_UnsetTexture();
		}
	}

	*pbFullbrite = bFullbrite;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawModelPart   [0x1001ffd0]
//
//	PURPOSE:	Draws the triangles of the current model: with the env map
//				only (EnvMapAll), with the env map and then the skin
//				blended on it (an env map model), or with the skin. Then
//				the shadows and the box.
//
//	NOTE:		SPLIT.md lists 0x1001ffd0 (1584) and 0x10020600 (976).
//
//				Blood II: identical (0x10029190). Shogo: NEAR, 2544 bytes,
//				retail 2560: the arguments of GetRenderState, as in
//				d3d_DrawModelShadows, and the test of FLAG_SHADOW.
//				It is one function of 2560 bytes: 0x10020600 is in an
//				instruction and has no caller.
// ----------------------------------------------------------------------- //

void d3d_DrawModelPart(DMatrix *pMat)
{
	SharedTexture *pEnvMap;
	DWORD oldAlphaBlend;
	BOOL bFullbrite;
	BOOL bShadow;

	if(g_CV_EnvMapAll && g_pStruct->m_DataDC)
	{
		d3d_SetStageTexture((SharedTexture*)g_pStruct->m_DataDC, g_CurTextureStage);
		((DrawModelTrisFn)d3d_DrawModelTris)(FALSE, TRUE, 0);
	}
	else if(g_bModelEnvMap)
	{
		pEnvMap = (SharedTexture*)g_pStruct->m_DataDC;
		d3d_SetStageTexture(pEnvMap, g_CurTextureStage);
		((DrawModelTrisFn)d3d_DrawModelTris)(FALSE, TRUE, 0);

		g_pD3DDevice->GetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, &oldAlphaBlend);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, TRUE);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA);

		d3d_SetupModelTexture(&bFullbrite);
		((DrawModelTrisFn)d3d_DrawModelTris)(FALSE, FALSE, g_CV_CoolFog);

		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FILLMODE, g_SavedFillMode);
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, oldAlphaBlend);
	}
	else
	{
		d3d_SetupModelTexture(&bFullbrite);
		((DrawModelTrisFn)d3d_DrawModelTris)(bFullbrite, FALSE, g_CV_CoolFog);

		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FILLMODE, g_SavedFillMode);
	}

	// The compare of the assignment keeps the BOOL (setne), as in retail.
	if((bShadow = (g_ModelHookData.m_ObjectFlags & FLAG_SHADOW) != 0) != 0)
		d3d_DrawModelShadows(pMat);

	if(g_CV_ModelBoxes)
		d3d_DrawModelBox();

	if(g_ModelHookData.m_ObjectFlags & FLAG_REALLYCLOSE)
		g_ViewParams.m_NearZ = 7.0f;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_GetAlphaBlendEnable   [0x100209d0]
//
//	NEAR:		48 bytes, the same size. Retail "lea edx,[esp+0xc]" before
//				"add esp,-12", here "mov edx,N; add edx,esp" after. Other
//				compiler flags and source forms do not change this.
// ----------------------------------------------------------------------- //

DWORD d3d_GetAlphaBlendEnable()
{
	DWORD value;

	g_pD3DDevice->GetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, &value);
	return(value);
}
