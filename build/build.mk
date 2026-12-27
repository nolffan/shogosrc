# build/build.mk -- every compile and link of the game, as one Makefile.
#
# The five projects of Monolith's Shogo source release (src/Shogo/, the
# workspace build/Shogo.dsw), as Developer Studio would build their
# "Release" configurations: ext/tools/dsp2mk.py reads the workspace and its
# project files and writes the rules (out/build/*.mk) -- every compile with
# the flags its project gives it, one source per compile, every link. `make
# -j` then runs the projects at once, and a rebuild redoes only what
# changed: an object is rebuilt when its source, a header it includes
# (ext/tools/mkdeps.py finds them), or its command line changes (the line is
# kept in <object>.cmd), a binary when any of its inputs does.
#
# Run it from the root of the tree, as build/compile.sh does:
#
#   make -f build/build.mk -j<N> [target...]
#
# Targets: all (the default); a project by its workspace name
# (RiotClientShell, Object, ClientRes, ServerRes, CoolServ, Launcher,
# Launch, SoftSnd, cdaudio, ima, d3d, Client, server, and the libraries
# they link); any single output.
#
# The compilers see the tree's src/ as drive S: and ext/toolchains/ as T:,
# so they see the same paths wherever the tree is.
#
# From the environment (empty for the legacy build, whose command lines are
# then exactly the project files' ones):
#   SHOGOSRC_CFLAGS   appended to every compile
#   SHOGOSRC_LDFLAGS  put first on every link
#   SHOGOSRC_RCFLAGS  put first on every resource compile

ROOT := $(CURDIR)
SHELL := /bin/bash
.SUFFIXES:
.DELETE_ON_ERROR:
MAKEFLAGS += --no-builtin-rules --no-builtin-variables
.DEFAULT_GOAL := all

ifeq ($(wildcard $(ROOT)/build/Shogo.dsw),)
$(error run build/build.mk from the root of a tree, as build/compile.sh does)
endif

empty :=
space := $(empty) $(empty)
comma := ,
tab := $(empty)	$(empty)
define nl


endef
# one shell word per make word, quoted: Windows paths keep their backslashes
q = $(foreach w,$(1),'$(subst ','\'',$(w))')

SHOGOSRC_CFLAGS  ?=
SHOGOSRC_LDFLAGS ?=
SHOGOSRC_RCFLAGS ?=
# The modern build (build/variant.sh modern, modern-debug): its own
# objects and programs (below; docs/MODERN.md)
MODERN := $(if $(findstring SHOGOSRC_MODERN,$(SHOGOSRC_CFLAGS)),1)

# ---------------------------------------------------------------------------
# Wine and the toolchains
export WINEDEBUG := -all
export WINEDLLOVERRIDES := mscoree,mshtml=
WINE := wine
PFX := $(ROOT)/out/wine-build

# The toolchains (progress/COMPILERS.md):
#  - the 2.2 game code (CShell.dll, Object.lto, CRes.dll, SRes.dll): the
#    hybrid of VC6 RTM's driver and back end with VC5's C++ front end
#    (msvc-6.00-8168-c1xx7307), with VC5 SP3's headers and libraries. The
#    driver gives the front end _MSC_VER 1200; VC5's front end needs 1100
#    (AppHeaders/serverobj_de.h), and a /D overrides the driver's value.
#  - the dedicated server (ShogoSrv.exe): VC5 SP3 (msvc-5.00-7303) and its
#    MFC 4.2; its Rich header has no 8168 objects.
#  - every link: VC5 SP3's link 5.10.7303, standing in for link 5.10.7287,
#    which we do not hold, with Microsoft's msvcrt.dll (below).
#  - the resource scripts: VC6 SP6's rc.exe (msvc-6.00-9782): VC5 SP3 has
#    none. The resources are scored by their bytes, which rc does not
#    change from version to version for these scripts.
# The DirectX 6.0 SDK comes first on the paths, as the release's readme
# asks (the client shell's DirectPlay lobby code needs dplobby.h).
TC      := $(ROOT)/ext/toolchains
VC5     := $(TC)/msvc-5.00-7303
HYBRID  := $(TC)/msvc-6.00-8168-c1xx7307
DXSDK   := $(TC)/dxsdk-6.0
CL      := $(HYBRID)/BIN/cl.exe /D_MSC_VER=1100
LINK    := $(VC5)/BIN/link.exe
LIBEXE  := $(VC5)/BIN/lib.exe
RC      := $(TC)/msvc-6.00-9782/Common/MSDev98/Bin/RC.EXE

# The linker with Microsoft's C runtime. When the linker folds identical
# functions into one copy, it sorts them with the C runtime's qsort, and
# the copy it keeps is the one qsort puts first among the equal ones. Wine's
# msvcrt.dll sorts equal elements into a different order from Microsoft's,
# so under Wine the kept copies, and with them the address of every
# function after them, are not retail's (Object.lto: 541,941 bytes differ
# from retail; with Microsoft's qsort, only the header). The VC5 tree has
# Microsoft's msvcrt.dll (SP3's, 5.00.7303) beside link.exe, and Wine
# loads it from there in place of its own when told to:
LINK_ENV := WINEDLLOVERRIDES='mscoree,mshtml=;msvcrt=n'

# Windows paths: src/ is S:, ext/toolchains/ T:, the rest Z:
wz = z:$(subst /,\,$(1))
ws = $(if $(filter $(ROOT)/src $(ROOT)/src/%,$(1)),s:$(subst /,\,$(patsubst $(ROOT)/src%,%,$(1))),$(if $(filter $(TC) $(TC)/%,$(1)),t:$(subst /,\,$(patsubst $(TC)%,%,$(1))),$(call wz,$(1))))

# The environment of a tool run: the driver's directory on WINEPATH, VC5
# SP3's headers and libraries (with its MFC), the DirectX 6.0 SDK's first.
# $(call vc_env,<the tree of the tool>,<more INCLUDE>,<more LIB>)
vc_env = WINEPREFIX=$(PFX) WINEPATH='$(call ws,$(1))\BIN' \
    INCLUDE='$(call ws,$(DXSDK))\include;$(call ws,$(VC5))\INCLUDE;$(call ws,$(VC5))\MFC\INCLUDE$(2)' \
    LIB='$(call ws,$(DXSDK))\lib;$(call ws,$(VC5))\LIB;$(call ws,$(VC5))\MFC\LIB$(3)'
ENV_GAME := $(call vc_env,$(HYBRID))

# The dedicated server. Its project names the SDK headers by the paths of
# Monolith's machines (\proj\de\dist\inc, \proj\de\api, \proj\de\shared),
# which do not exist here: the release's AppHeaders and Misc (GameSpyMgr.h,
# server_interface.h) take their place on INCLUDE, and Misc (the prebuilt
# GameSpyMgr.lib, which GameSpyMgr.h names with #pragma comment) on LIB.
CL_CoolServ   := $(VC5)/BIN/cl.exe
ENV_CoolServ  := $(call vc_env,$(VC5),;$(call ws,$(ROOT)/src/Shogo/AppHeaders);$(call ws,$(ROOT)/src/Shogo/Misc),;$(call ws,$(ROOT)/src/Shogo/Misc))

# The launcher (Shogo.exe; our project, src/Shogo/Launcher/Launcher.dsp):
# VC5 SP3 and its MFC, as the dedicated server (its RezFind.cpp functions
# are the same bytes as the server's). Miles' import library is
# out/build/launcher/miles/mss32.lib (below; libs/mss32nm.c). The art
# (res/: the icon, the cursors, the bitmap, its palette and the sound) is
# the retail Shogo.exe's, committed in assets/art/launcher/ (build/art.py
# reads it out of the retail Shogo.exe with ext/tools/rsrc2rc.py; `make
# art-check`). The rule below copies it into res/, which is not in git, so
# a build without the retail game (NODISCS=1) has it too. Shogo.rc has the
# resources in the order of their data in retail (rsrc2rc.py
# --order=image): LINK puts the data in the order of the .res, which is the
# order of the script, so .rsrc is then byte-identical.
LAUNCHER_DIR  := $(ROOT)/src/Shogo/Launcher
LAUNCHER_LIB  := $(ROOT)/out/build/launcher/miles
CL_Launcher   := $(VC5)/BIN/cl.exe
LITHSHARED    := RegMgr RegMgr32 DibMgr MusicMgr
LITHSHARED_LIBS := $(foreach l,$(LITHSHARED),src/lithshared/$(l)/Release/$(l).lib)
ENV_Launcher  := $(call vc_env,$(VC5),,;$(call ws,$(LAUNCHER_LIB))$(subst $(space),,$(foreach l,$(LITHSHARED),;$(call ws,$(ROOT)/src/lithshared/$(l)/Release))))
# Monolith's libraries (src/lithshared/): VC5 SP3 and its MFC. The
# launcher names them with #pragma comment(lib) in their headers, so they
# come to its link as default libraries, after the C run time, as in
# retail; LIB above finds them.
$(foreach p,$(LITHSHARED),$(eval CL_$(p) := $(VC5)/BIN/cl.exe)$(eval ENV_$(p) := $(call vc_env,$(VC5))))
# but RegMgr32 is older: VC 4.x, with its own headers and MFC (the three
# 4.x builds we hold all give its six functions; 4.2, the last, is the
# nearest in time; progress/COMPILERS.md). Its C runtime DLLs are
# Microsoft's, beside cl.exe.
VC42 := $(TC)/msvc-4.20-6166
CL_RegMgr32  := $(VC42)/BIN/cl.exe
ENV_RegMgr32 := WINEDLLOVERRIDES='mscoree,mshtml=;msvcrt40,msvcrt=n' WINEPREFIX=$(PFX) WINEPATH='$(call ws,$(VC42))\BIN' \
    INCLUDE='$(call ws,$(VC42))\INCLUDE;$(call ws,$(VC42))\MFC\INCLUDE' \
    LIB='$(call ws,$(VC42))\LIB;$(call ws,$(VC42))\MFC\LIB'
LAUNCHER_ART  := $(sort $(wildcard $(ROOT)/assets/art/launcher/*))
# Miles' import library of the launcher: the library of the Miles SDK of
# early 1999, which Monolith linked (progress/COMPILERS.md). Retail imports
# the decorated names (_AIL_startup@0) with the hints of the MSS32.DLL of
# Blood II Nightmares, from a long-format library with no @comp.id.
# libs/mss32nm.c has the exports of that DLL; VC5 RTM (no @comp.id) links
# it as mss32.dll, and its LINK writes mss32.lib. The C runtime DLLs are
# Microsoft's, beside link.exe.
# build/splitimplib.py then puts the nine import objects in mss32imp.lib
# and the import descriptor in mss32.lib. Launcher.dsp names mss32imp.lib
# before nafxcw.lib and mss32.lib after winmm.lib. This is the best fit
# that we found, not a proven link line: with the Miles imports loaded
# before MFC, the linker keeps the retail copies of more folded functions
# (identical-code folding), and with the descriptor loaded after winmm.lib
# the import directory has the retail DLL order (progress/COMPILERS.md).
VC5RTM := $(TC)/msvc-5.00-7022
ENV_MILES := WINEDLLOVERRIDES='mscoree,mshtml=;msvcrt=n' WINEPREFIX=$(PFX) WINEPATH='$(call ws,$(VC5RTM))\BIN'

# The engine (src/engine/; our projects, docs/PLAN.md package 5), by the
# compilers the survey proved (docs/surveys/engine-renderers.md):
# Launch.dll, SoftSnd.dll, cdaudio.dll (with its MFC) and ima.dll VC5 SP3;
# d3d.ren Intel C/C++ 2.4 (the plug-in for VC5: VC5's link and headers
# beside its own; -Qvc5 from the configuration file it reads, ICLCFG).
ICL24 := $(TC)/icl-2.4
$(foreach p,Launch SoftSnd cdaudio ima,$(eval CL_$(p) := $(VC5)/BIN/cl.exe)$(eval ENV_$(p) := $(call vc_env,$(VC5))))
# ima.cpp is compiled with /YX: where VC5 places the inline CIMAMgr
# constructor and destructor depends on whether Release/ima.pch exists.
# Delete it first, so that every build gives the same layout.
ENV_ima__ima = rm -f Release/ima.pch && $(ENV_ima)
# The static libraries that SoftSnd.dll, cdaudio.dll and ima.dll link (the
# workspace's dependencies): VC5 SP3, as the DLLs. StdLithVC5, LithVC5,
# DSndMgr and RedMgr are Monolith's libraries (src/lithshared/); IMAMgr is
# ima.dll's own (src/engine/lib/IMAMgr). Each DLL names its libraries on
# its link line, after libcmt.lib where retail has them after the C run
# time (the comments in the .dsp files).
ENGINE_VC5_LIBS := StdLithVC5 LithVC5 DSndMgr RedMgr IMAMgr
$(foreach p,$(ENGINE_VC5_LIBS),$(eval CL_$(p) := $(VC5)/BIN/cl.exe)$(eval ENV_$(p) := $(call vc_env,$(VC5))))
# SoftSnd.dll imports DirectSoundCreate by name (hint 0); the DirectX 6.0
# SDK's dsound.lib imports it by ordinal. dsoundnm.lib (ext/tools/
# mkimplib.py, in out/build/softsnd/, on SoftSnd's LIB) gives the import by
# name; SoftSnd.dsp names it before dsound.lib, which gives the descriptor.
SOFTSND_LIB := $(ROOT)/out/build/softsnd
ENV_SoftSnd := $(call vc_env,$(VC5),,;$(call ws,$(SOFTSND_LIB)))
CL_d3d  := $(ICL24)/BIN/icl.exe
ENV_d3d := WINEPREFIX=$(PFX) ICLCFG='$(call ws,$(ROOT)/build/icl24.cfg)' WINEPATH='$(call ws,$(ICL24))\BIN;$(call ws,$(VC5))\BIN' \
    INCLUDE='$(call ws,$(DXSDK))\include;$(call ws,$(ICL24))\INCLUDE;$(call ws,$(VC5))\INCLUDE' \
    LIB='$(call ws,$(DXSDK))\lib;$(call ws,$(ICL24))\LIB;$(call ws,$(VC5))\LIB'
# soft.ren: Intel C/C++ 3.0 (build 98309), /O2. It has no headers of its
# own: VC5 SP3's, with -Qvc5 from its configuration file (build/icl30.cfg).
# Its libm.lib gives floor, ceil and modf (progress/COMPILERS.md).
ICL30 := $(TC)/icl-3.0
CL_soft  := $(ICL30)/BIN/icl.exe
ENV_soft := WINEPREFIX=$(PFX) ICLCFG='$(call ws,$(ROOT)/build/icl30.cfg)' WINEPATH='$(call ws,$(ICL30))\BIN;$(call ws,$(VC5))\BIN' \
    INCLUDE='$(call ws,$(DXSDK))\include;$(call ws,$(VC5))\INCLUDE' \
    LIB='$(call ws,$(DXSDK))\lib;$(call ws,$(ICL30))\LIB;$(call ws,$(VC5))\LIB'

# Client.exe and server.dll (src/engine/client, src/engine/server, with the
# libraries StdLith, RezMgr and Lith in src/engine/lib): the hybrid compiler
# and ENV_GAME, the defaults (docs/surveys/engine-client-server.md). Both
# import Miles by its decorated names (_AIL_startup@0 and so on):
# mss32dec.lib (above). Their hints are those of Shogo 2.2's mss32.dll,
# not those of the launcher's library.
# Client.exe also imports one function by its older decoration (an older
# Miles than the launcher's): _AIL_set_3D_sample_distances@20, where
# mss32.def has @12 (mss32old.lib). mss32.lib gives the import descriptor.
# Client.dsp names these three libraries by name, before the system
# libraries: LINK puts the DLLs of the import directory in the order of
# the libraries on the link line, and the order of the libraries also
# changes the order of the imports in each DLL (progress/COMPILERS.md).
# Thus their directories are on LIB, and the link waits for them (below).
ENV_Client := $(call vc_env,$(HYBRID),,;$(call ws,$(ROOT)/out/build/launcher);$(call ws,$(ROOT)/out/build/engine))
XLIBS_server := out/build/launcher/mss32dec.lib

# M-1 (docs/MODERN.md): in the modern build the launcher's objects make two
# programs. Shogo.exe (the project's output) starts the game directly, as
# if Launch had been clicked; ShogoLauncher.exe (below) is the launcher.
# src/modern/launcher/m1_entry.cpp, compiled two times (M1_DIRECT 1 and
# 0), has the WinMain of each. The legacy build links neither object.
M1_CL := /nologo /MT /W3 /GX /O2 /D WIN32 /D NDEBUG /D _WINDOWS
XLIBS_Launcher := $(if $(MODERN),src/Shogo/Launcher/Release/m1_game.obj)
# M-5 .. M-8 (docs/MODERN.md): d3d.ren's modern display code
# (src/engine/d3d/d3d_modern.cpp: the mode list, the window kinds, 32-bit
# colour, the texture filters). Only the modern build compiles and links
# it; the retail files call it from their LITHTECH_MODERN blocks.
XLIBS_d3d := $(if $(MODERN),src/engine/d3d/Release/d3d_modern.obj)

# The prefix: made the first time, then only checked; every tool run waits
# for it (an order-only prerequisite, so it causes no rebuild). Then a
# wineserver for the prefix starts before any tool runs, and it stays 60
# seconds after the last one stops (-p60). Without it, the parallel jobs
# start the server themselves, and a build from a new prefix hung three
# times (all processes waiting, no CPU); with it, it did not hang again.
# A server that runs already makes it exit 2, which is no error.
$(PFX)/.ready:
	@echo "   WINE prefix $(@D)"
	@mkdir -p $(@D) && export WINEPREFIX=$(@D) && { $(WINE) wineboot -i >/dev/null 2>&1; \
	  for v in TEMP TMP; do $(WINE) reg add 'HKCU\Environment' /v $$v /t REG_SZ /d 'C:\windows\temp' /f >/dev/null 2>&1; done; \
	  wineserver -w; } && test -f $(@D)/system.reg && touch $@
.PHONY: wine-drives FORCE
wine-drives: $(PFX)/.ready
	@ln -sfn $(ROOT)/src $(PFX)/dosdevices/s:
	@ln -sfn $(TC) $(PFX)/dosdevices/t:
	@WINEPREFIX=$(PFX) wineserver -p60 || [ $$? = 2 ]

# ---------------------------------------------------------------------------
# The machinery
#
# Every output's command is a variable, cmd_<output>, that the rule runs and
# keeps in <output>.cmd. An output whose command differs from the kept one
# is rebuilt (FORCE): a changed flag, a file added to a link.
cmd_changed = $(call str_ne,$(strip $(cmd_$(1))),$(strip $(file <$(1).cmd)),FORCE)
str_ne = $(if $(subst x$(1),,x$(2))$(subst x$(2),,x$(1)),$(3))

OBJECTS :=
DEPSPEC :=
TOOLS :=

# $(call compile,<object>,<working dir>,<source as spelled>,<env>,<exe>,<flags>,<prefix>)
# One compile: `<exe> <flags> <source> $(SHOGOSRC_CFLAGS)` in <working dir>.
define compile
OBJECTS += $(1)
cmd_$(1) := cd $(2) && $(4) $(WINE) $(5) $(call q,$(6) $(3) $(SHOGOSRC_CFLAGS))
DEPSPEC += $(subst $(space),|,$(1)$(tab)$(2)$(tab)$(3)$(tab)$(strip $(6)))
$(1): $$(call cmd_changed,$(1)) | $(7)
endef

# $(call tool,<output>,<prerequisites>,<command>): any other build step
define tool
cmd_$(1) := $(3)
$(1): $$(call cmd_changed,$(1)) $(2)
TOOLS += $(1)
endef

# $(call rcfile,<res>,<project dir>,<rc as spelled>,<rc in the tree>,<flags>)
define rcfile
DEPSPEC += $(subst $(space),|,$(1)$(tab)$(2)$(tab)$(3)$(tab)$(strip $(SHOGOSRC_RCFLAGS) $(5)))
$(call tool,$(1),$(4) | wine-drives,\
    cd $(2) && $(ENV_GAME) $(WINE) $(RC) $(SHOGOSRC_RCFLAGS) $(call q,$(5) $(3)))
endef

# $(call library,<lib>,<project dir>,<flags>,<objects>,<objects as the project dir sees them>,<env>,<lib.exe>)
define library
$(call tool,$(1),$(4) | wine-drives,\
    cd $(2) && { printf '%s\n' $(call q,$(3) $(subst /,\,$(5))) > $(1:%=$(ROOT)/%).rsp; } && \
    $(6) $(LINK_ENV) $(WINE) $(7) '@$(call ws,$(ROOT)/$(1)).rsp')
endef

# $(call binary,<dll or exe>,<project dir>,<flags>,<prerequisites>,<inputs as the project dir sees them>,
#   <the libraries' precompiled-header objects>,<env>,<link.exe>)
# Through a response file, as Developer Studio links; with a map beside it
# (the scoreboard reads both: progress/README.md).
# Links in one Wine prefix run one at a time (LINK_LOCK): two links at once
# can take the same temporary file name and one stops with LNK1104
# ("cannot open file C:\windows\temp\lnk3"), or hangs, as blood2src and
# avp2src found. The lock is beside the prefix, so each build tree
# (release and each variant) has its own. The compiles still run in
# parallel.
LINK_LOCK := flock $(PFX)/../link.lock
define binary
$(call tool,$(1),$(4) | wine-drives,\
    cd $(2) && { printf '%s\n' $(call q,$(SHOGOSRC_LDFLAGS) $(3) /map:$(call ws,$(ROOT)/$(basename $(1))).map $(subst /,\,$(5))) > $(1:%=$(ROOT)/%).rsp; } && \
    $(7) $(LINK_ENV) $(LINK_LOCK) $(WINE) $(8) '@$(call ws,$(ROOT)/$(1)).rsp')
endef

# $(call custom,<outputs>,<input>,<project dir>,<commands>): a source's
# custom build step, its commands run by cmd.exe (none in this release)
define custom
$(1) &: $(2) | wine-drives
	@echo "   GEN  $(1)"
	@cd $(3) && $(ENV_GAME) $(WINE) cmd /c $(call q,$(4)) >/dev/null
endef

# ---------------------------------------------------------------------------
# The projects (ext/tools/dsp2mk.py)

DEPDIR := $(ROOT)/out/build
$(shell mkdir -p $(DEPDIR))
PROJECTS :=
WANTED := RiotClientShell Object ClientRes ServerRes CoolServ RegMgr RegMgr32 DibMgr MusicMgr Launcher Launch StdLithVC5 LithVC5 DSndMgr SoftSnd RedMgr cdaudio IMAMgr ima d3d soft Client server
DSP_OK := $(shell python3 ext/tools/dsp2mk.py --drive s=src build/Shogo.dsw Release $(DEPDIR)/Shogo.mk $(WANTED) 2>$(DEPDIR)/dsp2mk.log && echo ok)
ifneq ($(DSP_OK),ok)
$(error ext/tools/dsp2mk.py failed: $(file <$(DEPDIR)/dsp2mk.log))
endif
include $(DEPDIR)/Shogo.mk

ifneq ($(MODERN),)
M1_DIR := src/Shogo/Launcher
m1_obj = $(M1_DIR)/Release/m1_$(1).obj
$(eval $(call compile,$(call m1_obj,game),$(M1_DIR),..\..\modern\launcher\m1_entry.cpp,$(ENV_Launcher),$(CL_Launcher),$(M1_CL) /D M1_DIRECT=1 /FoRelease\m1_game.obj /c,wine-drives))
$(eval $(call compile,$(call m1_obj,launcher),$(M1_DIR),..\..\modern\launcher\m1_entry.cpp,$(ENV_Launcher),$(CL_Launcher),$(M1_CL) /D M1_DIRECT=0 /FoRelease\m1_launcher.obj /c,wine-drives))
# ShogoLauncher.exe: Shogo.exe's link line and inputs, with the launcher's
# entry object in place of the direct start's
M1_LINK := kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib mss32imp.lib nafxcw.lib libcmt.lib comctl32.lib winmm.lib mss32.lib /nologo /subsystem:windows /machine:I386 /out:Release/ShogoLauncher.exe
M1_INPUTS := $(P_Launcher_OBJS) $(M1_DIR)/Release/Shogo.res $(call m1_obj,launcher)
M1_WINPUTS := $(patsubst $(M1_DIR)/%,%,$(M1_INPUTS))
$(eval $(call binary,$(M1_DIR)/Release/ShogoLauncher.exe,$(M1_DIR),$(M1_LINK),$(M1_INPUTS),$(M1_WINPUTS),,$(ENV_Launcher),$(LINK)))
$(M1_DIR)/Release/ShogoLauncher.exe: out/build/launcher/miles/mss32imp.lib $(LITHSHARED_LIBS)
Launcher: $(M1_DIR)/Release/ShogoLauncher.exe
$(eval $(call compile,src/engine/d3d/Release/d3d_modern.obj,src/engine/d3d,d3d_modern.cpp,$(ENV_d3d),$(CL_d3d),/nologo /MT /W3 /O1 /D WIN32 /D NDEBUG /D _WINDOWS /FoRelease\d3d_modern.obj /c,wine-drives))
# M-21 (docs/MODERN.md): d3d9.ren, the modern build's Direct3D 9 renderer.
# It is d3d.ren's source compiled again with /D LITHTECH_D3D9 (the same
# compiler, environment and flags: build/mkd3d9.py writes these rules from
# d3d.ren's), with the DirectDraw 6 and Direct3D 6 objects that do the
# work with Direct3D 9 (src/engine/d3d9/). ddemu.cpp includes the DirectX
# 6 headers, as d3d.ren's files; d9_device.cpp only the DirectX 9 headers
# (the two sets have the same names). d3d9.ren loads d3d9.dll when it
# runs: it imports neither ddraw.dll nor d3d9.dll.
D3D9_DIR := src/engine/d3d9
D3D9_CL := /nologo /MT /W3 /O1 /D WIN32 /D NDEBUG /D _WINDOWS /D LITHTECH_D3D9
ENV_d3d9dx := WINEPREFIX=$(PFX) ICLCFG='$(call ws,$(ROOT)/build/icl24.cfg)' WINEPATH='$(call ws,$(ICL24))\BIN;$(call ws,$(VC5))\BIN' \
    INCLUDE='$(call ws,$(TC)/dxsdk-9.0)\Include;$(call ws,$(ICL24))\INCLUDE;$(call ws,$(VC5))\INCLUDE'
D3D9_MK_OK := $(shell python3 build/mkd3d9.py $(DEPDIR)/Shogo.mk $(DEPDIR)/d3d9.mk && echo ok)
ifneq ($(D3D9_MK_OK),ok)
$(error build/mkd3d9.py failed)
endif
include $(DEPDIR)/d3d9.mk
$(eval $(call compile,$(D3D9_DIR)/Release/d3d_modern.obj,src/engine/d3d,d3d_modern.cpp,$(ENV_d3d),$(CL_d3d),$(D3D9_CL) /Fo..\d3d9\Release\d3d_modern.obj /c,wine-drives))
$(eval $(call compile,$(D3D9_DIR)/Release/ddemu.obj,$(D3D9_DIR),ddemu.cpp,$(ENV_d3d),$(CL_d3d),$(D3D9_CL) /FoRelease\ddemu.obj /c,wine-drives))
$(eval $(call compile,$(D3D9_DIR)/Release/d9_device.obj,$(D3D9_DIR),d9_device.cpp,$(ENV_d3d9dx),$(CL_d3d),$(D3D9_CL) /FoRelease\d9_device.obj /c,wine-drives))
$(eval $(call rcfile,$(D3D9_DIR)/Release/d3d9.res,$(D3D9_DIR),d3d9.rc,$(D3D9_DIR)/d3d9.rc,/l 0x409 /d NDEBUG /foRelease\d3d9.res))
D3D9_INPUTS := $(P_d3d9_TWINS) $(addprefix $(D3D9_DIR)/Release/,d3d_modern.obj ddemu.obj d9_device.obj d3d9.res)
D3D9_LINK := dxguid.lib winmm.lib kernel32.lib user32.lib gdi32.lib ..\lib\StdLith\Release\StdLith.lib /nologo /subsystem:windows /dll /machine:I386 /out:Release/d3d9.ren /def:.\d3d9.def
$(eval $(call binary,$(D3D9_DIR)/Release/d3d9.ren,$(D3D9_DIR),$(D3D9_LINK),$(D3D9_INPUTS) $(D3D9_DIR)/d3d9.def,$(patsubst $(D3D9_DIR)/%,%,$(D3D9_INPUTS)),,$(ENV_d3d),$(LINK)))
$(D3D9_DIR)/Release/d3d9.ren: src/engine/lib/StdLith/Release/StdLith.lib
d3d: $(D3D9_DIR)/Release/d3d9.ren
endif

.PHONY: all game
all: game
game: $(WANTED)

# The launcher's inputs that are not in git (above)
$(eval $(call tool,out/build/launcher/miles/mss32imp.lib,$(LAUNCHER_DIR)/libs/mss32nm.c build/splitimplib.py | wine-drives,\
    mkdir -p $(LAUNCHER_LIB)/dll && cd $(LAUNCHER_LIB)/dll && rm -f mss32.obj mss32.dll mss32.exp mss32.lib && \
    $(ENV_MILES) $(WINE) $(VC5RTM)/BIN/cl.exe /nologo /c /Fomss32.obj '$(call ws,$(LAUNCHER_DIR))\libs\mss32nm.c' >/dev/null && \
    $(ENV_MILES) $(LINK_LOCK) $(WINE) $(VC5RTM)/BIN/link.exe /nologo /dll /noentry /nodefaultlib /machine:i386 /out:mss32.dll mss32.obj >/dev/null && \
    python3 $(ROOT)/build/splitimplib.py mss32.lib ../mss32imp.lib ../mss32.lib >/dev/null))
# Client.exe's and server.dll's Miles import libraries (below; not the
# launcher's): mss32.lib (LIB /DEF: the import descriptor), mss32dec.lib
# (ext/tools/mkimplib.py: the decorated names, _AIL_startup@0 and so on)
# and mss32old.lib.
MSS32_DECORATED := $(shell sed -n "s/^ *\(AIL_[A-Za-z0-9_]*@[0-9]*\) *$$/_\1/p" $(LAUNCHER_DIR)/libs/mss32.def)
$(eval $(call tool,out/build/launcher/mss32.lib,$(LAUNCHER_DIR)/libs/mss32.def | wine-drives,\
    cd $(LAUNCHER_DIR) && $(call vc_env,$(VC5)) $(WINE) $(LIBEXE) /nologo /machine:i386 '/def:libs\mss32.def' \
    '/out:$(call ws,$(ROOT)/out/build/launcher)\mss32.lib' >/dev/null))
$(eval $(call tool,out/build/launcher/mss32dec.lib,$(LAUNCHER_DIR)/libs/mss32.def,\
    python3 ext/tools/mkimplib.py --keep-decoration out/build/launcher/mss32dec.lib mss32.dll $(MSS32_DECORATED) >/dev/null))
$(eval $(call tool,out/build/engine/mss32old.lib,ext/tools/mkimplib.py,\
    mkdir -p out/build/engine && python3 ext/tools/mkimplib.py --keep-decoration out/build/engine/mss32old.lib mss32.dll _AIL_set_3D_sample_distances@20 >/dev/null))
# ima.dll's import libraries (IMA's imusic25.dll and msynth25.dll): LIB
# /DEF gives the hints that retail has. They are not in git.
IMA_DIR := src/engine/ima
$(foreach l,imusic25 msynth25,$(eval $(call tool,$(IMA_DIR)/libs/$(l).lib,$(IMA_DIR)/libs/$(l).def | wine-drives,\
    cd $(IMA_DIR) && $(ENV_ima) $(WINE) $(LIBEXE) /nologo /machine:i386 '/def:libs\$(l).def' '/out:libs\$(l).lib' >/dev/null)))
$(IMA_DIR)/Release/ima.dll: $(IMA_DIR)/libs/imusic25.lib $(IMA_DIR)/libs/msynth25.lib
$(eval $(call tool,out/build/softsnd/dsoundnm.lib,,\
    python3 ext/tools/mkimplib.py out/build/softsnd/dsoundnm.lib DSOUND.dll _DirectSoundCreate@12 >/dev/null))
src/engine/softsnd/Release/SoftSnd.dll: out/build/softsnd/dsoundnm.lib
src/engine/client/Release/Client.exe: out/build/launcher/mss32dec.lib out/build/engine/mss32old.lib out/build/launcher/mss32.lib
# d3d.dsp names the engine's StdLith.lib on its link line by its path, and
# the workspace gives it no dependency: the link waits for the library
# here, or a build from nothing can link d3d.ren first and fail (LNK1181).
src/engine/d3d/Release/d3d.ren: src/engine/lib/StdLith/Release/StdLith.lib
ifeq ($(LAUNCHER_ART),)
$(error assets/art/launcher/ is empty: the launcher's art is missing (assets/README.md))
endif
# (each file of res/ is a target of its own: the release tree's sync,
# build/env.sh, removes res/, which is not in src/ of the checkout)
LAUNCHER_RES := $(patsubst $(ROOT)/assets/art/launcher/%,src/Shogo/Launcher/res/%,$(LAUNCHER_ART))
$(foreach f,$(LAUNCHER_ART),$(eval $(call tool,$(patsubst $(ROOT)/assets/art/launcher/%,src/Shogo/Launcher/res/%,$(f)),$(f),\
    cp $(f) $(patsubst $(ROOT)/assets/art/launcher/%,src/Shogo/Launcher/res/%,$(f)))))
src/Shogo/Launcher/Release/Shogo.res: $(LAUNCHER_RES)
src/Shogo/Launcher/Release/Shogo.exe: out/build/launcher/miles/mss32imp.lib $(LITHSHARED_LIBS)

# ---------------------------------------------------------------------------
# The rules all compiles and tools share

dups := $(strip $(foreach o,$(sort $(OBJECTS)),$(if $(word 2,$(filter $(o),$(OBJECTS))),$(o))))
ifneq ($(dups),)
$(error two sources compile to one object: $(dups))
endif

# Under Wine, a compile that uses a precompiled header now and then dies
# with C1001 (an internal compiler error) or C1060 ("out of heap space")
# while other compiles run (nolfsrc, avp2src); the same compile run again
# succeeds, and gives the same object. Those two are retried, up to three
# tries in all (said so in the log); any other error fails the build.
$(OBJECTS):
	@echo "   CC   $@"
	@mkdir -p $(@D) && rm -f $@
	@for try in 1 2 3; do \
	  out=$$( { $(cmd_$@); } 2>&1 ); rc=$$?; \
	  if [ $$rc = 0 ] || [ $$try = 3 ] || ! grep -qE 'error C10(01|60)' <<< "$$out"; then printf '%s\n' "$$out"; break; fi; \
	  echo "   CC   $@: $$(grep -oE 'error C10(01|60)' <<< "$$out" | head -1), compiling it again"; rm -f $@; \
	done; exit $$rc
	@test -f $@ || { echo "error: $@ was not built" >&2; exit 1; }
	@printf '%s\n' '$(subst ','\'',$(cmd_$@))' > $@.cmd

$(TOOLS):
	@echo "   GEN  $@"
	@mkdir -p $(@D) && rm -f $@
	@$(cmd_$@)
	@test -f $@ || { echo "error: $@ was not built" >&2; exit 1; }
	@printf '%s\n' '$(subst ','\'',$(cmd_$@))' > $@.cmd

FORCE:

# Header dependencies (ext/tools/mkdeps.py), brought up to date on every run
$(file >$(DEPDIR)/deps.spec,$(subst |, ,$(subst $(space),$(nl),$(DEPSPEC))))
DEPS_OK := $(shell MKDEPS_PROJECT_INCLUDE=src/Shogo/AppHeaders MKDEPS_DRIVES="s=src t=ext/toolchains" \
    python3 ext/tools/mkdeps.py $(DEPDIR)/deps.spec $(DEPDIR)/deps.mk && echo ok)
ifneq ($(DEPS_OK),ok)
$(error ext/tools/mkdeps.py failed)
endif
include $(DEPDIR)/deps.mk

# mkdeps.py looks in one project directory of INCLUDE (AppHeaders). The
# dedicated server also uses src/Shogo/Misc (ENV_CoolServ): without this, a
# change of GameSpyMgr.h left CoolServ.obj with the old size of a class.
$(filter src/Shogo/ShogoServ/%.obj,$(OBJECTS)): $(wildcard $(ROOT)/src/Shogo/Misc/*.h)
