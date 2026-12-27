// ----------------------------------------------------------------------- //
//
// MODULE  : m9_displaymenu.h
//
// PURPOSE : The "modern" page of the options menu (docs/MODERN.md, M-6,
//           M-8, M-11, M-12, M-10, M-20, M-22 and M-26). Each line is a setting with a
//           list of values; Left and Right (or Return) change it. The
//           settings are console variables that the engine saves in
//           autoexec.cfg ("+name value").
//
//           M-27: CM27PadMenu (m27_padmenu.h) is a second page of this
//           kind. It gives its own title and lines (MakeSettings).
//
//           The class is declared here and defined in
//           m9_displaymenu_impl.h, which OptionsMenu.cpp includes one time.
//
//           Modern build only (SHOGOSRC_MODERN).
//
// ----------------------------------------------------------------------- //

#ifndef __M9_DISPLAYMENU_H__
#define __M9_DISPLAYMENU_H__

#include "BaseMenu.h"

#define M9_MAX_SETTINGS		11
#define M9_MAX_VALUES		12

struct M9_SETTING
{
	char*		pLabel;							// the text in the first column
	char*		pVar;							// the console variable (NULL: special)
	int			nValues;						// the number of values (0: an action, for Return)
	int			aValues[M9_MAX_VALUES];			// the values of the variable
	char*		aNames[M9_MAX_VALUES];			// the text of each value
	int			nDefault;						// the value if the variable is not set
	DBOOL		bResetRenderer;					// the renderer starts again after a change
	int			nUnit;							// a value is the variable times this (10: tenths)
};

class CM9DisplayMenu : public CBaseMenu
{
public:

	CM9DisplayMenu();

	virtual DBOOL		Init (CClientDE* pClientDE, CRiotMenu* pRiotMenu, CBaseMenu* pParent, int nScreenWidth, int nScreenHeight);
	virtual void		ScreenDimsChanged (int nScreenWidth, int nScreenHeight)	{ CBaseMenu::ScreenDimsChanged (nScreenWidth, nScreenHeight); }

	virtual DBOOL		LoadAllSurfaces()		{ return LoadSurfaces(); }
	virtual void		UnloadAllSurfaces()		{ UnloadSurfaces(); }

	virtual void		Left();
	virtual void		Right();
	virtual void		Return();

	virtual void		Draw (HSURFACE hScreen, int nScreenWidth, int nScreenHeight, int nTextOffset = 0);

protected:

	virtual DBOOL		LoadSurfaces();
	virtual void		UnloadSurfaces();
	virtual void		PostCalculateMenuDims();

	virtual int			GetValueIndex (int nSetting);
	virtual void		SetValueIndex (int nSetting, int nIndex);
	void				Change (int nDelta);

	virtual void		MakeSettings();
	virtual char*		GetTitle()				{ return "MODERN OPTIONS"; }
	virtual void		Action (int nSetting)	{}
	void				MakeValueSurfaces (int nSetting);

protected:

	int					m_nSecondColumn;
	int					m_nSettings;
	M9_SETTING			m_Settings[M9_MAX_SETTINGS];
	GENERIC_ITEM		m_Values[M9_MAX_SETTINGS];
};

#endif // __M9_DISPLAYMENU_H__
