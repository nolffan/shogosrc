/****************************************************************************
;
;	 MODULE:		LAUNCH (.CPP)
;
;	PURPOSE:		Launch.dll's export, GetLithTechCommandLine, and the
;					launcher settings that it reads from the registry
;
;	COMMENT:		Copyright (c) 1998, Monolith Productions Inc.
;
****************************************************************************/

// Launch.dll 0x100012d0 .. 0x10001a80. The engine calls
// GetLithTechCommandLine to get the command line that the launcher
// (Shogo.exe) would give it. AVP2's launch.cpp (avp2src/src/launch/) has
// the later form of this file.
//
// Blood II's LAUNCH.DLL is a Debug build of the same file. It has the same
// options (also "+DisableFox") and the same order of arguments. Only the
// names are different: blood2.rez, blood2p.rez and the window title.


// Includes...

#include "launch.h"
#include "..\..\lithshared\RegMgr\regmgr.h"


// Globals...

char	g_sCommands[256] = { "" };				// 0x1000f758

BOOL	g_bDisableSound = FALSE;					// 0x1000f858
BOOL	g_bDisableMusic = FALSE;					// 0x1000f85c
BOOL	g_bDisableMovies = FALSE;					// 0x1000f860
BOOL	g_bDisableLightMap = FALSE;					// 0x1000f864
BOOL	g_bDisableDx6Cmds = FALSE;					// 0x1000f868
BOOL	g_bDisableFog = FALSE;					// 0x1000f86c
BOOL	g_bDisableLines = FALSE;					// 0x1000f870
BOOL	g_bDisableModelFB = FALSE;					// 0x1000f874
BOOL	g_bEnableOptSurf = FALSE;					// 0x1000f878
BOOL	g_bEnableTjuncs = FALSE;					// 0x1000f87c
BOOL	g_bEnableTripBuf = FALSE;					// 0x1000f880
BOOL	g_bEnableMipSharp = FALSE;					// 0x1000f884
BOOL	g_bEnablePixDub = FALSE;					// 0x1000f888


// Functions...

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	GetLithTechCommandLine   [0x100012d0]
//
//	PURPOSE:	Fills pArgs (nMaxArgs strings of nMaxArgLen characters)
//				with the engine's command line: argv, then the rez files,
//				then the launcher's options and saved commands. *pnArgs
//				gets the number of arguments.
//
//	RETAIL BUG:	Each argument is copied with strncpy(pArgs[n], s,
//				nMaxArgLen). If s has nMaxArgLen characters or more, the
//				copy has no terminator.
//
//	RETAIL BUG:	The "Disable Fog" option gives "+DisableFox", not
//				"+DisableFog". Thus the engine does not see this option.
//
// ----------------------------------------------------------------------- //

extern "C" __declspec(dllexport) BOOL GetLithTechCommandLine(int argc, char** argv, int* pnArgs, char** pArgs, int nMaxArgs, int nMaxArgLen)
{
	if (pnArgs)
	{
		// Start with the arguments we were given...

		int nArgs = (argc > nMaxArgs) ? nMaxArgs : argc;

		for (int i = 0; i < nArgs; i++)
		{
			strncpy(pArgs[i], argv[i], nMaxArgLen);
		}


		// Make sure the game CD is in a drive...

#ifdef LITHTECH_MODERN
		// M-2 (docs/MODERN.md): no disc check. The archives are in the
		// game directory.
		if (TRUE)
#else
		if (CheckCd(NULL))
#endif
		{
			// Add the rez files...

			FindRezFiles(FindCdRom());

			char* sGameRez  = GetGameRezFile();
			char* sSoundRez = GetSoundRezFile();

			if (sGameRez && strlen(sGameRez) > 0)
			{
				if (nArgs < nMaxArgs)
				{
					strncpy(pArgs[nArgs], "-rez", nMaxArgLen);
					nArgs++;
				}
				if (nArgs < nMaxArgs)
				{
					strncpy(pArgs[nArgs], sGameRez, nMaxArgLen);
					nArgs++;
				}

				if (sSoundRez && strlen(sSoundRez) > 0)
				{
					if (nArgs < nMaxArgs)
					{
						strncpy(pArgs[nArgs], "-rez", nMaxArgLen);
						nArgs++;
					}
					if (nArgs < nMaxArgs)
					{
						strncpy(pArgs[nArgs], sSoundRez, nMaxArgLen);
						nArgs++;
					}
				}

				if (nArgs < nMaxArgs)
				{
					strncpy(pArgs[nArgs], "-rez", nMaxArgLen);
					nArgs++;
				}
				if (nArgs < nMaxArgs)
				{
					strncpy(pArgs[nArgs], "custom", nMaxArgLen);
					nArgs++;
				}

				if (nArgs < nMaxArgs)
				{
					strncpy(pArgs[nArgs], "-rez", nMaxArgLen);
					nArgs++;
				}
				if (nArgs < nMaxArgs)
				{
					strncpy(pArgs[nArgs], "shogop.rez", nMaxArgLen);
					nArgs++;
				}


				// Single player, in a window with the game's title...

				if (nArgs < nMaxArgs)
				{
					strncpy(pArgs[nArgs], "-multiplayer", nMaxArgLen);
					nArgs++;
				}
				if (nArgs < nMaxArgs)
				{
					strncpy(pArgs[nArgs], "0", nMaxArgLen);
					nArgs++;
				}

				if (nArgs < nMaxArgs)
				{
					strncpy(pArgs[nArgs], "-windowtitle", nMaxArgLen);
					nArgs++;
				}
				if (nArgs < nMaxArgs)
				{
					strncpy(pArgs[nArgs], "Shogo", nMaxArgLen);
					nArgs++;
				}


				// Add the launcher's options and saved commands...

				if (ReadSettings())
				{
					if (g_bDisableMusic)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+DisableMusic", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bDisableSound)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+DisableSound", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bDisableMovies)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+DisableMovies", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bDisableLightMap)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+DisableLightMap", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bDisableModelFB)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+DisableModelFB", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bDisableDx6Cmds)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+DisableDx6Cmds", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bDisableFog)
					{
						if (nArgs < nMaxArgs)
						{
#ifdef LITHTECH_MODERN
							strncpy(pArgs[nArgs], "+DisableFog", nMaxArgLen);	// M-B22
#else
							strncpy(pArgs[nArgs], "+DisableFox", nMaxArgLen);
#endif
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bDisableLines)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+DisableLines", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bEnableOptSurf)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+EnableOptSurf", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bEnableTripBuf)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+EnableTripBuf", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bEnableTjuncs)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+EnableTjuncs", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bEnableMipSharp)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+EnableMipSharp", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}

					if (g_bEnablePixDub)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "+EnablePixDub", nMaxArgLen);
							nArgs++;
						}
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], "1", nMaxArgLen);
							nArgs++;
						}
					}


					// The saved commands, one argument for each word...

					char seps[] = " \t\n";
					char* token = NULL;

					token = strtok(g_sCommands, seps);

					while (token)
					{
						if (nArgs < nMaxArgs)
						{
							strncpy(pArgs[nArgs], token, nMaxArgLen);
							nArgs++;
						}

						token = strtok(NULL, seps);
					}
				}


#ifdef LITHTECH_MODERN
				// M-B22: strncpy writes no terminator when an argument
				// has nMaxArgLen characters or more.
				for (int j = 0; j < nArgs; j++)
				{
					pArgs[j][nMaxArgLen - 1] = '\0';
				}


#endif
				// All done...

				*pnArgs = nArgs;

				return(TRUE);
			}
		}
	}

	return(FALSE);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	ReadSettings   [0x10001850]
//
//	PURPOSE:	Reads the launcher's options, and its saved commands if
//				the launcher saved them, from the registry
//
// ----------------------------------------------------------------------- //

BOOL ReadSettings()
{
	CRegMgr regMgr;

	if (!regMgr.Init("Monolith Productions", "Shogo", "1.0", NULL, HKEY_LOCAL_MACHINE, NULL))
	{
		return(FALSE);
	}

	UINT32 dwSize = 254;
	char sBuf[256];
	sBuf[0] = '\0';

	if (regMgr.Get("Save Commands", (DWORD)0))
	{
		regMgr.Get("Commands", sBuf, dwSize, NULL);
		strcpy(g_sCommands, sBuf);
	}

	g_bDisableSound     = regMgr.Get("Disable Sound", (DWORD)0);
	g_bDisableMusic     = regMgr.Get("Disable Music", (DWORD)0);
	g_bDisableMovies    = regMgr.Get("Disable Movies", (DWORD)0);
	g_bDisableLightMap  = regMgr.Get("Disable LightMap", (DWORD)0);
	g_bDisableDx6Cmds   = regMgr.Get("Disable Dx6Cmds", (DWORD)0);
	g_bDisableFog       = regMgr.Get("Disable Fog", (DWORD)0);
	g_bDisableLines     = regMgr.Get("Disable Lines", (DWORD)0);
	g_bDisableModelFB   = regMgr.Get("Disable ModelFB", (DWORD)0);
	g_bEnableOptSurf    = regMgr.Get("Enable OptSurf", (DWORD)0);
	g_bEnableTripBuf    = regMgr.Get("Enable TripBuf", (DWORD)0);
	g_bEnableTjuncs     = regMgr.Get("Enable Tjuncs", (DWORD)0);
	g_bEnableMipSharp   = regMgr.Get("Enable MipSharp", (DWORD)0);
	g_bEnablePixDub     = regMgr.Get("Enable PixDub", (DWORD)0);

	return(TRUE);
}
