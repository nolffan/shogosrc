// drawlinesystem.cpp -- line systems.
//
// d3d.ren 0x1001b120 .. 0x1001cc50: 8 functions, 6960 bytes.
//
// Line systems: the module functions (the module table type 8:
// 0x1001b2b0, 0x1001b2c0), the queue draw 0x1001b330 and the draw of one
// line system 0x1001b430 (transform, clip, project, draw as a line list).
// Before them: the vertex projection 0x1001b120, the array constructor
// of TLVertex 0x1001b190 and the clip lerp 0x1001b1a0. After them: the
// SDK's MatVMul_H (0x1001cbb0, out of line).
//
// Evidence: The float pool 0x1004bc80 .. 0x1004bcb3 holds the constants
// of 0x1001b120 (0x1004bca0), 0x1001b430 (0x1004bca8, 0x1004bcac) and
// 0x1001cbb0 (0x1004bcb0). drawlight.cpp's pool (0x1004bc70) and
// drawmodelshadows.cpp's pool (0x1004bcc0) are on each side. Thus this
// file starts at 0x1001b120 (not at 0x1001b2b0) and ends at 0x1001cc50
// (not at 0x1001cbb0): SPLIT.md gave 0x1001b120 .. 0x1001b2b0 to
// drawlight.cpp and 0x1001cbb0 to drawmodelshadows.cpp. The queue head
// .bss 0x10046680 is used only here. 0x1001b430 has no stack entry: it
// is static (its caller gives the line system in eax).
//
// The file is compiled with /Ot (or /O2): with /O1 alone, icl gives
// argument pushes where retail stores to the stack (see SPLIT.md).
//
// Related source: PH drawlight.cpp (d3d_DrawLineSystem), PH d3d_clip.h
//
// Functions (retail address, size, name):
//   0x1001b120   112  d3d_ProjectTLVert
//   0x1001b190    16  TLVertex array constructor (icl, COMDAT)
//   0x1001b1a0   272  LerpClipVert (inline, out of line)
//   0x1001b2b0    16  d3d_LineSystemPreFrame (module table type 8)
//   0x1001b2c0   112  d3d_ProcessLineSystem (module table type 8)
//   0x1001b330   256  d3d_DrawLineSystems
//   0x1001b430  6016  d3d_DrawLineSystem (static)
//   0x1001cbb0   160  MatVMul_H (the SDK's matrix_ops.h, out of line)

//
// Compiler flags: /Qip /Ot (per-file flags in d3d.dsp). The status of
// each function is in its ROUTINE comment (NEAR), or it is identical.

// Includes...

#include "d3d_state.h"
#include "common_stuff.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The engine types (src/engine/inc/de_objects.h), as the renderer uses
// them.
struct LTObject
{
	BYTE		m_Pad00[0x33];
	BYTE		m_ColorA;			// +0x33
	BYTE		m_Pad34[0x38 - 0x34];
	DVector		m_Pos;				// +0x38
	DRotation	m_Rotation;			// +0x44
	DVector		m_Scale;			// +0x54
	BYTE		m_Pad60[0x128 - 0x60];
};

struct LSLinePoint
{
	DVector		m_Pos;				// +0x00
	float		r, g, b, a;			// +0x0c (0 - 1)
};

struct LSLine
{
	LSLinePoint	m_Points[2];		// +0x00
	void		*m_pSystem;			// +0x38
	LSLine		*m_pPrev;			// +0x3c
	LSLine		*m_pNext;			// +0x40
};

struct LineSystem : public LTObject
{
	void		*m_pLineBank;		// +0x128
	int			m_bChanged;			// +0x12c
	LSLine		m_LineHead;			// +0x130
};

// The view of the frame (common_draw.cpp), as this file uses it.
struct ViewParams
{
	BYTE		m_Pad000[0x88];
	float		m_NearZ;			// +0x088
	float		m_FarZ;				// +0x08c
	float		m_FarZ2;			// +0x090
	BYTE		m_Pad094[0x11c - 0x94];
	DMatrix		m_mWorldToCamera;	// +0x11c
	BYTE		m_Pad15C[0x21c - 0x15c];
	float		m_fProjX;			// +0x21c
	float		m_fProjXZ;			// +0x220
	float		m_fProjY;			// +0x224
	float		m_fProjYZ;			// +0x228
	float		m_fProjZ;			// +0x22c
	float		m_fProjZW;			// +0x230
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

extern StructBank	g_ObjectLinkBank;			// 0x10045a98 (common_init.cpp (?))

// The SDK's matrix_ops.h: MatMul is 0x100093b0 (d3d_matrix.cpp), and
// MatVMul_H is not inlined in d3d_DrawLineSystem (0x1001cbb0 is its copy).

// 0x10007b20 (drawpsys_tri.cpp): the transform of an object. pRot is a DRotation.
void	d3d_SetupTransform(DVector *pPos, float *pRot, DVector *pScale, DMatrix *pMat);


// Defines...

#define MAX_LINESYSTEM_VERTS	2


// Structures...

// A transformed and lit vertex (D3DFVF_TLVERTEX, 0x20 bytes). It has a
// constructor: icl makes an array constructor for it (0x1001b190).
struct TLVertex
{
	TLVertex() {}

	DVector		m_Vec;				// +0x00
	float		rhw;				// +0x0c
	BYTE		m_Color[4];			// +0x10 (b, g, r, a)
	DWORD		m_Specular;			// +0x14
	float		tu, tv;				// +0x18
};


// Globals...

DLink		g_LineSystemQueue;					// 0x10046680


// Inlines...

// Rounds to the nearest integer in the FPU's mode.
inline long RoundFloatToLong(float f)
{
	long nVal;

	__asm
	{
		fld f
		fistp nVal
	}

	return nVal;
}

// ----------------------------------------------------------------------- //
//	ROUTINE:	LerpClipVert   [0x1001b1a0] (out of line)
//
//	PURPOSE:	Interpolates the texture coordinates and the color of a
//				clipped vertex.
// ----------------------------------------------------------------------- //

inline long d3d_RoundFloatToLong(float val)
{
	long ret;

	__asm
	{
		fld		val
		fistp	ret
	}

	return(ret);
}

inline void LerpClipVert(TLVertex *pA, TLVertex *pB, TLVertex *pDest, float t)
{
	pDest->tu = (pB->tu - pA->tu) * t + pA->tu;
	pDest->tv = (pB->tv - pA->tv) * t + pA->tv;
	{
		DWORD a = pA->m_Color[2], b = pB->m_Color[2];
		pDest->m_Color[2] = d3d_RoundFloatToLong(a + (int)(b - a) * t);
	}
	{
		DWORD a = pA->m_Color[1], b = pB->m_Color[1];
		pDest->m_Color[1] = d3d_RoundFloatToLong(a + (int)(b - a) * t);
	}
	{
		DWORD a = pA->m_Color[0], b = pB->m_Color[0];
		pDest->m_Color[0] = d3d_RoundFloatToLong(a + (int)(b - a) * t);
	}
	{
		DWORD a = pA->m_Color[3], b = pB->m_Color[3];
		pDest->m_Color[3] = d3d_RoundFloatToLong(a + (int)(b - a) * t);
	}
}

// Projects a camera space vertex to the screen with g_ViewParams (as
// d3d_ProjectTLVert, which retail does not call here).
inline void d3d_ProjectLineVert(TLVertex *pVert)
{
	pVert->rhw = 1.0f / pVert->m_Vec.z;
	pVert->m_Vec.x = (pVert->m_Vec.x*g_ViewParams.m_fProjX + pVert->m_Vec.z*g_ViewParams.m_fProjXZ) * pVert->rhw;
	pVert->m_Vec.y = (pVert->m_Vec.y*g_ViewParams.m_fProjY + pVert->m_Vec.z*g_ViewParams.m_fProjYZ) * pVert->rhw;
	pVert->m_Vec.z = (pVert->m_Vec.z*g_ViewParams.m_fProjZ + g_ViewParams.m_fProjZW) * pVert->rhw;
}

// The planes of the view frustum (camera space, 90 degree planes).
#define CLIP_NEAR		(1<<0)
#define CLIP_FAR		(1<<1)
#define CLIP_LEFT		(1<<2)
#define CLIP_TOP		(1<<3)
#define CLIP_RIGHT		(1<<4)
#define CLIP_BOTTOM		(1<<5)
#define CLIP_ALL		(CLIP_NEAR|CLIP_FAR|CLIP_LEFT|CLIP_TOP|CLIP_RIGHT|CLIP_BOTTOM)

// Clips a line (two vertices in camera space) against the planes in
// flags (the same clipper as drawmodelshadows.cpp 0x1001cd10). Returns
// FALSE if the line is outside.
#ifdef BLOOD2
// Blood II: the same clipper with the operands of the compares exchanged,
// and x before y at the near and far planes.
inline BOOL d3d_ClipLine(TLVertex *pVerts, DWORD flags)
{
	float t;

	if(flags & CLIP_NEAR)
	{
		if(pVerts[0].m_Vec.z >= g_ViewParams.m_NearZ)
		{
			if(pVerts[1].m_Vec.z < g_ViewParams.m_NearZ)
			{
				t = (g_ViewParams.m_NearZ - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
				pVerts[1].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
				pVerts[1].m_Vec.z = g_ViewParams.m_NearZ;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(pVerts[1].m_Vec.z >= g_ViewParams.m_NearZ)
			{
			t = (g_ViewParams.m_NearZ - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
			pVerts[0].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
			pVerts[0].m_Vec.z = g_ViewParams.m_NearZ;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
			}
			else
				return(FALSE);
		}
	}

	if(flags & CLIP_LEFT)
	{
		if(-pVerts[0].m_Vec.z < pVerts[0].m_Vec.x)
		{
			if(-pVerts[1].m_Vec.z >= pVerts[1].m_Vec.x)
			{
				t = -(pVerts[0].m_Vec.z + pVerts[0].m_Vec.x) / (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x + pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
				pVerts[1].m_Vec.x = -pVerts[1].m_Vec.z;
				pVerts[1].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(-pVerts[1].m_Vec.z < pVerts[1].m_Vec.x)
			{
			t = -(pVerts[0].m_Vec.z + pVerts[0].m_Vec.x) / (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x + pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.x = -pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
			}
			else
				return(FALSE);
		}
	}

	if(flags & CLIP_TOP)
	{
		if(pVerts[0].m_Vec.y < pVerts[0].m_Vec.z)
		{
			if(pVerts[1].m_Vec.y >= pVerts[1].m_Vec.z)
			{
				t = -(pVerts[0].m_Vec.y - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y - pVerts[1].m_Vec.z + pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.y = pVerts[1].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
				pVerts[1].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(pVerts[1].m_Vec.y < pVerts[1].m_Vec.z)
			{
			t = -(pVerts[0].m_Vec.y - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y - pVerts[1].m_Vec.z + pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.y = pVerts[0].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
			}
			else
				return(FALSE);
		}
	}

	if(flags & CLIP_RIGHT)
	{
		if(pVerts[0].m_Vec.x < pVerts[0].m_Vec.z)
		{
			if(pVerts[1].m_Vec.x >= pVerts[1].m_Vec.z)
			{
				t = -(pVerts[0].m_Vec.x - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x - pVerts[1].m_Vec.z + pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.x = pVerts[1].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
				pVerts[1].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(pVerts[1].m_Vec.x < pVerts[1].m_Vec.z)
			{
			t = -(pVerts[0].m_Vec.x - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x - pVerts[1].m_Vec.z + pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.x = pVerts[0].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
			}
			else
				return(FALSE);
		}
	}

	if(flags & CLIP_BOTTOM)
	{
		if(-pVerts[0].m_Vec.z < pVerts[0].m_Vec.y)
		{
			if(-pVerts[1].m_Vec.z >= pVerts[1].m_Vec.y)
			{
				t = -(pVerts[0].m_Vec.z + pVerts[0].m_Vec.y) / (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y + pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
				pVerts[1].m_Vec.y = -pVerts[1].m_Vec.z;
				pVerts[1].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(-pVerts[1].m_Vec.z < pVerts[1].m_Vec.y)
			{
			t = -(pVerts[0].m_Vec.z + pVerts[0].m_Vec.y) / (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y + pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.y = -pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
			}
			else
				return(FALSE);
		}
	}

	if(flags & CLIP_FAR)
	{
		if(pVerts[0].m_Vec.z <= g_ViewParams.m_FarZ2)
		{
			if(pVerts[1].m_Vec.z > g_ViewParams.m_FarZ2)
			{
				t = (g_ViewParams.m_FarZ2 - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
				pVerts[1].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
				pVerts[1].m_Vec.z = g_ViewParams.m_FarZ2;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(pVerts[1].m_Vec.z <= g_ViewParams.m_FarZ2)
			{
			t = (g_ViewParams.m_FarZ2 - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
			pVerts[0].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
			pVerts[0].m_Vec.z = g_ViewParams.m_FarZ2;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
			}
			else
				return(FALSE);
		}
	}

	return(TRUE);
}
#else
inline BOOL d3d_ClipLine(TLVertex *pVerts, DWORD flags)
{
	float t;

	if(flags & CLIP_NEAR)
	{
		if(g_ViewParams.m_NearZ <= pVerts[0].m_Vec.z)
		{
			if(g_ViewParams.m_NearZ > pVerts[1].m_Vec.z)
			{
				t = (g_ViewParams.m_NearZ - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
				pVerts[1].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
				pVerts[1].m_Vec.z = g_ViewParams.m_NearZ;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(g_ViewParams.m_NearZ > pVerts[1].m_Vec.z)
				return(FALSE);

			t = (g_ViewParams.m_NearZ - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
			pVerts[0].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
			pVerts[0].m_Vec.z = g_ViewParams.m_NearZ;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	if(flags & CLIP_LEFT)
	{
		if(-pVerts[0].m_Vec.z < pVerts[0].m_Vec.x)
		{
			if(-pVerts[1].m_Vec.z >= pVerts[1].m_Vec.x)
			{
				t = -(pVerts[0].m_Vec.z + pVerts[0].m_Vec.x) / (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x + pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
				pVerts[1].m_Vec.x = -pVerts[1].m_Vec.z;
				pVerts[1].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(-pVerts[1].m_Vec.z >= pVerts[1].m_Vec.x)
				return(FALSE);

			t = -(pVerts[0].m_Vec.z + pVerts[0].m_Vec.x) / (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x + pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.x = -pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	if(flags & CLIP_TOP)
	{
		if(pVerts[0].m_Vec.z > pVerts[0].m_Vec.y)
		{
			if(pVerts[1].m_Vec.z <= pVerts[1].m_Vec.y)
			{
				t = -(pVerts[0].m_Vec.y - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y - pVerts[1].m_Vec.z + pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.y = pVerts[1].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
				pVerts[1].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(pVerts[1].m_Vec.z <= pVerts[1].m_Vec.y)
				return(FALSE);

			t = -(pVerts[0].m_Vec.y - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y - pVerts[1].m_Vec.z + pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.y = pVerts[0].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	if(flags & CLIP_RIGHT)
	{
		if(pVerts[0].m_Vec.z > pVerts[0].m_Vec.x)
		{
			if(pVerts[1].m_Vec.z <= pVerts[1].m_Vec.x)
			{
				t = -(pVerts[0].m_Vec.x - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x - pVerts[1].m_Vec.z + pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.x = pVerts[1].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
				pVerts[1].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(pVerts[1].m_Vec.z <= pVerts[1].m_Vec.x)
				return(FALSE);

			t = -(pVerts[0].m_Vec.x - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x - pVerts[1].m_Vec.z + pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.x = pVerts[0].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	if(flags & CLIP_BOTTOM)
	{
		if(-pVerts[0].m_Vec.z < pVerts[0].m_Vec.y)
		{
			if(-pVerts[1].m_Vec.z >= pVerts[1].m_Vec.y)
			{
				t = -(pVerts[0].m_Vec.z + pVerts[0].m_Vec.y) / (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y + pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
				pVerts[1].m_Vec.y = -pVerts[1].m_Vec.z;
				pVerts[1].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(-pVerts[1].m_Vec.z >= pVerts[1].m_Vec.y)
				return(FALSE);

			t = -(pVerts[0].m_Vec.z + pVerts[0].m_Vec.y) / (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y + pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.z = (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z) * t + pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.y = -pVerts[0].m_Vec.z;
			pVerts[0].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	if(flags & CLIP_FAR)
	{
		if(g_ViewParams.m_FarZ2 >= pVerts[0].m_Vec.z)
		{
			if(g_ViewParams.m_FarZ2 < pVerts[1].m_Vec.z)
			{
				t = (g_ViewParams.m_FarZ2 - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
				pVerts[1].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
				pVerts[1].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
				pVerts[1].m_Vec.z = g_ViewParams.m_FarZ2;
				LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[1], t);
			}
		}
		else
		{
			if(g_ViewParams.m_FarZ2 < pVerts[1].m_Vec.z)
				return(FALSE);

			t = (g_ViewParams.m_FarZ2 - pVerts[0].m_Vec.z) / (pVerts[1].m_Vec.z - pVerts[0].m_Vec.z);
			pVerts[0].m_Vec.y = (pVerts[1].m_Vec.y - pVerts[0].m_Vec.y) * t + pVerts[0].m_Vec.y;
			pVerts[0].m_Vec.x = (pVerts[1].m_Vec.x - pVerts[0].m_Vec.x) * t + pVerts[0].m_Vec.x;
			pVerts[0].m_Vec.z = g_ViewParams.m_FarZ2;
			LerpClipVert(&pVerts[0], &pVerts[1], &pVerts[0], t);
		}
	}

	return(TRUE);
}
#endif


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProjectTLVert   [0x1001b120]
//
//	PURPOSE:	Projects a camera space vertex to the screen.
// ----------------------------------------------------------------------- //

void d3d_ProjectTLVert(TLVertex *pVert, ViewParams *pParams)
{
	pVert->rhw = 1.0f / pVert->m_Vec.z;
	pVert->m_Vec.x = (pVert->m_Vec.x*pParams->m_fProjX + pVert->m_Vec.z*pParams->m_fProjXZ) * pVert->rhw;
	pVert->m_Vec.y = (pVert->m_Vec.y*pParams->m_fProjY + pVert->m_Vec.z*pParams->m_fProjYZ) * pVert->rhw;
	pVert->m_Vec.z = (pVert->m_Vec.z*pParams->m_fProjZ + pParams->m_fProjZW) * pVert->rhw;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_LineSystemPreFrame   [0x1001b2b0]
// ----------------------------------------------------------------------- //

void d3d_LineSystemPreFrame()
{
	dl_TieOff(&g_LineSystemQueue);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProcessLineSystem   [0x1001b2c0]
//
//	PURPOSE:	Puts a visible line system in the queue.
// ----------------------------------------------------------------------- //

void d3d_ProcessLineSystem(LTObject *pObject)
{
	ObjectLink *pLink;

	if(!g_CV_DrawLineSystems)
		return;

	pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
	pLink->m_pObject = pObject;
	pLink->m_Link.m_pData = pLink;
	dl_Insert(&g_LineSystemQueue, &pLink->m_Link);
}


static void d3d_DrawLineSystem(LineSystem *pSystem);

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawLineSystems   [0x1001b330]
// ----------------------------------------------------------------------- //

void d3d_DrawLineSystems()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;

	if(g_LineSystemQueue.m_pNext == &g_LineSystemQueue)
		return;

	if(g_pCurTexture[g_CurTextureStage])
	{
		g_pD3DDevice->SetTexture(0, NULL);
		g_pCurTexture[g_CurTextureStage] = NULL;
	}

	if(g_CV_FogEnable)
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);

	pCur = g_LineSystemQueue.m_pNext;
	while(pCur != &g_LineSystemQueue)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		d3d_DrawLineSystem((LineSystem*)pLink->m_pObject);
		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(&g_LineSystemQueue);

	if(g_CV_FogEnable)
		g_pD3DDevice->SetRenderState(D3DRENDERSTATE_FOGENABLE, TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawLineSystem   [0x1001b430]
//
//	PURPOSE:	Draws all the lines of a line system.
//
//	NEAR:		6016 bytes in retail, 5680 here (/Qip /Ot). The clipper is
//				inline (as in retail: only the 5 LerpClipVert calls stay).
//				With the d3d_RoundFloatToLong form of LerpClipVert (which
//				makes LerpClipVert identical) icl puts more of the lerp
//				code inline here; the block form gave 6064 bytes.
//				The float compares load the operands in the opposite
//				order (retail "fld b; fld a; fcom st(1)", here "fld a;
//				fld b; fxch; fcom [b]"), and the color lerps use other
//				registers. No source change that was tried removes this.
// ----------------------------------------------------------------------- //

static void d3d_DrawLineSystem(LineSystem *pSystem)
{
	TLVertex verts[MAX_LINESYSTEM_VERTS];
	DMatrix mSystem, mFull;
	LSLine *pLine;
	float alphaScale;

	d3d_SetupTransform(&pSystem->m_Pos, (float*)&pSystem->m_Rotation, &pSystem->m_Scale, &mSystem);
	MatMul(&mFull, &g_ViewParams.m_mWorldToCamera, &mSystem);

	alphaScale = (float)pSystem->m_ColorA;

#ifdef BLOOD2
	pLine = pSystem->m_LineHead.m_pNext;
	while(pLine != &pSystem->m_LineHead)
	{
#else
	for(pLine=pSystem->m_LineHead.m_pNext; pLine != &pSystem->m_LineHead; pLine=pLine->m_pNext)
	{
#endif
		verts[0].rhw = MatVMul_H(&verts[0].m_Vec, &mFull, &pLine->m_Points[0].m_Pos);
		verts[0].m_Color[2] = (BYTE)RoundFloatToLong(pLine->m_Points[0].r * 255.0f);
		verts[0].m_Color[1] = (BYTE)RoundFloatToLong(pLine->m_Points[0].g * 255.0f);
		verts[0].m_Color[0] = (BYTE)RoundFloatToLong(pLine->m_Points[0].b * 255.0f);
		verts[0].m_Color[3] = (BYTE)RoundFloatToLong(pLine->m_Points[0].a * alphaScale);

		verts[1].rhw = MatVMul_H(&verts[1].m_Vec, &mFull, &pLine->m_Points[1].m_Pos);
		verts[1].m_Color[2] = (BYTE)RoundFloatToLong(pLine->m_Points[1].r * 255.0f);
		verts[1].m_Color[1] = (BYTE)RoundFloatToLong(pLine->m_Points[1].g * 255.0f);
		verts[1].m_Color[0] = (BYTE)RoundFloatToLong(pLine->m_Points[1].b * 255.0f);
		verts[1].m_Color[3] = (BYTE)RoundFloatToLong(pLine->m_Points[1].a * alphaScale);

#ifdef BLOOD2
		if(!d3d_ClipLine(verts, CLIP_ALL))
		{
			pLine = pLine->m_pNext;
			continue;
		}
#else
		if(!d3d_ClipLine(verts, CLIP_ALL))
			continue;
#endif

		d3d_ProjectLineVert(&verts[0]);
		d3d_ProjectLineVert(&verts[1]);

		g_pD3DDevice->DrawPrimitive(D3DPT_LINELIST, D3DFVF_TLVERTEX, verts, 2,
			D3DDP_DONOTCLIP | D3DDP_DONOTLIGHT | D3DDP_DONOTUPDATEEXTENTS);
#ifdef BLOOD2

		pLine = pLine->m_pNext;
#endif
	}
}
