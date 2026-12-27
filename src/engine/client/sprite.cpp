//------------------------------------------------------------------
//
//	FILE	  : sprite.cpp
//
//	PURPOSE	  : The sprites: the file loader and the frame tracker.
//
//	NOTE	  : Client.exe 0x4601f0..0x4604f0 (4 functions). The
//              survey gave the two tracker functions (0x460440,
//              0x460480) to ?spritecontrolimpl.cpp. The file name
//              and the code shape are from the LithTech 3.x engine
//              (client/src/sprite.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "de_objects.h"
#include "filemgr.h"
#include "sprite.h"
#include "clientmgr.h"


#define TRACKER(pTracker)	((SpriteTrackerFields*)(pTracker))


// Client 0x4601f0.
Sprite* spr_Create(CClientMgr *pClientMgr, DStream *pStream)
{
	DDWORD nFrames, nFrameRate, bTransparent, bTranslucent, colourKey;
	DDWORD i, iAnim;
	char s[1024];
	Sprite *pSprite;
	SpriteAnim *pAnim;
	D_WORD strLen;
	FileRef ref;


	// Setup the Sprite.
	pSprite = (Sprite*)dalloc(sizeof(Sprite));
	memset(pSprite, 0, sizeof(Sprite));
	pSprite->m_Link.m_pData = pSprite;

	// Read in the animations
	pSprite->m_nAnims = 1;  // Sprites only get one animation currently...
	
	pSprite->m_Anims = (SpriteAnim*)dalloc(sizeof(SpriteAnim) * pSprite->m_nAnims);
	memset(pSprite->m_Anims, 0, sizeof(SpriteAnim) * pSprite->m_nAnims);
	
	for (iAnim=0; iAnim < pSprite->m_nAnims; iAnim++)
	{
		pAnim = &pSprite->m_Anims[iAnim];

		STREAM_READ(nFrames);
		STREAM_READ(nFrameRate);
		STREAM_READ(bTransparent);
		STREAM_READ(bTranslucent);
		STREAM_READ(colourKey);

#ifdef LITHTECH_MODERN
		// M-B29 (docs/MODERN.md): a short file is not a sprite. A frame
		// has 2 bytes or more in the file, so a number of frames that is
		// larger than the file is not correct either. A frame rate of 0
		// becomes 1 (retail divides by it).
		{
			unsigned long fileLen = 0;

			pStream->GetLen(&fileLen);
			if (pStream->ErrorStatus() != DE_OK || nFrames > fileLen / 2)
			{
				spr_Destroy(pSprite);
				return DNULL;
			}

			if (nFrameRate == 0)
				nFrameRate = 1;
		}

#endif
		// Allocate array for resource ID's
		pAnim->m_Frames = (SpriteEntry*)dalloc(sizeof(SpriteEntry) * nFrames);

		// Record the name of the animation
		strncpy(pAnim->m_sName, "Untitled", 31);
		
		// RETAIL BUG: a frame rate of 0 (an empty or short file reads
		// as zeros) divides by zero here.
		pAnim->m_nFrames = nFrames;
		pAnim->m_MsFrameRate = nFrameRate;
		pAnim->m_MsAnimLength = (1000 / nFrameRate) * nFrames;

		pAnim->m_bKeyed = (DBYTE)bTransparent;
		pAnim->m_bTranslucent = (DBYTE)bTranslucent;
		pAnim->m_ColourKey = colourKey;


		// Read in the frames for the animation.
		for (i=0; i < nFrames; i++)
		{
			// Read in frame file name
			STREAM_READ(strLen);
			if (strLen > 1000)
			{
				spr_Destroy(pSprite);
				return DNULL;
			}

			pStream->Read(s, strLen);
			s[strLen] = 0;

			ref.m_FileType = FILE_CLIENTFILE;
			ref.m_pFilename = s;
			pAnim->m_Frames[i].m_pTex = cm_GetSharedTexture(pClientMgr, &ref);
		}
	}

	if (pStream->ErrorStatus() != DE_OK)
	{
		spr_Destroy(pSprite);
		return DNULL;
	}
	else
	{
		return pSprite;
	}
}


// Client 0x4603e0. The caller takes the sprite out of its list.
void spr_Destroy(Sprite *pSprite)
{
	DDWORD i;

	if (pSprite->m_Anims)
	{
		for (i=0; i < pSprite->m_nAnims; i++)
		{
			if (pSprite->m_Anims[i].m_Frames)
				dfree(pSprite->m_Anims[i].m_Frames);
		}

		dfree(pSprite->m_Anims);
	}

	dfree(pSprite);
}


// Client 0x460440.
void spr_InitTracker(SpriteTracker *pTracker, Sprite *pSprite)
{
	TRACKER(pTracker)->m_pSprite = pSprite;
	TRACKER(pTracker)->m_pCurAnim = &pSprite->m_Anims[0];
	
	if (TRACKER(pTracker)->m_pCurAnim->m_nFrames > 0)
		TRACKER(pTracker)->m_pCurFrame = &TRACKER(pTracker)->m_pCurAnim->m_Frames[0];
	else
		TRACKER(pTracker)->m_pCurFrame = DNULL;

	TRACKER(pTracker)->m_MsCurTime = 0;
	TRACKER(pTracker)->m_Flags = SC_PLAY | SC_LOOP;
}


// Client 0x460480.
void spr_UpdateTracker(SpriteTracker *pTracker, DDWORD msDelta)
{
	SpriteTrackerFields *pFields;
	DDWORD len;
	DDWORD iFrame;

	pFields = TRACKER(pTracker);
	if (pFields->m_pCurAnim)
	{
		len = pFields->m_pCurAnim->m_MsAnimLength;
		if (len)
		{
			if (pFields->m_Flags & SC_PLAY)
			{
				pFields->m_MsCurTime += msDelta;
			}
			
			if (pFields->m_MsCurTime >= pFields->m_pCurAnim->m_MsAnimLength && !(pFields->m_Flags & SC_LOOP))
			{
				pFields->m_MsCurTime = pFields->m_pCurAnim->m_MsAnimLength - 1;
			}
			else
			{
				pFields->m_MsCurTime %= pFields->m_pCurAnim->m_MsAnimLength;
			}

			// Figure out current frame
			iFrame = (pFields->m_MsCurTime / (1000 / pFields->m_pCurAnim->m_MsFrameRate)) % pFields->m_pCurAnim->m_nFrames;
			pFields->m_pCurFrame = &pFields->m_pCurAnim->m_Frames[iFrame];
		}
		else
		{
			pFields->m_pCurFrame = DNULL;
		}
	}
}
