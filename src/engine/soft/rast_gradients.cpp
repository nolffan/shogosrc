// rast_gradients.cpp -- the base class of the rasterizer gradients.
//
// soft.ren 0x10007730 .. 0x10007780: 3 functions, 80 bytes.
//
// CGradients (rast_spans.h): only a virtual destructor.
//
// Evidence: The vtable .data 0x10037900. The constructors of
// CAffineGradients and CPerspGradients call CGradients::CGradients and
// do not inline it: thus it is in a different object. The /Qip order:
// the scalar deleting destructor comes first.
//
// Related source: Blood II SOFT.REN (the same code); Chris Hecker's
// texture mappers (Game Developer, 1995-96)
//
// Functions (retail address, size, name):
//   0x10007730    48  CGradients::`scalar deleting destructor'
//   0x10007760    16  CGradients::CGradients
//   0x10007770    16  CGradients::~CGradients


// Includes...

#include "rast_spans.h"


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	CGradients::CGradients   [0x10007760]
// ----------------------------------------------------------------------- //

CGradients::CGradients()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CGradients::~CGradients   [0x10007770]
// ----------------------------------------------------------------------- //

CGradients::~CGradients()
{
}
