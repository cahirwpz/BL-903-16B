# Sets up the environment: the venv and the XuanTie C-SKY toolchain.
# activate runs it from the repo root:
#
#   make -s -j"$(nproc)" -f setup/Makefile
#
# The tools go to .venv; its own state (key files, downloaded archives, logs)
# goes to setup/build. build/ is left to firmware builds.
#
# Targets depend on key files in setup/build/keys/, not on sources; see
# setup/keys.sh. So a set-up checkout costs one call of keys.sh, and a CI
# cache restore builds nothing.

.DELETE_ON_ERROR:

REMOVE = if [ -e $(1) ]; then printf '  %-14s %s\n' '[rm]' '$(1)'; rm -rf $(1); fi

BIN := .venv/bin
KEYS := setup/build/keys

# Not for clean, which would otherwise leave fresh keys behind.
ifneq ($(MAKECMDGOALS),clean)
$(shell setup/keys.sh)
endif

.PHONY: all clean debugserver

all: setup/build/packages.ok .venv/.installed .venv/bin/bl903 .venv/csky-elfabiv2/bin/csky-elfabiv2-gcc third_party/hoco-public/sdk/include/hoco.h

# Removes the tools and this file's state; the next activate starts afresh.
# The pre-commit hook stays, and fails until then.
clean:
	$(call REMOVE,.venv)
	$(call REMOVE,setup/build)

# CI runs the hooks directly; a git hook there would be pointless.
ifneq ($(GITHUB_ACTIONS),true)
all: hooks
.PHONY: hooks
hooks: | .venv/.installed setup/build/packages.ok
	@[ -e "$$(git rev-parse --git-path hooks/pre-commit)" ] || \
	$(BIN)/pre-commit install
	@[ -e "$$(git rev-parse --git-path hooks/pre-push)" ] || \
	git lfs install --local
endif

# Checked once per check-packages.sh change; CI caches the mark.
setup/build/packages.ok: setup/check-packages.sh
	@setup/check-packages.sh
	@touch $@

.venv/.installed: $(KEYS)/venv | setup/build/packages.ok
	@python3 -m venv .venv
	@$(BIN)/python3 -m pip -q install -U -r requirements.txt
	@touch $@

# Each tool has its install script in setup/install, and its key holds the
# script's hash. A target is a file that the script writes last.
.venv/csky-elfabiv2/bin/csky-elfabiv2-gcc: $(KEYS)/csky-toolchain | .venv/.installed setup/build/packages.ok
	@setup/install/csky-toolchain.sh

# The GDB server for a CK-Link probe; see docs/probe.md. Not in all: it is
# closed source, and only on-target debugging needs it.
debugserver: .venv/debugserver/csky-debugserver
	@ln -sfn ../debugserver/csky-debugserver $(BIN)/csky-debugserver

.venv/debugserver/csky-debugserver: $(KEYS)/debugserver | .venv/.installed setup/build/packages.ok
	@setup/install/debugserver.sh

# Relocatable launcher for tools/bl903.py on PATH via .venv/bin.
.venv/bin/bl903: | .venv/.installed
	@printf '%s\n' '#!/bin/sh' \
	  'dir=$$(CDPATH="" cd -- "$$(dirname -- "$$0")" && pwd)' \
	  'exec "$${dir}/python3" "$${dir}/../../tools/bl903.py" "$$@"' > $@
	@chmod +x $@

# Populate the pinned submodule on plain git clones.
third_party/hoco-public/sdk/include/hoco.h: | setup/build/packages.ok
	@git submodule update --init third_party/hoco-public
