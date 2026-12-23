// drawparticles.cpp -- particle systems.
//
// d3d.ren 0x10021860 .. 0x10021bf0: 9 functions, 912 bytes.
//
// Particle systems (the module table type 6: 0x10021860, 0x100218e0), the
// initializer 0x10021a80 of a CMoArray at 0x100466c0 and its destructor,
// and the CMoArray members.
//
// Evidence: The initializer ends the file's functions; the CMoArray
// members are COMDAT functions after it. 0x10021c30 is the polygrid
// module (next file).
//
// Related source: PH drawparticles.cpp
//
// Functions (retail address, size, name):
//   0x10021860   128  d3d_ParticlePreFrame (module table type 6)
//   0x100218e0   336  d3d_ProcessParticles (module table type 6)
//   0x10021a30    80  d3d_DrawParticleSystems
//   0x10021a80    80  dynamic initializer: CMoArray<WORD> g_ParticleIndices (0x100466c0)
//   0x10021ad0    32  atexit destructor of g_ParticleIndices
//   0x10021af0    32  CMoArray<WORD>::_AllocateTArray (COMDAT)
//   0x10021b10    48  CMoArray<WORD>::_DeleteAndDestroyArray (COMDAT, shared by ICF)
//   0x10021b40   112  CMoArray<WORD>::SetSize (COMDAT)
//   0x10021bb0    64  CMoArray<WORD>::Init (COMDAT)
//
// 0x10021bf0 (Mat_Identity) is not here. It is the first COMDAT of
// drawpolygrid.obj: with /Qip, icl puts its out-of-line COMDAT copies
// before the first function of the object.
//
// CMoArray<WORD>::_InitArray is not here: ICF folds it with the copy at
// 0x10032dd0 (tagnodes.cpp), and Init calls that copy.


// Includes...

// Blood II's D3D.REN: the renderer form of Dynarray.h's array helpers
// (inline, no test of m_pArray in the delete helper). The atexit
// destructor 0x1002a150 has one test of m_pArray.
#ifdef BLOOD2
	#define DYNARRAY_RENDERER_FORM
#endif

#include "d3d_state.h"

#ifndef ASSERT
	#define ASSERT(x)
#endif
#include "../lib/StdLith/Dynarray.h"


// Defined in other files (to headers at integration)

#include "common_draw.h"

// The engine types (src/engine/inc/de_objects.h), as d3d.ren uses them.
struct LTObject
{
	BYTE		m_Pad00[0x28];
	DWORD		m_Flags;			// +0x28
	BYTE		m_Pad2C[0x33 - 0x2c];
	BYTE		m_ColorA;			// +0x33
	BYTE		m_Pad34[0x54 - 0x34];
	DVector		m_Scale;			// +0x54
	BYTE		m_Pad60[0x128 - 0x60];
};

struct LTParticleSystem : public LTObject
{
	BYTE		m_Pad128[0x17c - 0x128];
	DVector		m_SystemCenter;		// +0x17c
	float		m_SystemRadius;		// +0x188
};

// The view parameters of the frame (common_draw.cpp (?)).
struct ViewParams
{
	BYTE		m_Pad000[0x2d0];
	DPlane		m_ClipPlanes[6];	// +0x2d0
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

extern long			g_CV_DrawParticles;			// 0x1004117c (common_stuff.cpp)
extern StructBank	g_ObjectLinkBank;			// 0x10045a98 (common_init.cpp (?))

struct LTParticleSystem;
void	d3d_DrawParticleSystem(LTParticleSystem *pSystem);	// 0x10007dc0 (drawpsys_tri.cpp)


// Defines...

// Each particle is a quad: 4 vertices, 2 triangles, 6 indices.
#define MAX_PARTICLES_PER_BATCH		128
#define PARTICLE_INDICES			(MAX_PARTICLES_PER_BATCH*6)



// Globals...

DLink				g_ParticleSystems;			// 0x100466cc
CMoArray<WORD>		g_ParticleIndices;			// 0x100466c0


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ParticlePreFrame   [0x10021860]
//
//	PURPOSE:	Clears the particle system queue. The first time, makes
//				the index list of the particle quads.
// ----------------------------------------------------------------------- //

void d3d_ParticlePreFrame()
{
	DWORD i;
	WORD *pIndex, iVert;

	dl_TieOff(&g_ParticleSystems);

	if(g_ParticleIndices.GetSize() == 0)
	{
		g_ParticleIndices.SetSize(PARTICLE_INDICES);
		if(g_ParticleIndices.GetSize() == PARTICLE_INDICES)
		{
			iVert = 0;
			pIndex = g_ParticleIndices.GetArray();
			for(i=0; i < MAX_PARTICLES_PER_BATCH; i++)
			{
				*pIndex++ = iVert++;
				*pIndex++ = iVert++;
				*pIndex++ = iVert++;

				*pIndex++ = iVert - 3;
				*pIndex++ = iVert - 1;
				*pIndex++ = iVert;
				++iVert;
			}
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ClipSphere
//
//	PURPOSE:	Returns FALSE if the sphere is outside a view plane.
//				Clears the bit of each plane that the sphere is fully
//				inside of.
// ----------------------------------------------------------------------- //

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


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_ProcessParticles   [0x100218e0]
//
//	PURPOSE:	Puts a visible particle system in the queue.
//
// NEAR: the same size (336 bytes). In the second DMAX(y, z), retail
// compares the two loaded values ("fcom st(1)"); ours compares with the
// memory operand ("fxch; fcoms"). Then the branches are in a different
// order. Tried: all the orders of the DMAX operands, the inverted
// macro forms, an inline max function, a pointer to m_Scale, and the
// flags /Ot, /Qip, /Qip /Ot and /Oi.
// ----------------------------------------------------------------------- //

void d3d_ProcessParticles(LTObject *pObject)
{
	LTParticleSystem *pSystem;
	DLink *pList;
	ObjectLink *pLink;
	DWORD clipFlags;
	float radius;

	if(g_CV_DrawParticles && g_ParticleIndices.GetSize() == PARTICLE_INDICES)
	{
		pSystem = (LTParticleSystem*)pObject;

		radius = DMAX(pSystem->m_Scale.x, DMAX(pSystem->m_Scale.y, pSystem->m_Scale.z)) * pSystem->m_SystemRadius;
		if(d3d_ClipSphere(&pSystem->m_SystemCenter, radius, g_ViewParams.m_ClipPlanes, &clipFlags))
		{
			pObject->m_Flags |= FLAG_INTERNAL1;

			pList = &g_ParticleSystems;
			pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
			pLink->m_pObject = pObject;
			pLink->m_Link.m_pData = pLink;
			dl_Insert(pList, &pLink->m_Link);
		}
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_DrawParticleSystems   [0x10021a30]
//
// The code bytes are identical (79 bytes). The 80th byte in retail is
// the alignment pad before the next function.
// ----------------------------------------------------------------------- //

void d3d_DrawParticleSystems()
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
			d3d_DrawParticleSystem((LTParticleSystem*)pLink->m_pObject);
			sb_Free(&g_ObjectLinkBank, pLink);
			pCur = pNext;
		}
	}
}
