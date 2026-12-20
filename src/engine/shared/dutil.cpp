// dutil.cpp -- utility functions (src/engine/SPLIT.md, package P5).
// Client.exe 0x421820..0x421e43 (16 functions), server.dll 0x1000ada6..0x1000ade6 (1 function).
//
// The server has only str_UpperCompare. The rest is the client code of
// the built-in surface effects ("Pan", "Rotate", "Warble"): the client
// shell sets them on a surface with SurfaceData. The 3.x name of the
// file is kernel/src/sys/win/dutil.cpp (du_UpperStrcmp is there). The
// shape of the surface effects is the same as in No One Lives Forever
// (lithtech/clientdsi.cpp).

// Includes....
#include "bdefs.h"

#ifdef LT_CLIENT_BUILD
	#include "clientmgr.h"
	#include "client_de.h"
	#include "matrix_ops.h"
#endif


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration).
// ------------------------------------------------------------------ //

#ifdef LT_CLIENT_BUILD
	void*	dalloc_z(unsigned long size);				// Client 0x41b880 (de_memory.cpp)
	DBOOL	ci_GetSurfaceBounds(SurfaceData *pSurface, DVector *pMin, DVector *pMax);	// Client 0x4064d0 (clientde_impl.cpp)
	DRESULT	cm_AddSurfaceEffect(CClientMgr *pClientMgr, SurfaceEffectDesc *pDesc);		// Client 0x401d20 (c_util.cpp)
#endif


// ------------------------------------------------------------------ //
// String functions.
// ------------------------------------------------------------------ //

// Gives the upper case of a character (the 3.x du_Toupper).
inline char du_Toupper(const char theChar)
{
	if(theChar >= 'a' && theChar <= 'z')
		return 'A' + (theChar - 'a');
	else
		return theChar;
}


// Client 0x421820, server 0x1000ada6. Compares two strings and ignores the
// case. Returns TRUE if they are the same. The 3.x name is du_UpperStrcmp.
BOOL str_UpperCompare(char *pInputString1, char *pInputString2)
{
	for(;;)
	{
		if(du_Toupper(*pInputString1) != du_Toupper(*pInputString2))
			return FALSE;

		if(*pInputString1 == 0)
			return TRUE;

		++pInputString1;
		++pInputString2;
	}

	return FALSE;
}


#ifdef LT_CLIENT_BUILD

// ------------------------------------------------------------------ //
// The built-in surface effects.
// ------------------------------------------------------------------ //

// The data of one surface effect on one surface. 0x40 bytes (Client
// 0x4218c6: dalloc_z(0x40)). Names ours.
struct SurfaceEffectData
{
	DVector		m_O;			// +0x00 The original O of the surface.
	DVector		m_P;			// +0x0c The original P of the surface.
	DVector		m_Q;			// +0x18 The original Q of the surface.
	DVector		m_Axis;			// +0x24 The rotation axis (Rotate).
	float		m_Rate1;		// +0x30
	float		m_Rate2;		// +0x34
	float		m_Value1;		// +0x38
	float		m_Value2;		// +0x3c
};

// An effect in the list of the client manager (c_util.cpp gives the full
// structure). Only m_pNext is used here.
struct SurfaceEffect
{
	void			*m_Fns[3];	// +0x00
	SurfaceEffect	*m_pNext;	// +0x0c
};


static SurfaceEffectData* du_AllocEffectData(SurfaceData *pSurface, int bParseOrigin, int argc, char **argv);
static void du_FreeEffectData(void *pData);


// Client 0x421870. "Pan" InitEffect: the arguments are the two speeds.
static void* du_PanInit(SurfaceData *pSurface, int argc, char **argv)
{
	SurfaceEffectData *pData;

	pData = du_AllocEffectData(pSurface, 0, argc, argv);
	if(pData)
	{
		if(argc >= 1)
			pData->m_Rate1 = (float)atof(argv[0]);

		if(argc >= 2)
			pData->m_Rate2 = (float)atof(argv[1]);
	}

	return pData;
}


// Client 0x4218c0. Allocates the data of an effect. If bParseOrigin is
// set, argv[0] moves the origin of the surface to its bounds: "C..." puts
// it at the center, else each letter selects the low ('B') or the high
// side for one axis.
static SurfaceEffectData* du_AllocEffectData(SurfaceData *pSurface, int bParseOrigin, int argc, char **argv)
{
	SurfaceEffectData *pData;
	DVector min, max;

	pData = (SurfaceEffectData*)dalloc_z(sizeof(SurfaceEffectData));

	VEC_COPY(pData->m_P, pSurface->P);
	VEC_COPY(pData->m_Q, pSurface->Q);
	VEC_INIT(pData->m_Axis);

	if(bParseOrigin && argc > 0 && ci_GetSurfaceBounds(pSurface, &min, &max))
	{
		if(toupper(argv[0][0]) == 'C')
		{
			VEC_LERP(pSurface->O, min, max, 0.5f);
		}
		else
		{
			pSurface->O.x = (toupper(argv[0][0]) == 'B') ? min.x : max.x;
			pSurface->O.y = (toupper(argv[0][1]) == 'B') ? min.y : max.y;
			pSurface->O.z = (toupper(argv[0][2]) == 'B') ? min.z : max.z;
		}
	}

	VEC_COPY(pData->m_O, pSurface->O);
	return pData;
}


// Client 0x421a10. "Pan" UpdateEffect: moves the origin along P and Q.
static int du_PanUpdate(SurfaceData *pSurface, void *pVoid)
{
	SurfaceEffectData *pData = (SurfaceEffectData*)pVoid;
	DVector temp;

	pData->m_Value1 += g_pClientMgr->m_FrameTime * pData->m_Rate1;
	pData->m_Value2 += g_pClientMgr->m_FrameTime * pData->m_Rate2;

	VEC_MULSCALAR(pSurface->O, pSurface->P, pData->m_Value1);
	VEC_MULSCALAR(temp, pSurface->Q, pData->m_Value2);
	VEC_ADD(pSurface->O, pSurface->O, temp);
	VEC_ADD(pSurface->O, pSurface->O, pData->m_O);

	return 1;
}


// Client 0x421ac0. "Pan" TermEffect.
static void du_PanTerm(void *pData)
{
	du_FreeEffectData(pData);
}


// Client 0x421ad0.
static void du_FreeEffectData(void *pData)
{
	if(pData)
		dfree(pData);
}


// Client 0x421ae0. "Rotate" InitEffect: argv[0] is the origin, argv[1] the
// speed (radians a second). The axis is P x Q.
static void* du_RotateInit(SurfaceData *pSurface, int argc, char **argv)
{
	SurfaceEffectData *pData;

	pData = du_AllocEffectData(pSurface, 1, argc, argv);
	if(pData)
	{
		if(argc >= 2)
			pData->m_Rate1 = (float)atof(argv[1]);

		VEC_CROSS(pData->m_Axis, pSurface->P, pSurface->Q);
	}

	return pData;
}


// Client 0x421b60. "Rotate" UpdateEffect: rotates P and Q around the axis.
static int du_RotateUpdate(SurfaceData *pSurface, void *pVoid)
{
	SurfaceEffectData *pData = (SurfaceEffectData*)pVoid;
	DMatrix mat;

	pData->m_Rate2 += g_pClientMgr->m_FrameTime * pData->m_Rate1;

	Mat_SetupRot(&mat, &pData->m_Axis, pData->m_Rate2);
	MatVMul_3x3(&pSurface->P, &mat, &pData->m_P);
	MatVMul_3x3(&pSurface->Q, &mat, &pData->m_Q);

	return 1;
}


// Client 0x421ce0. "Rotate" TermEffect.
static void du_RotateTerm(void *pData)
{
	du_FreeEffectData(pData);
}


// Client 0x421cf0. "Warble" InitEffect: argv[0] is the origin, argv[1] and
// argv[2] the two speeds.
static void* du_WarbleInit(SurfaceData *pSurface, int argc, char **argv)
{
	SurfaceEffectData *pData;

	pData = du_AllocEffectData(pSurface, 1, argc, argv);
	if(pData)
	{
		if(argc >= 2)
			pData->m_Rate1 = (float)atof(argv[1]);

		if(argc >= 3)
			pData->m_Rate2 = (float)atof(argv[2]);

		pData->m_Value2 = 0.5f;
	}

	return pData;
}


// Client 0x421d50. "Warble" UpdateEffect: scales P and Q.
static int du_WarbleUpdate(SurfaceData *pSurface, void *pVoid)
{
	SurfaceEffectData *pData = (SurfaceEffectData*)pVoid;
	float scaleP, scaleQ;

	pData->m_Value1 += g_pClientMgr->m_FrameTime * pData->m_Rate1;
	pData->m_Value2 += g_pClientMgr->m_FrameTime * pData->m_Rate2;

	scaleP = (float)cos(pData->m_Value1) + 1.2f;
	scaleQ = (float)sin(pData->m_Value2) + 1.3f;

	VEC_MULSCALAR(pSurface->P, pData->m_P, scaleP);
	VEC_MULSCALAR(pSurface->Q, pData->m_Q, scaleQ);

	return 1;
}


// Client 0x421de0. "Warble" TermEffect.
static void du_WarbleTerm(void *pData)
{
	du_FreeEffectData(pData);
}


// Client 0x4826f0.
static SurfaceEffectDesc g_SurfaceEffects[] =
{
	{"Pan", du_PanInit, du_PanUpdate, du_PanTerm},
	{"Rotate", du_RotateInit, du_RotateUpdate, du_RotateTerm},
	{"Warble", du_WarbleInit, du_WarbleUpdate, du_WarbleTerm}
};

#define NUM_SURFACEEFFECTS (sizeof(g_SurfaceEffects) / sizeof(g_SurfaceEffects[0]))


// Client 0x421df0. Adds the built-in surface effects to the client
// manager (dsi_InitClientShellDE calls it).
void du_AddSurfaceEffects(CClientMgr *pClientMgr)
{
	int i;

	for(i=0; i < NUM_SURFACEEFFECTS; i++)
	{
		cm_AddSurfaceEffect(pClientMgr, &g_SurfaceEffects[i]);
	}
}


// Client 0x421e20. Frees the surface effect list of the client manager
// (DestroyClientMgr calls it at Client 0x40f02f).
void du_FreeSurfaceEffects(CClientMgr *pClientMgr)
{
	SurfaceEffect *pCur, *pNext;

	pCur = (SurfaceEffect*)pClientMgr->m_Unknown_0xd28;
	while(pCur)
	{
		pNext = pCur->m_pNext;
		dfree(pCur);
		pCur = pNext;
	}
}

#endif	// LT_CLIENT_BUILD
