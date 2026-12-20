# Microsoft Developer Studio Project File - Name="StdLith" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 5.00
# ** DO NOT EDIT **

# The engine's StdLith.lib, linked into Client.exe and server.dll
# (src/engine/SPLIT.md). Retail has no project file for it: this one is
# ours. A hybrid build (cl 12.00.8168 objects), with /GX: its code has
# the exception frames that the engine objects do not have. The linker
# places its objects in the order it pulls them, not in this order.
# Retail: Client.exe 0x464e10..0x465730, server.dll 0x1002b950..0x1002bf80.
# TARGTYPE "Win32 (x86) Static Library" 0x0104

CFG=StdLith - Win32 Debug
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "StdLith.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "StdLith.mak" CFG="StdLith - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "StdLith - Win32 Release" (based on "Win32 (x86) Static Library")
!MESSAGE "StdLith - Win32 Debug" (based on "Win32 (x86) Static Library")
!MESSAGE 

# Begin Project
# PROP Scc_ProjName ""
# PROP Scc_LocalPath "."
CPP=cl.exe


!IF  "$(CFG)" == "StdLith - Win32 Release"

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

!ELSEIF  "$(CFG)" == "StdLith - Win32 Debug"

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

# Name "StdLith - Win32 Release"
# Name "StdLith - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\struct_bank.cpp
# End Source File
# Begin Source File

SOURCE=.\Helpers.cpp
# End Source File
# Begin Source File

SOURCE=.\StringHolder.cpp
# End Source File
# Begin Source File

SOURCE=.\MemoryIO.cpp
# End Source File
# Begin Source File

SOURCE=.\AbstractIO.cpp
# End Source File
# Begin Source File

SOURCE=.\LithException.cpp
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=.\AbstractIO.h
# End Source File
# Begin Source File

SOURCE=.\CompressedIO.h
# End Source File
# Begin Source File

SOURCE=.\Dynarray.h
# End Source File
# Begin Source File

SOURCE=.\FastArray.h
# End Source File
# Begin Source File

SOURCE=.\FastLinkList.h
# End Source File
# Begin Source File

SOURCE=.\FileIO.h
# End Source File
# Begin Source File

SOURCE=.\glink.h
# End Source File
# Begin Source File

SOURCE=.\GoodLinkList.h
# End Source File
# Begin Source File

SOURCE=.\Helpers.h
# End Source File
# Begin Source File

SOURCE=.\LinkList.h
# End Source File
# Begin Source File

SOURCE=.\LithException.h
# End Source File
# Begin Source File

SOURCE=.\Memory.h
# End Source File
# Begin Source File

SOURCE=.\MemoryIO.h
# End Source File
# Begin Source File

SOURCE=.\MoRect.h
# End Source File
# Begin Source File

SOURCE=.\MultiLinkList.h
# End Source File
# Begin Source File

SOURCE=.\object_bank.h
# End Source File
# Begin Source File

SOURCE=.\ObjectBank.h
# End Source File
# Begin Source File

SOURCE=.\StdLith.h
# End Source File
# Begin Source File

SOURCE=.\StdLithDefs.h
# End Source File
# Begin Source File

SOURCE=.\StringHolder.h
# End Source File
# Begin Source File

SOURCE=.\struct_bank.h
# End Source File
# End Group
# End Target
# End Project
