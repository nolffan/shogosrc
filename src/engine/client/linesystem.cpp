//------------------------------------------------------------------
//
//	FILE	  : linesystem.cpp
//
//	PURPOSE	  : The ClientDE line system functions: GetNextLine,
//              GetLineInfo, SetLineInfo, AddLine, RemoveLine.
//
//	CREATED	  : Client.exe 0x4314f0..0x431b98 (Client.exe only).
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (client/src/linesystem.cpp). SPLIT.md gave this range
//              to lmessage.cpp. CLTClient::Init (Client 0x4071c3)
//              puts the five interface functions into ClientDE. The
//              file sorts between lasm.cpp and lmessage.cpp.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "de_objects.h"
#include "client_de.h"



// ------------------------------------------------------------------ //
// Internals.
// ------------------------------------------------------------------ //

inline void linesystem_CopyDELineToLSLine(DELine *pIn, LSLine *pFillIn)
{
	int i;

	for(i=0; i < 2; i++)
	{
		VEC_COPY(pFillIn->m_Points[i].m_Pos, pIn->m_Points[i].m_Pos);

		pFillIn->m_Points[i].r = pIn->m_Points[i].r;
		pFillIn->m_Points[i].g = pIn->m_Points[i].g;
		pFillIn->m_Points[i].b = pIn->m_Points[i].b;
		pFillIn->m_Points[i].a = pIn->m_Points[i].a;
	}
}


inline void linesystem_CopyLSLineToDELine(LSLine *pIn, DELine *pFillIn)
{
	int i;

	for(i=0; i < 2; i++)
	{
		VEC_COPY(pFillIn->m_Points[i].m_Pos, pIn->m_Points[i].m_Pos);

		pFillIn->m_Points[i].r = pIn->m_Points[i].r;
		pFillIn->m_Points[i].g = pIn->m_Points[i].g;
		pFillIn->m_Points[i].b = pIn->m_Points[i].b;
		pFillIn->m_Points[i].a = pIn->m_Points[i].a;
	}
}


inline void linesystem_ExtendBounds(LineSystem *pSystem, DVector *pPt)
{
	VEC_MIN(pSystem->m_MinPos, pSystem->m_MinPos, *pPt);
	VEC_MAX(pSystem->m_MaxPos, pSystem->m_MaxPos, *pPt);
}


// Client 0x431ac0 (the out-of-line copy that AddLine calls; SetLineInfo
// expands it).
inline void linesystem_CalcExtents(LineSystem *pSystem)
{
	DVector half;

	VEC_SUB(half, pSystem->m_MaxPos, pSystem->m_MinPos);
	VEC_MULSCALAR(half, half, 0.5f);
	VEC_ADD(pSystem->m_SystemCenter, pSystem->m_MinPos, half);
	pSystem->m_SystemRadius = VEC_MAG(half) + 1.0f;
}



// ------------------------------------------------------------------ //
// External functions.
// ------------------------------------------------------------------ //

// Client 0x4314f0.
HDELINE ci_GetNextLine(HLOCALOBJ hObj, HDELINE hPrev)
{
	LineSystem *pSystem;
	LSLine *pLine;

	pSystem = (LineSystem*)hObj;
	if(!pSystem || pSystem->m_ObjectType != OT_LINESYSTEM)
		return DNULL;

	if(hPrev)
	{
		pLine = (LSLine*)hPrev;

		if(pLine->m_pNext == &pSystem->m_LineHead)
			return DNULL;

		return (HDELINE)pLine->m_pNext;
	}
	else
	{
		if(pSystem->m_LineHead.m_pNext == &pSystem->m_LineHead)
			return DNULL;

		return (HDELINE)pSystem->m_LineHead.m_pNext;
	}
}


// Client 0x431540.
void ci_GetLineInfo(HDELINE hLine, DELine *pFillIn)
{
	LSLine *pLine;

	if(!hLine || !pFillIn)
		return;

	pLine = (LSLine*)hLine;
	linesystem_CopyLSLineToDELine(pLine, pFillIn);
}


// Client 0x4315a0.
void ci_SetLineInfo(HDELINE hLine, DELine *pInput)
{
	LSLine *pLine;

	if(!hLine || !pInput)
		return;

	pLine = (LSLine*)hLine;

	linesystem_CopyDELineToLSLine(pInput, pLine);

	linesystem_ExtendBounds(pLine->m_pSystem, &pLine->m_Points[0].m_Pos);
	linesystem_ExtendBounds(pLine->m_pSystem, &pLine->m_Points[1].m_Pos);
	linesystem_CalcExtents(pLine->m_pSystem);

	pLine->m_pSystem->m_bChanged = TRUE;
}


// Client 0x431850.
HDELINE ci_AddLine(HLOCALOBJ hObj, DELine *pInput)
{
	LSLine *pLine;
	LineSystem *pSystem;

	pSystem = (LineSystem*)hObj;
	if(!pSystem || !pInput || pSystem->m_ObjectType != OT_LINESYSTEM)
		return DNULL;

	pLine = (LSLine*)sb_Allocate(pSystem->m_pLineBank);
	pLine->m_pNext = &pSystem->m_LineHead;
	pLine->m_pPrev = pSystem->m_LineHead.m_pPrev;
	pLine->m_pPrev->m_pNext = pLine->m_pNext->m_pPrev = pLine;
	pLine->m_pSystem = pSystem;

	linesystem_CopyDELineToLSLine(pInput, pLine);
	linesystem_ExtendBounds(pSystem, &pLine->m_Points[0].m_Pos);
	linesystem_ExtendBounds(pSystem, &pLine->m_Points[1].m_Pos);
	linesystem_CalcExtents(pSystem);

	pSystem->m_bChanged = TRUE;
	return (HDELINE)pLine;
}


// Client 0x431b60.
void ci_RemoveLine(HLOCALOBJ hObj, HDELINE hLine)
{
	LSLine *pLine;
	LineSystem *pSystem;

	if(!hObj || !hLine)
		return;

	pLine = (LSLine*)hLine;
	pSystem = (LineSystem*)hObj;
	if(pSystem->m_ObjectType != OT_LINESYSTEM)
		return;

	pLine->m_pNext->m_pPrev = pLine->m_pPrev;
	pLine->m_pPrev->m_pNext = pLine->m_pNext;
	sb_Free(pSystem->m_pLineBank, pLine);
}
