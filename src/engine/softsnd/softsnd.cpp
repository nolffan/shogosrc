/****************************************************************************
;
;	 MODULE:		SOFTSND (.CPP)
;
;	PURPOSE:		The engine's sound driver (SoftSnd.dll) over DirectSound:
;					the sound instances, the channels and the mixer that
;					sets the volume, pan and frequency of each buffer
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// SoftSnd.dll 0x10001000 .. 0x10003b40 (VC5 /O2). The engine gets the
// driver functions from the export, SoundDLLSetup. The buffers are the
// DSndMgr library's (dsndmgr.cpp); the instances come from StdLith's
// StructBank (struct_bank.cpp). Blood II's SOFTSND.DLL has a later form
// of this file.


// Includes...

#include <windows.h>
#include <mmsystem.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#ifdef BLOOD2
	// Blood II's SOFTSND.DLL has the DLink of an older SDK (May 1998:
	// m_pNext first). Blood II's project gives the headers
	// (blood2src src/engine-blood2/softsnd/appheaders/dlink.h).
	#include "..\..\engine-blood2\softsnd\appheaders\basedefs_de.h"
#else
	#include "..\..\Shogo\AppHeaders\basedefs_de.h"
#endif
#include "struct_bank.h"
#include "dsndmgr.h"


// Defines...

#define SOUNDTYPE_LOCAL				0
#define SOUNDTYPE_AMBIENT			1
#define SOUNDTYPE_3D				2

// SoundData::m_dwFlags and SoundSample::m_dwFlags.
#define SOUNDFLAG_STREAM			(1<<0)
#define SOUNDFLAG_CTRLPAN			(1<<2)
#define SOUNDFLAG_CTRLPITCH			(1<<3)

// CSoundInstance::m_Flags.
#define SIFLAG_FIRSTUPDATE			(1<<0)

#define MAX_CHANNELS				64
#define MIN(a, b)					((a) < (b) ? (a) : (b))
#define MIN_STREAM_BUFFER			0x2800


// Classes and structures...

struct SoundSample;
class CSoundInstance;


// A frame of the listener, as the engine gives it to Update.
struct SoundListener
{
	DVector			m_vPos;				// +0x00
	DVector			m_vVel;				// +0x0c
	DVector			m_vForward;			// +0x18
	DVector			m_vRight;			// +0x24
};


// The engine's data of one sound. The engine gives it to the Play
// functions and keeps it while the sound plays.
struct SoundData
{
	BYTE			m_nChannelType;		// +0x00
	BYTE			m_nPriority;		// +0x01
	SoundSample		*m_pSample;			// +0x04 (from LoadSound)
	CDirectSoundBuffer	*m_pBuffer;		// +0x08 (the buffer that plays it)
	BYTE			m_bLoop;			// +0x0c
	BYTE			m_bPlaying;			// +0x0d
	int				m_nOffset;			// +0x10 (ms)
	DWORD			m_dwFlags;			// +0x14
	union
	{
		float		m_fPitch;			// +0x18 (local)
		float		m_fInnerRadius;		// +0x18 (ambient, 3D)
	};
	union
	{
		WORD		m_wLocalVolume;		// +0x1c (local)
		float		m_fOuterRadius;		// +0x1c (ambient, 3D)
	};
	union
	{
		int			m_nPan;				// +0x20 (local)
		float		m_vPos[3];			// +0x20 (ambient, 3D)
	};
	WORD			m_wVolume;			// +0x2c (ambient, 3D)
	WORD			m_wOuterConeVolume;	// +0x2e (3D)
	DWORD			m_dwInnerConeAngle;	// +0x30 (3D)
	DWORD			m_dwOuterConeAngle;	// +0x34 (3D)
	DVector			m_vConeDir;			// +0x38 (3D)
	DVector			m_vVel;				// +0x44 (3D)
};


// The engine's settings (Init).
struct SoundInitInfo
{
	BYTE			m_Unknown[0x48];	// +0x00
	WORD			m_bInitialized;		// +0x48
	WORD			m_bEnabled;			// +0x4a
	HWND			m_hWnd;				// +0x4c
	WORD			m_nTypedChannels;	// +0x50
	WORD			m_nExtraChannels;	// +0x52
	BYTE			*m_pChannelTypes;	// +0x54
	BYTE			m_nPriorities;		// +0x58
	BYTE			*m_pPriorities;		// +0x5c
	WORD			m_wThreshold;		// +0x60
	float			m_fDistanceScale;	// +0x64
	float			m_fRolloff;			// +0x68
	float			m_fDoppler;			// +0x6c
	WORD			m_nChannels;		// +0x70
	WORD			m_nSamplesPerSec;	// +0x72
	WORD			m_wBitsPerSample;	// +0x74
	BYTE			m_bForce8Bit;		// +0x76
	float			m_fStreamTime;		// +0x78 (seconds of stream buffer)
};


// The functions that the engine calls (SoundDLLSetup fills them in).
typedef unsigned short SBOOL;

struct SoundDriver
{
	SBOOL			(*Init)(SoundInitInfo *pInfo);
	void			(*Term)();
	unsigned short	(*GetVolume)();
	void			(*SetVolume)(unsigned short wVolume);
	SoundSample*	(*LoadSound)(DStream *pStream, DWORD *pBufferSize, int nType, DWORD dwFlags);
	void			(*UnloadSound)(SoundSample *pSample);
	SBOOL			(*PlayLocal)(SoundData *pData);
	SBOOL			(*PlayAmbient)(SoundData *pData);
	SBOOL			(*Play3D)(SoundData *pData);
	void			(*Update)(SoundListener *pListener, DWORD dwFrameTime);
	void			(*StopSound)(SoundData *pData);
	void			(*StopAll)();
	void			(*PauseAll)();
	void			(*ResumeAll)();
	DWORD			(*GetNumSounds)();
	unsigned short	(*GetNumPlaying)();
	SBOOL			(*GetDuration)(SoundSample *pSample, DWORD *pDuration);
};


// A stream: a buffer that the stream thread fills from the file (0x6c bytes).
class CSoundStream : public CDirectSoundMgrStreamThread
{
public:

	DWORD			Read(void *pData, DWORD dwBytes);
	void			ReadLoop(void *pData, DWORD dwBytes, DWORD *pRead);
	virtual BOOL	FillBuffer(void *p1, DWORD n1, DWORD *pWritten1,
						void *p2, DWORD n2, DWORD *pWritten2);

public:

	WAVEFORMATEX	m_WaveFormat;		// +0x38
	DStream			*m_pStream;			// +0x4c
	DWORD			m_dwDataStart;		// +0x50
	DWORD			m_dwDataLen;		// +0x54
	DWORD			m_dwDuration;		// +0x58 (ms)
	DWORD			m_dwPos;			// +0x5c
	DWORD			m_dwLastPos;		// +0x60
	DWORD			m_dwBufferFlags;	// +0x64
	BYTE			m_bLoop;			// +0x68
};


// A loaded sound (0x18 bytes): the handle that LoadSound gives.
struct SoundSample
{
	DWORD			m_dwFlags;			// +0x00
	DList			m_Instances;		// +0x04
	union
	{
		CDirectSoundSourceBuffer	*m_pBuffer;	// +0x14
		CSoundStream	*m_pStream;		// +0x14 (SOUNDFLAG_STREAM)
	};
};


// One channel of the mixer.
class SoundChannel
{
public:
					SoundChannel() {m_pInstance = NULL; m_nType = 0;}
					~SoundChannel() {m_pInstance = NULL;}

	DWORD			m_nType;
	CSoundInstance	*m_pInstance;
};


// One playing sound (0xb0 bytes).
class CSoundInstance
{
public:
	DLink			m_Link;				// +0x00 (in CSoundMgr::m_Instances)
	DLink			m_SampleLink;		// +0x0c (in SoundSample::m_Instances)
	BOOL			m_bStarted;			// +0x18
	BOOL			m_bInRange;			// +0x1c
	BOOL			m_bPaused;			// +0x20
	float			m_fDistSqr;			// +0x24
	CSoundStream	m_Stream;			// +0x28
	BYTE			m_Flags;			// +0x94
	DWORD			m_nWaits;			// +0x98
	SoundData		*m_pData;			// +0x9c
	int				m_nType;			// +0xa0
	DWORD			m_dwTimeLeft;		// +0xa4 (ms)
	SoundChannel	*m_pChannel;		// +0xa8
	DWORD			m_dwPausedTimeLeft;	// +0xac
};


// All the sounds and the channels (0x48 bytes).
class CSoundMgr
{
public:

					CSoundMgr()
					{
						m_nPlaying = 0;
						m_nTotalChannels = 0;
						m_nExtraChannels = 0;
						m_nTypedChannels = 0;
						m_pPriorities = NULL;
						dl_InitList(&m_Instances);
					}
					~CSoundMgr() {Term();}

	BOOL			Init(WORD nTypedChannels, WORD nExtraChannels, BYTE *pChannelTypes,
						BYTE nPriorities, BYTE *pPriorities);
	void			Term();

	BOOL			PlayLocal(SoundData *pData);
	BOOL			PlayAmbient(SoundData *pData);
	BOOL			Play3D(SoundData *pData);
	void			KillSound(SoundData *pData);
	void			RemoveInstance(CSoundInstance *pInstance);
	void			RemoveAll();
	void			PauseAll();
	void			ResumeAll();
	CSoundInstance*	FindInstance(SoundData *pData);
	void			Update(SoundListener *pListener, DWORD dwFrameTime);

	inline BOOL		AddInstance(SoundData *pData, int nType);

public:

	DList			m_Instances;		// +0x00
	SoundChannel	*m_pChannels;		// +0x10
	DWORD			m_nTypedChannels;	// +0x14
	DWORD			m_nExtraChannels;	// +0x18
	DWORD			m_nTotalChannels;	// +0x1c
	BYTE			*m_pPriorities;		// +0x20
	BYTE			m_nPriorities;		// +0x24
	WORD			m_nPlaying;			// +0x26
	float			m_fVolume;			// +0x28
	StructBank		m_InstanceBank;		// +0x2c
};


// StdLith's ObjectBank, as this version has it: a StructBank that calls
// the constructors and the destructors.
class NullCS
{
public:
	void	Enter() {}
	void	Leave() {}
};

class DummyThingForConstructor
{
public:
};

inline void* operator new(size_t size, DummyThingForConstructor *pThing, void *ptr)
{
	return ptr;
}

template<class T, class CS=NullCS>
class ObjectBank
{
public:

				ObjectBank(unsigned long cacheSize, unsigned long preAllocate=0)
				{
					sb_Init2(&m_Bank, sizeof(T), cacheSize, preAllocate);
				}

				~ObjectBank()
				{
					sb_Term2(&m_Bank, 1);
				}

	T*			Allocate()
				{
					T *pRet;

					m_CS.Enter();
						pRet = (T*)sb_Allocate(&m_Bank);
						if(pRet)
						{
							::new((DummyThingForConstructor*)0, pRet) T;
						}
					m_CS.Leave();

					return pRet;
				}

	void		Free(T *pObj)
				{
					m_CS.Enter();
						pObj->~T();
						sb_Free(&m_Bank, pObj);
					m_CS.Leave();
				}

public:

	StructBank	m_Bank;
	CS			m_CS;
};


// Functions of this file, defined below.

SBOOL			sd_Init(SoundInitInfo *pInfo);
void			sd_Term();
unsigned short	sd_GetVolume();
void			sd_SetVolume(unsigned short wVolume);
SoundSample*	sd_LoadSound(DStream *pStream, DWORD *pBufferSize, int nType, DWORD dwFlags);
BOOL			sd_ParseWave(DStream *pStream, WAVEFORMATEX *pFormat, DWORD *pDataStart, DWORD *pDataLen);
void			sd_UnloadSound(SoundSample *pSample);
SBOOL			sd_PlayLocal(SoundData *pData);
SBOOL			sd_PlayAmbient(SoundData *pData);
SBOOL			sd_Play3D(SoundData *pData);
void			sd_Update(SoundListener *pListener, DWORD dwFrameTime);
void			sd_StopSound(SoundData *pData);
void			sd_StopAll();
void			sd_PauseAll();
void			sd_ResumeAll();
DWORD			sd_GetNumSounds();
unsigned short	sd_GetNumPlaying();
SBOOL			sd_GetDuration(SoundSample *pSample, DWORD *pDuration);

BOOL			si_Init(CSoundInstance *pInstance, SoundData *pData, int nType);
void			si_Term(CSoundInstance *pInstance);
BOOL			si_Pause(CSoundInstance *pInstance);
BOOL			si_Resume(CSoundInstance *pInstance);
void			si_Stop(CSoundInstance *pInstance);
void			si_ReleaseBuffer(CSoundInstance *pInstance);
DWORD			si_GetDuration(CSoundInstance *pInstance);
CDirectSoundBuffer*	si_GetBuffer(CSoundInstance *pInstance);
DWORD			si_GetTimeLeft(CSoundInstance *pInstance);
BOOL			si_UpdateTime(CSoundInstance *pInstance, DWORD dwFrameTime);
BOOL			si_CheckLocal(CSoundInstance *pInstance, DVector *pListenerPos);
void			si_UpdateLocal(CSoundInstance *pInstance, SoundListener *pListener, DWORD dwFrameTime);
void			si_UpdateAmbient(CSoundInstance *pInstance, SoundListener *pListener, DWORD dwFrameTime);
BOOL			si_CheckRange(CSoundInstance *pInstance, DVector *pListenerPos);
void			si_Update3D(CSoundInstance *pInstance, SoundListener *pListener, DWORD dwFrameTime);
DWORD			CalcStreamBufferSize(DWORD dwBytesPerSec, DWORD dwDataLen);


// The two functions below are not in the retail image. Nothing calls
// them, and the linker removes them (/OPT:REF). But the linker searches
// libcmt.lib for their externals before it removes them, so they set the
// first libcmt members of retail: _alldiv, _allmul, vsprintf, then
// _chkstk (0x10003b40 .. 0x10003cd0), before onexit (the first static
// object). The compiler lists the externals of a function in the reverse
// order of their use, and _chkstk (the prologue) last; thus a multiply
// before a divide, then a function with more than 4K of locals that
// calls vsprintf. Retail also has OutputDebugStringA in third place in the
// KERNEL32 imports, after the two imports of softsnd.obj. The source of
// the functions is lost: these two only give the same externals in the
// same order. The names are ours. The file also includes stdio.h for them:
// with it, VC5 gives sd_Init the retail code (without it, the last
// multiply of sd_Init has the other register order).

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	sd_ScaleTime   [not in retail]
//
//	PURPOSE:	Scales a 64 bit time: nTime * nScale / nFreq
//
// ----------------------------------------------------------------------- //

__int64 sd_ScaleTime(__int64 nTime, __int64 nFreq, __int64 nScale)
{
	return nTime * nScale / nFreq;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	sd_DebugPrintf   [not in retail]
//
//	PURPOSE:	Writes a formatted message to the debugger
//
// ----------------------------------------------------------------------- //

void sd_DebugPrintf(char *pFormat, ...)
{
	char szBuf[5000];
	va_list args;

	va_start(args, pFormat);
	vsprintf(szBuf, pFormat, args);
	va_end(args);

	OutputDebugString(szBuf);
}


// Globals...

CDirectSoundMgr		g_DSndMgr;									// 0x10018f18
CSoundMgr			g_SoundMgr;									// 0x10018eb0
ObjectBank<SoundSample>		g_SampleBank(10, 16);				// 0x10018e90
ObjectBank<CSoundStream>	g_StreamBank(8, 8);					// 0x10018ef8

DWORD				g_bForce8Bit;								// 0x10018fa8
SoundInitInfo		*g_pInitInfo;								// 0x10018fac


// Constants of the mixer.
const float SPEED_OF_SOUND = 343.0f;						// 0x10013160 (m/s)
const float FREQUENCY_RANGE = 99900.0f;						// 0x10013164 (DSBFREQUENCY_MAX - DSBFREQUENCY_MIN)
const float RAD_TO_DEG = 180.0f / 3.14159f;					// 0x10013168


// The functions of the three sound types, by CSoundInstance::m_nType.
// Retail has three copies of the two tables (0x10015050 .. 0x100150b0);
// the mixer uses the last copy.

typedef BOOL (*CheckFn)(CSoundInstance *pInstance, DVector *pListenerPos);
typedef void (*UpdateFn)(CSoundInstance *pInstance, SoundListener *pListener, DWORD dwFrameTime);

struct SoundTypeFns
{
	CheckFn			m_CheckFns[4];
	UpdateFn		m_UpdateFns[4];
};

SoundTypeFns g_SoundTypeFns[3] =
{
	{
		{si_CheckLocal, si_CheckRange, si_CheckRange, NULL},
		{si_UpdateLocal, si_UpdateAmbient, si_Update3D, NULL}
	},
	{
		{si_CheckLocal, si_CheckRange, si_CheckRange, NULL},
		{si_UpdateLocal, si_UpdateAmbient, si_Update3D, NULL}
	},
	{
		{si_CheckLocal, si_CheckRange, si_CheckRange, NULL},
		{si_UpdateLocal, si_UpdateAmbient, si_Update3D, NULL}
	}
};

#define g_CheckFns		(g_SoundTypeFns[2].m_CheckFns)		// 0x10015090
#define g_UpdateFns		(g_SoundTypeFns[2].m_UpdateFns)		// 0x100150a0


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	dfree   [0x10001150]
//
//	PURPOSE:	StdLith's free (struct_bank.cpp calls it). The linker
//				folds operator delete (below) into it.
//
// ----------------------------------------------------------------------- //

void dfree(void *ptr)
{
	free(ptr);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	operator delete   [folded into dfree]
//
//	PURPOSE:	The global delete. It has the same code as dfree, and the
//				linker folds it into dfree: every delete in the image calls
//				0x10001150. Retail has no libcmt delete.obj, so the
//				definition is in this file.
//
// ----------------------------------------------------------------------- //

void operator delete(void *ptr)
{
	free(ptr);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	dalloc   [0x10001160]
//
//	PURPOSE:	StdLith's allocator (struct_bank.cpp calls it)
//
// ----------------------------------------------------------------------- //

void* dalloc(unsigned long size)
{
	return malloc(size);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	SoundDLLSetup   [0x10001170]
//
//	PURPOSE:	The export: gives the engine the driver functions
//
// ----------------------------------------------------------------------- //

extern "C" __declspec(dllexport) void SoundDLLSetup(SoundDriver *pDriver)
{
	pDriver->Init = sd_Init;
	pDriver->Term = sd_Term;
	pDriver->GetVolume = sd_GetVolume;
	pDriver->SetVolume = sd_SetVolume;
	pDriver->LoadSound = sd_LoadSound;
	pDriver->UnloadSound = sd_UnloadSound;
	pDriver->PlayLocal = sd_PlayLocal;
	pDriver->PlayAmbient = sd_PlayAmbient;
	pDriver->Play3D = sd_Play3D;
	pDriver->Update = sd_Update;
	pDriver->StopSound = sd_StopSound;
	pDriver->StopAll = sd_StopAll;
	pDriver->PauseAll = sd_PauseAll;
	pDriver->ResumeAll = sd_ResumeAll;
	pDriver->GetNumSounds = sd_GetNumSounds;
	pDriver->GetNumPlaying = sd_GetNumPlaying;
	pDriver->GetDuration = sd_GetDuration;
}


// 0x100011f0
void sd_Term()
{
	g_SoundMgr.Term();
	g_DSndMgr.Term();
	CDirectSoundMgrStreamThread::TermThreading();
}


// 0x10001210
SBOOL sd_Init(SoundInitInfo *pInfo)
{
	WAVEFORMATEX waveFormat;

	if(!pInfo || !pInfo->m_hWnd)
		return 0;

	sd_Term();

	if(!CDirectSoundMgrStreamThread::InitThreading(50, 0x2800, 60000, THREAD_PRIORITY_HIGHEST))
		return 0;

	if(!g_SoundMgr.Init(pInfo->m_nTypedChannels, pInfo->m_nExtraChannels, pInfo->m_pChannelTypes,
		pInfo->m_nPriorities, pInfo->m_pPriorities))
		return 0;

	if(!g_DSndMgr.Init(pInfo->m_hWnd, DSSCL_EXCLUSIVE, FALSE))
		return 0;

	g_bForce8Bit = pInfo->m_bForce8Bit;
	memset(&waveFormat, 0, sizeof(waveFormat));
	waveFormat.nChannels = pInfo->m_nChannels;
	waveFormat.nSamplesPerSec = pInfo->m_nSamplesPerSec;
	waveFormat.wBitsPerSample = pInfo->m_wBitsPerSample;
	waveFormat.nBlockAlign = (waveFormat.nChannels * waveFormat.wBitsPerSample) >> 3;
	waveFormat.wFormatTag = WAVE_FORMAT_PCM;
	waveFormat.nAvgBytesPerSec = waveFormat.nSamplesPerSec * waveFormat.nBlockAlign;

	if(!g_DSndMgr.SetPrimaryFormat(&waveFormat))
		return 0;

	if(!g_DSndMgr.PlayPrimary())
		return 0;

	g_pInitInfo = pInfo;
	pInfo->m_bInitialized = 1;
	return 1;
}


// 0x10001350
unsigned short sd_GetVolume()
{
	if(!g_pInitInfo || !g_pInitInfo->m_bInitialized)
		return 0;

	return (unsigned short)(g_SoundMgr.m_fVolume * 100.0 + 0.5);
}


// 0x10001380
void sd_SetVolume(unsigned short wVolume)
{
	if(wVolume >= 100)
		g_SoundMgr.m_fVolume = 1.0f;
	else
		g_SoundMgr.m_fVolume = (float)wVolume * 0.01f;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	sd_LoadSound   [0x100013b0]
//
//	PURPOSE:	Loads a wave file. A sound with SOUNDFLAG_STREAM plays
//				from the stream; else the data goes into a DirectSound
//				buffer. *pBufferSize gets the size of the buffer.
//
//	RETAIL BUG:	The allocations from g_SampleBank and g_StreamBank are
//				not checked. If they fail, the function writes through
//				a null pointer.
//
// ----------------------------------------------------------------------- //

SoundSample* sd_LoadSound(DStream *pStream, DWORD *pBufferSize, int nType, DWORD dwFlags)
{
	SoundSample *pSample;
	CDirectSoundSourceBuffer *pBuffer;
	DWORD dwBufferFlags, dwLen;
	BYTE *pData;
	WAVEFORMATEX waveFormat;
	DWORD dwDataStart, dwDataLen;

	if(!pStream)
		return NULL;

	if(!g_pInitInfo)
		return NULL;

	switch(nType)
	{
		case 0:
			dwBufferFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLDEFAULT | DSBCAPS_LOCSOFTWARE;
			break;

		case 1:
			dwBufferFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLVOLUME | DSBCAPS_LOCSOFTWARE;
			break;

		default:
			dwBufferFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLDEFAULT | DSBCAPS_LOCSOFTWARE;
			break;
	}

	pSample = NULL;
	if(!(dwFlags & SOUNDFLAG_STREAM))
	{
		pStream->SeekTo(0);
		dwLen = pStream->GetLen();
		pData = new BYTE[dwLen];
#ifdef LITHTECH_MODERN
		if(!pData)			// M-B82
			return NULL;
#endif
		pStream->Read(pData, dwLen);

		pBuffer = g_DSndMgr.CreateBufferFromWave(pData, dwBufferFlags | DSBCAPS_STATIC, 0);
		delete pData;

		if(pBuffer)
		{
			*pBufferSize = pBuffer->m_dwBufferSize;

			pSample = g_SampleBank.Allocate();
#ifdef LITHTECH_MODERN
			if(!pSample)		// M-B82
			{
				g_DSndMgr.DestroyBuffer(pBuffer);
				return NULL;
			}
#endif
			pSample->m_pBuffer = pBuffer;
			pSample->m_dwFlags = dwFlags;
			dl_InitList(&pSample->m_Instances);
		}
	}
	else
	{
		if(sd_ParseWave(pStream, &waveFormat, &dwDataStart, &dwDataLen))
		{
			*pBufferSize = CalcStreamBufferSize(waveFormat.nAvgBytesPerSec, dwDataLen);

			pSample = g_SampleBank.Allocate();
#ifdef LITHTECH_MODERN
			if(!pSample)		// M-B82
				return NULL;
#endif
			pSample->m_dwFlags = dwFlags;
			dl_InitList(&pSample->m_Instances);

			pSample->m_pStream = g_StreamBank.Allocate();
#ifdef LITHTECH_MODERN
			if(!pSample->m_pStream)	// M-B82
			{
				g_SampleBank.Free(pSample);
				return NULL;
			}
#endif
			pSample->m_pStream->m_pStream = pStream;
			pSample->m_pStream->m_dwDataLen = dwDataLen;
			pSample->m_pStream->m_dwDataStart = dwDataStart;
			pSample->m_pStream->m_dwDuration = (DWORD)(((float)dwDataLen * 1000.0f) / waveFormat.nAvgBytesPerSec + 0.5f);
			pSample->m_pStream->m_WaveFormat = waveFormat;
			pSample->m_pStream->m_dwPos = dwDataStart;
			pSample->m_pStream->m_dwBufferFlags = dwBufferFlags;
		}
	}

	return pSample;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	sd_ParseWave   [0x10001610]
//
//	PURPOSE:	Finds the format and the data of a RIFF wave stream
//
//	RETAIL BUG:	The loop does not skip the data of a chunk that is not
//				"fmt " or "data": it reads the next chunk header from
//				inside that chunk.
//
// ----------------------------------------------------------------------- //

BOOL sd_ParseWave(DStream *pStream, WAVEFORMATEX *pFormat, DWORD *pDataStart, DWORD *pDataLen)
{
	DWORD riff, id, len, end;
	DWORD next, dwSize;
	BOOL bFormat, bData;

	bFormat = FALSE;
	bData = FALSE;

	pStream->SeekTo(0);
	pStream->Read(&riff, 4);
	pStream->Read(&len, 4);
	pStream->Read(&id, 4);

	if(riff != mmioFOURCC('R','I','F','F') || id != mmioFOURCC('W','A','V','E'))
		return FALSE;

	end = pStream->GetPos() + len - 4;
	if(end > pStream->GetLen())
		end = pStream->GetLen();

#ifdef LITHTECH_MODERN
	// M-B81: skip the data of each chunk that is not used, and stay in the
	// stream.
	next = pStream->GetPos();
	while(next < end && pStream->GetLen() - next >= 8)
	{
		pStream->SeekTo(next);
		pStream->Read(&id, 4);
		pStream->Read(&len, 4);
		next += 8;

		if(id == mmioFOURCC('f','m','t',' '))
		{
			dwSize = sizeof(WAVEFORMATEX);
			if(len < dwSize)
				dwSize = len;
			pStream->Read(pFormat, dwSize);
			bFormat = TRUE;
		}
		else if(id == mmioFOURCC('d','a','t','a'))
		{
			*pDataStart = next;
			*pDataLen = len;
			bData = TRUE;
		}

		if(bFormat && bData)
			return TRUE;

		if(len >= pStream->GetLen() - next)
			break;

		// Chunks are word-aligned.
		next += len + (len & 1);
	}
#else
	while(pStream->GetPos() < end)
	{
		pStream->Read(&id, 4);
		pStream->Read(&len, 4);

		if(id == mmioFOURCC('f','m','t',' '))
		{
			next = pStream->GetPos() + len;
			dwSize = sizeof(WAVEFORMATEX);
			if(len < dwSize)
				dwSize = len;
			pStream->Read(pFormat, dwSize);
			pStream->SeekTo(next);
			bFormat = TRUE;
		}
		else if(id == mmioFOURCC('d','a','t','a'))
		{
			*pDataStart = pStream->GetPos();
			*pDataLen = len;
			bData = TRUE;
		}

		if(bFormat && bData)
			return TRUE;

		// Chunks are word-aligned.
		if((pStream->GetPos() & 1) == 1)
			pStream->SeekTo(pStream->GetPos() + 1);
	}
#endif

	return FALSE;
}


// 0x100017d0
void sd_UnloadSound(SoundSample *pSample)
{
	DLink *pCur, *pNext;

	if(!pSample || !g_pInitInfo)
		return;

	pCur = pSample->m_Instances.m_Head.m_pNext;
	while(pCur != &pSample->m_Instances.m_Head)
	{
		pNext = pCur->m_pNext;
		dl_RemoveAt(&pSample->m_Instances, pCur);
		dl_TieOff(pCur);
		pCur = pNext;
	}

	if(!(pSample->m_dwFlags & SOUNDFLAG_STREAM))
	{
		g_DSndMgr.DestroyBuffer(pSample->m_pBuffer);
	}
	else
	{
		g_StreamBank.Free(pSample->m_pStream);
	}

	g_SampleBank.Free(pSample);
}


// 0x10001870
SBOOL sd_PlayLocal(SoundData *pData)
{
	if(!pData)
		return 0;

	if(!g_pInitInfo)
		return 0;

	return g_SoundMgr.PlayLocal(pData);
}


// 0x100018a0
SBOOL sd_PlayAmbient(SoundData *pData)
{
	if(!pData)
		return 0;

	if(!g_pInitInfo)
		return 0;

	return g_SoundMgr.PlayAmbient(pData);
}


// 0x100018d0
SBOOL sd_Play3D(SoundData *pData)
{
	if(!pData)
		return 0;

	if(!g_pInitInfo)
		return 0;

	return g_SoundMgr.Play3D(pData);
}


// 0x10001900
void sd_Update(SoundListener *pListener, DWORD dwFrameTime)
{
	if(pListener && g_pInitInfo)
		g_SoundMgr.Update(pListener, dwFrameTime);
}


// 0x10001930
void sd_StopSound(SoundData *pData)
{
	if(g_pInitInfo)
		g_SoundMgr.KillSound(pData);
}


// 0x10001950
void sd_StopAll()
{
	if(g_pInitInfo)
		g_SoundMgr.RemoveAll();
}


// 0x10001970
void sd_PauseAll()
{
	if(g_pInitInfo)
		g_SoundMgr.PauseAll();
}


// 0x10001990
void sd_ResumeAll()
{
	if(g_pInitInfo)
		g_SoundMgr.ResumeAll();
}


// 0x100019b0
DWORD sd_GetNumSounds()
{
	return g_pInitInfo ? g_SoundMgr.m_Instances.m_nElements : 0;
}


// 0x100019d0
// The volatile read gives the retail branch (a plain read gives neg/sbb/and).
unsigned short sd_GetNumPlaying()
{
	if(!g_pInitInfo)
		return 0;

	return *(volatile WORD*)&g_SoundMgr.m_nPlaying;
}


// 0x100019f0
SBOOL sd_GetDuration(SoundSample *pSample, DWORD *pDuration)
{
	if(!pSample || !pDuration || !g_pInitInfo)
		return 0;

	if(pSample->m_dwFlags & SOUNDFLAG_STREAM)
	{
		*pDuration = pSample->m_pStream->m_dwDuration;
		return 1;
	}
	else
	{
		*pDuration = pSample->m_pBuffer->m_dwDuration;
		return 1;
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	si_Init   [0x10001a60]
//
//	PURPOSE:	Sets up an instance of the sound pData. A streamed sound
//				gets its own copy of the sample's stream.
//
// ----------------------------------------------------------------------- //

BOOL si_Init(CSoundInstance *pInstance, SoundData *pData, int nType)
{
	SoundSample *pSample;
	SoundData *pInstData;

	if(!pData)
		return FALSE;

	pInstance->m_pData = pData;
	pData->m_pBuffer = NULL;
	pInstance->m_nType = nType;
	pInstance->m_dwTimeLeft = 0;
	pInstance->m_pChannel = NULL;
	pInstance->m_bStarted = FALSE;
	pInstance->m_bInRange = FALSE;
	pInstance->m_dwPausedTimeLeft = 0;
	pInstance->m_bPaused = FALSE;
	pInstance->m_fDistSqr = 0.0f;
	pInstance->m_Flags = SIFLAG_FIRSTUPDATE;
	pInstance->m_nWaits = 0;
	dl_TieOff(&pInstance->m_Link);

	pSample = pInstance->m_pData->m_pSample;
	if(!pSample)
		return FALSE;

	dl_AddHead(&pSample->m_Instances, &pInstance->m_SampleLink, pInstance);

	pInstData = pInstance->m_pData;
	if(pInstData->m_dwFlags & SOUNDFLAG_STREAM)
	{
		if(!pSample->m_pStream)
			return FALSE;

		memcpy(&pInstance->m_Stream, pSample->m_pStream, sizeof(CSoundStream));
		pInstance->m_Stream.m_dwPos = pSample->m_pStream->m_dwDataStart;
		pInstance->m_Stream.m_dwLastPos = (DWORD)-1;
		pInstance->m_Stream.m_bLoop = pInstData->m_bLoop;
	}

	return TRUE;
}


// 0x10001b40
void si_Term(CSoundInstance *pInstance)
{
	if(pInstance->m_bStarted)
		si_Stop(pInstance);

	dl_RemoveAt(&pInstance->m_pData->m_pSample->m_Instances, &pInstance->m_SampleLink);

	if(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM)
		pInstance->m_Stream.Term(FALSE);

	pInstance->m_pData = NULL;
	pInstance->m_pChannel = NULL;
}


// 0x10001bb0
BOOL si_Pause(CSoundInstance *pInstance)
{
	pInstance->m_bPaused = TRUE;
	if(pInstance->m_bStarted)
		si_ReleaseBuffer(pInstance);

	pInstance->m_dwPausedTimeLeft = pInstance->m_dwTimeLeft;
	return TRUE;
}


// 0x10001be0
BOOL si_Resume(CSoundInstance *pInstance)
{
	if(!pInstance->m_bPaused)
		return FALSE;

	pInstance->m_dwTimeLeft = pInstance->m_dwPausedTimeLeft;
	pInstance->m_dwPausedTimeLeft = 0;
	pInstance->m_bPaused = FALSE;
	return TRUE;
}


// 0x10001c10
void si_Stop(CSoundInstance *pInstance)
{
	CDirectSoundBuffer *pBuffer;

	si_ReleaseBuffer(pInstance);

	if(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM)
	{
		pBuffer = pInstance->m_pData->m_pBuffer;
		if(pBuffer)
		{
			pInstance->m_Stream.Term(FALSE);
			g_DSndMgr.DestroyBuffer(pBuffer);
		}
	}

	pInstance->m_pData->m_bPlaying = FALSE;
}


// 0x10001c60
void si_ReleaseBuffer(CSoundInstance *pInstance)
{
	CDirectSoundDupBuffer *pBuffer;

	pBuffer = (CDirectSoundDupBuffer*)pInstance->m_pData->m_pBuffer;
	if(pBuffer)
	{
		if(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM)
		{
			EnterCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
			pInstance->m_Stream.Stop();
			LeaveCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
		}
		else
		{
			pBuffer->Stop();
			pBuffer->m_bAvailable = TRUE;
			pInstance->m_pData->m_pBuffer = NULL;
		}
	}

	pInstance->m_bStarted = FALSE;
}


// 0x10001cd0
DWORD si_GetDuration(CSoundInstance *pInstance)
{
	if(!(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM))
		return pInstance->m_pData->m_pSample->m_pBuffer->m_dwDuration;
	else
		return pInstance->m_Stream.m_dwDuration;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	si_GetBuffer   [0x10001d00]
//
//	PURPOSE:	Gets a buffer for the instance: a free duplicate of the
//				sample's buffer, or a new stream buffer. It gives no
//				buffer if a copy of the sound started less than 5 ms
//				before this one.
//
// ----------------------------------------------------------------------- //

CDirectSoundBuffer* si_GetBuffer(CSoundInstance *pInstance)
{
	SoundSample *pSample;
	CDirectSoundSourceBuffer *pSource;
	CDirectSoundDupBuffer *pDup;
	CDirectSoundBuffer *pBuffer;
	CSoundInstance *pOther;
	DLink *pCur, *pHead;
	DWORD dwBufferSize;
	int nSame;

	if(!(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM))
	{
		pSample = pInstance->m_pData->m_pSample;
		pSource = pSample->m_pBuffer;
		if(!pSource)
			return NULL;

		if(!pSample)
			return NULL;

		nSame = 0;
		pHead = &pSample->m_Instances.m_Head;
		pCur = pHead->m_pNext;
		while(pCur != pHead)
		{
			if(nSame >= 1)
				break;

			pOther = (CSoundInstance*)pCur->m_pData;
			pCur = pCur->m_pNext;

			pBuffer = pOther->m_pData->m_pBuffer;
			if(pBuffer && pBuffer->IsPlaying() && pBuffer->GetVolume() > 20)
			{
				if(abs((int)(si_GetTimeLeft(pOther) - pInstance->m_dwTimeLeft)) < 5)
					nSame++;
			}
		}

		if(nSame >= 1)
		{
			pInstance->m_nWaits++;
			return NULL;
		}

		pDup = pSource->GetDuplicate();
		if(!pDup)
			return NULL;

		pDup->m_bAvailable = FALSE;
	}
	else
	{
		dwBufferSize = CalcStreamBufferSize(pInstance->m_Stream.m_WaveFormat.nAvgBytesPerSec,
			pInstance->m_Stream.m_dwDataLen);

		pDup = g_DSndMgr.CreateBuffer(&pInstance->m_Stream.m_WaveFormat, dwBufferSize,
			pInstance->m_Stream.m_dwBufferFlags);
		if(!pDup)
			return NULL;

#ifdef LITHTECH_MODERN
		// M-B86: when Init fails, it destroys the buffer. Do not keep it.
		if(!pInstance->m_Stream.Init(&g_DSndMgr, &pInstance->m_Stream.m_WaveFormat, dwBufferSize,
			dwBufferSize >> 3, pDup, (DWORD)-1))
			return NULL;
#else
		pInstance->m_Stream.Init(&g_DSndMgr, &pInstance->m_Stream.m_WaveFormat, dwBufferSize,
			dwBufferSize >> 3, pDup, (DWORD)-1);
#endif
	}

	pInstance->m_pData->m_pBuffer = pDup;
	return pDup;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	si_GetTimeLeft   [0x10001e60]
//
//	PURPOSE:	Gets the time (ms) that the buffer of the instance has
//				left to play
//
// ----------------------------------------------------------------------- //

inline DWORD CalcTimeLeft(float fPlayed, float fDuration)
{
	return (DWORD)(fDuration - fPlayed * fDuration + 0.5f);
}

// NEAR: 6 bytes short. In the stream branch, retail keeps dwPos in esi
// (ours uses eax for the subtraction). In the other branch, retail makes
// two 64-bit integer temporaries (frame 0x10) and divides with fdivp
// (buffer size loaded first); ours uses fidiv.
// Tried: a float temporary for the buffer size and separate float
// locals for the play position and the size. These give the two
// temporaries and fdivp, but then the fraction stays on the FPU stack
// as a variable (fld st(0)), and the two returns are no longer one
// shared tail as in retail. A common tail after the if/else puts
// fPlayed in memory. In the stream branch, retail subtracts from dwPos
// (esi) and adds dwPlay last; VC5 here always computes dwPlay - dwChunk
// - size first. Tried: parentheses, compound statements in each branch,
// dwPlay first, dwPlay added after the if/else, and (dwChunk + size).
DWORD si_GetTimeLeft(CSoundInstance *pInstance)
{
	CDirectSoundBuffer *pBuffer;
	DWORD dwPos, dwChunk, dwPlay;
	float fPlayed;

	pBuffer = pInstance->m_pData->m_pBuffer;
	if(!pBuffer)
		return 0;

	if(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM)
	{
		if(pBuffer->IsPlaying())
		{
			dwPos = pInstance->m_Stream.m_dwPos - pInstance->m_Stream.m_dwDataStart;
			dwChunk = dwPos % pBuffer->m_dwBufferSize;
			if(dwChunk == 0 && dwPos != 0)
				dwChunk = pBuffer->m_dwBufferSize;

			pBuffer->GetCurrentPosition(&dwPlay, NULL);
			if(dwPlay > dwChunk)
				dwPos = dwPos - dwChunk - pBuffer->m_dwBufferSize + dwPlay;
			else
				dwPos = dwPos - dwChunk + dwPlay;

			if(dwPos > pInstance->m_Stream.m_dwDataLen)
				dwPos = pInstance->m_Stream.m_dwDataLen;
		}
		else
		{
			dwPos = pInstance->m_Stream.m_dwPos - pInstance->m_Stream.m_dwDataStart;
		}

		return CalcTimeLeft((float)dwPos / pInstance->m_Stream.m_dwDataLen, (float)pInstance->m_Stream.m_dwDuration);
	}
	else
	{
		if(!pBuffer->IsPlaying())
			return 0;

		pBuffer->GetCurrentPosition(&dwPlay, NULL);
		if(!(pInstance->m_Flags & SIFLAG_FIRSTUPDATE) && dwPlay == 0)
			return 0;

		fPlayed = (float)dwPlay / (float)pBuffer->m_dwBufferSize;
		return CalcTimeLeft(fPlayed, (float)pBuffer->m_dwDuration);
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	si_UpdateTime   [0x10001fb0]
//
//	PURPOSE:	Counts down the time that the instance has left. Returns
//				FALSE when the sound is done.
//
// ----------------------------------------------------------------------- //

BOOL si_UpdateTime(CSoundInstance *pInstance, DWORD dwFrameTime)
{
	CDirectSoundBuffer *pBuffer;
	DWORD dwTimeLeft, dwDuration;

	if(pInstance->m_bPaused)
		return TRUE;

	pBuffer = pInstance->m_pData->m_pBuffer;
	if(pBuffer)
	{
		if(!(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM))
		{
			if(!pBuffer->IsPlaying())
			{
				pInstance->m_dwTimeLeft = 0;
				return FALSE;
			}

			pInstance->m_dwTimeLeft = si_GetTimeLeft(pInstance);
			return TRUE;
		}
		else if(pBuffer->IsPlaying())
		{
			pInstance->m_dwTimeLeft = si_GetTimeLeft(pInstance);
			if(!pInstance->m_dwTimeLeft && !pInstance->m_pData->m_bLoop)
				return FALSE;

			return TRUE;
		}
	}

	dwTimeLeft = pInstance->m_dwTimeLeft;
	dwDuration = si_GetDuration(pInstance);
	if(dwTimeLeft > dwDuration && dwTimeLeft - dwDuration < dwFrameTime)
	{
		pInstance->m_dwTimeLeft = dwDuration;
		return TRUE;
	}

	if(dwTimeLeft <= dwFrameTime)
	{
		if(pInstance->m_pData->m_bLoop)
		{
			if(dwDuration + dwTimeLeft <= dwFrameTime)
				dwTimeLeft = dwDuration - (dwFrameTime - dwTimeLeft) % dwDuration;
			else
			{
				dwDuration -= dwFrameTime;
				dwTimeLeft += dwDuration;
			}
		}
		else
		{
			pInstance->m_dwTimeLeft = 0;
			return FALSE;
		}
	}
	else if(pInstance->m_nWaits != 1)
	{
		dwTimeLeft -= dwFrameTime;
	}
	else
	{
		return TRUE;
	}

	pInstance->m_dwTimeLeft = dwTimeLeft;
	return TRUE;
}


// 0x100020d0
BOOL si_CheckLocal(CSoundInstance *pInstance, DVector *pListenerPos)
{
	pInstance->m_bInRange = TRUE;
	return TRUE;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	si_UpdateLocal   [0x100020e0]
//
//	PURPOSE:	Sets the volume, pan and frequency of a local sound, and
//				starts its buffer
//
// ----------------------------------------------------------------------- //

// NEAR: about 27 bytes short. Register allocation differs (retail keeps
// m_bLoop in ebp across IsLooping and loads the members again after each
// call); the pitch test and the start of the buffer have the retail shape.
// Our code keeps m_dwTimeLeft in ebp across si_GetDuration; retail loads
// it again for the dwFrameTime test. Tried: the two operand orders of
// both tests, one condition for the stream flag and the loop test, and
// /Ow. VC5 RTM and SP2 give the same code. si_UpdateAmbient and
// si_Update3D have the same difference at the IsLooping call.
void si_UpdateLocal(CSoundInstance *pInstance, SoundListener *pListener, DWORD dwFrameTime)
{
	CDirectSoundBuffer *pBuffer;
	float fVolume, fPitch;
	DWORD dwVolume, dwFreq, dwPos, dwEnd;

	if(pInstance->m_bPaused)
		return;

	if(!g_pInitInfo->m_bEnabled)
		return;

	if(pInstance->m_dwTimeLeft > si_GetDuration(pInstance))
		return;

	pBuffer = pInstance->m_pData->m_pBuffer;
	if(!pBuffer)
	{
		if(!(pInstance->m_Flags & SIFLAG_FIRSTUPDATE) && !pInstance->m_pData->m_bLoop &&
			pInstance->m_dwTimeLeft < dwFrameTime)
			return;

		pBuffer = si_GetBuffer(pInstance);
		if(!pBuffer)
			return;
	}

	pInstance->m_Flags &= ~SIFLAG_FIRSTUPDATE;

	if(!(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM))
	{
		if(pInstance->m_pData->m_bLoop != pBuffer->IsLooping())
			pBuffer->SetLooping(pInstance->m_pData->m_bLoop);
	}

	fVolume = g_SoundMgr.m_fVolume;
	dwVolume = (DWORD)(pInstance->m_pData->m_wLocalVolume * fVolume);
	if(abs(pBuffer->GetVolume() - (int)dwVolume) > g_pInitInfo->m_wThreshold)
		pBuffer->SetVolume(dwVolume);

	if(pInstance->m_pData->m_dwFlags & SOUNDFLAG_CTRLPAN)
	{
		if((abs(pBuffer->GetPan() - pInstance->m_pData->m_nPan) >> 1) > g_pInitInfo->m_wThreshold)
			pBuffer->SetPan(pInstance->m_pData->m_nPan);
	}

	if(pInstance->m_pData->m_dwFlags & SOUNDFLAG_CTRLPITCH)
	{
		fPitch = pInstance->m_pData->m_fPitch;
		dwFreq = (DWORD)(pBuffer->GetFrequency() * fPitch);
		if(abs((int)(pBuffer->GetFrequency() - dwFreq)) * 100.0 / FREQUENCY_RANGE > g_pInitInfo->m_wThreshold)
		{
			pBuffer->SetPitch((int)(pInstance->m_pData->m_fPitch * 100.0 - 100.0));
			pInstance->m_dwTimeLeft = (DWORD)(pInstance->m_dwTimeLeft / pInstance->m_pData->m_fPitch);
		}
	}

	if(pInstance->m_bStarted || pBuffer->IsPlaying())
		return;

	pInstance->m_nWaits = 0;
	if(!(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM))
	{
		if(!pBuffer->SetCurrentPosition((DWORD)((1.0 - (float)pInstance->m_dwTimeLeft / pBuffer->m_dwDuration) * (float)pBuffer->m_dwBufferSize)))
			return;

		pBuffer->Play();
		pInstance->m_bStarted = TRUE;
	}
	else
	{
		dwPos = (DWORD)((pInstance->m_Stream.m_dwDuration - pInstance->m_dwTimeLeft) * pInstance->m_Stream.m_WaveFormat.nAvgBytesPerSec * 0.001);
		dwPos += pInstance->m_Stream.m_dwDataStart - dwPos % pInstance->m_Stream.m_WaveFormat.nBlockAlign;
		dwEnd = pInstance->m_Stream.m_dwDataStart + pInstance->m_Stream.m_dwDataLen;
		if(dwPos >= dwEnd)
			dwPos = dwEnd;

		if(pInstance->m_Stream.m_dwLastPos != dwPos)
		{
			pInstance->m_Stream.m_dwPos = dwPos;
			EnterCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
			pInstance->m_Stream.Reset((DWORD)-1);
			LeaveCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
		}

		EnterCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
		pInstance->m_Stream.Play();
		LeaveCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
		pInstance->m_bStarted = TRUE;
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	si_UpdateAmbient   [0x10002420]
//
//	PURPOSE:	Sets the volume of an ambient sound from the distance to
//				the listener, and starts its buffer
//
// ----------------------------------------------------------------------- //

// NEAR: about 60 bytes short. Retail computes the squared outer radius
// before the first test and keeps it on the FPU stack across that test.
// Two float locals for the squares, set before the tests, give this (and
// 740 bytes), but the two new locals make CSoundStream::Read non-identical
// (VC5 here is sensitive to the count of symbols in the file), so this
// form is not used. Also, in each expression that uses a radius two
// times, retail reads one operand from the member and one from a stack
// copy of it (mov/mov, or fstp), also in the sqrt branch, and it stores
// (1 - x) to a float before it multiplies by the rolloff. Float locals or
// an inline helper with float parameters copy both operands; /Op makes
// the other functions worse.
void si_UpdateAmbient(CSoundInstance *pInstance, SoundListener *pListener, DWORD dwFrameTime)
{
	CDirectSoundBuffer *pBuffer;
	SoundData *pData;
	DVector vDiff;
	float fDistSqr, fScale, fVolume;
	DWORD dwVolume, dwPos, dwEnd;

	if(pInstance->m_bPaused)
		return;

	if(!g_pInitInfo->m_bEnabled)
		return;

	if(pInstance->m_dwTimeLeft > si_GetDuration(pInstance))
		return;

	pBuffer = pInstance->m_pData->m_pBuffer;
	if(!pBuffer)
	{
		if(!(pInstance->m_Flags & SIFLAG_FIRSTUPDATE) && !pInstance->m_pData->m_bLoop &&
			pInstance->m_dwTimeLeft < dwFrameTime)
			return;

		pBuffer = si_GetBuffer(pInstance);
		if(!pBuffer)
			return;
	}

	pInstance->m_Flags &= ~SIFLAG_FIRSTUPDATE;

	if(!(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM))
	{
		if(pInstance->m_pData->m_bLoop != pBuffer->IsLooping())
			pBuffer->SetLooping(pInstance->m_pData->m_bLoop);
	}

	pData = pInstance->m_pData;
	VEC_SUB(vDiff, pListener->m_vPos, *(DVector*)pData->m_vPos);
	fDistSqr = VEC_MAGSQR(vDiff);
	if(fDistSqr <= pData->m_fInnerRadius * pData->m_fInnerRadius)
	{
		fScale = 1.0f;
	}
	else if(fDistSqr >= pData->m_fOuterRadius * pData->m_fOuterRadius)
	{
		fScale = 0.0f;
	}
	else
	{
		fScale = g_pInitInfo->m_fRolloff * (1.0f - ((float)sqrt(fDistSqr) - pData->m_fInnerRadius) /
			(pData->m_fOuterRadius - pData->m_fInnerRadius));
	}

	fVolume = g_SoundMgr.m_fVolume;
	dwVolume = (DWORD)(pData->m_wVolume * fVolume * fScale);
	if(dwVolume >= 100)
		dwVolume = 100;

	if(abs(pBuffer->GetVolume() - (int)dwVolume) > g_pInitInfo->m_wThreshold)
		pBuffer->SetVolume(dwVolume);

	if(pInstance->m_bStarted || pBuffer->IsPlaying())
		return;

	pInstance->m_nWaits = 0;
	if(!(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM))
	{
		if(!pBuffer->SetCurrentPosition((DWORD)((1.0 - (float)pInstance->m_dwTimeLeft / pBuffer->m_dwDuration) * (float)pBuffer->m_dwBufferSize)))
			return;

		pBuffer->Play();
		pInstance->m_bStarted = TRUE;
	}
	else
	{
		dwPos = (DWORD)((pInstance->m_Stream.m_dwDuration - pInstance->m_dwTimeLeft) * pInstance->m_Stream.m_WaveFormat.nAvgBytesPerSec * 0.001);
		dwPos += pInstance->m_Stream.m_dwDataStart - dwPos % pInstance->m_Stream.m_WaveFormat.nBlockAlign;
		dwEnd = pInstance->m_Stream.m_dwDataStart + pInstance->m_Stream.m_dwDataLen;
		if(dwPos >= dwEnd)
			dwPos = dwEnd;

		if(pInstance->m_Stream.m_dwLastPos != dwPos)
		{
			pInstance->m_Stream.m_dwPos = dwPos;
			EnterCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
			pInstance->m_Stream.Reset((DWORD)-1);
			LeaveCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
		}

		EnterCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
		pInstance->m_Stream.Play();
		LeaveCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
		pInstance->m_bStarted = TRUE;
	}
}


// 0x10002740
// NEAR: 3 bytes short. Retail loads m_fOuterRadius twice from memory
// (fld; fld; fxch); ours loads it once and copies it (fld st(1)).
// Tried: the assignment inside the test, a float local for the distance,
// a float local for the radius (r * r, r * member, member * r), a local
// for the squared radius, the reversed test, no pData local, and the
// radius through pInstance->m_pData.
BOOL si_CheckRange(CSoundInstance *pInstance, DVector *pListenerPos)
{
	SoundData *pData;
	DVector vDiff;
	BOOL bRet;

	pData = pInstance->m_pData;
	VEC_SUB(vDiff, *pListenerPos, *(DVector*)pData->m_vPos);
	pInstance->m_fDistSqr = VEC_MAGSQR(vDiff);
	if(pInstance->m_fDistSqr <= pData->m_fOuterRadius * pData->m_fOuterRadius)
		bRet = TRUE;
	else
		bRet = FALSE;

	pInstance->m_bInRange = bRet;
	return bRet;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	si_Update3D   [0x100027c0]
//
//	PURPOSE:	Sets the volume (distance, cone and facing), the
//				frequency (Doppler) and the pan of a 3D sound, and starts
//				its buffer
//
// ----------------------------------------------------------------------- //

// NEAR: about 65 bytes short. The distance scale has the same difference
// as si_UpdateAmbient; the cone, facing, Doppler and pan logic follows
// the retail branches.
void si_Update3D(CSoundInstance *pInstance, SoundListener *pListener, DWORD dwFrameTime)
{
	CDirectSoundBuffer *pBuffer;
	SoundData *pData;
	DVector vDir;
	float fDistSqr, fDist, fInvDist, fDistScale, fCone, fFacing, fDot;
	float fSourceVel, fListenerVel, fSpeed, fChange, fAbsChange, fTime, fDuration;
	DWORD dwVolume, dwThreshold, dwPos, dwEnd;
	int nFreq, nPan;

	if(pInstance->m_bPaused)
		return;

	if(!g_pInitInfo->m_bEnabled)
		return;

	if(pInstance->m_dwTimeLeft > si_GetDuration(pInstance))
		return;

	pBuffer = pInstance->m_pData->m_pBuffer;
	if(!pBuffer)
	{
		if(!(pInstance->m_Flags & SIFLAG_FIRSTUPDATE) && !pInstance->m_pData->m_bLoop &&
			pInstance->m_dwTimeLeft < dwFrameTime)
			return;

		pBuffer = si_GetBuffer(pInstance);
		if(!pBuffer)
			return;
	}

	pInstance->m_Flags &= ~SIFLAG_FIRSTUPDATE;

	if(!(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM))
	{
		if(pInstance->m_pData->m_bLoop != pBuffer->IsLooping())
			pBuffer->SetLooping(pInstance->m_pData->m_bLoop);
	}

	// Distance.
	pData = pInstance->m_pData;
	VEC_SUB(vDir, pListener->m_vPos, *(DVector*)pData->m_vPos);
	fDistSqr = VEC_MAGSQR(vDir);
	fInvDist = 1.0f / (float)sqrt(fDistSqr);
	VEC_MULSCALAR(vDir, vDir, fInvDist);
	if(fDistSqr <= pData->m_fInnerRadius * pData->m_fInnerRadius)
	{
		fDistScale = 1.0f;
	}
	else if(fDistSqr >= pData->m_fOuterRadius * pData->m_fOuterRadius)
	{
		fDistScale = 0.0f;
	}
	else
	{
		fDist = (float)sqrt(fDistSqr);
		fDistScale = g_pInitInfo->m_fRolloff * (1.0f - (fDist - pData->m_fInnerRadius) /
			(pData->m_fOuterRadius - pData->m_fInnerRadius));
	}

	// Cone.
	if(pData->m_dwInnerConeAngle < 360)
	{
		fDot = VEC_DOT(pData->m_vConeDir, vDir);
		if(fDot < -1.0f)
			fDot = -1.0f;
		else if(fDot > 1.0f)
			fDot = 1.0f;

		fDot = (float)acos(fDot) * RAD_TO_DEG;
		fDot += fDot;
		if(fDot < pData->m_dwInnerConeAngle)
			fCone = 0.0f;
		else if(pData->m_dwOuterConeAngle <= fDot)
			fCone = 1.0f;
		else
			fCone = (fDot - pData->m_dwInnerConeAngle) / (int)(pData->m_dwOuterConeAngle - pData->m_dwInnerConeAngle);
	}
	else
	{
		fCone = 0.0f;
	}

	// Facing.
	fDot = VEC_DOT(pListener->m_vForward, vDir);
	if(fDot < 0.0f)
		fFacing = 1.0f;
	else
		fFacing = 1.0f - fDot * 0.25f;

	if(fCone > 0.0f)
		dwVolume = (DWORD)((1.0f - fCone) * pData->m_wVolume) + (DWORD)(pData->m_wOuterConeVolume * fCone);
	else
		dwVolume = pData->m_wVolume;

	dwVolume = (DWORD)(g_SoundMgr.m_fVolume * fDistScale * fFacing * dwVolume);
	if(dwVolume >= 100)
		dwVolume = 100;

	if(g_SoundMgr.m_fVolume > 0.0f)
		dwThreshold = (DWORD)(g_pInitInfo->m_wThreshold * g_SoundMgr.m_fVolume);
	else
		dwThreshold = g_pInitInfo->m_wThreshold;

	if((DWORD)abs(pBuffer->GetVolume() - (int)dwVolume) > dwThreshold)
		pBuffer->SetVolume(dwVolume);

	// Doppler.
	if(g_pInitInfo->m_fDoppler != 0.0)
	{
		fSourceVel = VEC_DOT(pInstance->m_pData->m_vVel, vDir);
		fListenerVel = -VEC_DOT(pListener->m_vVel, vDir);
		if(fSourceVel > -0.001 && fSourceVel < 0.001 && fListenerVel > -0.001 && fListenerVel < 0.001)
		{
			if(pBuffer->GetFrequency() != pBuffer->GetOriginalFrequency())
				pBuffer->SetFrequency(pBuffer->GetOriginalFrequency());
		}
		else
		{
			fSpeed = SPEED_OF_SOUND * g_pInitInfo->m_fDoppler / g_pInitInfo->m_fDistanceScale;
			nFreq = (int)(pBuffer->GetOriginalFrequency() * ((fListenerVel + fSpeed) / (fSpeed - fSourceVel)));
			if(nFreq <= 100)
				nFreq = 101;
			if(nFreq >= 100000)
				nFreq = 99999;

			fChange = ((float)nFreq - pBuffer->GetFrequency()) / pBuffer->GetFrequency();
			fAbsChange = (float)fabs(fChange);
			if(fAbsChange > 2.0)
				fAbsChange = 2.0f;

			if(fAbsChange > 0.001 && g_pInitInfo->m_wThreshold < fAbsChange * 100.0)
			{
				pBuffer->SetFrequency(nFreq);

				fTime = pInstance->m_dwTimeLeft * fChange + pInstance->m_dwTimeLeft;
				if(fTime < 0.0f)
				{
					pInstance->m_dwTimeLeft = (DWORD)0.0f;
				}
				else
				{
					fDuration = (float)pBuffer->m_dwDuration;
					if(fTime > fDuration)
						fTime = fDuration;

					pInstance->m_dwTimeLeft = (DWORD)fTime;
				}
			}
		}
	}

	// Pan.
	nPan = (int)(-VEC_DOT(pListener->m_vRight, vDir) * 100.0);
	if(nPan < -50)
		nPan = -50;
	else if(nPan > 50)
		nPan = 50;

	if((abs(pBuffer->GetPan() - nPan) >> 1) > g_pInitInfo->m_wThreshold)
		pBuffer->SetPan(nPan);

	if(pInstance->m_bStarted || pBuffer->IsPlaying())
		return;

	pInstance->m_nWaits = 0;
	if(!(pInstance->m_pData->m_dwFlags & SOUNDFLAG_STREAM))
	{
		if(!pBuffer->SetCurrentPosition((DWORD)((1.0 - (float)pInstance->m_dwTimeLeft / pBuffer->m_dwDuration) * (float)pBuffer->m_dwBufferSize)))
			return;

		pBuffer->Play();
		pInstance->m_bStarted = TRUE;
	}
	else
	{
		dwPos = (DWORD)((pInstance->m_Stream.m_dwDuration - pInstance->m_dwTimeLeft) * pInstance->m_Stream.m_WaveFormat.nAvgBytesPerSec * 0.001);
		dwPos += pInstance->m_Stream.m_dwDataStart - dwPos % pInstance->m_Stream.m_WaveFormat.nBlockAlign;
		dwEnd = pInstance->m_Stream.m_dwDataStart + pInstance->m_Stream.m_dwDataLen;
		if(dwPos >= dwEnd)
			dwPos = dwEnd;

		if(pInstance->m_Stream.m_dwLastPos != dwPos)
		{
			pInstance->m_Stream.m_dwPos = dwPos;
			EnterCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
			pInstance->m_Stream.Reset((DWORD)-1);
			LeaveCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
		}

		EnterCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
		pInstance->m_Stream.Play();
		LeaveCriticalSection(&CDirectSoundMgrStreamThread::m_CS);
		pInstance->m_bStarted = TRUE;
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CalcStreamBufferSize   [0x10002fb0]
//
//	PURPOSE:	The size of a stream buffer: m_fStreamTime seconds of
//				data, not more than the data, not less than 10K
//
// ----------------------------------------------------------------------- //

DWORD CalcStreamBufferSize(DWORD dwBytesPerSec, DWORD dwDataLen)
{
	DWORD dwSize;

	dwSize = (DWORD)(dwBytesPerSec * g_pInitInfo->m_fStreamTime + 0.5f);
	if(dwSize >= dwDataLen)
		dwSize = dwDataLen;

	if(dwSize <= MIN_STREAM_BUFFER)
		dwSize = MIN_STREAM_BUFFER;

	return dwSize;
}


// 0x10003000
DWORD CSoundStream::Read(void *pData, DWORD dwBytes)
{
	DWORD dwEnd, dwPos, dwRead;

	dwEnd = m_dwDataLen + m_dwDataStart;
	if(m_dwPos + dwBytes > dwEnd)
	{
		if(m_dwPos < dwEnd)
			dwBytes = dwEnd - m_dwPos;
		else
			dwBytes = 0;
	}

	m_pStream->SeekTo(m_dwPos);
	m_pStream->Read(pData, dwBytes);

	dwPos = m_pStream->GetPos();
	dwRead = dwPos - m_dwPos;
	m_dwPos = dwPos;
	return dwRead;
}


// 0x10003060
void CSoundStream::ReadLoop(void *pData, DWORD dwBytes, DWORD *pRead)
{
	DWORD dwRead;

	if(!pData || dwBytes <= 0)
		return;

	*pRead = Read(pData, dwBytes);
	while(*pRead < dwBytes && m_bLoop)
	{
		m_dwPos = m_dwDataStart;
		dwRead = Read((BYTE*)pData + *pRead, dwBytes - *pRead);
		if(!dwRead)
			return;

		*pRead += dwRead;
	}
}


// 0x100030c0
BOOL CSoundStream::FillBuffer(void *p1, DWORD n1, DWORD *pWritten1, void *p2, DWORD n2, DWORD *pWritten2)
{
	m_dwLastPos = m_dwPos;
	ReadLoop(p1, n1, pWritten1);
	ReadLoop(p2, n2, pWritten2);
	return TRUE;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CSoundMgr::Init   [0x10003100]
//
//	PURPOSE:	Makes the channels (not more than MAX_CHANNELS) and the
//				priority table
//
// ----------------------------------------------------------------------- //

// NEAR: about 38 bytes short. Retail has a separate epilogue for each
// return (ours shares one) and keeps 0 in ebx for the whole function.
// Tried: no goto (the cleanup in each failure branch), "== NULL" tests,
// the six orders of the first three assignments, 1 to 6 more
// declarations before the function, and /Ox, /Oa, /Ow, /Ob2, /O1.
BOOL CSoundMgr::Init(WORD nTypedChannels, WORD nExtraChannels, BYTE *pChannelTypes,
	BYTE nPriorities, BYTE *pPriorities)
{
	SoundChannel *pChannel;
	DWORD i;

	Term();

	m_nExtraChannels = nExtraChannels;
	m_nPlaying = 0;
	m_nTypedChannels = nTypedChannels;
	if(m_nTypedChannels + m_nExtraChannels > MAX_CHANNELS)
	{
		if(m_nTypedChannels > MAX_CHANNELS)
			m_nTypedChannels = MAX_CHANNELS;

		m_nExtraChannels = MAX_CHANNELS - m_nTypedChannels;
	}

	m_nTotalChannels = m_nTypedChannels + m_nExtraChannels;
	m_pChannels = new SoundChannel[m_nTotalChannels];
	if(!m_pChannels)
		return FALSE;

	for(i=0; i < m_nTypedChannels; i++)
	{
		pChannel = &m_pChannels[i];
		if(pChannelTypes)
			pChannel->m_nType = pChannelTypes[i];
		else
			pChannel->m_nType = 0;

		pChannel->m_pInstance = NULL;
	}

	for(i=m_nTypedChannels; i < m_nTotalChannels; i++)
	{
		pChannel = &m_pChannels[i];
		pChannel->m_nType = 0;
		pChannel->m_pInstance = NULL;
	}

	if(nPriorities && pPriorities)
	{
		m_pPriorities = new BYTE[nPriorities];
		if(!m_pPriorities)
			goto Failed;

		m_nPriorities = nPriorities;
		for(i=0; i < m_nPriorities; i++)
			m_pPriorities[i] = pPriorities[i];
	}
	else
	{
		m_pPriorities = new BYTE[1];
		if(!m_pPriorities)
			goto Failed;

		m_nPriorities = 1;
		m_pPriorities[0] = 0;
	}

	m_fVolume = 1.0f;
	sb_Init(&m_InstanceBank, sizeof(CSoundInstance), 20);
	return TRUE;

Failed:
	if(m_pChannels)
		delete [] m_pChannels;

	return FALSE;
}


// 0x100032f0
void CSoundMgr::Term()
{
	RemoveAll();

	if(m_pChannels)
	{
		delete [] m_pChannels;
		m_pChannels = NULL;
	}

	m_nTotalChannels = 0;
	m_nExtraChannels = 0;
	m_nTypedChannels = 0;
	m_nPlaying = 0;

	if(m_pPriorities)
	{
		delete [] m_pPriorities;
		m_pPriorities = NULL;
	}

	m_nPriorities = 0;
	sb_Term(&m_InstanceBank);
}


// Adds an instance of pData to the list (the three Play functions).
inline BOOL CSoundMgr::AddInstance(SoundData *pData, int nType)
{
	CSoundInstance *pInstance;
	DWORD dwDuration, dwOffset, dwTimeLeft;

	if(pData->m_nChannelType >= m_nPriorities)
		return FALSE;

	pInstance = (CSoundInstance*)sb_Allocate(&m_InstanceBank);
	if(!pInstance)
		return FALSE;

	if(!si_Init(pInstance, pData, nType))
	{
		sb_Free(&m_InstanceBank, pInstance);
		return FALSE;
	}

	dl_AddTail(&m_Instances, &pInstance->m_Link, pInstance);
	pInstance->m_pData->m_bPlaying = TRUE;

	dwDuration = si_GetDuration(pInstance);
	dwOffset = pInstance->m_pData->m_nOffset;
	if((int)dwOffset > 0 && dwOffset > dwDuration)
	{
		if(pInstance->m_pData->m_bLoop)
			dwTimeLeft = dwDuration - (dwOffset - dwDuration) % dwDuration;
		else
			dwTimeLeft = 0;
	}
	else
	{
		dwTimeLeft = dwDuration - dwOffset;
	}

	pInstance->m_dwTimeLeft = dwTimeLeft;

	return TRUE;
}


// 0x10003360
BOOL CSoundMgr::PlayLocal(SoundData *pData)
{
	return AddInstance(pData, SOUNDTYPE_LOCAL);
}


// 0x10003460
BOOL CSoundMgr::PlayAmbient(SoundData *pData)
{
	return AddInstance(pData, SOUNDTYPE_AMBIENT);
}


// 0x10003560
BOOL CSoundMgr::Play3D(SoundData *pData)
{
	return AddInstance(pData, SOUNDTYPE_3D);
}


// 0x10003660
void CSoundMgr::KillSound(SoundData *pData)
{
	CSoundInstance *pInstance;

	pInstance = FindInstance(pData);
	if(pInstance)
		RemoveInstance(pInstance);
}


// 0x10003680
void CSoundMgr::RemoveInstance(CSoundInstance *pInstance)
{
	SoundChannel *pChannel;

	pChannel = pInstance->m_pChannel;
	dl_RemoveAt(&m_Instances, &pInstance->m_Link);
	if(pChannel)
		pChannel->m_pInstance = NULL;

	si_Term(pInstance);
	sb_Free(&m_InstanceBank, pInstance);
}


// 0x100036d0
void CSoundMgr::RemoveAll()
{
	DLink *pCur;
	CSoundInstance *pInstance;

	pCur = m_Instances.m_Head.m_pNext;
	while(pCur != &m_Instances.m_Head)
	{
		pInstance = (CSoundInstance*)pCur->m_pData;
		pCur = pCur->m_pNext;
		RemoveInstance(pInstance);
	}

	dl_InitList(&m_Instances);
}


// 0x10003700
void CSoundMgr::PauseAll()
{
	DLink *pCur;
	CSoundInstance *pInstance;

	pCur = m_Instances.m_Head.m_pNext;
	while(pCur != &m_Instances.m_Head)
	{
		pInstance = (CSoundInstance*)pCur->m_pData;
		pCur = pCur->m_pNext;
		if(pInstance)
			si_Pause(pInstance);
	}
}


// 0x10003730
void CSoundMgr::ResumeAll()
{
	DLink *pCur;
	CSoundInstance *pInstance;

	pCur = m_Instances.m_Head.m_pNext;
	while(pCur != &m_Instances.m_Head)
	{
		pInstance = (CSoundInstance*)pCur->m_pData;
		pCur = pCur->m_pNext;
		if(pInstance)
			si_Resume(pInstance);
	}
}


// 0x10003760
CSoundInstance* CSoundMgr::FindInstance(SoundData *pData)
{
	DLink *pCur;
	CSoundInstance *pInstance;

	pCur = m_Instances.m_Head.m_pNext;
	while(pCur != &m_Instances.m_Head)
	{
		pInstance = (CSoundInstance*)pCur->m_pData;
		pCur = pCur->m_pNext;
		if(pInstance->m_pData == pData)
			return pInstance;
	}

	return NULL;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CSoundMgr::Update   [0x10003790]
//
//	PURPOSE:	Once a frame: finds the sounds in range, gives them
//				channels (a sound with a higher priority takes the
//				channel of a lower one), updates the sounds on the
//				channels and removes the sounds that are done
//
// ----------------------------------------------------------------------- //

// NEAR: 18 bytes short. Retail keeps 'this' in edi and 0 in ebx through
// all four loops; ours keeps 'this' in ebp. The logic and the branch
// shapes are the same. Tried: 0 to 15 more declarations before the
// function (one or nine give 907 bytes, still near), and VC5 RTM and
// SP2.
void CSoundMgr::Update(SoundListener *pListener, DWORD dwFrameTime)
{
	DLink *pCur;
	CSoundInstance *pInstance;
	SoundChannel *pChannel, *pFound, *pLowest;
	DVector vPos;
	BOOL bFound, bExtraFree;
	DWORD i, nLeft;

	m_nPlaying = 0;
	if(!m_Instances.m_nElements)
		return;

	vPos.Init(pListener->m_vPos.x, pListener->m_vPos.y, pListener->m_vPos.z);

	// Which sounds are in range?
	pCur = m_Instances.m_Head.m_pNext;
	while(pCur != &m_Instances.m_Head)
	{
		pInstance = (CSoundInstance*)pCur->m_pData;
		pCur = pCur->m_pNext;

		if(!g_CheckFns[pInstance->m_nType](pInstance, &vPos) && pInstance->m_pChannel)
		{
			pInstance->m_pChannel->m_pInstance = NULL;
			pInstance->m_pChannel = NULL;
			si_ReleaseBuffer(pInstance);
		}
	}

	// Give the sounds in range a channel.
	pLowest = NULL;
	bExtraFree = TRUE;
	pCur = m_Instances.m_Head.m_pNext;
	while(pCur != &m_Instances.m_Head)
	{
		pInstance = (CSoundInstance*)pCur->m_pData;
		pCur = pCur->m_pNext;

		if(!pInstance->m_bInRange || pInstance->m_pChannel)
			continue;

		// A free channel of the sound's type.
		bFound = FALSE;
		for(i=0; i < m_nTypedChannels; i++)
		{
			if(bFound)
				break;

			pChannel = &m_pChannels[i];
			if(!pChannel->m_pInstance && pChannel->m_nType == pInstance->m_pData->m_nChannelType)
			{
				pChannel->m_pInstance = pInstance;
				bFound = TRUE;
				pInstance->m_pChannel = pChannel;
			}
		}

		if(bFound)
			continue;

		// A free extra channel.
		if(bExtraFree)
		{
			for(i=m_nTypedChannels; i < m_nTotalChannels; i++)
			{
				if(bFound)
					break;

				pChannel = &m_pChannels[i];
				if(!pChannel->m_pInstance)
				{
					pChannel->m_pInstance = pInstance;
					bFound = TRUE;
					pInstance->m_pChannel = pChannel;
				}
			}

			if(bFound)
				continue;
		}

		// The extra channel with the lowest priority.
		if(!pLowest)
		{
			bExtraFree = FALSE;
			pChannel = &m_pChannels[m_nTypedChannels];
			for(nLeft=m_nTotalChannels - m_nTypedChannels; nLeft; nLeft--)
			{
				if(!pLowest || (m_pPriorities[(BYTE)pChannel->m_nType] < m_pPriorities[(BYTE)pLowest->m_nType] &&
					pChannel->m_pInstance->m_fDistSqr > pLowest->m_pInstance->m_fDistSqr))
				{
					pLowest = pChannel;
				}

				pChannel++;
			}
		}

		if(pLowest)
		{
			if(m_pPriorities[pInstance->m_pData->m_nChannelType] > m_pPriorities[(BYTE)pLowest->m_nType])
			{
				pLowest->m_pInstance->m_pChannel = NULL;
				si_ReleaseBuffer(pLowest->m_pInstance);
				pLowest->m_pInstance = pInstance;
				pInstance->m_pChannel = pLowest;
				pLowest = NULL;
				continue;
			}
		}

		// The channel of the sound's type with the lowest priority.
		pFound = NULL;
		pChannel = m_pChannels;
		for(nLeft=m_nTypedChannels; nLeft; nLeft--)
		{
			if(pChannel->m_nType == pInstance->m_pData->m_nChannelType)
			{
				if(!pFound)
				{
					pFound = pChannel;
				}
				// RETAIL BUG: this sets pLowest, not pFound. The search
				// keeps the first channel of the type that it finds.
				else if(pChannel->m_pInstance->m_pData->m_nPriority < pFound->m_pInstance->m_pData->m_nPriority &&
					pChannel->m_pInstance->m_fDistSqr > pFound->m_pInstance->m_fDistSqr)
				{
#ifdef LITHTECH_MODERN
					pFound = pChannel;	// M-B83
#else
					pLowest = pChannel;
#endif
				}
			}

			pChannel++;
		}

		if(pFound && pInstance->m_pData->m_nPriority > pFound->m_pInstance->m_pData->m_nPriority)
		{
			pFound->m_pInstance->m_pChannel = NULL;
			si_ReleaseBuffer(pFound->m_pInstance);
			pFound->m_pInstance = pInstance;
			pInstance->m_pChannel = pFound;
		}
	}

	// Update the sounds on the channels.
	for(i=0; i < m_nTotalChannels; i++)
	{
		pInstance = m_pChannels[i].m_pInstance;
		if(pInstance)
		{
			g_UpdateFns[pInstance->m_nType](pInstance, pListener, dwFrameTime);
			if(pInstance->m_pData->m_pBuffer && pInstance->m_pData->m_pBuffer->IsPlaying())
				m_nPlaying++;
		}
	}

	// Remove the sounds that are done.
	pCur = m_Instances.m_Head.m_pNext;
	while(pCur != &m_Instances.m_Head)
	{
		pInstance = (CSoundInstance*)pCur->m_pData;
		pCur = pCur->m_pNext;

		if(pInstance && !si_UpdateTime(pInstance, dwFrameTime))
		{
			pInstance->m_dwTimeLeft = 0;
			si_Stop(pInstance);
			if(pInstance->m_pChannel)
			{
				pInstance->m_pChannel->m_pInstance = NULL;
				pInstance->m_pChannel = NULL;
			}

			RemoveInstance(pInstance);
		}
	}
}

