//------------------------------------------------------------------
//
//	FILE	  : csbase.cpp
//
//	PURPOSE	  : CSBase, the old message functions that ClientDE and
//              ServerDE share (AppHeaders/CSBase.h). Each one checks
//              its parameters and calls the LMessage function.
//
//	CREATED	  : Client.exe 0x4171c0..0x417ba4; server.dll
//              0x10004859..0x100050ff.
//
//	NOTE	  : The functions that return a DRESULT use RETURN_ERROR.
//              The other functions cannot return the code: they use
//              GENERATE_ERROR with g_EmptyString as the description.
//              CSBase::WriteToLoadSaveMessageObject has the same
//              code as WriteToMessageObject (the linker folds them).
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "CSBase.h"
#include "ltmessage.h"


// Defined in other files (to headers at integration)

	// g_EmptyString: bdefs.h (classmgr.cpp). The classes give it back
	// as an empty name too (Client 0x403174). AVP2's name.


// The error of a function that does not return a DRESULT.
#define CSBASE_ERROR(fnName) \
	GENERATE_ERROR(2, fnName, DE_INVALIDPARAMS, g_EmptyString)


// Client 0x4171c0, server 0x10004859.
DRESULT CSBase::WriteToMessageFloat(HMESSAGEWRITE hMessage, float val)
{
	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageFloat, DE_INVALIDPARAMS);

	return hMessage->WriteFloat(val);
}


// Client 0x417210, server 0x100048a4.
DRESULT CSBase::WriteToMessageByte(HMESSAGEWRITE hMessage, DBYTE val)
{
	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageByte, DE_INVALIDPARAMS);

	return hMessage->WriteByte(val);
}


// Client 0x417260, server 0x100048eb.
DRESULT CSBase::WriteToMessageWord(HMESSAGEWRITE hMessage, D_WORD val)
{
	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageWord, DE_INVALIDPARAMS);

	return hMessage->WriteWord(val);
}


// Client 0x4172b0, server 0x10004932.
DRESULT CSBase::WriteToMessageDWord(HMESSAGEWRITE hMessage, DDWORD val)
{
	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageDWord, DE_INVALIDPARAMS);

	return hMessage->WriteDWord(val);
}


// Client 0x417300, server 0x10004979.
DRESULT CSBase::WriteToMessageString(HMESSAGEWRITE hMessage, char *pStr)
{
	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageString, DE_INVALIDPARAMS);

	return hMessage->WriteString(pStr);
}


// Client 0x417350, server 0x100049c0.
DRESULT CSBase::WriteToMessageVector(HMESSAGEWRITE hMessage, DVector *pVal)
{
	if (!hMessage || !pVal)
		RETURN_ERROR(2, CSBase::WriteToMessageVector, DE_INVALIDPARAMS);

	return hMessage->WriteVector(*pVal);
}


// Client 0x4173b0, server 0x10004a0e.
DRESULT CSBase::WriteToMessageCompVector(HMESSAGEWRITE hMessage, DVector *pVal)
{
	if (!hMessage || !pVal)
		RETURN_ERROR(2, CSBase::WriteToMessageCompVector, DE_INVALIDPARAMS);

	return hMessage->WriteCompVector(*pVal);
}


// Client 0x417410, server 0x10004a5c.
DRESULT CSBase::WriteToMessageCompPosition(HMESSAGEWRITE hMessage, DVector *pVal)
{
	if (!hMessage || !pVal)
		RETURN_ERROR(2, CSBase::WriteToMessageCompPosition, DE_INVALIDPARAMS);

	return hMessage->WriteCompPos(*pVal);
}


// Client 0x417470, server 0x10004aaa.
DRESULT CSBase::WriteToMessageRotation(HMESSAGEWRITE hMessage, DRotation *pVal)
{
	if (!hMessage || !pVal)
		RETURN_ERROR(2, CSBase::WriteToMessageRotation, DE_INVALIDPARAMS);

	return hMessage->WriteRotation(*pVal);
}


// Client 0x4174d0, server 0x10004af8.
DRESULT CSBase::WriteToMessageHString(HMESSAGEWRITE hMessage, HSTRING hString)
{
	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageHString, DE_INVALIDPARAMS);

	return hMessage->WriteHString(hString);
}


// Client 0x417520, server 0x10004b3f.
DRESULT CSBase::WriteToMessageHMessageWrite(HMESSAGEWRITE hMessage, HMESSAGEWRITE hDataMessage)
{
	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageHMessageWrite, DE_INVALIDPARAMS);

	return hMessage->WriteMessage(*hDataMessage);
}


// Client 0x417570, server 0x10004b86.
DRESULT CSBase::WriteToMessageHMessageRead(HMESSAGEWRITE hMessage, HMESSAGEREAD hDataMessage)
{
	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageHMessageRead, DE_INVALIDPARAMS);

	return hMessage->WriteMessage(*hDataMessage);
}


// Client 0x4175c0, server 0x10004bcd. It gives DE_OK, not the result
// of the write.
DRESULT CSBase::WriteToMessageFormattedHString(HMESSAGEWRITE hMessage, int messageCode, ...)
{
	va_list marker;

	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageFormattedHString, DE_INVALIDPARAMS);

	va_start(marker, messageCode);
	hMessage->WriteHStringArgList(messageCode, &marker);
	return DE_OK;
}


// Client 0x417620, server 0x10004c20.
DRESULT CSBase::WriteToMessageObject(HMESSAGEWRITE hMessage, HOBJECT hObj)
{
	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageObject, DE_INVALIDPARAMS);

	return hMessage->WriteObject(hObj);
}


// Client 0x417620, server 0x10004c20: the CSBase vtables (Client
// 0x47b46c, server 0x100426f8) have WriteToMessageObject in this slot
// too. The linker folds the two functions, thus the code (and the
// function name of the error message) is the same.
DRESULT CSBase::WriteToLoadSaveMessageObject(HMESSAGEWRITE hMessage, HOBJECT hObject)
{
	if (!hMessage)
		RETURN_ERROR(2, CSBase::WriteToMessageObject, DE_INVALIDPARAMS);

	return hMessage->WriteObject(hObject);
}


// Client 0x417670, server 0x10004c67.
float CSBase::ReadFromMessageFloat(HMESSAGEREAD hMessage)
{
	float val;

	if (!hMessage)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageFloat);
		return 0.0f;
	}

	hMessage->ReadFloatFL(val);
	return val;
}


// Client 0x4176d0, server 0x10004cb7.
DBYTE CSBase::ReadFromMessageByte(HMESSAGEREAD hMessage)
{
	DBYTE val;

	if (!hMessage)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageByte);
		return 0;
	}

	hMessage->ReadByteFL(val);
	return val;
}


// Client 0x417720, server 0x10004d03.
D_WORD CSBase::ReadFromMessageWord(HMESSAGEREAD hMessage)
{
	D_WORD val;

	if (!hMessage)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageWord);
		return 0;
	}

	hMessage->ReadWordFL(val);
	return val;
}


// Client 0x417780, server 0x10004d51.
DDWORD CSBase::ReadFromMessageDWord(HMESSAGEREAD hMessage)
{
	DDWORD val;

	if (!hMessage)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageDWord);
		return 0;
	}

	hMessage->ReadDWordFL(val);
	return val;
}


// Client 0x4177d0, server 0x10004d9d.
char* CSBase::ReadFromMessageString(HMESSAGEREAD hMessage)
{
	if (!hMessage)
	{
		// RETAIL BUG: the error message gives the name
		// "CSBase::ReadFromMessageWord", not ReadFromMessageString.
#ifdef LITHTECH_MODERN
		CSBASE_ERROR(CSBase::ReadFromMessageString);	// M-B51
#else
		CSBASE_ERROR(CSBase::ReadFromMessageWord);
#endif
		return NULL;
	}

	return ((LMessageImpl*)hMessage)->ReadString();
}


// Client 0x417820, server 0x10004ddf.
void CSBase::ReadFromMessageVector(HMESSAGEREAD hMessage, DVector *pVal)
{
	if (!hMessage || !pVal)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageVector);
		return;
	}

	hMessage->ReadVectorFL(*pVal);
}


// Client 0x417870, server 0x10004e2a.
void CSBase::ReadFromMessageCompVector(HMESSAGEREAD hMessage, DVector *pVal)
{
	if (!hMessage || !pVal)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageCompVector);
		return;
	}

	hMessage->ReadCompVectorFL(*pVal);
}


// Client 0x4178c0, server 0x10004e75.
void CSBase::ReadFromMessageCompPosition(HMESSAGEREAD hMessage, DVector *pVal)
{
	if (!hMessage || !pVal)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageCompPosition);
		return;
	}

	hMessage->ReadCompPosFL(*pVal);
}


// Client 0x417910, server 0x10004ec0.
void CSBase::ReadFromMessageRotation(HMESSAGEREAD hMessage, DRotation *pVal)
{
	if (!hMessage || !pVal)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageRotation);
		return;
	}

	hMessage->ReadRotationFL(*pVal);
}


// Client 0x417960, server 0x10004f0b.
HOBJECT CSBase::ReadFromMessageObject(HMESSAGEREAD hMessage)
{
	HOBJECT hObj;

	if (!hMessage)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageObject);
		return NULL;
	}

	hMessage->ReadObjectFL(hObj);
	return hObj;
}


// Client 0x4179b0, server 0x10004f57.
HSTRING CSBase::ReadFromMessageHString(HMESSAGEREAD hMessage)
{
	HSTRING hString;

	if (!hMessage)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageHString);
		return NULL;
	}

	hMessage->ReadHStringFL(hString);
	return hString;
}


// Client 0x417a00, server 0x10004fa3.
DRESULT CSBase::ReadFromLoadSaveMessageObject(HMESSAGEREAD hMessage, HOBJECT *hObject)
{
	if (!hMessage || !hObject)
		RETURN_ERROR(2, CSBase::ReadFromLoadSaveMessageObject, DE_INVALIDPARAMS);

	return hMessage->ReadObjectFL(*hObject);
}


// Client 0x417a60, server 0x10004ff1.
HMESSAGEREAD CSBase::ReadFromMessageHMessageRead(HMESSAGEREAD hMessage)
{
	HMESSAGEREAD hRead;

	if (!hMessage)
	{
		CSBASE_ERROR(CSBase::ReadFromMessageHMessageRead);
		return NULL;
	}

	hRead = NULL;
	hMessage->ReadMessageFL(hRead);
	return hRead;
}


// Client 0x417ac0, server 0x10005041.
void CSBase::EndHMessageRead(HMESSAGEREAD hMessage)
{
	if (!hMessage)
	{
		CSBASE_ERROR(CSBase::EndHMessageRead);
		return;
	}

	hMessage->Release();
}


// Client 0x417b10, server 0x10005080.
void CSBase::EndHMessageWrite(HMESSAGEWRITE hMessage)
{
	if (!hMessage)
	{
		CSBASE_ERROR(CSBase::EndHMessageWrite);
		return;
	}

	hMessage->Release();
}


// Client 0x417b60, server 0x100050bf.
void CSBase::ResetRead(HMESSAGEREAD hRead)
{
	if (!hRead)
	{
		CSBASE_ERROR(CSBase::ResetRead);
		return;
	}

	hRead->ResetPos();
}
