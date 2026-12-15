# tmux-compose: the front door. `make` lists the targets.
#
# The public targets delegate to Nx, which caches them; the native-* targets
# hold the actual build and are what the Nx targets in project.json run.

.DEFAULT_GOAL := help
SHELL := bash
.SHELLFLAGS := -eu -o pipefail -c

NX := npx nx --output-style=static

TARGET := tmux-compose
VERSION := $(shell node -p "require('./package.json').version" 2>/dev/null)

# Pinned so local runs and CI format and lint identically. `make tools`
# installs both into .tools/ from PyPI.
CLANG_FORMAT_VERSION := 23.1.5
CLANG_TIDY_VERSION := 23.1.7
TOOLS_DIR := .tools
CLANG_FORMAT := $(TOOLS_DIR)/bin/clang-format
CLANG_TIDY := $(TOOLS_DIR)/bin/clang-tidy

# ---------------------------------------------------------------- compiler ---

CC ?= cc
WERROR ?= 0
CPPFLAGS := -D_XOPEN_SOURCE=700
CFLAGS := -std=c17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
ifeq ($(WERROR),1)
CFLAGS += -Werror
endif

RELEASE_CFLAGS := -O2
DEBUG_CFLAGS := -O0 -g
TEST_CFLAGS := -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer

SOURCES := $(sort $(wildcard src/*.c))
HEADERS := $(wildcard src/*.h)
LIB_SOURCES := $(filter-out src/main.c,$(SOURCES))
UNIT_TESTS := $(sort $(wildcard tests/unit/test_*.c))
BEHAVIOUR_TESTS := $(sort $(wildcard tests/behaviour/test_*.sh))
FORMAT_FILES := $(SOURCES) $(HEADERS) $(wildcard tests/unit/*.c tests/unit/*.h)

# Each mode builds into its own directory, so flags never mix in one object.
RELEASE_DIR := build/release
DEBUG_DIR := build/debug
TEST_DIR := build/test
BIN := $(RELEASE_DIR)/$(TARGET)

# ------------------------------------------------------------ public targets ---

.PHONY: help
help: ## List the targets
	@grep -hE '^[a-z][a-z-]+:.*## ' $(MAKEFILE_LIST) | awk -F ':.*## ' '{printf "  \033[36m%-28s\033[0m %s\n", $$1, $$2}'

.PHONY: dev-setup
dev-setup: ## Install dependencies and tools, write .env and install git hooks
	npm ci
	$(MAKE) --no-print-directory tools secrets
	git config core.hooksPath .githooks
	@echo "Ready. Check that tmux and docker compose are installed, then run 'make dev'."

.PHONY: dev
dev: ## Build a debug binary and run it with .env loaded: make dev ARGS="up"
	$(MAKE) --no-print-directory native-debug
	set -a; [ -f .env ] && . ./.env; set +a; ./$(DEBUG_DIR)/$(TARGET) $(ARGS)

.PHONY: build
build: ## Build build/release/tmux-compose
	$(NX) run $(TARGET):build

.PHONY: test
test: ## Run the unit and behaviour tests
	$(NX) run $(TARGET):test

.PHONY: lint
lint: ## Check formatting and run clang-tidy
	$(NX) run $(TARGET):lint

.PHONY: format
format: $(CLANG_FORMAT) ## Format all C sources in place
	$(CLANG_FORMAT) -i $(FORMAT_FILES)

.PHONY: clean
clean: ## Remove build output and the Nx cache
	rm -rf build
	$(NX) reset >/dev/null 2>&1 || true

.PHONY: secrets
secrets: ## Write .env from .env.example, leaving an existing .env alone
	@if [ -f .env ]; then echo ".env exists, leaving it alone"; else cp .env.example .env && echo "wrote .env"; fi

# Run by CI on each platform after a release: builds the binary, packs it with
# its checksum and uploads both to the GitHub release v$(VERSION).
.PHONY: release
release: ## Build and upload the release archive for RELEASE_TARGET
	@[ -n "$(RELEASE_TARGET)" ] || { echo "Set RELEASE_TARGET, e.g. linux-x86_64" >&2; exit 1; }
	$(MAKE) --no-print-directory native-build WERROR=1
	$(eval DIST := build/dist/$(TARGET)-$(VERSION)-$(RELEASE_TARGET))
	rm -rf $(DIST) $(DIST).tar.gz && mkdir -p $(DIST)
	cp $(BIN) README.md LICENSE $(DIST)/
	tar -C build/dist -czf $(DIST).tar.gz $(notdir $(DIST))
	cd build/dist && shasum -a 256 $(notdir $(DIST)).tar.gz > $(notdir $(DIST)).tar.gz.sha256
	gh release upload v$(VERSION) $(DIST).tar.gz $(DIST).tar.gz.sha256 --clobber

.PHONY: print-clang-format-version
print-clang-format-version: ## Print the pinned clang-format version
	@echo $(CLANG_FORMAT_VERSION)

.PHONY: print-clang-tidy-version
print-clang-tidy-version: ## Print the pinned clang-tidy version
	@echo $(CLANG_TIDY_VERSION)

.PHONY: tools
tools: $(CLANG_FORMAT) $(CLANG_TIDY) ## Install the pinned clang-format and clang-tidy into .tools/

$(TOOLS_DIR)/bin/pip:
	python3 -m venv $(TOOLS_DIR)

$(CLANG_FORMAT): $(TOOLS_DIR)/bin/pip Makefile
	$(TOOLS_DIR)/bin/pip install --quiet --disable-pip-version-check clang-format==$(CLANG_FORMAT_VERSION)
	@touch $@

$(CLANG_TIDY): $(TOOLS_DIR)/bin/pip Makefile
	$(TOOLS_DIR)/bin/pip install --quiet --disable-pip-version-check clang-tidy==$(CLANG_TIDY_VERSION)
	@touch $@

# ------------------------------------------------------------ native targets ---

.PHONY: native-build native-debug native-test native-lint
native-build: $(BIN)
native-debug: $(DEBUG_DIR)/$(TARGET)

native-test: $(TEST_DIR)/$(TARGET) $(patsubst tests/unit/%.c,$(TEST_DIR)/unit/%,$(UNIT_TESTS))
	@failed=0; \
	for t in $(patsubst tests/unit/%.c,$(TEST_DIR)/unit/%,$(UNIT_TESTS)); do $$t || failed=1; done; \
	for t in $(BEHAVIOUR_TESTS); do TMUX_COMPOSE_BIN=$(TEST_DIR)/$(TARGET) bash $$t || failed=1; done; \
	exit $$failed

native-lint: $(CLANG_FORMAT) $(CLANG_TIDY)
	$(CLANG_FORMAT) --dry-run --Werror $(FORMAT_FILES)
	$(CLANG_TIDY) --quiet $(SOURCES) -- $(CPPFLAGS) $(CFLAGS)

# One rule per mode: $(1) is the build directory, $(2) the extra flags.
define mode_rules
$(1)/%.o: src/%.c $(HEADERS)
	@mkdir -p $$(@D)
	$$(CC) $$(CPPFLAGS) $$(CFLAGS) $(2) -c $$< -o $$@

$(1)/$(TARGET): $(patsubst src/%.c,$(1)/%.o,$(SOURCES))
	$$(CC) $$(CFLAGS) $(2) -o $$@ $$^
endef
$(eval $(call mode_rules,$(RELEASE_DIR),$(RELEASE_CFLAGS)))
$(eval $(call mode_rules,$(DEBUG_DIR),$(DEBUG_CFLAGS)))
$(eval $(call mode_rules,$(TEST_DIR),$(TEST_CFLAGS)))

$(TEST_DIR)/unit/%: tests/unit/%.c tests/unit/test.h $(patsubst src/%.c,$(TEST_DIR)/%.o,$(LIB_SOURCES))
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(TEST_CFLAGS) -Isrc -o $@ $(filter %.c %.o,$^)
