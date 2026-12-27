//------------------------------------------------------------------
//
//	FILE	  : packet.h
//
//	PURPOSE	  : CPacket, the network packet of the engine. The
//              message layer (ltmessage.h) reads and writes through
//              it, and the net manager (netmgr.h) sends and receives
//              it. A packet is reference counted and comes from a
//              free list (packet.cpp).
//
//	NOTE	  : Ours. The class name and the two template names are
//              in the retail strings ("CPacket::ReadType",
//              "CPacket::WriteType"). NOLF's reconstruction
//              (server/packet.h) has the same data layout from +0x34.
//              packet.cpp is a file of its own in both binaries:
//              Client 0x43fc40..0x4401f2, between objectmgr.cpp and
//              parse_world_info.cpp (the survey puts these functions
//              in ?parse_world_info.cpp).
//
//------------------------------------------------------------------

#ifndef __PACKET_H__
#define __PACKET_H__


	// Includes....
	#include "bdefs.h"
	#include "ltmessage.h"


	class CBaseConn;


	// ---------------------------------------------------------------- //
	// CRefObject: the reference counted base of CPacket (name ours).
	//
	// Client vtable 0x47b9b0, server 0x10042584 (4 slots):
	//   0 scalar deleting destructor  Client 0x43c8f0, server 0x10019f11
	//   1 AddRef                      Client 0x43c8c0, server 0x10019ef7
	//   2 Release                     Client 0x43c8d0, server 0x10019efb
	//   3 Free                        Client 0x43c8e0, server 0x10019f06
	// The base destructor only sets the vptr (Client 0x43c8f0).
	// ---------------------------------------------------------------- //

	class CRefObject
	{
	public:

						CRefObject()	{m_RefCount = 0;}
		virtual			~CRefObject()	{}

		// Client 0x43c8c0: `inc [ecx+4]`.
		virtual void	AddRef()		{++m_RefCount;}

		// Client 0x43c8d0: the last Release calls Free (`jmp [eax+0xc]`).
		virtual void	Release()
		{
			--m_RefCount;
			if (m_RefCount == 0)
				Free();
		}

		// Client 0x43c8e0: the base deletes the object. CPacket goes
		// back to the free list instead (Client 0x43fee0).
		virtual void	Free()			{delete this;}

	public:

		DDWORD	m_RefCount;		// +0x04 (Client 0x43c8c0 AddRef, 0x43d3b2 the constructor)
	};


	// m_Flags bits. A read error sets PACKETFLAG_READOVERFLOW, a write
	// error PACKETFLAG_WRITEOVERFLOW (Client 0x4221d6, 0x4223e3).
	// LMessageImpl::GetStatus (Client 0x433390) gives them to the game
	// as LMSTAT_READOVERFLOW and LMSTAT_WRITEOVERFLOW. Bit 0 stops the
	// message layer from rewinding m_Pos to 1 after the last read
	// (Client 0x431c57; meaning not known, name ours).
	#define PACKETFLAG_NOREWIND			1
	#define PACKETFLAG_READOVERFLOW		2
	#define PACKETFLAG_WRITEOVERFLOW	4

	// Init's arguments in every caller (Client 0x43fd02, 0x43d3f9).
	#define PACKET_DEFAULTSIZE			0x400


	// ---------------------------------------------------------------- //
	// CPacket.
	//
	// Client vtable 0x47b9c4, server 0x100424f0 (4 slots):
	//   0 scalar deleting destructor  Client 0x43d460, server 0x10019f2e
	//   1 AddRef (base)
	//   2 Release (base)
	//   3 Free: back to the free list  Client 0x43fee0, server 0x1001ae5b
	//
	// Size 0x5c: packet_Get (Client 0x43fd4b) does `new` with 0x5c.
	//
	// Byte 0 of the data is the message id (the low 6 bits, Client
	// 0x43bf37 `and cl,3fh`). The message data starts at offset 1, so
	// m_Pos and m_DataLen are 1 for an empty packet.
	// ---------------------------------------------------------------- //

	class CPacket : public CRefObject
	{
	public:

		// The constructor is inline in netmgr.cpp (Client 0x43d3a0).
		// packet_Get (Client 0x43fd5f) has it with an out-of-line Init:
		// it sets m_Unknown3a and m_Flags, then calls Init.
						CPacket()
						{
							m_Unknown3a = 1;
							m_Flags = 0;
							Init(PACKET_DEFAULTSIZE, PACKET_DEFAULTSIZE);
						}

		// Client 0x43fe10 (out of line in packet.cpp; inline in its
		// callers in netmgr.cpp, Client 0x43d401, and packet_Get,
		// Client 0x43fda7). A packet that already has room for
		// maxDataLen bytes keeps its data and changes only the grow
		// step.
		//
		// THE INLINE BUDGET OF INIT (Client.exe). In four callers retail
		// expands less of Init than this form does: CLTClient and
		// CLTServer::StartHMessageWrite (Client 0x4063d0, 0x44c380),
		// sm_SetObjectSpecialEffectMessage (0x449fa0) and
		// sm_SaveObjectData (0x4246d0). The identical callers must stay:
		// this Init (0x43fe10), the constructor (0x43d3a0), packet_Get,
		// LagOrSend, OnMessageGroupPacket, InitSound, sm_CreateNextObject.
		// No form of this header or of Dynarray.h gives retail's pattern
		// in all of them. Measured (each on all the callers):
		// - A wrapper that has only one call (Init around a body; SetSize
		//   around a body, with Term calling the body as in 3.x; a helper
		//   around Term, around CMoArray::Init, or around the if/else)
		//   uses no budget. Through the wrapper, the body comes later in
		//   the order, so only callers with other inline calls change.
		// - A helper with the two statements Term(); Init(...); (an extra
		//   level) makes StartHMessageWrite call SetSize as retail does,
		//   but then 0x43fe10 calls _DeleteAndDestroyArray and packet_Get
		//   calls _InitArray.
		// - Dead code in Init (about 40 unused locals) makes both
		//   StartHMessageWrite copies and sm_SetObjectSpecialEffectMessage
		//   identical, but LagOrSend, the constructor, packet_Get and
		//   OnMessageGroupPacket lose expansions.
		// - Dead code in CMoArray::SetSize, _DeleteAndDestroyArray,
		//   _InitArray or CMoArray::Init, alone or with dead code in Init:
		//   no combination keeps the constructor and packet_Get and also
		//   fixes StartHMessageWrite.
		// So the difference is probably in the callers, not here.
		// The fix is in the callers: CLTClient::StartHMessageWrite
		// returns pPacket->GetMsg() (an inline accessor with no call
		// that uses budget) and is identical (cs-near-6).
		void			Init(D_WORD maxDataLen, D_WORD growBy)
		{
			m_DataLen = 1;
			m_MaxDataLen = maxDataLen;
			m_Pos = 1;
			m_Unknown3a = 1;
			m_Flags = 0;
			m_Msg.m_pPacket = this;

			if (maxDataLen > m_Data.GetSize())
			{
				m_Data.Term();
				m_Data.Init(maxDataLen, growBy);
			}
			else
			{
				m_Data.SetCacheSize(growBy);
			}
		}

		virtual void	Free();		// Client 0x43fee0, server 0x1001ae5b

		// The count of unread bytes. The message layer tests it after
		// each read (server 0x100128f8, Client 0x431c41). The inline
		// function gives the retail register order: m_Pos is loaded
		// first (`movzx ecx,[eax+38h]`). The expression written in
		// the caller loads m_DataLen first (name ours).
		int				BytesLeft()		{return m_DataLen - m_Pos;}

		// Empties the packet for the next message (name ours). One load
		// of the packet pointer for both stores (s_client.cpp, server
		// 0x1001beea; the two stores written in the caller load the
		// CPacketRef twice).
		void			Reset()			{m_Pos = 1; m_DataLen = 1;}

		// The message interface of the packet (name ours). The inline
		// accessor uses inline budget in the caller: with it,
		// StartHMessageWrite (Client 0x4063d0) expands Init as retail
		// does (the SetSize calls stay out of line).
		LMessageImpl*	GetMsg()		{return &m_Msg;}

		// THE INLINE ORDER (Client.exe, /O2). Each inline helper of
		// this class that retail calls out of line at some sites is two
		// functions: an inline wrapper with the public name that only
		// calls the body (DoReadType, DoWriteType, CalcSpaceLeft; names
		// ours). The out-of-line copies of retail are the bodies.
		// The hybrid compiler (c2 8168) expands the call sites of the
		// caller first, in source order, until its budget is spent. It
		// expands the calls that come from an expanded inline function
		// after that, in the REVERSE order. Through the wrapper, all the
		// body calls are of the second kind: the calls at the start of a
		// caller stay out of line and the calls at the end are expanded,
		// as in retail (ReadNewSoundInfo, Client 0x457940: 3 calls, then
		// 6 expanded copies). With the body called directly, the order
		// is the opposite (6 expanded copies, then 3 calls).
		// A caller that calls the body directly gets the first order:
		// cmoveabstract.cpp WriteObject (Client 0x411580).
		// At /O1 (server.dll) the wrapper is always expanded and the
		// body is always called, but the call then comes before the
		// rest of the expression: netmgr.cpp ReallySendPacket (server
		// 0x1001927c) loads m_DataLen before the call, so it calls
		// CalcSpaceLeft directly.

		// The room left for writes, less 7 bytes, not below 0 (name
		// ours). Out of line: server 0x1000b14d (filetransfer.cpp's
		// copy), Client 0x4434d0 (s_client.cpp's copy).
		// The form matters. With the two statements below, server.dll
		// (/O1) always calls the copy (16 calls, as retail), and
		// Client.exe (/O2) expands it with `jns` (Client 0x447c25). With
		// one statement and an `if`, /O1 expands it; with `?:`, /O2
		// makes `sets`.
		int				GetSpaceLeft()	{return CalcSpaceLeft();}	// the wrapper (see above)
		int				CalcSpaceLeft()
		{
			int space = m_MaxDataLen - m_Pos;
			space -= 7;
			if (space < 0)
				space = 0;
			return space;
		}

		// The packet.cpp functions (names ours).
		BOOL			AddPacket(CPacket *pPacket);			// Client 0x43ff40 (BOOL: `mov eax,1`)
		char*			ReadStringPtr();						// Client 0x43ff90, server 0x1001ae6b
		void			ReadRaw(void *pData, D_WORD len);		// Client 0x43ffe0
		void			WriteString(char *pStr);				// Client 0x440060
		void			WriteRaw(void *pData, D_WORD len);		// Client 0x4400a0

		// Reads a T from the end of the data and makes the data
		// shorter (name ours). No error: 0 if there are not enough
		// bytes. Server 0x1001e9dc ReadTypeFromEnd<DBYTE> (s_net.cpp's
		// copy); Client.exe expands it (0x449111).
		template<class T>
		T				ReadTypeFromEnd(T dummy)
		{
			T val;

			if ((DDWORD)(m_DataLen - m_Pos) >= sizeof(T))
			{
				val = *(T*)&m_Data.GetArray()[m_DataLen - sizeof(T)];
				m_DataLen -= sizeof(T);
			}
			else
			{
				val = 0;
			}

			return val;
		}

		// The template type comes in with the dummy argument; the code
		// does not read it. Client.exe expands these into most
		// callers; the out-of-line copies are COMDATs (Client 0x4221a0
		// ReadType<D_WORD>, 0x422220 ReadType<DDWORD>, 0x42a840
		// ReadType<DBYTE>; server 0x1000b49e ReadType<D_WORD>,
		// 0x10010955 <DBYTE>, 0x100109bd <DDWORD>, 0x10010a27 <float>).
		// The float copy shows that the dummy is a T by value: the
		// caller pushes 0.0f with `fldz; fstp [esp]` (server 0x1001295e).
		//
		// On an overrun the function returns an uninitialized value
		// (Client 0x422210 reads the local that it did not set).
		// RETAIL BUG: the caller gets a random value after an overrun.
		template<class T>
		T				ReadType(T dummy)	{return DoReadType(dummy);}	// the wrapper (see above)

		template<class T>
		T				DoReadType(T dummy)
		{
			T val;

			if (m_Pos + sizeof(T) < m_Data.GetSize() && m_Pos + sizeof(T) <= m_DataLen)
			{
				T *pVal = (T*)&m_Data.GetArray()[m_Pos];
				val = *pVal;
				m_Pos += sizeof(T);
			}
			else
			{
				m_Flags |= PACKETFLAG_READOVERFLOW;
#ifdef LITHTECH_MODERN
				// M-B35: 0, not a random value. The position goes to the
				// end, thus a loop that reads up to the end stops.
				val = 0;
				if (m_Pos < m_DataLen)
					m_Pos = m_DataLen;
#endif
				GENERATE_ERROR(1, CPacket::ReadType, LT_ERROR, "ERROR: Packet read overrun!");
			}

			return val;
		}

		// Client 0x401830 WriteType<DBYTE>, 0x4222a0 <D_WORD>,
		// 0x422c30 <DDWORD>; server 0x1000b50b <D_WORD>,
		// 0x1000b59f <DDWORD>. The data array grows one byte at a time
		// (CMoArray::Append, server 0x1000b633 Insert).
		template<class T>
		void			DoWriteType(T val)
		{
			if (m_Pos + sizeof(T) < m_MaxDataLen)
			{
				while (m_DataLen + sizeof(T) >= m_Data.GetSize())
					m_Data.Append(0);

				*(T*)&m_Data.GetArray()[m_Pos] = val;
				m_Pos += sizeof(T);
				m_DataLen += sizeof(T);
			}
			else
			{
				GENERATE_ERROR(1, CPacket::WriteType, LT_ERROR, "ERROR: Packet write overrun!");
				m_Flags |= PACKETFLAG_WRITEOVERFLOW;
			}
		}

		// The wrapper (see above).
		template<class T>
		void			WriteType(T val)	{DoWriteType(val);}

	public:

		// +0x00 vptr, +0x04 m_RefCount (CRefObject).

		// The LMessage that the game gets for this packet (HMESSAGEREAD,
		// HMESSAGEWRITE). Its m_pPacket points back here.
		LMessageImpl	m_Msg;				// +0x08 (Client 0x43d3b5 vptr 0x47b9d4; 0x432551 ReadMessageFL `lea ecx,[esi+8]`)

		D_WORD			m_DataLen;			// +0x34 (Client 0x4221ba ReadType)
		D_WORD			m_MaxDataLen;		// +0x36 (Client 0x4222ac WriteType)
		D_WORD			m_Pos;				// +0x38 (Client 0x4221a1 ReadType)
		D_WORD			m_Unknown3a;		// +0x3a set to 1 by Init (Client 0x43fe2a); no reader found
		CBaseConn		*m_pSender;			// +0x3c the connection that sent it (Client 0x433d68 CLocalDriver::GetPacket, 0x43d090 CNetMgr::GetPacket)
		DDWORD			m_Flags;			// +0x40 PACKETFLAG_ (Client 0x4221d6 ReadType)
		CMLLNode		m_FreeLink;			// +0x44 the node in the free list; m_pObject = this (Client 0x43fee0 Free)
		CMoArray<DBYTE>	m_Data;				// +0x50 m_pArray +0x50, m_nElements +0x54, cache +0x58/+0x5a (Client 0x4222d4 WriteType)
	};

	typedef char __check_CPacket[(sizeof(CPacket) == 0x5c) ? 1 : -1];


	// ---------------------------------------------------------------- //
	// The packet free list (packet.cpp; names ours).
	// ---------------------------------------------------------------- //

	// A pointer that holds a reference. packet_Get returns one by
	// value (Client 0x43fcf0 takes the hidden return pointer and
	// AddRefs through slot 1). LMessageImpl::ReadMessageFL (Client
	// 0x432520) copies it (AddRef), then destroys the temporary
	// (Release, slot 2).
	class CPacketRef
	{
	public:
						CPacketRef()						{m_pPacket = DNULL;}
						// shellnet.cpp: `CPacketRef ref = (CPacket*)packet_Get();`
						// keeps the temporary and the copy (Client 0x459722).
						CPacketRef(CPacket *pPacket)
						{
							m_pPacket = pPacket;
							if (m_pPacket)
								m_pPacket->AddRef();
						}
						CPacketRef(const CPacketRef &other)
						{
							m_pPacket = other.m_pPacket;
							if (m_pPacket)
								m_pPacket->AddRef();
						}
						~CPacketRef()
						{
							if (m_pPacket)
								m_pPacket->Release();
						}

		// Server 0x1000b479 (out of line at /O1; ServerDE
		// SetObjectFilenames 0x10025629 calls it with the
		// packet_Get temporary). Client.exe expands it (0x4517b2).
		// The return value is the packet (`mov eax,[esi]`).
		CPacket*		operator=(const CPacketRef &other)
		{
			if (m_pPacket)
				m_pPacket->Release();

			m_pPacket = other.m_pPacket;
			if (m_pPacket)
				m_pPacket->AddRef();

			return m_pPacket;
		}

		// Server 0x1000e10c (out of line at /O1). sm_CreateServerData
		// clears SObjData::m_cSpecialEffectMsg with it (server 0x10026f49).
		CPacket*		operator=(CPacket *pPacket)
		{
			if (m_pPacket)
				m_pPacket->Release();

			m_pPacket = pPacket;
			if (m_pPacket)
				m_pPacket->AddRef();

			return m_pPacket;
		}

		CPacket*		operator->()						{return m_pPacket;}
						operator CPacket*()					{return m_pPacket;}

		CPacket			*m_pPacket;
	};

	// Client 0x43fc80: one more user of the packet system.
	void packet_Init();

	// Client 0x43fc90: the last user frees all the packets of the
	// free list.
	void packet_Term();

	// Client 0x43fcf0: a packet from the free list, or a new one.
	// Init(0x400, 0x400) on it.
	CPacketRef packet_Get();

	// The free list (Client 0x48bf08 m_nElements, 0x48bf0c m_pHead;
	// its static constructor is Client 0x43fc40, the destructor
	// 0x43fc70 through atexit).
	extern CMultiLinkList<CPacket*> g_FreePackets;

	// Client 0x48bf10: the count of packet_Init calls. Signed: packet_Term
	// tests it with `jle` (Client 0x43fc97).
	extern int g_PacketInitCount;

	// Client 0x48bf14: the number of packets that packet_Get made.
	extern DDWORD g_nPacketsAllocated;


#endif  // __PACKET_H__
