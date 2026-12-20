// drawparticles.cpp -- particle systems.
//
// soft.ren 0x10019a80 .. 0x1001ac30: 5 functions, 4528 bytes.
//
// The particle batch draw 0x10019a80, the module table functions
// (preframe 0x1001a410, process 0x1001a420), the queue draw 0x1001a550
// and the particle system draw 0x1001a5a0. The software renderer draws
// each particle as a filled diamond with one color, with the Z test.
//
// Evidence: The module table (OT_PARTICLESYSTEM). The pool .data1
// 0x10064130 .. 0x1006415b. 0x10019a80 and 0x1001a5a0 have register
// entries only (static functions, /Qip): 0x1001a5a0 gives the particle
// size to 0x10019a80 in st(0).
//
// Related source: d3d.ren drawparticles.cpp, drawpsys_tri.cpp; PH
// drawparticles.cpp
//
// Compiler flags: /O2 /Qip /Qrcd (/Qrcd: retail converts float to int
// with fistp and no fldcw).
//
// Function order: our icl puts the static soft_DrawParticleBatch after its
// caller (last), and it keeps an out-of-line copy of the inline
// quat_ConvertToMatrix (0x100 bytes, first; also when it is static) that
// retail does not have. Retail has the order of the list below.
//
// Functions (retail address, size, name):
//   0x10019a80  2448  soft_DrawParticleBatch (static)
//   0x1001a410    16  soft_ParticlePreFrame (module table)
//   0x1001a420   304  soft_ProcessParticles (module table)
//   0x1001a550    80  soft_DrawParticleSystems
//   0x1001a5a0  1680  soft_DrawParticleSystem (static)


// Includes...

#include <math.h>
#include "common_stuff.h"
#include "../../Shogo/AppHeaders/matrix_ops.h"
#include "soft_dither.h"



// Structures...

// The particle (de_objects.h; the SDK's DEParticle and the engine fields).
struct PSParticle
{
	DVector			m_Velocity;			// +0x00
	DVector			m_Color;			// +0x0c (0-255)
	PSParticle		*m_pNext;			// +0x18
	DVector			m_Pos;				// +0x1c
	float			m_Unknown28;		// +0x28
	PSParticle		*m_pPrev;			// +0x2c
};

// The engine object (de_objects.h): only the fields used here.
struct LTObject
{
	BYTE			m_Pad00[0x28];
	DWORD			m_Flags;			// +0x28
	BYTE			m_Pad2C[0x33 - 0x2c];
	BYTE			m_ColorA;			// +0x33
	void			*m_Attachments;		// +0x34
	DVector			m_Pos;				// +0x38
	float			m_Rotation[4];		// +0x44 (a quaternion)
	DVector			m_Scale;			// +0x54
	BYTE			m_Pad60[0x128 - 0x60];
};

struct LTParticleSystem : public LTObject
{
	PSParticle		m_ParticleHead;		// +0x128 (m_pNext at +0x140)
	void			*m_pParticleBank;	// +0x158
	void			*m_pCurTexture;		// +0x15c (a SharedTexture)
	BYTE			m_SystemR;			// +0x160
	BYTE			m_SystemG;			// +0x161
	BYTE			m_SystemB;			// +0x162
	BYTE			m_Pad163[0x17c - 0x163];
	DVector			m_SystemCenter;		// +0x17c
	float			m_SystemRadius;		// +0x188
	BYTE			m_Pad18C[0x19c - 0x18c];
	int				m_nParticles;		// +0x19c
	BYTE			m_Pad1A0[0x1c0 - 0x1a0];
	float			m_ParticleRadius;	// +0x1c0
};

// A projected particle (x, y, z and 1/w).
struct PSVert
{
	DVector			m_Pos;
	float			m_RHW;
};

#define FLAG_INTERNAL1		(1<<29)



// Defined in other files (to headers at integration)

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

// A link of an object queue (0x10 bytes, from g_ObjectLinkBank).
struct ObjectLink
{
	DLink		m_Link;
	LTObject	*m_pObject;
};

// common_draw.cpp: the view state (only the fields used here).
struct ViewParams
{
	BYTE		m_Pad00[0x1c];
	int			m_Left;				// +0x1c
	int			m_Top;				// +0x20
	int			m_Right;			// +0x24
	int			m_Bottom;			// +0x28
	float		m_fScreenMinX;		// +0x2c
	float		m_fScreenMaxX;		// +0x30
	float		m_fScreenMinY;		// +0x34
	float		m_fScreenMaxY;		// +0x38
	int			m_ClipMinX;			// +0x3c
	int			m_ClipMaxX;			// +0x40
	int			m_ClipMinY;			// +0x44
	int			m_ClipMaxY;			// +0x48
	BYTE		m_Pad4C[0x88 - 0x4c];
	float		m_NearZ;			// +0x88
	float		m_FarZ;				// +0x8c
	float		m_Unknown90;		// +0x90
	float		m_fFovXScale;		// +0x94
	BYTE		m_Pad98[0x11c - 0x98];
	DMatrix		m_mProjection;		// +0x11c (world to clip space)
	DMatrix		m_mDevice;			// +0x15c (clip space to the screen)
	BYTE		m_Pad19C[0x2d0 - 0x19c];
	DPlane		m_ClipPlanes[6];	// +0x2d0
};

// The texture data that soft_texture.cpp keeps for the current texture
// (only +0x44 is used here).
struct SoftTexData
{
	BYTE		m_Pad00[0x44];
	DWORD		m_AlphaLevel;		// +0x44 (0-15)
};

extern ViewParams	g_ViewParams;				// 0x1003b3fc (common_draw.cpp)
extern DWORD		g_nParticlesDrawn;			// 0x1003b8a0 (common_draw.cpp)
extern DVector		g_LightScale;				// 0x1003b8bc (common_draw.cpp)
extern StructBank	g_ObjectLinkBank;			// 0x1003b974 (common_init.cpp (?))
extern long			g_CV_DrawParticles;			// 0x1003716c (common_stuff.cpp)
extern BOOL			g_b555;						// 0x1003bb58 (soft_surface.cpp (?)): the screen is 5-5-5
extern SoftTexData	**g_ppCurTexData;			// 0x10037b20 (soft_texture.cpp)

// The frame buffers (soft_context.cpp).
extern unsigned char	*g_pDitherMask;			// 0x1005bdf4: the 8x8 mask of the alpha
extern unsigned char	g_DitherRow;			// 0x1005bdf8: the mask row of the line
extern DWORD			*g_pZBuffer;			// 0x1005bdfc
extern int				g_ZPitch;				// 0x1005be00 (in DWORDs)
extern WORD				*g_pScreen;				// 0x1005be14
extern int				g_ScreenPitch;			// 0x1005be18 (in WORDs)

void	soft_SetTexture(void *pTexture, int stage, int flags);	// 0x10025720 (soft_texture.cpp)



// Defines...

// The particles that one call of soft_DrawParticleBatch draws.
#define MAX_PS_BATCH		700

#define PSDRAW_NORMAL		1



// Functions of this file (static: register entries with /Qip).
static void soft_DrawParticleSystem(LTParticleSystem *pSystem);



// Globals...

DLink			g_ParticleSystems;			// 0x1005bef8
DVector			g_PSColorScale;				// 0x1005beec (the light scale of the particles)
unsigned char	g_PSColorR;					// 0x1005bee8 (the color of the system)
unsigned char	g_PSColorG;					// 0x1005bee4
unsigned char	g_PSColorB;					// 0x1005bee0



// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawParticleBatch   [0x10019a80]
//
//	PURPOSE:	Draws at most MAX_PS_BATCH particles of a system, starting
//				at pParticle. Returns the next particle.
//
//	RETAIL BUG:	the X position in the dither mask is a counter of the
//				pixels of the particle, not the screen X. The dither
//				pattern of each line moves.
//
//	NEAR:		2528 bytes, retail 2448. The blocks are the same. Retail
//				loads the width (fild) before it multiplies the size by
//				the FOV scale, keeps top in eax after the ceil, and keeps
//				one height value in a register where our icl uses two
//				stack slots. The draw loops have a different layout.
// ----------------------------------------------------------------------- //

static PSParticle* soft_DrawParticleBatch(LTParticleSystem *pSystem, PSParticle *pParticle,
	int nParticles, DMatrix *pMat, int drawMode, float fParticleSize)
{
	DVector vColor;
	PSVert vPt;
	float fSizeScale, fRHW, fSize;
	DWORD zVal;
	BYTE alpha;
	int bTranslucent, i;
	WORD r, g, b, color;
	int left, top, right, bottom, width, height;
	int halfW, halfH, lowerRows, x0, x1, row, n, ditherX, ditherY;
	DWORD *pZ, *pZPixel;
	WORD *pScreen, *pPixel;

	vColor.x = g_PSColorR * g_PSColorScale.x;
	vColor.y = g_PSColorG * g_PSColorScale.y;
	vColor.z = g_PSColorB * g_PSColorScale.z;
	fSizeScale = (float)(g_ViewParams.m_Right - g_ViewParams.m_Left) * (fParticleSize * g_ViewParams.m_fFovXScale);

	alpha = pSystem->m_ColorA;
	if(g_ppCurTexData)
		alpha = (BYTE)(alpha * ((*g_ppCurTexData)->m_AlphaLevel * (1.0f / 15.0f)));

	bTranslucent = FALSE;
	if(alpha < 255)
	{
		bTranslucent = TRUE;
		g_pDitherMask = g_DitherMasks[(alpha * 100) / 256];
	}

	for(i=0; i < nParticles; i++)
	{
		MatVMul_H(&vPt.m_Pos, pMat, &pParticle->m_Pos);

		if(vPt.m_Pos.z > g_ViewParams.m_NearZ && vPt.m_Pos.z < g_ViewParams.m_FarZ &&
			vPt.m_Pos.x > -vPt.m_Pos.z && vPt.m_Pos.x < vPt.m_Pos.z && vPt.m_Pos.y < vPt.m_Pos.z && vPt.m_Pos.y > -vPt.m_Pos.z)
		{
			vPt.m_RHW = fRHW = MatVMul_InPlace_H(&g_ViewParams.m_mDevice, &vPt.m_Pos);

			r = (WORD)(vColor.x * pParticle->m_Color.x);
			g = (WORD)(vColor.y * pParticle->m_Color.y);
			b = (WORD)(vColor.z * pParticle->m_Color.z);
			fSize = fSizeScale * fRHW;

			if(!g_ScreenFormat)
				color = (WORD)(((r << 8) & 0xf800) | ((g << 3) & 0x7e0) | (b >> 3));
			else
				color = (WORD)(((r << 7) & 0x7c00) | ((g << 2) & 0x3e0) | (b >> 3));

			zVal = (DWORD)(vPt.m_Pos.z * 65535.0f * 65535.0f);

			left = (int)(vPt.m_Pos.x - fSize);
			if(left < g_ViewParams.m_ClipMinX)
				left = g_ViewParams.m_ClipMinX;

			top = (int)ceil(vPt.m_Pos.y - fSize);
			if(top < g_ViewParams.m_ClipMinY+1)
				top = g_ViewParams.m_ClipMinY+1;

			right = (int)(vPt.m_Pos.x + fSize);
			if(right > g_ViewParams.m_ClipMaxX)
				right = g_ViewParams.m_ClipMaxX;

			bottom = (int)(vPt.m_Pos.y + fSize);
			if(bottom > g_ViewParams.m_ClipMaxY)
				bottom = g_ViewParams.m_ClipMaxY;

			// Make it square.
			height = bottom - top;
			width = right - left;
			if(width < height)
				height = width;
			else if(height < width)
				width = height;

			if(width > 0)
			{
				pZ = &g_pZBuffer[g_ZPitch*top + left];
				pScreen = &g_pScreen[g_ScreenPitch*top + left];

				halfW = width >> 1;
				halfH = height >> 1;
				lowerRows = height - halfH;
				x0 = halfW - 1;
				x1 = halfW;

				if(!bTranslucent)
				{
					// The top half: the lines get wider.
					row = halfH;
					while(row--)
					{
						n = x1 - x0;
						pZPixel = &pZ[x0];
						pPixel = &pScreen[x0];
						while(n-- > 0)
						{
							if(zVal < *pZPixel)
							{
								*pZPixel = zVal;
								*pPixel = color;
							}

							pPixel++;
							pZPixel++;
						}

						pZ += g_ZPitch;
						pScreen += g_ScreenPitch;
						x1++;
						x0--;
					}

					// The bottom half: the lines get narrower.
					row = lowerRows;
					while(row--)
					{
						x1--;
						x0++;
						n = x1 - x0;
						pZPixel = &pZ[x0];
						pPixel = &pScreen[x0];
						while(n-- > 0)
						{
							if(zVal < *pZPixel)
							{
								*pZPixel = zVal;
								*pPixel = color;
							}

							pPixel++;
							pZPixel++;
						}

						pZ += g_ZPitch;
						pScreen += g_ScreenPitch;
					}
				}
				else
				{
					ditherX = left;
					ditherY = top;

					row = halfH;
					while(row--)
					{
						g_DitherRow = g_pDitherMask[ditherY & 7];
						n = x1 - x0;
						pZPixel = &pZ[x0];
						pPixel = &pScreen[x0];
						while(n-- > 0)
						{
							if((g_DitherRow & (1 << (ditherX & 7))) && zVal < *pZPixel)
							{
								*pZPixel = zVal;
								*pPixel = color;
							}

							ditherX++;
							pPixel++;
							pZPixel++;
						}

						ditherY++;
						pZ += g_ZPitch;
						pScreen += g_ScreenPitch;
						x1++;
						x0--;
					}

					row = lowerRows;
					while(row--)
					{
						g_DitherRow = g_pDitherMask[ditherY & 7];
						x1--;
						x0++;
						n = x1 - x0;
						pZPixel = &pZ[x0];
						pPixel = &pScreen[x0];
						while(n-- > 0)
						{
							if((g_DitherRow & (1 << (ditherX & 7))) && zVal < *pZPixel)
							{
								*pZPixel = zVal;
								*pPixel = color;
							}

							ditherX++;
							pPixel++;
							pZPixel++;
						}

						ditherY++;
						pZ += g_ZPitch;
						pScreen += g_ScreenPitch;
					}
				}
			}

			g_nParticlesDrawn++;
		}

		pParticle = pParticle->m_pNext;
	}

	return(pParticle);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ParticlePreFrame   [0x1001a410]
//
//	PURPOSE:	Clears the particle system queue.
// ----------------------------------------------------------------------- //

void soft_ParticlePreFrame()
{
	dl_TieOff(&g_ParticleSystems);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ClipSphere
//
//	PURPOSE:	Returns FALSE if the sphere is outside a view plane.
//				Clears the bit of each plane that the sphere is fully
//				inside of.
// ----------------------------------------------------------------------- //

inline BOOL soft_ClipSphere(DVector *pPos, float radius, DPlane *pPlanes, DWORD *pClipFlags)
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


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ProcessParticles   [0x1001a420]
//
//	PURPOSE:	Puts a visible particle system in the queue.
//
//	NEAR:		The same instructions; ebx and ebp have changed places
//				(retail keeps pSystem in ebx and the loop counter in ebp).
// ----------------------------------------------------------------------- //

void soft_ProcessParticles(LTObject *pObject)
{
	LTParticleSystem *pSystem;
	DLink *pList;
	ObjectLink *pLink;
	DWORD clipFlags;

	pSystem = (LTParticleSystem*)pObject;

	if(g_CV_DrawParticles &&
		soft_ClipSphere(&pSystem->m_SystemCenter,
			DMAX(pSystem->m_Scale.x, DMAX(pSystem->m_Scale.y, pSystem->m_Scale.z)) * pSystem->m_SystemRadius,
			g_ViewParams.m_ClipPlanes, &clipFlags))
	{
		pObject->m_Flags |= FLAG_INTERNAL1;

		pList = &g_ParticleSystems;
		pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
		pLink->m_pObject = pObject;
		pLink->m_Link.m_pData = pLink;
		dl_Insert(pList, &pLink->m_Link);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	quat_ConvertToMatrix (inline)
// ----------------------------------------------------------------------- //

inline void quat_ConvertToMatrix(float *pQuat, float mat[4][4])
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
//	ROUTINE:	soft_SetupTransform (inline)
//
//	PURPOSE:	Makes the transform of an object from its position, rotation
//				and scale. A rotation value out of range becomes 0 (w: 1).
// ----------------------------------------------------------------------- //

inline void soft_SetupTransform(DVector *pPos, float *pRot, DVector *pScale, DMatrix *pMat)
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
//	ROUTINE:	soft_DrawParticleSystems   [0x1001a550]
// ----------------------------------------------------------------------- //

void soft_DrawParticleSystems()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;

	if(g_ParticleSystems.m_pNext != &g_ParticleSystems)
	{
		pCur = g_ParticleSystems.m_pNext;
		while(pCur != &g_ParticleSystems)
		{
			pLink = (ObjectLink*)pCur->m_pData;
			pNext = pCur->m_pNext;
			soft_DrawParticleSystem((LTParticleSystem*)pLink->m_pObject);
			sb_Free(&g_ObjectLinkBank, pLink);
			pCur = pNext;
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawParticleSystem   [0x1001a5a0]
//
//	NEAR:		The same instructions; the stack slots of mObj are 0x0c
//				lower than in retail (the frame size is the same). An
//				external (not static) copy of this function had the retail
//				slots.
// ----------------------------------------------------------------------- //

static void soft_DrawParticleSystem(LTParticleSystem *pSystem)
{
	DMatrix mObj, mFull;
	DVector vFrom;
	PSParticle *pParticle;
	float fRadius;
	int i, nBatches, nLeft;

	soft_SetTexture(pSystem->m_pCurTexture, 2, 0);

	soft_SetupTransform(&pSystem->m_Pos, pSystem->m_Rotation, &pSystem->m_Scale, &mObj);
	MatMul(&mFull, &g_ViewParams.m_mProjection, &mObj);

	vFrom = pSystem->m_Pos;

	g_PSColorScale.x = g_LightScale.x;
	g_PSColorScale.y = g_LightScale.y;
	g_PSColorScale.z = g_LightScale.z;

	fRadius = pSystem->m_ParticleRadius;
	nBatches = pSystem->m_nParticles / MAX_PS_BATCH;
	nLeft = pSystem->m_nParticles - nBatches * MAX_PS_BATCH;

	g_PSColorR = pSystem->m_SystemR;
	g_PSColorG = pSystem->m_SystemG;
	g_PSColorB = pSystem->m_SystemB;

	pParticle = pSystem->m_ParticleHead.m_pNext;
	for(i=0; i < nBatches; i++)
	{
		pParticle = soft_DrawParticleBatch(pSystem, pParticle, MAX_PS_BATCH, &mFull,
			PSDRAW_NORMAL, fRadius);
	}

	if(nLeft)
	{
		soft_DrawParticleBatch(pSystem, pParticle, nLeft, &mFull,
			PSDRAW_NORMAL, fRadius);
	}
}


