# Shogo: Mobile Armor Division, built from source.
#
#   make          compile and link what has source (build/compile.sh)
#   make retail   install the retail game from your disc image and the 2.2
#                 patch (once), and check it
#   make help     everything else
#
# Needs only docker on the host, the submodules (`git submodule update
# --init`): ext/toolchains/, the compilers (ext/toolchains/README.md);
# ext/tools/, the reconstruction tools -- and your own image of the disc and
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
SHOGOSRC_ISOS ?=
ISO_MOUNT := $(if $(SHOGOSRC_ISOS),-v $(abspath $(SHOGOSRC_ISOS)):/isos:ro -e SHOGOSRC_ISOS=/isos)

DOCKER_RUN = docker run --rm --init --name $(CONTAINER) \
	-u $(shell id -u):$(shell id -g) -e HOME=/tmp/home \
	$(if $(SHOGOSRC_IMAGE_CHECK),-e SHOGOSRC_IMAGE_CHECK=$(SHOGOSRC_IMAGE_CHECK)) \
	$(if $(SHOGOSRC_SKIP_RETAIL_CHECK),-e SHOGOSRC_SKIP_RETAIL_CHECK=$(SHOGOSRC_SKIP_RETAIL_CHECK)) \
	-v $(CURDIR):/repo -w /repo $(ISO_MOUNT) $(IMAGE)

.PHONY: all compile image retail retail-list reference progress progress-update progress-ci \
	check-tools shell clean distclean help

all: compile

help:
	@echo "make            compile and link the game DLLs, their resources and the"
	@echo "                dedicated server from src/ (build/compile.sh; outputs where"
	@echo "                the release's project files put them: src/Shogo/Shogo/, ...)"
	@echo "                TARGETS=\"<project or output>...\" builds only those"
	@echo "make retail     install the retail game, Shogo (Europe) with the 2.2 patch,"
	@echo "                from your disc image and the patch in isos/ into"
	@echo "                out/retail/shogo-eu-2.2/ (once), and check it against"
	@echo "                build/retail-files.txt"
	@echo "make retail-list  write build/retail-files.txt again from the disc image and"
	@echo "                the patch (build/discs.py scan; only when what the install"
	@echo "                takes changes)"
	@echo "make reference  copy the retail binaries (the game DLLs out of SHOGOP3.REZ)"
	@echo "                and their function tables into out/reference/"
	@echo "make progress   score the build against the retail binaries; fails if a"
	@echo "                function recorded in progress/identical.txt stops matching"
	@echo "make progress-update  record the score in progress/ and README.md"
	@echo "make progress-ci  the check without the retail game: the build against"
	@echo "                progress/hashes/ (finds no new matches)"
	@echo "make shell      a shell in the build container"
	@echo "make image      (re)build the docker image $(IMAGE)"
	@echo "make clean      remove out/ (and with it the installed retail game)"
	@echo "make distclean  clean, and remove the docker image too"
	@echo
	@echo "Variables: SHOGOSRC_ISOS=<dir> (your disc image and the patch, if not in isos/)"
	@echo "           SHOGOSRC_IMAGE_CHECK=0 (accept files not in isos/SHA256SUMS)"
	@echo "           SHOGOSRC_SKIP_RETAIL_CHECK=1 (do not check the installed game again)"
	@echo "           IMAGE_BUILD=0 (use the docker image as it is, as CI does)"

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
compile: check-tools image
	$(DOCKER_RUN) bash build/compile.sh $(TARGETS)

retail: image
	@$(DOCKER_RUN) bash -c 'source build/retail.sh && retail_install && retail_verify'

retail-list: image
	$(DOCKER_RUN) python3 build/discs.py scan

reference: check-tools retail
	$(DOCKER_RUN) bash build/reference.sh

# The scoreboard (build/progress.sh, progress/README.md). COMPLETE=1,
# COVERED=1: the stricter checks; ACCEPT_LOSSES=1: record a run that lost
# functions.
progress: check-tools retail
	$(DOCKER_RUN) bash -c '$(if $(COMPLETE),COMPLETE=1) $(if $(COVERED),COVERED=1) bash build/progress.sh check'

progress-update: check-tools retail
	$(DOCKER_RUN) bash -c '$(if $(ACCEPT_LOSSES),ACCEPT_LOSSES=1) bash build/progress.sh update'

progress-ci: check-tools image
	$(DOCKER_RUN) bash build/progress.sh ci

check-tools:
	@[ -f ext/tools/progress.py ] || { echo "error: ext/tools/ is empty -- run git submodule update --init" >&2; exit 1; }

shell: image
	docker run --rm -it --init -u $(shell id -u):$(shell id -g) -e HOME=/tmp/home \
	  -v $(CURDIR):/repo -w /repo $(ISO_MOUNT) $(IMAGE) bash

clean:
	rm -rf out/

distclean: clean
	-docker rmi $(IMAGE)
