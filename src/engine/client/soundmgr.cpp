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
//              ?sound.cpp.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "soundmgr.h"
#include "clientshell.h"
#include "de_objects.h"
#include "geomroutines.h"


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


// Starts the sound system with the settings of the game: Miles, the
// output format, the 3D provider, the samples and the stream thread.
// With INITSOUNDINFOFLAG_RELOADSOUNDS, the sounds that play stay and
// load their data again. Client 0x45d3b0.
DRESULT CSoundMgr::InitSound(InitSoundInfo *pSoundInfo)
{
	BOOL bRemoveSounds;
	DDWORD i, dwValue;
	long nEnvironment;
	CSoundInstance *pInstance;
	CSoundBuffer *pSoundBuffer;
	DLink *pCur;
	WAVEFORMATEX waveFormat;
	ReverbProperties reverb;

	memcpy(&m_InitSoundInfo, pSoundInfo, sizeof(InitSoundInfo));
	pSoundInfo->m_dwResults = 0;

	bRemoveSounds = !(pSoundInfo->m_dwFlags & INITSOUNDINFOFLAG_RELOADSOUNDS);
	if (m_dwNumSoundInstances == 0)
	{
		bRemoveSounds = TRUE;
	}
	else if (!bRemoveSounds)
	{
		// Unload the data of the sounds. The sounds that cannot unload stop.
		if (m_bValid && m_hThread)
			EnterCriticalSection(&m_CS);

		for (i = 0; i < m_dwNumSoundInstances; i++)
		{
			pInstance = m_SoundInstanceList[i];
			if (pInstance && pInstance->Unload())
			{
				KillSound(pInstance);
				i--;
			}
		}

		pCur = m_SoundBufferList.m_Head.m_pNext;
		while (pCur != &m_SoundBufferList.m_Head)
		{
			pSoundBuffer = (CSoundBuffer*)pCur->m_pData;
			pCur = pCur->m_pNext;

			if (pSoundBuffer && pSoundBuffer->Unload())
				FreeSoundBuffer(pSoundBuffer);
		}

		if (m_bValid && m_hThread)
			LeaveCriticalSection(&m_CS);
	}

	Term(bRemoveSounds);

	m_bValid = TRUE;
	m_bInited = TRUE;

	AIL_startup();
	SetMilesPreferences();

	pSoundInfo->m_nNumSWVoices = DMIN(pSoundInfo->m_nNumSWVoices, INITSOUNDINFO_MAXVOICES);
	AIL_lock();
	AIL_set_preference(1, pSoundInfo->m_nNumSWVoices);		// DIG_MIXER_CHANNELS
	AIL_unlock();

	// The output format.
	memset(&waveFormat, 0, sizeof(waveFormat));
	waveFormat.wFormatTag = WAVE_FORMAT_PCM;
	waveFormat.nChannels = 2;
	waveFormat.nSamplesPerSec = pSoundInfo->m_nSampleRate;
	waveFormat.wBitsPerSample = pSoundInfo->m_nBitsPerSample;
	waveFormat.nBlockAlign = (waveFormat.nChannels * waveFormat.wBitsPerSample) >> 3;
	waveFormat.nAvgBytesPerSec = waveFormat.nSamplesPerSec * waveFormat.nBlockAlign;

	m_bConvert16to8 = pSoundInfo->m_dwFlags & INITSOUNDINFOFLAG_CONVERT16TO8;

	AIL_lock();
	if (AIL_waveOutOpen(&m_hDigDriver, DNULL, -1, &waveFormat))
	{
		AIL_unlock();
		Term(TRUE);
		return DE_UNABLETOINITSOUND;
	}
	AIL_unlock();

	m_bDigitalHandleReleased = FALSE;
	m_bReacquireDigitalHandle = FALSE;

	GetSound3DProviderLists((void*&)m_p3DProviderList, FALSE);

	if (pSoundInfo->m_sz3DProvider[0])
	{
		if (Set3DProvider(pSoundInfo->m_sz3DProvider))
		{
			Term(TRUE);
			return LT_NO3DSOUNDPROVIDER;
		}
	}

	// The number of 3D samples.
	if (m_3DProvider.m_hProvider)
	{
		AIL_lock();
		AIL_3D_provider_attribute(m_3DProvider.m_hProvider, "Maximum supported samples", &dwValue);
		AIL_unlock();

		dwValue = DMIN(dwValue, 255);
		m_nMax3DSamples = DMIN((DBYTE)dwValue, INITSOUNDINFO_MAXVOICES);
		m_nMax3DSamples = DMIN(m_nMax3DSamples, pSoundInfo->m_nNum3DVoices);
	}

	// The number of software samples.
	AIL_lock();
	dwValue = AIL_get_preference(1);		// DIG_MIXER_CHANNELS
	AIL_unlock();

	m_nMaxSWSamples = DMIN(pSoundInfo->m_nNumSWVoices, dwValue);
	m_nMaxSWSamples = DMIN(m_nMaxSWSamples, INITSOUNDINFO_MAXVOICES - m_nMax3DSamples);

	Create3DSamples();
	CreateSWSamples();

	// The 3D listener.
	if (m_3DProvider.m_hProvider)
	{
		AIL_lock();
		m_h3DListener = AIL_open_3D_listener(m_3DProvider.m_hProvider);
		AIL_unlock();

		if (!m_h3DListener)
		{
			Term(TRUE);
			return LT_NO3DSOUNDPROVIDER;
		}

		AIL_lock();
		AIL_set_3D_position(m_h3DListener, 0.0f, 0.0f, 0.0f);
		AIL_set_3D_velocity_vector(m_h3DListener, 0.0f, 0.0f, 0.0f);
		AIL_set_3D_orientation(m_h3DListener,
			m_vListenerForward.x, m_vListenerForward.y, m_vListenerForward.z,
			m_vListenerUp.x, m_vListenerUp.y, m_vListenerUp.z);
		AIL_unlock();

		// A provider with EAX can do reverb.
		AIL_lock();
		AIL_3D_provider_attribute(m_3DProvider.m_hProvider, "EAX environment selection", &nEnvironment);
		AIL_unlock();

		if (nEnvironment != -1)
		{
			pSoundInfo->m_dwResults |= INITSOUNDINFORESULTS_REVERB;
			m_b3DReverb = TRUE;
		}
	}

	if (bRemoveSounds)
	{
		m_SoundBufferBank.Init(32, 32);
		m_StreamingSoundBufferBank.Init(8, 8);
		dl_InitList(&m_SoundBufferList);
		m_LocalSoundInstanceBank.Init(16, 16);
		m_AmbientSoundInstanceBank.Init(16, 16);
		m_3DSoundInstanceBank.Init(32, 32);

		memset(m_SoundInstanceList, 0, sizeof(m_SoundInstanceList));
		m_dwNumSoundInstances = 0;
	}
	else
	{
		// Load the data of the sounds again.
		pCur = m_SoundBufferList.m_Head.m_pNext;
		while (pCur != &m_SoundBufferList.m_Head)
		{
			pSoundBuffer = (CSoundBuffer*)pCur->m_pData;
			pCur = pCur->m_pNext;

			if (pSoundBuffer && pSoundBuffer->Reload())
				FreeSoundBuffer(pSoundBuffer);
		}

		for (i = 0; i < m_dwNumSoundInstances; i++)
		{
			pInstance = m_SoundInstanceList[i];
			if (pInstance && pInstance->Reload())
			{
				KillSound(pInstance);
				i--;
			}
		}
	}

	// The stream thread.
	m_dwThreadSleep = 50;
	m_bStopThread = FALSE;
	m_dwThreadWait = 60000;
	InitializeCriticalSection(&m_CS);

	m_hThread = CreateThread(DNULL, 0x2800, SoundStreamThread, DNULL, 0, &m_Unknown_0x5b8);
	if (!m_hThread)
	{
		DeleteCriticalSection(&m_CS);
		Term(TRUE);
		return DE_UNABLETOINITSOUND;
	}

	SetThreadPriority(m_hThread, THREAD_PRIORITY_HIGHEST);

	m_nNumSoundsHeard = 0;
	m_fStreamBufferTime = pSoundInfo->m_fMinStreamTime;
	if (pSoundInfo->m_fDistanceFactor > 0.0f)
		m_fDistanceFactor = pSoundInfo->m_fDistanceFactor;

	pSoundInfo->m_nVolume = DMIN(pSoundInfo->m_nVolume, 100);
	SetVolume((DBYTE)pSoundInfo->m_nVolume);

	if (m_bSWReverb || m_b3DReverb)
	{
		reverb.m_dwParams = REVERBPARAM_ALL;
		reverb.m_fVolume = 0.0f;
		reverb.m_dwAcoustics = REVERB_ACOUSTICS_GENERIC;
		reverb.m_fReflectTime = 0.0f;
		reverb.m_fDecayTime = 0.1f;
		reverb.m_fDamping = 0.99f;
		SetReverbProperties(&reverb);
	}

	m_SoundUpdatePacket.Init(PACKET_DEFAULTSIZE, PACKET_DEFAULTSIZE);

	AIL_lock();
	m_dwCurTime = AIL_ms_count();
	AIL_unlock();
	m_dwCommitTime = 0;
	m_bCommitChanges = FALSE;

	return DE_OK;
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
// if the file does not have one. Client 0x45e640. The two tests of
// the stream flag give retail's spilled common value.
CSoundBuffer* CSoundMgr::GetSoundBuffer(ClientFileIdent *pFileIdent, DDWORD dwFlags)
{
	CSoundBuffer *pBuffer;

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

	if (dwFlags & SOUNDBUFFERFLAG_STREAM)
		pBuffer = m_StreamingSoundBufferBank.Allocate();
	else
		pBuffer = m_SoundBufferBank.Allocate();

	if (!pBuffer)
		return DNULL;

	if (pBuffer->Init(pFileIdent, dwFlags))
	{
		if (dwFlags & SOUNDBUFFERFLAG_STREAM)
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
#ifdef LITHTECH_MODERN
			// M-B87
			if (pBuffer)
				FreeSoundBuffer(pBuffer);
			pCur = pNext;
#else
			if (pBuffer)
			{
				FreeSoundBuffer(pBuffer);
				pCur = pNext;
			}
#endif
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
// The inline GetModifiedPriority gives the fld/fld/fcompp of retail.
// NEAR: (1 byte) retail jumps to the return 1 block of the type test
//       when the priorities are not equal; with the empty statement for
//       equal priorities our compiler jumps to the return 1 block of
//       nA < 0. Tried: != (a second return 1 block), else if !=, !(==),
//       the != test around the > test (merged, but the tests in the
//       other order), !(>) around !=, {} for the empty statement, if/else
//       without else if, the rest of the function in the == block with
//       return 1 at the end, the same form for the type test, an early
//       return for !pA. Tried (cs-near-7): the nA < 0 test inverted around
//       the rest (the return 1 blocks merge: 8 bytes shorter), 1L,
//       braces on the last return 1. Blood II (VC5) has the same source
//       and is identical there, so the form is probably correct; the
//       Shogo compiler picks another of the equal return 1 blocks.
int CompareSoundInstances(const void *pElem1, const void *pElem2)
{
	CSoundInstance *pA, *pB;
	long nA, nB;

	pA = *(CSoundInstance**)pElem1;
	pB = *(CSoundInstance**)pElem2;

	if (pA)
	{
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

		if (pA->GetModifiedPriority() > pB->GetModifiedPriority())
			return -1;
		else if (pA->GetModifiedPriority() == pB->GetModifiedPriority())
			;
		else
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

	return pB != DNULL;
}


// Once a frame: moves the listener, gives the Miles samples to the
// sounds that are most important, updates the sounds and kills the
// sounds that are done. The packet m_SoundUpdatePacket gets the IDs of
// the server sounds that are done (name ours). Client 0x45e9e0.
// A DDWORD local for the ID gives retail's 32-bit load (and the
// right base and index in the inline CMoArray insert); the orientation
// vectors in float arrays keep the 2062 bytes of retail.
// NEAR: (2062 bytes, the same size; 12 instructions) retail copies
// m_vListenerForward to the stack z first and subtracts z first; ours
// copies and subtracts x first, and the stack slots of vFace and vUp
// differ. Tried (cs-near-7): the arrays in the other order or in two
// declarations, a DVector vFace with a float vUp, the dwID local at
// the top, parentheses on the member operands, operator- for the face
// vector (much worse). Before: a DDWORD ID with DVector vFace and vUp
// (the subtraction order flips: 14 instructions), casts through
// HSOUNDDE, << 0, + 0.
DRESULT CSoundMgr::Update()
{
	DDWORD i, j;
	DDWORD dwCurTime, dwFrameTime;
	float fScale;
	CSoundInstance *pInstance, *pOther;
	LTObject *pClientObject;
	HSAMPLE hSample;
	H3DSAMPLE h3DSample;
	float vFace[3], vUp[3];

	if (!m_bValid || !m_bInited)
		return 1;

	if (m_bDigitalHandleReleased && m_bReacquireDigitalHandle)
		ReacquireDigitalHandle();

	m_SoundUpdatePacket.Reset();

	AIL_lock();
	dwCurTime = AIL_ms_count();
	AIL_unlock();

	dwFrameTime = dwCurTime - m_dwCurTime;
	if (dwCurTime > m_dwCommitTime)
	{
		m_bCommitChanges = TRUE;
		m_dwCommitTime = dwCurTime + 100;
	}

	// The listener is the client object.
	if (m_bListenerInClient)
	{
		if (g_pClientMgr->m_pCurShell && g_pClientMgr->m_pCurShell->m_Unknown_0xac)
		{
			pClientObject = (LTObject*)g_pClientMgr->m_pCurShell->m_Unknown_0xac;
			VEC_COPY(m_vListenerPosition, pClientObject->m_Pos);
			gr_GetRotationVectors(&pClientObject->m_Rotation, &m_vListenerRight, &m_vListenerUp, &m_vListenerForward);
		}
		else
		{
			VEC_INIT(m_vListenerPosition);
			VEC_SET(m_vListenerRight, 1.0f, 0.0f, 0.0f);
			VEC_SET(m_vListenerUp, 0.0f, 1.0f, 0.0f);
			VEC_SET(m_vListenerForward, 0.0f, 0.0f, 1.0f);
		}
	}

	// The velocity of the listener.
	if (dwFrameTime > 0)
	{
		fScale = m_fDistanceFactor / (float)dwFrameTime;
		m_vListenerVelocity.x = (m_vListenerPosition.x - m_vLastListenerPosition.x) * fScale;
		m_vListenerVelocity.y = (m_vListenerPosition.y - m_vLastListenerPosition.y) * fScale;
		m_vListenerVelocity.z = (m_vListenerPosition.z - m_vLastListenerPosition.z) * fScale;
	}
	else
	{
		VEC_INIT(m_vListenerVelocity);
	}
	VEC_COPY(m_vLastListenerPosition, m_vListenerPosition);

	// Give the orientation to Miles when it changes.
	if (m_h3DListener && m_bCommitChanges)
	{
		AIL_lock();
		AIL_3D_orientation(m_h3DListener, &vFace[0], &vFace[1], &vFace[2], &vUp[0], &vUp[1], &vUp[2]);
		// The DVector constructor form (DVector::operator- takes its
		// operand by value and is much worse). With the float arrays,
		// the compiler copies m_vListenerForward to the stack, as
		// retail does.
		if (DVector(vFace[0] - m_vListenerForward.x, vFace[1] - m_vListenerForward.y, vFace[2] - m_vListenerForward.z).MagSqr() > 0.001f ||
			DVector(vUp[0] - m_vListenerUp.x, vUp[1] - m_vListenerUp.y, vUp[2] - m_vListenerUp.z).MagSqr() > 0.001f)
		{
			AIL_set_3D_orientation(m_h3DListener,
				m_vListenerForward.x, m_vListenerForward.y, m_vListenerForward.z,
				m_vListenerUp.x, m_vListenerUp.y, m_vListenerUp.z);
		}
		AIL_unlock();
	}

	m_nNumSoundsHeard = 0;
	if (m_dwNumSoundInstances == 0)
		return DE_OK;

	for (i = 0; i < m_dwNumSoundInstances; i++)
	{
		pInstance = m_SoundInstanceList[i];
		if (pInstance && !(pInstance->m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_DONE))
		{
			pInstance->Preupdate(&m_vListenerPosition);
			if (!(pInstance->m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_EARSHOT))
				pInstance->Silence();
		}
	}

	// Sort the sounds: the most important sounds first.
	if (m_dwNumSoundInstances > 1)
	{
		Lock();

		qsort(m_SoundInstanceList, m_dwNumSoundInstances, sizeof(CSoundInstance*), CompareSoundInstances);
		for (i = 0; i < m_dwNumSoundInstances; i++)
		{
			if (!m_SoundInstanceList[i])
			{
				m_dwNumSoundInstances = i;
				break;
			}

			m_SoundInstanceList[i]->m_dwListIndex = i;
		}

		Unlock();
	}

	// Give samples to the sounds in earshot that do not have one.
	for (i = 0; i < m_dwNumSoundInstances; i++)
	{
		pInstance = m_SoundInstanceList[i];
		if ((pInstance->m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_DONE) ||
			!(pInstance->m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_EARSHOT) ||
			pInstance->m_hSample || pInstance->m_h3DSample || !pInstance->CanPlay())
		{
			continue;
		}

		if (!(pInstance->m_pSoundBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM) &&
			(pInstance->m_eType == SOUNDTYPE_3D || (m_b3DReverb && (pInstance->m_dwPlaySoundFlags & PLAYSOUND_REVERB))))
		{
			h3DSample = GetFree3DSample();
			if (h3DSample)
			{
				if (pInstance->Set3DSample(h3DSample) == DE_OK)
					continue;
			}
		}

		hSample = GetFreeSWSample();
		if (hSample)
		{
			if (pInstance->SetSample(hSample) == DE_OK)
				continue;
		}

		// Take the sample of a sound that is less important.
		for (j = m_dwNumSoundInstances - 1; j > i; j--)
		{
			pOther = m_SoundInstanceList[j];
			if (pOther->m_hSample)
			{
				pOther->Silence();
				hSample = GetFreeSWSample();
				if (hSample)
					pInstance->SetSample(hSample);
				break;
			}

			if (pOther->m_h3DSample && pInstance->m_eType == SOUNDTYPE_3D &&
				!(pInstance->m_pSoundBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM))
			{
				pOther->Silence();
				h3DSample = GetFree3DSample();
				if (h3DSample)
					pInstance->Set3DSample(h3DSample);
				break;
			}
		}
	}

	// Update the sounds.
	for (i = 0; i < m_dwNumSoundInstances; i++)
	{
		pInstance = m_SoundInstanceList[i];
		if (pInstance->m_h3DSample || pInstance->m_hSample)
		{
			m_nNumSoundsHeard++;
			pInstance->UpdateOutput(dwFrameTime);
		}

		if (!pInstance->UpdateTimer(dwFrameTime))
		{
			pInstance->Stop();

			if (!(pInstance->m_dwPlaySoundFlags & (PLAYSOUND_LOOP | PLAYSOUND_ATTACHED | PLAYSOUND_GETHANDLE | PLAYSOUND_TIME | PLAYSOUND_TIMESYNC)))
			{
				KillSound(pInstance);
				i--;
			}
			else if (!(pInstance->m_dwPlaySoundFlags & PLAYSOUND_CLIENT) &&
				(pInstance->m_dwPlaySoundFlags & (PLAYSOUND_ATTACHED | PLAYSOUND_TIME | PLAYSOUND_TIMESYNC)) &&
				!(pInstance->m_dwPlaySoundFlags & PLAYSOUND_LOOP))
			{
				// The server must know that the sound is done.
				DDWORD dwID = (DDWORD)pInstance->m_hSound;
				m_SoundUpdatePacket.WriteType((D_WORD)dwID);
			}
		}
	}

	Lock();
	UpdateStreams();
	Unlock();

	m_bCommitChanges = FALSE;
	m_dwCurTime = dwCurTime;

	return DE_OK;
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


// Allocates a 3D sound instance (name ours). Retail calls the out-of-line
// sb_Allocate (Client 0x4233f1) for the 3D bank only: this extra inline
// level puts the sb_Allocate of the 3D bank after the inline budget of
// PlaySound.
inline CSoundInstance* sm_Allocate3DSoundInstance(ObjectBank<C3DSoundInstance> *pBank)
{
	return pBank->Allocate();
}

// Makes a sound instance and starts it. Client 0x45f3a0.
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
		pInstance = sm_Allocate3DSoundInstance(&m_3DSoundInstanceBank);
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


// Client 0x45f920. pForward goes to m_vListenerForward (the face
// vector of AIL_set_3D_orientation) and pRight to m_vListenerRight:
// CSoundMgr::Update fills these two fields with the columns 2 and 0 of
// the rotation matrix. ci_SetListener (clientde_impl.cpp) gives column
// 2 (forward) and column 1 (up) (Client 0x4086df).
// RETAIL BUG: ci_SetListener gives the up vector as pRight. Thus
// m_vListenerRight gets the up vector, and m_vListenerUp (up x forward)
// gets the right vector: Miles gets an up vector that is turned 90
// degrees around the face vector when the game sets the listener.
// NEAR: (2 instructions) the compiler loads the operands of the second
// product of the y part in the opposite order. A parenthesised operand
// fixes the x and z parts (as VEC_CROSS, all three parts differ). Tried
// for y: the 16 forms of operand order and parentheses of the two
// products. Also (cs-near-7): the VEC_CROSS y part only, a float array
// for the three parts. Blood II's copy needs VEC_CROSS (blood2src).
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
#ifdef LITHTECH_MODERN
			// M-B88: forward x right. Retail's right x forward points down
			// when pRight is the right vector.
			m_vListenerUp.x = pForward->y * pRight->z - pForward->z * pRight->y;
			m_vListenerUp.y = pForward->z * pRight->x - pForward->x * pRight->z;
			m_vListenerUp.z = pForward->x * pRight->y - pForward->y * pRight->x;
#else
			m_vListenerUp.x = pForward->z * (pRight->y) - pForward->y * pRight->z;
			m_vListenerUp.y = pRight->z * pForward->x - pForward->z * (pRight->x);
			m_vListenerUp.z = pForward->y * pRight->x - pForward->x * (pRight->y);
#endif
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



// Sets the reverb. The values go into their ranges. A 3D provider
// with EAX gets the changes. Client 0x45fbd0.
DRESULT CSoundMgr::SetReverbProperties(ReverbProperties *pReverbProperties)
{
	BOOL bUpdate;

	if (!m_bValid || (!m_bSWReverb && !m_b3DReverb))
		return 1;

	bUpdate = FALSE;

	if (pReverbProperties->m_dwParams & REVERBPARAM_ACOUSTICS)
	{
		if (pReverbProperties->m_dwAcoustics >= REVERB_ACOUSTICS_COUNT)
			pReverbProperties->m_dwAcoustics = REVERB_ACOUSTICS_GENERIC;

		if (m_dwReverbAcoustics != pReverbProperties->m_dwAcoustics)
		{
			bUpdate = TRUE;
			m_dwReverbAcoustics = pReverbProperties->m_dwAcoustics;
		}
	}

	if (pReverbProperties->m_dwParams & REVERBPARAM_VOLUME)
	{
		pReverbProperties->m_fVolume = DCLAMP(pReverbProperties->m_fVolume, 0.0f, 1.0f);
		if (pReverbProperties->m_fVolume != m_fReverbVolume)
		{
			m_fReverbVolume = pReverbProperties->m_fVolume;
			bUpdate = TRUE;
		}
	}

	if (pReverbProperties->m_dwParams & REVERBPARAM_REFLECTTIME)
	{
		m_fReverbReflectTime = DCLAMP(pReverbProperties->m_fReflectTime, 0.0f, 5.0f);
	}

	if (pReverbProperties->m_dwParams & REVERBPARAM_DECAYTIME)
	{
		pReverbProperties->m_fDecayTime = DCLAMP(pReverbProperties->m_fDecayTime, 0.001f, 20.0f);
		if (pReverbProperties->m_fDecayTime != m_fReverbDecayTime)
		{
			m_fReverbDecayTime = pReverbProperties->m_fDecayTime;
			bUpdate = TRUE;
		}
	}

	if (pReverbProperties->m_dwParams & REVERBPARAM_DAMPING)
	{
		pReverbProperties->m_fDamping = DCLAMP(pReverbProperties->m_fDamping, 0.0f, 2.0f);
		if (pReverbProperties->m_fDamping != m_fReverbDamping)
		{
			m_fReverbDamping = pReverbProperties->m_fDamping;
			bUpdate = TRUE;
		}
	}

	if (m_b3DReverb && bUpdate)
	{
		AIL_lock();
		AIL_set_3D_provider_preference(m_3DProvider.m_hProvider, "EAX environment selection", &m_dwReverbAcoustics);
		AIL_set_3D_provider_preference(m_3DProvider.m_hProvider, "EAX effect volume", &m_fReverbVolume);
		AIL_set_3D_provider_preference(m_3DProvider.m_hProvider, "EAX decay time", &m_fReverbDecayTime);
		AIL_unlock();
	}

	return DE_OK;
}


// Gets the reverb values that the flags of m_dwParams ask for.
// Client 0x45fde0.
DRESULT CSoundMgr::GetReverbProperties(ReverbProperties *pReverbProperties)
{
	if (!m_bValid || (!m_bSWReverb && !m_b3DReverb))
		return 1;

	if (pReverbProperties->m_dwParams & REVERBPARAM_ACOUSTICS)
		pReverbProperties->m_dwAcoustics = m_dwReverbAcoustics;

	if (pReverbProperties->m_dwParams & REVERBPARAM_VOLUME)
		pReverbProperties->m_fVolume = m_fReverbVolume;

	if (pReverbProperties->m_dwParams & REVERBPARAM_REFLECTTIME)
		pReverbProperties->m_fReflectTime = m_fReverbReflectTime;

	if (pReverbProperties->m_dwParams & REVERBPARAM_DECAYTIME)
		pReverbProperties->m_fDecayTime = m_fReverbDecayTime;

	// RETAIL BUG: the damping test uses the REVERBPARAM_DECAYTIME flag
	// (the retail code tests the masked flag again). The caller gets
	// the damping only with REVERBPARAM_DECAYTIME, and gets it then
	// also without REVERBPARAM_DAMPING.
#ifdef LITHTECH_MODERN
	if (pReverbProperties->m_dwParams & REVERBPARAM_DAMPING)	// M-B89
#else
	if (pReverbProperties->m_dwParams & REVERBPARAM_DECAYTIME)
#endif
		pReverbProperties->m_fDamping = m_fReverbDamping;

	return DE_OK;
}
