// library code: moves to src/lithshared/ later.
// ----------------------------------------------------------------------- //
//
// MODULE  : REDMGR.CPP
//
// PURPOSE : Red Book (CD audio) playback through MCI
//
// NOTES   : The lithshared RedMgr library, as cdaudio.dll links it
//           (0x100095b0..0x10009b80, after libcmt: the linker took it
//           from Redmgr.lib). The functions are in the retail order.
//           The later form of the same file (NOLF, AVP2) adds
//           PlayToEnd, GetTrackLenSeconds and Resume.
//
// ----------------------------------------------------------------------- //


// Includes...

#include <afxwin.h>
#include "redmgr.h"


// ----------------------------------------------------------------------- //
// 0x100095b0. The release build reports nothing.

void CRedMgr::OutMCIErr(MCIERROR nErr, char* sOut)
{
}


// ----------------------------------------------------------------------- //
// 0x100095c0. Finds the auxiliary device of the CD (for the volume), and
// opens the CD audio device (shared if it will not open alone) in TMSF.

BOOL CRedMgr::Init(HWND hWnd)
{
	AUXCAPS auxCaps;

	m_bOutputDevIDFound = FALSE;

	UINT nNumDevs = auxGetNumDevs();
	for (UINT i = 0; i < nNumDevs; i++)
	{
		if (auxGetDevCaps(i, &auxCaps, sizeof(auxCaps)) == MMSYSERR_NOERROR && auxCaps.wTechnology == AUXCAPS_CDAUDIO)
		{
			m_iOutputDevID = i;
			m_bOutputDevIDFound = TRUE;
			break;
		}
	}

	if (m_bOutputDevIDFound)
	{
		if (auxGetVolume(m_iOutputDevID, &m_dwOriginalVolume) != MMSYSERR_NOERROR) return(FALSE);
	}

	m_hWnd = hWnd;

	MCIOpen.lpstrDeviceType  = (LPCSTR)MCI_DEVTYPE_CD_AUDIO;
	MCIOpen.lpstrElementName = NULL;
	MCIOpen.lpstrAlias       = NULL;
	MCIOpen.dwCallback       = 0;

	MCIERROR nErr = mciSendCommand(NULL, MCI_OPEN, MCI_WAIT | MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID, (DWORD)&MCIOpen);
	if (nErr)
	{
		nErr = mciSendCommand(NULL, MCI_OPEN, MCI_WAIT | MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_SHAREABLE, (DWORD)&MCIOpen);
		if (nErr)
		{
			OutMCIErr(nErr, "MCI_OPEN");
			return(FALSE);
		}
	}

	MCISet.dwTimeFormat = MCI_FORMAT_TMSF;
	MCISet.dwCallback   = 0;
	MCISet.dwAudio      = 0;

	nErr = mciSendCommand(MCIOpen.wDeviceID, MCI_SET, MCI_WAIT | MCI_SET_TIME_FORMAT, (DWORD)&MCISet);
	if (nErr)
	{
		OutMCIErr(nErr, "CRedMgr::Init MCI_SET");
		mciSendCommand(MCIOpen.wDeviceID, MCI_CLOSE, 0, NULL);
		return(FALSE);
	}

	m_posPause = 0;
	m_bIsInited = TRUE;
	return(TRUE);
}


// ----------------------------------------------------------------------- //
// 0x100096f0. The whole of one track.

BOOL CRedMgr::PlayTrack(int nTrack)
{
	if (!MediaPresent()) return(FALSE);

	int nNumTracks = GetNumTracks();
	if (nTrack > nNumTracks) return(FALSE);

	UINT32 nLen = GetTrackLen(nTrack);
	return(Play(nTrack, 0, 0, 0, nTrack, MCI_MSF_MINUTE(nLen), MCI_MSF_SECOND(nLen), MCI_MSF_FRAME(nLen)));
}


// ----------------------------------------------------------------------- //
// 0x10009760. From one TMSF position to another (to the start of the next
// track when no end track is given). MCI notifies m_hWnd at the end.

BOOL CRedMgr::Play(int nFromTrack, int nFromMin, int nFromSec, int nFromFrame,
				   int nToTrack, int nToMin, int nToSec, int nToFrame)
{
	if (!m_bIsInited) return(FALSE);

	if (nToTrack == 0) nToTrack = nFromTrack + 1;

	MCIPlay.dwFrom     = MCI_MAKE_TMSF(nFromTrack, nFromMin, nFromSec, nFromFrame);
	MCIPlay.dwTo       = MCI_MAKE_TMSF(nToTrack, nToMin, nToSec, nToFrame);
	MCIPlay.dwCallback = (DWORD)m_hWnd;

	MCIERROR nErr = mciSendCommand(MCIOpen.wDeviceID, MCI_PLAY, MCI_NOTIFY | MCI_FROM | MCI_TO, (DWORD)&MCIPlay);
	if (nErr == 0) return(TRUE);

	OutMCIErr(nErr, "CRedMgr::Play MCI_PLAY");
	return(FALSE);
}


// ----------------------------------------------------------------------- //
// 0x10009830

BOOL CRedMgr::Stop()
{
	if (!m_bIsInited) return(FALSE);

	MCIERROR nErr = mciSendCommand(MCIOpen.wDeviceID, MCI_STOP, MCI_WAIT, NULL);
	if (nErr == 0) return(TRUE);

	OutMCIErr(nErr, "CRedMgr::Stop MCI_STOP");
	return(FALSE);
}


// ----------------------------------------------------------------------- //
// 0x10009870. Sets the volume of the CD back to the value that Init found,
// and closes the device.

void CRedMgr::Term(BOOL bStopIfPlaying)
{
	if (!m_bIsInited) return;

	if (m_bOutputDevIDFound) auxSetVolume(m_iOutputDevID, m_dwOriginalVolume);

	if (bStopIfPlaying && IsPlaying()) Stop();

	MCIERROR nErr = mciSendCommand(MCIOpen.wDeviceID, MCI_CLOSE, 0, NULL);
	if (nErr) OutMCIErr(nErr, "CRedMgr::Term MCI_CLOSE");

	m_bOutputDevIDFound = FALSE;
	m_bIsInited = FALSE;
	m_hWnd = NULL;
}


// ----------------------------------------------------------------------- //
// 0x100098f0

UINT32 CRedMgr::GetPosition()
{
	if (!m_bIsInited) return(0);

	MCI_STATUS_PARMS mciStatus;
	mciStatus.dwItem = MCI_STATUS_POSITION;

	MCIERROR nErr = mciSendCommand(MCIOpen.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD)&mciStatus);
	if (nErr == 0) return(mciStatus.dwReturn);

	OutMCIErr(nErr, "CRedMgr::GetPosition MCI_STATUS");
	return((UINT32)-1);
}


// ----------------------------------------------------------------------- //
// 0x10009950

UINT32 CRedMgr::GetNumTracks()
{
	if (!m_bIsInited) return(0);

	MCI_STATUS_PARMS mciStatus;
	mciStatus.dwItem = MCI_STATUS_NUMBER_OF_TRACKS;

	MCIERROR nErr = mciSendCommand(MCIOpen.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD)&mciStatus);
	if (nErr == 0) return(mciStatus.dwReturn);

	OutMCIErr(nErr, "CRedMgr::GetNumTracks MCI_STATUS");
	return((UINT32)-1);
}


// ----------------------------------------------------------------------- //
// 0x100099b0. The length is in MSF, not TMSF.

UINT32 CRedMgr::GetTrackLen(int nTrack)
{
	if (!m_bIsInited) return(0);

	MCI_STATUS_PARMS mciStatus;
	mciStatus.dwItem  = MCI_STATUS_LENGTH;
	mciStatus.dwTrack = nTrack;

	MCIERROR nErr = mciSendCommand(MCIOpen.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM | MCI_TRACK, (DWORD)&mciStatus);
	if (nErr == 0) return(mciStatus.dwReturn);

	OutMCIErr(nErr, "CRedMgr::GetTrackLen MCI_STATUS");
	return((UINT32)-1);
}


// ----------------------------------------------------------------------- //
// 0x10009a20

BOOL CRedMgr::MediaPresent()
{
	if (m_bIsInited)
	{
		MCI_STATUS_PARMS mciStatus;
		mciStatus.dwItem = MCI_STATUS_MEDIA_PRESENT;

		MCIERROR nErr = mciSendCommand(MCIOpen.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD)&mciStatus);
		if (nErr == 0) return(mciStatus.dwReturn);

		OutMCIErr(nErr, "CRedMgr::MediaPresent MCI_STATUS");
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
// 0x10009a70

UINT32 CRedMgr::GetStatus()
{
	if (m_bIsInited)
	{
		MCI_STATUS_PARMS mciStatus;
		mciStatus.dwItem = MCI_STATUS_MODE;

		MCIERROR nErr = mciSendCommand(MCIOpen.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD)&mciStatus);
		if (nErr == 0) return(mciStatus.dwReturn);

		OutMCIErr(nErr, "CRedMgr::GetStatus MCI_STATUS_MODE");
	}

	return(0);
}


// ----------------------------------------------------------------------- //
// 0x10009ac0. MCI has no pause for CD audio: keep the position and stop.

BOOL CRedMgr::Pause()
{
	if (!m_bIsInited) return(FALSE);
	if (!IsPlaying()) return(FALSE);

	m_posPause = GetPosition();
	if (!Stop()) m_posPause = 0;

	return(TRUE);
}


// ----------------------------------------------------------------------- //
// 0x10009b00. The volume, 0 to 100, of the left channel of the CD's
// auxiliary output. Full volume when Init found no such device.

UINT32 CRedMgr::GetVolume()
{
	if (!m_bOutputDevIDFound) return(100);

	DWORD dwVolume;
	auxGetVolume(m_iOutputDevID, &dwVolume);

	return(((dwVolume & 0xFFFF) * 100) / 0xFFFF);
}


// ----------------------------------------------------------------------- //
// 0x10009b40. Sets the two channels to the same volume.

void CRedMgr::SetVolume(UINT32 iVolume)
{
	if (!m_bOutputDevIDFound) return;

	if (iVolume > 100) iVolume = 100;

	DWORD dwVolume = (iVolume * 0xFFFF) / 100;
	auxSetVolume(m_iOutputDevID, (dwVolume << 16) + dwVolume);
}

