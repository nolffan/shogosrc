# Microsoft Developer Studio Project File - Name="soft" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 5.00
# ** DO NOT EDIT **

# The engine's soft.ren (the software renderer). Retail has no project
# file for it: this one is ours. The sources are in the order of the
# retail image (the link order). Each source says its address range
# (SPLIT.md has the map). The compiler is Intel C/C++ 3.0 (build/build.mk).
# The link: ddraw.lib, then StdLith.lib (VC5, src/lithshared/StdLith:
# struct_bank.obj comes after the ddraw thunks in retail), then the C run
# time and Intel's libm.lib (floor, ceil, sin, cos, modf).
# Retail's struct_bank has sb_FreeAll (0x10028540, tagnodes.cpp calls
# it); src/lithshared/StdLith has it too (VC5 gives the retail bytes).

# TARGTYPE "Win32 (x86) Dynamic-Link Library" 0x0102

CFG=soft - Win32 Debug
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "soft.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "soft.mak" CFG="soft - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "soft - Win32 Release" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE "soft - Win32 Debug" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE 

# Begin Project
# PROP Scc_ProjName ""
# PROP Scc_LocalPath "."
CPP=cl.exe
MTL=midl.exe
RSC=rc.exe

!IF  "$(CFG)" == "soft - Win32 Release"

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
# ADD CPP /nologo /MT /W3 /GX /O2 /Qrcd /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /c
# ADD BASE MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD BASE RSC /l 0x409 /d "NDEBUG" /d "_AFXDLL"
# ADD RSC /l 0x409 /d "NDEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 /nologo /subsystem:windows /machine:I386
# ADD LINK32 ddraw.lib dxguid.lib kernel32.lib user32.lib StdLith.lib /nologo /libpath:"..\..\lithshared\StdLith\Release" /subsystem:windows /dll /machine:I386 /out:"Release/soft.ren"

!ELSEIF  "$(CFG)" == "soft - Win32 Debug"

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
# ADD LINK32 winmm.lib mss32.lib /nologo /subsystem:windows /debug /machine:I386 /out:"Debug/soft.ren" /pdbtype:sept

!ENDIF 

# Begin Target

# Name "soft - Win32 Release"
# Name "soft - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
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
# End Source File
# Begin Source File

SOURCE=.\conparse.cpp
# ADD CPP /Qip /Qmem
# End Source File
# Begin Source File

SOURCE=.\counter.cpp
# End Source File
# Begin Source File

SOURCE=.\soft_surface.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\drawlight.cpp
# End Source File
# Begin Source File

SOURCE=.\drawsky.cpp
# ADD CPP /Qip /Qmem /Qoption,0,-mIPOPT_inline_max_total_stats=2300
# End Source File
# Begin Source File

SOURCE=.\gdenum.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\rast_gradients.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\rast_affgrad.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\rast_perspgrad.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\intersect_line.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\modelanim.cpp
# ADD CPP /Qip /Qmem
# End Source File
# Begin Source File

SOURCE=.\soft_transform.cpp
# End Source File
# Begin Source File

SOURCE=.\rast_edge.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\rast_affedge.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\rast_perspedge.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\rast_draw.cpp
# ADD CPP /Qip /Qoption,0,-mIPOPT_inline_max_total_stats=1860
# End Source File
# Begin Source File

SOURCE=.\soft_model.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\tagnodes.cpp
# ADD CPP /Qip /Qmem /Qoption,0,-mIPOPT_inline_max_total_stats=2200
# End Source File
# Begin Source File

SOURCE=.\soft_context.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\soft_frame.cpp
# ADD CPP /Qip /Qmem
# End Source File
# Begin Source File

SOURCE=.\drawmodel.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\drawmodel_tri.cpp
# ADD CPP /Qoption,0,-mIPOPT_inline_max_total_stats=2300
# End Source File
# Begin Source File

SOURCE=.\drawobjects.cpp
# End Source File
# Begin Source File

SOURCE=.\drawparticles.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\drawpolygrid.cpp
# ADD CPP /Qip /Qmem
# End Source File
# Begin Source File

SOURCE=.\drawskyobjects.cpp
# End Source File
# Begin Source File

SOURCE=.\drawsprite.cpp
# ADD CPP /Qip /Qoption,0,-mIPOPT_inline_max_total_stats=2300
# End Source File
# Begin Source File

SOURCE=.\drawworldmodel.cpp
# ADD CPP /Qip /Qoption,0,-mIPOPT_inline_max_total_stats=2200
# End Source File
# Begin Source File

SOURCE=.\soft_display.cpp
# End Source File
# Begin Source File

SOURCE=.\soft_clip.cpp
# ADD CPP /Qip
# End Source File
# Begin Source File

SOURCE=.\soft_texture.cpp
# ADD CPP /Qip /Qmem
# End Source File
# Begin Source File

SOURCE=.\soft_dither.cpp
# ADD CPP /Qip /Qmem
# End Source File
# Begin Source File

SOURCE=.\worldtree.cpp
# End Source File
# Begin Source File

SOURCE=.\soft.def
# End Source File
# Begin Source File

SOURCE=.\soft.rc
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=.\common_stuff.h
# End Source File
# Begin Source File

SOURCE=.\counter.h
# End Source File
# Begin Source File

SOURCE=.\renderstruct.h
# End Source File
# End Group
# End Target
# End Project
