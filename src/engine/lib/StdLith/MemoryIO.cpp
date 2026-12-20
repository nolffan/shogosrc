//------------------------------------------------------------------
//
//	FILE	  : MemoryIO.cpp
//
//	PURPOSE	  : Implements the CMemoryIO class.
//
//	CREATED	  : July 25 1996
//
//	COPYRIGHT : Microsoft 1996 All Rights Reserved
//
//------------------------------------------------------------------

// StdLith.lib member. Client.exe 0x4653d0..0x465653. The source is NOLF's
// stdlith/memoryio.cpp.

// Includes....
#include "MemoryIO.h"



// Retail: Client.exe 0x4653d0, server.dll 0x1002bc60
CMemoryIO::CMemoryIO()
{
	m_bRanOutOfMemory = FALSE;
	m_Pos = 0;
	m_Data.SetCacheSize( 200 );
}



// Retail: Client.exe 0x465460, server.dll 0x1002bcf0
BOOL CMemoryIO::Write( void *pBlock, DWORD blockSize )
{
	DWORD		i, initialSize;

	
	initialSize = m_Data.GetSize();
	if( (m_Pos+blockSize) > initialSize )
	{
		for( i=0; i < ((m_Pos+blockSize)-initialSize); i++ )
		{
			if( !m_Data.Append(0) )
			{
				m_bRanOutOfMemory = TRUE;
				MaybeThrowIOException( MoWriteError );
				return FALSE;
			}
		}
	}

	memcpy( &(m_Data.GetArray()[m_Pos]), pBlock, blockSize );
	m_Pos += blockSize;
	
	return TRUE;
}


// Retail: Client.exe 0x4655b0, server.dll 0x1002be40
BOOL CMemoryIO::Read( void *pBlock, DWORD blockSize )
{
	if( (m_Pos+blockSize) > m_Data.GetSize() )
	{
		MaybeThrowIOException( MoReadError );
		return FALSE;
	}

	memcpy( pBlock, &(m_Data.GetArray()[m_Pos]), blockSize );
	m_Pos += blockSize;
	
	return TRUE;		
}


// Retail: Client.exe 0x465610, server.dll 0x1002bea0
DWORD CMemoryIO::GetCurPos()
{
	return m_Pos;
}

// Retail: Client.exe 0x465620, server.dll 0x1002beb0
DWORD CMemoryIO::GetLen()
{
	return m_Data.GetSize();
}

// Retail: Client.exe 0x465630, server.dll 0x1002bec0
BOOL CMemoryIO::SeekTo( DWORD pos )
{
	if( pos > m_Data.GetSize() )
	{
		MaybeThrowIOException( MoSeekError );
		return FALSE;
	}

	m_Pos = pos;
	return TRUE;
}


// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
void CMemoryIO::Clear()
{
	m_Data.Term();
	m_Pos=0;
	m_bRanOutOfMemory = FALSE;
}
