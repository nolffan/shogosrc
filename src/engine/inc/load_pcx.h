//------------------------------------------------------------------
//
//	FILE	  : load_pcx.h
//
//	PURPOSE	  : The PCX loader (client/load_pcx.cpp): it loads an
//              8-bit PCX file into a LoadedBitmap.
//
//	NOTE	  : The file name and the function names are from the
//              LithTech 3.x engine (kernel/src/sys/win/load_pcx.h).
//              LithTech 1.0 has only 8-bit palettized PCX files and
//              one allocation for the header and the pixels.
//
//------------------------------------------------------------------

#ifndef __LOAD_PCX_H__
#define __LOAD_PCX_H__


	// Includes....
	#include "bdefs.h"


	// The header of a PCX file (128 bytes; names ours).
	struct PCXHeader
	{
		DBYTE		m_Manufacturer;		// +0x00
		DBYTE		m_Version;			// +0x01
		DBYTE		m_Encoding;			// +0x02
		DBYTE		m_BitsPerPixel;		// +0x03 (Client 0x433660: must be 8)
		short		m_X0, m_Y0;			// +0x04
		short		m_X1, m_Y1;			// +0x08
		short		m_HRes, m_VRes;		// +0x0c
		DBYTE		m_Palette[48];		// +0x10
		DBYTE		m_Reserved;			// +0x40
		DBYTE		m_Planes;			// +0x41 (Client 0x43366b: must be 1)
		short		m_BytesPerLine;		// +0x42 (Client 0x433721)
		short		m_PaletteInfo;		// +0x44
		DBYTE		m_Filler[58];		// +0x46
	};

	typedef char __check_PCXHeader[(sizeof(PCXHeader) == 0x80) ? 1 : -1];


	// A loaded bitmap: one dalloc block with the header and the pixels.
	struct LoadedBitmap
	{
		DDWORD		m_Width;			// +0x00
		DDWORD		m_Height;			// +0x04
		DDWORD		m_Pitch;			// +0x08 bytes for each line
		DBYTE		m_Palette[256][3];	// +0x0c R, G, B
		DBYTE		m_Data[1];			// +0x30c 8-bit indices
	};

	typedef char __check_LoadedBitmap[(sizeof(LoadedBitmap) == 0x310) ? 1 : -1];


	LoadedBitmap*	pcx_Create(DStream *pStream);		// Client 0x433640
	void			pcx_Destroy(LoadedBitmap *pBitmap);	// Client 0x4337c0


#endif  // __LOAD_PCX_H__
