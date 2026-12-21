# Microsoft Developer Studio Project File - Name="server" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 5.00
# ** DO NOT EDIT **

# The engine's server.dll (LithTech 1.0), the server that ShogoSrv.exe
# loads. Retail has no project file for it: this one is ours
# (src/engine/SPLIT.md). The sources are in the order of the retail
# image (the link order: alphabetical). The 42 files in ..\shared are
# also in Client.exe (..\client\Client.dsp), compiled there with /O2.
# Each source says its address ranges. server_interface.cpp exports
# CreateServer and DeleteServer (__declspec(dllexport), extern "C").
# The order of the libraries on the link line gives the import table of
# retail most nearly (a search of library orders): the system libraries
# in the order of retail's import directory, then StdLith, libcmt, Lith
# and RezMgr; Miles' mss32dec.lib comes last (build/build.mk,
# XLIBS_server).
# TARGTYPE "Win32 (x86) Dynamic-Link Library" 0x0102

CFG=server - Win32 Debug
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "server.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "server.mak" CFG="server - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "server - Win32 Release" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE "server - Win32 Debug" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE 

# Begin Project
# PROP Scc_ProjName ""
# PROP Scc_LocalPath "."
CPP=cl.exe
MTL=midl.exe
RSC=rc.exe


!IF  "$(CFG)" == "server - Win32 Release"

# PROP BASE Use_MFC 0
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
# ADD BASE CPP /nologo /W3 /GX /O2 /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /YX /FD /c
# ADD CPP /nologo /MT /W3 /O1 /I "..\inc" /I "..\shared" /I "..\..\Shogo\AppHeaders" /I "..\..\Shogo\Misc" /I "..\lib\StdLith" /I "..\lib\RezMgr" /I "..\lib\Lith" /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /D "LT_SERVER_BUILD" /c
# ADD BASE MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD BASE RSC /l 0x409 /d "NDEBUG"
# ADD RSC /l 0x409 /d "NDEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 kernel32.lib user32.lib gdi32.lib /nologo /subsystem:windows /dll /machine:I386
# ADD LINK32 winmm.lib dplayx.lib kernel32.lib user32.lib ole32.lib wsock32.lib dxguid.lib StdLith.lib libcmt.lib Lith.lib RezMgr.lib /nologo /subsystem:windows /dll /machine:I386 /out:"Release/server.dll" /libpath:"..\lib\StdLith\Release" /libpath:"..\lib\RezMgr\Release" /libpath:"..\lib\Lith\Release"

!ELSEIF  "$(CFG)" == "server - Win32 Debug"

# PROP BASE Use_MFC 0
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
# ADD BASE CPP /nologo /W3 /Gm /GX /Zi /Od /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /YX /FD /c
# ADD CPP /nologo /MTd /W3 /Zi /Od /I "..\inc" /I "..\shared" /I "..\..\Shogo\AppHeaders" /I "..\..\Shogo\Misc" /I "..\lib\StdLith" /I "..\lib\RezMgr" /I "..\lib\Lith" /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /D "LT_SERVER_BUILD" /c
# ADD BASE MTL /nologo /D "_DEBUG" /mktyplib203 /o NUL /win32
# ADD MTL /nologo /D "_DEBUG" /mktyplib203 /o NUL /win32
# ADD BASE RSC /l 0x409 /d "_DEBUG"
# ADD RSC /l 0x409 /d "_DEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 kernel32.lib user32.lib gdi32.lib /nologo /subsystem:windows /dll /machine:I386
# ADD LINK32 winmm.lib dplayx.lib kernel32.lib user32.lib ole32.lib wsock32.lib dxguid.lib StdLith.lib libcmtd.lib Lith.lib RezMgr.lib /nologo /subsystem:windows /dll /debug /machine:I386 /out:"Debug/server.dll" /libpath:"..\lib\StdLith\Debug" /libpath:"..\lib\RezMgr\Debug" /libpath:"..\lib\Lith\Debug"

!ENDIF 

# Begin Target

# Name "server - Win32 Release"
# Name "server - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=..\shared\animtracker.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\bindmgr.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\classbind.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\classmgr.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\collision.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\concommand.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\counter.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\csbase.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\de_file.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\de_mainworld.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\de_memory.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\de_objects.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\debugging.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\dhashtable.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\dplaydriver.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\dsys_interface.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\dutil.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\engine_vars.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\ftclient.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\ftserv.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\fullintersectline.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\game_serialize.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\geomroutines.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\huffman.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\impl_common.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\interlink.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\intersect_line.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\lasm.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\lmessage.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\localdriver.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\lttimer.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\model.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\moveobject.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\netmgr.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\objectmgr.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\packet.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\parse_world_info.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\ratetracker.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\s_client.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\s_concommand.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\s_net.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\s_object.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\server_demo.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\server_extload.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\server_extradata.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\server_filemgr.cpp
# End Source File
# Begin Source File

SOURCE=.\server_interface.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\serverde_impl.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\servermgr.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\shellbind.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\smoveabstract.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\sounddata.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\soundtrack.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\streamsim.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\stringmgr.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\tcpdriver.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\timemgr.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\visit_pvs.cpp
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=..\inc\bdefs.h
# End Source File
# Begin Source File

SOURCE=..\inc\classbind.h
# End Source File
# Begin Source File

SOURCE=..\inc\classmgr.h
# End Source File
# Begin Source File

SOURCE=..\inc\clientmgr.h
# End Source File
# Begin Source File

SOURCE=..\inc\clientshell.h
# End Source File
# Begin Source File

SOURCE=..\inc\console.h
# End Source File
# Begin Source File

SOURCE=..\inc\de_objects.h
# End Source File
# Begin Source File

SOURCE=..\inc\de_world.h
# End Source File
# Begin Source File

SOURCE=..\inc\filemgr.h
# End Source File
# Begin Source File

SOURCE=..\inc\ltmessage.h
# End Source File
# Begin Source File

SOURCE=..\inc\motion.h
# End Source File
# Begin Source File

SOURCE=..\inc\netmgr.h
# End Source File
# Begin Source File

SOURCE=..\inc\objectmgr.h
# End Source File
# Begin Source File

SOURCE=..\inc\packet.h
# End Source File
# Begin Source File

SOURCE=..\inc\packetdefs.h
# End Source File
# Begin Source File

SOURCE=..\inc\s_client.h
# End Source File
# Begin Source File

SOURCE=..\inc\server_interface_impl.h
# End Source File
# Begin Source File

SOURCE=..\inc\servermgr.h
# End Source File
# End Group
# End Target
# End Project
