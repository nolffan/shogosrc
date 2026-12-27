#ifndef __OPTIONSMENU_H
#define __OPTIONSMENU_H

#include "BaseMenu.h"
#include "DisplayOptionsMenu.h"
#include "SoundOptionsMenu.h"
#include "KeyboardMenu.h"
#include "MouseMenu.h"
#include "JoystickMenu.h"
#ifdef SHOGOSRC_MODERN
#include "..\..\modern\cshell\m9_displaymenu.h"
#include "..\..\modern\cshell\m27_padmenu.h"
#endif

class COptionsMenu : public CBaseMenu
{
public:

	virtual DBOOL		Init (CClientDE* pClientDE, CRiotMenu* pRiotMenu, CBaseMenu* pParent, int nScreenWidth, int nScreenHeight);
	virtual void		ScreenDimsChanged (int nScreenWidth, int nScreenHeight);
	
#ifdef SHOGOSRC_MODERN
	// M-9: the modern options page. M-27: the controller page.
	virtual DBOOL		LoadAllSurfaces()		{ if (!m_DisplayOptionsMenu.LoadAllSurfaces() || !m_SoundOptionsMenu.LoadAllSurfaces() ||
													  !m_KeyboardMenu.LoadAllSurfaces() || !m_MouseMenu.LoadAllSurfaces() || !m_ModernMenu.LoadAllSurfaces() || !m_PadMenu.LoadAllSurfaces() ||
													  (m_JoystickMenu.JoystickEnabled() && !m_JoystickMenu.LoadAllSurfaces())) return DFALSE; return LoadSurfaces(); }
	virtual void		UnloadAllSurfaces()		{ m_DisplayOptionsMenu.UnloadAllSurfaces(); m_SoundOptionsMenu.UnloadAllSurfaces(); 
												  m_KeyboardMenu.UnloadAllSurfaces(); m_MouseMenu.UnloadAllSurfaces();
												  m_ModernMenu.UnloadAllSurfaces(); m_PadMenu.UnloadAllSurfaces();
												  m_JoystickMenu.UnloadAllSurfaces(); UnloadSurfaces(); }
#else
	virtual DBOOL		LoadAllSurfaces()		{ if (!m_DisplayOptionsMenu.LoadAllSurfaces() || !m_SoundOptionsMenu.LoadAllSurfaces() ||
													  !m_KeyboardMenu.LoadAllSurfaces() || !m_MouseMenu.LoadAllSurfaces() || 
													  (m_JoystickMenu.JoystickEnabled() && !m_JoystickMenu.LoadAllSurfaces())) return DFALSE; return LoadSurfaces(); }
	virtual void		UnloadAllSurfaces()		{ m_DisplayOptionsMenu.UnloadAllSurfaces(); m_SoundOptionsMenu.UnloadAllSurfaces(); 
												  m_KeyboardMenu.UnloadAllSurfaces(); m_MouseMenu.UnloadAllSurfaces();
												  m_JoystickMenu.UnloadAllSurfaces(); UnloadSurfaces(); }
#endif
	virtual void		Return();

	virtual void		OnEnterWorld()		{ 
											m_DisplayOptionsMenu.OnEnterWorld();
											m_SoundOptionsMenu.OnEnterWorld();
											m_KeyboardMenu.OnEnterWorld();
											m_MouseMenu.OnEnterWorld();
											m_JoystickMenu.OnEnterWorld();
#ifdef SHOGOSRC_MODERN
											m_ModernMenu.OnEnterWorld();
											m_PadMenu.OnEnterWorld();
#endif
											CBaseMenu::OnEnterWorld();
											}

	virtual void		OnExitWorld()		{ 
											m_DisplayOptionsMenu.OnExitWorld();
											m_SoundOptionsMenu.OnExitWorld();
											m_KeyboardMenu.OnExitWorld();
											m_MouseMenu.OnExitWorld();
											m_JoystickMenu.OnExitWorld();
#ifdef SHOGOSRC_MODERN
											m_ModernMenu.OnExitWorld();
											m_PadMenu.OnExitWorld();
#endif
											CBaseMenu::OnExitWorld();
											}
protected:

	virtual DBOOL		LoadSurfaces();
	virtual void		UnloadSurfaces();

protected:

	CDisplayOptionsMenu	m_DisplayOptionsMenu;
	CSoundOptionsMenu	m_SoundOptionsMenu;
	CKeyboardMenu		m_KeyboardMenu;
	CMouseMenu			m_MouseMenu;
	CJoystickMenu		m_JoystickMenu;
#ifdef SHOGOSRC_MODERN
	CM9DisplayMenu		m_ModernMenu;
	CM27PadMenu			m_PadMenu;
#endif
};

#endif
