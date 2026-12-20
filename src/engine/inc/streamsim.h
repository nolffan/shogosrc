//------------------------------------------------------------------
//
//	FILE	  : streamsim.h
//
//	PURPOSE	  : The DStreams on a C library file and on memory
//              (shared/streamsim.cpp).
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (kernel/src/sys/win/streamsim.h).
//
//------------------------------------------------------------------

#ifndef __STREAMSIM_H__
#define __STREAMSIM_H__


	class DStream;


	// Client 0x460500, server 0x10029015. A stream on a file (fopen).
	// DNULL if the file does not open.
	DStream*	streamsim_Open(char *pFilename, char *pMode);

	// Client 0x460720 (server.dll does not have it). An empty memory
	// stream.
	DStream*	streamsim_MemStream();

	// Client 0x4609c0, server 0x100292f5. A memory stream with all the
	// data of a file. DNULL if the file does not open or read.
	DStream*	streamsim_OpenFile(char *pFilename);


#endif  // __STREAMSIM_H__
