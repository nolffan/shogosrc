// *********************************************************************** //
//
//	MODULE:		DLGCONFIG (.H)
//
//	PURPOSE:	The configuration sub-dialogs and the command settings
//
// *********************************************************************** //

#ifndef _DLGCONFIG_H_
#define _DLGCONFIG_H_


// Prototypes...

BOOL	ParseAutoexec(const char* sFile);
int		DoDetailDialog(HWND hWnd);
int		DoAdvancedDialog(HWND hWnd);
void	LoadCommands();
CString	GetAdvancedCommands();


// EOF...

#endif
