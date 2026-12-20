//------------------------------------------------------------------
//
//	FILE	  : sounddata.h
//
//	PURPOSE	  : CSoundData: the server keeps the duration of the
//              sound files that it uses.
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (sound/src/sounddata.h). The source: shared/
//              sounddata.cpp (Client 0x45b260..0x45b4a8, server
//              0x10028b8e..0x10028d66).
//
//------------------------------------------------------------------

#ifndef __SOUNDDATA_H__
#define __SOUNDDATA_H__


	struct UsedFile;


	// 0x18 bytes (the bank at CServerMgr+0x004).
	class CSoundData
	{
	public:

		BOOL			Init(UsedFile *pFile, DStream *pStream, DDWORD dwFileSize);	// Client 0x45b260
		void			Term();											// Client 0x45b300
		BOOL			GetWaveInfo(DStream *pStream, WAVEFORMATEX *pWaveFormat, DDWORD *pDataSize);	// Client 0x45b310

	public:

		DLink			m_Link;				// +0x00
		UsedFile		*m_pFile;			// +0x0c (Client 0x45b29a)
		float			m_fDuration;		// +0x10 seconds (Client 0x45b2dd)
		DDWORD			m_dwFlags;			// +0x14 1 after Init (Client 0x45b2d4)
	};

	typedef char __check_CSoundData[(sizeof(CSoundData) == 0x18) ? 1 : -1];


#endif  // __SOUNDDATA_H__
