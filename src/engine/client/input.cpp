//------------------------------------------------------------------
//
//	FILE	  : input.cpp
//
//	PURPOSE	  : The input manager of the client: DirectInput devices,
//              the actions, the bindings of the device objects
//              (triggers) to the actions, and the device tracking of
//              the game's control menus.
//
//	NOTE	  : Client.exe only, 0x42aae0..0x42e19d. The names are from
//              the LithTech 3.x engine (kernel/src/sys/win/input.cpp),
//              which is a later form of this file. Shogo uses
//              DirectInput 5 (it asks for 0x500, then 0x300) and
//              IDirectInputDevice2. A trigger state is a fixed point
//              value (x 10000), and a relative or an absolute axis
//              spreads its change over the frame time (the 3.x engine
//              uses a float state and an average).
//
//              The functions of the table g_MainInputMgr are cdecl.
//              The helpers are static: the compiler puts each one
//              after its first caller (0x42b2c0 follows 0x42b100).
//
//              Blood II's engine (Client 0x42c670..) has the same file.
//
//------------------------------------------------------------------

// Includes....
#include "bdefs.h"

#define DIRECTINPUT_VERSION		0x0500
#include <dinput.h>

#include "console.h"
#include "input.h"
#ifdef LITHTECH_MODERN

#include "m16_rawmouse.h"	// M-16: raw mouse input (shogosrc docs/MODERN.md)
#include "m17_gamepad.h"		// M-17: ##gamepad, an XInput pad
#endif


// Defined in other files (to headers at integration)

	// dsys_interface.cpp (the 3.x names).
	void*	dsi_GetInstanceHandle();							// Client 0x421280
	void*	dsi_GetMainWindow();								// Client 0x421290

	// The engine variables (engine_vars.cpp).
	extern long		g_CV_InputDebug;						// Client 0x48b1ec
	extern long		g_CV_JoystickDisable;					// Client 0x48b1f0
	extern long		g_CV_InputRate;							// Client 0x48b210


// ------------------------------------------------------------------ //
// Definitions.
// ------------------------------------------------------------------ //

// How DirectEngine sees a device object.
enum InputType
{
	Input_PushButton=0,
	Input_ToggleButton=1,
	Input_AbsAxis=2,
	Input_RelAxis=3,
	Input_Pov=4
};

// The most device objects that one device can bind (the trigger
// table: Client 0x42be29 clears 0x96 dwords).
#define MAX_OBJECT_BINDINGS		150

// The events that ReadInput reads from a device in one frame.
#define INPUT_BUFFER_SIZE		64

// The most actions (AddAction, Client 0x42c175).
#define MAX_ACTIONS				100

// An action code at this value or less sends the trigger value to the
// console variable with the name of the action.
#define ACTION_CONSOLEVAR		-10000

// A trigger state is the DirectInput value times this.
#define STATE_SCALE				10000


// One object (axis, button, key) of a device, as DirectInput gives it
// for the device tracking. 0x11c bytes (Client 0x42d575).
struct TrackObjectInfo
{
	GUID		guidType;			// +0x00
	DWORD		dwOfs;				// +0x10
	DWORD		dwType;				// +0x14
	TCHAR		tszName[MAX_PATH];	// +0x18
};


// ------------------------------------------------------------------ //
// Action definitions. 0x2c bytes (Client 0x42c192).
// ------------------------------------------------------------------ //

class ActionDef
{
	public:

				ActionDef()
				{
					m_pPrev = m_pNext = this;
				}

		int		m_ActionCode;						// +0x00
		char	m_ActionName[MAX_ACTIONNAME_LEN];	// +0x04

		ActionDef	*m_pPrev, *m_pNext;				// +0x24, +0x28

};

// Client 0x48b470.
ActionDef g_ActionDefHead;


// Client 0x48b5ec.
static ConsoleState		*g_pInputConsoleState;


// ------------------------------------------------------------------ //
// Device-to-action mappings.
// ------------------------------------------------------------------ //

class CTriggerActionConsoleVar;

// The console variables of the TriggerActions. Client 0x48b5f0.
static CTriggerActionConsoleVar*	g_lstTriggerActionConsoleVariables = NULL;

// 0x18 bytes (Client 0x42c4c0).
class TriggerAction
{
	public:

						TriggerAction()
						{
							m_pConsoleString = NULL;
							m_pAction = NULL;
							m_pNext = NULL;
							m_pConsoleVar = NULL;
						}

						inline ~TriggerAction();

		// Both zero if it's not using range.
		float			m_RangeLow, m_RangeHigh;		// +0x00, +0x04

		// If this is not NULL, the action is a console string instead of an ActionDef.
		char			*m_pConsoleString;				// +0x08

		ActionDef		*m_pAction;						// +0x0c
		TriggerAction	*m_pNext;						// +0x10

		// The console variable that the trigger value goes to (NULL if none).
		CTriggerActionConsoleVar*	m_pConsoleVar;		// +0x14

};


class DeviceDef;

// A device object that has bindings. 0x144 bytes (Client 0x42cb46).
class TriggerObject : public CGLLNode
{
	public:

						TriggerObject()
						{
							m_State = 0;
							m_bJustWentDown = TRUE;
						}

						~TriggerObject()
						{
							TriggerAction	*pCur, *pNext;

							pCur = m_pActionHead;
							while( pCur )
							{
								pNext = pCur->m_pNext;
								delete pCur;
								pCur = pNext;
							}
						}

		// Info on the trigger (key, mouse axis, or mouse button...)
		TCHAR			m_TriggerName[INPUTNAME_LEN];	// +0x08
		TCHAR			m_RealName[INPUTNAME_LEN];		// +0x6c (like if m_TriggerName is ##21, this could be 'Space bar').
		DWORD			m_diType;						// +0xd0
		GUID			m_diGuid;						// +0xd4
		InputType		m_InputType;					// +0xe4 What DirectEngine sees it as.
		DWORD			m_StateIndex;					// +0xe8 index in the object state data array

		// The state of the trigger (the value times STATE_SCALE for the
		// axes and the hats).
		DWORD			m_State;						// +0xec
		BOOL			m_bJustWentDown;				// +0xf0

		// The axis interpolation: the change of the last events is
		// spread over m_dwTimeLeft milliseconds at m_fRate per
		// millisecond.
		BOOL			m_bInterpolating;				// +0xf4
		long			m_LastValue;					// +0xf8 the last value of an absolute axis
		DWORD			m_dwLastTimeStamp;				// +0xfc
		DWORD			m_dwTimeLeft;					// +0x100
		float			m_fRate;						// +0x104

		// If it's a relative axis trigger, this scales the value.
		float			m_Scale;						// +0x108

		// scale an axis value to a range if these are not both 0.0
		float			m_fRangeScaleMin;				// +0x10c
		float			m_fRangeScaleMax;				// +0x110
		float			m_fRangeScaleMultiplier;		// +0x114
		float			m_fRangeScaleOffset;			// +0x118
		float			m_fRangeScaleMultiplierLo;		// +0x11c
		float			m_fRangeScaleOffsetLo;			// +0x120
		float			m_fRangeScaleMultiplierHi;		// +0x124
		float			m_fRangeScaleOffsetHi;			// +0x128
		float			m_fRangeScalePreCenterOffset;	// +0x12c
		float			m_fRangeScalePreCenter;			// +0x130

		// Which device it comes from.
		DeviceDef		*m_pDevice;						// +0x134

		// The actions it will trigger.
		TriggerAction	*m_pActionHead;					// +0x138

		// Data range.
		float			m_DataMin;						// +0x13c
		float			m_DataMax;						// +0x140

};


// Not used: only its constructor and its destructor are in the
// binary (Client 0x42ab10, 0x42ab40). Client 0x48b318.
static TriggerObject	g_TriggerHead;


// Holds the console variable of a TriggerAction. 12 bytes
// (Client 0x42c493).
class CTriggerActionConsoleVar
{
	public:
					CTriggerActionConsoleVar()
					{
						m_pTriggerAction = NULL;
						m_pCommandVar = NULL;
					}

					~CTriggerActionConsoleVar()
					{
						m_pTriggerAction = NULL;
						m_pCommandVar = NULL;

						// remove from global list
						if (g_lstTriggerActionConsoleVariables == this)
						{
							g_lstTriggerActionConsoleVariables = this->m_pNext;
						}
						else
						{
							CTriggerActionConsoleVar* pConVar = g_lstTriggerActionConsoleVariables;
							while (pConVar != NULL)
							{
								if (pConVar->m_pNext == this)
								{
									pConVar->m_pNext = this->m_pNext;
									pConVar = NULL;
								}
								else pConVar = pConVar->m_pNext;
							}
						}
					}

					void InitCommandVar()
					{
						m_pCommandVar = cc_FindConsoleVar(g_pInputConsoleState, GetCommandName());
					}

					char* GetCommandName()
					{
						if (m_pTriggerAction == NULL) return NULL;
						return m_pTriggerAction->m_pAction->m_ActionName;
					}

					void SetFloat(float nVal)
					{
						char sConValue[100];

						if (m_pTriggerAction != NULL)
						{
							_snprintf(sConValue, sizeof(sConValue), "%f", nVal);
							sConValue[sizeof(sConValue)-1] = 0;
							cc_SetConsoleVariable(g_pInputConsoleState, GetCommandName(), sConValue);
						}
					}

					float GetFloat()
					{
						if (m_pCommandVar == NULL) return 0.0f;
						else return m_pCommandVar->floatVal;
					}

		// trigger action that contains this console var
		TriggerAction*				m_pTriggerAction;	// +0x00

		// pointer to data structure that holds information about the console variable
		LTCommandVar*				m_pCommandVar;		// +0x04

		// pointer to next item in the list
		CTriggerActionConsoleVar*	m_pNext;			// +0x08
};


// A DirectInput device. 0x300 bytes (Client 0x42ae32).
class DeviceDef
{
	public:

					DeviceDef()
					{
						m_pDevice = NULL;
						m_bTracking = FALSE;
						m_bTrackingOnly = FALSE;
						m_dwLastTime = GetTickCount();
						m_bSysMouse = FALSE;
						m_pTrackObjects = NULL;
						m_nTrackObjects = 0;
					}

					~DeviceDef()
					{
						GPOS pos;

						for(pos=m_Triggers; pos; )
						{
							delete m_Triggers.GetNext(pos);
						}

						m_Triggers.RemoveAll();
					}

		BOOL		IsJoystick()	{ return LOBYTE(m_DeviceType) == DIDEVTYPE_JOYSTICK; }

		// NULL if this device hasn't been enabled.
		LPDIRECTINPUTDEVICE2	m_pDevice;		// +0x00

		// If it's referenced by one of the special names (##mouse or ##keyboard),
		// then it's stored here and should be saved in the bindings as such.
		char		*m_pSpecialName;			// +0x04

		// How many bytes used to read a state (GetDeviceState()).
		DWORD		m_StateReadSize;			// +0x08

		TCHAR		m_InstanceName[INPUTNAME_LEN];	// +0x0c
		GUID		m_InstanceGuid;				// +0x70
		DWORD		m_DeviceType;				// +0x80

		CGLinkedList<TriggerObject*>	m_Triggers;	// +0x84

		// Trigger object pointers (indexed by device data offset / 4)
		TriggerObject*	m_TriggerTable[MAX_OBJECT_BINDINGS];	// +0x8c

		// Are we tracking this device?
		BOOL		m_bTracking;				// +0x2e4

		// Is this device enabled solely for tracking purposes?
		BOOL		m_bTrackingOnly;			// +0x2e8

		// Info on all objects for this device
		TrackObjectInfo*	m_pTrackObjects;	// +0x2ec
		DWORD				m_nTrackObjects;	// +0x2f0

		DWORD		m_dwLastTime;				// +0x2f4

		BOOL		m_bSysMouse;				// +0x2f8
		DeviceDef	*m_pNext;					// +0x2fc

};


// A force feedback effect. Shogo does not make them, but Term frees
// the list. 0x108 bytes.
class CJoystickEffect
{
	public:

		TCHAR					m_EffectName[256];	// +0x00
		LPDIRECTINPUTEFFECT		m_pEffect;			// +0x100

		CJoystickEffect*		m_pNext;			// +0x104
};


// DirectInput stuff.

	// The window input is attached to. Client 0x48b5f4.
	static HWND				g_InputHWND=NULL;

	// The main DirectInput object. Client 0x48b5f8.
	static LPDIRECTINPUT	g_pDirectInput=NULL;

	// Devices we've enumerated. Client 0x48b5fc.
	static DeviceDef		*g_pDeviceHead=NULL;

	// Force-Feedback effects. Client 0x48b600.
	static CJoystickEffect	*g_pJoystickEffects=NULL;

	// The device of DeviceObjectListProc. Client 0x48b604.
	static DeviceDef		*g_pCurrentEnumDevice=NULL;


// What input_AddTrigger looks for, and what DeviceObjectEnumCallback
// found (the 3.x engine has these in a context structure).
static BOOL						g_bObjectFound;			// Client 0x48b4a0
static BOOL						g_bLookingForSpecial;	// Client 0x48b4a4
static DWORD					g_nSpecialType;			// Client 0x48b49c
static DWORD					g_nSpecialOffset;		// Client 0x48b45c
static GUID						g_SpecialGuid;			// Client 0x48b460
static BOOL						g_bSpecialGuid;			// Client 0x48b4a8
static DIDEVICEOBJECTINSTANCE	g_FoundObject;			// Client 0x48b4b0


TriggerAction::~TriggerAction()
{
	if(m_pConsoleString)
		delete m_pConsoleString;

	// remove the console var
	if (m_pConsoleVar != NULL)
	{
		delete m_pConsoleVar;
		m_pConsoleVar = NULL;
	}
}


// ------------------------------------------------------------------ //
// Helpers.
// ------------------------------------------------------------------ //

// Client 0x42c1e0.
static ActionDef* input_FindAction( char *pActionName )
{
	ActionDef	*pCur;

	pCur = g_ActionDefHead.m_pNext;
	while(pCur != &g_ActionDefHead)
	{
		if( CHelpers::UpperStrcmp(pActionName, pCur->m_ActionName) )
			return pCur;

		pCur = pCur->m_pNext;
	}

	return NULL;
}


// Client 0x42b350.
static DeviceDef* input_FindDeviceByType( DWORD nType )
{
	DeviceDef	*pDev;

	pDev = g_pDeviceHead;
	while( pDev )
	{
		if( LOBYTE( pDev->m_DeviceType ) == nType )
			return pDev;

		pDev = pDev->m_pNext;
	}

	return NULL;
}


// Client 0x42dd90.
static DeviceDef* FindDeviceByTypeWithSkip( DWORD nType, int nSkipNum )
{
	DeviceDef	*pDev;

	pDev = g_pDeviceHead;
	while( pDev )
	{
		if( LOBYTE( pDev->m_DeviceType ) == nType )
		{
			if (nSkipNum <= 0) return pDev;
			else nSkipNum--;
		}

		pDev = pDev->m_pNext;
	}

	return NULL;
}


// Client 0x42b2c0.
static DeviceDef* input_FindDeviceByName( char *pName )
{
	DeviceDef *pDev;

	// Look for it with the normal name.
	pDev = g_pDeviceHead;
	while( pDev )
	{
		if( CHelpers::UpperStrcmp(pName, pDev->m_InstanceName) )
			return pDev;

		pDev = pDev->m_pNext;
	}

	// Look for it by its special name.
	if(stricmp(pName, "##mouse") == 0)
	{
		pDev = input_FindDeviceByType(DIDEVTYPE_MOUSE);
		if(pDev)
			pDev->m_pSpecialName = "##mouse";

		return pDev;
	}
	else if(stricmp(pName, "##keyboard") == 0)
	{
		pDev = input_FindDeviceByType(DIDEVTYPE_KEYBOARD);
		if(pDev)
			pDev->m_pSpecialName = "##keyboard";

		return pDev;
	}

	return NULL;
}


// Client 0x42c360.
static TriggerObject* input_FindTrigger(DeviceDef *pDef, char *pName)
{
	TriggerObject *pCur;
	GPOS pos;

	// Look for it the normal way..
	for(pos=pDef->m_Triggers; pos; )
	{
		pCur = pDef->m_Triggers.GetNext(pos);

		if(stricmp(pCur->m_TriggerName, pName)==0 || stricmp(pCur->m_RealName, pName)==0)
			return pCur;
	}

	return NULL;
}


// Client 0x42ccf0.
static BOOL CALLBACK DeviceObjectEnumCallback( LPCDIDEVICEOBJECTINSTANCE pObj, LPVOID pvRef )
{
	if( g_bLookingForSpecial )
	{
		if( g_bSpecialGuid )
		{
			if( pObj->guidType == g_SpecialGuid )
			{
				// Make sure we have the right offset.
				if( g_nSpecialOffset != 0xFFFFFFFF )
				{
					if( pObj->dwOfs != g_nSpecialOffset )
					{
						return DIENUM_CONTINUE;
					}
				}

				g_bObjectFound = TRUE;
				memcpy( &g_FoundObject, pObj, sizeof(g_FoundObject) );
				return DIENUM_STOP;
			}
		}
		else if( g_nSpecialType != 0xFFFFFFFF )
		{
			if( DIDFT_GETINSTANCE(pObj->dwType) == g_nSpecialType )
			{
				g_bObjectFound = TRUE;
				memcpy( &g_FoundObject, pObj, sizeof(g_FoundObject) );
				return DIENUM_STOP;
			}
		}
		else if( g_nSpecialOffset != 0xFFFFFFFF )
		{
			if( pObj->dwOfs == g_nSpecialOffset )
			{
				g_bObjectFound = TRUE;
				memcpy( &g_FoundObject, pObj, sizeof(g_FoundObject) );
				return DIENUM_STOP;
			}
		}
	}
	else
	{
		if( stricmp( pObj->tszName, (char*)pvRef ) == 0 )
		{
			g_bObjectFound = TRUE;
			memcpy( &g_FoundObject, pObj, sizeof(g_FoundObject) );
			return DIENUM_STOP;
		}
	}

	return DIENUM_CONTINUE;
}


// Client 0x42c690.
static TriggerObject* input_AddTrigger(DeviceDef *pDevice, char *pTriggerName)
{
	HRESULT hResult;
	TriggerObject *pTrigger;
	int inputType;
	DIPROPRANGE dipr;


	g_bLookingForSpecial = FALSE;

	// Setup for special types..
	if(pTriggerName[0] != 0 && pTriggerName[1] != 0)
	{
		if(pTriggerName[0] == '#' && pTriggerName[1] == '#')
		{
			g_bLookingForSpecial = TRUE;
			g_nSpecialType = g_nSpecialOffset = 0xFFFFFFFF;
			g_bSpecialGuid = FALSE;

			if(stricmp(&pTriggerName[2], "x-axis") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_XAxis;
			}
			else if(stricmp(&pTriggerName[2], "y-axis") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_YAxis;
			}
			else if(stricmp(&pTriggerName[2], "z-axis") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_ZAxis;
			}
			else if(stricmp(&pTriggerName[2], "Button 0") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_Button;
				g_nSpecialOffset = DIMOFS_BUTTON0;
			}
			else if(stricmp(&pTriggerName[2], "Button 1") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_Button;
				g_nSpecialOffset = DIMOFS_BUTTON1;
			}
			else if(stricmp(&pTriggerName[2], "Button 2") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_Button;
				g_nSpecialOffset = DIMOFS_BUTTON2;
			}
			else if(stricmp(&pTriggerName[2], "Slider 0") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_Slider;
				g_nSpecialOffset = DIJOFS_SLIDER(0);
			}
			else if(stricmp(&pTriggerName[2], "Slider 1") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_Slider;
				g_nSpecialOffset = DIJOFS_SLIDER(1);
			}
			else if(stricmp(&pTriggerName[2], "POV 0") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_POV;
				g_nSpecialOffset = DIJOFS_POV(0);
			}
			else if(stricmp(&pTriggerName[2], "POV 1") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_POV;
				g_nSpecialOffset = DIJOFS_POV(1);
			}
			else if(stricmp(&pTriggerName[2], "POV 2") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_POV;
				g_nSpecialOffset = DIJOFS_POV(2);
			}
			else if(stricmp(&pTriggerName[2], "POV 3") == 0)
			{
				g_bSpecialGuid = TRUE;
				g_SpecialGuid = GUID_POV;
				g_nSpecialOffset = DIJOFS_POV(3);
			}
			else if(isalnum(pTriggerName[2]))
			{
				g_nSpecialType = (DWORD)atoi(&pTriggerName[2]);
			}
		}
	}

	// Enumerate objects on this device.
	g_bObjectFound = FALSE;
	hResult = pDevice->m_pDevice->EnumObjects( DeviceObjectEnumCallback, (void*)pTriggerName, DIDFT_ALL );
	if( hResult != DI_OK || !g_bObjectFound )
		return NULL;

	// Found an object with that name.  Make sure DirectEngine supports its type of input.
	if( g_FoundObject.dwType & DIDFT_PSHBUTTON )
		inputType = Input_PushButton;
	else if( g_FoundObject.dwType & DIDFT_TGLBUTTON )
		inputType = Input_ToggleButton;
	else if( g_FoundObject.dwType & DIDFT_RELAXIS )
		inputType = Input_RelAxis;
	else if( g_FoundObject.dwType & DIDFT_ABSAXIS )
		inputType = Input_AbsAxis;
	else if( g_FoundObject.dwType & DIDFT_POV )
		inputType = Input_Pov;
	else
		return NULL;

	// Setup a TriggerObject for it.
	// RETAIL BUG: the memset clears the values that the constructor
	// set (m_bJustWentDown is FALSE, not TRUE).
	pTrigger = new TriggerObject;
#ifdef LITHTECH_MODERN
	// M-B30 (docs/MODERN.md). The memset stays: m_bJustWentDown must be
	// FALSE, or a new binding runs its console command at once.
	if( !pTrigger )
		return NULL;
#endif
	memset( pTrigger, 0, sizeof(TriggerObject) );

	pDevice->m_Triggers.AddHead(pTrigger);

	strncpy(pTrigger->m_RealName, pTriggerName, INPUTNAME_LEN);
	strncpy(pTrigger->m_TriggerName, g_FoundObject.tszName, INPUTNAME_LEN);

	pTrigger->m_InputType = (InputType)inputType;
	memcpy( &pTrigger->m_diGuid, &g_FoundObject.guidType, sizeof(GUID) );

	pTrigger->m_diType = g_FoundObject.dwType;

	pTrigger->m_pDevice = pDevice;
	pTrigger->m_Scale = 1.0f;
	pTrigger->m_fRangeScaleMin = 0.0f;
	pTrigger->m_fRangeScaleMax = 0.0f;
	pTrigger->m_fRangeScaleMultiplier = 1.0f;
	pTrigger->m_fRangeScaleOffset = 0.0f;
	pTrigger->m_fRangeScaleMultiplierHi = 1.0f;
	pTrigger->m_fRangeScaleOffsetHi = 0.0f;
	pTrigger->m_fRangeScaleMultiplierLo = 1.0f;
	pTrigger->m_fRangeScaleOffsetLo = 0.0f;
	pTrigger->m_fRangeScalePreCenterOffset = 0.0f;
	pTrigger->m_fRangeScalePreCenter = 0.0f;

	// Get the trigger max range.
	pTrigger->m_DataMin = ( float )DIPROPRANGE_NOMIN;
	pTrigger->m_DataMax = ( float )DIPROPRANGE_NOMAX;
	if (pDevice->m_pDevice && ( inputType == Input_AbsAxis || inputType == Input_Pov ))
	{
		dipr.diph.dwSize = sizeof( DIPROPRANGE );
		dipr.diph.dwHeaderSize = sizeof( DIPROPHEADER );
		dipr.diph.dwObj = g_FoundObject.dwType;
		dipr.diph.dwHow = DIPH_BYID;
		hResult = pDevice->m_pDevice->GetProperty( DIPROP_RANGE, &dipr.diph );
		if( hResult == DI_OK )
		{
			pTrigger->m_DataMin = ( float )dipr.lMin;
			pTrigger->m_DataMax = ( float )dipr.lMax;
		}
	}

	return pTrigger;
}



// --------------------------------------------------------------------- //
// The main function that sets up how we'll communicate with DirectInput
// about the device objects. Client 0x42be10.
// --------------------------------------------------------------------- //

static BOOL input_SetupDeviceFormats( DeviceDef *pDevice )
{
	DIOBJECTDATAFORMAT objectFormats[MAX_OBJECT_BINDINGS];
	DIDATAFORMAT format;
	DIPROPDWORD prop;
	TriggerObject *pTrigger;
	int iTrigger;
	HRESULT hResult;
	DWORD curOffset;
	DWORD dwStates[MAX_OBJECT_BINDINGS];
	TriggerObject *ptr;
	GPOS pos, pos2;


	// Unacquire it.
	pDevice->m_pDevice->Unacquire();

	// Reset the TriggerTable
	memset( pDevice->m_TriggerTable, 0, sizeof(TriggerObject*) * MAX_OBJECT_BINDINGS );

	// Setup the object formats.
	memset( objectFormats, 0, sizeof(DIOBJECTDATAFORMAT)*MAX_OBJECT_BINDINGS );

	iTrigger = 0;
	curOffset = 0;

	for(pos=pDevice->m_Triggers; pos; )
	{
		pTrigger = pDevice->m_Triggers.GetNext(pos);

		if( iTrigger >= MAX_OBJECT_BINDINGS )
			break;

		// make sure we haven't already created on object data instance for this object
		for(pos2=pDevice->m_Triggers; pos2; )
		{
			ptr = pDevice->m_Triggers.GetNext(pos2);

			if( ptr == pTrigger )
				break;

			if(stricmp(ptr->m_TriggerName, pTrigger->m_TriggerName) == 0)
			{
				pTrigger->m_StateIndex = ptr->m_StateIndex;
				goto NextTrigger;
			}
		}

		// create the object data instance
		objectFormats[iTrigger].pguid = &pTrigger->m_diGuid;
		objectFormats[iTrigger].dwOfs = curOffset;
		objectFormats[iTrigger].dwType = pTrigger->m_diType;
		pTrigger->m_StateIndex = iTrigger;

		// put the pointer to this trigger in the TriggerTable
		pDevice->m_TriggerTable[curOffset >> 2] = pTrigger;

		++iTrigger;
		curOffset += 4;

NextTrigger:;
	}


	// Set format.
	memset( &format, 0, sizeof(format) );
	format.dwSize = sizeof(DIDATAFORMAT);
	format.dwObjSize = sizeof(DIOBJECTDATAFORMAT);
	format.rgodf = objectFormats;
	format.dwNumObjs = iTrigger;
	format.dwFlags = pDevice->IsJoystick() ? DIDF_ABSAXIS : DIDF_RELAXIS;
	format.dwDataSize = curOffset;

	hResult = pDevice->m_pDevice->SetDataFormat( &format );
	if( hResult != DI_OK )
		return FALSE;

	pDevice->m_StateReadSize = curOffset;

	// Set the device properties
	prop.diph.dwSize = sizeof (DIPROPDWORD);
	prop.diph.dwHeaderSize = sizeof (DIPROPHEADER);
	prop.diph.dwObj = 0;
	prop.diph.dwHow = DIPH_DEVICE;
	prop.dwData = INPUT_BUFFER_SIZE;

	hResult = pDevice->m_pDevice->SetProperty (DIPROP_BUFFERSIZE, &prop.diph);
	hResult = pDevice->m_pDevice->GetProperty (DIPROP_BUFFERSIZE, &prop.diph);
	if( prop.dwData == 0 )
	{
		return FALSE;
	}


	// Init some data in case we can't read the current state.
	for(pos=pDevice->m_Triggers; pos; )
	{
		pTrigger = pDevice->m_Triggers.GetNext(pos);

		if ((pTrigger->m_InputType == Input_RelAxis) || (pTrigger->m_InputType == Input_AbsAxis))
		{
			pTrigger->m_State = (long)(((pTrigger->m_DataMax - pTrigger->m_DataMin) * 0.5f) + (long)pTrigger->m_fRangeScalePreCenterOffset) * STATE_SCALE;
			pTrigger->m_LastValue = (long)(pTrigger->m_State * 0.0001f);
		}
		else
		{
			pTrigger->m_LastValue = 0;
			pTrigger->m_State = 0;
		}

		pTrigger->m_bInterpolating = FALSE;
		pTrigger->m_dwTimeLeft = 0;
	}


	// Re-acquire it.
	hResult = pDevice->m_pDevice->Acquire();
	if(hResult != DI_OK)
	{
		// DIERR_OTHERAPPHASPRIO: not a big deal, we just don't have focus.
		return hResult == DIERR_OTHERAPPHASPRIO;
	}

	// Init the states of all the triggers for this device
	hResult = pDevice->m_pDevice->GetDeviceState( pDevice->m_StateReadSize, dwStates );
	if( hResult == DI_OK )
	{
		for(pos=pDevice->m_Triggers; pos; )
		{
			pTrigger = pDevice->m_Triggers.GetNext(pos);
			if ((pTrigger->m_InputType == Input_RelAxis) || (pTrigger->m_InputType == Input_AbsAxis))
			{
				pTrigger->m_State = dwStates[pTrigger->m_StateIndex] * STATE_SCALE;
				pTrigger->m_LastValue = (long)(pTrigger->m_State * 0.0001f);
			}
			else
			{
				pTrigger->m_State = dwStates[pTrigger->m_StateIndex];
				pTrigger->m_LastValue = pTrigger->m_State;
			}
		}
	}

	return TRUE;
}


// Client 0x42ae30.
static BOOL CALLBACK DeviceEnumCallback( LPCDIDEVICEINSTANCE pDevice, LPVOID pvRef )
{
	DeviceDef *pDef;

	// RETAIL BUG: the memset clears the values that the constructor
	// set (m_dwLastTime is 0, not the time).
	pDef = new DeviceDef;
#ifdef LITHTECH_MODERN
	if( !pDef )
		return DIENUM_STOP;		// M-B30 (docs/MODERN.md)
#endif
	memset( pDef, 0, sizeof(DeviceDef) );
#ifdef LITHTECH_MODERN
	pDef->m_dwLastTime = GetTickCount();	// M-B30
#endif
	strncpy( pDef->m_InstanceName, pDevice->tszInstanceName, INPUTNAME_LEN );
	memcpy( &pDef->m_InstanceGuid, &pDevice->guidInstance, sizeof(GUID) );
	pDef->m_DeviceType = pDevice->dwDevType;

	pDef->m_pNext = g_pDeviceHead;
	g_pDeviceHead = pDef;

	return DIENUM_CONTINUE;
}


// Client 0x42afe0.
static char* GetDeviceObjectTypeString(LPCDIDEVICEOBJECTINSTANCE pObj)
{
	if(pObj->guidType == GUID_XAxis)
		return "X axis";

	else if(pObj->guidType == GUID_YAxis)
		return "Y axis";

	else if(pObj->guidType == GUID_ZAxis)
		return "Z axis";

	else if(pObj->guidType == GUID_RxAxis)
		return "X axis rotation";

	else if(pObj->guidType == GUID_RyAxis)
		return "Y axis rotation";

	else if(pObj->guidType == GUID_RzAxis)
		return "Z axis rotation";

	else if(pObj->guidType == GUID_Slider)
		return "slider";

	else if(pObj->guidType == GUID_Button)
		return "button";

	else if(pObj->guidType == GUID_Key)
		return "key";

	else if(pObj->guidType == GUID_POV)
		return "POV hat";

	else
		return "unknown";
}


// Client 0x42afb0.
static BOOL CALLBACK ListDeviceObjectsEnumCallback(LPCDIDEVICEOBJECTINSTANCE pObj, LPVOID pvRef)
{
	dsi_ConsolePrint("-    Object %s (type: %s)", pObj->tszName, GetDeviceObjectTypeString(pObj));
	return DIENUM_CONTINUE;
}


// Client 0x42af40.
static BOOL CALLBACK ListDevicesEnumCallback(LPCDIDEVICEINSTANCE pDevice, LPVOID pvRef)
{
	HRESULT hResult;
	LPDIRECTINPUTDEVICE pDIDevice;

	// Try to create it.
	hResult = g_pDirectInput->CreateDevice(pDevice->guidInstance, &pDIDevice, NULL);
	if(hResult == DI_OK)
	{
		dsi_ConsolePrint("- Device %s", pDevice->tszInstanceName);

		hResult = pDIDevice->EnumObjects(ListDeviceObjectsEnumCallback, NULL, DIDFT_ALL);

		pDIDevice->Release();
	}
	else
	{
		dsi_ConsolePrint("- Device %s (unable to create)", pDevice->tszInstanceName);
	}

	return DIENUM_CONTINUE;
}



// --------------------------------------------------------------------- //
// Term.. Client 0x42abc0.
// --------------------------------------------------------------------- //

static void input_Term(InputMgr *pMgr)
{
	DeviceDef		*pDef, *pNext;
	ActionDef		*pCurAction, *pNextAction;
	CJoystickEffect	*pEffect, *pPrev;

#ifdef LITHTECH_MODERN
	// M-16: remove the raw input registration and the subclass.
	M16Raw_Stop();
#endif
	g_pInputConsoleState = NULL;

	// Clear the device defs.
	pDef = g_pDeviceHead;
	while( pDef )
	{
		pNext = pDef->m_pNext;

		if( pDef->m_pDevice )
		{
			pDef->m_pDevice->Unacquire();
			pDef->m_pDevice->Release();
		}

		delete pDef;

		pDef = pNext;
	}
	g_pDeviceHead = NULL;

	// clear the effects
	pEffect = g_pJoystickEffects;
	pPrev = NULL;
	while (pEffect)
	{
		if (pEffect->m_pEffect)
		{
			pEffect->m_pEffect->Unload();
			pEffect->m_pEffect->Release();
		}
		pEffect->m_pEffect = NULL;
		pPrev = pEffect;
		pEffect = pEffect->m_pNext;
		delete pPrev;
	}
	g_pJoystickEffects = NULL;


	// Free DirectInput stuff.
	if( g_pDirectInput )
	{
		g_pDirectInput->Release();
		g_pDirectInput = NULL;
	}


	// Free all action defs.
	pCurAction = g_ActionDefHead.m_pNext;
	while(pCurAction != &g_ActionDefHead)
	{
		pNextAction = pCurAction->m_pNext;
		delete pCurAction;
		pCurAction = pNextAction;
	}

	g_ActionDefHead.m_pPrev = g_ActionDefHead.m_pNext = &g_ActionDefHead;
}


#ifdef LITHTECH_MODERN
// --------------------------------------------------------------------- //
// M-17: add the record of a system device (the keyboard or the mouse)
// without EnumDevices. GetDeviceInfo gives the same name, GUID and type
// as the enumeration.
// --------------------------------------------------------------------- //

static void input_AddSystemDevice( REFGUID guid )
{
	LPDIRECTINPUTDEVICE pDIDevice;
	DIDEVICEINSTANCE instance;

	if( g_pDirectInput->CreateDevice( guid, &pDIDevice, NULL ) != DI_OK )
		return;

	memset( &instance, 0, sizeof(instance) );
	instance.dwSize = sizeof(instance);

	if( pDIDevice->GetDeviceInfo( &instance ) == DI_OK )
		DeviceEnumCallback( &instance, NULL );

	pDIDevice->Release();
}


#endif
// --------------------------------------------------------------------- //
// Init input. Client 0x42adc0.
// --------------------------------------------------------------------- //

static BOOL input_Init(InputMgr *pMgr, ConsoleState *pState)
{
	HRESULT		hResult;

	g_InputHWND = (HWND)dsi_GetMainWindow();
	g_pInputConsoleState = pState;

	// Create the DirectInput object (DirectInput 5, or 3).
	hResult = DirectInputCreate( (HINSTANCE)dsi_GetInstanceHandle(), 0x0500, &g_pDirectInput, NULL );
	if( hResult != DI_OK )
	{
		hResult = DirectInputCreate( (HINSTANCE)dsi_GetInstanceHandle(), 0x0300, &g_pDirectInput, NULL );
		if( hResult != DI_OK )
			return FALSE;
	}

#ifdef LITHTECH_MODERN
	// M-17: no enumeration of the DirectInput devices. The devices are
	// the keyboard, the mouse and ##gamepad, the XInput pad: the
	// DirectInput joysticks are not used (under Wine, one of them is
	// the same pad), and on some Windows 11 machines EnumDevices crashes
	// in dinput.dll.
	input_AddSystemDevice( GUID_SysKeyboard );
	input_AddSystemDevice( GUID_SysMouse );

	if( M17Pad_Available() )
	{
		DIDEVICEINSTANCE padInstance;

		M17Pad_GetInstance( &padInstance );
		DeviceEnumCallback( &padInstance, NULL );
	}

	// M-16: raw input for the mouse axes.
	M16Raw_Start( g_InputHWND );
#else
	// Enumerate devices so we know what's there.
	g_pDirectInput->EnumDevices( 0, DeviceEnumCallback, NULL, DIEDFL_ATTACHEDONLY );
#endif

	return TRUE;
}


// Client 0x42aef0.
static BOOL input_IsInitted(InputMgr *pMgr)
{
	return g_pDirectInput != 0;
}


// Client 0x42af00.
static void input_ListDevices(InputMgr *pMgr)
{
	// RETAIL BUG: without DirectInput, this prints the message and then
	// uses the NULL g_pDirectInput.
	if(!g_pDirectInput)
	{
		dsi_ConsolePrint("Input not initialized");
#ifdef LITHTECH_MODERN
		return;		// M-B30
#endif
	}

	dsi_ConsolePrint("------------ Input devices ------------");
	g_pDirectInput->EnumDevices(0, ListDevicesEnumCallback, NULL, 0);
}


// --------------------------------------------------------------------- //
// Force feedback: Shogo has none (the linker shares this `return 0`,
// Client 0x478c40).
// --------------------------------------------------------------------- //

static long input_PlayJoystickEffect( InputMgr *pMgr, char *pEffectName, float x, float y )
{
	return 0;
}


// Client 0x42b100.
static BOOL input_EnableDevice( InputMgr *pMgr, char *pDeviceName )
{
	DeviceDef *pDevice;
	HRESULT	hResult;
	DIDATAFORMAT format;
	GUID theGuid;
	LPDIRECTINPUTDEVICE pDIDevice;


	if(!input_IsInitted(pMgr))
		return FALSE;


	// Find the device.
	pDevice = input_FindDeviceByName(pDeviceName);
	if( !pDevice )
		return FALSE;

	// Create the device if it hasn't been created yet.
	if( !pDevice->m_pDevice )
	{
		// Do special stuff if it's the mouse.
		theGuid = pDevice->m_InstanceGuid;
		pDevice->m_bSysMouse = FALSE;
		if(stricmp(pDeviceName, "##mouse")==0)
		{
			pDevice->m_bSysMouse = TRUE;
			theGuid = GUID_SysMouse;
		}
		else if(stricmp(pDeviceName, "##keyboard")==0)
		{
			theGuid = GUID_SysKeyboard;
		}

#ifdef LITHTECH_MODERN
		// M-17: ##gamepad is ours, not a DirectInput device.
		hResult = M17Pad_CreateDevice( g_pDirectInput, theGuid, &pDIDevice );
#else
		hResult = g_pDirectInput->CreateDevice( theGuid, &pDIDevice, NULL );
#endif
		if( hResult != DI_OK )
			return FALSE;

		// RETAIL BUG: the first interface (pDIDevice) is not released
		// when QueryInterface succeeds.
		hResult = pDIDevice->QueryInterface( IID_IDirectInputDevice2, (void**)&pDevice->m_pDevice );
		if( hResult != DI_OK )
		{
			pDIDevice->Release();
			return FALSE;
		}
#ifdef LITHTECH_MODERN
		pDIDevice->Release();		// M-B30: m_pDevice has its own reference
#endif

		// Set cooperative level.
		if(pDevice->IsJoystick())
		{
			hResult = pDevice->m_pDevice->SetCooperativeLevel( g_InputHWND, DISCL_EXCLUSIVE|DISCL_FOREGROUND );
		}
		else
		{
			hResult = pDevice->m_pDevice->SetCooperativeLevel( g_InputHWND, DISCL_NONEXCLUSIVE|DISCL_FOREGROUND );
		}

		if( hResult != DI_OK )
		{
			pDevice->m_pDevice->Release();
			pDevice->m_pDevice = NULL;
			return FALSE;
		}

		// Set the data format.  It starts with no device objects used so this part is easy!
		memset( &format, 0, sizeof(format) );
		format.dwSize = sizeof(DIDATAFORMAT);
		format.dwObjSize = sizeof(DIOBJECTDATAFORMAT);
		format.dwFlags = DIDF_RELAXIS;	// We like relative axis.

		if(pDevice->IsJoystick())
		{
			hResult = pDevice->m_pDevice->SetDataFormat( &c_dfDIJoystick );
		}
		else
		{
			hResult = pDevice->m_pDevice->SetDataFormat( &format );
		}

		if( hResult != DI_OK )
		{
			pDevice->m_pDevice->Release();
			pDevice->m_pDevice = NULL;
			return FALSE;
		}

		hResult = pDevice->m_pDevice->Acquire();
	}

	return TRUE;
}


// --------------------------------------------------------------------- //
// This is the main routine that reads input from all devices and sets
// any actions that are on. Client 0x42b380.
//
// NEAR: retail does not share the end of the push button branch
// ("fmul m_Scale; fstp addAmt") with the axis branch: it reloads
// axisOffsets into edi at the end of the axis branch. Ours reloads it
// at the end of the interpolation block, and the compiler then shares
// the tail (6 bytes shorter). The scope of dwLeft/dwStep, the branch
// order, the place of the m_Scale multiply, `addAmt = addAmt * m_Scale`
// and the 3.x block local fCurTriggerState do not change this.
// --------------------------------------------------------------------- //

static void input_ReadInput( InputMgr *pMgr, DBYTE *pActionsOn, float axisOffsets[3] )
{
	DeviceDef *pDevice;
	TriggerObject *pTrigger;
	TriggerAction *pAction;
	DIDEVICEOBJECTDATA data[INPUT_BUFFER_SIZE];
	HRESULT hResult;
	DWORD i;
	DWORD nEvents;
	int actionCode;
	float addAmt;
	DWORD dwTickCount, dwFrameTime;
	DWORD dwTime;
	long delta;
	GPOS pos;
	CTriggerActionConsoleVar* pTrigConVar;
#ifdef LITHTECH_MODERN
	BOOL bRawMouse, bRawGiven, bRawWheel;
	LONG rawDX, rawDY, rawDZ;
	DWORD iRaw;

	// M-16: the raw motion of the mouse since the last frame.
	rawDX = rawDY = rawDZ = 0;
	bRawGiven = bRawWheel = FALSE;
	bRawMouse = M16Raw_IsActive( g_pInputConsoleState );
	if( bRawMouse )
	{
		M16Raw_Take( &rawDX, &rawDY );

		// M-19: and the wheel, when raw input gives it.
		bRawWheel = M16Raw_TakeWheel( &rawDZ );
	}
	else
		M16Raw_Reset();
#endif

	// clear the axis array
	axisOffsets[0] = axisOffsets[1] = axisOffsets[2] = 0.0f;

	// clear all of the axis console variables
	pTrigConVar = g_lstTriggerActionConsoleVariables;
	while(pTrigConVar != NULL)
	{
		pTrigConVar->SetFloat(0.0);
		pTrigConVar->InitCommandVar();
		pTrigConVar = pTrigConVar->m_pNext;
	}

	// Get the time stamp for this frame...
	dwTickCount = GetTickCount( );

	// Query each device.
	pDevice = g_pDeviceHead;
	while( pDevice )
	{
		while( pDevice->m_pDevice )
		{
			// Check for JoystickDisable..
#ifdef LITHTECH_MODERN
			// M-17: JoystickDisable is for the DirectInput joysticks. It
			// does not apply to ##gamepad.
			if(LOBYTE(pDevice->m_DeviceType) == DIDEVTYPE_JOYSTICK && g_CV_JoystickDisable && !M17Pad_IsPad(pDevice->m_InstanceGuid))
				break;
#else
			if(LOBYTE(pDevice->m_DeviceType) == DIDEVTYPE_JOYSTICK && g_CV_JoystickDisable)
				break;
#endif

			dwFrameTime = dwTickCount - pDevice->m_dwLastTime;

			// Poll the device if necessary
			if(pDevice->IsJoystick())
			{
				hResult = pDevice->m_pDevice->Poll();
			}

			memset (data, 0, sizeof(data));

			if(pDevice->m_bSysMouse)
			{
				nEvents = 1;
			}
			else
			{
				nEvents = INPUT_BUFFER_SIZE;
			}

			hResult = pDevice->m_pDevice->GetDeviceData( sizeof(DIDEVICEOBJECTDATA), data, &nEvents, 0 );

			if( hResult != DI_OK )
			{
				if( hResult == DI_BUFFEROVERFLOW )
				{
					dsi_ConsolePrint ("Input buffer overflow on %s", pDevice->m_InstanceName);
				}
				else
				{
					// Attempt to acquire it and retry .. maybe it got lost.
					hResult = pDevice->m_pDevice->Acquire();
					hResult = pDevice->m_pDevice->GetDeviceData( sizeof(DIDEVICEOBJECTDATA), data, &nEvents, 0 );
				}
			}

			if(hResult != DI_OK && hResult != DI_BUFFEROVERFLOW)
				break;

			// Go through each event and update the associated triggers
			// (unless it's a key up event - handle those at the end in
			//  case there was a down-up combination in the same frame)
			for(i = 0; i < nEvents; i++)
			{
				if((data[i].dwOfs>>2) >= pDevice->m_Triggers.GetSize())
					continue;

				// get the trigger associated with this event
				pTrigger = pDevice->m_TriggerTable[data[i].dwOfs >> 2];

#ifdef LITHTECH_MODERN
				// M-16: raw input gives the X and Y axes of the mouse.
				if(bRawMouse && pDevice->m_bSysMouse && pTrigger &&
					(pTrigger->m_diGuid == GUID_XAxis || pTrigger->m_diGuid == GUID_YAxis))
					continue;

				// M-19: and the wheel, when it gives the wheel.
				if(bRawWheel && pDevice->m_bSysMouse && pTrigger && pTrigger->m_diGuid == GUID_ZAxis)
					continue;

#endif
				if(g_CV_InputDebug)
				{
					dsi_ConsolePrint("%s (%s) generated %d", pTrigger->m_TriggerName, pTrigger->m_RealName, data[i].dwData);
				}

				// See if the trigger is a button...
				if ( pTrigger->m_InputType == Input_PushButton )
				{
					// If the button was up, then worry about it later, otherwise save the data...
					if( data[i].dwData != 0 )
					{
						// Did it just go down?
						if(!pTrigger->m_State)
						{
							// Maybe trigger a console command..
							pTrigger->m_bJustWentDown = TRUE;
						}

						pTrigger->m_State = data[i].dwData;
					}

					continue;
				}

				// See if the trigger is a hat...
				if ( pTrigger->m_InputType == Input_Pov )
				{
					pTrigger->m_State = data[i].dwData * STATE_SCALE;
					continue;
				}

				// An axis: add the change to the change that is not used yet.
				if(!pTrigger->m_bInterpolating)
				{
					pTrigger->m_bInterpolating = TRUE;
					pTrigger->m_fRate = 0.0f;
					pTrigger->m_dwTimeLeft = 0;
					pTrigger->m_dwLastTimeStamp = pDevice->m_dwLastTime;
				}
				else
				{
					pTrigger->m_fRate = pTrigger->m_dwTimeLeft * pTrigger->m_fRate;
				}

#ifdef LITHTECH_MODERN
				// M-B31 (docs/MODERN.md): the time stamp can be before the
				// last time of the device. At a high frame rate the time
				// of the frame can be 0, and retail then divides by a time
				// of 0.
				dwTime = data[i].dwTimeStamp - pTrigger->m_dwLastTimeStamp;
				if((long)dwTime < 0)
					dwTime = 0;
				if(pTrigger->m_dwTimeLeft < dwFrameTime*2 || pTrigger->m_dwTimeLeft + dwTime == 0)
				{
					if(dwTime <= (DWORD)g_CV_InputRate)
						dwTime = g_CV_InputRate;
					if(pTrigger->m_dwTimeLeft + dwTime == 0)
						dwTime = 1;
				}
#else
				if(pTrigger->m_dwTimeLeft < dwFrameTime*2)
				{
					dwTime = data[i].dwTimeStamp - pTrigger->m_dwLastTimeStamp;
					if(dwTime <= (DWORD)g_CV_InputRate)
						dwTime = g_CV_InputRate;
				}
				else
				{
					dwTime = data[i].dwTimeStamp - pTrigger->m_dwLastTimeStamp;
				}
#endif

				pTrigger->m_dwTimeLeft += dwTime;
				pTrigger->m_dwLastTimeStamp = data[i].dwTimeStamp;

				if(pTrigger->m_InputType == Input_RelAxis)
				{
					pTrigger->m_fRate = ((float)((long)data[i].dwData * STATE_SCALE) + pTrigger->m_fRate) / pTrigger->m_dwTimeLeft;
				}
				else
				{
					delta = (long)data[i].dwData - pTrigger->m_LastValue;
					pTrigger->m_LastValue = data[i].dwData;
					pTrigger->m_fRate = ((float)(delta * STATE_SCALE) + pTrigger->m_fRate) / pTrigger->m_dwTimeLeft;
				}
			}


#ifdef LITHTECH_MODERN
			// M-16: all of the raw motion of the frame goes to the X and
			// Y axis triggers of the mouse in one step, with no spread
			// over the time. The first pass of the frame gets it; the
			// passes after it get 0.
			if(bRawMouse && pDevice->m_bSysMouse)
			{
				for(iRaw = 0; iRaw < MAX_OBJECT_BINDINGS; iRaw++)
				{
					pTrigger = pDevice->m_TriggerTable[iRaw];
					if(!pTrigger || pTrigger->m_InputType != Input_RelAxis)
						continue;

					if(pTrigger->m_diGuid == GUID_XAxis)
						pTrigger->m_State = (DWORD)(rawDX * STATE_SCALE);
					else if(pTrigger->m_diGuid == GUID_YAxis)
						pTrigger->m_State = (DWORD)(rawDY * STATE_SCALE);
					else if(bRawWheel && pTrigger->m_diGuid == GUID_ZAxis)
						pTrigger->m_State = (DWORD)(rawDZ * STATE_SCALE);	// M-19
					else
						continue;

					pTrigger->m_bInterpolating = FALSE;
					pTrigger->m_dwTimeLeft = 0;
					pTrigger->m_fRate = 0.0f;
				}

				rawDX = rawDY = rawDZ = 0;
				bRawGiven = TRUE;
			}

#endif
			// Go thru each trigger and check the state.
			for(pos=pDevice->m_Triggers; pos; )
			{
				pTrigger = pDevice->m_Triggers.GetNext(pos);

				if(pTrigger->m_InputType == Input_PushButton)
				{
					// Scale the state...
					addAmt = (float)(long)pTrigger->m_State * pTrigger->m_Scale;
				}
				else
				{
					DWORD dwLeft, dwStep;

					// Move the axis on by this frame's part of the change.
					if( pTrigger->m_InputType != Input_Pov && pTrigger->m_bInterpolating )
					{
						dwLeft = pTrigger->m_dwTimeLeft;
						dwStep = dwFrameTime;
						if(dwLeft < dwStep)
							dwStep = dwLeft;

						pTrigger->m_State += (long)(dwStep * pTrigger->m_fRate);

						if(dwLeft > dwStep)
						{
							dwLeft -= dwStep;
						}
						else
						{
							dwLeft = 0;
							pTrigger->m_bInterpolating = FALSE;
							pTrigger->m_LastValue = (long)(pTrigger->m_State * 0.0001f);
							pTrigger->m_fRate = 0.0f;
						}

						pTrigger->m_dwTimeLeft = dwLeft;
					}

					addAmt = (float)(long)pTrigger->m_State * 0.0001f;

					// Scale the state...
					addAmt = DCLAMP(addAmt, pTrigger->m_DataMin, pTrigger->m_DataMax );

					if (pTrigger->m_fRangeScalePreCenterOffset != 0.0)
					{
						if (addAmt <= pTrigger->m_fRangeScalePreCenter)
						{
							addAmt = pTrigger->m_fRangeScaleOffsetLo + (pTrigger->m_fRangeScaleMultiplierLo * addAmt);
						}
						else
						{
							addAmt = pTrigger->m_fRangeScaleOffsetHi + (pTrigger->m_fRangeScaleMultiplierHi * addAmt);
						}
					}
					else
					{
						addAmt = pTrigger->m_fRangeScaleOffset + (pTrigger->m_fRangeScaleMultiplier * addAmt);
					}

					addAmt *= pTrigger->m_Scale;
				}


				// Hit all its actions.
				pAction = pTrigger->m_pActionHead;
				while( pAction )
				{
					if(pAction->m_pConsoleString && pTrigger->m_bJustWentDown && g_pInputConsoleState)
					{
						cc_HandleCommand(g_pInputConsoleState, pAction->m_pConsoleString);
					}
					else if(pAction->m_pAction)
					{
						// Map the trigger state to the action!
						actionCode = pAction->m_pAction->m_ActionCode;
						if(pTrigger->m_InputType == Input_RelAxis && actionCode < 0)
						{
							if( actionCode == -1 )
								axisOffsets[0] += addAmt;
							else if( actionCode == -2 )
								axisOffsets[1] += addAmt;
							else if( actionCode == -3 )
								axisOffsets[2] += addAmt;
							else if( pAction->m_pConsoleVar != NULL)
							{
								pAction->m_pConsoleVar->SetFloat(pAction->m_pConsoleVar->GetFloat() + addAmt);
								if (g_CV_InputDebug) dsi_ConsolePrint("rel Trigger %s set console var %s to %22.12f", pTrigger->m_TriggerName, pAction->m_pConsoleVar->GetCommandName(), (double)(pAction->m_pConsoleVar->GetFloat()));
							}
						}
						else if(pTrigger->m_InputType == Input_AbsAxis )
						{
							if( actionCode < 0 )
							{
								if( actionCode == -1 )
									axisOffsets[0] += addAmt;
								else if( actionCode == -2 )
									axisOffsets[1] += addAmt;
								else if( actionCode == -3 )
									axisOffsets[2] += addAmt;
								else if( pAction->m_pConsoleVar != NULL)
								{
									pAction->m_pConsoleVar->SetFloat(pAction->m_pConsoleVar->GetFloat() + addAmt);
									if (g_CV_InputDebug) dsi_ConsolePrint("abs Trigger %s set console var %s to %22.12f", pTrigger->m_TriggerName, pAction->m_pConsoleVar->GetCommandName(), (double)(pAction->m_pConsoleVar->GetFloat()));
								}
							}
							else if( addAmt >= pAction->m_RangeLow && addAmt <= pAction->m_RangeHigh )
							{
#ifdef LITHTECH_MODERN
								// M-25: 2, not 1, for an axis of the pad
								// (ci_IsCommandOn).
								pActionsOn[actionCode] |= M17Pad_IsPad(pDevice->m_InstanceGuid) ? 2 : 1;
#else
								pActionsOn[actionCode] |= 1;
#endif
							}
						}
						else if ((pTrigger->m_InputType == Input_Pov) && (pAction->m_pConsoleVar != NULL))
						{
							if (pAction->m_pConsoleVar != NULL)
							{
								pAction->m_pConsoleVar->SetFloat(pAction->m_pConsoleVar->GetFloat() + addAmt);
							}
						}
						else if( pTrigger->m_InputType == Input_Pov && actionCode < 0 && addAmt != 65536.0f )
						{
							if( addAmt >= 4500 && addAmt <= 13500 )
							{
								axisOffsets[0] += 30;
							}
							else if( addAmt >= 22500 && addAmt <= 31500 )
							{
								axisOffsets[0] -= 30;
							}

							if( (addAmt >= 31500 && addAmt <= 36000) || (addAmt <= 4500 && addAmt >= 0) )
							{
								axisOffsets[1] -= 30;
							}

							if( addAmt >= 13500 && addAmt <= 22500 )
							{
								axisOffsets[1] += 30;
							}
						}
						else if(pAction->m_RangeLow != 0.0f || pAction->m_RangeHigh != 0.0f)
						{
							if( addAmt >= pAction->m_RangeLow && addAmt <= pAction->m_RangeHigh )
							{
								pActionsOn[actionCode] |= 1;
							}
						}
						else if( actionCode >= 0 )
						{
							pActionsOn[actionCode] |= pTrigger->m_State != 0;
						}
					}

					pAction = pAction->m_pNext;
				}

				// Clear this..
				if(pTrigger->m_InputType == Input_RelAxis)
					pTrigger->m_State = 0;

				pTrigger->m_bJustWentDown = FALSE;
			}

			// Go through any key up events and update the associated triggers
			// Also clear any relative axis data...
			for( i = 0; i < nEvents; i++ )
			{
				if((data[i].dwOfs>>2) >= pDevice->m_Triggers.GetSize())
					continue;

				// get the trigger associated with this event
				pTrigger = pDevice->m_TriggerTable[data[i].dwOfs >> 2];

				// see if the trigger is a button and if it's state has changed to 'up'
				if( pTrigger->m_InputType == Input_PushButton && data[i].dwData == 0 )
				{
					pTrigger->m_State = data[i].dwData;
				}

				if( pTrigger->m_InputType == Input_RelAxis )
				{
					pTrigger->m_State = 0;
				}
			}

			if(nEvents == 0 || !pDevice->m_bSysMouse)
				break;
		}

		// Update the last time...
		pDevice->m_dwLastTime = dwTickCount;

		pDevice = pDevice->m_pNext;
	}
#ifdef LITHTECH_MODERN

	// M-16: the mouse was not read in this frame (an error of
	// DirectInput): its raw motion goes to the next frame.
	if( bRawMouse && !bRawGiven && (rawDX || rawDY) )
		M16Raw_PutBack( rawDX, rawDY );
	if( bRawWheel && !bRawGiven && rawDZ )
		M16Raw_PutBackWheel( rawDZ );		// M-19
#endif
}


// --------------------------------------------------------------------- //
// Flush the DirectInput buffers. Client 0x42bd90.
// --------------------------------------------------------------------- //

static BOOL input_FlushInputBuffers(InputMgr *pMgr)
{
	BOOL bSuccess = TRUE;

	DeviceDef* pDef = g_pDeviceHead;
	while( pDef )
	{
		if ( pDef->m_pDevice )
		{
			DWORD dwItems = INFINITE;
			HRESULT hResult = pDef->m_pDevice->GetDeviceData( sizeof(DIDEVICEOBJECTDATA), NULL, &dwItems, 0 );

			if( hResult != DI_OK && hResult != DI_BUFFEROVERFLOW )
			{
				bSuccess = FALSE;
			}
		}

		pDef = pDef->m_pNext;
	}

	return bSuccess;
}


// Client 0x42bde0.
static DRESULT input_ClearInput()
{
	DeviceDef *pDevice;

#ifdef LITHTECH_MODERN
	// M-16: the raw motion from before (a focus change) is not used.
	M16Raw_Reset();

#endif
	pDevice = g_pDeviceHead;
	while( pDevice )
	{
		if( pDevice->m_pDevice )
		{
			input_SetupDeviceFormats(pDevice);
		}
		pDevice = pDevice->m_pNext;
	}
	return DE_OK;
}


// --------------------------------------------------------------------- //
// You want to add action defs first so there will be something to bind
// to! Client 0x42c170.
// --------------------------------------------------------------------- //

static void input_AddAction(InputMgr *pMgr, char *pActionName, int code)
{
	ActionDef	*pDef;

	if(code >= MAX_ACTIONS)
		return;

	// If there's already an action with that name, change its code.
	pDef = input_FindAction(pActionName);
	if(pDef)
	{
		pDef->m_ActionCode = code;
		return;
	}

	// Ok, add a new one.
	pDef = new ActionDef;
	pDef->m_pPrev = g_ActionDefHead.m_pPrev;
	pDef->m_pNext = &g_ActionDefHead;
	pDef->m_pPrev->m_pNext = pDef->m_pNext->m_pPrev = pDef;
	strncpy(pDef->m_ActionName, pActionName, MAX_ACTIONNAME_LEN);
	pDef->m_ActionCode = code;
}


// --------------------------------------------------------------------- //
// Clear bindings for an input trigger. Client 0x42c220.
// --------------------------------------------------------------------- //

static BOOL input_ClearBindings( InputMgr *pMgr, char *pDeviceName, char *pTriggerName )
{
	DeviceDef *pDef;
	TriggerObject *pTrigger;

	pDef = input_FindDeviceByName(pDeviceName);
	if(pDef && pDef->m_pDevice)
	{
		pTrigger = input_FindTrigger(pDef, pTriggerName);
		if(pTrigger)
		{
			// Delete the trigger and remove it from the list.
			pDef->m_Triggers.RemoveAt(pTrigger);
			delete pTrigger;

			if(g_DebugLevel > 10)
				dsi_ConsolePrint("Cleared bindings for %s (on %s)", pTriggerName, pDeviceName);

			// Re-setup the device data formats / possibly acquire the device.
			return input_SetupDeviceFormats(pDef);
		}
	}

	return FALSE;
}


// --------------------------------------------------------------------- //
// Add a binding for a device. Client 0x42c3c0.
// --------------------------------------------------------------------- //

static BOOL input_AddBinding(InputMgr *pMgr,
	char *pDeviceName, char *pTriggerName, char *pActionName,
	float rangeLow, float rangeHigh)
{
	TriggerObject				*pTrigger;
	TriggerAction				*pAction;
	CTriggerActionConsoleVar	*pConVar = NULL;
	ActionDef					*pActionDef;
	DeviceDef					*pDevice;
	float temp;


	if(rangeLow > rangeHigh)
	{
		temp = rangeLow;
		rangeLow = rangeHigh;
		rangeHigh = temp;
	}

	if (stricmp(pDeviceName, "Joystick 1") == 0)
	{
	}


	pDevice = input_FindDeviceByName(pDeviceName);
	if( !pDevice )
		return FALSE;

	if( !pDevice->m_pDevice )
		return FALSE;

	pTrigger = input_FindTrigger(pDevice, pTriggerName);
	if(!pTrigger)
	{
		pTrigger = input_AddTrigger(pDevice, pTriggerName);
		if(!pTrigger)
			return FALSE;
	}

	if(strlen(pActionName) > 1 && pActionName[0] == '*')
	{
		pActionDef = NULL;
	}
	else
	{
		// find the action
		pActionDef = input_FindAction(pActionName);
		if( !pActionDef )
			return FALSE;

	    // If we are using a console variable to send input data to the game set it up
		if (pActionDef->m_ActionCode <= ACTION_CONSOLEVAR)
		{
			// make a new console var
			pConVar = new CTriggerActionConsoleVar;
#ifdef LITHTECH_MODERN
			if( !pConVar )
				return FALSE;		// M-B30
#endif

			// add to list of console vars for trigger actions
			pConVar->m_pNext = g_lstTriggerActionConsoleVariables;
			g_lstTriggerActionConsoleVariables = pConVar;
		}
	}

	// Add the action.
	pAction = new TriggerAction;
#ifdef LITHTECH_MODERN
	if( !pAction )
	{
		delete pConVar;		// M-B30
		return FALSE;
	}
#endif
	pAction->m_pNext = pTrigger->m_pActionHead;
	pAction->m_RangeLow = rangeLow;
	pAction->m_RangeHigh = rangeHigh;
	pAction->m_pConsoleVar = pConVar;

    if (pConVar != NULL) pConVar->m_pTriggerAction = pAction;

	// If pActionDef is NULL then it's a console string.
	pAction->m_pAction = pActionDef;
	if(!pActionDef)
	{
		pAction->m_pConsoleString = new char[strlen(pActionName)];
		if(!pAction->m_pConsoleString)
		{
			delete pAction;
			return FALSE;
		}
		strcpy(pAction->m_pConsoleString, &pActionName[1]);
	}

	pTrigger->m_pActionHead = pAction;

	// Re-setup the device data formats / possibly acquire the device.
	if(!input_SetupDeviceFormats(pDevice))
	{
		// Get rid of the trigger we just tried to add.
		if(pTrigger->m_pActionHead == pAction)
		{
			pTrigger->m_pActionHead = pAction->m_pNext;
			delete pAction;
		}

		input_SetupDeviceFormats(pDevice);
		return FALSE;
	}

	if(g_DebugLevel > 10)
		dsi_ConsolePrint("Bound %s (on %s) to action %s", pTriggerName, pDeviceName, pActionName);

	return TRUE;
}


// --------------------------------------------------------------------- //
// Sets the trigger's scale. Client 0x42cdd0.
// --------------------------------------------------------------------- //

static BOOL input_ScaleTrigger( InputMgr *pMgr, char *pDeviceName, char *pTriggerName, float scale, float fRangeScaleMin, float fRangeScaleMax, float fRangeScalePreCenterOffset )
{
	DeviceDef		*pDevice;
	TriggerObject	*pTrigger;

	scale = DCLAMP(scale, -500.0f, 500.0f);

	pDevice = input_FindDeviceByName(pDeviceName);
	if( !pDevice )
		return FALSE;

	pTrigger = input_FindTrigger(pDevice, pTriggerName);
	if( !pTrigger )
		return FALSE;

	pTrigger->m_Scale = scale;

	if ((fRangeScaleMin != 0.0f) || (fRangeScaleMax != 0.0f))
	{
		pTrigger->m_fRangeScaleMin = fRangeScaleMin;
		pTrigger->m_fRangeScaleMax = fRangeScaleMax;

		float fDataMinMinusMax = pTrigger->m_DataMin - pTrigger->m_DataMax;
		if (fDataMinMinusMax != 0.0f) pTrigger->m_fRangeScaleMultiplier = (fRangeScaleMin - fRangeScaleMax) / fDataMinMinusMax;
		else pTrigger->m_fRangeScaleMultiplier = 1.0f;
		pTrigger->m_fRangeScaleOffset = fRangeScaleMin - (pTrigger->m_fRangeScaleMultiplier * pTrigger->m_DataMin);

		pTrigger->m_fRangeScalePreCenterOffset = fRangeScalePreCenterOffset;
		if (fRangeScalePreCenterOffset != 0.0f)
		{
			float fDataCenter = ((pTrigger->m_DataMax - pTrigger->m_DataMin) / 2.0f) + fRangeScalePreCenterOffset + pTrigger->m_DataMin;
			float fRangeScaleCenter = ((fRangeScaleMax - fRangeScaleMin) / 2.0f) + fRangeScaleMin;

			float fDataMinMinusMaxHi = (fDataCenter - pTrigger->m_DataMax);
			if (fDataMinMinusMaxHi != 0.0f) pTrigger->m_fRangeScaleMultiplierHi = (fRangeScaleCenter - fRangeScaleMax) / fDataMinMinusMaxHi;
			else pTrigger->m_fRangeScaleMultiplierHi = 1.0f;
			pTrigger->m_fRangeScaleOffsetHi = fRangeScaleCenter - (pTrigger->m_fRangeScaleMultiplierHi * fDataCenter);

			float fDataMinMinusMaxLo = (pTrigger->m_DataMin - fDataCenter);
			if (fDataMinMinusMaxLo != 0.0f) pTrigger->m_fRangeScaleMultiplierLo = (fRangeScaleMin - fRangeScaleCenter) / fDataMinMinusMaxLo;
			else pTrigger->m_fRangeScaleMultiplierLo = 1.0f;
			pTrigger->m_fRangeScaleOffsetLo = fRangeScaleMin - (pTrigger->m_fRangeScaleMultiplierLo * pTrigger->m_DataMin);

			pTrigger->m_fRangeScalePreCenter = fDataCenter;
		}
	}

	return TRUE;
}


// --------------------------------------------------------------------- //
// Saves the state of all the input bindings. Client 0x42cfa0.
// --------------------------------------------------------------------- //

void input_SaveBindings( FILE *fp )
{
	DeviceDef *pDevice;
	TriggerObject *pTrigger;
	TriggerAction *pAction;
	ActionDef *pCurActionDef;
	char str[1024], str2[1024];
	char *pDeviceName;
	GPOS triggerPos;


	// Save all action defs.
	pCurActionDef = g_ActionDefHead.m_pNext;
	while(pCurActionDef != &g_ActionDefHead)
	{
		fprintf(fp, "AddAction %s %d\n", pCurActionDef->m_ActionName, pCurActionDef->m_ActionCode);
		pCurActionDef = pCurActionDef->m_pNext;
	}


	fprintf(fp, "\n");


	// Save all the active devices.
	pDevice = g_pDeviceHead;
	while( pDevice )
	{
		if(pDevice->m_pDevice && pDevice->m_Triggers.GetSize() > 0)
		{
			pDeviceName = pDevice->m_pSpecialName ? pDevice->m_pSpecialName : pDevice->m_InstanceName;
			fprintf( fp, "enabledevice \"%s\"\n", pDeviceName );

			// Save all the triggers.
			for(triggerPos=pDevice->m_Triggers; triggerPos; )
			{
				pTrigger = pDevice->m_Triggers.GetNext(triggerPos);

#ifdef LITHTECH_MODERN
				// M-B34 (docs/MODERN.md): write the parts to the file.
				// Retail joins them in str (1024 bytes) with no test of
				// the length, and then uses str as a format string.
				fprintf(fp, "rangebind \"%s\" \"%s\" ", pDeviceName, pTrigger->m_RealName);

				for( pAction = pTrigger->m_pActionHead; pAction; pAction = pAction->m_pNext )
				{
					if(pAction->m_pAction)
						fprintf( fp, "%f %f \"%s\" ", pAction->m_RangeLow, pAction->m_RangeHigh, pAction->m_pAction->m_ActionName );
					else if(pAction->m_pConsoleString)
						fprintf( fp, "%f %f \"*%s\" ", pAction->m_RangeLow, pAction->m_RangeHigh, pAction->m_pConsoleString );
				}

				fprintf( fp, "\n" );
#else
				sprintf(str, "rangebind \"%s\" \"%s\" ", pDeviceName, pTrigger->m_RealName);

				pAction = pTrigger->m_pActionHead;
				while( pAction )
				{
					if(pAction->m_pAction)
						sprintf( str2, "%f %f \"%s\" ", pAction->m_RangeLow, pAction->m_RangeHigh, pAction->m_pAction->m_ActionName );
					else if(pAction->m_pConsoleString)
						sprintf( str2, "%f %f \"*%s\" ", pAction->m_RangeLow, pAction->m_RangeHigh, pAction->m_pConsoleString );
					else
						str2[0] = 0;

					strcat( str, str2 );
					pAction = pAction->m_pNext;
				}

				strcat( str, "\n" );
				fprintf( fp, str );
#endif

				if( (pTrigger->m_fRangeScaleMin != 0.0f) || (pTrigger->m_fRangeScaleMax != 0.0f)  || (pTrigger->m_fRangeScalePreCenterOffset != 0.0f))
					fprintf( fp, "rangescale \"%s\" \"%s\" %f %f %f %f\n", pDeviceName, pTrigger->m_RealName, pTrigger->m_Scale, pTrigger->m_fRangeScaleMin, pTrigger->m_fRangeScaleMax, pTrigger->m_fRangeScalePreCenterOffset );
				else if( pTrigger->m_Scale != 1.0f )
					fprintf( fp, "scale \"%s\" \"%s\" %f\n", pDeviceName, pTrigger->m_RealName, pTrigger->m_Scale );

			}
		}

		pDevice = pDevice->m_pNext;
	}
}


// --------------------------------------------------------------------- //
// Device Binding Retrieval.
// --------------------------------------------------------------------- //



// Client 0x42d270.
static void input_FreeDeviceBindings ( DeviceBinding* pBindings )
{
	DeviceBinding* pBinding = pBindings;
	while( pBinding )
	{
		GameAction* pAction = pBinding->pActionHead;
		while( pAction )
		{
			GameAction* pNext = pAction->pNext;
			delete pAction;
			pAction = pNext;
		}

		DeviceBinding* pNext = pBinding->pNext;
		delete pBinding;
		pBinding = pNext;
	}
}

// Client 0x42d2b0.
static DeviceBinding* input_GetDeviceBindings ( DDWORD nDevice )
{
	DeviceDef* pDevice;
	DeviceBinding* pBindingsHead = NULL;
	TriggerObject* pTrigger;
	GPOS triggerPos;


	pDevice = NULL;
	pTrigger = NULL;

	// get the device they are looking for
	if( nDevice == DEVICETYPE_KEYBOARD )
	{
		pDevice = input_FindDeviceByType( DIDEVTYPE_KEYBOARD );
	}
	else if( nDevice & DEVICETYPE_MOUSE )
	{
		pDevice = input_FindDeviceByType( DIDEVTYPE_MOUSE );
	}
	else if( nDevice & DEVICETYPE_JOYSTICK )
	{
		pDevice = input_FindDeviceByType( DIDEVTYPE_JOYSTICK );
	}
	else if( nDevice & DEVICETYPE_UNKNOWN )
	{
		pDevice = input_FindDeviceByType( DIDEVTYPE_DEVICE );
	}

	if( !pDevice )
		return NULL;

	// go through each trigger, building a list of DeviceBindings to return
	for(triggerPos=pDevice->m_Triggers; triggerPos; )
	{
		pTrigger = pDevice->m_Triggers.GetNext(triggerPos);

		DeviceBinding* pBinding;
		pBinding = new DeviceBinding;
		if( !pBinding )
		{
			input_FreeDeviceBindings(pBindingsHead);
			return NULL;
		}

		memset( pBinding, 0, sizeof(DeviceBinding) );

		SAFE_STRCPY( pBinding->strDeviceName, pDevice->m_InstanceName );
		SAFE_STRCPY( pBinding->strTriggerName, pTrigger->m_TriggerName );

		// store all the scale information for the trigger
		pBinding->nScale = pTrigger->m_Scale;
		pBinding->nRangeScaleMin = pTrigger->m_fRangeScaleMin;
		pBinding->nRangeScaleMax = pTrigger->m_fRangeScaleMax;
		pBinding->nRangeScalePreCenterOffset = pTrigger->m_fRangeScalePreCenterOffset;

		// go through the actions, adding them to the trigger
		GameAction* pActionHead = NULL;
		TriggerAction* pTriggerAction = pTrigger->m_pActionHead;
		while( pTriggerAction )
		{
			if(pTriggerAction->m_pAction)
			{
				GameAction* pNewAction;
				pNewAction = new GameAction;
				if( !pNewAction )
				{
					// RETAIL BUG: pBinding is not in the list yet, so
					// it is not freed.
#ifdef LITHTECH_MODERN
					pBinding->pActionHead = pActionHead;	// M-B30
					pBinding->pNext = pBindingsHead;
					pBindingsHead = pBinding;
#endif
					input_FreeDeviceBindings(pBindingsHead);
					return NULL;
				}

				memset( pNewAction, 0, sizeof(GameAction) );

				pNewAction->nActionCode = pTriggerAction->m_pAction->m_ActionCode;
				SAFE_STRCPY(pNewAction->strActionName, pTriggerAction->m_pAction->m_ActionName);
				pNewAction->nRangeLow = pTriggerAction->m_RangeLow;
				pNewAction->nRangeHigh = pTriggerAction->m_RangeHigh;
				pNewAction->pNext = pActionHead;
				pActionHead = pNewAction;
			}

			pTriggerAction = pTriggerAction->m_pNext;
		}

		pBinding->pActionHead = pActionHead;

		pBinding->pNext = pBindingsHead;
		pBindingsHead = pBinding;
	}

	return pBindingsHead;
}


// --------------------------------------------------------------------- //
// Device Tracking.
// --------------------------------------------------------------------- //

// Client 0x42d730.
static BOOL CALLBACK DeviceObjectCountProc ( LPCDIDEVICEOBJECTINSTANCE pObj, LPVOID pvRef )
{
	DWORD* pCount = (DWORD*) pvRef;
	(*pCount)++;

	return DIENUM_CONTINUE;
}

// Client 0x42d750.
static BOOL CALLBACK EnumTrackObjectProc ( LPCDIDEVICEOBJECTINSTANCE pObj, LPVOID pvRef )
{
	TrackObjectInfo** ppInfo = (TrackObjectInfo**)pvRef;

	memcpy( &(*ppInfo)->guidType, &pObj->guidType, sizeof(GUID) );
	(*ppInfo)->dwType = pObj->dwType;
	SAFE_STRCPY( (*ppInfo)->tszName, pObj->tszName );

	(*ppInfo)++;

	return DIENUM_CONTINUE;
}

// Client 0x42d490.
static BOOL input_StartDeviceTrack( InputMgr *pMgr, DDWORD nDevices, DDWORD nBufferSize )
{
	if( nBufferSize > MAX_INPUT_BUFFER_SIZE ) return FALSE;

	// this will track the first device found of the requested type

	int i;
	for( i = 0; i < 4; i++ )
	{
		DeviceDef*			pDevice = NULL;
		HRESULT				hResult = DI_OK;
		DWORD				nObjects = 0;
		TrackObjectInfo*	pInfo = NULL;
		DIOBJECTDATAFORMAT* pObjectDataFormats = NULL;
		DIDATAFORMAT		deviceDataFormat;
		DIPROPDWORD			prop;

		// check for each possible type of device
		if( i == 0 )
		{
			if( nDevices & DEVICETYPE_KEYBOARD )
			{
				pDevice = input_FindDeviceByType( DIDEVTYPE_KEYBOARD );
			}
			else
			{
				continue;
			}
		}
		else if( i == 1 )
		{
			if( nDevices & DEVICETYPE_MOUSE )
			{
				pDevice = input_FindDeviceByType( DIDEVTYPE_MOUSE );
			}
			else
			{
				continue;
			}
		}
		else if( i == 2 )
		{
			if( nDevices & DEVICETYPE_JOYSTICK )
			{
				pDevice = input_FindDeviceByType( DIDEVTYPE_JOYSTICK );
			}
			else
			{
				continue;
			}
		}
		else if( i == 3 )
		{
			if( nDevices & DEVICETYPE_UNKNOWN )
			{
				pDevice = input_FindDeviceByType( DIDEVTYPE_DEVICE );
			}
			else
			{
				continue;
			}
		}

		if( !pDevice ) continue;

		// we now have a device - make sure it's been created
		if( !pDevice->m_pDevice )
		{
			input_EnableDevice( pMgr, pDevice->m_InstanceName );
			if( !pDevice->m_pDevice ) break;
			pDevice->m_bTrackingOnly = TRUE;
		}

		// unacquire the device
		pDevice->m_pDevice->Unacquire();

		// count how many objects are on this device
		hResult = pDevice->m_pDevice->EnumObjects( DeviceObjectCountProc, &nObjects, DIDFT_ALL );
		if( hResult != DI_OK || nObjects == 0 ) break;

		// now enumerate through all objects on the device
		pDevice->m_pTrackObjects = new TrackObjectInfo [nObjects];
		if( !pDevice->m_pTrackObjects ) break;

		pInfo = pDevice->m_pTrackObjects;
		hResult = pDevice->m_pDevice->EnumObjects( EnumTrackObjectProc, &pInfo, DIDFT_ALL );
		if( hResult != DI_OK )
		{
			delete [] pDevice->m_pTrackObjects;
			pDevice->m_pTrackObjects = NULL;
			break;
		}

		// set up the object formats for each object
		pObjectDataFormats = new DIOBJECTDATAFORMAT [nObjects];
		if( !pObjectDataFormats )
		{
			delete [] pDevice->m_pTrackObjects;
			pDevice->m_pTrackObjects = NULL;
			break;
		}
		for( DWORD j = 0; j < nObjects; j++ )
		{
			pObjectDataFormats[j].pguid = &pDevice->m_pTrackObjects[j].guidType;
			pObjectDataFormats[j].dwOfs = j << 2;
			pObjectDataFormats[j].dwType = pDevice->m_pTrackObjects[j].dwType;
			pObjectDataFormats[j].dwFlags = 0;
		}

		// set the format for the device
		deviceDataFormat.dwSize = sizeof(DIDATAFORMAT);
		deviceDataFormat.dwObjSize = sizeof(DIOBJECTDATAFORMAT);
		deviceDataFormat.dwFlags = pDevice->IsJoystick() ? DIDF_ABSAXIS : DIDF_RELAXIS;
		deviceDataFormat.dwDataSize = nObjects << 2;
		deviceDataFormat.dwNumObjs = nObjects;
		deviceDataFormat.rgodf = pObjectDataFormats;
		hResult = pDevice->m_pDevice->SetDataFormat (&deviceDataFormat);

		delete [] pObjectDataFormats;
		if( hResult != DI_OK )
		{
			delete [] pDevice->m_pTrackObjects;
			pDevice->m_pTrackObjects = NULL;
			break;
		}

		// set the buffer size
		prop.diph.dwSize = sizeof (DIPROPDWORD);
		prop.diph.dwHeaderSize = sizeof (DIPROPHEADER);
		prop.diph.dwObj = 0;
		prop.diph.dwHow = DIPH_DEVICE;
		prop.dwData = 8; // We don't need a buffer very big.

		hResult = pDevice->m_pDevice->SetProperty (DIPROP_BUFFERSIZE, &prop.diph);

		// set the tracking flag
		pDevice->m_bTracking = TRUE;
		pDevice->m_nTrackObjects = nObjects;

		// acquire the device again
		hResult = pDevice->m_pDevice->Acquire();
	}

	if( i < 4 ) return FALSE;

	return TRUE;
}

// Client 0x42d7b0.
static BOOL input_TrackDevice( DeviceInput *pInputArray, DDWORD *pnInOut )
{
	HRESULT				hResult;
	DIDEVICEOBJECTDATA	data[MAX_INPUT_BUFFER_SIZE];
	DWORD				nEvents;
	DWORD				nArraySize;
	DWORD				i, nOffset;
	DeviceDef*			pDevice;

	nArraySize = *pnInOut;
	*pnInOut = 0;

	pDevice = g_pDeviceHead;
	while( pDevice )
	{
		if( pDevice->m_bTracking && pDevice->m_pTrackObjects )
		{
			// Poll the device if necessary
			if(pDevice->IsJoystick())
			{
				hResult = pDevice->m_pDevice->Poll();
			}

			memset (data, 0, sizeof(DIDEVICEOBJECTDATA) * MAX_INPUT_BUFFER_SIZE );
			nEvents = MAX_INPUT_BUFFER_SIZE;
			hResult = pDevice->m_pDevice->GetDeviceData( sizeof(DIDEVICEOBJECTDATA), data, &nEvents, 0 );
			if( hResult != DI_OK )
			{
				if( hResult == DI_BUFFEROVERFLOW )
				{
					dsi_ConsolePrint ("Input buffer overflow on %s", pDevice->m_InstanceName);
				}
				else
				{
					// Attempt to acquire it and retry .. maybe it got lost.
					hResult = pDevice->m_pDevice->Acquire();
					hResult = pDevice->m_pDevice->GetDeviceData( sizeof(DIDEVICEOBJECTDATA), data, &nEvents, 0 );
				}
			}

			if( hResult == DI_OK || hResult == DI_BUFFEROVERFLOW )
			{
				// go through events and add them to input array
				for( i = 0; i < nEvents; i++ )
				{
					if( *pnInOut == nArraySize ) return TRUE;

					switch( LOBYTE( pDevice->m_DeviceType ) )
					{
						case DIDEVTYPE_KEYBOARD:	pInputArray[*pnInOut].m_DeviceType = DEVICETYPE_KEYBOARD; break;
						case DIDEVTYPE_MOUSE:		pInputArray[*pnInOut].m_DeviceType = DEVICETYPE_MOUSE; break;
						case DIDEVTYPE_JOYSTICK:	pInputArray[*pnInOut].m_DeviceType = DEVICETYPE_JOYSTICK; break;
						case DIDEVTYPE_DEVICE:		pInputArray[*pnInOut].m_DeviceType = DEVICETYPE_UNKNOWN; break;
					}
					strncpy( pInputArray[*pnInOut].m_DeviceName, pDevice->m_InstanceName, sizeof(pInputArray[*pnInOut].m_DeviceName)-1 );

					nOffset = data[i].dwOfs >> 2;
					if(nOffset < pDevice->m_nTrackObjects)
					{
						if(	pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_XAxis )			pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_XAXIS;
						else if( pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_YAxis )		pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_YAXIS;
						else if( pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_ZAxis )		pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_ZAXIS;
						else if( pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_RxAxis )	pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_RXAXIS;
						else if( pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_RyAxis )	pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_RYAXIS;
						else if( pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_RzAxis )	pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_RZAXIS;
						else if( pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_Slider )	pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_SLIDER;
						else if( pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_Button )	pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_BUTTON;
						else if( pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_Key )		pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_KEY;
						else if( pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_POV )		pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_POV;
						else if( pDevice->m_pTrackObjects[ nOffset ].guidType == GUID_Unknown )	pInputArray[*pnInOut].m_ControlType = CONTROLTYPE_UNKNOWN;

						strncpy( pInputArray[*pnInOut].m_ControlName, pDevice->m_pTrackObjects[ nOffset ].tszName, sizeof(pInputArray[*pnInOut].m_ControlName)-1 );

						pInputArray[*pnInOut].m_InputValue = data[i].dwData;

						(*pnInOut)++;
					}
				}
			}
		}

		pDevice = pDevice->m_pNext;
	}

	return TRUE;
}

// Client 0x42dc10.
static BOOL input_EndDeviceTrack()
{
	DeviceDef* pDef = g_pDeviceHead;
	while( pDef )
	{
		if( pDef->m_pDevice )
		{
			pDef->m_bTracking = FALSE;

			// disable any device enabled specifically for device tracking
			if( pDef->m_bTrackingOnly )
			{
				if( pDef->m_pDevice )
				{
					pDef->m_pDevice->Unacquire();
					pDef->m_pDevice->Release();
					pDef->m_pDevice = NULL;
				}

				// reset the tracking only flag
				pDef->m_bTrackingOnly = FALSE;

				// remove any tracking object structures
				if( pDef->m_pTrackObjects )
				{
					delete [] pDef->m_pTrackObjects;
					pDef->m_pTrackObjects = NULL;
				}
			}
			else
			{
#ifdef LITHTECH_MODERN
				// M-B30: retail keeps the list of a device that was on
				// before, and the next track loses it.
				if( pDef->m_pTrackObjects )
				{
					delete [] pDef->m_pTrackObjects;
					pDef->m_pTrackObjects = NULL;
				}

#endif
				// re-setup the device
				input_SetupDeviceFormats( pDef );
			}
		}

		pDef = pDef->m_pNext;
	}

	return TRUE;
}


// --------------------------------------------------------------------- //
// Device Object List Retrieval.
// --------------------------------------------------------------------- //

// Client 0x42ddd0.
static BOOL CALLBACK DeviceObjectListProc ( LPCDIDEVICEOBJECTINSTANCE pObj, LPVOID pvRef )
{
	HRESULT hResult;
	DIPROPRANGE dipr;

	DeviceObject*** pppList = (DeviceObject***) pvRef;

	**pppList = new DeviceObject;
	memset( **pppList, 0, sizeof(DeviceObject) );

	if( pObj->guidType == GUID_XAxis )			(**pppList)->m_ObjectType = CONTROLTYPE_XAXIS;
	else if( pObj->guidType == GUID_YAxis )		(**pppList)->m_ObjectType = CONTROLTYPE_YAXIS;
	else if( pObj->guidType == GUID_ZAxis )		(**pppList)->m_ObjectType = CONTROLTYPE_ZAXIS;
	else if( pObj->guidType == GUID_RxAxis )	(**pppList)->m_ObjectType = CONTROLTYPE_RXAXIS;
	else if( pObj->guidType == GUID_RyAxis )	(**pppList)->m_ObjectType = CONTROLTYPE_RYAXIS;
	else if( pObj->guidType == GUID_RzAxis )	(**pppList)->m_ObjectType = CONTROLTYPE_RZAXIS;
	else if( pObj->guidType == GUID_Slider )	(**pppList)->m_ObjectType = CONTROLTYPE_SLIDER;
	else if( pObj->guidType == GUID_Button )	(**pppList)->m_ObjectType = CONTROLTYPE_BUTTON;
	else if( pObj->guidType == GUID_Key )		(**pppList)->m_ObjectType = CONTROLTYPE_KEY;
	else if( pObj->guidType == GUID_POV )		(**pppList)->m_ObjectType = CONTROLTYPE_POV;
	else										(**pppList)->m_ObjectType = CONTROLTYPE_UNKNOWN;

	strncpy( (**pppList)->m_ObjectName, pObj->tszName, sizeof((**pppList)->m_ObjectName)-1 );

	if( g_pCurrentEnumDevice )
	{
		dipr.diph.dwSize = sizeof( DIPROPRANGE );
		dipr.diph.dwHeaderSize = sizeof( DIPROPHEADER );
		dipr.diph.dwObj = pObj->dwType;
		dipr.diph.dwHow = DIPH_BYID;
		hResult = g_pCurrentEnumDevice->m_pDevice->GetProperty( DIPROP_RANGE, &dipr.diph );
		if( hResult == DI_OK )
		{
			(**pppList)->m_RangeLow = (float) dipr.lMin;
			(**pppList)->m_RangeHigh = (float) dipr.lMax;
		}
	}

	*pppList = &((**pppList)->m_pNext);

	return DIENUM_CONTINUE;
}

// Client 0x42dc90.
static DeviceObject* input_GetDeviceObjects (DDWORD nDeviceFlags)
{
	HRESULT			hResult = DI_OK;
	DDWORD			nCurrentDeviceType = 0;
	DeviceDef*		pDevice = NULL;
	DeviceObject*	pList = NULL;
	DeviceObject*	pListPtr = NULL;
	int				nJoysticksFound = 0;


	// keep looping until no more devices were found (pDevice will be NULL)
	for(;;)
	{
		pDevice = NULL;

		// get the device they are looking for
		if( nDeviceFlags & DEVICETYPE_KEYBOARD )
		{
			nDeviceFlags &= ~DEVICETYPE_KEYBOARD;
			nCurrentDeviceType = DEVICETYPE_KEYBOARD;
			pDevice = input_FindDeviceByType( DIDEVTYPE_KEYBOARD );
		}
		else if( nDeviceFlags & DEVICETYPE_MOUSE )
		{
			nDeviceFlags &= ~DEVICETYPE_MOUSE;
			nCurrentDeviceType = DEVICETYPE_MOUSE;
			pDevice = input_FindDeviceByType( DIDEVTYPE_MOUSE );
		}
		else if( nDeviceFlags & DEVICETYPE_JOYSTICK )
		{
			nCurrentDeviceType = DEVICETYPE_JOYSTICK;
			pDevice = FindDeviceByTypeWithSkip( DIDEVTYPE_JOYSTICK, nJoysticksFound );
			if (pDevice != NULL) nJoysticksFound++;
			else nDeviceFlags &= ~DEVICETYPE_JOYSTICK;
		}
		else if( nDeviceFlags & DEVICETYPE_UNKNOWN )
		{
			nDeviceFlags &= ~DEVICETYPE_UNKNOWN;
			nCurrentDeviceType = DEVICETYPE_UNKNOWN;
			pDevice = input_FindDeviceByType( DIDEVTYPE_DEVICE );
		}

		if( !pDevice ) return pList;

		// enumerate the objects on the device
		if( pDevice->m_pDevice )
		{
			g_pCurrentEnumDevice = pDevice;
			DeviceObject** ppList = &pList;
			hResult = pDevice->m_pDevice->EnumObjects( DeviceObjectListProc, &ppList, DIDFT_ALL );
			g_pCurrentEnumDevice = NULL;
		}

		// go through the list and set the device info for each new object we just found
		pListPtr = pList;
		while( pListPtr )
		{
			if( pListPtr->m_DeviceType == 0 )
			{
				pListPtr->m_DeviceType = nCurrentDeviceType;
				strncpy( pListPtr->m_DeviceName, pDevice->m_InstanceName, sizeof(pListPtr->m_DeviceName)-1 );
			}
			pListPtr = pListPtr->m_pNext;
		}
	}

	return pList;
}

// Client 0x42e000.
static void input_FreeDeviceObjects (DeviceObject* pObjectList)
{
	DeviceObject* pObject = pObjectList;
	while( pObject )
	{
		DeviceObject* pNext = pObject->m_pNext;
		delete pObject;
		pObject = pNext;
	}
}



// --------------------------------------------------------------------- //
// Device Helper Functions.
// --------------------------------------------------------------------- //

// Client 0x42e020.
static BOOL input_GetDeviceName ( DDWORD nDeviceType, char* pStrBuffer, DDWORD nBufferSize )
{
	if( !pStrBuffer ) return FALSE;

	DeviceDef* pDevice = NULL;

	// get the device they are looking for
	if( nDeviceType == DEVICETYPE_KEYBOARD )
	{
		pDevice = input_FindDeviceByType( DIDEVTYPE_KEYBOARD );
	}
	else if( nDeviceType & DEVICETYPE_MOUSE )
	{
		pDevice = input_FindDeviceByType( DIDEVTYPE_MOUSE );
	}
	else if( nDeviceType & DEVICETYPE_JOYSTICK )
	{
		pDevice = input_FindDeviceByType( DIDEVTYPE_JOYSTICK );
	}
	else if( nDeviceType & DEVICETYPE_UNKNOWN )
	{
		pDevice = input_FindDeviceByType( DIDEVTYPE_DEVICE );
	}

	if( !pDevice ) return FALSE;

	strncpy( pStrBuffer, pDevice->m_InstanceName, nBufferSize-1 );

	return TRUE;
}

// Client 0x42e080.
static BOOL input_IsDeviceEnabled ( char* pDeviceName )
{
	DeviceDef* pDev = input_FindDeviceByName( pDeviceName );
	if( !pDev ) return FALSE;

	return pDev->m_pDevice != NULL;
}


// --------------------------------------------------------------------- //
// Print out the available controls for a device. Client 0x42e0a0.
// --------------------------------------------------------------------- //

static BOOL input_ShowDeviceObjects(char* sDeviceName)
{
	HRESULT			hResult = DI_OK;
	DeviceDef*		pDevice = NULL;
	DeviceObject*	pList = NULL;
	DeviceObject*	pListPtr = NULL;

	// make sure a name was passed in
	if ( sDeviceName == NULL) return FALSE;

	// get the device with this name
	pDevice = input_FindDeviceByName( sDeviceName );

	// check if our device was found
	if( pDevice == NULL ) return FALSE;
	if( pDevice->m_pDevice == NULL ) return FALSE;

	// enumerate the objects on the device
	// RETAIL BUG: when EnumObjects fails, g_pCurrentEnumDevice stays
	// set and the objects of the list are not freed.
	g_pCurrentEnumDevice = pDevice;
	DeviceObject** ppList = &pList;
	hResult = pDevice->m_pDevice->EnumObjects( DeviceObjectListProc, &ppList, DIDFT_ALL );
#ifdef LITHTECH_MODERN
	if (hResult != DI_OK)
	{
		g_pCurrentEnumDevice = NULL;	// M-B30
		input_FreeDeviceObjects( pList );
		return FALSE;
	}
#else
	if (hResult != DI_OK) return FALSE;
#endif
	g_pCurrentEnumDevice = NULL;

	// print out device information for each object
	pListPtr = pList;
	while( pListPtr != NULL )
	{
		dsi_ConsolePrint("Device = %s  Control = %s Type = %i", pDevice->m_InstanceName, pListPtr->m_ObjectName, (int)pListPtr->m_ObjectType);
		pListPtr = pListPtr->m_pNext;
	}

	// remove all the objects from the list
	DeviceObject* pObject = pList;
	while( pObject != NULL )
	{
		DeviceObject* pNext = pObject->m_pNext;
		delete pObject;
		pObject = pNext;
	}

	return TRUE;
}


// --------------------------------------------------------------------- //
// Print out the available input devices to the console. Client 0x42e160.
// --------------------------------------------------------------------- //

static BOOL input_ShowInputDevices()
{
	DeviceDef *pDev;

	pDev = g_pDeviceHead;
	while( pDev )
	{
		dsi_ConsolePrint("Device = %s", pDev->m_InstanceName);

		pDev = pDev->m_pNext;
	}

	return TRUE;
}


// Input managers. Client 0x483400.
InputMgr g_MainInputMgr =
{
	input_Init,
	input_Term,
	input_IsInitted,
	input_ListDevices,
	input_PlayJoystickEffect,
	input_ReadInput,
	input_FlushInputBuffers,
	input_ClearInput,
	input_AddAction,
	input_EnableDevice,
	input_ClearBindings,
	input_AddBinding,
	input_ScaleTrigger,
	input_GetDeviceBindings,
	input_FreeDeviceBindings,
	input_StartDeviceTrack,
	input_TrackDevice,
	input_EndDeviceTrack,
	input_GetDeviceObjects,
	input_FreeDeviceObjects,
	input_GetDeviceName,
	input_IsDeviceEnabled,
	input_ShowDeviceObjects,
	input_ShowInputDevices
};


// Client 0x42e190 (the 3.x input_GetManager).
DRESULT in_CreateInputMgr(InputMgr **ppMgr)
{
	*ppMgr = &g_MainInputMgr;
	return DE_OK;
}
