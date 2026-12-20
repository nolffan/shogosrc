//------------------------------------------------------------------
//
//	FILE	  : polygrid.cpp
//
//	PURPOSE	  : The data and the index list of a poly grid.
//
//	NOTE	  : Client.exe 0x4410f0..0x441270 (2 functions). The
//              survey gives this range to render.cpp. The LithTech
//              3.x engine has the same code (client/src/polygrid.cpp:
//              pg_Init, pg_Term). The alphabetical link order puts
//              the file between particlesystem.cpp and predict.cpp.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "de_objects.h"


// ------------------------------------------------------------------ //
// Defined in other files (to headers at integration)
// ------------------------------------------------------------------ //

// de_memory.cpp. Client 0x41b880: dalloc, then memset 0.
void*	dalloc_z(unsigned long size);


void pg_Term(LTPolyGrid *pGrid);


// Client 0x4410f0 (3.x: pg_Init). With bHalfTriangles, each square of
// the grid has one triangle, not two.
DBOOL pg_Setup(LTPolyGrid *pGrid, DDWORD width, DDWORD height, BOOL bHalfTriangles)
{
	DDWORD xSize, ySize, x, y;
	DDWORD nTrisPerSquare;
	D_WORD *pIndexPos;
	DDWORD upperLeftIndex;

	pg_Term(pGrid);

	if (width < 2 || height < 2)
		return FALSE;
	else if (width*height > 65000)
		return FALSE;

	pGrid->m_Data = (char*)dalloc_z(width*height);

	// Setup the index list.
	xSize = width - 1;
	ySize = height - 1;

	nTrisPerSquare = bHalfTriangles ? 1 : 2;
	pGrid->m_nTris = nTrisPerSquare * ySize * xSize;
	pGrid->m_nIndices = pGrid->m_nTris * 3;
	pGrid->m_Indices = (D_WORD*)dalloc(sizeof(D_WORD) * pGrid->m_nIndices);

	for (y=0; y < ySize; y++)
	{
		pIndexPos = &pGrid->m_Indices[y * xSize * nTrisPerSquare * 3];
		upperLeftIndex = y * width;

		for (x=0; x < xSize; x++)
		{
			*pIndexPos++ = (D_WORD)(upperLeftIndex+width+1);
			*pIndexPos++ = (D_WORD)(upperLeftIndex+1);
			*pIndexPos++ = (D_WORD)(upperLeftIndex);

			if (!bHalfTriangles)
			{
				*pIndexPos++ = (D_WORD)(upperLeftIndex+width);
				*pIndexPos++ = (D_WORD)(upperLeftIndex+width+1);
				*pIndexPos++ = (D_WORD)(upperLeftIndex);
			}

			++upperLeftIndex;
		}
	}

	pGrid->m_Width = width;
	pGrid->m_Height = height;
	return TRUE;
}


// Client 0x441230.
void pg_Term(LTPolyGrid *pGrid)
{
	if (pGrid->m_Data)
	{
		dfree(pGrid->m_Data);
		pGrid->m_Data = DNULL;
	}

	if (pGrid->m_Indices)
	{
		dfree(pGrid->m_Indices);
		pGrid->m_Indices = DNULL;
	}
}
