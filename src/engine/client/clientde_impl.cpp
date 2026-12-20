// clientde_impl.cpp -- package P2 (src/engine/SPLIT.md).
// Client.exe 0x404a70..0x40d97b (288 functions).
//------------------------------------------------------------------
//
//	FILE	  : clientde_impl.cpp
//
//	PURPOSE	  : The engine's implementation of ClientDE (the client
//              interface that cshell.dll sees: AppHeaders/client_de.h),
//              of its CommonLT and of its CPhysicsLT.
//
//	NOTE	  : The class names are from the LithTech 3.x engine
//              (client/src/clientde_impl.cpp, client_iltcommon.cpp,
//              client_iltphysics.cpp). The RETURN_ERROR strings give
//              the Shogo names ("ClientDE::...", "CPhysicsLT::...").
//              The C functions of the ClientDE function table have the
//              3.x prefix ci_.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "client_de.h"
#include "physics_lt.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "de_objects.h"
#include "de_world.h"
#include "console.h"
#include "filemgr.h"
#include "packet.h"
#include "packetdefs.h"
#include "netmgr.h"
#include "../d3d/renderstruct.h"
#include "../cdaudio/musicmgr.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// The move state of moveobject.cpp (the 3.x name MoveState). 0x64 bytes:
// the stack frame of CPhysicsLT::MoveObject (Client 0x404bf4).
struct MoveState
{
	void Setup(WorldBsp *pWorldBsp, CMoveAbstract *pAbstract, LTObject *pObj, DDWORD blockingPriority)
	{
		m_pWorldBsp = pWorldBsp;
		m_pAbstract = pAbstract;
		m_pObj = pObj;
		m_BlockingPriority = blockingPriority;
		m_CustomTestObjects = DNULL;
		m_nCustomTestObjects = 0;
	}

	WorldBsp		*m_pWorldBsp;			// +0x00
	CMoveAbstract	*m_pAbstract;			// +0x04
	LTObject		*m_pObj;				// +0x08
	DDWORD			m_BlockingPriority;		// +0x0c
	LTObject		**m_CustomTestObjects;	// +0x10 (Client 0x405063 MovePushObjects)
	DDWORD			m_nCustomTestObjects;	// +0x14
	DBYTE			m_Unknown_0x18[0x64 - 0x18];
};

// The flags of MoveObject (the 3.x names; the values are from the calls).
#define MO_DETACHSTANDING	(1<<0)
#define MO_MOVESTANDINGONS	(1<<2)
#define MO_TELEPORT			(1<<3)
#define MO_GOTHRUWORLD		(1<<4)

// moveobject.cpp. Client 0x436b50: the physics of one frame.
void CalcMotion(MotionInfo *pInfo);
// Client 0x437a80.
void MoveObject(MoveState *pState, DVector newPos, DDWORD flags);
// Client 0x43a880. The last argument is not known (TRUE here).
BOOL ChangeObjectDimensions(MoveState *pState, DVector *pNewDims, BOOL bPushObjects, BOOL bUnknown);
// Client 0x43ad80.
void RotateWorldModel(MoveState *pState, DRotation *pNewRot);

// impl_common.cpp. Client 0x427570: TRUE if the point is inside the
// world (the 3.x ic_IsPointInsideWorld).
BOOL ic_IsPointInsideWorld(Node *pRoot, DVector *pPoint);

// client_filemgr.cpp. Client 0x404700.
DStream* cfm_OpenFile(ClientFileMgr *pMgr, FileRef *pFileRef);

// render.cpp. Client 0x441970.
void r_ProcessAttachment(LTObject *pObj, Attachment *pAttachment);

// The render struct (renderstruct.h). Client 0x48c0d8. m_Data3C is
// the "initialized" flag and m_Data34, m_Data38 are the screen width
// and height (ClientDE::ClearScreen, Client 0x407520).
extern RenderStruct g_RenderStruct;

// A global pan texture of the renderer (ClientDE::SetGlobalPanInfo).
// The array of 2 is at Client 0x48c1b8 (g_RenderStruct + 0xe0).
struct GlobalPanInfo
{
	SharedTexture	*m_pTexture;		// +0x00
	float			m_xOffset;			// +0x04
	float			m_zOffset;			// +0x08
	float			m_xScale;			// +0x0c
	float			m_zScale;			// +0x10
};
#define NUM_GLOBALPANS			2
#define RENDER_GLOBALPANS()		((GlobalPanInfo*)&g_RenderStruct.m_pWorld)

// The object lists of the object manager (ObjectMgr +0x178: one DList
// for each object type; ClientDE::FindObjectsInSphere, Client
// 0x408a98).
#define NUM_OBJECTTYPES			10
#define CLIENT_OBJECTLISTS(pMgr)	((DList*)&(pMgr)->m_ObjectMgr[0x178])

// The flags of the animation tracker are a WORD (ClientDE::SetModelLooping
// clears bit 1 with a 16-bit and, Client 0x40ab3e). de_objects.h has a
// DBYTE. Bit 1 is "looping".
#define TRACKER_FLAGS(pTracker)		(*(D_WORD*)&(pTracker)->m_Flags)
#define AT_LOOPING					(1<<1)

// The model of a model instance (ClientDE::GetModelAnimation, Client
// 0x40aa3e): the animations are 0x74 bytes each, at Model +0xf4.
#define MODEL_ANIMS(pModel)			(*(DBYTE**)((DBYTE*)(pModel) + 0xf4))
#define MODELANIM_SIZE				0x74

// The sprite of a poly grid (+0x130) and its tracker (+0x134):
// ClientDE::SetPolyGridTexture (Client 0x40a20d, 0x40a234).
#define POLYGRID_SPRITE(pGrid)		(*(Sprite**)((DBYTE*)(pGrid) + 0x130))
#define POLYGRID_TRACKER(pGrid)		((void*)((DBYTE*)(pGrid) + 0x134))

// The draw modes of cm_Render (the 3.x DRAWMODE_).
#define DRAWMODE_NORMAL		1
#define DRAWMODE_OBJECTLIST	2

// IsIn3D gives a byte (Client 0x407676 tests al). renderstruct.h has
// int, so cast the result.
#define RENDER_ISIN3D()		((DBOOL)g_RenderStruct.IsIn3D())

// The "always clear the screen" console variable (the 3.x
// g_CV_ForceClear). Client 0x48b204.
extern DDWORD g_CV_ForceClear;

// clientmgr.cpp (cdecl; name ours, the 3.x CClientMgr::Render). Draws
// from the camera. Gives FALSE for an error. Client 0x40f440.
BOOL cm_Render(CClientMgr *pClientMgr, LTObject *pCamera, int drawMode, LTObject **pObjects, int nObjects);

// dsys_interface.cpp (the 3.x name). Client 0x4211f0.
void dsi_OnClientShutdown(char *pMsg);

// de_mainworld.cpp (name ours). Reads the info string of a world file.
// Client 0x41b020.
DRESULT w_GetWorldInfoString(DStream *pStream, char *pInfoString, DDWORD maxLen, DDWORD *pActualLen);

// The input manager (input.cpp; the 3.x InputMgr, without
// GetDeviceObjectName). The offsets are from clientde_impl.cpp
// (Client 0x407c0b .. 0x408fbb).
struct InputMgr
{
	DBOOL			(*Init)(InputMgr *pMgr, ConsoleState *pState);			// 0x00
	void			(*Term)(InputMgr *pMgr);								// 0x04
	DBOOL			(*IsInitted)(InputMgr *pMgr);							// 0x08
	void			(*ListDevices)(InputMgr *pMgr);							// 0x0c
	long			(*PlayJoystickEffect)(InputMgr *pMgr, char *pEffectName, float x, float y);	// 0x10
	void			(*ReadInput)(InputMgr *pMgr, DBYTE *pActionsOn, float axisOffsets[3]);	// 0x14
	DBOOL			(*FlushInputBuffers)(InputMgr *pMgr);					// 0x18
	DRESULT			(*ClearInput)();										// 0x1c
	void			(*AddAction)(InputMgr *pMgr, char *pActionName, int actionCode);	// 0x20
	BOOL			(*EnableDevice)(InputMgr *pMgr, char *pDeviceName);	// 0x24
	DBOOL			(*ClearBindings)(InputMgr *pMgr, char *pDeviceName, char *pTriggerName);	// 0x28
	DBOOL			(*AddBinding)(InputMgr *pMgr, char *pDeviceName, char *pTriggerName, char *pActionName, float rangeLow, float rangeHigh);	// 0x2c
	DBOOL			(*ScaleTrigger)(InputMgr *pMgr, char *pDeviceName, char *pTriggerName, float scale);	// 0x30
	DeviceBinding*	(*GetDeviceBindings)(DDWORD nDevice);					// 0x34
	void			(*FreeDeviceBindings)(DeviceBinding *pBindings);		// 0x38
	BOOL			(*StartDeviceTrack)(InputMgr *pMgr, DDWORD nDevices, DDWORD nBufferSize);	// 0x3c
	BOOL			(*TrackDevice)(DeviceInput *pInputArray, DDWORD *pInOut);	// 0x40
	BOOL			(*EndDeviceTrack)();									// 0x44
	DeviceObject*	(*GetDeviceObjects)(DDWORD nDeviceFlags);				// 0x48
	void			(*FreeDeviceObjects)(DeviceObject *pList);				// 0x4c
	BOOL			(*GetDeviceName)(DDWORD nDeviceType, char *pStrBuffer, DDWORD nBufferSize);	// 0x50
	BOOL			(*IsDeviceEnabled)(char *pDeviceName);					// 0x54
};

// The sound manager (sound.cpp, the 3.x CSoundMgr). CClientMgr has it at
// +0x284 (0x644 bytes). The names of the functions are ours.
class CSoundInstance;
class CSoundMgr
{
public:
	DRESULT			GetSound3DProviderLists(void* &pList, BOOL bVerify);	// Client 0x45de70
	DRESULT			InitSound(InitSoundInfo *pSoundInfo);					// Client 0x45d3b0
	void			KillSound(CSoundInstance *pInstance);					// Client 0x45e850
	CSoundInstance*	FindSoundInstance(HSOUNDDE hSound, BOOL bClientSound);	// Client 0x45e980
	void			SetVolume(unsigned short nVolume);						// Client 0x45f1f0
	DBYTE			GetVolume();											// Client 0x45f340
	void			SetListener(BOOL bListenerInClient, DVector *pPos, DVector *pUp, DVector *pForward, BOOL bTeleport);	// Client 0x45f920
	void			PauseSounds();											// Client 0x45fb30
	void			ResumeSounds();											// Client 0x45fb80
	DRESULT			SetReverbProperties(ReverbProperties *pReverbProperties);	// Client 0x45fbd0
	DRESULT			GetReverbProperties(ReverbProperties *pReverbProperties);	// Client 0x45fde0

	DBYTE			m_Unknown_0x0[0x120];
	DDWORD			m_bValid;				// +0x120
	DBYTE			m_Unknown_0x124[0x544 - 0x124];
	DVector			m_ListenerPos;			// +0x544
	DBYTE			m_Unknown_0x550[0x644 - 0x550];
};

// A provider of the sound manager (the list that
// CSoundMgr::GetSound3DProviderLists gives; Client 0x408059).
struct SoundMgrProvider
{
	DDWORD				m_Unknown_0x0;		// +0x00
	DDWORD				m_dwProviderID;		// +0x04
	char				m_szProvider[_MAX_PATH+1];	// +0x08
	DBYTE				m_Unknown_0x10d[3];
	DDWORD				m_dwCaps;			// +0x110
	SoundMgrProvider	*m_pNext;			// +0x114
};

// A sound buffer of the sound manager (Client 0x408411).
struct SoundBuffer
{
	DBYTE			m_Unknown_0x0[0x2c];
	DDWORD			m_dwDuration;			// +0x2c milliseconds
};

// A sound instance of the sound manager (Client 0x408411, 0x4084e0).
class CSoundInstance
{
public:
	virtual void	Unknown00();
	virtual void	Unknown04();
	virtual void	Unknown08();
	virtual void	Unknown0c();
	virtual void	Unknown10();
	virtual void	Unknown14();
	virtual void	Unknown18();
	virtual void	Unknown1c();
	virtual void	Unknown20();
	virtual void	Unknown24();
	virtual void	Unknown28();
	virtual void	Unknown2c();
	virtual void	SetPosition(DVector *pPos, BOOL bForce);	// 0x30
	virtual void	GetPosition(DVector *pPos);					// 0x34

	DDWORD			m_Unknown_0x4;
	SoundBuffer		*m_pSoundBuffer;		// +0x08
	DBYTE			m_Unknown_0xc[0x3c - 0xc];
	DDWORD			m_dwFlags;				// +0x3c bit 2: done
};

// The music driver of the client manager (+0x8c8; cdaudio/musicmgr.h).
// Client 0x40d970 gives it.
SMusicMgr* GetMusicMgr();

// The sound manager of the client manager. Client 0x40d960 gives it.
CSoundMgr* GetSoundMgr();

// The quaternion to a rotation matrix (an inline of the engine:
// d3d/common_draw.cpp has the same).
__inline void quat_ConvertToMatrix(float *pQuat, DMatrix *pMat)
{
	float s, xs, ys, zs, wx, wy, wz, xx, xy, xz, yy, yz, zz;

	s = 2.0f / (pQuat[0]*pQuat[0] + pQuat[1]*pQuat[1] + pQuat[2]*pQuat[2] + pQuat[3]*pQuat[3]);

	xs = s * pQuat[0];
	ys = s * pQuat[1];
	zs = s * pQuat[2];

	wx = xs * pQuat[3];
	wy = ys * pQuat[3];
	wz = zs * pQuat[3];

	xx = xs * pQuat[0];
	xy = ys * pQuat[0];
	xz = zs * pQuat[0];

	yy = ys * pQuat[1];
	yz = zs * pQuat[1];
	zz = zs * pQuat[2];

	pMat->m[0][0] = 1.0f - (yy + zz);
	pMat->m[0][1] = xy - wz;
	pMat->m[0][2] = xz + wy;

	pMat->m[1][0] = xy + wz;
	pMat->m[1][1] = 1.0f - (xx + zz);
	pMat->m[1][2] = yz - wx;

	pMat->m[2][0] = xz - wy;
	pMat->m[2][1] = yz + wx;
	pMat->m[2][2] = 1.0f - (xx + yy);

	pMat->m[0][3] = pMat->m[1][3] = pMat->m[2][3] = pMat->m[3][0] = pMat->m[3][1] = pMat->m[3][2] = 0.0f;
	pMat->m[3][3] = 1.0f;
}


// de_smacker.cpp (names ours). Client 0x41c550, 0x41c870, 0x41c8c0,
// 0x41c8d0.
BOOL smk_StartVideo(char *pFilename, DDWORD flags);
void smk_StopVideo();
BOOL smk_IsVideoPlaying();
void smk_UpdateVideo();


// stringmgr.cpp (names ours). Client 0x460bb0: formats a string of the
// resource module; 0x460c80: makes an HSTRING of the result; 0x460c70:
// frees the result.
void*	str_FormatString(void *hModule, int messageCode, va_list *pMarker, int *pLength);
HSTRING	str_CreateStringFromFormat(void *pFormatted);
void	str_FreeFormat(void *pFormatted);
HSTRING	str_CreateString(char *pString);					// Client 0x460d10
HSTRING	str_CopyString(HSTRING hString);					// Client 0x460db0
DBOOL	str_CompareStrings(HSTRING hString1, HSTRING hString2);	// Client 0x460df0
DBOOL	str_CompareStringsUpper(HSTRING hString1, HSTRING hString2);	// Client 0x460e20
char*	str_GetStringData(HSTRING hString);					// Client 0x460e50

// The 0x404790 file (SPLIT.md: client_ticks.cpp; the 3.x name).
// Client 0x404800.
DBOOL ci_IntersectSegment(ClientIntersectQuery *pQuery, ClientIntersectInfo *pInfo);

// consolecommands.cpp: runs a console command (the 3.x name). Client
// 0x417090.
void c_CommandHandler(char *pCommand);

// The 0x401000 .. 0x403000 client files (cdecl; names ours).
SharedTexture*	cm_GetSharedTexture(CClientMgr *pClientMgr, FileRef *pRef);	// Client 0x401fa0
DRESULT		cm_AddSurfaceEffect(CClientMgr *pClientMgr, SurfaceEffectDesc *pDesc);	// Client 0x401d20
LTObject*	cm_FindObject(CClientMgr *pClientMgr, D_WORD objectID);		// Client 0x402440
void		cm_ScaleObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pScale);	// Client 0x4024a0
void		cm_MoveAndRotateObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pPos, DRotation *pRot);	// Client 0x402890

// The setup of a new client object (the 3.x InternalObjectSetup).
// 0x1c bytes (ClientDE::CreateObject, Client 0x409360).
struct InternalObjectSetup
{
	FileRef				m_Filename;			// +0x00
	FileRef				m_SkinName;			// +0x0c
	ObjectCreateStruct	*m_pSetup;			// +0x18
};

// clientmgr.cpp (cdecl; names ours). Client 0x40f7a0, 0x40f930.
DRESULT cm_AddObjectToClientWorld(CClientMgr *pClientMgr, D_WORD objectID, InternalObjectSetup *pSetup, LTObject **ppObject, DBOOL bMove, DBOOL bRotate);
DRESULT cm_RemoveObject(CClientMgr *pClientMgr, LTObject *pObject);


// The 0x401000 .. 0x403000 client files (cdecl; names ours).
void		cm_RelinkLight(CClientMgr *pClientMgr, LTObject *pLight);		// Client 0x4025b0
void		cm_OnModelAnimChange(CClientMgr *pClientMgr, LTObject *pModel);	// Client 0x4025d0
void		cm_RotateObject(CClientMgr *pClientMgr, LTObject *pObj, DRotation *pRotation);	// Client 0x402830
void		cm_MoveObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pPos, DBOOL bForce);	// Client 0x402690

// animtracker.cpp (the 3.x names). Client 0x401090, 0x401120, 0x4011c0.
DBOOL		trk_IsStopped(LTAnimTracker *pTracker);
void		trk_SetCurAnim(LTAnimTracker *pTracker, HMODELANIM hAnim, DBOOL bAllowTransition);
void		trk_Reset(LTAnimTracker *pTracker);

// The other files of the ClientDE table (names ours where the file is
// not written).
RMode*		dsi_GetRenderModes();								// Client 0x420980
void		dsi_RelinquishRenderModes(RMode *pModes);			// Client 0x420aa0
DRESULT		dsi_GetRenderMode(RMode *pMode);					// Client 0x420ac0
DRESULT		dsi_SetRenderMode(RMode *pMode);					// Client 0x420ae0
DRESULT		dsi_ShutdownRender(DDWORD flags);					// Client 0x420c40
void		dsi_DebugOut(char *pMsg, ...);						// Client 0x41cb00
float		ci_GetVarValueFloat(HCONSOLEVAR hVar);				// Client 0x4424f0
void		ci_StartCounter(struct DCounter_t *pCounter);		// Client 0x427c40
DDWORD		ci_EndCounter(struct DCounter_t *pCounter);			// Client 0x427c50
DRESULT		ci_InterpolateRotation(DRotation *pDest, DRotation *pRot1, DRotation *pRot2, float t);	// Client 0x427c60
DBOOL		ci_GetModelNodeTransform(HOBJECT hObj, char *pNodeName, DVector *pPos, DRotation *pRot);	// Client 0x427990
void		ci_RotateAroundAxis(DRotation *pRotation, DVector *pAxis, float amount);	// Client 0x427fe0
void		ci_EulerRotateX(DRotation *pRotation, float amount);	// Client 0x4283e0
void		ci_EulerRotateY(DRotation *pRotation, float amount);	// Client 0x428480
void		ci_EulerRotateZ(DRotation *pRotation, float amount);	// Client 0x428530
void		ci_AlignRotation(DRotation *pRotation, DVector *pVector, DVector *pUp);	// Client 0x42a050
DRESULT		ci_GetNextModelNode(HOBJECT hObject, HMODELNODE hNode, HMODELNODE *pNext);	// Client 0x42a210
DRESULT		ci_GetModelNodeName(HOBJECT hObject, HMODELNODE hNode, char *pName, DDWORD maxLen);	// Client 0x42a290
DRESULT		ci_GetModelNodeHideStatus(HOBJECT hObj, char *pNodeName, DBOOL *bHidden);	// Client 0x42a330
DRESULT		si_SetModelNodeHideStatus(HOBJECT hObj, char *pNodeName, DBOOL bHidden);	// Client 0x42a3f0
HMODELANIM	ci_GetAnimIndex(HOBJECT hObj, char *pAnimName);		// Client 0x42a5a0
void		ci_FreeString(HSTRING hString);						// Client 0x42a5f0
void		ci_FreeFileList(FileEntry *pHead);					// Client 0x42a7f0
HDELINE		ci_GetNextLine(HLOCALOBJ hObj, HDELINE hPrev);		// Client 0x4314f0
void		ci_GetLineInfo(HDELINE hLine, DELine *pLine);		// Client 0x431540
void		ci_SetLineInfo(HDELINE hLine, DELine *pLine);		// Client 0x4315a0
HDELINE		ci_AddLine(HLOCALOBJ hObj, DELine *pLine);			// Client 0x431850
void		ci_RemoveLine(HLOCALOBJ hObj, HDELINE hLine);		// Client 0x431b60
DDWORD		si_GetObjectFlags(HOBJECT hObj);					// Client 0x450680 (serverde_impl.cpp)
float		si_GetLightRadius(HOBJECT hObj);					// Client 0x450fb0 (serverde_impl.cpp)


// concommand.cpp. Client 0x415010.
int			cp_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs);

// The particle and poly grid code of the renderer (cdecl; names ours).
DRESULT		ps_SetTexture(LTParticleSystem *pSystem, CClientMgr *pClientMgr, char *pTextureName);	// Client 0x440760
void		ps_AddParticles(LTParticleSystem *pSystem, DDWORD nParticles, DVector *pMinOffset, DVector *pMaxOffset, DVector *pMinVelocity, DVector *pMaxVelocity, DVector *pMinColor, DVector *pMaxColor, float minLifetime, float maxLifetime);	// Client 0x440860
void		ps_CalcExtents(LTParticleSystem *pSystem);					// Client 0x440fb0
DBOOL		pg_Setup(LTPolyGrid *pGrid, DDWORD width, DDWORD height, BOOL bHalfTrianges);	// Client 0x4410f0

// sprite.cpp / spritecontrolimpl.cpp (names ours). Client 0x4554c0,
// 0x460440.
DRESULT		spr_Load(CClientMgr *pClientMgr, FileRef *pRef, Sprite **ppSprite);
void		spr_InitTracker(void *pTracker, Sprite *pSprite);


// The part of CommonLT that the client and the server share
// (impl_common.cpp, Client 0x426a00..0x426ce0). The name is the 3.x name.
class CLTCommonShared : public CommonLT
{
public:

	virtual DRESULT	Parse(ConParse *pParse);
	virtual DRESULT GetObjectType(HOBJECT hObj, DDWORD *type);
	virtual DRESULT	GetModelAnimUserDims(HOBJECT hObject, DVector *pDims, HMODELANIM hAnim);
	virtual DRESULT GetRotationVectors(DRotation &rot, DVector &up, DVector &right, DVector &forward);
	virtual DRESULT SetupEuler(DRotation &rot, float pitch, float yaw, float roll);
	virtual DRESULT	CreateMessage(LMessage* &pMsg);
};


// CHECK_PARAMS with a debug level.
#define CHECK_PARAMS2(debugLevel, condition, fnName) \
	if (!(condition)) \
	{ \
		RETURN_ERROR(debugLevel, fnName, DE_INVALIDPARAMS); \
	}

// The first polygon of a surface, and the next polygon of the same
// surface: indexes into WorldBsp::m_Polies, 0xFFFF at the end
// (ClientDE::GetSurfaceBounds, Client 0x406534 and 0x406602). de_world.h
// does not name them yet.
#define SURFACE_FIRSTPOLY(pSurface)	(*(D_WORD*)(pSurface)->m_Unknown_0x58)
#define POLY_NEXTPOLY(pPoly)		(*(D_WORD*)&(pPoly)->m_Unknown_0x14[0x38 - 0x14])

// The surface flag that hides a polygon (ClientDE::SetPolyHideStatus).
#define SURF_INVISIBLE		(1<<2)

// The net manager of the client manager (clientmgr.h has it as bytes).
#define CLIENT_NETMGR(pMgr)		((CNetMgr*)(pMgr)->m_NetMgr)

// The motion info has some fields that motion.h does not name yet
// (CPhysicsLT::UpdateMovement, Client 0x404d12).
#define MOTION_DT(pInfo)			(*(float*)&(pInfo)->m_Unknown_0x04)
#define MOTION_FLAGS(pInfo)			((pInfo)->m_Unknown_0x08[0])
#define MOTION_VELOCITY(pInfo)		(*(DVector**)&(pInfo)->m_Unknown_0x08[1])
#define MOTION_ACCELERATION(pInfo)	(*(DVector**)&(pInfo)->m_Unknown_0x08[2])
#define MOTION_OFFSET(pInfo)		(*(DVector*)(pInfo)->m_Unknown_0x34)


// ------------------------------------------------------------------ //
// The classes.
// ------------------------------------------------------------------ //

// CPhysicsLT for the client. 12 bytes (Client 0x404abc).
class CLTPhysicsClient : public CPhysicsLT
{
public:

					CLTPhysicsClient(CClientMgr *pClientMgr)
					{
						m_pClientMgr = pClientMgr;
						m_ClientServerType = ClientType;
					}

	virtual DRESULT	SetVelocity(HOBJECT hObj, DVector *pVel);
	virtual DRESULT	SetAcceleration(HOBJECT hObj, DVector *pAccel);
	virtual DRESULT	SetObjectDims(HOBJECT hObj, DVector *pNewDims, DDWORD flags);
	virtual DRESULT MoveObject(HOBJECT hObj, DVector *pPos, DDWORD flags);
	virtual DRESULT GetWorldObject(HOBJECT *hObj);
	virtual DRESULT GetGlobalForce(DVector &vec);
	virtual DRESULT SetGlobalForce(DVector &vec);
	virtual DRESULT UpdateMovement(MoveInfo *pInfo);
	virtual DRESULT MovePushObjects(HOBJECT hToMove, DVector &newPos,
		HOBJECT *hPushObjects, DDWORD nPushObjects);
	virtual DRESULT RotatePushObjects(HOBJECT hToMove, DRotation &newRot,
		HOBJECT *hPushObjects, DDWORD nPushObjects);

public:

	CClientMgr		*m_pClientMgr;		// +0x08
};


// CommonLT for the client. 8 bytes (Client 0x404a99).
class CLTCommonClient : public CLTCommonShared
{
public:

					CLTCommonClient(CClientMgr *pClientMgr)
					{
						m_pClientMgr = pClientMgr;
					}

	virtual DRESULT GetPointStatus(DVector *pPoint);
	virtual DRESULT GetPointShade(DVector *pPoint, DVector *pColor);
	virtual DRESULT	GetPolyTextureFlags(HPOLY hPoly, DDWORD *pFlags);

public:

	CClientMgr		*m_pClientMgr;		// +0x04
};


// The class that implements the virtual functions of ClientDE. 0x3b0
// bytes (Client 0x404a72).
class CLTClient : public ClientDE
{
public:

	friend ClientDE* ci_CreateClientDE(CClientMgr *pClientMgr);

	// Client 0x406460 (the scalar deleting destructor).
	virtual			~CLTClient()
	{
		delete m_pCommonLT;
		delete m_pPhysicsLT;
	}

	// CSBase.
	virtual HMESSAGEWRITE	StartHMessageWrite();

	// ClientDE.
	virtual DRESULT GetPointStatus(DVector *pPoint);
	virtual DRESULT	GetPointShade(DVector *pPoint, DVector *pColor);
	virtual DRESULT	OpenFile(char *pFilename, DStream **pStream);
	virtual DRESULT	GetSConValueFloat(char *pName, float &val);
	virtual DRESULT	GetSConValueString(char *pName, char *valBuf, DDWORD bufLen);
	virtual float	GetServerConVarValueFloat(char *pName);
	virtual char*	GetServerConVarValueString(char *pName);
	virtual DRESULT	SetupEuler(DRotation *pRotation, float pitch, float yaw, float roll);
	virtual DRESULT GetRotationVectors(DRotation *pRotation, DVector *pUp, DVector *pRight, DVector *pForward);
	virtual HMESSAGEWRITE	StartMessage(DBYTE messageID);
	virtual DRESULT			EndMessage(HMESSAGEWRITE hMessage);
	virtual DRESULT			EndMessage2(HMESSAGEWRITE hMessage, DDWORD flags);
	virtual DRESULT	SendToServer(LMessage &msg, DBYTE msgID, DDWORD flags);
	virtual DRESULT	ProcessAttachments(HOBJECT hObj);
	virtual DEParticle*	AddParticle(HLOCALOBJ hObj, DVector *pPos, DVector *pVelocity, DVector *pColor, float lifeTime);
	virtual DRESULT GetSpriteControl(HLOCALOBJ hObj, SpriteControl* &pControl);
	virtual DRESULT	StartQuery(char *pInfo);
	virtual DRESULT UpdateQuery();
	virtual DRESULT GetQueryResults(NetSession* &pListHead);
	virtual DRESULT EndQuery();

public:

	CClientMgr		*m_pClientMgr;		// +0x3ac (Client 0x404a9b)
};


// The function table of ClientDE. Client 0x406c40.
void ci_SetupClientDE(ClientDE *pClientDE);
// The surface functions of the table. Client 0x40b3a0.
void ci_SetupSurfaceFunctions(ClientDE *pClientDE);



// ------------------------------------------------------------------ //
// Creation.
// ------------------------------------------------------------------ //

// Client 0x404a70.
ClientDE* ci_CreateClientDE(CClientMgr *pClientMgr)
{
	CLTClient *pClientDE;

	pClientDE = new CLTClient;
	ci_SetupClientDE(pClientDE);
	pClientDE->m_pClientMgr = pClientMgr;
	pClientDE->m_pCommonLT = new CLTCommonClient(pClientMgr);
	pClientDE->m_pPhysicsLT = new CLTPhysicsClient(pClientMgr);
	return pClientDE;
}



// ------------------------------------------------------------------ //
// CLTPhysicsClient.
// ------------------------------------------------------------------ //

// Client 0x404b00.
DRESULT CLTPhysicsClient::SetVelocity(HOBJECT hObj, DVector *pVel)
{
	CHECK_PARAMS(hObj, CPhysicsLT::SetVelocity);

	hObj->m_Velocity = *pVel;
	hObj->m_InternalFlags |= IFLAG_APPLYPHYSICS;
	return DE_OK;
}


// Client 0x404b70.
DRESULT CLTPhysicsClient::SetAcceleration(HOBJECT hObj, DVector *pAccel)
{
	CHECK_PARAMS(hObj, CPhysicsLT::SetAcceleration);

	hObj->m_Acceleration = *pAccel;
	hObj->m_InternalFlags |= IFLAG_APPLYPHYSICS;
	return DE_OK;
}


// Client 0x404bf0.
DRESULT CLTPhysicsClient::MoveObject(HOBJECT hObj, DVector *pPos, DDWORD flags)
{
	MoveState moveState;
	DDWORD moFlags;
	CClientShell *pShell;

	CHECK_PARAMS(hObj, CPhysicsLT::MoveObject);

	pShell = m_pClientMgr->m_pCurShell;
	if (!pShell || !pShell->m_pWorld)
	{
		RETURN_ERROR(3, CPhysicsLT::MoveObject, LT_NOTINITIALIZED);
	}

	moveState.Setup(pShell->m_pWorld->m_pWorldBsp, m_pClientMgr->m_MoveAbstract, hObj, hObj->m_BPriority);

	moFlags = MO_DETACHSTANDING;
	if (flags & MOVEOBJECT_TELEPORT)
		moFlags |= MO_TELEPORT;

	::MoveObject(&moveState, *pPos, moFlags);
	return DE_OK;
}


// Client 0x404d00.
// NEAR: ours is 10 bytes larger; the blocks are in a different order.
DRESULT CLTPhysicsClient::UpdateMovement(MoveInfo *pInfo)
{
	MotionInfo *pMotion;
	LTObject *pObj;
	CClientMgr *pMgr;

	CHECK_PARAMS(pInfo && pInfo->m_hObject, CPhysicsLT::UpdateMovement);

	pMgr = m_pClientMgr;
	pMgr->m_MotionInfo.m_pObject = pInfo->m_hObject;
	pMotion = &pMgr->m_MotionInfo;
	MOTION_DT(pMotion) = pInfo->m_dt;

	pObj = pMotion->m_pObject;
	MOTION_VELOCITY(pMotion) = &pObj->m_Velocity;
	MOTION_ACCELERATION(pMotion) = &pObj->m_Acceleration;
	MOTION_FLAGS(pMotion) = pObj->m_Flags;

	if (!(pObj->m_InternalFlags & IFLAG_APPLYPHYSICS))
	{
		// RETAIL BUG: pInfo->m_Offset is not set here. The caller
		// keeps its own old value.
		MOTION_OFFSET(pMotion).Init();
		return DE_OK;
	}

	CalcMotion(pMotion);
	pInfo->m_Offset = MOTION_OFFSET(pMotion);
	return DE_OK;
}


// Client 0x404dc0.
DRESULT CLTPhysicsClient::SetObjectDims(HOBJECT hObj, DVector *pNewDims, DDWORD flags)
{
	DVector newDims;
	MoveState moveState;
	CClientShell *pShell;

	// RETAIL BUG: the error names "SPhysicsLT" (a copy of the server's code).
	CHECK_PARAMS(hObj && pNewDims, SPhysicsLT::SetObjectDims);

	pShell = m_pClientMgr->m_pCurShell;
	if (!pShell || !pShell->m_pWorld)
	{
		RETURN_ERROR(1, CPhysicsLT::SetObjectDims, DE_INVALIDPARAMS);
	}

	newDims = *pNewDims;

	// Not allowed to change a WorldModel's dimensions!
	if (hObj->m_ObjectType != OT_CONTAINER && hObj->m_ObjectType != OT_WORLDMODEL)
	{
		moveState.Setup(m_pClientMgr->m_pCurShell->m_pWorld->m_pWorldBsp, m_pClientMgr->m_MoveAbstract, hObj, hObj->m_BPriority);
		if (ChangeObjectDimensions(&moveState, &newDims, flags & SETDIMS_PUSHOBJECTS, TRUE))
		{
			return DE_OK;
		}
		else
		{
			*pNewDims = newDims;
			return DE_ERROR;
		}
	}
	else
	{
		return DE_INVALIDPARAMS;
	}
}


// Client 0x404f20.
DRESULT CLTPhysicsClient::GetWorldObject(HOBJECT *hObj)
{
	*hObj = (HOBJECT)m_pClientMgr->m_Unknown_0xd24;
	return DE_OK;
}


// Client 0x404f40.
DRESULT CLTPhysicsClient::GetGlobalForce(DVector &vec)
{
	vec = m_pClientMgr->m_MotionInfo.m_Force;
	return DE_OK;
}


// Client 0x404f60.
DRESULT CLTPhysicsClient::SetGlobalForce(DVector &vec)
{
	m_pClientMgr->m_MotionInfo.SetForce(&vec);
	return DE_OK;
}


// Client 0x405000.
DRESULT CLTPhysicsClient::MovePushObjects(HOBJECT hToMove, DVector &newPos, 
	HOBJECT *hPushObjects, DDWORD nPushObjects)
{
	MoveState moveState;
	CClientShell *pShell;

	CHECK_PARAMS(hToMove && hPushObjects, CPhysicsLT::MovePushObjects);

	pShell = m_pClientMgr->m_pCurShell;
	if (!pShell || !pShell->m_pWorld)
	{
		RETURN_ERROR(3, CPhysicsLT::MovePushObjects, LT_NOTINITIALIZED);
	}

	moveState.Setup(pShell->m_pWorld->m_pWorldBsp, m_pClientMgr->m_MoveAbstract, hToMove, hToMove->m_BPriority);
	moveState.m_CustomTestObjects = hPushObjects;
	moveState.m_nCustomTestObjects = nPushObjects;
	::MoveObject(&moveState, newPos, MO_DETACHSTANDING|MO_MOVESTANDINGONS|MO_GOTHRUWORLD);
	return DE_OK;
}


// Client 0x405110.
DRESULT CLTPhysicsClient::RotatePushObjects(HOBJECT hToMove, DRotation &newRot, 
	HOBJECT *hPushObjects, DDWORD nPushObjects)
{
	MoveState moveState;
	CClientShell *pShell;

	// RETAIL BUG: the error names MovePushObjects (a copy of the code above).
	CHECK_PARAMS(hToMove && hPushObjects, CPhysicsLT::MovePushObjects);

	pShell = m_pClientMgr->m_pCurShell;
	if (!pShell || !pShell->m_pWorld)
	{
		RETURN_ERROR(3, CPhysicsLT::RotatePushObjects, LT_NOTINITIALIZED);
	}

	if (hToMove->m_ObjectType != OT_WORLDMODEL && hToMove->m_ObjectType != OT_CONTAINER)
	{
		RETURN_ERROR(3, CPhysicsLT::RotatePushObjects, DE_INVALIDPARAMS);
	}

	moveState.Setup(pShell->m_pWorld->m_pWorldBsp, m_pClientMgr->m_MoveAbstract, hToMove, hToMove->m_BPriority);
	moveState.m_CustomTestObjects = hPushObjects;
	moveState.m_nCustomTestObjects = nPushObjects;
	RotateWorldModel(&moveState, &newRot);
	return DE_OK;
}



// ------------------------------------------------------------------ //
// CLTCommonClient.
// ------------------------------------------------------------------ //

// The polygon of an HPOLY: the world model index in the high word
// (0xFFFF is the main world), the node index in the low word.
inline WorldPoly* w_GetPolyFromHPoly(MainWorld *pWorld, HPOLY hPoly)
{
	DDWORD iWorld, index;
	WorldBsp *pBsp;

	iWorld = hPoly >> 16;
	index = hPoly & 0xFFFF;

	if (iWorld == 0xFFFF)
	{
		pBsp = pWorld->m_pWorldBsp;
	}
	else
	{
		if (iWorld >= pWorld->m_nWorldModels)
			return DNULL;

		pBsp = pWorld->m_WorldModels[iWorld]->m_pOriginalBsp;
	}

	if (index >= pBsp->m_nNodes)
		return DNULL;

	return pBsp->m_Nodes[index].m_pPoly;
}


// Client 0x405240.
DRESULT CLTCommonClient::GetPolyTextureFlags(HPOLY hPoly, DDWORD *pFlags)
{
	WorldPoly *pPoly;
	CClientShell *pShell;

	pShell = m_pClientMgr->m_pCurShell;
	if (!pShell || !pShell->m_pWorld)
	{
		RETURN_ERROR(2, CommonLT::GetPolyTextureFlags, LT_NOTINITIALIZED);
	}

	*pFlags = 0;

	pPoly = w_GetPolyFromHPoly(m_pClientMgr->m_pCurShell->m_pWorld, hPoly);
	if (pPoly)
	{
		*pFlags = pPoly->m_pSurface->m_Unknown_0x54;
		return DE_OK;
	}
	else
	{
		RETURN_ERROR(2, CommonLT::GetPolyTextureFlags, DE_ERROR);
	}
}


// Client 0x405350.
DRESULT CLTCommonClient::GetPointStatus(DVector *pPoint)
{
	CClientShell *pShell;

	pShell = m_pClientMgr->m_pCurShell;
	if (!pShell || !pShell->m_pWorld)
		return DE_NOTINWORLD;

	return ic_IsPointInsideWorld(pShell->m_pWorld->m_pWorldBsp->m_RootNode, pPoint) ? DE_INSIDE : DE_OUTSIDE;
}


void w_DoLightLookup(LightTable *pTable, DVector *pPos, DBYTE *pRGB);

// Client 0x405390.
DRESULT CLTCommonClient::GetPointShade(DVector *pPoint, DVector *pColor)
{
	DBYTE rgb[4];
	CClientShell *pShell;

	if (!pPoint || !pColor)
		RETURN_ERROR(1, ClientDE::OpenFile, DE_INVALIDPARAMS);

	pShell = m_pClientMgr->m_pCurShell;
	if (!pShell || !pShell->m_pWorld)
		return DE_NOTINWORLD;

	w_DoLightLookup(&pShell->m_pWorld->m_LightTable, pPoint, rgb);

	pColor->x = (float)rgb[2];
	pColor->y = (float)rgb[1];
	pColor->z = (float)rgb[0];
	return DE_OK;
}


// One cell of the light grid.
struct LightSample
{
	DBYTE	b, g, r, a;
};

// The light of the world at a point: the eight cells of the light
// grid around it, blended along y, then x, then z. Client 0x405470.
// NEAR: only the stack slot of iy differs.
void w_DoLightLookup(LightTable *pTable, DVector *pPos, DBYTE *pRGB)
{
	DVector v, vInv;
	DVector s[8];
	DVector a[2], b[2];
	float fz;
	LightSample *pCell;
	int ix, iy, iz;

	VEC_SUB(v, *pPos, pTable->m_Origin);
	v.x *= pTable->m_InvCellSize.x;
	v.y *= pTable->m_InvCellSize.y;
	v.z *= pTable->m_InvCellSize.z;

	ix = (int)v.x;
	iy = (int)v.y;
	iz = (int)v.z;

	if (ix < 0)
		ix = 0;
	else if (ix > pTable->m_MaxX)
		ix = pTable->m_MaxX;

	if (iy < 0)
		iy = 0;
	else if (iy > pTable->m_MaxY)
		iy = pTable->m_MaxY;

	if (iz < 0)
		iz = 0;
	else if (iz > pTable->m_MaxZ)
		iz = pTable->m_MaxZ;

	v.x -= (float)floor(v.x);
	v.y -= (float)floor(v.y);
	fz = v.z - (float)floor(v.z);
	vInv.x = 1.0f - v.x;
	vInv.y = 1.0f - v.y;
	vInv.z = 1.0f - fz;

	pCell = &((LightSample*)pTable->m_pData)[ix + pTable->m_YStride*iy + pTable->m_ZStride*iz];

	s[0].x = pCell[pTable->m_YStride].r;
	s[0].y = pCell[pTable->m_YStride].g;
	s[0].z = pCell[pTable->m_YStride].b;
	s[1].x = pCell[pTable->m_YStride+1].r;
	s[1].y = pCell[pTable->m_YStride+1].g;
	s[1].z = pCell[pTable->m_YStride+1].b;
	s[2].x = pCell[0].r;
	s[2].y = pCell[0].g;
	s[2].z = pCell[0].b;
	s[3].x = pCell[1].r;
	s[3].y = pCell[1].g;
	s[3].z = pCell[1].b;

	pCell += pTable->m_ZStride;
	s[4].x = pCell[pTable->m_YStride].r;
	s[4].y = pCell[pTable->m_YStride].g;
	s[4].z = pCell[pTable->m_YStride].b;
	s[5].x = pCell[pTable->m_YStride+1].r;
	s[5].y = pCell[pTable->m_YStride+1].g;
	s[5].z = pCell[pTable->m_YStride+1].b;
	s[6].x = pCell[0].r;
	s[6].y = pCell[0].g;
	s[6].z = pCell[0].b;
	s[7].x = pCell[1].r;
	s[7].y = pCell[1].g;
	s[7].z = pCell[1].b;

	VEC_MULSCALAR(a[0], s[2], vInv.y);
	VEC_ADDSCALED(a[0], a[0], s[0], v.y);
	VEC_MULSCALAR(a[1], s[3], vInv.y);
	VEC_ADDSCALED(a[1], a[1], s[1], v.y);
	VEC_MULSCALAR(b[0], a[0], vInv.x);
	VEC_ADDSCALED(b[0], b[0], a[1], v.x);
	VEC_MULSCALAR(a[0], s[6], vInv.y);
	VEC_ADDSCALED(a[0], a[0], s[4], v.y);
	VEC_MULSCALAR(a[1], s[7], vInv.y);
	VEC_ADDSCALED(a[1], a[1], s[5], v.y);
	VEC_MULSCALAR(b[1], a[0], vInv.x);
	VEC_ADDSCALED(b[1], b[1], a[1], v.x);
	VEC_MULSCALAR(v, b[0], vInv.z);
	VEC_ADDSCALED(v, v, b[1], fz);

	pRGB[2] = (DBYTE)v.x;
	pRGB[1] = (DBYTE)v.y;
	pRGB[0] = (DBYTE)v.z;
}



// ------------------------------------------------------------------ //
// CLTClient.
// ------------------------------------------------------------------ //

// Client 0x4059c0.
DRESULT CLTClient::OpenFile(char *pFilename, DStream **pStream)
{
	FileRef ref;

	if (!pFilename || !pStream)
	{
		RETURN_ERROR(1, ClientDE::OpenFile, DE_INVALIDPARAMS);
	}

	ref.m_FileType = FILE_ANYFILE;
	ref.m_pFilename = pFilename;
	*pStream = cfm_OpenFile(m_pClientMgr->m_hFileMgr, &ref);
	if (*pStream)
	{
		return DE_OK;
	}
	else
	{
		RETURN_ERROR(3, ClientDE::OpenFile, DE_NOTFOUND);
	}
}


// Client 0x405a90.
// NEAR: retail saves edi after the type test, and the return for a
// failed allocation does not share the exit of the type test.
DEParticle* CLTClient::AddParticle(HLOCALOBJ hObj, DVector *pPos, DVector *pVelocity, DVector *pColor, float lifeTime)
{
	LTParticleSystem *pSystem;
	PSParticle *pParticle;

	if (hObj && hObj->m_ObjectType == OT_PARTICLESYSTEM)
	{
		pSystem = (LTParticleSystem*)hObj;

		pParticle = (PSParticle*)sb_Allocate(pSystem->m_pParticleBank);
		if (!pParticle)
			return DNULL;

		if (pPos->x < pSystem->m_MinPos.x)
			pSystem->m_MinPos.x = pPos->x;
		if (pPos->y < pSystem->m_MinPos.y)
			pSystem->m_MinPos.y = pPos->y;
		if (pPos->z < pSystem->m_MinPos.z)
			pSystem->m_MinPos.z = pPos->z;

		if (pPos->x > pSystem->m_MaxPos.x)
			pSystem->m_MaxPos.x = pPos->x;
		if (pPos->y > pSystem->m_MaxPos.y)
			pSystem->m_MaxPos.y = pPos->y;
		if (pPos->z > pSystem->m_MaxPos.z)
			pSystem->m_MaxPos.z = pPos->z;

		VEC_COPY(pParticle->m_Pos, *pPos);
		VEC_COPY(pParticle->m_Color, *pColor);
		VEC_COPY(pParticle->m_Velocity, *pVelocity);
		pParticle->m_Unknown_0x28 = lifeTime;

		pParticle->m_pPrev = pSystem->m_ParticleHead.m_pPrev;
		pParticle->m_pNext = &pSystem->m_ParticleHead;
		pParticle->m_pNext->m_pPrev = pParticle;
		pParticle->m_pPrev->m_pNext = pParticle;

		++pSystem->m_nParticles;
		++pSystem->m_nChangedParticles;
		return (DEParticle*)pParticle;
	}

	return DNULL;
}


// Client 0x405c00.
DRESULT CLTClient::StartQuery(char *pInfo)
{
	CBaseDriver *pDriver = CLIENT_NETMGR(m_pClientMgr)->m_pMainDriver;

	if (pDriver)
		return pDriver->StartQuery(pInfo);
	else
		RETURN_ERROR(1, StartQuery, LT_NOTINITIALIZED);
}


// Client 0x405c60.
DRESULT CLTClient::UpdateQuery()
{
	CBaseDriver *pDriver = CLIENT_NETMGR(m_pClientMgr)->m_pMainDriver;

	if (pDriver)
		return pDriver->UpdateQuery();
	else
		RETURN_ERROR(1, UpdateQuery, LT_NOTINITIALIZED);
}


// Client 0x405cb0.
DRESULT CLTClient::GetQueryResults(NetSession* &pListHead)
{
	CBaseDriver *pDriver;

	pListHead = DNULL;

	pDriver = CLIENT_NETMGR(m_pClientMgr)->m_pMainDriver;
	if (pDriver)
		return pDriver->GetQueryResults(pListHead);
	else
		RETURN_ERROR(1, GetQueryResults, LT_NOTINITIALIZED);
}


// Client 0x405d10.
DRESULT CLTClient::EndQuery()
{
	CBaseDriver *pDriver = CLIENT_NETMGR(m_pClientMgr)->m_pMainDriver;

	if (pDriver)
		return pDriver->EndQuery();
	else
		RETURN_ERROR(1, EndQuery, LT_NOTINITIALIZED);
}


// Client 0x405d60.
DRESULT CLTClient::GetSConValueFloat(char *pName, float &val)
{
	LTCommandVar *pVar;

	CHECK_PARAMS(pName, ClientDE::GetSConValueFloat);

	val = 0.0f;

	pVar = cc_FindConsoleVar(&m_pClientMgr->m_ServerConsoleMirror, pName);
	if (pVar)
	{
		val = pVar->floatVal;
		return DE_OK;
	}
	else
	{
		RETURN_ERROR_PARAM(2, ClientDE::GetSConValueFloat, DE_NOTFOUND, pName);
	}
}


// Client 0x405e10.
DRESULT CLTClient::GetSConValueString(char *pName, char *valBuf, DDWORD bufLen)
{
	LTCommandVar *pVar;

	CHECK_PARAMS(pName && (bufLen > 0), ClientDE::GetSConValueString);

	valBuf[0] = 0;

	pVar = cc_FindConsoleVar(&m_pClientMgr->m_ServerConsoleMirror, pName);
	if (pVar)
	{
		strncpy(valBuf, pVar->pStringVal, bufLen-1);
		valBuf[bufLen-1] = 0;
		return DE_OK;
	}
	else
	{
		RETURN_ERROR_PARAM(2, ClientDE::GetSConValueString, DE_NOTFOUND, pName);
	}
}


// Client 0x405ee0.
float CLTClient::GetServerConVarValueFloat(char *pName)
{
	LTCommandVar *pVar;

	if (pName)
	{
		pVar = cc_FindConsoleVar(&m_pClientMgr->m_ServerConsoleMirror, pName);
		if (pVar)
			return pVar->floatVal;
	}

	return 0.0f;
}


// Client 0x405f10.
char* CLTClient::GetServerConVarValueString(char *pName)
{
	LTCommandVar *pVar;

	if (pName)
	{
		pVar = cc_FindConsoleVar(&m_pClientMgr->m_ServerConsoleMirror, pName);
		if (pVar)
			return pVar->pStringVal;
	}

	return DNULL;
}


// Client 0x405f40.
DRESULT CLTClient::SendToServer(LMessage &msg, DBYTE msgID, DDWORD flags)
{
	((LMessageImpl&)msg).m_pPacket->m_Data[0] = CMSG_MESSAGE;
	((LMessageImpl&)msg).m_pPacket->WriteType(msgID);

	if (m_pClientMgr->m_pCurShell)
	{
		CLIENT_NETMGR(m_pClientMgr)->SendPacket(((LMessageImpl&)msg).m_pPacket, m_pClientMgr->m_pCurShell->m_pServerConn, flags);
		return DE_OK;
	}
	else
	{
		RETURN_ERROR(2, ClientDE::SendToServer, LT_NOTINITIALIZED);
	}
}


// Client 0x406110.
DRESULT CLTClient::ProcessAttachments(HOBJECT hObj)
{
	Attachment *pAttachment;

	CHECK_PARAMS(hObj, ClientDE::ProcessAttachments);

	for (pAttachment=hObj->m_Attachments; pAttachment; pAttachment=pAttachment->m_pNext)
	{
		r_ProcessAttachment(hObj, pAttachment);
	}

	return DE_OK;
}


// Client 0x406180.
DRESULT CLTClient::GetSpriteControl(HLOCALOBJ hObj, SpriteControl* &pControl)
{
	CHECK_PARAMS(hObj && hObj->m_ObjectType == OT_SPRITE, ClientDE::GetSpriteControl);

	pControl = (SpriteControl*)&((SpriteInstance*)hObj)->m_SpriteControl_vfptr;
	return DE_OK;
}


// Client 0x4061e0.
DRESULT CLTClient::GetPointStatus(DVector *pPoint)
{
	return m_pCommonLT->GetPointStatus(pPoint);
}


// Client 0x406200.
DRESULT CLTClient::GetPointShade(DVector *pPoint, DVector *pColor)
{
	return m_pCommonLT->GetPointShade(pPoint, pColor);
}


// Client 0x406220.
DRESULT CLTClient::GetRotationVectors(DRotation *pRotation, DVector *pUp, DVector *pRight, DVector *pForward)
{
	CHECK_PARAMS(pRotation && pUp && pRight && pForward, ClientDE::GetRotationVectors);

	return m_pCommonLT->GetRotationVectors(*pRotation, *pUp, *pRight, *pForward);
}


// Client 0x4062a0.
DRESULT CLTClient::SetupEuler(DRotation *pRotation, float pitch, float yaw, float roll)
{
	CHECK_PARAMS(pRotation, ClientDE::SetupEuler);

	return m_pCommonLT->SetupEuler(*pRotation, pitch, yaw, roll);
}


// Client 0x406310.
HMESSAGEWRITE CLTClient::StartMessage(DBYTE messageID)
{
	CPacket *pPacket;
	LMessageImpl *pMsg;

	pPacket = m_pClientMgr->AllocPacket();
	if (pPacket)
	{
		pMsg = &pPacket->m_Msg;
		pMsg->m_MessageID = messageID;
		return (HMESSAGEWRITE)pMsg;
	}

	return DNULL;
}


// Client 0x406340.
DRESULT CLTClient::EndMessage2(HMESSAGEWRITE hMessage, DDWORD flags)
{
	LMessageImpl *pMsg;
	DRESULT dResult;

	CHECK_PARAMS(hMessage, ClientDE::EndMessage2);

	pMsg = (LMessageImpl*)hMessage;
	dResult = SendToServer(*pMsg, (DBYTE)pMsg->m_MessageID, flags);
	pMsg->Release();
	return dResult;
}


// Client 0x4063b0.
DRESULT CLTClient::EndMessage(HMESSAGEWRITE hMessage)
{
	return EndMessage2(hMessage, MESSAGE_GUARANTEED);
}


// Client 0x4063d0.
// NEAR: ours inlines CMoArray::SetSize; retail calls Client 0x40ab90
// and 0x43edf0.
HMESSAGEWRITE CLTClient::StartHMessageWrite()
{
	CPacket *pPacket;

	pPacket = m_pClientMgr->AllocPacket();
	pPacket->Init(0x2000, PACKET_DEFAULTSIZE);
	return (HMESSAGEWRITE)&pPacket->m_Msg;
}



// ------------------------------------------------------------------ //
// The functions of the ClientDE table.
// ------------------------------------------------------------------ //

// The polygon of an HPOLY in the current world, or NULL.
inline WorldPoly* ci_GetPolyFromHPoly(HPOLY hPoly)
{
	CClientShell *pShell;

	pShell = g_pClientMgr->m_pCurShell;
	if (!pShell || !pShell->m_pWorld)
		return DNULL;

	return w_GetPolyFromHPoly(pShell->m_pWorld, hPoly);
}


// Client 0x4064d0.
DBOOL ci_GetSurfaceBounds(SurfaceData *pSurface, DVector *pMin, DVector *pMax)
{
	CClientShell *pShell;
	WorldBsp *pBsp;
	WorldPoly *pPoly;
	Vertex *pVert;
	D_WORD iPoly, i;

	pShell = g_pClientMgr->m_pCurShell;
	if (!pShell || !pShell->m_pWorld || !pSurface || !pMin || !pMax)
		return FALSE;

	pBsp = pShell->m_pWorld->m_pWorldBsp;

	VEC_SET(*pMin, 100000.0f, 100000.0f, 100000.0f);
	VEC_SET(*pMax, -100000.0f, -100000.0f, -100000.0f);

	// The polygons of the surface are a list (the first one is in the
	// surface, the next one is in each polygon).
	iPoly = SURFACE_FIRSTPOLY((Surface*)pSurface);
	while (iPoly != 0xFFFF)
	{
		pPoly = pBsp->m_Polies[iPoly];

		for (i=0; i < pPoly->m_nVertices; i++)
		{
			pVert = pPoly->m_Vertices[i].m_Vertex;
			VEC_MIN(*pMin, pVert->m_Vec, *pMin);
			VEC_MAX(*pMax, pVert->m_Vec, *pMax);
		}

		iPoly = POLY_NEXTPOLY(pPoly);
	}

	return TRUE;
}


// Client 0x406620.
DRESULT ci_SetPolyHideStatus(HPOLY hPoly, DBOOL bHide)
{
	WorldPoly *pPoly;

	CHECK_PARAMS2(1, hPoly, ClientDE::SetPolyHideStatus);

	pPoly = ci_GetPolyFromHPoly(hPoly);
	if (pPoly)
	{
		if (bHide)
			pPoly->m_pSurface->m_Flags |= SURF_INVISIBLE;
		else
			pPoly->m_pSurface->m_Flags &= ~SURF_INVISIBLE;

		return DE_OK;
	}

	RETURN_ERROR(1, ClientDE::SetPolyHideStatus, DE_ERROR);
}


// Client 0x406720.
DRESULT ci_GetPolyIndex(HPOLY hPoly, DDWORD *pIndex)
{
	CClientShell *pShell;
	MainWorld *pWorld;
	WorldPoly *pPoly;
	WorldBsp *pBsp;
	DDWORD i;

	CHECK_PARAMS2(1, hPoly && pIndex, ClientDE::GetPolyIndex);

	*pIndex = 0;

	pShell = g_pClientMgr->m_pCurShell;
	if (pShell && pShell->m_pWorld)
	{
		pWorld = pShell->m_pWorld;
		pPoly = w_GetPolyFromHPoly(pWorld, hPoly);
		if (pPoly)
		{
			pBsp = pWorld->m_pWorldBsp;
			for (i=0; i < pBsp->m_nPolies; i++)
			{
				if (pBsp->m_Polies[i] == pPoly)
				{
					*pIndex = i;
					return DE_OK;
				}
			}
		}
	}

	RETURN_ERROR(1, ClientDE::GetPolyIndex, DE_ERROR);
}


// Client 0x406830.
DRESULT ci_GetPolyTextureFlags(HPOLY hPoly, DDWORD *pFlags)
{
	WorldPoly *pPoly;

	CHECK_PARAMS2(1, hPoly && pFlags, ClientDE::GetPolyTextureFlags);

	*pFlags = 0;

	pPoly = ci_GetPolyFromHPoly(hPoly);
	if (pPoly)
	{
		*pFlags = pPoly->m_pSurface->m_Unknown_0x54;
		return DE_OK;
	}

	RETURN_ERROR(2, ClientDE::GetPolyTextureFlags, DE_ERROR);
}


// Client 0x406930.
DRESULT ci_SetModelHook(ModelHookFn fn, void *pUser)
{
	g_pClientMgr->m_Unknown_0x1034 = (DDWORD)fn;
	g_pClientMgr->m_Unknown_0x1038 = (DDWORD)pUser;
	return DE_OK;
}


// Client 0x406960.
DRESULT ci_InitNetworking(char *pDriver, DDWORD dwFlags)
{
	if (g_pClientMgr->m_pCurShell)
	{
		delete g_pClientMgr->m_pCurShell;
		g_pClientMgr->m_pCurShell = DNULL;
	}

	CLIENT_NETMGR(g_pClientMgr)->InitDrivers();
	return DE_OK;
}


// Client 0x4069a0.
DRESULT ci_GetServiceList(NetService* &pListHead)
{
	return CLIENT_NETMGR(g_pClientMgr)->GetServiceList(pListHead);
}


// Client 0x4069c0.
DRESULT ci_FreeServiceList(NetService *pListHead)
{
	// RETAIL BUG: the error names GetServiceList.
	CHECK_PARAMS(pListHead, ClientDE::GetServiceList);

	return CLIENT_NETMGR(g_pClientMgr)->FreeServiceList(pListHead);
}


// Client 0x406a10.
DRESULT ci_SelectService(HNETSERVICE hNetService)
{
	CHECK_PARAMS(hNetService, ClientDE::SelectService);

	return CLIENT_NETMGR(g_pClientMgr)->SelectService(hNetService);
}


// Client 0x406a60.
DRESULT ci_GetSessionList(NetSession* &pListHead, char *pInfo)
{
	return CLIENT_NETMGR(g_pClientMgr)->GetSessionList(pListHead, pInfo);
}


// Client 0x406a80.
DRESULT ci_FreeSessionList(NetSession *pListHead)
{
	return CLIENT_NETMGR(g_pClientMgr)->FreeSessionList(pListHead);
}


// Client 0x406aa0.
DRESULT ci_GetTcpIpAddress(char *sAddress, DDWORD dwBufferSize)
{
	D_WORD hostPort;

	CHECK_PARAMS2(1, sAddress, ClientDE::GetTcpIpAddress);

	return CLIENT_NETMGR(g_pClientMgr)->GetTcpIpAddress(sAddress, dwBufferSize, hostPort);
}


// Client 0x406b00.
DRESULT ci_IsLobbyLaunched(char *sDriver)
{
	CBaseDriver *pDriver;

	if (!sDriver)
		sDriver = "dplay2";

	pDriver = CLIENT_NETMGR(g_pClientMgr)->GetDriver(sDriver);
	if (!pDriver)
		pDriver = CLIENT_NETMGR(g_pClientMgr)->AddDriver(sDriver);

	if (!pDriver)
		RETURN_ERROR(1, ClientDE::IsLobbyLaunched, DE_ERROR);

	return pDriver->IsLobbyLaunched() ? DE_OK : DE_ERROR;
}


// Client 0x406b80.
DRESULT ci_GetLobbyLaunchInfo(char *sDriver, void **ppLobbyLaunchData)
{
	CBaseDriver *pDriver;

	CHECK_PARAMS2(1, ppLobbyLaunchData, ClientDE::GetLobbyLaunchInfo);

	if (!sDriver)
		sDriver = "dplay2";

	pDriver = CLIENT_NETMGR(g_pClientMgr)->GetDriver(sDriver);
	if (!pDriver)
		pDriver = CLIENT_NETMGR(g_pClientMgr)->AddDriver(sDriver);

	if (!pDriver)
		goto Error;

	if (!pDriver->GetLobbyLaunchInfo(ppLobbyLaunchData))
		goto Error;

	return DE_OK;

Error:
	RETURN_ERROR(1, ClientDE::GetLobbyLaunchInfo, DE_ERROR);
}


// Defined below in this file.
DRESULT ci_StartGame(StartGameRequest *pRequest);
DRESULT ci_GetGameMode(int *mode);
DRESULT ci_GetLocalClientID(DDWORD *pID);
DBOOL ci_IsConnected();
void ci_Disconnect();
void ci_Shutdown();
void ci_ShutdownWithMessage(char *pMsg, ...);
DRESULT ci_FlipScreen(DDWORD flags);
DRESULT ci_ClearScreen(DRect *pClearRect, DDWORD flags);
DRESULT ci_Start3D();
DRESULT ci_RenderCamera(HLOCALOBJ hCamera);
DRESULT ci_RenderObjects(HLOCALOBJ hCamera, HLOCALOBJ *pObjects, int nObjects);
DRESULT ci_StartOptimized2D();
DRESULT ci_EndOptimized2D();
DRESULT ci_End3D();
FileEntry* ci_GetFileList(char *pDirName);
DRESULT ci_GetWorldInfoString(char *pFilename, char *pInfoString, DDWORD maxLen, DDWORD *pActualLen);
DRESULT ci_ReadConfigFile(char *pFilename);
DRESULT ci_WriteConfigFile(char *pFilename);
void ci_GetAxisOffsets(DFLOAT *offsets);
void ci_PlayJoystickEffect(char *pEffectName, float x, float y);
DBOOL ci_InitMusic(char *szMusicDLL);
DBOOL ci_SetMusicDirectory(char *szMusicDirectory);
DBOOL ci_InitInstruments(char *szDLSFile, char *szStyleFile);
DBOOL ci_LoadSong(char *szSong);
void ci_DestroyAllSongs();
DBOOL ci_PlayBreak(char *szSong, DDWORD dwBoundaryFlags);
void ci_StopMusic(DDWORD dwBoundaryFlags);
DBOOL ci_PauseMusic();
DBOOL ci_ResumeMusic();
DBOOL ci_AddSongToPlayList(char *szPlayList, char *szSong);
void ci_DeletePlayList(char *szPlayList);
DBOOL ci_PlayList(char *szPlayList, char *szTransition, DBOOL bLoop, DDWORD dwBoundaryFlags);
DBOOL ci_PlayMotif(char *szMotif, DBOOL bLoop);
void ci_StopMotif(char *szMotif);
short ci_GetMusicVolume();
void ci_SetMusicVolume(short wVolume);
DRESULT ci_InitSound(InitSoundInfo *pSoundInfo);
DRESULT ci_GetSound3DProviderLists(Sound3DProvider *&pSound3DProviderList, DBOOL bVerify);
void ci_ReleaseSound3DProviderList(Sound3DProvider *pSound3DProviderList);
unsigned short ci_GetSoundVolume();
void ci_SetSoundVolume(unsigned short nVolume);
DRESULT ci_SetReverbProperties(ReverbProperties *pReverbProperties);
DRESULT ci_GetReverbProperties(ReverbProperties *pReverbProperties);
DRESULT ci_PlaySound(PlaySoundInfo *pPlaySoundInfo);
DRESULT ci_SetSoundPosition(HSOUNDDE hSound, DVector *pPos);
DRESULT ci_GetSoundPosition(HSOUNDDE hSound, DVector *pPos);
void ci_PauseSounds();
void ci_ResumeSounds();
DRESULT ci_GetSoundDuration(HSOUNDDE hSound, DFLOAT *fDuration);
DBOOL ci_IsDone(HSOUNDDE pSoundHandle);
void ci_KillSound(HSOUNDDE pSoundHandle);
void ci_SetListener(DBOOL bListenerInClient, DVector *pPos, DRotation *pRot);
DRESULT ci_StartVideo(char *pFilename, DDWORD flags);
DRESULT ci_StopVideo();
DRESULT ci_UpdateVideo();
DRESULT ci_IsVideoPlaying();
HSTRING ci_FormatString(int messageCode, ...);
HSTRING ci_CopyString(HSTRING hString);
HSTRING ci_CreateString(char *pString);
DBOOL ci_CompareStrings(HSTRING hString1, HSTRING hString2);
DBOOL ci_CompareStringsUpper(HSTRING hString1, HSTRING hString2);
char* ci_GetStringData(HSTRING hString);
DBOOL ci_CastRay(ClientIntersectQuery *pQuery, ClientIntersectInfo *pInfo);
DRESULT ci_FindObjectsInSphere(DVector *pCenter, float radius, HLOCALOBJ *inObjects, DDWORD nInObjects, DDWORD *nOutObjects, DDWORD *nFound);
DRESULT ci_RegisterConsoleProgram(char *pName, ConsoleProgramFn fn);
DRESULT ci_UnregisterConsoleProgram(char *pName);
HCONSOLEVAR ci_GetConsoleVar(char *pName);
char* ci_GetVarValueString(HCONSOLEVAR hVar);
DRESULT ci_SetGlobalPanTexture(DDWORD index, char *pFilename);
DRESULT ci_SetGlobalPanInfo(DDWORD index, float xOffset, float zOffset, float xScale, float zScale);
DRESULT ci_AddSurfaceEffect(SurfaceEffectDesc *pDesc);
void ci_SetInputState(DBOOL bOn);
DRESULT ci_ClearInput();
DeviceBinding* ci_GetDeviceBindings(DDWORD nDevice);
void ci_FreeDeviceBindings(DeviceBinding *pBindings);
DRESULT ci_StartDeviceTrack(DDWORD nDevices, DDWORD nBufferSize);
DRESULT ci_TrackDevice(DeviceInput *pInputArray, DDWORD *pnInOut);
DRESULT ci_EndDeviceTrack();
DeviceObject* ci_GetDeviceObjects(DDWORD nDeviceFlags);
void ci_FreeDeviceObjects(DeviceObject *pList);
DRESULT ci_GetDeviceName(DDWORD nDeviceType, char *pStrBuffer, DDWORD nBufferSize);
DRESULT ci_IsDeviceEnabled(char *strDeviceName, DBOOL *pIsEnabled);
DRESULT ci_EnableDevice(char *strDeviceName);
float ci_GetTime();
float ci_GetFrameTime();
float ci_GetGameTime();
float ci_GetGameFrameTime();
void ci_CPrint(char *pMsg, ...);
DBOOL ci_IsCommandOn(int commandNum);
void ci_RunConsoleString(char *pString);
LPCLIENTSHELLDE ci_GetClientShell();
HLOCALOBJ ci_GetClientObject();
void ci_GetGlobalLightScale(DVector *pScale);
void ci_SetGlobalLightScale(DVector *pScale);
void ci_OffsetGlobalLightScale(DVector *pOffset);
HLOCALOBJ ci_CreateObject(ObjectCreateStruct *pStruct);
DRESULT ci_DeleteObject(HLOCALOBJ hObj);
DRESULT ci_GetAttachments(HLOCALOBJ hObj, HLOCALOBJ *inList, DDWORD inListSize, DDWORD *outListSize, DDWORD *outNumAttachments);
DRESULT ci_GetObjectScale(HLOCALOBJ hObj, DVector *pScale);
DRESULT ci_SetObjectScale(HLOCALOBJ hObj, DVector *pScale);
void ci_GetObjectPos(HLOCALOBJ hObj, DVector *pPos);
void ci_SetObjectPos(HLOCALOBJ hObj, DVector *pPos);
void ci_GetObjectRotation(HLOCALOBJ hObj, DRotation *pRotation);
void ci_SetObjectRotation(HLOCALOBJ hObj, DRotation *pRotation);
void ci_SetObjectPosAndRotation(HLOCALOBJ hObj, DVector *pPos, DRotation *pRotation);
void ci_GetObjectColor(HLOCALOBJ hObject, float *r, float *g, float *b, float *a);
void ci_SetObjectColor(HLOCALOBJ hObject, float r, float g, float b, float a);
void ci_SetObjectFlags(HLOCALOBJ hObj, DDWORD flags);
DRESULT ci_GetObjectUserFlags(HLOCALOBJ hObj, DDWORD *pFlags);
DRESULT ci_SetObjectUserFlags(HLOCALOBJ hObj, DDWORD flags);
DDWORD ci_GetObjectClientFlags(HLOCALOBJ hObj);
void ci_SetObjectClientFlags(HLOCALOBJ hObj, DDWORD flags);
void* ci_GetObjectUserData(HLOCALOBJ hObj);
void ci_SetObjectUserData(HLOCALOBJ hObj, void *pData);
DDWORD ci_GetObjectType(HLOCALOBJ hObj);
DRESULT ci_Get3DCameraPt(HLOCALOBJ hCamera, int sx, int sy, DVector *pOut);
void ci_GetCameraFOV(HLOCALOBJ hObj, float *pX, float *pY);
void ci_SetCameraFOV(HLOCALOBJ hObj, float fovX, float fovY);
void ci_GetCameraRect(HLOCALOBJ hObj, DBOOL *bFullscreen, int *left, int *top, int *right, int *bottom);
void ci_SetCameraRect(HLOCALOBJ hObj, DBOOL bFullscreen, int left, int top, int right, int bottom);
DBOOL ci_GetCameraLightAdd(HLOCALOBJ hCamera, DVector *pAdd);
DBOOL ci_SetCameraLightAdd(HLOCALOBJ hCamera, DVector *pAdd);
DRESULT ci_SetupParticleSystem(HLOCALOBJ hObj, char *pTextureName, float gravityAccel, DDWORD flags, float particleRadius);
DRESULT ci_SetSoftwarePSColor(HLOCALOBJ hObj, float r, float g, float b);
void ci_AddParticles(HLOCALOBJ hObj, DDWORD nParticles, DVector *pMinOffset, DVector *pMaxOffset, DVector *pMinVelocity, DVector *pMaxVelocity, DVector *pMinColor, DVector *pMaxColor, float minLifetime, float maxLifetime);
DBOOL ci_GetParticles(HLOCALOBJ hObj, DEParticle **pHead, DEParticle **pTail);
void ci_GetParticlePos(HLOCALOBJ hSystem, DEParticle *pParticle, DVector *pPos);
void ci_SetParticlePos(HLOCALOBJ hSystem, DEParticle *pParticle, DVector *pPos);
void ci_RemoveParticle(HLOCALOBJ hSystem, DEParticle *pParticle);
DRESULT ci_OptimizeParticles(HLOCALOBJ hSystem);
DBOOL ci_SetupPolyGrid(HLOCALOBJ hObj, DDWORD width, DDWORD height, DBOOL bHalfTrianges);
DRESULT ci_SetPolyGridEnvMap(HLOCALOBJ hObj, char *pFilename);
DRESULT ci_SetPolyGridTexture(HLOCALOBJ hObj, char *pFilename);
DRESULT ci_GetPolyGridTextureInfo(HLOCALOBJ hObj, float *xPan, float *yPan, float *xScale, float *yScale);
DRESULT ci_SetPolyGridTextureInfo(HLOCALOBJ hObj, float xPan, float yPan, float xScale, float yScale);
DRESULT ci_GetPolyGridInfo(HLOCALOBJ hObj, char **pBytes, DDWORD *pWidth, DDWORD *pHeight, PGColor **pColorTable);
DRESULT ci_FitPolyGrid(HLOCALOBJ hObj, DVector *pMin, DVector *pMax, DVector *pPos, DVector *pScale);
void ci_GetLightColor(HLOCALOBJ hObj, float *r, float *g, float *b);
void ci_SetLightColor(HLOCALOBJ hObj, float r, float g, float b);
void ci_SetLightRadius(HLOCALOBJ hObj, float radius);
DBOOL ci_GetContainerCode(HLOCALOBJ hObj, D_WORD *pCode);
DDWORD ci_GetPointContainers(DVector *pPoint, HLOCALOBJ *pList, DDWORD maxListSize);
DRESULT ci_ClipSprite(HLOCALOBJ hObj, HPOLY hPoly);
DDWORD ci_GetModelAnimation(HLOCALOBJ hObj);
void ci_SetModelAnimation(HLOCALOBJ hObj, DDWORD iAnim);
DRESULT ci_ResetModelAnimation(HLOCALOBJ hObj);
DDWORD ci_GetModelPlaybackState(HLOCALOBJ hObj);
DBOOL ci_GetModelLooping(HLOCALOBJ hObj);
void ci_SetModelLooping(HLOCALOBJ hObj, DBOOL bLoop);
int ci_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs);


// Client 0x406c40. Fills the function table. The order of the stores is the
// retail order. GetEngineHook (+0x37c) is not set here.
void ci_SetupClientDE(ClientDE *pClientDE)
{
	pClientDE->StartGame = ci_StartGame;
	pClientDE->GetGameMode = ci_GetGameMode;
	pClientDE->GetLocalClientID = ci_GetLocalClientID;
	pClientDE->IsConnected = ci_IsConnected;
	pClientDE->Disconnect = ci_Disconnect;
	pClientDE->Shutdown = ci_Shutdown;
	pClientDE->ShutdownWithMessage = ci_ShutdownWithMessage;
	pClientDE->FlipScreen = ci_FlipScreen;
	pClientDE->ClearScreen = ci_ClearScreen;
	pClientDE->Start3D = ci_Start3D;
	pClientDE->RenderCamera = ci_RenderCamera;
	pClientDE->RenderObjects = ci_RenderObjects;
	pClientDE->StartOptimized2D = ci_StartOptimized2D;
	pClientDE->EndOptimized2D = ci_EndOptimized2D;
	pClientDE->End3D = ci_End3D;
	pClientDE->GetRenderModes = dsi_GetRenderModes;
	pClientDE->RelinquishRenderModes = dsi_RelinquishRenderModes;
	pClientDE->SetRenderMode = dsi_SetRenderMode;
	pClientDE->GetRenderMode = dsi_GetRenderMode;
	pClientDE->ShutdownRender = dsi_ShutdownRender;
	pClientDE->GetFileList = ci_GetFileList;
	pClientDE->FreeFileList = ci_FreeFileList;
	pClientDE->GetWorldInfoString = ci_GetWorldInfoString;
	pClientDE->ReadConfigFile = ci_ReadConfigFile;
	pClientDE->WriteConfigFile = ci_WriteConfigFile;
	pClientDE->GetAxisOffsets = ci_GetAxisOffsets;
	pClientDE->PlayJoystickEffect = ci_PlayJoystickEffect;
	pClientDE->InitMusic = ci_InitMusic;
	pClientDE->SetMusicDirectory = ci_SetMusicDirectory;
	pClientDE->InitInstruments = ci_InitInstruments;
	pClientDE->LoadSong = ci_LoadSong;
	pClientDE->DestroyAllSongs = ci_DestroyAllSongs;
	pClientDE->PlayBreak = ci_PlayBreak;
	pClientDE->StopMusic = ci_StopMusic;
	pClientDE->PauseMusic = ci_PauseMusic;
	pClientDE->ResumeMusic = ci_ResumeMusic;
	pClientDE->AddSongToPlayList = ci_AddSongToPlayList;
	pClientDE->DeletePlayList = ci_DeletePlayList;
	pClientDE->PlayList = ci_PlayList;
	pClientDE->PlayMotif = ci_PlayMotif;
	pClientDE->StopMotif = ci_StopMotif;
	pClientDE->GetMusicVolume = ci_GetMusicVolume;
	pClientDE->SetMusicVolume = ci_SetMusicVolume;
	pClientDE->InitSound = ci_InitSound;
	pClientDE->GetSound3DProviderLists = ci_GetSound3DProviderLists;
	pClientDE->ReleaseSound3DProviderList = ci_ReleaseSound3DProviderList;
	pClientDE->GetSoundVolume = ci_GetSoundVolume;
	pClientDE->SetSoundVolume = ci_SetSoundVolume;
	pClientDE->SetReverbProperties = ci_SetReverbProperties;
	pClientDE->GetReverbProperties = ci_GetReverbProperties;
	pClientDE->PlaySound = ci_PlaySound;
	pClientDE->SetSoundPosition = ci_SetSoundPosition;
	pClientDE->GetSoundPosition = ci_GetSoundPosition;
	pClientDE->PauseSounds = ci_PauseSounds;
	pClientDE->ResumeSounds = ci_ResumeSounds;
	pClientDE->GetSoundDuration = ci_GetSoundDuration;
	pClientDE->IsDone = ci_IsDone;
	pClientDE->KillSound = ci_KillSound;
	pClientDE->SetListener = ci_SetListener;
	pClientDE->StartVideo = ci_StartVideo;
	pClientDE->StopVideo = ci_StopVideo;
	pClientDE->UpdateVideo = ci_UpdateVideo;
	pClientDE->IsVideoPlaying = ci_IsVideoPlaying;
	pClientDE->FormatString = ci_FormatString;
	pClientDE->CopyString = ci_CopyString;
	pClientDE->CreateString = ci_CreateString;
	pClientDE->FreeString = ci_FreeString;
	pClientDE->CompareStrings = ci_CompareStrings;
	pClientDE->CompareStringsUpper = ci_CompareStringsUpper;
	pClientDE->GetStringData = ci_GetStringData;
	pClientDE->IntersectSegment = ci_IntersectSegment;
	pClientDE->CastRay = ci_CastRay;
	pClientDE->FindObjectsInSphere = ci_FindObjectsInSphere;
	pClientDE->RegisterConsoleProgram = ci_RegisterConsoleProgram;
	pClientDE->UnregisterConsoleProgram = ci_UnregisterConsoleProgram;
	pClientDE->GetConsoleVar = ci_GetConsoleVar;
	pClientDE->GetVarValueFloat = ci_GetVarValueFloat;
	pClientDE->GetVarValueString = ci_GetVarValueString;
	pClientDE->StartCounter = ci_StartCounter;
	pClientDE->EndCounter = ci_EndCounter;
	pClientDE->SetGlobalPanTexture = ci_SetGlobalPanTexture;
	pClientDE->SetGlobalPanInfo = ci_SetGlobalPanInfo;
	pClientDE->AddSurfaceEffect = ci_AddSurfaceEffect;
	pClientDE->SetInputState = ci_SetInputState;
	pClientDE->ClearInput = ci_ClearInput;
	pClientDE->GetDeviceBindings = ci_GetDeviceBindings;
	pClientDE->FreeDeviceBindings = ci_FreeDeviceBindings;
	pClientDE->StartDeviceTrack = ci_StartDeviceTrack;
	pClientDE->TrackDevice = ci_TrackDevice;
	pClientDE->EndDeviceTrack = ci_EndDeviceTrack;
	pClientDE->GetDeviceObjects = ci_GetDeviceObjects;
	pClientDE->FreeDeviceObjects = ci_FreeDeviceObjects;
	pClientDE->GetDeviceName = ci_GetDeviceName;
	pClientDE->IsDeviceEnabled = ci_IsDeviceEnabled;
	pClientDE->EnableDevice = ci_EnableDevice;
	pClientDE->GetTime = ci_GetTime;
	pClientDE->GetFrameTime = ci_GetFrameTime;
	pClientDE->GetGameTime = ci_GetGameTime;
	pClientDE->GetGameFrameTime = ci_GetGameFrameTime;
	pClientDE->CPrint = ci_CPrint;
	pClientDE->DebugOut = dsi_DebugOut;
	pClientDE->IsCommandOn = ci_IsCommandOn;
	pClientDE->RunConsoleString = ci_RunConsoleString;
	pClientDE->GetClientShell = ci_GetClientShell;
	pClientDE->GetClientObject = ci_GetClientObject;
	pClientDE->EulerRotateX = ci_EulerRotateX;
	pClientDE->EulerRotateY = ci_EulerRotateY;
	pClientDE->EulerRotateZ = ci_EulerRotateZ;
	pClientDE->RotateAroundAxis = ci_RotateAroundAxis;
	pClientDE->AlignRotation = ci_AlignRotation;
	pClientDE->InterpolateRotation = ci_InterpolateRotation;
	pClientDE->GetGlobalLightScale = ci_GetGlobalLightScale;
	pClientDE->SetGlobalLightScale = ci_SetGlobalLightScale;
	pClientDE->OffsetGlobalLightScale = ci_OffsetGlobalLightScale;
	pClientDE->CreateObject = ci_CreateObject;
	pClientDE->DeleteObject = ci_DeleteObject;
	pClientDE->GetAttachments = ci_GetAttachments;
	pClientDE->GetObjectScale = ci_GetObjectScale;
	pClientDE->SetObjectScale = ci_SetObjectScale;
	pClientDE->GetObjectPos = ci_GetObjectPos;
	pClientDE->SetObjectPos = ci_SetObjectPos;
	pClientDE->GetObjectRotation = ci_GetObjectRotation;
	pClientDE->SetObjectRotation = ci_SetObjectRotation;
	pClientDE->SetObjectPosAndRotation = ci_SetObjectPosAndRotation;
	pClientDE->GetObjectColor = ci_GetObjectColor;
	pClientDE->SetObjectColor = ci_SetObjectColor;
	pClientDE->GetObjectFlags = si_GetObjectFlags;
	pClientDE->SetObjectFlags = ci_SetObjectFlags;
	pClientDE->GetObjectUserFlags = ci_GetObjectUserFlags;
	pClientDE->SetObjectUserFlags = ci_SetObjectUserFlags;
	pClientDE->GetObjectClientFlags = ci_GetObjectClientFlags;
	pClientDE->SetObjectClientFlags = ci_SetObjectClientFlags;
	pClientDE->GetObjectUserData = ci_GetObjectUserData;
	pClientDE->SetObjectUserData = ci_SetObjectUserData;
	pClientDE->GetObjectType = ci_GetObjectType;
	pClientDE->Get3DCameraPt = ci_Get3DCameraPt;
	pClientDE->GetCameraFOV = ci_GetCameraFOV;
	pClientDE->SetCameraFOV = ci_SetCameraFOV;
	pClientDE->GetCameraRect = ci_GetCameraRect;
	pClientDE->SetCameraRect = ci_SetCameraRect;
	pClientDE->GetCameraLightAdd = ci_GetCameraLightAdd;
	pClientDE->SetCameraLightAdd = ci_SetCameraLightAdd;
	pClientDE->SetupParticleSystem = ci_SetupParticleSystem;
	pClientDE->SetSoftwarePSColor = ci_SetSoftwarePSColor;
	pClientDE->AddParticles = ci_AddParticles;
	pClientDE->GetParticles = ci_GetParticles;
	pClientDE->GetParticlePos = ci_GetParticlePos;
	pClientDE->SetParticlePos = ci_SetParticlePos;
	pClientDE->RemoveParticle = ci_RemoveParticle;
	pClientDE->OptimizeParticles = ci_OptimizeParticles;
	pClientDE->GetNextLine = ci_GetNextLine;
	pClientDE->GetLineInfo = ci_GetLineInfo;
	pClientDE->SetLineInfo = ci_SetLineInfo;
	pClientDE->AddLine = ci_AddLine;
	pClientDE->RemoveLine = ci_RemoveLine;
	pClientDE->SetupPolyGrid = ci_SetupPolyGrid;
	pClientDE->SetPolyGridEnvMap = ci_SetPolyGridEnvMap;
	pClientDE->SetPolyGridTexture = ci_SetPolyGridTexture;
	pClientDE->GetPolyGridTextureInfo = ci_GetPolyGridTextureInfo;
	pClientDE->SetPolyGridTextureInfo = ci_SetPolyGridTextureInfo;
	pClientDE->GetPolyGridInfo = ci_GetPolyGridInfo;
	pClientDE->FitPolyGrid = ci_FitPolyGrid;
	pClientDE->GetLightColor = ci_GetLightColor;
	pClientDE->SetLightColor = ci_SetLightColor;
	pClientDE->GetLightRadius = si_GetLightRadius;
	pClientDE->SetLightRadius = ci_SetLightRadius;
	pClientDE->GetContainerCode = ci_GetContainerCode;
	pClientDE->GetPointContainers = ci_GetPointContainers;
	pClientDE->ClipSprite = ci_ClipSprite;
	pClientDE->GetNextModelNode = ci_GetNextModelNode;
	pClientDE->GetModelNodeName = ci_GetModelNodeName;
	pClientDE->GetModelNodeHideStatus = ci_GetModelNodeHideStatus;
	pClientDE->SetModelNodeHideStatus = si_SetModelNodeHideStatus;
	pClientDE->GetModelNodeTransform = ci_GetModelNodeTransform;
	pClientDE->GetModelAnimation = ci_GetModelAnimation;
	pClientDE->SetModelAnimation = ci_SetModelAnimation;
	pClientDE->GetAnimIndex = ci_GetAnimIndex;
	pClientDE->ResetModelAnimation = ci_ResetModelAnimation;
	pClientDE->GetModelPlaybackState = ci_GetModelPlaybackState;
	pClientDE->GetModelLooping = ci_GetModelLooping;
	pClientDE->SetModelLooping = ci_SetModelLooping;
	pClientDE->Parse = ci_Parse;
	pClientDE->GetSurfaceBounds = ci_GetSurfaceBounds;
	pClientDE->SetPolyHideStatus = ci_SetPolyHideStatus;
	pClientDE->GetPolyIndex = ci_GetPolyIndex;
	pClientDE->GetPolyTextureFlags = ci_GetPolyTextureFlags;
	pClientDE->SetModelHook = ci_SetModelHook;
	pClientDE->InitNetworking = ci_InitNetworking;
	pClientDE->GetServiceList = ci_GetServiceList;
	pClientDE->FreeServiceList = ci_FreeServiceList;
	pClientDE->SelectService = ci_SelectService;
	pClientDE->GetSessionList = ci_GetSessionList;
	pClientDE->FreeSessionList = ci_FreeSessionList;
	pClientDE->GetLobbyLaunchInfo = ci_GetLobbyLaunchInfo;
	pClientDE->IsLobbyLaunched = ci_IsLobbyLaunched;
	pClientDE->GetTcpIpAddress = ci_GetTcpIpAddress;

	ci_SetupSurfaceFunctions(pClientDE);
}


// Client 0x4073a0.
DRESULT ci_StartGame(StartGameRequest *pRequest)
{
	return g_pClientMgr->StartShell(pRequest);
}


// Client 0x4073c0.
DRESULT ci_GetGameMode(int *mode)
{
	if (g_pClientMgr->m_pCurShell)
		*mode = g_pClientMgr->m_pCurShell->m_StartType;
	else
		*mode = GAMEMODE_NONE;

	return DE_OK;
}


// Client 0x4073f0.
DRESULT ci_GetLocalClientID(DDWORD *pID)
{
	*pID = 0;

	if (!g_pClientMgr->m_pCurShell || g_pClientMgr->m_pCurShell->m_ClientID == (D_WORD)-1)
	{
		return DE_NOTCONNECTED;
	}

	*pID = g_pClientMgr->m_pCurShell->m_ClientID;
	return DE_OK;
}


// Client 0x407430.
DBOOL ci_IsConnected()
{
	return !!g_pClientMgr->m_pCurShell;
}


// Client 0x407450.
void ci_Disconnect()
{
	if (g_pClientMgr->m_pCurShell)
	{
		delete g_pClientMgr->m_pCurShell;
		g_pClientMgr->m_pCurShell = DNULL;
	}
}


// Client 0x407480.
void ci_ShutdownWithMessage(char *pMsg, ...)
{
	va_list marker;
	char str[500];

	va_start(marker, pMsg);
	vsprintf(str, pMsg, marker);
	va_end(marker);

	dsi_OnClientShutdown(str);
}


// Client 0x4074b0.
void ci_Shutdown()
{
	ci_ShutdownWithMessage("");
}


// Client 0x4074c0.
DRESULT ci_FlipScreen(DDWORD flags)
{
	if (!g_RenderStruct.m_Data3C)
		RETURN_ERROR(1, FlipScreen, LT_NOTINITIALIZED);

	g_pClientMgr->ShowDrawSurface(flags & FLIPSCREEN_CANDRAWCONSOLE);
	return DE_OK;
}


// Client 0x407520.
DRESULT ci_ClearScreen(DRect *pClearRect, DDWORD flags)
{
	DRect clearRect;

	if (!g_RenderStruct.m_Data3C)
		RETURN_ERROR(1, ClearScreen, LT_NOTINITIALIZED);

	if (pClearRect)
	{
		clearRect = *pClearRect;

		clearRect.left = DCLAMP(clearRect.left, 0, (int)g_RenderStruct.m_Data34);
		clearRect.right = DCLAMP(clearRect.right, 0, (int)g_RenderStruct.m_Data34);
		clearRect.top = DCLAMP(clearRect.top, 0, (int)g_RenderStruct.m_Data38);
		clearRect.bottom = DCLAMP(clearRect.bottom, 0, (int)g_RenderStruct.m_Data38);
	}
	else
	{
		clearRect.left = clearRect.top = 0;
		clearRect.right = g_RenderStruct.m_Data34;
		clearRect.bottom = g_RenderStruct.m_Data38;
	}

	if (g_CV_ForceClear)
		flags |= CLEARSCREEN_SCREEN;

	g_RenderStruct.Clear((RECT*)&clearRect, flags);
	return DE_OK;
}


// Client 0x407630.
DRESULT ci_Start3D()
{
	if (!g_RenderStruct.m_Data3C)
		RETURN_ERROR(1, Start3D, LT_NOTINITIALIZED);

	if (RENDER_ISIN3D())
		RETURN_ERROR(1, Start3D, LT_ALREADYIN3D);

	g_RenderStruct.Start3D();
	return DE_OK;
}


// Client 0x4076c0.
DRESULT ci_RenderCamera(HLOCALOBJ hCamera)
{
	if (!g_RenderStruct.m_Data3C)
		RETURN_ERROR(15, RenderCamera, LT_NOTINITIALIZED);

	if (!RENDER_ISIN3D())
		RETURN_ERROR(15, RenderCamera, LT_NOTIN3D);

	if (!hCamera || hCamera->m_ObjectType != OT_CAMERA)
		RETURN_ERROR(15, RenderCamera, DE_INVALIDPARAMS);

	cm_Render(g_pClientMgr, hCamera, DRAWMODE_NORMAL, DNULL, 0);
	return DE_OK;
}


// Client 0x4077a0.
DRESULT ci_RenderObjects(HLOCALOBJ hCamera, HLOCALOBJ *pObjects, int nObjects)
{
	// RETAIL BUG: the checks name RenderCamera.
	if (!g_RenderStruct.m_Data3C)
		RETURN_ERROR(1, RenderCamera, LT_NOTINITIALIZED);

	if (!RENDER_ISIN3D())
		RETURN_ERROR(1, RenderCamera, LT_NOTIN3D);

	if (!hCamera || hCamera->m_ObjectType != OT_CAMERA)
		RETURN_ERROR(1, RenderCamera, DE_INVALIDPARAMS);

	if (!pObjects || nObjects <= 0)
		return DE_OK;

	if (cm_Render(g_pClientMgr, hCamera, DRAWMODE_OBJECTLIST, pObjects, nObjects))
		return DE_OK;
	else
		RETURN_ERROR(1, RenderObjects, LT_ERROR);
}


// Client 0x4078d0.
DRESULT ci_StartOptimized2D()
{
	if (!g_RenderStruct.m_Data3C)
		RETURN_ERROR(1, StartOptimized2D, LT_NOTINITIALIZED);

	if (!RENDER_ISIN3D())
		RETURN_ERROR(1, StartOptimized2D, LT_NOTIN3D);

	g_RenderStruct.StartOptimized2D();
	return DE_OK;
}


// Client 0x407960.
DRESULT ci_EndOptimized2D()
{
	if (!g_RenderStruct.m_Data3C)
		RETURN_ERROR(1, EndOptimized2D, LT_NOTINITIALIZED);

	if (!RENDER_ISIN3D())
		RETURN_ERROR(1, EndOptimized2D, LT_NOTIN3D);

	g_RenderStruct.EndOptimized2D();
	return DE_OK;
}


// Client 0x4079f0.
DRESULT ci_End3D()
{
	if (!g_RenderStruct.m_Data3C)
		RETURN_ERROR(1, End3D, LT_NOTINITIALIZED);

	if (!RENDER_ISIN3D())
		RETURN_ERROR(1, End3D, LT_NOTIN3D);

	g_RenderStruct.End3D();
	return DE_OK;
}


// Client 0x407a80.
FileEntry* ci_GetFileList(char *pDirName)
{
	return cfm_GetFileList(g_pClientMgr->m_hFileMgr, pDirName);
}


// Client 0x407aa0.
DRESULT ci_GetWorldInfoString(char *pFilename, char *pInfoString, DDWORD maxLen, DDWORD *pActualLen)
{
	FileRef ref;
	DStream *pStream;
	DRESULT dResult;

	ref.m_pFilename = pFilename;
	ref.m_FileType = FILE_ANYFILE;
	pStream = cfm_OpenFile(g_pClientMgr->m_hFileMgr, &ref);
	if (!pStream)
		RETURN_ERROR(1, GetWorldInfoString, DE_NOTFOUND);

	dResult = w_GetWorldInfoString(pStream, pInfoString, maxLen, pActualLen);
	pStream->Release();

	if (dResult == DE_OK)
		return DE_OK;
	else
		RETURN_ERROR(1, GetWorldInfoString, DE_INVALIDWORLDFILE);
}


// Client 0x407b80.
DRESULT ci_ReadConfigFile(char *pFilename)
{
	return cc_RunConfigFile(&g_ClientConsoleState, pFilename, 0, VARFLAG_SAVE) ? DE_OK : DE_ERROR;
}


// Client 0x407ba0.
DRESULT ci_WriteConfigFile(char *pFilename)
{
	return cc_SaveConfigFile(&g_ClientConsoleState, pFilename) ? DE_OK : DE_ERROR;
}


// Client 0x407bc0.
void ci_GetAxisOffsets(DFLOAT *offsets)
{
	offsets[0] = *(float*)&g_pClientMgr->m_Unknown_0xff0;
	offsets[1] = *(float*)&g_pClientMgr->m_Unknown_0xff4;
	offsets[2] = *(float*)&g_pClientMgr->m_Unknown_0xff8;
}


// Client 0x407bf0.
void ci_PlayJoystickEffect(char *pEffectName, float x, float y)
{
	g_pClientMgr->m_InputMgr->PlayJoystickEffect(g_pClientMgr->m_InputMgr, pEffectName, x, y);
}


// Client 0x407c20.
DBOOL ci_InitMusic(char *szMusicDLL)
{
	return g_pClientMgr->InitMusic(szMusicDLL) ? DE_OK : DE_ERROR;
}


// Client 0x407c40.
DBOOL ci_SetMusicDirectory(char *szMusicDirectory)
{
	if (!GetMusicMgr()->m_bValid)
		return FALSE;

	GetMusicMgr()->Stop(0);
	return GetMusicMgr()->SetDataDirectory(szMusicDirectory);
}


// Client 0x407c70.
DBOOL ci_InitInstruments(char *szDLSFile, char *szStyleFile)
{
	if (GetMusicMgr()->m_bValid)
	{
		GetMusicMgr()->Stop(0);
		if (GetMusicMgr()->m_ulCaps & MUSIC_INSTRUMENTSET)
			return GetMusicMgr()->InitInstruments(szDLSFile, szStyleFile);
	}

	return FALSE;
}


// Client 0x407cb0.
DBOOL ci_LoadSong(char *szSong)
{
	if (!GetMusicMgr()->m_bValid)
		return FALSE;

	if (!GetMusicMgr()->GetSong(szSong))
	{
		if (!GetMusicMgr()->CreateSong(szSong))
			return FALSE;
	}

	return TRUE;
}


// Client 0x407cf0.
void ci_DestroyAllSongs()
{
	if (GetMusicMgr()->m_bValid)
		GetMusicMgr()->DestroyAllSongs();
}


// Client 0x407d10.
DBOOL ci_PlayBreak(char *szSong, DDWORD dwBoundaryFlags)
{
	void *pSong;

	if (!GetMusicMgr()->m_bValid)
		return FALSE;

	pSong = GetMusicMgr()->GetSong(szSong);
	if (!pSong)
	{
		pSong = GetMusicMgr()->CreateSong(szSong);
		if (!pSong)
			return FALSE;
	}

	return GetMusicMgr()->PlayBreak(pSong, dwBoundaryFlags);
}


// Client 0x407d70.
void ci_StopMusic(DDWORD dwBoundaryFlags)
{
	if (GetMusicMgr()->m_bValid)
		GetMusicMgr()->Stop(dwBoundaryFlags);
}


// Client 0x407d90.
DBOOL ci_PauseMusic()
{
	if (!GetMusicMgr()->m_bValid)
		return FALSE;

	return GetMusicMgr()->Pause(0);
}


// Client 0x407db0.
DBOOL ci_ResumeMusic()
{
	if (!GetMusicMgr()->m_bValid)
		return FALSE;

	return GetMusicMgr()->Resume();
}


// Client 0x407dd0.
DBOOL ci_AddSongToPlayList(char *szPlayList, char *szSong)
{
	void *pPlayList, *pSong;

	if (GetMusicMgr()->m_bValid && szPlayList && szSong)
	{
		pPlayList = GetMusicMgr()->GetPlayList(szPlayList);
		if (!pPlayList)
			pPlayList = GetMusicMgr()->CreatePlayList(szPlayList);

		if (pPlayList)
		{
			pSong = GetMusicMgr()->GetSong(szSong);
			if (!pSong)
				pSong = GetMusicMgr()->CreateSong(szSong);

			if (pSong)
				return GetMusicMgr()->AddSongToList(pPlayList, pSong);
		}
	}

	return FALSE;
}


// Client 0x407e50.
void ci_DeletePlayList(char *szPlayList)
{
	void *pPlayList;

	if (GetMusicMgr()->m_bValid && szPlayList)
	{
		pPlayList = GetMusicMgr()->GetPlayList(szPlayList);
		if (pPlayList)
			GetMusicMgr()->RemoveList(pPlayList);
	}
}


// Client 0x407e90.
DBOOL ci_PlayList(char *szPlayList, char *szTransition, DBOOL bLoop, DDWORD dwBoundaryFlags)
{
	void *pPlayList, *pTransition;

	if (!GetMusicMgr()->m_bValid)
		return FALSE;

	if (!szPlayList)
		return FALSE;

	pPlayList = GetMusicMgr()->GetPlayList(szPlayList);
	if (!pPlayList)
		return FALSE;

	pTransition = DNULL;
	if (szTransition)
	{
		pTransition = GetMusicMgr()->GetSong(szTransition);
		if (!pTransition)
		{
			pTransition = GetMusicMgr()->CreateSong(szTransition);
			if (!pTransition)
				return FALSE;
		}
	}

	return GetMusicMgr()->PlayList(pPlayList, pTransition, bLoop, dwBoundaryFlags);
}


// Client 0x407f20.
DBOOL ci_PlayMotif(char *szMotif, DBOOL bLoop)
{
	if (GetMusicMgr()->m_bValid && szMotif && (GetMusicMgr()->m_ulCaps & MUSIC_MOTIFSAVAIL))
		return GetMusicMgr()->PlayMotif(szMotif, bLoop);

	return FALSE;
}


// Client 0x407f60.
void ci_StopMotif(char *szMotif)
{
	if (GetMusicMgr()->m_bValid && (GetMusicMgr()->m_ulCaps & MUSIC_MOTIFSAVAIL))
		GetMusicMgr()->StopMotif(szMotif);
}


// Client 0x407f90.
short ci_GetMusicVolume()
{
	if (GetMusicMgr()->m_bValid && (GetMusicMgr()->m_ulCaps & MUSIC_VOLUMECONTROL))
		return GetMusicMgr()->GetVolume();

	return 0;
}


// Client 0x407fc0.
void ci_SetMusicVolume(short wVolume)
{
	if (GetMusicMgr()->m_bValid && (GetMusicMgr()->m_ulCaps & MUSIC_VOLUMECONTROL))
		GetMusicMgr()->SetVolume(wVolume);
}


// Client 0x407ff0.
DRESULT ci_GetSound3DProviderLists(Sound3DProvider *&pSound3DProviderList, DBOOL bVerify)
{
	SoundMgrProvider *pSoundMgrList, *pCur;
	Sound3DProvider *pProvider;

	pSound3DProviderList = DNULL;
	if (GetSoundMgr()->GetSound3DProviderLists((void*&)pSoundMgrList, bVerify) != DE_OK)
		return DE_ERROR;

	pCur = pSoundMgrList;
	while (pCur)
	{
		pProvider = (Sound3DProvider*)dalloc(sizeof(Sound3DProvider));
		pProvider->m_pNextProvider = pSound3DProviderList;
		pSound3DProviderList = pProvider;

		strncpy(pProvider->m_szProvider, pCur->m_szProvider, _MAX_PATH);
		pProvider->m_szProvider[_MAX_PATH] = 0;
		pProvider->m_dwCaps = pCur->m_dwCaps;
		pProvider->m_dwProviderID = pCur->m_dwProviderID;

		pCur = pCur->m_pNext;
	}

	return DE_OK;
}


// Client 0x408080.
void ci_ReleaseSound3DProviderList(Sound3DProvider *pSound3DProviderList)
{
	Sound3DProvider *pNext;

	while (pSound3DProviderList)
	{
		pNext = pSound3DProviderList->m_pNextProvider;
		dfree(pSound3DProviderList);
		pSound3DProviderList = pNext;
	}
}


// Client 0x4080a0.
DRESULT ci_InitSound(InitSoundInfo *pSoundInfo)
{
	if (!pSoundInfo)
		RETURN_ERROR(1, ClientDE::InitSound, DE_ERROR);

	return GetSoundMgr()->InitSound(pSoundInfo);
}


// Client 0x4080f0.
unsigned short ci_GetSoundVolume()
{
	if (GetSoundMgr()->m_bValid)
		return GetSoundMgr()->GetVolume();

	return 100;
}


// Client 0x408120.
void ci_SetSoundVolume(unsigned short nVolume)
{
	if (GetSoundMgr()->m_bValid)
		GetSoundMgr()->SetVolume(nVolume);
}


// Client 0x408150.
DRESULT ci_SetReverbProperties(ReverbProperties *pReverbProperties)
{
	if (!pReverbProperties)
		RETURN_ERROR(1, SetReverbProperties, DE_INVALIDPARAMS);

	return GetSoundMgr()->SetReverbProperties(pReverbProperties);
}


// Client 0x4081a0.
DRESULT ci_GetReverbProperties(ReverbProperties *pReverbProperties)
{
	if (!pReverbProperties)
		RETURN_ERROR(1, GetReverbProperties, DE_INVALIDPARAMS);

	return GetSoundMgr()->GetReverbProperties(pReverbProperties);
}


// Client 0x4081f0.
DRESULT ci_PlaySound(PlaySoundInfo *pPlaySoundInfo)
{
	FileRef fileRef;

	if (!g_pClientMgr)
		return DE_ERROR;

	pPlaySoundInfo->m_dwFlags &= ~(PLAYSOUND_ATTACHED | PLAYSOUND_TIME | PLAYSOUND_TIMESYNC);
	pPlaySoundInfo->m_dwFlags |= PLAYSOUND_CLIENT;
	fileRef.m_FileType = FILE_CLIENTFILE;
	fileRef.m_pFilename = pPlaySoundInfo->m_szSoundName;
	return g_pClientMgr->PlaySound(pPlaySoundInfo, &fileRef, 0.0f);
}


// Client 0x408240.
DRESULT ci_SetSoundPosition(HSOUNDDE hSound, DVector *pPos)
{
	CSoundInstance *pInstance;

	if (!g_pClientMgr || !hSound)
		RETURN_ERROR(1, SetSoundPosition, DE_INVALIDPARAMS);

	pInstance = GetSoundMgr()->FindSoundInstance(hSound, TRUE);
	if (!pInstance)
		RETURN_ERROR(1, SetSoundPosition, DE_ERROR);

	if (pPos)
		pInstance->SetPosition(pPos, FALSE);

	return DE_OK;
}


// Client 0x4082f0.
DRESULT ci_GetSoundPosition(HSOUNDDE hSound, DVector *pPos)
{
	CSoundInstance *pInstance;

	if (!g_pClientMgr || !hSound)
		RETURN_ERROR(1, GetSoundPosition, DE_INVALIDPARAMS);

	pInstance = GetSoundMgr()->FindSoundInstance(hSound, TRUE);
	if (!pInstance)
		RETURN_ERROR(1, GetSoundPosition, DE_ERROR);

	if (pPos)
		pInstance->GetPosition(pPos);

	return DE_OK;
}


// Client 0x4083a0.
void ci_PauseSounds()
{
	GetSoundMgr()->PauseSounds();
}


// Client 0x4083b0.
void ci_ResumeSounds()
{
	GetSoundMgr()->ResumeSounds();
}


// Client 0x4083c0.
DRESULT ci_GetSoundDuration(HSOUNDDE hSound, DFLOAT *fDuration)
{
	CSoundInstance *pInstance;

	if (!g_pClientMgr)
		return DE_OK;

	if (!GetSoundMgr()->m_bValid)
		return DE_OK;

	if (!hSound || !fDuration)
		RETURN_ERROR(1, GetSoundDuration, DE_INVALIDPARAMS);

	pInstance = GetSoundMgr()->FindSoundInstance(hSound, TRUE);
	if (!pInstance || !pInstance->m_pSoundBuffer)
		RETURN_ERROR(1, GetSoundDuration, DE_INVALIDPARAMS);

	*fDuration = (float)pInstance->m_pSoundBuffer->m_dwDuration * 0.001f;
	return DE_OK;
}


// Client 0x4084c0.
DBOOL ci_IsDone(HSOUNDDE pSoundHandle)
{
	CSoundInstance *pInstance;

	if (g_pClientMgr)
	{
		pInstance = GetSoundMgr()->FindSoundInstance(pSoundHandle, TRUE);
		if (pInstance)
			return (DBOOL)((pInstance->m_dwFlags >> 2) & 1);
	}

	return TRUE;
}


// Client 0x4084f0.
void ci_KillSound(HSOUNDDE pSoundHandle)
{
	CSoundInstance *pInstance;

	if (g_pClientMgr)
	{
		pInstance = GetSoundMgr()->FindSoundInstance(pSoundHandle, TRUE);
		if (pInstance)
			GetSoundMgr()->KillSound(pInstance);
	}
}


// Client 0x408520.
// NEAR: retail calls GetSoundMgr() six times before it uses the
// results.
void ci_SetListener(DBOOL bListenerInClient, DVector *pPos, DRotation *pRot)
{
	DMatrix mat;
	DVector vUp, vForward;
	BOOL bTeleport;

	bTeleport = FALSE;
	if (pPos)
	{
		if (VEC_DISTSQR(*pPos, GetSoundMgr()->m_ListenerPos) > 1024.0f * 1024.0f)
			bTeleport = TRUE;
	}

	if (!bListenerInClient && pRot)
	{
		quat_ConvertToMatrix((float*)pRot, &mat);
		vUp.x = mat.m[0][1];
		vUp.y = mat.m[1][1];
		vUp.z = mat.m[2][1];
		vForward.x = mat.m[0][2];
		vForward.y = mat.m[1][2];
		vForward.z = mat.m[2][2];
		GetSoundMgr()->SetListener(FALSE, pPos, &vUp, &vForward, bTeleport);
	}
	else
	{
		GetSoundMgr()->SetListener(bListenerInClient, pPos, DNULL, DNULL, bTeleport);
	}
}


// Client 0x408720.
DRESULT ci_StartVideo(char *pFilename, DDWORD flags)
{
	return smk_StartVideo(pFilename, flags) ? DE_OK : VIDEO_ERROR;
}


// Client 0x408740.
DRESULT ci_StopVideo()
{
	smk_StopVideo();
	return DE_OK;
}


// Client 0x408750.
DRESULT ci_UpdateVideo()
{
	smk_UpdateVideo();
	return DE_OK;
}


// Client 0x408760.
DRESULT ci_IsVideoPlaying()
{
	return smk_IsVideoPlaying() ? VIDEO_PLAYING : VIDEO_NOTPLAYING;
}


// Client 0x408770.
HSTRING ci_FormatString(int messageCode, ...)
{
	va_list marker;
	int length;
	void *pFormatted;
	HSTRING hRet;

	if (g_pClientMgr->m_hClientResourceModule)
	{
		va_start(marker, messageCode);
		pFormatted = str_FormatString(g_pClientMgr->m_hClientResourceModule, messageCode, &marker, &length);
		va_end(marker);

		if (pFormatted)
		{
			hRet = str_CreateStringFromFormat(pFormatted);
			str_FreeFormat(pFormatted);
			return hRet;
		}
	}

	return DNULL;
}


// Client 0x4087e0.
HSTRING ci_CopyString(HSTRING hString)
{
	if (hString)
		return str_CopyString(hString);

	return DNULL;
}


// Client 0x408800.
HSTRING ci_CreateString(char *pString)
{
	if (pString)
		return str_CreateString(pString);

	return DNULL;
}


// Client 0x408820.
DBOOL ci_CompareStrings(HSTRING hString1, HSTRING hString2)
{
	if (hString1)
	{
		if (hString2)
			return str_CompareStrings(hString1, hString2);

		return FALSE;
	}

	return TRUE;
}


// Client 0x408850.
DBOOL ci_CompareStringsUpper(HSTRING hString1, HSTRING hString2)
{
	if (hString1)
	{
		if (hString2)
			return str_CompareStringsUpper(hString1, hString2);

		return FALSE;
	}

	return TRUE;
}


// Client 0x408880.
char* ci_GetStringData(HSTRING hString)
{
	if (hString)
		return str_GetStringData(hString);

	return "";
}


// Client 0x4088a0.
DBOOL ci_CastRay(ClientIntersectQuery *pQuery, ClientIntersectInfo *pInfo)
{
	float mag;

	mag = VEC_MAG(pQuery->m_Direction);
	if (mag < 0.00001f)
		return FALSE;

	mag = 10000.0f / mag;
	VEC_ADDSCALED(pQuery->m_To, pQuery->m_From, pQuery->m_Direction, mag);
	return ci_IntersectSegment(pQuery, pInfo);
}


// Client 0x408910.
DRESULT ci_FindObjectsInSphere(DVector *pCenter, float radius, HLOCALOBJ *inObjects, DDWORD nInObjects, DDWORD *nOutObjects, DDWORD *nFound)
{
	ObjectTreeNode *nodeStack[600], **pStackPos, *pNode;
	DLink *pCur, *pListHead;
	LTObject *pObj;
	DPlane *pPlane;
	float negRadius, radiusSqr, dot;
	DList *pList;
	int i;

	negRadius = -radius;
	radiusSqr = radius * radius;
	*nOutObjects = 0;
	*nFound = 0;

	if (g_pClientMgr->m_pCurShell && g_pClientMgr->m_pCurShell->m_pWorld)
	{
		pNode = g_pClientMgr->m_pCurShell->m_pWorld->m_pWorldBsp->m_ObjRootNode;
		pStackPos = nodeStack;

		for (;;)
		{
			while (pNode->m_pNode->m_Flags & (NF_IN|NF_OUT))
			{
				if (pStackPos == nodeStack)
					return DE_OK;

				--pStackPos;
				pNode = *pStackPos;
			}

			for (pCur=pNode->m_Objects.m_pPrev; pCur != &pNode->m_Objects; pCur=pCur->m_pPrev)
			{
				pObj = (LTObject*)pCur->m_pData;
				if (pObj->sd)
					break;

				if (VEC_DISTSQR(pObj->m_Pos, *pCenter) < radiusSqr)
				{
					pObj->m_Flags |= FLAG_INTERNAL2;
					if (*nOutObjects < nInObjects)
					{
						inObjects[*nOutObjects] = pObj;
						(*nOutObjects)++;
					}

					(*nFound)++;
				}
			}

			pPlane = pNode->m_pNode->m_pPlane;
			dot = pCenter->x * pPlane->m_Normal.x + pPlane->m_Normal.y * pCenter->y +
				pPlane->m_Normal.z * pCenter->z - pPlane->m_Dist;
			if (dot > radius)
			{
				pNode = pNode->m_Sides[1];
			}
			else if (dot < negRadius)
			{
				pNode = pNode->m_Sides[0];
			}
			else
			{
				*pStackPos = pNode->m_Sides[0];
				pStackPos++;
				pNode = pNode->m_Sides[1];
			}
		}
	}
	else
	{
		for (i=0; i < NUM_OBJECTTYPES; i++)
		{
			pList = &CLIENT_OBJECTLISTS(g_pClientMgr)[i];
			pListHead = &pList->m_Head;
			for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
			{
				pObj = (LTObject*)pCur->m_pData;

				if (VEC_DISTSQR(pObj->m_Pos, *pCenter) < radiusSqr)
				{
					if (*nOutObjects < nInObjects)
					{
						inObjects[*nOutObjects] = pObj;
						(*nOutObjects)++;
					}

					(*nFound)++;
				}
			}
		}
	}

	return DE_OK;
}


// Client 0x408b30.
DRESULT ci_RegisterConsoleProgram(char *pName, ConsoleProgramFn fn)
{
	if (cc_FindCommand(&g_ClientConsoleState, pName))
		RETURN_ERROR(1, ClientDE::RegisterConsoleProgram, DE_ALREADYEXISTS);

	cc_AddCommand(&g_ClientConsoleState, pName, (LTCommandFn)fn, 1);
	return DE_OK;
}


// Client 0x408ba0.
DRESULT ci_UnregisterConsoleProgram(char *pName)
{
	LTExtraCommandStruct *pCommand;
	int nRemoved;

	nRemoved = 0;
	while (pCommand = cc_FindCommand(&g_ClientConsoleState, pName))
	{
		nRemoved++;
		cc_RemoveCommand(&g_ClientConsoleState, pCommand);
	}

	if (!nRemoved)
		RETURN_ERROR(1, ClientDE::UnregisterConsoleProgram, DE_NOTFOUND);

	return DE_OK;
}


// Client 0x408c20.
HCONSOLEVAR ci_GetConsoleVar(char *pName)
{
	return (HCONSOLEVAR)cc_FindConsoleVar(&g_ClientConsoleState, pName);
}


// Client 0x408c40.
char* ci_GetVarValueString(HCONSOLEVAR hVar)
{
	if (hVar)
		return ((LTCommandVar*)hVar)->pStringVal;

	return DNULL;
}


// Client 0x408c50.
DRESULT ci_SetGlobalPanTexture(DDWORD index, char *pFilename)
{
	GlobalPanInfo *pInfo;
	FileRef ref;

	if (index >= NUM_GLOBALPANS)
		RETURN_ERROR(1, SetGlobalPanTexture, DE_INVALIDPARAMS);

	pInfo = &RENDER_GLOBALPANS()[index];
	if (pFilename)
	{
		ref.m_FileType = FILE_CLIENTFILE;
		ref.m_pFilename = pFilename;
		pInfo->m_pTexture = cm_GetSharedTexture(g_pClientMgr, &ref);
		if (!pInfo->m_pTexture)
			RETURN_ERROR_PARAM(1, SetGlobalPanTexture, DE_NOTFOUND, pFilename);
	}
	else
	{
		pInfo->m_pTexture = DNULL;
	}

	return DE_OK;
}


// Client 0x408d20.
DRESULT ci_SetGlobalPanInfo(DDWORD index, float xOffset, float zOffset, float xScale, float zScale)
{
	GlobalPanInfo *pInfo;

	if (index >= NUM_GLOBALPANS)
		RETURN_ERROR(1, SetGlobalPanInfo, DE_INVALIDPARAMS);

	pInfo = &RENDER_GLOBALPANS()[index];
	pInfo->m_xOffset = xOffset;
	pInfo->m_zOffset = zOffset;
	pInfo->m_xScale = xScale;
	pInfo->m_zScale = zScale;
	return DE_OK;
}


// Client 0x408d90.
DRESULT ci_AddSurfaceEffect(SurfaceEffectDesc *pDesc)
{
	return cm_AddSurfaceEffect(g_pClientMgr, pDesc);
}


// Client 0x408db0.
void ci_SetInputState(DBOOL bOn)
{
	g_pClientMgr->m_Unknown_0x1010 = bOn;
}


// Client 0x408dd0.
DRESULT ci_ClearInput()
{
	return g_pClientMgr->ClearInput();
}


// Client 0x408de0.
DeviceBinding* ci_GetDeviceBindings(DDWORD nDevice)
{
	if (!g_pClientMgr->m_InputMgr)
		return DNULL;

	return g_pClientMgr->m_InputMgr->GetDeviceBindings(nDevice);
}


// Client 0x408e00.
void ci_FreeDeviceBindings(DeviceBinding *pBindings)
{
	if (g_pClientMgr->m_InputMgr)
		g_pClientMgr->m_InputMgr->FreeDeviceBindings(pBindings);
}


// Client 0x408e20.
DRESULT ci_StartDeviceTrack(DDWORD nDevices, DDWORD nBufferSize)
{
	if (!g_pClientMgr->m_InputMgr)
		return DE_ERROR;

	g_pClientMgr->m_Unknown_0x1014 = TRUE;
	return g_pClientMgr->m_InputMgr->StartDeviceTrack(g_pClientMgr->m_InputMgr, nDevices, nBufferSize) ? DE_OK : DE_ERROR;
}


// Client 0x408e70.
DRESULT ci_TrackDevice(DeviceInput *pInputArray, DDWORD *pnInOut)
{
	if (!g_pClientMgr->m_InputMgr)
		return DE_ERROR;

	if (!g_pClientMgr->m_Unknown_0x1014)
		return DE_ERROR;

	return g_pClientMgr->m_InputMgr->TrackDevice(pInputArray, pnInOut) ? DE_OK : DE_ERROR;
}


// Client 0x408eb0.
DRESULT ci_EndDeviceTrack()
{
	if (!g_pClientMgr->m_InputMgr)
		return DE_ERROR;

	g_pClientMgr->m_Unknown_0x1014 = FALSE;
	return g_pClientMgr->m_InputMgr->EndDeviceTrack() ? DE_OK : DE_ERROR;
}


// Client 0x408ef0.
DeviceObject* ci_GetDeviceObjects(DDWORD nDeviceFlags)
{
	if (!g_pClientMgr->m_InputMgr)
		return DNULL;

	return g_pClientMgr->m_InputMgr->GetDeviceObjects(nDeviceFlags);
}


// Client 0x408f10.
void ci_FreeDeviceObjects(DeviceObject *pList)
{
	if (g_pClientMgr->m_InputMgr)
		g_pClientMgr->m_InputMgr->FreeDeviceObjects(pList);
}


// Client 0x408f30.
DRESULT ci_GetDeviceName(DDWORD nDeviceType, char *pStrBuffer, DDWORD nBufferSize)
{
	if (!g_pClientMgr->m_InputMgr)
		return DE_ERROR;

	return g_pClientMgr->m_InputMgr->GetDeviceName(nDeviceType, pStrBuffer, nBufferSize) ? DE_OK : DE_NOTFOUND;
}


// Client 0x408f70.
DRESULT ci_IsDeviceEnabled(char *strDeviceName, DBOOL *pIsEnabled)
{
	if (!g_pClientMgr->m_InputMgr)
		return DE_ERROR;

	*pIsEnabled = (DBOOL)g_pClientMgr->m_InputMgr->IsDeviceEnabled(strDeviceName);
	return DE_OK;
}


// Client 0x408fa0.
DRESULT ci_EnableDevice(char *strDeviceName)
{
	if (!g_pClientMgr->m_InputMgr)
		return DE_ERROR;

	return g_pClientMgr->m_InputMgr->EnableDevice(g_pClientMgr->m_InputMgr, strDeviceName) ? DE_OK : DE_ERROR;
}


// Client 0x408fd0.
float ci_GetTime()
{
	return g_pClientMgr->m_CurTime;
}


// Client 0x408fe0.
float ci_GetFrameTime()
{
	return g_pClientMgr->m_FrameTime;
}


// Client 0x408ff0.
float ci_GetGameTime()
{
	if (g_pClientMgr->m_pCurShell)
		return g_pClientMgr->m_pCurShell->m_GameTime;

	return 0.0f;
}


// Client 0x409010.
float ci_GetGameFrameTime()
{
	if (g_pClientMgr->m_pCurShell)
		return g_pClientMgr->m_pCurShell->m_FrameTime;

	return 0.0f;
}


// Client 0x409030.
void ci_CPrint(char *pMsg, ...)
{
	va_list marker;
	char msg[500];

	va_start(marker, pMsg);
	vsprintf(msg, pMsg, marker);
	va_end(marker);

	con_PrintString(CONRGB(255, 255, 255), 0, msg);
}


// Client 0x409070.
DBOOL ci_IsCommandOn(int commandNum)
{
	if (commandNum >= MAX_CLIENT_COMMANDS)
		return FALSE;

	return g_pClientMgr->m_Commands[g_pClientMgr->m_iCurInputSlot][commandNum] != 0;
}


// Client 0x4090b0.
void ci_RunConsoleString(char *pString)
{
	c_CommandHandler(pString);
}


// Client 0x4090c0.
LPCLIENTSHELLDE ci_GetClientShell()
{
	return (LPCLIENTSHELLDE)g_pClientMgr->m_pClientShell;
}


// Client 0x4090d0.
HLOCALOBJ ci_GetClientObject()
{
	if (g_pClientMgr->m_pCurShell)
		return g_pClientMgr->m_pCurShell->GetClientObject();

	return DNULL;
}


// Client 0x4090f0.
void ci_GetGlobalLightScale(DVector *pScale)
{
	pScale->x = g_pClientMgr->m_GlobalLightScale.x;
	pScale->y = g_pClientMgr->m_GlobalLightScale.y;
	pScale->z = g_pClientMgr->m_GlobalLightScale.z;
}


// Client 0x409120.
void ci_SetGlobalLightScale(DVector *pScale)
{
	g_pClientMgr->m_GlobalLightScale.x = pScale->x;
	g_pClientMgr->m_GlobalLightScale.y = pScale->y;
	g_pClientMgr->m_GlobalLightScale.z = pScale->z;
	VEC_CLAMP(g_pClientMgr->m_GlobalLightScale, 0.0f, 1.0f);
}


// Client 0x409230.
void ci_OffsetGlobalLightScale(DVector *pOffset)
{
	VEC_ADD(g_pClientMgr->m_GlobalLightScale, g_pClientMgr->m_GlobalLightScale, *pOffset);
	VEC_CLAMP(g_pClientMgr->m_GlobalLightScale, 0.0f, 1.0f);
}


// Client 0x409360.
HLOCALOBJ ci_CreateObject(ObjectCreateStruct *pStruct)
{
	InternalObjectSetup setup;
	LTObject *pObject;

	setup.m_pSetup = pStruct;
	setup.m_Filename.m_FileType = FILE_CLIENTFILE;
	setup.m_Filename.m_pFilename = pStruct->m_Filename;
	setup.m_SkinName.m_FileType = FILE_CLIENTFILE;
	setup.m_SkinName.m_pFilename = pStruct->m_SkinName;

	if (cm_AddObjectToClientWorld(g_pClientMgr, (D_WORD)-1, &setup, &pObject, TRUE, TRUE) == DE_OK)
		return pObject;
	else
		return DNULL;
}


// Client 0x4093c0.
DRESULT ci_DeleteObject(HLOCALOBJ hObj)
{
	if (!hObj)
		RETURN_ERROR(1, ClientDE::DeleteObject, DE_INVALIDPARAMS);

	if (hObj->m_ObjectID != (D_WORD)-1)
		RETURN_ERROR(1, ClientDE::DeleteObject, DE_CANTREMOVESERVEROBJECT);

	return cm_RemoveObject(g_pClientMgr, hObj);
}


// Client 0x409450.
DRESULT ci_GetAttachments(HLOCALOBJ hObj, HLOCALOBJ *inList, DDWORD inListSize, DDWORD *outListSize, DDWORD *outNumAttachments)
{
	Attachment *pCur;
	LTObject *pChild;

	if (!hObj || !inList || !outListSize || !outNumAttachments)
		RETURN_ERROR(1, ClientDE::GetAttachments, DE_INVALIDPARAMS);

	*outNumAttachments = 0;
	*outListSize = 0;

	for (pCur=hObj->m_Attachments; pCur; pCur=pCur->m_pNext)
	{
		pChild = cm_FindObject(g_pClientMgr, pCur->m_nChildID);
		if (pChild)
		{
			if (*outListSize < inListSize)
			{
				inList[*outListSize] = pChild;
				(*outListSize)++;
			}

			(*outNumAttachments)++;
		}
	}

	return DE_OK;
}


// Client 0x409500.
void ci_SetObjectPosAndRotation(HLOCALOBJ hObj, DVector *pPos, DRotation *pRotation)
{
	if (hObj && pPos && pRotation)
		cm_MoveAndRotateObject(g_pClientMgr, hObj, pPos, pRotation);
}


// Client 0x409530.
DRESULT ci_GetObjectScale(HLOCALOBJ hObj, DVector *pScale)
{
	if (!hObj)
		RETURN_ERROR(1, ClientDE::GetObjectScale, DE_INVALIDPARAMS);

	VEC_COPY(*pScale, hObj->m_Scale);
	return DE_OK;
}


// Client 0x409590.
DRESULT ci_SetObjectScale(HLOCALOBJ hObj, DVector *pScale)
{
	if (!hObj)
		RETURN_ERROR(1, ClientDE::SetObjectScale, DE_INVALIDPARAMS);

	cm_ScaleObject(g_pClientMgr, hObj, pScale);
	return DE_OK;
}


// Client 0x4095f0.
// RETAIL BUG: the color bytes are multiplied by 255, not divided. The
// results are 0 .. 65025, not 0 .. 1.
void ci_GetObjectColor(HLOCALOBJ hObject, float *r, float *g, float *b, float *a)
{
	if (hObject)
	{
		if (r)
			*r = (float)hObject->m_ColorR * 255.0f;

		if (g)
			*g = (float)hObject->m_ColorG * 255.0f;

		if (b)
			*b = (float)hObject->m_ColorB * 255.0f;

		if (a)
			*a = (float)hObject->m_ColorA * 255.0f;
	}
}


// Client 0x409670.
void ci_SetObjectColor(HLOCALOBJ hObject, float r, float g, float b, float a)
{
	if (hObject)
	{
		hObject->m_ColorR = (DBYTE)(r * 255.0f);
		hObject->m_ColorG = (DBYTE)(g * 255.0f);
		hObject->m_ColorB = (DBYTE)(b * 255.0f);
		hObject->m_ColorA = (DBYTE)(a * 255.0f);
	}
}


// Client 0x4096d0.
void ci_SetObjectFlags(HLOCALOBJ hObj, DDWORD flags)
{
	if (hObj)
		hObj->m_Flags = flags;
}


// Client 0x4096e0.
DRESULT ci_GetObjectUserFlags(HLOCALOBJ hObj, DDWORD *pFlags)
{
	if (hObj && pFlags)
	{
		*pFlags = hObj->m_UserFlags;
		return DE_OK;
	}

	RETURN_ERROR(1, ClientDE::GetObjectUserFlags, DE_INVALIDPARAMS);
}


// Client 0x409730.
DRESULT ci_SetObjectUserFlags(HLOCALOBJ hObj, DDWORD flags)
{
	if (!hObj)
		RETURN_ERROR(1, ClientDE::SetObjectUserFlags, DE_INVALIDPARAMS);

	if (hObj->m_ObjectID == (D_WORD)-1)
	{
		hObj->m_UserFlags = flags;
		return DE_OK;
	}

	RETURN_ERROR(1, ClientDE::SetObjectUserFlags, DE_ERROR);
}


// Client 0x4097c0.
DDWORD ci_GetObjectClientFlags(HLOCALOBJ hObj)
{
	if (hObj)
		return hObj->cd.m_ClientFlags;

	return 0;
}


// Client 0x4097e0.
void ci_SetObjectClientFlags(HLOCALOBJ hObj, DDWORD flags)
{
	if (hObj)
		hObj->cd.m_ClientFlags = (D_WORD)flags;
}


// Client 0x409800.
void* ci_GetObjectUserData(HLOCALOBJ hObj)
{
	if (hObj)
		return hObj->m_pUserData;

	return DNULL;
}


// Client 0x409810.
void ci_SetObjectUserData(HLOCALOBJ hObj, void *pData)
{
	if (hObj)
		hObj->m_pUserData = pData;
}


// Client 0x409820.
void ci_GetObjectPos(HLOCALOBJ hObj, DVector *pPos)
{
	if (hObj && pPos)
		VEC_COPY(*pPos, hObj->m_Pos);
}


// Client 0x409850.
void ci_SetObjectPos(HLOCALOBJ hObj, DVector *pPos)
{
	if (hObj && pPos && g_pClientMgr->m_pCurShell)
		cm_MoveObject(g_pClientMgr, hObj, pPos, FALSE);
}


// Client 0x409880.
void ci_GetObjectRotation(HLOCALOBJ hObj, DRotation *pRotation)
{
	if (hObj && pRotation)
		ROT_COPY(*pRotation, hObj->m_Rotation);
}


// Client 0x4098b0.
void ci_SetObjectRotation(HLOCALOBJ hObj, DRotation *pRotation)
{
	if (hObj && pRotation)
		cm_RotateObject(g_pClientMgr, hObj, pRotation);
}


// Client 0x4098e0.
DDWORD ci_GetObjectType(HLOCALOBJ hObj)
{
	if (!hObj)
		return 0;

	return hObj->m_ObjectType;
}


// Client 0x4098f0.
// NEAR: only the place of "pop edi" differs.
DRESULT ci_Get3DCameraPt(HLOCALOBJ hCamera, int sx, int sy, DVector *pOut)
{
	CameraInstance *pCamera;
	int left, top, right, bottom;
	float halfWidth, halfHeight, xScale, yScale, wx, wy;
	DMatrix mat;
	DVector vRight, vUp, vForward;

	pCamera = (CameraInstance*)hCamera;
	if (!pCamera || pCamera->m_ObjectType != OT_CAMERA || !pOut)
		RETURN_ERROR(1, Get3DCameraPt, DE_INVALIDPARAMS);

	if (pCamera->m_bFullScreen)
	{
		left = top = 0;
		right = g_RenderStruct.m_Data34;
		bottom = g_RenderStruct.m_Data38;
	}
	else
	{
		left = pCamera->m_Left;
		top = pCamera->m_Top;
		right = pCamera->m_Right;
		bottom = pCamera->m_Bottom;
	}

	if (sx < left || sx >= right || sy < top || sy >= bottom)
		RETURN_ERROR(1, Get3DCameraPt, DE_OUTSIDE);

	halfWidth = (float)((right - left) >> 1);
	halfHeight = (float)((bottom - top) >> 1);

	xScale = 1.0f / (1.0f / (float)tan(MATH_HALFPI - pCamera->m_xFov * 0.5f));
	wx = (((float)sx - ((float)left + halfWidth)) / halfWidth) / xScale;

	yScale = 1.0f / (1.0f / (float)tan(MATH_HALFPI - pCamera->m_yFov * 0.5f));
	wy = -((((float)sy - ((float)top + halfHeight)) / halfHeight) / yScale);

	quat_ConvertToMatrix((float*)&pCamera->m_Rotation, &mat);
	vRight.x = mat.m[0][0];
	vRight.y = mat.m[1][0];
	vRight.z = mat.m[2][0];
	vUp.x = mat.m[0][1];
	vUp.y = mat.m[1][1];
	vUp.z = mat.m[2][1];
	vForward.x = mat.m[0][2];
	vForward.y = mat.m[1][2];
	vForward.z = mat.m[2][2];

	pOut->x = vRight.x * wx + vUp.x * wy + vForward.x;
	pOut->y = vRight.y * wx + vUp.y * wy + vForward.y;
	pOut->z = vRight.z * wx + vUp.z * wy + vForward.z;
	VEC_ADD(*pOut, *pOut, pCamera->m_Pos);
	return DE_OK;
}


// Client 0x409c10.
void ci_GetCameraFOV(HLOCALOBJ hObj, float *pX, float *pY)
{
	CameraInstance *pCamera;

	if (hObj && hObj->m_ObjectType == OT_CAMERA && pX && pY)
	{
		pCamera = (CameraInstance*)hObj;
		*pX = pCamera->m_xFov;
		*pY = pCamera->m_yFov;
	}
}


// The limits of the field of view (ClientDE::SetCameraFOV).
#define MIN_FOV		0.031415928f
#define MAX_FOV		6.2517695f

// Client 0x409c50.
void ci_SetCameraFOV(HLOCALOBJ hObj, float fovX, float fovY)
{
	CameraInstance *pCamera;

	if (hObj && hObj->m_ObjectType == OT_CAMERA)
	{
		pCamera = (CameraInstance*)hObj;
		fovX = DCLAMP(fovX, MIN_FOV, MAX_FOV);
		fovY = DCLAMP(fovY, MIN_FOV, MAX_FOV);
		pCamera->m_xFov = fovX;
		pCamera->m_yFov = fovY;
	}
}


// Client 0x409cf0.
void ci_GetCameraRect(HLOCALOBJ hObj, DBOOL *bFullscreen, int *left, int *top, int *right, int *bottom)
{
	CameraInstance *pCamera;

	if (hObj && hObj->m_ObjectType == OT_CAMERA && bFullscreen && left && top && right && bottom)
	{
		pCamera = (CameraInstance*)hObj;
		*bFullscreen = (DBOOL)pCamera->m_bFullScreen;
		*left = pCamera->m_Left;
		*top = pCamera->m_Top;
		*right = pCamera->m_Right;
		*bottom = pCamera->m_Bottom;
	}
}


// Client 0x409d60.
void ci_SetCameraRect(HLOCALOBJ hObj, DBOOL bFullscreen, int left, int top, int right, int bottom)
{
	CameraInstance *pCamera;

	if (hObj && hObj->m_ObjectType == OT_CAMERA)
	{
		pCamera = (CameraInstance*)hObj;
		pCamera->m_bFullScreen = bFullscreen;
		pCamera->m_Left = left;
		pCamera->m_Top = top;
		pCamera->m_Right = right;
		pCamera->m_Bottom = bottom;
	}
}


// Client 0x409db0.
DBOOL ci_GetCameraLightAdd(HLOCALOBJ hCamera, DVector *pAdd)
{
	if (hCamera && hCamera->m_ObjectType == OT_CAMERA)
	{
		VEC_COPY(*pAdd, ((CameraInstance*)hCamera)->m_LightAdd);
		return TRUE;
	}

	return FALSE;
}


// Client 0x409df0.
DBOOL ci_SetCameraLightAdd(HLOCALOBJ hCamera, DVector *pAdd)
{
	if (hCamera && hCamera->m_ObjectType == OT_CAMERA)
	{
		VEC_COPY(((CameraInstance*)hCamera)->m_LightAdd, *pAdd);
		return TRUE;
	}

	return FALSE;
}


// Client 0x409e30.
DRESULT ci_SetupParticleSystem(HLOCALOBJ hObj, char *pTextureName, float gravityAccel, DDWORD flags, float particleRadius)
{
	LTParticleSystem *pSystem;

	if (!hObj || hObj->m_ObjectType != OT_PARTICLESYSTEM || !pTextureName)
		RETURN_ERROR(1, SetupParticleSystem, DE_INVALIDPARAMS);

	pSystem = (LTParticleSystem*)hObj;
	pSystem->m_GravityAccel = gravityAccel;
	pSystem->m_psFlags = flags;
	pSystem->m_ParticleRadius = particleRadius;

	if (ps_SetTexture(pSystem, g_pClientMgr, pTextureName) == DE_OK)
		return DE_OK;

	RETURN_ERROR(1, SetupParticleSystem, DE_NOTFOUND);
}


// Client 0x409ef0.
DRESULT ci_SetSoftwarePSColor(HLOCALOBJ hObj, float r, float g, float b)
{
	LTParticleSystem *pSystem;

	if (!hObj || hObj->m_ObjectType != OT_PARTICLESYSTEM)
		RETURN_ERROR(1, ClientDE::SetSoftwarePSColor, DE_INVALIDPARAMS);

	pSystem = (LTParticleSystem*)hObj;
	pSystem->m_SoftwareR = (DBYTE)(r * 255.0f);
	pSystem->m_SoftwareG = (DBYTE)(g * 255.0f);
	pSystem->m_SoftwareB = (DBYTE)(b * 255.0f);
	return DE_OK;
}


// Client 0x409f80.
void ci_AddParticles(HLOCALOBJ hObj, DDWORD nParticles, DVector *pMinOffset, DVector *pMaxOffset, DVector *pMinVelocity, DVector *pMaxVelocity, DVector *pMinColor, DVector *pMaxColor, float minLifetime, float maxLifetime)
{
	if (hObj && hObj->m_ObjectType == OT_PARTICLESYSTEM)
	{
		ps_AddParticles((LTParticleSystem*)hObj, nParticles, pMinOffset, pMaxOffset,
			pMinVelocity, pMaxVelocity, pMinColor, pMaxColor, minLifetime, maxLifetime);
	}
}


// Client 0x409fd0.
DBOOL ci_GetParticles(HLOCALOBJ hObj, DEParticle **pHead, DEParticle **pTail)
{
	LTParticleSystem *pSystem;

	if (hObj && hObj->m_ObjectType == OT_PARTICLESYSTEM)
	{
		pSystem = (LTParticleSystem*)hObj;
		*pHead = (DEParticle*)pSystem->m_ParticleHead.m_pNext;
		*pTail = (DEParticle*)&pSystem->m_ParticleHead;
		return TRUE;
	}

	return FALSE;
}


// Client 0x40a000.
void ci_GetParticlePos(HLOCALOBJ hSystem, DEParticle *pParticle, DVector *pPos)
{
	if (pParticle && pPos)
		VEC_COPY(*pPos, ((PSParticle*)pParticle)->m_Pos);
}


// Client 0x40a030.
void ci_SetParticlePos(HLOCALOBJ hSystem, DEParticle *pParticle, DVector *pPos)
{
	LTParticleSystem *pSystem;
	PSParticle *pPart;

	pSystem = (LTParticleSystem*)hSystem;
	pPart = (PSParticle*)pParticle;
	if (pSystem && pPart && pPos)
	{
		VEC_COPY(pPart->m_Pos, *pPos);

		if (pPos->x < pSystem->m_MinPos.x)
			pSystem->m_MinPos.x = pPos->x;
		if (pPos->y < pSystem->m_MinPos.y)
			pSystem->m_MinPos.y = pPos->y;
		if (pPos->z < pSystem->m_MinPos.z)
			pSystem->m_MinPos.z = pPos->z;

		if (pPos->x > pSystem->m_MaxPos.x)
			pSystem->m_MaxPos.x = pPos->x;
		if (pPos->y > pSystem->m_MaxPos.y)
			pSystem->m_MaxPos.y = pPos->y;
		if (pPos->z > pSystem->m_MaxPos.z)
			pSystem->m_MaxPos.z = pPos->z;

		++pSystem->m_nChangedParticles;
	}
}


// Client 0x40a100.
void ci_RemoveParticle(HLOCALOBJ hSystem, DEParticle *pParticle)
{
	LTParticleSystem *pSystem;
	PSParticle *pPart;

	pSystem = (LTParticleSystem*)hSystem;
	pPart = (PSParticle*)pParticle;
	if (pSystem && pPart && pSystem->m_ObjectType == OT_PARTICLESYSTEM)
	{
		pPart->m_pPrev->m_pNext = pPart->m_pNext;
		pPart->m_pNext->m_pPrev = pPart->m_pPrev;
		sb_Free(pSystem->m_pParticleBank, pPart);
		--pSystem->m_nParticles;
	}
}


// Client 0x40a150.
DRESULT ci_OptimizeParticles(HLOCALOBJ hSystem)
{
	if (!hSystem || hSystem->m_ObjectType != OT_PARTICLESYSTEM)
		RETURN_ERROR(1, ClientDE::OptimizeParticles, DE_INVALIDPARAMS);

	ps_CalcExtents((LTParticleSystem*)hSystem);
	cm_MoveObject(g_pClientMgr, hSystem, &hSystem->m_Pos, TRUE);
	return DE_OK;
}


// Client 0x40a1c0.
DBOOL ci_SetupPolyGrid(HLOCALOBJ hObj, DDWORD width, DDWORD height, DBOOL bHalfTrianges)
{
	if (hObj && hObj->m_ObjectType == OT_POLYGRID)
		return pg_Setup((LTPolyGrid*)hObj, width, height, bHalfTrianges);

	return FALSE;
}


// Client 0x40a1f0.
DRESULT ci_SetPolyGridTexture(HLOCALOBJ hObj, char *pFilename)
{
	LTPolyGrid *pGrid;
	FileRef ref;
	DRESULT dResult;

	pGrid = (LTPolyGrid*)hObj;
	if (!pGrid || pGrid->m_ObjectType != OT_POLYGRID)
	{
		RETURN_ERROR_PARAM(1, ClientDE::SetPolyGridTexture, DE_ERROR, "invalid PolyGrid");
	}

	ref.m_FileType = FILE_CLIENTFILE;
	ref.m_pFilename = pFilename;
	dResult = spr_Load(g_pClientMgr, &ref, &POLYGRID_SPRITE(pGrid));
	if (dResult != DE_OK)
		return dResult;

	spr_InitTracker(POLYGRID_TRACKER(pGrid), POLYGRID_SPRITE(pGrid));
	return DE_OK;
}


// Client 0x40a290.
DRESULT ci_SetPolyGridEnvMap(HLOCALOBJ hObj, char *pFilename)
{
	LTPolyGrid *pGrid;
	FileRef ref;

	pGrid = (LTPolyGrid*)hObj;
	if (!pGrid || pGrid->m_ObjectType != OT_POLYGRID)
		RETURN_ERROR(0, SetPolyGridEnvMap, DE_INVALIDPARAMS);

	if (pFilename)
	{
		ref.m_FileType = FILE_CLIENTFILE;
		ref.m_pFilename = pFilename;
		pGrid->m_pEnvMap = cm_GetSharedTexture(g_pClientMgr, &ref);
		if (pGrid->m_pEnvMap)
			return DE_OK;
		else
			RETURN_ERROR(1, SetPolyGridEnvMap, DE_NOTFOUND);
	}
	else
	{
		pGrid->m_pEnvMap = DNULL;
		return DE_OK;
	}
}


// Client 0x40a370.
DRESULT ci_GetPolyGridTextureInfo(HLOCALOBJ hObj, float *xPan, float *yPan, float *xScale, float *yScale)
{
	LTPolyGrid *pGrid;

	pGrid = (LTPolyGrid*)hObj;
	if (!pGrid || pGrid->m_ObjectType != OT_POLYGRID)
	{
		RETURN_ERROR_PARAM(1, ClientDE::GetPolyGridTextureInfo, DE_ERROR, "invalid PolyGrid");
	}

	if (xPan && yPan && xScale && yScale)
	{
		*xPan = pGrid->m_xPan;
		*yPan = pGrid->m_yPan;
		*xScale = pGrid->m_xScale;
		*yScale = pGrid->m_yScale;
		return DE_OK;
	}

	RETURN_ERROR(0, GetPolyGridTextureInfo, DE_INVALIDPARAMS);
}


// Client 0x40a450.
DRESULT ci_SetPolyGridTextureInfo(HLOCALOBJ hObj, float xPan, float yPan, float xScale, float yScale)
{
	LTPolyGrid *pGrid;

	if (!hObj || hObj->m_ObjectType != OT_POLYGRID)
	{
		RETURN_ERROR_PARAM(1, ClientDE::SetPolyGridTextureInfo, DE_ERROR, "invalid PolyGrid");
	}

	pGrid = (LTPolyGrid*)hObj;
	pGrid->m_xPan = xPan;
	pGrid->m_yPan = yPan;
	pGrid->m_xScale = xScale;
	pGrid->m_yScale = yScale;
	return DE_OK;
}


// Client 0x40a4c0.
DRESULT ci_GetPolyGridInfo(HLOCALOBJ hObj, char **pBytes, DDWORD *pWidth, DDWORD *pHeight, PGColor **pColorTable)
{
	LTPolyGrid *pGrid;

	if (hObj && hObj->m_ObjectType == OT_POLYGRID && pBytes && pWidth && pHeight && pColorTable)
	{
		pGrid = (LTPolyGrid*)hObj;
		*pBytes = pGrid->m_Data;
		*pWidth = pGrid->m_Width;
		*pHeight = pGrid->m_Height;
		*pColorTable = pGrid->m_ColorTable;
		return DE_OK;
	}

	RETURN_ERROR(0, GetPolyGridInfo, DE_INVALIDPARAMS);
}


// Client 0x40a550.
// NEAR: the x87 order of the scale (retail divides z before it
// stores x).
DRESULT ci_FitPolyGrid(HLOCALOBJ hObj, DVector *pMin, DVector *pMax, DVector *pPos, DVector *pScale)
{
	LTPolyGrid *pGrid;
	DVector center;

	pGrid = (LTPolyGrid*)hObj;
	if (!pGrid || pGrid->m_ObjectType != OT_POLYGRID || !pMin || !pMax)
		RETURN_ERROR(1, ClientDE::FitPolyGrid, DE_INVALIDPARAMS);

	VEC_SUB(center, *pMax, *pMin);
	VEC_MULSCALAR(center, center, 0.5f);
	VEC_ADD(center, center, *pMin);

	if (pPos)
		*pPos = center;

	if (pScale)
	{
		pScale->x = (pMax->x - center.x) / ((float)pGrid->m_Width * 0.5f);
		pScale->z = (pMax->z - center.z) / ((float)pGrid->m_Height * 0.5f);
		pScale->y = (pMax->y - center.y) * (1.0f / 127.0f);
	}

	return DE_OK;
}


// Client 0x40a6a0.
void ci_GetLightColor(HLOCALOBJ hObj, float *r, float *g, float *b)
{
	ci_GetObjectColor(hObj, r, g, b, DNULL);
}


// Client 0x40a6c0.
void ci_SetLightColor(HLOCALOBJ hObj, float r, float g, float b)
{
	if (hObj)
		ci_SetObjectColor(hObj, r, g, b, (float)hObj->m_ColorA * (1.0f / 255.0f));
}


// Client 0x40a700.
// RETAIL BUG: hObj is not tested for NULL.
void ci_SetLightRadius(HLOCALOBJ hObj, float radius)
{
	DynamicLight *pLight;

	if (hObj->m_ObjectType == OT_LIGHT)
	{
		pLight = (DynamicLight*)hObj;
		if (radius > pLight->m_LightRadius)
		{
			pLight->m_LightRadius = radius;
			cm_RelinkLight(g_pClientMgr, pLight);
		}
		else
		{
			pLight->m_LightRadius = radius;
		}
	}
}


// Client 0x40a740.
DBOOL ci_GetContainerCode(HLOCALOBJ hObj, D_WORD *pCode)
{
	if (hObj && hObj->m_ObjectType == OT_CONTAINER && pCode)
	{
		*pCode = ((ContainerInstance*)hObj)->m_ContainerCode;
		return TRUE;
	}

	return FALSE;
}


// Finds the containers that hold the point (ClientDE::GetPointContainers).
// Client 0x40a7c0.
// NEAR: the head of the loop is in a different block order, and
// the x term of the plane distance has its operands swapped.
static DDWORD ci_FindPointContainers(ObjectTreeNode *pNode, DVector *pPoint, HLOCALOBJ *pList, DDWORD maxListSize)
{
	DDWORD nFound;
	DLink *pCur;
	LTObject *pObj;
	ContainerInstance *pContainer;
	DVector vTransformed;
	float radius, w;
	DMatrix *pMat;

	nFound = 0;
	for (;;)
	{
		if (pNode->m_pNode->m_Flags & (NF_IN|NF_OUT))
			break;

		for (pCur=pNode->m_Objects.m_pPrev; pCur != &pNode->m_Objects; pCur=pCur->m_pPrev)
		{
			pObj = (LTObject*)pCur->m_pData;
			if (pObj->sd)
				break;

			if (pObj->m_ObjectType != OT_CONTAINER)
				continue;

			pContainer = (ContainerInstance*)pObj;
			if (!pContainer->m_pWorldData)
				continue;

			radius = pContainer->m_pWorldData->m_pOriginalBsp->m_RootNode->m_Radius;
			if (VEC_DISTSQR(*pPoint, pObj->m_Pos) >= radius * radius)
				continue;

			pMat = &pContainer->m_BackTransform;
			w = 1.0f / (pMat->m[3][0]*pPoint->x + pMat->m[3][1]*pPoint->y + pMat->m[3][2]*pPoint->z + pMat->m[3][3]);
			vTransformed.x = (pMat->m[0][0]*pPoint->x + pMat->m[0][1]*pPoint->y + pMat->m[0][2]*pPoint->z + pMat->m[0][3]) * w;
			vTransformed.y = (pMat->m[1][0]*pPoint->x + pMat->m[1][1]*pPoint->y + pMat->m[1][2]*pPoint->z + pMat->m[1][3]) * w;
			vTransformed.z = (pMat->m[2][0]*pPoint->x + pMat->m[2][1]*pPoint->y + pMat->m[2][2]*pPoint->z + pMat->m[2][3]) * w;

			if (!ic_IsPointInsideWorld(pContainer->m_pWorldData->m_pWorldBsp->m_RootNode, &vTransformed))
			{
				pList[nFound] = pObj;
				nFound++;
				pObj->m_Flags |= FLAG_INTERNAL2;
				if (nFound >= maxListSize)
					return nFound;
			}
		}

		pNode = pNode->m_Sides[DIST_TO_PLANE(*pPoint, *pNode->m_pNode->m_pPlane) > 0.0f];
	}

	return nFound;
}


// Client 0x40a770.
DDWORD ci_GetPointContainers(DVector *pPoint, HLOCALOBJ *pList, DDWORD maxListSize)
{
	if (g_pClientMgr->m_pCurShell && g_pClientMgr->m_pCurShell->m_pWorld && pPoint && pList && maxListSize)
	{
		return ci_FindPointContainers(g_pClientMgr->m_pCurShell->m_pWorld->m_pWorldBsp->m_ObjRootNode,
			pPoint, pList, maxListSize);
	}

	return 0;
}


// Client 0x40a9c0.
DRESULT ci_ClipSprite(HLOCALOBJ hObj, HPOLY hPoly)
{
	if (!hObj)
		return DE_ERROR;

	if (hObj->m_ObjectType != OT_SPRITE)
		return DE_ERROR;

	((SpriteInstance*)hObj)->m_ClipperPoly = hPoly;
	return DE_OK;
}


// Client 0x40a9f0.
void ci_SetModelAnimation(HLOCALOBJ hObj, DDWORD iAnim)
{
	ModelInstance *pModel;

	pModel = (ModelInstance*)hObj;
	if (pModel && pModel->m_ObjectType == OT_MODEL)
	{
		trk_SetCurAnim(&pModel->m_AnimTracker, iAnim, (DBOOL)((pModel->m_Flags & FLAG_ANIMTRANSITION) != 0));
		cm_OnModelAnimChange(g_pClientMgr, pModel);
	}
}


// Client 0x40aa30.
DDWORD ci_GetModelAnimation(HLOCALOBJ hObj)
{
	ModelInstance *pModel;

	pModel = (ModelInstance*)hObj;
	if (pModel && pModel->m_ObjectType == OT_MODEL)
	{
		return ((DBYTE*)pModel->m_AnimTracker.m_Unknown_0x30 - MODEL_ANIMS(pModel->m_AnimTracker.m_pModel)) / MODELANIM_SIZE;
	}

	return (DDWORD)-1;
}


// Client 0x40aa70.
DRESULT ci_ResetModelAnimation(HLOCALOBJ hObj)
{
	ModelInstance *pModel;

	pModel = (ModelInstance*)hObj;
	if (pModel && pModel->m_ObjectType == OT_MODEL)
	{
		trk_Reset(&pModel->m_AnimTracker);
		return DE_OK;
	}

	RETURN_ERROR(1, ClientDE::ResetModelAnimation, DE_ERROR);
}


// Client 0x40aad0.
DDWORD ci_GetModelPlaybackState(HLOCALOBJ hObj)
{
	ModelInstance *pModel;

	pModel = (ModelInstance*)hObj;
	if (pModel && pModel->m_ObjectType == OT_MODEL)
	{
		if (trk_IsStopped(&pModel->m_AnimTracker))
			return MS_PLAYDONE;
	}

	return 0;
}


// Client 0x40ab00.
DBOOL ci_GetModelLooping(HLOCALOBJ hObj)
{
	ModelInstance *pModel;

	pModel = (ModelInstance*)hObj;
	if (pModel && pModel->m_ObjectType == OT_MODEL)
		return (DBOOL)((pModel->m_AnimTracker.m_Flags >> 1) & 1);

	return FALSE;
}


// Client 0x40ab20.
void ci_SetModelLooping(HLOCALOBJ hObj, DBOOL bLoop)
{
	ModelInstance *pModel;

	pModel = (ModelInstance*)hObj;
	if (pModel && pModel->m_ObjectType == OT_MODEL)
	{
		if (bLoop)
			TRACKER_FLAGS(&pModel->m_AnimTracker) |= AT_LOOPING;
		else
			TRACKER_FLAGS(&pModel->m_AnimTracker) &= ~AT_LOOPING;
	}
}


// Client 0x40ab50 (the ClientDE Parse slot).
int ci_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs)
{
	return cp_Parse(pCommand, pNewCommandPos, argBuffer, argPointers, nArgs);
}


// ------------------------------------------------------------------------ //
// The surface functions of ClientDE (Client 0x40ab80 .. 0x40d900).
// A surface is a buffer of the renderer (16-bit pixels). The functions
// lock the buffer and draw into it with the CPU.
// ------------------------------------------------------------------------ //

// Defined in other files (to headers at integration).

// The PCX loader (client/load_pcx.cpp; names ours). Client 0x433640,
// 0x4337c0.
struct LoadedBitmap
{
	DDWORD		m_Width;			// +0x00
	DDWORD		m_Height;			// +0x04
	DDWORD		m_Pitch;			// +0x08 bytes for each line
	DBYTE		m_Palette[256][3];	// +0x0c R, G, B
	DBYTE		m_Data[1];			// +0x30c 8-bit indices
};
LoadedBitmap*	pcx_Create(DStream *pStream);					// Client 0x433640
void			pcx_Destroy(LoadedBitmap *pBitmap);				// Client 0x4337c0

// The 2D clip functions (names ours). Client 0x42e1a0, 0x42e210,
// 0x42e3d0, 0x42e4c0, 0x42e620.
struct CisPoint
{
	int x, y;
};
int		cr_ClipFillRect(DRect *pRect, int *pDestRect, DRect *pOut);
int		cr_ClipScaleRects(int srcWidth, int srcHeight, int srcLeft, int srcTop, int srcRight, int srcBottom,
			int destWidth, int destHeight, int destLeft, int destTop, int destRight, int destBottom,
			DRect *pSrcOut, DRect *pDestOut);
int		cr_ClipRect(int srcWidth, int srcHeight, int left, int top, int right, int bottom,
			int destWidth, int destHeight, int destX, int destY, DRect *pSrcOut, CisPoint *pDestOut);
void	cr_SetupWarp(void *pRightEdges, void *pLeftEdges, DWarpPt *pCoords, int nCoords, int *pMinY, int *pMaxY);
int		cr_ClipWarpPoly(DWarpPt **ppCoords, int *pnCoords, int left, int top, float right, float bottom);

// The scan line functions of a warp (names ours). Client 0x42eb50,
// 0x42ee10, 0x42f0d0.
struct CisSurface;
typedef DRESULT (*WarpFn)(CisSurface *pDest, CisSurface *pSrc, void *pEdges, void *pCoords, int minY, int maxY);
CisSurface*		cis_CreateSurface(DDWORD width, DDWORD height);
void			cis_DrawBitmapToSurface(CisSurface *pDest, LoadedBitmap *pBitmap, DRect *pSrcRect, int destX, int destY);
void			cis_FreeBuffer(CisSurface *pSurface);
void			cis_FreeBackup(CisSurface *pSurface);
BOOL			cis_IsColumnColor(D_WORD *pData, D_WORD color, DDWORD height, DDWORD pitch);
BOOL			cis_IsRowColor(D_WORD *pData, D_WORD color, DDWORD width);
LoadedBitmap*	cis_LoadBitmap(char *pBitmapName);
DRESULT			cis_BlitSolidColor(D_WORD *pSrc, D_WORD *pDest, DDWORD srcPitch, DDWORD destPitch, DRect *pSrcRect, struct CisPoint *pDestPt);
DRESULT			cis_BlitNormal(D_WORD *pSrc, D_WORD *pDest, DDWORD srcPitch, DDWORD destPitch, DRect *pSrcRect, struct CisPoint *pDestPt);
DRESULT			cis_BlitTransparent(D_WORD *pSrc, D_WORD *pDest, DDWORD srcPitch, DDWORD destPitch, DRect *pSrcRect, struct CisPoint *pDestPt);
DRESULT			cis_BlitMasked(D_WORD *pSrc, D_WORD *pDest, DDWORD srcPitch, DDWORD destPitch, DRect *pSrcRect, struct CisPoint *pDestPt);
DRESULT			cis_DrawSurfaceToSurface(CisSurface *pDest, CisSurface *pSrc, DRect *pSrcRect, int destX, int destY,
					DRESULT (*fn)(D_WORD*, D_WORD*, DDWORD, DDWORD, DRect*, struct CisPoint*));
DRESULT			cis_ScaleSurfaceToSurface(CisSurface *pDest, CisSurface *pSrc, DRect *pDestRect, DRect *pSrcRect, int mode, HDECOLOR hTransColor, HDECOLOR hFillColor);
DRESULT			cis_WarpSurfaceToSurface(CisSurface *pDest, CisSurface *pSrc, DWarpPt *pCoords, int nCoords, WarpFn fn);
DRESULT			cis_TransformSurfaceToSurface(CisSurface *pDest, CisSurface *pSrc, DFloatPt *pOrigin, int destX, int destY, float angle, float scaleX, float scaleY, DBOOL bTransparent, HDECOLOR hColor);
BOOL			cis_Restore(CisSurface *pSurface);
BOOL			cis_Backup(CisSurface *pSurface);
void			cis_FreeAll();
BOOL			cis_RestoreAll();
BOOL			cis_BackupAll();
void			cis_Term();
DRESULT	cr_WarpNormal(CisSurface *pDest, CisSurface *pSrc, void *pEdges, void *pCoords, int minY, int maxY);
DRESULT	cr_WarpTransparent(CisSurface *pDest, CisSurface *pSrc, void *pEdges, void *pCoords, int minY, int maxY);
DRESULT	cr_WarpSolidColor(CisSurface *pDest, CisSurface *pSrc, void *pEdges, void *pCoords, int minY, int maxY);

// The font and string functions of ClientDE (name ours). Client
// 0x463870.
void	cf_SetupFontFunctions(ClientDE *pClientDE);

// The resource module of the client shell (name ours). Client
// 0x4015a0.
DRESULT	cres_GetHook(void *hResourceModule, void **pData);

// The colors of ClientDE (name ours). Client 0x402a70.
void	ci_DeleteColor(HDECOLOR hColor);

// The 2D code of another file (name ours). Client 0x464250.
void	cf_Term();

extern HWND				g_hMainWnd;			// Client 0x489d64 (name ours)
extern CClientMgr		*g_pClientMgrWin;	// Client 0x489d74 (client.cpp)

// A bank of 12-byte records (the user is not known; name ours).
struct Unknown12
{
	DDWORD		m_Data[3];
};


// The surface record. 0x28 bytes: sb_Init(&g_SurfaceBank, 0x28, 10)
// (Client 0x40b528). The surfaces are in the list g_Surfaces.
#define CISF_OPTIMIZED		(1<<1)		// OptimizeSurface (Client 0x40b8fa)
#define CISF_BACKUP555		(1<<2)		// The backup has 5-5-5 pixels (Client 0x40d838)

struct CisSurface : public CGLLNode		// +0x00 m_pGPrev, +0x04 m_pGNext
{
					CisSurface() {}

	DWORD			*m_pBackup;			// +0x08 the pixels when the renderer is away
	void			*m_hBuffer;			// +0x0c the buffer of the renderer
	DDWORD			m_Width;			// +0x10
	DDWORD			m_Height;			// +0x14
	DDWORD			m_Pitch;			// +0x18 in pixels
	DDWORD			m_Flags;			// +0x1c CISF_
	HDECOLOR		m_TransparentColor;	// +0x20 (OptimizeSurface)
	void			*m_pUserData;		// +0x24
};

typedef DRESULT (*BlitFn)(D_WORD *pSrc, D_WORD *pDest, DDWORD srcPitch, DDWORD destPitch, DRect *pSrcRect, CisPoint *pDestPt);

// The parameters of RenderStruct::BlitToScreen (Client 0x40bdcc).
struct BlitRequest
{
	void		*m_hBuffer;			// +0x00
	DDWORD		m_bTransparent;		// +0x04
	DDWORD		m_TransparentColor;	// +0x08
	DRect		*m_pSrcRect;		// +0x0c
	void		*m_pDestRect;		// +0x10
};

// LockScreen returns a byte (Client 0x40ae8b: test al,al).
// renderstruct.h has an int.
typedef DBOOL (*LockScreenFn)(int left, int top, int right, int bottom, void **pData, long *pPitch);
// OptimizeSurface returns a byte too (Client 0x40b97a: neg al).
typedef DBOOL (*OptimizeSurfaceFn)(void *pSurface, DWORD transparentColor);
#define CIS_OPTIMIZE(hBuffer, color) \
	((OptimizeSurfaceFn)g_pCisRender->OptimizeSurface)(hBuffer, color)

#define CIS_LOCKSCREEN(pData, pPitch) \
	((LockScreenFn)g_pCisRender->LockScreen)(0, 0, g_ScreenSurface.m_Width, g_ScreenSurface.m_Height, (void**)(pData), (long*)(pPitch))


CisSurface				g_ScreenSurface;		// Client 0x48a730
CGLinkedList<CisSurface*> g_Surfaces;			// Client 0x48a868
RenderStruct			*g_pCisRender;			// Client 0x48a870
StructBank				g_SurfaceBank;			// Client 0x48a710
DDWORD					g_GammaTable[32];		// Client 0x48a67c 5 bits to 8 bits
CisSurface				*g_pMaskSurface;		// Client 0x48a700
D_WORD					g_TransparentColor16;	// Client 0x48a72c
D_WORD					g_FillColor16;			// Client 0x48a85a
DBYTE					g_MaskTable[257];		// Client 0x48a758 size-1 for sizes 1..128
DDWORD					g_RedRShift;			// Client 0x48a860
DDWORD					g_RedLShift;			// Client 0x48a678
DDWORD					g_GreenRShift;			// Client 0x48a704
DDWORD					g_GreenLShift;			// Client 0x48a85c
DDWORD					g_BlueRShift;			// Client 0x48a708
DDWORD					g_BlueLShift;			// Client 0x48a6fc


// GetScreenFormat returns 0 for 5-6-5 and 1 for 5-5-5.
inline D_WORD cis_To16(DDWORD color)
{
	if (g_pCisRender->GetScreenFormat() == 0)
		return (D_WORD)(((color >> 8) & 0xf800) | ((color >> 5) & 0x7e0) | ((color >> 3) & 0x1f));
	else
		return (D_WORD)(((color >> 9) & 0x7c00) | ((color >> 6) & 0x3e0) | ((color >> 3) & 0x1f));
}

#define CIS_TO16(color)		cis_To16(color)


// Lock a surface or the screen. The pitch is in pixels.
inline D_WORD* cis_Lock(CisSurface *pSurface, DDWORD *pPitch)
{
	void *pData;
	long pitch;

	if (!g_pCisRender)
		return DNULL;

	if (pSurface == &g_ScreenSurface)
	{
		if (!CIS_LOCKSCREEN(&pData, &pitch))
			return DNULL;

		*pPitch = (DDWORD)pitch >> 1;
		return (D_WORD*)pData;
	}
	else
	{
		*pPitch = pSurface->m_Pitch;
		return (D_WORD*)g_pCisRender->LockSurface(pSurface->m_hBuffer);
	}
}

inline void cis_Unlock(CisSurface *pSurface)
{
	if (pSurface == &g_ScreenSurface)
		g_pCisRender->UnlockScreen();
	else
		g_pCisRender->UnlockSurface(pSurface->m_hBuffer);
}


// Client 0x40ab80.
void ci_TermSurfaces()
{
	cis_Term();
}


// Client 0x40ac50.
CisSurface* cis_CreateSurface(DDWORD width, DDWORD height)
{
	CisSurface *pSurface;
	void *hBuffer;
	DDWORD pitch;

	if (width == 0 || height == 0 || width > 5000 || height > 5000 || !g_pCisRender)
		return DNULL;

	hBuffer = g_pCisRender->CreateSurface(width, height);
	if (!hBuffer)
		return DNULL;

	g_pCisRender->GetSurfaceInfo(hBuffer, &width, &height, (int*)&pitch);

	pSurface = (CisSurface*)sb_Allocate(&g_SurfaceBank);
	pSurface->m_hBuffer = hBuffer;
	pSurface->m_pBackup = DNULL;
	pSurface->m_Width = width;
	pSurface->m_Height = height;
	pSurface->m_Pitch = pitch >> 1;
	pSurface->m_Flags = 0;
	pSurface->m_pUserData = DNULL;

	g_Surfaces.AddHead(pSurface);
	return pSurface;
}


// Client 0x40ad80.
CisSurface* cis_CreateSurfaceFromBitmap(LoadedBitmap *pBitmap)
{
	CisSurface *pSurface;

	pSurface = cis_CreateSurface(pBitmap->m_Width, pBitmap->m_Height);
	if (!pSurface)
		return DNULL;

	cis_DrawBitmapToSurface(pSurface, pBitmap, DNULL, 0, 0);
	return pSurface;
}


// Client 0x40adc0.
// NEAR: the register allocation of the setup of the loops.
// RETAIL BUG: the result of cr_ClipRect is not tested. When the
// rectangle is fully clipped, the loops use the output of the clip.
void cis_DrawBitmapToSurface(CisSurface *pDest, LoadedBitmap *pBitmap, DRect *pSrcRect, int destX, int destY)
{
	DRect srcRect;
	CisPoint destPt;
	D_WORD *pDestData, *pDestPos;
	DBYTE *pSrcPos, *pSrcEnd, *pSrcLine;
	DBYTE *pColor;
	DDWORD destPitch, srcWidth, y;

	if (pSrcRect)
	{
		cr_ClipRect(pBitmap->m_Width, pBitmap->m_Height,
			pSrcRect->left, pSrcRect->top, pSrcRect->right, pSrcRect->bottom,
			pDest->m_Width, pDest->m_Height, destX, destY, &srcRect, &destPt);
	}
	else
	{
		cr_ClipRect(pBitmap->m_Width, pBitmap->m_Height,
			0, 0, pBitmap->m_Width, pBitmap->m_Height,
			pDest->m_Width, pDest->m_Height, destX, destY, &srcRect, &destPt);
	}

	pDestData = cis_Lock(pDest, &destPitch);
	if (!pDestData)
		return;

	srcWidth = srcRect.right - srcRect.left;
	pSrcLine = &pBitmap->m_Data[pBitmap->m_Pitch * srcRect.top + srcRect.left];
	pDestPos = &pDestData[destPt.y * destPitch + destPt.x];
	for (y=srcRect.bottom - srcRect.top; y != 0; y--)
	{
		pSrcEnd = pSrcLine + srcWidth;
		pDestData = pDestPos;
		for (pSrcPos=pSrcLine; pSrcPos < pSrcEnd; pSrcPos++)
		{
			pColor = pBitmap->m_Palette[*pSrcPos];
			*pDestData++ = (D_WORD)(((D_WORD)(pColor[2] >> g_BlueRShift) << g_BlueLShift) |
				((D_WORD)(pColor[1] >> g_GreenRShift) << g_GreenLShift) |
				((D_WORD)(pColor[0] >> g_RedRShift) << g_RedLShift));
		}

		pSrcLine += pBitmap->m_Pitch;
		pDestPos += destPitch;
	}

	cis_Unlock(pDest);
}


// Client 0x40aff0.
DRESULT ci_DeleteSurface(HSURFACE hSurface)
{
	CisSurface *pSurface;

	pSurface = (CisSurface*)hSurface;
	if (!pSurface)
	{
		RETURN_ERROR_PARAM(1, ClientDE::DeleteSurface, DE_ERROR, "(null surface)");
	}

	if (!g_pCisRender)
	{
		RETURN_ERROR_PARAM(1, ClientDE::DeleteSurface, DE_ERROR, "(renderer not initialized)");
	}

	if (pSurface != &g_ScreenSurface)
	{
		g_Surfaces.RemoveAt(pSurface);
		cis_FreeBackup(pSurface);
		cis_FreeBuffer(pSurface);
		sb_Free(&g_SurfaceBank, pSurface);
	}

	return DE_OK;
}


// Client 0x40b0e0.
void cis_FreeBuffer(CisSurface *pSurface)
{
	if (pSurface->m_hBuffer)
	{
		g_pCisRender->DeleteSurface(pSurface->m_hBuffer);
		pSurface->m_hBuffer = DNULL;
	}
}


// Client 0x40b110.
void cis_FreeBackup(CisSurface *pSurface)
{
	if (pSurface->m_pBackup)
	{
		dfree(pSurface->m_pBackup);
		pSurface->m_pBackup = DNULL;
	}
}


// Client 0x40b130.
// NEAR: the register of the pixel (2 bytes).
// The green part uses only its 5 high bits (the gamma table has 32
// entries).
DRESULT ci_GetPixel(HSURFACE hSurface, DDWORD x, DDWORD y, HDECOLOR *color)
{
	CisSurface *pSurface;
	D_WORD *pData;
	D_WORD pixel;
	DDWORD r, g;

	pSurface = (CisSurface*)hSurface;
	if (!pSurface || x >= pSurface->m_Width || y >= pSurface->m_Height)
		RETURN_ERROR(1, ClientDE::GetPixel, DE_INVALIDPARAMS);

	pData = (D_WORD*)g_pCisRender->LockSurface(pSurface->m_hBuffer);
	if (!pData)
		RETURN_ERROR(1, ClientDE::GetPixel, DE_ERROR);

	pixel = pData[y * pSurface->m_Pitch + x];
	if (g_pCisRender->GetScreenFormat() == 0)
	{
		g = (pixel >> 6) & 0x1f;
		r = pixel >> 11;
	}
	else
	{
		g = (pixel >> 5) & 0x1f;
		r = pixel >> 10;
	}

	*color = (((g_GammaTable[r] << 8) | g_GammaTable[g]) << 8) | g_GammaTable[pixel & 0x1f];
	g_pCisRender->UnlockSurface(pSurface->m_hBuffer);
	return DE_OK;
}


// Client 0x40b270.
// RETAIL BUG: the function names GetPixel in its errors.
DRESULT ci_SetPixel(HSURFACE hSurface, DDWORD x, DDWORD y, HDECOLOR color)
{
	CisSurface *pSurface;
	D_WORD *pData;

	pSurface = (CisSurface*)hSurface;
	if (!pSurface || x >= pSurface->m_Width || y >= pSurface->m_Height)
		RETURN_ERROR(1, ClientDE::GetPixel, DE_INVALIDPARAMS);

	pData = (D_WORD*)g_pCisRender->LockSurface(pSurface->m_hBuffer);
	if (!pData)
		RETURN_ERROR(1, ClientDE::GetPixel, DE_ERROR);

	pData[y * pSurface->m_Pitch + x] = CIS_TO16(color);
	g_pCisRender->UnlockSurface(pSurface->m_hBuffer);
	return DE_OK;
}


// Defined below in this file.
HDECOLOR ci_CreateColor(float r, float g, float b, DBOOL bTransparent);
HDECOLOR ci_SetupColor1(float r, float g, float b, DBOOL bTransparent);
HDECOLOR ci_SetupColor2(float r, float g, float b, DBOOL bTransparent);
DRESULT ci_GetBorderSize(HSURFACE hSurface, HDECOLOR hColor, DRect *pRect);
DRESULT ci_OptimizeSurface(HSURFACE hSurface, HDECOLOR hTransparentColor);
DRESULT ci_UnoptimizeSurface(HSURFACE hSurface);
HSURFACE ci_GetScreenSurface();
HSURFACE ci_CreateSurfaceFromBitmap(char *pBitmapName);
HSURFACE ci_CreateSurface(DDWORD width, DDWORD height);
void* ci_GetSurfaceUserData(HSURFACE hSurface);
void ci_SetSurfaceUserData(HSURFACE hSurface, void *pUserData);
void ci_GetSurfaceDims(HSURFACE hSurf, DDWORD *pWidth, DDWORD *pHeight);
DBOOL ci_DrawBitmapToSurface(HSURFACE hDest, char *pSourceBitmapName, DRect *pSrcRect, int destX, int destY);
DRESULT ci_DrawSurfaceSolidColor(HSURFACE hDest, HSURFACE hSrc, DRect *pSrcRect, int destX, int destY, HDECOLOR hTransColor, HDECOLOR hFillColor);
DRESULT ci_DrawSurfaceMasked(HSURFACE hDest, HSURFACE hSrc, HSURFACE hMask, DRect *pSrcRect, int destX, int destY, HDECOLOR hColor);
DRESULT ci_DrawSurfaceToSurface(HSURFACE hDest, HSURFACE hSrc, DRect *pSrcRect, int destX, int destY);
DRESULT ci_DrawSurfaceToSurfaceTransparent(HSURFACE hDest, HSURFACE hSrc, DRect *pSrcRect, int destX, int destY, HDECOLOR hColor);
DRESULT ci_ScaleSurfaceToSurface(HSURFACE hDest, HSURFACE hSrc, DRect *pDestRect, DRect *pSrcRect);
DRESULT ci_ScaleSurfaceToSurfaceTransparent(HSURFACE hDest, HSURFACE hSrc, DRect *pDestRect, DRect *pSrcRect, HDECOLOR hColor);
DRESULT ci_ScaleSurfaceToSurfaceSolidColor(HSURFACE hDest, HSURFACE hSrc, DRect *pDestRect, DRect *pSrcRect, HDECOLOR hTransColor, HDECOLOR hFillColor);
DRESULT ci_WarpSurfaceToSurface(HSURFACE hDest, HSURFACE hSrc, DWarpPt *pCoords, int nCoords);
DRESULT ci_WarpSurfaceToSurfaceTransparent(HSURFACE hDest, HSURFACE hSrc, DWarpPt *pCoords, int nCoords, HDECOLOR hColor);
DRESULT ci_WarpSurfaceToSurfaceSolidColor(HSURFACE hDest, HSURFACE hSrc, DWarpPt *pCoords, int nCoords, HDECOLOR hTransColor, HDECOLOR hFillColor);
DRESULT ci_TransformSurfaceToSurface(HSURFACE hDest, HSURFACE hSrc, DFloatPt *pOrigin, int destX, int destY, float angle, float scaleX, float scaleY);
DRESULT ci_TransformSurfaceToSurfaceTransparent(HSURFACE hDest, HSURFACE hSrc, DFloatPt *pOrigin, int destX, int destY, float angle, float scaleX, float scaleY, HDECOLOR hColor);
DRESULT ci_FillRect(HSURFACE hDest, DRect *pRect, HDECOLOR hColor);
DRESULT ci_GetEngineHook(char *pName, void **pData);


// Client 0x40b3a0.
void ci_SetupSurfaceFunctions(ClientDE *pClientDE)
{
	DDWORD i;

	for (i=0; i < 32; i++)
		g_GammaTable[i] = (DDWORD)(((float)i * 255.0f) / 31.0f);

	pClientDE->CreateColor = ci_CreateColor;
	pClientDE->DeleteColor = ci_DeleteColor;
	pClientDE->SetupColor1 = ci_SetupColor1;
	pClientDE->SetupColor2 = ci_SetupColor2;
	pClientDE->GetBorderSize = ci_GetBorderSize;
	pClientDE->OptimizeSurface = ci_OptimizeSurface;
	pClientDE->UnoptimizeSurface = ci_UnoptimizeSurface;
	pClientDE->GetScreenSurface = ci_GetScreenSurface;
	pClientDE->CreateSurfaceFromBitmap = ci_CreateSurfaceFromBitmap;
	pClientDE->CreateSurface = ci_CreateSurface;
	pClientDE->DeleteSurface = ci_DeleteSurface;
	pClientDE->GetSurfaceUserData = ci_GetSurfaceUserData;
	pClientDE->SetSurfaceUserData = ci_SetSurfaceUserData;
	pClientDE->GetPixel = ci_GetPixel;
	pClientDE->SetPixel = ci_SetPixel;
	pClientDE->GetSurfaceDims = ci_GetSurfaceDims;
	pClientDE->DrawBitmapToSurface = ci_DrawBitmapToSurface;
	pClientDE->DrawSurfaceSolidColor = ci_DrawSurfaceSolidColor;
	pClientDE->DrawSurfaceMasked = ci_DrawSurfaceMasked;
	pClientDE->DrawSurfaceToSurface = ci_DrawSurfaceToSurface;
	pClientDE->DrawSurfaceToSurfaceTransparent = ci_DrawSurfaceToSurfaceTransparent;
	pClientDE->ScaleSurfaceToSurface = ci_ScaleSurfaceToSurface;
	pClientDE->ScaleSurfaceToSurfaceTransparent = ci_ScaleSurfaceToSurfaceTransparent;
	pClientDE->ScaleSurfaceToSurfaceSolidColor = ci_ScaleSurfaceToSurfaceSolidColor;
	pClientDE->WarpSurfaceToSurface = ci_WarpSurfaceToSurface;
	pClientDE->WarpSurfaceToSurfaceTransparent = ci_WarpSurfaceToSurfaceTransparent;
	pClientDE->WarpSurfaceToSurfaceSolidColor = ci_WarpSurfaceToSurfaceSolidColor;
	pClientDE->TransformSurfaceToSurface = ci_TransformSurfaceToSurface;
	pClientDE->TransformSurfaceToSurfaceTransparent = ci_TransformSurfaceToSurfaceTransparent;
	pClientDE->FillRect = ci_FillRect;
	pClientDE->GetEngineHook = ci_GetEngineHook;

	g_ScreenSurface.m_Flags = 1;
	sb_Init(&g_SurfaceBank, sizeof(CisSurface), 10);

	memset(g_MaskTable, 0, sizeof(g_MaskTable));
	for (i=0; i < 8; i++)
		g_MaskTable[1 << i] = (DBYTE)((1 << i) - 1);

	cf_SetupFontFunctions(pClientDE);
}


// Client 0x40b570.
// NEAR: retail keeps the three ftol results in registers and then
// combines them.
HDECOLOR ci_CreateColor(float r, float g, float b, DBOOL bTransparent)
{
	HDECOLOR ret;

	ret = (((DDWORD)(r * 255.0f) << 8) | (DDWORD)(g * 255.0f)) << 8 | (DDWORD)(b * 255.0f);
	if (bTransparent)
		ret |= 0x80000000;

	return ret;
}



// Client 0x40b5c0.
HDECOLOR ci_SetupColor1(float r, float g, float b, DBOOL bTransparent)
{
	return ci_CreateColor(r, g, b, bTransparent);
}


// Client 0x40b5e0.
HDECOLOR ci_SetupColor2(float r, float g, float b, DBOOL bTransparent)
{
	return ci_CreateColor(r, g, b, bTransparent);
}


// Client 0x40b600.
DRESULT ci_GetBorderSize(HSURFACE hSurface, HDECOLOR hColor, DRect *pRect)
{
	CisSurface *pSurface;
	D_WORD *pData;
	D_WORD color;

	pSurface = (CisSurface*)hSurface;
	if (!pSurface || !pRect || !pSurface->m_hBuffer)
		RETURN_ERROR(1, GetBorderSize, DE_INVALIDPARAMS);

	if (!g_pCisRender)
		RETURN_ERROR(1, GetBorderSize, LT_NOTINITIALIZED);

	pData = (D_WORD*)g_pCisRender->LockSurface(pSurface->m_hBuffer);
	if (!pData)
		RETURN_ERROR(1, GetBorderSize, DE_ERROR);

	if (pSurface->m_Width == 0 || pSurface->m_Height == 0)
	{
		pRect->left = pRect->top = pRect->right = pRect->bottom = 0;
	}

	color = CIS_TO16(hColor);

	while (pRect->left < (int)pSurface->m_Width)
	{
		if (!cis_IsColumnColor(&pData[pRect->left], color, pSurface->m_Height, pSurface->m_Pitch))
			break;
		pRect->left++;
	}

	while (pRect->right < (int)pSurface->m_Width)
	{
		if (!cis_IsColumnColor(&pData[pSurface->m_Width - pRect->right - 1], color, pSurface->m_Height, pSurface->m_Pitch))
			break;
		pRect->right++;
	}

	while (pRect->top < (int)pSurface->m_Height)
	{
		if (!cis_IsRowColor(&pData[pRect->top * pSurface->m_Pitch], color, pSurface->m_Width))
			break;
		pRect->top++;
	}

	while (pRect->bottom < (int)pSurface->m_Height)
	{
		if (!cis_IsRowColor(&pData[(pSurface->m_Height - pRect->bottom - 1) * pSurface->m_Pitch], color, pSurface->m_Width))
			break;
		pRect->bottom++;
	}

	g_pCisRender->UnlockSurface(pSurface->m_hBuffer);
	return DE_OK;
}


// Client 0x40b850.
BOOL cis_IsColumnColor(D_WORD *pData, D_WORD color, DDWORD height, DDWORD pitch)
{
	while (height)
	{
		if (*pData != color)
			return FALSE;

		pData += pitch;
		height--;
	}

	return TRUE;
}


// Client 0x40b880.
BOOL cis_IsRowColor(D_WORD *pData, D_WORD color, DDWORD width)
{
	while (width)
	{
		if (*pData++ != color)
			return FALSE;

		width--;
	}

	return TRUE;
}


// Client 0x40b8b0.
DRESULT ci_OptimizeSurface(HSURFACE hSurface, HDECOLOR hTransparentColor)
{
	CisSurface *pSurface;
	DDWORD color;

	pSurface = (CisSurface*)hSurface;
	if (!pSurface)
		RETURN_ERROR(1, OptimizeSurface, DE_INVALIDPARAMS);

	pSurface->m_TransparentColor = hTransparentColor;
	pSurface->m_Flags |= CISF_OPTIMIZED;

	if (!g_pCisRender || !g_pCisRender->m_Data3C)
		return DE_OK;

	color = CIS_TO16(hTransparentColor);
	if (!(pSurface->m_TransparentColor & 0x80000000))
		color = (DDWORD)-1;

	return CIS_OPTIMIZE(pSurface->m_hBuffer, color) ? DE_OK : DE_ERROR;
}


// Client 0x40b990.
DRESULT ci_UnoptimizeSurface(HSURFACE hSurface)
{
	CisSurface *pSurface;

	pSurface = (CisSurface*)hSurface;
	if (!pSurface)
		RETURN_ERROR(1, OptimizeSurface, DE_INVALIDPARAMS);

	if (pSurface->m_Flags & CISF_OPTIMIZED)
	{
		pSurface->m_Flags &= ~CISF_OPTIMIZED;
		if (g_pCisRender->m_Data3C)
			g_pCisRender->UnoptimizeSurface(pSurface->m_hBuffer);
	}

	return DE_OK;
}


// Client 0x40ba00.
HSURFACE ci_GetScreenSurface()
{
	if (g_pCisRender)
		return (HSURFACE)&g_ScreenSurface;

	return DNULL;
}


// Client 0x40ba10.
HSURFACE ci_CreateSurfaceFromBitmap(char *pBitmapName)
{
	LoadedBitmap *pBitmap;
	CisSurface *pSurface;

	pBitmap = cis_LoadBitmap(pBitmapName);
	if (!pBitmap)
		return DNULL;

	pSurface = cis_CreateSurfaceFromBitmap(pBitmap);
	pcx_Destroy(pBitmap);
	return (HSURFACE)pSurface;
}


// Client 0x40ba40.
LoadedBitmap* cis_LoadBitmap(char *pBitmapName)
{
	FileRef ref;
	DStream *pStream;
	LoadedBitmap *pBitmap;

	ref.m_FileType = FILE_CLIENTFILE;
	ref.m_pFilename = pBitmapName;
	pStream = cfm_OpenFile(g_pClientMgr->m_hFileMgr, &ref);
	if (!pStream)
		return DNULL;

	pBitmap = pcx_Create(pStream);
	pStream->Release();
	return pBitmap;
}


// Client 0x40baa0.
HSURFACE ci_CreateSurface(DDWORD width, DDWORD height)
{
	return (HSURFACE)cis_CreateSurface(width, height);
}


// Client 0x40bac0.
void* ci_GetSurfaceUserData(HSURFACE hSurface)
{
	if (hSurface)
		return ((CisSurface*)hSurface)->m_pUserData;

	return DNULL;
}


// Client 0x40bad0.
void ci_SetSurfaceUserData(HSURFACE hSurface, void *pUserData)
{
	if (hSurface)
		((CisSurface*)hSurface)->m_pUserData = pUserData;
}


// Client 0x40bae0.
// RETAIL BUG: with a NULL surface, the function writes through the two
// pointers and does not test them.
void ci_GetSurfaceDims(HSURFACE hSurf, DDWORD *pWidth, DDWORD *pHeight)
{
	CisSurface *pSurface;

	pSurface = (CisSurface*)hSurf;
	if (pSurface)
	{
		if (pWidth)
			*pWidth = pSurface->m_Width;
		if (pHeight)
			*pHeight = pSurface->m_Height;
	}
	else
	{
		*pHeight = 0;
		*pWidth = 0;
	}
}


// Client 0x40bb20.
DBOOL ci_DrawBitmapToSurface(HSURFACE hDest, char *pSourceBitmapName, DRect *pSrcRect, int destX, int destY)
{
	LoadedBitmap *pBitmap;

	if (!hDest)
		return FALSE;

	pBitmap = cis_LoadBitmap(pSourceBitmapName);
	if (!pBitmap)
		return FALSE;

	cis_DrawBitmapToSurface((CisSurface*)hDest, pBitmap, pSrcRect, destX, destY);
	pcx_Destroy(pBitmap);
	return TRUE;
}


// Client 0x40bb70.
DRESULT ci_DrawSurfaceSolidColor(HSURFACE hDest, HSURFACE hSrc, DRect *pSrcRect, int destX, int destY, HDECOLOR hTransColor, HDECOLOR hFillColor)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, DrawSurfaceSolidColor, LT_NOTINITIALIZED);

	g_TransparentColor16 = CIS_TO16(hTransColor);
	g_FillColor16 = CIS_TO16(hFillColor);
	return cis_DrawSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pSrcRect, destX, destY, cis_BlitSolidColor);
}


// Client 0x40bc70.
// NEAR: the order of the loads of the rectangle.
DRESULT cis_BlitSolidColor(D_WORD *pSrc, D_WORD *pDest, DDWORD srcPitch, DDWORD destPitch, DRect *pSrcRect, CisPoint *pDestPt)
{
	D_WORD *pSrcLine, *pDestLine, *pCur, *pEnd;
	DDWORD width, y;

	width = pSrcRect->right - pSrcRect->left;
	pSrcLine = &pSrc[pSrcRect->top * srcPitch + pSrcRect->left];
	pDestLine = &pDest[pDestPt->y * destPitch + pDestPt->x];
	for (y=pSrcRect->bottom - pSrcRect->top; y != 0; y--)
	{
		pEnd = pSrcLine + width;
		for (pCur=pSrcLine; pCur < pEnd; pCur++)
		{
			if (*pCur != g_TransparentColor16)
				pDestLine[pCur - pSrcLine] = g_FillColor16;
		}

		pDestLine += destPitch;
		pSrcLine += srcPitch;
	}

	return DE_OK;
}


// Client 0x40bd10.
// NEAR: esi and edi are swapped.
DRESULT cis_DrawSurfaceToSurface(CisSurface *pDest, CisSurface *pSrc, DRect *pSrcRect, int destX, int destY,
	DRESULT (*fn)(D_WORD*, D_WORD*, DDWORD, DDWORD, DRect*, CisPoint*))
{
	DRect srcRect;
	CisPoint destPt;
	BlitRequest request;
	D_WORD *pSrcData, *pDestData;
	DDWORD srcPitch, destPitch;
	BOOL bOK;

	if (!pSrc || !pDest)
		RETURN_ERROR(1, DrawSurfaceToSurface, DE_INVALIDPARAMS);

	if (pSrcRect)
	{
		if (!cr_ClipRect(pSrc->m_Width, pSrc->m_Height,
			pSrcRect->left, pSrcRect->top, pSrcRect->right, pSrcRect->bottom,
			pDest->m_Width, pDest->m_Height, destX, destY, &srcRect, &destPt))
		{
			return DE_OK;
		}
	}
	else
	{
		if (!cr_ClipRect(pSrc->m_Width, pSrc->m_Height,
			0, 0, pSrc->m_Width, pSrc->m_Height,
			pDest->m_Width, pDest->m_Height, destX, destY, &srcRect, &destPt))
		{
			return DE_OK;
		}
	}

	// The renderer can draw to the screen.
	if ((fn == cis_BlitNormal || fn == cis_BlitTransparent) &&
		pDest == &g_ScreenSurface && g_RenderStruct.BlitToScreen)
	{
		request.m_hBuffer = pSrc->m_hBuffer;
		request.m_TransparentColor = g_TransparentColor16;
		request.m_pSrcRect = &srcRect;
		request.m_pDestRect = &destPt;
		request.m_bTransparent = (fn == cis_BlitTransparent);
		g_RenderStruct.BlitToScreen(&request);
		return DE_OK;
	}

	bOK = FALSE;
	pSrcData = cis_Lock(pSrc, &srcPitch);
	if (pSrcData)
	{
		pDestData = cis_Lock(pDest, &destPitch);
		if (pDestData)
		{
			if (fn(pSrcData, pDestData, srcPitch, destPitch, &srcRect, &destPt) == DE_OK)
				bOK = TRUE;

			cis_Unlock(pDest);
		}

		cis_Unlock(pSrc);
		if (bOK)
			return DE_OK;
	}

	RETURN_ERROR(1, DrawSurfaceToSurface, LT_ERROR);
}


// Client 0x40bff0.
// NEAR: the order of the loads of the rectangle; retail computes the
// byte width with a strange shift sequence.
DRESULT cis_BlitNormal(D_WORD *pSrc, D_WORD *pDest, DDWORD srcPitch, DDWORD destPitch, DRect *pSrcRect, CisPoint *pDestPt)
{
	D_WORD *pSrcLine, *pDestLine;
	DDWORD y;

	pSrcLine = &pSrc[pSrcRect->top * srcPitch + pSrcRect->left];
	pDestLine = &pDest[pDestPt->y * destPitch + pDestPt->x];
	for (y=pSrcRect->bottom - pSrcRect->top; y != 0; y--)
	{
		memcpy(pDestLine, pSrcLine, (pSrcRect->right - pSrcRect->left) * sizeof(D_WORD));
		pDestLine += destPitch;
		pSrcLine += srcPitch;
	}

	return DE_OK;
}


// Client 0x40c090.
// NEAR: the order of the loads of the rectangle.
DRESULT cis_BlitTransparent(D_WORD *pSrc, D_WORD *pDest, DDWORD srcPitch, DDWORD destPitch, DRect *pSrcRect, CisPoint *pDestPt)
{
	D_WORD *pSrcLine, *pDestLine, *pCur, *pEnd;
	DDWORD width, y;

	width = pSrcRect->right - pSrcRect->left;
	pSrcLine = &pSrc[pSrcRect->top * srcPitch + pSrcRect->left];
	pDestLine = &pDest[pDestPt->y * destPitch + pDestPt->x];
	for (y=pSrcRect->bottom - pSrcRect->top; y != 0; y--)
	{
		pEnd = pSrcLine + width;
		for (pCur=pSrcLine; pCur < pEnd; pCur++)
		{
			if (*pCur != g_TransparentColor16)
				pDestLine[pCur - pSrcLine] = *pCur;
		}

		pDestLine += destPitch;
		pSrcLine += srcPitch;
	}

	return DE_OK;
}


// Client 0x40c120.
DRESULT ci_DrawSurfaceMasked(HSURFACE hDest, HSURFACE hSrc, HSURFACE hMask, DRect *pSrcRect, int destX, int destY, HDECOLOR hColor)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, DrawSurfaceMasked, LT_NOTINITIALIZED);

	g_pMaskSurface = (CisSurface*)hMask;
	g_TransparentColor16 = CIS_TO16(hColor);
	return cis_DrawSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pSrcRect, destX, destY, cis_BlitMasked);
}


// Client 0x40c1e0.
// NEAR: the register allocation of the loops (retail is 56 bytes
// larger).
DRESULT cis_BlitMasked(D_WORD *pSrc, D_WORD *pDest, DDWORD srcPitch, DDWORD destPitch, DRect *pSrcRect, CisPoint *pDestPt)
{
	D_WORD *pSrcLine, *pDestLine, *pCur, *pEnd, *pMaskData, *pMaskLine;
	DDWORD width, nLines, y, xMask, yMask, maskPitch, xm;

	nLines = pSrcRect->bottom - pSrcRect->top;
	width = pSrcRect->right - pSrcRect->left;

	if (!g_pMaskSurface || g_pMaskSurface->m_Width > 256 || g_pMaskSurface->m_Height > 256)
		RETURN_ERROR(1, MaskedDraw, DE_INVALIDPARAMS);

	xMask = g_MaskTable[g_pMaskSurface->m_Width];
	yMask = g_MaskTable[g_pMaskSurface->m_Height];
	if (!xMask || !yMask)
		RETURN_ERROR(1, MaskedDraw, DE_INVALIDPARAMS);

	pMaskData = cis_Lock(g_pMaskSurface, &maskPitch);
	if (!pMaskData)
		return DE_OK;

	pSrcLine = &pSrc[pSrcRect->top * srcPitch + pSrcRect->left];
	pDestLine = &pDest[pDestPt->y * destPitch + pDestPt->x];
	for (y=0; y < nLines; y++)
	{
		pMaskLine = &pMaskData[((pSrcRect->top + y) & yMask) * maskPitch];
		xm = pSrcRect->left;
		pEnd = pSrcLine + width;
		for (pCur=pSrcLine; pCur < pEnd; pCur++)
		{
			if (*pCur != g_TransparentColor16)
				pDestLine[pCur - pSrcLine] = pMaskLine[xm & xMask];

			xm++;
		}

		pSrcLine += srcPitch;
		pDestLine += destPitch;
	}

	cis_Unlock(g_pMaskSurface);
	return DE_OK;
}


// Client 0x40c490.
DRESULT ci_DrawSurfaceToSurface(HSURFACE hDest, HSURFACE hSrc, DRect *pSrcRect, int destX, int destY)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, DrawSurfaceToSurface, LT_NOTINITIALIZED);

	return cis_DrawSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pSrcRect, destX, destY, cis_BlitNormal);
}


// Client 0x40c500.
DRESULT ci_DrawSurfaceToSurfaceTransparent(HSURFACE hDest, HSURFACE hSrc, DRect *pSrcRect, int destX, int destY, HDECOLOR hColor)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, DrawSurfaceToSurfaceTransparent, LT_NOTINITIALIZED);

	g_TransparentColor16 = CIS_TO16(hColor);
	return cis_DrawSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pSrcRect, destX, destY, cis_BlitTransparent);
}


// The modes of cis_ScaleSurfaceToSurface.
#define SCALE_TRANSPARENT	0
#define SCALE_NORMAL		1
#define SCALE_SOLIDCOLOR	2

// Client 0x40c5b0.
DRESULT ci_ScaleSurfaceToSurface(HSURFACE hDest, HSURFACE hSrc, DRect *pDestRect, DRect *pSrcRect)
{
	if (!g_pCisRender)
		RETURN_ERROR(4, ScaleSurfaceToSurface, LT_NOTINITIALIZED);

	return cis_ScaleSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pDestRect, pSrcRect, SCALE_NORMAL, 0, 0);
}


// Client 0x40c620.
// NEAR: only the stack positions of the two rectangles.
DRESULT cis_ScaleSurfaceToSurface(CisSurface *pDest, CisSurface *pSrc, DRect *pDestRect, DRect *pSrcRect, int mode, HDECOLOR hTransColor, HDECOLOR hFillColor)
{
	DRect destRect, srcRect;
	BlitRequest request;
	DWarpPt coords[4];

	if (!pSrc || !pDest)
		RETURN_ERROR(4, InternalScaleSurfaceToSurface, DE_INVALIDPARAMS);

	if (pDestRect)
	{
		destRect = *pDestRect;
	}
	else
	{
		destRect.left = destRect.top = 0;
		destRect.right = pDest->m_Width;
		destRect.bottom = pDest->m_Height;
	}

	if (pSrcRect)
	{
		srcRect = *pSrcRect;
	}
	else
	{
		srcRect.left = srcRect.top = 0;
		srcRect.right = pSrc->m_Width;
		srcRect.bottom = pSrc->m_Height;
	}

	// The renderer can draw to the screen.
	if ((mode == SCALE_TRANSPARENT || mode == SCALE_NORMAL) && pDest == &g_ScreenSurface)
	{
		if (cr_ClipScaleRects(pSrc->m_Width, pSrc->m_Height,
			srcRect.left, srcRect.top, srcRect.right, srcRect.bottom,
			pDest->m_Width, pDest->m_Height,
			destRect.left, destRect.top, destRect.right, destRect.bottom,
			&srcRect, &destRect) && g_RenderStruct.BlitToScreen)
		{
			request.m_hBuffer = pSrc->m_hBuffer;
			request.m_TransparentColor = g_TransparentColor16;
			request.m_pSrcRect = &srcRect;
			request.m_pDestRect = &destRect;
			request.m_bTransparent = (mode == SCALE_TRANSPARENT);
			g_RenderStruct.BlitToScreen(&request);
			return DE_OK;
		}
	}

	coords[0].source_x = (float)srcRect.left;
	coords[0].source_y = (float)srcRect.top;
	coords[0].dest_x = (float)destRect.left;
	coords[0].dest_y = (float)destRect.top;

	coords[1].source_x = (float)srcRect.right;
	coords[1].source_y = (float)srcRect.top;
	coords[1].dest_x = (float)destRect.right;
	coords[1].dest_y = (float)destRect.top;

	coords[2].source_x = (float)srcRect.right;
	coords[2].source_y = (float)srcRect.bottom;
	coords[2].dest_x = (float)destRect.right;
	coords[2].dest_y = (float)destRect.bottom;

	coords[3].source_x = (float)srcRect.left;
	coords[3].source_y = (float)srcRect.bottom;
	coords[3].dest_x = (float)destRect.left;
	coords[3].dest_y = (float)destRect.bottom;

	if (mode == SCALE_TRANSPARENT)
		return ci_WarpSurfaceToSurfaceTransparent((HSURFACE)pDest, (HSURFACE)pSrc, coords, 4, hTransColor);
	else if (mode == SCALE_NORMAL)
		return ci_WarpSurfaceToSurface((HSURFACE)pDest, (HSURFACE)pSrc, coords, 4);
	else
		return ci_WarpSurfaceToSurfaceSolidColor((HSURFACE)pDest, (HSURFACE)pSrc, coords, 4, hTransColor, hFillColor);
}


// Client 0x40c8d0.
DRESULT ci_ScaleSurfaceToSurfaceTransparent(HSURFACE hDest, HSURFACE hSrc, DRect *pDestRect, DRect *pSrcRect, HDECOLOR hColor)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, ScaleSurfaceToSurfaceTransparent, LT_NOTINITIALIZED);

	g_TransparentColor16 = CIS_TO16(hColor);
	return cis_ScaleSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pDestRect, pSrcRect, SCALE_TRANSPARENT, hColor, 0);
}


// Client 0x40c980.
DRESULT ci_ScaleSurfaceToSurfaceSolidColor(HSURFACE hDest, HSURFACE hSrc, DRect *pDestRect, DRect *pSrcRect, HDECOLOR hTransColor, HDECOLOR hFillColor)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, ScaleSurfaceToSurfaceSolidColor, LT_NOTINITIALIZED);

	return cis_ScaleSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pDestRect, pSrcRect, SCALE_SOLIDCOLOR, hTransColor, hFillColor);
}


// Client 0x40c9f0.
// RETAIL BUG: the error names WarpSurfaceToSurfaceTransparent.
DRESULT ci_WarpSurfaceToSurface(HSURFACE hDest, HSURFACE hSrc, DWarpPt *pCoords, int nCoords)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, WarpSurfaceToSurfaceTransparent, LT_NOTINITIALIZED);

	return cis_WarpSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pCoords, nCoords, cr_WarpNormal);
}


// The number of lines in the edge tables of a warp.
#define MAX_WARP_LINES		1500

// Client 0x40ca60.
// NEAR: the error block of "nCoords < 3".
DRESULT cis_WarpSurfaceToSurface(CisSurface *pDest, CisSurface *pSrc, DWarpPt *pCoords, int nCoords, WarpFn fn)
{
	DDWORD leftEdges[MAX_WARP_LINES][2];
	DDWORD rightEdges[MAX_WARP_LINES][2];
	int minY, maxY;
	int i;

	if (!pSrc || !pDest)
		RETURN_ERROR(1, InternalWarpSurfaceToSurface, DE_INVALIDPARAMS);

	if (nCoords > 10)
	{
		nCoords = 10;
	}
	else if (nCoords < 3)
	{
		RETURN_ERROR_PARAM(1, InternalWarpSurfaceToSurface, DE_INVALIDPARAMS, "nCoords < 3");
	}

	for (i=0; i < nCoords; i++)
	{
		pCoords[i].source_x = DCLAMP(pCoords[i].source_x, 0.0f, (float)(pSrc->m_Width - 1));
		pCoords[i].source_y = DCLAMP(pCoords[i].source_y, 0.0f, (float)(pSrc->m_Height - 1));
	}

	if (!cr_ClipWarpPoly(&pCoords, &nCoords, 0, 0, (float)(pDest->m_Width - 1), (float)(pDest->m_Height - 1)))
		return DE_OK;

	cr_SetupWarp(rightEdges, leftEdges, pCoords, nCoords, &minY, &maxY);
	return fn(pDest, pSrc, rightEdges, leftEdges, minY, maxY);
}


// Client 0x40cc60.
DRESULT ci_WarpSurfaceToSurfaceTransparent(HSURFACE hDest, HSURFACE hSrc, DWarpPt *pCoords, int nCoords, HDECOLOR hColor)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, WarpSurfaceToSurfaceTransparent, LT_NOTINITIALIZED);

	g_TransparentColor16 = CIS_TO16(hColor);
	return cis_WarpSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pCoords, nCoords, cr_WarpTransparent);
}


// Client 0x40cd10.
DRESULT ci_WarpSurfaceToSurfaceSolidColor(HSURFACE hDest, HSURFACE hSrc, DWarpPt *pCoords, int nCoords, HDECOLOR hTransColor, HDECOLOR hFillColor)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, WarpSurfaceToSurfaceSolidColor, LT_NOTINITIALIZED);

	g_TransparentColor16 = CIS_TO16(hTransColor);
	g_FillColor16 = CIS_TO16(hFillColor);
	return cis_WarpSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pCoords, nCoords, cr_WarpSolidColor);
}


// Client 0x40ce10.
DRESULT ci_TransformSurfaceToSurface(HSURFACE hDest, HSURFACE hSrc, DFloatPt *pOrigin, int destX, int destY, float angle, float scaleX, float scaleY)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, TransformSurfaceToSurface, LT_NOTINITIALIZED);

	return cis_TransformSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pOrigin, destX, destY, angle, scaleX, scaleY, FALSE, 0);
}


// Client 0x40ce90.
// NEAR: the x87 order of the corner calculation (retail is 57 bytes
// larger).
DRESULT cis_TransformSurfaceToSurface(CisSurface *pDest, CisSurface *pSrc, DFloatPt *pOrigin, int destX, int destY, float angle, float scaleX, float scaleY, DBOOL bTransparent, HDECOLOR hColor)
{
	DFloatPt origin;
	DFloatPt corners[4];
	DWarpPt coords[4];
	float cosA, sinA, x, y;
	int i;

	if (!pSrc || !pDest)
		RETURN_ERROR(1, InternalTransformSurfaceToSurface, DE_INVALIDPARAMS);

	if (pOrigin)
	{
		origin = *pOrigin;
	}
	else
	{
		origin.x = (float)pSrc->m_Width * 0.5f + destX;
		origin.y = (float)pSrc->m_Height * 0.5f + destY;
	}

	corners[0].x = (float)destX - origin.x;
	corners[0].y = (float)destY - origin.y;
	corners[1].x = corners[0].x + (float)pSrc->m_Width;
	corners[1].y = corners[0].y;
	corners[2].x = corners[1].x;
	corners[2].y = corners[0].y + (float)pSrc->m_Height;
	corners[3].x = corners[0].x;
	corners[3].y = corners[2].y;

	cosA = (float)cos(angle);
	sinA = (float)sin(angle);
	for (i=0; i < 4; i++)
	{
		corners[i].x *= scaleX;
		corners[i].y *= scaleY;
		x = corners[i].x;
		y = corners[i].y;
		coords[i].dest_x = cosA * x - y * sinA;
		coords[i].dest_y = y * cosA + sinA * x;
		coords[i].dest_x += origin.x;
		coords[i].dest_y += origin.y;
	}

	coords[0].source_x = 0.0f;
	coords[0].source_y = 0.0f;
	coords[1].source_x = (float)(pSrc->m_Width - 1);
	coords[1].source_y = 0.0f;
	coords[2].source_x = (float)(pSrc->m_Width - 1);
	coords[2].source_y = (float)(pSrc->m_Height - 1);
	coords[3].source_x = 0.0f;
	coords[3].source_y = (float)(pSrc->m_Height - 1);

	if (bTransparent)
		return ci_WarpSurfaceToSurfaceTransparent((HSURFACE)pDest, (HSURFACE)pSrc, coords, 4, hColor);
	else
		return ci_WarpSurfaceToSurface((HSURFACE)pDest, (HSURFACE)pSrc, coords, 4);
}


// Client 0x40d0f0.
DRESULT ci_TransformSurfaceToSurfaceTransparent(HSURFACE hDest, HSURFACE hSrc, DFloatPt *pOrigin, int destX, int destY, float angle, float scaleX, float scaleY, HDECOLOR hColor)
{
	if (!g_pCisRender)
		RETURN_ERROR(1, TransformSurfaceToSurfaceTransparent, LT_NOTINITIALIZED);

	g_TransparentColor16 = CIS_TO16(hColor);
	return cis_TransformSurfaceToSurface((CisSurface*)hDest, (CisSurface*)hSrc, pOrigin, destX, destY, angle, scaleX, scaleY, TRUE, hColor);
}


// Client 0x40d1b0.
// NEAR: retail fills each line with rep stosd / adc / rep stosw in
// compiler code; ours uses an __asm block.
DRESULT ci_FillRect(HSURFACE hDest, DRect *pRect, HDECOLOR hColor)
{
	CisSurface *pDest;
	DRect rect, bounds;
	D_WORD *pData, *pLine, *pEnd;
	DDWORD pitch, y, width;

	if (!g_pCisRender)
		RETURN_ERROR(1, FillRect, LT_NOTINITIALIZED);

	hColor = CIS_TO16(hColor);

	pDest = (CisSurface*)hDest;
	if (!pDest)
		RETURN_ERROR(1, FillRect, DE_INVALIDPARAMS);

	if (pRect)
	{
		bounds.left = bounds.top = 0;
		bounds.right = pDest->m_Width;
		bounds.bottom = pDest->m_Height;
		if (!cr_ClipFillRect(&rect, (int*)&bounds, pRect))
			return DE_OK;
	}
	else
	{
		rect.left = rect.top = 0;
		rect.right = pDest->m_Width;
		rect.bottom = pDest->m_Height;
	}

	pData = cis_Lock(pDest, &pitch);
	if (!pData)
		RETURN_ERROR(1, FillRect, LT_ERROR);

	width = rect.right - rect.left;
	pLine = &pData[rect.top * pitch + rect.left];
	for (y=rect.bottom - rect.top; y != 0; y--)
	{
		pEnd = pLine + width;
		if (pLine < pEnd)
		{
			// Fill the line with the color: two pixels at a time, then
			// the last pixel.
			__asm
			{
				mov		edx, pLine
				mov		ecx, pEnd
				mov		eax, hColor
				sub		ecx, edx
				mov		bp, ax
				inc		ecx
				shl		ebp, 16
				shr		ecx, 1
				mov		bp, ax
				mov		edi, edx
				mov		eax, ebp
				shr		ecx, 1
				rep		stosd
				adc		ecx, ecx
				rep		stosw
			}
		}

		pLine += pitch;
	}

	cis_Unlock(pDest);
	return DE_OK;
}


// Client 0x40d430.
DRESULT ci_GetEngineHook(char *pName, void **pData)
{
	if (stricmp(pName, "hwnd") == 0)
	{
		*pData = g_hMainWnd;
		return DE_OK;
	}

	if (stricmp(pName, "cres_hinstance") == 0)
		return cres_GetHook(g_pClientMgrWin->m_hClientResourceModule, pData);

	return DE_ERROR;
}


// Client 0x40d490.
void cis_Term()
{
	cis_FreeAll();
	sb_Term(&g_SurfaceBank);
	cf_Term();
	g_pCisRender = DNULL;
}


// Client 0x40d4c0.
void cis_FreeAll()
{
	GPOS pos;
	CisSurface *pSurface;

	pos = g_Surfaces.GetHeadPosition();
	while (pos)
	{
		pSurface = g_Surfaces.GetNext(pos);
		cis_FreeBackup(pSurface);
		cis_FreeBuffer(pSurface);
		sb_Free(&g_SurfaceBank, pSurface);
	}

	g_Surfaces.RemoveAll();
}


// The renderer starts. Client 0x40d530.
// NEAR: retail keeps the constant 3 in eax for three stores.
BOOL cis_Init(RenderStruct *pStruct)
{
	g_pCisRender = pStruct;
	g_ScreenSurface.m_Width = pStruct->m_Data34;
	g_ScreenSurface.m_Height = pStruct->m_Data38;

	g_RedRShift = 3;
	if (pStruct->GetScreenFormat() == 0)
	{
		g_RedLShift = 11;
		g_GreenRShift = 2;
	}
	else
	{
		g_RedLShift = 10;
		g_GreenRShift = 3;
	}

	g_GreenLShift = 5;
	g_BlueRShift = 3;
	g_BlueLShift = 0;
	return cis_RestoreAll();
}


// Client 0x40d5b0.
BOOL cis_RestoreAll()
{
	GPOS pos;

	pos = g_Surfaces.GetHeadPosition();
	while (pos)
	{
		if (!cis_Restore(g_Surfaces.GetNext(pos)))
			return FALSE;
	}

	return TRUE;
}


// Make the buffer of a surface again from its backup. Client 0x40d5f0.
BOOL cis_Restore(CisSurface *pSurface)
{
	DDWORD width, height, pitch;
	D_WORD *pData, *pLine, pixel;
	DDWORD y, x, b555, color;

	pSurface->m_hBuffer = g_pCisRender->CreateSurface(pSurface->m_Width, pSurface->m_Height);
	if (!pSurface->m_hBuffer)
		return FALSE;

	g_pCisRender->GetSurfaceInfo(pSurface->m_hBuffer, &width, &height, (int*)&pitch);
	pSurface->m_Pitch = pitch >> 1;

	pData = (D_WORD*)g_pCisRender->LockSurface(pSurface->m_hBuffer);
	if (!pData)
		return FALSE;

	for (y=0; y < pSurface->m_Height; y++)
	{
		memcpy(&pData[y * pSurface->m_Pitch], &((D_WORD*)pSurface->m_pBackup)[y * pSurface->m_Width],
			pSurface->m_Width * sizeof(D_WORD));
	}

	// Change the pixel format if the screen format changed.
	b555 = (pSurface->m_Flags >> 2) & 1;
	if (g_pCisRender->GetScreenFormat() != b555)
	{
		for (y=0; y < pSurface->m_Height; y++)
		{
			pLine = &pData[y * pSurface->m_Pitch];
			x = pSurface->m_Width;
			if (b555 == 1)
			{
				while (x--)
				{
					pixel = *pLine;
					*pLine = ((pixel & 0xffe0) << 1) | (pixel & 0x1f);
					if (*pLine & 0x7e0)
						*pLine |= 0x20;

					pLine++;
				}
			}
			else
			{
				while (x--)
				{
					*pLine = ((*pLine >> 1) & 0x7fe0) | (*pLine & 0x1f);
					pLine++;
				}
			}
		}
	}

	g_pCisRender->UnlockSurface(pSurface->m_hBuffer);
	cis_FreeBackup(pSurface);

	if (pSurface->m_Flags & CISF_OPTIMIZED)
	{
		color = CIS_TO16(pSurface->m_TransparentColor);
		if (!((DBOOL)(pSurface->m_TransparentColor >> 31) & 1))
			color = (DDWORD)-1;

		CIS_OPTIMIZE(pSurface->m_hBuffer, color);
	}

	return TRUE;
}


// The renderer stops. Client 0x40d7d0.
void cis_RendererGoingAway()
{
	cis_BackupAll();
	g_pCisRender = DNULL;
}


// Client 0x40d7e0.
BOOL cis_BackupAll()
{
	GPOS pos;

	pos = g_Surfaces.GetHeadPosition();
	while (pos)
	{
		if (!cis_Backup(g_Surfaces.GetNext(pos)))
			return FALSE;
	}

	return TRUE;
}


// Copy the buffer of a surface to system memory. Client 0x40d820.
BOOL cis_Backup(CisSurface *pSurface)
{
	D_WORD *pData;
	DDWORD y;

	if (g_pCisRender->GetScreenFormat() == 1)
		pSurface->m_Flags |= CISF_BACKUP555;
	else
		pSurface->m_Flags &= ~CISF_BACKUP555;

	pSurface->m_pBackup = (DWORD*)dalloc(pSurface->m_Width * pSurface->m_Height * sizeof(D_WORD));
	pData = (D_WORD*)g_pCisRender->LockSurface(pSurface->m_hBuffer);
	if (!pData)
		return FALSE;

	for (y=0; y < pSurface->m_Height; y++)
	{
		memcpy(&((D_WORD*)pSurface->m_pBackup)[y * pSurface->m_Width], &pData[y * pSurface->m_Pitch],
			pSurface->m_Width * sizeof(D_WORD));
	}

	g_pCisRender->UnlockSurface(pSurface->m_hBuffer);
	cis_FreeBuffer(pSurface);
	return TRUE;
}


// The memory that the surfaces use. Client 0x40d8d0.
DDWORD cis_GetMemoryUsage()
{
	GPOS pos;
	CisSurface *pSurface;
	DDWORD total, size;

	total = 0;
	pos = g_Surfaces.GetHeadPosition();
	while (pos)
	{
		pSurface = g_Surfaces.GetNext(pos);
		size = pSurface->m_Height * pSurface->m_Width * sizeof(D_WORD);
		total += size;
		if (pSurface->m_Flags & CISF_OPTIMIZED)
			total += size;
	}

	return total;
}


// Client 0x48a878. The initializer is Client 0x40d910.
ObjectBank<Unknown12> g_Unknown12Bank(0x40, 0x400);


// Client 0x40d960.
CSoundMgr* GetSoundMgr()
{
	return (CSoundMgr*)((DBYTE*)g_pClientMgr + 0x284);
}


// Client 0x40d970.
SMusicMgr* GetMusicMgr()
{
	return (SMusicMgr*)((DBYTE*)g_pClientMgr + 0x8c8);
}

