//------------------------------------------------------------------
//
//	FILE	  : load_pcx.cpp
//
//	PURPOSE	  : The PCX loader: it loads an 8-bit PCX file into a
//              LoadedBitmap.
//
//	NOTE	  : Client.exe only: 0x433640..0x4337cf (2 functions).
//              Not in the survey's table: found by header agent D.
//              The name is from the LithTech 3.x engine
//              (kernel/src/sys/win/load_pcx.cpp).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "load_pcx.h"


// Client 0x433640.
LoadedBitmap* pcx_Create(DStream *pStream)
{
	PCXHeader pcxHdr;
	LoadedBitmap *pBitmap;
	DBYTE *pDestBuffer, *pDestPos;
	int width, height;
	int bytesLeft, nInSpan, i, y;
	DBYTE temp;
	unsigned long curPos;


	// Read in the header.
	pStream->Read(&pcxHdr, sizeof(pcxHdr));
	if(pcxHdr.m_BitsPerPixel != 8 || pcxHdr.m_Planes != 1)
		return NULL;

	width = (pcxHdr.m_X1 - pcxHdr.m_X0 + 1);
	height = (pcxHdr.m_Y1 - pcxHdr.m_Y0 + 1);

#ifdef LITHTECH_MODERN
	// M-B32 (docs/MODERN.md): a bad size, or no memory, is not a bitmap.
	if(pStream->ErrorStatus() != DE_OK || width <= 0 || height <= 0 || width > 16384 || height > 16384)
		return NULL;
#endif

	pBitmap = (LoadedBitmap*)dalloc((sizeof(LoadedBitmap) - 1) + width*height);
#ifdef LITHTECH_MODERN
	if(!pBitmap)
		return NULL;

#endif
	pBitmap->m_Width = width;
	pBitmap->m_Height = height;
	pBitmap->m_Pitch = width;

	// Read in the palette (the last 768 bytes).
	pStream->GetPos(&curPos);
	{
		unsigned long len;

		pStream->GetLen(&len);
		pStream->SeekTo(len - 768);
	}
	pStream->Read(pBitmap->m_Palette, sizeof(pBitmap->m_Palette));
	pStream->SeekTo(curPos);

	// Uncompress!
	pDestBuffer = pBitmap->m_Data;
	if(pDestBuffer)
	{
		for(y=0; y < height; y++)
		{
			pDestPos = &pDestBuffer[y * pBitmap->m_Pitch];

			bytesLeft = pcxHdr.m_BytesPerLine;
			while(bytesLeft > 0)
			{
				pStream->Read(&temp, 1);
				if((temp & 0xC0) == 0xC0)
				{
					nInSpan = temp & 0x3F;
					pStream->Read(&temp, 1);

#ifdef LITHTECH_MODERN
					// M-B32: a line in the file can be longer than the
					// width of the picture (a fill byte, or a bad file).
					for(i=0; i < nInSpan; i++, pDestPos++)
					{
						if(pDestPos < &pDestBuffer[y * pBitmap->m_Pitch + width])
							*pDestPos = temp;
					}
#else
					for(i=0; i < nInSpan; i++)
						*pDestPos++ = temp;
#endif

					bytesLeft -= nInSpan;
				}
				else
				{
#ifdef LITHTECH_MODERN
					if(pDestPos < &pDestBuffer[y * pBitmap->m_Pitch + width])
						*pDestPos = temp;
					pDestPos++;
					bytesLeft--;
#else
					*pDestPos++ = temp;
					bytesLeft--;
#endif
				}
			}
		}
	}

	if(pStream->ErrorStatus() != DE_OK)
	{
		dfree(pBitmap);
		return NULL;
	}

	return pBitmap;
}


// Client 0x4337c0.
void pcx_Destroy(LoadedBitmap *pBitmap)
{
	if(pBitmap)
		dfree(pBitmap);
}
