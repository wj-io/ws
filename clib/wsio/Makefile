CC ?= cc
AR ?= ar
.DEFAULT_GOAL := all
# These are native-host builds. Output directories are not target selectors.
ifneq ($(origin TARGET_OS),undefined)
$(error TARGET_OS is unsupported: wsio builds for the native host only)
endif
ifneq ($(origin TARGET_ARCH),undefined)
$(error TARGET_ARCH is unsupported: wsio builds for the native host only)
endif
override WSIO_HOST_SYSTEM := $(shell uname -s)
override WSIO_HOST_MACHINE := $(shell uname -m | tr '[:upper:]' '[:lower:]')
ifeq ($(WSIO_HOST_SYSTEM),Darwin)
override WSIO_OS := macos
else ifeq ($(WSIO_HOST_SYSTEM),Linux)
override WSIO_OS := linux
else
$(error wsio currently supports native macOS/kqueue and Linux/epoll builds)
endif
override WSIO_ARCH := $(WSIO_HOST_MACHINE)
ifneq ($(filter arm64 aarch64,$(WSIO_HOST_MACHINE)),)
override WSIO_ARCH := arm64
else ifneq ($(filter x86_64 amd64,$(WSIO_HOST_MACHINE)),)
override WSIO_ARCH := x86_64
endif
override WSIO_PLATFORM := $(WSIO_OS)-$(WSIO_ARCH)
override WSIO_BUILD_EXPLICIT := $(if $(filter undefined,$(origin BUILD)),0,1)
override WSIO_SOURCE_ROOT := $(realpath $(dir $(lastword $(MAKEFILE_LIST))))
override WSIO_CLEAN_ONLY := $(if $(MAKECMDGOALS),$(if $(filter-out clean clean-current clean-all,$(MAKECMDGOALS)),,1),)
BUILD ?= build/$(WSIO_PLATFORM)
ifeq ($(strip $(BUILD)),)
$(error BUILD must not be empty)
endif
PREFIX ?= /usr/local
WS_SDK_INCLUDE ?= ../../src
CPPFLAGS ?=
CFLAGS ?= -O2 -g
LDFLAGS ?=
WARN = -Wall -Wextra -Wpedantic -Werror
COMMON = -std=c17 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700
INCLUDES = -Iinclude
LIBS = -lm -pthread
CORE_NAMES = bytebuf net reactor wcp api
CORE_OBJS = $(addprefix $(BUILD)/obj/,$(addsuffix .o,$(CORE_NAMES)))
ifeq ($(WSIO_OS),macos)
COMMON += -D_DARWIN_C_SOURCE
SUFFIX = dylib
SHARED_FLAGS = -dynamiclib -Wl,-install_name,@rpath/libwsio.dylib
else ifeq ($(WSIO_OS),linux)
SUFFIX = so
SHARED_FLAGS = -shared
# Clang's sanitizer runtime belongs to the final executable, not its DSOs.
# Keep strict undefined-symbol checking for ordinary libraries; instrumented
# libraries intentionally resolve sanitizer hooks from their instrumented host.
ifeq ($(filter -fsanitize=%,$(CPPFLAGS) $(CFLAGS) $(LDFLAGS)),)
SHARED_FLAGS += -Wl,-z,defs
endif
LIBS += -ldl
else
$(error wsio currently supports macOS/kqueue and Linux/epoll)
endif

.PHONY: all shared static test test-unit test-net install install-static clean clean-current clean-all print-platform print-build-dir check-build-platform
ifneq ($(WSIO_CLEAN_ONLY),1)
all: shared
shared: $(BUILD)/lib/libwsio.$(SUFFIX)
static: $(BUILD)/lib/libwsio.a
endif

print-platform:
	@printf '%s\n' '$(WSIO_PLATFORM)'
print-build-dir:
	@printf '%s\n' '$(abspath $(BUILD))'

# POSIX shell only: stamp checks are order-only, so a successful check does not
# rebuild objects. A legacy unmarked nonempty directory cannot be adopted by
# guessing that its existing objects came from this host. Exclusive link
# publication never replaces a stamp claimed concurrently by another host.
check-build-platform:
	@mkdir -p '$(BUILD)'
	@stamp='$(BUILD)/.wsio-platform'; expected='wsio-native-platform-v1:$(WSIO_PLATFORM)'; \
	valid_stamp() { test ! -L "$$stamp" && test -f "$$stamp" && test "$$(cat "$$stamp")" = "$$expected"; }; \
	if test -e "$$stamp" || test -L "$$stamp"; then \
	  if ! valid_stamp; then \
	    printf '%s\n' 'wsio: BUILD belongs to another or invalid native platform; choose a fresh BUILD directory or clean it explicitly.' >&2; exit 1; \
	  fi; \
	else \
	  for item in '$(BUILD)'/* '$(BUILD)'/.[!.]* '$(BUILD)'/..?*; do \
	    if test -e "$$item" || test -L "$$item"; then \
	      printf '%s\n' 'wsio: refusing nonempty BUILD without a platform stamp; choose a fresh directory or clean it explicitly.' >&2; exit 1; \
	    fi; \
	  done; \
	  temporary="$$stamp.tmp.$$$$"; trap 'rm -f -- "$$temporary"' 0; \
	  printf '%s\n' "$$expected" > "$$temporary" || exit 1; \
	  ln "$$temporary" "$$stamp" 2>/dev/null || :; \
	  if ! valid_stamp; then \
	    printf '%s\n' 'wsio: platform stamp publication failed or another native platform claimed BUILD; choose a fresh BUILD directory.' >&2; exit 1; \
	  fi; \
	  rm -f -- "$$temporary"; \
	  trap - 0; \
	fi

ifneq ($(WSIO_CLEAN_ONLY),1)
$(CORE_OBJS) $(BUILD)/obj/extension.o: | check-build-platform

$(BUILD)/obj/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) -fPIC -fvisibility=hidden $(INCLUDES) -MMD -MP -c $< -o $@

$(BUILD)/obj/extension.o: src/extension.c $(WS_SDK_INCLUDE)/extension/ws_extension.h
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) -fPIC -fvisibility=hidden $(INCLUDES) -I$(WS_SDK_INCLUDE) -MMD -MP -c $< -o $@

$(BUILD)/lib/libwsio.$(SUFFIX): $(CORE_OBJS) $(BUILD)/obj/extension.o
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) $(SHARED_FLAGS) $^ $(LIBS) -o $@

# The optional archive contains pure core/query code, without the WS descriptor
# shim or a dependency on WS SDK/Lua headers. ws itself must use the shared ABI.
$(BUILD)/lib/libwsio.a: $(CORE_OBJS)
	@mkdir -p $(@D)
	$(AR) rcs $@ $^

$(BUILD)/tests/test_%: tests/test_%.c $(BUILD)/lib/libwsio.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $< $(BUILD)/lib/libwsio.a $(LDFLAGS) $(LIBS) -o $@

$(BUILD)/tests/test_api: tests/test_api.c $(BUILD)/lib/libwsio.$(SUFFIX)
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) -I$(WS_SDK_INCLUDE) $< $(LDFLAGS) $(LIBS) -o $@

test-unit: $(BUILD)/tests/test_bytebuf $(BUILD)/tests/test_reactor $(BUILD)/tests/test_api
	$(BUILD)/tests/test_bytebuf
	$(BUILD)/tests/test_reactor
	$(BUILD)/tests/test_api $(BUILD)/lib/libwsio.$(SUFFIX)

test-net: $(BUILD)/tests/test_net_native $(BUILD)/tests/test_wcp
	$(BUILD)/tests/test_net_native
	$(BUILD)/tests/test_wcp

test: test-unit test-net

install: shared
	install -d $(DESTDIR)$(PREFIX)/lib $(DESTDIR)$(PREFIX)/include/wsio $(DESTDIR)$(PREFIX)/include/extension
	install -m755 $(BUILD)/lib/libwsio.$(SUFFIX) $(DESTDIR)$(PREFIX)/lib/
	install -m644 include/wsio/*.h include/wsio/api.def $(DESTDIR)$(PREFIX)/include/wsio/
	install -m644 $(WS_SDK_INCLUDE)/extension/ws_extension.h $(DESTDIR)$(PREFIX)/include/extension/

install-static: static
	install -d $(DESTDIR)$(PREFIX)/lib $(DESTDIR)$(PREFIX)/include/wsio
	install -m644 $(BUILD)/lib/libwsio.a $(DESTDIR)$(PREFIX)/lib/
	install -m644 include/wsio/*.h include/wsio/api.def $(DESTDIR)$(PREFIX)/include/wsio/
endif

# Quote BUILD as shell data, including an apostrophe in a directory name.
wsio_shell_quote = '$(subst ','"'"',$(1))'

ifeq ($(WSIO_BUILD_EXPLICIT),0)
clean: clean-all
else
clean: clean-current
endif

# Only this library's generated build trees may be removed. Validate all
# clean-all candidates before deleting any; hold each physical parent directory
# while removing its child so a symlink ancestor cannot redirect rm elsewhere.
clean-current clean-all:
	@set -eu; \
	root=$$(CDPATH= cd $(call wsio_shell_quote,$(WSIO_SOURCE_ROOT)) && pwd -P); \
	validate_target() { \
	  requested=$$1; \
	  case "$$requested" in \
	    /*) case "$$requested" in "$$root"/*) relative=$${requested#"$$root"/} ;; \
	          *) printf '%s\n' 'wsio: clean refuses BUILD outside this library.' >&2; return 1 ;; esac ;; \
	    *) relative=$$requested ;; \
	  esac; \
	  normalized=; remaining=$$relative; \
	  while test -n "$$remaining"; do \
	    component=$${remaining%%/*}; \
	    case "$$remaining" in */*) remaining=$${remaining#*/} ;; *) remaining= ;; esac; \
	    case "$$component" in \
	      ''|.) continue ;; \
	      ..) printf '%s\n' 'wsio: clean refuses BUILD containing a parent-directory component.' >&2; return 1 ;; \
	    esac; \
	    normalized=$${normalized:+$$normalized/}$$component; \
	  done; \
	  case "$$normalized" in \
	    build|build/*|build-*) ;; \
	    *) printf '%s\n' 'wsio: clean only removes this library build/ or build-* trees.' >&2; return 1 ;; \
	  esac; \
	  current=$$root; remaining=$$normalized; \
	  while test -n "$$remaining"; do \
	    component=$${remaining%%/*}; \
	    case "$$remaining" in */*) remaining=$${remaining#*/} ;; *) remaining= ;; esac; \
	    current=$$current/$$component; \
	    if test -L "$$current"; then \
	      if test -n "$$remaining"; then \
	        printf '%s\n' 'wsio: clean refuses a symlink BUILD ancestor.' >&2; return 1; \
	      fi; \
	      clean_target=$$current; return 0; \
	    fi; \
	    if test -e "$$current" && ! test -d "$$current"; then \
	      printf '%s\n' 'wsio: clean refuses a non-directory BUILD target or ancestor.' >&2; return 1; \
	    fi; \
	  done; \
	  clean_target=$$root/$$normalized; \
	}; \
	remove_target() { \
	  if ! test -e "$$1" && ! test -L "$$1"; then return 0; fi; \
	  parent=$${1%/*}; leaf=$${1##*/}; \
	  ( CDPATH= cd -P "$$parent" && \
	    test "$$(pwd -P)" = "$$parent" && \
	    rm -rf -- "$$leaf" ) || { \
	      printf '%s\n' 'wsio: failed to remove BUILD safely.' >&2; return 1; \
	    }; \
	}; \
	if test '$@' = clean-current; then \
	  validate_target $(call wsio_shell_quote,$(BUILD)); \
	  remove_target "$$clean_target"; \
	else \
	  set --; \
	  for candidate in "$$root/build" "$$root"/build-*; do \
	    if test -d "$$candidate" || test -L "$$candidate"; then \
	      validate_target "$$candidate"; set -- "$$@" "$$clean_target"; \
	    fi; \
	  done; \
	  for candidate do remove_target "$$candidate"; done; \
	fi

ifneq ($(WSIO_CLEAN_ONLY),1)
-include $(CORE_OBJS:.o=.d) $(BUILD)/obj/extension.d
endif
