//------------------------------------------------------------------
//
//	FILE	  : soundmgr.cpp
//
//	PURPOSE	  : CSoundMgr: the sound manager of the client (Miles
//              Sound System 3D).
//
//	NOTE	  : Client.exe 0x45d000..0x45feae. The file name and the
//              class name are from the LithTech 3.x engine
//              (sound/src/soundmgr.cpp); the survey had this code in
//              ?sound.cpp. NOT COMPLETE: the functions that are not
//              here are in the P10 report.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "soundmgr.h"


//------------------------------------------------------------------
// The stream thread: it fills the stream buffers (name ours). Client
// 0x45db10.
//------------------------------------------------------------------

static DWORD WINAPI SoundStreamThread(LPVOID pParam)
{
	GetSoundMgr()->Lock();
	while (GetSoundMgr()->m_bStopThread != TRUE)
	{
		GetSoundMgr()->UpdateStreams();
		GetSoundMgr()->Unlock();
		Sleep(GetSoundMgr()->m_dwThreadSleep);
		GetSoundMgr()->Lock();
	}
	GetSoundMgr()->Unlock();

	return 0;
}


//------------------------------------------------------------------
// CSoundMgr
//------------------------------------------------------------------

// Client 0x45d000.
CSoundMgr::CSoundMgr()
{
	m_hDigDriver = DNULL;
	memset(&m_InitSoundInfo, 0, sizeof(m_InitSoundInfo));
	m_p3DProviderList = DNULL;
	memset(&m_3DProvider, 0, sizeof(m_3DProvider));

	m_nNum3DSamples = 0;
	m_nMax3DSamples = 0;
	m_p3DSampleList = DNULL;
	dl_InitList(&m_3DFreeSampleList);
	m_nNumSWSamples = 0;
	m_nMaxSWSamples = 0;
	m_pSWSampleList = DNULL;
	dl_InitList(&m_SWFreeSampleList);
	dl_InitList(&m_SoundBufferList);

	m_SoundBufferBank.Term();
	m_StreamingSoundBufferBank.Term();
	m_LocalSoundInstanceBank.Term();
	m_AmbientSoundInstanceBank.Term();
	m_3DSoundInstanceBank.Term();

	m_h3DListener = DNULL;
	VEC_INIT(m_vListenerPosition);
	VEC_INIT(m_vLastListenerPosition);
	VEC_INIT(m_vListenerVelocity);
	VEC_SET(m_vListenerForward, 0.0f, 0.0f, 1.0f);
	VEC_SET(m_vListenerRight, 1.0f, 0.0f, 0.0f);
	VEC_SET(m_vListenerUp, 0.0f, 1.0f, 0.0f);
	m_bListenerInClient = TRUE;
	m_nNumSoundsHeard = 0;

	memset(m_SoundInstanceList, 0, sizeof(m_SoundInstanceList));
	m_dwNumSoundInstances = 0;

	m_hThread = DNULL;
	m_bStopThread = FALSE;
	m_dwThreadSleep = 0;
	m_dwThreadWait = 0;
	m_Unknown_0x5b8 = 0;
	m_bConvert16to8 = FALSE;
	m_fStreamBufferTime = 0.5f;
	m_fDistanceFactor = 1.0f;
	m_bSWReverb = FALSE;
	m_b3DReverb = FALSE;
	m_fReverbVolume = 0.0f;
	m_dwReverbAcoustics = 0;
	m_fReverbReflectTime = 0.0f;
	m_fReverbDecayTime = 0.1f;
	m_fReverbDamping = 1.0f;
	m_bDigitalHandleReleased = FALSE;
	m_bReacquireDigitalHandle = FALSE;
	m_dwCurTime = 0;
	m_dwCommitTime = 0;
	m_bCommitChanges = FALSE;
	m_bValid = FALSE;
	m_bInited = FALSE;
}


// Client 0x45d2e0.
CSoundMgr::~CSoundMgr()
{
	Term(TRUE);
	ReleaseProviderList(m_p3DProviderList);
	m_p3DProviderList = DNULL;
}


// The Miles preferences of the engine. Client 0x45d370.
void CSoundMgr::SetMilesPreferences()
{
	AIL_lock();
	AIL_set_preference(27, 1);			// DIG_ENABLE_RESAMPLE_FILTER
	AIL_set_preference(15, 0);			// DIG_USE_WAVEOUT
	AIL_set_preference(33, 1);			// DIG_DS_USE_PRIMARY
	AIL_set_preference(40, 0x40000);	// DIG_DS_DSBCAPS_CTRL3D (not sure)
	AIL_set_preference(18, 0);			// DIG_DS_SECONDARY_SIZE (not sure)
	AIL_unlock();
}


// Client 0x45f5c0.
DRESULT CSoundMgr::LinkSampleSoundInstance(HSAMPLE hSample, CSoundInstance *pInstance)
{
	if (!hSample)
		return 1;

	AIL_lock();
	AIL_set_sample_user_data(hSample, SAMPLE_INSTANCE, (long)pInstance);
	AIL_unlock();
	return 0;
}


// Client 0x45f600.
CSoundInstance* CSoundMgr::GetLinkSampleSoundInstance(HSAMPLE hSample)
{
	CSoundInstance *pInstance;

	if (!hSample)
		return DNULL;

	AIL_lock();
	pInstance = (CSoundInstance*)AIL_sample_user_data(hSample, SAMPLE_INSTANCE);
	AIL_unlock();
	return pInstance;
}


// Client 0x45f630.
DRESULT CSoundMgr::Link3DSampleSoundInstance(H3DSAMPLE h3DSample, CSoundInstance *pInstance)
{
	if (!h3DSample)
		return 1;

	AIL_lock();
	AIL_set_3D_user_data(h3DSample, SAMPLE_INSTANCE, (long)pInstance);
	AIL_unlock();
	return 0;
}


// Client 0x45f670.
CSoundInstance* CSoundMgr::GetLink3DSampleSoundInstance(H3DSAMPLE h3DSample)
{
	CSoundInstance *pInstance;

	if (!h3DSample)
		return DNULL;

	AIL_lock();
	pInstance = (CSoundInstance*)AIL_3D_user_data(h3DSample, SAMPLE_INSTANCE);
	AIL_unlock();
	return pInstance;
}


// Takes a sample from the free list. Client 0x45f6a0.
HSAMPLE CSoundMgr::GetFreeSWSample()
{
	DLink *pLink;

	if (m_SWFreeSampleList.m_nElements > 0)
	{
		pLink = m_SWFreeSampleList.m_Head.m_pNext;
		dl_RemoveAt(&m_SWFreeSampleList, pLink);
		dl_TieOff(pLink);
		return ((CSample*)pLink->m_pData)->m_hSample;
	}

	return DNULL;
}


// Client 0x45f6e0.
H3DSAMPLE CSoundMgr::GetFree3DSample()
{
	DLink *pLink;

	if (m_3DFreeSampleList.m_nElements > 0)
	{
		pLink = m_3DFreeSampleList.m_Head.m_pNext;
		dl_RemoveAt(&m_3DFreeSampleList, pLink);
		dl_TieOff(pLink);
		return ((CSample*)pLink->m_pData)->m_h3DSample;
	}

	return DNULL;
}


// Puts the sample back in the free list. Client 0x45f720.
void CSoundMgr::ReleaseSWSample(HSAMPLE hSample)
{
	CSample *pSample;

	LinkSampleSoundInstance(hSample, DNULL);

	AIL_lock();
	pSample = (CSample*)AIL_sample_user_data(hSample, SAMPLE_LISTITEM);
	AIL_unlock();

	if (pSample)
		dl_AddTail(&m_SWFreeSampleList, &pSample->m_Link, pSample);
}


// Client 0x45f780.
void CSoundMgr::Release3DSample(H3DSAMPLE h3DSample)
{
	CSample *pSample;

	Link3DSampleSoundInstance(h3DSample, DNULL);

	AIL_lock();
	pSample = (CSample*)AIL_3D_user_data(h3DSample, SAMPLE_LISTITEM);
	AIL_unlock();

	if (pSample)
		dl_AddTail(&m_3DFreeSampleList, &pSample->m_Link, pSample);
}


// Fills the stream buffers of the playing streamed sounds. Client
// 0x45f7e0.
void CSoundMgr::UpdateStreams()
{
	CSoundInstance *pInstance;
	DDWORD i;

	if (!m_bValid || !m_bInited)
		return;

	for (i = 0; i < m_dwNumSoundInstances; i++)
	{
		pInstance = m_SoundInstanceList[i];
		if (pInstance && pInstance->m_pSoundBuffer &&
			(pInstance->m_pSoundBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM) &&
			(pInstance->m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING) &&
			pInstance->m_hSample)
		{
			pInstance->UpdateStream();
		}
	}
}


// Clears SOUNDBUFFERFLAG_LOADED of all the sound buffers. Client
// 0x45f850.
DRESULT CSoundMgr::ClearSoundBufferFlags()
{
	DLink *pCur, *pNext;

	if (!m_bValid)
		return 1;

	pCur = m_SoundBufferList.m_Head.m_pNext;
	while (pCur != &m_SoundBufferList.m_Head)
	{
		pNext = pCur->m_pNext;
		((CSoundBuffer*)pCur->m_pData)->m_dwFlags &= ~SOUNDBUFFERFLAG_LOADED;
		pCur = pNext;
	}

	return 0;
}


// Kills the sounds, but not the client sounds with a handle, and
// frees the buffers that are not used. Client 0x45f890.
DRESULT CSoundMgr::RemoveServerSounds()
{
	CSoundInstance *pInstance;
	CSoundBuffer *pBuffer;
	DLink *pCur;
	int i;

	if (!m_bValid)
		return 1;

	for (i = 0; i < (int)m_dwNumSoundInstances; i++)
	{
		pInstance = m_SoundInstanceList[i];
		if (pInstance)
		{
			if (!(pInstance->m_dwPlaySoundFlags & PLAYSOUND_GETHANDLE) || !(pInstance->m_dwPlaySoundFlags & PLAYSOUND_CLIENT))
			{
				KillSound(pInstance);
				i--;
			}
		}
	}

	pCur = m_SoundBufferList.m_Head.m_pNext;
	while (pCur != &m_SoundBufferList.m_Head)
	{
		pBuffer = (CSoundBuffer*)pCur->m_pData;
		pCur = pCur->m_pNext;

		if (pBuffer && !(pBuffer->m_dwFlags & SOUNDBUFFERFLAG_LOADED) && pBuffer->m_InstanceList.m_nElements == 0)
			FreeSoundBuffer(pBuffer);
	}

	return 0;
}


// Client 0x45de40.
void CSoundMgr::ReleaseProviderList(CProvider *pList)
{
	CProvider *pNext;

	while (pList)
	{
		pNext = pList->m_pNextProvider;
		delete pList;
		pList = pNext;
	}
}


// Makes the list of the 3D providers of Miles (once). With bVerify,
// each provider is opened to test it and to get its caps. Client
// 0x45de70.
DRESULT CSoundMgr::GetSound3DProviderLists(void* &pList, BOOL bVerify)
{
	HPROVIDER hProvider;
	HPROENUM hEnum;
	char *pName;
	DDWORD dwCaps, dwProviderID;
	long nEAX;
	HDIGDRIVER hDigDriver;
	CProvider *pProvider;

	if (!m_p3DProviderList)
	{
		// Miles must be started to get the providers.
		if (!m_bValid)
		{
			AIL_startup();
			SetMilesPreferences();
			AIL_lock();
			if (AIL_waveOutOpen(&hDigDriver, DNULL, -1, DNULL))
			{
				AIL_unlock();
				AIL_shutdown();
				return 1;
			}
			AIL_unlock();
		}

		hEnum = HPROENUM_FIRST;
		AIL_lock();
		while (AIL_enumerate_3D_providers(&hEnum, &hProvider, &pName))
		{
			dwCaps = 0;
			if (!strcmp(pName, "Microsoft DirectSound3D with Creative Labs EAX(TM)"))
				dwProviderID = SOUND3DPROVIDERID_DS3D_HARDWARE_EAX;
			else if (!strcmp(pName, "Aureal A3D Interactive(TM)"))
				dwProviderID = SOUND3DPROVIDERID_A3D;
			else if (!strcmp(pName, "Microsoft DirectSound3D hardware support"))
				dwProviderID = SOUND3DPROVIDERID_DS3D_HARDWARE;
			else if (!strcmp(pName, "Microsoft DirectSound3D software emulation"))
				dwProviderID = SOUND3DPROVIDERID_DS3D_SOFTWARE;
			else if (!strcmp(pName, "Intel Realistic Sound Experience(TM)"))
				dwProviderID = SOUND3DPROVIDERID_INTEL_RSX;
			else if (!strcmp(pName, "Miles 2D Stereo Positional Audio"))
				dwProviderID = SOUND3DPROVIDERID_MILES3D;
			else
				dwProviderID = SOUND3DPROVIDERID_UNKNOWN;

			if (bVerify)
			{
				if (AIL_open_3D_provider(hProvider))
					continue;

				AIL_3D_provider_attribute(hProvider, "EAX environment selection", &nEAX);
				if (nEAX != -1)
					dwCaps = SOUND3DPROVIDER_CAPS_REVERB;
				AIL_close_3D_provider(hProvider);
			}

			pProvider = new CProvider;
			pProvider->m_pNextProvider = m_p3DProviderList;
			m_p3DProviderList = pProvider;
			pProvider->m_dwCaps = dwCaps;
			m_p3DProviderList->m_dwProviderID = dwProviderID;
			pProvider->m_hProvider = hProvider;
			strncpy(pProvider->m_szProviderName, pName, _MAX_PATH);
			pProvider->m_szProviderName[_MAX_PATH] = 0;
		}
		AIL_unlock();

		if (!m_bValid)
		{
			AIL_lock();
			AIL_waveOutClose(hDigDriver);
			AIL_unlock();
			AIL_shutdown();
		}
	}

	pList = m_p3DProviderList;
	return 0;
}


// Opens the 3D provider with the name. Returns 0, or 1 on an error.
// Client 0x45e170.
DRESULT CSoundMgr::Set3DProvider(char *pProviderName)
{
	CProvider *pProvider;

	if (!m_bValid)
		return 1;

	pProvider = m_p3DProviderList;
	m_3DProvider.m_hProvider = 0;
	while (pProvider)
	{
		if (!strcmp(pProvider->m_szProviderName, pProviderName))
		{
			m_3DProvider = *pProvider;
			break;
		}

		pProvider = pProvider->m_pNextProvider;
	}

	if (!m_3DProvider.m_hProvider)
		return 1;

	AIL_lock();
	if (AIL_open_3D_provider(m_3DProvider.m_hProvider))
	{
		AIL_unlock();
		m_3DProvider.m_hProvider = 0;
		return 1;
	}
	AIL_unlock();

	return 0;
}


// Makes the 3D samples and puts them in the free list. Client
// 0x45e240.
DRESULT CSoundMgr::Create3DSamples()
{
	DBYTE i;

	if (!m_bValid)
		return 1;

	dl_InitList(&m_3DFreeSampleList);
	if (!m_3DProvider.m_hProvider)
		return 1;

	if (m_p3DSampleList)
	{
		Free3DSamples();
		m_p3DSampleList = DNULL;
	}

	if (m_nMax3DSamples > 0)
	{
		m_p3DSampleList = new CSample[m_nMax3DSamples];

		AIL_lock();
		for (i = 0; i < m_nMax3DSamples; i++)
		{
			m_p3DSampleList[i].m_h3DSample = AIL_allocate_3D_sample_handle(m_3DProvider.m_hProvider);
			if (!m_p3DSampleList[i].m_h3DSample)
				break;

			AIL_set_3D_user_data(m_p3DSampleList[i].m_h3DSample, SAMPLE_TYPE, 1);
			AIL_set_3D_user_data(m_p3DSampleList[i].m_h3DSample, SAMPLE_LISTITEM, (long)&m_p3DSampleList[i]);
			dl_AddHead(&m_3DFreeSampleList, &m_p3DSampleList[i].m_Link, &m_p3DSampleList[i]);
		}
		AIL_unlock();

		m_nNum3DSamples = i;
	}

	return 0;
}


// Client 0x45e380.
DRESULT CSoundMgr::Free3DSamples()
{
	CSoundInstance *pInstance;
	DBYTE i;

	if (!m_3DProvider.m_hProvider)
		return 1;

	if (m_p3DSampleList && m_nNum3DSamples)
	{
		i = m_nNum3DSamples;
		while (i-- > 0)
		{
			pInstance = GetLink3DSampleSoundInstance(m_p3DSampleList[i].m_h3DSample);
			if (pInstance)
				pInstance->Silence();

			AIL_lock();
			AIL_release_3D_sample_handle(m_p3DSampleList[i].m_h3DSample);
			AIL_unlock();
		}

		delete m_p3DSampleList;
		m_p3DSampleList = DNULL;
		m_nNum3DSamples = 0;
	}

	return 0;
}


// Makes the 2D samples and puts them in the free list. Client
// 0x45e440.
DRESULT CSoundMgr::CreateSWSamples()
{
	DBYTE i;

	if (!m_bValid)
		return 1;

	dl_InitList(&m_SWFreeSampleList);
	if (!m_hDigDriver)
		return 1;

	if (m_pSWSampleList)
	{
		FreeSWSamples();
		m_pSWSampleList = DNULL;
	}

	if (m_nMaxSWSamples > 0)
	{
		m_pSWSampleList = new CSample[m_nMaxSWSamples];

		AIL_lock();
		for (i = 0; i < m_nMaxSWSamples; i++)
		{
			m_pSWSampleList[i].m_hSample = AIL_allocate_sample_handle(m_hDigDriver);
			if (!m_pSWSampleList[i].m_hSample)
				break;

			AIL_set_sample_user_data(m_pSWSampleList[i].m_hSample, SAMPLE_TYPE, 0);
			AIL_set_sample_user_data(m_pSWSampleList[i].m_hSample, SAMPLE_LISTITEM, (long)&m_pSWSampleList[i]);
			dl_AddHead(&m_SWFreeSampleList, &m_pSWSampleList[i].m_Link, &m_pSWSampleList[i]);
		}
		AIL_unlock();

		m_nNumSWSamples = i;
	}

	return 0;
}


// Client 0x45e580.
DRESULT CSoundMgr::FreeSWSamples()
{
	CSoundInstance *pInstance;
	DBYTE i;

	if (!m_hDigDriver)
		return 1;

	if (m_pSWSampleList && m_nNumSWSamples)
	{
		i = m_nNumSWSamples;
		while (i-- > 0)
		{
			pInstance = GetLinkSampleSoundInstance(m_pSWSampleList[i].m_hSample);
			if (pInstance)
				pInstance->Silence();

			AIL_lock();
			AIL_release_sample_handle(m_pSWSampleList[i].m_hSample);
			AIL_unlock();
		}

		delete m_pSWSampleList;
		m_pSWSampleList = DNULL;
		m_nNumSWSamples = 0;
	}

	return 0;
}


// Gives the sound buffer of the file. The buffer is made and loaded
// if the file does not have one. Client 0x45e640.
// NEAR: register allocation (ebx/ebp) and retail keeps bStream in a stack slot.
CSoundBuffer* CSoundMgr::GetSoundBuffer(ClientFileIdent *pFileIdent, DDWORD dwFlags)
{
	CSoundBuffer *pBuffer;
	DDWORD bStream;

	if (!m_bValid)
		return DNULL;

	pBuffer = (CSoundBuffer*)pFileIdent->m_pData;
	if (pBuffer)
	{
		if (pFileIdent->m_TypeCode == FILE_TYPE_SOUND)
		{
			pBuffer->m_dwFlags |= SOUNDBUFFERFLAG_LOADED;
			return pBuffer;
		}

		return DNULL;
	}

	bStream = dwFlags & SOUNDBUFFERFLAG_STREAM;
	if (bStream)
		pBuffer = m_StreamingSoundBufferBank.Allocate();
	else
		pBuffer = m_SoundBufferBank.Allocate();

	if (!pBuffer)
		return DNULL;

	if (pBuffer->Init(pFileIdent, dwFlags))
	{
		if (bStream)
			m_StreamingSoundBufferBank.Free((CStreamingSoundBuffer*)pBuffer);
		else
			m_SoundBufferBank.Free(pBuffer);
		return DNULL;
	}

	dl_AddTail(&m_SoundBufferList, &pBuffer->m_Link, pBuffer);
	return pBuffer;
}


// Client 0x45e790.
DRESULT CSoundMgr::FreeSoundBuffer(CSoundBuffer *pSoundBuffer)
{
	DLink *pCur;
	CSample *pSample;

	dl_RemoveAt(&m_SoundBufferList, &pSoundBuffer->m_Link);

	if (pSoundBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM)
	{
		pSoundBuffer->Term();
		m_StreamingSoundBufferBank.Free((CStreamingSoundBuffer*)pSoundBuffer);
		return 0;
	}

	// The free 3D samples must not keep the buffer.
	pCur = m_3DFreeSampleList.m_Head.m_pNext;
	while (pCur != &m_3DFreeSampleList.m_Head)
	{
		pSample = (CSample*)pCur->m_pData;
		pCur = pCur->m_pNext;

		if (pSample && pSample->m_h3DSample)
		{
			if ((CSoundBuffer*)AIL_3D_user_data(pSample->m_h3DSample, SAMPLE_BUFFER) == pSoundBuffer)
				AIL_set_3D_user_data(pSample->m_h3DSample, SAMPLE_BUFFER, 0);
		}
	}

	pSoundBuffer->Term();
	m_SoundBufferBank.Free(pSoundBuffer);
	return 0;
}


// Client 0x45e850.
DRESULT CSoundMgr::KillSound(CSoundInstance *pInstance)
{
	CSoundInstance *pLast;
	DDWORD eType, dwIndex;

	eType = pInstance->m_eType;

	Lock();

	// Move the last instance of the list to the free place.
	dwIndex = pInstance->m_dwListIndex;
	if (m_dwNumSoundInstances > 1 && dwIndex < m_dwNumSoundInstances - 1)
	{
		pLast = m_SoundInstanceList[m_dwNumSoundInstances - 1];
		m_SoundInstanceList[dwIndex] = pLast;
		pLast->m_dwListIndex = dwIndex;
	}

	if (m_dwNumSoundInstances)
	{
		m_SoundInstanceList[m_dwNumSoundInstances - 1] = DNULL;
		m_dwNumSoundInstances--;
	}

	pInstance->Term();

	if (eType == SOUNDTYPE_LOCAL)
		m_LocalSoundInstanceBank.Free((CLocalSoundInstance*)pInstance);
	else if (eType == SOUNDTYPE_AMBIENT)
		m_AmbientSoundInstanceBank.Free((CAmbientSoundInstance*)pInstance);
	else if (eType == SOUNDTYPE_3D)
		m_3DSoundInstanceBank.Free((C3DSoundInstance*)pInstance);

	Unlock();

	return 0;
}


// Client 0x45e940.
DRESULT CSoundMgr::StopAllSounds()
{
	DDWORD i;

	for (i = 0; i < m_dwNumSoundInstances; i++)
	{
		if (m_SoundInstanceList[i])
			m_SoundInstanceList[i]->Stop();
	}

	return 0;
}


// Client 0x45e980.
CSoundInstance* CSoundMgr::FindSoundInstance(HSOUNDDE hSound, BOOL bClientSound)
{
	CSoundInstance *pInstance;
	DDWORD i;

	if (!hSound)
		return DNULL;

	// A client sound handle is the instance.
	if (bClientSound)
	{
		pInstance = (CSoundInstance*)hSound;
		if (pInstance->m_dwPlaySoundFlags & PLAYSOUND_CLIENT)
			return pInstance;
	}
	else
	{
		for (i = 0; i < m_dwNumSoundInstances; i++)
		{
			pInstance = m_SoundInstanceList[i];
			if (pInstance && pInstance->m_hSound == (DDWORD)hSound && !(pInstance->m_dwPlaySoundFlags & PLAYSOUND_CLIENT))
				return pInstance;
		}
	}

	return DNULL;
}


// Stops the stream thread and Miles. With bRemoveSounds, also kills
// the sounds and frees the buffers. Client 0x45dbd0.
void CSoundMgr::Term(BOOL bRemoveSounds)
{
	CSoundInstance *pInstance;
	CSoundBuffer *pBuffer;
	DLink *pCur, *pNext;
	DWORD dwExitCode;
	DDWORD i;

	// Stop the stream thread.
	if (m_hThread)
	{
		EnterCriticalSection(&m_CS);
		m_bStopThread = TRUE;
		Unlock();

		for (; m_dwThreadWait > 0; m_dwThreadWait--)
		{
			GetExitCodeThread(m_hThread, &dwExitCode);
			if (dwExitCode != STILL_ACTIVE)
				break;
			Sleep(1);
		}

		CloseHandle(m_hThread);
		m_hThread = DNULL;
		DeleteCriticalSection(&m_CS);
	}

	if (bRemoveSounds)
	{
		for (i = 0; i < m_dwNumSoundInstances; i++)
		{
			pInstance = m_SoundInstanceList[i];
			if (pInstance)
			{
				if ((pInstance->m_dwPlaySoundFlags & PLAYSOUND_GETHANDLE) && g_DebugLevel >= 2)
				{
					if (pInstance->m_pSoundBuffer)
						dsi_ConsolePrint("Unfreed sound handle %s", pInstance->m_pSoundBuffer->m_pFileIdent->m_Filename);
					else
						dsi_ConsolePrint("Unfreed sound handle 0x%x", pInstance);
				}

				KillSound(pInstance);
				i--;
			}
		}
		m_dwNumSoundInstances = 0;

		m_LocalSoundInstanceBank.Term();
		m_AmbientSoundInstanceBank.Term();
		m_3DSoundInstanceBank.Term();

		// RETAIL BUG: a link without data stops the loop (it does not go
		// to the next link). The list does not have such links.
		pCur = m_SoundBufferList.m_Head.m_pNext;
		while (pCur != &m_SoundBufferList.m_Head)
		{
			pBuffer = (CSoundBuffer*)pCur->m_pData;
			pNext = pCur->m_pNext;
			if (pBuffer)
			{
				FreeSoundBuffer(pBuffer);
				pCur = pNext;
			}
		}
		dl_InitList(&m_SoundBufferList);

		m_SoundBufferBank.Term();
		m_StreamingSoundBufferBank.Term();
	}

	Free3DSamples();
	FreeSWSamples();

	if (m_h3DListener)
	{
		AIL_lock();
		AIL_close_3D_listener(m_h3DListener);
		AIL_unlock();
		m_h3DListener = DNULL;
	}

	if (m_3DProvider.m_hProvider)
	{
		AIL_lock();
		AIL_close_3D_provider(m_3DProvider.m_hProvider);
		AIL_unlock();
		m_3DProvider.m_hProvider = 0;
	}

	if (m_hDigDriver)
	{
		AIL_lock();
		AIL_waveOutClose(m_hDigDriver);
		AIL_unlock();
		m_hDigDriver = DNULL;
		m_bDigitalHandleReleased = FALSE;
		m_bReacquireDigitalHandle = FALSE;
	}

	AIL_shutdown();
	m_bValid = FALSE;
	m_bInited = FALSE;
}


// Client 0x45f1f0.
void CSoundMgr::SetVolume(DBYTE nVolume)
{
	if (!m_bValid || !m_hDigDriver)
		return;

	nVolume = (nVolume > 100) ? 100 : nVolume;

	AIL_lock();
	AIL_set_digital_master_volume(m_hDigDriver, (DBYTE)((float)nVolume * 1.27f));
	AIL_unlock();
}


// The sort function of the sound instances (name ours). The order is:
// local sounds first, high priority first, playing sounds first, then
// the sounds with more time played. Client 0x45f260.
// NEAR: retail loads both priorities with fld and uses fcompp; we get fcomp with a memory operand. The !pA block is at the end in retail.
int CompareSoundInstances(const void *pElem1, const void *pElem2)
{
	CSoundInstance *pA, *pB;
	long nA, nB;

	pA = *(CSoundInstance**)pElem1;
	pB = *(CSoundInstance**)pElem2;

	if (!pA)
		return pB != DNULL;
	if (!pB)
		return -1;

	if (pA->m_eType == SOUNDTYPE_LOCAL)
	{
		if (pB->m_eType != SOUNDTYPE_LOCAL)
			return -1;
	}
	else if (pB->m_eType == SOUNDTYPE_LOCAL)
	{
		return 1;
	}

	if (pB->m_fModifiedPriority < pA->m_fModifiedPriority)
		return -1;
	if (!(pB->m_fModifiedPriority == pA->m_fModifiedPriority))
		return 1;

	if (pA->m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING)
	{
		if (!(pB->m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING))
			return -1;
	}
	else if (pB->m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING)
	{
		return 1;
	}

	if (pA->m_pSoundBuffer && pB->m_pSoundBuffer)
	{
		nA = pA->m_pSoundBuffer->m_dwDuration - pA->m_dwTimer;
		if (nA < 0)
			return 1;

		nB = pB->m_pSoundBuffer->m_dwDuration - pB->m_dwTimer;
		if (nB < 0)
			return -1;

		if (nA < nB)
			return -1;
		return nA > nB;
	}

	return 0;
}


// Client 0x45f340.
DBYTE CSoundMgr::GetVolume()
{
	DDWORD dwVolume;

	if (!m_bValid || !m_hDigDriver)
		return 0;

	AIL_lock();
	dwVolume = AIL_digital_master_volume(m_hDigDriver);
	AIL_unlock();

	return (DBYTE)((float)dwVolume * 0.787401556968689f);
}


// Makes a sound instance and starts it. Client 0x45f3a0.
// NEAR: retail calls an out-of-line sb_Allocate (Client 0x4233f1) for the 3D bank; our compiler puts it inline.
DRESULT CSoundMgr::PlaySound(PlaySoundInfo *pPlaySoundInfo, ClientFileIdent *pFileIdent, DDWORD dwOffsetTime)
{
	CSoundBuffer *pBuffer;
	CSoundInstance *pInstance;
	DRESULT dResult;
	DDWORD eType, dwBufferFlags;

	if (pPlaySoundInfo->m_dwFlags & PLAYSOUND_CLIENT)
		pPlaySoundInfo->m_hSound = DNULL;

	if (!m_bValid)
		return 1;
	if (!m_bInited)
		return 0;

	dwBufferFlags = 0;
	if (pPlaySoundInfo->m_dwFlags & PLAYSOUND_FILESTREAM)
		dwBufferFlags = SOUNDBUFFERFLAG_STREAM;

	pBuffer = GetSoundBuffer(pFileIdent, dwBufferFlags);
	if (!pBuffer)
		return 1;

	if (((pPlaySoundInfo->m_dwFlags & PLAYSOUND_CLIENTLOCAL) && m_bListenerInClient) ||
		(!(pPlaySoundInfo->m_dwFlags & PLAYSOUND_AMBIENT) && !(pPlaySoundInfo->m_dwFlags & PLAYSOUND_3D)))
	{
		pInstance = m_LocalSoundInstanceBank.Allocate();
	}
	else if (pPlaySoundInfo->m_dwFlags & PLAYSOUND_AMBIENT)
	{
		pInstance = m_AmbientSoundInstanceBank.Allocate();
	}
	else
	{
		pInstance = m_3DSoundInstanceBank.Allocate();
	}

	if (!pInstance)
		return 1;

	Lock();

	dResult = pInstance->Init(pBuffer, pPlaySoundInfo, dwOffsetTime);
	if (dResult == 0)
	{
		if (m_dwNumSoundInstances < SOUNDMGR_MAXSOUNDINSTANCES)
		{
			m_SoundInstanceList[m_dwNumSoundInstances] = pInstance;
			pInstance->m_dwListIndex = m_dwNumSoundInstances;
			m_dwNumSoundInstances++;
		}
		else
		{
			dResult = 1;
		}
	}

	Unlock();

	if (dResult)
	{
		eType = pInstance->m_eType;
		pInstance->Term();

		if (eType == SOUNDTYPE_LOCAL)
			m_LocalSoundInstanceBank.Free((CLocalSoundInstance*)pInstance);
		else if (eType == SOUNDTYPE_AMBIENT)
			m_AmbientSoundInstanceBank.Free((CAmbientSoundInstance*)pInstance);
		else if (eType == SOUNDTYPE_3D)
			m_3DSoundInstanceBank.Free((C3DSoundInstance*)pInstance);
	}

	return dResult;
}


// Client 0x45f920.
// NEAR: the compiler loads the operands of the first product of each up vector part in the opposite order.
DRESULT CSoundMgr::SetListener(BOOL bListenerInClient, DVector *pPos, DVector *pForward, DVector *pRight, BOOL bTeleport)
{
	m_bListenerInClient = bListenerInClient;

	if (!m_bValid || !m_bInited)
		return 1;

	if (!bListenerInClient)
	{
		if (pPos)
		{
			VEC_COPY(m_vListenerPosition, *pPos);
			if (bTeleport)
				VEC_COPY(m_vLastListenerPosition, *pPos);
		}

		if (pForward)
			VEC_COPY(m_vListenerForward, *pForward);

		if (pRight)
			VEC_COPY(m_vListenerRight, *pRight);

		// The up vector is the cross product of the right and forward vectors.
		if (pForward && pRight)
		{
			VEC_CROSS(m_vListenerUp, *pForward, *pRight);
		}
	}

	return 0;
}


// Gives the digital handle to other applications. Client 0x45fa30.
DRESULT CSoundMgr::ReleaseDigitalHandle()
{
	if (!m_hDigDriver)
		return 1;

	if (!m_3DProvider.m_hProvider)
	{
		if (!m_bDigitalHandleReleased)
		{
			AIL_lock();
			if (!AIL_digital_handle_release(m_hDigDriver))
			{
				AIL_unlock();
				return 1;
			}
			AIL_unlock();

			m_bDigitalHandleReleased = TRUE;
			m_bReacquireDigitalHandle = FALSE;
			return 0;
		}
	}
	else
	{
		PauseSounds();
	}

	return 0;
}


// Gets the digital handle again. Client 0x45fab0.
DRESULT CSoundMgr::ReacquireDigitalHandle()
{
	if (!m_3DProvider.m_hProvider)
	{
		if (m_bDigitalHandleReleased)
		{
			if (!m_hDigDriver)
				return 1;

			AIL_lock();
			if (!AIL_digital_handle_reacquire(m_hDigDriver))
			{
				AIL_unlock();
				m_bReacquireDigitalHandle = TRUE;
				return TRUE;
			}
			AIL_unlock();

			m_bDigitalHandleReleased = FALSE;
			return 0;
		}
	}
	else
	{
		ResumeSounds();
	}

	return 0;
}


// Client 0x45fb30.
DRESULT CSoundMgr::PauseSounds()
{
	DDWORD i;

	if (!m_bValid)
		return 0;

	for (i = 0; i < m_dwNumSoundInstances; i++)
	{
		if (m_SoundInstanceList[i])
			m_SoundInstanceList[i]->Pause();
	}

	return 0;
}


// Client 0x45fb80.
DRESULT CSoundMgr::ResumeSounds()
{
	DDWORD i;

	if (!m_bValid)
		return 0;

	for (i = 0; i < m_dwNumSoundInstances; i++)
	{
		if (m_SoundInstanceList[i])
			m_SoundInstanceList[i]->Resume();
	}

	return 0;
}


// NOT WRITTEN (P10): these functions of this file are not written yet.
//   Client 0x45d3b0 CSoundMgr::InitSound
//   Client 0x45e9e0 CSoundMgr::Update (functions.csv has the wrong name CPacket::WriteType)
//   Client 0x45fbd0 CSoundMgr::SetReverbProperties
//   Client 0x45fde0 CSoundMgr::GetReverbProperties
