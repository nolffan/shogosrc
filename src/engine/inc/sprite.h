//------------------------------------------------------------------
//
//	FILE	  : sprite.h
//
//	PURPOSE	  : The sprites of the client: the file loader and the
//              frame tracker (client/sprite.cpp).
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (client/src/sprite.h). The layout is from the retail
//              code (the proof is at each field). c_util.cpp and
//              setupobject.cpp have local copies of these structures
//              (the same layout); they can use this header at
//              integration.
//
//------------------------------------------------------------------

#ifndef __SPRITE_H__
#define __SPRITE_H__


	#include "bdefs.h"
	#include "de_objects.h"


	class CClientMgr;
	class SharedTexture;


	// SpriteTracker::m_Flags (3.x SC_ values).
	#define SC_PLAY		(1<<0)	// Client 0x460497
	#define SC_LOOP		(1<<1)	// Client 0x4604b2


	// One frame of a sprite animation. 4 bytes (Client 0x4602c1
	// allocates 4 bytes per frame).
	struct SpriteEntry
	{
		SharedTexture	*m_pTex;			// +0x00 (Client 0x46037a)
	};


	// One animation of a sprite. 0x3c bytes (Client 0x460207).
	struct SpriteAnim
	{
		char			m_sName[32];		// +0x00 "Untitled" (Client 0x4602d1)
		SpriteEntry		*m_Frames;			// +0x20 (Client 0x4602ce)
		DDWORD			m_nFrames;			// +0x24 (Client 0x4602dc)
		DDWORD			m_MsAnimLength;		// +0x28 (Client 0x4602f9)
		DDWORD			m_MsFrameRate;		// +0x2c (Client 0x4602e8)
		DBYTE			m_bKeyed;			// +0x30 (Client 0x460300)
		DBYTE			m_Unknown_0x31[3];	// +0x31 not known
		DDWORD			m_ColourKey;		// +0x34 (Client 0x46030e)
		DBYTE			m_bTranslucent;		// +0x38 (Client 0x460307)
		DBYTE			m_Unknown_0x39[3];	// +0x39 not known
	};

	typedef char __check_SpriteAnim[(sizeof(SpriteAnim) == 0x3c) ? 1 : -1];


	// A sprite. 0x14 bytes (Client 0x4601fa).
	struct Sprite
	{
		DLink			m_Link;				// +0x00 in CClientMgr::m_Sprites (Client 0x460217)
		SpriteAnim		*m_Anims;			// +0x0c (Client 0x46022b)
		DDWORD			m_nAnims;			// +0x10 1 (Client 0x46021a)
	};

	typedef char __check_Sprite[(sizeof(Sprite) == 0x14) ? 1 : -1];


	// The fields of a SpriteTracker (de_objects.h: 0x14 bytes, the
	// fields are not named there).
	struct SpriteTrackerFields
	{
		Sprite			*m_pSprite;			// +0x00 (Client 0x46044b)
		SpriteAnim		*m_pCurAnim;		// +0x04 (Client 0x460450)
		SpriteEntry		*m_pCurFrame;		// +0x08 (Client 0x460461)
		DDWORD			m_MsCurTime;		// +0x0c (Client 0x46045e)
		DDWORD			m_Flags;			// +0x10 SC_ (Client 0x460464)
	};

	typedef char __check_SpriteTrackerFields[(sizeof(SpriteTrackerFields) == sizeof(SpriteTracker)) ? 1 : -1];


	// Client 0x4601f0. Reads a sprite file. Returns DNULL for a bad file.
	Sprite*	spr_Create(CClientMgr *pClientMgr, DStream *pStream);

	// Client 0x4603e0. The argument is a Sprite. (void*: clientmgr.cpp
	// declares it so; change both at integration.)
	void	spr_Destroy(void *pSprite);

	// Client 0x460440. The tracker is a SpriteTracker. (void*: four
	// callers declare it so; change them at integration.)
	void	spr_InitTracker(void *pTracker, Sprite *pSprite);

	// Client 0x460480.
	void	spr_UpdateTracker(SpriteTracker *pTracker, DDWORD msDelta);


#endif  // __SPRITE_H__
