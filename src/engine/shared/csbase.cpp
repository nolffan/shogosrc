// csbase.cpp -- STAND-IN: partly written (src/engine/SPLIT.md, package P4).
// Client.exe 0x4171a0..0x417ba4 (35 functions); server.dll 0x10004847..0x100050ff (32 functions).
//------------------------------------------------------------------
//
//	FILE	  : csbase.cpp
//
//	PURPOSE	  : CSBase, the old message functions that ClientDE and
//              ServerDE share (AppHeaders/CSBase.h). Each one checks
//              its parameters and calls the LMessage function.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"
#include "CSBase.h"
#include "lmessage.h"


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
