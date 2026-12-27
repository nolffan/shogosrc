// gdenum.cpp -- DirectDraw device enumeration.
//
// soft.ren 0x100074a0 .. 0x10007730: 3 functions, 656 bytes.
//
// The enumeration callbacks and EnumDevices ("DDRAW.DLL",
// "DirectDrawEnumerateExA").
//
// Evidence: Register entry 0x100074ac is called from 0x10007630. The
// strings .data1 0x10063990 .. 0x10063a70. 0x10007607 (a row of the csv)
// is a block of 0x100074a0.
//
// Related source: d3d.ren gdenum.cpp; PH gdenum.cpp
//
// Functions (retail address, size, probable name):
//   0x100074a0   400  soft_EnumDDrawCallback (register entry 0x100074ac)
//   0x10007630    48  soft_EnumDDrawCallbackEx
//   0x10007660   208  soft_EnumDevices
//
// This file needs /Qip (the register entry 0x100074ac), as in d3d.ren.


// Includes...

#include <windows.h>
#include <ddraw.h>
#include <string.h>
#include "common_stuff.h"


// Defines...

// The head of the device list: a DLink (dlink.h) in common_init.cpp. Its
// layout is the first three members of D3DDeviceInfo.
#define g_DeviceHead	(*(D3DDeviceInfo*)&g_Devices)

static BOOL WINAPI soft_EnumDDrawCallback(GUID *pGUID, LPSTR pDesc, LPSTR pName, LPVOID pContext);
static BOOL WINAPI soft_EnumDDrawCallbackEx(GUID *pGUID, LPSTR pDesc, LPSTR pName, LPVOID pContext, HMONITOR hMonitor);

typedef HRESULT (WINAPI *DDEnumerateExFn)(LPDDENUMCALLBACKEXA lpCallback, LPVOID lpContext, DWORD dwFlags);


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_EnumDDrawCallback   [0x100074a0]
//
//	PURPOSE:	Adds a DirectDraw device to the device list.
// ----------------------------------------------------------------------- //

static BOOL WINAPI soft_EnumDDrawCallback(GUID *pGUID, LPSTR pDesc, LPSTR pName, LPVOID pContext)
{
	LPDIRECTDRAW pDD;
	DDCAPS hwCaps, helCaps;
	D3DDeviceInfo *pDevice;

	if (DirectDrawCreate(pGUID, &pDD, NULL) != DD_OK)
		return(TRUE);

	memset(&hwCaps, 0, sizeof(hwCaps));
	hwCaps.dwSize = sizeof(hwCaps);
	memset(&helCaps, 0, sizeof(helCaps));
	helCaps.dwSize = sizeof(helCaps);

	if (pDD->GetCaps(&hwCaps, &helCaps) != DD_OK)
	{
		pDD->Release();
		return(TRUE);
	}

	pDevice = (D3DDeviceInfo*)dalloc(sizeof(D3DDeviceInfo));
	if (pDevice)
	{
		pDevice->m_bHardware = !!(hwCaps.dwCaps & DDCAPS_3D);
		pDevice->m_pData = pDevice;

		if (pGUID)
		{
			pDevice->m_DriverGUID = *pGUID;
			pDevice->m_pDriverGUID = &pDevice->m_DriverGUID;
		}
		else
		{
			pDevice->m_pDriverGUID = NULL;
		}

		strncpy(pDevice->m_Name, pName, sizeof(pDevice->m_Name));
		strncpy(pDevice->m_Desc, pDesc, sizeof(pDevice->m_Desc));
#ifdef LITHTECH_MODERN
		pDevice->m_Name[sizeof(pDevice->m_Name)-1] = 0;
		pDevice->m_Desc[sizeof(pDevice->m_Desc)-1] = 0;
#endif

		pDevice->m_pPrev = &g_DeviceHead;
		pDevice->m_pNext = g_DeviceHead.m_pNext;
		pDevice->m_pPrev->m_pNext = pDevice->m_pNext->m_pPrev = pDevice;
	}

	pDD->Release();
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_EnumDDrawCallbackEx   [0x10007630]
// ----------------------------------------------------------------------- //

static BOOL WINAPI soft_EnumDDrawCallbackEx(GUID *pGUID, LPSTR pDesc, LPSTR pName, LPVOID pContext, HMONITOR hMonitor)
{
	return(soft_EnumDDrawCallback(pGUID, pDesc, pName, pContext));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	soft_EnumDevices   [0x10007660]
//
//	PURPOSE:	Fills the device list. It uses DirectDrawEnumerateExA if
//				ddraw.dll has it, otherwise DirectDrawEnumerateA.
// ----------------------------------------------------------------------- //

BOOL soft_EnumDevices()
{
	HMODULE hDDraw;
	DDEnumerateExFn fn;

	soft_FreeDeviceList();

	hDDraw = GetModuleHandle("DDRAW.DLL");
	if (hDDraw)
	{
		fn = (DDEnumerateExFn)GetProcAddress(hDDraw, "DirectDrawEnumerateExA");
		if (fn)
		{
			if (fn(soft_EnumDDrawCallbackEx, NULL,
				DDENUM_ATTACHEDSECONDARYDEVICES | DDENUM_DETACHEDSECONDARYDEVICES | DDENUM_NONDISPLAYDEVICES) == DD_OK)
			{
				return(TRUE);
			}

			AddDebugMessage(1, "DirectDrawEnumerateExA failed, using DirectDrawEnumerate");
		}
		else
		{
			AddDebugMessage(1, "Unable to get DirectDrawEnumerateExA proc address, using DirectDrawEnumerate");
		}
	}
	else
	{
		AddDebugMessage(1, "Unable to get ddraw.dll module handle");
	}

	soft_FreeDeviceList();
	return(DirectDrawEnumerate(soft_EnumDDrawCallback, NULL) == DD_OK);
}
