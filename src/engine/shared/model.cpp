//------------------------------------------------------------------
//
//	FILE	  : model.cpp
//
//	PURPOSE	  : The models: the load of a model file ("MonolithExport
//              Model File v6": the chunks Header, Geometry, Nodes,
//              Animation, AnimDims and TriStrips), the node lists, the
//              transforms of the nodes at a time of an animation, and
//              the string list of a model.
//
//	NOTE	  : In both binaries. Client.exe 0x434270..0x436b45,
//              server.dll 0x1001365d..0x100151a5. SPLIT.md gave server
//              0x100135c3..0x1001365d to this file too: that is
//              lttimer.cpp. All the names are ours. Many functions are
//              the same as the model library of LithMayaExport (1999;
//              lithtools talon/src/LT2/tools/LithMayaExport/model_ops.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "model.h"


// Defined in other files (to headers at integration)


	// objectmgr.cpp (name ours). Calls the callbacks of each link of the
	// list. Client 0x43ee70, server 0x1001a142.
	DRESULT	om_NotifyObjectRefs(DLink *pListHead, DDWORD a1, void *a2);

	// concommand.cpp. Client 0x415010, server 0x1000469d.
	int		cp_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs);


// Internal functions (names ours).
void		model_SetupVertexUVs(Model *pModel);
BOOL	model_LoadFile(Model *pModel, DStream *pStream);
void		model_CalcTriUVs(Model *pModel, DDWORD iAnim, DDWORD iKey);
void		model_LoadGeometry(Model *pModel, DStream *pStream);
void		model_LoadNode(Model *pModel, ModelNode *pNode, DStream *pStream);
void		model_LoadAnim(Model *pModel, ModelAnim *pAnim, DStream *pStream);
void		model_LoadAnimNode(Model *pModel, ModelAnim *pAnim, AnimNode *pNode,
					AnimNode *pParent, ModelNode *pModelNode, DStream *pStream);
BOOL	model_FindChunk(DStream *pStream, char *pName);
void		model_TermNode(ModelNode *pNode);
void		model_TermAnimNode(AnimNode *pNode);
void		model_SetupFlatNodeList(Model *pModel);
DDWORD	model_CountNodes(ModelNode *pNode, BOOL bDeformationOnly);
void		model_FillFlatNodeList(Model *pModel, ModelNode *pNode, DDWORD *pCurIndex);
void		model_SetupDefNodeList(Model *pModel);
void		model_FillDefNodeList(Model *pModel, ModelNode *pNode, DDWORD *pCurIndex);
void		model_SetupAnimNodeList(Model *pModel, ModelAnim *pAnim);
void		model_FillAnimNodeList(ModelAnim *pAnim, AnimNode *pNode, DDWORD *pCurIndex);
void		model_SetupAnimDefNodeList(Model *pModel, ModelAnim *pAnim);
void		model_FillAnimDefNodeList(ModelAnim *pAnim, AnimNode *pNode, DDWORD *pCurIndex);
void		model_SetupTransforms(Model *pModel);
DMatrix*	model_SetupNodeTransform(AnimNode *pNode1, AnimNode *pNode2, DMatrix *pParent, DMatrix *pMat);
void		model_TermAnim(ModelAnim *pAnim);
void		model_ParseCommandString(Model *pModel);


// Globals....

DDWORD g_ModelGeometryMemory;	// Client 0x48bde0
DDWORD g_ModelAnimationMemory;	// Client 0x48bde4

// The state of model_SetupNodeTransforms and model_GetNodeTransform.
static DDWORD	g_iTransformKey1;		// Client 0x48be10
static DDWORD	g_iTransformKey2;		// Client 0x48be14
static float	g_TransformPercent;		// Client 0x48be20


// The SDK's quat_Slerp (impl_common.cpp has the same inline function:
// server.dll calls the copy of impl_common.cpp, 0x1000f815).
// Interpolate between two rotations.
inline void quat_Slerp(DRotation *pDest, DRotation *pQ1, DRotation *pQ2, float t)
{
	DRotation rot1;
	float omega, cosom, sinom;
	float scale0, scale1;
	int i;

	cosom = pQ1->m_Spin*pQ2->m_Spin + pQ1->m_Vec.z*pQ2->m_Vec.z +
		pQ1->m_Vec.y*pQ2->m_Vec.y + pQ1->m_Vec.x*pQ2->m_Vec.x;

	// Use the shortest path.
	if (cosom < 0.0f)
	{
		cosom = -cosom;
		for (i=0; i < 4; i++)
			((float*)&rot1)[i] = -((float*)pQ2)[i];
	}
	else
	{
		rot1 = *pQ2;
	}

	if ((1.0 - cosom) > 0.00001f)
	{
		omega = (float)acos(cosom);
		sinom = (float)sin(omega);
		scale0 = (float)(sin((1.0 - t) * omega) / sinom);
		scale1 = (float)(sin(t * omega) / sinom);
	}
	else
	{
		// The rotations are almost the same: use a linear interpolation.
		scale0 = 1.0f - t;
		scale1 = t;
	}

	for (i=0; i < 4; i++)
		((float*)pDest)[i] = scale0*((float*)pQ1)[i] + scale1*((float*)&rot1)[i];
}


// The rotation matrix of a quaternion (name ours). Client.exe expands
// it; server 0x10014c78 is its copy. It is the transpose of the one of
// impl_common.cpp (quat_ConvertToMatrix): the columns get the values
// that the rows get there.
inline void model_QuatToMatrix(float *pQuat, DMatrix *pMat)
{
	float s, xs, ys, zs, wx, wy, wz, xx, xy, xz, yy, yz, zz;

	s = 2.0f / ((pQuat[0]*pQuat[0]) + (pQuat[1]*pQuat[1]) + (pQuat[2]*pQuat[2]) + (pQuat[3]*pQuat[3]));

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

	pMat->m[0][0] = 1.0f - (yy + zz);
	pMat->m[1][0] = xy - wz;
	pMat->m[2][0] = xz + wy;

	pMat->m[0][1] = xy + wz;
	pMat->m[1][1] = 1.0f - (xx + zz);
	pMat->m[2][1] = yz - wx;

	pMat->m[0][2] = xz - wy;
	pMat->m[1][2] = yz + wx;
	pMat->m[2][2] = 1.0f - (xx + yy);

	pMat->m[0][3] = pMat->m[1][3] = pMat->m[2][3] = pMat->m[3][0] = pMat->m[3][1] = pMat->m[3][2] = 0.0f;
	pMat->m[3][3] = 1.0f;
}


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x434270, server 0x1001365d. Copies the texture coordinates
// of the triangles to their vertices. A LOD vertex gets the ones of
// the vertex that it replaces.
void model_SetupVertexUVs(Model *pModel)
{
	DDWORD i, j;
	UVPair *pUV;
	D_WORD *pIndex;

	pUV = (UVPair*)pModel->m_TriUVs;
	for(i=0; i < pModel->m_nTris; i++)
	{
		pIndex = pModel->m_Tris[i].m_Indices;
		for(j=0; j < 3; j++)
		{
			pModel->m_Verts[*pIndex].m_u = pUV->u;
			pModel->m_Verts[*pIndex].m_v = pUV->v;
			pUV++;
			pIndex++;
		}
	}

	for(i=pModel->m_nNormalVerts; i < pModel->m_nVerts; i++)
	{
		pModel->m_Verts[i].m_u = pModel->m_Verts[pModel->m_Verts[i].m_Replacements[0]].m_u;
		pModel->m_Verts[i].m_v = pModel->m_Verts[pModel->m_Verts[i].m_Replacements[0]].m_v;
	}
}


// Client 0x434370, server 0x1001371c. Loads a model from a stream.
Model* model_Load(DStream *pStream)
{
	Model *pModel;

	pModel = model_Create();
	if(!model_LoadFile(pModel, pStream))
	{
		model_Delete(pModel);
		return NULL;
	}

	if(pStream->ErrorStatus() != DE_OK)
	{
		model_Delete(pModel);
		return NULL;
	}

	g_ModelGeometryMemory += pModel->m_GeometryMemory;
	g_ModelAnimationMemory += pModel->m_AnimationMemory;
	return pModel;
}


// Client 0x4343e0, server 0x10013763.
// VEC_MAG (not (float)sqrt(VEC_MAGSQR)) gives the late radius store.
// NEAR: three scale-1 lea instructions have base and index swapped (the
// m_Anims[i].m_vDims and m_Verts[i] addresses) in both images. Tried:
// (p + i)->, i[p], an int index.
BOOL model_LoadFile(Model *pModel, DStream *pStream)
{
	char fileType[100];
	char commandString[500];
	DDWORD i;
	ModelAnim *pAnim;
	D_WORD triIndex;

	if(!model_FindChunk(pStream, "Header"))
		return FALSE;

	pStream->ReadString(fileType, sizeof(fileType));
	if(strcmp(fileType, "MonolithExport Model File v6") != 0)
		return FALSE;

	pStream->ReadString(commandString, sizeof(commandString));
	pModel->m_CommandString = model_AddString(pModel, commandString);
	model_ParseCommandString(pModel);

	// The geometry.
	if(!model_FindChunk(pStream, "Geometry"))
		return FALSE;

	pStream->Read(&pModel->m_vMin, sizeof(DVector));
	pStream->Read(&pModel->m_vMax, sizeof(DVector));
	model_LoadGeometry(pModel, pStream);

	// The nodes.
	if(!model_FindChunk(pStream, "Nodes"))
		return FALSE;

	model_LoadNode(pModel, &pModel->m_RootNode, pStream);
	model_SetupFlatNodeList(pModel);
	model_SetupDefNodeList(pModel);
	model_SetupTransforms(pModel);

	// The animations.
	if(!model_FindChunk(pStream, "Animation"))
		return FALSE;

	pStream->Read(&pModel->m_nAnims, 4);
	pModel->m_Anims = (ModelAnim*)dalloc(pModel->m_nAnims * sizeof(ModelAnim));
	memset(pModel->m_Anims, 0, pModel->m_nAnims * sizeof(ModelAnim));
	pModel->m_AnimationMemory += pModel->m_nAnims * sizeof(ModelAnim);

	for(i=0; i < pModel->m_nAnims; i++)
	{
		model_LoadAnim(pModel, &pModel->m_Anims[i], pStream);
		model_SetupAnimNodeList(pModel, &pModel->m_Anims[i]);
		model_SetupAnimDefNodeList(pModel, &pModel->m_Anims[i]);
	}

	pModel->m_GenTriUVs = (ModelTriUVs*)dalloc(pModel->m_nTris * sizeof(ModelTriUVs));
	pModel->m_GeometryMemory += pModel->m_nTris * sizeof(ModelTriUVs);
	model_CalcTriUVs(pModel, 0, 0);

	// The box and the radius of all the animations.
	VEC_SET(pModel->m_vMin, 200.0f, 200.0f, 200.0f);
	VEC_SET(pModel->m_vMax, -200.0f, -200.0f, -200.0f);
	for(i=0; i < pModel->m_nAnims; i++)
	{
		pAnim = &pModel->m_Anims[i];
		VEC_MIN(pModel->m_vMin, pModel->m_vMin, pAnim->m_vMin);
		VEC_MAX(pModel->m_vMax, pModel->m_vMax, pAnim->m_vMax);
	}

	if(VEC_MAGSQR(pModel->m_vMin) > VEC_MAGSQR(pModel->m_vMax))
		pModel->m_Radius = VEC_MAG(pModel->m_vMin);
	else
		pModel->m_Radius = VEC_MAG(pModel->m_vMax);

	// The dimensions of the animations.
	if(model_FindChunk(pStream, "AnimDims"))
	{
		for(i=0; i < pModel->m_nAnims; i++)
		{
			pStream->Read(&pModel->m_Anims[i].m_vDims, sizeof(DVector));
		}
	}

	// The triangle strips.
	if(model_FindChunk(pStream, "TriStrips"))
	{
		pStream->Read(&pModel->m_nTriStripWords, 4);
		pModel->m_TriStripWords = (D_WORD*)dalloc(pModel->m_nTriStripWords * sizeof(D_WORD));
		pStream->Read(pModel->m_TriStripWords, pModel->m_nTriStripWords * sizeof(D_WORD));

		pStream->Read(&pModel->m_nTriStripDWords, 4);
		pModel->m_TriStripDWords = (DDWORD*)dalloc(pModel->m_nTriStripDWords * sizeof(DDWORD));
		pStream->Read(pModel->m_TriStripDWords, pModel->m_nTriStripDWords * sizeof(DDWORD));

		pStream->Read(&pModel->m_nTriStripTris, 4);
		pModel->m_TriStripTris = (ModelTri**)dalloc(pModel->m_nTriStripTris * sizeof(ModelTri*));
		for(i=0; i < pModel->m_nTriStripTris; i++)
		{
			pStream->Read(&triIndex, 2);
			pModel->m_TriStripTris[i] = &pModel->m_Tris[triIndex];
		}

		for(i=0; i < pModel->m_nNormalVerts; i++)
		{
			pStream->Read(&pModel->m_Verts[i].m_u, 4);
			pStream->Read(&pModel->m_Verts[i].m_v, 4);
		}
	}

	model_SetupVertexUVs(pModel);
	return TRUE;
}


// Client 0x4348d0, server 0x10013ba2. Makes texture coordinates for
// the triangles from their position in one key frame: the front
// triangles (as seen down the Z axis) go to the left half of the
// texture, the back triangles to the right half.
// The full VEC_CROSS gives the shipped x87 code: the compiler keeps the
// four x and y edge values on the FPU stack and pops them after the
// z part (fstp st(0)). DVector pts[3] gives the order of the inline
// MatVMul products. Client: identical.
// NEAR (server): pTri is in a stack slot and the index pointers of the
// inner loops are in ebx; the shipped code has the opposite (register
// allocation). Tried: the order of the declarations.
void model_CalcTriUVs(Model *pModel, DDWORD iAnim, DDWORD iKey)
{
	ModelAnim *pAnim;
	AnimKeyFrame *pFrame;
	ModelTri *pTri, *pEnd;
	ModelVert *pVert;
	UVPair *pUV;
	DVector pts[3];
	BOOL bFront;
	DVector e1, e2, normal;
	float u, v;
	DDWORD i;

	pAnim = &pModel->m_Anims[iAnim];
	pFrame = &pAnim->m_KeyFrames[iKey];
	model_SetupNodeTransforms(pModel, pAnim, pAnim, iKey, iKey, 0.0f, pModel->m_Transforms);

	pUV = (UVPair*)pModel->m_GenTriUVs;
	pEnd = &pModel->m_Tris[pModel->m_nTris];
	for(pTri=pModel->m_Tris; pTri < pEnd; pTri++)
	{
		for(i=0; i < 3; i++)
		{
			pVert = &pModel->m_Verts[pTri->m_Indices[i]];
			MatVMul(&pts[i], &pModel->m_Transforms[pVert->m_iNode], &pVert->m_Vec);
		}

		VEC_SUB(e1, pts[2], pts[0]);
		VEC_SUB(e2, pts[1], pts[0]);
		VEC_CROSS(normal, e1, e2);

		if(normal.z > 0.0f)
			bFront = TRUE;
		else
			bFront = FALSE;

		for(i=0; i < 3; i++)
		{
			v = (pts[i].y - pFrame->m_vMin.y) / (pFrame->m_vMax.y - pFrame->m_vMin.y);
			u = (pts[i].x - pFrame->m_vMin.x) / (pFrame->m_vMax.x - pFrame->m_vMin.x) * 0.5f;
			if(!bFront)
				u += 0.5f;

			pUV->u = (float)(DBYTE)(u * 255.0f);
			pUV->v = (float)(DBYTE)(v * 255.0f);
			pUV++;
		}
	}
}


// Client 0x434ad0, server 0x10013d26. The Geometry chunk.
// The count of the last loop is a local (the shipped code loads it one
// time and counts down), and pTri is set before pUV.
// NEAR (Client): two vtable loads in the first inner loop use eax and
// edx the other way around (register allocation).
// NEAR (server): the v clamp: the shipped code loads pUV->v and
// compares it with the constant kept on the FPU stack (fld; fcomp
// st(1)); ours compares the constant with memory (fcom). DCLAMP, two if
// statements, if / else if and the reverse operand order do not give
// the shipped code. Also tried (srv-near-5): an inline clamp helper
// that returns the value (?: or a return in each arm; for u and v or
// for v only: worse in both); a helper that clamps through a pointer
// (no change); the reverse operand order for v only or u only; the
// tests inverted (>=, <=) for v (no change). Retail also loads the v
// pointer before it stores u.
void model_LoadGeometry(Model *pModel, DStream *pStream)
{
	DDWORD i, j, size, nTris;
	ModelTri *pTri;
	UVPair *pUV;
	ModelVert *pVert;

	pStream->Read(&pModel->m_nLODs, 4);
	size = (pModel->m_nLODs + 1) * sizeof(D_WORD);
	pModel->m_VertexStartNum = (D_WORD*)dalloc(size);
	pModel->m_GeometryMemory += size;
	pStream->Read(pModel->m_VertexStartNum, size);

	// The triangles.
	pStream->Read(&pModel->m_nTris, 4);
	pModel->m_Tris = (ModelTri*)dalloc(pModel->m_nTris * sizeof(ModelTri));
	pModel->m_GeometryMemory += pModel->m_nTris * sizeof(ModelTri);
	// RETAIL BUG: m_GeometryMemory does not include the size of
	// m_TriUVs. The memory statistics of the model are too small.
	pModel->m_TriUVs = (ModelTriUVs*)dalloc(pModel->m_nTris * sizeof(ModelTriUVs));
#ifdef LITHTECH_MODERN
	pModel->m_GeometryMemory += pModel->m_nTris * sizeof(ModelTriUVs);	// M-B50
#endif

	pTri = pModel->m_Tris;
	pUV = (UVPair*)pModel->m_TriUVs;
	for(i=0; i < pModel->m_nTris; i++)
	{
		for(j=0; j < 3; j++)
		{
			pStream->Read(&pUV->u, 4);
			pStream->Read(&pUV->v, 4);

			pUV->u = (pUV->u < 0.0001f) ? 0.0001f : ((pUV->u > 0.9999f) ? 0.9999f : pUV->u);
			pUV->v = (pUV->v < 0.0001f) ? 0.0001f : ((pUV->v > 0.9999f) ? 0.9999f : pUV->v);
			pUV++;
		}

		pStream->Read(&pTri->m_Indices[0], 2);
		pStream->Read(&pTri->m_Indices[1], 2);
		pStream->Read(&pTri->m_Indices[2], 2);
		pStream->Read(&pTri->m_Normal[0], 1);
		pStream->Read(&pTri->m_Normal[1], 1);
		pStream->Read(&pTri->m_Normal[2], 1);
		pTri++;
	}

	// The vertices.
	pStream->Read(&pModel->m_nVerts, 4);
	pStream->Read(&pModel->m_nNormalVerts, 4);
	pModel->m_Verts = (ModelVert*)dalloc(pModel->m_nVerts * sizeof(ModelVert));
	pModel->m_GeometryMemory += pModel->m_nVerts * sizeof(ModelVert);

	pVert = pModel->m_Verts;
	for(i=0; i < pModel->m_nVerts; i++)
	{
		pStream->Read(&pVert->m_Vec, sizeof(DVector));
		pStream->Read(&pVert->m_Normal[0], 1);
		pStream->Read(&pVert->m_Normal[1], 1);
		pStream->Read(&pVert->m_Normal[2], 1);
		pStream->Read(&pVert->m_iNode, 1);
		pStream->Read(&pVert->m_Replacements[0], 2);
		pStream->Read(&pVert->m_Replacements[1], 2);
		pVert++;
	}

	// Each triangle is in the node of its first vertex.
	nTris = pModel->m_nTris;
	pTri = pModel->m_Tris;
	for(i=0; i < nTris; i++)
	{
		pTri->m_iNode = pModel->m_Verts[pTri->m_Indices[0]].m_iNode;
		pTri++;
	}
}


// Client 0x434dc0, server 0x10013fb2. A node and its children (the
// Nodes chunk).
void model_LoadNode(Model *pModel, ModelNode *pNode, DStream *pStream)
{
	char name[500];
	DDWORD i, size;

	pStream->Read(&pNode->m_vMin, sizeof(DVector));
	pStream->Read(&pNode->m_vMax, sizeof(DVector));
	pStream->ReadString(name, sizeof(name));
	pNode->m_pName = model_AddString(pModel, name);

	pStream->Read(&pNode->m_NodeIndex, 2);
	pStream->Read(&pNode->m_Flags, 1);

	// RETAIL BUG: m_GeometryMemory does not include the size of
	// m_DefVertices. The memory statistics of the model are too small.
	pStream->Read(&pNode->m_nDefVertices, 4);
	pNode->m_DefVertices = (D_WORD*)dalloc(pNode->m_nDefVertices * sizeof(D_WORD));
#ifdef LITHTECH_MODERN
	pModel->m_GeometryMemory += pNode->m_nDefVertices * sizeof(D_WORD);	// M-B50
#endif
	pStream->Read(pNode->m_DefVertices, pNode->m_nDefVertices * sizeof(D_WORD));

	pStream->Read(&pNode->m_nChildren, 4);
	size = pNode->m_nChildren * sizeof(ModelNode);
	pNode->m_Children = (ModelNode*)dalloc(size);
	pModel->m_GeometryMemory += size;
	memset(pNode->m_Children, 0, size);

	for(i=0; i < pNode->m_nChildren; i++)
	{
		model_LoadNode(pModel, &pNode->m_Children[i], pStream);
	}
}


// Client 0x434ef0, server 0x100140a0. An animation (the Animation
// chunk).
// VEC_MAG gives the late radius store, as in model_LoadFile.
void model_LoadAnim(Model *pModel, ModelAnim *pAnim, DStream *pStream)
{
	char str[501];
	DDWORD i, size;
	AnimKeyFrame *pFrame;

	pStream->ReadString(str, sizeof(str));
	pAnim->m_pName = model_AddString(pModel, str);
	pStream->Read(&pAnim->m_AnimTime, 4);
	pStream->Read(&pAnim->m_vMin, sizeof(DVector));
	pStream->Read(&pAnim->m_vMax, sizeof(DVector));

	if(VEC_MAGSQR(pAnim->m_vMin) > VEC_MAGSQR(pAnim->m_vMax))
		pAnim->m_Radius = VEC_MAG(pAnim->m_vMin);
	else
		pAnim->m_Radius = VEC_MAG(pAnim->m_vMax);

	// The key frames.
	pStream->Read(&pAnim->m_nKeyFrames, 4);
	size = pAnim->m_nKeyFrames * sizeof(AnimKeyFrame);
	pAnim->m_KeyFrames = (AnimKeyFrame*)dalloc(size);
	pModel->m_AnimationMemory += size;

	for(i=0; i < pAnim->m_nKeyFrames; i++)
	{
		pFrame = &pAnim->m_KeyFrames[i];

		pStream->Read(&pFrame->m_Time, 4);
		pStream->Read(&pFrame->m_vMin, sizeof(DVector));
		pStream->Read(&pFrame->m_vMax, sizeof(DVector));
		pStream->ReadString(str, sizeof(str));
		pFrame->m_pString = model_AddString(pModel, str);
		pFrame->m_KeyType = 0;
	}

	// The dimensions of the first key frame (the AnimDims chunk can
	// change them).
	if(pAnim->m_nKeyFrames != 0)
	{
		pFrame = pAnim->m_KeyFrames;
		pAnim->m_vDims.x = DMAX(-pFrame->m_vMin.x, pFrame->m_vMax.x);
		pAnim->m_vDims.y = DMAX(-pFrame->m_vMin.y, pFrame->m_vMax.y);
		pAnim->m_vDims.z = DMAX(-pFrame->m_vMin.z, pFrame->m_vMax.z);
	}

	model_LoadAnimNode(pModel, pAnim, &pAnim->m_RootNode, NULL, &pModel->m_RootNode, pStream);
}


// Client 0x4350f0, server 0x1001425f. The track of a node and its
// children.
void model_LoadAnimNode(Model *pModel, ModelAnim *pAnim, AnimNode *pNode,
	AnimNode *pParent, ModelNode *pModelNode, DStream *pStream)
{
	DDWORD i, size;

	pNode->m_pAnim = pAnim;
	pNode->m_pNode = pModelNode;
	pNode->m_pParent = pParent;

	pNode->m_KeyFrames = (NodeKeyFrame*)dalloc(pAnim->m_nKeyFrames * sizeof(NodeKeyFrame));
	for(i=0; i < pAnim->m_nKeyFrames; i++)
	{
		pStream->Read(&pNode->m_KeyFrames[i], sizeof(NodeKeyFrame));
	}

	size = pNode->m_pNode->m_nDefVertices * pNode->m_pAnim->m_nKeyFrames * 3;
	pNode->m_pDefVertexData = (DBYTE*)dalloc(size);
	pStream->Read(pNode->m_pDefVertexData, size);
	pStream->Read(&pNode->m_DefScale, sizeof(DVector));
	pStream->Read(&pNode->m_DefTranslation, sizeof(DVector));

	pModel->m_AnimationMemory += sizeof(AnimNode);
	pModel->m_AnimationMemory += pAnim->m_nKeyFrames * sizeof(NodeKeyFrame) + size;

	if(pModelNode->m_nChildren)
	{
		pNode->m_Children = (AnimNode*)dalloc(pModelNode->m_nChildren * sizeof(AnimNode));
		memset(pNode->m_Children, 0, pModelNode->m_nChildren * sizeof(AnimNode));

		for(i=0; i < pModelNode->m_nChildren; i++)
		{
			model_LoadAnimNode(pModel, pAnim, &pNode->m_Children[i], pNode,
				&pModelNode->m_Children[i], pStream);
		}
	}
}


// Client 0x435270, server 0x1001438a. Goes to the data of a chunk.
// A chunk is its name, then the position of the next chunk (-1 after
// the last one).
BOOL model_FindChunk(DStream *pStream, char *pName)
{
	char chunkName[256];
	DDWORD nextChunk;

	pStream->SeekTo(0);
	while(1)
	{
		pStream->ReadString(chunkName, sizeof(chunkName));
		pStream->Read(&nextChunk, 4);

		if(strcmp(pName, chunkName) == 0)
			return TRUE;

		if(nextChunk == (DDWORD)-1)
			break;

		pStream->SeekTo(nextChunk);
	}

	return FALSE;
}


// Client 0x435320, server 0x100143ec.
Model* model_Create()
{
	Model *pModel;
	DLink *pLink;

	pModel = (Model*)dalloc(sizeof(Model));
	memset(pModel, 0, sizeof(Model));

	pModel->m_GeometryMemory += sizeof(Model);
	pModel->m_pFilename = g_EmptyString;
	pModel->m_CommandString = g_EmptyString;
	pModel->m_Link.m_pData = pModel;
	VEC_SET(pModel->m_vMin, 200.0f, 200.0f, 200.0f);
	VEC_SET(pModel->m_vMax, -200.0f, -200.0f, -200.0f);
	pModel->m_LODStartDist = 200.0f;
	pModel->m_LODIncrement = 7.0f;
	pModel->m_LODMaxDist = 200000.0f;
	pModel->m_MipmapDistAdd = 0.0f;
	pModel->m_DrawIndexedDist = 500.0f;
	pLink = &pModel->m_ObjectRefs;
	dl_TieOff(pLink);
	pLink->m_pData = pModel;
	return pModel;
}


// Client 0x4353b0, server 0x10014475.
void model_Delete(Model *pModel)
{
	DDWORD i;
	ModelString *pString, *pNext;

	om_NotifyObjectRefs(&pModel->m_ObjectRefs, 0, 0);

	for(i=0; i < pModel->m_nAnims; i++)
		model_TermAnim(&pModel->m_Anims[i]);

	model_TermNode(&pModel->m_RootNode);

	pString = pModel->m_StringList;
	while(pString)
	{
		pNext = pString->m_pNext;
		dfree(pString);
		pString = pNext;
	}

	if(pModel->m_Anims)
		dfree(pModel->m_Anims);

	if(pModel->m_TriUVs)
		dfree(pModel->m_TriUVs);

	if(pModel->m_GenTriUVs)
		dfree(pModel->m_GenTriUVs);

	if(pModel->m_Verts)
		dfree(pModel->m_Verts);

	if(pModel->m_FlatNodeList)
		dfree(pModel->m_FlatNodeList);

	if(pModel->m_DefNodes)
		dfree(pModel->m_DefNodes);

	if(pModel->m_Tris)
		dfree(pModel->m_Tris);

	if(pModel->m_Transforms)
		dfree(pModel->m_Transforms);

	if(pModel->m_VertexStartNum)
		dfree(pModel->m_VertexStartNum);

	if(pModel->m_TriStripWords)
		dfree(pModel->m_TriStripWords);

	if(pModel->m_TriStripDWords)
		dfree(pModel->m_TriStripDWords);

	if(pModel->m_TriStripTris)
		dfree(pModel->m_TriStripTris);

	g_ModelGeometryMemory -= pModel->m_GeometryMemory;
	g_ModelAnimationMemory -= pModel->m_AnimationMemory;
	dfree(pModel);
}


// Client 0x435530, server 0x100145bf.
void model_TermNode(ModelNode *pNode)
{
	DDWORD i;

	if(pNode->m_DefVertices)
	{
		dfree(pNode->m_DefVertices);
		pNode->m_DefVertices = NULL;
	}

	pNode->m_nDefVertices = 0;

	if(pNode->m_Children)
	{
		for(i=0; i < pNode->m_nChildren; i++)
			model_TermNode(&pNode->m_Children[i]);

		dfree(pNode->m_Children);
	}
}


// Client 0x435590, server 0x1001460a.
void model_TermAnimNode(AnimNode *pNode)
{
	DDWORD i;

	if(pNode->m_KeyFrames)
	{
		dfree(pNode->m_KeyFrames);
		pNode->m_KeyFrames = NULL;
	}

	if(pNode->m_pDefVertexData)
	{
		dfree(pNode->m_pDefVertexData);
		pNode->m_pDefVertexData = NULL;
	}

	if(pNode->m_Children)
	{
		for(i=0; i < pNode->m_pNode->m_nChildren; i++)
			model_TermAnimNode(&pNode->m_Children[i]);

		dfree(pNode->m_Children);
		pNode->m_Children = NULL;
	}
}


// Client 0x435610, server 0x1001466e.
void model_SetupFlatNodeList(Model *pModel)
{
	DDWORD size, curIndex;

	if(pModel->m_FlatNodeList)
	{
		dfree(pModel->m_FlatNodeList);
		pModel->m_FlatNodeList = NULL;
	}

	pModel->m_nNodes = model_CountNodes(&pModel->m_RootNode, FALSE);
	size = pModel->m_nNodes * sizeof(ModelNode*);
	pModel->m_FlatNodeList = (ModelNode**)dalloc(size);
	pModel->m_GeometryMemory += size;

	curIndex = 0;
	model_FillFlatNodeList(pModel, &pModel->m_RootNode, &curIndex);

	pModel->m_nDWordNodes = pModel->m_nNodes / 4;
	if(pModel->m_nNodes % 4)
		pModel->m_nDWordNodes++;
}


// Client 0x4356a0, server 0x100146e6.
DDWORD model_CountNodes(ModelNode *pNode, BOOL bDeformationOnly)
{
	DDWORD i, count;

	count = 1;
	if(bDeformationOnly && !(pNode->m_Flags & MNODE_DEFORMATION))
		count = 0;

	for(i=0; i < pNode->m_nChildren; i++)
		count += model_CountNodes(&pNode->m_Children[i], bDeformationOnly);

	return count;
}


// Client 0x435700, server 0x10014732.
void model_FillFlatNodeList(Model *pModel, ModelNode *pNode, DDWORD *pCurIndex)
{
	DDWORD i;

	pNode->m_NodeIndex = (D_WORD)*pCurIndex;
	pModel->m_FlatNodeList[*pCurIndex] = pNode;
	++(*pCurIndex);

	for(i=0; i < pNode->m_nChildren; i++)
		model_FillFlatNodeList(pModel, &pNode->m_Children[i], pCurIndex);
}


// Client 0x435760, server 0x10014781.
void model_SetupDefNodeList(Model *pModel)
{
	DDWORD size, curIndex;

	if(pModel->m_DefNodes)
	{
		dfree(pModel->m_DefNodes);
		pModel->m_DefNodes = NULL;
	}

	// The list has room for all the nodes, not only the ones with
	// MNODE_DEFORMATION.
	pModel->m_nDefNodes = model_CountNodes(&pModel->m_RootNode, TRUE);
	size = pModel->m_nNodes * sizeof(ModelNode*);
	pModel->m_DefNodes = (ModelNode**)dalloc(size);
	pModel->m_GeometryMemory += size;

	curIndex = 0;
	model_FillDefNodeList(pModel, &pModel->m_RootNode, &curIndex);
}


// Client 0x4357d0, server 0x100147e2.
void model_FillDefNodeList(Model *pModel, ModelNode *pNode, DDWORD *pCurIndex)
{
	DDWORD i;

	if(pNode->m_Flags & MNODE_DEFORMATION)
	{
		pModel->m_DefNodes[*pCurIndex] = pNode;
		++(*pCurIndex);
	}

	for(i=0; i < pNode->m_nChildren; i++)
		model_FillDefNodeList(pModel, &pNode->m_Children[i], pCurIndex);
}


// Client 0x435830, server 0x10014830.
void model_SetupAnimNodeList(Model *pModel, ModelAnim *pAnim)
{
	DDWORD size, curIndex;

	if(pAnim->m_AnimNodes)
	{
		dfree(pAnim->m_AnimNodes);
		pAnim->m_AnimNodes = NULL;
	}

	size = pModel->m_nNodes * sizeof(AnimNode*);
	pAnim->m_AnimNodes = (AnimNode**)dalloc(size);
	pModel->m_AnimationMemory += size;

	curIndex = 0;
	model_FillAnimNodeList(pAnim, &pAnim->m_RootNode, &curIndex);
}


// Client 0x435890, server 0x1001487d.
void model_FillAnimNodeList(ModelAnim *pAnim, AnimNode *pNode, DDWORD *pCurIndex)
{
	DDWORD i;

	pAnim->m_AnimNodes[*pCurIndex] = pNode;
	++(*pCurIndex);

	for(i=0; i < pNode->m_pNode->m_nChildren; i++)
		model_FillAnimNodeList(pAnim, &pNode->m_Children[i], pCurIndex);
}


// Client 0x4358f0, server 0x100148c6.
void model_SetupAnimDefNodeList(Model *pModel, ModelAnim *pAnim)
{
	DDWORD size, curIndex;

	if(pAnim->m_DefAnimNodes)
	{
		dfree(pAnim->m_DefAnimNodes);
		pAnim->m_DefAnimNodes = NULL;
	}

	size = pModel->m_nDefNodes * sizeof(AnimNode*);
	pAnim->m_DefAnimNodes = (AnimNode**)dalloc(size);
	pModel->m_AnimationMemory += size;

	curIndex = 0;
	model_FillAnimDefNodeList(pAnim, &pAnim->m_RootNode, &curIndex);
}


// Client 0x435950, server 0x10014913.
void model_FillAnimDefNodeList(ModelAnim *pAnim, AnimNode *pNode, DDWORD *pCurIndex)
{
	DDWORD i;

	if(pNode->m_pNode->m_Flags & MNODE_DEFORMATION)
	{
		pAnim->m_DefAnimNodes[*pCurIndex] = pNode;
		++(*pCurIndex);
	}

	for(i=0; i < pNode->m_pNode->m_nChildren; i++)
		model_FillAnimDefNodeList(pAnim, &pNode->m_Children[i], pCurIndex);
}


// Client 0x4359b0, server 0x10014964.
void model_SetupTransforms(Model *pModel)
{
	DDWORD size;

	if(pModel->m_Transforms)
	{
		dfree(pModel->m_Transforms);
		pModel->m_Transforms = NULL;
	}

	pModel->m_nTransforms = pModel->m_nNodes;
	size = pModel->m_nNodes * sizeof(DMatrix);
	pModel->m_Transforms = (DMatrix*)dalloc(size);
	pModel->m_AnimationMemory += size;
}


// Client 0x435a00, server 0x100149a6. Sets pMats (one for each node)
// to the transforms of the nodes at a time between two key frames.
void model_SetupNodeTransforms(Model *pModel, ModelAnim *pAnim1, ModelAnim *pAnim2,
	DDWORD iKey1, DDWORD iKey2, float t, DMatrix *pMats)
{
	DMatrix identity;

	Mat_Identity(&identity);

	g_iTransformKey1 = iKey1;
	g_iTransformKey2 = iKey2;
	g_TransformPercent = t;

	model_SetupNodeTransform(&pAnim1->m_RootNode, &pAnim2->m_RootNode, &identity, pMats);
}


// Client 0x435ad0, server 0x100149ec. Sets pMat to the transform of
// the node (the one of its parent, pParent, times its own) and the
// next ones to the ones of its children. Returns the matrix after
// the last child's.
// The parameter is the next free matrix; pMat keeps the matrix of this
// node. Then server.dll keeps the next matrix in the parameter slot
// (add [ebp+0x14],0x40), as retail: identical.
// NEAR (Client): Client.exe expands the first MatMul (the inline
// budget). Ours calls it: one more assigned dead local in this
// function is sufficient to expand it, thus the original source was
// a little larger. With the expansion, two differences stay: the
// operand order of one fmul in quat_Slerp, and the sums of the
// expanded MatMul (retail adds the products of columns 1 and 2 first,
// then column 0; ours adds column 2 and 0 first).
DMatrix* model_SetupNodeTransform(AnimNode *pNode1, AnimNode *pNode2, DMatrix *pParent, DMatrix *pNext)
{
	static DVector vScale;					// Client 0x48be00
	static DVector vTranslation;			// Client 0x48be28
	static NodeKeyFrame *pKey1, *pKey2;		// Client 0x48be18, 0x48bdfc
	static float quat[4];					// Client 0x48be34
	static DMatrix tempMat;					// Client 0x48be48
	DMatrix mat;
	DMatrix *pMat;
	DDWORD i;

	pKey1 = &pNode1->m_KeyFrames[g_iTransformKey1];
	pKey2 = &pNode2->m_KeyFrames[g_iTransformKey2];

	quat_Slerp((DRotation*)quat, (DRotation*)pKey1->m_Quaternion, (DRotation*)pKey2->m_Quaternion, g_TransformPercent);
	model_QuatToMatrix(quat, &mat);

	mat.m[0][3] = pKey1->m_Translation.x + (pKey2->m_Translation.x - pKey1->m_Translation.x) * g_TransformPercent;
	mat.m[1][3] = pKey1->m_Translation.y + (pKey2->m_Translation.y - pKey1->m_Translation.y) * g_TransformPercent;
	mat.m[2][3] = pKey1->m_Translation.z + (pKey2->m_Translation.z - pKey1->m_Translation.z) * g_TransformPercent;

	pMat = pNext;
	MatMul(pMat, pParent, &mat);

	pNext++;
	for(i=0; i < pNode1->m_pNode->m_nChildren; i++)
	{
		pNext = model_SetupNodeTransform(&pNode1->m_Children[i], &pNode2->m_Children[i], pMat, pNext);
	}

	// The vertices of a deformation node are bytes: scale and
	// translate them first.
	if(pNode1->m_pNode->m_Flags & MNODE_DEFORMATION)
	{
		VEC_LERP(vScale, pNode1->m_DefScale, pNode2->m_DefScale, g_TransformPercent);
		VEC_LERP(vTranslation, pNode1->m_DefTranslation, pNode2->m_DefTranslation, g_TransformPercent);

		MAT_SET(mat,
			vScale.x, 0.0f, 0.0f, vTranslation.x,
			0.0f, vScale.y, 0.0f, vTranslation.y,
			0.0f, 0.0f, vScale.z, vTranslation.z,
			0.0f, 0.0f, 0.0f, 1.0f);

		MAT_COPY(tempMat, *pMat);
		MatMul(pMat, &tempMat, &mat);
	}

	return pNext;
}


// Client 0x4362e0, server 0x10014d8f. The transform of one node at a
// time between two key frames: pMat is the transform of the model,
// pOut gets the transform of the node.
// NEAR: at the end of the loop, the shipped code loads
// g_iTransformKey2 before g_iTransformKey1 (two instructions). Tried:
// pKey2 before pKey1 in the else block, pKey2 = pKey1 in the if block
// (both worse).
void model_GetNodeTransform(Model *pModel, ModelAnim *pAnim1, ModelAnim *pAnim2,
	DDWORD iKey1, DDWORD iKey2, float t, DDWORD iNode, DMatrix *pMat, DMatrix *pOut)
{
	static NodeKeyFrame *pKey1, *pKey2;		// Client 0x48bdf8, 0x48be0c
	static float quat[4];					// Client 0x48bde8
	AnimNode *pNode1, *pNode2;
	DMatrix mat, nodeMat, temp;

	g_iTransformKey1 = iKey1;
	g_iTransformKey2 = iKey2;
	g_TransformPercent = t;

	pNode1 = pAnim1->m_AnimNodes[iNode];
	pNode2 = pAnim2->m_AnimNodes[iNode];

	// The vertices of a deformation node are bytes.
	if(pNode1->m_pNode->m_Flags & MNODE_DEFORMATION)
	{
		MAT_SET(mat,
			pNode2->m_DefScale.x, 0.0f, 0.0f, pNode2->m_DefTranslation.x,
			0.0f, pNode2->m_DefScale.y, 0.0f, pNode2->m_DefTranslation.y,
			0.0f, 0.0f, pNode2->m_DefScale.z, pNode2->m_DefTranslation.z,
			0.0f, 0.0f, 0.0f, 1.0f);
	}
	else
	{
		Mat_Identity(&mat);
	}

	while(pNode1 && pNode2)
	{
		if((pNode1->m_pNode->m_Flags & MNODE_DEFORMATION) && pNode1 != pNode2)
		{
			pKey1 = pKey2 = &pNode1->m_KeyFrames[g_iTransformKey1];
		}
		else
		{
			pKey1 = &pNode1->m_KeyFrames[g_iTransformKey1];
			pKey2 = &pNode2->m_KeyFrames[g_iTransformKey2];
		}

		quat_Slerp((DRotation*)quat, (DRotation*)pKey1->m_Quaternion, (DRotation*)pKey2->m_Quaternion, g_TransformPercent);
		model_QuatToMatrix(quat, &nodeMat);

		nodeMat.m[0][3] = pKey1->m_Translation.x + (pKey2->m_Translation.x - pKey1->m_Translation.x) * g_TransformPercent;
		nodeMat.m[1][3] = pKey1->m_Translation.y + (pKey2->m_Translation.y - pKey1->m_Translation.y) * g_TransformPercent;
		nodeMat.m[2][3] = pKey1->m_Translation.z + (pKey2->m_Translation.z - pKey1->m_Translation.z) * g_TransformPercent;

		MatMul(&temp, &nodeMat, &mat);
		MAT_COPY(mat, temp);

		pNode1 = pNode1->m_pParent;
		pNode2 = pNode2->m_pParent;
	}

	MatMul(pOut, pMat, &mat);
}


// Client 0x436890, server 0x10014fa0. Returns the copy of a string
// in the string list of the model.
char* model_AddString(Model *pModel, char *pString)
{
	ModelString *pCur;
	DDWORD size;

	for(pCur=pModel->m_StringList; pCur; pCur=pCur->m_pNext)
	{
		if(strcmp(pCur->m_String, pString) == 0)
			return pCur->m_String;
	}

	size = strlen(pString) + sizeof(ModelString);
	pCur = (ModelString*)dalloc(size);
	pModel->m_AnimationMemory += size;

	pCur->m_pNext = pModel->m_StringList;
	pModel->m_StringList = pCur;

	strcpy(pCur->m_String, pString);
	return pCur->m_String;
}


// Client 0x436940, server 0x10015002.
ModelAnim* model_FindAnim(Model *pModel, char *pName)
{
	DDWORD i;

	for(i=0; i < pModel->m_nAnims; i++)
	{
		if(stricmp(pModel->m_Anims[i].m_pName, pName) == 0)
			return &pModel->m_Anims[i];
	}

	return NULL;
}


// Client 0x4369a0, server 0x1001504c.
void model_TermAnim(ModelAnim *pAnim)
{
	if(pAnim->m_KeyFrames)
	{
		dfree(pAnim->m_KeyFrames);
		pAnim->m_KeyFrames = NULL;
	}

	if(pAnim->m_DefAnimNodes)
	{
		dfree(pAnim->m_DefAnimNodes);
		pAnim->m_DefAnimNodes = NULL;
	}

	if(pAnim->m_AnimNodes)
	{
		dfree(pAnim->m_AnimNodes);
		pAnim->m_AnimNodes = NULL;
	}

	model_TermAnimNode(&pAnim->m_RootNode);
}


// Client 0x436a00, server 0x10015093. Reads the settings of the
// command string of the model.
void model_ParseCommandString(Model *pModel)
{
	char *pCommandPos;
	int nArgs, bMore;
	char *argPointers[30];
	char argBuffer[30*PARSE_MAXTOKENSIZE];

	if(!pModel || !pModel->m_CommandString)
		return;

	pCommandPos = pModel->m_CommandString;
	do
	{
		bMore = cp_Parse(pCommandPos, &pCommandPos, argBuffer, argPointers, &nArgs);
		if(nArgs == 2)
		{
			if(stricmp("LODSTARTDIST", argPointers[0]) == 0)
				pModel->m_LODStartDist = (float)atof(argPointers[1]);
			else if(stricmp("LODINCREMENT", argPointers[0]) == 0)
				pModel->m_LODIncrement = (float)atof(argPointers[1]);
			else if(stricmp("LODMAXDIST", argPointers[0]) == 0)
				pModel->m_LODMaxDist = (float)atof(argPointers[1]);
			else if(stricmp("MIPMAPDISTADD", argPointers[0]) == 0)
				pModel->m_MipmapDistAdd = (float)atof(argPointers[1]);
			else if(stricmp("DrawIndexedDist", argPointers[0]) == 0)
				pModel->m_DrawIndexedDist = (float)atof(argPointers[1]);
		}
	}
	while(bMore);
}
