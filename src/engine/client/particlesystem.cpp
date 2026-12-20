//------------------------------------------------------------------
//
//	FILE	  : particlesystem.cpp
//
//	PURPOSE	  : The particle systems of the client: the texture,
//              new particles, the movement of the particles and the
//              box around them.
//
//	NOTE	  : Client.exe 0x440760..0x4410ea (8 functions). The
//              survey gives this range to render.cpp. The names are
//              from the LithTech 3.x engine
//              (client/src/particlesystem.cpp), which has the same
//              code with more features. The alphabetical link order
//              puts the file between parse_world_info.cpp and
//              polygrid.cpp.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "clientmgr.h"
#include "de_objects.h"
#include "filemgr.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// dutil.cpp. Client 0x421820: TRUE if the strings are the same (no case).
BOOL			str_UpperCompare(char *pStr1, char *pStr2);

// c_util.cpp. Client 0x401fa0.
SharedTexture*	cm_GetSharedTexture(CClientMgr *pClientMgr, FileRef *pRef);

// setupobject.cpp. Client 0x4554c0 (LoadSprite).
DRESULT			spr_Load(CClientMgr *pClientMgr, FileRef *pRef, Sprite **ppSprite);

// spritecontrolimpl.cpp. Client 0x460440.
void			spr_InitTracker(void *pTracker, Sprite *pSprite);

// client_filemgr.cpp. Client 0x404800 (ClientDE::IntersectSegment).
DBOOL			ci_IntersectSegment(ClientIntersectQuery *pQuery, ClientIntersectInfo *pInfo);


// The particle system flags (client_de.h).
#define PS_BOUNCE		1
#define PS_NEVERDIE		4
#define PS_DUMB			8


// The current frame of a sprite tracker (SpriteTracker +0x08). Its
// first member is the texture (Client 0x440844).
struct SpriteFrame
{
	SharedTexture	*m_pTex;
};

#define SPRTRACKER_CURFRAME(pTracker)	((SpriteFrame*)(pTracker)->m_Unknown_0x0[2])


// ------------------------------------------------------------------ //
// Internal functions.
// ------------------------------------------------------------------ //

// Makes the box of the system bigger, if necessary, so that pos is in it.
#define PS_UPDATEBOX(pSystem, pos) \
	{\
		if ((pos).x < (pSystem)->m_MinPos.x) (pSystem)->m_MinPos.x = (pos).x;\
		if ((pos).y < (pSystem)->m_MinPos.y) (pSystem)->m_MinPos.y = (pos).y;\
		if ((pos).z < (pSystem)->m_MinPos.z) (pSystem)->m_MinPos.z = (pos).z;\
		if ((pos).x > (pSystem)->m_MaxPos.x) (pSystem)->m_MaxPos.x = (pos).x;\
		if ((pos).y > (pSystem)->m_MaxPos.y) (pSystem)->m_MaxPos.y = (pos).y;\
		if ((pos).z > (pSystem)->m_MaxPos.z) (pSystem)->m_MaxPos.z = (pos).z;\
	}

#define VINTERP(dest, v1, v2, t1, t2, t3) \
	{\
		(dest).x = (v1).x + ((v2).x - (v1).x) * (t1);\
		(dest).y = (v1).y + ((v2).y - (v1).y) * (t2);\
		(dest).z = (v1).z + ((v2).z - (v1).z) * (t3);\
	}


inline void ps_UpdateBox(LTParticleSystem *pSystem, DVector &pos)
{
	PS_UPDATEBOX(pSystem, pos);
}


inline void ps_AddParticle(LTParticleSystem *pSystem, DVector *pPos, DVector *pColor, DVector *pVelocity, float lifeTime)
{
	PSParticle *pParticle;

	pParticle = (PSParticle*)sb_Allocate(pSystem->m_pParticleBank);
	if (!pParticle)
		return;

	PS_UPDATEBOX(pSystem, *pPos);

	VEC_COPY(pParticle->m_Pos, *pPos);
	VEC_COPY(pParticle->m_Color, *pColor);
	VEC_COPY(pParticle->m_Velocity, *pVelocity);
	pParticle->m_Unknown_0x28 = lifeTime;

	pParticle->m_pPrev = pSystem->m_ParticleHead.m_pPrev;
	pParticle->m_pNext = &pSystem->m_ParticleHead;
	pParticle->m_pNext->m_pPrev = pParticle;
	pParticle->m_pPrev->m_pNext = pParticle;

	++pSystem->m_nParticles;
	++pSystem->m_nChangedParticles;
}


inline void ps_RemoveParticle(LTParticleSystem *pSystem, PSParticle *pParticle)
{
	pParticle->m_pPrev->m_pNext = pParticle->m_pNext;
	pParticle->m_pNext->m_pPrev = pParticle->m_pPrev;
	sb_Free(pSystem->m_pParticleBank, pParticle);
	--pSystem->m_nParticles;
}


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x440760.
DRESULT ps_SetTexture(LTParticleSystem *pSystem, CClientMgr *pClientMgr, char *pName)
{
	FileRef ref;
	int len;
	char endChars[4];
	DRESULT dResult;

	pSystem->m_pCurTexture = DNULL;
	pSystem->m_pSprite = DNULL;

	ref.m_FileType = FILE_CLIENTFILE;
	ref.m_pFilename = pName;

	len = strlen(pName);
	if (len > 3)
	{
		endChars[0] = pName[len-3];
		endChars[1] = pName[len-2];
		endChars[2] = pName[len-1];
		endChars[3] = 0;

		if (str_UpperCompare(endChars, "DTX"))
		{
			pSystem->m_pCurTexture = cm_GetSharedTexture(pClientMgr, &ref);
		}
		else if (str_UpperCompare(endChars, "SPR"))
		{
			dResult = spr_Load(pClientMgr, &ref, &pSystem->m_pSprite);
			if (dResult != DE_OK)
				return dResult;

			spr_InitTracker(&pSystem->m_SpriteTracker, pSystem->m_pSprite);
			if (SPRTRACKER_CURFRAME(&pSystem->m_SpriteTracker))
				pSystem->m_pCurTexture = SPRTRACKER_CURFRAME(&pSystem->m_SpriteTracker)->m_pTex;
		}
	}

	return DE_OK;
}


// Client 0x440860.
void ps_AddParticles(LTParticleSystem *pSystem, DDWORD nParticles,
	DVector *minOffset, DVector *maxOffset,
	DVector *minVel, DVector *maxVel,
	DVector *minColor, DVector *maxColor,
	float minLifetime, float maxLifetime)
{
	DDWORD		i;
	float		t[6];
	DVector		offset, vel, color;
	float		lifeTime;

	for (i=0; i < nParticles; i++)
	{
		t[0] = (float)rand() / RAND_MAX;
		t[1] = (float)rand() / RAND_MAX;
		t[2] = (float)rand() / RAND_MAX;
		t[3] = (float)rand() / RAND_MAX;
		t[4] = (float)rand() / RAND_MAX;
		t[5] = (float)rand() / RAND_MAX;

		VINTERP(offset, (*minOffset), (*maxOffset), t[0], t[1], t[2]);
		VINTERP(vel, (*minVel), (*maxVel), t[3], t[4], t[5]);
		VINTERP(color, (*minColor), (*maxColor), t[0], t[5], t[3]);
		lifeTime = minLifetime + (maxLifetime - minLifetime) * t[3];

		ps_AddParticle(pSystem, &offset, &color, &vel, lifeTime);
	}
}


// Client 0x440b40.
void ps_UpdateParticles(LTParticleSystem *pSystem, float t)
{
	ClientIntersectQuery iQuery;
	ClientIntersectInfo iInfo;
	DVector basePos;
	DDWORD flags;
	float gravityAccel, yCoord;
	PSParticle *pParticle, *pEnd, *pNext;

	VEC_COPY(basePos, pSystem->m_Pos);
	flags = pSystem->m_psFlags;

	if (flags & PS_DUMB)
		return;

	gravityAccel = pSystem->m_GravityAccel * t;

	// Take one of 2 loops.
	pParticle = pSystem->m_ParticleHead.m_pNext;
	pEnd = &pSystem->m_ParticleHead;

	if (flags & PS_NEVERDIE)
	{
		while (pParticle != pEnd)
		{
			pParticle->m_Pos.x += pParticle->m_Velocity.x * t;
			pParticle->m_Pos.y += pParticle->m_Velocity.y * t;
			pParticle->m_Pos.z += pParticle->m_Velocity.z * t;
			ps_UpdateBox(pSystem, pParticle->m_Pos);
			pParticle->m_Velocity.y += gravityAccel;

			pParticle = pParticle->m_pNext;
		}
	}
	else
	{
		while (pParticle != pEnd)
		{
			pParticle->m_Unknown_0x28 -= t;
			if (pParticle->m_Unknown_0x28 < 0.0f)
			{
				pNext = pParticle->m_pNext;
				ps_RemoveParticle(pSystem, pParticle);
				pParticle = pNext;
				continue;
			}

			pParticle->m_Pos.x += pParticle->m_Velocity.x * t;
			pParticle->m_Pos.y += pParticle->m_Velocity.y * t;
			pParticle->m_Pos.z += pParticle->m_Velocity.z * t;
			ps_UpdateBox(pSystem, pParticle->m_Pos);
			pParticle->m_Velocity.y += gravityAccel;

			pParticle = pParticle->m_pNext;
		}
	}

	// Bounce the particles.
	if (flags & PS_BOUNCE)
	{
		VEC_COPY(iQuery.m_From, basePos);
		VEC_COPY(iQuery.m_To, iQuery.m_From);
		iQuery.m_To.y -= 400.0f;

		if (ci_IntersectSegment(&iQuery, &iInfo))
		{
			yCoord = iInfo.m_Plane.m_Normal.y * iInfo.m_Plane.m_Dist;
			yCoord -= basePos.y;

			pParticle = pSystem->m_ParticleHead.m_pNext;
			while (pParticle != pEnd)
			{
				if (pParticle->m_Velocity.y < 0.0f)
				{
					if (pParticle->m_Pos.y < yCoord)
					{
						pParticle->m_Pos.y = yCoord;
						pParticle->m_Velocity.y = -pParticle->m_Velocity.y * 0.5f;
					}
				}

				pParticle = pParticle->m_pNext;
			}
		}
	}
}


// Client 0x440e50 (3.x: an inline function).
void ps_UpdateParticleBoundingBox(LTParticleSystem *pSystem)
{
	DVector halfBox;

	VEC_SUB(halfBox, pSystem->m_MaxPos, pSystem->m_MinPos);
	VEC_MULSCALAR(halfBox, halfBox, 0.5f);
	pSystem->m_SystemCenter.x = pSystem->m_Pos.x + pSystem->m_MinPos.x + halfBox.x;
	pSystem->m_SystemCenter.y = pSystem->m_Pos.y + pSystem->m_MinPos.y + halfBox.y;
	pSystem->m_SystemCenter.z = pSystem->m_Pos.z + pSystem->m_MinPos.z + halfBox.z;
	pSystem->m_SystemRadius = VEC_MAG(halfBox);
}


// Client 0x440f00.
void ps_StartUpdatingPositions(LTParticleSystem *pSystem)
{
	VEC_COPY(pSystem->m_OldCenter, pSystem->m_SystemCenter);
	pSystem->m_OldRadius = pSystem->m_SystemRadius;
}


// Client 0x440f40.
BOOL ps_EndUpdatingPositions(LTParticleSystem *pSystem)
{
	ps_UpdateParticleBoundingBox(pSystem);

	if (pSystem->m_OldCenter.x != pSystem->m_SystemCenter.x ||
		pSystem->m_OldCenter.y != pSystem->m_SystemCenter.y ||
		pSystem->m_OldCenter.z != pSystem->m_SystemCenter.z ||
		pSystem->m_SystemRadius > pSystem->m_OldRadius)
	{
		return TRUE;
	}

	return FALSE;
}


// Client 0x440fb0 (3.x: ps_OptimizeParticles).
void ps_CalcExtents(LTParticleSystem *pSystem)
{
	PSParticle *pParticle;

	if (pSystem->m_ParticleHead.m_pNext == &pSystem->m_ParticleHead)
	{
		VEC_INIT(pSystem->m_MinPos);
		VEC_INIT(pSystem->m_MaxPos);
		VEC_INIT(pSystem->m_SystemCenter);
		pSystem->m_SystemRadius = 1.0f;
		return;
	}

	VEC_SET(pSystem->m_MinPos, 100000.0f, 100000.0f, 100000.0f);
	VEC_SET(pSystem->m_MaxPos, -100000.0f, -100000.0f, -100000.0f);

	for (pParticle=pSystem->m_ParticleHead.m_pNext; pParticle != &pSystem->m_ParticleHead; pParticle=pParticle->m_pNext)
	{
		PS_UPDATEBOX(pSystem, pParticle->m_Pos);
	}

	ps_UpdateParticleBoundingBox(pSystem);
}
