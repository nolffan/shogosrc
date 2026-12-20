//------------------------------------------------------------------
//
//	FILE	  : servermgr.cpp
//
//	PURPOSE	  : The server manager (CServerMgr): it starts and stops
//              the server, loads and runs the world, makes and
//              removes the objects, and keeps the sounds.
//
//	NOTE	  : In both binaries. Client.exe 0x451a90..0x4554bf,
//              server.dll 0x10025826..0x100286d4. The name and most
//              function names are from the LithTech 3.x engine
//              (server/src/servermgr.cpp), which has almost the same
//              functions. The first functions are ServerDE functions
//              (si_CreateServerDE puts them in the ServerDE table).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "s_client.h"
#include "de_objects.h"
#include "de_world.h"
#include "objectmgr.h"
#include "classmgr.h"
#include "filemgr.h"
#include "packet.h"
#include "packetdefs.h"
#include "matrix_ops.h"
#include "soundtrack.h"
#include "smoveabstract.h"
#include "s_object.h"


// Defined in other files (to headers at integration)

	// concommand.cpp. Client 0x415010, server 0x1000469d.
	int			cp_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs);

	// impl_common.cpp. Client 0x427570, server 0x1000f238.
	BOOL		ic_IsPointInsideWorld(Node *pRoot, DVector *pPoint);

	// dplaydriver.cpp's range (the engine hash table).
	class HHashTable;
	HHashTable*	hs_CreateHashTable(DDWORD mapSize, int hashType);	// Client 0x41d3a0, server 0x10008926
	void		hs_DestroyHashTable(HHashTable *hTable);			// Client 0x41d640, server 0x10008b52

	// objectmgr.cpp.
	DRESULT		om_Init(ObjectMgr *pMgr, DBOOL bClient);			// server 0x1001a6ec
	DRESULT		om_Term(ObjectMgr *pMgr);							// Client 0x43f650, server 0x1001a84e

	// serverde_impl.cpp. Client 0x44b590, server 0x10021382.
	ServerDE*	si_CreateServerDE(CServerMgr *pServerMgr);

	// s_concommand.cpp (names ours).
	void		sm_InitConsoleCommands(CServerMgr *pServerMgr, ConsoleState *pState);	// server 0x1001d8b7
	void		sm_TermConsoleCommands(ConsoleState *pState);		// Client 0x446bb0, server 0x1001d920
	void		sm_EmptyConsoleFn();								// Client 0x446920, server 0x1001d6f4 (an empty function)

	// s_net.cpp (the 3.x name). Server 0x1001e6cd.
	void		InitServerNetHandlers();

	// s_client.cpp. Client 0x4440a0, server 0x1001bfc2.
	void		sm_KickClient(CServerMgr *pServerMgr, Client *pClient);

	// server_demo.cpp. Client 0x44a1e0, server 0x1001f6cc (name ours).
	void		sm_StopDemoRecording(CServerMgr *pServerMgr);

	// s_object.cpp. Client 0x4494f0, server 0x1001ec1e (name ours).
	void		sm_TermObjects(CServerMgr *pServerMgr);

	// de_mainworld.cpp. Client 0x41af70, server 0x10007a18 (name ours).
	void		w_DeleteWorld(MainWorld *pWorld);

	// stringmgr.cpp (names ours).
	DStream*	streamsim_OpenFile(char *pFilename);				// server 0x100292f5
	typedef void (*StringWhineFn)(char *pString);
	void		str_ShowAllStringsAllocated(StringWhineFn fn, void *pUser);	// Client 0x460b70, server 0x100293d6

	// The packet compression table (impl_common.cpp's range; name
	// ours). 0x814 bytes: Init allocates 0x814 (server 0x1002601b).
	class CCompressTable
	{
	public:
						CCompressTable();				// server 0x1000e401
		BOOL			Load(DStream *pStream);			// server 0x1000e41b

		DDWORD			m_Unknown_0x0[0x808/4];			// +0x000 not known
		CMoArray<DDWORD> m_Unknown_0x808;				// +0x808 (the destructor: SetSize(0), server 0x100262f3)
	};


	// s_client.cpp (names ours, after LithTech 3.x).
	void		sm_UpdateClientState(CServerMgr *pServerMgr, Client *pClient);		// server 0x1001c424
	void		sm_UpdateClientInWorld(CServerMgr *pServerMgr, Client *pClient);	// server 0x1001cab1
	void		sm_SetClientState(CServerMgr *pServerMgr, Client *pClient, int state);	// server 0x1001c188
	void		sm_MarkSkyChanged(CServerMgr *pServerMgr);							// server 0x1001d1da
	DRESULT		sm_RemoveObjectFromSky(CServerMgr *pServerMgr, LTObject *pObject);	// server 0x1001d289

	// s_net.cpp. Server 0x1001e5ef.
	DRESULT		ProcessIncomingPackets(CServerMgr *pServerMgr);

	// s_object.cpp (names ours, after LithTech 3.x).
	DRESULT		sm_PostLoadWorld(CServerMgr *pServerMgr);							// server 0x1001ea07
	void		sm_ClearWorldUnknown(CServerMgr *pServerMgr);						// server 0x1001ead1
	void		sm_UpdateObjectBBox(CServerMgr *pServerMgr, LTObject *pObject);	// server 0x1001eadd
	DDWORD		sm_GetNewObjectChangeFlags(CServerMgr *pServerMgr, LTObject *pObject);	// server 0x1001eb53
	void		FullObjectUpdate(CServerMgr *pServerMgr, LTObject *pObject);		// server 0x1001ec69
	DRESULT		sm_LoadObjects(CServerMgr *pServerMgr, DStream *pStream, char *pWorldName, DBYTE bLoadWorldObjects);	// server 0x1001f0ee
	void		sm_RemoveObjectsThatNeedToGetRemoved(CServerMgr *pServerMgr);		// server 0x1001f46d
	LTObject*	sm_FindObject(CServerMgr *pServerMgr, D_WORD objectID);				// server 0x1001f4bf
	DLink*		sm_FindInFreeList(CServerMgr *pServerMgr, D_WORD objectID);			// server 0x1001f504

	// server_demo.cpp (names ours).
	void		sm_SetObjectStateFlags(CServerMgr *pServerMgr, LTObject *pObject, DDWORD flags);	// server 0x1001f5c9
	void		sm_ClearClientReferenceList(CServerMgr *pServerMgr);				// server 0x1001f65d
	ClientRef*	sm_FindClientRefFromObject(CServerMgr *pServerMgr, LTObject *pObject);	// server 0x1001f69b
	void		sm_RemoveOldClientRefObjects(CServerMgr *pServerMgr);				// server 0x1001f6eb
	void		sm_DemoEndWorld1(CServerMgr *pServerMgr);							// server 0x1001f7b5
	void		sm_WriteDemoFrame(CServerMgr *pServerMgr, int nSteps);				// server 0x1001f8db
	void		sm_DemoEndWorld2(CServerMgr *pServerMgr);							// server 0x1001fa6a
	void		sm_ReadDemoFrame(CServerMgr *pServerMgr, int *pSteps);				// server 0x1001fb55

	// server_extload.cpp (names ours).
	DRESULT		sm_InitExtraData(CServerMgr *pServerMgr, LTObject *pObject, ObjectCreateStruct *pStruct);	// server 0x100200d3
	void		sm_TermExtraData(CServerMgr *pServerMgr, LTObject *pObject);		// server 0x100200f8

	// server_filemgr.cpp. Server 0x100205eb (name ours).
	char*		sfm_GetUsedFilename(ServerFileMgr *pMgr, UsedFile *pFile);

	// serverde_impl.cpp has the same inline (name ours): the destructor
	// of the class, then the object back to the bank. server.dll calls
	// its out of line copy (0x10023a45); Client.exe expands it (0x45373b).
	// To a header at integration.
	inline void sm_FreeObjectOfClass(CServerMgr *pServerMgr, ClassDef *pClass, LPBASECLASS pObject)
	{
		CClassData *pClassData;

		pClassData = (CClassData*)pClass->m_pInternal[pServerMgr->m_ClassMgr.m_ClassIndex];
		pClass->m_DestructFn(pObject);
		sb_Free(&pClassData->m_ObjectBank, pObject);
	}

	// moveobject.cpp (the 3.x names).
	void		DetachObjectStanding(LTObject *pObject);		// server 0x1001599c
	void		DetachObjectsStandingOn(LTObject *pObject);		// server 0x100159d0
	void		InitialWorldModelRotate(LTObject *pObject);		// server 0x10015cb6

	// de_objects.cpp.
	void		obj_LinkIntoWorld(WorldBsp *pWorld, LTObject *pObject, DVector *pPos, float radius);	// server 0x1000823f
	void		obj_UnlinkFromWorld(LTObject *pObject);		// server 0x10008313

	// objectmgr.cpp. Server 0x1001acda.
	D_WORD		om_GetNextFrameCode(ObjectMgr *pMgr);

	// de_memory.cpp's range (SPLIT.md). Server 0x10007d84: the portal
	// with this name, or 0 (names ours).
	struct WorldPortal
	{
		char		*m_pName;			// +0x00 (server 0x10007d9b)
		D_WORD		m_Unknown_0x4;		// +0x04 not known
		D_WORD		m_Flags;			// +0x06 PORTAL_ (server 0x100281a7 SetPortalFlags)
		D_WORD		m_Index;			// +0x08 (server 0x100281cc)
		D_WORD		m_Unknown_0xa;		// +0x0a not known
		DVector		m_Unknown_0xc[2];	// +0x0c not known
	};
	#define PORTAL_OPEN		1
	WorldPortal*	w_FindPortal(WorldBsp *pWorld, char *pName);

	// The packets to the clients (s_net.cpp; names ours).
	void		sm_SendToAllClients(CServerMgr *pServerMgr, DBYTE packetID, CPacket *pPacket, DDWORD flags);	// server 0x1001de48
	DRESULT		sm_SendPacketToClient(CServerMgr *pServerMgr, Client *pClient, DBYTE packetID, CPacket *pPacket, DDWORD flags);	// server 0x1001defd (s_net.cpp; retail reads packetID as a byte, and callers push it with no extension)
	void		sm_SendToClientsInWorld(CServerMgr *pServerMgr, DBYTE packetID, CPacket *pPacket);	// server 0x1001dfdc
	SMessage*	sm_AllocateMessage(CServerMgr *pServerMgr, void *pUnknown);		// server 0x1001e031

	// server_extload.cpp. Server 0x1001fd8f: the model (loaded if
	// necessary) (name ours).
	DRESULT		sm_GetModel(CServerMgr *pServerMgr, char *pFilename, Model **ppModel);

	// debugging.cpp. Server 0x1000a804 (the 3.x name).
	DRESULT		dsi_SetupMessage(char *pMsg, int maxMsgLen, DRESULT dResult, va_list marker);

	// s_client.cpp: the leaf of a point (name ours). Server 0x1001ce6f.
	Leaf*		FindLeaf(Node *pRoot, DVector *pPos);

	// visit_pvs.cpp: a visit of the potentially visible set (names
	// ours). 0x20 bytes.
	typedef void (*VisitObjectFn)(LTObject *pObject, void *pUser);
	typedef void (*VisitListFn)(DLink *pListHead, LTObject ***pppList, DDWORD *pCount);
	typedef int (*VisitFilterFn)(LTObject *pObject);
	void		vis_DefaultObjectFn(LTObject *pObject, void *pUser);	// server 0x1001d6f4 (an empty function)
	void		vis_AddObjects(DLink *pListHead, LTObject ***pppList, DDWORD *pCount);			// server 0x1002b55a
	void		vis_AddServerObjects(DLink *pListHead, LTObject ***pppList, DDWORD *pCount);	// server 0x1002b5a8
	int			vis_DefaultFilter(LTObject *pObject);				// server 0x10028b14 (returns 1)

	struct VisitPVSRequest
	{
		// Inline: server.dll calls the copy at 0x1001cebe (s_client.cpp).
		VisitPVSRequest()
		{
			m_pLeaf = DNULL;
			m_pWorldBsp = DNULL;
			m_ObjectCB = vis_DefaultObjectFn;
			m_ObjectCB2 = vis_DefaultObjectFn;
			m_ListCB = vis_AddObjects;
			m_FilterFn = vis_DefaultFilter;
			m_pUser = DNULL;
		}

		Leaf			*m_pLeaf;		// +0x00 the leaf of the viewer
		WorldBsp		*m_pWorldBsp;	// +0x04 (server 0x1002826a sm_IterateVisList)
		VisitObjectFn	m_ObjectCB;		// +0x08 called for each object
		VisitObjectFn	m_ObjectCB2;	// +0x0c not known
		VisitListFn		m_ListCB;		// +0x10 adds the objects of a list
		VisitFilterFn	m_FilterFn;		// +0x14 not known
		void			*m_pUser;		// +0x18 given to m_ObjectCB
		D_WORD			m_FrameCode;	// +0x1c (server 0x1002825d sm_IterateVisList)
	};
	void		vis_VisitPVS(VisitPVSRequest *pRequest);		// server 0x1002b5f8
	extern VisitPVSRequest	*g_pVisitRequest;				// server 0x1004e5a8

	// objectmgr.cpp.
	DRESULT		om_CreateObject(ObjectMgr *pMgr, ObjectCreateStruct *pStruct, LTObject **ppObject);	// server 0x1001a8b3
	DRESULT		om_DestroyObject(ObjectMgr *pMgr, LTObject *pObject);	// server 0x1001aad9

	// The hash table (dplaydriver.cpp's range).
	class HHashElement;
	class HHashIterator;
	HHashElement*	hs_AddElement(HHashTable *hTable, void *pKey, DDWORD keyLen);	// server 0x10008bb4
	void			hs_RemoveElement(HHashTable *hTable, HHashElement *hElement);	// server 0x10008c63
	void*			hs_GetElementUserData(HHashElement *hElement);					// server 0x10008d83
	void			hs_SetElementUserData(HHashElement *hElement, void *pUser);		// server 0x10008d90
	HHashIterator*	hs_GetFirstElement(HHashTable *hTable);							// server 0x10008da0
	HHashElement*	hs_GetNextElement(HHashIterator *&pIterator);					// server 0x10008de3

	// The links between objects (lasm.cpp's range; the 3.x names).
	void		DisconnectLinks(CServerMgr *pServerMgr, LTObject *pObject, void *pOther);	// server 0x10010fa3
	void		BreakInterLinks(CServerMgr *pServerMgr, LTObject *pObject, DDWORD linkType, DBOOL bNotify);	// server 0x1001104d

	// model.cpp. Server 0x10014475 (name ours).
	void		model_Delete(Model *pModel);

	// de_mainworld.cpp: what w_LoadWorld needs (names ours). 0x14
	// bytes: LoadWorld clears it (server 0x10026d81).
	struct WorldLoadInfo
	{
		DStream		*m_pStream;					// +0x00
		DDWORD		m_Unknown_0x4;				// +0x04
		void		(*m_pCallback)(int percent);	// +0x08
		DDWORD		m_Unknown_0xc;				// +0x0c
		MainWorld	**m_ppWorld;				// +0x10
	};
	DRESULT		w_LoadWorld(WorldLoadInfo *pInfo);	// server 0x10005b92

	// counter.cpp (names ours).
	class Counter
	{
	public:
						Counter(unsigned long startMode=0);	// Client 0x4170d0, server 0x100047b5
		unsigned long	m_Data[2];
	};
	void			cnt_StartCounter(Counter &cCounter);	// Client 0x4171a0, server 0x10004847
	unsigned long	cnt_EndCounter(Counter &cCounter);		// Client 0x4171b0, server 0x10004850

	// The console variables (s_concommand.cpp; names ours).
	extern int		g_CV_ShowCompressionRatios;		// server 0x1004ddd4
	extern int		g_CV_AutoDeactivate;			// server 0x1004de78
	extern int		g_CV_ShowGameTime;				// server 0x1004de80
	extern int		g_CV_ShowClassTicks;			// server 0x1004de84
	extern int		g_CV_ShowSphereFindTicks;		// server 0x1004de88
	extern float	g_ServerFPS;					// server 0x10046cd4 (30)
	extern float	g_ServerTimeScale;				// server 0x10046cd8 (1)
	extern int		g_CV_CacheFiles;				// server 0x10046c18 (1; "CacheFiles")

	// moveobject.cpp's counters (names ours).
	extern DDWORD	g_Ticks_MoveObject;				// server 0x1004e000
	extern DDWORD	g_nMoveObjectCalls;				// server 0x1004e004

	// classmgr.cpp: LoadServerBinaries (classmgr.h).


// The states of the server (m_State).
#define SERV_RUNNINGWORLD		0
#define SERV_NOSTATE			1

// CServerMgr::m_InternalFlags (names ours).
#define SIF_REMOVINGALLOBJECTS	(1<<0)	// sm_RemoveAllObjectsFromWorld (server 0x1002635a)
#define SIF_LOCALCLIENT			(1<<1)	// s_client.h CFLAG_LOCAL
#define SIF_DEMOPLAYBACK		(1<<2)	// Update (server 0x10026bb6)
#define SIF_DEMOUNKNOWN			(1<<3)	// Update (server 0x10026bba)
#define SIF_BUILDINGCACHELIST	(1<<4)	// sm_StartCachingFiles (server 0x10027434)

// LTObject::m_InternalFlags that de_objects.h does not have (3.x names).
#define IFLAG_OBJECTGOINGAWAY	(1<<0)	// sm_RemoveObjectFromWorld (server 0x100272c8)
#define IFLAG_HASCLIENTREF		(1<<7)	// sm_DestroyServerData (server 0x10027000)
#define IFLAG_INSKY				(1<<8)	// sm_RemoveObjectFromWorld (server 0x10027315)

// The kick reason of BootClient (server 0x10026554).
#define DISCONNECTREASON_KICKED	6

// The update infos of a client: the IDs and this many more.
#define UPDATEINFO_CACHESIZE	40

#define LINKTYPE_SOUND			2

// The first byte of an SMSG_MESSAGE from sm_BroadcastPrint (server 0x10027cfd).
#define STC_BPRINT				0

// sm_CreateNewID makes IDs below this (server 0x10027d4b).
#define MAX_OBJECTIDS			0xFFFF0FFF

// An entry of CServerMgr::m_CacheList (4 bytes: sm_CacheFile server
// 0x100284e9; names from 3.x OtherFile).
struct CacheListEntry
{
	D_WORD	m_FileType;		// +0x00
	D_WORD	m_FileID;		// +0x02
};
#define CACHELIST(pServerMgr)	((CacheListEntry*)(pServerMgr)->m_CacheList)


// Prototypes...
DRESULT		sm_CreateNewID(CServerMgr *pServerMgr, DLink **ppIDLink);
void		sm_RemoveAllObjectsFromWorld(CServerMgr *pServerMgr, BOOL bRemoveStatic);
DRESULT		sm_RemoveObjectFromWorld(CServerMgr *pServerMgr, LPBASECLASS pBaseClass);
void		sm_RemoveAllSounds(CServerMgr *pServerMgr);
void		sm_RemoveAllUnusedSoundData(CServerMgr *pServerMgr);
void		sm_RemoveAllUnusedSoundTracks(CServerMgr *pServerMgr);
static void	sm_StringWhine(char *pString);
void		sm_FinishUpdateFrame(CServerMgr *pServerMgr);
void		sm_UpdateClientStates(CServerMgr *pServerMgr);
void		sm_UpdateClientsInWorld(CServerMgr *pServerMgr);
void		sm_MergeClientChangeLists(CServerMgr *pServerMgr);
void		sm_FreeObjectScript(CServerMgr *pServerMgr, LTObject *pObject);
DRESULT		sm_CacheFile(CServerMgr *pServerMgr, DDWORD fileType, char *pFilename);
void		s_DisassociateClientsFromObjects(CServerMgr *pServerMgr);
void		sm_RemoveAllSoundTracks(CServerMgr *pServerMgr);
DRESULT		sm_IterateVisList(CServerMgr *pServerMgr, VisitPVSRequest *pRequest);
static void	sm_ActivateObjectCB(LTObject *pObject, void *pUser);
static void	sm_AddClientObjects(DLink *pListHead, LTObject ***pppList, DDWORD *pCount);
static void	sm_SendToClientCB(LTObject *pObject, void *pUser);


// The GenericProp of the engine is 0xc0 bytes (server 0x10025e45
// Init). The SDK GenericProp (server_de.h) is 0x100 bytes: the engine
// was compiled with an older SDK.
#define ENGINE_GENERICPROP_SIZE	0xc0


// Globals...

// The object memory (sizeof(LTObject) + sizeof(SObjData) for each
// object). Server 0x1004e538. Init clears it.
DDWORD	g_ObjectMemory;

// The ServerDE::FindObjectsTouchingSphere counters (ShowSphereFindTicks).
DDWORD	g_SphereFindTicks;		// server 0x1004e53c
DDWORD	g_SphereFindCount;		// server 0x1004e540
DDWORD	g_Ticks_Intersect;		// server 0x1004e544 (name ours)
DDWORD	g_nIntersectCalls;		// server 0x1004e548 (name ours)
float	g_SphereFindTime;		// server 0x1004e54c (name ours)

CServerMgr	*g_pServerMgr;		// Client 0x48c6a8, server 0x1004e570
CClassMgr	*g_pClassMgr;		// Client 0x48c6ac, server 0x1004e574


// The object ID links (3.x: g_DLinkBank). Server 0x1004e550: its
// static constructor (server 0x10025af5) and destructor (0x10025b1d)
// are in this object. In Client.exe it is at 0x48a878, in another
// file (the client has no static constructor in this object).
#ifdef LT_SERVER_BUILD
	ObjectBank<DLink> g_DLinkBank;
#else
	extern ObjectBank<DLink> g_DLinkBank;
#endif


// The server's link between two objects (3.x interlink.h). 0x14 bytes:
// the bank at CServerMgr::m_InterLinkBank.
#define LINKTYPE_INTERLINK		0
#define LINKTYPE_CONTAINER		1

struct InterLink
{
	DDWORD		m_Type;			// +0x00 LINKTYPE_
	LTObject	*m_pOwner;		// +0x04
	void		*m_pOther;		// +0x08
	DLink		*m_pOwnerLink;	// +0x0c
	DLink		*m_pOtherLink;	// +0x10
};


// ----------------------------------------------------------------------- //
// The ServerDE functions.
// ----------------------------------------------------------------------- //

// ServerDE::Parse. Server 0x10025826 (Client.exe folds it into the
// ClientDE copy at 0x40ab50).
int si_Parse(char *pCommand, char **pNewCommandPos, char *argBuffer, char **argPointers, int *nArgs)
{
	return cp_Parse(pCommand, pNewCommandPos, argBuffer, argPointers, nArgs);
}


// ServerDE::GetContainerCode. Client 0x451a90, server 0x10025842.
// NEAR: (both) the same instructions; retail puts the "return FALSE"
// block before the success block. Five forms of the condition gave
// the same order.
DBOOL si_GetContainerCode(HOBJECT hObj, D_WORD *pCode)
{
	if (hObj && hObj->m_ObjectType == OT_CONTAINER)
	{
		*pCode = ((ContainerInstance*)hObj)->m_ContainerCode;
		return TRUE;
	}

	return FALSE;
}


// ServerDE::GetObjectContainers. Client 0x451ac0, server 0x10025864.
DDWORD si_GetObjectContainers(HOBJECT hObj, HOBJECT *pContainerList, DDWORD *pFlagList, DDWORD maxListSize)
{
	DLink *pListHead, *pCur;
	InterLink *pLink;
	DDWORD count;

	if (!hObj)
		return 0;

	count = 0;
	pListHead = &hObj->sd->m_Links;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pLink = (InterLink*)pCur->m_pData;

		if (pLink->m_Type == LINKTYPE_CONTAINER && hObj != pLink->m_pOwner)
		{
			if (count >= maxListSize)
				return count;

			pContainerList[count] = pLink->m_pOwner;
			pFlagList[count] = 0;
			++count;
		}
	}

	return count;
}


// ServerDE::GetContainedObjects. Client 0x451b20, server 0x100258bf.
DDWORD si_GetContainedObjects(HOBJECT hContainer, HOBJECT *pObjectList, DDWORD *pFlagList, DDWORD maxListSize)
{
	DLink *pListHead, *pCur;
	InterLink *pLink;
	DDWORD count;

	if (!hContainer)
		return 0;

	count = 0;
	pListHead = &hContainer->sd->m_Links;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pLink = (InterLink*)pCur->m_pData;

		if (pLink->m_Type == LINKTYPE_CONTAINER && hContainer == pLink->m_pOwner)
		{
			if (count >= maxListSize)
				return count;

			pObjectList[count] = (HOBJECT)pLink->m_pOther;
			pFlagList[count] = 0;
			++count;
		}
	}

	return count;
}


// Walks the object tree to the point and puts each container that
// holds the point in the list. Client 0x451bb0, server 0x10025943.
// NEAR: (server) ours is 15 bytes longer: the register allocation of
// the loop is different. (Client) the same size; the register
// allocation is different.
static DDWORD sm_FindPointContainers(ObjectTreeNode *pNode, DVector *pPoint, HOBJECT *pList, DDWORD maxListSize)
{
	DLink *pCur;
	LTObject *pObj;
	WorldModelInstance *pWorldModel;
	DVector delta, localPt;
	float radius;
	DDWORD count;
	DPlane *pPlane;

	count = 0;
	while (!(pNode->m_pNode->m_Flags & 3))
	{
		for (pCur=pNode->m_Objects.m_pNext; pCur != &pNode->m_Objects; pCur=pCur->m_pNext)
		{
			pObj = (LTObject*)pCur->m_pData;
			if (!pObj->sd)
				break;

			if (pObj->m_ObjectType == OT_CONTAINER)
			{
				pWorldModel = (WorldModelInstance*)pObj;
				if (pWorldModel->m_pWorldData)
				{
					radius = pWorldModel->m_pWorldData->m_pOriginalBsp->m_RootNode->m_Radius;
					VEC_SUB(delta, *pPoint, pObj->m_Pos);
					if (VEC_MAGSQR(delta) < radius*radius)
					{
						MatVMul_H(&localPt, &pWorldModel->m_BackTransform, pPoint);
						if (!ic_IsPointInsideWorld(pWorldModel->m_pWorldData->m_pWorldBsp->m_RootNode, &localPt))
						{
							pList[count] = pObj;
							pObj->m_Flags |= 0x40000000;
							++count;
							if (count >= maxListSize)
								return count;
						}
					}
				}
			}
		}

		pPlane = pNode->m_pNode->m_pPlane;
		pNode = pNode->m_Sides[DIST_TO_PLANE(*pPoint, *pPlane) > 0.0f];
	}

	return count;
}


// ServerDE::GetPointContainers. Client 0x451b80, server 0x1002591d.
DDWORD si_GetPointContainers(DVector *pPoint, HOBJECT *pList, DDWORD maxListSize)
{
	return sm_FindPointContainers(g_pServerMgr->m_pWorldData->m_pWorldBsp->m_ObjRootNode,
		pPoint, pList, maxListSize);
}


// ServerDE::GetFileList. Client 0x451db0, server 0x10025a76.
FileEntry* si_GetFileList(char *pDirName)
{
	if (!pDirName)
		return DNULL;

	return sfm_GetFileList(&g_pServerMgr->m_FileMgr, pDirName);
}


// ----------------------------------------------------------------------- //
// The outgoing messages.
// ----------------------------------------------------------------------- //

// Gives back a reference. With the last reference, frees the client
// nodes and the message. Client 0x451dd0, server 0x10025a97.
void SMessage::Release()
{
	DLink *pCur, *pNext;

	--m_RefCount;
	if (m_RefCount == 0)
	{
		for (pCur=m_Clients.m_Head.m_pNext; pCur != &m_Clients.m_Head; pCur=pNext)
		{
			pNext = pCur->m_pNext;
			sb_Free(&g_pServerMgr->m_MessageNodeBank, pCur->m_pData);
		}
		dl_InitList(&m_Clients);

		sb_Free(&g_pServerMgr->m_MessageBank, this);
	}
}


// ----------------------------------------------------------------------- //
// The object IDs.
// ----------------------------------------------------------------------- //

// The ID of an object link is in m_pData; IDFLAG_BLOCKEDID marks an ID
// that a removed object still blocks (3.x).
#define IDFLAG_BLOCKEDID		0x40000000

// Gives an object ID: a free one, or objectID. Client 0x451e40,
// server 0x10025b2c.
DRESULT sm_AllocateID(CServerMgr *pServerMgr, DLink **ppIDLink, D_WORD objectID)
{
	DLink *pListHead, *pCur;
	DRESULT dResult;
	ObjInfo *pInfo;

	if (objectID == INVALID_OBJECTID)
	{
		// Look for an unblocked ID.
		pListHead = &pServerMgr->m_FreeIDs;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			*ppIDLink = pCur;
			if (!((DDWORD)pCur->m_pData & IDFLAG_BLOCKEDID))
				goto FoundOne;
		}

		// If it didn't find one, make a new one.
		dResult = sm_CreateNewID(pServerMgr, ppIDLink);
		if (dResult != DE_OK)
			return dResult;
	}
	else
	{
		// Make the IDs up to this one.
		while (objectID >= pServerMgr->m_nAllocatedIDs)
		{
			dResult = sm_CreateNewID(pServerMgr, ppIDLink);
			if (dResult != DE_OK)
				return dResult;
		}

		*ppIDLink = sm_FindInFreeList(pServerMgr, objectID);
		if (!*ppIDLink)
		{
			RETURN_ERROR(1, sm_AllocateID, DE_ERROR);
		}
	}

FoundOne:;
	// Unblock the ID.
	(*ppIDLink)->m_pData = (void*)((DDWORD)(*ppIDLink)->m_pData & ~IDFLAG_BLOCKEDID);

	// Take it out of the free list and put it in the allocated list.
	dl_Remove(*ppIDLink);
	dl_Insert(&pServerMgr->m_IDs, *ppIDLink);

	// Make the update infos bigger if necessary.
	if (pServerMgr->m_nAllocatedIDs > pServerMgr->m_nObjInfos)
		pServerMgr->ResizeUpdateInfos(pServerMgr->m_nAllocatedIDs);

	// Clear its object info flags.
	pListHead = &pServerMgr->m_Clients.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pInfo = &((Client*)pCur->m_pData)->m_ObjInfos[(DDWORD)(*ppIDLink)->m_pData];
		pInfo->m_ChangeFlags = 0;
		pInfo->m_nSoundFlags = 0;
	}

	return DE_OK;
}


// Puts the ID back in the free list. Client 0x451fa0, server 0x10025c5c.
void sm_FreeID(CServerMgr *pServerMgr, DLink *pIDLink)
{
	dl_Remove(pIDLink);
	dl_Insert(&pServerMgr->m_FreeIDs, pIDLink);
}


// ----------------------------------------------------------------------- //
// Init and Term.
// ----------------------------------------------------------------------- //

// The packet compression tables.
static char *g_CompressTableNames[2] =		// server 0x10048eac
{
	"Net_G.tbl",
	"Net_UG.tbl"
};

// Client 0x451fd0, server 0x10025c89.
// NEAR: (Client) the same size; /O2 puts two stores of 0 after the
// other three. The server copy is identical.
BOOL CServerMgr::Init()
{
	DDWORD i;

	SetupGlobals();

	if (om_Init(&m_ObjectMgr, FALSE) != DE_OK)
		return FALSE;

	m_pMessageHelper = new CMessageObjectHelper(this);
	if (!m_pMessageHelper)
		return FALSE;

	m_NetMgr.Init("SERVER_PLAYER");
	m_NetMgr.m_pHandler = this;

	m_MoveAbstract = new SMoveAbstract(this);

	dl_TieOff(&m_RemovedObjectHead);
	m_pServerAppHandler = DNULL;
	m_pCurProps = DNULL;
	m_ErrorString[0] = 0;
	m_ObjectMap.SetCacheSize(100);
	m_Unknown_0x378 = 0;
	m_CacheList = DNULL;
	m_CacheListSize = m_CacheListAllocedSize = 0;

	memset(m_SkyObjects, 0xFF, sizeof(m_SkyObjects));

	m_nObjInfos = 200;
	m_nAllocatedIDs = 0;

	m_pGameInfo = DNULL;
	m_GameInfoLen = 0;

	m_State = 1;
	m_ServerFlags = 0;
	m_InternalFlags = 0;

	m_MemoryIO.SetCacheSize(5000);
	m_pWorldData = DNULL;
	g_ObjectMemory = 0;
	m_Unknown_0x324 = m_Unknown_0x328 = 0;

	m_pDemoStream = DNULL;
	m_Unknown_0x80c = m_Unknown_0x810 = m_Unknown_0x814 = 0;

	// Init lists and structure banks and stuff.
	sb_Init2(&m_ObjectListBank, 8, 16, 4);
	sb_Init2(&m_ObjectLinkBank, 8, 128, 64);
	sb_Init2(&m_InterLinkBank, sizeof(InterLink), 32, 32);
	sb_Init2(&m_MessageBank, sizeof(SMessage), 48, 32);
	sb_Init2(&m_MessageNodeBank, 0x18, 32, 16);
	sb_Init2(&m_SoundDataBank, 0x18, 16, 16);
	sb_Init2(&m_SoundTrackBank, 0x58, 16, 16);
	sb_Init2(&m_PropBank, ENGINE_GENERICPROP_SIZE, 16, 16);
	sb_Init2(&m_FileIDInfoBank, 0xa, 32, 32);

	m_SObjBank.SetCacheSize(64);

	dl_TieOff(&m_FreeIDs);
	dl_TieOff(&m_IDs);
	dl_InitList(&m_Objects);
	dl_InitList(&m_Clients);
	dl_InitList(&m_ClientReferences);
	dl_InitList(&m_SoundDataList);
	dl_InitList(&m_SoundTrackList);
	m_Unknown_0x43c = 0;

	VEC_SET(m_SkyDef.m_Min, -10.0f, -10.0f, -10.0f);
	m_Unknown_0x1a0 = 0;
	m_Unknown_0x1a4 = 0;
	VEC_SET(m_SkyDef.m_Max, 10.0f, 10.0f, 10.0f);
	m_pUnknownStream = DNULL;
	m_nTargetTimeSteps = 0;
	m_FrameCode = 0;
	VEC_INIT(m_SkyDef.m_ViewMin);
	VEC_INIT(m_SkyDef.m_ViewMax);

	m_FrameTime = 0.0f;
	m_LastServerFPS = 0.0f;
	m_TargetTimeBase = 0.0f;
	m_TargetTime = 0.0f;
	m_GameTimeBase = 0.0f;
	m_GameTime = 0.0f;
	m_TrueFrameTime = 0.0f;
	m_TrueLastTime = 0.0f;
	m_TimeOffset = 0.0f;

	m_hNameTable = hs_CreateHashTable(500, 2);
	m_hUnknownTable = hs_CreateHashTable(100, 1);

	sm_InitConsoleCommands(this, &m_ConsoleState);

	m_pServerDE = si_CreateServerDE(this);

	sfm_Init(&m_FileMgr, this);

	m_ClassMgr.Init(this);
	m_StringHolder.SetAllocSize(300);

	// Load the packet compression tables.
	for (i=0; i < 2; i++)
	{
		m_pCompressStreams[i] = DNULL;
		m_pCompressTables[i] = DNULL;

		m_pCompressStreams[i] = streamsim_OpenFile(g_CompressTableNames[i]);
		if (m_pCompressStreams[i])
		{
			m_pCompressTables[i] = new CCompressTable;
			if (m_pCompressTables[i])
			{
				if (!m_pCompressTables[i]->Load(m_pCompressStreams[i]))
				{
					delete m_pCompressTables[i];
					m_pCompressTables[i] = DNULL;
				}
			}
		}
		else
		{
			dsi_PrintToConsole("Unable to find %s, packets won't be compressed.", g_CompressTableNames[i]);
		}
	}

	m_pCollisionInfo = DNULL;

	InitServerNetHandlers();

	return TRUE;
}


// Client 0x452410, server 0x100260a2.
void CServerMgr::Term()
{
	DLink *pListHead, *pCur, *pNext;
	DDWORD i;

	SetupGlobals();

	// Shut down the world if it's running.
	DoEndWorld(FALSE);

	sm_StopDemoRecording(this);

	// Free the game info.
	dfree(m_pGameInfo);
	m_pGameInfo = DNULL;
	m_GameInfoLen = 0;

	// Remove all the clients.
	pListHead = &m_Clients.m_Head;
	pCur = pListHead->m_pNext;
	while (pCur != pListHead)
	{
		pNext = pCur->m_pNext;
		sm_KickClient(this, (Client*)pCur->m_pData);
		pCur = pNext;
	}
	dl_InitList(&m_Clients);

	m_NetMgr.Term();

	// All the objects better be cleared out.
	sm_RemoveAllObjectsFromWorld(this, TRUE);

	// Delete the sound data and instances.
	sm_RemoveAllSounds(this);

	// Free all the IDs.
	for (pCur=m_FreeIDs.m_pNext; pCur != &m_FreeIDs; pCur=pNext)
	{
		pNext = pCur->m_pNext;
		g_DLinkBank.Free(pCur);
	}
	dl_TieOff(&m_FreeIDs);

	m_nAllocatedIDs = 0;
	m_ObjectMap.Term();

	// Delete the world.
	if (m_pWorldData)
	{
		w_DeleteWorld(m_pWorldData);
		m_pWorldData = DNULL;
	}

	sm_TermObjects(this);

	hs_DestroyHashTable(m_hUnknownTable);
	m_hUnknownTable = DNULL;

	m_ClassMgr.Term();

	sm_EmptyConsoleFn();
	sm_TermConsoleCommands(&m_ConsoleState);

	// Whine about all the strings they didn't free.
	str_ShowAllStringsAllocated(sm_StringWhine, DNULL);

	// Get rid of the file trees.
	sfm_Term(&m_FileMgr);

	// Get rid of the struct banks.
	sb_Term(&m_ObjectListBank);
	sb_Term(&m_ObjectLinkBank);
	sb_Term(&m_InterLinkBank);
	sb_Term(&m_MessageBank);
	sb_Term(&m_MessageNodeBank);
	sb_Term(&m_SoundDataBank);
	sb_Term(&m_SoundTrackBank);
	sb_Term(&m_PropBank);
	sb_Term(&m_FileIDInfoBank);

	m_SObjBank.Term();

	hs_DestroyHashTable(m_hNameTable);
	m_hNameTable = DNULL;

	// Free the cache list.
	if (m_CacheList)
	{
		dfree(m_CacheList);
		m_CacheList = DNULL;
	}
	m_CacheListSize = m_CacheListAllocedSize = 0;

	// Shut down the object manager.
	om_Term(&m_ObjectMgr);

	if (m_MoveAbstract)
	{
		delete m_MoveAbstract;
		m_MoveAbstract = DNULL;
	}

	if (m_pServerDE)
	{
		delete m_pServerDE;
		m_pServerDE = DNULL;
	}

	for (i=0; i < 2; i++)
	{
		if (m_pCompressStreams[i])
		{
			m_pCompressStreams[i]->Release();
			m_pCompressStreams[i] = DNULL;
		}

		if (m_pCompressTables[i])
		{
			delete m_pCompressTables[i];
			m_pCompressTables[i] = DNULL;
		}
	}

	if (m_pUnknownStream)
	{
		m_pUnknownStream->Release();
		m_pUnknownStream = DNULL;
	}

	if (m_pMessageHelper)
	{
		delete m_pMessageHelper;
		m_pMessageHelper = DNULL;
	}

	m_pServerAppHandler = DNULL;
	g_pServerMgr = DNULL;
	g_pClassMgr = DNULL;
}


// Removes all the objects (with bRemoveStatic FALSE, not the objects
// of CF_STATIC classes). Client 0x452700, server 0x10026353.
// RETAIL BUG: the loop reads the head of the list each time. When
// bRemoveStatic is FALSE and the first object is CF_STATIC, the object
// stays in the list and the loop does not stop.
// NEAR: (Client) the same size; retail puts the CF_STATIC test in a
// different block order. The server copy is identical.
void sm_RemoveAllObjectsFromWorld(CServerMgr *pServerMgr, BOOL bRemoveStatic)
{
	DLink *pCur;
	SObjData *sd;

	pServerMgr->m_InternalFlags |= 1;
	sm_RemoveObjectsThatNeedToGetRemoved(pServerMgr);

	pCur = pServerMgr->m_Objects.m_Head.m_pNext;
	while (pCur != &pServerMgr->m_Objects.m_Head)
	{
		sd = ((LTObject*)pCur->m_pData)->sd;
		if (bRemoveStatic || !(sd->m_pClass->m_ClassFlags & CF_STATIC))
			sm_RemoveObjectFromWorld(pServerMgr, sd->m_pObject);

		pCur = pServerMgr->m_Objects.m_Head.m_pNext;
	}

	pServerMgr->m_InternalFlags &= ~1;
}


// Client 0x452770, server 0x100263ad.
static void sm_StringWhine(char *pString)
{
	dsi_PrintToConsole("Unfreed (server) string: %s", pString);
}


// ----------------------------------------------------------------------- //
// The ServerInterface functions.
// ----------------------------------------------------------------------- //

// Adds a net driver. Client 0x452790. Not in server.dll (not used:
// the linker removed it).
BOOL CServerMgr::Listen(char *pDriverInfo, char *pListenInfo)
{
	CBaseDriver *pDriver;

	SetupGlobals();

	pDriver = m_NetMgr.AddDriver(pDriverInfo);
	if (!pDriver)
	{
		sm_SetupError(this, DE_ERRORINITTINGNETDRIVER, pDriverInfo);
		return FALSE;
	}

	dsi_PrintToConsole("Listening on driver: %s", pDriverInfo);
	return TRUE;
}


// Moves a net driver from its net manager to this one. Client 0x4527e0.
// Not in server.dll (not used: the linker removed it).
// NEAR: retail calls the out of line CMoArray::Insert (Client
// 0x426900) for Append; our compiler expands it (201 bytes more).
BOOL CServerMgr::TransferNetDriver(CBaseDriver *pDriver)
{
	DDWORD index;

	index = pDriver->m_pNetMgr->m_Drivers.FindElement(pDriver);
	if (index != BAD_INDEX)
		pDriver->m_pNetMgr->m_Drivers.Remove(index);

	m_NetMgr.m_Drivers.Append(pDriver);
	m_NetMgr.m_pMainDriver = pDriver;
	pDriver->m_pNetMgr = &m_NetMgr;
	return TRUE;
}


// Adds the resource trees and loads the server binaries. Client
// 0x452930, server 0x100263be.
BOOL CServerMgr::AddResources(char **pResources, DDWORD nResources)
{
	TreeType treeTypes[50];
	int nTreesLoaded;

	SetupGlobals();

	if (nResources == 0)
	{
		sm_SetupError(this, LT_NOGAMERESOURCES);
		return FALSE;
	}

	sfm_AddResources(&m_FileMgr, pResources, nResources, treeTypes, &nTreesLoaded);

	// Must at least have loaded one tree.
	if (nTreesLoaded == 0)
	{
		sm_SetupError(this, DE_CANTLOADGAMERESOURCES, pResources[0]);
		return FALSE;
	}

	return LoadServerBinaries(&m_ClassMgr) == DE_OK;
}


// Client 0x4529d0, server 0x10026432.
void CServerMgr::SetGameInfo(void *pData, DDWORD dataLen)
{
	dfree(m_pGameInfo);
	m_pGameInfo = dalloc(dataLen);
	if (m_pGameInfo)
	{
		memcpy(m_pGameInfo, pData, dataLen);
		m_GameInfoLen = dataLen;
	}
}


// Server 0x10026474. Not in Client.exe (not used: the linker removed it).
int CServerMgr::GetNumClients()
{
	return m_Clients.m_nElements;
}


// Server 0x1002647b. Not in Client.exe (not used: the linker removed it).
BOOL CServerMgr::GetClientName(int index, char *pName, int maxChars)
{
	DLink *pCur;

	SetupGlobals();

	pName[0] = 0;
	if (index < (int)m_Clients.m_nElements)
	{
		pCur = m_Clients.m_Head.m_pNext;
		while (index > 0)
		{
			pCur = pCur->m_pNext;
			--index;
		}

		InternalGetClientName((Client*)pCur->m_pData, pName, maxChars);
		return TRUE;
	}

	return FALSE;
}


// Server 0x100264c0. Not in Client.exe (not used: the linker removed it).
BOOL CServerMgr::GetClientInfo(int index, ClientInfo *pInfo)
{
	DLink *pCur;
	Client *pClient;

	if (!pInfo)
		return FALSE;

	SetupGlobals();

	if (index < (int)m_Clients.m_nElements)
	{
		pCur = m_Clients.m_Head.m_pNext;
		while (index > 0)
		{
			pCur = pCur->m_pNext;
			--index;
		}

		pClient = (Client*)pCur->m_pData;
		InternalGetClientName(pClient, pInfo->m_sName, MAX_CLIENTINFO_NAME);
		pInfo->m_ClientID = pClient->m_ClientID;

		pInfo->m_Ping = -1.0f;
		if (pClient->m_ConnectionID)
			pInfo->m_Ping = *(float*)&pClient->m_ConnectionID->m_Unknown8c;

		return TRUE;
	}

	return FALSE;
}


// Server 0x1002652d. Not in Client.exe (not used: the linker removed it).
BOOL CServerMgr::BootClient(DDWORD dwClientID)
{
	DLink *pCur;
	Client *pClient;

	for (pCur=m_Clients.m_Head.m_pNext; pCur != &m_Clients.m_Head; pCur=pCur->m_pNext)
	{
		pClient = (Client*)pCur->m_pData;
		if (pClient->m_ClientID == dwClientID)
		{
			m_NetMgr.Disconnect(pClient->m_ConnectionID, DISCONNECTREASON_KICKED);
			return TRUE;
		}
	}

	return FALSE;
}


// ----------------------------------------------------------------------- //
// The update.
// ----------------------------------------------------------------------- //

// Clears the list of changed objects. Client 0x452a20, server 0x10026573.
void sm_ClearChangedObjectList(CServerMgr *pServerMgr)
{
	LTObject *pCur;

	pCur = pServerMgr->m_ChangedObjectHead;
	while (pCur)
	{
		pCur->sd->m_ChangeFlags = 0;
		pCur = pCur->sd->m_pChangedNext;
	}

	pServerMgr->m_ChangedObjectHead = DNULL;
}


// Clears the list of changed sound tracks. Client 0x452a60, server
// 0x100265a0.
void sm_ClearChangedSoundTrackList(CServerMgr *pServerMgr)
{
	CSoundTrack *pCur;

	pCur = (CSoundTrack*)pServerMgr->m_Unknown_0x450;
	while (pCur)
	{
		pCur->m_wChangeFlags = 0;
		pCur = pCur->m_pChangedNext;
	}

	pServerMgr->m_Unknown_0x450 = 0;
}


// Updates the objects (and counts the ticks of each class if
// ShowClassTicks is set). Client 0x452a90, server 0x100265c2.
void CServerMgr::UpdateObjects()
{
	DLink *pListHead, *pCur;
	LTObject *pObj;
	CClassData *pClassData;
	Counter cntTicks(0);
	int i;
	DDWORD totalTicks, totalUpdated, nObjects;

	// Clear the tick counts of each class.
	if (g_CV_ShowClassTicks)
	{
		for (i=0; i < m_ClassMgr.m_nClassDatas; i++)
		{
			m_ClassMgr.m_ClassDatas[i].m_Unknown_0x2c[0] = 0;
			m_ClassMgr.m_ClassDatas[i].m_Unknown_0x2c[1] = 0;
			m_ClassMgr.m_ClassDatas[i].m_Unknown_0x2c[2] = 0;
		}
	}

	// Call the object update functions.
	pListHead = &m_Objects.m_Head;
	pCur = pListHead->m_pNext;
	while (pCur != pListHead)
	{
		pObj = (LTObject*)pCur->m_pData;
		pCur = pCur->m_pNext;

		// The inactive objects are at the end: stop at the first one.
		if (pObj->m_InternalFlags & IFLAG_INACTIVE_MASK)
			break;

		if (pObj->m_InternalFlags & IFLAG_INWORLD)
		{
			if (g_CV_AutoDeactivate && m_pWorldData->m_pWorldBsp->m_LeafListDataSize > 0 &&
				pObj->sd->m_DeactivationTimer > 0.0f)
			{
				pObj->sd->m_DeactivationTimer -= m_FrameTime;
				if (pObj->sd->m_DeactivationTimer <= 0.0f)
				{
					sm_SetObjectStateFlags(this, pObj, (pObj->m_InternalFlags & (IFLAG_INACTIVE|IFLAG_INACTIVE_TOUCH)) | IFLAG_INACTIVE_UNKNOWN);
					continue;
				}
			}

			if (g_CV_ShowClassTicks)
			{
				pClassData = (CClassData*)pObj->sd->m_pClass->m_pInternal[m_ClassMgr.m_ClassIndex];
				cnt_StartCounter(cntTicks);
				FullObjectUpdate(this, pObj);
				pClassData->m_Unknown_0x2c[0] += cnt_EndCounter(cntTicks);
				pClassData->m_Unknown_0x2c[1]++;
			}
			else
			{
				FullObjectUpdate(this, pObj);
			}
		}
	}

	// Show the class tick counts.
	if (g_CV_ShowClassTicks)
	{
		nObjects = 0;
		for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		{
			pObj = (LTObject*)pCur->m_pData;
			pClassData = (CClassData*)pObj->sd->m_pClass->m_pInternal[m_ClassMgr.m_ClassIndex];
			pClassData->m_Unknown_0x2c[2]++;
			nObjects++;
		}

		totalUpdated = 0;
		totalTicks = 0;
		dsi_PrintToConsole("-------- Class Ticks --------");

		for (i=0; i < m_ClassMgr.m_nClassDatas; i++)
		{
			if (m_ClassMgr.m_ClassDatas[i].m_Unknown_0x2c[0])
			{
				pClassData = &m_ClassMgr.m_ClassDatas[i];
				dsi_PrintToConsole("Class '%s' (%d updated / %d total): %d ticks", pClassData->m_pClass->m_ClassName,
					pClassData->m_Unknown_0x2c[1], pClassData->m_Unknown_0x2c[2], pClassData->m_Unknown_0x2c[0]);

				totalTicks += pClassData->m_Unknown_0x2c[0];
				totalUpdated += pClassData->m_Unknown_0x2c[1];
			}
		}

		dsi_PrintToConsole("-------- Total Ticks: %d, Total Updated: %d, Total Objects: %d --------",
			totalTicks, totalUpdated, nObjects);
	}
}


// After the objects updated: updates the client states, merges the
// change flags, removes the removed objects and updates the clients
// in the world. Client 0x452cc0, server 0x100267c0.
void sm_FinishUpdateFrame(CServerMgr *pServerMgr)
{
	// Get the clients that wait into the world.
	sm_UpdateClientStates(pServerMgr);

	// Set the client change flags from the object change flags.
	sm_MergeClientChangeLists(pServerMgr);

	// Remove the objects that got removed.
	while (pServerMgr->m_RemovedObjectHead.m_pNext != &pServerMgr->m_RemovedObjectHead)
		sm_RemoveObjectsThatNeedToGetRemoved(pServerMgr);

	// Update the clients in the world.
	sm_UpdateClientsInWorld(pServerMgr);
}


// Client 0x452d10, server 0x100267f8.
void sm_UpdateClientStates(CServerMgr *pServerMgr)
{
	DLink *pListHead, *pCur;

	pListHead = &pServerMgr->m_Clients.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		sm_UpdateClientState(pServerMgr, (Client*)pCur->m_pData);
}


// Client 0x452d40, server 0x10026823.
void sm_UpdateClientsInWorld(CServerMgr *pServerMgr)
{
	DLink *pListHead, *pCur;

	pListHead = &pServerMgr->m_Clients.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		sm_UpdateClientInWorld(pServerMgr, (Client*)pCur->m_pData);
}


// Merges the change flags of the changed objects and sound tracks into
// each client's object infos. Client 0x452d70, server 0x1002684e.
// NEAR: (server) the same size; esi and edi are swapped. (Client)
// retail reads the ID of the sound track as 32 bits and masks it with
// 0xFFFF; ours reads 16 bits. The server form gives the server match.
void sm_MergeClientChangeLists(CServerMgr *pServerMgr)
{
	DLink *pCurClient;
	Client *pClient;
	LTObject *pObj;
	CSoundTrack *pSoundTrack;

	for (pCurClient=pServerMgr->m_Clients.m_Head.m_pNext; pCurClient != &pServerMgr->m_Clients.m_Head; pCurClient=pCurClient->m_pNext)
	{
		pClient = (Client*)pCurClient->m_pData;
		if (pClient->m_State != CLIENT_INWORLD)
			continue;

		// For each object.
		pObj = pServerMgr->m_ChangedObjectHead;
		while (pObj)
		{
			pClient->m_ObjInfos[pObj->m_ObjectID].m_ChangeFlags |= pObj->sd->m_ChangeFlags;
			pObj = pObj->sd->m_pChangedNext;
		}

		// For each sound track.
		pSoundTrack = (CSoundTrack*)pServerMgr->m_Unknown_0x450;
		while (pSoundTrack)
		{
			pClient->m_ObjInfos[(D_WORD)(DDWORD)pSoundTrack->m_pIDLink->m_pData].m_ChangeFlags |= pSoundTrack->m_wChangeFlags;
			pSoundTrack = pSoundTrack->m_pChangedNext;
		}
	}

	sm_ClearChangedObjectList(pServerMgr);
	sm_ClearChangedSoundTrackList(pServerMgr);
}


// Client 0x452e20, server 0x100268e2.
void CServerMgr::UpdateSounds(float fDeltaTime)
{
	DLink *pCur, *pNext;
	CSoundTrack *pSoundTrack;

	for (pCur=m_SoundTrackList.m_Head.m_pNext; pCur != &m_SoundTrackList.m_Head; pCur=pNext)
	{
		pSoundTrack = (CSoundTrack*)pCur->m_pData;
		if (!pSoundTrack)
			return;

		pNext = pCur->m_pNext;

		// A sound to remove with no clients: no update.
		if (pSoundTrack->m_Unknown_0x10 && pSoundTrack->m_nClientRefs == 0)
			continue;

		pSoundTrack->Update(fDeltaTime);
	}
}


// Client 0x452e60, server 0x1002691c.
void CServerMgr::RemoveSounds()
{
	DLink *pCur, *pNext;
	CSoundTrack *pSoundTrack;
	LTObject *pObj;

	for (pCur=m_SoundTrackList.m_Head.m_pNext; pCur != &m_SoundTrackList.m_Head; pCur=pNext)
	{
		pSoundTrack = (CSoundTrack*)pCur->m_pData;
		if (!pSoundTrack)
			return;

		pNext = pCur->m_pNext;

		if (pSoundTrack->m_Unknown_0x10 && pSoundTrack->m_nClientRefs == 0)
		{
			// Remove the links to objects.
			if ((pSoundTrack->m_dwFlags & PLAYSOUND_ATTACHED) && pSoundTrack->GetObject())
			{
				pObj = pSoundTrack->GetObject();
				if (pObj)
					DisconnectLinks(this, pObj, pSoundTrack);
			}

			dl_RemoveAt(&m_SoundTrackList, &pSoundTrack->m_Link);
			pSoundTrack->Term();
			sb_Free(&m_SoundTrackBank, pSoundTrack);
		}
	}
}


// Runs one server frame: the network, the time steps, the objects.
// FALSE if the network fails. Client 0x452ef0, server 0x100269b7.
// NEAR: (Client) the same size; one instruction is different in the
// FP code. The server copy is identical.
BOOL CServerMgr::Update(long flags, float curTime)
{
	int nSteps, nUpdates, i;
	DDWORD nTargetSteps;
	float stepTime;
	ServerShellDE *pShell;

	// Show how well the packets compress.
	if (g_CV_ShowCompressionRatios)
	{
		if (m_pCompressTables[0])
		{
			dsi_PrintToConsole("Guaranteed ratio: %.3f",
				(float)m_pCompressTables[0]->m_Unknown_0x0[0] / m_pCompressTables[0]->m_Unknown_0x0[1]);
		}

		if (m_pCompressTables[1])
		{
			dsi_PrintToConsole("Unguaranteed ratio: %.3f",
				(float)m_pCompressTables[1]->m_Unknown_0x0[0] / m_pCompressTables[1]->m_Unknown_0x0[1]);
		}
	}

	// The true frame time.
	curTime += m_TimeOffset;
	m_TrueFrameTime = curTime - m_TrueLastTime;
	m_TrueLastTime = curTime;

	SetupGlobals();

	m_NetMgr.Update("Server: ", curTime, TRUE);

	// Reset the counters.
	g_Ticks_MoveObject = 0;
	g_SphereFindTime = 0.0f;
	g_nMoveObjectCalls = 0;
	g_Ticks_Intersect = 0;
	g_nIntersectCalls = 0;
	g_SphereFindTicks = 0;
	g_SphereFindCount = 0;

	if (ProcessIncomingPackets(this) != DE_OK)
		return FALSE;

	if (m_State == SERV_RUNNINGWORLD)
	{
		if ((flags & UPDATEFLAG_NONACTIVE) || (m_ServerFlags & SS_PAUSED))
		{
			// Keep the clock. The game time does not move.
			m_TrueLastTime = curTime;

			// Update the clients that get in.
			sm_UpdateClientStates(this);
		}
		else
		{
			// Do the game time steps.
			if (g_ServerFPS != m_LastServerFPS)
			{
				m_nTargetTimeSteps = 0;
				m_GameTimeBase = m_GameTime;
				m_TargetTimeBase = m_TargetTime;
				m_FrameCode = 0;
			}

			nSteps = 0;
			m_LastServerFPS = g_ServerFPS;
			nTargetSteps = m_nTargetTimeSteps;
			stepTime = 1.0f / g_ServerFPS;
			m_FrameTime = g_ServerTimeScale * stepTime;
			m_TargetTime = (float)nTargetSteps * stepTime + m_TargetTimeBase;

			nUpdates = (int)((curTime - m_TargetTime) / stepTime);
			if (nUpdates < 0)
				nUpdates = 0;

			// One update with the true frame time (in limits).
			m_FrameTime = m_TrueFrameTime;
			nSteps = 1;
			m_FrameTime = DCLAMP(m_FrameTime, 0.01f, 0.2f);
			m_GameTime += m_FrameTime;

			// Demo playback.
			if ((m_InternalFlags & SIF_DEMOPLAYBACK) && (m_InternalFlags & SIF_DEMOUNKNOWN))
			{
				sm_ReadDemoFrame(this, &nSteps);
				if (!(m_InternalFlags & SIF_DEMOPLAYBACK))
				{
					pShell = m_ClassMgr.m_pServerShell;
					pShell->OnPlaybackFinish(pShell);
					return TRUE;
				}
			}

			sm_WriteDemoFrame(this, nSteps);

			for (i=0; i < nSteps; i++)
			{
				// Update the sounds that the server controls.
				UpdateSounds(m_FrameTime);

				if ((m_InternalFlags & SIF_DEMOPLAYBACK) && !(m_InternalFlags & SIF_DEMOUNKNOWN))
				{
					while (m_Unknown_0x21c == 0)
					{
						sm_ReadDemoFrame(this, (int*)&m_Unknown_0x21c);
						if (!(m_InternalFlags & SIF_DEMOPLAYBACK))
						{
							pShell = m_ClassMgr.m_pServerShell;
							pShell->OnPlaybackFinish(pShell);
							return TRUE;
						}
					}

					m_Unknown_0x21c--;
				}

				// Update the server shell.
				if (m_ClassMgr.m_pServerShell)
					m_ClassMgr.m_pServerShell->Update(m_ClassMgr.m_pServerShell, m_FrameTime);

				// Update the objects.
				UpdateObjects();
				m_FrameCode++;

				m_TrueFrameTime = 0.0f;
			}

			m_nTargetTimeSteps += nUpdates;
			m_TargetTime = (float)m_nTargetTimeSteps * stepTime + m_TargetTimeBase;
		}

		// Finish the frame.
		sm_FinishUpdateFrame(this);

		// After the client update: it can end a looping sound before
		// it removes it from the client.
		RemoveSounds();
	}

	if (g_CV_ShowGameTime)
		dsi_PrintToConsole("Game time: %.2f", m_GameTime);

	if (g_CV_ShowSphereFindTicks)
	{
		dsi_PrintToConsole("ServerDE::FindObjectsTouchingSphere ticks: %d", g_SphereFindTicks);
		dsi_PrintToConsole("ServerDE::FindObjectsTouchingSphere count: %d", g_SphereFindCount);
	}

	return TRUE;
}


// Client 0x4532b0, server 0x10026d1a.
void CServerMgr::SetupGlobals()
{
	g_pServerMgr = this;
	g_pClassMgr = &m_ClassMgr;
}


// Server 0x10026d2d (Client.exe folds it).
int CServerMgr::GetErrorCode()
{
	return m_LastErrorCode;
}


// Server 0x10026d31 (Client.exe folds it).
void CServerMgr::GetErrorString(char *pStr, int maxLen)
{
	strncpy(pStr, m_ErrorString, maxLen);
}


#ifndef LT_SERVER_BUILD
// clientmgr.cpp's range (Client.exe only; names ours).
DDWORD	cm_GetUnknown_0xd28();				// Client 0x410f50: a value of the client manager
void	cm_LoadWorldHook(int percent);		// Client 0x411040
void	cm_TouchClientModels();				// Client 0x411060: sets MODELFLAG_CACHED in the models of the client objects
#endif

// The load callback of the world. Client 0x4532f0. server.dll: an
// empty function (folded with other empty functions, 0x1001d6f4).
static void sm_LoadWorldCallback(int percent)
{
#ifndef LT_SERVER_BUILD
	cm_LoadWorldHook(0);
#endif
}


// Client 0x453300, server 0x10026d48.
DRESULT CServerMgr::LoadWorld(DStream *pStream, char *pWorldName)
{
	WorldLoadInfo loadInfo;
	DDWORD i;

	if (m_pWorldData)
	{
		w_DeleteWorld(m_pWorldData);
		m_pWorldData = DNULL;
	}

	pStream->SeekTo(0);

	memset(&loadInfo, 0, sizeof(loadInfo));
	loadInfo.m_pStream = pStream;
	loadInfo.m_ppWorld = &m_pWorldData;
#ifdef LT_SERVER_BUILD
	loadInfo.m_Unknown_0x4 = 0;
#else
	loadInfo.m_Unknown_0x4 = cm_GetUnknown_0xd28();
#endif
	loadInfo.m_pCallback = sm_LoadWorldCallback;

	if (w_LoadWorld(&loadInfo) != DE_OK)
	{
		sm_SetupError(this, DE_INVALIDWORLDFILE, pWorldName);
		RETURN_ERROR_PARAM(1, CServerMgr::LoadWorld, DE_INVALIDWORLDFILE, pWorldName);
	}

	// The textures are used files.
	for (i=0; i < m_pWorldData->m_pWorldBsp->m_nTextures; i++)
		sfm_AddUsedFile(&m_FileMgr, m_pWorldData->m_pWorldBsp->m_TextureNames[i], 0, DNULL);

	m_Unknown_0x1a0 = 1;
	return DE_OK;
}


// ----------------------------------------------------------------------- //
// The objects.
// ----------------------------------------------------------------------- //

// The update infos of each client: one for each ID, and 40 more.
// Client 0x453410, server 0x10026e2c.
void CServerMgr::ResizeUpdateInfos(DDWORD nAllocatedIDs)
{
	DLink *pCur;
	Client *pClient;
	ObjInfo *pNew;

	for (pCur=m_Clients.m_Head.m_pNext; pCur != &m_Clients.m_Head; pCur=pCur->m_pNext)
	{
		pClient = (Client*)pCur->m_pData;

		pNew = (ObjInfo*)dalloc(sizeof(ObjInfo) * (nAllocatedIDs + UPDATEINFO_CACHESIZE));
		memcpy(pNew, pClient->m_ObjInfos, sizeof(ObjInfo) * m_nObjInfos);
		memset(&pNew[m_nObjInfos], 0, sizeof(ObjInfo) * UPDATEINFO_CACHESIZE);

		dfree(pClient->m_ObjInfos);
		pClient->m_ObjInfos = pNew;
	}

	m_nObjInfos = nAllocatedIDs + UPDATEINFO_CACHESIZE;
}


// Makes and sets up the SObjData of an object. Client 0x4534e0,
// server 0x10026ec1.
// NEAR: (server) retail stores m_hName = 0 after the test of the first
// character of the name; ours stores it before the test. (Client) the
// same, and the Client order of two other stores is different.
DRESULT sm_CreateServerData(CServerMgr *pServerMgr, ObjectCreateStruct *pStruct, ClassDef *pClass,
	LTObject *pObject, LPBASECLASS pBaseClass, SObjData **ppData)
{
	SObjData *pRet;

	*ppData = DNULL;

	pRet = pServerMgr->m_SObjBank.Allocate();
	if (!pRet)
	{
		RETURN_ERROR(1, sm_CreateServerData, DE_TRIEDTOREMOVECLIENTOBJECT);
	}

	// Init all the data.
	pRet->m_pObject = DNULL;
	pRet->m_pClass = pClass;
	pRet->m_pSkinFile = DNULL;
	pRet->m_pModelFile = DNULL;
	pRet->m_pClient = DNULL;
	pRet->m_NextUpdate = pStruct->m_NextUpdate;
	pRet->m_DeactivationTime = pStruct->m_fDeactivationTime;
	pRet->m_DeactivationTimer = pStruct->m_fDeactivationTime;
	pRet->m_cSpecialEffectMsg = (CPacket*)DNULL;
	pRet->m_pIDLink = DNULL;
	pRet->m_ChangeFlags = 0;
	pRet->m_NetFlags = 0;

	pObject->m_RadiusSqr = 1.0f;
	pObject->m_Radius = 1.0f;

	// Add its name to the hash table.
	pRet->m_hName = DNULL;
	if (pStruct->m_Name[0] != 0)
	{
		pRet->m_hName = hs_AddElement(pServerMgr->m_hNameTable, pStruct->m_Name, strlen(pStruct->m_Name)+1);
		hs_SetElementUserData((HHashElement*)pRet->m_hName, pObject);
	}

	dl_TieOff(&pRet->m_Links);
	dl_AddHead(&pServerMgr->m_Objects, &pRet->m_ListLink, pObject);

	*ppData = pRet;
	return DE_OK;
}


// Frees the SObjData of an object. Client 0x453640, server 0x10026fd2.
DRESULT sm_DestroyServerData(CServerMgr *pServerMgr, LTObject *pObject)
{
	ClientRef *pClientRef;

	// Free its game object.
	sm_FreeObjectScript(pServerMgr, pObject);

	// Take its name out of the hash table.
	if (pObject->sd->m_hName)
		hs_RemoveElement(pServerMgr->m_hNameTable, (HHashElement*)pObject->sd->m_hName);

	// If it has a client ref, get rid of it.
	if (pObject->m_InternalFlags & IFLAG_HASCLIENTREF)
	{
		pClientRef = sm_FindClientRefFromObject(pServerMgr, pObject);
		if (pClientRef)
		{
			dl_RemoveAt(&pServerMgr->m_ClientReferences, &pClientRef->m_Link);
			dfree(pClientRef);
		}
	}

	// Break all links.
	BreakInterLinks(pServerMgr, pObject, LINKTYPE_INTERLINK, TRUE);
	BreakInterLinks(pServerMgr, pObject, LINKTYPE_CONTAINER, FALSE);
	BreakInterLinks(pServerMgr, pObject, LINKTYPE_SOUND, FALSE);

	dl_RemoveAt(&pServerMgr->m_Objects, &pObject->sd->m_ListLink);
	pServerMgr->m_SObjBank.Free(pObject->sd);
	return DE_OK;
}


// Frees the game object of an object. Client 0x453720, server 0x10027098.
void sm_FreeObjectScript(CServerMgr *pServerMgr, LTObject *pObject)
{
	if (pObject->sd && pObject->sd->m_pObject)
	{
		sm_FreeObjectOfClass(pServerMgr, pObject->sd->m_pClass, pObject->sd->m_pObject);
		pObject->sd->m_pObject = DNULL;
	}
}


// Makes the engine object of a game object and puts it in the world.
// Client 0x453770, server 0x100270ca.
DRESULT sm_AddObjectToWorld(CServerMgr *pServerMgr, LPBASECLASS pBaseClass, ClassDef *pClass,
	ObjectCreateStruct *pStruct, D_WORD objectID, float initialUpdateReason, LTObject **ppOut)
{
	LTObject *pObject;
	DLink *pIDLink;
	DRESULT dResult;
	ObjectMgr *pObjectMgr;
	DDWORD newID;

	*ppOut = DNULL;

	if (!pServerMgr->m_Unknown_0x1a0)
	{
		RETURN_ERROR(1, sm_AddObjectToWorld, DE_NOTINWORLD);
	}

	// Make the object.
	pObjectMgr = &pServerMgr->m_ObjectMgr;
	dResult = om_CreateObject(pObjectMgr, pStruct, &pObject);
	if (dResult != DE_OK)
		return dResult;

	pBaseClass->m_hObject = pObject;

	dResult = sm_CreateServerData(pServerMgr, pStruct, pClass, pObject, pBaseClass, &pObject->sd);
	if (dResult != DE_OK)
	{
		om_DestroyObject(pObjectMgr, pObject);
		return dResult;
	}

	// Init the extra data (model, world model, sprite...).
	dResult = sm_InitExtraData(pServerMgr, pObject, pStruct);
	if (dResult != DE_OK)
	{
		sm_DestroyServerData(pServerMgr, pObject);
		om_DestroyObject(pObjectMgr, pObject);
		return dResult;
	}

	// Get an ID.
	dResult = sm_AllocateID(pServerMgr, &pIDLink, objectID);
	if (dResult != DE_OK)
	{
		sm_DestroyServerData(pServerMgr, pObject);
		om_DestroyObject(pObjectMgr, pObject);
		return dResult;
	}

	pObject->m_InternalFlags = IFLAG_INWORLD | IFLAG_APPLYPHYSICS;

	// Give it the ID.
	pObject->sd->m_pIDLink = pIDLink;
	newID = (DDWORD)pIDLink->m_pData;
	pObject->m_ObjectID = (D_WORD)newID;
	pServerMgr->m_ObjectMap[pObject->m_ObjectID].m_nRecordType = 1;
	pServerMgr->m_ObjectMap[pObject->m_ObjectID].m_pRecordData = pObject;

	// Last: if an error returns, the caller frees the game object.
	pObject->sd->m_pObject = pBaseClass;

	// Transform it if it's a world model.
	if (pObject->m_ObjectType == OT_WORLDMODEL || pObject->m_ObjectType == OT_CONTAINER)
		InitialWorldModelRotate(pObject);

	// Add it to the BSP.
	sm_UpdateObjectBBox(pServerMgr, pObject);

	// Its initial update.
	pClass->m_EngineMessageFn(pBaseClass, MID_INITIALUPDATE, pStruct, initialUpdateReason);

	// Its initial change flags.
	SetObjectChangeFlags(pServerMgr, pObject, sm_GetNewObjectChangeFlags(pServerMgr, pObject));

	g_ObjectMemory += sizeof(LTObject) + sizeof(SObjData);
	*ppOut = pObject;
	return DE_OK;
}


// Removes the object from the world. Client 0x453a50, server 0x10027275.
DRESULT sm_RemoveObjectFromWorld(CServerMgr *pServerMgr, LPBASECLASS pBaseClass)
{
	LTObject *pObject, *pChild;
	Attachment *pAttachment;

	pObject = pBaseClass->m_hObject;
	if (!pObject)
	{
		RETURN_ERROR(1, sm_RemoveObjectFromWorld, DE_ERROR);
	}

	// Not a client object.
	if (pObject->sd)
	{
		pObject->m_InternalFlags |= IFLAG_OBJECTGOINGAWAY;

		// Tell the attached children (not when all the objects go).
		if (~pServerMgr->m_InternalFlags & SIF_REMOVINGALLOBJECTS)
		{
			for (pAttachment=pObject->m_Attachments; pAttachment; pAttachment=pAttachment->m_pNext)
			{
				pChild = sm_FindObject(pServerMgr, pAttachment->m_nChildID);
				if (pChild)
				{
					pChild->sd->m_pClass->m_EngineMessageFn(pChild->sd->m_pObject,
						MID_PARENTATTACHMENTREMOVED, DNULL, 0.0f);
				}
			}
		}

		// Tell the clients to take it out of the sky.
		if (pObject->m_InternalFlags & IFLAG_INSKY)
		{
			sm_MarkSkyChanged(pServerMgr);
			sm_RemoveObjectFromSky(pServerMgr, pObject);
			pObject->m_InternalFlags &= ~IFLAG_INSKY;
		}

		if (pObject->sd->m_pClient)
		{
			RETURN_ERROR(1, sm_RemoveObjectFromWorld, DE_TRIEDTOREMOVECLIENTOBJECT);
		}

		if (pObject->sd->m_pIDLink)
		{
			sm_FreeID(pServerMgr, (DLink*)pObject->sd->m_pIDLink);
			pServerMgr->m_ObjectMap[pObject->m_ObjectID].m_nRecordType = 0;
			pServerMgr->m_ObjectMap[pObject->m_ObjectID].m_pRecordData = DNULL;
		}

		// Detach it from what it stands on.
		DetachObjectStanding(pObject);
		DetachObjectsStandingOn(pObject);
		obj_UnlinkFromWorld(pObject);

		sm_DestroyServerData(pServerMgr, pObject);
		pObject->sd = DNULL;
	}

	sm_TermExtraData(pServerMgr, pObject);

	// Free the LTObject.
	g_ObjectMemory -= sizeof(LTObject) + sizeof(SObjData);
	return om_DestroyObject(&pServerMgr->m_ObjectMgr, pObject);
}


// ----------------------------------------------------------------------- //
// The file cache.
// ----------------------------------------------------------------------- //

// A model in CServerMgr::m_hUnknownTable (model.cpp; names ours).
struct ModelCacheView
{
	DBYTE		m_Unknown_0x0[0xc];		// +0x00 not known
	char		*m_pFilename;			// +0x0c (server 0x100274b0)
	DBYTE		m_Unknown_0x10[0x34];	// +0x10 not known
	DDWORD		m_Flags;				// +0x44 MODELFLAG_ (server 0x10027422)
};
#define MODEL_FILENAME(pModel)		(((ModelCacheView*)(pModel))->m_pFilename)
#define MODEL_FLAGS(pModel)			(((ModelCacheView*)(pModel))->m_Flags)
#define MODELFLAG_CACHED			1


// The start of the cache list of the server shell: all the files are
// not needed. Client 0x453c00, server 0x100273eb.
DRESULT sm_StartCachingFiles(CServerMgr *pServerMgr, BOOL bCacheFlag)
{
	HHashIterator *hIterator;
	HHashElement *hElement;
	Model *pModel;

	// Clear the cache list.
	pServerMgr->m_CacheListSize = 0;

	// No sound is needed.
	pServerMgr->UntouchAllSoundData();

	// No model is needed.
	hIterator = hs_GetFirstElement(pServerMgr->m_hUnknownTable);
	while (hIterator)
	{
		hElement = hs_GetNextElement(hIterator);
		pModel = (Model*)hs_GetElementUserData(hElement);
		MODEL_FLAGS(pModel) &= ~MODELFLAG_CACHED;
	}

	if (bCacheFlag)
		pServerMgr->m_InternalFlags |= SIF_BUILDINGCACHELIST;
	else
		pServerMgr->m_InternalFlags &= ~SIF_BUILDINGCACHELIST;

	return DE_OK;
}


// The end of the cache list: frees the models and sounds that are not
// needed. Client 0x453c80, server 0x10027449.
// NEAR: (Client) the same size; after the call to
// cm_TouchClientModels, retail uses eax/ecx where ours uses edx/eax.
// The server copy is identical.
DRESULT sm_EndCachingFiles(CServerMgr *pServerMgr)
{
	ServerShellDE *pShell;
	DLink *pListHead, *pCur;
	Model *pModel;
	HHashIterator *hIterator;
	HHashElement *hElement;
	void *pData;

	pShell = pServerMgr->m_ClassMgr.m_pServerShell;
	pShell->CacheFiles(pShell);
	pServerMgr->m_InternalFlags &= ~SIF_BUILDINGCACHELIST;

	// The models of the objects are needed.
	pListHead = &pServerMgr->m_ObjectMgr.m_ObjectLists[OT_MODEL].m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pModel = ((ModelInstance*)pCur->m_pData)->m_AnimTracker.m_pModel;
		if (pModel)
			MODEL_FLAGS(pModel) |= MODELFLAG_CACHED;
	}

#ifndef LT_SERVER_BUILD
	// The models of the client objects are needed too.
	cm_TouchClientModels();
#endif

	// Free the models that are not needed.
	hIterator = hs_GetFirstElement(pServerMgr->m_hUnknownTable);
	while (hIterator)
	{
		hElement = hs_GetNextElement(hIterator);
		pData = hs_GetElementUserData(hElement);
		if (!(MODEL_FLAGS(pData) & MODELFLAG_CACHED))
		{
			if (g_DebugLevel >= 2)
				dsi_PrintToConsole("Debug: Server caching out model %s", MODEL_FILENAME(pData));

			model_Delete((Model*)pData);
			hs_RemoveElement(pServerMgr->m_hUnknownTable, hElement);
		}
	}

	sm_RemoveAllUnusedSoundData(pServerMgr);
	return DE_OK;
}


// Caches the skins and sprites of the objects. Client 0x453d50,
// server 0x100274f9.
DRESULT sm_CacheEasyStuff(CServerMgr *pServerMgr)
{
	DLink *pListHead, *pCur;
	LTObject *pObject;

	// The models.
	pListHead = &pServerMgr->m_ObjectMgr.m_ObjectLists[OT_MODEL].m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pObject = (LTObject*)pCur->m_pData;

		if (pObject->sd->m_pModelFile)
			sm_CacheFile(pServerMgr, FT_MODEL, sfm_GetUsedFilename(&pServerMgr->m_FileMgr, (UsedFile*)pObject->sd->m_pModelFile));

		if (pObject->sd->m_pSkinFile)
			sm_CacheFile(pServerMgr, FT_TEXTURE, sfm_GetUsedFilename(&pServerMgr->m_FileMgr, (UsedFile*)pObject->sd->m_pSkinFile));
	}

	// The sprites.
	pListHead = &pServerMgr->m_ObjectMgr.m_ObjectLists[OT_SPRITE].m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pObject = (LTObject*)pCur->m_pData;

		if (pObject->sd->m_pModelFile)
			sm_CacheFile(pServerMgr, FT_SPRITE, sfm_GetUsedFilename(&pServerMgr->m_FileMgr, (UsedFile*)pObject->sd->m_pModelFile));
	}

	return DE_OK;
}


// ----------------------------------------------------------------------- //
// The world.
// ----------------------------------------------------------------------- //

// MainWorld fields that de_world.h does not name (in m_Unknown_0x8c).
#define WORLD_HASSTREAM(pWorld)		(*(DDWORD*)((char*)(pWorld) + 0x98))	// server 0x100277a6
#define WORLD_STREAM(pWorld)		(*(DStream**)((char*)(pWorld) + 0x9c))	// server 0x1002779e

// Client fields that s_client.h does not name (in m_Unknown_0x9c).
#define MAX_CLIENT_COMMANDS			0xff
typedef DBYTE ClientCommands[MAX_CLIENT_COMMANDS];
#define CLIENT_COMMANDS(pClient)	((ClientCommands*)((char*)(pClient) + 0xa0))	// two sets of commands (server 0x100279ff)
#define CLIENT_CURCOMMANDS(pClient)	(*(int*)((char*)(pClient) + 0x2a0))	// the current set (server 0x100279ef)

// Loads the world and its objects. Client 0x453e10, server 0x100275ae.
// NEAR: (both) retail puts the DE_MISSINGWORLDFILE error block
// directly after the test; ours puts it at the end of the function
// (8 bytes more). Four forms of the test gave the same result. The
// Client copy has more register differences.
DRESULT CServerMgr::DoStartWorld(char *pWorldName, DDWORD flags, float curTime)
{
	char worldName[256];
	char *pStr;
	BOOL bSameWorld, bSwitchingWorlds, bFlushOld;
	DDWORD bNoReload;
	DStream *pStream;
	DRESULT dResult;
	ServerShellDE *pShell;

	// Seed the random numbers.
	srand(543);
	pShell = m_ClassMgr.m_pServerShell;
	pShell->SRand(pShell);

	bSameWorld = FALSE;
	bNoReload = flags & LOADWORLD_NORELOADGEOMETRY;
	if (bNoReload && m_Unknown_0x1a4)
	{
		strncpy(worldName, sfm_GetUsedFilename(&m_FileMgr, (UsedFile*)m_Unknown_0x1a4), 253);
		strupr(worldName);

		pStr = strstr(worldName, ".DAT");
		if (pStr)
			pStr[0] = 0;

		if (stricmp(pWorldName, worldName) == 0)
			bSameWorld = TRUE;
	}

	bSwitchingWorlds = (m_State == SERV_RUNNINGWORLD);
	pShell = m_ClassMgr.m_pServerShell;
	pShell->PreStartWorld(pShell, bSwitchingWorlds);

	// Close down the old world if any.
	if (bSwitchingWorlds)
		DoEndWorld(bSameWorld);

	// Reset the sky.
	memset(m_SkyObjects, 0xFF, sizeof(m_SkyObjects));

	m_ChangedObjectHead = DNULL;
	m_Unknown_0x450 = 0;
	m_GameTime = 0.0f;

	// Tie this off in case they remove some objects.
	dl_TieOff(&m_RemovedObjectHead);

	// See if the world exists.
	sprintf(worldName, "%s.dat", pWorldName);
	pStream = sfm_OpenFile(&m_FileMgr, worldName);
	if (!pStream || !sfm_AddUsedFile(&m_FileMgr, worldName, 1, (UsedFile**)&m_Unknown_0x1a4))
	{
		sm_SetupError(this, DE_MISSINGWORLDFILE, pWorldName);
		RETURN_ERROR_PARAM(1, CServerMgr::DoStartWorld, DE_MISSINGWORLDFILE, pWorldName);
	}

	// Load everything.
	if (bSameWorld)
	{
		m_Unknown_0x1a0 = TRUE;
	}
	else
	{
		dResult = LoadWorld(pStream, pWorldName);
		if (dResult != DE_OK)
		{
			pStream->Release();
			return dResult;
		}
	}

	bFlushOld = TRUE;
	if (bNoReload && bSameWorld)
		bFlushOld = FALSE;

	sm_StartCachingFiles(this, bFlushOld);

	// Load the objects of the world.
	sm_LoadObjects(this, pStream, pWorldName, (DBYTE)(flags & LOADWORLD_LOADWORLDOBJECTS));

	// The world keeps the stream.
	WORLD_STREAM(m_pWorldData) = pStream;
	WORLD_HASSTREAM(m_pWorldData) = TRUE;

	dResult = sm_PostLoadWorld(this);
	if (dResult != DE_OK)
	{
		DoEndWorld(FALSE);
		return dResult;
	}

	dsi_PrintToConsole("Loaded world: %s", pWorldName);

	m_TargetTimeBase = curTime;
	m_nTargetTimeSteps = 0;
	m_TargetTime = 0.0f;
	m_FrameCode = 0;
	m_GameTimeBase = 0.0f;
	m_GameTime = 0.0f;
	m_TimeOffset = 0.0f;
	m_TrueLastTime = curTime;
	m_FrameTime = 0.0f;

	if (flags & LOADWORLD_RUNWORLD)
		DoRunWorld();

	return DE_OK;
}


// Client 0x4540d0, server 0x10027830.
DRESULT CServerMgr::DoRunWorld()
{
	ServerShellDE *pShell;

	if (!m_pWorldData)
	{
		RETURN_ERROR(1, CServerMgr::DoRunWorld, DE_NOTINWORLD);
	}

	// Cache the skins and sprites.
	sm_CacheEasyStuff(this);

	// Unload what is not needed.
	sm_EndCachingFiles(this);

	m_State = SERV_RUNNINGWORLD;
	m_LastServerFPS = g_ServerFPS;

	pShell = m_ClassMgr.m_pServerShell;
	pShell->PostStartWorld(pShell);

	// Finish the update frame.
	sm_FinishUpdateFrame(this);

	dsi_PrintToConsole("Running world");
	return DE_OK;
}


// Client 0x454160, server 0x100278ae.
// NEAR: (Client) the same size; the register allocation of the
// first loop is different. The server copy is identical.
void CServerMgr::DoEndWorld(BOOL bKeepGeometryAround)
{
	DLink *pListHead, *pCur;
	Client *pClient;
	CPacket *pPacket;
	int i, j;

	// The world is not loaded.
	m_Unknown_0x1a0 = FALSE;

	// Empty the packets of each client.
	pListHead = &m_Clients.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pClient = (Client*)pCur->m_pData;
		for (i=0; i < 2; i++)
		{
			for (j=0; j < 2; j++)
			{
				pPacket = pClient->m_PacketSlots[i][j].m_pPacket;
				pPacket->m_Pos = 1;
				pPacket->m_DataLen = 1;
			}
		}
	}

	// Remove the objects with client references (from a save game,
	// with no client).
	sm_RemoveOldClientRefObjects(this);

	// The client references are only for this world.
	sm_ClearClientReferenceList(this);

	// All clients wait to enter the world. This comes before the world
	// goes, so the local client can get its objects out of the world.
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
		sm_SetClientState(this, (Client*)pCur->m_pData, CLIENT_WAITINGTOENTERWORLD);

	// Take the clients from their objects.
	s_DisassociateClientsFromObjects(this);

	// Remove all the objects.
	sm_RemoveAllObjectsFromWorld(this, FALSE);

	// After the objects: they point to some sounds.
	sm_RemoveAllUnusedSoundTracks(this);

	sm_ClearWorldUnknown(this);

	if (m_pWorldData)
	{
		if (WORLD_STREAM(m_pWorldData))
			WORLD_STREAM(m_pWorldData)->Release();

		if (!bKeepGeometryAround)
		{
			w_DeleteWorld(m_pWorldData);
			m_pWorldData = DNULL;
		}
	}

	m_State = SERV_NOSTATE;
	dsi_PrintToConsole("World ended");

	sm_DemoEndWorld1(this);
	sm_DemoEndWorld2(this);
}


// Takes each client from its object. Client 0x454270, server 0x1002799e.
void s_DisassociateClientsFromObjects(CServerMgr *pServerMgr)
{
	DLink *pListHead, *pCur;
	Client *pClient;

	pListHead = &pServerMgr->m_Clients.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pClient = (Client*)pCur->m_pData;
		if (pClient->m_pObject)
		{
			pClient->m_pObject->sd->m_pClient = DNULL;
			pClient->m_pObject = DNULL;
		}
	}
}


// Tells the server shell each command that is on or off. Client
// 0x4542b0, server 0x100279d6 (name ours).
void CServerMgr::SendCommandChanges(Client *pClient, DBYTE *pCommands, int nCommands)
{
	int i;

	for (i=0; i < nCommands; i++)
	{
		if (CLIENT_COMMANDS(pClient)[CLIENT_CURCOMMANDS(pClient)][pCommands[i]])
			m_ClassMgr.m_pServerShell->OnCommandOn(m_ClassMgr.m_pServerShell, (HCLIENT)pClient, pCommands[i]);
		else
			m_ClassMgr.m_pServerShell->OnCommandOff(m_ClassMgr.m_pServerShell, (HCLIENT)pClient, pCommands[i]);
	}
}


// Server 0x10027a28. Client.exe expands it in its callers.
void CServerMgr::InternalGetClientName(Client *pClient, char *pName, int maxLen)
{
	strncpy(pName, pClient->m_pName, maxLen);
}


// The net driver with the name "local". Client 0x454310. Not in
// server.dll (not used: the linker removed it).
CBaseDriver* CServerMgr::GetLocalDriver()
{
	DDWORD i;

	for (i=0; i < m_NetMgr.m_Drivers.GetSize(); i++)
	{
		if (strcmp(m_NetMgr.m_Drivers[i]->m_Name, "local") == 0)
			return m_NetMgr.m_Drivers[i];
	}

	return DNULL;
}


// ----------------------------------------------------------------------- //
// The sounds.
// ----------------------------------------------------------------------- //

// Plays a sound for the game. Client 0x454390, server 0x10027a45.
// NEAR: (server) the same size; retail goes to one shared "return
// FALSE" exit, ours puts one exit in line. (Client) retail puts each
// "return FALSE" in line; ours goes to a shared exit.
DBOOL CServerMgr::PlaySound(PlaySoundInfo *pPlaySoundInfo)
{
	UsedFile *pFile;
	CSoundData *pSoundData;
	CSoundTrack *pSoundTrack;
	SMessage *pMessage;

	pSoundData = DNULL;

	if (!pPlaySoundInfo || !g_pServerMgr->m_pWorldData)
		return FALSE;

	// An attached sound needs its object.
	if ((pPlaySoundInfo->m_dwFlags & PLAYSOUND_ATTACHED) && !pPlaySoundInfo->m_hObject)
		return FALSE;

	if (!sfm_AddUsedFile(&m_FileMgr, pPlaySoundInfo->m_szSoundName, 0, &pFile))
	{
		if (g_DebugLevel >= 2)
			dsi_PrintToConsole("Missing sound file %s", pPlaySoundInfo->m_szSoundName);

		return FALSE;
	}

	if (pPlaySoundInfo->m_dwFlags & (PLAYSOUND_AMBIENT | PLAYSOUND_3D))
	{
		pPlaySoundInfo->m_fOuterRadius = DCLAMP(pPlaySoundInfo->m_fOuterRadius, 1.0f, 65000.0f);
		pPlaySoundInfo->m_fInnerRadius = DCLAMP(pPlaySoundInfo->m_fInnerRadius, 1.0f, 65000.0f);
	}

	// The server keeps the sounds that it must time or control.
	if (pPlaySoundInfo->m_dwFlags & (PLAYSOUND_LOOP | PLAYSOUND_ATTACHED | PLAYSOUND_GETHANDLE | PLAYSOUND_TIME | PLAYSOUND_TIMESYNC))
	{
		if (pPlaySoundInfo->m_dwFlags & PLAYSOUND_ATTACHED)
			pPlaySoundInfo->m_dwFlags &= ~PLAYSOUND_CLIENTLOCAL;

		// The server times the sound: it needs the length.
		if ((pPlaySoundInfo->m_dwFlags & (PLAYSOUND_ATTACHED | PLAYSOUND_TIME | PLAYSOUND_TIMESYNC)) &&
			!(pPlaySoundInfo->m_dwFlags & PLAYSOUND_LOOP))
		{
			pSoundData = GetSoundData(pFile);
			if (!pSoundData)
				return FALSE;
		}

		pSoundTrack = (CSoundTrack*)sb_Allocate(&m_SoundTrackBank);
		if (!pSoundTrack)
			return FALSE;

		if (pPlaySoundInfo->m_dwFlags & PLAYSOUND_GETHANDLE)
			pPlaySoundInfo->m_hSound = (HSOUNDDE)pSoundTrack;
		else
			pPlaySoundInfo->m_hSound = DNULL;

		if (!pSoundTrack->Init(pPlaySoundInfo, pFile, m_GameTime, pSoundData))
		{
			pPlaySoundInfo->m_hSound = DNULL;
			sb_Free(&m_SoundTrackBank, pSoundTrack);
			return FALSE;
		}

		dl_AddHead(&m_SoundTrackList, &pSoundTrack->m_Link, pSoundTrack);
	}
	else
	{
		// A message to the clients is sufficient.
		pMessage = sm_AllocateMessage(this, 0);
		memcpy(&pMessage->m_PlaySoundInfo, pPlaySoundInfo, sizeof(PlaySoundInfo));
		pMessage->m_pFile = pFile;
	}

	return TRUE;
}


// Client 0x4545c0, server 0x10027bfd.
CSoundData* CServerMgr::FindSoundData(UsedFile *pFile)
{
	DLink *pCur;
	CSoundData *pTest;

	for (pCur=m_SoundDataList.m_Head.m_pNext; pCur != &m_SoundDataList.m_Head; pCur=pCur->m_pNext)
	{
		pTest = (CSoundData*)pCur->m_pData;
		if (pTest->m_pFile == pFile)
			return pTest;
	}

	return DNULL;
}


// Loads the data of a sound file once. Client 0x4545f0, server 0x10027c1f.
CSoundData* CServerMgr::GetSoundData(UsedFile *pFile)
{
	CSoundData *pSoundData;
	DStream *pStream;
	DBOOL bResult;
	char *pFilename;

	pSoundData = FindSoundData(pFile);
	if (!pSoundData)
	{
		pFilename = sfm_GetUsedFilename(&m_FileMgr, pFile);
		if (pFile)
		{
			pStream = sfm_OpenFile(&m_FileMgr, pFilename);
			if (pStream)
			{
				pSoundData = (CSoundData*)sb_Allocate(&m_SoundDataBank);
				bResult = pSoundData->Init(pFile, pStream, pFile->m_FileSize);
				pStream->Release();

				if (!bResult)
				{
					sb_Free(&m_SoundDataBank, pSoundData);
					return DNULL;
				}

				dl_AddHead(&m_SoundDataList, &pSoundData->m_Link, pSoundData);
			}
		}
	}

	return pSoundData;
}


// Prints a message on the console of each client. Client 0x4546b0,
// server 0x10027cb2.
// RETAIL BUG: ServerDE::BPrint (si_BPrint, serverde_impl.cpp) formats
// the message and gives the result here as the format string. This
// function formats it again: a '%' in the message reads arguments that
// are not there.
void sm_BroadcastPrint(char *pMsg, ...)
{
	CPacketRef cPacket;
	char str[500];
	va_list marker;

	if (!g_pServerMgr)
		return;

	va_start(marker, pMsg);
	vsprintf(str, pMsg, marker);
	va_end(marker);

	cPacket = packet_Get();
	cPacket->WriteType((DBYTE)STC_BPRINT);
	cPacket->WriteString(str);
	sm_SendToAllClients(g_pServerMgr, SMSG_MESSAGE, cPacket, MESSAGE_GUARANTEED);
}


// Makes a new object ID. Client 0x4547e0, server 0x10027d3b.
DRESULT sm_CreateNewID(CServerMgr *pServerMgr, DLink **ppIDLink)
{
	DLink *pRet;
	LTRecord record;

	if (pServerMgr->m_nAllocatedIDs + 1 >= MAX_OBJECTIDS)
	{
		RETURN_ERROR_PARAM(1, sm_CreateNewID, LT_ERROR, " ");	// Not RETURN_ERROR: it expands LT_ERROR before #err.
	}

	*ppIDLink = DNULL;

	pRet = g_DLinkBank.Allocate();
	pRet->m_pData = (void*)pServerMgr->m_nAllocatedIDs;
	pServerMgr->m_nAllocatedIDs++;

	dl_Insert(&pServerMgr->m_FreeIDs, pRet);

	// The object map must have space.
	record.m_nRecordType = 0;
	record.m_pRecordData = DNULL;
	pServerMgr->m_ObjectMap.Append(record);

	*ppIDLink = pRet;
	return LT_OK;
}


// Client 0x4549d0, server 0x10027de1.
DRESULT sm_SetupError(CServerMgr *pServerMgr, int errorCode, ...)
{
	va_list marker;
	DRESULT dResult;

	va_start(marker, errorCode);
	dResult = dsi_SetupMessage(pServerMgr->m_ErrorString, MAX_ERRORSTRING_LEN, errorCode, marker);
	va_end(marker);

	pServerMgr->m_LastErrorCode = errorCode;
	return dResult;
}


// Each object must be in the object map. Client 0x454a00, server 0x10027e09.
DRESULT sm_CheckObjectIntegrity(CServerMgr *pServerMgr)
{
	DLink *pListHead, *pCur;
	LTObject *pObject;
	LTRecord *pRecord;

	pListHead = &pServerMgr->m_Objects.m_Head;
	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pObject = (LTObject*)pCur->m_pData;

		pRecord = &pServerMgr->m_ObjectMap[pObject->m_ObjectID];
		if (pRecord->m_nRecordType != 1 || !pRecord->m_pRecordData)
		{
			RETURN_ERROR_PARAM(1, sm_CheckObjectIntegrity, DE_ERROR, pObject->sd->m_pClass->m_ClassName);
		}
	}

	return DE_OK;
}


// Client 0x454a90, server 0x10027e80.
void CServerMgr::UntouchAllSoundData()
{
	DLink *pCur, *pNext;

	pCur = m_SoundDataList.m_Head.m_pNext;
	while (pCur != &m_SoundDataList.m_Head)
	{
		pNext = pCur->m_pNext;
		((CSoundData*)pCur->m_pData)->m_dwFlags &= ~SOUNDDATAFLAG_TOUCHED;
		pCur = pNext;
	}
}


// Client 0x454ac0, server 0x10027e9b.
void sm_RemoveAllSounds(CServerMgr *pServerMgr)
{
	DLink *pCur, *pNext;

	// The sound tracks.
	sm_RemoveAllSoundTracks(pServerMgr);

	// The sound data.
	pCur = pServerMgr->m_SoundDataList.m_Head.m_pNext;
	while (pCur != &pServerMgr->m_SoundDataList.m_Head)
	{
		pNext = pCur->m_pNext;
		sb_Free(&pServerMgr->m_SoundDataBank, pCur->m_pData);
		pCur = pNext;
	}

	dl_InitList(&pServerMgr->m_SoundDataList);
}


// Frees the sound data that no cached file needs. Client 0x454b00,
// server 0x10027ed5.
void sm_RemoveAllUnusedSoundData(CServerMgr *pServerMgr)
{
	DLink *pCur;
	CSoundData *pSoundData;

	pCur = pServerMgr->m_SoundDataList.m_Head.m_pNext;
	while (pCur != &pServerMgr->m_SoundDataList.m_Head)
	{
		pSoundData = (CSoundData*)pCur->m_pData;
		pCur = pCur->m_pNext;

		if (pSoundData->m_dwFlags & SOUNDDATAFLAG_TOUCHED)
			continue;

		dl_RemoveAt(&pServerMgr->m_SoundDataList, &pSoundData->m_Link);
		pSoundData->Term();
		sb_Free(&pServerMgr->m_SoundDataBank, pSoundData);
	}
}


// Client 0x454b50, server 0x10027f1d.
void sm_RemoveAllUnusedSoundTracks(CServerMgr *pServerMgr)
{
	DLink *pCur;
	CSoundTrack *pSoundTrack;

	pCur = pServerMgr->m_SoundTrackList.m_Head.m_pNext;
	while (pCur != &pServerMgr->m_SoundTrackList.m_Head)
	{
		pSoundTrack = (CSoundTrack*)pCur->m_pData;
		pCur = pCur->m_pNext;

		// The game did not free its handle.
		if (pSoundTrack->m_dwFlags & PLAYSOUND_GETHANDLE)
		{
			if (g_DebugLevel >= 3 && pSoundTrack->m_pFile)
			{
				dsi_PrintToConsole("Unfreed sound file (server) %s",
					sfm_GetUsedFilename(&pServerMgr->m_FileMgr, pSoundTrack->m_pFile));
			}
		}

		dl_RemoveAt(&pServerMgr->m_SoundTrackList, &pSoundTrack->m_Link);
		pSoundTrack->Term();
		sb_Free(&pServerMgr->m_SoundTrackBank, pSoundTrack);
	}
}


// Client 0x454bf0, server 0x10027f90.
void sm_RemoveAllSoundTracks(CServerMgr *pServerMgr)
{
	DLink *pCur, *pNext;
	CSoundTrack *pSoundTrack;

	pCur = pServerMgr->m_SoundTrackList.m_Head.m_pNext;
	while (pCur != &pServerMgr->m_SoundTrackList.m_Head)
	{
		pNext = pCur->m_pNext;
		pSoundTrack = (CSoundTrack*)pCur->m_pData;
		pSoundTrack->Term();
		sb_Free(&pServerMgr->m_SoundTrackBank, pSoundTrack);
		pCur = pNext;
	}

	dl_InitList(&pServerMgr->m_SoundTrackList);
}


// ----------------------------------------------------------------------- //
// Object activation and the visible clients.
// ----------------------------------------------------------------------- //

// Starts the deactivation timer of each object again (the
// AutoDeactivate console variable changed). Client 0x454c50,
// server 0x10027fce.
void sm_ResetDeactivationTimers(CServerMgr *pServerMgr)
{
	DLink *pCur;
	LTObject *pObject;

	pCur = pServerMgr->m_Objects.m_Head.m_pNext;
	while (pCur != &pServerMgr->m_Objects.m_Head)
	{
		pObject = (LTObject*)pCur->m_pData;
		pCur = pCur->m_pNext;

		if (!pObject->sd)
			continue;

		pObject->sd->m_DeactivationTimer = pObject->sd->m_DeactivationTime;

		if (pObject->m_InternalFlags & IFLAG_INACTIVE_UNKNOWN)
			sm_SetObjectStateFlags(pServerMgr, pObject, pObject->m_InternalFlags & (IFLAG_INACTIVE|IFLAG_INACTIVE_TOUCH));

		if (g_CV_AutoDeactivate && pObject->m_Link.m_pNext == &pObject->m_Link)
			obj_LinkIntoWorld(pServerMgr->m_pWorldData->m_pWorldBsp, pObject, &pObject->m_Pos, pObject->m_Radius);
	}
}


// Activates the objects that the object can see. Client 0x454cd0,
// server 0x1002804c.
// NEAR: (Client) the same size; retail keeps the VisitPVSRequest
// constants in registers in a different order. The server copy is
// identical.
void sm_PingObjects(CServerMgr *pServerMgr, LTObject *pObject)
{
	VisitPVSRequest request;
	Leaf *pLeaf;

	if (g_CV_AutoDeactivate && pServerMgr->m_pWorldData)
	{
		pLeaf = FindLeaf(pServerMgr->m_pWorldData->m_pWorldBsp->m_RootNode, &pObject->m_Pos);
		if (pLeaf)
		{
			request.m_pLeaf = pLeaf;
			request.m_ObjectCB = sm_ActivateObjectCB;
			request.m_ListCB = vis_AddServerObjects;
			sm_IterateVisList(pServerMgr, &request);
		}
	}
}


// Client 0x454db0, server 0x100280a9.
static void sm_ActivateObjectCB(LTObject *pObject, void *pUser)
{
	SObjData *sd;

	sd = pObject->sd;
	if (sd->m_DeactivationTime > 0.0f)
		sd->m_DeactivationTimer = g_pServerMgr->m_FrameTime + sd->m_DeactivationTime;
	else
		sd->m_DeactivationTimer = sd->m_DeactivationTime;

	if (pObject->m_InternalFlags & IFLAG_INACTIVE_UNKNOWN)
		sm_SetObjectStateFlags(g_pServerMgr, pObject, pObject->m_InternalFlags & (IFLAG_INACTIVE|IFLAG_INACTIVE_TOUCH));
}


// Sets the flags of a portal and tells the clients. It uses
// g_pServerMgr, not pServerMgr. Client 0x454e10, server 0x100280f8.
// NEAR: (Client) retail calls the out of line CPacket::WriteType<D_WORD>
// (Client 0x4222a0) for the first write and expands the second; our
// compiler expands both (185 bytes more). The server copy is identical.
DRESULT sm_SetPortalFlags(CServerMgr *pServerMgr, char *pPortalName, DDWORD flags)
{
	CPacketRef cPacket;
	WorldPortal *pPortal;

	if (!g_pServerMgr->m_pWorldData)
	{
		RETURN_ERROR(1, ServerDE::SetPortalFlags, DE_NOTINWORLD);
	}

	pPortal = w_FindPortal(g_pServerMgr->m_pWorldData->m_pWorldBsp, pPortalName);
	if (!pPortal)
	{
		RETURN_ERROR(1, ServerDE::SetPortalFlags, DE_NOTFOUND);
	}

	flags &= PORTAL_OPEN;
	if ((D_WORD)flags != pPortal->m_Flags)
	{
		// Tell the clients.
		cPacket = packet_Get();
		cPacket->WriteType(pPortal->m_Index);
		cPacket->WriteType((DBYTE)flags);
		sm_SendToClientsInWorld(g_pServerMgr, SMSG_PORTALFLAGS, cPacket);
	}

	pPortal->m_Flags = (D_WORD)flags;
	return DE_OK;
}


// Client 0x454fb0, server 0x1002820b.
DRESULT sm_IterateVisList(CServerMgr *pServerMgr, VisitPVSRequest *pRequest)
{
	if (!pServerMgr->m_pWorldData)
	{
		RETURN_ERROR(1, ServerDE::sm_IterateVisList, DE_ERROR);
	}

	pRequest->m_FrameCode = om_GetNextFrameCode(&pServerMgr->m_ObjectMgr);
	pRequest->m_pWorldBsp = pServerMgr->m_pWorldData->m_pWorldBsp;
	vis_VisitPVS(pRequest);
	return DE_OK;
}


// What sm_SendToVisibleClients gives its callbacks.
struct SendToVisibleInfo
{
	CServerMgr	*m_pServerMgr;	// +0x00
	CPacket		*m_pPacket;		// +0x04
	BOOL		m_bUnknown;		// +0x08
	DBYTE		m_PacketID;		// +0x0c
	DDWORD		m_Flags;		// +0x10
};


// Sends the packet to the clients that can see the position. A local
// game with one client always sends. Client 0x455030, server 0x10028278.
// NEAR: (server) the same size; retail uses ecx for the copies into
// the SendToVisibleInfo, ours uses eax. (Client) the order of the
// stores is different.
DRESULT sm_SendToVisibleClients(CServerMgr *pServerMgr, int packetID, CPacket *pPacket,
	BOOL bUnknown, DVector &pos, DDWORD flags)
{
	VisitPVSRequest request;
	SendToVisibleInfo info;
	Client *pClient;

	if (pServerMgr->m_Clients.m_nElements == 0)
		return DE_OK;

	if (pServerMgr->m_Clients.m_nElements == 1)
	{
		pClient = (Client*)pServerMgr->m_Clients.m_Head.m_pNext->m_pData;
		if (pClient->m_ClientFlags & CFLAG_LOCAL)
		{
			sm_SendPacketToClient(pServerMgr, pClient, packetID, pPacket, flags);
			return DE_OK;
		}
	}

	request.m_pLeaf = FindLeaf(pServerMgr->m_pWorldData->m_pWorldBsp->m_RootNode, &pos);

	info.m_pPacket = pPacket;
	info.m_bUnknown = bUnknown;
	info.m_PacketID = (DBYTE)packetID;
	info.m_Flags = flags;
	info.m_pServerMgr = pServerMgr;

	request.m_ListCB = sm_AddClientObjects;
	request.m_ObjectCB = sm_SendToClientCB;
	request.m_pUser = &info;
	sm_IterateVisList(pServerMgr, &request);

	return DE_OK;
}


// Client 0x455170, server 0x10028318.
// RETAIL BUG: it does not test the end of the list (vis_AddServerObjects,
// server 0x1002b5cc, tests it).
static void sm_AddClientObjects(DLink *pListHead, LTObject ***pppList, DDWORD *pCount)
{
	DLink *pCur;
	LTObject *pObject;

	for (pCur=pListHead->m_pNext; pCur != pListHead; pCur=pCur->m_pNext)
	{
		pObject = (LTObject*)pCur->m_pData;
		if (!pObject->sd)
			return;

		if (pObject->sd->m_pClient && pObject->m_FrameCode != g_pVisitRequest->m_FrameCode)
		{
			(*pppList)[*pCount] = pObject;
			(*pCount)++;
		}
	}
}


// Client 0x4551d0, server 0x10028365.
static void sm_SendToClientCB(LTObject *pObject, void *pUser)
{
	SendToVisibleInfo *pInfo;

	pInfo = (SendToVisibleInfo*)pUser;
	sm_SendPacketToClient(pInfo->m_pServerMgr, pObject->sd->m_pClient, pInfo->m_PacketID, pInfo->m_pPacket, pInfo->m_Flags);
}


// ServerDE::CacheFile. Client 0x455200, server 0x1002838b.
// NEAR: (server) retail puts the LT_ERROR block directly after the
// test; ours puts it at the end (5 bytes more). This is the same
// difference as in DoStartWorld. (Client) the same size; the block
// order is different.
DRESULT sm_CacheFile(CServerMgr *pServerMgr, DDWORD fileType, char *pFilename)
{
	UsedFile *pFile;
	Model *pModel;
	CSoundData *pSoundData;
	DDWORD i, newSize;
	CacheListEntry *pNew;

	if (!g_CV_CacheFiles)
		return DE_OK;

	if (!pFilename || (pServerMgr->m_InternalFlags & SIF_BUILDINGCACHELIST) == 0)
	{
		RETURN_ERROR_PARAM(1, ServerDE::CacheFile, LT_ERROR, " ");	// Not RETURN_ERROR: it expands LT_ERROR before #err.
	}

	switch (fileType)
	{
		case FT_SOUND:
		{
			if (!sfm_AddUsedFile(&pServerMgr->m_FileMgr, pFilename, 0, &pFile))
				goto NotFound;

			pSoundData = pServerMgr->GetSoundData(pFile);
			if (pSoundData)
				pSoundData->m_dwFlags |= SOUNDDATAFLAG_TOUCHED;
		}
		break;

		case FT_SPRITE:
		case FT_TEXTURE:
		{
			if (!sfm_AddUsedFile(&pServerMgr->m_FileMgr, pFilename, 0, &pFile))
				goto NotFound;

			// No duplicates.
			for (i=0; i < pServerMgr->m_CacheListSize; i++)
			{
				if (CACHELIST(pServerMgr)[i].m_FileID == pFile->m_FileID)
					return DE_OK;
			}

			// Make the list larger.
			if (pServerMgr->m_CacheListSize == pServerMgr->m_CacheListAllocedSize)
			{
				newSize = pServerMgr->m_CacheListAllocedSize + 20;
				pNew = (CacheListEntry*)dalloc(sizeof(CacheListEntry) * newSize);
				memcpy(pNew, pServerMgr->m_CacheList, sizeof(CacheListEntry) * pServerMgr->m_CacheListAllocedSize);
				dfree(pServerMgr->m_CacheList);
				pServerMgr->m_CacheList = pNew;
				pServerMgr->m_CacheListAllocedSize = newSize;
			}

			CACHELIST(pServerMgr)[pServerMgr->m_CacheListSize].m_FileID = (D_WORD)pFile->m_FileID;
			CACHELIST(pServerMgr)[pServerMgr->m_CacheListSize].m_FileType = (D_WORD)fileType;
			pServerMgr->m_CacheListSize++;
		}
		break;

		case FT_MODEL:
		{
			if (sm_GetModel(pServerMgr, pFilename, &pModel) != DE_OK)
				goto NotFound;

			MODEL_FLAGS(pModel) |= MODELFLAG_CACHED;
		}
		break;
	}

	return DE_OK;

NotFound:
	RETURN_ERROR_PARAM(1, ServerDE::CacheFile, DE_NOTFOUND, pFilename);
}


// ----------------------------------------------------------------------- //
// The messages.
// ----------------------------------------------------------------------- //

// Client 0x455460, server 0x10028555.
CPacket* CServerMgr::CreatePacket()
{
	CPacketRef cPacket;
	CPacket *pRet;

	cPacket = packet_Get();
	cPacket->m_Msg.m_pObjectIO = m_pMessageHelper;
	cPacket->AddRef();

	pRet = cPacket;
	return pRet;
}


// Client 0x4554b0, server 0x100285a7 (name ours).
void CServerMgr::SetPacketObjectIO(CPacket *pPacket)
{
	pPacket->m_Msg.m_pObjectIO = m_pMessageHelper;
}
