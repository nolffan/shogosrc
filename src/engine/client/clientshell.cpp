//------------------------------------------------------------------
//
//	FILE	  : clientshell.cpp
//
//	PURPOSE	  : CClientShell: the connection of the client to one
//              server. It starts a local server, updates the server
//              and the client shell DLL each frame, and loads and
//              unloads the world of the server.
//
//	CREATED	  : Client.exe 0x40ff30..0x4111e8 (Client only).
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (client/src/clientshell.cpp) where 3.x has the same
//              function. Other names are ours.
//
//              The file starts at the constructor (Client 0x40fc80).
//              The scalar deleting destructor of CServerMgr (Client
//              0x4101d0, from the inline destructor of servermgr.h)
//              and CMoArray<..>::Init (Client 0x411160, from the inline
//              constructor of CServerMgr) are COMDATs of this object:
//              CreateServerMgr makes them. Client 0x4111f0
//              (ClipPolyIntoBox) is collision.cpp code.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "servermgr.h"
#include "netmgr.h"
#include "packet.h"
#include "packetdefs.h"
#include "console.h"
#include "counter.h"
#include "filemgr.h"
#include "huffman.h"
#include "objectmgr.h"
#include "de_objects.h"
#include "de_world.h"
#include "dhashtable.h"
#include "clientshell_de.h"
#include "render.h"
#include "sprite.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

	// client_ticks.cpp (the 3.x names).
	extern DDWORD g_Ticks_NetUpdate;		// Client 0x48a648
	extern DDWORD g_Ticks_ServerUpdate;		// Client 0x48a660
	extern DDWORD g_Ticks_ClientShell;		// Client 0x48a670

	// The console variable UpdateServer (consolecommands.cpp has the
	// same declaration). Client 0x48276c.
	extern int g_bUpdateServer;

	// The console variable MasterPaletteMode (the 3.x name). Client
	// 0x482760.
	extern int g_CV_MasterPaletteMode;


	// render.cpp. Client 0x48c0d8.
	extern RenderStruct g_RenderStruct;

	// de_memory.cpp. Client 0x41b880.
	void*		dalloc_z(unsigned long size);

	// dsys_interface.cpp (the 3.x name). Client 0x4211e0.
	int			dsi_IsClientActive();

	// c_util.cpp: clientmgr.h.

	// clientmgr.cpp (names ours). Client 0x40f9b0, 0x40fa00, 0x40fab0.
	void		cm_RemoveObjectsInList(CClientMgr *pClientMgr, DList *pList, BOOL bServerOnly);
	void		cm_FreeSurfaceSprites(CClientMgr *pClientMgr);
	void		cm_SetMasterPalette(CClientMgr *pClientMgr, char *pFilename);

	// render.cpp (names ours). Client 0x441280, 0x441590, 0x442b00.
	void		pd_InitialServerUpdate(CClientShell *pShell, float gameTime);
	void		pd_Update(CClientShell *pShell);
	void		cm_TagAndFreeSprites(CClientMgr *pClientMgr);

	// de_mainworld.cpp. Client 0x418980, 0x41af70, 0x41b0c0, 0x41b2b0,
	// 0x41b600.
	struct SurfaceEffect;
	struct WorldLoadInfo
	{
		DStream			*m_pStream;			// +0x00
		SurfaceEffect	*m_pSurfaceEffects;	// +0x04
		void			(*m_LoadCallback)(void *pUser);	// +0x08
		void			*m_pLoadCallbackUser;	// +0x0c
		MainWorld		**m_ppWorld;		// +0x10
	};
	// w_LoadWorld, w_DeleteWorld, w_LoadLightMaps, w_FreeLightMaps,
	// w_SetupPolyTexCoords: de_world.h.

	// de_objects.cpp. Client 0x41bdd0, 0x41bec0.
	struct ObjectTreeNode;

	// moveobject.cpp (the 3.x names). Client 0x437590, 0x4375e0.
	void		DetachObjectStanding(LTObject *pObj);
	void		DetachObjectsStandingOn(LTObject *pObj);

	// client_filemgr.cpp (names ours). Client 0x4044e0, 0x404700.
	void*		cfm_GetFileIdentifier(ClientFileMgr *pMgr, FileRef *pRef, int typeCode);
	DStream*	cfm_OpenFile(ClientFileMgr *pMgr, FileRef *pFileRef);

	// spr_Load, spr_InitTracker: sprite.h.

	// s_concommand.cpp: an empty function (Client 0x446920). The
	// linker folds the empty functions into one; this one has the
	// client manager as its argument (name ours).
	void		cm_OnLoadWorldProgress(CClientMgr *pClientMgr);
	void		cm_OnExitServer(CClientMgr *pClientMgr, CClientShell *pShell);	// Client 0x40f300 (clientmgr.cpp)

	// The model of a model file (model.cpp). Only the fields that this
	// file uses.
	class Model
	{
	public:
		DBYTE		m_Unknown_0x0[0x34];	// +0x00
		DLink		m_Refs;					// +0x34 the ModelRefs (Client 0x410fee)
		DDWORD		m_Unknown_0x40;			// +0x40 the low word is the file ID (Client 0x410f7b)
		DDWORD		m_Flags;				// +0x44 MODELFLAG_ (Client 0x411091)
	};

	// The model is in use (servermgr.cpp uses the same bit; name ours).
	#define MODELFLAG_CACHED	1

	// A reference from the file data of a model to the model
	// (setupobject.cpp has the same declarations). 0x14 bytes: the
	// bank is at Client 0x48bee8.
	struct ModelRef;
	struct ModelRefType
	{
		DRESULT		(*m_Fn)(void *pUnknown, ModelRef *pRef);	// Client 0x40fa40 (clientmgr.cpp)
	};

	struct ModelRef
	{
		ModelRef(ModelRefType *pType, void *pUser)
		{
			m_pType = pType;
			m_pUser = pUser;
		}

		ModelRefType	*m_pType;			// +0x00
		void			*m_pUser;			// +0x04 the FileData
		DLink			m_Link;				// +0x08 m_pData = this
	};

	extern StructBank	g_ModelRefBank;		// Client 0x48bee8
	extern ModelRefType	g_ModelRefType;		// Client 0x481000 (= {0x40fa40})

	// The allocation from a struct bank (as in setupobject.cpp).
	inline void* operator new(size_t size, StructBank *pBank)
	{
		return sb_Allocate(pBank);
	}


// ------------------------------------------------------------------ //
// Definitions.
// ------------------------------------------------------------------ //

// The fields of the headers that are not named yet (the retail code
// proves them).
#define SHELL_WORLDS(pShell)		((DList*)&(pShell)->m_Unknown_0x14)		// +0x14 (Client 0x4109bd)
#define SHELL_SERVERPERIODTRACK(pShell)	(*(float*)&(pShell)->m_Unknown_0x30[0])	// +0x30 (Client 0x41073b)
#define SHELL_SERVERPERIOD(pShell)	(*(float*)&(pShell)->m_Unknown_0x30[1])	// +0x34 (Client 0x410734)
#define SHELL_LASTWORLD(pShell)		((pShell)->m_Unknown_0x90)				// +0x90 (Client 0x4107ec)
#define SHELL_WORLDOPENED(pShell)	((pShell)->m_Unknown_0xa0)				// +0xa0 (Client 0x410d0a)
#define SHELL_CLIENTOBJECTID(pShell)	((pShell)->m_Unknown_0x8c)			// +0x8c (Client 0x410f39)
#define SHELL_FRAMECLIENTOBJECT(pShell)	((pShell)->m_Unknown_0xac)			// +0xac (Client 0x4104cd)

// MainWorld (de_world.h m_Unknown_0x8c, m_Unknown_0xbc).
#define WORLD_EFFECTS(pWorld)		(*(SurfaceEffectInst**)&(pWorld)->m_Unknown_0x0)	// +0x00 (Client 0x41050f)
#define WORLD_FLAGS(pWorld)			(*(DDWORD*)&(pWorld)->m_Unknown_0x8c[0xc])	// +0x98 (Client 0x410dca)
#define WORLD_STREAM(pWorld)		(*(DStream**)&(pWorld)->m_Unknown_0x8c[0x10])	// +0x9c (Client 0x410976)
#define WORLD_LINK(pWorld)			((DLink*)&(pWorld)->m_Unknown_0xbc[0])		// +0xbc (Client 0x4109a2)
#define WORLD_RENDERCONTEXT(pWorld)	(*(void**)&(pWorld)->m_Unknown_0xbc[0xc])	// +0xc8 (Client 0x410e5a)

// WorldBsp, Surface, WorldPoly.
#define BSP_WORLDMODEL(pBsp)		((pBsp)->m_WorldModels[0])				// +0xd8 (Client 0x41098f)
#define SURF_TEXTURE(pSurf)			(*(SharedTexture**)&(pSurf)->m_Unknown_0x48)	// +0x48 (Client 0x410c0f)
#define SURF_TEXTUREINDEX(pSurf)	((pSurf)->m_Unknown_0x56)				// +0x56 (Client 0x410b96)
#define SURF_FIRSTPOLY(pSurf)		(*(D_WORD*)&(pSurf)->m_Unknown_0x58[0])	// +0x58 (Client 0x41052f)
#define POLY_NEXTINSURFACE(pPoly)	(*(D_WORD*)&(pPoly)->m_Unknown_0x14[0x24])	// +0x38 (Client 0x41054c)

// FileRef::m_FileID is a word (Client 0x4107bb: a 16-bit store).
#define REF_FILEID(ref)				(*(D_WORD*)&(ref).m_FileID)

// The client manager's members that the header has as bytes.
#define CLIENT_NETMGR(pClientMgr)	((CNetMgr*)(pClientMgr)->m_NetMgr)
#define CLIENT_OBJECTMGR(pClientMgr)	((ObjectMgr*)(pClientMgr)->m_ObjectMgr)
#define CLIENT_SURFACESPRITES(pClientMgr)	(*(SurfaceSprite**)&(pClientMgr)->m_Unknown_0xd50)	// +0xd50 (Client 0x410bcb)
#define CLIENT_WORLDMODELID(pClientMgr)	((pClientMgr)->m_Unknown_0xd24)		// +0xd24 (Client 0x410989)
#define CLIENT_SURFACEEFFECTS(pClientMgr)	((SurfaceEffect*)(pClientMgr)->m_Unknown_0xd28)	// +0xd28 (Client 0x41093f)

// The surface flag of a surface with an animated sprite as its
// texture (Client 0x410ba4).
#define SURF_SPRITEANIMATE		0x4000

// The update flag of the server when the client window is not active
// (the 3.x name).
#define UPDATEFLAG_NONACTIVE	1
#ifdef LITHTECH_MODERN

// engine_vars.cpp. M-23 (docs/MODERN.md).
extern long g_CV_FastForward;
#endif

// The world file of a world (the TYPECODE_ of 3.x).
#define TYPECODE_WORLD			0


// One surface of the world that has an effect (de_mainworld.cpp has
// the same structure; name ours). 0x14 bytes.
struct SurfaceEffectInst
{
	WorldBsp			*m_pWorldBsp;		// +0x00
	Surface				*m_pSurface;		// +0x04
	void				*m_pData;			// +0x08
	struct SurfaceEffect	*m_pEffect;		// +0x0c
	SurfaceEffectInst	*m_pNext;			// +0x10
};

// A surface effect that the client shell adds (de_mainworld.cpp has
// the same structure).
struct SurfaceEffect
{
	void*			(*InitEffect)(void *pSurfaceData, int argc, char **argv);	// +0x00
	int				(*UpdateEffect)(void *pSurfaceData, void *pData);			// +0x04
	void			(*TermEffect)(void *pData);									// +0x08
	SurfaceEffect	*m_pNext;			// +0x0c
	char			m_Name[1];			// +0x10
};

// A surface with an animated sprite (name ours). 0x20 bytes (Client
// 0x410bc4 dalloc_z). CClientMgr+0xd50 is the list.
struct SurfaceSprite
{
	Surface			*m_pSurface;		// +0x00
	SurfaceSprite	*m_pNext;			// +0x04
	Sprite			*m_pSprite;			// +0x08
	DDWORD			m_Tracker[2];		// +0x0c the sprite tracker (spritecontrolimpl.cpp)
	SharedTexture	**m_pCurFrame;		// +0x14 the tracker's frame: its first dword is the texture
	DDWORD			m_Unknown_0x18[2];	// +0x18
};

// The parameter of RenderStruct::CreateContext (name ours).
struct RenderContextInit
{
	MainWorld		*m_pWorld;			// +0x00
};

// The color of the messages of the shell. Client 0x481284.
CONCOLOR g_ShellMsgColor = CONRGB(0, 255, 0);

// The current client shell (clientshell.h). Client 0x48a8a0.
CClientShell	*g_pCurClientShell;

// The main world of the local server (clientshell.h). Client 0x48a89c:
// by the .bss order in this object or in clientmgr.cpp.
MainWorld		*g_pServerMainWorld;


// ------------------------------------------------------------------ //
// Static functions..
// ------------------------------------------------------------------ //

static void cs_UpdateSurfaceEffects(CClientShell *pShell);
static void cs_LoadWorldCallback(void *pUser);
static void cs_SetupMasterPalette(CClientShell *pShell, MainWorld *pWorld);
static void cs_SetPolyTexturePointers(CClientMgr *pClientMgr, MainWorld *pWorld);
static void cs_SetBspTexturePointers(CClientMgr *pClientMgr, WorldBsp *pBsp);
static void AddAllObjectsToBSP(CClientShell *pShell, DList *pList);
static void RemoveAllObjectsFromWorldTree(CClientShell *pShell, DList *pList);


// ------------------------------------------------------------------ //
// CClientShell.
// ------------------------------------------------------------------ //

// Client 0x40fc80.
CClientShell::CClientShell()
{
	DDWORD i;

	m_ClientID = (D_WORD)-1;
	SHELL_CLIENTOBJECTID(this) = (D_WORD)-1;
	SHELL_LASTWORLD(this) = 0;
	SHELL_WORLDOPENED(this) = FALSE;
	m_FrameTime = 0.0f;
	m_LastGameTime = 0.0f;
	m_GameTime = 0.0f;
	m_Unknown_0x98 = 0;
	m_pWorld = DNULL;
	m_pServerConn = DNULL;
	m_pDriver = DNULL;
	m_Unknown_0xa4 = 0;
	m_pServerMgr = DNULL;
	dl_TieOff((DLink*)&m_List_0x64);
	dl_TieOff((DLink*)&m_List_0x70);
	dl_TieOff(&m_List_0x18);
	m_Unknown_0x14 = 0;
	SHELL_FRAMECLIENTOBJECT(this) = 0;

	for (i=0; i < 16; i++)
	{
		m_Unknown_0x04[i] = (DBYTE)(((float)i * 255.0f) * (1.0f / 15.0f));
	}

	for (i=0; i < 2; i++)
	{
		m_Unknown_0x54[i] = DNULL;
		m_Unknown_0x5c[i] = DNULL;
	}
}


// Client 0x40fd60.
CClientShell::~CClientShell()
{
	Term();
}


// Client 0x40fda0.
int CClientShell::Init(CClientMgr *pClientMgr)
{
	m_pClientMgr = pClientMgr;
	InitShellNetHandlers();
	CLIENT_NETMGR(m_pClientMgr)->m_pHandler = this;
	g_pCurClientShell = this;
	m_hTable_0xb0 = hs_CreateHashTable(100, HASH_2BYTENUMBER);
	return TRUE;
}


// Client 0x40fde0.
void CClientShell::Term()
{
	HHashIterator *pIterator;
	HHashElement *hElement;
	DDWORD i;

	cm_OnExitServer(m_pClientMgr, this);

	// Tell the server we are going away.
	if (CLIENT_NETMGR(m_pClientMgr)->m_Connections.GetSize() > 0)
	{
		SendGoodbye();
	}

	CLIENT_NETMGR(m_pClientMgr)->Disconnect(m_pServerConn, 0);
	m_pServerConn = DNULL;
	CLIENT_NETMGR(m_pClientMgr)->m_pHandler = DNULL;

	if (m_pServerMgr)
	{
		delete m_pServerMgr;
		m_pServerMgr = DNULL;
	}

	RemoveAllObjects();
	NotifyWorldClosing();
	CloseWorlds();

	m_pDriver = DNULL;
	SHELL_CLIENTOBJECTID(this) = (D_WORD)-1;
	SHELL_FRAMECLIENTOBJECT(this) = 0;

	// Free the records of the hash table.
	pIterator = hs_GetFirstElement(m_hTable_0xb0);
	while (pIterator)
	{
		hElement = hs_GetNextElement(pIterator);
		if (hElement)
		{
			sb_Free(&m_pClientMgr->m_Bank_0xc78, hs_GetElementUserData(hElement));
		}
	}
	hs_DestroyHashTable(m_hTable_0xb0);

	// Free the compression tables.
	for (i=0; i < 2; i++)
	{
		if (m_Unknown_0x54[i])
		{
			((DStream*)m_Unknown_0x54[i])->Release();
			m_Unknown_0x54[i] = DNULL;
		}

		if (m_Unknown_0x5c[i])
		{
			delete (CCompressTable*)m_Unknown_0x5c[i];
			m_Unknown_0x5c[i] = DNULL;
		}
	}

	g_pCurClientShell = DNULL;
}


// Client 0x40ff20.
DRESULT CClientShell::SetDriver(void *pDriver)
{
	m_pDriver = pDriver;
	return DE_OK;
}



// Client 0x40ff30.
DRESULT CClientShell::StartupLocal(void *pRequestParam, int bHost, void *pServerDriver)
{
	StartGameRequest *pRequest;
	DRESULT dResult;
	CBaseDriver *pServerLocalDriver;
	char errorString[256];

	pRequest = (StartGameRequest*)pRequestParam;

	// Make a server manager.
	if ((dResult = CreateServerMgr()) != DE_OK)
		return dResult;

	// Give it the game info data.
	if (pRequest->m_pGameInfo && pRequest->m_GameInfoLen > 0)
	{
		m_pServerMgr->SetGameInfo(pRequest->m_pGameInfo, pRequest->m_GameInfoLen);
	}

	// Add the resources to it and listen locally. (Only the goto
	// gives the retail block order: the error block before the rest.)
	if (!m_pServerMgr->AddResources(m_pClientMgr->m_ResTrees, m_pClientMgr->m_nResTrees))
		goto Error;
	if (!m_pServerMgr->Listen("local", "Metaltek Session"))
	{
Error:
		m_pServerMgr->GetErrorString(errorString, 256);
		RETURN_ERROR_PARAM(1, CClientShell::StartupLocal, DE_SERVERERROR, errorString);
	}

	m_bLocal = TRUE;

	// Give the server the driver that we have.
	if (pServerDriver)
	{
		m_pServerMgr->TransferNetDriver((CBaseDriver*)pServerDriver);
	}

	// Connect locally.
	con_PrintString(g_ShellMsgColor, 1, "Connecting locally");
	m_pDriver = CLIENT_NETMGR(m_pClientMgr)->AddDriver("local");

	pServerLocalDriver = m_pServerMgr->GetLocalDriver();
	((CBaseDriver*)m_pDriver)->ConnectLocal(pServerLocalDriver);

	// The new connection comes in at the next update.
	CLIENT_NETMGR(m_pClientMgr)->Update("Client: ", m_pClientMgr->m_CurTime, TRUE);

	return DE_OK;
}


// Client 0x410080.
// The inline GetGuid (the 3.x GetAppGuid) uses the inline budget, so
// MotionInfo::SetForce and CMoArray<LTRecord>::Init of the inline
// CServerMgr constructor stay out of line (Client 0x40ef50, 0x411160)
// as in retail.
DRESULT CClientShell::CreateServerMgr()
{
	m_pServerMgr = new CServerMgr;
	if (!m_pServerMgr || !m_pServerMgr->Init())
	{
		delete m_pServerMgr;
		m_pServerMgr = DNULL;

		RETURN_ERROR(1, CClientShell::CreateServerMgr, DE_CANTCREATESERVER);
	}

	if (m_pClientMgr)
		m_pServerMgr->m_NetMgr.SetGuid(CLIENT_NETMGR(m_pClientMgr)->GetGuid());

	return DE_OK;
}


// Client 0x4102a0.
DRESULT CClientShell::Update()
{
	Counter cServerCounter, cNetCounter, cClientShellCounter;
	char errorString[256];
	long updateFlags;
	LTCommandVar *pVar;
	LTObject *pClientObject;
	DRESULT dResult;
	ClientShellDE *pClientShell;

	pClientShell = m_pClientMgr->m_pClientShell;

	CLIENT_NETMGR(m_pClientMgr)->Update("Client: ", m_pClientMgr->m_CurTime, TRUE);

	// Update the local server.
	cnt_StartCounter(cServerCounter);
	if (m_pServerMgr && g_bUpdateServer)
	{
		updateFlags = 0;
		if (!dsi_IsClientActive())
		{
			// The console variable 'alwaysfocused' overrides this.
			pVar = cc_FindConsoleVar(&g_ClientConsoleState, "alwaysfocused");
			if (!pVar || pVar->floatVal != 1.0f)
			{
				updateFlags = UPDATEFLAG_NONACTIVE;
			}
		}

		if (!m_pServerMgr->Update(updateFlags, m_pClientMgr->m_CurTime))
		{
			m_pServerMgr->GetErrorString(errorString, 256);
			cm_SetupError(m_pClientMgr, DE_SERVERERROR, errorString);
			RETURN_ERROR_PARAM(1, CClientShell::Update, DE_SERVERERROR|ERROR_DISCONNECT, errorString);
		}
#ifdef LITHTECH_MODERN

		// M-23 (docs/MODERN.md): the extra ticks of a cutscene that the
		// player skips. They are for one frame only.
		long nFastTicks = g_CV_FastForward;
		g_CV_FastForward = 0;
		if (nFastTicks > FASTFORWARD_MAXTICKS)
			nFastTicks = FASTFORWARD_MAXTICKS;

		for (; nFastTicks > 0 && updateFlags == 0; nFastTicks--)
		{
			if (!m_pServerMgr->Update(UPDATEFLAG_FASTFORWARD, m_pClientMgr->m_CurTime))
			{
				m_pServerMgr->GetErrorString(errorString, 256);
				cm_SetupError(m_pClientMgr, DE_SERVERERROR, errorString);
				RETURN_ERROR_PARAM(1, CClientShell::Update, DE_SERVERERROR|ERROR_DISCONNECT, errorString);
			}
		}
#endif
	}
	g_Ticks_ServerUpdate += cnt_EndCounter(cServerCounter);

	m_FrameTime = 0.0f;

	// Process the packets.
	cnt_StartCounter(cNetCounter);
	dResult = ProcessPackets();
	if (dResult != DE_OK)
		return dResult | ERROR_DISCONNECT;
	g_Ticks_NetUpdate += cnt_EndCounter(cNetCounter);

	// The game frame time.
	m_FrameTime = m_GameTime - m_LastGameTime;
	m_LastGameTime = m_GameTime;

	if (dsi_IsClientActive())
	{
		pd_Update(this);
	}

	// The PreUpdate and Update of the client shell.
	cnt_StartCounter(cClientShellCounter);
	pClientShell->PreUpdate(pClientShell);
	pClientShell->Update(pClientShell);
	g_Ticks_ClientShell += cnt_EndCounter(cClientShellCounter);

	if (dsi_IsClientActive())
	{
		m_pClientMgr->UpdateObjects();

		if (m_pWorld)
			cs_UpdateSurfaceEffects(this);
	}

	cnt_StartCounter(cClientShellCounter);
	pClientShell->PostUpdate(pClientShell);
	g_Ticks_ClientShell += cnt_EndCounter(cClientShellCounter);

	// The client object of this frame.
	pClientObject = GetClientObject();
	if (pClientObject)
	{
		if ((LTObject*)SHELL_FRAMECLIENTOBJECT(this) != pClientObject)
		{
			SHELL_FRAMECLIENTOBJECT(this) = (DDWORD)pClientObject;
		}
	}

	return DE_OK;
}


// Client 0x4104f0. Updates the surface effects of the world, and the
// texture coordinates of the polygons of a surface that changed.
static void cs_UpdateSurfaceEffects(CClientShell *pShell)
{
	SurfaceEffectInst *pEffect;
	WorldPoly *pPoly;
	D_WORD iPoly;

	if (!pShell->m_pClientMgr->m_pClientShell)
		return;

	if (!pShell->m_pWorld)
		return;

	for (pEffect=WORLD_EFFECTS(pShell->m_pWorld); pEffect; pEffect=pEffect->m_pNext)
	{
		if (pEffect->m_pEffect->UpdateEffect(pEffect->m_pSurface, pEffect->m_pData) == 1)
		{
			iPoly = SURF_FIRSTPOLY(pEffect->m_pSurface);
			while (iPoly != 0xFFFF)
			{
				pPoly = pEffect->m_pWorldBsp->m_Polies[iPoly];
				w_SetupPolyTexCoords(pPoly);
				iPoly = POLY_NEXTINSURFACE(pPoly);
			}
		}
	}
}


// Client 0x410570.
void CClientShell::SendCommandToServer(char *pCommand)
{
	CPacketRef pPacket = (CPacket*)packet_Get();

	pPacket->m_Data[0] = CMSG_COMMANDSTRING;
	pPacket->WriteString(pCommand);
	SendToServer(pPacket);
}


// Client 0x4105d0.
void CClientShell::SendToServer(CPacket *pPacket)
{
	CLIENT_NETMGR(m_pClientMgr)->SendPacket(pPacket, m_pServerConn, 0x80);
}


// Client 0x4105f0.
void CClientShell::RemoveAllObjects()
{
	int i;

	// Remove all the server objects.
	for (i=0; i < NUM_OBJECTTYPES; i++)
	{
		cm_RemoveObjectsInList(m_pClientMgr, &CLIENT_OBJECTMGR(m_pClientMgr)->m_ObjectLists[i], TRUE);
	}
}


// Client 0x410620. The load callback of w_LoadWorld.
static void cs_LoadWorldCallback(void *pUser)
{
	cm_OnLoadWorldProgress((CClientMgr*)pUser);
}


// Client 0x410630. Sets the master palette that the world info string
// gives.
static void cs_SetupMasterPalette(CClientShell *pShell, MainWorld *pWorld)
{
	ConParse parse(pWorld->m_pInfoString);

	if (parse.ParseFind("MasterPalette", FALSE, 2))
	{
		cm_SetMasterPalette(pShell->m_pClientMgr, parse.m_Args[1]);
	}
}


// Client 0x410690.
DRESULT CClientShell::DoLoadWorld(CPacket *pPacket, DBOOL bLocal)
{
	int i;
	DStream *pStream;
	FileRef ref;
	void *pIdent;
	char *pWorldName;
	MainWorld *pWorld, *pServerWorld;
	WorldLoadInfo loadInfo;
	BOOL bFlushUnusedTextures;

	// Clean up.
	cs_UnloadWorld(this);

	// The game time.
	m_GameTime = m_LastGameTime = pPacket->ReadType((float)0);
	m_FrameTime = 0.0f;

	SHELL_SERVERPERIODTRACK(this) = m_pClientMgr->m_CurTime;
	SHELL_SERVERPERIOD(this) = 1.0f / 30.0f;

	// The world file.
	ref.m_FileType = FILE_SERVERFILE;
	REF_FILEID(ref) = pPacket->ReadType((D_WORD)0);
	pWorldName = cfm_GetFilename(m_pClientMgr->m_hFileMgr, &ref);

	pIdent = cfm_GetFileIdentifier(m_pClientMgr->m_hFileMgr, &ref, TYPECODE_WORLD);

	// The same world again does not load all the textures again.
	bFlushUnusedTextures = TRUE;
	if (pIdent == (void*)SHELL_LASTWORLD(this))
		bFlushUnusedTextures = FALSE;
	else
		cm_TagAndFreeSprites(m_pClientMgr);

	pServerWorld = g_pServerMainWorld;
	pd_InitialServerUpdate(this, m_GameTime);

	if (m_bLocal)
	{
		// Take the world of the local server.
		if (!pServerWorld)
		{
			RETURN_ERROR(1, ClientShell::DoLoadWorld, DE_ERROR);
		}

		pWorld = pServerWorld;
	}
	else
	{
		if (m_pClientMgr->m_pClientShell)
		{
			m_pClientMgr->m_pClientShell->PreLoadWorld(m_pClientMgr->m_pClientShell, pWorldName);
		}

		pStream = cfm_OpenFile(m_pClientMgr->m_hFileMgr, &ref);
		if (!pStream)
		{
			RETURN_ERROR(1, CClientShell::DoLoadWorld, DE_MISSINGWORLDFILE);
		}

		con_Printf(CONRGB(100,100,250), 1, "Entering world %s", cfm_GetFilename(m_pClientMgr->m_hFileMgr, &ref));

		memset(&loadInfo, 0, sizeof(loadInfo));
		loadInfo.m_pStream = pStream;
		loadInfo.m_pSurfaceEffects = CLIENT_SURFACEEFFECTS(m_pClientMgr);
		loadInfo.m_pLoadCallbackUser = m_pClientMgr;
		loadInfo.m_ppWorld = &pWorld;
		loadInfo.m_LoadCallback = cs_LoadWorldCallback;
		if (w_LoadWorld(&loadInfo) == DE_OK)
		{
			WORLD_STREAM(pWorld) = pStream;
		}
		else
		{
			cm_SetupError(m_pClientMgr, DE_INVALIDWORLDFILE, pWorldName);
			RETURN_ERROR_PARAM(1, CClientShell::DoLoadWorld, DE_INVALIDWORLDFILE, pWorldName);
		}
	}

	BSP_WORLDMODEL(pWorld->m_pWorldBsp) = (LTObject*)CLIENT_WORLDMODELID(m_pClientMgr);
	m_pWorld = pWorld;
	dl_AddHead(SHELL_WORLDS(this), WORLD_LINK(pWorld), pWorld);

	// Bind the worlds to the renderer.
	if (!BindWorlds())
	{
		RETURN_ERROR(1, CClientShell::DoLoadWorld, DE_ERRORBINDINGWORLD);
	}

	// Free the textures that the new world does not use.
	if (bFlushUnusedTextures)
	{
		cm_UntagAllTextures(m_pClientMgr);
		cm_TagUsedTextures(m_pClientMgr);
		cm_FreeUnusedSharedTextures(m_pClientMgr);
	}

	if (g_CV_MasterPaletteMode == 2)
		cm_SetMasterPalette(m_pClientMgr, DNULL);
	else
		cs_SetupMasterPalette(this, pWorld);

	// The textures of the polygons.
	cs_SetPolyTexturePointers(m_pClientMgr, pWorld);
	cm_BindUnboundTextures(m_pClientMgr);

	// Put all the objects back into the BSP.
	for (i=0; i < NUM_OBJECTTYPES; i++)
	{
		AddAllObjectsToBSP(this, &CLIENT_OBJECTMGR(m_pClientMgr)->m_ObjectLists[i]);
	}

	SHELL_LASTWORLD(this) = (DDWORD)pIdent;

	m_pClientMgr->OnEnterWorld(this);
	SHELL_WORLDOPENED(this) = TRUE;

	return DE_OK;
}


// Client 0x410b20. The texture pointers of the world and its world
// models.
static void cs_SetPolyTexturePointers(CClientMgr *pClientMgr, MainWorld *pWorld)
{
	DLink *pCur, *pListHead;

	cs_SetBspTexturePointers(pClientMgr, pWorld->m_pWorldBsp);

	pListHead = &pWorld->m_WorldDataList.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		cs_SetBspTexturePointers(pClientMgr, ((WorldData*)pCur->m_pData)->m_pWorldBsp);
	}
}


// Client 0x410b60 (the 3.x WorldBsp::SetPolyTexturePointers).
static void cs_SetBspTexturePointers(CClientMgr *pClientMgr, WorldBsp *pBsp)
{
	DDWORD i;
	Surface *pSurface;
	FileRef ref;
	Sprite *pSprite;
	SurfaceSprite *pSurfaceSprite;
	SharedTexture *pTexture;

	for (i=0; i < pBsp->m_nSurfaces; i++)
	{
		pSurface = &pBsp->m_Surfaces[i];

		ref.m_FileType = FILE_ANYFILE;
		ref.m_pFilename = pBsp->m_TextureNames[SURF_TEXTUREINDEX(pSurface)];

		if (pSurface->m_Flags & SURF_SPRITEANIMATE)
		{
			// The texture is a sprite.
			if (spr_Load(pClientMgr, &ref, &pSprite) == DE_OK)
			{
				pSurfaceSprite = (SurfaceSprite*)dalloc_z(sizeof(SurfaceSprite));
				pSurfaceSprite->m_pNext = CLIENT_SURFACESPRITES(pClientMgr);
				CLIENT_SURFACESPRITES(pClientMgr) = pSurfaceSprite;

				pSurfaceSprite->m_pSurface = pSurface;
				pSurfaceSprite->m_pSprite = pSprite;
				spr_InitTracker((SpriteTracker*)pSurfaceSprite->m_Tracker, pSprite);

				if (pSurfaceSprite->m_pCurFrame)
				{
					pTexture = *pSurfaceSprite->m_pCurFrame;
					SURF_TEXTURE(pSurface) = pTexture;
				}
			}
		}
		else
		{
			SURF_TEXTURE(pSurface) = cm_GetSharedTexture(pClientMgr, &ref);

			if (!SURF_TEXTURE(pSurface) && (g_DebugLevel >= 1))
			{
				dsi_ConsolePrint("Unable to find world texture %s", ref.m_pFilename);
			}

			// A default texture if the texture is missing.
			if (!SURF_TEXTURE(pSurface))
			{
				ref.m_FileType = FILE_CLIENTFILE;
				ref.m_pFilename = "textures\\default_texture.dtx";
				SURF_TEXTURE(pSurface) = cm_GetSharedTexture(pClientMgr, &ref);
			}
		}
	}
}


// Client 0x410c80.
static void AddAllObjectsToBSP(CClientShell *pShell, DList *pList)
{
	DLink *pCur, *pListHead;
	LTObject *pObj;
	float radius;
	DVector *pCenter;

	pListHead = &pList->m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pObj = (LTObject*)pCur->m_pData;

		radius = g_ObjectTypeFns[pObj->m_ObjectType].m_GetRadiusFn(pObj);
		pCenter = g_ObjectTypeFns[pObj->m_ObjectType].m_GetCenterFn(pObj);
		obj_LinkIntoWorld(pShell->m_pWorld->m_pWorldBsp, pObj, pCenter, radius);
	}
}


// Client 0x410ce0.
void cs_UnloadWorld(CClientShell *pShell)
{
	pShell->NotifyWorldClosing();
	pShell->RemoveAllObjects();
	pShell->CloseWorlds();
}


// Client 0x410d00.
void CClientShell::NotifyWorldClosing()
{
	if (m_Unknown_0x14 > 0 && SHELL_WORLDOPENED(this))
	{
		m_pClientMgr->OnExitWorld(this);
	}

	SHELL_WORLDOPENED(this) = FALSE;
}


// Client 0x410d30.
// NEAR: in the first loop retail has the lea operands the other way
// (base = the list offset, index = m_pClientMgr). The pList local
// gives the retail order only in the second loop. Tried in the first
// loop: a pList local, m_ObjectLists + i, &(...[i]), i[m_ObjectLists],
// byte offsets i*sizeof(DList) on either side of the add. Also
// (cs-near-7): a DDWORD i, an inline accessor for the list (with a
// return) or for m_pClientMgr, a pList local before the call.
void CClientShell::CloseWorlds()
{
	int i;
	DList *pList;
	DLink *pListHead, *pCur, *pNext;
	LTObject *pObject;
	MainWorld *pWorld;

	// Remove all the objects from the BSP.
	for (i=0; i < NUM_OBJECTTYPES; i++)
	{
		RemoveAllObjectsFromWorldTree(this, &CLIENT_OBJECTMGR(m_pClientMgr)->m_ObjectLists[i]);
	}

	// Clear their standing-on status.
	for (i=0; i < NUM_OBJECTTYPES; i++)
	{
		pList = &CLIENT_OBJECTMGR(m_pClientMgr)->m_ObjectLists[i];
		pListHead = &pList->m_Head;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			pObject = (LTObject*)pCur->m_pData;

			DetachObjectStanding(pObject);
			DetachObjectsStandingOn(pObject);
		}
	}

	// Unbind all the worlds.
	UnbindWorlds();

	cm_FreeSurfaceSprites(m_pClientMgr);

	// Delete the worlds (not the world of the local server).
	pListHead = &SHELL_WORLDS(this)->m_Head;
	pCur = pListHead->m_pNext;
	while (pCur != pListHead)
	{
		pWorld = (MainWorld*)pCur->m_pData;
		pNext = pCur->m_pNext;

		if (~WORLD_FLAGS(pWorld) & 1)
		{
			if (WORLD_STREAM(pWorld))
				WORLD_STREAM(pWorld)->Release();

			w_DeleteWorld(pWorld);
		}

		pCur = pNext;
	}

	dl_InitList(SHELL_WORLDS(this));
	m_pWorld = DNULL;
}


// Client 0x410e10.
static void RemoveAllObjectsFromWorldTree(CClientShell *pShell, DList *pList)
{
	DLink *pCur, *pListHead;

	pListHead = &pList->m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		obj_UnlinkFromWorld((LTObject*)pCur->m_pData);
	}
}


// Client 0x410e40.
BOOL CClientShell::BindWorlds()
{
	DLink *pCur, *pListHead;
	MainWorld *pWorld;
	RenderContextInit contextInit;

	if (g_RenderStruct.m_Data3C)
	{
		pListHead = &SHELL_WORLDS(this)->m_Head;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			pWorld = (MainWorld*)pCur->m_pData;

			if (!WORLD_RENDERCONTEXT(pWorld))
			{
				if (WORLD_STREAM(pWorld))
					w_LoadLightMaps(pWorld, WORLD_STREAM(pWorld));

				contextInit.m_pWorld = pWorld;
				WORLD_RENDERCONTEXT(pWorld) = g_RenderStruct.CreateContext(&contextInit);
				if (!WORLD_RENDERCONTEXT(pWorld))
					return FALSE;
			}
		}
	}

	return TRUE;
}


// Client 0x410eb0.
void CClientShell::UnbindWorlds()
{
	DLink *pCur, *pListHead;
	MainWorld *pWorld;

	pCur = SHELL_WORLDS(this)->m_Head.m_pNext;
	pListHead = &SHELL_WORLDS(this)->m_Head;
	for (; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pWorld = (MainWorld*)pCur->m_pData;

		w_FreeLightMaps(pWorld);

		if (WORLD_RENDERCONTEXT(pWorld))
		{
			g_RenderStruct.DeleteContext(WORLD_RENDERCONTEXT(pWorld));
			WORLD_RENDERCONTEXT(pWorld) = DNULL;
		}
	}
}


// ------------------------------------------------------------------ //
// The functions that the local server calls (the 3.x clienthack_
// functions; names ours where 3.x has none).
// ------------------------------------------------------------------ //

// Client 0x410f00.
void clienthack_PreLoadWorld(char *pWorldName)
{
	ClientShellDE *pClientShell;

	if (g_pCurClientShell)
	{
		pClientShell = g_pCurClientShell->m_pClientMgr->m_pClientShell;
		if (pClientShell)
			pClientShell->PreLoadWorld(pClientShell, pWorldName);
	}
}


// Client 0x410f30.
void clienthack_UnloadWorld()
{
	if (!g_pCurClientShell)
		return;

	SHELL_CLIENTOBJECTID(g_pCurClientShell) = (D_WORD)-1;
	cs_UnloadWorld(g_pCurClientShell);
}


// Client 0x410f50.
DDWORD cm_GetUnknown_0xd28()
{
	return g_pClientMgr->m_Unknown_0xd28;
}


// Client 0x410f60. The local server gives its models to the client.
// The sb_Allocate result in pRef, a placement new, and the list pointer
// in a local between the two pRef tests give retail's two tests (with
// a new expression, or without the pRefs statement, the compiler
// merges them).
void clienthack_InheritModel(Model *pModel)
{
	FileRef ref;
	void **pFileData;
	ModelRef *pRef;
	DLink *pRefs;

	ref.m_FileType = FILE_SERVERFILE;
	REF_FILEID(ref) = (D_WORD)pModel->m_Unknown_0x40;
	pFileData = (void**)cfm_GetFileIdentifier(g_pClientMgr->m_hFileMgr, &ref, 1);
	if (pFileData && !*pFileData)
	{
		*pFileData = pModel;

		// The file data forgets the model when the model goes away.
		pRef = (ModelRef*)sb_Allocate(&g_ModelRefBank);
		if (pRef)
			new(pRef) ModelRef(&g_ModelRefType, pFileData);
		pRefs = &pModel->m_Refs;
		if (pRef)
		{
			dl_Insert(pRefs, &pRef->m_Link);
			pRef->m_Link.m_pData = pRef;
		}

		if (g_DebugLevel >= 1)
		{
			dsi_ConsolePrint("Client inherited model %s from server!",
				cfm_GetFilename(g_pClientMgr->m_hFileMgr, &ref));
		}
	}
}


// Client 0x411040.
void cm_LoadWorldHook(int percent)
{
	if (g_pCurClientShell)
		cm_OnLoadWorldProgress(g_pCurClientShell->m_pClientMgr);
}


// Client 0x411060. Marks the models of the client objects that are
// not from the server (name from servermgr.cpp).
void cm_TouchClientModels()
{
	DLink *pCur, *pListHead;
	ModelInstance *pInstance;

	if (!g_pClientMgr)
		return;

	pListHead = &CLIENT_OBJECTMGR(g_pClientMgr)->m_ObjectLists[OT_MODEL].m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pInstance = (ModelInstance*)pCur->m_pData;
		if (!pInstance->sd && pInstance->m_AnimTracker.m_pModel)
		{
			pInstance->m_AnimTracker.m_pModel->m_Flags |= MODELFLAG_CACHED;
		}
	}
}


// Client 0x4110a0.
FileIDInfo* CClientShell::GetClientFileIDInfo(D_WORD wFileID)
{
	HHashElement *hElement;
	FileIDInfo *pFileIDInfo;

	// Is it in the hash table?
	hElement = hs_FindElement(m_hTable_0xb0, &wFileID, 2);
	if (hElement)
	{
		pFileIDInfo = (FileIDInfo*)hs_GetElementUserData(hElement);
		if (pFileIDInfo)
			return pFileIDInfo;
	}

	// Make a new one.
	pFileIDInfo = (FileIDInfo*)sb_Allocate_z(&g_pClientMgr->m_Bank_0xc78);
	if (!pFileIDInfo)
		return DNULL;

	hElement = hs_AddElement(m_hTable_0xb0, &wFileID, 2);
	if (!hElement)
	{
		// RETAIL BUG: the memory comes from a struct bank, but dfree
		// frees it (3.x has the same code).
#ifdef LITHTECH_MODERN
		sb_Free(&g_pClientMgr->m_Bank_0xc78, pFileIDInfo);	// M-B25
#else
		dfree(pFileIDInfo);
#endif
		return DNULL;
	}

	// The hash table keeps the pointer.
	hs_SetElementUserData(hElement, pFileIDInfo);

	return pFileIDInfo;
}
