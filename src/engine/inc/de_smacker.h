//------------------------------------------------------------------
//
//	FILE	  : de_smacker.h
//
//	PURPOSE	  : The Smacker videos of the client (client/de_smacker.cpp,
//              Client.exe only).
//
//	NOTE	  : The names are ours.
//
//------------------------------------------------------------------

#ifndef __DE_SMACKER_H__
#define __DE_SMACKER_H__


	BOOL	smk_Init();										// Client 0x41c500
	void	smk_Term();										// Client 0x41c540
	BOOL	smk_StartVideo(char *pFilename, DDWORD flags);	// Client 0x41c550
	void	smk_StopVideo();								// Client 0x41c870
	BOOL	smk_IsVideoPlaying();							// Client 0x41c8c0

	// Draws the current frame and goes to the next one. TRUE when no
	// video plays. Client 0x41c8d0.
	BOOL	smk_UpdateVideo();


#endif  // __DE_SMACKER_H__
