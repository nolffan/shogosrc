//------------------------------------------------------------------
//
//	FILE	  : de_objects.h
//
//	PURPOSE	  : The engine object (LTObject; the SDK calls it DObject
//              and HOBJECT) and its kinds: model, world model,
//              sprite, light, camera, particle system, poly grid,
//              line system and container. Also the parts that hang
//              off an object: the attachments, the client data and
//              the server data (SObjData).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (world/src/de_objects.h) where the field is the same.
//              The layouts are from the retail code (the proof is at
//              each field). The main proofs:
//              - om_CreateObject (server 0x1001a8b3, Client 0x43f6d0;
//                the Client row 0x43f6d0 is too short, the function
//                ends at 0x43f8e0): it sets each field of LTObject.
//              - om_Init (server 0x1001a6ec): the struct bank of each
//                object type, thus the size of each type.
//              - The per-type functions (server table 0x10048088,
//                Client table 0x4840b0): Init, Term, GetCenter and
//                GetRadius of each type.
//              - The ClientDE and ServerDE functions (their names come
//                from the function tables that the setup functions fill:
//                Client 0x406c40 / 0x406f4b, 0x44cd60; server 0x10022556).
//
//              LTObject has NO virtual functions: a struct bank
//              allocates it and om_CreateObject sets it field by field.
//              The SDK forward-declares it as "class DObject" (bdefs.h
//              maps DObject to LTObject), thus it must be a class (the
//              name decoration of HOBJECT parameters).
//
//------------------------------------------------------------------

#ifndef __DE_OBJECTS_H__
#define __DE_OBJECTS_H__


	#include "bdefs.h"
	#include "de_world.h"
	#include "packet.h"			// CPacketRef (SObjData)


	class LTObject;
	class ObjectMgr;			// objectmgr.h
	struct ClassDef_t;			// serverobj_de.h (ClassDef)
	// BaseClass: the SDK gives it (LPBASECLASS, a struct BaseClass_t* in
	// the C view that bdefs.h selects).
	struct Client;				// s_client.h
	// Other headers give these. The class/struct keyword is as in
	// LithTech 3.x; it changes the name decoration of a parameter.
	class Model;				// model.cpp
	struct Sprite;				// sprite.cpp
	class SharedTexture;


	// ---------------------------------------------------------------- //
	// Defines.
	// ---------------------------------------------------------------- //

	// The number of object types (OT_NORMAL .. OT_CONTAINER).
	// om_CreateObject refuses a type >= 10 (server 0x1001a8c6), om_Init
	// makes 10 banks and 10 lists (server 0x1001a6ec, 0x1001a81f).
	#define NUM_OBJECTTYPES		10

	// m_ObjectID of an object that has no ID (om_CreateObject, server
	// 0x1001a98a: or word [esi+0x68],0xffff).
	#define INVALID_OBJECTID	((unsigned short)-1)

	// om_ClearSerializeIDs sets m_SerializeID of each object to this
	// (server 0x1001ad4b).
	#define INVALID_SERIALIZEID	0xFFFF


	// Internal object flags (m_InternalFlags). The names are from
	// LithTech 3.x. The values that the Shogo code proves:
	#define IFLAG_INWORLD			(1<<2)	// ServerMgr add object: = 0x44 (server 0x100271bd);
											// "not in world" error if clear (0x1001ee47).
	#define IFLAG_INACTIVE			(1<<3)	// GetObjectState (server 0x10024e43); SetObjectState 1.
	#define IFLAG_INACTIVE_TOUCH	(1<<4)	// GetObjectState (server 0x10024e4d); SetObjectState 2.
	#define IFLAG_INACTIVE_UNKNOWN	(1<<5)	// SetObjectState 3 (server 0x10024e0f), name ours.
	#define IFLAG_APPLYPHYSICS		(1<<6)	// CPhysicsLT::SetVelocity (Client 0x404b00),
											// ServerDE::SetObjectFlags (server 0x10024da1).

	// GetNextObject / GetNextInactiveObject test these (server 0x10024c10).
	#define IFLAG_INACTIVE_MASK		(IFLAG_INACTIVE|IFLAG_INACTIVE_TOUCH|IFLAG_INACTIVE_UNKNOWN)


	// ---------------------------------------------------------------- //
	// Parts of an object.
	// ---------------------------------------------------------------- //

	// One attachment (0x28 bytes: the bank at ObjectMgr+0x44, om_Init
	// server 0x1001a80e). om_CreateAttachment (server 0x1001abe2) sets
	// all the fields.
	class Attachment
	{
	public:
		DVector		m_OffsetPos;		// +0x00 (server 0x1001ac1c) name ours
		DRotation	m_OffsetRot;		// +0x0c (server 0x1001ac39; default 0,0,0,1)
		D_WORD		m_nParentID;		// +0x1c = parent->m_ObjectID (server 0x1001ac05)
		D_WORD		m_nChildID;			// +0x1e (server 0x1001ac0d; ClientDE::GetAttachments
										//       Client 0x40947c)
		DDWORD		m_iSocket;			// +0x20 the model node index, or -1 (server 0x1001ac15)
		Attachment	*m_pNext;			// +0x24 (server 0x1001abfe)
	};
	typedef char __check_Attachment[(sizeof(Attachment) == 0x28) ? 1 : -1];


	// The client data of an object (LTObject::cd, at +0xe0). The client
	// moves and turns an object smoothly to the position and rotation
	// that the server sent. Client 0x4412f4..0x441530 sets these fields.
	// The names are from LithTech 3.x (de_objects.h, ClientData) where
	// the field is the same.
	struct ClientData
	{
		float		m_fMoveTime;		// +0x00 (obj +0xe0) time to move; 0 = not in the moving
										//       list (om_DestroyObject server 0x1001aae1). Name ours.
		DVector		m_LastUpdatePosServer;	// +0x04 (obj +0xe4) (Client 0x441343)
		DLink		m_MovingLink;		// +0x10 (obj +0xf0) m_pData = obj (om_CreateObject)
		float		m_fRotTime;			// +0x1c (obj +0xfc) as m_fMoveTime, for rotation. Name ours.
		DRotation	m_rLastUpdateRotServer;	// +0x20 (obj +0x100) (Client 0x441508)
		DLink		m_RotatingLink;		// +0x30 (obj +0x110) m_pData = obj (om_CreateObject)
		D_WORD		m_ClientFlags;		// +0x3c (obj +0x11c) CF_ flags (ClientDE::Get/
										//       SetObjectClientFlags Client 0x4097c0, 0x4097e0)
		D_WORD		m_Unknown_0x3e;		// +0x3e (obj +0x11e) not known
		DDWORD		m_Unknown_0x40;		// +0x40 (obj +0x120) not known
	};
	typedef char __check_ClientData[(sizeof(ClientData) == 0x44) ? 1 : -1];


	// The server data of an object (LTObject::sd). 0x4C bytes: the bank
	// at CServerMgr+0x528 (server 0x10020cfb: sb_Init(.., 0x4c, 0x20)).
	// sm_AllocateSObjData (name ours, server 0x10026ec1) sets it.
	class SObjData
	{
	public:
		DLink		m_Links;			// +0x00 the inter-object links (tie-off 0x10026fae)
		void		*m_hName;			// +0x0c the name in the string bank (0x10026f8c;
										//       ServerDE::GetObjectName 0x10024c74)
		float		m_NextUpdate;		// +0x10 (0x10026f2f; ServerDE::SetNextUpdate 0x10024c9e)
		float		m_DeactivationTime;	// +0x14 (0x10026f3b; SetDeactivationTime 0x10024cb6)
		float		m_DeactivationTimer;// +0x18 (0x10026f47; 0x10024cbb) name ours
		Client		*m_pClient;			// +0x1c (0x10026f2a = 0; s_client 0x1001b3ca)
		LPBASECLASS	m_pObject;			// +0x20 the game object (0x10026f19; HandleToObject
										//       0x100239ce; ServerMgr add object 0x10027209)
		struct ClassDef_t *m_pClass;	// +0x24 (0x10026f1c; the class name at [+0],
										//       0x1001ee5c)
		void		*m_pIDLink;			// +0x28 the object ID record; the ID is at +0x08
										//       (ServerMgr add object 0x100271cc). Name ours.
		CPacketRef	m_cSpecialEffectMsg;// +0x2c (0x1000e10c sets it; not empty keeps the
										//       object active, 0x1001eb2f; the destructor
										//       server 0x100286b1 releases it)
		void		*m_pModelFile;		// +0x30 the file identifiers of a model
		void		*m_pSkinFile;		// +0x34 (GetModelFilenames 0x1002555d, 0x10025596)
		DLink		m_ListLink;			// +0x38 in the object list at CServerMgr+0x41c;
										//       m_pData = obj (0x10026fb4; GetNextObject
										//       0x10024bdd uses m_pNext, GetNextInactiveObject
										//       m_pPrev). Name ours.
		LTObject	*m_pChangedNext;	// +0x44 the list of changed objects at
										//       CServerMgr+0x44c (0x1001eec4). Name ours.
		D_WORD		m_ChangeFlags;		// +0x48 (0x1001eed0) name ours
		D_WORD		m_NetFlags;			// +0x4a (0x10026f5a = 0; server 0x10021928, 0x10021984)
	};
	typedef char __check_SObjData[(sizeof(SObjData) == 0x4c) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// The object.
	// ---------------------------------------------------------------- //

	// All objects are LTObjects. The struct bank of OT_NORMAL allocates
	// 0x128 bytes (om_Init server 0x1001a6fa).
	class LTObject
	{
	public:
		// Client: in the object list of the client manager, CClientMgr
		// +0xa40 (Client 0x455548). m_pData = this (Client 0x45554c).
		// om_CreateObject ties it off.
		DLink		m_Link;				// +0x00
		// In the object list of an ObjectTreeNode of the world
		// (obj_LinkIntoWorld server 0x1000823f, obj_UnlinkFromWorld
		// 0x10008313). m_pData = this (om_CreateObject 0x1001a92a).
		DLink		m_WorldLink;		// +0x0c name ours
		ObjectTreeNode *m_pObjNode;		// +0x18 the node of m_WorldLink, 0 = not linked
										//       (server 0x100082ab, 0x10008317) name ours
		// In ObjectMgr::m_ObjectLists[m_ObjectType]. m_pData = this
		// (om_CreateObject server 0x1001aab0; om_DestroyObject 0x1001ab45).
		DLink		m_ListLink;			// +0x1c name ours

		DDWORD		m_Flags;			// +0x28 FLAG_ (ServerDE::GetObjectFlags 0x10024d85)
		DDWORD		m_UserFlags;		// +0x2c (ServerDE::GetObjectUserFlags 0x10024b77)
		DBYTE		m_ColorR;			// +0x30 (ServerDE::GetObjectColor 0x10024a85)
		DBYTE		m_ColorG;			// +0x31
		DBYTE		m_ColorB;			// +0x32
		DBYTE		m_ColorA;			// +0x33
		Attachment	*m_Attachments;		// +0x34 (om_CreateAttachment 0x1001abfb)
		DVector		m_Pos;				// +0x38 (ServerDE::GetObjectPos 0x10024d47)
		DRotation	m_Rotation;			// +0x44 (ServerDE::GetObjectRotation 0x10024ea8)
		DVector		m_Scale;			// +0x54 (ServerDE::GetObjectScale 0x10025018)
		float		m_Radius;			// +0x60 m_Dims.Mag() + a constant (server 0x100178f5,
										//       0x10015ca6)
		float		m_RadiusSqr;		// +0x64 (server 0x10015cad: m_Radius squared;
										//       0x10017910: m_Dims.MagSqr()) name ours
		D_WORD		m_ObjectID;			// +0x68 (om_CreateAttachment 0x1001ac01; ServerMgr add
										//       object 0x100271d8)
		D_WORD		m_SerializeID;		// +0x6a (om_ClearSerializeIDs server 0x1001ad4b)
		D_WORD		m_FrameCode;		// +0x6c (om_GetNextFrameCode server 0x1001ad12;
										//       om_CreateObject: the code - 1) name ours
		char		m_ObjectType;		// +0x6e OT_ (CommonLT::GetObjectType 0x1000e987: movsx)
		DBYTE		m_BPriority;		// +0x6f blocking priority (ServerDE::GetBlockingPriority
										//       0x100250b1)
		void		*m_pUserData;		// +0x70 (ClientDE::GetObjectUserData Client 0x409808)
		DVector		m_Velocity;			// +0x74 (CPhysicsLT::SetVelocity Client 0x404b00;
										//       CommonLT::GetVelocity server 0x1000ec23)
		DVector		m_Acceleration;		// +0x80 (CPhysicsLT::SetAcceleration Client 0x404b70)
		float		m_FrictionCoefficient;	// +0x8c (PhysicsLT::GetFrictionCoefficient
										//       0x1000eb12); default 5.0
		float		m_Mass;				// +0x90 (CommonLT::GetObjectMass 0x1000ed09); default 30.0
		float		m_ForceIgnoreLimitSqr;	// +0x94 (PhysicsLT::SetForceIgnoreLimit
										//       0x1000ec08 stores x*x); default 1000000.0
		LTObject	*m_pStandingOn;		// +0x98 (PhysicsLT::GetStandingOn 0x1000ed8d)
		Node		*m_pNodeStandingOn;	// +0x9c (PhysicsLT::GetStandingOn 0x1000ed9b)
		DVector		m_MinBox;			// +0xa0 m_Pos - m_Dims (server 0x10015cf3) name ours
		DVector		m_MaxBox;			// +0xac m_Pos + m_Dims (server 0x10015d1c) name ours
		DVector		m_Dims;				// +0xb8 (PhysicsLT::GetObjectDims 0x1000ee85)
		DLink		m_ObjectsStandingOn;// +0xc4 the head; om_CreateObject ties it off
		DLink		m_StandingOnLink;	// +0xd0 m_pData = this (om_CreateObject 0x1001aa6c)
		DDWORD		m_InternalFlags;	// +0xdc IFLAG_ (CPhysicsLT::SetVelocity Client 0x404b00)
		ClientData	cd;					// +0xe0 (see ClientData)
		SObjData	*sd;				// +0x124 0 on the client (HandleToObject server
										//       0x100239c8)
	};
	typedef char __check_LTObject[(sizeof(LTObject) == 0x128) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// Trackers that the object kinds contain. Other headers (model and
	// sprite) can give the full structures later; the sizes here are
	// proven.
	// ---------------------------------------------------------------- //

	// The animation tracker of a model (animtracker.cpp). 0x44 bytes:
	// trk_Init (server 0x10001000) does memset(p, 0, 0x44); the save
	// code copies 0x11 dwords (server 0x10020147).
	struct LTAnimTracker;
	struct AnimKeyFrame;		// model.cpp (0x2c bytes)
	struct ModelAnim;			// model.cpp (0x74 bytes)

	// The function of a string key (AnimKeyFrame +0x1c not empty) or of
	// a callback key (AnimKeyFrame +0x24). The 3.x name.
	typedef void (*StringKeyCallback)(LTAnimTracker *pTracker, AnimKeyFrame *pFrame);

	// One position of a tracker (animtracker.cpp; name ours). 3.x has
	// indices (FrameLocator); 1.0 has the pointers. 0x10 bytes: the
	// copy of m_Cur to m_Prev is memcpy(.., 0x10) (server 0x10001109).
	struct TrackerFrameRef
	{
		ModelAnim		*m_pAnim;		// +0x00 (trk_Init server 0x10001036)
		AnimKeyFrame	*m_pFrame;		// +0x04 (trk_Init server 0x10001049)
		DDWORD			m_Time;			// +0x08 in ms (trk_ScanToKeyFrame server 0x10001210)
		DDWORD			m_iFrame;		// +0x0c the index of m_pFrame (server 0x1000129f)
	};

	// The tracker flags (the 3.x values; trk_Update server 0x10001059,
	// trk_ScanToKeyFrame 0x10001215, trk_ProcessKey 0x100012c6).
	#define AT_PLAYING			(1<<0)
	#define AT_LOOPING			(1<<1)
	#define AT_DOCALLBACKS		(1<<2)

	#define NOT_INTERPOLATING	0xFFFF

	// The names from m_Link to m_Percent are the 3.x names
	// (ltanimtracker.h). The m_Unknown_ names are older names that
	// other files use: they stay as aliases.
	struct LTAnimTracker
	{
		union {
		DBYTE		m_Unknown_0x0[0x14];// +0x00
		struct {
		void		*m_Link[3];			// +0x00 not used by animtracker.cpp (3.x: LTLink)
		StringKeyCallback m_StringKeyCallback;	// +0x0c (trk_ProcessKey server 0x100012ea)
		void		*m_pUser1;			// +0x10 not used by animtracker.cpp
		};
		};
		Model		*m_pModel;			// +0x14 (trk_Init 0x10001018)
		DDWORD		m_CurKey;			// +0x18 (trk_ScanToKeyFrame server 0x1000122d)
		// A D_WORD in the retail code (shellnet.cpp, serverde_impl.cpp,
		// animtracker.cpp write it as a word: m_wFlags). The byte name
		// stays for the reads of the low byte (the AT_ bits).
		union {
		struct {
		DBYTE		m_Flags;			// +0x1c (trk_Init 0x10001039: or 1, or 2)
		DBYTE		m_Unknown_0x1d;		// +0x1d
		};
		D_WORD		m_wFlags;			// +0x1c AT_ (server 0x100254ee `mov ax`, 0x1002551b `mov word`)
		};
		union {
		D_WORD		m_Unknown_0x1e;		// +0x1e = 0xFFFF (trk_Init 0x1000103d)
		D_WORD		m_InterpolationMS;	// +0x1e NOT_INTERPOLATING, or the time of the transition (server 0x10001195)
		};
		union {
		struct {
		void		*m_pCurAnim;		// +0x20 (old name: it is m_Prev.m_pAnim)
		DDWORD		m_Unknown_0x24;		// +0x24 (old name: m_Prev.m_pFrame)
		DBYTE		m_Unknown_0x28[8];	// +0x28
		void		*m_Unknown_0x30;	// +0x30 (old name: m_Cur.m_pAnim)
		DDWORD		m_Unknown_0x34;		// +0x34 (old name: m_Cur.m_pFrame)
		};
		struct {
		TrackerFrameRef	m_Prev;			// +0x20 (trk_SetCurAnim server 0x100010ff)
		TrackerFrameRef	m_Cur;			// +0x30 (trk_SetCurAnim server 0x100010fc)
		};
		};
		float		m_Percent;			// +0x40 (trk_SetCurAnim server 0x10001113)
	};
	typedef char __check_LTAnimTracker[(sizeof(LTAnimTracker) == 0x44) ? 1 : -1];


	// The frame tracker of a sprite (sprite.cpp). 0x14 bytes: the sprite
	// init does memset(p, 0, 0x14) (server 0x1001a2c7; Client 0x43f065
	// stores 5 dwords).
	struct SpriteTracker
	{
		DDWORD		m_Unknown_0x0[5];	// +0x00 not known
	};
	typedef char __check_SpriteTracker[(sizeof(SpriteTracker) == 0x14) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// The object kinds. Each one starts with an LTObject (0x128 bytes).
	// ---------------------------------------------------------------- //

	// OT_MODEL: 0x180 bytes (om_Init server 0x1001a70e).
	class ModelInstance : public LTObject
	{
	public:
		void		*m_Unknown_0x128;	// +0x128 = 0 (model init server 0x1001a1cf) not known
		LTAnimTracker m_AnimTracker;	// +0x12c (trk_Init(&m_AnimTracker, 0, 0) 0x1001a1fb;
										//       the GetRadius uses m_AnimTracker.m_pModel
										//       +0x30, 0x1001a26f)
		float		m_Unknown_0x170;	// +0x170 = 0 (0x1001a1d8) not known
		float		m_Unknown_0x174;	// +0x174 = -0.7071 (0x1001a1e7) not known
		float		m_Unknown_0x178;	// +0x178 = 0.7071 (0x1001a1f1) not known
		// A list of node indices that ends with 0xFF (server 0x1001ab95,
		// 0x1001abb3). The model term frees it (0x1001a211). Name ours.
		DBYTE		*m_pHiddenNodes;	// +0x17c
	};
	typedef char __check_ModelInstance[(sizeof(ModelInstance) == 0x180) ? 1 : -1];


	// OT_WORLDMODEL: 0x1AC bytes (om_Init server 0x1001a721).
	class WorldModelInstance : public LTObject
	{
	public:
		WorldData	*m_pWorldData;		// +0x128 (server 0x1001a27d, 0x10008352)
		DMatrix		m_Transform;		// +0x12c (wm_UpdateTransform server 0x10008463)
		DMatrix		m_BackTransform;	// +0x16c the inverse (server 0x100084c9)
	};
	typedef char __check_WorldModelInstance[(sizeof(WorldModelInstance) == 0x1ac) ? 1 : -1];


	// OT_CONTAINER: 0x1B0 bytes (om_Init server 0x1001a7b0).
	class ContainerInstance : public WorldModelInstance
	{
	public:
		D_WORD		m_ContainerCode;	// +0x1ac (container init 0x1001a6e4;
										//       ServerDE::GetContainerCode 0x10025856)
		D_WORD		m_Unknown_0x1ae;	// +0x1ae not known
	};
	typedef char __check_ContainerInstance[(sizeof(ContainerInstance) == 0x1b0) ? 1 : -1];


	// OT_SPRITE: 0x148 bytes (om_Init server 0x1001a738).
	class SpriteInstance : public LTObject
	{
	public:
		SpriteTracker m_SpriteTracker;	// +0x128 (sprite init 0x1001a2c7)
		HPOLY		m_ClipperPoly;		// +0x13c = INVALID (-1) (0x1001a2cc;
										//       ServerDE::ClipSprite 0x100250cc)
		// The SpriteControl that ClientDE::GetSpriteControl returns
		// (&obj->m_SpriteControl, Client 0x40618f): a vtable pointer and
		// the sprite object. The init sets only the second (0x1001a2d6).
		// Where the vtable pointer is set is not known.
		void		*m_SpriteControl_vfptr;	// +0x140
		SpriteInstance *m_SpriteControl_pSprite;	// +0x144 = this
	};
	typedef char __check_SpriteInstance[(sizeof(SpriteInstance) == 0x148) ? 1 : -1];


	// OT_LIGHT: 0x12C bytes (om_Init server 0x1001a74e).
	class DynamicLight : public LTObject
	{
	public:
		float		m_LightRadius;		// +0x128 (light init 0x1001a316;
										//       ServerDE::GetLightRadius 0x100252da)
	};
	typedef char __check_DynamicLight[(sizeof(DynamicLight) == 0x12c) ? 1 : -1];


	// OT_CAMERA: 0x150 bytes (om_Init server 0x1001a761).
	class CameraInstance : public LTObject
	{
	public:
		int			m_Left;				// +0x128 (ClientDE::GetCameraRect Client 0x409d2c)
		int			m_Top;				// +0x12c
		int			m_Right;			// +0x130
		int			m_Bottom;			// +0x134
		float		m_xFov;				// +0x138 (ClientDE::GetCameraFOV Client 0x409c2c)
		float		m_yFov;				// +0x13c
		int			m_bFullScreen;		// +0x140 = 1 (camera init 0x1001a332)
		DVector		m_LightAdd;			// +0x144 (ClientDE::GetCameraLightAdd Client 0x409dc4)
	};
	typedef char __check_CameraInstance[(sizeof(CameraInstance) == 0x150) ? 1 : -1];


	// One particle. 0x30 bytes: the bank at ObjectMgr+0x0c (om_Init
	// server 0x1001a7cf). The first part is the same as DEParticle of
	// the SDK (client_de.h).
	struct PSParticle
	{
		DVector		m_Velocity;			// +0x00
		DVector		m_Color;			// +0x0c 0-255
		PSParticle	*m_pNext;			// +0x18 (particle term server 0x1001a49d;
										//       ClientDE::RemoveParticle Client 0x40a110)
		DVector		m_Pos;				// +0x1c (ClientDE::GetParticlePos Client 0x40a00e)
		float		m_Unknown_0x28;		// +0x28 not known
		PSParticle	*m_pPrev;			// +0x2c (ClientDE::RemoveParticle Client 0x40a10d)
	};
	typedef char __check_PSParticle[(sizeof(PSParticle) == 0x30) ? 1 : -1];

	// OT_PARTICLESYSTEM: 0x1C8 bytes (om_Init server 0x1001a6fa..0x1001a70e:
	// push 0x1c8 at 0x1001a774). Particle init: server 0x1001a361.
	class LTParticleSystem : public LTObject
	{
	public:
		PSParticle	m_ParticleHead;		// +0x128 (next +0x140, prev +0x154: 0x1001a3ff)
		StructBank	*m_pParticleBank;	// +0x158 = &pMgr->m_ParticleBank (0x1001a378)
		SharedTexture *m_pCurTexture;	// +0x15c = 0 (0x1001a3c1)
		DBYTE		m_SoftwareR;		// +0x160 = 0xFF (0x1001a3ad)
		DBYTE		m_SoftwareG;		// +0x161
		DBYTE		m_SoftwareB;		// +0x162
		DBYTE		m_Padding;			// +0x163
		Sprite		*m_pSprite;			// +0x164 = 0 (0x1001a3f1)
		SpriteTracker m_SpriteTracker;	// +0x168
		DVector		m_SystemCenter;		// +0x17c (GetCenter 0x1001a4cb)
		float		m_SystemRadius;		// +0x188 = 1.0 (GetRadius 0x1001a4d5)
		DVector		m_OldCenter;		// +0x18c
		float		m_OldRadius;		// +0x198 = 1.0 (0x1001a43f)
		int			m_nParticles;		// +0x19c (ClientDE::RemoveParticle Client 0x40a138)
		int			m_nChangedParticles;// +0x1a0 (ClientDE::SetParticlePos Client 0x40a0f9)
		DVector		m_MinPos;			// +0x1a4 (ClientDE::SetParticlePos Client 0x40a06b)
		DVector		m_MaxPos;			// +0x1b0
		float		m_GravityAccel;		// +0x1bc = -500.0 (0x1001a3d9)
		float		m_ParticleRadius;	// +0x1c0 = 300.0 (0x1001a3cf)
		DDWORD		m_psFlags;			// +0x1c4 = 0 (0x1001a3eb)
	};
	typedef char __check_LTParticleSystem[(sizeof(LTParticleSystem) == 0x1c8) ? 1 : -1];


	// OT_POLYGRID: 0x1178 bytes (om_Init server 0x1001a787). Poly grid
	// init: server 0x1001a4e0; ClientDE::GetPolyGridInfo Client 0x40a4c0.
	class LTPolyGrid : public LTObject
	{
	public:
		char		*m_Data;			// +0x128 width*height bytes (pg_Setup Client 0x441125)
		D_WORD		*m_Indices;			// +0x12c (pg_Setup Client 0x441144)
		SpriteTracker m_SpriteTracker;	// +0x130 (SetPolyGridTexture Client 0x40a1f0)
		DDWORD		m_Unknown_0x144;	// +0x144 not known
		SharedTexture *m_pEnvMap;		// +0x148 (ClientDE::SetPolyGridEnvMap Client 0x40a2d3)
		float		m_xPan;				// +0x14c (ClientDE::SetPolyGridTextureInfo Client 0x40a466)
		float		m_yPan;				// +0x150
		float		m_xScale;			// +0x154 = 1.0
		float		m_yScale;			// +0x158 = 1.0
		DDWORD		m_nTris;			// +0x15c (pg_Setup Client 0x441134) name ours
		DDWORD		m_nIndices;			// +0x160 = m_nTris*3 (Client 0x44113c) name ours
		DLink		m_LeafLinks;		// +0x164 the head; the records that link the grid
										//       into the world (server 0x100081ed) name ours
		DDWORD		m_Width;			// +0x170 (Client 0x40a4ea)
		DDWORD		m_Height;			// +0x174 (Client 0x40a4f0)
		PGColor		m_ColorTable[256];	// +0x178 (GetPolyGridInfo returns &m_ColorTable)
	};
	typedef char __check_LTPolyGrid[(sizeof(LTPolyGrid) == 0x1178) ? 1 : -1];


	// One line of a line system. 0x44 bytes: the bank at ObjectMgr+0x28
	// (om_Init server 0x1001a7de). The points are the same as DELinePt
	// of the SDK (client_de.h).
	struct LSLinePoint
	{
		DVector		m_Pos;				// +0x00
		float		r, g, b, a;			// +0x0c 0-1
	};

	struct LSLine
	{
		LSLinePoint	m_Points[2];		// +0x00
		class LineSystem *m_pSystem;	// +0x38 (LithTech 3.x name; ci_SetLineInfo Client 0x431600)
		LSLine		*m_pPrev;			// +0x3c (line system init server 0x1001a60b)
		LSLine		*m_pNext;			// +0x40 (line system term server 0x1001a688)
	};
	typedef char __check_LSLine[(sizeof(LSLine) == 0x44) ? 1 : -1];

	// OT_LINESYSTEM: 0x19C bytes (om_Init server 0x1001a79d). Line
	// system init: server 0x1001a5f0.
	class LineSystem : public LTObject
	{
	public:
		StructBank	*m_pLineBank;		// +0x128 = &pMgr->m_LineBank (0x1001a636)
		int			m_bChanged;			// +0x12c = 0 (0x1001a5f6)
		LSLine		m_LineHead;			// +0x130 (0x1001a5fd)
		DVector		m_MinPos;			// +0x174
		DVector		m_MaxPos;			// +0x180
		DVector		m_SystemCenter;		// +0x18c (GetCenter 0x1001a6bc)
		float		m_SystemRadius;		// +0x198 (GetRadius 0x1001a6c6)
	};
	typedef char __check_LineSystem[(sizeof(LineSystem) == 0x19c) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// The world tree links of the objects (de_objects.cpp; the 3.x
	// names where it has them).
	// ---------------------------------------------------------------- //

	void			obj_InitLeafLinkBank();										// Client 0x41b9a0, server 0x10007f45
	void			obj_TermLeafLinkBank();										// Client 0x41b9d0, server 0x10007f66
	void			pg_LinkIntoWorld(WorldBsp *pWorldBsp, LTPolyGrid *pGrid);	// de_objects.cpp
	void			pg_UnlinkFromWorld(LTPolyGrid *pGrid);						// de_objects.cpp
	ObjectTreeNode*	obj_LinkIntoWorld(WorldBsp *pWorldBsp, LTObject *pObj, DVector *pPos, float radius);	// Client 0x41bdd0, server 0x1000823f
	void			obj_UnlinkFromWorld(LTObject *pObj);						// Client 0x41bec0, server 0x10008313
	void			obj_SetupWorldModelTransform(WorldModelInstance *pWorldModel);	// Client 0x41bf00, server 0x10008340


	// The trk_ functions of the animation trackers.
	#include "animtracker.h"


#endif  // __DE_OBJECTS_H__
