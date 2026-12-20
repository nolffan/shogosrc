// ----------------------------------------------------------------------- //
//
// MODULE  : MUSICMGR.H
//
// PURPOSE : The music-driver interface of the engine (LithTech 1.0)
//
// NOTES   : The engine fills the window and instance fields and calls
//           MusicDLLSetup, which fills the 22 function pointers
//           (0x00..0x54). The engine supplies ConsolePrint (+0x58). The
//           flags after it are DBOOLs (char): Init writes m_bValid at
//           +0x5c and m_bEnabled at +0x5d with byte stores. m_hWnd is at
//           +0x60, m_hInstance at +0x64, m_ulCaps at +0x68. AVP2's
//           musicmgr.h has the later form, with 32-bit flags.
//
// ----------------------------------------------------------------------- //

#ifndef __MUSICMGR_H__
#define __MUSICMGR_H__


// Types... (basetypes_de.h)

#ifndef DBOOL
#define DBOOL char
#define DTRUE 1
#define DFALSE 0
#define DDWORD unsigned long
#define D_WORD unsigned short
#endif


// Caps bits for music.
#define MUSIC_VOLUMECONTROL		0x0001	// Volume control allowed.
#define MUSIC_INSTRUMENTSET		0x0002	// Instrument set supported.
#define MUSIC_MOTIFSAVAIL		0x0004	// Motifs available.

// The play boundaries (AppHeaders/client_de.h).
#ifndef MUSIC_IMMEDIATE
#define MUSIC_IMMEDIATE			0
#define MUSIC_NEXTMEASURE		1
#define MUSIC_NEXTSONG			2
#define MUSIC_QUEUE				3
#endif


// Function interface for playing music through the music DLL.
typedef struct SMusicMgr_t
{
	// Initialize the music engine...
	DBOOL	(*Init)(struct SMusicMgr_t *pMusicMgr);

	// Terminate the music engine...
	void	(*Term)();

	// Set the data directory...
	DBOOL	(*SetDataDirectory)(char *szDataDir);

	// Set instrument set for music engine, must have caps for this...
	DBOOL	(*InitInstruments)(char *szDLSFile, char *szStyleFile);

// Song access stuff...

	// Preload the music data for song...
	void *	(*CreateSong)(char *pFileName);

	// Get a song pointer...
	void *	(*GetSong)(char *pFileName);

	// Destroy the music data for a song...
	void	(*DestroySong)(void *pSong);

// Song play stuff...

	// Play preloaded music...
	DBOOL	(*PlayBreak)(void *pSong, DDWORD dwPlayBoundaryFlags);

	// Create a playlist...
	void *	(*CreatePlayList)(char *szPlayListName);

	// Get a playlist...
	void *	(*GetPlayList)(char *szPlayListName);

	// Add song to playlist...
	DBOOL	(*AddSongToList)(void *pPlayList, void *pSong);

	// Get music data for a song in a playlist...
	void *	(*GetSongFromList)(void *pPlayList, DDWORD dwIndex);

	// Remove a playlist...
	void	(*RemoveList)(void *pPlayList);

	// Play the playlist.  bLoop=1 will play playlist forever.
	DBOOL	(*PlayList)(void *pPlayList, void *pTransition, DBOOL bLoop, DDWORD dwPlayBoundaryFlags);

	// Play a motif on top of current song.  Must have caps for this...
	DBOOL	(*PlayMotif)(char *szMotifName, DBOOL bLoop);

	// Stop a motif.  Must have caps for this...
	DBOOL	(*StopMotif)(char *szMotifName);

	// Destroy the music data for all songs...
	void	(*DestroyAllSongs)();

	// Stop the current song...
	void	(*Stop)(DDWORD dwPlayBoundaryFlags);

	// Pause the current song...
	DBOOL	(*Pause)(DDWORD dwPlayBoundaryFlags);

	// Resume the current song...
	DBOOL	(*Resume)();

	// Get the volume.  Must have caps for this.  100-full volume, 0-no volume...
	unsigned short	(*GetVolume)();

	// Set the volume.  Must have caps for this.  100-full volume, 0-no volume...
	void	(*SetVolume)(unsigned short vol);

	// App must provide a console print function, so music dll can send messages to console.
	void	(*ConsolePrint)(char *pMsg, ...);

	// Music dll setup correctly.  Set by music dll.  0-not valid, !0-valid.
	DBOOL	m_bValid;

	// Music enabled.  Set by dll to 1.  App can set to 0 or 1.
	DBOOL	m_bEnabled;

	// Handle to window playing music.  Set by app.
	void *	m_hWnd;

	// Handle to Instance of app.  Set by app.
	void *	m_hInstance;

	// Capability bits.  Set by music dll.
	unsigned long	m_ulCaps;

} SMusicMgr, *LPSMusicMgr;


#endif // __MUSICMGR_H__
