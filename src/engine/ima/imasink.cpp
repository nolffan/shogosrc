// ----------------------------------------------------------------------- //
//
// MODULE  : IMASINK.CPP
//
// PURPOSE : CNotifySink, the notification sink that ima.dll gives to the
//           engine of the Interactive Music Architecture
//
// NOTES   : Retail range 0x100029b0..0x10002b40. Three notifications go
//           to CIMAMgr; the sink ignores the others. The linker keeps one
//           copy of the identical "ignore" functions (one for each number
//           of arguments).
//
// ----------------------------------------------------------------------- //


// Includes...

#include <windows.h>
#include <objbase.h>
#include <string.h>

#include "imamgr.h"

#include <initguid.h>
#include "imaguids.h"


// ----------------------------------------------------------------------- //
// 0x100029b0

HRESULT STDMETHODCALLTYPE CNotifySink::QueryInterface(REFIID riid, void **ppv)
{
	if (IsEqualIID(riid, IID_IMA_45) || IsEqualIID(riid, IID_IUnknown))
	{
		AddRef();
		*ppv = this;
		return(S_OK);
	}

	return(E_NOINTERFACE);
}


// ----------------------------------------------------------------------- //
// 0x10002a00

ULONG STDMETHODCALLTYPE CNotifySink::AddRef()
{
	return(++m_cRef);
}


// ----------------------------------------------------------------------- //
// 0x10002a10

ULONG STDMETHODCALLTYPE CNotifySink::Release()
{
	ULONG cRef = --m_cRef;
	if (cRef == 0) delete this;

	return(cRef);
}


// ----------------------------------------------------------------------- //
// 0x10002a40

CNotifySink::CNotifySink(CIMAMgr *pMgr)
{
	m_pMgr = pMgr;
	m_cRef = 1;
}


// ----------------------------------------------------------------------- //
// 0x10002a60

CNotifySink::~CNotifySink()
{
}


// ----------------------------------------------------------------------- //
// 0x10002a70

HRESULT STDMETHODCALLTYPE CNotifySink::OnSectionEnd(DWORD a, IAASection *pSection, DWORD c)
{
	return(m_pMgr->OnSectionEnd(pSection) ? S_OK : E_FAIL);
}


// ----------------------------------------------------------------------- //
// 0x10002aa0

HRESULT STDMETHODCALLTYPE CNotifySink::OnSectionStart(DWORD a, IAASection *pSection, DWORD c)
{
	return(m_pMgr->OnSectionStart(pSection) ? S_OK : E_FAIL);
}


// ----------------------------------------------------------------------- //
// 0x10002ad0

HRESULT STDMETHODCALLTYPE CNotifySink::OnMotifEnd(DWORD a, IAAMotif *pMotif, DWORD c)
{
	return(m_pMgr->OnMotifEnd(pMotif) ? S_OK : E_FAIL);
}


// ----------------------------------------------------------------------- //
// The notifications that the sink ignores. The linker folds them:
// 0x10002b00 (2 arguments), 0x10002b10 (3), 0x10002b20 (4), 0x10002b30 (1).

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify16(DWORD a, DWORD b)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify03(DWORD a, DWORD b, DWORD c)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify10(DWORD a, DWORD b, DWORD c, DWORD d)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify08(DWORD a)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify04(DWORD a, DWORD b, DWORD c)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify05(DWORD a, DWORD b, DWORD c)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify07(DWORD a, DWORD b, DWORD c)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify11(DWORD a, DWORD b, DWORD c)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify13(DWORD a, DWORD b, DWORD c, DWORD d)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify14(DWORD a, DWORD b, DWORD c)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify15(DWORD a, DWORD b, DWORD c)
{
	return(S_OK);
}

HRESULT STDMETHODCALLTYPE CNotifySink::OnNotify17(DWORD a)
{
	return(S_OK);
}
