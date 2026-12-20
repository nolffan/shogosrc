# Microsoft Developer Studio Project File - Name="Lith" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 5.00
# ** DO NOT EDIT **

# The engine's Lith.lib, linked into Client.exe and server.dll
# (src/engine/SPLIT.md). Retail has no project file for it: this one is
# ours. A hybrid build (cl 12.00.8168 objects), with /GX: its code has
# the exception frames that the engine objects do not have. The linker
# places its objects in the order it pulls them, not in this order.
# Retail: Client.exe 0x479d00..0x47a360, server.dll 0x10040bb0..0x10041200.
# TARGTYPE "Win32 (x86) Static Library" 0x0104

CFG=Lith - Win32 Debug
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "Lith.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "Lith.mak" CFG="Lith - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "Lith - Win32 Release" (based on "Win32 (x86) Static Library")
!MESSAGE "Lith - Win32 Debug" (based on "Win32 (x86) Static Library")
!MESSAGE 

# Begin Project
# PROP Scc_ProjName ""
# PROP Scc_LocalPath "."
CPP=cl.exe


!IF  "$(CFG)" == "Lith - Win32 Release"

# PROP BASE Use_MFC 0
# PROP BASE Use_Debug_Libraries 0
# PROP BASE Output_Dir "Release"
# PROP BASE Intermediate_Dir "Release"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release"
# PROP Target_Dir ""
# ADD BASE CPP /nologo /W3 /GX /O2 /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /YX /FD /c
# ADD CPP /nologo /MT /W3 /GX /O2 /I "..\StdLith" /I "..\RezMgr" /I "..\Lith" /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /c
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LIB32=link.exe -lib
# ADD BASE LIB32 /nologo
# ADD LIB32 /nologo

!ELSEIF  "$(CFG)" == "Lith - Win32 Debug"

# PROP BASE Use_MFC 0
# PROP BASE Use_Debug_Libraries 1
# PROP BASE Output_Dir "Debug"
# PROP BASE Intermediate_Dir "Debug"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 1
# PROP Output_Dir "Debug"
# PROP Intermediate_Dir "Debug"
# PROP Target_Dir ""
# ADD BASE CPP /nologo /W3 /Gm /GX /Zi /Od /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /YX /FD /c
# ADD CPP /nologo /MTd /W3 /GX /Zi /Od /I "..\StdLith" /I "..\RezMgr" /I "..\Lith" /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /c
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LIB32=link.exe -lib
# ADD BASE LIB32 /nologo
# ADD LIB32 /nologo

!ENDIF 

# Begin Target

# Name "Lith - Win32 Release"
# Name "Lith - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\basehash.cpp
# End Source File
# Begin Source File

SOURCE=.\baselist.cpp
# End Source File
# Begin Source File

SOURCE=.\virtlist.cpp
# End Source File
# Begin Source File

SOURCE=.\dprintf.cpp
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=.\basehash.h
# End Source File
# Begin Source File

SOURCE=.\baselist.h
# End Source File
# Begin Source File

SOURCE=.\baselistcounter.h
# End Source File
# Begin Source File

SOURCE=.\dprintf.h
# End Source File
# Begin Source File

SOURCE=.\lith.h
# End Source File
# Begin Source File

SOURCE=.\lithbaselist.h
# End Source File
# Begin Source File

SOURCE=.\lithchunkallocator.h
# End Source File
# Begin Source File

SOURCE=.\lithsimpary.h
# End Source File
# Begin Source File

SOURCE=.\lithsimparystat.h
# End Source File
# Begin Source File

SOURCE=.\lithtmpl.h
# End Source File
# Begin Source File

SOURCE=.\lithtypes.h
# End Source File
# Begin Source File

SOURCE=.\virtlist.h
# End Source File
# End Group
# End Target
# End Project
