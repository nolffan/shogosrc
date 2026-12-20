//------------------------------------------------------------------
//
//	FILE	  : clientmgr.cpp
//
//	PURPOSE	  : CClientMgr: the client manager of Client.exe. It
//              starts the engine, runs one frame of the client, starts
//              and ends the connection to a server, and adds and
//              removes the client objects.
//
//	CREATED	  : Client.exe 0x40d980..0x40fc72 (Client only).
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (client/src/clientmgr.cpp) where 3.x has the same
//              function. Other names are ours.
//
//              The file ends with CMoArray<DBYTE>::Insert (Client
//              0x40fbb0), a COMDAT that StartShell makes (the inline
//              CPacket::WriteType). Client 0x40fc80 (the CClientShell
//              constructor) starts clientshell.cpp.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "servermgr.h"
#include "netmgr.h"
#include "packet.h"
#include "console.h"
#include "counter.h"
#include "filemgr.h"
#include "objectmgr.h"
#include "de_objects.h"
#include "de_world.h"
#include "shellbind.h"
#include "dhashtable.h"
#include "packetdefs.h"
#include "collision.h"
#include "ltmessage.h"
#include "clientshell_de.h"
#include "../d3d/renderstruct.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

	// The engine variables (the table at Client 0x482800; the owner
	// is not known). Names from the 3.x engine where it has them.
	extern int		g_ScreenWidth;				// Client 0x482778 "ScreenWidth"
	extern int		g_ScreenHeight;				// Client 0x48277c "ScreenHeight"
	extern int		g_CV_NumConsoleLines;		// Client 0x482780 "NumConsoleLines"
	extern int		g_bMusicEnable;				// Client 0x4827e8 "MusicEnable"
	extern int		g_bSoundEnable;				// Client 0x4827ec "SoundEnable"
	extern float	g_CV_FarZ;					// Client 0x482770 "FarZ"
	extern int		g_CV_ForceConsole;			// Client 0x48b1dc "ForceConsole"
	extern float	g_CV_MaxFPS;				// Client 0x48b1e8 "MaxFPS"
	extern int		g_CV_FullLightScale;		// Client 0x48b200 "FullLightScale"
	extern int		g_bNullRender;				// Client 0x48b21c "NullRender"
	extern int		g_ClientSleepMS;			// Client 0x48b23c "ClientSleepMS"
	extern int		g_bShowMemStats;			// Client 0x48b244 "ShowMemStats"
	extern int		g_CV_DebugNumSounds;		// Client 0x48b254 "DebugNumSounds"
	extern int		g_CV_ShowFrameRate;			// Client 0x48b268 "ShowFrameRate"

	// consolecommands.cpp. The 3.x model add and model direction add.
	extern DVector	g_ConsoleModelAdd;			// Client 0x48b1b8
	extern DVector	g_ConsoleModelDirAdd;		// Client 0x48b1a8

	// render.cpp. Client 0x48c0d8.
	extern RenderStruct g_RenderStruct;

	// client_ticks.cpp (the 3.x names).
	extern DDWORD	g_Ticks_Render_WorldModels;			// Client 0x48a64c
	extern DDWORD	g_Ticks_Render_Models;				// Client 0x48a650
	extern DDWORD	g_Ticks_Total;						// Client 0x48a654
	extern DDWORD	g_Ticks_Sound;						// Client 0x48a658
	extern DDWORD	g_Ticks_Lighting;					// Client 0x48a65c
	extern DDWORD	g_Ticks_Render_ParticleSystems;		// Client 0x48a664
	extern DDWORD	g_Ticks_Render_Sprites;				// Client 0x48a668
	extern DDWORD	g_Ticks_Render;						// Client 0x48a66c
	extern DDWORD	g_Ticks_Render_Objects;				// Client 0x48a674
	void	ctik_ResetCounters();								// Client 0x404840
	void	ctik_ShowTickStatus();								// Client 0x404880

	// The command line (dsys_interface.cpp; names ours). Client
	// 0x48cc60, 0x48cc64.
	extern int		g_nCommandLineArgs;
	extern char		**g_pCommandLineArgs;

	// The model reference type of objectmgr.cpp (name ours). Client
	// 0x484090 = {0x43ee10, 0}.

	// clientde_impl.cpp.
	ClientDE*	CreateClientDE(CClientMgr *pClientMgr);			// Client 0x404a70
	void		ci_TermSurfaces();								// Client 0x40ab80 (a jmp to 0x40d490)

	// c_unknown.cpp (cdecl; names ours).
	void		cm_SetupError(CClientMgr *pClientMgr, DRESULT theError, ...);	// Client 0x401da0
	DRESULT		c_ProcessError(CClientMgr *pClientMgr, DRESULT theError);	// Client 0x401dd0
	SharedTexture*	cm_GetSharedTexture(CClientMgr *pClientMgr, FileRef *pRef);	// Client 0x401fa0
	void		cm_FreeSharedTextures(CClientMgr *pClientMgr);			// Client 0x4020c0
	void		cm_AddToObjectMap(CClientMgr *pClientMgr, D_WORD objectID);	// Client 0x402380
	void		cm_ClearObjectMapEntry(CClientMgr *pClientMgr, D_WORD objectID);	// Client 0x402410
	LTObject*	cm_FindObject(CClientMgr *pClientMgr, D_WORD objectID);	// Client 0x402440
	void		cm_ScaleObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pScale);	// Client 0x4024a0
	void		cm_MoveObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pPos, BOOL bForce);	// Client 0x402690
	void		cm_RotateObject(CClientMgr *pClientMgr, LTObject *pObj, DRotation *pRotation);	// Client 0x402830
	void		cm_MoveAndRotateObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pPos, DRotation *pRotation);	// Client 0x402890


	// client_filemgr.cpp.
	void*		cfm_GetFileIdentifier(ClientFileMgr *pMgr, FileRef *pRef, int typeCode);	// Client 0x4044e0

	// de_memory.cpp.
	typedef void (*MemHandlerFn)(void *pUser);
	void		dm_AddMemoryHandler(MemHandlerFn fn, void *pUser);	// Client 0x41b7d0
	DDWORD		dm_GetBytesAllocated();							// Client 0x41b7b0
	DDWORD		dm_GetNumAllocations();							// Client 0x41b7c0

	// de_smacker.cpp (names ours).
	void		smk_Init();										// Client 0x41c500
	void		smk_Term();										// Client 0x41c540

	// consolecommands.cpp.
	void		c_InitConsoleCommands();						// Client 0x417000
	void		c_TermConsoleCommands();						// Client 0x417080
	void		c_CommandHandler(char *pCommand);				// Client 0x417090

	// dsys_interface.cpp (the 3.x names where it has them).
	DRESULT		dsi_InitClientShellDE(CClientMgr *pClientMgr);	// Client 0x420db0
	void		dsi_ClientSleep(DDWORD ms);						// Client 0x4210c0
	BOOL		dsi_IsInputEnabled();							// Client 0x4210d0
	D_WORD		dsi_NumKeyDowns();								// Client 0x4210e0
	DDWORD		dsi_GetKeyDown(DDWORD i);						// Client 0x421100
	void		dsi_ClearKeyDowns();							// Client 0x421130
	void		dsi_ClearKeyUps();								// Client 0x421140
	void		dsi_ClearKeyMessages();							// Client 0x421150
	void		dsi_SetConsoleUp(BOOL bUp);						// Client 0x4211d0
	int			dsi_IsClientActive();							// Client 0x4211e0
	void*		dsi_GetInstanceHandle();						// Client 0x421280
	void*		dsi_GetMainWindow();							// Client 0x421290

	// errorlog.cpp (names ours).
	void		cm_FreeErrorLog(CClientMgr *pClientMgr);		// Client 0x421e20
	void		InitErrorLog();									// Client 0x421f10
	void		CloseErrorLog();								// Client 0x421f60

	// memorywatch.cpp.
	void		mw_ResetWatches();								// Client 0x434100
	void		mw_ShowMemoryWatches();							// Client 0x434120

	// model.cpp (name ours). Client 0x4353b0.
	void		model_Free(void *pModel);

	// moveobject.cpp (names from 3.x).
	void		DetachObjectStanding(LTObject *pObj);			// Client 0x437590
	void		DetachObjectsStandingOn(LTObject *pObj);		// Client 0x4375e0
	void		InitialWorldModelRotate(LTObject *pObj);		// Client 0x4379f0

	// bindmgr.cpp. Client 0x401520.
	void		bm_UnbindModule(void *hModule);

	// musicdriver.cpp (the 3.x names). The return codes of
	// music_InitDriver.
	#define MUSICDRIVER_OK					0
	#define MUSICDRIVER_CANTLOADLIBRARY		1
	#define MUSICDRIVER_INVALIDDLL			2
	#define MUSICDRIVER_INVALIDOPTIONS		3
	int			music_InitDriver(char *pDriverDLL, void *pMusicMgr);	// Client 0x43bdb0
	void		music_TermDriver();								// Client 0x43be60

	// objectmgr.cpp.
	DRESULT		om_Init(ObjectMgr *pMgr, DBOOL bClient);		// Client 0x43f4d0
	DRESULT		om_Term(ObjectMgr *pMgr);						// Client 0x43f650
	DRESULT		om_CreateObject(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject **ppObject);	// Client 0x43f6d0
	DRESULT		om_DestroyObject(ObjectMgr *pMgr, LTObject *pObject);	// Client 0x43f920
	D_WORD		om_GetNextFrameCode(ObjectMgr *pMgr);			// Client 0x43fb90

	// render.cpp (the 3.x names where it has them).
	void		r_InitRenderStruct(DBOOL bFull);				// Client 0x442170
	DRESULT		r_InitRender(CClientMgr *pClientMgr, RMode *pMode);	// Client 0x442510
	void		r_TermRender(CClientMgr *pClientMgr, int bFull);	// Client 0x442910
	void		r_BindTexture(SharedTexture *pTexture);			// Client 0x442a40
	void		r_UnbindTexture(SharedTexture *pTexture);		// Client 0x442a60

	// setupobject.cpp. Client 0x455a40.
	struct InternalObjectSetup
	{
		FileRef				m_Filename;			// +0x00
		FileRef				m_SkinName;			// +0x0c
		ObjectCreateStruct	*m_pSetup;			// +0x18
	};
	DRESULT		so_ExtraInit(CClientMgr *pClientMgr, LTObject *pObject, InternalObjectSetup *pSetup, BOOL bLocalFromServer);

	// input.cpp (name ours). Client 0x42e190.
	DRESULT		in_CreateInputMgr(InputMgr **ppMgr);

	// The input manager (input.cpp): a table of functions (clientde_impl.cpp
	// has the whole table). The parts that this file uses.
	struct InputMgr
	{
		BOOL		(*Init)(InputMgr *pMgr, ConsoleState *pState);	// +0x00
		void		(*Term)(InputMgr *pMgr);						// +0x04
		void		*m_Unknown_0x08[5];								// +0x08
		DRESULT		(*ClearInput)();								// +0x1c
	};

	// cmoveabstract.cpp: the move abstraction of the client (the 3.x
	// name). Vtable Client 0x47b63c, 12 slots (Client 0x411a10 ..
	// 0x411ac0). CreateClientMgr expands the constructor.
	class CMoveAbstract : public MoveAbstract
	{
	public:
						CMoveAbstract(CClientMgr *pClientMgr)	{m_pClientMgr = pClientMgr;}

		virtual void			SetObjectChangeFlags(LTObject *pObj, DDWORD flags);
		virtual CollisionInfo*&	GetCollisionInfo();
		virtual void			DoTouchNotify(LTObject *pMain, LTObject *pTouching, DVector &stopVel, float force);
		virtual void			PutObjectInContainer(LTObject *pObj, LTObject *pContainer);
		virtual void			BreakContainerLinks(LTObject *pObj);
		virtual void			MoveAttachments(MoveState *pState);
		virtual BOOL			ShouldPushObject(MoveState *pState, LTObject *pPusher, LTObject *pPushee);
		virtual void			DoCrush(LTObject *pObject, LTObject *pCrusher);
		virtual void			CheckMaxPos(MoveState *pState, DVector *pPos);
		virtual DDWORD			IsServer();
		virtual BOOL			CanOptimizeObject(LTObject *pObject);
		virtual char*			GetObjectClassName(LTObject *pObject);

	public:

		CClientMgr		*m_pClientMgr;		// +0x04
	};

	// cmoveabstract.cpp: the CMsgObjectIO of the client (name ours).
	// 8 bytes, vtable Client 0x47b6a0, constructor Client 0x4114b0.
	class CClientObjectIO : public CMsgObjectIO
	{
	public:
						CClientObjectIO(CClientMgr *pClientMgr);

		virtual DRESULT	ReadObject(LMessageImpl *pMsg, HOBJECT &hObj);
		virtual DRESULT	WriteObject(LMessageImpl *pMsg, HOBJECT hObj);
		virtual DRESULT	WriteHStringArgList(LMessageImpl *pMsg, int messageCode, va_list *pList);
		virtual DRESULT	GetPosRef(CPosRef **ppRef);

	public:

		CClientMgr		*m_pClientMgr;		// +0x04
	};

	// sprite.cpp (name ours). Client 0x4603e0.
	void		spr_Destroy(void *pSprite);

	// stringmgr.cpp.
	typedef void (*StringWhineFn)(char *pString);
	void		str_ShowAllStringsAllocated(StringWhineFn fn, void *pUser);	// Client 0x460b70

	// timemgr.cpp. Client 0x464310.
	float		time_GetTime();

	// The demo manager (demomgr.cpp), 0x1c bytes at CClientMgr+0x109c.
	class CDemoMgr
	{
	public:
					CDemoMgr();						// Client 0x41cb40
					~CDemoMgr();					// Client 0x41cb60
		BOOL		IsConsoleUp();					// Client 0x41cb70
		DRESULT		StartRecording(char *pWorldName, char *pFilename);	// Client 0x41cbf0
		DRESULT		StartPlayback(char *pFilename, char *pWorldName, DDWORD maxWorldNameLen);	// Client 0x41ccd0
		void		Term();							// Client 0x41ce40
		DRESULT		ProcessInput(DDWORD *pChanged, DDWORD *pnChanged, DDWORD *pOn, DDWORD *pnOn,
						DBOOL bClear);				// Client 0x41ceb0
		DRESULT		Update();						// Client 0x41d1a0

		DDWORD		m_nFrames;			// +0x00
		float		m_TimeOffset;		// +0x04
		float		m_StartTime;		// +0x08
		CClientMgr	*m_pClientMgr;		// +0x0c
		DStream		*m_pStream;			// +0x10
		DStream		*m_pInputState;		// +0x14
		DDWORD		m_State;			// +0x18 0: no demo
	};

	// The sound manager (soundmgr.cpp; client/soundmgr.h has the whole
	// class), 0x644 bytes at CClientMgr+0x284. The parts that this file
	// uses.
	struct ClientFileIdent;
	class CSoundMgr
	{
	public:
					CSoundMgr();					// Client 0x45d000
					~CSoundMgr();					// Client 0x45d2e0
		void		Term(BOOL bRemoveSounds);		// Client 0x45dbd0
		void		Update();						// Client 0x45e9e0
		DRESULT		PlaySound(PlaySoundInfo *pPlaySoundInfo, ClientFileIdent *pFileIdent, DDWORD dwOffsetTime);	// Client 0x45f3a0
		DRESULT		PauseSounds();					// Client 0x45fb30
		DRESULT		ResumeSounds();					// Client 0x45fb80

		DBYTE		m_Unknown_0x000[0x120];
		DDWORD		m_bValid;				// +0x120
		DDWORD		m_bEnabled;				// +0x124 (soundmgr.h: m_bInited)
		DBYTE		m_Unknown_0x128[0x530 - 0x128];
		DDWORD		m_dwNumSoundInstances;	// +0x530
		DBYTE		m_Unknown_0x534[0x588 - 0x534];
		DBYTE		m_nNumSoundsHeard;		// +0x588
		DBYTE		m_Unknown_0x589[0x644 - 0x589];
	};

	// The music driver (musicdriver.cpp), 0x5c bytes at CClientMgr+0x8c8,
	// and the two flags after it. The parts that this file uses.
	struct MusicMgr
	{
		DBYTE		m_Unknown_0x00[0x48];
		void		(*Pause)(DDWORD flags);			// +0x48
		void		(*Resume)();					// +0x4c
		DBYTE		m_Unknown_0x50[0x5c - 0x50];
		DBYTE		m_bValid;						// +0x5c (CClientMgr+0x924)
		char		m_bEnabled;						// +0x5d (CClientMgr+0x925)
	};

	// shellnet.cpp: the 0x30-byte object at CClientMgr+0xcf4 (the sky
	// definition, SkyDef of basetypes_de.h, with a constructor). Client
	// 0x4577f0.
	class CSkyDef : public SkyDef
	{
	public:
					CSkyDef();
	};

	// The scene description of RenderStruct::RenderScene (renderstruct.h
	// +0x90). The layout is from cm_Render (Client 0x40f440); names
	// from the 3.x SceneDesc where it has them.
	struct SceneDesc
	{
		int			m_DrawMode;						// +0x00
		DDWORD		*m_pTicks_Render_Objects;		// +0x04
		DDWORD		*m_pTicks_Render_Models;		// +0x08
		DDWORD		*m_pTicks_Render_Sprites;		// +0x0c
		DDWORD		*m_pTicks_Render_WorldModels;	// +0x10
		DDWORD		*m_pTicks_Render_ParticleSystems;	// +0x14
		DDWORD		*m_pTicks_Lighting;				// +0x18
		DVector		m_ModelAdd;						// +0x1c
		DVector		m_ModelDirAdd;					// +0x28
		void		*m_pRenderContext;				// +0x34 the render context of the world
		DVector		m_GlobalLightDirAdd;			// +0x38 CClientMgr+0x26c (name ours)
		DVector		m_GlobalLightAdd;				// +0x44 CClientMgr+0x260
		DVector		m_GlobalLightScale;				// +0x50
		DVector		m_CameraLightAdd;				// +0x5c
		float		m_FrameTime;					// +0x68
		D_WORD		m_FrameCode;					// +0x6c
		D_WORD		m_Unknown_0x6e;
		SkyDef		m_SkyDef;						// +0x70
		LTObject	**m_pSkyObjects;				// +0xa0
		int			m_nSkyObjects;					// +0xa4
		DRect		m_Rect;							// +0xa8
		float		m_xFov;							// +0xb8
		float		m_yFov;							// +0xbc
		float		m_FarZ;							// +0xc0
		DVector		m_Pos;							// +0xc4
		DRotation	m_Rotation;						// +0xd0
		LTObject	**m_pObjectList;				// +0xe0
		int			m_ObjectListSize;				// +0xe4
		void		*m_ModelHookFn;					// +0xe8
		void		*m_ModelHookUser;				// +0xec
		LTObject	*m_SkyObjects[MAX_SKYOBJECTS];	// +0xf0
	};
	typedef char __check_SceneDesc[(sizeof(SceneDesc) == 0x168) ? 1 : -1];


// ------------------------------------------------------------------ //
// Definitions.
// ------------------------------------------------------------------ //

#define CMD_USERCOMMAND			1		// LTExtraCommandStruct::flags: a command of the game DLL

// The record of a server object ID (the 3.x object map). 8 bytes
// (Client 0x40f837).
struct ClientRecord
{
	DBYTE		m_bUsed;			// +0x00
	DBYTE		m_Unknown_0x01[3];
	LTObject	*m_pRecordData;		// +0x04
};

// The client file data of a model (setupobject.cpp's FileData).
struct ModelFileData
{
	void		*m_pModel;			// +0x00
};

// A reference from a file to a model (setupobject.cpp has it).
struct ModelRef;
struct ModelRefType
{
	DRESULT			(*m_Fn)(void *pUnknown, ModelRef *pRef);	// +0x00
	ModelRefType	*m_pNext;									// +0x04 (Client 0x481004 = 0x484090)
};

struct ModelRef
{
	ModelRefType	*m_pType;		// +0x00
	void			*m_pUser;		// +0x04 the ModelFileData
};

#define CM_SOUNDMGR(pMgr)		((CSoundMgr*)(pMgr)->m_SoundMgr)
#define CM_NETMGR(pMgr)			((CNetMgr*)(pMgr)->m_NetMgr)
#define CM_MUSICMGR(pMgr)		((MusicMgr*)(pMgr)->m_MusicDriver)
#define CM_DEMOMGR(pMgr)		((CDemoMgr*)(pMgr)->m_DemoMgr)
#define CM_OBJECTMGR(pMgr)		((ObjectMgr*)(pMgr)->m_ObjectMgr)
#define CM_FPSTRACKER(pMgr)		((CRateTracker*)(pMgr)->m_Render_0xd34)
#define CM_OBJECTMAP(pMgr)		((ClientRecord*)(pMgr)->m_Unknown_0xd2c)
#define CM_LIGHTADD(pMgr)		(*(DVector*)&(pMgr)->m_Unknown_0x260[0])	// +0x260
#define CM_LIGHTDIRADD(pMgr)	(*(DVector*)&(pMgr)->m_Unknown_0x260[3])	// +0x26c
#define CM_SKYOBJECTS(pMgr)		((D_WORD*)(pMgr)->m_Unknown_0xcb4)			// +0xcb4 the server IDs of the sky objects
#define CM_SURFACESPRITES(pMgr)	(*(SurfaceSprite**)&(pMgr)->m_Unknown_0xd50)	// +0xd50
#define WORLD_RENDERCONTEXT(pWorld)	(*(void**)&(pWorld)->m_Unknown_0xbc[0xc])	// +0xc8
#define SHELL_LASTWORLD(pShell)			((pShell)->m_Unknown_0x90)		// +0x90 (clientshell.cpp has the same names)
#define SHELL_CLIENTOBJECTID(pShell)	((pShell)->m_Unknown_0x8c)		// +0x8c
#define SHELL_WORLDOPENED(pShell)		((pShell)->m_Unknown_0xa0)		// +0xa0
#define SHELL_FRAMECLIENTOBJECT(pShell)	((pShell)->m_Unknown_0xac)		// +0xac
#define BSP_WORLDMODEL(pBsp)	((pBsp)->m_WorldModels[0])				// +0xd8

// A sprite of a world surface (clientshell.cpp has the same
// declaration). Only the link is used here.
struct SurfaceSprite
{
	void			*m_pSurface;		// +0x00
	SurfaceSprite	*m_pNext;			// +0x04
};


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

DRESULT cm_ModelRefFn(void *pUnknown, ModelRef *pRef);
void ClientStringWhine(char *pString);
void cm_FreeModelList(DLink *pListHead);
void cm_FreeSpriteList(DList *pList);
void cm_OnEnterServer(CClientMgr *pClientMgr);
void cm_OnExitServer(CClientMgr *pClientMgr, CClientShell *pShell);
void cm_RunCommandLine(CClientMgr *pClientMgr, DDWORD flags);
void cm_RunAutoConfig(CClientMgr *pClientMgr, char *pFilename, DDWORD flags);
void cm_SaveAutoConfig(CClientMgr *pClientMgr, char *pFilename);
void cm_RemoveObjectsInList(CClientMgr *pClientMgr, DList *pList, BOOL bServerOnly);
void cm_FreeSurfaceSprites(CClientMgr *pClientMgr);
void cm_OnLoadWorldProgress(CClientMgr *pClientMgr);
void cm_EmptyMemoryHandler(void *pUser);

// Client 0x481000. NOTE: retail has 0x484090 (the type of objectmgr.cpp)
// in m_pNext.
ModelRefType g_ModelRefType = {cm_ModelRefFn, DNULL};


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x40d980.
void _GetRModeFromConsoleVariables(RMode *pMode)
{
	LTCommandVar *pVar;

	memset(pMode, 0, sizeof(*pMode));
	pMode->m_Width = g_ScreenWidth;
	pMode->m_Height = g_ScreenHeight;
	pMode->m_BitDepth = 16;

	// The render DLL.
	pVar = cc_FindConsoleVar(&g_ClientConsoleState, "renderdll");
	if (pVar)
		strncpy(pMode->m_RenderDLL, pVar->pStringVal, sizeof(pMode->m_RenderDLL)-1);
	else
		strcpy(pMode->m_RenderDLL, "d3d.ren");

	// Use a specific card description if they want.
	pVar = cc_FindConsoleVar(&g_ClientConsoleState, "carddesc");
	if (pVar && pVar->pStringVal)
		strncpy(pMode->m_InternalName, pVar->pStringVal, sizeof(pMode->m_InternalName)-1);
}


// Draws the console over everything when ForceConsole is set (name
// ours). Client 0x40da40.
void cm_DrawForcedConsole(CClientMgr *pClientMgr)
{
	if (g_CV_ForceConsole && g_RenderStruct.m_Data3C)
	{
		con_Draw();
		g_RenderStruct.SwapBuffers();
	}
}


// Client 0x40da60.
DRESULT CClientMgr::Init(char **pResTrees, DDWORD nResTrees, char *pConfigFile)
{
	char cmd[50];
	TreeType treeTypes[MAX_RESTREES];
	int nTreesLoaded;
	DRESULT dResult;
	RMode defaultMode;

	r_InitRenderStruct(TRUE);
	mw_ResetWatches();
	SetGlobals();

	m_Unknown_0xfec = 10;
	m_Unknown_0x1010 = 1;
	m_Unknown_0x1014 = 0;

	// Init our ClientDE interface..
	m_pClientDE = CreateClientDE(this);

	// Setup some default data.
	m_Unknown_0xff0 = m_Unknown_0xff4 = m_Unknown_0xff8 = 0;
	memset(m_Commands, 0, sizeof(m_Commands));
	m_iCurInputSlot = 0;

	// Add files to the file manager.
	if (nResTrees > MAX_RESTREES)
		nResTrees = MAX_RESTREES;

	if (nResTrees == 0)
	{
		cm_SetupError(this, LT_NOGAMERESOURCES);
		c_ProcessError(this, LT_NOGAMERESOURCES | ERROR_SHUTDOWN);
		RETURN_ERROR(1, CClientMgr::Init, LT_NOGAMERESOURCES);
	}

	memcpy(m_ResTrees, pResTrees, sizeof(m_ResTrees));
	m_nResTrees = nResTrees;

	cfm_AddResourceTrees(m_hFileMgr, pResTrees, nResTrees, treeTypes, &nTreesLoaded);
	if (nTreesLoaded == 0)
	{
		cm_SetupError(this, DE_CANTLOADGAMERESOURCES, pResTrees[0]);
		c_ProcessError(this, DE_CANTLOADGAMERESOURCES);
		RETURN_ERROR(1, CClientMgr::Init, DE_CANTLOADGAMERESOURCES);
	}

	// Setup the ClientShellDE.
	dResult = dsi_InitClientShellDE(this);
	if (dResult != DE_OK)
	{
		c_ProcessError(this, dResult | ERROR_SHUTDOWN);
		return dResult;
	}

	c_InitConsoleCommands();
	con_InitBare();

	// Add the version console variable..
	sprintf(cmd, "Version %s", "27.1");
	cc_HandleCommand(&g_ClientConsoleState, cmd);

	// Initialize input.
	if (dsi_IsInputEnabled())
	{
		if (!m_InputMgr->Init(m_InputMgr, &g_ClientConsoleState))
		{
			c_ProcessError(this, DE_CANTINITIALIZEINPUT | ERROR_SHUTDOWN);
			RETURN_ERROR(1, CClientMgr::Init, DE_CANTINITIALIZEINPUT);
		}
	}

	// Run the config file with variables only.
	g_pConClientMgr = this;
	cm_RunAutoConfig(this, pConfigFile, CC_NOCOMMANDS);
	cm_RunCommandLine(this, CC_NOCOMMANDS);

	// Open up the error log.
	InitErrorLog();

	// Init some music stuff..
	m_Unknown_0x928 = (DDWORD)dsi_GetMainWindow();
	m_Unknown_0x92c = (DDWORD)dsi_GetInstanceHandle();

	smk_Init();

	if (g_bNullRender)
	{
		dsi_ConsolePrint("Warning: NullRender is ON.");
	}

	// Rerun the config stuff with commands only.
	cm_RunAutoConfig(this, pConfigFile, CC_NOVARS);
	cm_RunCommandLine(this, CC_NOVARS);
	m_bCanSaveConfigFile = TRUE;

	m_Unknown_0x48 = 0;

	// Tell the client shell that we are ready to rock!
	_GetRModeFromConsoleVariables(&defaultMode);
	dResult = m_pClientShell->OnEngineInitialized(m_pClientShell, &defaultMode, &CM_NETMGR(this)->m_Guid);

	return dResult;
}


// Client 0x40dd60.
void CClientMgr::TermClientShellDE()
{
	LTExtraCommandStruct *pCommand;
	DLink *pCur, *pNext;
	void *pCreateFn;
	DeleteClientShellFn pDeleteFn;

	// Clear rendering hooks.
	m_Unknown_0x1034 = 0;

	// Remove their console programs.
	pCur = g_ClientConsoleState.m_ExtraCommands.m_pNext;
	while (pCur && (pCur != &g_ClientConsoleState.m_ExtraCommands))
	{
		pNext = pCur->m_pNext;

		pCommand = (LTExtraCommandStruct*)pCur->m_pData;
		if (pCommand->flags & CMD_USERCOMMAND)
		{
			cc_RemoveCommand(&g_ClientConsoleState, pCommand);
		}

		pCur = pNext;
	}

	if (m_pClientShell)
	{
		shb_GetFunctions((ShellBinding*)m_hShellModule, &pCreateFn, (void**)&pDeleteFn);
		pDeleteFn(m_pClientShell);
		m_pClientShell = DNULL;
	}

	if (m_hShellModule)
	{
		shb_UnloadModule((ShellBinding*)m_hShellModule);
		m_hShellModule = DNULL;
	}

	if (m_hClientResourceModule)
	{
		bm_UnbindModule(m_hClientResourceModule);
		m_hClientResourceModule = DNULL;
	}
}


// Client 0x40de10.
void CClientMgr::OnEnterWorld(CClientShell *pShell)
{
	if (m_pClientShell)
		m_pClientShell->OnEnterWorld(m_pClientShell);
}


// Client 0x40de30.
void CClientMgr::OnExitWorld(CClientShell *pShell)
{
	if (m_pClientShell)
		m_pClientShell->OnExitWorld(m_pClientShell);
}


// Client 0x40de50. NEAR: in the inline CPacket::WriteType, eax and edx
// are swapped (register allocation, 6 instructions).
DRESULT CClientMgr::StartShell(StartGameRequest *pRequest)
{
	CClientShell *pShell;
	DRESULT dResult;
	char errorString[256];
	CBaseDriver *pDriver;
	char *pWorldName;
	char playbackWorldName[256];

	// Kill the old server connection if there is one.
	EndShell();

	pShell = new CClientShell;

	// Start a shell.
	pShell->m_StartType = pRequest->m_Type;
	pShell->Init(this);

	dsi_SetConsoleUp(FALSE);

	switch (pRequest->m_Type)
	{
		case STARTGAME_CLIENT:
		{
			// Use the first net driver..
			pDriver = CM_NETMGR(this)->m_pMainDriver;
			if (!pDriver)
			{
				RETURN_ERROR(1, StartGame, LT_NOTINITIALIZED);
			}

			// Try to actually connect...
			if (pRequest->m_flags & SG_LOBBY)
			{
				if (!pDriver->_v4c())
				{
					RETURN_ERROR(1, StartGame, DE_ERROR);
				}
			}
			else
			{
				if (!pRequest->m_pNetSession)
				{
					RETURN_ERROR_PARAM(1, StartGame, DE_INVALIDPARAMS, "Missing m_pNetSession");
				}

				dResult = pDriver->JoinSession(pRequest->m_pNetSession);
				if (dResult != DE_OK)
					return dResult;
			}

			// Setup the shell.
			dResult = pShell->SetDriver(pDriver);
			if (dResult != DE_OK)
				return dResult;
		}
		break;

		case STARTGAME_CLIENTTCP:
		{
			pDriver = CM_NETMGR(this)->GetDriver("internet");
			if (!pDriver)
			{
				RETURN_ERROR(1, StartGame, LT_NOTINITIALIZED);
			}

			// Connect to the given address.
			dResult = pDriver->ConnectTCP(pRequest->m_TCPAddress);
			if (dResult != DE_OK)
				return dResult;

			// Setup the shell.
			dResult = pShell->SetDriver(pDriver);
			if (dResult != DE_OK)
				return dResult;
		}
		break;

		default:
		{
			pDriver = DNULL;
			if (pRequest->m_Type == STARTGAME_HOST)
			{
				pDriver = CM_NETMGR(this)->m_pMainDriver;
				if (!pDriver)
				{
					RETURN_ERROR(1, StartGame, LT_NOTINITIALIZED);
				}

				if (pRequest->m_flags & SG_LOBBY)
				{
					if (pDriver->HostLobbyLaunchSession(&pRequest->m_HostInfo) != DE_OK)
					{
						RETURN_ERROR(1, StartGame, DE_ERROR);
					}
				}
				else
				{
					dResult = pDriver->HostSession(&pRequest->m_HostInfo);
					if (dResult != DE_OK)
						return dResult;
				}
			}

			// Record or play a demo.
			pWorldName = pRequest->m_WorldName;
			if (pRequest->m_RecordFilename[0] != 0)
			{
				dResult = CM_DEMOMGR(this)->StartRecording(pWorldName, pRequest->m_RecordFilename);
				if (dResult != DE_OK)
				{
					delete pShell;
					return dResult;
				}

				pWorldName[0] = 0;
			}
			else if (pRequest->m_PlaybackFilename[0] != 0)
			{
				dResult = CM_DEMOMGR(this)->StartPlayback(pRequest->m_PlaybackFilename, playbackWorldName, sizeof(playbackWorldName));
				if (dResult != DE_OK)
				{
					delete pShell;
					return dResult;
				}

				pWorldName[0] = 0;
			}

			// Setup the shell.
			dResult = pShell->StartupLocal(pRequest, pRequest->m_Type == STARTGAME_HOST, pDriver);
			if (dResult != DE_OK)
			{
				delete pShell;
				return dResult;
			}

			dResult = DE_OK;
			if (pWorldName[0] != 0)
			{
				dResult = pShell->m_pServerMgr->DoStartWorld(pWorldName, 3, m_CurTime);
			}

			if (dResult != DE_OK)
			{
				pShell->m_pServerMgr->GetErrorString(errorString, 256);
				cm_SetupError(this, DE_SERVERERROR, errorString);
				delete pShell;
				RETURN_ERROR_PARAM(1, CClientMgr::StartShell, DE_SERVERERROR, "error loading world");
			}

			// If they asked for a playdemo, fill in the world name.
			if (pRequest->m_PlaybackFilename[0] != 0)
			{
				strncpy(pWorldName, playbackWorldName, sizeof(pRequest->m_WorldName)-1);
				pRequest->m_WorldName[sizeof(pRequest->m_WorldName)-1] = 0;
			}
		}
		break;
	}

	// 'Enter' the server.
	m_pCurShell = pShell;
	cm_OnEnterServer(this);

	// Send the hello message.
	if (m_pCurShell)
	{
		CPacketRef cPacket = (CPacket*)packet_Get();

		cPacket->WriteType((D_WORD)pRequest->m_ClientDataLen);
		cPacket->WriteRaw(pRequest->m_pClientData, (D_WORD)pRequest->m_ClientDataLen);
		cPacket->m_Data.GetArray()[0] = CMSG_HELLO;
		CM_NETMGR(this)->SendPacket(cPacket, m_pCurShell->m_pServerConn, 0x80);
	}

	return DE_OK;
}


// Client 0x40e3d0.
void CClientMgr::EndShell()
{
	CM_DEMOMGR(this)->Term();

	if (m_pCurShell)
	{
		delete m_pCurShell;
		m_pCurShell = DNULL;
	}
}


// Client 0x40e400.
DRESULT CClientMgr::InitMusic(char *pMusicDLL)
{
	if (!g_bMusicEnable)
		RETURN_ERROR(1, CClientMgr::AppInitMusic, DE_ERROR);

	if (pMusicDLL)
		strncpy(m_MusicDLLName, pMusicDLL, sizeof(m_MusicDLLName)-1);
	else
		strncpy(m_MusicDLLName, "cdaudio.dll", sizeof(m_MusicDLLName)-1);
	m_MusicDLLName[sizeof(m_MusicDLLName)-1] = 0;

	// Initialize music...
	switch (music_InitDriver(m_MusicDLLName, m_MusicDriver))
	{
		case MUSICDRIVER_CANTLOADLIBRARY:
			cm_SetupError(this, DE_MISSINGMUSICDLL, m_MusicDLLName);
			RETURN_ERROR(1, CClientMgr::AppInitMusic, DE_MISSINGMUSICDLL);
			break;

		case MUSICDRIVER_INVALIDDLL:
			cm_SetupError(this, DE_INVALIDMUSICDLL, m_MusicDLLName);
			RETURN_ERROR(1, CClientMgr::AppInitMusic, DE_INVALIDMUSICDLL);
			break;

		case MUSICDRIVER_INVALIDOPTIONS:
			cm_SetupError(this, DE_UNABLETOINITMUSICDLL, m_MusicDLLName);
			RETURN_ERROR(1, CClientMgr::AppInitMusic, DE_UNABLETOINITMUSICDLL);
			break;
	}

	return DE_OK;
}


// Client 0x40e570.
void CClientMgr::AppTermMusic()
{
	music_TermDriver();
}


// Client 0x40e580.
BOOL CClientMgr::BindClientShellWorlds()
{
	if (m_pCurShell)
		m_pCurShell->BindWorlds();

	return TRUE;
}


// Client 0x40e5a0.
void CClientMgr::UnbindClientShellWorlds()
{
	if (m_pCurShell)
		m_pCurShell->UnbindWorlds();
}


// Client 0x40e5b0.
void CClientMgr::BindSharedTextures()
{
	DLink *pCur, *pListHead;

	// Read in the latest console variables..
	if (g_RenderStruct.m_Data3C && g_RenderStruct.ReadConsoleVariables)
		g_RenderStruct.ReadConsoleVariables();

	pListHead = &m_List_0xa50.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		r_BindTexture((SharedTexture*)pCur->m_pData);
		cm_OnLoadWorldProgress(this);
	}
}


// Client 0x40e600.
void CClientMgr::UnbindSharedTextures()
{
	DLink *pCur, *pListHead;

	pListHead = &m_List_0xa50.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		r_UnbindTexture((SharedTexture*)pCur->m_pData);
	}
}


// Client 0x40e630.
void CClientMgr::InitConsole()
{
	DRect rect;

	rect.left = 0;
	rect.top = 0;
	rect.right = g_RenderStruct.m_Data34;
	rect.bottom = g_RenderStruct.m_Data38 / 2;

	// Init the console.
	con_Term(FALSE);
	con_Init(&rect, c_CommandHandler, &g_RenderStruct);
}


// Client 0x40e680.
void CClientMgr::TermConsole()
{
	con_Term(FALSE);
}


// Client 0x40e690.
void CClientMgr::SetGlobals()
{
	g_pClientMgr = this;
	g_pConClientMgr = this;
}


// Waits at the end of a frame for the MaxFPS limit. Client 0x40e6a0.
void cm_HandleMaxFPS(DDWORD frameTicks)
{
	float minFrameTime, frameTime, startTime;
	DDWORD i;

	if (g_CV_MaxFPS != 0.0f)
	{
		if (g_CV_MaxFPS < 10.0f)
			g_CV_MaxFPS = 10.0f;
		else if (g_CV_MaxFPS > 200.0f)
			g_CV_MaxFPS = 200.0f;

		minFrameTime = 1.0f / g_CV_MaxFPS;
		frameTime = (float)frameTicks / (float)cnt_NumTicksPerSecond();
		if (frameTime < minFrameTime)
		{
			startTime = time_GetTime();
			frameTime = minFrameTime - frameTime;
			for (i=0; i < 500; i++)
			{
				if ((time_GetTime() - startTime) > frameTime)
					break;

				dsi_ClientSleep(1);
			}
		}
	}
}


// Client 0x40e790.
DRESULT CClientMgr::Update()
{
	Counter totalCounter;
	Counter cnt;
	DRESULT dResult;
	D_WORD i;
	DDWORD frameTicks;

	SetGlobals();

	ctik_ResetCounters();
	cnt_StartCounter(totalCounter);

	// Hack while there's a bug in Shogo..
	if (g_CV_FullLightScale)
	{
		VEC_SET(m_GlobalLightScale, 1, 1, 1);
	}

	// Update framerate (don't want to update it if the client's not active).
	if (dsi_IsClientActive())
	{
		CM_DEMOMGR(this)->Update();
	}

	// Sleep in between frames.. helpful for debugging so it doesn't hog
	// all the processor time.
	dsi_ClientSleep(g_ClientSleepMS);

	// Pause music if disabled...
	if (CM_MUSICMGR(this)->m_bValid)
	{
		if (g_bMusicEnable != CM_MUSICMGR(this)->m_bEnabled)
		{
			CM_MUSICMGR(this)->m_bEnabled = (char)g_bMusicEnable;
			if (!g_bMusicEnable)
				CM_MUSICMGR(this)->Pause(0);
			else
				CM_MUSICMGR(this)->Resume();
		}
	}

	// Pause sound if disabled...
	if (CM_SOUNDMGR(this)->m_bValid)
	{
		if (g_bSoundEnable != CM_SOUNDMGR(this)->m_bEnabled)
		{
			CM_SOUNDMGR(this)->m_bEnabled = g_bSoundEnable;
			if (!g_bSoundEnable)
				CM_SOUNDMGR(this)->PauseSounds();
			else
				CM_SOUNDMGR(this)->ResumeSounds();
		}
	}

	// Forward windows messages to the scripts.
	if (!CM_DEMOMGR(this)->IsConsoleUp())
	{
		ForwardMessagesToScript();
	}

	// Gather and send current input.
	if (dsi_IsClientActive())
	{
		ProcessAllInput(FALSE);
	}

	// Update client shells.
	if (m_pCurShell)
	{
		dResult = m_pCurShell->Update();
		if (dResult != DE_OK)
			return c_ProcessError(this, dResult);
	}
	else if (m_pClientShell)
	{
		// If we don't have any client shells right now, do a 'fake' update.
		m_pClientShell->PreUpdate(m_pClientShell);
		m_pClientShell->Update(m_pClientShell);
		UpdateObjects();
		m_pClientShell->PostUpdate(m_pClientShell);
	}

	// Update all sounds.
	cnt_StartCounter(cnt);
	UpdateAllSounds(m_FrameTime);
	g_Ticks_Sound += cnt_EndCounter(cnt);

	// Update the console if it's up.
	if (CM_DEMOMGR(this)->IsConsoleUp())
	{
		for (i=0; i < dsi_NumKeyDowns(); i++)
		{
			con_OnKeyPress((char)dsi_GetKeyDown(i));
		}

		dsi_ClearKeyDowns();
		dsi_ClearKeyUps();
	}

	if (g_CV_ShowFrameRate)
	{
		con_Printf(CONRGB(255,100,100), 0, "FPS: %.2f", CM_FPSTRACKER(this)->m_Total / CM_FPSTRACKER(this)->m_Time);
	}

	// Memory stats.
	if (g_bShowMemStats)
	{
		con_WhitePrintf("Memory allocated: %dk", dm_GetBytesAllocated() / 1000);
		con_WhitePrintf("Number of allocations: %d", dm_GetNumAllocations());
	}

	// Tick counts.
	frameTicks = cnt_EndCounter(totalCounter);
	g_Ticks_Total += frameTicks;
	ctik_ShowTickStatus();
	mw_ShowMemoryWatches();

	cm_DrawForcedConsole(this);
	cm_HandleMaxFPS(frameTicks);	// Lock framerate if they want.

	return DE_OK;
}


// Client 0x40ea20.
void CClientMgr::ProcessAllInput(BOOL bForceClear)
{
	DDWORD nCommandsOn, nChanges;
	DDWORD changes[MAX_CLIENT_COMMANDS];
	DDWORD commandsOn[MAX_CLIENT_COMMANDS];

	CM_DEMOMGR(this)->ProcessInput(changes, &nChanges, commandsOn, &nCommandsOn,
		bForceClear || CM_DEMOMGR(this)->IsConsoleUp());

	ForwardCommandChanges((int*)changes, nChanges);

	if (m_pCurShell && m_pCurShell->m_Unknown_0xa0)
	{
		SendUpdate(CM_NETMGR(this), m_pCurShell->m_pServerConn, (int*)commandsOn, nCommandsOn);
	}
}


// Client 0x40eac0.
DRESULT CClientMgr::ClearInput()
{
	if (CM_DEMOMGR(this)->m_State == 0)
	{
		ProcessAllInput(TRUE);
		dsi_ClearKeyDowns();
		dsi_ClearKeyUps();
		dsi_ClearKeyMessages();
		m_InputMgr->ClearInput();
	}

	return DE_OK;
}


// Client 0x40eaf0.
void CClientMgr::ShowDrawSurface(DDWORD flags)
{
	if (flags)
	{
		if (CM_DEMOMGR(this)->IsConsoleUp())
			con_Draw();
		else if (g_CV_NumConsoleLines > 0)
			con_DrawTextOnly(g_CV_NumConsoleLines);
	}

	if (g_RenderStruct.m_Data3C)
		g_RenderStruct.SwapBuffers();
}


// Client 0x40eb40.
DRESULT CClientMgr::PlaySound(PlaySoundInfo *pPlaySoundInfo, FileRef *pFile, float startOffsetTime)
{
	ClientFileIdent *pIdent;
	char *pFileName;

	if (!pPlaySoundInfo || !CM_SOUNDMGR(this)->m_bValid || !CM_SOUNDMGR(this)->m_bEnabled)
		return DE_ERROR;

	pIdent = (ClientFileIdent*)cfm_GetFileIdentifier(m_hFileMgr, pFile, 4);
	if (!pIdent)
	{
		pFileName = cfm_GetFilename(m_hFileMgr, pFile);
		if (g_DebugLevel >= 2)
		{
			dsi_ConsolePrint("Missing sound file %s", pFileName);
		}

		return DE_ERROR;
	}

	return CM_SOUNDMGR(this)->PlaySound(pPlaySoundInfo, pIdent, (DDWORD)(startOffsetTime * 1000.0f + 0.5f));
}


// Client 0x40ebe0.
void CClientMgr::UpdateAllSounds(float frameTime)
{
	if (!CM_SOUNDMGR(this)->m_bValid || !CM_SOUNDMGR(this)->m_bEnabled)
		return;

	CM_SOUNDMGR(this)->Update();

	if (g_CV_DebugNumSounds)
	{
		con_Printf(CONRGB(255,0,0), 0, "Sounds: playing:%d, heard:%d",
			CM_SOUNDMGR(this)->m_dwNumSoundInstances, CM_SOUNDMGR(this)->m_nNumSoundsHeard);
	}
}


// The constructor (inline in CreateClientMgr, Client 0x40ec5e).
inline CClientMgr::CClientMgr()
{
	((CNetMgr*)m_NetMgr)->CNetMgr::CNetMgr();
	((CSoundMgr*)m_SoundMgr)->CSoundMgr::CSoundMgr();
	sb_Init(&m_Bank_0xc94, 0x24, 0x20);
	((CSkyDef*)m_ShellNet_0xcf4)->CSkyDef::CSkyDef();
	((CRateTracker*)m_Render_0xd34)->CRateTracker::CRateTracker();
	((CDemoMgr*)m_DemoMgr)->CDemoMgr::CDemoMgr();
}


// Client 0x40ec40.
CClientMgr* CreateClientMgr()
{
	CClientMgr *pMgr;
	ObjectCreateStruct theStruct;

	pMgr = new CClientMgr;

	CM_DEMOMGR(pMgr)->m_pClientMgr = pMgr;
	pMgr->m_Unknown_0xd2c = DNULL;
	pMgr->m_Unknown_0xd30 = 0;
	pMgr->m_Unknown_0x130 = 0;
	dm_AddMemoryHandler(cm_EmptyMemoryHandler, pMgr);

	pMgr->m_Unknown_0x1040 = 1;
	pMgr->m_pCurShell = DNULL;
	pMgr->m_pClientShell = DNULL;
	pMgr->m_hShellModule = DNULL;
	pMgr->m_hClientResourceModule = DNULL;
	strcpy(pMgr->m_MusicDLLName, "cdaudio.dll");
	CM_MUSICMGR(pMgr)->m_bValid = FALSE;
	pMgr->m_Unknown_0xfe8 = 0;
	pMgr->m_bCanSaveConfigFile = FALSE;
	dl_TieOff(&pMgr->m_Sprites.m_Head);
	pMgr->m_Sprites.m_nElements = 0;
	dl_TieOff(&pMgr->m_Models);
	pMgr->m_Unknown_0xd50 = 0;
	VEC_SET(pMgr->m_GlobalLightScale, 1, 1, 1);
	VEC_SET(CM_LIGHTADD(pMgr), 0, 0, 0);
	VEC_SET(CM_LIGHTDIRADD(pMgr), 0, 0, 0);

	pMgr->m_hFileMgr = cfm_Init(pMgr);
	om_Init(CM_OBJECTMGR(pMgr), TRUE);

	memset(&theStruct, 0, sizeof(theStruct));
	VEC_SET(theStruct.m_Scale, 1, 1, 1);
	theStruct.m_Rotation.m_Spin = 1.0f;
	theStruct.m_ObjectType = OT_NORMAL;
	om_CreateObject(CM_OBJECTMGR(pMgr), &theStruct, (LTObject**)&pMgr->m_Unknown_0xd24);

	sb_Init2(&pMgr->m_Bank_0xc78, 10, 0x20, 0x20);
	sb_Term2(&pMgr->m_Bank_0xc94, 1);
	sb_Init2(&pMgr->m_Bank_0xc94, 0x24, 0x40, 0x40);

	dl_TieOff(&pMgr->m_List_0xa50.m_Head);
	pMgr->m_List_0xa50.m_nElements = 0;
	in_CreateInputMgr(&pMgr->m_InputMgr);
	CM_NETMGR(pMgr)->Init("Player");

	pMgr->m_Unknown_0x103c = 0;
	pMgr->m_Unknown_0xcf0 = 0;
	pMgr->m_Unknown_0xd28 = 0;
	pMgr->m_Unknown_0xd4c = 0;
	pMgr->m_LastTime = 0;
	pMgr->m_CurTime = 0;
	pMgr->m_iCurInputSlot = 0;
	pMgr->m_Unknown_0xfe4 = 0;
	pMgr->m_Unknown_0x1008 = 0;
	pMgr->m_Unknown_0x1010 = 0;
	pMgr->m_Unknown_0x1014 = 0;
	pMgr->m_Unknown_0x1034 = 0;
	pMgr->m_Unknown_0x1038 = 0;
	pMgr->m_nResTrees = 0;
	pMgr->m_Unknown_0x1018 = 0;
	memset(pMgr->m_Unknown_0x101c, 0, sizeof(pMgr->m_Unknown_0x101c));

	pMgr->m_pObjectIO = new CClientObjectIO(pMgr);
	if (!pMgr->m_pObjectIO)
	{
		delete pMgr;
		return DNULL;
	}

	pMgr->m_MoveAbstract = new CMoveAbstract(pMgr);
	return pMgr;
}


// Client 0x40efe0.
CClientMgr::~CClientMgr()
{
	int i;

	m_Unknown_0x1040 = 0;

	cm_FreeSurfaceSprites(this);

	if (m_pClientShell)
	{
		m_pClientShell->OnEngineTerm(m_pClientShell);
	}

	EndShell();
	TermClientShellDE();

	cm_SaveAutoConfig(this, "autoexec.cfg");

	m_InputMgr->Term(m_InputMgr);
	cm_FreeErrorLog(this);

	memset(m_Unknown_0xcb4, 0xff, sizeof(m_Unknown_0xcb4));

	CM_SOUNDMGR(this)->Term(TRUE);
	AppTermMusic();

	cm_FreeModelList(&m_Models);
	cm_FreeSpriteList(&m_Sprites);

	con_Term(TRUE);
	smk_Term();
	CM_NETMGR(this)->Term();
	r_TermRender(this, 2);
	cm_FreeSharedTextures(this);
	c_TermConsoleCommands();

	// Remove all the objects.
	for (i=0; i < NUM_OBJECTTYPES; i++)
	{
		cm_RemoveObjectsInList(this, &CM_OBJECTMGR(this)->m_ObjectLists[i], FALSE);
	}

	m_Unknown_0xd24 = 0;
	om_Term(CM_OBJECTMGR(this));

	if (m_Unknown_0xd2c)
	{
		dfree(m_Unknown_0xd2c);
		m_Unknown_0xd2c = DNULL;
	}
	m_Unknown_0xd30 = 0;

	sb_Term(&m_Bank_0xc78);
	ci_TermSurfaces();

	str_ShowAllStringsAllocated(ClientStringWhine, DNULL);

	if (m_hFileMgr)
	{
		cfm_Term(m_hFileMgr);
	}

	CloseErrorLog();

	if (m_pClientDE)
	{
		delete m_pClientDE;
		m_pClientDE = DNULL;
	}

	if (m_MoveAbstract)
	{
		delete m_MoveAbstract;
		m_MoveAbstract = DNULL;
	}

	if (m_pObjectIO)
	{
		delete m_pObjectIO;
		m_pObjectIO = DNULL;
	}

	// The member destructors (the members are byte arrays in
	// clientmgr.h).
	((CDemoMgr*)m_DemoMgr)->CDemoMgr::~CDemoMgr();
	sb_Term2(&m_Bank_0xc94, 1);
	((CSoundMgr*)m_SoundMgr)->CSoundMgr::~CSoundMgr();
	((CNetMgr*)m_NetMgr)->CNetMgr::~CNetMgr();
}


// The string manager calls it for each string that is not freed (name
// ours). Client 0x40f1a0.
void ClientStringWhine(char *pString)
{
	con_WhitePrintf("Unfreed string: %s", pString);
}


// Frees each model in the list (name ours). Client 0x40f1c0.
void cm_FreeModelList(DLink *pListHead)
{
	DLink *pCur, *pNext;

	pCur = pListHead->m_pNext;
	while (pCur != pListHead)
	{
		pNext = pCur->m_pNext;
		model_Free(pCur->m_pData);
		pCur = pNext;
	}

	dl_TieOff(pListHead);
}


// Frees each sprite in the list (name ours). Client 0x40f200.
void cm_FreeSpriteList(DList *pList)
{
	DLink *pCur, *pNext;

	pCur = pList->m_Head.m_pNext;
	while (pCur != &pList->m_Head)
	{
		pNext = pCur->m_pNext;
		spr_Destroy(pCur->m_pData);
		pCur = pNext;
	}

	dl_TieOff(&pList->m_Head);
	pList->m_nElements = 0;
}


// Client 0x40f240.
CPacket* CClientMgr::AllocPacket()
{
	CPacketRef cPacket = (CPacket*)packet_Get();

	cPacket->AddRef();
	cPacket->m_Msg.m_pObjectIO = m_pObjectIO;
	return cPacket;
}


// Client 0x40f290.
void CClientMgr::SetupPacketIO(CPacket *pPacket)
{
	pPacket->m_Msg.m_pObjectIO = m_pObjectIO;
}


// Called when the client connects to a server (name ours). Client
// 0x40f2a0.
void cm_OnEnterServer(CClientMgr *pClientMgr)
{
	cfm_OnConnect(pClientMgr->m_hFileMgr, pClientMgr->m_pCurShell->m_pServerConn);

	// Setup the console state that mirrors the server's.
	memset(&pClientMgr->m_ServerConsoleMirror, 0, sizeof(pClientMgr->m_ServerConsoleMirror));
	pClientMgr->m_ServerConsoleMirror.Alloc = dalloc;
	pClientMgr->m_ServerConsoleMirror.Free = dfree;
	cc_InitState(&pClientMgr->m_ServerConsoleMirror);

	pClientMgr->m_Unknown_0xfe4 = 0;
}


// Called when a client shell disconnects (name ours). Client 0x40f300.
void cm_OnExitServer(CClientMgr *pClientMgr, CClientShell *pShell)
{
	if (pShell == pClientMgr->m_pCurShell)
	{
		memset(pClientMgr->m_Unknown_0xcb4, 0xff, sizeof(pClientMgr->m_Unknown_0xcb4));
		cfm_OnDisconnect(pClientMgr->m_hFileMgr);
		cc_TermState(&pClientMgr->m_ServerConsoleMirror);
	}
}


// Runs the "+name value" pairs of the command line as console commands
// (name ours). Client 0x40f340.
void cm_RunCommandLine(CClientMgr *pClientMgr, DDWORD flags)
{
	int i;
	char tempStr[256];

	for (i=0; i < (g_nCommandLineArgs-1); i++)
	{
		if (g_pCommandLineArgs[i][0] == '+')
		{
			sprintf(tempStr, "\"%s\" \"%s\"", &g_pCommandLineArgs[i][1], g_pCommandLineArgs[i+1]);
			cc_HandleCommand2(&g_ClientConsoleState, tempStr, flags);
		}
	}
}


// Runs the config file (name ours). Client 0x40f3b0.
void cm_RunAutoConfig(CClientMgr *pClientMgr, char *pFilename, DDWORD flags)
{
	g_pConClientMgr = pClientMgr;
	cc_RunConfigFile(&g_ClientConsoleState, pFilename, flags, VARFLAG_SAVE);
}


// Saves the config file (name ours). Client 0x40f3e0.
void cm_SaveAutoConfig(CClientMgr *pClientMgr, char *pFilename)
{
	if (pClientMgr->m_bCanSaveConfigFile)
	{
		cc_SaveConfigFile(&g_ClientConsoleState, pFilename);
	}
}


// Starts the renderer with the mode of the console variables (name
// ours). Client 0x40f410.
DRESULT cm_StartRenderFromGlobals(CClientMgr *pClientMgr)
{
	RMode mode;

	_GetRModeFromConsoleVariables(&mode);
	return r_InitRender(pClientMgr, &mode);
}


// Draws the scene of a camera (name ours; ClientDE::RenderCamera and
// RenderObjects call it). Client 0x40f440.
// NEAR: the order of the stores at the end and the use of a stack
// temp in the sky object loop differ (scheduling).
BOOL cm_Render(CClientMgr *pClientMgr, LTObject *pCameraObj, int drawMode, LTObject **pObjects, int nObjects)
{
	CameraInstance *pCamera = (CameraInstance*)pCameraObj;
	Counter cTicks;
	SceneDesc sceneDesc;
	DDWORD i;
	LTObject *pObject;
	DDWORD screenWidth, screenHeight;

	if (!g_RenderStruct.m_Data3C || pClientMgr->m_Unknown_0x103c)
		return FALSE;

	sceneDesc.m_DrawMode = drawMode;
	screenWidth = g_RenderStruct.m_Data34;
	screenHeight = g_RenderStruct.m_Data38;

	if (pClientMgr->m_pCurShell && pClientMgr->m_pCurShell->m_pWorld)
		sceneDesc.m_pRenderContext = WORLD_RENDERCONTEXT(pClientMgr->m_pCurShell->m_pWorld);
	else
		sceneDesc.m_pRenderContext = DNULL;

	VEC_COPY(sceneDesc.m_Pos, pCamera->m_Pos);
	ROT_COPY(sceneDesc.m_Rotation, pCamera->m_Rotation);
	sceneDesc.m_xFov = pCamera->m_xFov;
	sceneDesc.m_yFov = pCamera->m_yFov;

	if (pCamera->m_bFullScreen)
	{
		sceneDesc.m_Rect.left = 0;
		sceneDesc.m_Rect.top = 0;
		sceneDesc.m_Rect.right = screenWidth;
		sceneDesc.m_Rect.bottom = screenHeight;
	}
	else
	{
		sceneDesc.m_Rect.left = pCamera->m_Left;
		sceneDesc.m_Rect.top = pCamera->m_Top;
		sceneDesc.m_Rect.right = pCamera->m_Right;
		sceneDesc.m_Rect.bottom = pCamera->m_Bottom;
	}

	sceneDesc.m_FarZ = g_CV_FarZ;

	VEC_COPY(sceneDesc.m_GlobalLightDirAdd, CM_LIGHTDIRADD(pClientMgr));
	VEC_COPY(sceneDesc.m_GlobalLightAdd, CM_LIGHTADD(pClientMgr));
	VEC_COPY(sceneDesc.m_GlobalLightScale, pClientMgr->m_GlobalLightScale);
	VEC_COPY(sceneDesc.m_CameraLightAdd, pCamera->m_LightAdd);
	VEC_COPY(sceneDesc.m_ModelAdd, g_ConsoleModelAdd);
	VEC_COPY(sceneDesc.m_ModelDirAdd, g_ConsoleModelDirAdd);
	sceneDesc.m_FrameTime = pClientMgr->m_FrameTime;

	sceneDesc.m_pTicks_Render_Objects = &g_Ticks_Render_Objects;
	sceneDesc.m_pTicks_Render_Models = &g_Ticks_Render_Models;
	sceneDesc.m_pTicks_Render_Sprites = &g_Ticks_Render_Sprites;
	sceneDesc.m_pTicks_Render_WorldModels = &g_Ticks_Render_WorldModels;
	sceneDesc.m_pTicks_Render_ParticleSystems = &g_Ticks_Render_ParticleSystems;
	sceneDesc.m_pTicks_Lighting = &g_Ticks_Lighting;

	sceneDesc.m_pObjectList = pObjects;
	sceneDesc.m_ObjectListSize = nObjects;

	sceneDesc.m_FrameCode = om_GetNextFrameCode(CM_OBJECTMGR(pClientMgr));
	sceneDesc.m_SkyDef = *(SkyDef*)pClientMgr->m_ShellNet_0xcf4;

	// Setup the sky objects.
	sceneDesc.m_pSkyObjects = sceneDesc.m_SkyObjects;
	sceneDesc.m_nSkyObjects = 0;
	for (i=0; i < MAX_SKYOBJECTS; i++)
	{
		pObject = cm_FindObject(pClientMgr, CM_SKYOBJECTS(pClientMgr)[i]);
		if (pObject)
		{
			sceneDesc.m_SkyObjects[sceneDesc.m_nSkyObjects++] = pObject;
		}
	}

	sceneDesc.m_ModelHookFn = (void*)pClientMgr->m_Unknown_0x1034;
	sceneDesc.m_ModelHookUser = (void*)pClientMgr->m_Unknown_0x1038;

	pClientMgr->m_Unknown_0x103c = TRUE;

	cnt_StartCounter(cTicks);
	g_RenderStruct.RenderScene(&sceneDesc);
	g_Ticks_Render += cnt_EndCounter(cTicks);

	pClientMgr->m_Unknown_0x103c = FALSE;
	CM_DEMOMGR(pClientMgr)->m_nFrames++;

	return TRUE;
}


// Binds the shared textures again (name ours). Client 0x40f780.
void cm_RebindTextures(CClientMgr *pClientMgr)
{
	pClientMgr->UnbindSharedTextures();
	pClientMgr->BindSharedTextures();
}


// Makes a client object and puts it into the world (name ours).
// Client 0x40f7a0.
DRESULT cm_AddObjectToClientWorld(CClientMgr *pClientMgr, D_WORD objectID, InternalObjectSetup *pSetup,
	LTObject **ppObject, BOOL bMove, BOOL bRotate)
{
	LTObject *pObject;
	DRESULT dResult;

	*ppObject = DNULL;

	dResult = om_CreateObject(CM_OBJECTMGR(pClientMgr), pSetup->m_pSetup, &pObject);
	if (dResult != DE_OK)
		return dResult;

	dResult = so_ExtraInit(pClientMgr, pObject, pSetup, FALSE);
	if (dResult != DE_OK)
	{
		om_DestroyObject(CM_OBJECTMGR(pClientMgr), pObject);
		return dResult;
	}

	// Set it in the object map.
	pObject->m_ObjectID = objectID;
	if (pObject->m_ObjectID != (D_WORD)-1)
	{
		cm_AddToObjectMap(pClientMgr, pObject->m_ObjectID);

		CM_OBJECTMAP(pClientMgr)[pObject->m_ObjectID].m_bUsed = TRUE;
		CM_OBJECTMAP(pClientMgr)[pObject->m_ObjectID].m_pRecordData = pObject;
	}

	if (bMove)
	{
		if (bRotate)
			cm_MoveAndRotateObject(pClientMgr, pObject, &pSetup->m_pSetup->m_Pos, &pSetup->m_pSetup->m_Rotation);
		else
			cm_MoveObject(pClientMgr, pObject, &pSetup->m_pSetup->m_Pos, TRUE);
	}
	else if (bRotate)
	{
		cm_RotateObject(pClientMgr, pObject, &pSetup->m_pSetup->m_Rotation);
	}

	if (*(DDWORD*)&pSetup->m_pSetup->m_Scale.x != 0x3f800000 ||
		*(DDWORD*)&pSetup->m_pSetup->m_Scale.y != 0x3f800000 ||
		*(DDWORD*)&pSetup->m_pSetup->m_Scale.z != 0x3f800000)
	{
		cm_ScaleObject(pClientMgr, pObject, &pSetup->m_pSetup->m_Scale);
	}

	pObject->m_Radius = g_ObjectTypeFns[pObject->m_ObjectType].m_GetRadiusFn(pObject);

	if (pObject->m_ObjectType == OT_WORLDMODEL || pObject->m_ObjectType == OT_CONTAINER)
	{
		BSP_WORLDMODEL(((WorldModelInstance*)pObject)->m_pWorldData->m_pOriginalBsp) = pObject;
		InitialWorldModelRotate(pObject);
	}

	*ppObject = pObject;
	return DE_OK;
}


// Removes a client object (name ours). Client 0x40f930.
DRESULT cm_RemoveObject(CClientMgr *pClientMgr, LTObject *pObject)
{
	DetachObjectStanding(pObject);
	DetachObjectsStandingOn(pObject);

	if (pObject->m_ObjectType == OT_WORLDMODEL || pObject->m_ObjectType == OT_CONTAINER)
	{
		BSP_WORLDMODEL(((WorldModelInstance*)pObject)->m_pWorldData->m_pOriginalBsp) = DNULL;
	}

	// Tell the client shell.
	if ((pObject->cd.m_ClientFlags & CF_NOTIFYREMOVE) && pClientMgr->m_pClientShell)
	{
		pClientMgr->m_pClientShell->OnObjectRemove(pClientMgr->m_pClientShell, pObject);
	}

	if (pObject->m_ObjectID != (D_WORD)-1)
	{
		cm_ClearObjectMapEntry(pClientMgr, pObject->m_ObjectID);
	}

	om_DestroyObject(CM_OBJECTMGR(pClientMgr), pObject);
	return DE_OK;
}


// Removes the objects of a list. With bServerOnly, it removes only the
// objects that have a server object ID (name ours). Client 0x40f9b0.
void cm_RemoveObjectsInList(CClientMgr *pClientMgr, DList *pList, BOOL bServerOnly)
{
	DLink *pCur, *pNext, *pListHead;
	LTObject *pObject;

	pListHead = &pList->m_Head;
	pCur = pListHead->m_pNext;
	while (pCur != pListHead)
	{
		pNext = pCur->m_pNext;

		pObject = (LTObject*)pCur->m_pData;
		if (!bServerOnly || pObject->m_ObjectID != (D_WORD)-1)
		{
			cm_RemoveObject(pClientMgr, pObject);
		}

		pCur = pNext;
	}
}


// Frees the sprites of the world surfaces (name ours). Client 0x40fa00.
void cm_FreeSurfaceSprites(CClientMgr *pClientMgr)
{
	SurfaceSprite *pCur, *pNext;

	pCur = CM_SURFACESPRITES(pClientMgr);
	while (pCur)
	{
		pNext = pCur->m_pNext;
		dfree(pCur);
		pCur = pNext;
	}

	CM_SURFACESPRITES(pClientMgr) = DNULL;
}


// The model of a file goes away: remove the client objects that use it
// (name ours; g_ModelRefType). Client 0x40fa40.
DRESULT cm_ModelRefFn(void *pUnknown, ModelRef *pRef)
{
	CClientMgr *pClientMgr;
	ModelFileData *pData;
	void *pModel;
	DLink *pCur, *pNext, *pListHead;
	ModelInstance *pInstance;

	pClientMgr = g_pClientMgr;

	pData = (ModelFileData*)pRef->m_pUser;
	if (pData && (pModel = pData->m_pModel))
	{
		pListHead = &CM_OBJECTMGR(pClientMgr)->m_ObjectLists[OT_MODEL].m_Head;
		pCur = pListHead->m_pNext;
		while (pCur != pListHead)
		{
			pNext = pCur->m_pNext;

			pInstance = (ModelInstance*)pCur->m_pData;
			if (pInstance->m_AnimTracker.m_pModel == pModel)
			{
				cm_RemoveObject(pClientMgr, pInstance);
			}

			pCur = pNext;
		}

		pData->m_pModel = DNULL;
	}

	return DE_OK;
}


// Sets the master palette (name ours). Client 0x40fab0.
void cm_SetMasterPalette(CClientMgr *pClientMgr, char *pFilename)
{
	FileRef ref;
	SharedTexture *pTexture;

	if (pFilename)
	{
		ref.m_FileType = FILE_ANYFILE;
		ref.m_pFilename = pFilename;
		pTexture = cm_GetSharedTexture(pClientMgr, &ref);
		if (pTexture)
		{
			if (pClientMgr->m_Unknown_0x1018 != (DDWORD)pTexture && g_RenderStruct.m_Data3C && g_RenderStruct.SetMasterTexture)
			{
				pClientMgr->UnbindSharedTextures();

				if ((DBOOL)g_RenderStruct.SetMasterTexture(pTexture))
				{
					pClientMgr->m_Unknown_0x1018 = (DDWORD)pTexture;
					pClientMgr->BindSharedTextures();
				}
				else
				{
					dsi_ConsolePrint("Unable to set master palette");
					pClientMgr->BindSharedTextures();
				}
			}
		}
		else
		{
			dsi_ConsolePrint("Can't find texture file '%s'", pFilename);
		}
	}
	else
	{
		pClientMgr->UnbindSharedTextures();

		if (g_RenderStruct.SetMasterTexture)
			g_RenderStruct.SetMasterTexture(DNULL);

		pClientMgr->BindSharedTextures();
		pClientMgr->m_Unknown_0x1018 = 0;
		dsi_ConsolePrint("Master palette cleared");
	}
}


// ------------------------------------------------------------------ //
// MOVE TO OTHER FILES: the empty functions that the linker folds. They
// are here only for the link (the stand-ins do not have them yet).
// ------------------------------------------------------------------ //

// Client 0x446920 (an empty function).
void cm_OnLoadWorldProgress(CClientMgr *pClientMgr)
{
}

// Client 0x402a70 (an empty function).
void cm_EmptyMemoryHandler(void *pUser)
{
}

// Client 0x446920 (an empty function; name from client.cpp's WinMain).
void cl_SetInstance(HINSTANCE hInstance)
{
}
