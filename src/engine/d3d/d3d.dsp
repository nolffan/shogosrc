# Microsoft Developer Studio Project File - Name="d3d" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 5.00
# ** DO NOT EDIT **

# The engine's d3d.ren. Retail has no project file for it: this one is
# ours. The sources are in the order of the retail image (the link order).
# Each source says its address range.

# TARGTYPE "Win32 (x86) Dynamic-Link Library" 0x0102

CFG=d3d - Win32 Debug
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "d3d.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "d3d.mak" CFG="d3d - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "d3d - Win32 Release" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE "d3d - Win32 Debug" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE 

# Begin Project
# PROP Scc_ProjName ""
# PROP Scc_LocalPath "."
CPP=cl.exe
MTL=midl.exe
RSC=rc.exe

!IF  "$(CFG)" == "d3d - Win32 Release"

# PROP BASE Use_MFC 6
# PROP BASE Use_Debug_Libraries 0
# PROP BASE Output_Dir "Release"
# PROP BASE Intermediate_Dir "Release"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release"
# PROP Ignore_Export_Lib 0
# PROP Target_Dir ""
# ADD BASE CPP /nologo /MD /W3 /GX /O2 /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /D "_AFXDLL" /Yu"stdafx.h" /FD /c
# ADD CPP /nologo /MT /W3 /O1 /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /c
# ADD BASE MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD BASE RSC /l 0x409 /d "NDEBUG" /d "_AFXDLL"
# ADD RSC /l 0x409 /d "NDEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 /nologo /subsystem:windows /machine:I386
# ADD LINK32 ddraw.lib dxguid.lib winmm.lib kernel32.lib user32.lib ..\lib\StdLith\Release\StdLith.lib /nologo /subsystem:windows /dll /machine:I386 /out:"Release/d3d.ren"

!ELSEIF  "$(CFG)" == "d3d - Win32 Debug"

# PROP BASE Use_MFC 6
# PROP BASE Use_Debug_Libraries 1
# PROP BASE Output_Dir "Debug"
# PROP BASE Intermediate_Dir "Debug"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 1
# PROP Output_Dir "Debug"
# PROP Intermediate_Dir "Debug"
# PROP Ignore_Export_Lib 0
# PROP Target_Dir ""
# ADD BASE CPP /nologo /MDd /W3 /Gm /GX /Zi /Od /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /D "_AFXDLL" /Yu"stdafx.h" /FD /c
# ADD CPP /nologo /MTd /W3 /Gm /GX /Zi /Od /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /Yu"stdafx.h" /FD /c
# ADD BASE MTL /nologo /D "_DEBUG" /mktyplib203 /o NUL /win32
# ADD MTL /nologo /D "_DEBUG" /mktyplib203 /o NUL /win32
# ADD BASE RSC /l 0x409 /d "_DEBUG" /d "_AFXDLL"
# ADD RSC /l 0x409 /d "_DEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 /nologo /subsystem:windows /debug /machine:I386 /pdbtype:sept
# ADD LINK32 winmm.lib mss32.lib /nologo /subsystem:windows /debug /machine:I386 /out:"Debug/d3d.ren" /pdbtype:sept

!ENDIF 

# Begin Target

# Name "d3d - Win32 Release"
# Name "d3d - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\drawmodel_tri.cpp
# ADD CPP /Qip /O2
# End Source File
# Begin Source File

SOURCE=.\texstage.cpp
# ADD CPP /O2
# End Source File
# Begin Source File

SOURCE=.\drawpsys_tri.cpp
# ADD CPP /Qip /O2 -mIPOPT_inline_max_total_stats=2100
# End Source File
# Begin Source File

SOURCE=.\d3d_matrix.cpp
# End Source File
# Begin Source File

SOURCE=.\drawmodel.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\objlight.cpp
# ADD CPP /Qip /O2
# End Source File
# Begin Source File

SOURCE=.\common_draw.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\common_init.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\common_stuff.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\conparse.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\counter.cpp
# End Source File
# Begin Source File

SOURCE=.\d3d_draw.cpp
# ADD CPP /Qip /O2
# End Source File
# Begin Source File

SOURCE=.\d3d_skyobjects.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\d3d_init.cpp
# ADD CPP /Qip /O2
# End Source File
# Begin Source File

SOURCE=.\d3d_optimizedsurface.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\d3d_surface.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\d3d_texture.cpp
# ADD CPP /Qip /O2
# End Source File
# Begin Source File

SOURCE=.\drawgouraud.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\drawlight.cpp
# ADD CPP /Ot
# End Source File
# Begin Source File

SOURCE=.\drawlinesystem.cpp
# ADD CPP /Qip /Ot
# End Source File
# Begin Source File

SOURCE=.\drawmodelshadows.cpp
# ADD CPP /Qip /Ot
# End Source File
# Begin Source File

SOURCE=.\drawobjects.cpp
# ADD CPP /Ot
# End Source File
# Begin Source File

SOURCE=.\drawoverlays.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\drawparticles.cpp
# End Source File
# Begin Source File

SOURCE=.\drawpolygrid.cpp
# ADD CPP /Qip /Ot /Oi
# End Source File
# Begin Source File

SOURCE=.\drawsky.cpp
# ADD CPP /Qip /Ot
# End Source File
# Begin Source File

SOURCE=.\drawsprite.cpp
# ADD CPP /Qip /Ot /Oi
# End Source File
# Begin Source File

SOURCE=.\drawworldmodel.cpp
# ADD CPP /Qip /O2
# End Source File
# Begin Source File

SOURCE=.\gdenum.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\intersect_line.cpp
# End Source File
# Begin Source File

SOURCE=.\lightmap.cpp
# ADD CPP /O2
# End Source File
# Begin Source File

SOURCE=.\lmpaging.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\lmsurfaces.cpp
# End Source File
# Begin Source File

SOURCE=.\lmworld.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\lmclip.cpp
# End Source File
# Begin Source File

SOURCE=.\drawlightmaps.cpp
# End Source File
# Begin Source File

SOURCE=.\modelanim.cpp
# ADD CPP /Qip /O2
# End Source File
# Begin Source File

SOURCE=.\tagnodes.cpp
# ADD CPP /Qip /O2
# End Source File
# Begin Source File

SOURCE=.\worldtree.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\d3d.def
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=.\common_stuff.h
# End Source File
# Begin Source File

SOURCE=.\d3d_state.h
# End Source File
# Begin Source File

SOURCE=.\renderstruct.h
# End Source File
# End Group
# End Target
# End Project
