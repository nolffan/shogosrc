// M-1 (docs/MODERN.md): the modern build's launchers. Shogo.exe starts the
// game directly, as if Launch had been clicked. ShogoLauncher.exe is the
// launcher. Both are the objects of src/Shogo/Launcher/ with one of the
// two builds of m1_entry.cpp. Both wait for the game that they start.
//
// Included by src/Shogo/Launcher/launcher.cpp in a SHOGOSRC_MODERN block,
// before dib.h (which defines DWORD as "unsigned int").

#ifndef M1_LAUNCH_H
#define M1_LAUNCH_H

// The full path of the program, and its directory with a trailing
// backslash. FALSE if the path is too long.
static inline BOOL M1ProgramPath(char* sPath, int nSize, char** ppName)
{
	DWORD nLen = GetModuleFileName(NULL, sPath, nSize);
	if (nLen == 0 || nLen >= (DWORD)nSize) return(FALSE);
	char* pSlash = strrchr(sPath, '\\');
	if (!pSlash) return(FALSE);
	*ppName = pSlash + 1;
	return(TRUE);
}

// The directory of the program becomes the current directory
static inline BOOL M1SetProgramDir()
{
	char sPath[MAX_PATH];
	char* pName;
	if (!M1ProgramPath(sPath, sizeof(sPath), &pName)) return(FALSE);
	*pName = '\0';
	return(SetCurrentDirectory(sPath));
}

// The file name of the program (ShogoLauncher.exe or Shogo.exe)
static inline BOOL M1ProgramName(char* sName, int nSize)
{
	char sPath[MAX_PATH];
	char* pName;
	if (!M1ProgramPath(sPath, sizeof(sPath), &pName)) return(FALSE);
	if ((int)strlen(pName) >= nSize) return(FALSE);
	strcpy(sName, pName);
	return(TRUE);
}

// Starts Client.exe, from the directory of the program, with the command
// line sCmds (its first word is CLIENT.EXE, as in retail)
static inline BOOL M1StartGame(char* sCmds, STARTUPINFO* pSi, PROCESS_INFORMATION* pPi)
{
	char sExe[MAX_PATH];
	char* pName;
	if (!M1ProgramPath(sExe, sizeof(sExe) - 16, &pName)) return(FALSE);
	strcpy(pName, "Client.exe");

	memset(pSi, 0, sizeof(*pSi));
	pSi->cb = sizeof(*pSi);

	return(CreateProcess(sExe, sCmds, NULL, NULL, FALSE,
		CREATE_DEFAULT_ERROR_MODE | CREATE_NEW_PROCESS_GROUP, NULL, NULL, pSi, pPi));
}

// Waits until the game stops. The wait handles the messages of this
// thread meanwhile. pExitCode, if not NULL, gets the exit code of the
// game.
static inline void M1WaitForGame(PROCESS_INFORMATION* pPi, unsigned long* pExitCode)
{
	CloseHandle(pPi->hThread);

	for (;;)
	{
		DWORD nWait = MsgWaitForMultipleObjects(1, &pPi->hProcess, FALSE, INFINITE, QS_ALLINPUT);
		if (nWait != WAIT_OBJECT_0 + 1) break;	// the game stopped, or the wait failed

		MSG msg;
		BOOL bQuit = FALSE;
		while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			if (msg.message == WM_QUIT)
			{
				PostQuitMessage((int)msg.wParam);
				bQuit = TRUE;
				break;
			}
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		if (bQuit) break;
	}

	if (pExitCode && WaitForSingleObject(pPi->hProcess, 0) == WAIT_OBJECT_0)
	{
		GetExitCodeProcess(pPi->hProcess, pExitCode);
	}
	CloseHandle(pPi->hProcess);
}

#endif
