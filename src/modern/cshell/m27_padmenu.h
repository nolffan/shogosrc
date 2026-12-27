// ----------------------------------------------------------------------- //
//
// MODULE  : m27_padmenu.h
//
// PURPOSE : The "controller" page of the options menu (docs/MODERN.md,
//           M-27): the look speed, the look curve, the dead zones of the
//           two sticks, "invert look", and "restore defaults". It is a page
//           of the kind of the modern options page (m9_displaymenu.h).
//
//           The values are the console variables of m17_pad.h and
//           m25_move.h, which the engine saves in autoexec.cfg. "invert
//           look" is the setting "invert y axis" of the Joystick menu
//           (JoyInvertY). "restore defaults" sets the lines of this page
//           only. The buttons stay (Joystick menu).
//
//           The class is defined in m27_padmenu_impl.h, which
//           OptionsMenu.cpp includes one time.
//
//           Modern build only (SHOGOSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#ifndef __M27_PADMENU_H__
#define __M27_PADMENU_H__

#include "m9_displaymenu.h"

class CM27PadMenu : public CM9DisplayMenu
{
public:

	virtual void		Reset();

protected:

	virtual void		MakeSettings();
	virtual char*		GetTitle()				{ return "CONTROLLER OPTIONS"; }
	virtual int			GetValueIndex (int nSetting);
	virtual void		SetValueIndex (int nSetting, int nIndex);
	virtual void		Action (int nSetting);
};

#endif // __M27_PADMENU_H__
