# Microsoft Developer Studio Project File - Name="Client" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 5.00
# ** DO NOT EDIT **

# The engine's Client.exe (LithTech 1.0). Retail has no project file for it:
# this one is ours (src/engine/SPLIT.md). The sources are in the order of
# the retail image (the link order: alphabetical). The 42 files in
# ..\shared are also in server.dll (..\server\server.dsp): this project
# compiles them with /O2, that one with /O1. Each source says its address
# ranges. The order of the libraries on the link line gives the import
# table of retail most nearly (a search of library orders): first the
# Miles import libraries (build/build.mk makes them: mss32old.lib,
# mss32dec.lib with the decorated names, mss32.lib with the import
# descriptor), then the system libraries in the order of retail's import
# directory, then StdLith, libcmt, Lith and RezMgr (as server.dsp).
# TARGTYPE "Win32 (x86) Application" 0x0101

CFG=Client - Win32 Debug
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "Client.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "Client.mak" CFG="Client - Win32 Debug"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "Client - Win32 Release" (based on "Win32 (x86) Application")
!MESSAGE "Client - Win32 Debug" (based on "Win32 (x86) Application")
!MESSAGE 

# Begin Project
# PROP Scc_ProjName ""
# PROP Scc_LocalPath "."
CPP=cl.exe
MTL=midl.exe
RSC=rc.exe


!IF  "$(CFG)" == "Client - Win32 Release"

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
# ADD CPP /nologo /MT /W3 /O2 /I "..\inc" /I "..\shared" /I "..\..\Shogo\AppHeaders" /I "..\..\Shogo\Misc" /I "..\lib\StdLith" /I "..\lib\RezMgr" /I "..\lib\Lith" /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /D "LT_CLIENT_BUILD" /c
# ADD BASE MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD MTL /nologo /D "NDEBUG" /mktyplib203 /o NUL /win32
# ADD BASE RSC /l 0x409 /d "NDEBUG"
# ADD RSC /l 0x409 /d "NDEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 kernel32.lib user32.lib gdi32.lib /nologo /subsystem:windows /machine:I386
# ADD LINK32 mss32old.lib mss32dec.lib mss32.lib winmm.lib dplayx.lib dinput.lib kernel32.lib user32.lib gdi32.lib ole32.lib wsock32.lib dxguid.lib StdLith.lib libcmt.lib Lith.lib RezMgr.lib /nologo /subsystem:windows /machine:I386 /out:"Release/Client.exe" /libpath:"..\lib\StdLith\Release" /libpath:"..\lib\RezMgr\Release" /libpath:"..\lib\Lith\Release"

!ELSEIF  "$(CFG)" == "Client - Win32 Debug"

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
# ADD CPP /nologo /MTd /W3 /Zi /Od /I "..\inc" /I "..\shared" /I "..\..\Shogo\AppHeaders" /I "..\..\Shogo\Misc" /I "..\lib\StdLith" /I "..\lib\RezMgr" /I "..\lib\Lith" /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /D "LT_CLIENT_BUILD" /c
# ADD BASE MTL /nologo /D "_DEBUG" /mktyplib203 /o NUL /win32
# ADD MTL /nologo /D "_DEBUG" /mktyplib203 /o NUL /win32
# ADD BASE RSC /l 0x409 /d "_DEBUG"
# ADD RSC /l 0x409 /d "_DEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 kernel32.lib user32.lib gdi32.lib /nologo /subsystem:windows /machine:I386
# ADD LINK32 mss32old.lib mss32dec.lib mss32.lib winmm.lib dplayx.lib dinput.lib kernel32.lib user32.lib gdi32.lib ole32.lib wsock32.lib dxguid.lib StdLith.lib libcmtd.lib Lith.lib RezMgr.lib /nologo /subsystem:windows /debug /machine:I386 /out:"Debug/Client.exe" /libpath:"..\lib\StdLith\Debug" /libpath:"..\lib\RezMgr\Debug" /libpath:"..\lib\Lith\Debug"

!ENDIF 

# Begin Target

# Name "Client - Win32 Release"
# Name "Client - Win32 Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=..\shared\animtracker.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\bindmgr.cpp
# End Source File
# Begin Source File

SOURCE=.\c_net.cpp
# End Source File
# Begin Source File

SOURCE=.\c_util.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\classbind.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\classmgr.cpp
# End Source File
# Begin Source File

SOURCE=.\client.cpp
# End Source File
# Begin Source File

SOURCE=.\client_filemgr.cpp
# End Source File
# Begin Source File

SOURCE=.\client_ticks.cpp
# End Source File
# Begin Source File

SOURCE=.\clientde_impl.cpp
# End Source File
# Begin Source File

SOURCE=.\clientmgr.cpp
# End Source File
# Begin Source File

SOURCE=.\clientshell.cpp
# End Source File
# Begin Source File

SOURCE=.\cmoveabstract.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\collision.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\concommand.cpp
# End Source File
# Begin Source File

SOURCE=.\console.cpp
# End Source File
# Begin Source File

SOURCE=.\consolecommands.cpp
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

SOURCE=.\de_smacker.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\debugging.cpp
# End Source File
# Begin Source File

SOURCE=.\demomgr.cpp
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

SOURCE=.\dtxmgr.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\dutil.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\engine_vars.cpp
# End Source File
# Begin Source File

SOURCE=.\errorlog.cpp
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

SOURCE=.\input.cpp
# End Source File
# Begin Source File

SOURCE=.\interface_helpers.cpp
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

SOURCE=.\linesystem.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\lmessage.cpp
# End Source File
# Begin Source File

SOURCE=.\load_pcx.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\localdriver.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\lttimer.cpp
# End Source File
# Begin Source File

SOURCE=.\memorywatch.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\model.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\moveobject.cpp
# End Source File
# Begin Source File

SOURCE=.\musicdriver.cpp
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

SOURCE=.\particlesystem.cpp
# End Source File
# Begin Source File

SOURCE=.\polygrid.cpp
# End Source File
# Begin Source File

SOURCE=.\predict.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\ratetracker.cpp
# End Source File
# Begin Source File

SOURCE=.\render.cpp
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

SOURCE=..\shared\serverde_impl.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\servermgr.cpp
# End Source File
# Begin Source File

SOURCE=.\setupobject.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\shellbind.cpp
# End Source File
# Begin Source File

SOURCE=.\shellnet.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\smoveabstract.cpp
# End Source File
# Begin Source File

SOURCE=.\soundbuffer.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\sounddata.cpp
# End Source File
# Begin Source File

SOURCE=.\soundinstance.cpp
# End Source File
# Begin Source File

SOURCE=.\soundmgr.cpp
# End Source File
# Begin Source File

SOURCE=..\shared\soundtrack.cpp
# End Source File
# Begin Source File

SOURCE=.\sprite.cpp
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

SOURCE=.\text_mgr.cpp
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
