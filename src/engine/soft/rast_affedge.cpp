// rast_affedge.cpp -- the edge of the affine rasterizer.
//
// soft.ren 0x100096f0 .. 0x10009c60: 5 functions, 1392 bytes.
//
// CAffineEdge (rast_spans.h). Setup is the constructor of Chris Hecker's
// edge class (the DDA of x with Ceil28_4 and FloorDivMod) with u, v and
// the light in 16.16 fixed point. SetupXY does only the DDA.
//
// Evidence: The vtable .data 0x10037950. The .bss 0x1003cd70 ..
// 0x1003cd8f (the statics of the two functions) is used only here. The
// pool .data1 0x10063cd0.
//
// Related source: Blood II SOFT.REN (the same code); Chris Hecker's
// texture mappers (Game Developer, 1995-96)
//
// Functions (retail address, size, name):
//   0x100096f0    48  CAffineEdge::`scalar deleting destructor'
//   0x10009720    16  CAffineEdge::CAffineEdge
//   0x10009730    16  CAffineEdge::~CAffineEdge
//   0x10009740   544  CAffineEdge::SetupXY
//   0x10009960   768  CAffineEdge::Setup


// Includes...

#include "rast_spans.h"


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	CAffineEdge::CAffineEdge   [0x10009720]
// ----------------------------------------------------------------------- //

CAffineEdge::CAffineEdge()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CAffineEdge::~CAffineEdge   [0x10009730]
// ----------------------------------------------------------------------- //

CAffineEdge::~CAffineEdge()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CAffineEdge::SetupXY   [0x10009740]
//
//	PURPOSE:	Sets up the x DDA of the edge from pVerts[top] to
//				pVerts[bottom]. The gradients are not used.
// ----------------------------------------------------------------------- //

void CAffineEdge::SetupXY(CAffineGradients &gradients, SpanVert *pVerts,
	int top, int bottom)
{
	static long dM, initialNumerator, dN;
	long yEnd;

	Y = Ceil28_4(pVerts[top].Y);
	yEnd = Ceil28_4(pVerts[bottom].Y);
	Height = yEnd - Y;

	if(Height > 0)
	{
		dN = pVerts[bottom].Y - pVerts[top].Y;
		dM = pVerts[bottom].X - pVerts[top].X;

		initialNumerator = dM*16*Y - dM*pVerts[top].Y + dN*pVerts[top].X - 1 + dN*16;
		FloorDivMod(initialNumerator, dN*16, X, ErrorTerm);
		FloorDivMod(dM*16, dN*16, XStep, Numerator);
		Denominator = dN*16;
	}
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CAffineEdge::Setup   [0x10009960]
//	NEAR: same size. The frame is 0x34 against 0x3c, and the .bss order of
//				the static locals differs (retail: yPrestep, xPrestep, dN,
//				initialNumerator, dM).
//
//	PURPOSE:	Sets up the edge from pVerts[top] to pVerts[bottom] and
//				the values of u, v and the light at its first line.
// ----------------------------------------------------------------------- //

void CAffineEdge::Setup(CAffineGradients &gradients, SpanVert *pVerts,
	int top, int bottom)
{
	static long dM, initialNumerator, dN;
	static float xPrestep, yPrestep;
	long yEnd;

	Y = Ceil28_4(pVerts[top].Y);
	yEnd = Ceil28_4(pVerts[bottom].Y);
	Height = yEnd - Y;

	if(Height > 0)
	{
		dN = pVerts[bottom].Y - pVerts[top].Y;
		dM = pVerts[bottom].X - pVerts[top].X;

		initialNumerator = dM*16*Y - dM*pVerts[top].Y + dN*pVerts[top].X - 1 + dN*16;
		FloorDivMod(initialNumerator, dN*16, X, ErrorTerm);
		FloorDivMod(dM*16, dN*16, XStep, Numerator);
		Denominator = dN*16;

		yPrestep = Fixed28_4ToFloat(Y*16 - pVerts[top].Y);
		xPrestep = Fixed28_4ToFloat(X*16 - pVerts[top].X);

		U = (long)(gradients.aU[top] + yPrestep*gradients.dUdY + xPrestep*gradients.dUdX);
		UStep = XStep*gradients.dUdX + gradients.dUdY;
		UStepExtra = gradients.dUdX;

		V = (long)(gradients.aV[top] + yPrestep*gradients.dVdY + xPrestep*gradients.dVdX);
		VStep = XStep*gradients.dVdX + gradients.dVdY;
		VStepExtra = gradients.dVdX;

		Z = (long)(gradients.aZ[top] + yPrestep*gradients.dZdY + xPrestep*gradients.dZdX);
		ZStep = XStep*gradients.dZdX + gradients.dZdY;
		ZStepExtra = gradients.dZdX;
	}
}
