# Microsoft Developer Studio Project File - Name="cdaudio" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 5.00
# ** DO NOT EDIT **

# The engine's cdaudio.dll. Retail has no project file for it: this one is
# ours. The sources are in the order of the retail image (the link order).
# Each source says its address range.
#
# cdaudio.cpp is the only object; CRedMgr comes from Monolith's RedMgr
# library (src/lithshared/RedMgr, the workspace's dependency). The link
# line gives the retail layout and import order:
#  - nafxcw.lib libcmt.lib before RedMgr.lib: retail has the first run of
#    MFC, then libcmt, then CRedMgr (0x100095b0), then the import thunks
#    (RtlUnwind, ReuseDDElParam, ..., OpenPrinterA), then MFC again. The
#    default libraries of the objects (afx.h: kernel32.lib, user32.lib,
#    ...) come after the libraries of the command line, thus the thunks
#    come after CRedMgr. A #pragma comment(lib) for RedMgr would put it
#    after kernel32.lib and the thunks before CRedMgr.
#  - comctl32.lib after nafxcw.lib and winmm.lib after RedMgr.lib: the
#    order of the imported DLLs is the order in which the linker first
#    takes a member of each import library. COMCTL32 (for MFC) and WINMM
#    (for CRedMgr) come before KERNEL32 in retail.

# TARGTYPE "Win32 (x86) Dynamic-Link Library" 0x0102

CFG=cdaudio - Win32 Debug
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "cdaudio.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "cdaudio.mak" CFG="cdaudio - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "cdaudio - Win32 Release" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE "cdaudio - Win32 Debug" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE 

# Begin Project
# PROP Scc_ProjName ""
# PROP Scc_LocalPath "."
CPP=cl.exe
MTL=midl.exe
RSC=rc.exe

!IF  "$(CFG)" == "cdaudio - Win32 Release"

# PROP BASE Use_MFC 6
# PROP BASE Use_Debug_Libraries 0
# PROP BASE Output_Dir "Release"
# PROP BASE Intermediate_Dir "Release"
# PROP BASE Target_Dir ""
# PROP Use_MFC 5
# PROP Use_Debug_Libraries 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release"
# PROP Ignore_Export_Lib 0
# PROP Target_Dir ""
# ADD BASE CPP /nologo /MD /W3 /GX /O2 /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /D "_AFXDLL" /Yu"stdafx.h" /FD /c
# ADD CPP /nologo /MT /W3 /GX /O2 /I "..\..\lithshared\RedMgr" /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /YX /FD /c
# ADD BASE MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD BASE RSC /l 0x409 /d "NDEBUG" /d "_AFXDLL"
# ADD RSC /l 0x409 /d "NDEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 /nologo /subsystem:windows /machine:I386
# ADD LINK32 nafxcw.lib libcmt.lib comctl32.lib RedMgr.lib winmm.lib /nologo /subsystem:windows /dll /machine:I386 /out:"Release/cdaudio.dll" /libpath:"..\..\lithshared\RedMgr\Release"

!ELSEIF  "$(CFG)" == "cdaudio - Win32 Debug"

# PROP BASE Use_MFC 6
# PROP BASE Use_Debug_Libraries 1
# PROP BASE Output_Dir "Debug"
# PROP BASE Intermediate_Dir "Debug"
# PROP BASE Target_Dir ""
# PROP Use_MFC 5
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
# ADD LINK32 winmm.lib mss32.lib /nologo /subsystem:windows /debug /machine:I386 /out:"Debug/cdaudio.dll" /pdbtype:sept

!ENDIF 

# Begin Target

# Name "cdaudio - Win32 Release"
# Name "cdaudio - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\cdaudio.cpp
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=.\cdaudio.h
# End Source File
# Begin Source File

SOURCE=.\dynarray.h
# End Source File
# Begin Source File

SOURCE=.\musicmgr.h
# End Source File
# End Group
# End Target
# End Project
