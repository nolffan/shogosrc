// *********************************************************************** //
//
//	MODULE:		DLGSOUND (.CPP)
//
//	PURPOSE:	3D sound provider setup.  Enumerating the Miles 3D
//				providers is slow and noisy, so it happens once, behind a
//				warning, and the result is cached in a linked list that
//				feeds the 3DSOUND dialog.
//
// *********************************************************************** //

// Shogo.exe 0x407b30 .. 0x408590. The file starts at 0x407b30, not at
// 0x407b70: the four small functions at 0x407b30 .. 0x407b6f are the static
// initialiser and destructor of g_SoundProviders (0x436e08).


// Includes...

#include "stdafx.h"
#include "mmsystem.h"
#include "mbstring.h"
#include "dlgsound.h"


// The Miles Sound System entry points we use (mss32.dll). We have no
// mss.h. The imports are the decorated __stdcall names (_AIL_startup@0
// and so on)...

extern "C"
{
	void	__declspec(dllimport) __stdcall AIL_startup(void);
	void	__declspec(dllimport) __stdcall AIL_shutdown(void);
	void	__declspec(dllimport) __stdcall AIL_set_preference(unsigned int number, int value);
	int		__declspec(dllimport) __stdcall AIL_waveOutOpen(void** drvr, void* lphWaveOut, int nDeviceIndex, void* pFormat);
	void	__declspec(dllimport) __stdcall AIL_waveOutClose(void* drvr);
	int		__declspec(dllimport) __stdcall AIL_enumerate_3D_providers(int* pNext, int* pDest, char** ppName);
	int		__declspec(dllimport) __stdcall AIL_open_3D_provider(int nProvider);
	void	__declspec(dllimport) __stdcall AIL_close_3D_provider(int nProvider);
	void	__declspec(dllimport) __stdcall AIL_3D_provider_attribute(int nProvider, const char* sName, void* pValue);
}


// Defined in other files (to headers at integration)...

class CRegMgr
{
public:
	BOOL	Set(const char* sKey, const char* sValue);			// 0x416390
	BOOL	Set(const char* sKey, DWORD nValue);				// 0x4163f0
	char*	Get(const char* sKey, char* sBuf, UINT& nBufSize, const char* sDef = NULL);	// 0x416430
	DWORD	Get(const char* sKey, DWORD nDef = 0);				// 0x4164d0
};

extern	CRegMgr*	g_pRegMgr;										// 0x436d8c
int		ErrorMsg(HWND hWnd, int nStringID, UINT nType);			// 0x406140


// Globals...

int				g_n3DSamples = 16;			// 0x42dbcc
int				g_n2DSamples = 32;			// 0x42dbd0
int				g_nSoundReverb = 60;		// 0x42dbd4

CSoundProviders	g_SoundProviders;							// 0x436e08
SOUNDPROVIDER*	g_pSoundProviders = NULL;					// 0x436e0c
int				g_nSoundProvider = 0;						// 0x436e10
char			g_sSoundProviderName[261] = { "" };			// 0x436e18
BOOL			g_bSoundSet = FALSE;						// 0x436f20

// (The zero initialisers are necessary. VC5 puts the variables without an
// initialiser first in .bss and the variables with one after them. Only
// this form gives the retail .bss order above.)


// Prototypes...

int		EnumSoundProviders();
BOOL	CALLBACK Sound3DDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
void	Load3DSoundSettings(CRegMgr* pRegMgr);
void	Save3DSoundSettings(CRegMgr* pRegMgr);
void	Init3DSoundDlg(HWND hWnd);
void	Save3DSoundDlg(HWND hWnd);


// *********************************************************************** //
//
//	ROUTINE:	Do3DSoundSetup (0x407b70)
//
//	PURPOSE:	Enumerates the providers (once) and runs the 3DSOUND dialog
//
// *********************************************************************** //

int Do3DSoundSetup(HINSTANCE hInst, HWND hWnd, int bWarnIfNone)
{
	if (!hInst) return(0);

	int nCount = EnumSoundProviders();
	if (nCount < 0) return(0);

	if (nCount == 0)
	{
		if (bWarnIfNone)
		{
			ErrorMsg(hWnd, 65, MB_ICONINFORMATION);
		}

		return(0);
	}

	Load3DSoundSettings(g_pRegMgr);

	if (!DialogBoxParam(hInst, "3DSOUND", hWnd, (DLGPROC)Sound3DDlgProc, 0))
	{
		return(0);
	}

	Save3DSoundSettings(g_pRegMgr);

	g_bSoundSet = 1;

	return(1);
}


// *********************************************************************** //
//
//	ROUTINE:	EnumSoundProviders (0x407c00)
//
//	PURPOSE:	Number of providers found, or -1 if the user backed out of
//				the "this may take a minute" warning
//
// *********************************************************************** //

int EnumSoundProviders()
{
	if (g_pRegMgr)
	{
		if (!g_pRegMgr->Get("Sound Enum Warning", 0))
		{
			if (ErrorMsg(NULL, 67, MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
			{
				return(-1);
			}
		}

		g_pRegMgr->Set("Sound Enum Warning", 1);
	}

	if (!g_SoundProviders.Enumerate(&g_pSoundProviders, TRUE))
	{
		g_pSoundProviders = NULL;
		return(0);
	}

	if (!g_pSoundProviders) return(0);

	int nCount = 0;
	SOUNDPROVIDER* pProvider = g_pSoundProviders;
	do
	{
		pProvider = pProvider->pNext;
		nCount++;
	}
	while (pProvider);

	return(nCount);
}


// *********************************************************************** //
//
//	ROUTINE:	Sound3DDlgProc (0x407c80)
//
// *********************************************************************** //

BOOL CALLBACK Sound3DDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
		case WM_INITDIALOG:
		{
			Init3DSoundDlg(hWnd);
			return(TRUE);
		}

		case WM_COMMAND:
		{
			if (wParam == 1)
			{
				Save3DSoundDlg(hWnd);
				EndDialog(hWnd, 1);
				return(TRUE);
			}
			else if (wParam == 2)
			{
				EndDialog(hWnd, 0);
				return(TRUE);
			}

			return(TRUE);
		}
	}

	return(FALSE);
}


// *********************************************************************** //
//
//	ROUTINE:	Load3DSoundSettings (0x407cf0)
//
// *********************************************************************** //

void Load3DSoundSettings(CRegMgr* pRegMgr)
{
	if (!pRegMgr) return;

	g_nSoundProvider = pRegMgr->Get("Sound Provider", g_nSoundProvider);

	UINT dwSize = 261;
	pRegMgr->Get("Sound Provider Name", g_sSoundProviderName, dwSize, g_sSoundProviderName);

	g_n3DSamples   = pRegMgr->Get("Sound 3D Samples", g_n3DSamples);
	g_n2DSamples   = pRegMgr->Get("Sound 2D Samples", g_n2DSamples);
	g_nSoundReverb = pRegMgr->Get("Sound Reverb", g_nSoundReverb);
}


// *********************************************************************** //
//
//	ROUTINE:	LoadSoundSettings (0x407d80)
//
// *********************************************************************** //

void LoadSoundSettings(CRegMgr* pRegMgr)
{
	Load3DSoundSettings(pRegMgr);
}


// *********************************************************************** //
//
//	ROUTINE:	Save3DSoundSettings (0x407d90)
//
// *********************************************************************** //

void Save3DSoundSettings(CRegMgr* pRegMgr)
{
	if (!pRegMgr) return;

	pRegMgr->Set("Sound Provider", g_nSoundProvider);
	pRegMgr->Set("Sound Provider Name", g_sSoundProviderName);
	pRegMgr->Set("Sound 3D Samples", g_n3DSamples);
	pRegMgr->Set("Sound 2D Samples", g_n2DSamples);
	pRegMgr->Set("Sound Reverb", g_nSoundReverb);
}


// *********************************************************************** //
//
//	ROUTINE:	Init3DSoundDlg (0x407e00)
//
//	PURPOSE:	Fills the provider list and the sample/reverb controls
//
// *********************************************************************** //

void Init3DSoundDlg(HWND hWnd)
{
	if (!hWnd) return;

	HWND hList = GetDlgItem(hWnd, 1075);

	if (hList)
	{
		CString csNone;
		csNone.LoadString(66);

		int nIndex = SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)(const char*)csNone);
		if (nIndex != LB_ERR)
		{
			SendMessage(hList, LB_SETITEMDATA, nIndex, 0);
		}
	}

	int nSel = 0;

	if (hList)
	{
		SOUNDPROVIDER* pProvider = g_pSoundProviders;
		while (pProvider)
		{
			int nIndex = SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)pProvider->sName);
			if (nIndex != LB_ERR)
			{
				SendMessage(hList, LB_SETITEMDATA, nIndex, pProvider->nType);
			}

			if (stricmp(pProvider->sName, g_sSoundProviderName) == 0)
			{
				nSel = nIndex;
			}

			pProvider = pProvider->pNext;
		}
	}

	SendMessage(hList, LB_SETCURSEL, nSel, 0);

	SetDlgItemInt(hWnd, 1076, g_n3DSamples, FALSE);
	SetDlgItemInt(hWnd, 1077, g_n2DSamples, FALSE);

	CheckDlgButton(hWnd, 1078, g_nSoundReverb == 0);
	CheckDlgButton(hWnd, 1079, g_nSoundReverb == 30);
	CheckDlgButton(hWnd, 1080, g_nSoundReverb == 60);
	CheckDlgButton(hWnd, 1081, g_nSoundReverb == 100);
	CheckDlgButton(hWnd, 1082, g_nSoundReverb == 125);
	CheckDlgButton(hWnd, 1083, g_nSoundReverb == 150);
}


// *********************************************************************** //
//
//	ROUTINE:	Save3DSoundDlg (0x407fd0)
//
// *********************************************************************** //

void Save3DSoundDlg(HWND hWnd)
{
	if (!hWnd) return;

	HWND hList = GetDlgItem(hWnd, 1075);
	if (hList)
	{
		int nIndex = SendMessage(hList, LB_GETCURSEL, 0, 0);
		if (nIndex != LB_ERR)
		{
			int nData = SendMessage(hList, LB_GETITEMDATA, nIndex, 0);
			if (nData != LB_ERR)
			{
				g_nSoundProvider = nData;
			}

			char sName[261];
			if (SendMessage(hList, LB_GETTEXT, nIndex, (LPARAM)sName) != LB_ERR)
			{
				_mbscpy((unsigned char*)g_sSoundProviderName, (unsigned char*)sName);
			}
		}
	}

	g_n3DSamples = GetDlgItemInt(hWnd, 1076, NULL, FALSE);
	g_n2DSamples = GetDlgItemInt(hWnd, 1077, NULL, FALSE);

	if (IsDlgButtonChecked(hWnd, 1078) == BST_CHECKED) g_nSoundReverb = 0;
	if (IsDlgButtonChecked(hWnd, 1079) == BST_CHECKED) g_nSoundReverb = 30;
	if (IsDlgButtonChecked(hWnd, 1080) == BST_CHECKED) g_nSoundReverb = 60;
	if (IsDlgButtonChecked(hWnd, 1081) == BST_CHECKED) g_nSoundReverb = 100;
	if (IsDlgButtonChecked(hWnd, 1082) == BST_CHECKED) g_nSoundReverb = 125;
	if (IsDlgButtonChecked(hWnd, 1083) == BST_CHECKED) g_nSoundReverb = 150;
}


// *********************************************************************** //
//
//	ROUTINE:	Get3DSoundCommands (0x408120)
//
//	The fReverb local is necessary. Without it, VC5 schedules the
//	epilogue in a different order.
//
// *********************************************************************** //

CString Get3DSoundCommands()
{
	if (!g_bSoundSet)
	{
		return(CString(""));
	}

	CString csCommands;
	CString csTemp;

	csTemp.Format("++3dsoundprovider %i", g_nSoundProvider);
	csCommands += csTemp;
	csCommands += " ";

	csTemp.Format("++3dsoundprovidername \"%s\"", g_sSoundProviderName);
	csCommands += csTemp;
	csCommands += " ";

	csTemp.Format("++max3dvoices %i ++maxswvoices %i", g_n3DSamples, g_n2DSamples);
	csCommands += csTemp;
	csCommands += " ";

	float fReverb = g_nSoundReverb * 0.01f;
	csTemp.Format("++reverblevel %f", fReverb);
	csCommands += csTemp;
	csCommands += " ";

	return(csCommands);
}


// *********************************************************************** //
//
//	ROUTINE:	CSoundProviders::CSoundProviders (0x4082c0)
//
// *********************************************************************** //

CSoundProviders::CSoundProviders()
{
	m_pProviders = NULL;
}


// *********************************************************************** //
//
//	ROUTINE:	CSoundProviders::~CSoundProviders (0x4082d0)
//
// *********************************************************************** //

CSoundProviders::~CSoundProviders()
{
	FreeProviders(m_pProviders);

	m_pProviders = NULL;
}


// *********************************************************************** //
//
//	ROUTINE:	CSoundProviders::SetPreferences (0x4082f0)
//
// *********************************************************************** //

void CSoundProviders::SetPreferences()
{
	AIL_set_preference(27, 1);
	AIL_set_preference(15, 0);
	AIL_set_preference(33, 1);
	AIL_set_preference(40, 0x40000);
}


// *********************************************************************** //
//
//	ROUTINE:	CSoundProviders::Enumerate (0x408320)
//
//	PURPOSE:	Walks the Miles 3D providers once, tagging each with the
//				engine's provider number and whether it supports EAX
//
// *********************************************************************** //

BOOL CSoundProviders::Enumerate(SOUNDPROVIDER** ppProviders, BOOL bCheckEAX)
{
	PlaySound(NULL, NULL, SND_PURGE);

	if (!m_pProviders)
	{
		void* hDriver;

		AIL_startup();

		SetPreferences();

		if (AIL_waveOutOpen(&hDriver, NULL, -1, NULL))
		{
			AIL_shutdown();
			return(FALSE);
		}

		int nNext = 0;
		int nProvider;
		char* sName;

		while (AIL_enumerate_3D_providers(&nNext, &nProvider, &sName))
		{
			int nType;
			int bEAX = 0;

			if (strcmp(sName, "Microsoft DirectSound3D with Creative Labs EAX(TM)") == 0)
			{
				nType = 2;
			}
			else if (strstr(sName, "Aureal A3D Interactive(TM)"))
			{
				nType = 4;
			}
			else if (strstr(sName, "Microsoft DirectSound3D hardware support"))
			{
				nType = 1;
			}
			else if (strcmp(sName, "Microsoft DirectSound3D software emulation") == 0)
			{
				nType = 3;
			}
			else if (strstr(sName, "Intel Realistic Sound Experience(TM)"))
			{
				nType = 5;
			}
			else
			{
				nType = strstr(sName, "Miles 2D Stereo Positional Audio") ? 6 : 7;
			}

			if (bCheckEAX)
			{
				if (AIL_open_3D_provider(nProvider)) continue;

				int nEnvironment;
				AIL_3D_provider_attribute(nProvider, "EAX environment selection", &nEnvironment);

				if (nEnvironment != -1)
				{
					bEAX = 1;
				}

				AIL_close_3D_provider(nProvider);
			}

			SOUNDPROVIDER* pNew = new SOUNDPROVIDER;

			pNew->pNext = m_pProviders;
			m_pProviders = pNew;
			pNew->bEAX = bEAX;
			m_pProviders->nType = nType;
			pNew->nProvider = nProvider;

			strncpy(pNew->sName, sName, 260);
			pNew->sName[260] = '\0';
		}

		AIL_waveOutClose(hDriver);
		AIL_shutdown();
	}

	*ppProviders = m_pProviders;

	return(TRUE);
}


// *********************************************************************** //
//
//	ROUTINE:	CSoundProviders::FreeProviders (0x408560)
//
// *********************************************************************** //

void CSoundProviders::FreeProviders(SOUNDPROVIDER* pProviders)
{
	while (pProviders)
	{
		SOUNDPROVIDER* pNext = pProviders->pNext;
		delete pProviders;
		pProviders = pNext;
	}
}


// EOF...
