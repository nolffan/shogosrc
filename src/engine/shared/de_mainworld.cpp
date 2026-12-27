//------------------------------------------------------------------
//
//	FILE	  : de_mainworld.cpp
//
//	PURPOSE	  : The main world: it loads the world file (the world
//              BSP, the world model BSPs, the static lights and the
//              light grids), makes the object tree of the BSP, moves
//              the world models and deletes the world.
//
//	CREATED	  : Client.exe 0x418920..0x41b6dc, server.dll
//              0x10005b56..0x10007dc3. The last function
//              (w_FindPortal, Client 0x41b670, server 0x10007d84) is
//              in the survey's de_memory.cpp range.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (world/src/de_mainworld.cpp, world_shared_bsp.cpp)
//              where 3.x has the same function. Other names are ours.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "de_objects.h"
#include "de_world.h"
#include "serverobj_de.h"


// Defined in other files (to headers at integration)

	// counter.cpp. Client 0x4170b0.., server 0x100047b5..
	class Counter
	{
	public:
						Counter(unsigned long startMode=0);	// Client 0x4170d0, server 0x100047b5
		unsigned long	m_Data[2];
	};

	void			cnt_StartCounter(Counter &cCounter);	// Client 0x4171a0, server 0x10004847
	unsigned long	cnt_EndCounter(Counter &cCounter);		// Client 0x4171b0, server 0x10004850

	// de_memory.cpp. dalloc, then memset 0.
	void*	dalloc_z(unsigned long size);					// Client 0x41b880, server 0x10007ea5

	// concommand.cpp: the console line parser.
	int		cp_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs);	// Client 0x415010, server 0x1000469d

	// dutil.cpp (Client) / filetransfer.cpp's range (server). Not
	// zero if the two strings are the same, without case (name ours).
	BOOL	str_UpperCompare(char *pStr1, char *pStr2);		// Client 0x421820, server 0x1000ada6

	// parse_world_info.cpp: w_GetAmbientLight (de_world.h).

	// The "LightTableRes" engine variable (console.cpp's data).
	extern float g_LightTableRes;							// Client 0x482768, server 0x10046c48


// ------------------------------------------------------------------ //
// Definitions.
// ------------------------------------------------------------------ //

// The version of the world file.
#define WORLD_VERSION			56

// The light table and the light grid go this far out of the world box.
#define LIGHTTABLE_BORDER		300.0f

// The size of a cell of the light grid (MainWorld::m_LightGrid).
#define LIGHTGRID_CELLSIZE		400.0f

// The box of each BSP is this much bigger than the box in the file.
#define BSP_BOX_EXPAND			100.0f

// A plane normal component above this makes the plane an axis plane.
#define PLANE_EP				0.99999f

// The plane types (Node::m_PlaneType).
#define PLANE_POSX				0
#define PLANE_NEGX				1
#define PLANE_POSY				2
#define PLANE_NEGY				3
#define PLANE_POSZ				4
#define PLANE_NEGZ				5
#define PLANE_GENERIC			6

// The surface flag of a surface with a light map (Client 0x41b1d1).
#define SURF_LIGHTMAP			0x80

// The fields that de_world.h does not name (the retail code proves
// them).
#define LEAF_CENTER(pLeaf)		(*(DVector*)&(pLeaf)->m_Unknown_0x0[0])		// server 0x10006d1a
#define LEAF_RADIUS(pLeaf)		(*(float*)&(pLeaf)->m_Unknown_0x0[0xc])		// server 0x10006e40
#define POLY_CENTER(pPoly)		((pPoly)->m_Center)
#define POLY_NEXTINSURFACE(pPoly)	(*(D_WORD*)&(pPoly)->m_Unknown_0x14[0x24])		// +0x38 (server 0x10006f82)
#define POLY_LMPLANEPOINT(pPoly)	(*(DVector*)&(pPoly)->m_Unknown_0x14[0xc])		// +0x20 (Client 0x41b16d)
#define POLY_LMDATA(pPoly)		(*(DBYTE**)&(pPoly)->m_Unknown_0x14[0x20])		// +0x34 (Client 0x41b21b)
#define SURF_FIRSTPOLY(pSurf)	(*(D_WORD*)&(pSurf)->m_Unknown_0x58[0])		// +0x58 (server 0x10006f5c)
#define VERT_TEXCOORDS(pVert)	((float*)&(pVert)->m_Unknown_0x4[0])		// +0x04, +0x08 (server 0x10007d61)
#define BSP_DATAPOS(pBsp)		((pBsp)->m_Unknown_0x4)						// the file position of the light map data
#define BSP_LMDATA(pBsp)		(*(DBYTE**)&(pBsp)->m_Unknown_0x128[0])		// +0x128 (Client 0x41b1a0)
#define BSP_LMUNKNOWN(pBsp)		(*(DDWORD*)&(pBsp)->m_Unknown_0x114[0])		// +0x114 (Client 0x41b157)
#define BSP_HASLIGHTMAPS(pBsp)	(*(DDWORD*)&(pBsp)->m_Unknown_0x114[4])		// +0x118 (Client 0x41b1b4)
#define WORLD_LIGHTGRID(pWorld)	((LightGrid*)&(pWorld)->m_Unknown_0x8[0])	// +0x08
#define WORLD_INVSIZE(pWorld)	(*(DVector*)&(pWorld)->m_Unknown_0x8c[0])	// +0x8c (server 0x10005e48)
#define WORLD_EFFECTS(pWorld)	(*(SurfaceEffectInst**)&(pWorld)->m_Unknown_0x0)	// +0x00 (server 0x100066f2)


// ------------------------------------------------------------------ //
// Structures.
// ------------------------------------------------------------------ //

// A surface effect that the client shell adds (ClientDE::AddSurfaceEffect;
// the record of cm_AddSurfaceEffect, Client 0x401d20).
struct SurfaceEffect
{
	void*			(*InitEffect)(SurfaceData *pSurfaceData, int argc, char **argv);	// +0x00
	int				(*UpdateEffect)(SurfaceData *pSurfaceData, void *pData);		// +0x04
	void			(*TermEffect)(void *pData);										// +0x08
	SurfaceEffect	*m_pNext;			// +0x0c
	char			m_Name[1];			// +0x10
};

// One surface of the world that has an effect (name ours). 0x14 bytes
// (server 0x100066dc).
struct SurfaceEffectInst
{
	WorldBsp		*m_pWorldBsp;		// +0x00
	Surface			*m_pSurface;		// +0x04
	void			*m_pData;			// +0x08 what InitEffect returned
	SurfaceEffect	*m_pEffect;			// +0x0c
	SurfaceEffectInst *m_pNext;			// +0x10
};

// What w_LoadWorld needs (servermgr.cpp has the same structure). 0x14
// bytes.
struct WorldLoadInfo
{
	DStream			*m_pStream;			// +0x00
	SurfaceEffect	*m_pSurfaceEffects;	// +0x04 (server 0x10006686)
	void			(*m_LoadCallback)(void *pUser);	// +0x08 called after each part
	void			*m_pLoadCallbackUser;	// +0x0c
	MainWorld		**m_ppWorld;		// +0x10 the output
};

// The light grid of the main world (MainWorld +0x08; shellnet.cpp has
// the same structure). One byte for each cell.
struct LightGrid
{
	DBYTE			*m_pData;			// +0x00
	DDWORD			m_nCells;			// +0x04
	DDWORD			m_XSize;			// +0x08 (also the Y stride)
	DDWORD			m_YSize;			// +0x0c
	DDWORD			m_ZSize;			// +0x10
	DDWORD			m_ZStride;			// +0x14
	DVector			m_Origin;			// +0x18
};

// A portal of the world BSP (WorldBsp +0x5c; 0x24 bytes).
struct WorldPortal
{
	char			*m_pName;			// +0x00
	D_WORD			m_Unknown_0x4;		// +0x04 read as 2 bytes (server 0x10006aa1)
	D_WORD			m_PortalFlags;		// +0x06
	D_WORD			m_Index;			// +0x08 (server 0x10006a5e)
	D_WORD			m_Unknown_0xa;		// +0x0a
	DVector			m_Vectors[2];		// +0x0c, +0x18 (server 0x10006aae, 0x10006abb)
};

// A light table sample.
struct LightSample
{
	DBYTE			b, g, r, a;
};


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// The end nodes of the object tree.
static ObjectTreeNode g_ObjTreeIn = {{DNULL, DNULL, DNULL}, NODE_IN, DNULL, DNULL};			// Client 0x48b020, server 0x1004dc68
static ObjectTreeNode g_ObjTreeOut = {{DNULL, DNULL, DNULL}, NODE_OUT, DNULL, DNULL};		// Client 0x48b038, server 0x1004dc80
ObjectTreeNode *g_pObjTreeIn = &g_ObjTreeIn;		// Client 0x481f5c, server 0x10046754
ObjectTreeNode *g_pObjTreeOut = &g_ObjTreeOut;		// Client 0x481f60, server 0x10046758

// The memory that all the world BSPs use (name ours).
DDWORD g_WorldMemory;								// Client 0x48b018, server 0x1004dc60


// ------------------------------------------------------------------ //
// Prototypes.
// ------------------------------------------------------------------ //

DRESULT w_LoadWorldBsp(WorldLoadInfo *pInfo, MainWorld *pWorld, BOOL bUpdateCallback,
	WorldBsp **ppBsp, DDWORD *pLoadTicks, DDWORD *pPrecalcTicks, BOOL bUsePlaneTypes);
Node* w_NodeForIndex(WorldBsp *pBsp, int index);
void w_CalcBoundingSpheres(WorldBsp *pBsp);
void w_SetupSurfacePolyLists(WorldBsp *pBsp);
void w_DeleteWorldBsp(WorldBsp *pBsp);
SurfaceEffect* w_FindSurfaceEffect(SurfaceEffect *pEffects, char *pName);
void w_InitLightGrid(LightGrid *pGrid, WorldBsp *pBsp);
void w_InitLightTable(LightTable *pTable, WorldBsp *pBsp, DVector *pAmbient);
void w_LoadStaticLights(DStream *pStream, WorldBsp *pBsp, LightTable *pTable);
void w_AddStaticLight(DVector *pPos, DVector *pColor, float radius, LightTable *pTable);
void w_MakeObjectTree(WorldBsp *pBsp);
ObjectTreeNode* w_MakeObjectTreeR(Node *pNode, ObjectTreeNode **ppCur, ObjectTreeNode *pDefault);
DDWORD w_CountObjectTreeNodes(Node *pNode);
static void w_DefaultLoadCallback(void *pUser);
void w_DeleteWorld(MainWorld *pWorld);
void w_TermSurfaceEffects(MainWorld *pWorld);
void w_SetupPolyTexCoords(WorldPoly *pPoly);
#ifdef LT_CLIENT_BUILD
	void w_FreeLightMaps(MainWorld *pWorld);
#endif


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Loads the world file. Client 0x418980, server 0x10005b92.
DRESULT w_LoadWorld(WorldLoadInfo *pInfo)
{
	DStream *pStream;
	MainWorld *pWorld;
	DRESULT dResult;
	DDWORD precalcTicks, i, nWorldModels, loadTicks, infoStringLen;
	WorldData *pData;
	DDWORD nextPos, version, blindDataPos, curPos, objectDataPos;
	Counter cCounter;
	DVector ambient;

	pStream = pInfo->m_pStream;
	*pInfo->m_ppWorld = DNULL;
	if (!pInfo->m_LoadCallback)
		pInfo->m_LoadCallback = w_DefaultLoadCallback;

	pStream->Read(&version, 4);
	if (version != WORLD_VERSION)
		return 1;

	loadTicks = 0;
	precalcTicks = 0;

	pWorld = (MainWorld*)dalloc_z(sizeof(MainWorld));
	memset(pWorld, 0, sizeof(MainWorld));
	dl_InitList(&pWorld->m_WorldDataList);

	pStream->Read(&objectDataPos, 4);
	pStream->Read(&blindDataPos, 4);
	pStream->Read(&infoStringLen, 4);

	pWorld->m_pInfoString = (char*)dalloc(infoStringLen + 1);
	pStream->Read(pWorld->m_pInfoString, infoStringLen);
	pWorld->m_pInfoString[infoStringLen] = 0;

	pStream->SeekTo(blindDataPos);
	pStream->Read(&nextPos, 4);

	dResult = w_LoadWorldBsp(pInfo, pWorld, TRUE, &pWorld->m_pWorldBsp, &loadTicks, &precalcTicks, TRUE);
	if (dResult != DE_OK)
	{
		w_DeleteWorld(pWorld);
		return dResult;
	}

	pWorld->m_pWorldBsp->m_Index = 0xFFFF;

	// The world models.
	pStream->SeekTo(nextPos);
	pStream->Read(&nWorldModels, 4);
	pWorld->m_WorldModels = (WorldData**)dalloc(nWorldModels * sizeof(WorldData*));
	pWorld->m_nWorldModels = nWorldModels;

	for (i=0; i < nWorldModels; i++)
	{
		pData = (WorldData*)dalloc_z(sizeof(WorldData));
		dl_AddHead(&pWorld->m_WorldDataList, &pData->m_Link, pData);

		pStream->Read(&nextPos, 4);
		pStream->GetPos(&curPos);

		dResult = w_LoadWorldBsp(pInfo, pWorld, FALSE, &pData->m_pOriginalBsp, &loadTicks, &precalcTicks, FALSE);
		if (dResult != DE_OK)
		{
			w_DeleteWorld(pWorld);
			return dResult;
		}

		pStream->SeekTo(curPos);

		dResult = w_LoadWorldBsp(pInfo, pWorld, FALSE, &pData->m_pWorldBsp, &loadTicks, &precalcTicks, FALSE);
		if (dResult != DE_OK)
		{
			w_DeleteWorld(pWorld);
			return dResult;
		}

		pWorld->m_WorldModels[i] = pData;
		pData->m_pWorldBsp->m_Index = (D_WORD)i;
		pData->m_pOriginalBsp->m_Index = (D_WORD)i;

		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);
		pStream->SeekTo(nextPos);
	}

	// The world box.
	pStream->Read(&pWorld->m_MinBox, sizeof(DVector));
	pStream->Read(&pWorld->m_MaxBox, sizeof(DVector));

	pWorld->m_MinBox.x -= LIGHTTABLE_BORDER - BSP_BOX_EXPAND;
	pWorld->m_MinBox.y -= LIGHTTABLE_BORDER - BSP_BOX_EXPAND;
	pWorld->m_MinBox.z -= LIGHTTABLE_BORDER - BSP_BOX_EXPAND;
	pWorld->m_MaxBox.x += LIGHTTABLE_BORDER - BSP_BOX_EXPAND;
	pWorld->m_MaxBox.y += LIGHTTABLE_BORDER - BSP_BOX_EXPAND;
	pWorld->m_MaxBox.z += LIGHTTABLE_BORDER - BSP_BOX_EXPAND;

	WORLD_INVSIZE(pWorld).x = 1.0f / (pWorld->m_MaxBox.x - pWorld->m_MinBox.x);
	WORLD_INVSIZE(pWorld).y = 1.0f / (pWorld->m_MaxBox.y - pWorld->m_MinBox.y);
	WORLD_INVSIZE(pWorld).z = 1.0f / (pWorld->m_MaxBox.z - pWorld->m_MinBox.z);

	// The lights.
	w_GetAmbientLight(pWorld->m_pInfoString, &ambient);

	cnt_StartCounter(cCounter);
	w_MakeObjectTree(pWorld->m_pWorldBsp);
	w_InitLightTable(&pWorld->m_LightTable, pWorld->m_pWorldBsp, &ambient);
	w_LoadStaticLights(pStream, pWorld->m_pWorldBsp, &pWorld->m_LightTable);
	w_InitLightGrid(WORLD_LIGHTGRID(pWorld), pWorld->m_pWorldBsp);
	precalcTicks += cnt_EndCounter(cCounter);

	if (g_DebugLevel > 1)
	{
		dsi_ConsolePrint("World load: %d ticks, precalculate: %d ticks", loadTicks, precalcTicks);
	}

	pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	if (pStream->ErrorStatus() != DE_OK)
	{
		w_DeleteWorld(pWorld);
		return 2;
	}

	*pInfo->m_ppWorld = pWorld;
	return DE_OK;
}


// Loads one BSP. Client 0x418d80, server 0x10005f02 (3.x:
// WorldBsp::Load).
// NEAR: the same steps and calls, but the stack frame and the registers
// are different (server frame 0x16cc, ours 0x16c8). The retail frame
// puts one counter of each part at -0x4 and shares other slots between
// the parts, thus the original source probably had a block with its own
// locals for each part.
DRESULT w_LoadWorldBsp(WorldLoadInfo *pInfo, MainWorld *pWorld, BOOL bUpdateCallback,
	WorldBsp **ppBsp, DDWORD *pLoadTicks, DDWORD *pPrecalcTicks, BOOL bUsePlaneTypes)
{
	DStream *pStream;
	WorldBsp *pBsp;
	DDWORD dummyDWord, nPoints, nPlanes, nSurfaces, nPolies, nLeafs, nUnknown;
	DDWORD leafListDataSize, nTextureNameBytes, polyDataSize, nameLen, startPos;
	DDWORD planeIndex, surfaceIndex, polyIndex, nodeIndex, i32, curLeafPoly, leafListOffset;
	D_WORD i, j, wLeafList, wPolyIndex, wVertIndex, wLeafIndex, nLeafPolies;
	DBYTE nVertices, nExtraVertices, unknownByte, unknownByte2, unknownByte3, bHasEffect;
	int k, curSize;
	WorldPoly *pPoly;
	Leaf *pLeaf;
	LeafList *pLeafList;
	Surface *pSurface;
	Node *pNode;
	SPolyVertex *pVert;
	WorldPortal *pPortal;
	WorldGrid *pGrid;
	SurfaceEffect *pEffect;
	SurfaceEffectInst *pInst;
	void *pEffectData;
	Node **ppSide;
	char *pCommandPos;
	int nArgs;
	char effectName[100];
	char effectParams[256];
	char portalName[100];
	char *argPointers[PARSE_MAXARGS];
	char argBuffer[PARSE_MAXTOKENS*PARSE_MAXTOKENSIZE];
	Counter cLoadCounter, cPrecalcCounter;

	pStream = pInfo->m_pStream;
	*ppBsp = DNULL;

	cnt_StartCounter(cLoadCounter);
	pBsp = (WorldBsp*)dalloc_z(sizeof(WorldBsp));

	// The header.
	pStream->Read(&dummyDWord, 4);
	pStream->Read(&dummyDWord, 4);
	pStream->Read(&dummyDWord, 4);
	pStream->Read(&dummyDWord, 4);
	pStream->Read(&dummyDWord, 4);
	pStream->Read(&dummyDWord, 4);
	pStream->Read(&dummyDWord, 4);
	pStream->Read(&dummyDWord, 4);
	pStream->Read(&pBsp->m_Unknown_0x110, 4);
	pStream->ReadString(pBsp->m_WorldName, sizeof(pBsp->m_WorldName));
	pStream->Read(&BSP_DATAPOS(pBsp), 4);
	pStream->Read(&nPoints, 4);
	pStream->Read(&nPlanes, 4);
	pStream->Read(&nSurfaces, 4);
	pStream->Read(&pBsp->m_nUnknown_0x60, 4);
	pStream->Read(&nPolies, 4);
	pStream->Read(&nLeafs, 4);
	pStream->Read(&nUnknown, 4);
	pStream->Read(&leafListDataSize, 4);
	pStream->Read(&pBsp->m_nLeafLists, 4);
	pStream->Read(&pBsp->m_nNodes, 4);
	pStream->Read(&pBsp->m_nLeafPolyRefs, 4);
	pStream->Read(&pBsp->m_MinBox, sizeof(DVector));
	pStream->Read(&pBsp->m_MaxBox, sizeof(DVector));
	pStream->Read(&pBsp->m_WorldTranslation, sizeof(DVector));

	pBsp->m_MinBoxExpanded.x = pBsp->m_MinBox.x - BSP_BOX_EXPAND;
	pBsp->m_MinBoxExpanded.y = pBsp->m_MinBox.y - BSP_BOX_EXPAND;
	pBsp->m_MinBoxExpanded.z = pBsp->m_MinBox.z - BSP_BOX_EXPAND;
	pBsp->m_MaxBoxExpanded.x = pBsp->m_MaxBox.x + BSP_BOX_EXPAND;
	pBsp->m_MaxBoxExpanded.y = pBsp->m_MaxBox.y + BSP_BOX_EXPAND;
	pBsp->m_MaxBoxExpanded.z = pBsp->m_MaxBox.z + BSP_BOX_EXPAND;

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	// The texture names.
	pStream->Read(&nTextureNameBytes, 4);
	pStream->Read(&pBsp->m_nTextures, 4);
	pBsp->m_TextureNameData = (char*)dalloc_z(nTextureNameBytes);
	pBsp->m_TextureNames = (char**)dalloc_z(pBsp->m_nTextures * sizeof(char*));

	nameLen = 0;
	for (i=0; i < pBsp->m_nTextures; i++)
	{
		pBsp->m_TextureNames[i] = &pBsp->m_TextureNameData[nameLen];
		do
		{
			pStream->Read(&pBsp->m_TextureNameData[nameLen], 1);
			nameLen++;
		}
		while (pBsp->m_TextureNameData[nameLen-1] != 0);
	}

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	// Find the size of the polygon data.
	polyDataSize = 0;
	pStream->GetPos(&startPos);
	for (i=0; i < nPolies; i++)
	{
		pStream->Read(&nVertices, 1);
		pStream->Read(&nExtraVertices, 1);

		polyDataSize += sizeof(WorldPoly) - sizeof(SPolyVertex) + (nVertices + nExtraVertices) * sizeof(SPolyVertex);
		if (polyDataSize & 3)
			polyDataSize += 4 - (polyDataSize & 3);
	}
	pStream->SeekTo(startPos);

	// Allocate everything.
	pBsp->m_PolyData = (char*)dalloc_z(polyDataSize);
	pBsp->m_Points = (Vertex*)dalloc_z(nPoints * sizeof(Vertex));
	pBsp->m_Nodes = (Node*)dalloc_z(pBsp->m_nNodes * sizeof(Node));
	pBsp->m_Polies = (WorldPoly**)dalloc_z(nPolies * sizeof(WorldPoly*));
	pBsp->m_Leafs = (Leaf*)dalloc_z(nLeafs * sizeof(Leaf));
	pBsp->m_Planes = (DPlane*)dalloc_z(nPlanes * sizeof(DPlane));
	pBsp->m_Surfaces = (Surface*)dalloc_z(nSurfaces * sizeof(Surface));
	pBsp->m_LeafListData = (DBYTE*)dalloc_z(leafListDataSize);
	pBsp->m_LeafPolyRefs = (WorldPoly**)dalloc_z(pBsp->m_nLeafPolyRefs * sizeof(WorldPoly*));
	pBsp->m_LeafLists = (LeafList*)dalloc_z(pBsp->m_nLeafLists * sizeof(LeafList));
	pBsp->m_Unknown_0x5c = dalloc_z(pBsp->m_nUnknown_0x60 * sizeof(WorldPortal));

	pBsp->m_MemoryUse = polyDataSize +
		nPoints * sizeof(Vertex) +
		pBsp->m_nNodes * sizeof(Node) +
		nLeafs * sizeof(Leaf) +
		nPlanes * sizeof(DPlane) +
		nSurfaces * sizeof(Surface) +
		leafListDataSize +
		pBsp->m_nLeafPolyRefs * sizeof(WorldPoly*) +
		pBsp->m_nLeafLists * sizeof(LeafList) +
		// RETAIL BUG: the portal array is not in m_MemoryUse.
#ifdef LITHTECH_MODERN
		pBsp->m_nUnknown_0x60 * sizeof(WorldPortal) +	// M-B50
#endif
		nTextureNameBytes +
		pBsp->m_nTextures * sizeof(char*) +
		nPolies * sizeof(WorldPoly*) +
		sizeof(WorldBsp);

	pBsp->m_nPoints = (D_WORD)nPoints;
	pBsp->m_nPolies = (D_WORD)nPolies;
	pBsp->m_nLeafs = (D_WORD)nLeafs;
	pBsp->m_nPlanes = nPlanes;
	pBsp->m_nSurfaces = nSurfaces;
	pBsp->m_LeafListDataSize = leafListDataSize;

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	// Set up the polygon pointers.
	curSize = 0;
	polyDataSize = 0;
	for (i=0; i < nPolies; i++)
	{
		pStream->Read(&nVertices, 1);
		pStream->Read(&nExtraVertices, 1);

		pPoly = (WorldPoly*)&pBsp->m_PolyData[polyDataSize];
		pBsp->m_Polies[i] = pPoly;
		pPoly->m_nVertices = nVertices;
		pPoly->m_nExtraVertices = nExtraVertices;
		curSize += nVertices;

		polyDataSize += sizeof(WorldPoly) - sizeof(SPolyVertex) + (nVertices + nExtraVertices) * sizeof(SPolyVertex);
		if (polyDataSize & 3)
			polyDataSize += 4 - (polyDataSize & 3);
	}

	// The leaves.
	curLeafPoly = 0;
	leafListOffset = 0;
	pLeafList = pBsp->m_LeafLists;
	for (i=0; i < nLeafs; i++)
	{
		pLeaf = &pBsp->m_Leafs[i];
		dl_TieOff(&pLeaf->m_Unknown_0x14);
		pLeaf->m_LeafLists = pLeafList;

		pStream->Read(&wLeafList, 2);
		if (wLeafList == 0xFFFF)
		{
			pStream->Read(&wLeafList, 2);
			pLeaf->m_nLeafLists = pBsp->m_Leafs[wLeafList].m_nLeafLists;
			pLeaf->m_LeafLists = pBsp->m_Leafs[wLeafList].m_LeafLists;
		}
		else
		{
			pLeaf->m_nLeafLists = wLeafList;
			for (j=0; j < pLeaf->m_nLeafLists; j++)
			{
				pStream->Read(&wLeafList, 2);
				pLeafList->m_Unknown_0x0 = wLeafList;

				pStream->Read(&wLeafList, 2);
				pLeafList->m_nBytes = wLeafList;

				pLeafList->m_pData = &pBsp->m_LeafListData[leafListOffset];
				pStream->Read(pLeafList->m_pData, pLeafList->m_nBytes);

				leafListOffset += pLeafList->m_nBytes;
				pLeafList++;
			}
		}

		pStream->Read(&nLeafPolies, 2);
		pLeaf->m_nPolies = nLeafPolies;
		pLeaf->m_Polies = &pBsp->m_LeafPolyRefs[curLeafPoly];
		for (j=0; j < nLeafPolies; j++)
		{
			pStream->Read(&polyIndex, 4);
			if (polyIndex >= pBsp->m_nNodes)
				goto LoadError;

			// The index of the node; the node gives the polygon below.
			((DDWORD*)pLeaf->m_Polies)[j] = polyIndex;
		}

		pStream->Read(&pLeaf->m_Unknown_0x28, 4);
		curLeafPoly += nLeafPolies;
	}

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	// The planes.
	for (i=0; i < nPlanes; i++)
	{
		pStream->Read(&pBsp->m_Planes[i].m_Normal, sizeof(DVector));
		pStream->Read(&pBsp->m_Planes[i].m_Dist, 4);
	}

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	// The surfaces.
	for (i=0; i < nSurfaces; i++)
	{
		pSurface = &pBsp->m_Surfaces[i];

		pStream->Read(&pSurface->m_Vectors[0], sizeof(DVector));
		pStream->Read(&pSurface->m_Vectors[1], sizeof(DVector));
		pStream->Read(&pSurface->m_Vectors[2], sizeof(DVector));
		pStream->Read(&pSurface->m_Vectors[3], sizeof(DVector));
		pStream->Read(&pSurface->m_Vectors[4], sizeof(DVector));
		pStream->Read(&pSurface->m_Vectors[5], sizeof(DVector));
		pStream->Read(&pSurface->m_Unknown_0x56, 2);

		pStream->Read(&planeIndex, 4);
		if (planeIndex >= pBsp->m_nPlanes)
			goto LoadError;
		pSurface->m_pPlane = &pBsp->m_Planes[planeIndex];

		pStream->Read(&pSurface->m_Flags, 4);
		pStream->Read(&pSurface->m_Unknown_0x5a, 1);
		pStream->Read(&unknownByte, 1);
		pStream->Read(&unknownByte2, 1);
		pStream->Read(&unknownByte3, 1);
		pStream->Read(&bHasEffect, 1);

		if (bHasEffect == 1)
		{
			pStream->ReadString(effectName, sizeof(effectName)-1);
			pStream->ReadString(effectParams, sizeof(effectParams)-1);

			pEffect = w_FindSurfaceEffect(pInfo->m_pSurfaceEffects, effectName);
			if (pEffect)
			{
				pCommandPos = effectParams;
				cp_Parse(effectParams, &pCommandPos, argBuffer, argPointers, &nArgs);

				pEffectData = pEffect->InitEffect((SurfaceData*)pSurface, nArgs, argPointers);
				if (pEffectData)
				{
					pInst = (SurfaceEffectInst*)dalloc_z(sizeof(SurfaceEffectInst));
					pInst->m_pSurface = pSurface;
					pInst->m_pWorldBsp = pBsp;
					pInst->m_pEffect = pEffect;
					pInst->m_pNext = WORLD_EFFECTS(pWorld);
					WORLD_EFFECTS(pWorld) = pInst;
					pInst->m_pData = pEffectData;
				}
			}
		}

		pStream->Read(&pSurface->m_Unknown_0x54, 2);
	}

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	// The polygons.
	for (i=0; i < nPolies; i++)
	{
		pPoly = pBsp->m_Polies[i];

		pStream->Read(&wPolyIndex, 2);
		pStream->Read(&wPolyIndex, 2);
		pStream->Read(&i32, 4);
		pStream->Read(&i32, 4);

		pStream->Read(&surfaceIndex, 4);
		if (surfaceIndex >= pBsp->m_nSurfaces)
			goto LoadError;
		pPoly->m_pSurface = &pBsp->m_Surfaces[surfaceIndex];

		for (j=0; j < (pPoly->m_nVertices + pPoly->m_nExtraVertices); j++)
		{
			pStream->Read(&wVertIndex, 2);
			if (wVertIndex >= pBsp->m_nPoints)
				goto LoadError;

			pVert = &pPoly->m_Vertices[j];
			pVert->m_Vertex = &pBsp->m_Points[wVertIndex];
			pStream->Read(&pVert->m_Color[2], 1);
			pStream->Read(&pVert->m_Color[1], 1);
			pStream->Read(&pVert->m_Color[0], 1);
			pVert->m_Color[3] = 0xFF;
		}
	}

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	// The nodes.
	for (i=0; i < pBsp->m_nNodes; i++)
	{
		pNode = &pBsp->m_Nodes[i];
		pNode->m_pWorldBsp = pBsp;
		pNode->m_Flags = NF_UNKNOWN8;

		pStream->Read(&planeIndex, 4);
		pNode->m_pPlane = &pBsp->m_Planes[planeIndex];

		pNode->m_PlaneType = PLANE_GENERIC;
		if (bUsePlaneTypes)
		{
			if (pNode->m_pPlane->m_Normal.x > PLANE_EP)
				pNode->m_PlaneType = PLANE_POSX;
			else if (pNode->m_pPlane->m_Normal.x < -PLANE_EP)
				pNode->m_PlaneType = PLANE_NEGX;
			else if (pNode->m_pPlane->m_Normal.y > PLANE_EP)
				pNode->m_PlaneType = PLANE_POSY;
			else if (pNode->m_pPlane->m_Normal.y < -PLANE_EP)
				pNode->m_PlaneType = PLANE_NEGY;
			else if (pNode->m_pPlane->m_Normal.z > PLANE_EP)
				pNode->m_PlaneType = PLANE_POSZ;
			else if (pNode->m_pPlane->m_Normal.z < -PLANE_EP)
				pNode->m_PlaneType = PLANE_NEGZ;
		}

		pStream->Read(&polyIndex, 4);
		pNode->m_pPoly = pBsp->m_Polies[polyIndex];

		pStream->Read(&wLeafIndex, 2);
		if (wLeafIndex == 0xFFFF)
			pNode->m_pLeaf = DNULL;
		else
			pNode->m_pLeaf = &pBsp->m_Leafs[wLeafIndex];

		ppSide = pNode->m_Sides;
		for (k=0; k < 2; k++)
		{
			pStream->Read(&nodeIndex, 4);
			*ppSide = w_NodeForIndex(pBsp, nodeIndex);
			if (!*ppSide)
				goto LoadError;
			ppSide++;
		}

		pStream->Read(&pNode->m_Center, sizeof(DVector));
		pStream->Read(&pNode->m_Radius, 4);
	}

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	// Change the node indices of the leaves into polygons.
	for (i=0; i < pBsp->m_nLeafs; i++)
	{
		pLeaf = &pBsp->m_Leafs[i];
		for (k=0; k < pLeaf->m_nPolies; k++)
		{
			nodeIndex = ((DDWORD*)pLeaf->m_Polies)[k];
			pLeaf->m_Polies[k] = pBsp->m_Nodes[nodeIndex].m_pPoly;
			if (!pLeaf->m_Polies[k])
				goto LoadError;
		}
	}

	// The portals.
	for (i=0; i < pBsp->m_nUnknown_0x60; i++)
	{
		pPortal = &((WorldPortal*)pBsp->m_Unknown_0x5c)[i];
		pPortal->m_Index = i;

		pStream->ReadString(portalName, sizeof(portalName)-1);
		pPortal->m_pName = (char*)dalloc(strlen(portalName) + 1);
		strcpy(pPortal->m_pName, portalName);

		pStream->Read(&dummyDWord, 4);
		pStream->Read(&pPortal->m_Unknown_0x4, 2);
		pStream->Read(&pPortal->m_Vectors[0], sizeof(DVector));
		pStream->Read(&pPortal->m_Vectors[1], sizeof(DVector));
	}

	// The points.
	for (i=0; i < nPoints; i++)
	{
		pStream->Read(&pBsp->m_Points[i].m_Vec.x, 4);
		pStream->Read(&pBsp->m_Points[i].m_Vec.y, 4);
		pStream->Read(&pBsp->m_Points[i].m_Vec.z, 4);
	}

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	// The grid.
	pGrid = &pBsp->m_Grid;
	pStream->Read(&pGrid->m_nCountX, sizeof(DDWORD)*3);
	pGrid->m_nSliceStride = pGrid->m_nCountX * pGrid->m_nCountY;
	pGrid->m_nCells = pGrid->m_nCountX * pGrid->m_nCountY * pGrid->m_nCountZ;
	pGrid->m_pCells = (WorldGridCell*)dalloc_z(pGrid->m_nCells * sizeof(WorldGridCell));
	pStream->Read(&pGrid->m_vCell, sizeof(DVector));
	pStream->Read(&pGrid->m_vOrigin, sizeof(DVector));

	for (i=0; (int)i < (int)pGrid->m_nCells; i++)
	{
		pStream->Read(&pGrid->m_pCells[i].m_nData, 2);
		pStream->Read(&pGrid->m_pCells[i].m_Unknown_0x6, 2);
		pGrid->m_pCells[i].m_pData = (D_WORD*)dalloc(pGrid->m_pCells[i].m_nData * 6);
		pStream->Read(pGrid->m_pCells[i].m_pData, pGrid->m_pCells[i].m_nData * 6);
	}

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	// The root node.
	pStream->Read(&nodeIndex, 4);
	pBsp->m_RootNode = w_NodeForIndex(pBsp, nodeIndex);
	if (!pBsp->m_RootNode)
		goto LoadError;

	*pLoadTicks += cnt_EndCounter(cLoadCounter);

	// Precalculate.
	cnt_StartCounter(cPrecalcCounter);

	w_CalcBoundingSpheres(pBsp);
	for (i=0; i < nPolies; i++)
		w_SetupPolyTexCoords(pBsp->m_Polies[i]);
	w_SetupSurfacePolyLists(pBsp);

	*pPrecalcTicks += cnt_EndCounter(cPrecalcCounter);

	if (pStream->ErrorStatus() != DE_OK)
		goto LoadError;

	if (bUpdateCallback)
		pInfo->m_LoadCallback(pInfo->m_pLoadCallbackUser);

	g_WorldMemory += pBsp->m_MemoryUse;
	*ppBsp = pBsp;
	return DE_OK;

LoadError:
	w_DeleteWorldBsp(pBsp);
	return 2;
}


// The node of an index in the file: -1 is NODE_IN, -2 is NODE_OUT.
// Client 0x419e80, server 0x10006cc4 (the rows Client 0x419e9a and
// server 0x10006cde are inside it).
Node* w_NodeForIndex(WorldBsp *pBsp, int index)
{
	if (index == -1)
	{
		return NODE_IN;
	}
	else if (index == -2)
	{
		return NODE_OUT;
	}
	else if (index >= (int)pBsp->m_nNodes)
	{
		return DNULL;
	}
	else
	{
		return &pBsp->m_Nodes[index];
	}
}


// The spheres of the leaves and the polygons. Client 0x419ec0, server
// 0x10006cf1.
// NEAR: the retail code keeps (m_nPolies * 4) from the first leaf loop
// for the end of the second loop; the registers are different.
void w_CalcBoundingSpheres(WorldBsp *pBsp)
{
	DDWORD i, j;
	int nVerts;
	WorldPoly **ppEnd;
	Leaf *pLeaf;
	WorldPoly *pPoly, **ppPoly;
	float dist;

	for (i=0; i < pBsp->m_nLeafs; i++)
	{
		pLeaf = &pBsp->m_Leafs[i];

		VEC_INIT(LEAF_CENTER(pLeaf));
		nVerts = 0;

		ppEnd = &pLeaf->m_Polies[pLeaf->m_nPolies];
		for (ppPoly=pLeaf->m_Polies; ppPoly != ppEnd; ppPoly++)
		{
			pPoly = *ppPoly;
			if (pPoly)
			{
				for (j=0; j < pPoly->m_nVertices; j++)
				{
					nVerts++;
					VEC_ADD(LEAF_CENTER(pLeaf), LEAF_CENTER(pLeaf), pPoly->m_Vertices[j].m_Vertex->m_Vec);
				}
			}
		}

		VEC_DIVSCALAR(LEAF_CENTER(pLeaf), LEAF_CENTER(pLeaf), (float)nVerts);

		LEAF_RADIUS(pLeaf) = 0.0f;
		ppEnd = &pLeaf->m_Polies[pLeaf->m_nPolies];
		for (ppPoly=pLeaf->m_Polies; ppPoly != ppEnd; ppPoly++)
		{
			pPoly = *ppPoly;
			if (pPoly)
			{
				for (j=0; j < pPoly->m_nVertices; j++)
				{
					dist = VEC_DIST(LEAF_CENTER(pLeaf), pPoly->m_Vertices[j].m_Vertex->m_Vec);
					if (dist > LEAF_RADIUS(pLeaf))
						LEAF_RADIUS(pLeaf) = dist;
				}
			}
		}

		LEAF_RADIUS(pLeaf) += 5.0f;
	}

	for (i=0; i < pBsp->m_nPolies; i++)
	{
		pPoly = pBsp->m_Polies[i];

		VEC_INIT(pPoly->m_Center);
		for (j=0; j < pPoly->m_nVertices; j++)
		{
			VEC_ADD(pPoly->m_Center, pPoly->m_Center, pPoly->m_Vertices[j].m_Vertex->m_Vec);
		}

		VEC_DIVSCALAR(pPoly->m_Center, pPoly->m_Center, (float)pPoly->m_nVertices);

		pPoly->m_Radius = 0.0f;
		for (j=0; j < pPoly->m_nVertices; j++)
		{
			dist = VEC_DIST(pPoly->m_Center, pPoly->m_Vertices[j].m_Vertex->m_Vec);
			if (dist > pPoly->m_Radius)
				pPoly->m_Radius = dist;
		}

		pPoly->m_Radius += 0.2f;
	}
}


// Makes the list of the polygons of each surface (the index of the
// first polygon is in the surface, the next index in each polygon).
// Client 0x41a150, server 0x10006f48.
void w_SetupSurfacePolyLists(WorldBsp *pBsp)
{
	DDWORD i;
	WorldPoly *pPoly;

	for (i=0; i < pBsp->m_nSurfaces; i++)
	{
		SURF_FIRSTPOLY(&pBsp->m_Surfaces[i]) = 0xFFFF;
	}

	for (i=0; i < pBsp->m_nPolies; i++)
	{
		pPoly = pBsp->m_Polies[i];
		if (pPoly->m_pSurface)
		{
			POLY_NEXTINSURFACE(pPoly) = SURF_FIRSTPOLY(pPoly->m_pSurface);
			SURF_FIRSTPOLY(pPoly->m_pSurface) = (D_WORD)i;
		}
	}
}


// Client 0x41a1b0, server 0x10006f93 (3.x: WorldBsp::Term).
void w_DeleteWorldBsp(WorldBsp *pBsp)
{
	DDWORD i;

	if (!pBsp)
		return;

	for (i=0; i < pBsp->m_Grid.m_nCells; i++)
	{
		dfree(pBsp->m_Grid.m_pCells[i].m_pData);
	}
	dfree(pBsp->m_Grid.m_pCells);

	for (i=0; i < pBsp->m_nUnknown_0x60; i++)
	{
		if (((WorldPortal*)pBsp->m_Unknown_0x5c)[i].m_pName)
			dfree(((WorldPortal*)pBsp->m_Unknown_0x5c)[i].m_pName);
	}

	if (pBsp->m_Unknown_0x5c)
		dfree(pBsp->m_Unknown_0x5c);

	if (pBsp->m_LeafLists)
		dfree(pBsp->m_LeafLists);

	if (pBsp->m_PolyData)
		dfree(pBsp->m_PolyData);

	if (pBsp->m_LeafListData)
		dfree(pBsp->m_LeafListData);

	if (pBsp->m_Leafs)
		dfree(pBsp->m_Leafs);

	if (pBsp->m_LeafPolyRefs)
		dfree(pBsp->m_LeafPolyRefs);

	if (pBsp->m_Polies)
		dfree(pBsp->m_Polies);

	if (pBsp->m_Points)
		dfree(pBsp->m_Points);

	if (pBsp->m_Nodes)
		dfree(pBsp->m_Nodes);

	if (pBsp->m_ObjNodes)
		dfree(pBsp->m_ObjNodes);

	if (pBsp->m_Planes)
		dfree(pBsp->m_Planes);

	if (pBsp->m_Surfaces)
		dfree(pBsp->m_Surfaces);

	if (pBsp->m_TextureNames)
		dfree(pBsp->m_TextureNames);

	if (pBsp->m_TextureNameData)
		dfree(pBsp->m_TextureNameData);

	if (BSP_LMDATA(pBsp))
		dfree(BSP_LMDATA(pBsp));

	g_WorldMemory -= pBsp->m_MemoryUse;
	dfree(pBsp);
}


// Client 0x41a340, server 0x100070df.
SurfaceEffect* w_FindSurfaceEffect(SurfaceEffect *pEffects, char *pName)
{
	while (pEffects)
	{
		if (str_UpperCompare(pEffects->m_Name, pName))
			return pEffects;

		pEffects = pEffects->m_pNext;
	}

	return DNULL;
}


// The light grid of the main world (MainWorld +0x08). Client 0x41a370,
// server 0x10007108.
void w_InitLightGrid(LightGrid *pGrid, WorldBsp *pBsp)
{
	DVector vMin, vMax;

	vMin.x = pBsp->m_MinBox.x - LIGHTTABLE_BORDER;
	vMin.y = pBsp->m_MinBox.y - LIGHTTABLE_BORDER;
	vMin.z = pBsp->m_MinBox.z - LIGHTTABLE_BORDER;
	vMax.x = pBsp->m_MaxBox.x + LIGHTTABLE_BORDER;
	vMax.y = pBsp->m_MaxBox.y + LIGHTTABLE_BORDER;
	vMax.z = pBsp->m_MaxBox.z + LIGHTTABLE_BORDER;

	pGrid->m_XSize = 1 - (int)((vMax.x - vMin.x) * (-1.0f / LIGHTGRID_CELLSIZE));
	pGrid->m_YSize = 1 - (int)((vMax.y - vMin.y) * (-1.0f / LIGHTGRID_CELLSIZE));
	pGrid->m_ZSize = 1 - (int)((vMax.z - vMin.z) * (-1.0f / LIGHTGRID_CELLSIZE));
	pGrid->m_ZStride = pGrid->m_XSize * pGrid->m_YSize;
	VEC_COPY(pGrid->m_Origin, vMin);
	pGrid->m_nCells = pGrid->m_XSize * pGrid->m_YSize * pGrid->m_ZSize;

	pGrid->m_pData = (DBYTE*)dalloc(pGrid->m_nCells);
	memset(pGrid->m_pData, 0xFF, pGrid->m_nCells);

	pBsp->m_MemoryUse += pGrid->m_nCells;
	g_WorldMemory += pGrid->m_nCells;
}


// The light table of the main world. Client 0x41a490, server
// 0x100071f6. The origin is set before the sample count (that order
// gives the retail multiplies in both copies).
void w_InitLightTable(LightTable *pTable, WorldBsp *pBsp, DVector *pAmbient)
{
	LightSample color;
	DVector vMin, vMax;
	DDWORD i;

	// RETAIL BUG: color.a is not set; the samples get a random alpha.
#ifdef LITHTECH_MODERN
	color.a = 0;	// M-B50
#endif
	color.r = (DBYTE)pAmbient->x;
	color.g = (DBYTE)pAmbient->y;
	color.b = (DBYTE)pAmbient->z;

	pTable->m_CellSize.x = g_LightTableRes;
	pTable->m_CellSize.y = g_LightTableRes;
	pTable->m_CellSize.z = g_LightTableRes;
	pTable->m_InvCellSize.x = 1.0f / pTable->m_CellSize.x;
	pTable->m_InvCellSize.y = 1.0f / pTable->m_CellSize.y;
	pTable->m_InvCellSize.z = 1.0f / pTable->m_CellSize.z;

	vMin.x = pBsp->m_MinBox.x - LIGHTTABLE_BORDER;
	vMin.y = pBsp->m_MinBox.y - LIGHTTABLE_BORDER;
	vMin.z = pBsp->m_MinBox.z - LIGHTTABLE_BORDER;
	vMax.x = pBsp->m_MaxBox.x + LIGHTTABLE_BORDER;
	vMax.y = pBsp->m_MaxBox.y + LIGHTTABLE_BORDER;
	vMax.z = pBsp->m_MaxBox.z + LIGHTTABLE_BORDER;

	pTable->m_YStride = (int)((vMax.x - vMin.x) * pTable->m_InvCellSize.x) + 1;
	pTable->m_Unknown_0xc[0] = (int)((vMax.y - vMin.y) * pTable->m_InvCellSize.y) + 1;
	pTable->m_Unknown_0xc[1] = (int)((vMax.z - vMin.z) * pTable->m_InvCellSize.z) + 1;

	if (pTable->m_YStride == 0)
		pTable->m_YStride = 1;
	if (pTable->m_Unknown_0xc[0] == 0)
		pTable->m_Unknown_0xc[0] = 1;
	if (pTable->m_Unknown_0xc[1] == 0)
		pTable->m_Unknown_0xc[1] = 1;

	pTable->m_MaxX = pTable->m_YStride - 1;
	pTable->m_MaxY = pTable->m_Unknown_0xc[0] - 1;
	pTable->m_MaxZ = pTable->m_Unknown_0xc[1] - 1;
	pTable->m_ZStride = pTable->m_YStride * pTable->m_Unknown_0xc[0];
	VEC_COPY(pTable->m_Origin, vMin);
	pTable->m_Unknown_0x4 = pTable->m_YStride * pTable->m_Unknown_0xc[0] * pTable->m_Unknown_0xc[1];

	pTable->m_pData = (DBYTE*)dalloc(pTable->m_Unknown_0x4 * sizeof(LightSample));
	for (i=0; i < pTable->m_Unknown_0x4; i++)
	{
		((LightSample*)pTable->m_pData)[i] = color;
	}

	pBsp->m_MemoryUse += pTable->m_Unknown_0x4 * sizeof(LightSample);

	// RETAIL BUG: this adds the number of samples, not the number of
	// bytes. w_DeleteWorldBsp takes away m_MemoryUse (the bytes), so
	// g_WorldMemory goes down after each world.
#ifdef LITHTECH_MODERN
	g_WorldMemory += pTable->m_Unknown_0x4 * sizeof(LightSample);	// M-B50
#else
	g_WorldMemory += pTable->m_Unknown_0x4;
#endif
}


// Reads the light objects of the world file and adds their light to
// the light table. Client 0x41a650, server 0x10007372 (the row server
// 0x1000746a is inside it).
void w_LoadStaticLights(DStream *pStream, WorldBsp *pBsp, LightTable *pTable)
{
	DDWORD dummy, objectDataPos, nObjects, objStartPos, nProps, propFlags;
	DDWORD i, j;
	D_WORD objSize, propLen;
	DBYTE propType;
	DVector pos, color;
	float radius;
	int bLightObjects;
	char propData[100];
	char name[256];

	pStream->SeekTo(0);
	pStream->Read(&dummy, 4);
	pStream->Read(&objectDataPos, 4);
	pStream->SeekTo(objectDataPos);
	pStream->Read(&nObjects, 4);

	for (i=0; i < nObjects; i++)
	{
		pStream->Read(&objSize, 2);
		pStream->GetPos(&objStartPos);
		pStream->ReadString(name, sizeof(name));

		if (strcmp(name, "Light") != 0 &&
			strcmp(name, "DirLight") != 0 &&
			strcmp(name, "ObjectLight") != 0)
		{
			pStream->SeekTo(objStartPos + objSize);
			continue;
		}

		VEC_INIT(color);
		radius = 0.0f;
		bLightObjects = TRUE;

		pStream->Read(&nProps, 4);
		for (j=0; j < nProps; j++)
		{
			pStream->ReadString(name, sizeof(name));
			pStream->Read(&propType, 1);
			pStream->Read(&propFlags, 4);
			pStream->Read(&propLen, 2);

			// RETAIL BUG: a property that is too big moves the stream to
			// the end of the object, but the loop continues to read
			// properties there.
#ifdef LITHTECH_MODERN
			// M-B50: go past this property only.
			if (propLen > sizeof(propData))
			{
				DDWORD propPos;

				pStream->GetPos(&propPos);
				pStream->SeekTo(propPos + propLen);
				continue;
			}
			else
#else
			if (propLen > sizeof(propData))
				pStream->SeekTo(objStartPos + objSize);
			else
#endif
				pStream->Read(propData, propLen);

			if (propType == PT_REAL && strcmp(name, "LightRadius") == 0)
			{
				radius = *((float*)propData);
			}
			else if (propType == PT_COLOR && (strcmp(name, "LightColor") == 0 || strcmp(name, "InnerColor") == 0))
			{
				VEC_COPY(color, *((DVector*)propData));
			}
			else if (propType == PT_VECTOR && strcmp(name, "Pos") == 0)
			{
				VEC_COPY(pos, *((DVector*)propData));
			}
			else if (propType == PT_BOOL && strcmp(name, "LightObjects") == 0)
			{
				bLightObjects = *((char*)propData);
			}
		}

		if (bLightObjects)
			w_AddStaticLight(&pos, &color, radius, pTable);
	}
}


// Adds one light to the light table. Client 0x41aa50, server
// 0x10007600.
// The parentheses around the quotient of the scale give its shipped
// x87 order.
// NEAR: the server loads pTable before pPos (one instruction); the
// Client masks the red byte one instruction late (scheduling). Tried
// (srv-near-4): the locals in the reverse order (no change). Tried
// (srv-near-5): VEC_SET as three statements in four orders (x y z: no
// change; the others worse); the bytes into a DDWORD array first
// (Client 3 blocks but 10 bytes larger, server worse); DDWORD casts
// on the bytes (no change).
void w_AddStaticLight(DVector *pPos, DVector *pColor, float radius, LightTable *pTable)
{
	int ranges[3][2];
	int i, x, y, z;
	float radiusSqr, distSqr, scale;
	DVector cellPos;
	LightSample *pSample, sample;
	DVector newColor;

	ranges[0][0] = (int)((pPos->x - radius - pTable->m_Origin.x) * pTable->m_InvCellSize.x);
	ranges[0][1] = (int)((pPos->x + radius - pTable->m_Origin.x) * pTable->m_InvCellSize.x);
	ranges[1][0] = (int)((pPos->y - radius - pTable->m_Origin.y) * pTable->m_InvCellSize.y);
	ranges[1][1] = (int)((pPos->y + radius - pTable->m_Origin.y) * pTable->m_InvCellSize.y);
	ranges[2][0] = (int)((pPos->z - radius - pTable->m_Origin.z) * pTable->m_InvCellSize.z);
	ranges[2][1] = (int)((pPos->z + radius - pTable->m_Origin.z) * pTable->m_InvCellSize.z);

	for (i=0; i < 3; i++)
	{
		ranges[i][0] = DCLAMP(ranges[i][0], 0, (&pTable->m_MaxX)[i]);
		ranges[i][1] = DCLAMP(ranges[i][1], 0, (&pTable->m_MaxX)[i]);
		if (ranges[i][0] > ranges[i][1])
			ranges[i][0] = ranges[i][1];
	}

	radiusSqr = radius * radius;
	for (x=ranges[0][0]; x <= ranges[0][1]; x++)
	{
		cellPos.x = (float)x * pTable->m_CellSize.x + pTable->m_Origin.x;
		for (y=ranges[1][0]; y <= ranges[1][1]; y++)
		{
			cellPos.y = (float)y * pTable->m_CellSize.y + pTable->m_Origin.y;
			for (z=ranges[2][0]; z <= ranges[2][1]; z++)
			{
				cellPos.z = (float)z * pTable->m_CellSize.z + pTable->m_Origin.z;

				distSqr = VEC_DISTSQR(cellPos, *pPos);
				if (distSqr < radiusSqr)
				{
					scale = 1.0f - ((float)sqrt(distSqr) / radius);

					pSample = &((LightSample*)pTable->m_pData)[z*pTable->m_ZStride + y*pTable->m_YStride + x];
					sample = *pSample;

					VEC_SET(newColor, (float)sample.r, (float)sample.g, (float)sample.b);
					VEC_ADDSCALED(newColor, newColor, *pColor, scale);
					VEC_CLAMP(newColor, 0.0f, 255.0f);

					sample.r = (DBYTE)newColor.x;
					sample.g = (DBYTE)newColor.y;
					sample.b = (DBYTE)newColor.z;
					*pSample = sample;
				}
			}
		}
	}
}


// A tree node that points to an end node of the object tree points
// to the other end node.
inline ObjectTreeNode* w_FixObjectTreeNode(ObjectTreeNode *pNode)
{
	if (pNode != g_pObjTreeIn && pNode != g_pObjTreeOut)
	{
		if (pNode->m_Sides[0] == g_pObjTreeIn)
			pNode->m_Sides[0] = g_pObjTreeOut;

		if (pNode->m_Sides[1] == g_pObjTreeOut)
			pNode->m_Sides[1] = g_pObjTreeIn;
	}

	return pNode;
}


// Makes the object tree of a BSP. Client 0x41ad60, server 0x10007890
// (server 0x100078d5 is w_FixObjectTreeNode; the Client row 0x41adb0 is
// inside this function).
void w_MakeObjectTree(WorldBsp *pBsp)
{
	ObjectTreeNode *pCur;

	pBsp->m_nObjNodes = w_CountObjectTreeNodes(pBsp->m_RootNode);
	pBsp->m_ObjNodes = (ObjectTreeNode*)dalloc(pBsp->m_nObjNodes * sizeof(ObjectTreeNode));

	pCur = pBsp->m_ObjNodes;
	pBsp->m_ObjRootNode = w_FixObjectTreeNode(w_MakeObjectTreeR(pBsp->m_RootNode, &pCur, g_pObjTreeOut));
}


// Client 0x41ade0, server 0x1000790a.
ObjectTreeNode* w_MakeObjectTreeR(Node *pNode, ObjectTreeNode **ppCur, ObjectTreeNode *pDefault)
{
	ObjectTreeNode *pRet;

	if (pNode == NODE_IN)
		return g_pObjTreeIn;

	if (pNode == NODE_OUT)
		return g_pObjTreeOut;

	if (pNode->m_pPoly->m_pSurface->m_Unknown_0x5a > 0)
		return pDefault;

	if (!pNode->m_pLeaf && pNode->m_Sides[1] != NODE_IN && pNode->m_Sides[0] == NODE_OUT)
		return w_FixObjectTreeNode(w_MakeObjectTreeR(pNode->m_Sides[1], ppCur, pDefault));

	pRet = *ppCur;
	(*ppCur)++;

	dl_TieOff(&pRet->m_Objects);
	pRet->m_pNode = pNode;
	pNode->m_pObjNode = pRet;
	pRet->m_Sides[0] = w_MakeObjectTreeR(pNode->m_Sides[0], ppCur, g_pObjTreeOut);
	pRet->m_Sides[1] = w_MakeObjectTreeR(pNode->m_Sides[1], ppCur, g_pObjTreeIn);
	return w_FixObjectTreeNode(pRet);
}


// The number of object tree nodes that w_MakeObjectTreeR makes.
// Client 0x41af00, server 0x100079bb.
DDWORD w_CountObjectTreeNodes(Node *pNode)
{
	DDWORD count;

	for (;;)
	{
		if (pNode == NODE_IN || pNode == NODE_OUT)
			return 0;

		if (pNode->m_pPoly->m_pSurface->m_Unknown_0x5a > 0)
			return 0;

		if (pNode->m_pLeaf || pNode->m_Sides[1] == NODE_IN || pNode->m_Sides[0] != NODE_OUT)
			break;

		pNode = pNode->m_Sides[1];
	}

	count = w_CountObjectTreeNodes(pNode->m_Sides[0]);
	count++;
	count += w_CountObjectTreeNodes(pNode->m_Sides[1]);
	return count;
}


// The load callback when the caller gives none. Server 0x10007a17 (the
// linker folds the Client copy into Client 0x402a70).
static void w_DefaultLoadCallback(void *pUser)
{
}


// Client 0x41af70, server 0x10007a18.
void w_DeleteWorld(MainWorld *pWorld)
{
	DLink *pListHead, *pCur, *pNext;
	WorldData *pData;

	if (!pWorld)
		return;

	dfree(pWorld->m_pInfoString);
	w_TermSurfaceEffects(pWorld);

	if (pWorld->m_WorldModels)
		dfree(pWorld->m_WorldModels);

	if (pWorld->m_pWorldBsp)
		w_DeleteWorldBsp(pWorld->m_pWorldBsp);

	if (WORLD_LIGHTGRID(pWorld)->m_pData)
		dfree(WORLD_LIGHTGRID(pWorld)->m_pData);

	if (pWorld->m_LightTable.m_pData)
		dfree(pWorld->m_LightTable.m_pData);

	pListHead = &pWorld->m_WorldDataList.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pNext)
	{
		pData = (WorldData*)pCur->m_pData;
		pNext = pCur->m_pNext;

		w_DeleteWorldBsp(pData->m_pOriginalBsp);
		w_DeleteWorldBsp(pData->m_pWorldBsp);
		dfree(pData);
	}

	dfree(pWorld);
}


#ifdef LT_CLIENT_BUILD

// Reads the info string of a world file. Client 0x41b020.
DRESULT w_GetWorldInfoString(DStream *pStream, char *pInfoString, DDWORD maxLen, DDWORD *pActualLen)
{
	DDWORD version, objectDataPos, blindDataPos, len;

	pStream->Read(&version, 4);
	if (version != WORLD_VERSION)
		return DE_INVALIDWORLDFILE;

	pStream->Read(&objectDataPos, 4);
	pStream->Read(&blindDataPos, 4);
	pStream->Read(&len, 4);

	if (maxLen == 0)
	{
		pInfoString[0] = 0;
	}
	else
	{
		if (len+1 > maxLen)
			len = maxLen - 1;

		pStream->Read(pInfoString, len);
		pInfoString[len] = 0;
	}

	if (pActualLen)
		*pActualLen = len;

	return DE_OK;
}


// Reads the light map data of one BSP. Client 0x41b130.
// NEAR: pBsp and pData are in other registers (retail: ebp and ebx).
static void w_LoadBspLightMaps(DStream *pStream, WorldBsp *pBsp)
{
	DBYTE *pData;
	DDWORD i, dataSize;
	DDWORD iPoly;
	WorldPoly *pPoly;
	DDWORD size;

	pStream->SeekTo(BSP_DATAPOS(pBsp));
	pStream->Read(&BSP_LMUNKNOWN(pBsp), 4);

	for (i=0; i < pBsp->m_nPolies; i++)
	{
		pStream->Read(&POLY_LMPLANEPOINT(pBsp->m_Polies[i]), sizeof(DVector));
	}

	pStream->Read(&dataSize, 4);
	pData = (DBYTE*)dalloc_z(dataSize);
	BSP_LMDATA(pBsp) = pData;
	pBsp->m_MemoryUse += dataSize;
#ifdef LITHTECH_MODERN
	g_WorldMemory += dataSize;	// M-B50: w_DeleteWorldBsp takes it away
#endif
	BSP_HASLIGHTMAPS(pBsp) = FALSE;

	for (iPoly=0; iPoly < pBsp->m_nPolies; iPoly++)
	{
		pPoly = pBsp->m_Polies[iPoly];
		if (pPoly->m_pSurface->m_Flags & SURF_LIGHTMAP)
		{
			DBYTE width, height;

			pStream->Read(&width, 1);
			pStream->Read(&height, 1);
			BSP_HASLIGHTMAPS(pBsp) |= (0 < height) | (0 < width);

			POLY_LMDATA(pPoly) = pData;
			*pData = width;
			pData++;
			*pData = height;

			size = (DDWORD)height * width * 2;
			pData++;
			pStream->Read(pData, size);
			pData += size;
		}
	}
}


// Reads the light maps of the world and its world models. Not zero if
// it fails. Client 0x41b0c0.
BOOL w_LoadLightMaps(MainWorld *pWorld, DStream *pStream)
{
	DDWORD i;

	w_LoadBspLightMaps(pStream, pWorld->m_pWorldBsp);

	for (i=0; i < pWorld->m_nWorldModels; i++)
	{
		w_LoadBspLightMaps(pStream, pWorld->m_WorldModels[i]->m_pWorldBsp);
	}

	if (pStream->ErrorStatus() != DE_OK)
	{
		w_FreeLightMaps(pWorld);
		return TRUE;
	}

	return FALSE;
}


// Client 0x41b270.
static void w_FreeBspLightMaps(WorldBsp *pBsp)
{
	DDWORD i;

	dfree(BSP_LMDATA(pBsp));
	BSP_LMDATA(pBsp) = DNULL;

	for (i=0; i < pBsp->m_nPolies; i++)
	{
		POLY_LMDATA(pBsp->m_Polies[i]) = DNULL;
	}
}


// Client 0x41b2b0.
void w_FreeLightMaps(MainWorld *pWorld)
{
	DDWORD i;

	w_FreeBspLightMaps(pWorld->m_pWorldBsp);

	// RETAIL BUG: w_LoadLightMaps loads the light maps of each world
	// model into m_pWorldBsp, but this frees the ones of m_pOriginalBsp.
	for (i=0; i < pWorld->m_nWorldModels; i++)
	{
#ifdef LITHTECH_MODERN
		w_FreeBspLightMaps(pWorld->m_WorldModels[i]->m_pWorldBsp);	// M-B50
#else
		w_FreeBspLightMaps(pWorld->m_WorldModels[i]->m_pOriginalBsp);
#endif
	}
}

#endif


// Terminates the surface effects of the world. Client 0x41b2f0, server
// 0x10007ab6.
void w_TermSurfaceEffects(MainWorld *pWorld)
{
	SurfaceEffectInst *pCur, *pNext;

	pCur = WORLD_EFFECTS(pWorld);
	while (pCur)
	{
		pNext = pCur->m_pNext;
		pCur->m_pEffect->TermEffect(pCur->m_pData);
		dfree(pCur);
		pCur = pNext;
	}

	WORLD_EFFECTS(pWorld) = DNULL;
}


// The world model with this name. Client 0x41b330, server 0x10007ae4.
WorldData* w_FindWorldModel(DLink *pListHead, char *pName)
{
	DLink *pCur;
	WorldData *pData;

	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pData = (WorldData*)pCur->m_pData;
		if (strcmp(pData->m_pOriginalBsp->m_WorldName, pName) == 0)
			return pData;
	}

	return DNULL;
}


// Moves the BSP of a world model to its transform. Client 0x41b3a0,
// server 0x10007b19 (the server calls MatVMul 0x10007c6a and MatVMul_3x3
// 0x10007cc6; the Client inlines them).
// The parentheses around m_Dist give the shipped x87 order of planePt
// (and, in server.dll, the order of the add of the plane address).
// NEAR (Client): in the inline matrix multiplies the x term loads its
// two operands the other way around, and the first loop addresses the
// source y through [edi+ecx+0x1c] (ours makes a pointer first).
void w_TransformWorldModel(WorldModelInstance *pInst, DMatrix *pMat)
{
	DDWORD i;
	WorldBsp *pSrc, *pDest;
	DVector planePt;

	// Note: the transform goes from m_pWorldBsp into m_pOriginalBsp
	// (the de_world.h names of the two pointers can be the wrong way
	// around).
	pDest = pInst->m_pWorldData->m_pOriginalBsp;
	pSrc = pInst->m_pWorldData->m_pWorldBsp;
	if (!pSrc || !pDest)
		return;

	// The node centers.
	for (i=0; i < pDest->m_nNodes; i++)
	{
		MatVMul(&pDest->m_Nodes[i].m_Center, pMat, &pSrc->m_Nodes[i].m_Center);
	}

	// The points.
	for (i=0; i < pDest->m_nPoints; i++)
	{
		MatVMul(&pDest->m_Points[i].m_Vec, pMat, &pSrc->m_Points[i].m_Vec);
	}

	// The planes.
	for (i=0; i < pDest->m_nPlanes; i++)
	{
		planePt.x = (pSrc->m_Planes[i].m_Dist) * pSrc->m_Planes[i].m_Normal.x;
		planePt.y = (pSrc->m_Planes[i].m_Dist) * pSrc->m_Planes[i].m_Normal.y;
		planePt.z = (pSrc->m_Planes[i].m_Dist) * pSrc->m_Planes[i].m_Normal.z;
		MatVMul_InPlace(pMat, &planePt);

		MatVMul_3x3(&pDest->m_Planes[i].m_Normal, pMat, &pSrc->m_Planes[i].m_Normal);
		pDest->m_Planes[i].m_Dist = VEC_DOT(planePt, pDest->m_Planes[i].m_Normal);
	}

	// The polygon centers.
	for (i=0; i < pDest->m_nPolies; i++)
	{
		MatVMul(&pDest->m_Polies[i]->m_Center, pMat, &pSrc->m_Polies[i]->m_Center);
	}
}


// The texture coordinates of each vertex of a polygon. Client 0x41b600,
// server 0x10007d19.
void w_SetupPolyTexCoords(WorldPoly *pPoly)
{
	SPolyVertex *pVert, *pEnd;
	DVector delta;
	Surface *pSurface;

	pVert = pPoly->m_Vertices;
	pEnd = pVert + (pPoly->m_nVertices + pPoly->m_nExtraVertices);
	while (pVert != pEnd)
	{
		pSurface = pPoly->m_pSurface;
		VEC_SUB(delta, pVert->m_Vertex->m_Vec, pSurface->m_Vectors[0]);
		VERT_TEXCOORDS(pVert)[0] = VEC_DOT(delta, pSurface->m_Vectors[1]);
		VERT_TEXCOORDS(pVert)[1] = VEC_DOT(delta, pPoly->m_pSurface->m_Vectors[2]);
		pVert++;
	}
}


// The portal with this name, or 0. Client 0x41b670, server 0x10007d84.
WorldPortal* w_FindPortal(WorldBsp *pBsp, char *pName)
{
	DDWORD i;

	for (i=0; i < pBsp->m_nUnknown_0x60; i++)
	{
		if (strcmp(((WorldPortal*)pBsp->m_Unknown_0x5c)[i].m_pName, pName) == 0)
			return &((WorldPortal*)pBsp->m_Unknown_0x5c)[i];
	}

	return DNULL;
}
