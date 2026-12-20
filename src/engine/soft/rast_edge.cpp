// rast_edge.cpp -- the base class of the perspective edge.
//
// soft.ren 0x100096a0 .. 0x100096f0: 3 functions, 80 bytes.
//
// CEdge (rast_spans.h): only a virtual destructor.
//
// Evidence: The vtable .data 0x10037940. The constructor of CPerspEdge
// calls CEdge::CEdge and does not inline it: thus it is in a different
// object. The /Qip order: the scalar deleting destructor comes first.
//
// Related source: Blood II SOFT.REN (the same code)
//
// Functions (retail address, size, name):
//   0x100096a0    48  CEdge::`scalar deleting destructor'
//   0x100096d0    16  CEdge::CEdge
//   0x100096e0    16  CEdge::~CEdge


// Includes...

#include "rast_spans.h"


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	CEdge::CEdge   [0x100096d0]
// ----------------------------------------------------------------------- //

CEdge::CEdge()
{
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CEdge::~CEdge   [0x100096e0]
// ----------------------------------------------------------------------- //

CEdge::~CEdge()
{
}
