//------------------------------------------------------------------
//
//	FILE	  : server_extradata.cpp
//
//	PURPOSE	  : The "extra data" of the server objects: the functions
//              of g_ExtraDataStructs (server_extload.cpp) for each
//              object type, and the backup of the file data of an
//              object (ServerDE::SetObjectFilenames uses it).
//
//	RANGES	  : Client.exe 0x44ae30..0x44af8b (4 functions),
//              server.dll 0x100200d3..0x10020200 (4 functions).
//
//	NOTE	  : The names are from the strings ("BackupExtraData",
//              "RestoreExtraData") and from 3.x (sm_InitExtraData,
//              sm_TermExtraData).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "de_objects.h"


// Defined in other files (to headers at integration)

// server_extload.cpp. Client 0x484608, server 0x10048560.
struct ExtraDataStruct
{
	DRESULT	(*Init)(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct);
	DRESULT	(*Term)(CServerMgr *pServerMgr, LTObject *pObj);
};
extern ExtraDataStruct g_ExtraDataStructs[NUM_OBJECTTYPES];


// The file data of an object (the 3.x name). 0x4c bytes.
struct ExtraDataBackup
{
	LTAnimTracker	m_Tracker;		// +0x00 the tracker of a model
	void			*m_pModelFile;	// +0x44 (server 0x10020138)
	void			*m_pSkinFile;	// +0x48 (server 0x10020140)
};


// Client 0x44ae30, server 0x100200d3.
DRESULT sm_InitExtraData(CServerMgr *pServerMgr, LTObject *pObj, ObjectCreateStruct *pStruct)
{
	if (g_ExtraDataStructs[pObj->m_ObjectType].Init)
		return g_ExtraDataStructs[pObj->m_ObjectType].Init(pServerMgr, pObj, pStruct);
	else
		return DE_OK;
}


// Client 0x44ae60, server 0x100200f8.
DRESULT sm_TermExtraData(CServerMgr *pServerMgr, LTObject *pObj)
{
	if (g_ExtraDataStructs[pObj->m_ObjectType].Term)
		return g_ExtraDataStructs[pObj->m_ObjectType].Term(pServerMgr, pObj);
	else
		return DE_OK;
}


// Client 0x44ae90, server 0x10020118.
DRESULT BackupExtraData(LTObject *pObj, ExtraDataBackup *pBackup)
{
	if (!pObj || !pObj->sd)
		RETURN_ERROR(1, BackupExtraData, DE_INVALIDPARAMS);

	pBackup->m_pModelFile = pObj->sd->m_pModelFile;
	pBackup->m_pSkinFile = pObj->sd->m_pSkinFile;

	if (pObj->m_ObjectType == OT_MODEL)
		pBackup->m_Tracker = ((ModelInstance*)pObj)->m_AnimTracker;

	return DE_OK;
}


// Client 0x44af10, server 0x1002018c.
DRESULT RestoreExtraData(LTObject *pObj, ExtraDataBackup *pBackup)
{
	if (!pObj || !pObj->sd)
		RETURN_ERROR(1, RestoreExtraData, DE_INVALIDPARAMS);

	pObj->sd->m_pModelFile = pBackup->m_pModelFile;
	pObj->sd->m_pSkinFile = pBackup->m_pSkinFile;

	if (pObj->m_ObjectType == OT_MODEL)
		((ModelInstance*)pObj)->m_AnimTracker = pBackup->m_Tracker;

	return DE_OK;
}
