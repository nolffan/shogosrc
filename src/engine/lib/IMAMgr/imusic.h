// ----------------------------------------------------------------------- //
//
// MODULE  : IMUSIC.H
//
// PURPOSE : The parts of the Microsoft Interactive Music Architecture
//           (IMA 2.5: IMUSIC25.DLL, MSYNTH25.DLL, IMRT25.DLL) that
//           ima.dll uses
//
// NOTES   : We do not have the SDK headers. The declarations come from
//           the import names and from the calls in the retail code: each
//           interface method is at the vtable slot that the code calls.
//           The names of the methods are descriptive, not the SDK names.
//           SlotNN is a method that ima.dll does not call.
//
// ----------------------------------------------------------------------- //

#ifndef __IMUSIC_H__
#define __IMUSIC_H__


// Includes...

#include <windows.h>
#include <objbase.h>


// The interface identifiers that ima.dll uses (imaguids.h).

extern "C" const GUID IID_IMA_43;		// from the real-time object, to the engine
extern "C" const GUID IID_IMA_44;		// from the real-time object, released at once
extern "C" const GUID IID_IMA_45;		// the notification sink (IAANotifySink)


// Placeholders for the methods that ima.dll does not call.

#define AA_SLOT(n)	virtual HRESULT STDMETHODCALLTYPE Slot##n() = 0;


// The interfaces...

class IAAClock : public IUnknown
{
public:
};

class IAALoader : public IUnknown
{
public:
	AA_SLOT(03) AA_SLOT(04) AA_SLOT(05) AA_SLOT(06) AA_SLOT(07) AA_SLOT(08)
	AA_SLOT(09) AA_SLOT(10) AA_SLOT(11) AA_SLOT(12)
	virtual HRESULT STDMETHODCALLTYPE SetSearchDirectory(char *szDir, DWORD dwFlags) = 0;	// 13
};

class IAARealTime : public IUnknown
{
public:
	AA_SLOT(03) AA_SLOT(04) AA_SLOT(05) AA_SLOT(06) AA_SLOT(07) AA_SLOT(08)
	AA_SLOT(09) AA_SLOT(10) AA_SLOT(11) AA_SLOT(12) AA_SLOT(13) AA_SLOT(14)
	AA_SLOT(15) AA_SLOT(16) AA_SLOT(17)
	virtual HRESULT STDMETHODCALLTYPE SetClock(IAAClock *pClock) = 0;					// 18
};

class IAANotifySink;

class IAAEngine : public IUnknown
{
public:
	AA_SLOT(03) AA_SLOT(04) AA_SLOT(05) AA_SLOT(06) AA_SLOT(07) AA_SLOT(08)
	AA_SLOT(09) AA_SLOT(10) AA_SLOT(11) AA_SLOT(12) AA_SLOT(13) AA_SLOT(14)
	AA_SLOT(15) AA_SLOT(16) AA_SLOT(17) AA_SLOT(18) AA_SLOT(19) AA_SLOT(20)
	AA_SLOT(21) AA_SLOT(22)
	virtual IAALoader* STDMETHODCALLTYPE GetLoader() = 0;								// 23
	AA_SLOT(24) AA_SLOT(25) AA_SLOT(26) AA_SLOT(27) AA_SLOT(28) AA_SLOT(29)
	AA_SLOT(30) AA_SLOT(31)
	virtual WORD STDMETHODCALLTYPE GetMasterVolume() = 0;								// 32
	AA_SLOT(33) AA_SLOT(34) AA_SLOT(35) AA_SLOT(36) AA_SLOT(37) AA_SLOT(38)
	AA_SLOT(39) AA_SLOT(40) AA_SLOT(41) AA_SLOT(42) AA_SLOT(43)
	virtual HRESULT STDMETHODCALLTYPE SetRealTimePart(IUnknown *pPart) = 0;			// 44: IID_IMA_43 of IAARealTime
	virtual HRESULT STDMETHODCALLTYPE SetLoader(IAALoader *pLoader) = 0;				// 45
	AA_SLOT(46)
	virtual HRESULT STDMETHODCALLTYPE SetNotifySink(IAANotifySink *pSink) = 0;		// 47
	AA_SLOT(48)
	virtual HRESULT STDMETHODCALLTYPE SetRealTime(IAARealTime *pRealTime) = 0;		// 49
	AA_SLOT(50)
	virtual HRESULT STDMETHODCALLTYPE SetMasterVolume(WORD wVolume) = 0;				// 51
	AA_SLOT(52) AA_SLOT(53)
	virtual HRESULT STDMETHODCALLTYPE Stop(DWORD dwFlags) = 0;						// 54
};

class IAAPersonality : public IUnknown
{
public:
	AA_SLOT(03) AA_SLOT(04) AA_SLOT(05) AA_SLOT(06) AA_SLOT(07) AA_SLOT(08)
	AA_SLOT(09)
	virtual HRESULT STDMETHODCALLTYPE Load(DWORD dwFlags) = 0;						// 10
	AA_SLOT(11) AA_SLOT(12) AA_SLOT(13) AA_SLOT(14) AA_SLOT(15) AA_SLOT(16)
	AA_SLOT(17) AA_SLOT(18) AA_SLOT(19)
	virtual HRESULT STDMETHODCALLTYPE Unload() = 0;									// 20
};

class IAAMotif : public IUnknown
{
public:
	AA_SLOT(03) AA_SLOT(04) AA_SLOT(05) AA_SLOT(06) AA_SLOT(07)
	virtual char* STDMETHODCALLTYPE GetName() = 0;									// 8
	AA_SLOT(09)
	virtual HRESULT STDMETHODCALLTYPE Play(DWORD dwFlags, DWORD dwTime) = 0;			// 10
	AA_SLOT(11) AA_SLOT(12) AA_SLOT(13)
	virtual HRESULT STDMETHODCALLTYPE Stop(DWORD dwFlags) = 0;						// 14
};

class IAAStyle : public IUnknown
{
public:
	AA_SLOT(03) AA_SLOT(04) AA_SLOT(05) AA_SLOT(06) AA_SLOT(07) AA_SLOT(08)
	virtual IAAMotif* STDMETHODCALLTYPE FindMotif(char *szName) = 0;					// 9
	AA_SLOT(10) AA_SLOT(11) AA_SLOT(12) AA_SLOT(13) AA_SLOT(14) AA_SLOT(15)
	AA_SLOT(16) AA_SLOT(17) AA_SLOT(18)
	virtual IAAPersonality* STDMETHODCALLTYPE GetFirstPersonality() = 0;				// 19
	AA_SLOT(20) AA_SLOT(21) AA_SLOT(22) AA_SLOT(23)
	virtual IAAPersonality* STDMETHODCALLTYPE GetNextPersonality(IAAPersonality *pPrev) = 0;	// 24
};

class IAASection : public IUnknown
{
public:
	AA_SLOT(03) AA_SLOT(04) AA_SLOT(05) AA_SLOT(06) AA_SLOT(07) AA_SLOT(08)
	AA_SLOT(09) AA_SLOT(10) AA_SLOT(11)
	virtual IAAStyle* STDMETHODCALLTYPE GetStyle() = 0;								// 12
	AA_SLOT(13) AA_SLOT(14)
	virtual short STDMETHODCALLTYPE IsPlaying() = 0;									// 15
	AA_SLOT(16)
	virtual HRESULT STDMETHODCALLTYPE Play(DWORD dwFlags, DWORD dwTime) = 0;			// 17
	AA_SLOT(18) AA_SLOT(19) AA_SLOT(20) AA_SLOT(21) AA_SLOT(22) AA_SLOT(23)
	AA_SLOT(24) AA_SLOT(25) AA_SLOT(26) AA_SLOT(27) AA_SLOT(28)
	virtual HRESULT STDMETHODCALLTYPE Stop(DWORD dwFlags) = 0;						// 29
};

// The synthesizer that SynthesizerSimpleInit makes (its DLS collections).
class IAASynth : public IUnknown
{
public:
	AA_SLOT(03) AA_SLOT(04) AA_SLOT(05) AA_SLOT(06) AA_SLOT(07) AA_SLOT(08)
	AA_SLOT(09) AA_SLOT(10) AA_SLOT(11) AA_SLOT(12) AA_SLOT(13) AA_SLOT(14)
	AA_SLOT(15) AA_SLOT(16) AA_SLOT(17)
	virtual HRESULT STDMETHODCALLTYPE LoadInstruments(char *szFile, DWORD *phInstruments) = 0;	// 18
	virtual HRESULT STDMETHODCALLTYPE UnloadInstruments(DWORD hInstruments) = 0;		// 19
};

// The notifications of the engine. The arguments are DWORDs where ima.dll
// does not use them.
class IAANotifySink : public IUnknown
{
public:
	virtual HRESULT STDMETHODCALLTYPE OnNotify03(DWORD a, DWORD b, DWORD c) = 0;		// 3
	virtual HRESULT STDMETHODCALLTYPE OnNotify04(DWORD a, DWORD b, DWORD c) = 0;		// 4
	virtual HRESULT STDMETHODCALLTYPE OnNotify05(DWORD a, DWORD b, DWORD c) = 0;		// 5
	virtual HRESULT STDMETHODCALLTYPE OnMotifEnd(DWORD a, IAAMotif *pMotif, DWORD c) = 0;	// 6
	virtual HRESULT STDMETHODCALLTYPE OnNotify07(DWORD a, DWORD b, DWORD c) = 0;		// 7
	virtual HRESULT STDMETHODCALLTYPE OnNotify08(DWORD a) = 0;						// 8
	virtual HRESULT STDMETHODCALLTYPE OnSectionEnd(DWORD a, IAASection *pSection, DWORD c) = 0;	// 9
	virtual HRESULT STDMETHODCALLTYPE OnNotify10(DWORD a, DWORD b, DWORD c, DWORD d) = 0;	// 10
	virtual HRESULT STDMETHODCALLTYPE OnNotify11(DWORD a, DWORD b, DWORD c) = 0;		// 11
	virtual HRESULT STDMETHODCALLTYPE OnSectionStart(DWORD a, IAASection *pSection, DWORD c) = 0;	// 12
	virtual HRESULT STDMETHODCALLTYPE OnNotify13(DWORD a, DWORD b, DWORD c, DWORD d) = 0;	// 13
	virtual HRESULT STDMETHODCALLTYPE OnNotify14(DWORD a, DWORD b, DWORD c) = 0;		// 14
	virtual HRESULT STDMETHODCALLTYPE OnNotify15(DWORD a, DWORD b, DWORD c) = 0;		// 15
	virtual HRESULT STDMETHODCALLTYPE OnNotify16(DWORD a, DWORD b) = 0;				// 16
	virtual HRESULT STDMETHODCALLTYPE OnNotify17(DWORD a) = 0;						// 17
};


// The functions of the DLLs...

// IMUSIC25.DLL exports its functions by their decorated names
// (_LoadStyleFile@12). The import library (libs/imusic25.def, made with
// LIB /DEF) gives them a second underscore. Thus the names here start
// with an underscore.
extern "C" __declspec(dllimport) HRESULT __stdcall _AllocAAEngine2(IAAEngine **ppEngine, DWORD dwFlags);
extern "C" __declspec(dllimport) HRESULT __stdcall _LoadStyleFile(IAAEngine *pEngine, char *szFile, IAAStyle **ppStyle);
extern "C" __declspec(dllimport) HRESULT __stdcall _LoadSectionFile(IAAEngine *pEngine, char *szFile, IAASection **ppSection);

// MSYNTH25.DLL exports its function by the plain name, and the import
// library (libs/msynth25.def) has the symbol __imp__SynthesizerSimpleInit
// without the size of the arguments. A __stdcall dllimport declaration
// asks for __imp__SynthesizerSimpleInit@12. Thus we call the function
// through its import address: a function pointer with the name of the
// import symbol.
typedef HRESULT (__stdcall *SynthesizerSimpleInitFn)(IAAEngine *pEngine, IAASynth **ppSynth, HWND hWnd);
extern "C" SynthesizerSimpleInitFn _imp__SynthesizerSimpleInit;
#define SynthesizerSimpleInit	_imp__SynthesizerSimpleInit

// IMRT25.DLL (found with GetProcAddress)
typedef HRESULT (__stdcall *AllocAARealTimeFn)(IAARealTime **ppRealTime);
typedef HRESULT (__stdcall *AllocAAClockFn)(IAAClock **ppClock);
typedef HRESULT (__stdcall *AllocAAMIDIOutFn)(IUnknown **ppMIDIOut);


#endif // __IMUSIC_H__
