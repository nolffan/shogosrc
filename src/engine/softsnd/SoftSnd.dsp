# Microsoft Developer Studio Project File - Name="SoftSnd" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 5.00
# ** DO NOT EDIT **

# The engine's SoftSnd.dll. Retail has no project file for it: this one is
# ours. The sources are in the order of the retail image (the link order).
# Each source says its address range.
#
# softsnd.cpp is the only object. The rest of the code comes from three
# libraries of Monolith (src/lithshared/, the workspace's dependencies):
# StdLith (StructBank), Lith (the base list and dprintf) and DSndMgr. The
# link line gives the order in which the linker searches the libraries,
# and that order gives the retail layout and import order:
#  - libcmt.lib first: retail has the first run of libcmt, then StdLith
#    (0x1000eac0) and DSndMgr (0x1000ebf0). The linker searches the
#    libraries of the command line before the default libraries of the
#    objects (LIBCMT of /MT), and a #pragma comment(lib) in softsnd.obj
#    comes before its LIBCMT. Thus libcmt.lib must be on the link line.
#  - kernel32.lib after DSndMgr.lib: the RtlUnwind thunk follows DSndMgr
#    (0x10010ce0), then the second run of libcmt that DSndMgr pulls
#    (log.obj, ...).
#  - Lith.lib before DSndMgr.lib: in the first pass nothing needs Lith; in
#    the second pass DSndMgr needs it (0x10012380).
#  - the DSOUND import library after Lith.lib and before DSndMgr.lib: the
#    DirectSoundCreate thunk follows Lith (0x10012840), then the third run
#    of libcmt (strstr.obj, strupr.obj) that Lith pulls.
#  - kernel32.lib before winmm.lib and user32.lib, and DSOUND last: the
#    order of the imported DLLs is the order in which the linker first
#    takes a member of each import library.
# Retail imports DirectSoundCreate by name (hint 0), not by ordinal as the
# dsound.lib of the DirectX 6.0 SDK does: dsoundnm.lib (build/build.mk)
# gives the import by name; dsound.lib after it gives the descriptor.

# TARGTYPE "Win32 (x86) Dynamic-Link Library" 0x0102

CFG=SoftSnd - Win32 Debug
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "SoftSnd.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "SoftSnd.mak" CFG="SoftSnd - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "SoftSnd - Win32 Release" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE "SoftSnd - Win32 Debug" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE 

# Begin Project
# PROP Scc_ProjName ""
# PROP Scc_LocalPath "."
CPP=cl.exe
MTL=midl.exe
RSC=rc.exe

!IF  "$(CFG)" == "SoftSnd - Win32 Release"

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
# ADD CPP /nologo /MT /W3 /GX /O2 /I "..\..\lithshared\StdLith" /I "..\..\lithshared\DSndMgr" /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /FD /c
# ADD BASE MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD BASE RSC /l 0x409 /d "NDEBUG" /d "_AFXDLL"
# ADD RSC /l 0x409 /d "NDEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 /nologo /subsystem:windows /machine:I386
# ADD LINK32 libcmt.lib StdLith.lib Lith.lib dsoundnm.lib dsound.lib DSndMgr.lib kernel32.lib winmm.lib user32.lib /nologo /subsystem:windows /dll /machine:I386 /out:"Release/SoftSnd.dll" /libpath:"..\..\lithshared\StdLith\Release" /libpath:"..\..\lithshared\Lith\Release" /libpath:"..\..\lithshared\DSndMgr\Release"

!ELSEIF  "$(CFG)" == "SoftSnd - Win32 Debug"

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
# ADD LINK32 winmm.lib mss32.lib /nologo /subsystem:windows /debug /machine:I386 /out:"Debug/SoftSnd.dll" /pdbtype:sept

!ENDIF 

# Begin Target

# Name "SoftSnd - Win32 Release"
# Name "SoftSnd - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\softsnd.cpp
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# End Group
# End Target
# End Project
