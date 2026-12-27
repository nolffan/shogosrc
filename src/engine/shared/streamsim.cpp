//------------------------------------------------------------------
//
//	FILE	  : streamsim.cpp
//
//	PURPOSE	  : The DStreams on a C library file (SSFile) and on
//              memory (SSMemStream).
//
//	NOTE	  : Client.exe 0x460500..0x460af5 (13 rows), server.dll
//              0x10029015..0x1002937f (14 rows). The survey called
//              the Client range ?spritecontrolimpl.cpp (Client only)
//              and gave the server range to stringmgr.cpp. The file
//              name, the class names and the code shape are from the
//              LithTech 3.x engine (kernel/src/sys/win/streamsim.cpp).
//
//              The linker folds some of the inline functions with
//              other copies: the Release of both classes (Client
//              0x43c8e0, server 0x10019f06), SSMemStream::ErrorStatus
//              (Client 0x4181f0, server 0x10005918) and, in Client.exe,
//              SSMemStream::GetLen (0x418330).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "streamsim.h"


// ----------------------------------------------------------------------- //
// Structures.
// ----------------------------------------------------------------------- //

// A stream on a C library file. 0xc bytes (Client 0x46051d).
class SSFile : public DStream
{
public:
			
			SSFile() 
			{
				m_bError = FALSE; 
				m_pFile = DNULL;
			}
			
			// Client 0x4606e0 (the deleting destructor), server
			// 0x10029181.
			~SSFile()
			{
				if (m_pFile)
					fclose(m_pFile);
			}
	
	void	Release()
	{
		delete this;
	}

	// Client 0x460550, server 0x10029054.
	DRESULT	Read(void *pData, unsigned long size)
	{
		size_t ret;

		if (!m_pFile)
			return DE_ERROR;

		if (size == 0)
		{
			return DE_OK;
		}
		else
		{
			ret = fread(pData, 1, size, m_pFile);
			if (ret == size)
			{
				return DE_OK;
			}
			else
			{
				memset(pData, 0, size);
				m_bError = TRUE;
				return DE_ERROR;
			}
		}
	}

	// Client 0x4605b0, server 0x1002909d.
	DRESULT Write(void *pData, unsigned long size)
	{
		size_t ret;

		if (!m_pFile)
			return DE_ERROR;

		if (size == 0)
		{
			return DE_OK;
		}
		else
		{
			ret = fwrite(pData, 1, size, m_pFile);
			if (ret == size)
			{
				return DE_OK;
			}
			else
			{
				m_bError = TRUE;
				return DE_ERROR;
			}
		}
	}

	// Client 0x460600, server 0x100290d9.
	DRESULT	ErrorStatus()
	{
		return m_bError != 0;
	}
	
	// Client 0x460610, server 0x100290e2.
	DRESULT	SeekTo(unsigned long offset)
	{
		if (!m_pFile)
			return DE_ERROR;

		return fseek(m_pFile, offset, SEEK_SET) != 0;
	}
	
	// Client 0x460640, server 0x10029106.
	DRESULT	GetPos(unsigned long *offset)
	{
		long theOffset;

		if (!m_pFile)
		{
			*offset = 0;
			return DE_ERROR;
		}

		theOffset = ftell(m_pFile);
		*offset = (unsigned long)theOffset;
		return theOffset == -1;
	}
	
	// Client 0x460680, server 0x10029133.
	DRESULT	GetLen(unsigned long *len)
	{
		long curPos;

		if (!m_pFile)
		{
			*len = 0;
			return DE_ERROR;
		}

		curPos = ftell(m_pFile);
		fseek(m_pFile, 0, SEEK_END);
		*len = (unsigned long)ftell(m_pFile);
		fseek(m_pFile, curPos, SEEK_SET);
		return DE_OK;
	}

	FILE	*m_pFile;		// +0x04
	BOOL	m_bError;		// +0x08
};


// A stream on memory. 0x18 bytes (Client 0x460722).
class SSMemStream : public DStream
{
// Overrides.
public:

				// Server 0x100291b2.
				SSMemStream()
				{
					m_Buffer.SetCacheSize(256);
					m_Pos = 0;
					m_bError = FALSE;
				}

	// Client 0x4607a0, server 0x100291db.
	DRESULT		Read(void *pData, unsigned long dataLen)
	{
		if ((m_Pos+dataLen) > m_Buffer.GetSize())
		{
			m_Pos = m_Buffer.GetSize();
			m_bError = TRUE;
			memset(pData, 0, dataLen);
			return DE_ERROR;
		}

		memcpy(pData, &m_Buffer[m_Pos], dataLen);
		m_Pos += dataLen;
		return DE_OK;
	}

	// Client 0x460810, server 0x1002922b.
	DRESULT		Write(void *pData, unsigned long dataLen)
	{
		DRESULT dResult;

		dResult = Size(m_Pos+dataLen);
		if (dResult != DE_OK)
			return dResult;

		memcpy(&m_Buffer[m_Pos], pData, dataLen);
		m_Pos += dataLen;
		return DE_OK;
	}

	// Client 0x4181f0 (folded), server 0x10005918 (folded).
	DRESULT		ErrorStatus()
	{
		return m_bError != 0;
	}
	
	// Client 0x460940, server 0x10029260.
	DRESULT		SeekTo(unsigned long offset)
	{
		if (offset > m_Buffer.GetSize())
			return DE_ERROR;

		m_Pos = offset;
		return DE_OK;
	}
	
	// Client 0x460960, server 0x10029276.
	DRESULT		GetPos(unsigned long *offset)
	{
		*offset = m_Pos;
		return DE_OK;
	}
	
	// Client 0x418330 (folded), server 0x10029284.
	DRESULT		GetLen(unsigned long *len)
	{
		*len = m_Buffer.GetSize();
		return DE_OK;
	}

	void		Release()
	{
		delete this;
	}

// Helpers.
public:

	// Client: inline; server 0x10029292. Makes the buffer at least size
	// bytes long, one byte at a time.
	DRESULT		Size(DDWORD size)
	{
		while (m_Buffer.GetSize() < size)
		{
			if (!m_Buffer.Append(0))
				return DE_ERROR;
		}

		return DE_OK;
	}

	CMoArray<char>	m_Buffer;	// +0x04
	DDWORD			m_Pos;		// +0x10
	BOOL			m_bError;	// +0x14
};


// ----------------------------------------------------------------------- //
// Interface functions.
// ----------------------------------------------------------------------- //

// Client 0x460500, server 0x10029015.
DStream* streamsim_Open(char *pFilename, char *pMode)
{
	FILE *fp;
	SSFile *pStream;

	fp = fopen(pFilename, pMode);
	if (!fp)
		return DNULL;

	// RETAIL BUG: if the allocation fails, the file stays open.
	pStream = new SSFile;
#ifdef LITHTECH_MODERN
	// M-B51.
	if (pStream)
		pStream->m_pFile = fp;
	else
		fclose(fp);
#else
	if (pStream)
		pStream->m_pFile = fp;
#endif

	return pStream;
}


// Client 0x460720.
DStream* streamsim_MemStream()
{
	return new SSMemStream;
}


// Client 0x4609c0, server 0x100292f5.
DStream* streamsim_OpenFile(char *pFilename)
{
	FILE *fp;
	DDWORD fileLen;
	SSMemStream *pStream;

	pStream = DNULL;
	fp = fopen(pFilename, "rb");
	if (fp)
	{
		fseek(fp, 0, SEEK_END);
		fileLen = ftell(fp);
		fseek(fp, 0, SEEK_SET);

		// RETAIL BUG: the code does not test the allocation.
		pStream = new SSMemStream;
#ifdef LITHTECH_MODERN
		// M-B51.
		if (!pStream)
		{
			fclose(fp);
			return DNULL;
		}

		if (pStream->m_Buffer.SetSize(fileLen))
#else
		if (pStream->m_Buffer.SetSize(fileLen))
#endif
		{
			if (fread(pStream->m_Buffer.GetArray(), 1, fileLen, fp) != fileLen)
			{
				delete pStream;
				pStream = DNULL;
			}
		}
		else
		{
			delete pStream;
			pStream = DNULL;
		}

		fclose(fp);
	}

	return pStream;
}
