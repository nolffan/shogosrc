//------------------------------------------------------------------
//
//	FILE	  : de_world.h
//
//	PURPOSE	  : The world data that the objects and the collision
//              code use: the world BSP (WorldBsp), its nodes,
//              leaves, polygons, surfaces and planes, the object
//              tree of the BSP, the world model data (WorldData) and
//              the main world (MainWorld). de_mainworld.cpp loads
//              them (Client 0x418920.., server 0x10005b56..).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (world/src/de_world.h, de_mainworld.h). The layouts
//              are from the retail code (the proof is at each field).
//              The main proof is the BSP loader (server 0x10005f02,
//              "wb_Load" below): it reads each field from the file
//              and gives the size of each array element.
//
//------------------------------------------------------------------

#ifndef __DE_WORLD_H__
#define __DE_WORLD_H__


	#include "bdefs.h"


	class LTObject;			// de_objects.h
	class WorldBsp;
	class Node;
	class Leaf;
	class WorldPoly;


	// ---------------------------------------------------------------- //
	// Node flags (Node::m_Flags).
	// ---------------------------------------------------------------- //

	// The two static nodes NODE_IN and NODE_OUT have these flags. A
	// tree walk stops at a node with (m_Flags & (NF_IN|NF_OUT))
	// (server 0x10007f86: test byte [esi],3).
	#define NF_IN			1
	#define NF_OUT			2

	// wb_Load sets this flag on each node of the file (server 0x10006871:
	// mov dword [ebx],8). The meaning is not known.
	#define NF_UNKNOWN8		8


	// ---------------------------------------------------------------- //
	// Vertices, planes, surfaces and polygons.
	// ---------------------------------------------------------------- //

	// One point of the world. wb_Load reads 3 floats for each point
	// into an array of 16-byte elements (server 0x10006ae3..0x10006b1d,
	// alloc count<<4 at 0x10006216).
	struct Vertex
	{
		DVector		m_Vec;				// +0x00 (wb_Load 0x10006aee)
		DDWORD		m_Unknown_0xc;		// +0x0c not known
	};
	typedef char __check_Vertex[(sizeof(Vertex) == 0x10) ? 1 : -1];


	// One vertex of a polygon. The polygon keeps an array of these
	// after its fixed part (WorldPoly::m_Vertices).
	struct SPolyVertex
	{
		Vertex		*m_Vertex;			// +0x00 (wb_Load 0x100067ce: m_Points + index*16)
		DBYTE		m_Unknown_0x4[0x10];// +0x04 not known
		DBYTE		m_Color[4];			// +0x14 wb_Load reads +0x16, +0x15, +0x14 from the
										//       file and sets +0x17 to 0xFF (0x100067d4..0x10006808)
	};
	typedef char __check_SPolyVertex[(sizeof(SPolyVertex) == 0x18) ? 1 : -1];


	// A surface (0x5C bytes: wb_Load alloc count*0x5c, server 0x1000624c).
	class Surface
	{
	public:
		// wb_Load reads six vectors here (server 0x10006589..0x100065d3).
		// They are probably the texture and light map vectors. The
		// names are not known.
		DVector		m_Vectors[6];		// +0x00
		DDWORD		m_Unknown_0x48;		// +0x48 not known
		DPlane		*m_pPlane;			// +0x4c (wb_Load 0x10006609: m_Planes + index*16)
		DDWORD		m_Flags;			// +0x50 read as 4 bytes (wb_Load 0x1000660c) name ours
		D_WORD		m_Unknown_0x54;		// +0x54 read as 2 bytes (wb_Load 0x10006706)
		D_WORD		m_Unknown_0x56;		// +0x56 read as 2 bytes (wb_Load 0x100065dd)
		DBYTE		m_Unknown_0x58[2];	// +0x58 not known
		DBYTE		m_Unknown_0x5a;		// +0x5a read as 1 byte (wb_Load 0x1000661a). A node
										//       with a polygon on a surface where this is not 0
										//       does not get an object tree node (server 0x1000793e).
		DBYTE		m_Unknown_0x5b;		// +0x5b not known
	};
	typedef char __check_Surface[(sizeof(Surface) == 0x5c) ? 1 : -1];


	// A polygon. The size is not fixed: 0x44 bytes, then
	// (m_nVertices + m_nExtraVertices) SPolyVertex, aligned to 4 bytes
	// (wb_Load server 0x100061c5, 0x10006370: (a+b)*0x18 + 0x44). The
	// polygons are in one block (WorldBsp::m_PolyData).
	class WorldPoly
	{
	public:
		DVector		m_Center;			// +0x00 (ClipPolyIntoBox server 0x10001a6d) name ours
		float		m_Radius;			// +0x0c (ClipPolyIntoBox server 0x10001a73) name ours
		Surface		*m_pSurface;		// +0x10 (wb_Load 0x10006787: m_Surfaces + index*0x5c)
		DBYTE		m_Unknown_0x14[0x2c];// +0x14 not known
		D_WORD		m_nVertices;		// +0x40 (wb_Load 0x10006349)
		D_WORD		m_nExtraVertices;	// +0x42 (wb_Load 0x10006354) name ours
		SPolyVertex	m_Vertices[1];		// +0x44 (wb_Load 0x100067c5)
	};


	// ---------------------------------------------------------------- //
	// The BSP tree.
	// ---------------------------------------------------------------- //

	// A list of leaves that a leaf can see (the PVS). The data is in
	// one block (WorldBsp::m_LeafListData). 8 bytes: wb_Load alloc
	// count<<3 (server 0x1000627e).
	struct LeafList
	{
		D_WORD		m_Unknown_0x0;		// +0x00 (wb_Load 0x10006435)
		D_WORD		m_nBytes;			// +0x02 (wb_Load 0x10006449; the size of m_pData)
		DBYTE		*m_pData;			// +0x04 (wb_Load 0x10006452: m_LeafListData + offset)
	};
	typedef char __check_LeafList[(sizeof(LeafList) == 0x8) ? 1 : -1];


	// A leaf (0x30 bytes: wb_Load alloc count*0x30, server 0x10006236).
	class Leaf
	{
	public:
		DBYTE		m_Unknown_0x0[0x10];// +0x00 not known
		LeafList	*m_LeafLists;		// +0x10 (wb_Load 0x100063c7, 0x10006417)
		DLink		m_Unknown_0x14;		// +0x14 a list head; wb_Load ties it off (0x100063c1).
		WorldPoly	**m_Polies;			// +0x20 (wb_Load 0x100064b5: into m_LeafPolyRefs)
		D_WORD		m_nPolies;			// +0x24 (wb_Load 0x100064a7)
		D_WORD		m_Unknown_0x26;		// +0x26 not known
		DDWORD		m_Unknown_0x28;		// +0x28 read as 4 bytes (wb_Load 0x100064f0)
		D_WORD		m_nLeafLists;		// +0x2c (wb_Load 0x10006410; 0xFFFF in the file:
										//       copy the lists of another leaf)
		D_WORD		m_Unknown_0x2e;		// +0x2e not known
	};
	typedef char __check_Leaf[(sizeof(Leaf) == 0x30) ? 1 : -1];


	// A node of the BSP (0x34 bytes: wb_Load alloc count*0x34, server
	// 0x10006221; the HPOLY index divides by 0x34, PhysicsLT::GetStandingOn
	// server 0x1000edfa).
	class Node
	{
	public:
		// server 0x10007ef9 (thiscall, ret 4): it sets m_Flags to the
		// parameter and all other fields to 0. The static nodes NODE_IN
		// and NODE_OUT use it (server 0x10007eec, 0x10007f38). It is
		// inline: Client.exe expands it in the static initializers of
		// de_objects.cpp (0x41b8f0, 0x41b950).
		Node(DDWORD flags)
		{
			m_Flags = flags;
			m_pPoly = 0;
			m_pPlane = 0;
			m_PlaneType = 0;
			m_pLeaf = 0;
			m_pWorldBsp = 0;
			m_Center.x = m_Center.y = m_Center.z = 0.0f;
			m_Radius = 0.0f;
			m_pObjNode = 0;
			m_Sides[0] = m_Sides[1] = 0;
		}

		DDWORD		m_Flags;			// +0x00 NF_ flags (wb_Load 0x10006871: = 8)
		WorldPoly	*m_pPoly;			// +0x04 (wb_Load 0x1000692c)
		DPlane		*m_pPlane;			// +0x08 (wb_Load 0x10006885; GetStandingOn 0x1000eda8)
		D_WORD		m_PlaneType;		// +0x0c 0..5: the plane is on an axis (+x -x +y -y
										//       +z -z), 6: other (wb_Load 0x1000688f..0x10006910)
		D_WORD		m_Unknown_0xe;		// +0x0e not known
		Leaf		*m_pLeaf;			// +0x10 0 or m_Leafs + index*0x30 (wb_Load 0x10006955)
		WorldBsp	*m_pWorldBsp;		// +0x14 the owner (wb_Load 0x1000686b;
										//       GetStandingOn 0x1000eda5)
		DVector		m_Center;			// +0x18 (wb_Load 0x100069a1; WorldModel GetRadius
										//       server 0x1001a285 returns &root->m_Center)
		float		m_Radius;			// +0x24 (wb_Load 0x100069b5; server 0x1001a2a7)
		struct ObjectTreeNode *m_pObjNode;	// +0x28 (server 0x1000799b)
		Node		*m_Sides[2];		// +0x2c (wb_Load 0x10006962..0x1000698d: node index,
										//       -1 = NODE_IN, -2 = NODE_OUT, server 0x10006cc4)
	};
	typedef char __check_Node[(sizeof(Node) == 0x34) ? 1 : -1];

	// The two end nodes of the BSP. Server: the Node objects are at
	// 0x1004dcb8 and 0x1004dcf0 (.bss), the pointers at 0x100467e4 and
	// 0x100467e8 (.data). The names of the objects are ours.
	extern Node *NODE_IN;
	extern Node *NODE_OUT;


	// The object tree (name ours). For each BSP node that has no leaf,
	// wb_MakeObjectTree (server 0x1000790a) makes one of these. The
	// objects link into the list of the smallest node that contains
	// their sphere (obj_LinkIntoWorld, server 0x1000823f). 0x18 bytes:
	// alloc count*0x18 (server 0x10007898).
	struct ObjectTreeNode
	{
		DLink		m_Objects;			// +0x00 the head of the LTObject::m_WorldLink list
										//       (tie-off 0x10007980; insert 0x10008271)
		Node		*m_pNode;			// +0x0c the BSP node (server 0x10007984; the plane
										//       is m_pNode->m_pPlane, 0x100082ba)
		ObjectTreeNode *m_Sides[2];		// +0x10 front/back (server 0x10007996, 0x100079a8)
	};
	typedef char __check_ObjectTreeNode[(sizeof(ObjectTreeNode) == 0x18) ? 1 : -1];

	// The end nodes of the object tree. Server: the pointers are at
	// 0x10046754 and 0x10046758 (.data); they point to 0x1004dc68 and
	// 0x1004dc80. Names ours.
	extern ObjectTreeNode *g_pObjTreeIn;
	extern ObjectTreeNode *g_pObjTreeOut;


	// A grid over the world (name ours). wb_Load reads it last (server
	// 0x10006b37..0x10006c03). NOLF's reconstruction has the same
	// structure (worldbsp.h, CWorldSub108).
	struct WorldGridCell
	{
		D_WORD		*m_pData;			// +0x00 (alloc m_nData*6, server 0x10006bb3)
		D_WORD		m_nData;			// +0x04 (server 0x10006b9b)
		D_WORD		m_Unknown_0x6;		// +0x06 (server 0x10006ba9)
	};

	struct WorldGrid
	{
		DVector		m_vCell;			// +0x00 (read after the counts, 0x10006b7a)
		DVector		m_vOrigin;			// +0x0c (0x10006b84)
		DDWORD		m_nCountX;			// +0x18 (the three counts are read first, 0x10006b3f)
		DDWORD		m_nCountY;			// +0x1c
		DDWORD		m_nCountZ;			// +0x20
		DDWORD		m_nSliceStride;		// +0x24 = X*Y (0x10006b51)
		DDWORD		m_nCells;			// +0x28 = X*Y*Z (0x10006b5c)
		WorldGridCell *m_pCells;		// +0x2c (alloc m_nCells*8, 0x10006b6a)
	};
	typedef char __check_WorldGrid[(sizeof(WorldGrid) == 0x30) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// The world BSP.
	// ---------------------------------------------------------------- //

	// One BSP: the main world or one world model. 0x168 bytes: wb_Load
	// allocates it (server 0x10005f2c: push 0x168; call 0x10007ea5).
	class WorldBsp
	{
	public:
		DDWORD		m_MemoryUse;		// +0x00 the total of the allocations (0x100062f5)
		DDWORD		m_Unknown_0x4;		// +0x04 read as 4 bytes (0x10005fb1)
		DPlane		*m_Planes;			// +0x08 16 bytes each (0x1000625d)
		DDWORD		m_nPlanes;			// +0x0c (0x10006304)
		Node		*m_Nodes;			// +0x10 0x34 bytes each (0x10006221)
		DDWORD		m_nNodes;			// +0x14 (0x10006024)
		ObjectTreeNode *m_ObjNodes;		// +0x18 (wb_MakeObjectTree caller 0x100078a7)
		DDWORD		m_nObjNodes;		// +0x1c (0x10007898)
		Surface		*m_Surfaces;		// +0x20 0x5c bytes each (0x1000626a)
		DDWORD		m_nSurfaces;		// +0x24 (0x10006307)
		LeafList	*m_LeafLists;		// +0x28 8 bytes each (0x1000628c)
		DDWORD		m_nLeafLists;		// +0x2c (0x10006017)
		Leaf		*m_Leafs;			// +0x30 0x30 bytes each (0x10006249)
		DDWORD		m_nLeafs;			// +0x34 (0x100062fe)
		WorldPoly	**m_LeafPolyRefs;	// +0x38 4 bytes each (0x1000627e) name ours
		DDWORD		m_nLeafPolyRefs;	// +0x3c (0x10006031)
		DDWORD		m_LeafListDataSize;	// +0x40 (0x1000630d)
		Node		*m_RootNode;		// +0x44 (0x10006c2c)
		ObjectTreeNode *m_ObjRootNode;	// +0x48 (0x100078cc) name ours
		WorldPoly	**m_Polies;			// +0x4c (0x10006232)
		DDWORD		m_nPolies;			// +0x50 (0x100062f9)
		Vertex		*m_Points;			// +0x54 16 bytes each (0x10006216)
		DDWORD		m_nPoints;			// +0x58 (0x100062f0)
		// 0x24 bytes each (alloc count*0x24, 0x100062a0). Each has a name
		// (+0x00, char*), a WORD (+0x04), its index (+0x08, WORD) and two
		// vectors (+0x0c, +0x18) (0x10006a49..0x10006ad1). They are
		// probably the portals (ServerDE::GetPortalFlags). Not proven.
		void		*m_Unknown_0x5c;	// +0x5c
		DDWORD		m_nUnknown_0x60;	// +0x60 (0x10005fda)
		char		*m_TextureNameData;	// +0x64 (0x10006112)
		char		**m_TextureNames;	// +0x68 (0x10006124)
		DDWORD		m_nTextures;		// +0x6c (0x10006104)
		char		m_WorldName[100];	// +0x70 read as 100 bytes (0x10005fa1)
		DBYTE		m_Unknown_0xd4[4];	// +0xd4 not known
		// The world model object that uses this BSP, one for each side:
		// [0] client, [1] server. PhysicsLT::GetStandingOn reads
		// m_WorldModels[x] with x at +4 of the
		// PhysicsLT object (server 0x1000ede4..0x1000edea).
		LTObject	*m_WorldModels[2];	// +0xd8
		DVector		m_MinBox;			// +0xe0 (0x10006087)
		DVector		m_MaxBox;			// +0xec (0x10006096)
		DVector		m_MinBoxExpanded;	// +0xf8 m_MinBox - a constant (0x100060c0) name ours
		DVector		m_MaxBoxExpanded;	// +0x104 m_MaxBox + a constant (0x100060d9) name ours
		DDWORD		m_Unknown_0x110;	// +0x110 the first 4 bytes read (0x10005f92)
		DBYTE		m_Unknown_0x114[8];	// +0x114 not known
		DVector		m_WorldTranslation;	// +0x11c (0x100060a5; the world model transform
										//       server 0x10008355)
		DBYTE		m_Unknown_0x128[4];	// +0x128 not known
		D_WORD		m_Index;			// +0x12c the world model index (server 0x10005d0d;
										//       the high word of an HPOLY, 0x1000ee01)
		D_WORD		m_Unknown_0x12e;	// +0x12e not known
		char		*m_PolyData;		// +0x130 all the polygons (0x100061f2)
		DBYTE		*m_LeafListData;	// +0x134 (0x10006271)
		WorldGrid	m_Grid;				// +0x138 (0x10006b37) name ours
	};
	typedef char __check_WorldBsp[(sizeof(WorldBsp) == 0x168) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// World models and the main world.
	// ---------------------------------------------------------------- //

	// The data of one world model: the BSP as it is in the file, and a
	// second copy that the engine moves. 0x14 bytes (alloc, server
	// 0x10005d60). The main world keeps them in a list.
	class WorldData
	{
	public:
		WorldBsp	*m_pOriginalBsp;	// +0x00 (server 0x10005d07; the GetRadius of a
										//       world model, 0x1001a28f)
		WorldBsp	*m_pWorldBsp;		// +0x04 (server 0x10005d00; the world model
										//       transform, 0x10008355)
		DLink		m_Link;				// +0x08 m_pData = this (server 0x10005d6b)
	};
	typedef char __check_WorldData[(sizeof(WorldData) == 0x14) ? 1 : -1];


	// The light grid of the main world (the LithTech 2.x name). One
	// 4-byte sample (b, g, r, a) for each cell. 0x48 bytes. The reader is
	// w_DoLightLookup (Client 0x405470, clientde_impl.cpp).
	struct LightTable
	{
		DBYTE		*m_pData;			// +0x00 (Client 0x405590)
		DDWORD		m_Unknown_0x4;		// +0x04 not known
		int			m_YStride;			// +0x08 cells (Client 0x405555)
		DDWORD		m_Unknown_0xc[2];	// +0x0c not known
		int			m_MaxX;				// +0x14 (Client 0x4054eb)
		int			m_MaxY;				// +0x18 (Client 0x405502)
		int			m_MaxZ;				// +0x1c (Client 0x405515)
		int			m_ZStride;			// +0x20 cells (Client 0x405558)
		DVector		m_CellSize;			// +0x24 not read by the client
		DVector		m_InvCellSize;		// +0x30 (Client 0x4054a1)
		DVector		m_Origin;			// +0x3c (Client 0x40548a)
	};
	typedef char __check_LightTable[(sizeof(LightTable) == 0x48) ? 1 : -1];


	// The main world (de_mainworld.cpp). 0xCC bytes: alloc and memset
	// (server 0x10005bd7..0x10005bed).
	class MainWorld
	{
	public:
		DDWORD		m_Unknown_0x0;		// +0x00 not known
		// The BSP of the world (HPOLY world index 0xFFFF: ClientDE
		// GetPolyTextureFlags Client 0x40528f; GetPointStatus 0x405367).
		WorldBsp	*m_pWorldBsp;		// +0x04
		DBYTE		m_Unknown_0x8[0x24];// +0x08 not known
		LightTable	m_LightTable;		// +0x2c (ClientDE GetPointShade Client 0x4053c3)
		DVector		m_MinBox;			// +0x74 (server 0x10005e1a)
		DVector		m_MaxBox;			// +0x80 (server 0x10005e28)
		DBYTE		m_Unknown_0x8c[0x14];// +0x8c not known
		WorldData	**m_WorldModels;	// +0xa0 (alloc count*4, server 0x10005d42)
		DDWORD		m_nWorldModels;		// +0xa4 (server 0x10005d4b)
		DList		m_WorldDataList;	// +0xa8 (count +0xa8, head +0xac, tie-off 0x10005bf3)
		char		*m_pInfoString;		// +0xb8 the world info string (server 0x10005c1d)
		DBYTE		m_Unknown_0xbc[0x10];// +0xbc not known
	};
	typedef char __check_MainWorld[(sizeof(MainWorld) == 0xcc) ? 1 : -1];


	// impl_common.cpp: TRUE if the point is inside the BSP (the 3.x
	// name is ic_IsPointInsideWorld). Client 0x427570, server 0x1000f238.
	BOOL	w_IsPointInsideBSP(Node *pRoot, DVector *pPoint);

	// impl_common.cpp: where the sphere is to the BSP (name ours).
	// Client 0x4274c0, server 0x1000f1b1.
	DDWORD	w_GetSphereStatus(Node *pRoot, DVector *pCenter, float radius);


	// ---------------------------------------------------------------- //
	// de_mainworld.cpp and parse_world_info.cpp (names ours, after
	// LithTech 3.x). The files that use them give the structures
	// below (clientshell.cpp, servermgr.cpp, shellnet.cpp,
	// serverde_impl.cpp: the layouts are not the same in all files).
	// ---------------------------------------------------------------- //

	struct WorldLoadInfo;		// the parameters of w_LoadWorld (0x14 bytes)
	struct WorldPortal;			// a portal of a WorldBsp
	class WorldModelInstance;	// de_objects.h

	// Loads the world file. Client 0x418980, server 0x10005b92.
	DRESULT		w_LoadWorld(WorldLoadInfo *pInfo);

	// Client 0x41af70, server 0x10007a18.
	void		w_DeleteWorld(MainWorld *pWorld);

	// Reads the info string of a world file. Client 0x41b020.
	DRESULT		w_GetWorldInfoString(DStream *pStream, char *pInfoString, DDWORD maxLen, DDWORD *pActualLen);

	// The light maps of the client (LT_CLIENT_BUILD only). Client
	// 0x41b0c0, 0x41b2b0.
	BOOL		w_LoadLightMaps(MainWorld *pWorld, DStream *pStream);
	void		w_FreeLightMaps(MainWorld *pWorld);

	// Finds a world model of the world by name. Client 0x41b330,
	// server 0x10007ae4.
	WorldData*	w_FindWorldModel(DLink *pListHead, char *pName);

	// Client 0x41b3a0, server 0x10007b19.
	void		w_TransformWorldModel(WorldModelInstance *pWorldModel, DMatrix *pTransform);

	// Client 0x41b600, server 0x10007d19.
	void		w_SetupPolyTexCoords(WorldPoly *pPoly);

	// The portal with this name, or 0. Client 0x41b670, server
	// 0x10007d84.
	WorldPortal*	w_FindPortal(WorldBsp *pWorldBsp, char *pName);

	// parse_world_info.cpp: the "AmbientLight" key of the world info
	// string. Client 0x440630, server 0x1001b11d.
	BOOL		w_GetAmbientLight(char *pInfoString, DVector *pColor);


#endif  // __DE_WORLD_H__
