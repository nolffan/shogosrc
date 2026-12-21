// rast_affgrad.cpp -- the affine gradients of the rasterizer.
//
// soft.ren 0x10007780 .. 0x10007b70: 6 functions (with 2 EH handlers),
// 1008 bytes.
//
// CAffineGradients (rast_spans.h). Setup calculates u, v and the light
// (16.16 fixed point) at the vertices and their steps in x and y. The
// code is that of Chris Hecker's gradients, with integer values.
//
// Evidence: The vtable .data 0x10037910. The .data1 pool 0x10063a80 ..
// 0x10063adf (the FuncInfo of the constructor and the destructor, then
// the constants of Setup) ends on a 16-byte boundary. The .bss
// 0x1003cc70 .. 0x1003cc7f is used only here.
//
// Related source: Blood II SOFT.REN (the same code); Chris Hecker's
// texture mappers (Game Developer, 1995-96)
//
// Functions (retail address, size, name):
//   0x10007780    48  CAffineGradients::`scalar deleting destructor'
//   0x100077b0   112  CAffineGradients::CAffineGradients (EH)
//   0x10007820    16  EH handler of 0x100077b0
//   0x10007830   128  CAffineGradients::~CAffineGradients (EH)
//   0x100078b0    16  EH handler of 0x10007830
//   0x100078c0   688  CAffineGradients::Setup


// Includes...

#include "rast_spans.h"


// Globals... (.bss is in the reverse order of definition)

float			g_AffX12;		// 0x1003cc7c
float			g_AffX02;		// 0x1003cc78
float			g_AffY12;		// 0x1003cc74
float			g_AffY02;		// 0x1003cc70


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	CAffineGradients::CAffineGradients   [0x100077b0]
// ----------------------------------------------------------------------- //

CAffineGradients::CAffineGradients()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CAffineGradients::~CAffineGradients   [0x10007830]
// ----------------------------------------------------------------------- //

CAffineGradients::~CAffineGradients()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CAffineGradients::Setup   [0x100078c0]
//	NEAR: 672 against 688 bytes. Retail stores the four globals after
//				the loop and loads them again; ours keeps them on the x87 stack.
//				Tried: the globals static, as static locals, as one array
//				float[4] (the .bss order agrees with it), the array through
//				a pointer local.
// ----------------------------------------------------------------------- //

void CAffineGradients::Setup(SpanVert *pVerts)
{
	int i;
	float oneOverdX, oneOverdY;

	oneOverdX = 1.0f / Fixed28_4ToFloat(
		Fixed28_4Mul(pVerts[1].X - pVerts[2].X, pVerts[0].Y - pVerts[2].Y) -
		Fixed28_4Mul(pVerts[0].X - pVerts[2].X, pVerts[1].Y - pVerts[2].Y));
	oneOverdY = -oneOverdX;

	for(i=0; i < 3; i++)
	{
		aU[i] = (long)(pVerts[i].U * 65536.0f);
		aV[i] = (long)(pVerts[i].V * 65536.0f);
		aZ[i] = (long)(pVerts[i].Z * 65536.0f);
	}

	g_AffY02 = Fixed28_4ToFloat(pVerts[0].Y - pVerts[2].Y);
	g_AffY12 = Fixed28_4ToFloat(pVerts[1].Y - pVerts[2].Y);
	g_AffX02 = Fixed28_4ToFloat(pVerts[0].X - pVerts[2].X);
	g_AffX12 = Fixed28_4ToFloat(pVerts[1].X - pVerts[2].X);

	dUdX = (long)(oneOverdX * ((aU[1] - aU[2]) * g_AffY02 - (aU[0] - aU[2]) * g_AffY12));
	dUdY = (long)(oneOverdY * ((aU[1] - aU[2]) * g_AffX02 - (aU[0] - aU[2]) * g_AffX12));
	dVdX = (long)(oneOverdX * ((aV[1] - aV[2]) * g_AffY02 - (aV[0] - aV[2]) * g_AffY12));
	dVdY = (long)(oneOverdY * ((aV[1] - aV[2]) * g_AffX02 - (aV[0] - aV[2]) * g_AffX12));
	dZdX = (long)(oneOverdX * ((aZ[1] - aZ[2]) * g_AffY02 - (aZ[0] - aZ[2]) * g_AffY12));
	dZdY = (long)(oneOverdY * ((aZ[1] - aZ[2]) * g_AffX02 - (aZ[0] - aZ[2]) * g_AffX12));
}
