//------------------------------------------------------------------
//
//	FILE	  : animtracker.cpp
//
//	PURPOSE	  : The animation tracker of a model instance: where the
//              model is in its animation, and the transition from one
//              animation to the next.
//
//	CREATED	  : Client.exe 0x401000..0x401467; server.dll
//              0x10001000..0x100013ad.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (model/src/animtracker.cpp). In 1.0 the tracker keeps
//              pointers to the animation and to the key frames, not
//              indices. The transition time is the console variable
//              ModelTransitionMS for all the animations (3.x: a time for
//              each animation).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "de_objects.h"


// Defined in other files (to headers at integration)

	// The engine variable "ModelTransitionMS" (200 at the start). The
	// file that has g_EngineVars defines it (not known).
	// Client 0x482764, server 0x10046c44.
	extern long g_CV_ModelTransitionMS;


// ------------------------------------------------------------------ //
// The parts of the model that the tracker uses (model.cpp has the
// full structures).
// ------------------------------------------------------------------ //

// The key types (AnimKeyFrame::m_KeyType).
#define KEYTYPE_POSITION	0
#define KEYTYPE_CALLBACK	1

// 0x2c bytes (the stride: Client 0x4012db, server 0x10001232).
struct AnimKeyFrame
{
	DDWORD				m_Time;				// +0x00 in ms
	DBYTE				m_Unknown_0x04[0x18];	// +0x04 not used here
	char				*m_pString;			// +0x1c (Client 0x4013bc)
	DBYTE				m_KeyType;			// +0x20 (Client 0x401396)
	DBYTE				m_Unknown_0x21[3];	// +0x21
	StringKeyCallback	m_pCallback;		// +0x24 (Client 0x4013a7)
	DDWORD				m_Unknown_0x28;		// +0x28 not used here
};

typedef char __check_AnimKeyFrame[(sizeof(AnimKeyFrame) == 0x2c) ? 1 : -1];

// 0x74 bytes (the stride: Client 0x401033, server 0x1000102b).
struct ModelAnim
{
	DBYTE				m_Unknown_0x00[0x34];	// +0x00 not used here
	AnimKeyFrame		*m_KeyFrames;		// +0x34 (Client 0x401049)
	DDWORD				m_nKeyFrames;		// +0x38 (Client 0x4010a1)
	DBYTE				m_Unknown_0x3c[0x74 - 0x3c];	// +0x3c not used here
};

typedef char __check_ModelAnim[(sizeof(ModelAnim) == 0x74) ? 1 : -1];

class Model
{
public:
	DBYTE				m_Unknown_0x00[0xf4];	// +0x00 not used here
	ModelAnim			*m_Anims;			// +0xf4 (Client 0x40102d)
	DDWORD				m_nAnims;			// +0xf8 (Client 0x401021)
};


// The flags are a D_WORD (de_objects.h keeps the byte name).
#define TRK_FLAGS(pTracker)		(*(D_WORD*)&(pTracker)->m_Flags)


// ------------------------------------------------------------------ //
// Internal functions.
// ------------------------------------------------------------------ //

void trk_ScanToKeyFrame(LTAnimTracker *pTracker, DDWORD msDelta, DBOOL bProcessKeys);
void trk_ProcessKey(LTAnimTracker *pTracker, AnimKeyFrame *pFrame, DDWORD iFrame);
AnimKeyFrame* trk_NextPositionFrame(LTAnimTracker *pTracker, DDWORD iStart, DDWORD &iNextFrame);


// Client: inline in trk_ScanToKeyFrame. Server 0x1000136e.
// The time between the two key frames, 0 to 1.
inline void trk_UpdatePositionInterpolant(LTAnimTracker *pTracker)
{
	if(pTracker->m_Prev.m_pFrame == pTracker->m_Cur.m_pFrame)
	{
		pTracker->m_Percent = 0.0f;
	}
	else
	{
		pTracker->m_Percent =
			(float)(pTracker->m_Cur.m_Time - pTracker->m_Prev.m_pFrame->m_Time) /
			(float)(pTracker->m_Cur.m_pFrame->m_Time - pTracker->m_Prev.m_pFrame->m_Time);
	}
}


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x401000, server 0x10001000.
void trk_Init(LTAnimTracker *pTracker, Model *pModel, DDWORD iAnim)
{
	memset(pTracker, 0, sizeof(LTAnimTracker));

	if(pModel)
	{
		pTracker->m_pModel = pModel;

		if(iAnim >= pModel->m_nAnims)
			iAnim = 0;

		pTracker->m_Prev.m_pAnim = pTracker->m_Cur.m_pAnim = &pModel->m_Anims[iAnim];
		pTracker->m_Prev.m_pFrame = pTracker->m_Cur.m_pFrame = pTracker->m_Cur.m_pAnim->m_KeyFrames;
		TRK_FLAGS(pTracker) |= AT_PLAYING;
		pTracker->m_InterpolationMS = NOT_INTERPOLATING;
	}

	TRK_FLAGS(pTracker) |= AT_LOOPING;
}


// Client 0x401070, server 0x10001055.
void trk_Update(LTAnimTracker *pTracker, DDWORD msDelta)
{
	if(pTracker->m_Flags & AT_PLAYING)
	{
		trk_ScanToKeyFrame(pTracker, msDelta, TRUE);
	}
}


// Client 0x401090, server 0x1000106f.
DBOOL trk_IsStopped(LTAnimTracker *pTracker)
{
	ModelAnim *pAnim;

	pAnim = pTracker->m_Cur.m_pAnim;
	if(pAnim && !(pTracker->m_Flags & AT_LOOPING))
	{
		if(pTracker->m_Cur.m_Time == pAnim->m_KeyFrames[pAnim->m_nKeyFrames-1].m_Time + 1)
			return TRUE;
	}

	return FALSE;
}


// Client 0x4010d0, server 0x10001099.
void trk_SetCurTime(LTAnimTracker *pTracker, DDWORD msTime, DBOOL bTransition)
{
	// If we're not transitioning, then prev should move to the same keyframe as cur.
	if(!bTransition)
	{
		pTracker->m_Cur.m_Time = 0;
		pTracker->m_Prev.m_Time = 0;
		pTracker->m_Prev.m_pFrame = pTracker->m_Cur.m_pFrame = pTracker->m_Cur.m_pAnim->m_KeyFrames;
		pTracker->m_CurKey = 0;
		pTracker->m_Cur.m_iFrame = 0;
		pTracker->m_Prev.m_iFrame = 0;
	}

	pTracker->m_Cur.m_Time = 0;
	pTracker->m_Cur.m_pFrame = pTracker->m_Cur.m_pAnim->m_KeyFrames;
	pTracker->m_Cur.m_iFrame = 0;
	pTracker->m_CurKey = 0;

	trk_ScanToKeyFrame(pTracker, msTime, FALSE);
}


// Client 0x401120, server 0x100010e1.
DBOOL trk_SetCurAnim(LTAnimTracker *pTracker, DDWORD iAnim, DBOOL bTransition)
{
	if(iAnim >= pTracker->m_pModel->m_nAnims)
		return FALSE;

	memcpy(&pTracker->m_Prev, &pTracker->m_Cur, sizeof(TrackerFrameRef));

	pTracker->m_Percent = 0.0f;
	pTracker->m_Cur.m_pAnim = &pTracker->m_pModel->m_Anims[iAnim];
	pTracker->m_CurKey = 0;
	pTracker->m_Cur.m_pFrame = pTracker->m_Cur.m_pAnim->m_KeyFrames;
	pTracker->m_Cur.m_iFrame = 0;
	pTracker->m_Cur.m_Time = 0;

	if(bTransition)
	{
		// Start the interpolation.
		pTracker->m_InterpolationMS = 0;
	}
	else
	{
		pTracker->m_InterpolationMS = NOT_INTERPOLATING;
		memcpy(&pTracker->m_Prev, &pTracker->m_Cur, sizeof(TrackerFrameRef));
	}

	return TRUE;
}


// Client 0x4011c0, server 0x1000115f.
void trk_Reset(LTAnimTracker *pTracker)
{
	if(pTracker->m_Cur.m_pAnim)
	{
		pTracker->m_Prev.m_pAnim = pTracker->m_Cur.m_pAnim;
		pTracker->m_CurKey = 0;
		pTracker->m_Prev.m_pFrame = pTracker->m_Cur.m_pFrame = pTracker->m_Cur.m_pAnim->m_KeyFrames;
		pTracker->m_Cur.m_iFrame = 0;
		pTracker->m_Prev.m_iFrame = 0;
		pTracker->m_Cur.m_Time = 0;
		pTracker->m_Prev.m_Time = 0;
		pTracker->m_Percent = 0.0f;
	}
}


// Client 0x4011f0, server 0x1000118d.
void trk_ScanToKeyFrame(LTAnimTracker *pTracker, DDWORD msDelta, DBOOL bProcessKeys)
{
	ModelAnim *pAnim;
	AnimKeyFrame *pFrame;
	DDWORD iEndKey, endTime;

	// Are we interpolating between two animations?
	if(pTracker->m_InterpolationMS != NOT_INTERPOLATING)
	{
		pTracker->m_InterpolationMS += (D_WORD)msDelta;
		msDelta = pTracker->m_InterpolationMS;

		// If we are done with the interpolation, go on with the rest of the time.
		if(msDelta > (DDWORD)g_CV_ModelTransitionMS)
		{
			trk_Reset(pTracker);
			msDelta = pTracker->m_InterpolationMS - g_CV_ModelTransitionMS;
			pTracker->m_InterpolationMS = NOT_INTERPOLATING;
		}
		else
		{
			pTracker->m_Percent = (float)(long)msDelta / g_CV_ModelTransitionMS;
			return;
		}
	}

	pAnim = pTracker->m_Cur.m_pAnim;
	if(pAnim->m_nKeyFrames <= 1)
	{
		pTracker->m_CurKey = 0;
		pTracker->m_Percent = 0.0f;
		pTracker->m_Cur.m_Time = 0;
		return;
	}

	iEndKey = pAnim->m_nKeyFrames - 1;
	endTime = pAnim->m_KeyFrames[iEndKey].m_Time;

	// Update the time.
	pTracker->m_Prev.m_Time = pTracker->m_Cur.m_Time;
	pTracker->m_Cur.m_Time += msDelta;

	if(!(pTracker->m_Flags & AT_LOOPING))
	{
		pTracker->m_Cur.m_Time = MIN(pTracker->m_Cur.m_Time, endTime+1);
	}

	// Now scan through the key frames.
	pFrame = &pAnim->m_KeyFrames[pTracker->m_CurKey];
	while(pTracker->m_CurKey <= iEndKey)
	{
		if(pTracker->m_Cur.m_Time <= pFrame->m_Time)
			break;

		if(bProcessKeys)
		{
			trk_ProcessKey(pTracker, pFrame, pTracker->m_CurKey);
		}

		++pTracker->m_CurKey;
		++pFrame;
	}

	if(pTracker->m_CurKey == (iEndKey+1) && (pTracker->m_Flags & AT_LOOPING))
	{
		pTracker->m_Cur.m_Time %= endTime;
		pTracker->m_CurKey = 0;
	}

	// Make sure the frames are updated if we didn't process keys.
	if(!bProcessKeys)
	{
		pTracker->m_Prev.m_pFrame = pTracker->m_Cur.m_pFrame = pFrame;
	}

	trk_UpdatePositionInterpolant(pTracker);

	pTracker->m_Prev.m_iFrame = pTracker->m_Prev.m_pFrame - pTracker->m_Cur.m_pAnim->m_KeyFrames;
	pTracker->m_Cur.m_iFrame = pTracker->m_Cur.m_pFrame - pTracker->m_Cur.m_pAnim->m_KeyFrames;
}


// Client 0x401390, server 0x100012b4.
// Process key frames that have callbacks associated with them.
void trk_ProcessKey(LTAnimTracker *pTracker, AnimKeyFrame *pFrame, DDWORD iFrame)
{
	AnimKeyFrame *pNextPosition;
	DDWORD iNextPosition;

	if(pFrame->m_KeyType == KEYTYPE_CALLBACK)
	{
		if((pTracker->m_Flags & AT_DOCALLBACKS) && pFrame->m_pCallback)
			pFrame->m_pCallback(pTracker, pFrame);
	}
	else if(pFrame->m_KeyType == KEYTYPE_POSITION)
	{
		// Is there a string for this key?
		if(pFrame->m_pString[0] != 0 && pTracker->m_StringKeyCallback)
			pTracker->m_StringKeyCallback(pTracker, pFrame);

		pNextPosition = trk_NextPositionFrame(pTracker, iFrame+1, iNextPosition);
		if(pNextPosition)
		{
			if(pTracker->m_Cur.m_Time <= pNextPosition->m_Time)
			{
				pTracker->m_Prev.m_pFrame = pFrame;
				pTracker->m_Cur.m_pFrame = pNextPosition;
			}
			else
			{
				pTracker->m_Prev.m_pFrame = pTracker->m_Cur.m_pFrame = pNextPosition;
			}
		}
		else
		{
			pTracker->m_Prev.m_pFrame = pTracker->m_Cur.m_pFrame = pFrame;
		}
	}
}


// Client 0x401420, server 0x1000132e.
AnimKeyFrame* trk_NextPositionFrame(LTAnimTracker *pTracker, DDWORD iStart, DDWORD &iNextFrame)
{
	ModelAnim *pAnim;
	DDWORD i;

	pAnim = pTracker->m_Cur.m_pAnim;
	for(i=iStart; i < pAnim->m_nKeyFrames; i++)
	{
		if(pAnim->m_KeyFrames[i].m_KeyType == KEYTYPE_POSITION)
		{
			iNextFrame = i;
			return &pAnim->m_KeyFrames[i];
		}
	}

	return NULL;
}
