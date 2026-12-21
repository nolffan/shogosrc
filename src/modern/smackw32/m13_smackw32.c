// *********************************************************************** //
//
//  MODULE:   M13_SMACKW32 (.C)  -- the modern build's smackw32.dll
//
//  PURPOSE:  Plays Shogo's Smacker movies with FFmpeg's Smacker demuxer
//            and decoders, in place of RAD Game Tools' proprietary
//            smackw32.dll (docs/MODERN.md, M-13). The game has two
//            movies, both "SMK2": logo.smk (320x240, 511 frames) and
//            intro.smk (640x240 with the Y-interlace flag, 1665 frames),
//            each at 15 frames a second with one Smacker audio track
//            (22050 Hz, 16 bits, stereo). Only the modern build ships
//            this DLL (build/ext.sh builds it, with the static FFmpeg
//            libraries from ext/ffmpeg); the legacy build keeps RAD's.
//            The design is the reference projects' Bink player
//            (avp2src, tron20src: src/modern/binkw32/), made for the
//            LithTech 1.0 engine's Smacker interface.
//
//  THE INTERFACE.  Client.exe loads "smackw32.dll" at run time and gets
//  seven entry points by their decorated __stdcall names
//  (src/engine/client/de_smacker.cpp, smk_StartVideo). It refuses the DLL
//  if one of them is missing. No other binary of the game loads or
//  imports Smacker. This file exports only those seven (m13_smackw32.def).
//  What the engine expects of them:
//
//    * SmackOpen returns a Smack. The engine reads four fields directly:
//      Width (+0x04), Height (+0x08), Frames (+0x0c) and FrameNum
//      (+0x374, 0 = the first frame, as in RAD's smack.h). The remainder
//      of the structure is ours.
//    * The engine's frame loop (smk_UpdateVideo) is SmackWait; when it
//      returns 0: SmackToBuffer (into a locked DirectDraw surface of the
//      movie's size, 16 bits a pixel, 555 or 565) -> SmackDoFrame ->
//      unlock, then SmackNextFrame. RAD's SmackToBuffer only gives the
//      buffer; SmackDoFrame decompresses into it. This file does the
//      same: SmackDoFrame writes the frame.
//    * The movie is done when FrameNum is Frames - 1, so SmackNextFrame
//      never goes past that frame.
//    * SmackSoundUseMSS gets the engine's Miles digital driver (or 0).
//
//  Y-INTERLACE.  intro.smk is stored at half height, with the Y-interlace
//  flag: it is for a display of the full height. This player gives the
//  engine the full height (Height = 480) and writes each stored line two
//  times, so that no lines show when the engine stretches the movie to
//  the screen.
//
//  SOUND.  This player does not use Miles. When a movie opens, it decodes
//  the complete first audio track (about 10 MB for intro.smk, 111 s) to
//  16-bit PCM and plays it with one waveOut buffer. The buffer starts with
//  the first frame. The video frames are timed from that moment with the
//  performance counter. When the game falls behind, the video skips ahead
//  to the frame that is due, so the picture stays with the sound.
//
//  LOG.  SmackOpen writes one line with OutputDebugString: the movie, its
//  size, its frames and its sound, or why it failed.
//
//  LICENCE.  This file is written for this project. The DLL links FFmpeg
//  statically, configured as LGPL-2.1-or-later (build/ext.sh enables no
//  GPL or non-free part).
//
// *********************************************************************** //

#include <windows.h>
#include <mmsystem.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>

// RAD's buffer types for SmackToBuffer (smack.h): the high two bits
#define SMACKBUFFER555      0x80000000UL
#define SMACKBUFFER565      0xC0000000UL
#define SMACKBUFFERMASK     0xC0000000UL

typedef struct Player Player;

// The engine reads Width, Height, Frames and FrameNum. The first five
// fields have RAD's layout; FrameNum is at RAD's offset.
typedef struct Smack
{
	unsigned int  Version;                  // 0x00
	unsigned int  Width;                    // 0x04
	unsigned int  Height;                   // 0x08 (two times the stored height for Y-interlace)
	unsigned int  Frames;                   // 0x0c
	unsigned int  MSPerFrame;               // 0x10
	unsigned char m_Unknown_0x14[0x374 - 0x14];
	unsigned int  FrameNum;                 // 0x374, 0 = the first frame
	unsigned int  LastFrameNum;
	Player*       pPlayer;
} Smack;

typedef char CheckFrameNumOffset[offsetof(Smack, FrameNum) == 0x374 ? 1 : -1];

struct Player
{
	AVFormatContext*   pFormat;
	AVCodecContext*    pVideo;
	int                nVideoStream;
	AVPacket*          pPacket;
	AVFrame*           pFrame;
	unsigned int       nDecoded;            // frames decoded (pFrame is the last)
	int                bEOF;
	int                nLineRepeat;         // 2 for a Y-interlaced or Y-doubled movie

	double             fFrameTime;          // seconds a frame
	LARGE_INTEGER      nFreq;
	LARGE_INTEGER      nStart;              // when the first frame was shown
	int                bStarted;

	// SmackToBuffer's destination, which SmackDoFrame writes
	unsigned char*     pDest;
	unsigned int       nDestLeft, nDestTop, nDestPitch, nDestHeight;
	unsigned long      nDestFlags;

	HWAVEOUT           hWave;
	WAVEHDR            Header;
	short*             pPCM;
};


static void Log(const char* pFormat, ...)
{
	char    szLine[512];
	va_list args;

	va_start(args, pFormat);
	_vsnprintf(szLine, sizeof(szLine) - 2, pFormat, args);
	va_end(args);
	szLine[sizeof(szLine) - 2] = 0;
	strcat(szLine, "\n");
	OutputDebugStringA(szLine);
}


// ----------------------------------------------------------------------- //
//  Sound: one audio track, decoded completely to 16-bit PCM
// ----------------------------------------------------------------------- //

static short FloatToS16(float f)
{
	if (f >= 1.0f)
		return 32767;
	if (f <= -1.0f)
		return -32767;
	return (short)(f * 32767.0f);
}

typedef struct PCMBuffer
{
	short* pData;
	size_t nSamples;                        // shorts in pData
	size_t nAlloc;
} PCMBuffer;

// Adds one decoded frame to the buffer, interleaved, as 16 bits. 0 on an
// error. Smacker audio decodes to S16 or U8; a PCM track is U8 or S16.
static int AddFrame(PCMBuffer* pBuf, const AVFrame* pFrame)
{
	int    nChannels = pFrame->ch_layout.nb_channels;
	enum AVSampleFormat eFormat = (enum AVSampleFormat)pFrame->format;
	int    bPlanar = av_sample_fmt_is_planar(eFormat);
	enum AVSampleFormat ePacked = av_get_packed_sample_fmt(eFormat);
	size_t nNeed = pBuf->nSamples + (size_t)pFrame->nb_samples * (size_t)nChannels;
	int    i, c;

	if (ePacked != AV_SAMPLE_FMT_FLT && ePacked != AV_SAMPLE_FMT_S16 && ePacked != AV_SAMPLE_FMT_U8)
		return 0;

	if (nNeed > pBuf->nAlloc)
	{
		size_t nNew = pBuf->nAlloc ? pBuf->nAlloc : (size_t)1 << 20;
		short* pNew;

		while (nNew < nNeed)
			nNew *= 2;
		pNew = (short*)realloc(pBuf->pData, nNew * sizeof(short));
		if (!pNew)
			return 0;
		pBuf->pData = pNew;
		pBuf->nAlloc = nNew;
	}

	for (i = 0; i < pFrame->nb_samples; ++i)
	{
		for (c = 0; c < nChannels; ++c)
		{
			int   nPlane = bPlanar ? c : 0;
			int   nIndex = bPlanar ? i : i * nChannels + c;
			short s;

			if (ePacked == AV_SAMPLE_FMT_FLT)
				s = FloatToS16(((const float*)pFrame->extended_data[nPlane])[nIndex]);
			else if (ePacked == AV_SAMPLE_FMT_U8)
				s = (short)((((const unsigned char*)pFrame->extended_data[nPlane])[nIndex] - 128) << 8);
			else
				s = ((const short*)pFrame->extended_data[nPlane])[nIndex];
			pBuf->pData[pBuf->nSamples++] = s;
		}
	}
	return 1;
}

// Decodes the first audio track of the file and opens waveOut for it. The
// buffer is prepared here and written at the first frame (StartSound): a
// buffer written now would start to play before the first frame is shown.
// If something fails, the movie plays without sound. Returns the rate and
// the channels for the log (0 for no sound).
static void OpenSound(Player* pPlayer, const char* pFilename, int* pRate, int* pChannels)
{
	AVFormatContext* pFormat = NULL;
	AVCodecContext*  pAudio = NULL;
	AVPacket*        pPacket = NULL;
	AVFrame*         pFrame = NULL;
	PCMBuffer        Buf = { NULL, 0, 0 };
	int              nStream, nRate = 0, nChannels = 0, bEOF = 0;
	WAVEFORMATEX     wfx;

	*pRate = *pChannels = 0;
	if (avformat_open_input(&pFormat, pFilename, NULL, NULL) < 0)
		return;
	if (avformat_find_stream_info(pFormat, NULL) < 0)
		goto done;
	nStream = av_find_best_stream(pFormat, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);
	if (nStream < 0)
		goto done;

	{
		const AVCodecParameters* pPar = pFormat->streams[nStream]->codecpar;
		const AVCodec*           pCodec = avcodec_find_decoder(pPar->codec_id);

		if (!pCodec || !(pAudio = avcodec_alloc_context3(pCodec)) ||
		    avcodec_parameters_to_context(pAudio, pPar) < 0 ||
		    avcodec_open2(pAudio, pCodec, NULL) < 0)
			goto done;
	}

	pPacket = av_packet_alloc();
	pFrame = av_frame_alloc();
	if (!pPacket || !pFrame)
		goto done;

	while (!bEOF)
	{
		bEOF = av_read_frame(pFormat, pPacket) < 0;
		if (!bEOF && pPacket->stream_index != nStream)
		{
			av_packet_unref(pPacket);
			continue;
		}
		avcodec_send_packet(pAudio, bEOF ? NULL : pPacket);
		av_packet_unref(pPacket);
		while (avcodec_receive_frame(pAudio, pFrame) == 0)
		{
			nRate = pFrame->sample_rate;
			nChannels = pFrame->ch_layout.nb_channels;
			if (!AddFrame(&Buf, pFrame))
				goto done;
		}
	}

	if (!Buf.nSamples || nRate <= 0 || nChannels < 1 || nChannels > 2)
		goto done;

	memset(&wfx, 0, sizeof(wfx));
	wfx.wFormatTag = WAVE_FORMAT_PCM;
	wfx.nChannels = (WORD)nChannels;
	wfx.nSamplesPerSec = (DWORD)nRate;
	wfx.wBitsPerSample = 16;
	wfx.nBlockAlign = (WORD)(nChannels * 2);
	wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

	if (waveOutOpen(&pPlayer->hWave, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
	{
		pPlayer->hWave = NULL;
		goto done;
	}
	memset(&pPlayer->Header, 0, sizeof(pPlayer->Header));
	pPlayer->Header.lpData = (LPSTR)Buf.pData;
	pPlayer->Header.dwBufferLength = (DWORD)(Buf.nSamples * sizeof(short));
	if (waveOutPrepareHeader(pPlayer->hWave, &pPlayer->Header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
	{
		waveOutClose(pPlayer->hWave);
		pPlayer->hWave = NULL;
		goto done;
	}
	pPlayer->pPCM = Buf.pData;
	Buf.pData = NULL;
	*pRate = nRate;
	*pChannels = nChannels;

done:
	free(Buf.pData);
	av_frame_free(&pFrame);
	av_packet_free(&pPacket);
	avcodec_free_context(&pAudio);
	avformat_close_input(&pFormat);
}

static void CloseSound(Player* pPlayer)
{
	if (pPlayer->hWave)
	{
		waveOutReset(pPlayer->hWave);
		waveOutUnprepareHeader(pPlayer->hWave, &pPlayer->Header, sizeof(WAVEHDR));
		waveOutClose(pPlayer->hWave);
		pPlayer->hWave = NULL;
	}
	free(pPlayer->pPCM);
	pPlayer->pPCM = NULL;
}

static void StartSound(Player* pPlayer)
{
	if (pPlayer->hWave &&
	    waveOutWrite(pPlayer->hWave, &pPlayer->Header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
		CloseSound(pPlayer);
}


// ----------------------------------------------------------------------- //
//  Video
// ----------------------------------------------------------------------- //

// Seconds since the first frame was shown.
static double Elapsed(const Player* pPlayer)
{
	LARGE_INTEGER nNow;

	QueryPerformanceCounter(&nNow);
	return (double)(nNow.QuadPart - pPlayer->nStart.QuadPart) / (double)pPlayer->nFreq.QuadPart;
}

// Decodes until frame FrameNum (0 = the first) is in pFrame. At the end of
// the file, the last decoded frame stays.
static void Decode(Smack* pSmack)
{
	Player* pPlayer = pSmack->pPlayer;

	while (pPlayer->nDecoded <= pSmack->FrameNum)
	{
		int nResult = avcodec_receive_frame(pPlayer->pVideo, pPlayer->pFrame);

		if (nResult == 0)
		{
			++pPlayer->nDecoded;
			continue;
		}
		if (nResult != AVERROR(EAGAIN) || pPlayer->bEOF)
			return;                         // no more frames

		if (av_read_frame(pPlayer->pFormat, pPlayer->pPacket) < 0)
		{
			pPlayer->bEOF = 1;
			avcodec_send_packet(pPlayer->pVideo, NULL);
			continue;
		}
		if (pPlayer->pPacket->stream_index == pPlayer->nVideoStream)
			avcodec_send_packet(pPlayer->pVideo, pPlayer->pPacket);
		av_packet_unref(pPlayer->pPacket);
	}
}

// Writes the decoded frame (8-bit palette) into SmackToBuffer's buffer as
// 555 or 565 pixels, each stored line nLineRepeat times.
static void Convert(Smack* pSmack)
{
	Player*         pPlayer = pSmack->pPlayer;
	const AVFrame*  pFrame = pPlayer->pFrame;
	const uint32_t* pPalette;
	unsigned short  aColour[256];
	int             b565, i, y, r, nOut;

	if (!pPlayer->pDest || !pPlayer->nDecoded || !pFrame->data[0] || !pFrame->data[1] ||
	    pFrame->format != AV_PIX_FMT_PAL8)
		return;

	b565 = (pPlayer->nDestFlags & SMACKBUFFERMASK) == SMACKBUFFER565;
	pPalette = (const uint32_t*)pFrame->data[1];  // 0xAARRGGBB
	for (i = 0; i < 256; ++i)
	{
		unsigned int c = pPalette[i];
		unsigned int nR = (c >> 16) & 0xff, nG = (c >> 8) & 0xff, nB = c & 0xff;

		aColour[i] = b565
			? (unsigned short)(((nR >> 3) << 11) | ((nG >> 2) << 5) | (nB >> 3))
			: (unsigned short)(((nR >> 3) << 10) | ((nG >> 3) << 5) | (nB >> 3));
	}

	nOut = 0;
	for (y = 0; y < pFrame->height; ++y)
	{
		const unsigned char* pSrc = pFrame->data[0] + (size_t)y * pFrame->linesize[0];

		for (r = 0; r < pPlayer->nLineRepeat; ++r, ++nOut)
		{
			unsigned short* pDst;
			unsigned int    nRow = pPlayer->nDestTop + (unsigned int)nOut;

			if (pPlayer->nDestHeight && nRow >= pPlayer->nDestHeight)
				return;
			pDst = (unsigned short*)(pPlayer->pDest + (size_t)nRow * pPlayer->nDestPitch) + pPlayer->nDestLeft;
			for (i = 0; i < pFrame->width; ++i)
				pDst[i] = aColour[pSrc[i]];
		}
	}
}

static void FreePlayer(Player* pPlayer)
{
	CloseSound(pPlayer);
	av_frame_free(&pPlayer->pFrame);
	av_packet_free(&pPlayer->pPacket);
	avcodec_free_context(&pPlayer->pVideo);
	avformat_close_input(&pPlayer->pFormat);
	free(pPlayer);
}


// ----------------------------------------------------------------------- //
//  The exports (m13_smackw32.def gives them RAD's decorated names)
// ----------------------------------------------------------------------- //

// The engine gives its Miles digital driver. The sound goes to waveOut
// (see the header), so it is not used.
void __stdcall SmackSoundUseMSS(void* pDigDriver)
{
	(void)pDigDriver;
}

// nFlags: SMACKTRACKS, and SMACKYINTERLACE when the game asks for
// PLAYBACK_YINTERLACE (Shogo never does). The first audio track plays,
// and the file's own Y-interlace flag decides the line doubling.
// nExtraBuf (the engine gives -1) is RAD's count of extra buffers.
Smack* __stdcall SmackOpen(const char* pFilename, unsigned int nFlags, unsigned int nExtraBuf)
{
	Smack*         pSmack;
	Player*        pPlayer;
	AVStream*      pStream;
	const AVCodec* pCodec;
	AVRational     FrameTime;
	int            nRate, nChannels;

	(void)nFlags;
	(void)nExtraBuf;
	av_log_set_level(AV_LOG_QUIET);

	pSmack = (Smack*)calloc(1, sizeof(Smack));
	pPlayer = (Player*)calloc(1, sizeof(Player));
	if (!pSmack || !pPlayer)
		goto fail;
	pSmack->pPlayer = pPlayer;

	if (avformat_open_input(&pPlayer->pFormat, pFilename, NULL, NULL) < 0)
		goto fail;
	pPlayer->nVideoStream = av_find_best_stream(pPlayer->pFormat, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
	if (pPlayer->nVideoStream < 0)
		goto fail;
	pStream = pPlayer->pFormat->streams[pPlayer->nVideoStream];

	pCodec = avcodec_find_decoder(pStream->codecpar->codec_id);
	if (!pCodec || !(pPlayer->pVideo = avcodec_alloc_context3(pCodec)) ||
	    avcodec_parameters_to_context(pPlayer->pVideo, pStream->codecpar) < 0 ||
	    avcodec_open2(pPlayer->pVideo, pCodec, NULL) < 0)
		goto fail;

	pPlayer->pPacket = av_packet_alloc();
	pPlayer->pFrame = av_frame_alloc();
	if (!pPlayer->pPacket || !pPlayer->pFrame)
		goto fail;

	// FFmpeg's Smacker demuxer gives the video stream a time base of one
	// frame (intro.smk: 1/15 s), and a sample aspect ratio of 1:2 when the
	// file has the Y-interlace or Y-double flag.
	FrameTime = pStream->time_base;
	if (FrameTime.num <= 0 || FrameTime.den <= 0)
		FrameTime = av_make_q(1, 15);
	pPlayer->fFrameTime = av_q2d(FrameTime);
	pPlayer->nLineRepeat = (pStream->sample_aspect_ratio.num == 1 && pStream->sample_aspect_ratio.den == 2) ? 2 : 1;

	pSmack->Version = 0x324b4d53;           // "SMK2"
	pSmack->Width = (unsigned int)pStream->codecpar->width;
	pSmack->Height = (unsigned int)pStream->codecpar->height * (unsigned int)pPlayer->nLineRepeat;
	pSmack->Frames = (unsigned int)(pStream->nb_frames > 0 ? pStream->nb_frames : pStream->duration);
	if ((int)pSmack->Frames < 1)
		pSmack->Frames = 1;
	pSmack->MSPerFrame = (unsigned int)(pPlayer->fFrameTime * 1000.0 + 0.5);
	pSmack->FrameNum = 0;

	QueryPerformanceFrequency(&pPlayer->nFreq);
	OpenSound(pPlayer, pFilename, &nRate, &nChannels);
	Decode(pSmack);
	Log("smackw32 (FFmpeg): %s: %ux%u, %u frames, %u ms a frame, sound %s%d Hz %d ch",
	    pFilename, pSmack->Width, pSmack->Height, pSmack->Frames, pSmack->MSPerFrame,
	    nRate ? "" : "none ", nRate, nChannels);
	return pSmack;

fail:
	Log("smackw32 (FFmpeg): %s: cannot open", pFilename ? pFilename : "(null)");
	if (pPlayer)
		FreePlayer(pPlayer);
	free(pSmack);
	return NULL;
}

void __stdcall SmackClose(Smack* pSmack)
{
	if (!pSmack)
		return;
	FreePlayer(pSmack->pPlayer);
	free(pSmack);
}

// Nonzero while it is too early to show frame FrameNum. The first call
// starts the clock and the sound.
unsigned int __stdcall SmackWait(Smack* pSmack)
{
	Player* pPlayer;

	if (!pSmack)
		return 0;
	pPlayer = pSmack->pPlayer;

	if (!pPlayer->bStarted)
	{
		pPlayer->bStarted = 1;
		QueryPerformanceCounter(&pPlayer->nStart);
		StartSound(pPlayer);
		return 0;
	}

	return Elapsed(pPlayer) < (double)pSmack->FrameNum * pPlayer->fFrameTime;
}

// Gives the buffer that SmackDoFrame writes: (nLeft, nTop) in a buffer of
// nPitch bytes a line and nDestHeight lines (0: not limited).
void __stdcall SmackToBuffer(Smack* pSmack, unsigned int nLeft, unsigned int nTop, unsigned int nPitch,
                             unsigned int nDestHeight, void* pBuf, unsigned int nFlags)
{
	Player* pPlayer;

	if (!pSmack)
		return;
	pPlayer = pSmack->pPlayer;
	pPlayer->pDest = (unsigned char*)pBuf;
	pPlayer->nDestLeft = nLeft;
	pPlayer->nDestTop = nTop;
	pPlayer->nDestPitch = nPitch;
	pPlayer->nDestHeight = nDestHeight;
	pPlayer->nDestFlags = nFlags;
}

// Decodes frame FrameNum and writes it into SmackToBuffer's buffer.
unsigned int __stdcall SmackDoFrame(Smack* pSmack)
{
	if (!pSmack)
		return 0;
	Decode(pSmack);
	Convert(pSmack);
	return 0;
}

// The next frame, or the frame that is due now if the game is late (a
// stall, a slow machine). The skipped frames are decoded all the same
// (a Smacker frame depends on the one before it) but not shown. Never
// past Frames - 1, where the engine stops.
void __stdcall SmackNextFrame(Smack* pSmack)
{
	Player*      pPlayer;
	unsigned int nDue;

	if (!pSmack)
		return;
	pPlayer = pSmack->pPlayer;
	pSmack->LastFrameNum = pSmack->FrameNum;
	if (pSmack->FrameNum < pSmack->Frames - 1)
		++pSmack->FrameNum;

	if (pPlayer->bStarted)
	{
		nDue = (unsigned int)(Elapsed(pPlayer) / pPlayer->fFrameTime);
		if (nDue > pSmack->Frames - 1)
			nDue = pSmack->Frames - 1;
		if (nDue > pSmack->FrameNum)
			pSmack->FrameNum = nDue;
	}
}
