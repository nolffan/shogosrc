//------------------------------------------------------------------
//
//	FILE	  : clientmgr.h
//
//	PURPOSE	  : CClientMgr, the client manager of Client.exe
//              (clientmgr.cpp, Client 0x40d980..0x40ff2c). Its users:
//              clientde_impl.cpp, shellnet.cpp, render.cpp, input.cpp,
//              sound.cpp, consolecommands.cpp.
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (client/src/clientmgr.h) where the use agrees. The
//              layout is from the retail code (the proof is at each
//              field). The main allocation is 0x10b8 bytes (Client
//              0x40ec49).
//
//              Some members that the 3.x CClientMgr has are not here.
//              They are in CClientShell (clientshell.h), one for each
//              connection to a server: the world (+0x94), the server
//              manager of a local game (+0x50), the game time and the
//              game frame time (+0x24 .. +0x2c), the connection to the
//              server (+0x44). The object lists are in m_ObjectMgr
//              (+0xa60). CClientMgr has the client time and the frame
//              time (+0xd48, +0xd44). The render struct is not a
//              member (render.cpp has it).
//
//------------------------------------------------------------------

#ifndef __CLIENTMGR_H__
#define __CLIENTMGR_H__


	#include "bdefs.h"
	#include "console.h"
	#include "motion.h"


	class ClientDE;
	class CClientShell;
	class CMsgObjectIO;			// ltmessage.h
	class CPacket;				// packet.h
	class CBaseConn;			// netmgr.h
	struct ClientShellDE_t;		// clientshell_de.h (ClientShellDE)
	struct ClientFileMgr;		// filemgr.h
	struct InputMgr;			// input.cpp


	// The number of client commands (one row of m_Commands).
	#define MAX_CLIENT_COMMANDS		255

	// The most resource trees (CClientMgr::Init copies at most 20
	// names: Client 0x40dad7).
	#define MAX_RESTREES			20


	// The move abstraction of the client (cmoveabstract.cpp; the 3.x
	// name). 8 bytes: Client 0x40ef12 allocates 8 and sets the vtable
	// 0x47b63c (12 virtual functions, Client 0x411a10..0x411ac0) and
	// the client manager.
	class CMoveAbstract;


	// ---------------------------------------------------------------- //
	// CClientMgr. 0x10b8 bytes (Client 0x40ec49 CreateClientMgr). No
	// virtual functions.
	// ---------------------------------------------------------------- //

	class CClientMgr
	{
	public:

		// Gets a free packet (packet_Get), with m_pObjectIO in its
		// message. Client 0x40f240 (name ours). ClientDE::StartMessage
		// (Client 0x406316) and StartHMessageWrite (0x4063d8) call it.
		CPacket*		AllocPacket();

		// The functions that clientde_impl.cpp calls (names ours, from
		// the 3.x CClientMgr).
		DRESULT			StartShell(StartGameRequest *pRequest);	// Client 0x40de50 (ClientDE::StartGame)
		// The return value is a DRESULT (Client 0x40e400 sets eax), but
		// ClientDE::InitMusic tests only al (Client 0x407c30).
		DRESULT			InitMusic(char *pMusicDLL);				// Client 0x40e400 (ClientDE::InitMusic)
		void			ShowDrawSurface(DDWORD flags);			// Client 0x40eaf0 (ClientDE::FlipScreen)
		DRESULT			PlaySound(PlaySoundInfo *pInfo, class FileRef *pFile, float startOffsetTime);	// Client 0x40eb40 (ClientDE::PlaySound)
		// Makes the console again (name ours, from 3.x; the console
		// command RestartConsole, Client 0x416b00).
		void			InitConsole();							// Client 0x40e630
		DRESULT			ClearInput();							// Client 0x40eac0 (ClientDE::ClearInput)
		// Puts m_pObjectIO into the message of the packet (name ours;
		// shellnet.cpp calls it before it gives a message to the client
		// shell DLL).
		void			SetupPacketIO(CPacket *pPacket);		// Client 0x40f290

		// clientmgr.cpp (P1; names from the 3.x CClientMgr where the
		// 3.x function does the same, otherwise ours).
						CClientMgr();							// inline in CreateClientMgr (Client 0x40ec5e)
						~CClientMgr();							// Client 0x40efe0
		DRESULT			Init(char **pResTrees, DDWORD nResTrees, char *pConfigFile);	// Client 0x40da60
		void			TermClientShellDE();					// Client 0x40dd60
		void			OnEnterWorld(CClientShell *pShell);		// Client 0x40de10
		void			OnExitWorld(CClientShell *pShell);		// Client 0x40de30
		void			EndShell();								// Client 0x40e3d0
		void			AppTermMusic();							// Client 0x40e570
		BOOL			BindClientShellWorlds();				// Client 0x40e580
		void			UnbindClientShellWorlds();				// Client 0x40e5a0
		void			BindSharedTextures();					// Client 0x40e5b0
		void			UnbindSharedTextures();					// Client 0x40e600
		void			TermConsole();							// Client 0x40e680
		// Sets g_pClientMgr and g_pConClientMgr (name ours).
		void			SetGlobals();							// Client 0x40e690
		DRESULT			Update();								// Client 0x40e790
		void			ProcessAllInput(BOOL bForceClear);		// Client 0x40ea20
		void			UpdateAllSounds(float frameTime);		// Client 0x40ebe0

		// c_unknown.cpp (P1; thiscall, names from the 3.x CClientMgr).
		void			SendUpdate(class CNetMgr *pNetMgr, CBaseConn *pConn, int *pCommandsOn, int nCommandsOn);	// Client 0x401610 (c_net.cpp)
		void			UpdateObjects();						// Client 0x401980
		void			ForwardMessagesToScript();				// Client 0x401e70
		void			ForwardCommandChanges(int *pChanges, int nChanges);	// Client 0x401f10
		// Counts one frame and gives m_FrameTime to the frame rate
		// tracker at +0xd34 (c_unknown.cpp; name ours). The demo
		// manager calls it each frame (Client 0x41d25d).
		void			UpdateFrameRate();						// Client 0x401f70

		// How an object handle goes into and out of a message (8 bytes,
		// vtable 0x47b6a0, Client 0x4114b0 constructor). The client
		// shell gives it to each packet (Client 0x40f273).
		CMsgObjectIO	*m_pObjectIO;			// +0x000 (Client 0x40eeed CreateClientMgr, 0x40f158 DestroyClientMgr)

		// The interface for the client shell DLL (clientde_impl.cpp).
		ClientDE		*m_pClientDE;			// +0x004 (Client 0x40daa1 Init, 0x40f131 DestroyClientMgr)

		// The constructor is inline (Client 0x40ec5e .. 0x40ec80).
		MotionInfo		m_MotionInfo;			// +0x008 (Client 0x40ec78 SetForce)
		DDWORD			m_Unknown_0x48;			// +0x048 (Client 0x40dd20 Init)

		CMoveAbstract	*m_MoveAbstract;		// +0x04c (Client 0x40ef29 CreateClientMgr, 0x40f145 DestroyClientMgr)

		// CNetMgr (netmgr.cpp), 0xd4 bytes: the constructor Client
		// 0x43c0f0 (0x40ec87), the destructor 0x43c270 (0x40f08d). The
		// game GUID is at +0xc0 (CClientMgr+0x110: Client 0x40dd32 Init,
		// 0x410168 CClientShell::CreateServerMgr). The net handler is at
		// +0xa0 (CClientMgr+0xf0: Client 0x40fdbc). Put the type here
		// when netmgr.h has it.
		DBYTE			m_NetMgr[0xd4];			// +0x050 (Client 0x40ec7d, 0x40e11f StartShell)

		// The client resource module (cres.dll; bindmgr.cpp).
		void			*m_hClientResourceModule;	// +0x124 (Client 0x40ddeb TermClientShell)
		// The client shell module (cshell.dll; shellbind.cpp).
		void			*m_hShellModule;		// +0x128 (Client 0x40ddd2 TermClientShell)
		// The client shell of the game. The engine sees the C view of
		// it: the first dword is the C++ vtable (OnEngineInitialized
		// at +0x04: Client 0x40dd42; OnEnterWorld +0x28: 0x40de1b;
		// OnExitWorld +0x2c: 0x40de3b; PreUpdate, Update, PostUpdate
		// +0x40, +0x44, +0x48: 0x410450 .. 0x4104a4).
		ClientShellDE_t	*m_pClientShell;		// +0x12c (Client 0x40dda0 TermClientShell)
		DBYTE			m_Unknown_0x130;		// +0x130 (Client 0x40ece8 CreateClientMgr)
		DBYTE			m_Unknown_0x131[0x260 - 0x131];	// +0x131 not known

		DDWORD			m_Unknown_0x260[6];		// +0x260 (Client 0x40ed89 CreateClientMgr: 0)
		// 1.0, 1.0, 1.0 at the start (Client 0x40ed77).
		DVector			m_GlobalLightScale;		// +0x278 (Client 0x4090f5 .. 0x40931b clientde_impl)

		// The sound manager (sound.cpp), 0x644 bytes. The constructor
		// Client 0x45d000 (0x40ec92), the destructor 0x45d2e0 (0x40f189).
		DBYTE			m_SoundMgr[0x644];		// +0x284

		// The music driver (musicdriver.cpp; Client 0x43bdb0 loads the
		// DLL into it: 0x40e47b AppInitMusic).
		DBYTE			m_MusicDriver[0x5c];	// +0x8c8
		DBYTE			m_Unknown_0x924;		// +0x924 (Client 0x40ed44 CreateClientMgr)
		DBYTE			m_Unknown_0x925[3];		// +0x925
		DDWORD			m_Unknown_0x928;		// +0x928 (Client 0x40dcd1 Init: Client 0x421290)
		DDWORD			m_Unknown_0x92c;		// +0x92c (Client 0x40dcdc Init: Client 0x421280)
		DDWORD			m_Unknown_0x930;		// +0x930 not known
		// "cdaudio.dll" at the start (Client 0x40ed0f).
		char			m_MusicDLLName[256];	// +0x934 (Client 0x40e464 AppInitMusic, 0x40e472)

		// The models (model.cpp: Client 0x40f1d4 frees each one).
		DLink			m_Models;				// +0xa34 (Client 0x40ed5b CreateClientMgr, 0x40f05f DestroyClientMgr)
		// The sprites (sprite.cpp: Client 0x40f218 frees each one).
		DList			m_Sprites;				// +0xa40 (Client 0x40ed39 CreateClientMgr, 0x40f06b DestroyClientMgr)
		// A list that render.cpp uses (Client 0x40e5c9, 0x40e601).
		DList			m_List_0xa50;			// +0xa50 (Client 0x40ee39 CreateClientMgr)

		// The client objects (objectmgr.cpp), 0x218 bytes. The object
		// lists, one for each object type (10 x 0x10 bytes), start at
		// +0x178 (CClientMgr+0xbd8: Client 0x40f0a8, 0x4105fe).
		DBYTE			m_ObjectMgr[0x218];		// +0xa60 (Client 0x40edc1 CreateClientMgr, 0x40f0d1 DestroyClientMgr)

		StructBank		m_Bank_0xc78;			// +0xc78 10-byte records (Client 0x40ee17 sb_Init2, 0x40f101 sb_Term)
		StructBank		m_Bank_0xc94;			// +0xc94 0x24-byte records (Client 0x40eca2 sb_Init, 0x40f17d sb_Term2)
		DDWORD			m_Unknown_0xcb0;		// +0xcb0 not known
		long			m_Unknown_0xcb4[15];	// +0xcb4 -1 (Client 0x40f31a CClientShell term, 0x40f03c)
		D_WORD			m_Unknown_0xcf0;		// +0xcf0 (Client 0x40ee79 CreateClientMgr)
		D_WORD			m_Unknown_0xcf2;		// +0xcf2

		// A shellnet.cpp object, 0x30 bytes (constructor Client
		// 0x4577f0: 0x40ecb0).
		DBYTE			m_ShellNet_0xcf4[0x30];	// +0xcf4

		DDWORD			m_Unknown_0xd24;		// +0xd24 (Client 0x40edd7 CreateClientMgr, 0x40f0ca)
		DDWORD			m_Unknown_0xd28;		// +0xd28 (Client 0x40ee80 CreateClientMgr)
		void			*m_Unknown_0xd2c;		// +0xd2c dalloc memory (Client 0x40f0d6 DestroyClientMgr)
		DDWORD			m_Unknown_0xd30;		// +0xd30 (Client 0x40ecd6 CreateClientMgr, 0x40f0fa)

		// A render.cpp object, 0xc bytes (constructor Client 0x4418f0:
		// 0x40ecbb; it sets +0x0, +0x4, +0x8. Its update is 0x441910).
		DBYTE			m_Render_0xd34[0xc];	// +0xd34
		// The client time of the last frame. m_FrameTime = m_CurTime -
		// m_LastTime (demomgr.cpp, Client 0x41d239). Name ours.
		float			m_LastTime;				// +0xd40
		// The time of the last frame, in seconds (the time of the
		// client, not the game time).
		float			m_FrameTime;			// +0xd44 (Client 0x408fe5 GetFrameTime, 0x421a1c dutil)
		// The time of the client, in seconds (the demo manager sets it
		// in playback: Client 0x41d203). CNetMgr gets it (Client
		// 0x40e068 StartShell, 0x4102d3 CClientShell::Update).
		float			m_CurTime;				// +0xd48 (Client 0x408fd5 GetTime)
		DDWORD			m_Unknown_0xd4c;		// +0xd4c (Client 0x40ee86 CreateClientMgr)
		DDWORD			m_Unknown_0xd50;		// +0xd50 (Client 0x40ed71 CreateClientMgr)

		// The console variables of the server, for the client (the
		// local server). Alloc dalloc, Free dfree (Client 0x40f2ce).
		ConsoleState	m_ServerConsoleMirror;	// +0xd54 (Client 0x40f2bc, 0x40f32e)

		// The state of the client commands: two rows, the current row
		// is m_iCurInputSlot (Client 0x40daab Init clears 0x1fe bytes).
		DBYTE			m_Commands[2][MAX_CLIENT_COMMANDS];	// +0xda0
		DBYTE			m_Unknown_0xf9e[2];		// +0xf9e
		DDWORD			m_iCurInputSlot;		// +0xfa0 (Client 0x40dad1 Init, 0x409086)

		// The commands of the last update that SendUpdate sent, their
		// count, the time since that update, and its update rate
		// (c_net.cpp, Client 0x40172d .. 0x40180c; names ours).
		union {
		DBYTE			m_Unknown_0xfa4[0xfe4 - 0xfa4];	// +0xfa4
		DBYTE			m_LastCommands[0xfe4 - 0xfa4];	// +0xfa4
		};
		union {
		DDWORD			m_Unknown_0xfe4;		// +0xfe4 (Client 0x40f2ea)
		int				m_nLastCommands;		// +0xfe4 (Client 0x401704)
		};
		union {
		DDWORD			m_Unknown_0xfe8;		// +0xfe8 (Client 0x40ed4a CreateClientMgr)
		float			m_fUpdateTimer;			// +0xfe8 (Client 0x401625)
		};
		union {
		DBYTE			m_Unknown_0xfec;		// +0xfec 10 (Client 0x40da89 Init)
		DBYTE			m_LastUpdateRate;		// +0xfec (Client 0x40169d)
		};
		DBYTE			m_Unknown_0xfed[3];		// +0xfed
		DDWORD			m_Unknown_0xff0;		// +0xff0 (Client 0x40dabd Init, 0x407bc5)
		DDWORD			m_Unknown_0xff4;		// +0xff4 (Client 0x40dab7 Init, 0x407bd7)
		DDWORD			m_Unknown_0xff8;		// +0xff8 (Client 0x40dab1 Init, 0x407be6)

		// The input manager (input.cpp): a table of functions, the
		// first argument is the table (Init +0x00: Client 0x40dc4f;
		// Term +0x04: 0x40f02b).
		InputMgr		*m_InputMgr;			// +0xffc (Client 0x40ee3f CreateClientMgr)

		// The connection to a server (local or remote). NULL when not
		// connected.
		CClientShell	*m_pCurShell;			// +0x1000 (Client 0x40e283 StartShell, 0x40e3de EndShell)

		DDWORD			m_Unknown_0x1004;		// +0x1004 not known
		DDWORD			m_Unknown_0x1008;		// +0x1008 (Client 0x40eea4 CreateClientMgr)
		// Set when the config file can be saved (Client 0x40dd15 Init,
		// 0x40f3e4 SaveConfigFile).
		DDWORD			m_bCanSaveConfigFile;	// +0x100c
		DDWORD			m_Unknown_0x1010;		// +0x1010 (Client 0x40da90 Init)
		DDWORD			m_Unknown_0x1014;		// +0x1014 (Client 0x40da96 Init)
		DDWORD			m_Unknown_0x1018;		// +0x1018 (Client 0x40eec8 CreateClientMgr)
		DDWORD			m_Unknown_0x101c[6];	// +0x101c (Client 0x40ee6d CreateClientMgr)
		DDWORD			m_Unknown_0x1034;		// +0x1034 (Client 0x40dd6a TermClientShell)
		DDWORD			m_Unknown_0x1038;		// +0x1038 (Client 0x40eebc CreateClientMgr)
		DDWORD			m_Unknown_0x103c;		// +0x103c (Client 0x40ee73 CreateClientMgr)
		DDWORD			m_Unknown_0x1040;		// +0x1040 1 (Client 0x40ecf3 CreateClientMgr, 0x40efea)

		ClientFileMgr	*m_hFileMgr;			// +0x1044 (Client 0x40edbb CreateClientMgr, 0x40f116)

		// The resource trees of the command line (Client 0x40dae5 Init).
		char			*m_ResTrees[MAX_RESTREES];	// +0x1048
		DDWORD			m_nResTrees;			// +0x1098 (Client 0x40db05 Init)

		// The demo manager (demomgr.cpp), 0xc bytes: the constructor
		// Client 0x41cb40 (0x40ecc6), the destructor 0x41cb60.
		DBYTE			m_DemoMgr[0xc];			// +0x109c
		CClientMgr		*m_pSelf;				// +0x10a8 (Client 0x40ecd0 CreateClientMgr)
		DDWORD			m_Unknown_0x10ac[3];	// +0x10ac not known
	};

	typedef char __check_CClientMgr[(sizeof(CClientMgr) == 0x10b8) ? 1 : -1];


	// Client 0x48a898. clientmgr.cpp sets it (Client 0x40e690) and
	// defines it. The .bss order puts it after the last global of
	// clientde_impl.cpp (g_DLinkBank, 0x48a878..0x48a897).
	extern CClientMgr *g_pClientMgr;

	// Note: Client 0x40e690 is a member function (CClientMgr::Init
	// calls it with ecx = this, Client 0x40da81). It sets
	// g_pClientMgr and g_pConClientMgr (console.h).

	// Makes the client manager. Client 0x40ec40.
	CClientMgr* CreateClientMgr();


	// A record of the object map of the client (CClientMgr+0xd2c; the
	// server's LTRecord). 8 bytes (Client 0x40239c).
	struct ClientRecord
	{
		DBYTE			m_nRecordType;		// +0x00 RECORDTYPE_
		DBYTE			m_Unknown_0x01[3];	// +0x01
		void			*m_pRecordData;		// +0x04 an LTObject or a CSoundInstance
	};

	typedef char __check_ClientRecord[(sizeof(ClientRecord) == 0x8) ? 1 : -1];

	#define RECORDTYPE_LTOBJECT		1
	#define RECORDTYPE_SOUND		2


	// ---------------------------------------------------------------- //
	// The functions of the client manager in c_util.cpp (cdecl; the 3.x
	// names, the CClientMgr member functions there).
	// ---------------------------------------------------------------- //

	class SharedTexture;		// render.h
	class FileRef;				// filemgr.h
	class LTObject;				// de_objects.h
	struct SurfaceEffectDesc_t;	// client_de.h (SurfaceEffectDesc)

	DRESULT			cm_AddSurfaceEffect(CClientMgr *pClientMgr, struct SurfaceEffectDesc_t *pDesc);	// Client 0x401d20
	void			cm_SetupError(CClientMgr *pClientMgr, DRESULT theError, ...);			// Client 0x401da0
	DRESULT			c_ProcessError(CClientMgr *pClientMgr, DRESULT theError);				// Client 0x401dd0
	SharedTexture*	cm_GetSharedTexture(CClientMgr *pClientMgr, FileRef *pRef);				// Client 0x401fa0
	void			cm_FreeSharedTexture(CClientMgr *pClientMgr, SharedTexture *pTexture);	// Client 0x402070
	void			cm_FreeSharedTextures(CClientMgr *pClientMgr);							// Client 0x4020c0
	void			cm_UntagAllTextures(CClientMgr *pClientMgr);							// Client 0x402160
	void			cm_TagUsedTextures(CClientMgr *pClientMgr);								// Client 0x402190
	void			cm_BindUnboundTextures(CClientMgr *pClientMgr);							// Client 0x402300
	void			cm_FreeUnusedSharedTextures(CClientMgr *pClientMgr);					// Client 0x402340
	void			cm_AddToObjectMap(CClientMgr *pClientMgr, D_WORD id);					// Client 0x402380
	void			cm_ClearObjectMapEntry(CClientMgr *pClientMgr, D_WORD id);				// Client 0x402410
	LTObject*		cm_FindObject(CClientMgr *pClientMgr, D_WORD id);						// Client 0x402440
	ClientRecord*	cm_FindRecord(CClientMgr *pClientMgr, D_WORD id);						// Client 0x402470
	void			cm_ScaleObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pNewScale);	// Client 0x4024a0
	void			cm_RelinkLight(CClientMgr *pClientMgr, LTObject *pObj);					// Client 0x4025b0
	void			cm_OnModelAnimChange(CClientMgr *pClientMgr, LTObject *pObj);			// Client 0x4025d0
	void			cm_MoveObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pNewPos, BOOL bForce);	// Client 0x402690
	void			cm_RotateObject(CClientMgr *pClientMgr, LTObject *pObj, DRotation *pNewRot);	// Client 0x402830
	void			cm_MoveAndRotateObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pNewPos, DRotation *pNewRot);	// Client 0x402890


	// The 0x30-byte object at CClientMgr+0xcf4 (m_ShellNet_0xcf4): the
	// sky definition (SkyDef of basetypes_de.h) with a constructor.
	// shellnet.cpp defines the constructor. It is empty, and the linker
	// folds it with the other empty constructors (Client 0x4577f0,
	// `mov eax,ecx; ret`). CClientMgr::CClientMgr calls it (Client
	// 0x40ecb0).
	class CSkyDef : public SkyDef
	{
	public:
					CSkyDef();
	};


#endif  // __CLIENTMGR_H__
