//------------------------------------------------------------------
//
//	FILE	  : soundmgr.h
//
//	PURPOSE	  : The sound manager of Client.exe (Miles Sound System
//              3D): CSoundMgr, the sound buffers and the sound
//              instances.
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (sound/src/soundmgr.h, soundbuffer.h, soundinstance.h),
//              the descendant of this code, where the use agrees. The
//              layout is from the retail code (the proof is at each
//              field). The sources: soundbuffer.cpp, soundinstance.cpp,
//              soundmgr.cpp (Client 0x45a3b0..0x45feae).
//
//------------------------------------------------------------------

#ifndef __SOUNDMGR_H__
#define __SOUNDMGR_H__


	#include "bdefs.h"
	#include "packet.h"
	#include "filemgr.h"
	#include "clientmgr.h"


	class CSoundBuffer;
	class CSoundInstance;
	class CSoundMgr;
	class CClientMgr;
	struct ClientFileMgr;


	// ---------------------------------------------------------------- //
	// Miles Sound System (mss.h is not in the tree). Client.exe imports
	// the decorated __stdcall names (_AIL_lock@0 and so on).
	// ---------------------------------------------------------------- //

	typedef void*	HDIGDRIVER;
	typedef void*	HSAMPLE;
	typedef void*	H3DSAMPLE;
	typedef void*	H3DPOBJECT;
	typedef DDWORD	HPROVIDER;
	typedef DDWORD	HPROENUM;
	#define HPROENUM_FIRST		0

	#define DIG_F_MONO_8		0
	#define DIG_F_MONO_16		1
	#define DIG_F_STEREO_8		2
	#define DIG_F_STEREO_16		3

	// Miles' description of a wave (AIL_set_3D_sample_info).
	typedef struct
	{
		long			format;
		void const		*data_ptr;
		unsigned long	data_len;
		unsigned long	rate;
		long			bits;
		long			channels;
		unsigned long	samples;
		unsigned long	block_size;
		void const		*initial_ptr;
	} AILSOUNDINFO;

	typedef void (__stdcall *AILSAMPLECB)(HSAMPLE);

	extern "C"
	{
		void		__declspec(dllimport) __stdcall AIL_lock(void);
		void		__declspec(dllimport) __stdcall AIL_unlock(void);
		unsigned long __declspec(dllimport) __stdcall AIL_ms_count(void);
		long		__declspec(dllimport) __stdcall AIL_set_preference(unsigned long number, long value);
		unsigned long __declspec(dllimport) __stdcall AIL_minimum_sample_buffer_size(HDIGDRIVER dig, long playback_rate, long format);
		void		__declspec(dllimport) __stdcall AIL_init_sample(HSAMPLE S);
		long		__declspec(dllimport) __stdcall AIL_set_sample_type(HSAMPLE S, long format, unsigned long flags);
		void		__declspec(dllimport) __stdcall AIL_set_sample_playback_rate(HSAMPLE S, long playback_rate);
		AILSAMPLECB	__declspec(dllimport) __stdcall AIL_register_EOS_callback(HSAMPLE S, AILSAMPLECB EOS);
		void		__declspec(dllimport) __stdcall AIL_set_sample_pan(HSAMPLE S, long pan);
		long		__declspec(dllimport) __stdcall AIL_sample_pan(HSAMPLE S);
		void		__declspec(dllimport) __stdcall AIL_set_sample_volume(HSAMPLE S, long volume);
		long		__declspec(dllimport) __stdcall AIL_sample_volume(HSAMPLE S);
		void		__declspec(dllimport) __stdcall AIL_set_sample_reverb(HSAMPLE S, float reverb_level, float reverb_reflect_time, float reverb_decay_time);
		void		__declspec(dllimport) __stdcall AIL_set_sample_address(HSAMPLE S, void const *start, unsigned long len);
		void		__declspec(dllimport) __stdcall AIL_set_sample_loop_count(HSAMPLE S, long loop_count);
		void		__declspec(dllimport) __stdcall AIL_set_sample_ms_position(HSAMPLE S, long milliseconds);
		void		__declspec(dllimport) __stdcall AIL_resume_sample(HSAMPLE S);
		void		__declspec(dllimport) __stdcall AIL_end_sample(HSAMPLE S);
		void		__declspec(dllimport) __stdcall AIL_load_sample_buffer(HSAMPLE S, unsigned long buff_num, void const *buffer, unsigned long len);
		long		__declspec(dllimport) __stdcall AIL_sample_buffer_ready(HSAMPLE S);
		void		__declspec(dllimport) __stdcall AIL_set_sample_user_data(HSAMPLE S, unsigned long index, long value);
		long		__declspec(dllimport) __stdcall AIL_sample_user_data(HSAMPLE S, unsigned long index);
		HSAMPLE		__declspec(dllimport) __stdcall AIL_allocate_sample_handle(HDIGDRIVER dig);
		void		__declspec(dllimport) __stdcall AIL_release_sample_handle(HSAMPLE S);
		void		__declspec(dllimport) __stdcall AIL_set_digital_master_volume(HDIGDRIVER dig, long master_volume);
		long		__declspec(dllimport) __stdcall AIL_digital_master_volume(HDIGDRIVER dig);
		long		__declspec(dllimport) __stdcall AIL_digital_handle_release(HDIGDRIVER drvr);
		long		__declspec(dllimport) __stdcall AIL_digital_handle_reacquire(HDIGDRIVER drvr);
		long		__declspec(dllimport) __stdcall AIL_startup(void);
		void		__declspec(dllimport) __stdcall AIL_shutdown(void);
		long		__declspec(dllimport) __stdcall AIL_get_preference(unsigned long number);
		long		__declspec(dllimport) __stdcall AIL_waveOutOpen(HDIGDRIVER *drvr, void *lphWaveOut, long wDeviceID, void *lpFormat);
		void		__declspec(dllimport) __stdcall AIL_waveOutClose(HDIGDRIVER drvr);

		long		__declspec(dllimport) __stdcall AIL_enumerate_3D_providers(HPROENUM *next, HPROVIDER *dest, char **name);
		long		__declspec(dllimport) __stdcall AIL_open_3D_provider(HPROVIDER lib);
		void		__declspec(dllimport) __stdcall AIL_close_3D_provider(HPROVIDER lib);
		void		__declspec(dllimport) __stdcall AIL_3D_provider_attribute(HPROVIDER lib, char const *name, void *val);
		void		__declspec(dllimport) __stdcall AIL_set_3D_provider_preference(HPROVIDER lib, char const *name, void const *val);
		H3DPOBJECT	__declspec(dllimport) __stdcall AIL_open_3D_listener(HPROVIDER lib);
		void		__declspec(dllimport) __stdcall AIL_close_3D_listener(H3DPOBJECT listener);
		H3DSAMPLE	__declspec(dllimport) __stdcall AIL_allocate_3D_sample_handle(HPROVIDER lib);
		void		__declspec(dllimport) __stdcall AIL_release_3D_sample_handle(H3DSAMPLE S);
		long		__declspec(dllimport) __stdcall AIL_set_3D_sample_info(H3DSAMPLE S, AILSOUNDINFO const *info);
		void		__declspec(dllimport) __stdcall AIL_set_3D_sample_distances(H3DSAMPLE S, long max_front_dist, long min_front_dist, long max_back_dist, long min_back_dist);
		void		__declspec(dllimport) __stdcall AIL_set_3D_sample_volume(H3DSAMPLE S, long volume);
		void		__declspec(dllimport) __stdcall AIL_set_3D_sample_loop_count(H3DSAMPLE S, unsigned long loops);
		void		__declspec(dllimport) __stdcall AIL_set_3D_sample_offset(H3DSAMPLE S, unsigned long offset);
		void		__declspec(dllimport) __stdcall AIL_set_3D_sample_preference(H3DSAMPLE samp, char const *name, void const *val);
		void		__declspec(dllimport) __stdcall AIL_resume_3D_sample(H3DSAMPLE S);
		void		__declspec(dllimport) __stdcall AIL_end_3D_sample(H3DSAMPLE S);
		void		__declspec(dllimport) __stdcall AIL_set_3D_user_data(H3DPOBJECT obj, unsigned long index, long value);
		long		__declspec(dllimport) __stdcall AIL_3D_user_data(H3DPOBJECT obj, unsigned long index);
		void		__declspec(dllimport) __stdcall AIL_set_3D_position(H3DPOBJECT obj, float X, float Y, float Z);
		void		__declspec(dllimport) __stdcall AIL_set_3D_velocity_vector(H3DPOBJECT obj, float dX_per_ms, float dY_per_ms, float dZ_per_ms);
		void		__declspec(dllimport) __stdcall AIL_set_3D_orientation(H3DPOBJECT obj, float X_face, float Y_face, float Z_face, float X_up, float Y_up, float Z_up);
		void		__declspec(dllimport) __stdcall AIL_3D_position(H3DPOBJECT obj, float *X, float *Y, float *Z);
		void		__declspec(dllimport) __stdcall AIL_3D_velocity(H3DPOBJECT obj, float *dX_per_ms, float *dY_per_ms, float *dZ_per_ms);
		void		__declspec(dllimport) __stdcall AIL_3D_orientation(H3DPOBJECT obj, float *X_face, float *Y_face, float *Z_face, float *X_up, float *Y_up, float *Z_up);
	}


	// ---------------------------------------------------------------- //
	// The file of a sound (the 3.x FileIdentifier; client_filemgr.cpp
	// keeps them, 0x20 bytes in the bank at ClientFileMgr+0x1c). Not
	// the FileIdentifier of filemgr.h (0x28 bytes, another record).
	// ---------------------------------------------------------------- //

	struct ClientFileIdent
	{
		void			*m_pData;		// +0x00 the CSoundBuffer of the file (Client 0x45a65b)
		DLink			m_Link;			// +0x04
		HLTFileTree		m_hFileTree;		// +0x10 (Client 0x4046e4)
		D_WORD			m_FileID;		// +0x14
		D_WORD			m_NameLen;		// +0x16 (Client 0x4045c4)
		DBYTE			m_TypeCode;		// +0x18 4 for a sound (Client 0x40eb6c)
		DBYTE			m_Flags;		// +0x19
		char			*m_Filename;	// +0x1c (Client 0x45a45b)
	};

	typedef char __check_ClientFileIdent[(sizeof(ClientFileIdent) == 0x20) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// Defined in other files (to headers at integration).
	// ---------------------------------------------------------------- //

	// clientmgr.cpp: the sound manager of the client manager
	// (&g_pClientMgr->m_SoundMgr). Client 0x40d960.
	CSoundMgr* GetSoundMgr();

	// client_filemgr.cpp: opens the file of a ClientFileIdent. Client
	// 0x4046d0 (name ours).
	DStream* cfm_OpenFileIdent(ClientFileMgr *pMgr, ClientFileIdent *pIdent);

	// c_util.cpp: the object map of the client manager
	// (CClientMgr+0xd2c, +0xd30): cm_AddToObjectMap makes the map big
	// enough for the ID, cm_ClearObjectMapEntry clears the entry
	// (clientmgr.h).

	// One entry of the object ID table (8 bytes; Client 0x40245b).
	struct ObjectIDEntry
	{
		DBYTE			m_Type;			// 1 an object, 2 a sound (Client 0x45b908)
		void			*m_pData;		// +0x04
	};


	// ---------------------------------------------------------------- //
	// CSoundBuffer: the wave data of one sound file (soundbuffer.cpp).
	// 0x74 bytes (the bank at CSoundMgr+0x280). Client vtable 0x47bd78.
	// ---------------------------------------------------------------- //

	// m_dwFlags.
	#define SOUNDBUFFERFLAG_STREAM			(1<<0)	// A CStreamingSoundBuffer (Client 0x45b850)
	#define SOUNDBUFFERFLAG_LOADED			(1<<1)	// Set by CSoundBuffer::Init (Client 0x45a426)
	#define SOUNDBUFFERFLAG_CONVERT16TO8	(1<<2)	// Make 8 bit data (Client 0x45a503)

	// The smallest stream buffer (the 3.x SOUNDMGR_MINSTREAMBUFFERSIZE).
	#define SOUNDMGR_MINSTREAMBUFFERSIZE	10240

	// ClientFileIdent::m_TypeCode of a sound file (Client 0x45e663).
	#define FILE_TYPE_SOUND		4

	class CSoundBuffer
	{
	public:

						CSoundBuffer();									// Client 0x45a3b0
		virtual			~CSoundBuffer();								// Client 0x45a400
		virtual DRESULT	Init(ClientFileIdent *pFileIdent, DDWORD dwFlags);	// Client 0x45a410
		virtual void	Term();											// Client 0x45a6a0
		virtual DRESULT	Unload();										// Client 0x45a730
		virtual DRESULT	Reload();										// Client 0x45a7a0

		DRESULT			CopySoundData16to8(DBYTE *pDest, DBYTE *pSource, DDWORD nSize);	// Client 0x45abd0

	public:

		ClientFileIdent	*m_pFileIdent;		// +0x04 (Client 0x45a429)
		DDWORD			m_dwFlags;			// +0x08 SOUNDBUFFERFLAG_ (Client 0x45a42c)
		DBYTE			*m_pSoundData;		// +0x0c (Client 0x45a4f0)
		DDWORD			m_dwDataSize;		// +0x10 the size of the wave data (Client 0x45a484)
		DDWORD			m_dwBufferSize;		// +0x14 the size of m_pSoundData (Client 0x45a4e2)
		WAVEFORMATEX	m_WaveFormat;		// +0x18 (Client 0x45a48b)
		// CSoundInstance::StartRendering compares the timer with this
		// (Client 0x45bf5e: the duration loads first).
		DDWORD			GetDuration() {return m_dwDuration;}
		DDWORD			m_dwDuration;		// +0x2c milliseconds (Client 0x45a62b)
		long			m_nSampleType;		// +0x30 DIG_F_ (Client 0x45a5a6)
		AILSOUNDINFO	m_SoundInfo;		// +0x34 (Client 0x45a5d3)
		DList			m_InstanceList;		// +0x58 CSoundInstance (Client 0x45a64c)
		DLink			m_Link;				// +0x68 in CSoundMgr::m_SoundBufferList
	};

	typedef char __check_CSoundBuffer[(sizeof(CSoundBuffer) == 0x74) ? 1 : -1];


	// A buffer that streams the file (the 3.x name; 3.x does not have
	// the class). 0x80 bytes (the bank at CSoundMgr+0x2a0). Client
	// vtable 0x47bd8c.
	class CStreamingSoundBuffer : public CSoundBuffer
	{
	public:

						CStreamingSoundBuffer();						// Client 0x45ac00
		virtual			~CStreamingSoundBuffer();						// Client 0x45ac40
		virtual DRESULT	Init(ClientFileIdent *pFileIdent, DDWORD dwFlags);	// Client 0x45ac60
		virtual void	Term();											// Client 0x45af30
		virtual DRESULT	Unload();										// Client 0x45af70
		virtual DRESULT	Reload();										// Client 0x45afa0

	public:

		DStream			*m_pStream;			// +0x74 the open file (Client 0x45ac96)
		DDWORD			m_dwDataStart;		// +0x78 the file position of the wave data (Client 0x45acd6)
		DDWORD			m_dwDataEnd;		// +0x7c (Client 0x45ae99)
	};

	typedef char __check_CStreamingSoundBuffer[(sizeof(CStreamingSoundBuffer) == 0x80) ? 1 : -1];


	// The two stream buffers of a streamed sound instance (name ours).
	// 0x18 bytes, from a bank (soundinstance.cpp, Client 0x48cab0).
	class CSoundStream
	{
	public:

						CSoundStream();									// Client 0x45b520
						~CSoundStream()		{Term();}

		DRESULT			Init(CStreamingSoundBuffer *pSoundBuffer, CSoundInstance *pInstance);	// Client 0x45b530
		void			Term();											// Client 0x45b620
		DDWORD			ReadData(DBYTE *pDest, DDWORD dwSize);			// Client 0x45b670
		DDWORD			FillBuffer(DBYTE iBuffer);						// Client 0x45b6e0

	public:

		DBYTE			*m_pBuffers[2];		// +0x00 (Client 0x45b5f0)
		DDWORD			m_dwBufferSize;		// +0x08 the size of one buffer (Client 0x45b5c2)
		DDWORD			m_dwFilePos;		// +0x0c (Client 0x45b611)
		CStreamingSoundBuffer	*m_pSoundBuffer;	// +0x10 (Client 0x45b5e1)
		CSoundInstance	*m_pInstance;		// +0x14 (Client 0x45b5e5)
	};

	typedef char __check_CSoundStream[(sizeof(CSoundStream) == 0x18) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// The sound instances (soundinstance.cpp). Client vtable 0x47bda0.
	// ---------------------------------------------------------------- //

	enum SoundType
	{
		SOUNDTYPE_LOCAL = 0,
		SOUNDTYPE_AMBIENT,
		SOUNDTYPE_3D,
		SOUNDTYPE_NUMTYPES
	};

	// m_dwSoundInstanceFlags (the 3.x names).
	#define SOUNDINSTANCEFLAG_FIRSTUPDATE	(1<<0)
	#define SOUNDINSTANCEFLAG_PLAYING		(1<<1)
	#define SOUNDINSTANCEFLAG_DONE			(1<<2)
	#define SOUNDINSTANCEFLAG_WASPLAYING	(1<<3)
	#define SOUNDINSTANCEFLAG_EARSHOT		(1<<4)
	#define SOUNDINSTANCEFLAG_PAUSED		(1<<5)
	#define SOUNDINSTANCEFLAG_ENDLOOP		(1<<6)

	// The user data indices of a Miles sample (the 3.x names).
	#define SAMPLE_INSTANCE			0
	#define SAMPLE_TYPE				1
	#define SAMPLE_LISTITEM			2
	#define SAMPLE_BUFFER			3

	// No object ID (m_hSound).
	#define SOUNDINSTANCE_NOID		0xFFFF

	class CSoundInstance
	{
	public:

						CSoundInstance();								// Client 0x45b740
		virtual			~CSoundInstance();								// Client 0x45b7d0
		virtual DRESULT	Init(CSoundBuffer *pSoundBuffer, PlaySoundInfo *pPlaySoundInfo, DDWORD dwOffsetTime);	// Client 0x45b7e0
		virtual void	Term();											// Client 0x45b9c0
		virtual DRESULT	Set3DSample(H3DSAMPLE h3DSample);				// Client 0x45bd40
		virtual DRESULT	UpdateOutput(DDWORD dwFrameTime) = 0;
		virtual DRESULT	UpdateStream();									// Client 0x45c1b0
		virtual DRESULT	Preupdate(DVector *pListenerPos) = 0;
		virtual BOOL	CanPlay();										// Client 0x45c120
		virtual DRESULT	Stop();											// Client 0x45ba70
		virtual DRESULT	Silence();										// Client 0x45ba90
		virtual DRESULT	Pause();										// Client 0x45baf0
		virtual DRESULT	Resume();										// Client 0x45bb20
		virtual DRESULT	SetPosition(DVector *pPos, BOOL bTeleport);	// Client 0x45b7b0
		virtual DRESULT	GetPosition(DVector *pPos);						// Client 0x45b790
		virtual DRESULT	StartRendering();								// Client 0x45bea0

		BOOL			UpdateTimer(DDWORD dwFrameTime);				// Client 0x45bb60
		DRESULT			SetSample(HSAMPLE hSample);						// Client 0x45bc40
		DRESULT			Unload();										// Client 0x45c210
		DRESULT			Reload();										// Client 0x45c280

	public:

		DDWORD			m_eType;			// +0x04 SoundType (Client 0x45c53f)
		CSoundBuffer	*m_pSoundBuffer;	// +0x08 (Client 0x45b7f5)
		CSoundStream	*m_pStream;			// +0x0c (Client 0x45b89d)
		ClientFileIdent	*m_pFileIdent;		// +0x10 (Client 0x45b7fe)
		DDWORD			m_dwPlaySoundFlags;	// +0x14 PLAYSOUND_ (Client 0x45b804)
		DDWORD			m_hSound;			// +0x18 the object ID of the server, or SOUNDINSTANCE_NOID (Client 0x45b8d9)
		DBYTE			m_nPriority;		// +0x1c (Client 0x45b80d)
		// The sort reads the priority through this (Client 0x45f2a0: fld/fld/fcompp).
		float			GetModifiedPriority() {return m_fModifiedPriority;}
		float			m_fModifiedPriority;	// +0x20 (Client 0x45b84d)
		DBYTE			m_nVolume;			// +0x24 0..100 (Client 0x45b81d)
		DDWORD			m_dwTimer;			// +0x28 the time left, ms (Client 0x45b956)
		DDWORD			m_dwOffsetTime;		// +0x2c ms (Client 0x45b82f)
		DDWORD			m_dwLastTime;		// +0x30 AIL_ms_count (Client 0x45c100)
		DDWORD			m_dwPauseCount;		// +0x34 (Client 0x45bb15)
		DDWORD			m_dwResumeTime;		// +0x38 (Client 0x45bb11)
		DDWORD			m_dwSoundInstanceFlags;	// +0x3c SOUNDINSTANCEFLAG_ (Client 0x45b7f8)
		HSAMPLE			m_hSample;			// +0x40 (Client 0x45bc5d)
		H3DSAMPLE		m_h3DSample;		// +0x44 (Client 0x45bd5f)
		D_WORD			m_nNumCollisions;	// +0x48 (Client 0x45c194)
		DDWORD			m_dwListIndex;		// +0x4c (Client 0x45b94b)
		DLink			m_BufferLink;		// +0x50 in m_pSoundBuffer->m_InstanceList (Client 0x45b928)
		DVector			m_vPosition;		// +0x5c (Client 0x45b790)
		float			m_fInnerRadius;		// +0x68 (Client 0x45c585)
		float			m_fOuterRadius;		// +0x6c (Client 0x45c594)
	};

	typedef char __check_CSoundInstance[(sizeof(CSoundInstance) == 0x70) ? 1 : -1];


	// A sound in the head of the listener. Client vtable 0x47be70.
	class CLocalSoundInstance : public CSoundInstance
	{
	public:
						CLocalSoundInstance()	{}							// Client 0x45fe60
		virtual DRESULT	Init(CSoundBuffer *pSoundBuffer, PlaySoundInfo *pPlaySoundInfo, DDWORD dwOffsetTime);	// Client 0x45c330
		virtual DRESULT	UpdateOutput(DDWORD dwFrameTime);				// Client 0x45c380
		virtual DRESULT	Preupdate(DVector *pListenerPos)	{return 0;}	// Client 0x45fe80 (a shared copy)
	};


	// Client vtable 0x47bddc.
	class CAmbientSoundInstance : public CSoundInstance
	{
	public:
						CAmbientSoundInstance();						// Client 0x45c520
		virtual DRESULT	Init(CSoundBuffer *pSoundBuffer, PlaySoundInfo *pPlaySoundInfo, DDWORD dwOffsetTime);	// Client 0x45c550
		virtual DRESULT	UpdateOutput(DDWORD dwFrameTime);				// Client 0x45c6a0
		virtual DRESULT	Preupdate(DVector *pListenerPos);				// Client 0x45c5a0
	};


	// Client vtable 0x47be20.
	class C3DSoundInstance : public CSoundInstance
	{
	public:
						C3DSoundInstance();								// Client 0x45ca10
		virtual DRESULT	Init(CSoundBuffer *pSoundBuffer, PlaySoundInfo *pPlaySoundInfo, DDWORD dwOffsetTime);	// Client 0x45cab0
		virtual DRESULT	UpdateOutput(DDWORD dwFrameTime);				// Client 0x45cb00
		virtual DRESULT	Preupdate(DVector *pListenerPos);				// Client 0x45c5a0 (the same code as CAmbientSoundInstance's)
		virtual DRESULT	SetPosition(DVector *pPos, BOOL bTeleport);	// Client 0x45ca60

	public:
		DVector			m_vLastPosition;	// +0x70
		DVector			m_vVelocity;		// +0x7c
	};

	typedef char __check_C3DSoundInstance[(sizeof(C3DSoundInstance) == 0x88) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// CSoundMgr (soundmgr.cpp). CClientMgr has it at +0x284 (0x644
	// bytes; Client 0x45d000 constructor, 0x45d2e0 destructor).
	// ---------------------------------------------------------------- //

	// The engine's record of a 3D provider. The game sees
	// Sound3DProvider; this one has the Miles HPROVIDER in front
	// (0x118 bytes, Client 0x45d0bb).
	struct CProvider
	{
		HPROVIDER		m_hProvider;		// +0x000
		DDWORD			m_dwProviderID;		// +0x004 SOUND3DPROVIDERID_
		char			m_szProviderName[_MAX_PATH+1];	// +0x008
		DDWORD			m_dwCaps;			// +0x110
		CProvider		*m_pNextProvider;	// +0x114
	};

	typedef char __check_CProvider[(sizeof(CProvider) == 0x118) ? 1 : -1];

	// One Miles sample handle of the free lists (0x10 bytes).
	struct CSample
	{
		union
		{
			HSAMPLE		m_hSample;
			H3DSAMPLE	m_h3DSample;
		};
		DLink			m_Link;
	};

	// The most sound instances that the manager keeps.
	#define SOUNDMGR_MAXSOUNDINSTANCES		128

	class CSoundMgr
	{
	public:

						CSoundMgr();									// Client 0x45d000
						~CSoundMgr();									// Client 0x45d2e0

		DRESULT			InitSound(InitSoundInfo *pSoundInfo);			// Client 0x45d3b0
		void			Term(BOOL bRemoveSounds);						// Client 0x45dbd0
		DRESULT			Update();										// Client 0x45e9e0
		DRESULT			GetSound3DProviderLists(void* &pList, BOOL bVerify);	// Client 0x45de70
		DRESULT			Set3DProvider(char *pProviderName);				// Client 0x45e170 (name ours)
		void			ReleaseProviderList(CProvider *pList);			// Client 0x45de40
		CSoundInstance*	FindSoundInstance(HSOUNDDE hSound, BOOL bClientSound);	// Client 0x45e980
		DRESULT			KillSound(CSoundInstance *pInstance);			// Client 0x45e850
		DRESULT			StopAllSounds();								// Client 0x45e940 (name ours)
		CSoundBuffer*	GetSoundBuffer(ClientFileIdent *pFileIdent, DDWORD dwFlags);	// Client 0x45e640 (name ours)
		void			SetVolume(DBYTE nVolume);						// Client 0x45f1f0
		DRESULT			PlaySound(PlaySoundInfo *pPlaySoundInfo, ClientFileIdent *pFileIdent, DDWORD dwOffsetTime);	// Client 0x45f3a0
		DBYTE			GetVolume();									// Client 0x45f340
		DRESULT			SetListener(BOOL bListenerInClient, DVector *pPos, DVector *pForward, DVector *pRight, BOOL bTeleport);	// Client 0x45f920
		DRESULT			PauseSounds();									// Client 0x45fb30
		DRESULT			ResumeSounds();									// Client 0x45fb80
		DRESULT			ReleaseDigitalHandle();							// Client 0x45fa30 (name ours)
		DRESULT			ReacquireDigitalHandle();						// Client 0x45fab0 (name ours)
		DRESULT			SetReverbProperties(ReverbProperties *pReverbProperties);	// Client 0x45fbd0
		DRESULT			GetReverbProperties(ReverbProperties *pReverbProperties);	// Client 0x45fde0

		DRESULT			LinkSampleSoundInstance(HSAMPLE hSample, CSoundInstance *pInstance);		// Client 0x45f5c0
		CSoundInstance*	GetLinkSampleSoundInstance(HSAMPLE hSample);	// Client 0x45f600
		DRESULT			Link3DSampleSoundInstance(H3DSAMPLE h3DSample, CSoundInstance *pInstance);	// Client 0x45f630
		CSoundInstance*	GetLink3DSampleSoundInstance(H3DSAMPLE h3DSample);	// Client 0x45f670
		void			ReleaseSWSample(HSAMPLE hSample);				// Client 0x45f720
		void			Release3DSample(H3DSAMPLE h3DSample);			// Client 0x45f780
		DRESULT			Create3DSamples();								// Client 0x45e240 (name ours)
		DRESULT			Free3DSamples();								// Client 0x45e380 (name ours)
		DRESULT			CreateSWSamples();								// Client 0x45e440 (name ours)
		DRESULT			FreeSWSamples();								// Client 0x45e580 (name ours)
		HSAMPLE			GetFreeSWSample();								// Client 0x45f6a0
		H3DSAMPLE		GetFree3DSample();								// Client 0x45f6e0
		void			SetMilesPreferences();							// Client 0x45d370 (name ours)
		DRESULT			FreeSoundBuffer(CSoundBuffer *pSoundBuffer);	// Client 0x45e790 (name ours)
		void			UpdateStreams();								// Client 0x45f7e0 (name ours)
		DRESULT			ClearSoundBufferFlags();						// Client 0x45f850 (name ours)
		DRESULT			RemoveServerSounds();							// Client 0x45f890 (name ours)

		// The lock of the stream thread.
		void			Lock()		{if (m_hThread) EnterCriticalSection(&m_CS);}
		void			Unlock()	{if (m_hThread) LeaveCriticalSection(&m_CS);}

		DVector&		GetListenerPosition()	{return m_vListenerPosition;}
		DVector&		GetListenerForward()	{return m_vListenerForward;}
		DVector&		GetListenerRight()		{return m_vListenerRight;}
		DVector&		GetListenerUp()			{return m_vListenerUp;}
		float			GetDistanceFactor()		{return m_fDistanceFactor;}

	public:

		InitSoundInfo	m_InitSoundInfo;		// +0x000 (Client 0x45d0b9)
		DDWORD			m_bValid;				// +0x120 (Client 0x45d2bf)
		DDWORD			m_bInited;				// +0x124 (Client 0x45d2c5)
		CProvider		*m_p3DProviderList;		// +0x128 (Client 0x45d2ea)
		HDIGDRIVER		m_hDigDriver;			// +0x12c (Client 0x45adb5)
		DDWORD			m_bDigitalHandleReleased;	// +0x130
		DDWORD			m_bReacquireDigitalHandle;	// +0x134
		CProvider		m_3DProvider;			// +0x138 (Client 0x45d0ce)

		DBYTE			m_nNum3DSamples;		// +0x250
		DBYTE			m_nMax3DSamples;		// +0x251
		CSample			*m_p3DSampleList;		// +0x254
		DList			m_3DFreeSampleList;		// +0x258
		DBYTE			m_nNumSWSamples;		// +0x268
		DBYTE			m_nMaxSWSamples;		// +0x269
		CSample			*m_pSWSampleList;		// +0x26c
		DList			m_SWFreeSampleList;		// +0x270

		ObjectBank<CSoundBuffer>			m_SoundBufferBank;			// +0x280
		ObjectBank<CStreamingSoundBuffer>	m_StreamingSoundBufferBank;	// +0x2a0
		DList			m_SoundBufferList;		// +0x2c0
		ObjectBank<CLocalSoundInstance>		m_LocalSoundInstanceBank;	// +0x2d0
		ObjectBank<CAmbientSoundInstance>	m_AmbientSoundInstanceBank;	// +0x2f0
		ObjectBank<C3DSoundInstance>		m_3DSoundInstanceBank;		// +0x310

		CSoundInstance	*m_SoundInstanceList[SOUNDMGR_MAXSOUNDINSTANCES];	// +0x330
		DDWORD			m_dwNumSoundInstances;	// +0x530

		H3DPOBJECT		m_h3DListener;			// +0x534
		DVector			m_vListenerPosition;	// +0x538
		DVector			m_vLastListenerPosition;	// +0x544
		DVector			m_vListenerVelocity;	// +0x550
		DVector			m_vListenerForward;		// +0x55c
		DVector			m_vListenerRight;		// +0x568
		DVector			m_vListenerUp;			// +0x574
		DDWORD			m_bListenerInClient;	// +0x580
		float			m_fDistanceFactor;		// +0x584
		DBYTE			m_nNumSoundsHeard;		// +0x588
		float			m_fStreamBufferTime;	// +0x58c seconds (Client 0x45adef)

		HANDLE			m_hThread;				// +0x590 the stream thread (Client 0x45dc4d CloseHandle)
		DDWORD			m_bStopThread;			// +0x594 (Client 0x45dbf4)
		DDWORD			m_dwThreadSleep;		// +0x598 ms (Client 0x45db74 Sleep)
		DDWORD			m_dwThreadWait;			// +0x59c the tries to wait for the thread end (Client 0x45dc37)
		CRITICAL_SECTION	m_CS;				// +0x5a0 (Client 0x45bf52)
		DDWORD			m_Unknown_0x5b8;		// +0x5b8

		CPacket			m_SoundUpdatePacket;	// +0x5bc

		DDWORD			m_bConvert16to8;		// +0x618 (Client 0x45a50e)
		DDWORD			m_bSWReverb;			// +0x61c (Client 0x45bccb)
		DDWORD			m_b3DReverb;			// +0x620 (Client 0x45be5f)
		DDWORD			m_dwReverbAcoustics;	// +0x624
		float			m_fReverbReflectTime;	// +0x628
		float			m_fReverbVolume;		// +0x62c
		float			m_fReverbDecayTime;		// +0x630
		float			m_fReverbDamping;		// +0x634
		DDWORD			m_dwCurTime;			// +0x638
		DDWORD			m_dwCommitTime;			// +0x63c
		DBYTE			m_bCommitChanges;		// +0x640 (Client 0x45c3a5)
	};

	typedef char __check_CSoundMgr[(sizeof(CSoundMgr) == 0x644) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// The size of the stream buffer of a streamed sound (name ours).
	// The size is at least the Miles minimum, at least
	// SOUNDMGR_MINSTREAMBUFFERSIZE, and at least the data of half of
	// m_fStreamBufferTime seconds, in full blocks. It takes the buffer:
	// retail reads m_nSampleType after AIL_lock (Client 0x45b561).
	// ---------------------------------------------------------------- //

	inline DDWORD GetStreamBufferSize(CSoundBuffer *pBuffer)
	{
		CSoundMgr *pSoundMgr;
		WAVEFORMATEX *pWaveFormat;
		DDWORD dwSize, dwTimeSize;
		long nFormat;

		pSoundMgr = GetSoundMgr();
		pWaveFormat = &pBuffer->m_WaveFormat;
		if (!pWaveFormat)
			return 0;

		AIL_lock();
		// The format in a local gives the retail load order of the
		// arguments (Client 0x45b554).
		nFormat = pBuffer->m_nSampleType;
		dwSize = AIL_minimum_sample_buffer_size(pSoundMgr->m_hDigDriver, pWaveFormat->nSamplesPerSec, nFormat);
		AIL_unlock();

		if (dwSize <= SOUNDMGR_MINSTREAMBUFFERSIZE)
			dwSize = SOUNDMGR_MINSTREAMBUFFERSIZE;

		dwTimeSize = (DDWORD)((float)pWaveFormat->nAvgBytesPerSec * pSoundMgr->m_fStreamBufferTime * 0.5f);
		if (dwSize <= dwTimeSize)
			dwSize = dwTimeSize;

		return dwSize - dwSize % pWaveFormat->nBlockAlign;
	}


	// The memory of the sound buffers, in bytes (memorywatch.cpp).
	extern DDWORD g_SoundBufferMemory;		// Client 0x48bddc


#endif  // __SOUNDMGR_H__
