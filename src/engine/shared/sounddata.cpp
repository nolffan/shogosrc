//------------------------------------------------------------------
//
//	FILE	  : sounddata.cpp
//
//	PURPOSE	  : CSoundData: reads the wave file and keeps the
//              duration of the file.
//
//	NOTE	  : Client.exe 0x45b260..0x45b4a8, server.dll
//              0x10028b8e..0x10028d66 (the survey had this code in
//              ?sound.cpp and in smoveabstract.cpp). The file name is
//              from the LithTech 3.x engine (sound/src/sounddata.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include <mmsystem.h>
#include "sounddata.h"


// The helpers of the stream reads (names ours).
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


// Reads the wave file. Returns TRUE if the file has a format and
// data. Client 0x45b260.
BOOL CSoundData::Init(UsedFile *pFile, DStream *pStream, DDWORD dwFileSize)
{
	WAVEFORMATEX waveFormat;
	DDWORD dwDataSize;

	dwDataSize = 0;
	if (!pFile || !pStream || !dwFileSize)
		return FALSE;

	Term();
	m_pFile = pFile;

	if (!GetWaveInfo(pStream, &waveFormat, &dwDataSize))
		return FALSE;

	m_fDuration = (float)dwDataSize / waveFormat.nAvgBytesPerSec + 0.5f;
	m_dwFlags = 1;
	return TRUE;
}


// Client 0x45b300.
void CSoundData::Term()
{
	m_fDuration = 0.0f;
	m_dwFlags = 0;
}


// Reads the RIFF chunks of a wave file. Gives the format and the
// size of the data. Client 0x45b310.
BOOL CSoundData::GetWaveInfo(DStream *pStream, WAVEFORMATEX *pWaveFormat, DDWORD *pDataSize)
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
