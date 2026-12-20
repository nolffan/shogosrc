//------------------------------------------------------------------
//
//	FILE	  : StringHolder.cpp
//
//	PURPOSE	  : Implementation for the CStringHolder class.
//
//	CREATED	  : 5/1/96
//
//	COPYRIGHT : Monolith 1996 All Rights Reserved
//
//------------------------------------------------------------------

// StdLith.lib member. Client.exe 0x464fd0..0x4653c7. The source is NOLF's
// stdlith/stringholder.cpp.

// Includes....
#include <string.h>
#include "StringHolder.h"


#define DEFAULT_ALLOC_SIZE	150


// Retail: Client.exe 0x464fd0, server.dll 0x1002ba80
CStringHolder::CStringHolder()
{
	m_AllocSize = DEFAULT_ALLOC_SIZE;
}


// Retail: not in Client.exe or server.dll (nothing calls it; the linker removes it).
CStringHolder::CStringHolder( WORD allocSize )
{
	m_AllocSize = allocSize;
}


// Retail: Client.exe 0x465030, server.dll 0x1002bae0
CStringHolder::~CStringHolder()
{
	ClearStrings();
}


// Retail: Client.exe 0x465090, server.dll 0x1002bb40
void CStringHolder::SetAllocSize( WORD size )
{
	ASSERT( m_Strings.GetSize() == 0 );
	m_AllocSize = size;
}


// Retail: Client.exe 0x4650a0, server.dll -
char *CStringHolder::AddString( const char *pString, BOOL bFindFirst )
{
	WORD	len = strlen(pString);
	return AddString( pString, bFindFirst, len );
}


// Retail: Client.exe 0x4650d0, server.dll -
char *CStringHolder::AddString( const char *pString, BOOL bFindFirst, DWORD len )
{
	DWORD i;
	WORD allocSize;
	BOOL bFoundOne;
	char *pRetVal;
	SBank *pBank, theString;


	ASSERT( len <= m_AllocSize );

	// See if we can find it in an array first.
	if( bFindFirst )
	{
		pRetVal = FindString( pString );
		if( pRetVal )
			return pRetVal;
	}

	// See if it'll fit in any of the arrays.
	bFoundOne = FALSE;
	for( i=0; i < m_Strings; i++ )
	{
		pBank = &m_Strings[i];

		if((len+pBank->m_StringSize+1) < pBank->m_AllocSize)
		{
			bFoundOne = TRUE;
			break;
		}
	}

	if( !bFoundOne )
	{
		allocSize = (WORD)(len+1);
		if(m_AllocSize > allocSize)
			allocSize = m_AllocSize;
		
		theString.m_pString = new char[allocSize];
		if( !theString.m_pString )
			return NULL;
		
		theString.m_AllocSize = allocSize;
		theString.m_StringSize = 0;
		if( !m_Strings.Append(theString) )
		{
			theString.m_pString;
			return NULL;
		}
		
		i = (WORD)(m_Strings - 1);
	}

	pBank = &m_Strings[i];
	pRetVal = pBank->m_pString + pBank->m_StringSize;

	memcpy( pRetVal, pString, len );
	pRetVal[len] = 0;

	pBank->m_StringSize += (WORD)(len+1);
	ASSERT( pBank->m_StringSize <= pBank->m_AllocSize );

	return pRetVal;
}


// Retail: Client.exe 0x465280, server.dll -
char *CStringHolder::FindString( const char *pString )
{
	WORD a, i, len;
	char *pBaseString;
	SBank *pBank;

	for( a=0; a < m_Strings; a++ )
	{
		pBank = &m_Strings[a];
		pBaseString = pBank->m_pString;
		
		i=0;
		while( i < pBank->m_StringSize )
		{
			len = strlen( &pBaseString[i] );
			if( strcmp(pString, &pBaseString[i]) == 0 )
				return &pBaseString[i];
	
			i += len + 1;
		}	
	}

	return NULL;
}



// Retail: Client.exe 0x465350, server.dll 0x1002bb50
void CStringHolder::ClearStrings()
{
	DWORD i;

	for( i=0; i < m_Strings; i++ )
	{
		delete m_Strings[i].m_pString;
	}

	m_Strings.SetSize(0);
}


