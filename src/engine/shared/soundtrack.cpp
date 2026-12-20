//------------------------------------------------------------------
//
//	FILE	  : soundtrack.cpp
//
//	PURPOSE	  : CSoundTrack: a sound that the server plays and
//              sends to the clients.
//
//	NOTE	  : Client.exe 0x45feb0..0x4601e9 (3 rows, 2 functions),
//              server.dll 0x10028d67..0x10029015 (3 functions). The
//              file name and the code shape are from the LithTech 3.x
//              engine (server/src/soundtrack.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "servermgr.h"
#include "de_objects.h"
#include "interlink.h"
#include "soundtrack.h"


// Defined in other files (to headers at integration)
DRESULT	sm_AllocateID(CServerMgr *pServerMgr, DLink **ppIDLink, D_WORD objectID);	// Client 0x451e40, server 0x10025b2c (servermgr.cpp)


// The record type of a sound in CServerMgr::m_ObjectMap (3.x RECORDTYPE_SOUND).
#define RECORDTYPE_SOUND	2

// The change flags (the CF_ values of s_net.cpp; to a header at integration).
#define CF_NEWOBJECT		(1<<0)
#define CF_POSITION			(1<<1)


// Adds the change flags to the sound and puts the sound in the list of
// changed sounds (if it is the first change). Client: inline;
// server 0x10028ee4.
inline DRESULT SetSoundTrackChangeFlags(CServerMgr *pServerMgr, CSoundTrack *pSoundTrack, D_WORD flags)
{
	LTRecord *pRecord;

	pRecord = &pServerMgr->m_ObjectMap[pSoundTrack->GetID()];
	if (pRecord->m_nRecordType != RECORDTYPE_SOUND || !pRecord->m_pRecordData)
		RETURN_ERROR(1, SetSoundTrackChangeFlags, DE_ERROR);

	if (pSoundTrack->m_wChangeFlags == 0)
	{
		pSoundTrack->m_pChangedNext = (CSoundTrack*)pServerMgr->m_Unknown_0x450;
		pServerMgr->m_Unknown_0x450 = (DDWORD)pSoundTrack;
	}

	pSoundTrack->m_wChangeFlags |= flags;
	return DE_OK;
}


// Client 0x45feb0, server 0x10028d67.
BOOL CSoundTrack::Init(PlaySoundInfo *pPlaySoundInfo, float fStartTime, UsedFile *pFile, CSoundData *pSoundData)
{
	LTObject *pObj;
	float fExtraTime;

	if (!pPlaySoundInfo)
		return FALSE;

	m_wChangeFlags = 0;
	m_nClientRefs = 0;
	m_pFile = pFile;

	// Copy the playinfo information...
	m_dwFlags = pPlaySoundInfo->m_dwFlags;

	// Create link to object...
	if (m_dwFlags & (PLAYSOUND_ATTACHED | PLAYSOUND_CLIENTLOCAL))
	{
		pObj = (LTObject*)pPlaySoundInfo->m_hObject;
		if (!pObj)
		{
			m_fTimeLeft = 0.0f;
			m_bRemove = TRUE;
			return FALSE;
		}

		// An attached sound needs an interlink: the object can go
		// away later.
		if (m_dwFlags & PLAYSOUND_ATTACHED)
			sm_CreateInterObjectLink(g_pServerMgr, pObj, (LTObject*)this, LINKTYPE_SOUND);
		else
			m_pObjectData = pObj;
	}
	else
	{
		// pObj stays not set: the code below uses it only for an
		// attached sound. (The retail code loads the first argument
		// into its register here.)
		m_pObjectData = DNULL;
	}

	m_nPriority = pPlaySoundInfo->m_nPriority;
	m_fOuterRadius = pPlaySoundInfo->m_fOuterRadius;
	m_fInnerRadius = pPlaySoundInfo->m_fInnerRadius;
	m_nVolume = pPlaySoundInfo->m_nVolume;

	// Need position from playsoundinfo if not attached...
	if (!(m_dwFlags & PLAYSOUND_ATTACHED))
	{
		if (m_dwFlags & (PLAYSOUND_3D | PLAYSOUND_AMBIENT))
			VEC_COPY(m_vPosition, pPlaySoundInfo->m_vPosition);
	}
	// Need position from object if attached...
	else
	{
		if (m_dwFlags & (PLAYSOUND_3D | PLAYSOUND_AMBIENT))
			VEC_COPY(m_vPosition, pObj->m_Pos);
	}

	m_bRemove = FALSE;

	// Check if server needs to keep track of time...
	if (pSoundData)
	{
		m_pSoundData = pSoundData;
		m_fDuration = pSoundData->m_fDuration;

		// Give the client some more time to finish the sound.
		fExtraTime = MIN(0.5f, m_fDuration * 0.5f);

		m_fTimeLeft = m_fDuration + fExtraTime;
	}
	else
	{
		m_pSoundData = DNULL;
		m_fTimeLeft = 0.0f;
		m_fDuration = 0.0f;
	}

	m_fStartTime = fStartTime;

	// Get an id...
	if (sm_AllocateID(g_pServerMgr, &m_pIDLink, INVALID_OBJECTID) != DE_OK)
		return FALSE;

	// Assign the id...
	g_pServerMgr->m_ObjectMap[GetID()].m_nRecordType = RECORDTYPE_SOUND;
	g_pServerMgr->m_ObjectMap[GetID()].m_pRecordData = this;

	SetSoundTrackChangeFlags(g_pServerMgr, this, CF_NEWOBJECT | CF_POSITION);
	return TRUE;
}


// Client 0x4600a0, server 0x10028f5f.
void CSoundTrack::Update(float fDeltaTime)
{
	LTObject *pObj;

	// Update the timer...
	if (m_fTimeLeft > fDeltaTime)
		m_fTimeLeft -= fDeltaTime;
	else
		m_fTimeLeft = 0.0f;

	if (m_bRemove)
		return;

	// Remove the track if it timed out. (A sound with a handle stays:
	// the game removes it.) All the clients must be done with it.
	if (!(m_dwFlags & PLAYSOUND_GETHANDLE) && !(m_dwFlags & PLAYSOUND_LOOP) &&
		m_fTimeLeft <= 0.0f && m_nClientRefs == 0)
	{
		m_bRemove = TRUE;
		return;
	}

	if ((m_dwFlags & PLAYSOUND_ATTACHED) && (m_dwFlags & (PLAYSOUND_3D | PLAYSOUND_AMBIENT)))
	{
		pObj = GetObject();
		if (!pObj)
		{
			// If no handle, dump the sound...
			if (!(m_dwFlags & PLAYSOUND_GETHANDLE))
			{
				m_fTimeLeft = 0.0f;
				m_bRemove = TRUE;
			}

			return;
		}

		if (pObj->m_Pos.x != m_vPosition.x ||
			pObj->m_Pos.y != m_vPosition.y ||
			pObj->m_Pos.z != m_vPosition.z)
		{
			VEC_COPY(m_vPosition, pObj->m_Pos);
			SetSoundTrackChangeFlags(g_pServerMgr, this, CF_POSITION);
		}
	}
}
