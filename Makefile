# Shogo: Mobile Armor Division, built from source.
#
#   make          the game in out/shogo-legacy-release/: the retail game's
#                 data, and every binary that has source compiled here
#                 (build/all.sh)
#   make debug    the same game with symbols and SHOGOSRC_DEBUG /
#                 LITHTECH_DEBUG, in out/shogo-legacy-debug/
#   make modern   the game with SHOGOSRC_MODERN / LITHTECH_MODERN, in
#                 out/shogo-modern-release/ (also make modern-debug,
#                 out/shogo-modern-debug/; build/variant.sh)
#   make retail   install the retail game from your disc image and the 2.2
#                 patch (once), and check it
#   make ci       what CI runs: the build without the retail game
#                 (NODISCS=1), then make progress-ci
#   make help     everything else
#
# Needs only docker on the host, the submodules (`git submodule update
# --init`): ext/toolchains/, the compilers (ext/toolchains/README.md);
# ext/tools/, the reconstruction tools; for the modern build only,
# ext/openmiles/ (OpenMiles) and ext/ffmpeg/ (FFmpeg), its open middleware
# (build/ext.sh) -- and your own image of the disc and
# the 2.2 patch, in isos/ (or SHOGOSRC_ISOS=<dir>), from which `make retail`
# installs the retail game (build/discs.py). Every step runs in a throwaway
# container of the image docker/Dockerfile describes, with this checkout
# mounted at /repo, as you.

IMAGE     ?= shogosrc-build
CONTAINER ?= shogosrc-build

# Your disc image and the patch, if they are not in isos/:
# SHOGOSRC_ISOS=<directory> (mounted read-only). SHOGOSRC_IMAGE_CHECK=0
# accepts files that are not in isos/SHA256SUMS (every installed file is
# still checked).
# NODISCS=1: build without the retail game, any variant (`make ci`;
# build/all.sh): into out/<name>-nodiscs/, which does not play, and
# out/<name>-public.tar.gz, which installs from your disc image.
SHOGOSRC_ISOS ?=
NODISCS ?=
ISO_MOUNT := $(if $(SHOGOSRC_ISOS),-v $(abspath $(SHOGOSRC_ISOS)):/isos:ro -e SHOGOSRC_ISOS=/isos)

DOCKER_RUN = docker run --rm --init --name $(CONTAINER) \
	-u $(shell id -u):$(shell id -g) -e HOME=/tmp/home \
	$(if $(SHOGOSRC_IMAGE_CHECK),-e SHOGOSRC_IMAGE_CHECK=$(SHOGOSRC_IMAGE_CHECK)) \
	$(if $(SHOGOSRC_SKIP_RETAIL_CHECK),-e SHOGOSRC_SKIP_RETAIL_CHECK=$(SHOGOSRC_SKIP_RETAIL_CHECK)) \
	$(if $(SHOGOSRC_ARCHIVES),-e SHOGOSRC_ARCHIVES="$(SHOGOSRC_ARCHIVES)") \
	$(if $(filter 1,$(NODISCS)),-e SHOGOSRC_NODISCS=1) \
	-v $(CURDIR):/repo -w /repo $(ISO_MOUNT) $(IMAGE)

.PHONY: all game debug modern modern-debug test test-renderers mptest compile image retail retail-list retail-ranges reference \
	progress progress-update progress-ci ci art art-check package \
	check-tools check-toolchain check-ext shell clean distclean help

all: game

help:
	@echo "make            the game in out/shogo-legacy-release/ (build/all.sh): the"
	@echo "                retail game's data, our game DLLs (in ShogoL.rez) and"
	@echo "                dedicated server; the engine and launcher are still the"
	@echo "                retail ones (INTERIM)"
	@echo "make compile    only compile and link the game DLLs, their resources and"
	@echo "                the dedicated server from src/ (build/compile.sh; outputs"
	@echo "                where the project files put them: src/Shogo/Shogo/, ...)"
	@echo "                TARGETS=\"<project or output>...\" builds only those"
	@echo "make test       play the game directory under Xvfb (build/playtest.sh):"
	@echo "                the menus, then the first level -- move, fire, quick save,"
	@echo "                quick load; results and screenshots in out/play/"
	@echo "                (TEST_GAME=out/shogo-modern-release for a variant's)"
	@echo "make mptest     the multiplayer test of a modern game directory (build/mptest.sh):"
	@echo "                a local master server, the dedicated server and a client"
	@echo "                that joins it, with no network (MPTEST_GAME=<dir>)"
	@echo "make debug      the game with symbols and SHOGOSRC_DEBUG / LITHTECH_DEBUG,"
	@echo "                in out/shogo-legacy-debug/"
	@echo "make modern     the game with SHOGOSRC_MODERN / LITHTECH_MODERN, in"
	@echo "                out/shogo-modern-release/"
	@echo "make modern-debug  both, in out/shogo-modern-debug/"
	@echo "                (none of these is ever scored; build/variant.sh)"
	@echo "make retail     install the retail game, Shogo (Europe, or USA) with the 2.2 patch,"
	@echo "                from your disc image and the patch in isos/ into"
	@echo "                out/retail/shogo-eu-2.2/ (once), and check it against"
	@echo "                build/retail-files.txt"
	@echo "make retail-list  write build/retail-files.txt again from the two disc images"
	@echo "                (Europe and USA) and the patch (build/discs.py scan; only"
	@echo "                when what the install takes changes)"
	@echo "make retail-ranges  write build/retail-ranges.txt from the retail game: the"
	@echo "                zeroed game DLLs in the disc's archives (for the install scripts)"
	@echo "make art        write the retail art the launcher is compiled with into"
	@echo "                assets/art/ again, from the retail Shogo.exe"
	@echo "make art-check  check that assets/art/ is the retail art, and assets/update/"
	@echo "                the 2.2 patch's files (every build with the retail game also"
	@echo "                does this)"
	@echo "make package    the archives of a game directory again (build/package.sh):"
	@echo "                PACKAGE_GAME=<dir> (default out/shogo-modern-release)"
	@echo "make reference  copy the retail binaries (the game DLLs out of SHOGOP3.REZ)"
	@echo "                and their function tables into out/reference/"
	@echo "make progress   score the build against the retail binaries; fails if a"
	@echo "                function recorded in progress/identical.txt stops matching"
	@echo "make progress-update  record the score in progress/ (the table in"
	@echo "                progress/README.md), and the hashes make progress-ci checks"
	@echo "                against in progress/hashes/"
	@echo "make progress-ci  the check without the retail game: the build against"
	@echo "                progress/hashes/ (finds no new matches)"
	@echo "make ci         what CI runs: make NODISCS=1 (the legacy release build without"
	@echo "                the retail game), then make progress-ci"
	@echo "make check-toolchain  check that ext/toolchains/ has the compilers the build uses"
	@echo "make check-ext  check that ext/openmiles/ and ext/ffmpeg/ (the modern build's"
	@echo "                open middleware, build/ext.sh) are there"
	@echo "make shell      a shell in the build container"
	@echo "make image      (re)build the docker image $(IMAGE)"
	@echo "make clean      remove out/ (and with it the installed retail game)"
	@echo "make distclean  clean, and remove the docker image too"
	@echo
	@echo "Variables: SHOGOSRC_ISOS=<dir> (your disc image and the patch, if not in isos/)"
	@echo "           NODISCS=1 (without them: out/<name>-nodiscs/, which does not play,"
	@echo "           and out/<name>-public.tar.gz)"
	@echo "           SHOGOSRC_ARCHIVES=\"private public\" (the archives build/package.sh writes)"
	@echo "           SHOGOSRC_IMAGE_CHECK=0 (accept files not in isos/SHA256SUMS)"
	@echo "           SHOGOSRC_SKIP_RETAIL_CHECK=1 (do not check the installed game again)"
	@echo "           COMPLETE=1, COVERED=1, ACCEPT_LOSSES=1 (make progress; progress/README.md)"
	@echo "           IMAGE_BUILD=0 (use the docker image as it is)"

# The compilers the build uses (progress/COMPILERS.md, build/build.mk): the
# hybrid of VC6 RTM's driver and back end with VC5's C++ front end (the game
# DLLs, the engine's Client.exe and server.dll), Visual C++ 5.0 SP3 with its
# linker, librarian, MFC and msvcrt.dll (every link; the dedicated server,
# the launcher and most of the engine), VC5 RTM (the Miles import library),
# Visual C++ 4.2 with its MFC (RegMgr32), Intel C/C++ 2.4 (d3d.ren) and 3.0
# (soft.ren), the DirectX 6.0 SDK, and VC6 SP6's resource compiler.
TOOLCHAIN_FILES = ext/toolchains/msvc-6.00-8168-c1xx7307/BIN/cl.exe ext/toolchains/msvc-6.00-8168-c1xx7307/BIN/c1xx.dll \
	ext/toolchains/msvc-5.00-7303/BIN/cl.exe ext/toolchains/msvc-5.00-7303/BIN/link.exe \
	ext/toolchains/msvc-5.00-7303/BIN/lib.exe ext/toolchains/msvc-5.00-7303/BIN/msvcrt.dll \
	ext/toolchains/msvc-5.00-7303/MFC/LIB/nafxcw.lib ext/toolchains/msvc-5.00-7022/BIN/cl.exe \
	ext/toolchains/msvc-4.20-6166/BIN/cl.exe ext/toolchains/msvc-4.20-6166/MFC/LIB/nafxcw.lib \
	ext/toolchains/icl-2.4/BIN/icl.exe ext/toolchains/icl-2.4/BIN/mcpcom.exe \
	ext/toolchains/icl-3.0/BIN/icl.exe ext/toolchains/icl-3.0/BIN/mcpcom.exe \
	ext/toolchains/dxsdk-6.0/include/dplobby.h ext/toolchains/msvc-6.00-9782/Common/MSDev98/Bin/RC.EXE

# IMAGE_BUILD=0: use $(IMAGE) as it is.
IMAGE_BUILD ?= 1
image:
ifeq ($(IMAGE_BUILD),0)
	@docker image inspect $(IMAGE) >/dev/null 2>&1 || \
	  { echo "error: IMAGE_BUILD=0, but there is no docker image $(IMAGE)" >&2; exit 1; }
else
	@docker build -q -t $(IMAGE) docker/ >/dev/null || \
	  { echo "error: could not build the docker image (docker/Dockerfile)" >&2; exit 1; }
endif
	@echo "== docker image $(IMAGE) ready"

# The retail game the build takes its data from (build/retail.sh): installed
# from your disc image and the 2.2 patch (isos/, or SHOGOSRC_ISOS) by
# build/discs.py the first time, checked against build/retail-files.txt
# every time.
# The build (build/compile.sh, build/build.mk). TARGETS: build/build.mk's
# targets (a project by its workspace name, or an output); all by default.
TARGETS ?=
game: check-tools check-toolchain retail
	$(DOCKER_RUN) bash build/all.sh

# The variants (build/variant.sh): the same source with SHOGOSRC_DEBUG /
# LITHTECH_DEBUG, SHOGOSRC_MODERN / LITHTECH_MODERN or both, each built in
# out/build-<variant>/ into its own game directory. Never scored.
debug: check-tools check-toolchain retail
	$(DOCKER_RUN) bash build/variant.sh $@

# the modern build also builds OpenMiles and its Smacker player from ext/
# (build/ext.sh)
modern modern-debug: check-tools check-toolchain check-ext retail
	$(DOCKER_RUN) bash build/variant.sh $@

# The runtime test (build/playtest.sh) of the game directory `make` made.
# TEST_GAME=<dir> tests another (e.g. out/shogo-modern-release, which the
# test starts through its Shogo.exe). GAME=<dir> is the older name.
TEST_GAME ?= $(or $(GAME),out/shogo-legacy-release)
TEST_TAG := $(if $(filter out/shogo-legacy-release,$(TEST_GAME)),,-$(notdir $(TEST_GAME)))
test: image
	@[ -f $(TEST_GAME)/Client.exe ] || { echo "error: no $(TEST_GAME)/ -- build it first (make, or make debug/modern/modern-debug)" >&2; exit 1; }
	$(DOCKER_RUN) bash -c 'PLAYTEST_SCRIPT=build/playtest-menu.txt PLAYTEST_NAME=menu$(TEST_TAG) bash build/playtest.sh $(TEST_GAME) - && \
	  PLAYTEST_SCRIPT=build/playtest-level.txt PLAYTEST_NAME=level$(TEST_TAG) bash build/playtest.sh $(TEST_GAME)'

# The renderer regression set of the modern build (build/test-renderers.sh,
# docs/MODERN.md M-21): menu, movie and four levels with d3d9.ren and
# d3d6.ren at 640x480, 1280x720 and 3840x2160; out/play/renderers/.
test-renderers: image
	@[ -f $(TEST_GAME)/d3d9.ren ] || { echo "error: no $(TEST_GAME)/d3d9.ren -- make modern first, and TEST_GAME=out/shogo-modern-release" >&2; exit 1; }
	$(DOCKER_RUN) bash build/test-renderers.sh $(TEST_GAME)

# The multiplayer test of the modern build (build/mptest.sh, docs/MODERN.md
# M-18): a local master server, the dedicated server and a client that joins
# it. The container has no network (--network none): nothing goes to the
# Internet. MPTEST_GAME=<dir> (default out/shogo-modern-release).
MPTEST_GAME ?= out/shogo-modern-release
mptest: image
	@[ -f $(MPTEST_GAME)/ShogoSrv.exe ] || { echo "error: no $(MPTEST_GAME)/ -- build it first (make modern)" >&2; exit 1; }
	$(subst docker run ,docker run --network none ,$(DOCKER_RUN)) bash build/mptest.sh $(MPTEST_GAME)

compile: check-tools check-toolchain image
	$(DOCKER_RUN) bash build/compile.sh $(TARGETS)

# Nothing with NODISCS=1.
retail: image
ifeq ($(NODISCS),1)
	@echo "== NODISCS=1: no retail game (the build has no game data; its art is assets/art/)"
else
	@$(DOCKER_RUN) bash -c 'source build/retail.sh && retail_install && retail_verify'
endif

retail-list: image
	$(DOCKER_RUN) python3 build/discs.py scan

# build/retail-ranges.txt, written again from the retail game
# (build/discs.py ranges): only needed when what the build zeroes in the
# disc's archives changes; every build with the retail game checks the list
retail-ranges: check-tools retail
	$(DOCKER_RUN) bash -c 'source build/retail.sh && python3 build/discs.py ranges write "$$(retail_root)"'

# The retail art the launcher is compiled with, committed in assets/art/:
# written again from the retail Shogo.exe's resources, or checked against
# them (build/art.py; every build with the retail game checks it).
# art-check also checks assets/update/, the 2.2 patch's files, against the
# retail patch (build/assets.py; build/all.sh does too).
art: check-tools retail
	$(DOCKER_RUN) bash -c 'source build/retail.sh && python3 build/art.py write "$$(retail_root)"'

art-check: check-tools retail
	$(DOCKER_RUN) bash -c 'source build/retail.sh && python3 build/art.py check "$$(retail_root)" && python3 build/assets.py check "$$(retail_root)"'

# The archives of a game directory that a build made (build/package.sh),
# again: PACKAGE_GAME=<dir>
PACKAGE_GAME ?= out/shogo-modern-release
package: image
	$(DOCKER_RUN) bash build/package.sh $(PACKAGE_GAME)

reference: check-tools retail
	$(DOCKER_RUN) bash build/reference.sh

# what ext/tools/evidence.py cannot ask git for in the container (the build
# image has no git)
EVIDENCE_ENV = EVIDENCE_REVISION=$(shell git rev-parse HEAD 2>/dev/null) \
	EVIDENCE_MODIFIED=$(shell git status --porcelain --untracked-files=no 2>/dev/null | wc -l) \
	EVIDENCE_SUBMODULES="$(shell git submodule status 2>/dev/null | sed 's/^ *//' | tr '\n' ';')"

# The scoreboard (build/progress.sh, progress/README.md). COMPLETE=1,
# COVERED=1: the stricter checks; ACCEPT_LOSSES=1: record a run that lost
# functions.
progress: check-tools retail
	$(DOCKER_RUN) env COMPLETE=$(COMPLETE) COVERED=$(COVERED) $(EVIDENCE_ENV) bash build/progress.sh check

progress-update: check-tools retail
	$(DOCKER_RUN) env ACCEPT_LOSSES=$(ACCEPT_LOSSES) $(EVIDENCE_ENV) bash build/progress.sh update

progress-ci: check-tools image
	$(DOCKER_RUN) bash build/progress.sh ci

# What CI runs for the legacy release build (.github/workflows/ci.yml): the
# build without the retail game, then the check without it
ci:
	$(MAKE) --no-print-directory NODISCS=1 game
	$(MAKE) --no-print-directory progress-ci

check-tools:
	@[ -f ext/tools/progress.py ] || { echo "error: ext/tools/ is empty -- run git submodule update --init" >&2; exit 1; }

check-ext:
	@for d in ext/openmiles ext/ffmpeg; do \
	  [ -f $$d/LICENSE ] || [ -f $$d/LICENSE.md ] || { echo "error: $$d is empty -- the modern build's middleware is the ext/ submodules: run git submodule update --init" >&2; exit 1; }; \
	done

check-toolchain:
	@for f in $(TOOLCHAIN_FILES); do \
	  [ -f "$$f" ] || { echo "error: $$f is missing -- the compilers are the ext/toolchains/ submodule: run git submodule update --init (see ext/toolchains/README.md)" >&2; exit 1; }; \
	done

shell: image
	docker run --rm -it --init -u $(shell id -u):$(shell id -g) -e HOME=/tmp/home \
	  -v $(CURDIR):/repo -w /repo $(ISO_MOUNT) $(IMAGE) bash

clean:
	rm -rf out/

distclean: clean
	-docker rmi $(IMAGE)
