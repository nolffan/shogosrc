// rast_perspedge.cpp -- the edge of the perspective rasterizer.
//
// soft.ren 0x10009c60 .. 0x1000a0b0: 6 functions (with 2 EH handlers),
// 1104 bytes.
//
// CPerspEdge (rast_spans.h). Setup is the constructor of Chris Hecker's
// edge class for gradients_fl_fl (1/z, u/z and v/z as floats), with the
// light in 16.16 fixed point.
//
// Evidence: The vtable .data 0x10037960. The constructor calls
// CEdge::CEdge (another object). The pool .data1 0x10063cf0 (the
// FuncInfo of the constructor and the destructor, then the constants).
//
// Related source: Blood II SOFT.REN (the same code); Chris Hecker's
// texture mappers (Game Developer, 1995-96)
//
// Functions (retail address, size, name):
//   0x10009c60    48  CPerspEdge::`scalar deleting destructor'
//   0x10009c90   112  CPerspEdge::CPerspEdge (EH)
//   0x10009d00    16  EH handler of 0x10009c90
//   0x10009d10   128  CPerspEdge::~CPerspEdge (EH)
//   0x10009d90    16  EH handler of 0x10009d10
//   0x10009da0   784  CPerspEdge::Setup


// Includes...

#include "rast_spans.h"


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	CPerspEdge::CPerspEdge   [0x10009c90]
// ----------------------------------------------------------------------- //

CPerspEdge::CPerspEdge()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CPerspEdge::~CPerspEdge   [0x10009d10]
// ----------------------------------------------------------------------- //

CPerspEdge::~CPerspEdge()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CPerspEdge::Setup   [0x10009da0]
//	NEAR: 736 against 784 bytes. Retail keeps dN*16 in a stack slot and
//				copies the arguments of FloorDivMod.
//				Tried: FloorDivMod that changes its argument (it made
//				CAffineEdge::Setup identical; here no change), FloorDivMod
//				as a static function (not inline), Denominator set before
//				the calls, a local for dN*16, shifts for "*16", static
//				locals as in CAffineEdge::Setup, a static initialNumerator,
//				four orders of the declarations.
//
//	PURPOSE:	Sets up the edge from pVerts[top] to pVerts[bottom] and
//				the values of 1/z, u/z, v/z and the light at its first
//				line.
// ----------------------------------------------------------------------- //

void CPerspEdge::Setup(CPerspGradients &gradients, SpanVert *pVerts,
	int top, int bottom)
{
	long yEnd, dM, dN, initialNumerator;
	float xPrestep, yPrestep;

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

		OneOverZ = gradients.aOneOverZ[top] + yPrestep*gradients.dOneOverZdY + xPrestep*gradients.dOneOverZdX;
		OneOverZStep = XStep*gradients.dOneOverZdX + gradients.dOneOverZdY;
		OneOverZStepExtra = gradients.dOneOverZdX;

		UOverZ = gradients.aUOverZ[top] + yPrestep*gradients.dUOverZdY + xPrestep*gradients.dUOverZdX;
		UOverZStep = XStep*gradients.dUOverZdX + gradients.dUOverZdY;
		UOverZStepExtra = gradients.dUOverZdX;

		VOverZ = gradients.aVOverZ[top] + yPrestep*gradients.dVOverZdY + xPrestep*gradients.dVOverZdX;
		VOverZStep = XStep*gradients.dVOverZdX + gradients.dVOverZdY;
		VOverZStepExtra = gradients.dVOverZdX;

		Z = (long)(gradients.aZ[top] + yPrestep*gradients.dZdY + xPrestep*gradients.dZdX);
		ZStep = XStep*gradients.dZdX + gradients.dZdY;
	}
}
