//------------------------------------------------------------------
//
//	FILE	  : ftbase.h
//
//	PURPOSE	  : The packet ids of the file transfer (ftclient.cpp,
//              ftserv.cpp). The id is byte 0 of the packet data.
//
//	NOTE	  : The names are from the LithTech 3.x engine
//              (shared/src/ftbase.h). The values are the same in
//              Shogo (Client 0x42204c, 0x4220f9, 0x42291c, 0x4229f7).
//
//------------------------------------------------------------------

#ifndef __FTBASE_H__
#define __FTBASE_H__


	// The server sends this many data blocks, then waits for a
	// CTS_DATARECEIVED (Client 0x422b55).
	#define NUM_UNVERIFIED_BLOCKS	6

	#define PACKETID_FTBASE			50

	// Server to client: file descriptions (D_WORD file ID, DDWORD
	// file size, the file name).
	#define STC_FILEDESC			(PACKETID_FTBASE+0)

	// Server to client: start a file transfer (not used here).
	#define STC_STARTTRANSFER		(PACKETID_FTBASE+1)

	// Server to client: stop the current file transfer.
	#define STC_CANCELFILETRANSFER	(PACKETID_FTBASE+2)

	// Server to client: a block of file data.
	#define STC_FILEBLOCK			(PACKETID_FTBASE+3)

	// Client to server: a D_WORD file ID for each file. The high bit
	// is set if the client has the file.
	#define CTS_FILESTATUS			(PACKETID_FTBASE+4)

	// Client to server: the data blocks came in.
	#define CTS_DATARECEIVED		(PACKETID_FTBASE+6)


#endif  // __FTBASE_H__
