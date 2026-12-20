//------------------------------------------------------------------
//
//	FILE	  : musicdriver.cpp
//
//	PURPOSE	  : Loads the music DLL (cdaudio.dll, ima.dll) and
//              connects it to the SMusicMgr of the client manager.
//
//	NOTE	  : Client.exe 0x43bd70..0x43be9a (3 functions). The names
//              are from the LithTech 3.x engine
//              (kernel/src/sys/win/musicdriver.cpp), which has the
//              same code without the asserts.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "console.h"
#include "../ima/musicmgr.h"


// The return codes of music_InitDriver (3.x musicdriver.h).
#define MUSICDRIVER_OK					0
#define MUSICDRIVER_CANTLOADLIBRARY		1
#define MUSICDRIVER_INVALIDDLL			2
#define MUSICDRIVER_INVALIDOPTIONS		3

typedef void (*MusicDLLSetupFn)(SMusicMgr *pMusicMgr);


// Globals....
static HINSTANCE	g_hMusicDLL = 0;			// Client 0x48bed8
static SMusicMgr	*g_pMusicMgr = DNULL;		// Client 0x48bedc


void music_TermDriver();


// Client 0x43bd70: the SMusicMgr::ConsolePrint of the engine.
void music_ConsolePrint(char *pMsg, ...)
{
	va_list		marker;
	char		str[500];

	va_start(marker, pMsg);
	vsprintf(str, pMsg, marker);
	va_end(marker);

	con_PrintString(CONRGB(100,255,100), 0, str);
}


// Client 0x43bdb0.
int music_InitDriver(char *pMusicDLLName, SMusicMgr *pMusicMgr)
{
	MusicDLLSetupFn pSetupFn;

	if (!pMusicMgr || !pMusicDLLName)
		return MUSICDRIVER_INVALIDOPTIONS;

	music_TermDriver();
	pMusicMgr->m_bValid = 0;

	g_hMusicDLL = LoadLibrary(pMusicDLLName);
	if (!g_hMusicDLL)
	{
		DWORD error;
		error = GetLastError();
		return MUSICDRIVER_CANTLOADLIBRARY;
	}

	// Have the driver setup all the function pointers.
	pSetupFn = (MusicDLLSetupFn)GetProcAddress(g_hMusicDLL, "MusicDLLSetup");
	if (!pSetupFn)
	{
		FreeLibrary(g_hMusicDLL);
		g_hMusicDLL = DNULL;
		return MUSICDRIVER_INVALIDDLL;
	}

	pSetupFn(pMusicMgr);
	pMusicMgr->ConsolePrint = music_ConsolePrint;

	if (!pMusicMgr->Init(pMusicMgr))
	{
		FreeLibrary(g_hMusicDLL);
		g_hMusicDLL = DNULL;
		return MUSICDRIVER_INVALIDOPTIONS;
	}

	g_pMusicMgr = pMusicMgr;
	return MUSICDRIVER_OK;
}


// Client 0x43be60.
void music_TermDriver()
{
	if (g_pMusicMgr)
	{
		g_pMusicMgr->Term();
		g_pMusicMgr->m_bValid = 0;
		g_pMusicMgr = DNULL;
	}

	if (g_hMusicDLL)
	{
		FreeLibrary(g_hMusicDLL);
		g_hMusicDLL = DNULL;
	}
}
