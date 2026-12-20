//------------------------------------------------------------------
//
//	FILE	  : render.cpp
//
//	PURPOSE	  : The engine side of the render DLL: the RenderStruct,
//              the load and the unload of the render DLL, and the
//              system memory cache of the texture data.
//
//	NOTE	  : Client.exe 0x441970..0x442b19 (24 functions). The
//              survey gives 0x440760..0x442af9 to this file: the
//              start of that range is particlesystem.cpp, polygrid.cpp,
//              predict.cpp and ratetracker.cpp, and 0x442b00 is the
//              last function of this file. The names are from the
//              LithTech 3.x engine (kernel/src/sys/win/render.cpp)
//              where it has the same function; else they are ours.
//
//              In retail, the RenderStruct is 0x108 bytes: the
//              full clear is 0x42 dwords (Client 0x442177), and the
//              handle of the render DLL follows it (Client 0x48c1e0).
//              renderstruct.h has 0x128 bytes; this file does not use
//              the fields after 0x108.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "clientmgr.h"
#include "clientshell_de.h"
#include "clientglob.h"
#include "console.h"
#include "de_objects.h"
#include "filemgr.h"
#include "matrix_ops.h"
#include "../d3d/renderstruct.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// c_util.cpp. Client 0x401da0, 0x402440, 0x402690, 0x402830.
void		cm_SetupError(CClientMgr *pClientMgr, DRESULT theError, ...);
LTObject*	cm_FindObject(CClientMgr *pClientMgr, D_WORD id);
void		cm_MoveObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pPos, BOOL bForce);
void		cm_RotateObject(CClientMgr *pClientMgr, LTObject *pObj, DRotation *pRotation);

// impl_common.cpp. Client 0x427620.
void		ic_GetModelNodeTransform(LTObject *pObj, DDWORD iNode, DVector *pPos, DRotation *pRot);

// client_filemgr.cpp. Client 0x4046d0.
DStream*	cfm_OpenFileIdent(ClientFileMgr *pMgr, ClientFileIdent *pIdent);

// dtxmgr.cpp. Client 0x421460, 0x421780.
struct TextureData;
DRESULT		dtx_Create(DStream *pStream, void *pPaletteTable, TextureData **ppOut, DBOOL bLoadSections);
void		dtx_Destroy(TextureData *pData);

// clientde_impl.cpp. Client 0x40d530, 0x40d7d0.
BOOL		cis_Init(RenderStruct *pStruct);
BOOL		cis_RendererGoingAway();

// dsys_interface.cpp. Client 0x421290.
void*		dsi_GetMainWindow();

// de_smacker.cpp. Client 0x41c870.
void		smk_StopVideo();

// consolecommands.cpp. Client 0x417090.
void		c_CommandHandler(char *pCommand);

// clientde_impl.cpp. Client 0x408c20, 0x408c40.
HCONSOLEVAR	ci_GetConsoleVar(char *pName);
char*		ci_GetVarValueString(HCONSOLEVAR hVar);

// clientmgr.cpp. Client 0x402a70 (an empty function; the linker uses
// one copy for all the empty functions).
void		cm_EmptyMemoryHandler(void *pUser);

// engine_vars.cpp. Client 0x48b21c ("NullRender").
extern int	g_CV_NullRender;

// The palette table of the renderer (names ours). The code is in the
// file before particlesystem.cpp (Client 0x440430..0x440626).
void*		r_CreatePaletteTable();										// Client 0x440430
void		r_DestroyPaletteTable(void *pTable);						// Client 0x440460
void		r_ForEachPalette(void *pTable, void (*fn)(void *pPalette, void *pUser), void *pUser);	// Client 0x4405b0
void		r_RemovePalette(void *pTable, void *pPalette);				// Client 0x440600


// ------------------------------------------------------------------ //
// Structures (to headers at integration).
// ------------------------------------------------------------------ //

struct FileData;

// A texture that the engine shares between its users (c_util.cpp has
// the same class).
class SharedTexture
{
public:
	DDWORD			m_Flags;			// +0x00
	TextureData		*m_pEngineData;		// +0x04 the system memory copy (Client 0x442214)
	void			*m_pRenderData;		// +0x08 (Client 0x442464)
	DLink			m_Link;				// +0x0c
	DDWORD			m_Unknown_0x18[2];	// +0x18
	FileData		*m_pFile;			// +0x20 (Client 0x4422a6)
};

// A texture in memory (dtxmgr.cpp has the same structure).
struct TextureData
{
	DDWORD			m_Unknown00;		// +0x00
	DDWORD			m_Header[9];		// +0x04 DtxHeader (0x24 bytes)
	DLink			m_Link;				// +0x28 in g_SysCache.m_List (Client 0x44221b)
	DDWORD			m_AllocSize;		// +0x34 (Client 0x4422fe)
	void			*m_pPalette;		// +0x38 (Client 0x442ade)
	void			*m_pSections;		// +0x3c
	SharedTexture	*m_pSharedTexture;	// +0x40 (Client 0x442386)
	DDWORD			m_Unknown44;		// +0x44 (Client 0x442333)
};

// The system memory cache of the texture data (the 3.x name).
struct SysCache
{
	DDWORD			m_MaxMem;			// +0x00 (Client 0x442908)
	DDWORD			m_CurMem;			// +0x04
	DList			m_List;				// +0x08 most recently used first
};

// Sets a variable and sets it to a second value at the end of the
// scope (the 3.x engine has this class).
template<class T>
class VarSetter
{
public:
	VarSetter(T *pVar, T inVal, T outVal)
	{
		m_pVar = pVar;
		m_OutVal = outVal;
		*pVar = inVal;
	}

	~VarSetter()
	{
		*m_pVar = m_OutVal;
	}

private:
	T	*m_pVar;
	T	m_OutVal;
};

// Adds a link at the start of the list of the cache (name ours). Retail
// reads the list head again after the store to pLink->m_pNext, which
// dl_AddHead does not do.
extern SysCache g_SysCache;
inline void r_AddToSysCache(DLink *pLink, void *pObj)
{
	pLink->m_pData = pObj;
	pLink->m_pPrev = &g_SysCache.m_List.m_Head;
	pLink->m_pNext = g_SysCache.m_List.m_Head.m_pNext;
	g_SysCache.m_List.m_Head.m_pNext->m_pPrev = pLink;
	pLink->m_pPrev->m_pNext = pLink;
	g_SysCache.m_List.m_nElements++;
}

// The fields of the RenderStruct that this file uses with names of
// their own.
#define RS_INITTED			(g_RenderStruct.m_Data3C)		// +0x3c
#define RS_UNKNOWN58		((void (*)(void*))g_RenderStruct.Unknown58)		// +0x58 (Client 0x44280e)
#define RS_PALETTEUNUSED	((DBOOL (*)(void*))g_RenderStruct.ReleaseTexture)	// +0x64 (Client 0x442aaf)
#define RS_SETMASTERPALETTE	((void (*)(void*))g_RenderStruct.SetMasterTexture)	// +0x68 (Client 0x4426f3)


// ------------------------------------------------------------------ //
// Prototypes.
// ------------------------------------------------------------------ //

TextureData*	r_GetTexture(SharedTexture *pTexture, DDWORD *pnUnloaded);
TextureData*	r_LoadSystemTexture(SharedTexture *pTexture, DDWORD *pnUnloaded);
void			r_UnloadSystemTexture(TextureData *pData);
void			r_FreeTexture(SharedTexture *pTexture);
void*			r_GetTextureData08(void *pTexture);
void*			r_GetTextureData18(void *pTexture);
void*			r_GetTextureData0C(void *pTexture);
void			r_SetTextureData0C(void *pTexture, void *pData);
void			r_RunConsoleString(char *pString);
void			r_ConsolePrint(char *pMsg, ...);
float			ci_GetVarValueFloat(HCONSOLEVAR hVar);
DRESULT			r_TermRender(CClientMgr *pClientMgr, int surfaceHandling);
int				r_MakeSysCacheSpace(CClientMgr *pClientMgr, SysCache *pCache, DDWORD size);
void			r_InitSysCache(SysCache *pCache, DDWORD maxMem);


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

SysCache		g_SysCache;				// Client 0x48bf18
RMode			g_RMode;				// Client 0x48bf30
RenderStruct	g_RenderStruct;			// Client 0x48c0d8
HINSTANCE		g_hRenderDLL;			// Client 0x48c1e0
void			*g_pPaletteTable;		// Client 0x48c1e4

// The table of quat_ConvertFromMatrix. Client 0x4841a4.
#define QX	0
#define QY	1
#define QZ	2
#define QW	3
static int g_QNext[3] = {QY, QZ, QX};


// ------------------------------------------------------------------ //
// Inline functions (to a header at integration). Client.exe expands
// some calls and calls its own copy of quat_ConvertToMatrix (0x442020)
// for the others. The form of the SDK (ltquatbase.cpp: float *pQuat,
// float mat[4][4]) gives the retail code; the DRotation* / DMatrix*
// form of impl_common.cpp moves the zero stores.
// ------------------------------------------------------------------ //

inline void quat_ConvertToMatrix(float *pQuat, float mat[4][4])
{
	float s, xs, ys, zs, wx, wy, wz, xx, xy, xz, yy, yz, zz;

	// get the values for matrix calcuation...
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

	// Fill in matrix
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


inline void quat_ConvertFromMatrix(float *pQuat, float mat[4][4])
{
	float diag, s;
	int i, j, k;

	diag = mat[0][0] + mat[1][1] + mat[2][2] + 1.0f;

	if (diag < 0.00001f)
	{
		i = QX;
		if (mat[QY][QY] > mat[QX][QX])
			i = QY;
		if (mat[QZ][QZ] > mat[i][i])
			i = QZ;

		j = g_QNext[i];
		k = g_QNext[j];

		s = (float)sqrt(mat[i][i] - (mat[j][j] + mat[k][k]) + 1.0f);

		pQuat[i] = s * 0.5f;
		s = 0.5f / s;
		pQuat[QW] = (mat[k][j] - mat[j][k]) * s;
		pQuat[j] = (mat[j][i] + mat[i][j]) * s;
		pQuat[k] = (mat[k][i] + mat[i][k]) * s;
		return;
	}
	else
	{
		s = (float)sqrt(diag);
	}

	pQuat[3] = s * 0.5f;
	s = 0.5f / s;

	pQuat[0] = (mat[2][1] - mat[1][2]) * s;
	pQuat[1] = (mat[0][2] - mat[2][0]) * s;
	pQuat[2] = (mat[1][0] - mat[0][1]) * s;
}


// The three vectors of a rotation (the 3.x name).
inline void gr_GetRotationVectors(DRotation *pRot, DVector *pRight, DVector *pUp, DVector *pForward)
{
	DMatrix mat;

	quat_ConvertToMatrix((float*)pRot, mat.m);

	pRight->x = mat.m[0][0];
	pRight->y = mat.m[1][0];
	pRight->z = mat.m[2][0];

	pUp->x = mat.m[0][1];
	pUp->y = mat.m[1][1];
	pUp->z = mat.m[2][1];

	pForward->x = mat.m[0][2];
	pForward->y = mat.m[1][2];
	pForward->z = mat.m[2][2];
}


// ------------------------------------------------------------------ //
// RenderStruct functions.
// ------------------------------------------------------------------ //

// Client 0x441970. Moves and turns the child of an attachment to its
// parent (on the parent's node if the parent is a model).
LTObject* r_ProcessAttachment(LTObject *pParent, Attachment *pAttachment)
{
	CClientMgr *pClientMgr;
	LTObject *pChild;
	DVector pos, vRight, vUp, vForward;
	DRotation rot, newRot;
	DMatrix mParent, mOffset, mFull;

	pClientMgr = g_ClientGlob.m_pClientMgr;

	pChild = cm_FindObject(pClientMgr, pAttachment->m_nChildID);
	if (pChild)
	{
		if (pParent->m_ObjectType == OT_MODEL && pAttachment->m_iSocket != (DDWORD)-1)
		{
			ic_GetModelNodeTransform(pParent, pAttachment->m_iSocket, &pos, &rot);

			gr_GetRotationVectors(&pParent->m_Rotation, &vRight, &vUp, &vForward);
			VEC_ADDSCALED(pos, pos, vRight, pAttachment->m_OffsetPos.x);
			VEC_ADDSCALED(pos, pos, vUp, pAttachment->m_OffsetPos.y);
			VEC_ADDSCALED(pos, pos, vForward, pAttachment->m_OffsetPos.z);
			cm_MoveObject(pClientMgr, pChild, &pos, FALSE);

			quat_ConvertToMatrix((float*)&rot, mParent.m);
			quat_ConvertToMatrix((float*)&pAttachment->m_OffsetRot, mOffset.m);
			MatMul(&mFull, &mOffset, &mParent);
			quat_ConvertFromMatrix((float*)&newRot, mFull.m);
			cm_RotateObject(pClientMgr, pChild, &newRot);
		}
		else
		{
			VEC_COPY(pos, pParent->m_Pos);

			gr_GetRotationVectors(&pParent->m_Rotation, &vRight, &vUp, &vForward);
			VEC_ADDSCALED(pos, pos, vRight, pAttachment->m_OffsetPos.x);
			VEC_ADDSCALED(pos, pos, vUp, pAttachment->m_OffsetPos.y);
			VEC_ADDSCALED(pos, pos, vForward, pAttachment->m_OffsetPos.z);
			cm_MoveObject(pClientMgr, pChild, &pos, FALSE);

			quat_ConvertToMatrix((float*)&pParent->m_Rotation, mParent.m);
			quat_ConvertToMatrix((float*)&pAttachment->m_OffsetRot, mOffset.m);
			MatMul(&mFull, &mOffset, &mParent);
			quat_ConvertFromMatrix((float*)&newRot, mFull.m);
			cm_RotateObject(pClientMgr, pChild, &newRot);
		}
	}

	return pChild;
}


// ------------------------------------------------------------------ //
// Interface functions.
// ------------------------------------------------------------------ //

// Client 0x442150. For MemoryWatch.
DDWORD GetInternalTextureMemory()
{
	return g_SysCache.m_CurMem;
}


// Client 0x442160. For MemoryWatch.
DDWORD GetRendererTextureMemory()
{
	return g_RenderStruct.m_Data48;
}


// Client 0x442170. Clears the RenderStruct (all of it, or the part
// before the functions of the render DLL) and sets the engine
// functions.
void r_InitRenderStruct(BOOL bFullClear)
{
	if (bFullClear)
		memset(&g_RenderStruct, 0, 0x108);
	else
		memset(&g_RenderStruct, 0, 0xd8);

	g_RenderStruct.GetSharedTexture = (void* (*)(void*))r_ProcessAttachment;
	g_RenderStruct.GetTexture = (void* (*)(void*, DBOOL))r_GetTexture;
	g_RenderStruct.FreeTexture = (void (*)(void*))r_FreeTexture;
	g_RenderStruct.GetTextureData = r_GetTextureData08;
	g_RenderStruct.GetTextureRect = r_GetTextureData18;
	g_RenderStruct.GetTextureRenderData = r_GetTextureData0C;
	g_RenderStruct.SetTextureRenderData = r_SetTextureData0C;
	g_RenderStruct.RunConsoleString = r_RunConsoleString;
	g_RenderStruct.ConsolePrint = r_ConsolePrint;
	g_RenderStruct.GetParameter = (HRENDERVAR (*)(char*))ci_GetConsoleVar;
	g_RenderStruct.GetParameterValueFloat = (float (*)(HRENDERVAR))ci_GetVarValueFloat;
	g_RenderStruct.GetParameterValueString = (char* (*)(HRENDERVAR))ci_GetVarValueString;
	g_RenderStruct.Unused30 = (void (*)())cm_EmptyMemoryHandler;
}


// Client 0x442210. Gets the system memory copy of a texture: it loads
// the texture if it is not in memory. *pnUnloaded is the number of
// textures that the cache unloaded for it.
TextureData* r_GetTexture(SharedTexture *pTexture, DDWORD *pnUnloaded)
{
	TextureData *pData;

	pData = pTexture->m_pEngineData;
	if (pData)
	{
		// Move it to the start of the most recently used list.
		dl_RemoveAt(&g_SysCache.m_List, &pData->m_Link);
		r_AddToSysCache(&pData->m_Link, pData);
		return pData;
	}

	if (!pnUnloaded)
		pnUnloaded = (DDWORD*)&pTexture;

	return r_LoadSystemTexture(pTexture, pnUnloaded);
}


// Client 0x442290. Loads the DTX file of a texture into the cache.
TextureData* r_LoadSystemTexture(SharedTexture *pTexture, DDWORD *pnUnloaded)
{
	CClientMgr *pClientMgr;
	TextureData *pData;
	DStream *pStream;
	DRESULT dResult;

	pClientMgr = g_ClientGlob.m_pClientMgr;
	pData = DNULL;

	if (!pTexture->m_pFile)
		return DNULL;

	pStream = cfm_OpenFileIdent(pClientMgr->m_hFileMgr, (ClientFileIdent*)pTexture->m_pFile);
	if (!pStream)
		return DNULL;

	dResult = dtx_Create(pStream, g_pPaletteTable, &pData, FALSE);
	pStream->Release();
	if (dResult != DE_OK)
		return DNULL;

	*pnUnloaded = r_MakeSysCacheSpace(pClientMgr, &g_SysCache, pData->m_AllocSize);
	if (*pnUnloaded == (DDWORD)-1)
	{
		dtx_Destroy(pData);
		return DNULL;
	}

	pData->m_Unknown44 = 2;

	// Add the new texture to the MRU list.
	r_AddToSysCache(&pData->m_Link, pData);
	g_SysCache.m_CurMem += pData->m_AllocSize;

	pTexture->m_pEngineData = pData;
	pData->m_pSharedTexture = pTexture;
	return pData;
}


// Client 0x4423a0 (name ours). Unloads the least recently used textures
// until size more bytes fit in the cache. Returns the number of
// textures that it unloaded, or -1 if the cache is empty and the size
// does not fit.
int r_MakeSysCacheSpace(CClientMgr *pClientMgr, SysCache *pCache, DDWORD size)
{
	DLink *pHead;
	int nUnloaded;

	nUnloaded = 0;
	pHead = &pCache->m_List.m_Head;
	while (pCache->m_CurMem + size > pCache->m_MaxMem)
	{
		if (pHead->m_pNext == pHead)
			return -1;

		r_UnloadSystemTexture((TextureData*)pHead->m_pPrev->m_pData);
		nUnloaded++;
	}

	return nUnloaded;
}


// Client 0x4423f0.
void r_UnloadSystemTexture(TextureData *pData)
{
	g_SysCache.m_CurMem -= pData->m_AllocSize;
	pData->m_pSharedTexture->m_pEngineData = DNULL;
	dl_RemoveAt(&g_SysCache.m_List, &pData->m_Link);
	dfree(pData);
}


// Client 0x442440.
void r_FreeTexture(SharedTexture *pTexture)
{
	if (pTexture->m_pEngineData)
		r_UnloadSystemTexture(pTexture->m_pEngineData);
}


// Client 0x442460 (name ours). The type of the parameter is not known.
void* r_GetTextureData08(void *pTexture)
{
	return ((void**)pTexture)[2];
}


// Client 0x442470 (name ours).
void* r_GetTextureData18(void *pTexture)
{
	if (pTexture)
		return &((DDWORD*)pTexture)[6];
	else
		return DNULL;
}


// Client 0x442480 (name ours).
void* r_GetTextureData0C(void *pTexture)
{
	if (pTexture)
		return ((void**)pTexture)[3];
	else
		return DNULL;
}


// Client 0x442490 (name ours).
void r_SetTextureData0C(void *pTexture, void *pData)
{
	if (pTexture)
		((void**)pTexture)[3] = pData;
}


// Client 0x4424a0.
void r_RunConsoleString(char *pString)
{
	cc_HandleCommand(&g_ClientConsoleState, pString);
}


// Client 0x4424c0.
void r_ConsolePrint(char *pMsg, ...)
{
	char msg[300];
	va_list marker;

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	con_WhitePrintf(msg);
}


// Client 0x4424f0 (the RenderStruct and ClientDE use it).
float ci_GetVarValueFloat(HCONSOLEVAR hVar)
{
	if (hVar)
		return ((LTCommandVar*)hVar)->floatVal;
	else
		return 0.0f;
}


// Client 0x442510. Loads the render DLL and starts the renderer in a
// mode.
DRESULT r_InitRender(CClientMgr *pClientMgr, RMode *pMode)
{
	RenderStructInit init;
	HWND hWnd;
	char cmd[200];
	void (*pSetup)(RenderStruct *pStruct);

	// Don't get in here recursively.
	if (g_ClientGlob.m_bInitializingRenderer)
		return DE_OK;

	VarSetter<BOOL> setter(&g_ClientGlob.m_bInitializingRenderer, TRUE, FALSE);

	r_TermRender(pClientMgr, 0);

	hWnd = (HWND)dsi_GetMainWindow();
	ShowWindow(hWnd, SW_RESTORE);

	r_InitSysCache(&g_SysCache, 10000000);

	// Setup the init request.
	memset(&init, 0, sizeof(init));
	init.m_hWnd = hWnd;
	memcpy(&init.m_Mode, pMode, sizeof(RMode));

	g_hRenderDLL = LoadLibrary(pMode->m_RenderDLL);
	if (!g_hRenderDLL)
	{
		cm_SetupError(pClientMgr, DE_ERRORLOADINGRENDERDLL, pMode->m_RenderDLL);
		RETURN_ERROR_PARAM(1, r_InitRender, DE_ERRORLOADINGRENDERDLL, pMode->m_RenderDLL);
	}

	pSetup = (void (*)(RenderStruct*))GetProcAddress(g_hRenderDLL, "RenderDLLSetup");
	if (!pSetup)
	{
		FreeLibrary(g_hRenderDLL);
		g_hRenderDLL = DNULL;
		cm_SetupError(pClientMgr, DE_ERRORLOADINGRENDERDLL, pMode->m_RenderDLL);
		RETURN_ERROR_PARAM(1, r_InitRender, DE_ERRORLOADINGRENDERDLL, pMode->m_RenderDLL);
	}

	pSetup(&g_RenderStruct);

	g_RenderStruct.m_Data34 = pMode->m_Width;
	g_RenderStruct.m_Data38 = pMode->m_Height;

	if (g_RenderStruct.Init(&init) != 0)
	{
		FreeLibrary(g_hRenderDLL);
		g_hRenderDLL = DNULL;
		cm_SetupError(pClientMgr, DE_ERRORLOADINGRENDERDLL, pMode->m_RenderDLL);
		RETURN_ERROR_PARAM(1, r_InitRender, DE_ERRORLOADINGRENDERDLL, pMode->m_RenderDLL);
	}

	// Init the console.
	pClientMgr->InitConsole();

	g_pPaletteTable = r_CreatePaletteTable();

	if (pClientMgr->m_Unknown_0x1018 && RS_SETMASTERPALETTE)
		RS_SETMASTERPALETTE((void*)pClientMgr->m_Unknown_0x1018);

	// Restore interface surfaces that were backed up.
	if (!cis_Init(&g_RenderStruct))
	{
		FreeLibrary(g_hRenderDLL);
		g_hRenderDLL = DNULL;
		cm_SetupError(pClientMgr, DE_UNABLETORESTOREVIDEO);
		RETURN_ERROR(1, r_InitRender, DE_UNABLETORESTOREVIDEO);
	}

	RS_INITTED = TRUE;

	// Let the game do a loading screen or something.
	if (pClientMgr->m_pClientShell)
		pClientMgr->m_pClientShell->OnEvent(pClientMgr->m_pClientShell, LTEVENT_RENDERALMOSTINITTED, 0);

	// Bind any open worlds.
	if (!pClientMgr->BindClientShellWorlds())
	{
		RS_INITTED = FALSE;
		FreeLibrary(g_hRenderDLL);
		g_hRenderDLL = DNULL;
		RETURN_ERROR(1, r_InitRender, DE_ERRORBINDINGWORLD);
	}

	SetFocus(hWnd);

	// Bind any open textures.
	pClientMgr->BindSharedTextures();

	RS_UNKNOWN58(pClientMgr->m_Unknown_0x101c);

	// Store this config..
	memcpy(&g_RMode, &init.m_Mode, sizeof(RMode));

	// Set the console variables.
	sprintf(cmd, "carddesc %s", init.m_Mode.m_InternalName);
	c_CommandHandler(cmd);

	sprintf(cmd, "renderdll %s", init.m_Mode.m_RenderDLL);
	c_CommandHandler(cmd);

	sprintf(cmd, "screenwidth %d", init.m_Mode.m_Width);
	c_CommandHandler(cmd);

	sprintf(cmd, "screenheight %d", init.m_Mode.m_Height);
	c_CommandHandler(cmd);

	// The console can load its background now that we're initialized.
	con_LoadBackground();

	// Tell the game the renderer has initialized.
	if (pClientMgr->m_pClientShell)
		pClientMgr->m_pClientShell->OnEvent(pClientMgr->m_pClientShell, LTEVENT_RENDERINIT, 0);

	return DE_OK;
}


// Client 0x4428f0.
void r_InitSysCache(SysCache *pCache, DDWORD maxMem)
{
	dl_InitList(&pCache->m_List);
	pCache->m_CurMem = 0;
	pCache->m_MaxMem = maxMem;
}


// Client 0x442910. Stops the renderer and unloads the render DLL. If
// surfaceHandling is 1 and the backup of the surfaces fails, it is an
// error.
DRESULT r_TermRender(CClientMgr *pClientMgr, int surfaceHandling)
{
	DLink *pCur, *pNext;

	if (RS_INITTED)
	{
		// Tell the game the renderer is going away.
		if (pClientMgr->m_pClientShell)
			pClientMgr->m_pClientShell->OnEvent(pClientMgr->m_pClientShell, LTEVENT_RENDERTERM, 0);

		smk_StopVideo();

		// Notify the client interface system-dependent module..
		if (!cis_RendererGoingAway())
		{
			// If the surface backup failed and we care, give a message.
			if (surfaceHandling == 1)
			{
				cm_SetupError(pClientMgr, DE_UNABLETORESTOREVIDEO);
				RETURN_ERROR(1, r_TermRender, DE_UNABLETORESTOREVIDEO);
			}
		}

		// Unbind everybody from the renderer.
		pClientMgr->TermConsole();
		pClientMgr->UnbindSharedTextures();
		pClientMgr->UnbindClientShellWorlds();

		if (g_hRenderDLL)
		{
			g_RenderStruct.Term();
			FreeLibrary(g_hRenderDLL);
			g_hRenderDLL = DNULL;
		}

		// Get rid of all the loaded textures.
		pCur = g_SysCache.m_List.m_Head.m_pNext;
		while (pCur != &g_SysCache.m_List.m_Head)
		{
			pNext = pCur->m_pNext;
			r_UnloadSystemTexture((TextureData*)pCur->m_pData);
			pCur = pNext;
		}

		if (g_pPaletteTable)
		{
			r_DestroyPaletteTable(g_pPaletteTable);
			g_pPaletteTable = DNULL;
		}

		// Un-clip the cursor.
		if (!g_CV_NullRender)
			ClipCursor(DNULL);

		RS_INITTED = FALSE;
		r_InitRenderStruct(FALSE);
	}

	return DE_OK;
}


// Client 0x442a40.
void r_BindTexture(SharedTexture *pTexture)
{
	pTexture->m_pRenderData = DNULL;
	pTexture->m_pEngineData = DNULL;

	if (RS_INITTED)
		g_RenderStruct.BindTexture(pTexture);
}


// Client 0x442a60.
void r_UnbindTexture(SharedTexture *pTexture)
{
	if (RS_INITTED)
		g_RenderStruct.UnbindTexture(pTexture);

	if (pTexture->m_pEngineData)
	{
		r_UnloadSystemTexture(pTexture->m_pEngineData);
		pTexture->m_pEngineData = DNULL;
	}
}


// Client 0x442aa0 (name ours). If the renderer does not use the palette
// any more, removes it and unloads the textures that use it.
static void r_FreePaletteIfUnused(void *pPalette, void *pUser)
{
	DLink *pCur, *pNext;
	TextureData *pData;

	if (RS_INITTED && RS_PALETTEUNUSED(pPalette))
	{
		r_RemovePalette(g_pPaletteTable, pPalette);

		pCur = g_SysCache.m_List.m_Head.m_pNext;
		while (pCur != &g_SysCache.m_List.m_Head)
		{
			pNext = pCur->m_pNext;
			pData = (TextureData*)pCur->m_pData;
			if (pData->m_pPalette == pPalette)
				r_UnloadSystemTexture(pData);
			pCur = pNext;
		}
	}
}


// Client 0x442b00 (name from clientshell.cpp). Frees the palettes that
// the renderer does not use.
void cm_TagAndFreeSprites(CClientMgr *pClientMgr)
{
	r_ForEachPalette(g_pPaletteTable, r_FreePaletteIfUnused, pClientMgr);
}
