//------------------------------------------------------------------
//
//	FILE	  : ltmessage.h
//
//	PURPOSE	  : LMessageImpl, the engine's implementation of the
//              SDK's LMessage interface (AppHeaders/lmessage.h). The
//              game gets it as HMESSAGEREAD and HMESSAGEWRITE. Each
//              one lives inside a CPacket (packet.h, CPacket::m_Msg)
//              and reads and writes the data of that packet.
//
//	NOTE	  : Ours. The class and field names are from NOLF's
//              reconstruction (server/servermsg.h), which has the same
//              layout. ltmessage.cpp: Client 0x431ba0..0x43363a,
//              server 0x100128c5..0x10012eb1. The split puts Client
//              0x433600 and 0x433620 (WriteHStringFormatted,
//              WriteHStringArgList) in localdriver.cpp: they are the
//              last two functions of ltmessage.cpp. The six Client
//              functions 0x4314f0..0x431b98 are linesystem.cpp (the
//              ClientDE line system functions), not LMessage code.
//              The file is lmessage.cpp.
//
//------------------------------------------------------------------

#ifndef __LTMESSAGE_H__
#define __LTMESSAGE_H__


	// Includes....
	#include "bdefs.h"
	#include "lmessage.h"


	class CPacket;
	class LMessageImpl;
	class CPosRef;


	// LMessageImpl::m_Type: where ServerDE::EndMessage2 (server
	// 0x10021eeb) sends the message. Names from NOLF (servermsg.h).
	#define MT_TOOBJECT		0	// ServerDE::StartMessageToObject (server 0x10021d31)
	#define MT_TOCLIENT		1	// ServerDE::StartMessage (server 0x10021d91)
	#define MT_SFX			2	// ServerDE::StartSpecialEffectMessage (server 0x10021eb6)
	#define MT_INSTANTSFX	3	// ServerDE::StartInstantSpecialEffectMessage (server 0x10021e5f)
	#define MT_TOSERVER		4	// ServerDE::StartMessageToServer (server 0x10021dc7)


	// ---------------------------------------------------------------- //
	// CMsgObjectIO: how an object handle and a formatted string cross
	// the wire. The client and the server each give one (Client
	// 0x40f273: the client shell copies it from its first member).
	// LMessageImpl calls it with itself as the first argument. Names
	// from NOLF (servermsg.h).
	// ---------------------------------------------------------------- //

	class CMsgObjectIO
	{
	public:

		// Slot 0: LMessageImpl::ReadObjectFL (Client 0x43205e).
		virtual DRESULT	ReadObject(LMessageImpl *pMsg, HOBJECT &hObj)=0;

		// Slot 1: LMessageImpl::WriteObject (Client 0x432bbe).
		virtual DRESULT	WriteObject(LMessageImpl *pMsg, HOBJECT hObj)=0;

		// Slot 2: LMessageImpl::WriteHStringArgList (Client 0x433633).
		virtual DRESULT	WriteHStringArgList(LMessageImpl *pMsg, int messageCode, va_list *pList)=0;

		// Slot 3: the reference box of the compressed positions
		// (ReadCompPosFL Client 0x43227e, WriteCompPos 0x432e1e). The
		// codecs (Client 0x428f20, 0x428ef0) test it for NULL. It
		// returns DE_OK (server 0x10028912, Client 0x459f6d `xor eax,eax`).
		virtual DRESULT	GetPosRef(CPosRef **ppRef)=0;
	};


	// ---------------------------------------------------------------- //
	// LMessageImpl.
	//
	// Vtable: Client 0x47b9d4, server 0x10042500. The 33 slots are the
	// LMessage virtuals in the order of lmessage.h:
	//
	//   slot  function               Client     server
	//    0    Release                0x431bb0   0x100128cd
	//    1    ReadByteFL             0x431bc0   0x100128d8
	//    2    ReadWordFL             0x431c70   0x1001291a
	//    3    ReadDWordFL            0x431d20   0x1001293b
	//    4    ReadFloatFL            0x431dd0   0x1001295b
	//    5    ReadStringFL           0x431e80   0x1001297f
	//    6    ReadHStringFL          0x431f20   0x100129f5
	//    7    ReadRawFL              0x432010   0x10012a51
	//    8    ReadVectorFL           0x432090   0x10012a95
	//    9    ReadCompVectorFL       0x432230   0x10012add
	//   10    ReadCompPosFL          0x432270   0x10012afb
	//   11    ReadRotationFL         0x4322d0   0x10012b2c
	//   12    ReadCompRotationFL     0x4324e0   0x10012b85
	//   13    ReadMessageFL          0x432520   0x10012ba3
	//   14    ReadObjectFL           0x432050   0x10012a71
	//   15    WriteByte              0x432600   0x10012c4f
	//   16    WriteWord              0x432750   0x10012c60
	//   17    WriteDWord             0x4328b0   0x10012c71
	//   18    WriteFloat             0x432a10   0x10012c82
	//   19    WriteString            0x432b70   0x10012c97
	//   20    WriteVector            0x432bd0   0x10012ccf
	//   21    WriteCompVector        0x432df0   0x10012d0a
	//   22    WriteCompPos           0x432e10   0x10012d1d
	//   23    WriteRotation          0x432e40   0x10012d48
	//   24    WriteCompRotation      0x433100   0x10012d92
	//   25    WriteRaw               0x432b90   0x10012ca8
	//   26    WriteMessage           0x433120   0x10012da5
	//   27    WriteHString           0x4333c0   0x10012e35
	//   28    WriteHStringFormatted  0x433600   0x10012e80
	//   29    WriteHStringArgList    0x433620   0x10012e9b
	//   30    WriteObject            0x432bb0   0x10012cbd
	//   31    ResetPos               0x433380   0x10012e02
	//   32    GetStatus              0x433390   0x10012e0e
	//
	// The function order in the file is not the slot order (the
	// addresses above).
	//
	// After each read, a helper sets m_pPacket->m_Pos back to 1 when
	// the packet has no more data and PACKETFLAG_NOREWIND is clear
	// (server 0x100128f8, a cdecl function with the message as its
	// argument; Client.exe expands it into each reader, 0x431c41).
	//
	// Size 0x2c: CPacket::m_DataLen follows it at packet +0x34.
	// ---------------------------------------------------------------- //

	class LMessageImpl : public LMessage
	{
	public:

		// Client 0x431bb0: m_pPacket->Release(), return 0.
		virtual DRESULT		Release();

		virtual DRESULT		ReadByteFL(DBYTE &val);
		virtual DRESULT		ReadWordFL(D_WORD &val);
		virtual DRESULT		ReadDWordFL(DDWORD &val);
		virtual DRESULT		ReadFloatFL(float &val);
		virtual DRESULT		ReadStringFL(char *pData, DDWORD maxBytes);
		virtual DRESULT		ReadHStringFL(HSTRING &hString);
		virtual DRESULT		ReadRawFL(void *pData, DDWORD len);
		virtual DRESULT		ReadVectorFL(DVector &vec);
		virtual DRESULT		ReadCompVectorFL(DVector &vec);
		virtual DRESULT		ReadCompPosFL(DVector &vec);
		virtual DRESULT		ReadRotationFL(DRotation &rot);
		virtual DRESULT		ReadCompRotationFL(DRotation &rot);
		virtual DRESULT		ReadMessageFL(LMessage* &pMsg);
		virtual DRESULT		ReadObjectFL(HOBJECT &hObj);

		virtual DRESULT		WriteByte(DBYTE val);
		virtual DRESULT		WriteWord(D_WORD val);
		virtual DRESULT		WriteDWord(DDWORD val);
		virtual DRESULT		WriteFloat(float val);
		virtual DRESULT		WriteString(char *pData);
		virtual DRESULT		WriteVector(DVector &vec);
		virtual DRESULT		WriteCompVector(DVector &vec);
		virtual DRESULT		WriteCompPos(DVector &vec);
		virtual DRESULT		WriteRotation(DRotation &rot);
		virtual DRESULT		WriteCompRotation(DRotation &rot);
		virtual DRESULT		WriteRaw(void *pData, DDWORD len);
		virtual DRESULT		WriteMessage(LMessage &msg);
		virtual DRESULT		WriteHString(HSTRING hString);
		virtual DRESULT		WriteHStringFormatted(int messageCode, ...);
		virtual DRESULT		WriteHStringArgList(int messageCode, va_list *pList);
		virtual DRESULT		WriteObject(HOBJECT hObj);
		virtual DRESULT		ResetPos();
		virtual DRESULT		GetStatus(DDWORD &flags);

		// Not virtual: m_pPacket->ReadString(). CSBase::ReadFromMessageString
		// calls it directly (Client 0x41780e, server 0x10004dd7).
		char*				ReadString();		// Client 0x431ba0, server 0x100128c5

	public:

		// +0x00 vptr (Client 0x47b9d4, server 0x10042500).

		CMsgObjectIO	*m_pObjectIO;	// +0x04 (Client 0x432059 ReadObjectFL; 0x40f277 set by the client shell)
		CPacket			*m_pPacket;		// +0x08 the packet that holds this message (Client 0x431bb0 Release; CPacket::Init sets it, 0x43fe31)

		// The routing fields. ServerDE::StartMessage* sets them and
		// ServerDE::EndMessage2 (server 0x10021eeb) reads them.
		DDWORD			m_Type;			// +0x0c MT_ (server 0x10021f2b EndMessage2)
		HCLIENT			m_hClient;		// +0x10 (server 0x10021d8e StartMessage)
		HOBJECT			m_hSender;		// +0x14 (server 0x10021d38 StartMessageToObject)
		HOBJECT			m_hSendTo;		// +0x18 (server 0x10021d3f StartMessageToObject)
		DDWORD			m_MessageID;	// +0x1c (Client 0x40632c ClientDE::StartMessage; server 0x10021d98)
		DVector			m_vPos;			// +0x20 (server 0x10021e5c StartInstantSpecialEffectMessage)
	};

	typedef char __check_LMessageImpl[(sizeof(LMessageImpl) == 0x2c) ? 1 : -1];


#endif  // __LTMESSAGE_H__
