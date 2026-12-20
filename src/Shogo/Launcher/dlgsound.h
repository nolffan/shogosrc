// *********************************************************************** //
//
//	MODULE:		DLGSOUND (.H)
//
//	PURPOSE:	3D sound provider setup
//
// *********************************************************************** //

#ifndef _DLGSOUND_H_
#define _DLGSOUND_H_


// Structures...

struct SOUNDPROVIDER
{
	int				nProvider;		// +0x000 - Miles provider handle
	int				nType;			// +0x004 - the engine's provider number
	char			sName[261];		// +0x008
	int				bEAX;			// +0x110
	SOUNDPROVIDER*	pNext;			// +0x114
};


// Classes...

class CSoundProviders
{
public:
	CSoundProviders();
	~CSoundProviders();

	SOUNDPROVIDER*	m_pProviders;	// +0

	void	SetPreferences();
	BOOL	Enumerate(SOUNDPROVIDER** ppProviders, BOOL bCheckEAX);
	void	FreeProviders(SOUNDPROVIDER* pProviders);
};


// Prototypes...

class CRegMgr;

int		Do3DSoundSetup(HINSTANCE hInst, HWND hWnd, int bWarnIfNone);
void	LoadSoundSettings(CRegMgr* pRegMgr);
CString	Get3DSoundCommands();


// EOF...

#endif
