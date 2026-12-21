//------------------------------------------------------------------
//
//	FILE	  : soundinstance.cpp
//
//	PURPOSE	  : The sound instances: one play of a sound buffer
//              (local, ambient and 3D), and the stream buffers of a
//              streamed sound.
//
//	NOTE	  : Client.exe 0x45b4b0..0x45cfff. The file name and the
//              class names are from the LithTech 3.x engine
//              (sound/src/soundinstance.cpp); the survey had this
//              code in ?sound.cpp.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "soundmgr.h"
#include "clientshell.h"
#include "de_objects.h"


// The stream buffers of the streamed sound instances. Client
// 0x48cab0 (the static initializer: Client 0x45b4b0).
static ObjectBank<CSoundStream> g_SoundStreamBank(8, 8);


//------------------------------------------------------------------
// The Miles end of sample callback of the 2D samples (name ours). It
// tells the instance that the end of a loop came. Client 0x45b500.
//------------------------------------------------------------------

static void __stdcall SampleEOSCallback(HSAMPLE hSample)
{
	CSoundInstance *pInstance;

	pInstance = GetSoundMgr()->GetLinkSampleSoundInstance(hSample);
	if (pInstance)
		pInstance->m_dwSoundInstanceFlags |= SOUNDINSTANCEFLAG_ENDLOOP;
}


//------------------------------------------------------------------
// CSoundStream
//------------------------------------------------------------------

// Client 0x45b520.
CSoundStream::CSoundStream()
{
	m_pBuffers[1] = DNULL;
	m_pBuffers[0] = DNULL;
	m_dwFilePos = 0;
	m_pSoundBuffer = DNULL;
}


// Makes the two stream buffers. Returns 0, or 1 on an error.
// Client 0x45b530.
// NEAR: the arguments of AIL_minimum_sample_buffer_size (in the inline
//       GetStreamBufferSize) load in a different register order.
DRESULT CSoundStream::Init(CStreamingSoundBuffer *pSoundBuffer, CSoundInstance *pInstance)
{
	Term();

	m_dwBufferSize = GetStreamBufferSize(pSoundBuffer);
	if (!m_dwBufferSize)
		return 1;

	m_pSoundBuffer = pSoundBuffer;
	m_pInstance = pInstance;

	m_pBuffers[0] = new DBYTE[m_dwBufferSize * 2];
	m_pBuffers[1] = m_pBuffers[0] + m_dwBufferSize;
	g_SoundBufferMemory += m_dwBufferSize * 2;

	m_dwFilePos = pSoundBuffer->m_dwDataStart;
	return 0;
}


// Client 0x45b620.
void CSoundStream::Term()
{
	if (m_pBuffers[0])
	{
		g_SoundBufferMemory -= m_dwBufferSize * 2;
		delete m_pBuffers[0];
		m_pBuffers[0] = DNULL;
	}

	m_pBuffers[1] = DNULL;
	m_dwFilePos = 0;
	m_pSoundBuffer = DNULL;
}


// Reads the wave data of the file, not past the end of the data.
// Returns the number of bytes read. Client 0x45b670.
DDWORD CSoundStream::ReadData(DBYTE *pDest, DDWORD dwSize)
{
	DDWORD dwPos, dwEnd;

	dwEnd = m_pSoundBuffer->m_dwDataEnd;
	if (m_dwFilePos + dwSize > dwEnd)
	{
		if (m_dwFilePos < dwEnd)
			dwSize = dwEnd - m_dwFilePos;
		else
			return 0;
	}

	m_pSoundBuffer->m_pStream->SeekTo(m_dwFilePos);
	m_pSoundBuffer->m_pStream->Read(pDest, dwSize);
	m_pSoundBuffer->m_pStream->GetPos(&dwPos);

	dwSize = dwPos - m_dwFilePos;
	m_dwFilePos = dwPos;
	return dwSize;
}


// Fills one of the two buffers. A looped sound reads again from the
// start of the data. Returns the number of bytes. Client 0x45b6e0.
DDWORD CSoundStream::FillBuffer(DBYTE iBuffer)
{
	DBYTE *pBuffer;
	DDWORD dwSize, dwRead;

	pBuffer = m_pBuffers[iBuffer];
	dwSize = ReadData(pBuffer, m_dwBufferSize);

	while (dwSize < m_dwBufferSize && (m_pInstance->m_dwPlaySoundFlags & PLAYSOUND_LOOP))
	{
		m_dwFilePos = m_pSoundBuffer->m_dwDataStart;
		dwRead = ReadData(pBuffer + dwSize, m_dwBufferSize - dwSize);
		if (!dwRead)
			break;

		dwSize += dwRead;
	}

	return dwSize;
}


//------------------------------------------------------------------
// CSoundInstance
//------------------------------------------------------------------

// Client 0x45b740.
CSoundInstance::CSoundInstance()
{
	m_eType = SOUNDTYPE_LOCAL;
	m_pSoundBuffer = DNULL;
	m_pStream = DNULL;
	m_dwPlaySoundFlags = 0;
	m_dwSoundInstanceFlags = 0;
	m_nPriority = 0;
	m_nVolume = 0;
	m_dwOffsetTime = 0;
	m_dwTimer = 0;
	m_dwLastTime = 0;
	m_dwPauseCount = 0;
	m_dwResumeTime = 0;
	m_hSound = SOUNDINSTANCE_NOID;
	m_hSample = DNULL;
	m_h3DSample = DNULL;
	m_nNumCollisions = 0;
	m_fModifiedPriority = 0;
	m_dwListIndex = 0;
	dl_TieOff(&m_BufferLink);
}


// Client 0x45b790.
DRESULT CSoundInstance::GetPosition(DVector *pPos)
{
	VEC_COPY(*pPos, m_vPosition);
	return 0;
}


// Client 0x45b7b0.
DRESULT CSoundInstance::SetPosition(DVector *pPos, BOOL bTeleport)
{
	VEC_COPY(m_vPosition, *pPos);
	return 0;
}


// Client 0x45b7d0.
CSoundInstance::~CSoundInstance()
{
	CSoundInstance::Term();
}


// Returns 0, or 1 on an error. Client 0x45b7e0.
DRESULT CSoundInstance::Init(CSoundBuffer *pSoundBuffer, PlaySoundInfo *pPlaySoundInfo, DDWORD dwOffsetTime)
{
	ObjectIDEntry *pEntry;

	// Start fresh.
	Term();

	m_pSoundBuffer = pSoundBuffer;
	m_dwSoundInstanceFlags = 0;
	m_pFileIdent = m_pSoundBuffer->m_pFileIdent;

	m_dwPlaySoundFlags = pPlaySoundInfo->m_dwFlags;
	m_nPriority = pPlaySoundInfo->m_nPriority;
	if (m_dwPlaySoundFlags & PLAYSOUND_CTRL_VOL)
		m_nVolume = pPlaySoundInfo->m_nVolume;
	else
		m_nVolume = 100;

	m_dwOffsetTime = dwOffsetTime;
	m_nNumCollisions = 0;
	m_hSample = DNULL;
	m_h3DSample = DNULL;
	m_dwResumeTime = 0;
	m_fModifiedPriority = (float)m_nPriority + 1.0f;

	// A streamed sound gets stream buffers.
	if (pSoundBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM)
	{
		m_pStream = g_SoundStreamBank.Allocate();
		if (m_pStream->Init((CStreamingSoundBuffer*)m_pSoundBuffer, this))
		{
			Term();
			return 1;
		}
	}

	// A client sound has no ID. The ID of a server sound goes in the
	// object ID table of the client manager.
	if (m_dwPlaySoundFlags & PLAYSOUND_CLIENT)
	{
		m_hSound = SOUNDINSTANCE_NOID;
		pPlaySoundInfo->m_hSound = (HSOUNDDE)this;
	}
	else
	{
		m_hSound = (DDWORD)pPlaySoundInfo->m_hSound;
		cm_AddToObjectMap(g_pClientMgr, (D_WORD)pPlaySoundInfo->m_hSound);
		pEntry = (ObjectIDEntry*)g_pClientMgr->m_Unknown_0xd2c;
		pEntry[(D_WORD)pPlaySoundInfo->m_hSound].m_Type = 2;
		pEntry = (ObjectIDEntry*)g_pClientMgr->m_Unknown_0xd2c;
		pEntry[(D_WORD)pPlaySoundInfo->m_hSound].m_pData = this;
	}

	dl_AddTail(&m_pSoundBuffer->m_InstanceList, &m_BufferLink, this);
	m_dwListIndex = 0;

	// Set the timer.
	m_dwTimer = m_pSoundBuffer->m_dwDuration;

	// Check if there is an offset into the sound.
	if (m_dwOffsetTime > 0)
	{
		if (m_dwOffsetTime > m_dwTimer)
		{
			// Check if it should wrap.
			if (m_dwPlaySoundFlags & PLAYSOUND_LOOP)
			{
				m_dwTimer = m_dwTimer - (m_dwOffsetTime - m_dwTimer) % m_dwTimer;
			}
			else
			{
				m_dwSoundInstanceFlags &= ~SOUNDINSTANCEFLAG_PLAYING;
				m_dwSoundInstanceFlags |= SOUNDINSTANCEFLAG_DONE;
			}
		}
		else
		{
			m_dwTimer = m_dwTimer - m_dwOffsetTime;
		}
	}

	m_dwSoundInstanceFlags |= SOUNDINSTANCEFLAG_FIRSTUPDATE;
	return 0;
}


// Client 0x45b9c0.
void CSoundInstance::Term()
{
	// Make sure we are stopped.
	Stop();

	// If this is a server sound, remove it from the ID table.
	if ((D_WORD)m_hSound != SOUNDINSTANCE_NOID && !(m_dwPlaySoundFlags & PLAYSOUND_CLIENT))
		cm_ClearObjectMapEntry(g_pClientMgr, (D_WORD)m_hSound);

	m_hSound = SOUNDINSTANCE_NOID;
	m_dwSoundInstanceFlags = 0;

	if (m_pSoundBuffer)
	{
		dl_RemoveAt(&m_pSoundBuffer->m_InstanceList, &m_BufferLink);
		m_pSoundBuffer = DNULL;
	}
	dl_TieOff(&m_BufferLink);
	m_pFileIdent = DNULL;

	if (m_pStream)
	{
		m_pStream->Term();
		g_SoundStreamBank.Free(m_pStream);
		m_pStream = DNULL;
	}

	m_dwPlaySoundFlags = 0;
	m_nPriority = 0;
	m_nVolume = 100;
	m_dwOffsetTime = 0;
	m_nNumCollisions = 0;
	m_dwResumeTime = 0;
	m_hSample = DNULL;
	m_h3DSample = DNULL;
	m_fModifiedPriority = 0;
	m_dwListIndex = 0;
}


// Client 0x45ba70.
DRESULT CSoundInstance::Stop()
{
	m_dwTimer = 0;
	m_dwSoundInstanceFlags |= SOUNDINSTANCEFLAG_DONE;
	Silence();
	return 0;
}


// Stops the output and gives back the sample. Client 0x45ba90.
DRESULT CSoundInstance::Silence()
{
	m_dwSoundInstanceFlags &= ~SOUNDINSTANCEFLAG_PLAYING;

	if (m_hSample)
	{
		AIL_lock();
		AIL_end_sample(m_hSample);
		AIL_unlock();
		SetSample(DNULL);
	}
	else if (m_h3DSample)
	{
		AIL_lock();
		AIL_end_3D_sample(m_h3DSample);
		AIL_unlock();
		Set3DSample(DNULL);
	}

	return 0;
}


// Client 0x45baf0.
DRESULT CSoundInstance::Pause()
{
	if (m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING)
		Silence();

	if (m_dwPauseCount == 0)
	{
		m_dwSoundInstanceFlags |= SOUNDINSTANCEFLAG_PAUSED;
		m_dwResumeTime = m_dwTimer;
	}
	m_dwPauseCount++;

	return 0;
}


// Client 0x45bb20.
DRESULT CSoundInstance::Resume()
{
	if (!(m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PAUSED) || m_dwPauseCount == 0)
		return 1;

	m_dwPauseCount--;
	if (m_dwPauseCount == 0)
	{
		m_dwSoundInstanceFlags &= ~SOUNDINSTANCEFLAG_PAUSED;
		m_dwTimer = m_dwResumeTime;
		m_dwResumeTime = 0;
	}

	return 0;
}


// Moves the timer. Returns FALSE when the sound is done. Client
// 0x45bb60.
// NEAR: esi/edi register swap.
BOOL CSoundInstance::UpdateTimer(DDWORD dwFrameTime)
{
	DDWORD dwCurTime, dwDuration;

	// Do not update the timer if paused.
	if (m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PAUSED)
		return TRUE;

	// The first update does not update the timer, because the sound
	// did not play for the full frame time.
	if (m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_FIRSTUPDATE)
	{
		m_dwSoundInstanceFlags &= ~SOUNDINSTANCEFLAG_FIRSTUPDATE;
		return TRUE;
	}

	// A playing sound uses the Miles timer.
	if (m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING)
	{
		AIL_lock();
		dwCurTime = AIL_ms_count();
		AIL_unlock();

		dwFrameTime = dwCurTime - m_dwLastTime;
		m_dwLastTime = dwCurTime;
	}

	if (!m_pSoundBuffer)
	{
		m_dwTimer = 0;
		return FALSE;
	}

	// If the initial delay of the timer just ran out, start the sound
	// at the start.
	dwDuration = m_pSoundBuffer->m_dwDuration;
	if (m_dwTimer > dwDuration && m_dwTimer - dwDuration < dwFrameTime)
	{
		m_dwTimer = dwDuration;
	}
	// Check if the sound just timed out.
	else if (m_dwTimer <= dwFrameTime)
	{
		// A looped sound stays in the loop period.
		if (m_dwPlaySoundFlags & PLAYSOUND_LOOP)
		{
			if (m_dwTimer + dwDuration <= dwFrameTime)
				m_dwTimer = dwDuration - (dwFrameTime - m_dwTimer) % dwDuration;
			else
				m_dwTimer = m_dwTimer - dwFrameTime + dwDuration;
		}
		else
		{
			m_dwTimer = 0;
		}
	}
	// Do not update the timer if the sound just had a collision. The
	// sound then starts on the next frame.
	else if (m_nNumCollisions != 1)
	{
		m_dwTimer -= dwFrameTime;
	}

	// Check if the timer ran out.
	if (m_dwTimer == 0 && !(m_dwPlaySoundFlags & PLAYSOUND_LOOP))
	{
		// A streamed sound is done at the end of the stream.
		if (!(m_pSoundBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM) || (m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_ENDLOOP))
			return FALSE;
	}

	return TRUE;
}


// Sets the 2D sample of the instance and gives the data to it.
// Client 0x45bc40.
DRESULT CSoundInstance::SetSample(HSAMPLE hSample)
{
	if (m_hSample)
		GetSoundMgr()->ReleaseSWSample(m_hSample);

	m_hSample = hSample;
	if (!m_hSample)
		return 0;

	AIL_lock();
	GetSoundMgr()->LinkSampleSoundInstance(m_hSample, this);
	AIL_init_sample(m_hSample);
	AIL_set_sample_type(m_hSample, m_pSoundBuffer->m_nSampleType, 0);
	AIL_set_sample_playback_rate(m_hSample, m_pSoundBuffer->m_WaveFormat.nSamplesPerSec);
	AIL_register_EOS_callback(m_hSample, SampleEOSCallback);
	AIL_set_sample_pan(m_hSample, 64);
	if (!GetSoundMgr()->m_bSWReverb || !(m_dwPlaySoundFlags & PLAYSOUND_REVERB))
		AIL_set_sample_reverb(m_hSample, 0.0f, 0.0f, 0.0f);
	AIL_set_sample_volume(m_hSample, (int)m_nVolume * 127 / 100);
	if (!(m_pSoundBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM))
		AIL_set_sample_address(m_hSample, m_pSoundBuffer->m_pSoundData, m_pSoundBuffer->m_dwDataSize);
	AIL_unlock();

	return 0;
}


// Sets the 3D sample of the instance and gives the data to it.
// Returns 0, or 1 on an error. Client 0x45bd40.
DRESULT CSoundInstance::Set3DSample(H3DSAMPLE h3DSample)
{
	CSoundBuffer *pBuffer;
	long nOuter, nInner;
	float fZero;

	if (m_h3DSample)
		GetSoundMgr()->Release3DSample(m_h3DSample);

	m_h3DSample = h3DSample;
	if (!m_h3DSample)
		return 0;

	GetSoundMgr()->Link3DSampleSoundInstance(m_h3DSample, this);
	if (m_pSoundBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM)
		return 0;

	AIL_lock();

	// Give the data only if the sample does not have this buffer.
	pBuffer = m_pSoundBuffer;
	if ((CSoundBuffer*)AIL_3D_user_data(m_h3DSample, SAMPLE_BUFFER) != pBuffer)
	{
		if (!AIL_set_3D_sample_info(m_h3DSample, &pBuffer->m_SoundInfo))
		{
			AIL_unlock();
			GetSoundMgr()->Release3DSample(m_h3DSample);
			m_h3DSample = DNULL;
			return 1;
		}

		AIL_set_3D_user_data(m_h3DSample, SAMPLE_BUFFER, (long)m_pSoundBuffer);
	}

	nOuter = (long)(m_fOuterRadius + 0.5f);
	nInner = (long)(m_fInnerRadius + 0.5f);
	AIL_set_3D_sample_distances(m_h3DSample, nOuter, nInner, nOuter, nInner);
	AIL_set_3D_sample_volume(m_h3DSample, (int)m_nVolume * 127 / 100);
	AIL_set_3D_position(m_h3DSample, 0.0f, 0.0f, 0.0f);
	AIL_set_3D_velocity_vector(m_h3DSample, 0.0f, 0.0f, 0.0f);

	if (GetSoundMgr()->m_b3DReverb && !(m_dwPlaySoundFlags & PLAYSOUND_REVERB))
	{
		fZero = 0.0f;
		AIL_set_3D_sample_preference(m_h3DSample, "EAX sample reverb mix", &fZero);
	}

	AIL_unlock();
	return 0;
}


// Starts the output of the sample at the time of the timer. Returns
// 0, or 1 on an error. Client 0x45bea0.
DRESULT CSoundInstance::StartRendering()
{
	CStreamingSoundBuffer *pBuffer;
	WAVEFORMATEX *pWaveFormat;
	DDWORD dwPos;
	long iBuffer;

	if (!m_hSample && !m_h3DSample)
		return 1;

	if (!m_pSoundBuffer)
		return 1;

	// The loop count.
	if ((m_dwPlaySoundFlags & PLAYSOUND_LOOP) && !(m_pSoundBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM))
	{
		AIL_lock();
		if (m_hSample)
			AIL_set_sample_loop_count(m_hSample, 0);
		else
			AIL_set_3D_sample_loop_count(m_h3DSample, 0);
		AIL_unlock();
	}

	m_nNumCollisions = 0;

	pBuffer = (CStreamingSoundBuffer*)m_pSoundBuffer;
	pWaveFormat = &pBuffer->m_WaveFormat;
	if (!pWaveFormat)
		return 1;

	if (pBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM)
	{
		GetSoundMgr()->Lock();

		// At the start, the buffer has the first data.
		if (m_dwTimer == pBuffer->GetDuration())
		{
			AIL_lock();
			iBuffer = AIL_sample_buffer_ready(m_hSample);
			if (iBuffer != -1)
			{
				AIL_load_sample_buffer(m_hSample, iBuffer, pBuffer->m_pSoundData, pBuffer->m_dwBufferSize);
				m_pStream->m_dwFilePos = m_pStream->m_dwBufferSize + pBuffer->m_dwDataStart;
			}
			else
			{
				m_pStream->m_dwFilePos = pBuffer->m_dwDataStart;
			}
			AIL_unlock();
		}
		else
		{
			dwPos = (DDWORD)((pBuffer->m_dwDuration - m_dwTimer) * pWaveFormat->nAvgBytesPerSec * 0.001);
			dwPos = dwPos - dwPos % pWaveFormat->nBlockAlign + pBuffer->m_dwDataStart;
			m_pStream->m_dwFilePos = MIN(dwPos, pBuffer->m_dwDataStart + pBuffer->m_dwDataSize);

			AIL_lock();
			iBuffer = AIL_sample_buffer_ready(m_hSample);
			if (iBuffer != -1)
				AIL_load_sample_buffer(m_hSample, iBuffer, m_pStream->m_pBuffers[iBuffer], m_pStream->FillBuffer((DBYTE)iBuffer));
			AIL_unlock();
		}

		GetSoundMgr()->Unlock();
	}
	else if (m_h3DSample)
	{
		dwPos = (DDWORD)((1.0f - (float)m_dwTimer / (float)pBuffer->m_dwDuration) * (float)pBuffer->m_dwDataSize);
		dwPos -= dwPos % pWaveFormat->nBlockAlign;
		AIL_lock();
		AIL_set_3D_sample_offset(m_h3DSample, dwPos);
		AIL_resume_3D_sample(m_h3DSample);
		AIL_unlock();
	}
	else
	{
		dwPos = pBuffer->m_dwDuration - m_dwTimer;
		AIL_lock();
		AIL_set_sample_ms_position(m_hSample, dwPos);
		AIL_resume_sample(m_hSample);
		AIL_unlock();
	}

	m_dwSoundInstanceFlags &= ~SOUNDINSTANCEFLAG_ENDLOOP;
	m_dwSoundInstanceFlags |= SOUNDINSTANCEFLAG_PLAYING | SOUNDINSTANCEFLAG_WASPLAYING;

	// Record the time.
	AIL_lock();
	m_dwLastTime = AIL_ms_count();
	AIL_unlock();

	return 0;
}


// Two instances of one buffer that start at nearly the same time
// collide: the second one waits a frame. Returns FALSE if the
// instance cannot play now. Client 0x45c120.
BOOL CSoundInstance::CanPlay()
{
	CSoundInstance *pOther;
	DLink *pCur;
	DDWORD nCollisions;

	if (!m_pSoundBuffer)
		return TRUE;

	if (m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PAUSED)
		return FALSE;

	if (m_dwTimer > m_pSoundBuffer->m_dwDuration)
		return FALSE;

	if (m_pSoundBuffer->m_InstanceList.m_nElements > 1)
	{
		nCollisions = 0;
		pCur = m_pSoundBuffer->m_InstanceList.m_Head.m_pNext;
		while (pCur != &m_pSoundBuffer->m_InstanceList.m_Head && nCollisions < 1)
		{
			pOther = (CSoundInstance*)pCur->m_pData;
			pCur = pCur->m_pNext;

			if (pOther && pOther != this && (pOther->m_hSample || pOther->m_h3DSample))
			{
				if (abs((int)(pOther->m_dwTimer - m_dwTimer)) < 5)
					nCollisions++;
			}
		}

		if (nCollisions > 0)
		{
			m_nNumCollisions++;
			return FALSE;
		}
	}

	return TRUE;
}


// Fills the stream buffers that Miles has played. Returns 0, or 1 if
// the instance does not stream. Client 0x45c1b0.
DRESULT CSoundInstance::UpdateStream()
{
	long iBuffer;

	if (!m_hSample || !m_pStream)
		return 1;

	AIL_lock();
	iBuffer = AIL_sample_buffer_ready(m_hSample);
	if (iBuffer != -1)
		AIL_load_sample_buffer(m_hSample, iBuffer, m_pStream->m_pBuffers[iBuffer], m_pStream->FillBuffer((DBYTE)iBuffer));
	AIL_unlock();

	return 0;
}


// Client 0x45c210.
DRESULT CSoundInstance::Unload()
{
	Silence();

	if (m_pSoundBuffer)
	{
		dl_RemoveAt(&m_pSoundBuffer->m_InstanceList, &m_BufferLink);
		m_pSoundBuffer = DNULL;
	}
	dl_TieOff(&m_BufferLink);

	if (m_pStream)
	{
		m_pStream->Term();
		g_SoundStreamBank.Free(m_pStream);
		m_pStream = DNULL;
	}

	return 0;
}


// Returns 0, or 1 on an error. Client 0x45c280.
DRESULT CSoundInstance::Reload()
{
	// Start fresh.
	Unload();

	// Make sure that the file still exists.
	if (!m_pFileIdent || !m_pFileIdent->m_pData)
		return 1;

	m_pSoundBuffer = (CSoundBuffer*)m_pFileIdent->m_pData;
	if (!m_pSoundBuffer)
		return 1;

	if (m_pSoundBuffer->m_dwFlags & SOUNDBUFFERFLAG_STREAM)
	{
		m_pStream = g_SoundStreamBank.Allocate();
		if (m_pStream->Init((CStreamingSoundBuffer*)m_pSoundBuffer, this))
		{
			Term();
			return 1;
		}
	}

	dl_AddTail(&m_pSoundBuffer->m_InstanceList, &m_BufferLink, this);
	return 0;
}


//------------------------------------------------------------------
// CLocalSoundInstance
//------------------------------------------------------------------

// Client 0x45c330.
DRESULT CLocalSoundInstance::Init(CSoundBuffer *pSoundBuffer, PlaySoundInfo *pPlaySoundInfo, DDWORD dwOffsetTime)
{
	DRESULT dResult;

	if ((dResult = CSoundInstance::Init(pSoundBuffer, pPlaySoundInfo, dwOffsetTime)) != 0)
		return dResult;

	// Local sounds are always in earshot.
	m_dwSoundInstanceFlags |= SOUNDINSTANCEFLAG_EARSHOT;

	SetPosition(&GetSoundMgr()->m_vListenerPosition, TRUE);
	m_fInnerRadius = 5.0f;
	m_fOuterRadius = 10.0f;

	return 0;
}


// Client 0x45c380.
DRESULT CLocalSoundInstance::UpdateOutput(DDWORD dwFrameTime)
{
	ReverbProperties reverbProperties;
	DVector vPosition, vUp, vTemp;
	H3DPOBJECT h3DListener;

	// Make sure that we have a channel.
	if (!m_hSample && !m_h3DSample)
		return 1;

	if (GetSoundMgr()->m_bCommitChanges || !(m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING))
	{
		if (m_hSample)
		{
			if (GetSoundMgr()->m_bSWReverb && (m_dwPlaySoundFlags & PLAYSOUND_REVERB))
			{
				reverbProperties.m_dwParams = REVERBPARAM_VOLUME | REVERBPARAM_REFLECTTIME | REVERBPARAM_DECAYTIME;
				GetSoundMgr()->GetReverbProperties(&reverbProperties);
				AIL_lock();
				AIL_set_sample_reverb(m_hSample, reverbProperties.m_fVolume, reverbProperties.m_fReflectTime, reverbProperties.m_fDecayTime);
				AIL_unlock();
			}
		}
		else
		{
			// Put the sound in front of the listener. The position is
			// relative to the listener.
			h3DListener = GetSoundMgr()->m_h3DListener;
			AIL_lock();
			AIL_3D_orientation(h3DListener, &vPosition.x, &vPosition.y, &vPosition.z, &vUp.x, &vUp.y, &vUp.z);
			VEC_MULSCALAR(vPosition, vPosition, 5.0f);
			AIL_3D_position(m_h3DSample, &vTemp.x, &vTemp.y, &vTemp.z);
			if (VEC_DISTSQR(vTemp, vPosition) > 0.5f)
				AIL_set_3D_position(m_h3DSample, vPosition.x, vPosition.y, vPosition.z);
			AIL_unlock();
		}
	}

	// Check if not played yet.
	if (!(m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING))
	{
		if (StartRendering() != 0)
			return 1;
	}

	return 0;
}


//------------------------------------------------------------------
// CAmbientSoundInstance
//------------------------------------------------------------------

// Client 0x45c520.
CAmbientSoundInstance::CAmbientSoundInstance()
{
	VEC_INIT(m_vPosition);
	m_fInnerRadius = 0.0f;
	m_fOuterRadius = 0.0f;
	m_eType = SOUNDTYPE_AMBIENT;
}


// Client 0x45c550.
DRESULT CAmbientSoundInstance::Init(CSoundBuffer *pSoundBuffer, PlaySoundInfo *pPlaySoundInfo, DDWORD dwOffsetTime)
{
	DRESULT dResult;

	if ((dResult = CSoundInstance::Init(pSoundBuffer, pPlaySoundInfo, dwOffsetTime)) != 0)
		return dResult;

	SetPosition(&pPlaySoundInfo->m_vPosition, FALSE);
	m_fInnerRadius = pPlaySoundInfo->m_fInnerRadius;
	m_fOuterRadius = pPlaySoundInfo->m_fOuterRadius + 0.01f;

	return 0;
}


// The priority and the earshot flag from the distance to the
// listener. Client 0x45c5a0 (the linker uses this code for
// C3DSoundInstance::Preupdate too).
DRESULT CAmbientSoundInstance::Preupdate(DVector *pListenerPos)
{
	float fDist;

	if (m_dwPlaySoundFlags & PLAYSOUND_CLIENTLOCAL)
	{
		if (g_pClientMgr->m_pCurShell && g_pClientMgr->m_pCurShell->m_Unknown_0xac)
		{
			m_vPosition.x = ((LTObject*)g_pClientMgr->m_pCurShell->m_Unknown_0xac)->m_Pos.x;
			m_vPosition.y = ((LTObject*)g_pClientMgr->m_pCurShell->m_Unknown_0xac)->m_Pos.y;
			m_vPosition.z = ((LTObject*)g_pClientMgr->m_pCurShell->m_Unknown_0xac)->m_Pos.z;
		}
	}

	// The distance from the listener to the sound.
	fDist = VEC_DIST(*pListenerPos, m_vPosition);

	// The priority, between 0 and 1.
	if (fDist > 1.0f)
		m_fModifiedPriority = (float)m_nVolume * 0.01f / fDist;
	else
		m_fModifiedPriority = (float)m_nVolume * 0.01f;

	// Offset by the real priority.
	m_fModifiedPriority += (float)m_nPriority;

	if (fDist <= m_fOuterRadius * 1.5f)
		m_dwSoundInstanceFlags |= SOUNDINSTANCEFLAG_EARSHOT;
	else
		m_dwSoundInstanceFlags &= ~SOUNDINSTANCEFLAG_EARSHOT;

	return 0;
}


// Client 0x45c6a0. The two distances are VEC_DISTSQR written out: the
// parentheses around one part give the retail order of the additions
// (x, z, y in the first, x, y, z in the second).
DRESULT CAmbientSoundInstance::UpdateOutput(DDWORD dwFrameTime)
{
	ReverbProperties reverbProperties;
	DBYTE nScaledVolume;
	float fDist, fDistSqrd, fScale;
	DVector vPosition, vUp, vTemp;

	// Make sure that we have a channel.
	if (!m_hSample && !m_h3DSample)
		return 1;

	if (GetSoundMgr()->m_bCommitChanges || !(m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING))
	{
		if (m_hSample)
		{
			// The distance from the listener to the sound.
			fDistSqrd = (GetSoundMgr()->GetListenerPosition().x - m_vPosition.x) * (GetSoundMgr()->GetListenerPosition().x - m_vPosition.x) +
				(GetSoundMgr()->GetListenerPosition().y - m_vPosition.y) * (GetSoundMgr()->GetListenerPosition().y - m_vPosition.y) +
				((GetSoundMgr()->GetListenerPosition().z - m_vPosition.z) * (GetSoundMgr()->GetListenerPosition().z - m_vPosition.z));

			// The volume scale from the distance.
			if (fDistSqrd <= m_fInnerRadius * m_fInnerRadius)
				fScale = 1.0f;
			else if (fDistSqrd >= m_fOuterRadius * m_fOuterRadius)
				fScale = 0.0f;
			else
			{
				// From 1.0 at the inner radius to 0 at the outer radius.
				fDist = (float)sqrt(fDistSqrd);
				fScale = 1.0f - (fDist - m_fInnerRadius) / (m_fOuterRadius - m_fInnerRadius);
			}

			// Scale the volume for the roll-off.
			nScaledVolume = (DBYTE)(m_nVolume * fScale);
			nScaledVolume = MIN(nScaledVolume, 100);

			AIL_lock();
			if (nScaledVolume != (DBYTE)AIL_sample_volume(m_hSample))
				AIL_set_sample_volume(m_hSample, nScaledVolume);
			AIL_unlock();

			if (GetSoundMgr()->m_bSWReverb && (m_dwPlaySoundFlags & PLAYSOUND_REVERB))
			{
				reverbProperties.m_dwParams = REVERBPARAM_VOLUME | REVERBPARAM_REFLECTTIME | REVERBPARAM_DECAYTIME;
				GetSoundMgr()->GetReverbProperties(&reverbProperties);
				AIL_lock();
				AIL_set_sample_reverb(m_hSample, reverbProperties.m_fVolume, reverbProperties.m_fReflectTime, reverbProperties.m_fDecayTime);
				AIL_unlock();
			}
		}
		else
		{
			fDist = (float)sqrt((GetSoundMgr()->GetListenerPosition().x - m_vPosition.x) * (GetSoundMgr()->GetListenerPosition().x - m_vPosition.x) +
				((GetSoundMgr()->GetListenerPosition().y - m_vPosition.y) * (GetSoundMgr()->GetListenerPosition().y - m_vPosition.y)) +
				(GetSoundMgr()->GetListenerPosition().z - m_vPosition.z) * (GetSoundMgr()->GetListenerPosition().z - m_vPosition.z));

			// Put the sound in front of the listener, at the distance.
			// The position is relative to the listener.
			VEC_COPY(vPosition, GetSoundMgr()->GetListenerForward());
			VEC_CROSS(vUp, vPosition, GetSoundMgr()->GetListenerRight());
			VEC_MULSCALAR(vPosition, vPosition, fDist);

			AIL_lock();
			AIL_3D_position(m_h3DSample, &vTemp.x, &vTemp.y, &vTemp.z);
			if (VEC_DISTSQR(vTemp, vPosition) > 0.5f)
				AIL_set_3D_position(m_h3DSample, vPosition.x, vPosition.y, vPosition.z);
			AIL_unlock();
		}
	}

	// Check if not played yet.
	if (!(m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING))
	{
		if (StartRendering() != 0)
			return 1;
	}

	return 0;
}


//------------------------------------------------------------------
// C3DSoundInstance
//------------------------------------------------------------------

// Client 0x45ca10.
C3DSoundInstance::C3DSoundInstance()
{
	VEC_INIT(m_vPosition);
	VEC_INIT(m_vLastPosition);
	VEC_INIT(m_vVelocity);
	m_fInnerRadius = 0.0f;
	m_fOuterRadius = 0.0f;
	m_eType = SOUNDTYPE_3D;
}


// Client 0x45ca60.
DRESULT C3DSoundInstance::SetPosition(DVector *pPos, BOOL bTeleport)
{
	VEC_COPY(m_vPosition, *pPos);
	if (bTeleport)
	{
		VEC_COPY(m_vLastPosition, *pPos);
		VEC_INIT(m_vVelocity);
	}

	return 0;
}


// Client 0x45cab0.
DRESULT C3DSoundInstance::Init(CSoundBuffer *pSoundBuffer, PlaySoundInfo *pPlaySoundInfo, DDWORD dwOffsetTime)
{
	DRESULT dResult;

	if ((dResult = CSoundInstance::Init(pSoundBuffer, pPlaySoundInfo, dwOffsetTime)) != 0)
		return dResult;

	SetPosition(&pPlaySoundInfo->m_vPosition, TRUE);
	m_fInnerRadius = pPlaySoundInfo->m_fInnerRadius;
	m_fOuterRadius = pPlaySoundInfo->m_fOuterRadius + 0.01f;

	return 0;
}


// The same code as CAmbientSoundInstance::Preupdate (the linker
// keeps one copy, Client 0x45c5a0).
DRESULT C3DSoundInstance::Preupdate(DVector *pListenerPos)
{
	float fDist;

	if (m_dwPlaySoundFlags & PLAYSOUND_CLIENTLOCAL)
	{
		if (g_pClientMgr->m_pCurShell && g_pClientMgr->m_pCurShell->m_Unknown_0xac)
		{
			m_vPosition.x = ((LTObject*)g_pClientMgr->m_pCurShell->m_Unknown_0xac)->m_Pos.x;
			m_vPosition.y = ((LTObject*)g_pClientMgr->m_pCurShell->m_Unknown_0xac)->m_Pos.y;
			m_vPosition.z = ((LTObject*)g_pClientMgr->m_pCurShell->m_Unknown_0xac)->m_Pos.z;
		}
	}

	fDist = VEC_DIST(*pListenerPos, m_vPosition);

	if (fDist > 1.0f)
		m_fModifiedPriority = (float)m_nVolume * 0.01f / fDist;
	else
		m_fModifiedPriority = (float)m_nVolume * 0.01f;

	m_fModifiedPriority += (float)m_nPriority;

	if (fDist <= m_fOuterRadius * 1.5f)
		m_dwSoundInstanceFlags |= SOUNDINSTANCEFLAG_EARSHOT;
	else
		m_dwSoundInstanceFlags &= ~SOUNDINSTANCEFLAG_EARSHOT;

	return 0;
}


// Client 0x45cb00. The distance factor comes from the inline
// GetDistanceFactor (the 3.x name): retail gets the three values before
// it pushes the arguments. fScale starts as a copy of fDistSqrd (retail
// copies the stack slot).
DRESULT C3DSoundInstance::UpdateOutput(DDWORD dwFrameTime)
{
	ReverbProperties reverbProperties;
	DDWORD nVolume, nPan;
	float fDistSqrd, fInvDist, fScale, fFrontScale;
	DVector vRelPos, vNormRelPos, vPosition, vVelocity, vTemp;

	// Make sure that we have a channel.
	if (!m_hSample && !m_h3DSample)
		return 1;

	if (GetSoundMgr()->m_bCommitChanges || !(m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING))
	{
		// The velocity, in units per millisecond.
		VEC_SUB(m_vVelocity, m_vPosition, m_vLastPosition);
		if (dwFrameTime > 0)
		{
			VEC_DIVSCALAR(m_vVelocity, m_vVelocity, (float)dwFrameTime);
		}
		else
		{
			VEC_INIT(m_vVelocity);
		}
		VEC_COPY(m_vLastPosition, m_vPosition);

		// The distance from the listener to the sound.
		VEC_SUB(vRelPos, GetSoundMgr()->GetListenerPosition(), m_vPosition);
		fDistSqrd = VEC_MAGSQR(vRelPos);
		fInvDist = VEC_INVMAG(vRelPos);
		VEC_MULSCALAR(vNormRelPos, vRelPos, fInvDist);

		// A 2D sample pans the 3D sound.
		if (m_hSample)
		{
			// The volume scale from the distance.
			fScale = fDistSqrd;
			if (fScale <= (m_fInnerRadius * m_fInnerRadius))
				fScale = 1.0f;
			else if (fScale >= m_fOuterRadius * m_fOuterRadius)
				fScale = 0.0f;
			else
				fScale = 1.0f - ((float)sqrt(fScale) - m_fInnerRadius) / (m_fOuterRadius - m_fInnerRadius);

			// A sound behind the listener is quieter, by at most 25%.
			fFrontScale = VEC_DOT(vNormRelPos, GetSoundMgr()->GetListenerForward());
			if (fFrontScale < 0.0f)
				fFrontScale = 1.0f;
			else
				fFrontScale = 1.0f - 0.25f * fFrontScale;

			nVolume = (DDWORD)((float)m_nVolume * fFrontScale * fScale);
			nVolume = MIN(nVolume, 100);

			AIL_lock();
			if (nVolume != (DDWORD)AIL_sample_volume(m_hSample))
				AIL_set_sample_volume(m_hSample, nVolume);
			AIL_unlock();

			// The pan. Always play a little on the other side.
			fScale = -VEC_DOT(vNormRelPos, GetSoundMgr()->GetListenerRight());
			if (fScale < -0.75f)
				fScale = -0.75f;
			else if (fScale > 0.75f)
				fScale = 0.75f;
			nPan = (DDWORD)((fScale + 1.0f) * 64.0f);

			AIL_lock();
			if (nPan != (DDWORD)AIL_sample_pan(m_hSample))
				AIL_set_sample_pan(m_hSample, nPan);
			AIL_unlock();

			if (GetSoundMgr()->m_bSWReverb && (m_dwPlaySoundFlags & PLAYSOUND_REVERB))
			{
				reverbProperties.m_dwParams = REVERBPARAM_VOLUME | REVERBPARAM_REFLECTTIME | REVERBPARAM_DECAYTIME;
				GetSoundMgr()->GetReverbProperties(&reverbProperties);
				AIL_lock();
				AIL_set_sample_reverb(m_hSample, reverbProperties.m_fVolume, reverbProperties.m_fReflectTime, reverbProperties.m_fDecayTime);
				AIL_unlock();
			}
		}
		else
		{
			// The position and the velocity are relative to the
			// listener.
			VEC_SUB(vPosition, m_vPosition, GetSoundMgr()->GetListenerPosition());

			AIL_lock();
			AIL_3D_position(m_h3DSample, &vTemp.x, &vTemp.y, &vTemp.z);
			if (VEC_DISTSQR(vTemp, vPosition) > 0.5f)
				AIL_set_3D_position(m_h3DSample, vPosition.x, vPosition.y, vPosition.z);

			VEC_SUB(vVelocity, m_vVelocity, GetSoundMgr()->m_vListenerVelocity);
			AIL_3D_velocity(m_h3DSample, &vTemp.x, &vTemp.y, &vTemp.z);
			if (VEC_DISTSQR(vTemp, vVelocity) > 0.5f)
			{
				AIL_set_3D_velocity_vector(m_h3DSample,
					vVelocity.x * GetSoundMgr()->GetDistanceFactor(),
					vVelocity.y * GetSoundMgr()->GetDistanceFactor(),
					vVelocity.z * GetSoundMgr()->GetDistanceFactor());
			}
			AIL_unlock();
		}
	}

	// Check if not played yet.
	if (!(m_dwSoundInstanceFlags & SOUNDINSTANCEFLAG_PLAYING))
	{
		if (StartRendering() != 0)
			return 1;
	}

	return 0;
}
