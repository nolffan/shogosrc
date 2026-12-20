//------------------------------------------------------------------
//
//	FILE	  : predict.cpp
//
//	PURPOSE	  : The client prediction: the client moves and turns
//              the objects to the position and the rotation that the
//              server gives, over the time of one server update.
//
//	NOTE	  : Client.exe 0x441280..0x4418e0 (4 functions). The
//              survey gives this range to render.cpp. The names are
//              from the LithTech 3.x engine (client/src/predict.cpp).
//              Shogo's code is older: a linear interpolation to the
//              last server position, and a slerp to the last server
//              rotation. The alphabetical link order puts the file
//              between polygrid.cpp and ratetracker.cpp.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "clientmgr.h"
#include "clientshell.h"
#include "clientshell_de.h"
#include "de_objects.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// engine_vars.cpp. Client 0x48b234 ("Prediction").
extern long		g_bPrediction;

// c_util.cpp. Client 0x402690, 0x402830.
void		cm_MoveObject(CClientMgr *pClientMgr, LTObject *pObj, DVector *pPos, BOOL bForce);
void		cm_RotateObject(CClientMgr *pClientMgr, LTObject *pObj, DRotation *pRotation);


// The fields of CClientShell that this file uses (clientshell.cpp has
// the same macros).
struct ShellTimeView
{
	DBYTE		m_Unknown_0x0[0x34];
	float		m_ServerPeriod;			// +0x34
};
#define SHELL_SERVERPERIOD(pShell)		(((ShellTimeView*)(pShell))->m_ServerPeriod)	// +0x34
#define SHELL_CLIENTGAMETIME(pShell)	(*(float*)&(pShell)->m_Unknown_0x30[2])	// +0x38 (Client 0x44128e)
#define SHELL_GAMETIMERSYNC(pShell)		(*(float*)&(pShell)->m_Unknown_0x30[3])	// +0x3c (Client 0x44129a)
#define SHELL_MOVINGOBJECTS(pShell)		((DLink*)&(pShell)->m_List_0x64)		// +0x64
#define SHELL_ROTATINGOBJECTS(pShell)	((DLink*)&(pShell)->m_List_0x70)		// +0x70


// ------------------------------------------------------------------ //
// Globals.
// ------------------------------------------------------------------ //

// Scale the server periods by this amount.. 1.1 looks good.
static float g_fServerPeriodMultiplier = 1.1f;		// Client 0x4841a0


// ------------------------------------------------------------------ //
// Internal functions.
// ------------------------------------------------------------------ //

// The SDK's quat_Slerp (impl_common.cpp and model.cpp have the same
// inline function). Interpolate between two rotations.
inline void quat_Slerp(DRotation *pDest, DRotation *pQ1, DRotation *pQ2, float t)
{
	DRotation rot1;
	float omega, cosom, sinom;
	float scale0, scale1;
	int i;

	cosom = pQ1->m_Spin*pQ2->m_Spin + pQ1->m_Vec.z*pQ2->m_Vec.z +
		pQ1->m_Vec.y*pQ2->m_Vec.y + pQ1->m_Vec.x*pQ2->m_Vec.x;

	// Use the shortest path.
	if (cosom < 0.0f)
	{
		cosom = -cosom;
		for (i=0; i < 4; i++)
			((float*)&rot1)[i] = -((float*)pQ2)[i];
	}
	else
	{
		rot1 = *pQ2;
	}

	if ((1.0 - cosom) > 0.00001f)
	{
		omega = (float)acos(cosom);
		sinom = (float)sin(omega);
		scale0 = (float)(sin((1.0 - t) * omega) / sinom);
		scale1 = (float)(sin(t * omega) / sinom);
	}
	else
	{
		// The rotations are almost the same: use a linear interpolation.
		scale0 = 1.0f - t;
		scale1 = t;
	}

	for (i=0; i < 4; i++)
		((float*)pDest)[i] = scale0*((float*)pQ1)[i] + scale1*((float*)&rot1)[i];
}


// ------------------------------------------------------------------ //
// Functions.
// ------------------------------------------------------------------ //

// Client 0x441280.
void pd_InitialServerUpdate(CClientShell *pShell, float gameTime)
{
	SHELL_CLIENTGAMETIME(pShell) = gameTime;
	SHELL_GAMETIMERSYNC(pShell) = pShell->m_pClientMgr->m_CurTime;

	dl_TieOff(SHELL_MOVINGOBJECTS(pShell));
	dl_TieOff(SHELL_ROTATINGOBJECTS(pShell));
}


// Client 0x4412b0.
// NEAR: same size; retail loads g_fServerPeriodMultiplier first and
// multiplies by the server period (fmul [ebx+0x34]); our compiler loads
// the period first. Both operand orders give the same result.
void pd_OnObjectMove(CClientShell *pShell, LTObject *pObject, DVector *pNewPos, BOOL bNew, BOOL bTeleport)
{
	ClientShellDE_t *pClientShell;
	ClientData *pData;

	pClientShell = pShell->m_pClientMgr->m_pClientShell;
	pData = &pObject->cd;

	if (g_bPrediction)
	{
		if (bNew || bTeleport || SHELL_SERVERPERIOD(pShell) == 0.0f)
		{
			// It's a new object.. just initialize it as nonmoving.
			dl_Remove(&pData->m_MovingLink);
			dl_TieOff(&pData->m_MovingLink);

			pData->m_fMoveTime = 0.0f;
			VEC_COPY(pData->m_LastUpdatePosServer, *pNewPos);

			// Just move it since we won't be interpolating its position.
			pClientShell->OnObjectMove(pClientShell, (HLOCALOBJ)pObject, bNew || bTeleport, pNewPos);
			cm_MoveObject(pShell->m_pClientMgr, pObject, pNewPos, TRUE);
		}
		else
		{
			// Put it in the moving object list.
			dl_Remove(&pData->m_MovingLink);
			dl_Insert(SHELL_MOVINGOBJECTS(pShell), &pData->m_MovingLink);

			VEC_COPY(pData->m_LastUpdatePosServer, *pNewPos);
			pData->m_fMoveTime = g_fServerPeriodMultiplier * SHELL_SERVERPERIOD(pShell);
		}
	}
	else
	{
		// Just move the object like normal.
		pClientShell->OnObjectMove(pClientShell, (HLOCALOBJ)pObject, bNew || bTeleport, pNewPos);
		cm_MoveObject(pShell->m_pClientMgr, pObject, pNewPos, TRUE);
		VEC_COPY(pData->m_LastUpdatePosServer, *pNewPos);
	}
}


// Client 0x441420.
// NEAR: same size; the operand order of g_fServerPeriodMultiplier *
// period is different (see pd_OnObjectMove).
void pd_OnObjectRotate(CClientShell *pShell, LTObject *pObject, DRotation *pNewRot, BOOL bNew, BOOL bSnap)
{
	ClientShellDE_t *pClientShell;
	ClientData *pData;

	pClientShell = pShell->m_pClientMgr->m_pClientShell;
	pData = &pObject->cd;

	if (g_bPrediction)
	{
		if (bNew || bSnap || SHELL_SERVERPERIOD(pShell) == 0.0f)
		{
			// It's a new object.. just initialize it as nonmoving.
			dl_Remove(&pData->m_RotatingLink);
			dl_TieOff(&pData->m_RotatingLink);

			pData->m_fRotTime = 0.0f;
			ROT_COPY(pData->m_rLastUpdateRotServer, *pNewRot);

			// Just snap it since we won't be interpolating its rotation.
			pClientShell->OnObjectRotate(pClientShell, (HLOCALOBJ)pObject, bNew || bSnap, pNewRot);
			cm_RotateObject(pShell->m_pClientMgr, pObject, pNewRot);
		}
		else
		{
			// Put it in the rotating object list.
			dl_Remove(&pData->m_RotatingLink);
			dl_Insert(SHELL_ROTATINGOBJECTS(pShell), &pData->m_RotatingLink);

			ROT_COPY(pData->m_rLastUpdateRotServer, *pNewRot);
			pData->m_fRotTime = g_fServerPeriodMultiplier * SHELL_SERVERPERIOD(pShell);
		}
	}
	else
	{
		// Just rotate the object like normal.
		pClientShell->OnObjectRotate(pClientShell, (HLOCALOBJ)pObject, bNew || bSnap, pNewRot);
		cm_RotateObject(pShell->m_pClientMgr, pObject, pNewRot);
	}
}


// Client 0x441590.
void pd_Update(CClientShell *pShell)
{
	ClientShellDE_t *pClientShell;
	float timeDelta, curTime;
	DLink *pCur;
	LTObject *pObj;
	DVector newPos;
	float fTimeLeft, fParam;
	DRotation rRot;

	pClientShell = pShell->m_pClientMgr->m_pClientShell;
	if (!g_bPrediction)
		return;

	// Figure out the delta..
	curTime = pShell->m_pClientMgr->m_CurTime;
	timeDelta = curTime;
	timeDelta -= SHELL_GAMETIMERSYNC(pShell);
	if (timeDelta < 0.0f)
		timeDelta = 0.0f;

	SHELL_CLIENTGAMETIME(pShell) += timeDelta;
	SHELL_GAMETIMERSYNC(pShell) = curTime;

	// Interpolate movement of each object.
	pCur = SHELL_MOVINGOBJECTS(pShell)->m_pNext;
	while (pCur != SHELL_MOVINGOBJECTS(pShell))
	{
		pObj = (LTObject*)pCur->m_pData;
		pCur = pCur->m_pNext;

		fTimeLeft = DMIN(pObj->cd.m_fMoveTime, timeDelta);

		fParam = fTimeLeft / pObj->cd.m_fMoveTime;
		VEC_LERP(newPos, pObj->m_Pos, pObj->cd.m_LastUpdatePosServer, fParam);

		pClientShell->OnObjectMove(pClientShell, (HLOCALOBJ)pObj, FALSE, &newPos);
		cm_MoveObject(pShell->m_pClientMgr, pObj, &newPos, TRUE);

		pObj->cd.m_fMoveTime -= fTimeLeft;
		if (pObj->cd.m_fMoveTime <= 0.0f)
		{
			VEC_COPY(pObj->cd.m_LastUpdatePosServer, pObj->m_Pos);
			pObj->cd.m_fMoveTime = 0.0f;
			dl_Remove(&pObj->cd.m_MovingLink);
			dl_TieOff(&pObj->cd.m_MovingLink);
		}
	}

	// Interpolate rotation of each object.
	pCur = SHELL_ROTATINGOBJECTS(pShell)->m_pNext;
	while (pCur != SHELL_ROTATINGOBJECTS(pShell))
	{
		pObj = (LTObject*)pCur->m_pData;
		pCur = pCur->m_pNext;

		fTimeLeft = DMIN(pObj->cd.m_fRotTime, timeDelta);

		fParam = fTimeLeft / pObj->cd.m_fRotTime;
		quat_Slerp(&rRot, &pObj->m_Rotation, &pObj->cd.m_rLastUpdateRotServer, fParam);

		pClientShell->OnObjectRotate(pClientShell, (HLOCALOBJ)pObj, FALSE, &rRot);
		cm_RotateObject(pShell->m_pClientMgr, pObj, &rRot);

		pObj->cd.m_fRotTime -= fTimeLeft;
		if (pObj->cd.m_fRotTime <= 0.0f)
		{
			ROT_COPY(pObj->cd.m_rLastUpdateRotServer, pObj->m_Rotation);
			pObj->cd.m_fRotTime = 0.0f;
			dl_Remove(&pObj->cd.m_RotatingLink);
			dl_TieOff(&pObj->cd.m_RotatingLink);
		}
	}
}
