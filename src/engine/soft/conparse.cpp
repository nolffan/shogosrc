// conparse.cpp -- string and bit helpers.
//
// soft.ren 0x10004d90 .. 0x10004e10: 2 functions, 128 bytes.
//
// MyStrUpr and CountBits.
//
// Evidence: The same pair as d3d.ren conparse.cpp (0x10010390).
//
// Related source: d3d.ren conparse.cpp; PH conparse.cpp
//
// Functions (retail address, size, name):
//   0x10004d90    96  MyStrUpr
//   0x10004df0    32  CountBits


// Includes...

#include <windows.h>
#include <string.h>
#include <ctype.h>


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	MyStrUpr   [0x10004d90]
//
// NEAR: the same instructions. Retail encodes the address of the
// character as "lea ebx,[ebp+esi*1+0]" (4 bytes, i as the base); ours
// is "lea ebx,[esi+ebp*1]" (3 bytes). Tried: i[pStr], *(i+pStr), int,
// unsigned int and WORD counters, no cast. The test build of the toolchain
// survey has the same difference.
// ----------------------------------------------------------------------- //

void MyStrUpr(char *pStr)
{
	unsigned long i;

	for(i=0; i < strlen(pStr); i++)
		pStr[i] = (char)toupper(pStr[i]);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CountBits   [0x10004df0]
//
// The counters are int here. d3d.ren (icl 2.4) has WORD counters for
// the same source: the soft.ren code counts from -32 to 0 in edx.
// ----------------------------------------------------------------------- //

unsigned long CountBits(unsigned long val)
{
	int i, count;

	count = 0;
	for(i=0; i < 32; i++)
	{
		if(val & 1)
			++count;

		val >>= 1;
	}

	return(count);
}
