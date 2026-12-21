// rast_perspgrad.cpp -- the perspective gradients of the rasterizer.
//
// soft.ren 0x10007b70 .. 0x10008080: 7 functions (with 2 EH handlers),
// 1296 bytes.
//
// CPerspGradients (rast_spans.h). Setup calculates 1/z, u/z and v/z
// (floats) and the light (16.16 fixed point) at the vertices and their
// steps in x and y. The code is that of Chris Hecker's gradients_fl_fl.
//
// Evidence: The vtable .data 0x10037920. The .data1 pool 0x10063ae0 ..
// 0x10063b4f (the FuncInfo of the constructor and the destructor, then
// the constants). The .bss 0x1003cc80 .. 0x1003cca3 is used only here.
// GetEdgeRound has a register entry (/Qip).
//
// Related source: Blood II SOFT.REN (the same code); Chris Hecker's
// texture mappers (Game Developer, 1995-96)
//
// Functions (retail address, size, name):
//   0x10007b70    48  CPerspGradients::`scalar deleting destructor'
//   0x10007ba0   112  CPerspGradients::CPerspGradients (EH)
//   0x10007c10    16  EH handler of 0x10007ba0
//   0x10007c20   128  CPerspGradients::~CPerspGradients (EH)
//   0x10007ca0    16  EH handler of 0x10007c20
//   0x10007cb0   128  CPerspGradients::GetEdgeRound (register entry 0x10007cb4)
//   0x10007d30   848  CPerspGradients::Setup


// Includes...

#include "rast_spans.h"


// Globals... (.bss is in the reverse order of definition)

float			g_PerspY02;			// 0x1003cca0
float			g_PerspdZdY;		// 0x1003cc9c
float			g_PerspdZdX;		// 0x1003cc98
float			g_PerspX12;			// 0x1003cc94
float			g_PerspY12;			// 0x1003cc90
float			g_PerspX02;			// 0x1003cc8c
float			g_PerspZ[3];		// 0x1003cc80


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	CPerspGradients::CPerspGradients   [0x10007ba0]
// ----------------------------------------------------------------------- //

CPerspGradients::CPerspGradients()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CPerspGradients::~CPerspGradients   [0x10007c20]
// ----------------------------------------------------------------------- //

CPerspGradients::~CPerspGradients()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CPerspGradients::GetEdgeRound   [0x10007cb0]
//
//	PURPOSE:	Gives the rounding value of u/z (or v/z) for the edge
//				direction: 0x8000 if the value increases, else 0x7fff.
// ----------------------------------------------------------------------- //

void CPerspGradients::GetEdgeRound(long *pRound, float dUdX, float dUdY,
	float uOverZ, float oneOverZ)
{
	float test;

	test = oneOverZ * dUdX - uOverZ * dOneOverZdX;
	if(test > 0.0f)
	{
		*pRound = 0x8000;
	}
	else if(test < 0.0f)
	{
		*pRound = 0x7fff;
	}
	else
	{
		if(oneOverZ * dUdY - uOverZ * dOneOverZdY >= 0.0f)
			*pRound = 0x8000;
		else
			*pRound = 0x7fff;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CPerspGradients::Setup   [0x10007d30]
//	NEAR: 816 against 848 bytes (x87 schedule). icl unrolls the vertex
//				loop in both. Retail mixes the copies of vertex 0 and
//				vertex 1 (it reads vertex 1 before it writes the values of
//				vertex 0); ours does the copies one after the other.
//				Tried, no change or worse: a local for OneOverZ, a pointer
//				to the vertex, g_PerspZ first or in a second loop,
//				aZ from g_PerspZ, const SpanVert *, /Oa and /Ow,
//				0.0f - oneOverdX (retail: fsubr 0.0f; ours too).
// ----------------------------------------------------------------------- //

void CPerspGradients::Setup(SpanVert *pVerts)
{
	int i;
	float oneOverdX;
	double oneOverdY;

	oneOverdX = 1.0f / Fixed28_4ToFloat(
		Fixed28_4Mul(pVerts[1].X - pVerts[2].X, pVerts[0].Y - pVerts[2].Y) -
		Fixed28_4Mul(pVerts[0].X - pVerts[2].X, pVerts[1].Y - pVerts[2].Y));
	oneOverdY = -oneOverdX;

	for(i=0; i < 3; i++)
	{
		aOneOverZ[i] = pVerts[i].OneOverZ;
		aUOverZ[i] = pVerts[i].OneOverZ * pVerts[i].U;
		aVOverZ[i] = pVerts[i].OneOverZ * pVerts[i].V;
		aZ[i] = (long)(pVerts[i].Z * 65536.0f);
		g_PerspZ[i] = pVerts[i].Z;
	}

	g_PerspY02 = Fixed28_4ToFloat(pVerts[0].Y - pVerts[2].Y);
	g_PerspY12 = Fixed28_4ToFloat(pVerts[1].Y - pVerts[2].Y);
	g_PerspX02 = Fixed28_4ToFloat(pVerts[0].X - pVerts[2].X);
	g_PerspX12 = Fixed28_4ToFloat(pVerts[1].X - pVerts[2].X);

	dOneOverZdX = oneOverdX * ((aOneOverZ[1] - aOneOverZ[2]) * g_PerspY02 - (aOneOverZ[0] - aOneOverZ[2]) * g_PerspY12);
	dOneOverZdY = oneOverdY * ((aOneOverZ[1] - aOneOverZ[2]) * g_PerspX02 - (aOneOverZ[0] - aOneOverZ[2]) * g_PerspX12);
	dUOverZdX = oneOverdX * ((aUOverZ[1] - aUOverZ[2]) * g_PerspY02 - (aUOverZ[0] - aUOverZ[2]) * g_PerspY12);
	dUOverZdY = oneOverdY * ((aUOverZ[1] - aUOverZ[2]) * g_PerspX02 - (aUOverZ[0] - aUOverZ[2]) * g_PerspX12);
	dVOverZdX = oneOverdX * ((aVOverZ[1] - aVOverZ[2]) * g_PerspY02 - (aVOverZ[0] - aVOverZ[2]) * g_PerspY12);
	dVOverZdY = oneOverdY * ((aVOverZ[1] - aVOverZ[2]) * g_PerspX02 - (aVOverZ[0] - aVOverZ[2]) * g_PerspX12);

	g_PerspdZdX = oneOverdX * ((g_PerspZ[1] - g_PerspZ[2]) * g_PerspY02 - (g_PerspZ[0] - g_PerspZ[2]) * g_PerspY12);
	dZdX = (long)(g_PerspdZdX * 65536.0f);
	g_PerspdZdY = oneOverdY * ((g_PerspZ[1] - g_PerspZ[2]) * g_PerspX02 - (g_PerspZ[0] - g_PerspZ[2]) * g_PerspX12);
	dZdY = (long)(g_PerspdZdY * 65536.0f);

	GetEdgeRound(&URound, dUOverZdX, dUOverZdY, aUOverZ[0], aOneOverZ[0]);
	GetEdgeRound(&VRound, dVOverZdX, dVOverZdY, aVOverZ[0], aOneOverZ[0]);
}
