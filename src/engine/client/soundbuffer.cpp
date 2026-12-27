//------------------------------------------------------------------
//
//	FILE	  : soundbuffer.cpp
//
//	PURPOSE	  : CSoundBuffer and CStreamingSoundBuffer: the wave
//              data of one sound file, in memory or streamed from
//              the file.
//
//	NOTE	  : Client.exe 0x45a3b0..0x45b25b. The file name and the
//              class names are from the LithTech 3.x engine
//              (sound/src/soundbuffer.cpp); the survey had this code
//              in ?sound.cpp.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "soundmgr.h"


// The memory of all the sound buffers (g_SoundBufferMemory, Client
// 0x48bddc): memorywatch.cpp defines it.


//------------------------------------------------------------------
// The helpers of the stream reads (names ours).
//------------------------------------------------------------------

inline DDWORD GetStreamPos(DStream *pStream)
{
	unsigned long pos;
	pStream->GetPos(&pos);
	return pos;
}

inline DDWORD GetStreamLen(DStream *pStream)
{
	unsigned long len;
	pStream->GetLen(&len);
	return len;
}


//------------------------------------------------------------------
// Reads the RIFF chunks of a wave file. Gives the format, and the
// position and the size of the data. Client 0x45aa10.
//------------------------------------------------------------------

static BOOL GetWaveInfo(DStream *pStream, WAVEFORMATEX *pWaveFormat, DDWORD *pDataPos, DDWORD *pDataSize)
{
	DDWORD dwRiff, dwTag, dwLen, dwEnd, dwNext, dwSize;
	BOOL bFormat, bData;

	bFormat = FALSE;
	bData = FALSE;

	pStream->SeekTo(0);
	pStream->Read(&dwRiff, 4);
	pStream->Read(&dwLen, 4);
	pStream->Read(&dwTag, 4);

	if (dwRiff != mmioFOURCC('R', 'I', 'F', 'F') || dwTag != mmioFOURCC('W', 'A', 'V', 'E'))
		return FALSE;

	dwEnd = GetStreamPos(pStream) + dwLen - 4;
	if (dwEnd > GetStreamLen(pStream))
		dwEnd = GetStreamLen(pStream);

#ifdef LITHTECH_MODERN
	// M-B81: skip the data of each chunk that is not used, and stay in the
	// stream.
	dwNext = GetStreamPos(pStream);
	while (dwNext < dwEnd && GetStreamLen(pStream) - dwNext >= 8)
	{
		pStream->SeekTo(dwNext);
		pStream->Read(&dwTag, 4);
		pStream->Read(&dwLen, 4);
		dwNext += 8;

		if (dwTag == mmioFOURCC('f', 'm', 't', ' '))
		{
			dwSize = sizeof(WAVEFORMATEX);
			if (dwLen < dwSize)
				dwSize = dwLen;
			pStream->Read(pWaveFormat, dwSize);
			bFormat = TRUE;
		}
		else if (dwTag == mmioFOURCC('d', 'a', 't', 'a'))
		{
			*pDataPos = dwNext;
			*pDataSize = dwLen;
			bData = TRUE;
		}

		if (bFormat && bData)
			return TRUE;

		if (dwLen >= GetStreamLen(pStream) - dwNext)
			break;

		// Chunks start on an even byte.
		dwNext += dwLen + (dwLen & 1);
	}
#else
	while (GetStreamPos(pStream) < dwEnd)
	{
		pStream->Read(&dwTag, 4);
		pStream->Read(&dwLen, 4);

		if (dwTag == mmioFOURCC('f', 'm', 't', ' '))
		{
			dwNext = GetStreamPos(pStream) + dwLen;
			dwSize = sizeof(WAVEFORMATEX);
			if (dwLen < dwSize)
				dwSize = dwLen;
			pStream->Read(pWaveFormat, dwSize);
			pStream->SeekTo(dwNext);
			bFormat = TRUE;
		}
		else if (dwTag == mmioFOURCC('d', 'a', 't', 'a'))
		{
			*pDataPos = GetStreamPos(pStream);
			*pDataSize = dwLen;
			bData = TRUE;
		}

		if (bFormat && bData)
			return TRUE;

		// RETAIL BUG: only the 'fmt ' chunk is skipped. The data of any
		// other chunk is read as the next chunk header. A file with a
		// chunk before 'fmt ', or with 'data' before 'fmt ', fails.

		// Chunks start on an even byte.
		if ((GetStreamPos(pStream) & 1) == 1)
			pStream->SeekTo(GetStreamPos(pStream) + 1);
	}
#endif

	return FALSE;
}


//------------------------------------------------------------------
// CSoundBuffer
//------------------------------------------------------------------

// Client 0x45a3b0.
CSoundBuffer::CSoundBuffer()
{
	m_pFileIdent = DNULL;
	m_dwFlags = 0;
	m_pSoundData = DNULL;
	m_dwDataSize = 0;
	m_nSampleType = 0;
	dl_InitList(&m_InstanceList);
	m_dwBufferSize = 0;
}


// Client 0x45a400 (the scalar deleting destructor: 0x45a3e0).
CSoundBuffer::~CSoundBuffer()
{
	Term();
}


// Loads the whole wave data of the file. Returns 0, or 1 on an
// error. Client 0x45a410. The statement order of the 16 to 8 bit block
// and of the m_SoundInfo block (the two pointers last) decides the
// registers.
DRESULT CSoundBuffer::Init(ClientFileIdent *pFileIdent, DDWORD dwFlags)
{
	DStream *pStream;
	DDWORD dwDataPos;
	DBYTE *pNewData;

	Term();

	m_pFileIdent = pFileIdent;
	m_dwFlags = dwFlags | SOUNDBUFFERFLAG_LOADED;

	pStream = cfm_OpenFileIdent(g_pClientMgr->m_hFileMgr, m_pFileIdent);
	if (!pStream)
	{
		if (g_DebugLevel >= 2)
			dsi_ConsolePrint("Missing sound file %s", m_pFileIdent->m_Filename);
		return 1;
	}

	pStream->SeekTo(0);
	if (!GetWaveInfo(pStream, &m_WaveFormat, &dwDataPos, &m_dwDataSize))
	{
		pStream->Release();
		if (g_DebugLevel >= 2)
			dsi_ConsolePrint("Corrupt sound file %s", m_pFileIdent->m_Filename);
		return 1;
	}

	pStream->SeekTo(dwDataPos);
	m_dwBufferSize = m_dwDataSize;
	m_pSoundData = new DBYTE[m_dwBufferSize];
	pStream->Read(m_pSoundData, m_dwBufferSize);
	pStream->Release();

	if ((m_dwFlags & SOUNDBUFFERFLAG_CONVERT16TO8) || GetSoundMgr()->m_bConvert16to8)
	{
		if (m_WaveFormat.wBitsPerSample == 16 && m_WaveFormat.wFormatTag == WAVE_FORMAT_PCM)
		{
			m_dwDataSize >>= 1;
			m_dwBufferSize = m_dwDataSize;
			m_WaveFormat.wBitsPerSample = 8;
			m_WaveFormat.nAvgBytesPerSec >>= 1;
			m_WaveFormat.nBlockAlign >>= 1;
			pNewData = new DBYTE[m_dwBufferSize];
			CopySoundData16to8(pNewData, m_pSoundData, m_dwBufferSize);
			delete m_pSoundData;
			m_pSoundData = pNewData;
		}
	}

	g_SoundBufferMemory += m_dwBufferSize;

	switch (((m_WaveFormat.nChannels + 1) * m_WaveFormat.wBitsPerSample) >> 3)
	{
		case 2: m_nSampleType = DIG_F_MONO_8; break;
		case 4: m_nSampleType = DIG_F_MONO_16; break;
		case 3: m_nSampleType = DIG_F_STEREO_8; break;
		case 6: m_nSampleType = DIG_F_STEREO_16; break;
		default:
			Term();
			return 1;
	}

	m_SoundInfo.format = m_WaveFormat.wFormatTag;
	m_SoundInfo.data_len = m_dwDataSize;
	m_SoundInfo.rate = m_WaveFormat.nSamplesPerSec;
	m_SoundInfo.bits = m_WaveFormat.wBitsPerSample;
	m_SoundInfo.channels = m_WaveFormat.nChannels;
	m_SoundInfo.samples = m_dwDataSize / m_WaveFormat.nBlockAlign;
	m_SoundInfo.block_size = m_WaveFormat.nBlockAlign;
	m_SoundInfo.data_ptr = m_pSoundData;
	m_SoundInfo.initial_ptr = m_pSoundData;

	m_dwDuration = (DDWORD)((float)m_dwDataSize * 1000.0f / (float)m_WaveFormat.nAvgBytesPerSec + 0.5f);

	if (g_DebugLevel >= 2)
		dsi_ConsolePrint("Loaded sound file %s", m_pFileIdent->m_Filename);

	dl_InitList(&m_InstanceList);
	m_pFileIdent->m_pData = this;
	return 0;
}


// Client 0x45a6a0.
void CSoundBuffer::Term()
{
	DLink *pCur, *pNext;

	if (m_pFileIdent)
		m_pFileIdent->m_pData = DNULL;
	m_pFileIdent = DNULL;

	pCur = m_InstanceList.m_Head.m_pNext;
	while (pCur != &m_InstanceList.m_Head)
	{
		pNext = pCur->m_pNext;
		((CSoundInstance*)pCur->m_pData)->Term();
		dl_RemoveAt(&m_InstanceList, pCur);
		dl_TieOff(pCur);
		pCur = pNext;
	}
	dl_InitList(&m_InstanceList);

	m_dwFlags = 0;

	if (m_pSoundData)
	{
		g_SoundBufferMemory -= m_dwBufferSize;
		delete m_pSoundData;
		m_pSoundData = DNULL;
		m_dwDataSize = 0;
	}
}


// Frees the wave data. The instances stay. Client 0x45a730.
DRESULT CSoundBuffer::Unload()
{
	DLink *pCur, *pNext;

	pCur = m_InstanceList.m_Head.m_pNext;
	while (pCur != &m_InstanceList.m_Head)
	{
		pNext = pCur->m_pNext;
		dl_RemoveAt(&m_InstanceList, pCur);
		dl_TieOff(pCur);
		pCur = pNext;
	}
	dl_InitList(&m_InstanceList);

	if (m_pSoundData)
	{
		g_SoundBufferMemory -= m_dwBufferSize;
		delete m_pSoundData;
		m_pSoundData = DNULL;
		m_dwDataSize = 0;
	}

	return 0;
}


// Loads the wave data again after Unload. Client 0x45a7a0.
DRESULT CSoundBuffer::Reload()
{
	DStream *pStream;
	DDWORD dwDataPos;
	DBYTE *pNewData;

	Unload();

	if (!m_pFileIdent)
		return 1;

	pStream = cfm_OpenFileIdent(g_pClientMgr->m_hFileMgr, m_pFileIdent);
	if (!pStream)
	{
		if (g_DebugLevel >= 2)
			dsi_ConsolePrint("Missing sound file %s", m_pFileIdent->m_Filename);
		return 1;
	}

	pStream->SeekTo(0);
	if (!GetWaveInfo(pStream, &m_WaveFormat, &dwDataPos, &m_dwDataSize))
	{
		pStream->Release();
		if (g_DebugLevel >= 2)
			dsi_ConsolePrint("Corrupt sound file %s", m_pFileIdent->m_Filename);
		return 1;
	}

	pStream->SeekTo(dwDataPos);
	m_dwBufferSize = m_dwDataSize;
	m_pSoundData = new DBYTE[m_dwBufferSize];
	pStream->Read(m_pSoundData, m_dwDataSize);
	pStream->Release();

	if ((m_dwFlags & SOUNDBUFFERFLAG_CONVERT16TO8) || GetSoundMgr()->m_bConvert16to8)
	{
		if (m_WaveFormat.wBitsPerSample == 16 && m_WaveFormat.wFormatTag == WAVE_FORMAT_PCM)
		{
			m_dwDataSize >>= 1;
			m_dwBufferSize = m_dwDataSize;
			m_WaveFormat.wBitsPerSample = 8;
			m_WaveFormat.nAvgBytesPerSec >>= 1;
			m_WaveFormat.nBlockAlign >>= 1;
			pNewData = new DBYTE[m_dwBufferSize];
			CopySoundData16to8(pNewData, m_pSoundData, m_dwBufferSize);
			delete m_pSoundData;
			m_pSoundData = pNewData;
		}
	}

	g_SoundBufferMemory += m_dwBufferSize;

	switch (((m_WaveFormat.nChannels + 1) * m_WaveFormat.wBitsPerSample) >> 3)
	{
		case 2: m_nSampleType = DIG_F_MONO_8; break;
		case 4: m_nSampleType = DIG_F_MONO_16; break;
		case 3: m_nSampleType = DIG_F_STEREO_8; break;
		case 6: m_nSampleType = DIG_F_STEREO_16; break;
		default:
			Term();
			return 1;
	}

	m_SoundInfo.format = m_WaveFormat.wFormatTag;
	m_SoundInfo.data_len = m_dwDataSize;
	m_SoundInfo.rate = m_WaveFormat.nSamplesPerSec;
	m_SoundInfo.bits = m_WaveFormat.wBitsPerSample;
	m_SoundInfo.channels = m_WaveFormat.nChannels;
	m_SoundInfo.samples = m_dwDataSize / m_WaveFormat.nBlockAlign;
	m_SoundInfo.block_size = m_WaveFormat.nBlockAlign;
	m_SoundInfo.data_ptr = m_pSoundData;
	m_SoundInfo.initial_ptr = m_pSoundData;

	m_dwDuration = (DDWORD)((float)m_dwDataSize * 1000.0f / (float)m_WaveFormat.nAvgBytesPerSec + 0.5f);

	if (g_DebugLevel >= 2)
		dsi_ConsolePrint("Loaded sound file %s", m_pFileIdent->m_Filename);

	return 0;
}


// Converts 16 bit samples to 8 bit samples. nSize is the size of the
// 8 bit data. Client 0x45abd0.
DRESULT CSoundBuffer::CopySoundData16to8(DBYTE *pDest, DBYTE *pSource, DDWORD nSize)
{
	DBYTE *pEnd;
	unsigned short *pSrc;

	pEnd = pDest + nSize;
	pSrc = (unsigned short*)pSource;
	while (pDest < pEnd)
	{
		*pDest = (DBYTE)(((DDWORD)*pSrc + 0x8000) >> 8);
		pSrc++;
		pDest++;
	}

	return 0;
}


//------------------------------------------------------------------
// CStreamingSoundBuffer
//------------------------------------------------------------------

// Client 0x45ac00.
CStreamingSoundBuffer::CStreamingSoundBuffer()
{
	m_pStream = DNULL;
	m_dwDataStart = 0;
	m_dwDataEnd = 0;
}


// Client 0x45ac40 (the scalar deleting destructor: 0x45ac20).
CStreamingSoundBuffer::~CStreamingSoundBuffer()
{
	Term();
}


// Opens the file and loads the first part of the data. The stream
// stays open. Client 0x45ac60.
DRESULT CStreamingSoundBuffer::Init(ClientFileIdent *pFileIdent, DDWORD dwFlags)
{
	Term();

	m_pFileIdent = pFileIdent;
	m_dwFlags = dwFlags;

	m_pStream = cfm_OpenFileIdent(g_pClientMgr->m_hFileMgr, m_pFileIdent);
	if (!m_pStream)
	{
		if (g_DebugLevel >= 2)
			dsi_ConsolePrint("Missing sound file %s", m_pFileIdent->m_Filename);
		return 1;
	}

	m_pStream->SeekTo(0);
	if (!GetWaveInfo(m_pStream, &m_WaveFormat, &m_dwDataStart, &m_dwDataSize))
	{
		m_pStream->Release();
#ifdef LITHTECH_MODERN
		m_pStream = DNULL;	// M-B81: Term must not release it again
#endif
		if (g_DebugLevel >= 2)
			dsi_ConsolePrint("Corrupt sound file %s", m_pFileIdent->m_Filename);
		return 1;
	}

	switch (((m_WaveFormat.nChannels + 1) * m_WaveFormat.wBitsPerSample) >> 3)
	{
		case 2: m_nSampleType = DIG_F_MONO_8; break;
		case 4: m_nSampleType = DIG_F_MONO_16; break;
		case 3: m_nSampleType = DIG_F_STEREO_8; break;
		case 6: m_nSampleType = DIG_F_STEREO_16; break;
		default:
			Term();
			return 1;
	}

	m_dwDuration = (DDWORD)((float)m_dwDataSize * 1000.0f / (float)m_WaveFormat.nAvgBytesPerSec + 0.5f);

	m_dwBufferSize = GetStreamBufferSize(this);
	if (!m_dwBufferSize)
	{
		m_pStream->Release();
#ifdef LITHTECH_MODERN
		m_pStream = DNULL;	// M-B81: Term must not release it again
#endif
		if (g_DebugLevel >= 2)
			dsi_ConsolePrint("Corrupt sound file %s", m_pFileIdent->m_Filename);
		return 1;
	}

	m_pStream->SeekTo(m_dwDataStart);
	m_pSoundData = new DBYTE[m_dwBufferSize];
	g_SoundBufferMemory += m_dwBufferSize;
	m_pStream->Read(m_pSoundData, m_dwBufferSize);
	m_dwDataEnd = m_dwDataStart + m_dwDataSize;

	m_SoundInfo.format = m_WaveFormat.wFormatTag;
	m_SoundInfo.data_len = m_dwDataSize;
	m_SoundInfo.rate = m_WaveFormat.nSamplesPerSec;
	m_SoundInfo.bits = m_WaveFormat.wBitsPerSample;
	m_SoundInfo.channels = m_WaveFormat.nChannels;
	m_SoundInfo.samples = m_dwDataSize / m_WaveFormat.nBlockAlign;
	m_SoundInfo.block_size = m_WaveFormat.nBlockAlign;
	m_SoundInfo.data_ptr = m_pSoundData;
	m_SoundInfo.initial_ptr = m_pSoundData;

	if (g_DebugLevel >= 2)
		dsi_ConsolePrint("Loaded sound file %s", m_pFileIdent->m_Filename);

	m_pFileIdent->m_pData = this;
	return 0;
}


// Client 0x45af30.
void CStreamingSoundBuffer::Term()
{
	if (m_pFileIdent)
		m_pFileIdent->m_pData = DNULL;
	m_pFileIdent = DNULL;

	if (m_pStream)
	{
		m_pStream->Release();
		m_pStream = DNULL;
	}
	m_dwDataStart = 0;

	CSoundBuffer::Term();
}


// Client 0x45af70.
DRESULT CStreamingSoundBuffer::Unload()
{
	if (m_pStream)
	{
		m_pStream->Release();
		m_pStream = DNULL;
	}
	m_dwDataStart = 0;

	return CSoundBuffer::Unload();
}


// Opens the file again after Unload. Client 0x45afa0.
DRESULT CStreamingSoundBuffer::Reload()
{
	Unload();

	if (!m_pFileIdent)
		return 1;

	m_pStream = cfm_OpenFileIdent(g_pClientMgr->m_hFileMgr, m_pFileIdent);
	if (!m_pStream)
	{
		if (g_DebugLevel >= 2)
			dsi_ConsolePrint("Missing sound file %s", m_pFileIdent->m_Filename);
		return 1;
	}

	m_pStream->SeekTo(0);
	if (!GetWaveInfo(m_pStream, &m_WaveFormat, &m_dwDataStart, &m_dwDataSize))
	{
		m_pStream->Release();
#ifdef LITHTECH_MODERN
		m_pStream = DNULL;	// M-B81: Term must not release it again
#endif
		if (g_DebugLevel >= 2)
			dsi_ConsolePrint("Corrupt sound file %s", m_pFileIdent->m_Filename);
		return 1;
	}

	switch (((m_WaveFormat.nChannels + 1) * m_WaveFormat.wBitsPerSample) >> 3)
	{
		case 2: m_nSampleType = DIG_F_MONO_8; break;
		case 4: m_nSampleType = DIG_F_MONO_16; break;
		case 3: m_nSampleType = DIG_F_STEREO_8; break;
		case 6: m_nSampleType = DIG_F_STEREO_16; break;
		default:
			Term();
			return 1;
	}

	m_dwDuration = (DDWORD)((float)m_dwDataSize * 1000.0f / (float)m_WaveFormat.nAvgBytesPerSec + 0.5f);

	m_dwBufferSize = GetStreamBufferSize(this);
	if (!m_dwBufferSize)
	{
		m_pStream->Release();
#ifdef LITHTECH_MODERN
		m_pStream = DNULL;	// M-B81: Term must not release it again
#endif
		if (g_DebugLevel >= 2)
			dsi_ConsolePrint("Corrupt sound file %s", m_pFileIdent->m_Filename);
		return 1;
	}

	m_pStream->SeekTo(m_dwDataStart);
	m_pSoundData = new DBYTE[m_dwBufferSize];
	g_SoundBufferMemory += m_dwBufferSize;
	m_pStream->Read(m_pSoundData, m_dwBufferSize);
	m_dwDataEnd = m_dwDataStart + m_dwDataSize;

	m_SoundInfo.format = m_WaveFormat.wFormatTag;
	m_SoundInfo.data_len = m_dwDataSize;
	m_SoundInfo.rate = m_WaveFormat.nSamplesPerSec;
	m_SoundInfo.bits = m_WaveFormat.wBitsPerSample;
	m_SoundInfo.channels = m_WaveFormat.nChannels;
	m_SoundInfo.samples = m_dwDataSize / m_WaveFormat.nBlockAlign;
	m_SoundInfo.block_size = m_WaveFormat.nBlockAlign;
	m_SoundInfo.data_ptr = m_pSoundData;
	m_SoundInfo.initial_ptr = m_pSoundData;

	if (g_DebugLevel >= 2)
		dsi_ConsolePrint("Loaded sound file %s", m_pFileIdent->m_Filename);

	return 0;
}
