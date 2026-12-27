// gdenum.cpp -- DirectDraw device enumeration.
//
// d3d.ren 0x10029e50 .. 0x1002a0a0: 3 functions, 592 bytes.
//
// DirectDraw device enumeration: the callback 0x10029e50 and 0x1002a000
// (fills the device list at .data 0x100410f0).
//
// Evidence: Register entry 0x10029e5c. GetSupportedModes and Init call
// 0x1002a000. The strings 0x1004bf50 .. 0x1004c010.
//
// Related source: PH gdenum.cpp
//
// This file needs /Qip (the register entry 0x10029e5c). Without it, the
// callback has no register entry.
//
// Functions (retail address, size, name):
//   0x10029e50   368  d3d_EnumDDrawCallback (register entry 0x10029e5c)
//   0x10029fc0    64  d3d_EnumDDrawCallbackEx
//   0x1002a000   160  d3d_EnumDevices


// Includes...

#include <string.h>
#include "d3d_state.h"


// Declarations...

static BOOL WINAPI d3d_EnumDDrawCallback(GUID *pGUID, LPSTR pDesc, LPSTR pName, LPVOID pContext);
static BOOL WINAPI d3d_EnumDDrawCallbackEx(GUID *pGUID, LPSTR pDesc, LPSTR pName, LPVOID pContext, HMONITOR hMonitor);

typedef HRESULT (WINAPI *DDEnumerateExFn)(LPDDENUMCALLBACKEXA lpCallback, LPVOID lpContext, DWORD dwFlags);


// Functions...

// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_EnumDDrawCallback   [0x10029e50]
//
//	PURPOSE:	Adds a DirectDraw device to the device list.
// ----------------------------------------------------------------------- //

static BOOL WINAPI d3d_EnumDDrawCallback(GUID *pGUID, LPSTR pDesc, LPSTR pName, LPVOID pContext)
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
		pDevice->m_Link.m_pData = pDevice;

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

		dl_Insert(&g_Devices, &pDevice->m_Link);
	}

	pDD->Release();
	return(TRUE);
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_EnumDDrawCallbackEx   [0x10029fc0]
//
// NEAR: retail loads the four arguments before "add esp,-16" and keeps
// pContext in ebp and pName in ebx. Ours loads them after it and does not
// use ebp and ebx (it still saves them). Tried: a void call and
// "return(TRUE)", static with forward declarations. The flag and mcpcom
// option tries of d3d_Clear (d3d_draw.cpp) also apply here.
// ----------------------------------------------------------------------- //

static BOOL WINAPI d3d_EnumDDrawCallbackEx(GUID *pGUID, LPSTR pDesc, LPSTR pName, LPVOID pContext, HMONITOR hMonitor)
{
	return(d3d_EnumDDrawCallback(pGUID, pDesc, pName, pContext));
}


// ----------------------------------------------------------------------- //
//	ROUTINE:	d3d_EnumDevices   [0x1002a000]
//
//	PURPOSE:	Fills the device list. It uses DirectDrawEnumerateExA if
//				ddraw.dll has it, otherwise DirectDrawEnumerateA.
// ----------------------------------------------------------------------- //

BOOL d3d_EnumDevices()
{
	HMODULE hDDraw;
	DDEnumerateExFn fn;

	d3d_FreeDeviceList();

#ifdef LITHTECH_D3D9
	// M-21: d3d9.ren has one device (ddemu_DirectDrawEnumerateA), and
	// ddraw.dll's devices are not its devices.
	hDDraw = NULL;
	fn = NULL;
	return(DirectDrawEnumerate(d3d_EnumDDrawCallback, NULL) == DD_OK);
#endif

	hDDraw = GetModuleHandle("DDRAW.DLL");
	if (hDDraw)
	{
		fn = (DDEnumerateExFn)GetProcAddress(hDDraw, "DirectDrawEnumerateExA");
		if (fn)
		{
			if (fn(d3d_EnumDDrawCallbackEx, NULL,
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

	d3d_FreeDeviceList();
	return(DirectDrawEnumerate(d3d_EnumDDrawCallback, NULL) == DD_OK);
}
