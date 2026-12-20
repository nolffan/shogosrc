//------------------------------------------------------------------
//
//	FILE	  : input.h
//
//	PURPOSE	  : InputMgr, the input manager of Client.exe
//              (client/input.cpp). It is a table of functions, not a
//              class: the callers push all the arguments and clean the
//              stack (cdecl).
//
//	NOTE	  : Ours. The names are from the LithTech 3.x engine
//              (kernel/src/sys/win/input.h). Shogo's table has 24
//              slots: it does not have the 3.x GetDeviceObjectName.
//              The table is g_MainInputMgr (Client 0x483400); the slots
//              are the retail function addresses below.
//
//              The functions return a BOOL (eax). The client manager
//              tests eax after Init (Client 0x40dc54).
//
//------------------------------------------------------------------

#ifndef __INPUT_H__
#define __INPUT_H__


	#include "bdefs.h"


	struct ConsoleState;		// console.h


	struct InputMgr
	{
		BOOL			(*Init)(InputMgr *pMgr, ConsoleState *pState);		// +0x00 Client 0x42adc0
		void			(*Term)(InputMgr *pMgr);								// +0x04 Client 0x42abc0
		BOOL			(*IsInitted)(InputMgr *pMgr);							// +0x08 Client 0x42aef0
		void			(*ListDevices)(InputMgr *pMgr);							// +0x0c Client 0x42af00

		// Shogo does not have force feedback: this returns 0 (Client
		// 0x478c40, a `return 0` that the linker shares).
		long			(*PlayJoystickEffect)(InputMgr *pMgr, char *pEffectName, float x, float y);	// +0x10

		void			(*ReadInput)(InputMgr *pMgr, DBYTE *pActionsOn, float axisOffsets[3]);		// +0x14 Client 0x42b380
		BOOL			(*FlushInputBuffers)(InputMgr *pMgr);					// +0x18 Client 0x42bd90
		DRESULT			(*ClearInput)();										// +0x1c Client 0x42bde0
		void			(*AddAction)(InputMgr *pMgr, char *pActionName, int actionCode);			// +0x20 Client 0x42c170
		BOOL			(*EnableDevice)(InputMgr *pMgr, char *pDeviceName);					// +0x24 Client 0x42b100
		BOOL			(*ClearBindings)(InputMgr *pMgr, char *pDeviceName, char *pTriggerName);	// +0x28 Client 0x42c220
		BOOL			(*AddBinding)(InputMgr *pMgr, char *pDeviceName, char *pTriggerName,
							char *pActionName, float rangeLow, float rangeHigh);				// +0x2c Client 0x42c3c0
		BOOL			(*ScaleTrigger)(InputMgr *pMgr, char *pDeviceName, char *pTriggerName,
							float scale, float rangeScaleMin, float rangeScaleMax,
							float rangeScalePreCenterOffset);									// +0x30 Client 0x42cdd0
		DeviceBinding*	(*GetDeviceBindings)(DDWORD nDevice);					// +0x34 Client 0x42d2b0
		void			(*FreeDeviceBindings)(DeviceBinding *pBindings);		// +0x38 Client 0x42d270
		BOOL			(*StartDeviceTrack)(InputMgr *pMgr, DDWORD nDevices, DDWORD nBufferSize);	// +0x3c Client 0x42d490
		BOOL			(*TrackDevice)(DeviceInput *pInputArray, DDWORD *pnInOut);	// +0x40 Client 0x42d7b0
		BOOL			(*EndDeviceTrack)();									// +0x44 Client 0x42dc10
		DeviceObject*	(*GetDeviceObjects)(DDWORD nDeviceFlags);				// +0x48 Client 0x42dc90
		void			(*FreeDeviceObjects)(DeviceObject *pList);				// +0x4c Client 0x42e000
		BOOL			(*GetDeviceName)(DDWORD nDeviceType, char *pStrBuffer, DDWORD nBufferSize);	// +0x50 Client 0x42e020
		BOOL			(*IsDeviceEnabled)(char *pDeviceName);					// +0x54 Client 0x42e080
		BOOL			(*ShowDeviceObjects)(char *pDeviceName);				// +0x58 Client 0x42e0a0
		BOOL			(*ShowInputDevices)();									// +0x5c Client 0x42e160
	};

	typedef char __check_InputMgr[(sizeof(InputMgr) == 0x60) ? 1 : -1];


	// Gives the input manager (g_MainInputMgr). Returns DE_OK. The
	// client manager calls it (Client 0x40ee3f). Client 0x42e190 (the
	// 3.x name is input_GetManager).
	DRESULT		in_CreateInputMgr(InputMgr **ppMgr);

	// Writes the actions and the bindings into a config file. The
	// console's save function (consolecommands.cpp, Client 0x4815e8).
	// Client 0x42cfa0.
	void		input_SaveBindings(FILE *fp);


#endif  // __INPUT_H__
