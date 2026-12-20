//------------------------------------------------------------------
//
//	FILE	  : AbstractIO.cpp
//
//	PURPOSE	  : Implements the CAbstractFileIO class.
//
//	CREATED	  : November 12 1996
//
//	COPYRIGHT : Microsoft 1996 All Rights Reserved
//
//------------------------------------------------------------------

// StdLith.lib member. Client.exe 0x465660..0x4656ab. The source is NOLF's
// stdlith/abstractio.cpp.

// Includes....
#include "AbstractIO.h"


// Retail: Client.exe 0x465660, server.dll 0x1002bf10
CAbstractIO::CAbstractIO()
{
	m_bExceptionsEnabled = TRUE;
}


// Retail: Client.exe 0x465670, server.dll 0x1002bf20
CAbstractIO::~CAbstractIO()
{
}


// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
void CAbstractIO::EnableExceptions( BOOL bEnable )
{
	m_bExceptionsEnabled = bEnable;
}


// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
BOOL CAbstractIO::IsExceptionsEnabled()
{
	return m_bExceptionsEnabled;
}


// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
BOOL CAbstractIO::WriteString( char *pStr )
{
	WORD	len = (WORD)strlen(pStr);
	
	if( !Write(&len, sizeof(len)) )
		return FALSE;

	return Write( pStr, len );
}


// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
BOOL CAbstractIO::ReadString( char *pStr, DWORD maxLen )
{
	WORD		len;

	if( !Read(&len, sizeof(len)) )
		return FALSE;

	if( (WORD)(len+1) > maxLen )
		return FALSE;

	if( !Read(pStr, len) )
		return FALSE;
	
	pStr[len] = 0;
	return TRUE;
}

// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
BOOL CAbstractIO::ReadTextString(char *pStr, DWORD maxLen)
{
	if (maxLen > 4096) maxLen = 4096;

	memset(pStr, 0, maxLen);

	DWORD i = 0;

	while (i < maxLen)
	{		
		Read(&pStr[i], 1);

		if (pStr[i] == 0x0A)
		{
			if (pStr[i - 1] == 0x0D)
			{
				pStr[i - 1] = 0;
				
				return TRUE;
			}
		}
			
		i ++;
	}

	return TRUE;
}


// Retail: Client.exe 0x465680, server.dll 0x1002bf30
void CAbstractIO::MaybeThrowIOException( LithIOExceptionType code )
{
#ifndef NO_EXCEPTIONS
	if( m_bExceptionsEnabled )
		throw CLithIOException( code );
#endif
}





