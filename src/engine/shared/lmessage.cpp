//------------------------------------------------------------------
//
//	FILE	  : lmessage.cpp
//
//	PURPOSE	  : LMessageImpl, the engine's implementation of the
//              LMessage interface of the SDK (ltmessage.h). It reads
//              and writes the data of its CPacket.
//
//	CREATED	  : Client.exe 0x431ba0..0x43363a; server.dll
//              0x100128c5..0x10012eb1.
//
//	NOTE	  : The survey calls this file ltmessage.cpp. Its first
//              Client.exe functions in SPLIT.md (0x4314f0..0x431b98)
//              are linesystem.cpp. The last two functions
//              (WriteHStringFormatted, WriteHStringArgList: Client
//              0x433600, 0x433620) are in this file, not in
//              localdriver.cpp.
//
//              Client.exe (/O2) expands CPacket::ReadType and
//              CPacket::WriteType in most functions and expands
//              lmsg_AfterRead in each reader. server.dll (/O1) calls
//              the out-of-line copies (lmsg_AfterRead: server
//              0x100128f8).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "packet.h"
#include "stringmgr.h"


class MainWorld;


// Defined in other files (to headers at integration)

	// impl_common.cpp.
	void	ic_WriteCompVector(CPacket *pPacket, DVector *pVal);					// Client 0x428600, server 0x1000fa52
	void	ic_ReadCompVector(CPacket *pPacket, DVector *pVal);						// Client 0x4289e0, server 0x1000fbc9
	void	ic_WriteCompPosition(CPacket *pPacket, DVector *pPos, MainWorld *pWorld);	// Client 0x428ef0, server 0x1000fd4d
	void	ic_ReadCompPos(CPacket *pPacket, DVector *pPos, MainWorld *pWorld);		// Client 0x428f20, server 0x1000fd72
	void	ic_WriteCompRotation(CPacket *pPacket, DRotation *pRot);				// Client 0x429720, server 0x10010095
	void	ic_ReadCompRotation(CPacket *pPacket, DRotation *pRot);					// Client 0x429750, server 0x100100b7

	// stringmgr.cpp.



// ------------------------------------------------------------------ //
// Internals.
// ------------------------------------------------------------------ //

// Server 0x100128f8 (Client.exe expands it). After the last read, the
// read position goes back to the start of the data, unless
// PACKETFLAG_NOREWIND is set.
inline void lmsg_AfterRead(LMessageImpl *pMsg)
{
#ifdef LITHTECH_MODERN
	// M-B35: not after a read past the end. The next reads must also give
	// 0, not the start of the message.
	if(pMsg->m_pPacket->BytesLeft() <= 0 &&
		!(pMsg->m_pPacket->m_Flags & (PACKETFLAG_NOREWIND | PACKETFLAG_READOVERFLOW)))
#else
	if(pMsg->m_pPacket->BytesLeft() <= 0 &&
		!(pMsg->m_pPacket->m_Flags & PACKETFLAG_NOREWIND))
#endif
	{
		pMsg->m_pPacket->m_Pos = 1;
	}
}



// The float readers (name ours). server.dll loads the packet pointer
// before it pushes the 0.0f argument: the call goes through an inline
// function.
inline float lmsg_ReadFloat(CPacket *pPacket)
{
	return pPacket->ReadType(0.0f);
}



// ------------------------------------------------------------------ //
// LMessageImpl.
// ------------------------------------------------------------------ //

// Client 0x431ba0, server 0x100128c5.
char* LMessageImpl::ReadString()
{
	return m_pPacket->ReadStringPtr();
}


// Client 0x431bb0, server 0x100128cd.
DRESULT LMessageImpl::Release()
{
	m_pPacket->Release();
	return LT_OK;
}


// Client 0x431bc0, server 0x100128d8.
DRESULT LMessageImpl::ReadByteFL(DBYTE &val)
{
	val = m_pPacket->ReadType((DBYTE)0);
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x431c70, server 0x1001291a.
DRESULT LMessageImpl::ReadWordFL(D_WORD &val)
{
	val = m_pPacket->ReadType((D_WORD)0);
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x431d20, server 0x1001293b.
DRESULT LMessageImpl::ReadDWordFL(DDWORD &val)
{
	val = m_pPacket->ReadType((DDWORD)0);
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x431dd0, server 0x1001295b.
DRESULT LMessageImpl::ReadFloatFL(float &val)
{
	val = lmsg_ReadFloat(m_pPacket);
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x431e80, server 0x1001297f.
DRESULT LMessageImpl::ReadStringFL(char *pData, DDWORD maxBytes)
{
	char *pStr;

	if(!pData || maxBytes <= 0)
	{
		RETURN_ERROR(2, LMessage::ReadStringFL, DE_INVALIDPARAMS);
	}

	pData[0] = 0;
	pStr = m_pPacket->ReadStringPtr();
	if(pStr)
	{
		strncpy(pData, pStr, maxBytes);
		pData[maxBytes-1] = 0;
	}

	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x431f20, server 0x100129f5. The length is a word: 0xFFFF
// is a NULL string, 0 an empty string.
DRESULT LMessageImpl::ReadHStringFL(HSTRING &hString)
{
	D_WORD len;

	hString = DNULL;
	len = m_pPacket->ReadType((D_WORD)0);
	if(len != 0xFFFF)
	{
		if(len == 0)
		{
			hString = str_CreateStringAnsi(g_EmptyString);
		}
		else
		{
#ifdef LITHTECH_MODERN
			// M-B35: the string must stop in the message. The next
			// position comes from the length, as in retail.
			int nextPos;

			nextPos = (int)m_pPacket->m_Pos + len;
			hString = str_CreateStringAnsi(m_pPacket->ReadStringPtr());
			if(nextPos > (int)m_pPacket->m_DataLen)
			{
				m_pPacket->m_Flags |= PACKETFLAG_READOVERFLOW;
				nextPos = m_pPacket->m_DataLen;
			}
			m_pPacket->m_Pos = (D_WORD)nextPos;
#else
			hString = str_CreateStringAnsi((char*)&m_pPacket->m_Data[m_pPacket->m_Pos]);
			m_pPacket->m_Pos += len;
#endif
		}
	}

	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x432010, server 0x10012a51.
DRESULT LMessageImpl::ReadRawFL(void *pData, DDWORD len)
{
	m_pPacket->ReadRaw(pData, (D_WORD)len);
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x432050, server 0x10012a71.
DRESULT LMessageImpl::ReadObjectFL(HOBJECT &hObj)
{
	DRESULT dResult;

	dResult = m_pObjectIO->ReadObject(this, hObj);
	if(dResult == LT_OK)
	{
		lmsg_AfterRead(this);
	}

	return dResult;
}


// Client 0x432090, server 0x10012a95.
DRESULT LMessageImpl::ReadVectorFL(DVector &vec)
{
	vec.x = lmsg_ReadFloat(m_pPacket);
	vec.y = lmsg_ReadFloat(m_pPacket);
	vec.z = lmsg_ReadFloat(m_pPacket);
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x432230, server 0x10012add.
DRESULT LMessageImpl::ReadCompVectorFL(DVector &vec)
{
	ic_ReadCompVector(m_pPacket, &vec);
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x432270, server 0x10012afb.
DRESULT LMessageImpl::ReadCompPosFL(DVector &vec)
{
	CPosRef *pRef;

	m_pObjectIO->GetPosRef(&pRef);
	ic_ReadCompPos(m_pPacket, &vec, (MainWorld*)pRef);
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x4322d0, server 0x10012b2c.
DRESULT LMessageImpl::ReadRotationFL(DRotation &rot)
{
	rot.m_Vec.x = lmsg_ReadFloat(m_pPacket);
	rot.m_Vec.y = lmsg_ReadFloat(m_pPacket);
	rot.m_Vec.z = lmsg_ReadFloat(m_pPacket);
	rot.m_Spin = lmsg_ReadFloat(m_pPacket);
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x4324e0, server 0x10012b85.
DRESULT LMessageImpl::ReadCompRotationFL(DRotation &rot)
{
	ic_ReadCompRotation(m_pPacket, &rot);
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x432520, server 0x10012ba3. The message inside comes into
// a new packet. The caller owns the reference that AddRef adds.
//
// Blood II has the same code (0x4342a0).
DRESULT LMessageImpl::ReadMessageFL(LMessage* &pMsg)
{
	CPacketRef ref;
	D_WORD len;

	ref = packet_Get();
	pMsg = &ref->m_Msg;

	len = m_pPacket->ReadType((D_WORD)0);
	if(len == 0xFFFF)
	{
		pMsg = DNULL;
		return LT_OK;
	}

#ifdef LITHTECH_MODERN
	// M-B35: a length that is more than the message has.
	if((int)len > m_pPacket->BytesLeft())
	{
		len = (m_pPacket->BytesLeft() > 0) ? (D_WORD)m_pPacket->BytesLeft() : 0;
		m_pPacket->m_Flags |= PACKETFLAG_READOVERFLOW;
	}

#endif
	while(len--)
	{
		ref->WriteType(m_pPacket->ReadType((DBYTE)0));
	}

	ref->AddRef();
	ref->m_Pos = 1;
	lmsg_AfterRead(this);
	return LT_OK;
}


// Client 0x432600, server 0x10012c4f.
DRESULT LMessageImpl::WriteByte(DBYTE val)
{
	m_pPacket->WriteType(val);
	return LT_OK;
}


// Client 0x432750, server 0x10012c60.
DRESULT LMessageImpl::WriteWord(D_WORD val)
{
	m_pPacket->WriteType(val);
	return LT_OK;
}


// Client 0x4328b0, server 0x10012c71.
DRESULT LMessageImpl::WriteDWord(DDWORD val)
{
	m_pPacket->WriteType(val);
	return LT_OK;
}


// Client 0x432a10, server 0x10012c82.
DRESULT LMessageImpl::WriteFloat(float val)
{
	m_pPacket->WriteType(val);
	return LT_OK;
}


// Client 0x432b70, server 0x10012c97.
DRESULT LMessageImpl::WriteString(char *pData)
{
	m_pPacket->WriteString(pData);
	return LT_OK;
}


// Client 0x432b90, server 0x10012ca8.
DRESULT LMessageImpl::WriteRaw(void *pData, DDWORD len)
{
	m_pPacket->WriteRaw(pData, (D_WORD)len);
	return LT_OK;
}


// Client 0x432bb0, server 0x10012cbd.
DRESULT LMessageImpl::WriteObject(HOBJECT hObj)
{
	return m_pObjectIO->WriteObject(this, hObj);
}


// Client 0x432bd0, server 0x10012ccf.
DRESULT LMessageImpl::WriteVector(DVector &vec)
{
	m_pPacket->WriteType(vec.x);
	m_pPacket->WriteType(vec.y);
	m_pPacket->WriteType(vec.z);
	return LT_OK;
}


// Client 0x432df0, server 0x10012d0a.
DRESULT LMessageImpl::WriteCompVector(DVector &vec)
{
	ic_WriteCompVector(m_pPacket, &vec);
	return LT_OK;
}


// Client 0x432e10, server 0x10012d1d.
DRESULT LMessageImpl::WriteCompPos(DVector &vec)
{
	CPosRef *pRef;

	m_pObjectIO->GetPosRef(&pRef);
	ic_WriteCompPosition(m_pPacket, &vec, (MainWorld*)pRef);
	return LT_OK;
}


// Client 0x432e40, server 0x10012d48.
DRESULT LMessageImpl::WriteRotation(DRotation &rot)
{
	m_pPacket->WriteType(rot.m_Vec.x);
	m_pPacket->WriteType(rot.m_Vec.y);
	m_pPacket->WriteType(rot.m_Vec.z);
	m_pPacket->WriteType(rot.m_Spin);
	return LT_OK;
}


// Client 0x433100, server 0x10012d92.
DRESULT LMessageImpl::WriteCompRotation(DRotation &rot)
{
	ic_WriteCompRotation(m_pPacket, &rot);
	return LT_OK;
}


// Client 0x433120, server 0x10012da5. A word of length (0xFFFF for
// no message), then the data of the message without its id byte.
DRESULT LMessageImpl::WriteMessage(LMessage &msg)
{
	LMessageImpl *pMsg;
	CPacket *pPacket;
	int i;

	pMsg = (LMessageImpl*)&msg;
	if(!pMsg)
	{
		m_pPacket->WriteType((D_WORD)0xFFFF);
		return LT_OK;
	}

	pPacket = pMsg->m_pPacket;
	m_pPacket->WriteType((D_WORD)(pPacket->m_DataLen - 1));
	for(i=0; i < pPacket->m_DataLen-1; i++)
	{
		m_pPacket->WriteType(pPacket->m_Data.GetArray()[i+1]);
	}

	return LT_OK;
}


// Client 0x433380, server 0x10012e02.
DRESULT LMessageImpl::ResetPos()
{
#ifdef LITHTECH_MODERN
	// M-B35: a new start, thus no overrun now.
	m_pPacket->m_Flags &= ~PACKETFLAG_READOVERFLOW;
#endif
	m_pPacket->m_Pos = 1;
	return LT_OK;
}


// Client 0x433390, server 0x10012e0e.
DRESULT LMessageImpl::GetStatus(DDWORD &flags)
{
	flags = 0;

	if(m_pPacket->m_Flags & PACKETFLAG_READOVERFLOW)
		flags = LMSTAT_READOVERFLOW;

	if(m_pPacket->m_Flags & PACKETFLAG_WRITEOVERFLOW)
		flags |= LMSTAT_WRITEOVERFLOW;

	return LT_OK;
}


// Client 0x4333c0, server 0x10012e35. The same length word as
// ReadHStringFL.
//
DRESULT LMessageImpl::WriteHString(HSTRING hString)
{
	DBYTE *pBytes;
	int nBytes;

	if(hString)
	{
		pBytes = str_GetStringBytes(hString, &nBytes);
		m_pPacket->WriteType((D_WORD)nBytes);
		m_pPacket->WriteRaw(pBytes, (D_WORD)nBytes);
	}
	else
	{
		m_pPacket->WriteType((D_WORD)0xFFFF);
	}

	return LT_OK;
}


// Client 0x433600, server 0x10012e80.
DRESULT LMessageImpl::WriteHStringFormatted(int messageCode, ...)
{
	va_list marker;

	va_start(marker, messageCode);
	return WriteHStringArgList(messageCode, &marker);
}


// Client 0x433620, server 0x10012e9b.
DRESULT LMessageImpl::WriteHStringArgList(int messageCode, va_list *pList)
{
	return m_pObjectIO->WriteHStringArgList(this, messageCode, pList);
}
