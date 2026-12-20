// drawmodel.cpp -- the model draw dispatch and the model queue.
//
// soft.ren 0x10015d30 .. 0x10015f70: 4 functions, 576 bytes.
//
// The model texture select 0x10015d30 (called from 0x10015de0 at its
// register entry 0x10015d38), the model draw dispatch 0x10015de0 (called
// from 0x1000f770), the model process function of the module table
// (0x10015e90) and the model queue draw 0x10015f10. drawmodel_tri.cpp
// has the triangle draw functions that 0x10015de0 calls.
//
// Evidence: Register entry 0x10015d38 is called from 0x10015de0: this
// object has /Qip. drawmodel_tri.cpp must not have /Qip (retail calls its
// functions with stack arguments, and 0x10015de0 does not inline
// soft_DrawModelSimple). Thus the range is two objects. The names of the
// two files are from d3d.ren (drawmodel.cpp, drawmodel_tri.cpp).
//
// Flags: /Qip.
//
// Related source: d3d.ren drawmodel.cpp
//
// Functions (retail address, size, name, status):
//   0x10015d30   176  soft_SetupModelTexture (register entry 0x10015d38)  identical
//   0x10015de0   176  soft_DrawModelTris                                  identical
//   0x10015e90   128  soft_ProcessModel (module table)                    identical
//   0x10015f10    96  soft_DrawModels                                     identical


// Includes...

#include "common_stuff.h"
#include "fixedarray.h"



// Defined in other files (to headers at integration)

// rast_draw.h (range A) does not compile yet: these are its declarations.

// The 32-byte vertex of the triangles (view space before the projection,
// screen space after it).
struct RastVert
{
	float			x, y, z;			// 0x00
	float			rhw;				// 0x0c
	union
	{
		DWORD		color;				// 0x10
		BYTE		rgba[4];			// 0x10 (b, g, r, a)
	};
	DWORD			specular;			// 0x14
	float			u, v;				// 0x18
};

// The texture coordinates of a vertex.
struct UVPair
{
	float			u, v;
};

// The texture coordinates of the three vertices of a triangle.
struct RastUV
{
	UVPair			m_Verts[3];
};

class CRasterizer
{
public:
	void			SetTexture(void *pTexture);							// 0x1000a230
	void			SetAlpha(BYTE alpha);								// 0x1000a290
	void			DrawTriangle(RastVert **ppVerts, RastUV *pUVs);		// 0x1000a2d0
};

// The engine object (de_objects.h), as this file reads it.
struct LTObject
{
	BYTE			m_Pad00[0x33];
	BYTE			m_ColorA;			// 0x33
	BYTE			m_Pad34[0x128 - 0x34];
};

struct ModelInstance : public LTObject
{
	void			*m_pSkin;			// 0x128 (a texture)
	BYTE			m_Pad12C[0x140 - 0x12c];
	void			*m_pModel;			// 0x140
};


// A model triangle (10 bytes).
struct ModelTri
{
	WORD			m_Indices[3];		// 0x00
	BYTE			m_Pad06[3];
	BYTE			m_iNode;			// 0x09
};

// The model (ModelInstance::m_pModel), as this file reads it.
struct Model
{
	BYTE			m_Pad00[0xa0];
	DWORD			m_nTris;			// 0xa0
	ModelTri		*m_Tris;			// 0xa4
	UVPair			*m_UVs;				// 0xa8 (3 for each triangle)
	BYTE			m_PadAC[0xc0 - 0xac];
	float			m_MipmapOffset;		// 0xc0
};

// A mipmap description (12 bytes) of the texture data.
struct TextureMip
{
	int				m_Width;
	int				m_Height;
	BYTE			*m_pData;
};

struct TextureData
{
	BYTE			m_Pad00[0x14];
	TextureMip		m_Mipmaps[4];		// 0x14
};

// The texture that soft_texture.cpp selected (.data 0x10037b20).
struct SoftTexture
{
	TextureData		*m_pData;			// 0x00
	DWORD			m_iMipmap;			// 0x04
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

// The view state (common_draw.cpp), as this file reads it.
struct ViewParams
{
	BYTE			m_Pad000[0x88];
	float			m_NearZ;					// +0x088
	float			m_FarZ;						// +0x08c
	float			m_FarZ2;					// +0x090
	BYTE			m_Pad094[0x15c - 0x94];
	float			m_DeviceTimesProjection[4][4];	// +0x15c
	BYTE			m_Pad19C[0x21c - 0x19c];
	float			m_fProjX;					// +0x21c
	float			m_fProjXZ;					// +0x220
	float			m_fProjY;					// +0x224
	float			m_fProjYZ;					// +0x228
	float			m_fProjZ;					// +0x22c
	float			m_fProjZW;					// +0x230
};

struct ClipVert;

extern StructBank		g_ObjectLinkBank;			// 0x1003b978
extern DLink			g_OpaqueModels;				// 0x1003cfd0 (soft_model.cpp)
extern float			g_fModelDist;				// 0x1003cfec (soft_model.cpp)
extern long				g_iModelLOD;				// 0x1003cff0 (soft_model.cpp)
extern ModelInstance	*g_pInstance;				// 0x1003cff8 (soft_model.cpp)
extern Model			*g_pModel;					// 0x1003cffc (soft_model.cpp)
extern RastVert			**g_ppModelVerts;			// 0x1003cf54 (soft_model.cpp)
extern void				*g_pModelTriBuf;			// 0x1003cf84 (soft_model.cpp: a visible flag for each node)
extern ModelHookData	g_ModelHookData;			// 0x10037970 (soft_model.cpp)
#include "soft_context.h"

#include "common_draw.h"

#include "soft_texture.h"
extern CRasterizer		g_Rasterizer;				// 0x1005be20 (soft_frame.cpp)

float	soft_MatVMul_H(_CVector<float> *pDest, DMatrix *pMat, _CVector<float> *pSrc);	// 0x10014700 (soft_context.cpp): returns the rhw
void	soft_DrawModel(ModelInstance *pInstance);	// 0x10010c60 (soft_model.cpp: the model queue)



// Functions...

void	soft_DrawModelZBias(DWORD texInfo, DWORD flags);		// 0x10015f70
void	soft_DrawModelClipped(DWORD texInfo, DWORD flags);	// 0x10018130
void	soft_DrawModelSimple(DWORD texInfo, DWORD flags);	// 0x10019830
int		soft_ClipTriangle(DWORD flags, DWORD *pOutFlags, RastVert *pV0, RastVert *pV1, RastVert *pV2);	// 0x10017db0


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_SetupModelTexture   [0x10015d30]
//
//	PURPOSE:	Selects the skin of the model and its mipmap by the
//				distance. pInfo is not used.
// ----------------------------------------------------------------------- //

void soft_SetupModelTexture(float dist, DWORD *pInfo)
{
	void *pSkin;
	DWORD iMipmap;

	pSkin = g_pInstance->m_pSkin;
	if(pSkin && g_CV_TextureModels && (g_ModelHookData.m_Flags & 1))
	{
		dist += g_pModel->m_MipmapOffset;

		if(dist > g_CV_ModelDist3)
			iMipmap = 3;
		else if(dist > g_CV_ModelDist2)
			iMipmap = 2;
		else if(dist > g_CV_ModelDist1)
			iMipmap = 1;
		else
			iMipmap = 0;

		soft_SetTexture(pSkin, 4, iMipmap);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawModelTris   [0x10015de0]
//
//	PURPOSE:	Draws the triangles of the current model (soft_model.cpp
//				sets it up). pMat (the transform of the
//				model) is not used.
// ----------------------------------------------------------------------- //

void soft_DrawModelTris(DMatrix *pMat)
{
	DWORD texInfo;

	texInfo = 0;
	soft_SetupModelTexture(g_fModelDist, &texInfo);

	g_bOddFrame = !g_bOddFrame;

	if(g_ModelHookData.m_ObjectFlags & 0x40)
		soft_DrawModelZBias(texInfo, 0);
	else if(g_ClipFlags & 0x3f)
		soft_DrawModelClipped(texInfo, 0);
	else
		soft_DrawModelSimple(texInfo, 0);

	if(g_ModelHookData.m_ObjectFlags & 0x40)
		g_ViewParams.m_NearZ = 7.0f;
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_ProcessModel   [0x10015e90] (module table)
//
//	PURPOSE:	Puts a visible model in the model queue.
// ----------------------------------------------------------------------- //

void soft_ProcessModel(LTObject *pObject)
{
	ObjectLink *pLink;

	if(g_CV_DrawModels && ((ModelInstance*)pObject)->m_pModel)
	{
		pLink = (ObjectLink*)sb_Allocate(&g_ObjectLinkBank);
		pLink->m_pObject = pObject;
		pLink->m_Link.m_pData = pLink;
		dl_Insert(&g_OpaqueModels, &pLink->m_Link);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawModels   [0x10015f10]
// ----------------------------------------------------------------------- //

void soft_DrawModels()
{
	DLink *pCur, *pNext;
	ObjectLink *pLink;

	pCur = g_OpaqueModels.m_pNext;
	while(pCur != &g_OpaqueModels)
	{
		pLink = (ObjectLink*)pCur->m_pData;
		pNext = pCur->m_pNext;
		soft_DrawModel((ModelInstance*)pLink->m_pObject);
		sb_Free(&g_ObjectLinkBank, pLink);
		pCur = pNext;
	}

	dl_TieOff(&g_OpaqueModels);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CFixedArray<RastVert, 3>::CFixedArray (COMDAT; ICF)
//
//	drawmodel_tri.cpp calls it (two calls). That file must not see the
//	definition: icl then puts it inline. The linker folds it into
//	0x10005e50 (drawsky.cpp).
// ----------------------------------------------------------------------- //

FIXEDARRAY_DEFINE_CTOR()

template class CFixedArray<RastVert, 3>;	// drawmodel_tri.cpp
