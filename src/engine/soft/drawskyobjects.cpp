// drawskyobjects.cpp -- the sky box and the sky objects.
//
// soft.ren 0x1001d770 .. 0x1001dbf0: 2 functions, 1152 bytes.
//
// The sky box draw 0x1001d770 (six textured faces around the sky view
// position) and the sky object pass 0x1001da90 (called from DrawSky
// 0x100072c0). When the sky box has its six polygons and one of its six
// textures, 0x1001da90 draws the sky box. If not, it walks the BSP of each
// visible sky world model.
//
// Evidence: .data 0x10037ab0 (the axis table) is used only here. The pool
// .data1 0x100641f4 .. 0x1006420b is continuous. The size of 0x1001da90
// is near that of d3d.ren d3d_skyobjects.cpp d3d_DrawSkyObjects.
//
// Related source: d3d.ren d3d_skyobjects.cpp
//
// Functions (retail address, size, name):
//   0x1001d770   800  soft_DrawSkyBox
//   0x1001da90   352  soft_DrawSkyObjects


// Includes...

#include "common_stuff.h"


// Defined in other files (to headers at integration)

// The engine's world (de_world.h), as this file reads it.
struct Vertex
{
	DVector			m_Vec;				// +0x00
	DWORD			m_Unknown0C;		// +0x0c
};

struct SPolyVertex
{
	Vertex			*m_Vertex;			// +0x00
	float			m_U;				// +0x04
	float			m_V;				// +0x08
	BYTE			m_Pad0C[0x18 - 0x0c];
};

struct WorldPoly
{
	BYTE			m_Pad00[0x44];
	SPolyVertex		m_Vertices[4];		// +0x44
};

// A surface of the world (0x5c bytes).
struct Surface
{
	BYTE			m_Pad00[0x48];
	void			*m_pTexture;		// +0x48 (the engine's SharedTexture)
	BYTE			m_Pad4C[0x5c - 0x4c];
};

struct Node
{
	DWORD			m_Flags;			// +0x00 (NF_IN, NF_OUT)
	WorldPoly		*m_pPoly;			// +0x04
	DPlane			*m_pPlane;			// +0x08
	BYTE			m_Pad0C[0x2c - 0x0c];
	Node			*m_Sides[2];		// +0x2c
};

struct WorldBsp
{
	BYTE			m_Pad00[0x44];
	Node			*m_RootNode;		// +0x44
	BYTE			m_Pad48[0x50 - 0x48];
	DWORD			m_nPolies;			// +0x50
};

struct WorldData
{
	WorldBsp		*m_pOriginalBsp;	// +0x00
};

// The engine object (de_objects.h), as this file reads it.
struct LTObject
{
	BYTE			m_Pad00[0x28];
	DWORD			m_Flags;			// +0x28
	BYTE			m_Pad2C[0x6e - 0x2c];
	char			m_ObjectType;		// +0x6e
	BYTE			m_Pad6F[0x128 - 0x6f];
	WorldData		*m_pWorldData;		// +0x128 (OT_WORLDMODEL)
};

// The scene description of the engine, as this file reads it.
struct SceneDesc
{
	BYTE			m_Pad00[0xa0];
	LTObject		**m_SkyObjects;		// +0xa0
	long			m_nSkyObjects;		// +0xa4
};

// The world object of the scene (common_draw.cpp WorldObj): its sky box
// (six polygons, their surfaces and planes).
struct WorldObj
{
	BYTE			m_Pad00[0x10];
	WorldPoly		*m_Polies[6];		// +0x10
	Surface			m_Surfaces[6];		// +0x28
	DPlane			m_Planes[6];		// +0x250
};

// The view state (common_draw.cpp). Only the position is used here.
struct ViewParams
{
	BYTE			m_Pad000[0x3b4];
	DVector			m_Pos;				// +0x3b4
};

// A mipmap description (12 bytes) of the texture data.
struct TextureMip
{
	DWORD			m_Width;
	DWORD			m_Height;
	BYTE			*m_pData;
};

struct TextureData
{
	BYTE			m_Pad00[0x14];
	TextureMip		m_Mipmaps[4];		// +0x14
};

// The texture that soft_texture.cpp selected (.data 0x10037b20).
struct SoftTexture
{
	TextureData		*m_pData;			// +0x00
	DWORD			m_iMipmap;			// +0x04
};

// The edge table of tagnodes.cpp (one object, soft_frame.cpp has the
// pointer).
class CEdgeTable
{
public:
	BOOL			AddPoly(WorldPoly *pPoly, ViewParams *pParams, DWORD bGradients);	// 0x100114a0 (tagnodes.cpp)
};

// The six textures of the sky box (soft_context.cpp).
struct SkyTextures
{
	void			*m_pTextures[6];
};

#include "common_draw.h"
extern ViewParams	g_SkyViewParams;			// 0x1003bc10 (drawsky.cpp)
#include "soft_context.h"
#include "soft_texture.h"
extern CEdgeTable	*g_pEdgeTable;				// 0x1005be78 (soft_frame.cpp)



// Defines...

#define NF_IN				1
#define NF_OUT				2

#define OT_WORLDMODEL		2

#define SKYBOX_SIZE			50.0f
#define SKY_NODESTACK_SIZE	500

// Puts vertex k of the face on the plane of the face, at the offsets a and
// b on the two other axes.
#define SET_SKYVERT(k, a, b) \
	pVert = (float*)&pPoly->m_Vertices[k].m_Vertex->m_Vec; \
	pVert[iAxis] = ((float*)&vPos)[iAxis] + fOffset; \
	pVert[g_OtherAxes[iAxis][0]] = ((float*)&vPos)[g_OtherAxes[iAxis][0]] + (a); \
	pVert[g_OtherAxes[iAxis][1]] = ((float*)&vPos)[g_OtherAxes[iAxis][1]] + (b)


// Globals...

// The two other axes of each axis (.data 0x10037ab0).
int g_OtherAxes[3][2] =
{
	{1, 2},
	{0, 2},
	{1, 0}
};


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawSkyBox   [0x1001d770]
//
//	PURPOSE:	Puts the six faces of the sky box around the sky view
//				position and draws each face that has a texture. Face i is
//				on the axis i/2; an odd face is on the negative side.
//
// NEAR: the same size (800 bytes). At the start of the face, retail puts
// the sky box pointer in edx and the bReverse address in eax (ours: the
// other registers). For face 3, retail stores U of vertex 3 before U of
// vertex 0; ours stores them in the opposite order for all the statement
// orders that we tried. The statement order here gives the retail order
// of the zero stores.
// ----------------------------------------------------------------------- //

void soft_DrawSkyBox()
{
	int bReverse[6] = {1, 0, 0, 1, 0, 1};
	WorldObj *pBox;
	WorldPoly *pPoly;
	DVector vPos;
	float *pVert;
	float fSign, fOffset, fWidth, fHeight;
	int i, iAxis;

	pBox = g_pMainWorld;
	vPos = g_SkyViewParams.m_Pos;

	for(i=0; i < 6; i++)
	{
		fSign = (i & 1) ? -1.0f : 1.0f;
		iAxis = i >> 1;

		if(!g_SkyTextures.m_pTextures[i])
			continue;

		if(!soft_SetTexture(g_SkyTextures.m_pTextures[i], 0, 0))
			continue;

		pBox->m_Surfaces[i].m_pTexture = g_SkyTextures.m_pTextures[i];

		// RETAIL BUG: the plane distance always uses x of the position,
		// not the axis of the face.
#ifdef LITHTECH_MODERN
		pBox->m_Planes[i].m_Dist = (&vPos.x)[iAxis] - fSign * SKYBOX_SIZE;
#else
		pBox->m_Planes[i].m_Dist = vPos.x - fSign * SKYBOX_SIZE;
#endif

		pPoly = pBox->m_Polies[i];
		fOffset = fSign * -SKYBOX_SIZE;

		if(bReverse[i])
		{
			SET_SKYVERT(0, SKYBOX_SIZE, SKYBOX_SIZE);
			SET_SKYVERT(1, -SKYBOX_SIZE, SKYBOX_SIZE);
			SET_SKYVERT(2, -SKYBOX_SIZE, -SKYBOX_SIZE);
			SET_SKYVERT(3, SKYBOX_SIZE, -SKYBOX_SIZE);
		}
		else
		{
			SET_SKYVERT(3, SKYBOX_SIZE, SKYBOX_SIZE);
			SET_SKYVERT(2, -SKYBOX_SIZE, SKYBOX_SIZE);
			SET_SKYVERT(1, -SKYBOX_SIZE, -SKYBOX_SIZE);
			SET_SKYVERT(0, SKYBOX_SIZE, -SKYBOX_SIZE);
		}

		// The texture coordinates: the size of the texture.
		fWidth = (float)g_pCurTexture->m_pData->m_Mipmaps[0].m_Width;
		fHeight = (float)g_pCurTexture->m_pData->m_Mipmaps[0].m_Height;

		pPoly->m_Vertices[0].m_U = fWidth;
		pPoly->m_Vertices[0].m_V = 0.0f;
		pPoly->m_Vertices[1].m_U = fWidth;
		pPoly->m_Vertices[1].m_V = fHeight;
		pPoly->m_Vertices[2].m_U = 0.0f;
		pPoly->m_Vertices[2].m_V = fHeight;
		pPoly->m_Vertices[3].m_U = 0.0f;
		pPoly->m_Vertices[3].m_V = 0.0f;

		if(i == 3)
		{
			pPoly->m_Vertices[3].m_U = fWidth;
			pPoly->m_Vertices[0].m_U = fWidth;
			pPoly->m_Vertices[3].m_V = 0.0f;
			pPoly->m_Vertices[1].m_U = 0.0f;
			pPoly->m_Vertices[2].m_V = 0.0f;
			pPoly->m_Vertices[2].m_U = 0.0f;
			pPoly->m_Vertices[0].m_V = fHeight;
			pPoly->m_Vertices[1].m_V = fHeight;
		}

		g_pEdgeTable->AddPoly(pBox->m_Polies[i], &g_SkyViewParams, 0);
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_DrawSkyObjects   [0x1001da90]
//
//	PURPOSE:	Draws the sky box if it has its six polygons and a texture.
//				If not, walks the BSP of each visible sky world model.
//
//	RETAIL BUG: the walk draws nothing (the software renderer does not draw
//	the sky world models).
//
// NEAR: the same size and instructions (352 bytes). One jump is
// different: when there are no sky objects, retail jumps to the epilogue
// after the loop; ours jumps to the epilogue after the soft_DrawSkyBox
// call (the same code). The for loop gives a long jl and a short jmp
// (7 different instructions); this do-while form gives the retail
// branches. Tried: int iObj, while(--iObj >= 0), if-do, goto to a label
// at the end, the sky box call at the end through a goto, else-goto.
// ----------------------------------------------------------------------- //

void soft_DrawSkyObjects()
{
	Node *stack[SKY_NODESTACK_SIZE], **pStack;
	Node *pNode;
	LTObject *pObj;
	WorldBsp *pBsp;
	int i, nNoTexture;
	long iObj;
	BOOL bFront;

	if(g_pMainWorld)
	{
		nNoTexture = 0;
		for(i=0; i < 6; i++)
		{
			if(!g_pMainWorld->m_Polies[i])
				goto DrawObjects;

			if(!g_SkyTextures.m_pTextures[i])
				nNoTexture++;
		}

		if(nNoTexture != 6)
		{
			soft_DrawSkyBox();
			return;
		}
	}

DrawObjects:;
	iObj = g_pSceneDesc->m_nSkyObjects - 1;
	if(iObj < 0)
		return;

	do
	{
		pObj = g_pSceneDesc->m_SkyObjects[iObj];
		if(!(pObj->m_Flags & FLAG_VISIBLE))
			continue;

		if(pObj->m_ObjectType != OT_WORLDMODEL)
			continue;

		pBsp = pObj->m_pWorldData->m_pOriginalBsp;
		if(pBsp->m_nPolies > 0)
		{
			pStack = stack;
			pNode = pBsp->m_RootNode;
			for(;;)
			{
				if(pNode->m_Flags & (NF_IN|NF_OUT))
				{
					if(pStack == stack)
						break;

					pNode = *--pStack;
					continue;
				}

				bFront = DIST_TO_PLANE(g_SkyViewParams.m_Pos, *pNode->m_pPlane) > 0.0f;
				*pStack++ = pNode->m_Sides[!bFront];
				pNode = pNode->m_Sides[bFront];
			}
		}
	}
	while(--iObj >= 0);
}
