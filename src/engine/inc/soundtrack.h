//------------------------------------------------------------------
//
//	FILE	  : soundtrack.h
//
//	PURPOSE	  : CSoundTrack: a sound that the server plays
//              (soundtrack.cpp).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (server/src/soundtrack.h). The layout is from the
//              retail code (the proof is at each field). Only the
//              fields that servermgr.cpp uses are known.
//
//------------------------------------------------------------------

#ifndef __SOUNDTRACK_H__
#define __SOUNDTRACK_H__


	#include "bdefs.h"
	#include "de_objects.h"
	#include "sounddata.h"


	class CServerMgr;
	void sm_FreeID(CServerMgr *pServerMgr, DLink *pIDLink);	// servermgr.cpp
	extern CServerMgr *g_pServerMgr;


	struct PlaySoundInfo_t;
	struct UsedFile;


	// CSoundData (0x18 bytes) is in sounddata.h.

	// CSoundData::m_dwFlags.
	#define SOUNDDATAFLAG_TOUCHED	(1<<0)	// A cached file needs it (server 0x10028435 sm_CacheFile).


	// The InterLink of an attached sound (3.x interlink.h): the owner
	// is at +0x04.
	struct InterLink;


	// 0x58 bytes: the bank at CServerMgr::m_SoundTrackBank (server
	// 0x10025e38 Init).
	class CSoundTrack
	{
	public:

		// Client 0x45feb0, server 0x10028d67 (soundtrack.cpp): 0 on
		// an error (CServerMgr::PlaySound 0x10027b9f tests eax). The
		// start time is the second argument (the pushes at server
		// 0x10027b87..0x10027b99).
		BOOL			Init(struct PlaySoundInfo_t *pPlaySoundInfo, float fStartTime, UsedFile *pFile, CSoundData *pSoundData);

		// Client 0x4600a0, server 0x10028f5f (soundtrack.cpp).
		void			Update(float fDeltaTime);

		// The object of an attached sound. Inline: server.dll calls
		// the copy at 0x1001e30e; Client.exe expands it (0x452e88).
		LTObject*		GetObject()
		{
			if (m_dwFlags & PLAYSOUND_ATTACHED)
			{
				if (m_pObjectData)
					return ((LTObject**)m_pObjectData)[1];
			}
			else if (m_dwFlags & 0x800)
			{
				return (LTObject*)m_pObjectData;
			}

			return DNULL;
		}

		// Frees the object ID. Inline: server.dll calls the copy at
		// 0x10026995; Client.exe expands it (0x452ebd, 0x454c08).
		void			Term()
		{
			if (m_pIDLink)
				sm_FreeID(g_pServerMgr, m_pIDLink);

			m_Unknown_0x18 = 0;
			m_pIDLink = DNULL;
		}

		// The game time at the start (3.x name). The inline call makes
		// the retail order of the subtraction (s_net.cpp, server
		// 0x1001e2a6 `fld [esi+1ch]; fsubr`).
		float			GetStartTime()	{return m_fStartTime;}

		// The object ID (name ours). The DDWORD return makes the
		// retail `push dword ptr [eax+8]` when the caller writes it as
		// a D_WORD (s_net.cpp, server 0x1001e17e).
		DDWORD			GetID()			{return (DDWORD)m_pIDLink->m_pData;}

		// A client gets the sound: one more client reference for a sound
		// that the server times. Inline: server.dll calls the copy at
		// 0x1001e32c (s_net.cpp, 3.x name).
		void			AddRef()
		{
			if ((m_dwFlags & (PLAYSOUND_TIMESYNC|PLAYSOUND_TIME|PLAYSOUND_ATTACHED)) && !(m_dwFlags & PLAYSOUND_LOOP))
				m_nClientRefs++;
		}

		// The client is done with the sound. The last client reference
		// stops the time of the sound. Inline: server.dll calls the copy
		// at 0x1001c077 (3.x name).
		void			Release(DBYTE *pSoundFlags)
		{
			if ((m_dwFlags & (PLAYSOUND_TIMESYNC|PLAYSOUND_TIME|PLAYSOUND_ATTACHED)) && !(m_dwFlags & PLAYSOUND_LOOP))
			{
				*pSoundFlags |= 1;	// OBJINFOSOUNDF_CLIENTDONE (s_client.h)

				if (m_nClientRefs > 0)
					m_nClientRefs--;

				if (m_nClientRefs == 0)
					m_Unknown_0x20 = 0.0f;
			}
		}

	public:

		DLink			m_Link;				// +0x00 in CServerMgr::m_SoundTrackList (server 0x10026969 RemoveSounds)
		DLink			*m_pIDLink;			// +0x0c the object ID (server 0x10026998 Term)
		union {
		DDWORD			m_Unknown_0x10;		// +0x10 (old name)
		BOOL			m_bRemove;			// +0x10 not 0: remove the sound (server 0x100268f5 UpdateSounds; 3.x name)
		};
		UsedFile		*m_pFile;			// +0x14 the sound file (server 0x10027f44 sm_RemoveAllUnusedSoundTracks)
		union {
		DDWORD			m_Unknown_0x18;		// +0x18 (old name)
		CSoundData		*m_pSoundData;		// +0x18 (server 0x100269ad Term, 0x10028e3d Init)
		};
		union {
		DDWORD			m_Unknown_0x1c;		// +0x1c (old name)
		float			m_fStartTime;		// +0x1c the game time at the start (s_net.cpp, server 0x1001e2a6)
		};
		union {
		float			m_Unknown_0x20;		// +0x20 (old name)
		float			m_fTimeLeft;		// +0x20 Update counts it down (server 0x10028f62; 3.x name)
		};
		union {
		DDWORD			m_Unknown_0x24;		// +0x24 (old name)
		float			m_fDuration;		// +0x24 seconds (server 0x10028e43 Init)
		};
		DDWORD			m_nClientRefs;		// +0x28 (server 0x100268fe UpdateSounds)
		D_WORD			m_wChangeFlags;		// +0x2c (server 0x100265b4 sm_ClearChangedSoundTrackList)
		D_WORD			m_Unknown_0x2e;		// +0x2e not known
		CSoundTrack		*m_pChangedNext;	// +0x30 the changed list at CServerMgr+0x450 (server 0x100265b9)
		DDWORD			m_dwFlags;			// +0x34 PLAYSOUND_ (server 0x10026942 RemoveSounds)
		void			*m_pObjectData;		// +0x38 an InterLink (PLAYSOUND_ATTACHED) or an object (0x800) (server 0x1001e315)
		union {
		DBYTE			m_Unknown_0x3c[0x1c];	// +0x3c (old name)
		struct {
		DBYTE			m_nPriority;		// +0x3c (s_net.cpp, server 0x1001e218)
		DBYTE			m_Unknown_0x3d[3];	// +0x3d not known
		float			m_fOuterRadius;		// +0x40 (server 0x1001e1ae)
		float			m_fInnerRadius;		// +0x44 (server 0x1001e1c2)
		DBYTE			m_nVolume;			// +0x48 (server 0x1001e295)
		DBYTE			m_Unknown_0x49[3];	// +0x49 not known
		DVector			m_vPosition;		// +0x4c (server 0x1001e2f6)
		};
		};
	};

	typedef char __check_CSoundTrack[(sizeof(CSoundTrack) == 0x58) ? 1 : -1];


#endif  // __SOUNDTRACK_H__
