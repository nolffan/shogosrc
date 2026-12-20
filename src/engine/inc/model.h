//------------------------------------------------------------------
//
//	FILE	  : model.h
//
//	PURPOSE	  : The model of the engine: the structures that a model
//              file (.abc, "MonolithExport Model File v6") gives, and
//              the functions of model.cpp.
//
//	NOTE	  : Ours. Each offset and size is proven by the code of
//              model.cpp (Client 0x434270..0x436b45, server
//              0x1001365d..0x100151a5). The names follow the model
//              library of LithMayaExport (1999, the same model
//              generation; lithtools talon/src/LT2/tools/LithMayaExport/
//              model.h), where the fields are the same. Shogo's Model
//              has a DLink of the users at +0x34 and three more dwords
//              than that library before the vertices.
//
//              animtracker.cpp and impl_common.cpp have their own
//              short copies of Model and ModelAnim: they can include
//              this header at integration.
//
//------------------------------------------------------------------

#ifndef __MODEL_H__
#define __MODEL_H__


	// Includes....
	#include "bdefs.h"


	class Model;
	struct ModelNode;
	struct ModelAnim;
	struct AnimNode;
	struct AnimKeyFrame;
	struct LTAnimTracker;	// de_objects.h

	// The function of a key (the same typedef as de_objects.h).
	typedef void (*StringKeyCallback)(LTAnimTracker *pTracker, AnimKeyFrame *pFrame);


	// AnimKeyFrame::m_KeyType (animtracker.cpp).
	#define KEYTYPE_POSITION	0
	#define KEYTYPE_CALLBACK	1


	// ModelNode::m_Flags.
	#define MNODE_REMOVABLE		(1<<0)
	#define MNODE_TRIS			(1<<1)
	#define MNODE_DEFORMATION	(1<<2)	// Its vertices are animated (model_CountNodes Client 0x4356b4).


	// One string of a model (model_AddString Client 0x436890): strlen
	// + 8 bytes, the newest first in Model::m_StringList.
	struct ModelString
	{
		ModelString		*m_pNext;			// +0x00
		char			m_String[4];		// +0x04
	};


	// A vertex: 0x1c bytes (model_LoadGeometry Client 0x434cbc).
	struct ModelVert
	{
		DVector			m_Vec;				// +0x00 in the space of its node
		float			m_u, m_v;			// +0x0c (model_SetupVertexUVs Client 0x4342c0)
		char			m_Normal[3];		// +0x14 compressed (x 127)
		DBYTE			m_iNode;			// +0x17 the index of its node
		D_WORD			m_Replacements[2];	// +0x18 the LOD collapse targets
	};

	typedef char __check_ModelVert[(sizeof(ModelVert) == 0x1c) ? 1 : -1];


	// A triangle: 10 bytes (model_LoadGeometry Client 0x434b28).
	struct ModelTri
	{
		D_WORD			m_Indices[3];		// +0x00 into Model::m_Verts
		char			m_Normal[3];		// +0x06 compressed (x 127)
		DBYTE			m_iNode;			// +0x09 the node of its first vertex (Client 0x434da6)
	};


	// The texture coordinates of the three corners of a triangle:
	// 0x18 bytes (Model::m_TriUVs, Model::m_GenTriUVs).
	struct UVPair
	{
		float			u, v;
	};

	struct ModelTriUVs
	{
		UVPair			m_UVs[3];
	};


	// The transform of a node at one key frame: 0x1c bytes
	// (model_LoadAnimNode Client 0x435143).
	struct NodeKeyFrame
	{
		DVector			m_Translation;		// +0x00
		float			m_Quaternion[4];	// +0x0c x, y, z, w
	};


	// One key frame of an animation: 0x2c bytes (model_LoadAnim
	// Client 0x434fc1).
	struct AnimKeyFrame
	{
		DDWORD			m_Time;				// +0x00 in ms
		DVector			m_vMin;				// +0x04 the bounding box
		DVector			m_vMax;				// +0x10
		char			*m_pString;			// +0x1c the command string (model_AddString)
		DBYTE			m_KeyType;			// +0x20 KEYTYPE_; = 0 at the load (Client 0x401396)
		DBYTE			m_Unknown_0x21[3];	// +0x21
		StringKeyCallback	m_pCallback;	// +0x24 (Client 0x4013a7)
		DDWORD			m_Unknown_0x28;		// +0x28
	};

	typedef char __check_AnimKeyFrame2[(sizeof(AnimKeyFrame) == 0x2c) ? 1 : -1];


	// A node of the model: 0x38 bytes (the stride of
	// model_LoadNode Client 0x434ed5).
	struct ModelNode
	{
		char			*m_pName;			// +0x00 (model_AddString)
		DVector			m_vMin;				// +0x04
		DVector			m_vMax;				// +0x10
		DDWORD			m_Unknown_0x1c;		// +0x1c
		D_WORD			*m_DefVertices;		// +0x20 the vertices that it animates
		DDWORD			m_nDefVertices;		// +0x24
		DDWORD			m_Unknown_0x28;		// +0x28
		D_WORD			m_NodeIndex;		// +0x2c (model_FillFlatNodeList Client 0x435714)
		DBYTE			m_Flags;			// +0x2e MNODE_
		DBYTE			m_Unknown_0x2f;		// +0x2f
		ModelNode		*m_Children;		// +0x30
		DDWORD			m_nChildren;		// +0x34
	};

	typedef char __check_ModelNode[(sizeof(ModelNode) == 0x38) ? 1 : -1];


	// The track of one node in one animation: 0x34 bytes (the stride
	// of model_LoadAnimNode Client 0x435256).
	struct AnimNode
	{
		ModelNode		*m_pNode;			// +0x00
		ModelAnim		*m_pAnim;			// +0x04
		DBYTE			*m_pDefVertexData;	// +0x08 3 bytes for each animated vertex at each key frame
		DDWORD			m_Unknown_0x0c;		// +0x0c
		DVector			m_DefScale;			// +0x10 a vertex is byte * m_DefScale + m_DefTranslation
		DVector			m_DefTranslation;	// +0x1c
		NodeKeyFrame	*m_KeyFrames;		// +0x28 one for each AnimKeyFrame
		AnimNode		*m_pParent;			// +0x2c
		AnimNode		*m_Children;		// +0x30 m_pNode->m_nChildren of them
	};

	typedef char __check_AnimNode[(sizeof(AnimNode) == 0x34) ? 1 : -1];


	// An animation: 0x74 bytes (the stride of Model::m_Anims, Client
	// 0x4345da).
	struct ModelAnim
	{
		char			*m_pName;			// +0x00 (model_AddString)
		DDWORD			m_AnimTime;			// +0x04
		DVector			m_vDims;			// +0x08 half of the box (the AnimDims chunk)
		AnimNode		**m_DefAnimNodes;	// +0x14 the nodes with MNODE_DEFORMATION
		DVector			m_vMin;				// +0x18
		DVector			m_vMax;				// +0x24
		float			m_Radius;			// +0x30 (model_LoadAnim Client 0x434faf)
		AnimKeyFrame	*m_KeyFrames;		// +0x34
		DDWORD			m_nKeyFrames;		// +0x38
		AnimNode		**m_AnimNodes;		// +0x3c one for each node, by index
		AnimNode		m_RootNode;			// +0x40
	};

	typedef char __check_ModelAnim2[(sizeof(ModelAnim) == 0x74) ? 1 : -1];


	// The model: 0xfc bytes (model_Create Client 0x435321).
	class Model
	{
	public:
		DLink			m_Link;				// +0x00 m_pData is the model
		char			*m_pFilename;		// +0x0c = g_EmptyString
		DDWORD			m_GeometryMemory;	// +0x10 (g_ModelGeometryMemory)
		DDWORD			m_AnimationMemory;	// +0x14 (g_ModelAnimationMemory)
		DVector			m_vMin;				// +0x18 the box of all the animations
		DVector			m_vMax;				// +0x24
		float			m_Radius;			// +0x30
		DLink			m_ObjectRefs;		// +0x34 the users: model_Delete calls them (Client 0x4353be)
		DDWORD			m_Unknown_0x40;		// +0x40
		DDWORD			m_Unknown_0x44;		// +0x44
		ModelNode		m_RootNode;			// +0x48
		ModelNode		**m_FlatNodeList;	// +0x80
		DDWORD			m_nNodes;			// +0x84
		ModelNode		**m_DefNodes;		// +0x88 the nodes with MNODE_DEFORMATION
		DDWORD			m_nDefNodes;		// +0x8c
		DDWORD			m_nDWordNodes;		// +0x90 (m_nNodes + 3) / 4
		DDWORD			m_nVerts;			// +0x94
		ModelVert		*m_Verts;			// +0x98
		DDWORD			m_nNormalVerts;		// +0x9c the vertices at full detail
		DDWORD			m_nTris;			// +0xa0
		ModelTri		*m_Tris;			// +0xa4
		ModelTriUVs		*m_TriUVs;			// +0xa8 one for each triangle (the file)
		ModelTriUVs		*m_GenTriUVs;		// +0xac one for each triangle (model_CalcTriUVs)
		DDWORD			m_nLODs;			// +0xb0
		float			m_LODStartDist;		// +0xb4 = 200 ("LODSTARTDIST")
		float			m_LODIncrement;		// +0xb8 = 7 ("LODINCREMENT")
		float			m_LODMaxDist;		// +0xbc = 200000 ("LODMAXDIST")
		float			m_MipmapDistAdd;	// +0xc0 = 0 ("MIPMAPDISTADD")
		D_WORD			*m_VertexStartNum;	// +0xc4 m_nLODs + 1 of them
		DMatrix			*m_Transforms;		// +0xc8 one for each node
		DDWORD			m_nTransforms;		// +0xcc
		char			*m_CommandString;	// +0xd0 (the Header chunk)
		ModelString		*m_StringList;		// +0xd4
		float			m_DrawIndexedDist;	// +0xd8 = 500 ("DrawIndexedDist")
		DDWORD			*m_TriStripDWords;	// +0xdc (the TriStrips chunk)
		DDWORD			m_nTriStripDWords;	// +0xe0
		D_WORD			*m_TriStripWords;	// +0xe4
		DDWORD			m_nTriStripWords;	// +0xe8
		ModelTri		**m_TriStripTris;	// +0xec
		DDWORD			m_nTriStripTris;	// +0xf0
		ModelAnim		*m_Anims;			// +0xf4
		DDWORD			m_nAnims;			// +0xf8
	};

	typedef char __check_Model[(sizeof(Model) == 0xfc) ? 1 : -1];


	// What all the models use (memorywatch.cpp prints them).
	extern DDWORD g_ModelGeometryMemory;	// Client 0x48bde0
	extern DDWORD g_ModelAnimationMemory;	// Client 0x48bde4


	// The functions of model.cpp (names ours).
	Model*		model_Load(DStream *pStream);
	Model*		model_Create();
	void		model_Delete(Model *pModel);
	char*		model_AddString(Model *pModel, char *pString);
	ModelAnim*	model_FindAnim(Model *pModel, char *pName);
	void		model_SetupNodeTransforms(Model *pModel, ModelAnim *pAnim1, ModelAnim *pAnim2,
					DDWORD iKey1, DDWORD iKey2, float t, DMatrix *pMats);
	void		model_GetNodeTransform(Model *pModel, ModelAnim *pAnim1, ModelAnim *pAnim2,
					DDWORD iKey1, DDWORD iKey2, float t, DDWORD iNode, DMatrix *pMat, DMatrix *pOut);


#endif  // __MODEL_H__
