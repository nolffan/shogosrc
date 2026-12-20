//------------------------------------------------------------------
//
//	FILE	  : clientglob.h
//
//	PURPOSE	  : ClientGlob: the globals of the client program
//              (client.cpp, Client.exe only). dsys_interface.cpp,
//              clientde_impl.cpp, console.cpp and others read them.
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (kernel/src/sys/win/dsys_interface.h, ClientGlob). The
//              layout is from the retail code (the proof is at each
//              field). 0x924 bytes: RunClientApp clears 0x249 dwords at
//              Client 0x489d20 (Client 0x4031b9).
//
//------------------------------------------------------------------

#ifndef __CLIENTGLOB_H__
#define __CLIENTGLOB_H__


	#include "bdefs.h"
	#include <setjmp.h>


	class CClientMgr;


	// The size of the key buffers (Client 0x40399b: `cmpw $0x64`).
	#define MAX_KEYBUFFER	100


	struct ClientGlob
	{
		BOOL			m_bProcessWindowMessages;	// +0x000 (Client 0x403395 RunClientApp, 0x4036a0 MainWndProc)
		jmp_buf			m_MemoryJmp;			// +0x004 (Client 0x4031fe _setjmp3)
		HWND			m_hMainWnd;				// +0x044 (Client 0x403382)
		HINSTANCE		m_hInstance;			// +0x048 (Client 0x40327c)
		char			*m_WndClassName;		// +0x04c "LithTech" (Client 0x40327f)
		char			*m_WndCaption;			// +0x050 (Client 0x4032a5)
		// The 3.x engine has the global g_pClientMgr here (Client
		// 0x403287: CreateClientMgr).
		CClientMgr		*m_pClientMgr;			// +0x054
		BOOL			m_bInitializingRenderer;	// +0x058 not used here
		BOOL			m_bBreakOnError;		// +0x05c "breakonerror" (Client 0x4032cb; dsi_OnReturnError)
		BOOL			m_bClientActive;		// +0x060 (Client 0x40328a, 0x4037ab)
		BOOL			m_bLostFocus;			// +0x064 (Client 0x4037a1, 0x40342e)
		BOOL			m_bAppClosing;			// +0x068 SC_CLOSE (Client 0x403a60)
		BOOL			m_bDialogUp;			// +0x06c (Client 0x403708)
		BOOL			m_bRendererShutdown;	// +0x070 (Client 0x403728)
		BOOL			m_bHost;				// +0x074 "host" (Client 0x403563)
		char			*m_pGameResources;		// +0x078 not used here
		char			*m_pWorldName;			// +0x07c "world" (Client 0x403577)
		char			m_CachePath[500];		// +0x080 not used here
		DDWORD			m_KeyDowns[MAX_KEYBUFFER];		// +0x274 (Client 0x4039bc)
		DDWORD			m_KeyUps[MAX_KEYBUFFER];		// +0x404 (Client 0x403bcc)
		DDWORD			m_KeyDownReps[MAX_KEYBUFFER];	// +0x594 (Client 0x4039cf)
		D_WORD			m_nKeyDowns;			// +0x724 (Client 0x4039d6)
		D_WORD			m_nKeyUps;				// +0x726 (Client 0x403bd3)
		BOOL			m_bIsConsoleUp;			// +0x728 (Client 0x4038e9)
		BOOL			m_bInputEnabled;		// +0x72c (Client 0x403237, 0x4035e2)
		char			m_ExitMessage[500];		// +0x730 (Client 0x4034b1)
	};

	typedef char __check_ClientGlob[(sizeof(ClientGlob) == 0x924) ? 1 : -1];


	// Client 0x489d20. client.cpp defines it.
	extern ClientGlob g_ClientGlob;

	// timeGetTime() at the start of WinMain (the 3.x name). Client
	// 0x48a644 (after g_ClientGlob).
	extern DDWORD g_EngineStartMS;


	// Other files give these fields their own extern names now (names
	// ours: dsys_interface.cpp, clientde_impl.cpp, console.cpp,
	// _linkstubs.cpp). At integration, remove those externs, define
	// CLIENTGLOB_COMPAT_NAMES and include this header: these macros give
	// the same names.
	#ifdef CLIENTGLOB_COMPAT_NAMES
		#define g_bProcessWindowMessages	(g_ClientGlob.m_bProcessWindowMessages)
		#define g_MemoryJmp					(g_ClientGlob.m_MemoryJmp)
		#define g_hMainWnd					(g_ClientGlob.m_hMainWnd)
		#define g_hInstance					(g_ClientGlob.m_hInstance)
		#define g_pWndCaption				(g_ClientGlob.m_WndCaption)
		#define g_pClientMgrWin				(g_ClientGlob.m_pClientMgr)
		#define g_bBreakOnError				(g_ClientGlob.m_bBreakOnError)
		#define g_bClientActive				(g_ClientGlob.m_bClientActive)
		#define g_bRendererShutdown			(g_ClientGlob.m_bRendererShutdown)
		#define g_KeyDowns					(g_ClientGlob.m_KeyDowns)
		#define g_KeyUps					(g_ClientGlob.m_KeyUps)
		#define g_KeyDownReps				(g_ClientGlob.m_KeyDownReps)
		#define g_nKeyDowns					(g_ClientGlob.m_nKeyDowns)
		#define g_nKeyUps					(g_ClientGlob.m_nKeyUps)
		#define g_bIsConsoleUp				(g_ClientGlob.m_bIsConsoleUp)
		#define g_bInputEnabled				(g_ClientGlob.m_bInputEnabled)
		#define g_ExitMessage				(g_ClientGlob.m_ExitMessage)
	#endif


#endif  // __CLIENTGLOB_H__
