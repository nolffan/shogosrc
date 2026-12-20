// conparse.cpp -- string and bit helpers.
//
// d3d.ren 0x10010390 .. 0x10010410: 2 functions, 128 bytes.
//
// MyStrUpr and CountBits.
//
// Evidence: The same pair as soft.ren and PH conparse.cpp.
//
// Related source: PH conparse.cpp
//
// Functions (retail address, size, name):
//   0x10010390    80  MyStrUpr
//   0x100103e0    48  CountBits


// Includes...

#include <windows.h>
#include <string.h>
#include <ctype.h>


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	MyStrUpr   [0x10010390]
// ----------------------------------------------------------------------- //

void MyStrUpr(char *pStr)
{
	unsigned long i;

	for(i=0; i < strlen(pStr); i++)
		pStr[i] = (char)toupper(pStr[i]);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	CountBits   [0x100103e0]
// ----------------------------------------------------------------------- //

unsigned long CountBits(unsigned long val)
{
	unsigned short i, count;

	count = 0;
	for(i=0; i < 32; i++)
	{
		if(val & 1)
			++count;

		val >>= 1;
	}

	return(count);
}
