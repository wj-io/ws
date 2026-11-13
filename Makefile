CC = cc
AR = ar
PYTHON = python3
.DEFAULT_GOAL := build
WS_CLEAN_GOALS = clean clean-current clean-all
ifneq ($(strip $(MAKECMDGOALS)),)
ifeq ($(filter-out $(WS_CLEAN_GOALS),$(MAKECMDGOALS)),)
WS_CLEAN_ONLY := 1
endif
endif
clean_shell_quote = '$(subst ','"'"',$(1))'
# Build on the selected host. Output naming is not a cross-compilation switch.
ifneq ($(filter command line environment override,$(origin TARGET_OS) $(origin TARGET_ARCH)),)
$(error TARGET_OS/TARGET_ARCH are not supported cross-compilation selectors; build natively on the target system)
endif
override WS_HOST_SYSTEM := $(shell uname -s)
override WS_HOST_MACHINE := $(shell uname -m | tr '[:upper:]' '[:lower:]')
ifeq ($(WS_HOST_SYSTEM),Darwin)
override WS_OS := macos
else ifeq ($(WS_HOST_SYSTEM),Linux)
override WS_OS := linux
else
$(error ws supports native builds on macOS and Linux)
endif
override WS_ARCH := $(WS_HOST_MACHINE)
ifneq ($(filter arm64 aarch64,$(WS_HOST_MACHINE)),)
override WS_ARCH := arm64
else ifneq ($(filter x86_64 amd64,$(WS_HOST_MACHINE)),)
override WS_ARCH := x86_64
endif
override WS_PLATFORM := $(WS_OS)-$(WS_ARCH)
# Preserve explicit BUILD for narrowly scoped clean; default clean removes all
# registered repository outputs, including legacy layouts and shared caches.
ifeq ($(origin BUILD),undefined)
WS_CLEAN_ARGUMENTS = --all
WS_BUILD_EXPLICIT = 0
else
WS_CLEAN_ARGUMENTS = $(call clean_shell_quote,$(BUILD))
WS_BUILD_EXPLICIT = 1
endif
BUILD ?= build/$(WS_PLATFORM)
ifeq ($(strip $(BUILD)),)
$(error BUILD must not be empty)
endif
export WS_BUILD_DIR := $(abspath $(BUILD))
ifneq ($(WS_CLEAN_ONLY),1)
TEST_MONITOR ?= 1
TEST_IDE ?= 1
CFLAGS ?= -O2 -g
CPPFLAGS ?=
LDFLAGS ?=
WARN = -Wall -Wextra -Wpedantic -Werror
COMMON = -std=c17 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 -DLUA_USE_APICHECK -pthread
INCLUDES = -I$(BUILD)/lua/src -Isrc -Iclib/wsio/include -I$(BUILD)/include -I$(BUILD)/yaml/include
LIBS = -lm -pthread
ifeq ($(WS_OS),linux)
LIBS += -ldl
NATIVE_SHARED = -shared
NATIVE_SUFFIX = so
else
NATIVE_SHARED = -dynamiclib
NATIVE_SUFFIX = dylib
endif
LUA_NAMES = $(filter-out lua luac,$(basename $(notdir $(wildcard vendor/lua/5.5.1/src/*.c))))
LUA_OBJS = $(addprefix $(BUILD)/obj/lua/,$(addsuffix .o,$(LUA_NAMES)))
RUNTIME_NAMES = runtime main cache/cache native/library native/export lualib/library buffer/bytebuf extension/loader extension/io_dispatch message/codec loader/loader shared/shared log/log log/section_config conf/conf conf/yaml testing/runtime testing/loader testing/runner generation/generation execution/script diagnostics/profiler diagnostics/monitor diagnostics/debug_signal diagnostics/report diagnostics/fault debugger/debugger compiler/compiler
RUNTIME_OBJS = $(addprefix $(BUILD)/obj/,$(addsuffix .o,$(RUNTIME_NAMES)))
YAML_NAMES = api reader scanner parser writer emitter loader dumper
YAML_OBJS = $(addprefix $(BUILD)/obj/yaml/,$(addsuffix .o,$(YAML_NAMES)))
LOCK_INPUTS = VERSION tools/ws_version.py tools/prepare_lua.py vendor/lua/upstream.lock patches/lua/series.json patches/lua/local-series.json $(wildcard patches/lua/backports/*.patch patches/lua/local/*.patch)
WS_COMPILER_CORE_ROOT = src/compiler/core
WS_SDK_INPUTS = VERSION tools/ws_version.py tools/framework_extensions.py clib/wsio/extension.json tools/build_ws_language_sdk.py tools/build_lua_stubs.py tools/lua_api_types.json $(wildcard docs/api/data/*.json)

# Scan manifests on every invocation. The builder fingerprints additions,
# removals, headers and flags, and changes output mtimes only when necessary.
# Use the internal Lua tool for WS libraries, never a previously built ws.
$(BUILD)/lualib/.ready: tools/build_lualib.py tools/ws_lualib.py tools/compile_lualib.lua $(BUILD)/tools/lua FORCE
	CC='$(CC)' AR='$(AR)' CFLAGS='$(CFLAGS)' CPPFLAGS='$(CPPFLAGS)' LDFLAGS='$(LDFLAGS)' $(PYTHON) tools/build_lualib.py --build '$(BUILD)'

$(BUILD)/include/ws_lualib_registry.h $(BUILD)/lualib/link.rsp: $(BUILD)/lualib/.ready
	@test -f '$@'

$(BUILD)/obj/lualib/library.o: $(BUILD)/include/ws_lualib_registry.h

.PHONY: lualib
lualib: $(BUILD)/bin/ws

.PHONY: all native macos prepare verify-vendor verify-compiler-core core-stdlib check-core-stdlib docs check-docs language-docs check-language-docs language-sdk check-language-sdk stubs check-stubs vscode-extension vscode-language-extension examples test-examples test test-unit test-runtime test-compiler test-monitor test-debugger test-ide test-upstream sanitize demo clean clean-current clean-all test-clean FORCE
# Native builds the host runtime and libraries. The default build target also
# refreshes declarations, documentation and editor packages.
native: version-sync $(BUILD)/bin/ws framework-modules framework-extensions

# One local command refreshes the runtime, libraries and developer deliverables.
.PHONY: build
build: native stubs docs vscode-extension

PREFIX ?= $(HOME)/.local
.PHONY: install test-install
install: native
	$(PYTHON) tools/install_ws.py --build $(call clean_shell_quote,$(BUILD)) --prefix $(call clean_shell_quote,$(PREFIX))

test-install: native
	$(PYTHON) tests/test_install_ws.py
	$(PYTHON) tests/test_install_deployment.py --build $(call clean_shell_quote,$(BUILD))

.PHONY: version-sync check-version print-version test-version
version-sync:
	$(PYTHON) tools/ws_version.py --sync

check-version:
	$(PYTHON) tools/ws_version.py --check

print-version:
	@$(PYTHON) tools/ws_version.py

test-version: $(BUILD)/bin/ws
	$(PYTHON) tools/ws_version.py --check
	$(PYTHON) tests/test_version.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_version_packaging.py

BUILD_JOBS ?= 4
LINUX_ARCH ?= arm64
CONTAINER_ENGINE ?= auto
WS_TARGET_BUILD_VARIABLES = MACOS_CC MACOS_AR MACOS_CFLAGS MACOS_CPPFLAGS MACOS_LDFLAGS LINUX_CC LINUX_AR LINUX_CFLAGS LINUX_CPPFLAGS LINUX_LDFLAGS
$(foreach variable,$(WS_TARGET_BUILD_VARIABLES),$(if $(filter-out undefined,$(origin $(variable))),$(eval export $(variable))))

all macos linux:
ifeq ($(WS_BUILD_EXPLICIT),1)
	$(error $@ uses per-system build directories; BUILD overrides apply to native/test/clean targets)
else
	$(PYTHON) tools/build_all.py --target '$@' --linux-arch $(call clean_shell_quote,$(LINUX_ARCH)) --engine $(call clean_shell_quote,$(CONTAINER_ENGINE)) --jobs $(call clean_shell_quote,$(BUILD_JOBS))
endif

.PHONY: framework-modules
framework-modules: $(BUILD)/bin/ws
	CC='$(CC)' CFLAGS='$(CFLAGS)' CPPFLAGS='$(CPPFLAGS)' LDFLAGS='$(LDFLAGS)' $(PYTHON) tools/build_framework_modules.py --binary $(BUILD)/bin/ws --build $(BUILD)

# Normal builds use the checked-in, hash-verified React bundle without npm.
.PHONY: web-debug check-web-debug test-web-debug test-http test-json test-restart
web-debug:
	cd modules/ws/http_debug/web && npm run build
	$(PYTHON) tools/build_web_assets.py

# Embedding verified, committed dist bytes needs only Python, never npm/network.
modules/ws/http_debug/assets.ws:
	$(PYTHON) tools/build_web_assets.py

check-web-debug: | modules/ws/http_debug/assets.ws
	$(PYTHON) tools/build_web_assets.py --check

test-web-debug: check-web-debug
	@test -f modules/ws/http_debug/web/node_modules/jsdom/package.json || { echo 'Web Debug interaction tests require: npm --prefix modules/ws/http_debug/web ci --no-audit --no-fund' >&2; exit 1; }
	node --test modules/ws/http_debug/web/tests/*.test.mjs

test-json: $(BUILD)/tools/lua
	$(PYTHON) tests/test_json.py --lua $(BUILD)/tools/lua

test-http: $(BUILD)/bin/ws framework-modules test-json check-web-debug
	$(PYTHON) tests/test_http_parser.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_http_library.py --binary $(BUILD)/bin/ws --build $(BUILD)
	$(PYTHON) tests/test_http_server.py --binary $(BUILD)/bin/ws --build $(BUILD)
	$(PYTHON) tests/test_http_debug.py --binary $(BUILD)/bin/ws

test-restart: $(BUILD)/bin/ws framework-modules
	$(PYTHON) tests/test_restart.py --binary $(BUILD)/bin/ws

# Framework capability providers are deliberately not linked into ws. The host
# loads an executable-relative provider only when starting a service Runtime.
WSIO_NAMES = bytebuf net reactor wcp api extension
WSIO_OBJS = $(addprefix $(BUILD)/obj/wsio/,$(addsuffix .o,$(WSIO_NAMES)))
WSIO_LIBRARY = $(BUILD)/lib/libwsio.$(NATIVE_SUFFIX)
IO_HOST_OBJS = $(BUILD)/obj/extension/loader.o $(BUILD)/obj/extension/io_dispatch.o
WSIO_SHARED = $(NATIVE_SHARED)
ifeq ($(WS_OS),macos)
WSIO_SHARED += -Wl,-install_name,@rpath/libwsio.dylib
else
ifeq ($(filter -fsanitize=%,$(CPPFLAGS) $(CFLAGS) $(LDFLAGS)),)
WSIO_SHARED += -Wl,-z,defs
endif
endif

$(BUILD)/obj/wsio/%.o: clib/wsio/src/%.c
	@mkdir -p $(@D)
	$(CC) -std=c17 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 $(CPPFLAGS) $(CFLAGS) $(WARN) -pthread -fPIC -fvisibility=hidden -Iclib/wsio/include -Isrc -MMD -MP -c $< -o $@

$(WSIO_LIBRARY): $(WSIO_OBJS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) $(WSIO_SHARED) $(WSIO_OBJS) $(LIBS) -o $@

.PHONY: framework-extensions test-framework-extensions test-wsio
framework-extensions: $(BUILD)/bin/ws
	$(PYTHON) tools/build_framework_extensions.py --build '$(BUILD)'

# Rebuild without host/Lua objects to guard the independent C boundary.
test-wsio: | check-build-platform
	$(MAKE) --no-print-directory -C clib/wsio BUILD='$(abspath $(BUILD))/wsio-standalone' CC='$(CC)' AR='$(AR)' CPPFLAGS='$(CPPFLAGS)' CFLAGS='$(CFLAGS)' LDFLAGS='$(LDFLAGS)' test

test-framework-extensions: framework-extensions $(BUILD)/tests/test_extension extension-fixtures
	$(BUILD)/tests/test_extension $(WSIO_LIBRARY) $(BUILD)/tests/extension_good.$(NATIVE_SUFFIX) $(BUILD)/tests/extension_bad_abi.$(NATIVE_SUFFIX) $(BUILD)/tests/extension_bad_host.$(NATIVE_SUFFIX) $(BUILD)/tests/extension_missing_dep.$(NATIVE_SUFFIX) $(BUILD)/tests/extension_no_entry.$(NATIVE_SUFFIX) $(BUILD)/tests/extension_lua_abi.$(NATIVE_SUFFIX) $(BUILD)/tests/extension_wsio_bad_layout.$(NATIVE_SUFFIX) $(BUILD)/tests/extension_wsio_missing_function.$(NATIVE_SUFFIX)
	WS_INTERNAL_LUA='$(abspath $(BUILD)/tools/lua)' $(PYTHON) tests/test_framework_extensions.py
	$(PYTHON) tests/test_framework_extension_deployment.py --binary $(BUILD)/bin/ws --build '$(BUILD)'

$(BUILD)/tests/test_extension: tests/test_extension.c $(IO_HOST_OBJS) $(WSIO_LIBRARY)
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $(filter-out $(WSIO_LIBRARY),$^) $(LIBS) -o $@

# Descriptor validation fixtures never use Lua or private runtime headers.
define EXTENSION_FIXTURE
$(BUILD)/tests/extension_$(1).$(NATIVE_SUFFIX): tests/fixture_extension.c src/extension/ws_extension.h $(wildcard clib/wsio/include/wsio/*.h) clib/wsio/include/wsio/api.def Makefile | check-build-platform
	@mkdir -p $$(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) -Isrc -Iclib/wsio/include -fPIC $(NATIVE_SHARED) $(LDFLAGS) $(2) $$< -o $$@
endef
$(eval $(call EXTENSION_FIXTURE,good,))
$(eval $(call EXTENSION_FIXTURE,bad_abi,-DWS_FIXTURE_BAD_ABI))
$(eval $(call EXTENSION_FIXTURE,bad_host,-DWS_FIXTURE_BAD_HOST))
$(eval $(call EXTENSION_FIXTURE,missing_dep,-DWS_FIXTURE_MISSING_DEPENDENCY))
$(eval $(call EXTENSION_FIXTURE,no_entry,-DWS_FIXTURE_NO_ENTRY))
$(eval $(call EXTENSION_FIXTURE,lua_abi,-DWS_FIXTURE_LUA_ABI))
$(eval $(call EXTENSION_FIXTURE,wsio_bad_layout,-DWS_FIXTURE_WSIO_BAD_LAYOUT))
$(eval $(call EXTENSION_FIXTURE,wsio_missing_function,-DWS_FIXTURE_WSIO_MISSING_FUNCTION))
.PHONY: extension-fixtures
extension-fixtures: $(addprefix $(BUILD)/tests/extension_,$(addsuffix .$(NATIVE_SUFFIX),good bad_abi bad_host missing_dep no_entry lua_abi wsio_bad_layout wsio_missing_function))

.PHONY: print-platform print-build-dir print-ws-path check-build-platform test-build-paths
print-platform:
	@printf '%s\n' '$(WS_PLATFORM)'
print-build-dir:
	@printf '%s\n' '$(abspath $(BUILD))'
print-ws-path:
	@printf '%s\n' '$(abspath $(BUILD))/bin/ws'

# A stamp also protects explicitly overridden BUILD directories from reuse by
# another system/architecture. Order-only: checking cannot stale every object.
check-build-platform:
	@$(PYTHON) tools/build_paths.py --ensure '$(BUILD)'

test-build-paths:
	$(PYTHON) tests/test_build_paths.py

$(LUA_OBJS) $(RUNTIME_OBJS) $(YAML_OBJS) $(WSIO_OBJS): | check-build-platform
$(BUILD)/obj/lua/lua.o $(BUILD)/lua/.prepared $(BUILD)/yaml/.prepared: | check-build-platform
$(BUILD)/lualib/.ready $(BUILD)/include/ws_conf_lua.h $(BUILD)/include/ws_test_lua.h $(BUILD)/include/ws_report_js.h $(BUILD)/include/ws_report_tools_lua.h $(BUILD)/include/ws_native_generate_lua.h $(BUILD)/include/ws_compiler_bundle.h: | check-build-platform

prepare:
	CC='$(CC)' CFLAGS='$(CFLAGS)' CPPFLAGS='$(CPPFLAGS)' LDFLAGS='$(LDFLAGS)' $(PYTHON) tools/prepare_lua.py --build '$(BUILD)'

$(BUILD)/lua/.prepared: $(LOCK_INPUTS) FORCE
	@$(MAKE) --no-print-directory prepare

$(BUILD)/obj/lua/%.o: vendor/lua/5.5.1/src/%.c $(BUILD)/lua/.prepared
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) -DLUA_USE_POSIX -MMD -MP -I$(BUILD)/lua/src -c $(BUILD)/lua/src/$*.c -o $@

$(BUILD)/lib/liblua.a: $(LUA_OBJS)
	@mkdir -p $(@D)
	$(AR) rcs $@ $^

$(BUILD)/obj/%.o: src/%.c $(BUILD)/lua/.prepared
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) -MMD -MP -c $< -o $@

$(BUILD)/include/ws_conf_lua.h: lualib/ws/conf.lua tools/embed_lua.py
	$(PYTHON) tools/embed_lua.py $< $@

$(BUILD)/include/ws_debug_tools_lua.h: src/diagnostics/debug_tools.lua tools/embed_lua.py
	$(PYTHON) tools/embed_lua.py $< $@ ws_debug_tools_lua

$(BUILD)/obj/runtime.o: $(BUILD)/include/ws_debug_tools_lua.h src/diagnostics/debug_tools.inc

$(BUILD)/include/ws_test_lua.h: lualib/ws/test.lua tools/embed_lua.py
	$(PYTHON) tools/embed_lua.py $< $@ ws_test_lua

$(BUILD)/include/ws_report_js.h: src/diagnostics/report.js tools/embed_lua.py
	$(PYTHON) tools/embed_lua.py $< $@ ws_report_js

$(BUILD)/include/ws_report_tools_lua.h: src/diagnostics/report_tools.lua tools/embed_lua.py
	$(PYTHON) tools/embed_lua.py $< $@ ws_report_tools_lua

$(BUILD)/include/ws_native_generate_lua.h: src/native/generate.lua tools/embed_lua.py
	$(PYTHON) tools/embed_lua.py $< $@ ws_native_generate_lua

$(BUILD)/obj/native/export.o: $(BUILD)/include/ws_native_generate_lua.h

$(BUILD)/obj/testing/runtime.o: $(BUILD)/include/ws_test_lua.h
$(BUILD)/obj/diagnostics/report.o: $(BUILD)/include/ws_report_js.h $(BUILD)/include/ws_report_tools_lua.h

$(BUILD)/obj/conf/conf.o: $(BUILD)/include/ws_conf_lua.h src/conf/registry.inc src/conf/hook_guard.inc
$(BUILD)/obj/conf/yaml.o: $(BUILD)/yaml/.prepared

$(BUILD)/include/ws_compiler_bundle.h: language-sdk tools/build_ws_compiler.py tools/build_ws_core_stdlib.lua $(BUILD)/tools/lua $(BUILD)/lualib/.ready src/compiler/compiler.c src/compiler/compiler.h src/common/sha256.inc $(wildcard src/compiler/*.lua) src/compiler/core/ORIGIN.json src/compiler/core/LICENSE $(wildcard src/compiler/core/*.lua src/compiler/core/*/*.lua src/compiler/core/default/*.wd) $(WS_SDK_INPUTS) $(wildcard language/sdk/ws/*.wd) FORCE
	$(PYTHON) tools/build_ws_language_sdk.py --check
	$(BUILD)/tools/lua tools/build_ws_core_stdlib.lua --check
	$(PYTHON) tools/build_ws_compiler.py --build '$(BUILD)'

$(BUILD)/obj/compiler/compiler.o: $(BUILD)/include/ws_compiler_bundle.h

$(BUILD)/yaml/.prepared: tools/prepare_yaml.py vendor/libyaml/upstream.lock vendor/libyaml/upstream-depth-51843fe.patch FORCE
	$(PYTHON) tools/prepare_yaml.py --build '$(BUILD)'

$(BUILD)/obj/yaml/%.o: vendor/libyaml/0.2.5/src/%.c $(BUILD)/yaml/.prepared $(BUILD)/lua/.prepared
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) -DHAVE_CONFIG_H=1 -I$(BUILD)/yaml/include -I$(BUILD)/yaml/src -MMD -MP -c $(BUILD)/yaml/src/$*.c -o $@

$(BUILD)/lib/libyaml.a: $(YAML_OBJS)
	@mkdir -p $(@D)
	$(AR) rcs $@ $^

$(BUILD)/bin/ws: $(WSIO_LIBRARY) $(RUNTIME_OBJS) $(BUILD)/lualib/.ready $(BUILD)/lualib/link.rsp $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) $(RUNTIME_OBJS) @$(BUILD)/lualib/link.rsp $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a $(LIBS) -o $@

$(BUILD)/tools/lua: $(BUILD)/obj/lua/lua.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_shared: tests/test_shared.c $(BUILD)/obj/shared/shared.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_loader: tests/test_loader.c $(BUILD)/obj/loader/loader.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_source_maps: tests/test_source_maps.c $(BUILD)/obj/loader/loader.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_log: tests/test_log.c $(BUILD)/obj/log/log.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_conf_native: tests/test_conf_native.c $(BUILD)/obj/conf/conf.o $(BUILD)/obj/conf/yaml.o $(BUILD)/obj/shared/shared.o $(BUILD)/obj/message/codec.o $(BUILD)/obj/buffer/bytebuf.o $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a $(IO_HOST_OBJS) $(WSIO_LIBRARY)
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $(filter-out $(WSIO_LIBRARY),$^) $(LIBS) -o $@

$(BUILD)/tests/test_profiler: tests/test_profiler.c $(BUILD)/obj/diagnostics/profiler.o $(BUILD)/obj/message/codec.o $(BUILD)/obj/buffer/bytebuf.o $(BUILD)/lib/liblua.a $(IO_HOST_OBJS) $(WSIO_LIBRARY) tests/wsio_test.h
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $(filter-out $(WSIO_LIBRARY) tests/wsio_test.h,$^) $(LIBS) -o $@

$(BUILD)/tests/test_bytebuf: tests/test_bytebuf.c $(BUILD)/obj/buffer/bytebuf.o $(BUILD)/lib/liblua.a $(IO_HOST_OBJS) $(WSIO_LIBRARY) tests/wsio_test.h
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $(filter-out $(WSIO_LIBRARY) tests/wsio_test.h,$^) $(LIBS) -o $@

$(BUILD)/tests/test_codec_buffers: tests/test_codec_buffers.c $(BUILD)/obj/message/codec.o $(BUILD)/obj/buffer/bytebuf.o $(BUILD)/lib/liblua.a $(IO_HOST_OBJS) $(WSIO_LIBRARY) tests/wsio_test.h
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $(filter-out $(WSIO_LIBRARY) tests/wsio_test.h,$^) $(LIBS) -o $@

$(BUILD)/tests/test_reactor: tests/test_reactor.c $(IO_HOST_OBJS) $(WSIO_LIBRARY) tests/wsio_test.h
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $(filter-out $(WSIO_LIBRARY) tests/wsio_test.h,$^) $(LIBS) -o $@

$(BUILD)/tests/test_net_native: tests/test_net_native.c $(BUILD)/obj/buffer/bytebuf.o $(BUILD)/lib/liblua.a $(IO_HOST_OBJS) $(WSIO_LIBRARY) tests/wsio_test.h
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $(filter-out $(WSIO_LIBRARY) tests/wsio_test.h,$^) $(LIBS) -o $@

$(BUILD)/tests/native_fixture.$(NATIVE_SUFFIX): tests/test_native_library.c src/native/ws_native.h | check-build-platform
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) -Isrc -fPIC $(NATIVE_SHARED) $(LDFLAGS) -DWS_NATIVE_LIBRARY_FIXTURE $< -o $@

$(BUILD)/tests/native_missing.$(NATIVE_SUFFIX): tests/test_native_library.c src/native/ws_native.h | check-build-platform
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) -Isrc -fPIC $(NATIVE_SHARED) $(LDFLAGS) -DWS_NATIVE_LIBRARY_FIXTURE -DWS_NATIVE_NO_ENTRY $< -o $@

$(BUILD)/tests/test_native_library: tests/test_native_library.c $(BUILD)/obj/native/library.o $(BUILD)/obj/buffer/bytebuf.o $(BUILD)/lib/liblua.a $(IO_HOST_OBJS) $(WSIO_LIBRARY) tests/wsio_test.h
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $(filter-out $(WSIO_LIBRARY) tests/wsio_test.h,$^) $(LIBS) -o $@

$(BUILD)/tests/test_lua_oom: tests/test_lua_oom.c $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_lualib: tests/test_lualib.c src/lualib/library.c src/lualib/library.h $(BUILD)/obj/loader/loader.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) -DWS_LUALIB_TEST_FIXTURE $(LDFLAGS) tests/test_lualib.c src/lualib/library.c $(BUILD)/obj/loader/loader.o $(BUILD)/lib/liblua.a $(LIBS) -o $@

$(BUILD)/tests/test_admin_compiler: tests/test_admin_compiler.c $(BUILD)/obj/compiler/compiler.o $(BUILD)/obj/loader/loader.o $(BUILD)/obj/diagnostics/fault.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

.PHONY: test-lualib test-admin test-db
test-db: $(BUILD)/bin/ws framework-modules
	$(PYTHON) tests/test_db_native.py --binary $(BUILD)/bin/ws --build $(BUILD)

test-lualib: $(BUILD)/bin/ws $(BUILD)/tools/lua $(BUILD)/tests/test_lualib framework-modules
	$(BUILD)/tests/test_lualib
	$(PYTHON) tests/test_lualib_build.py
	$(PYTHON) tests/test_lualib_sdk.py
	CC='$(CC)' AR='$(AR)' CFLAGS='$(CFLAGS)' CPPFLAGS='$(CPPFLAGS)' LDFLAGS='$(LDFLAGS)' $(PYTHON) tests/test_lualib.py --binary $(BUILD)/bin/ws --build $(BUILD)
	$(PYTHON) tests/test_db_native.py --binary $(BUILD)/bin/ws --build $(BUILD)

test-admin: $(BUILD)/bin/ws framework-modules $(BUILD)/tests/test_runtime_faults
	$(PYTHON) tests/test_admin_runtime.py --binary $(BUILD)/bin/ws --fault-driver $(BUILD)/tests/test_runtime_faults
	$(PYTHON) tests/test_telnet_parser.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_telnet_debug.py --binary $(BUILD)/bin/ws --build $(BUILD)
	$(PYTHON) tests/test_system_modules.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_signal_debug.py --binary $(BUILD)/bin/ws

$(BUILD)/tests/test_runtime_faults: $(WSIO_LIBRARY) tests/test_runtime_faults.c $(filter-out $(BUILD)/obj/main.o,$(RUNTIME_OBJS)) $(BUILD)/lualib/.ready $(BUILD)/lualib/link.rsp $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) tests/test_runtime_faults.c $(filter-out $(BUILD)/obj/main.o,$(RUNTIME_OBJS)) @$(BUILD)/lualib/link.rsp $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a $(LIBS) -o $@

$(BUILD)/tests/test_system_startup: $(WSIO_LIBRARY) tests/test_system_startup.c $(filter-out $(BUILD)/obj/main.o,$(RUNTIME_OBJS)) $(BUILD)/lualib/.ready $(BUILD)/lualib/link.rsp $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) tests/test_system_startup.c $(filter-out $(BUILD)/obj/main.o,$(RUNTIME_OBJS)) @$(BUILD)/lualib/link.rsp $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a $(LIBS) -o $@

$(BUILD)/tests/test_debug_signal: tests/test_debug_signal.c $(BUILD)/obj/diagnostics/debug_signal.o $(BUILD)/obj/diagnostics/fault.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

test-unit: $(BUILD)/tests/test_debug_signal $(BUILD)/tests/test_system_startup $(BUILD)/tests/test_admin_compiler $(BUILD)/tests/test_lua_oom $(BUILD)/tests/test_native_library $(BUILD)/tests/native_fixture.$(NATIVE_SUFFIX) $(BUILD)/tests/native_missing.$(NATIVE_SUFFIX) $(BUILD)/tests/test_bytebuf $(BUILD)/tests/test_codec_buffers $(BUILD)/tests/test_reactor $(BUILD)/tests/test_net_native $(BUILD)/tools/lua $(BUILD)/tests/test_shared $(BUILD)/tests/test_loader $(BUILD)/tests/test_source_maps $(BUILD)/tests/test_log $(BUILD)/tests/test_conf_native $(BUILD)/tests/test_profiler
	$(BUILD)/tests/test_debug_signal
	$(BUILD)/tests/test_system_startup
	$(BUILD)/tests/test_admin_compiler
	$(BUILD)/tests/test_lua_oom
	$(BUILD)/tests/test_native_library $(BUILD)/tests/native_fixture.$(NATIVE_SUFFIX) $(BUILD)/tests/native_missing.$(NATIVE_SUFFIX)
	$(BUILD)/tests/test_bytebuf
	$(BUILD)/tests/test_codec_buffers
	$(BUILD)/tests/test_reactor
	$(BUILD)/tests/test_net_native
	$(BUILD)/tests/test_shared
	$(BUILD)/tests/test_loader
	$(BUILD)/tests/test_source_maps
	$(BUILD)/tests/test_log
	$(BUILD)/tests/test_conf_native
	$(BUILD)/tests/test_profiler
	$(BUILD)/tools/lua tests/test_hot_model.lua
	$(BUILD)/tools/lua tests/test_upstream_fixes.lua

test-runtime: $(BUILD)/bin/ws $(BUILD)/tests/test_runtime_faults examples
	$(PYTHON) tests/test_native_modules.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_net.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_runtime.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_source_cache.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_log.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_log_config.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_conf.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_conf_load.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_conf_sections.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_testing.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_testing_edges.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_faults.py --binary $(BUILD)/bin/ws --driver $(BUILD)/tests/test_runtime_faults
ifneq ($(TEST_MONITOR),0)
	$(MAKE) --no-print-directory test-monitor
endif

test-monitor: $(BUILD)/bin/ws $(BUILD)/tests/test_runtime_faults
	$(PYTHON) tests/test_monitor.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_debugger.py --binary $(BUILD)/bin/ws

language-sdk: version-sync
	$(PYTHON) tools/build_ws_language_sdk.py

check-language-sdk: check-version
	$(PYTHON) tools/build_ws_language_sdk.py --check

# The language reference validates links to the API page; create it first on a
# source-only checkout. Both pages remain reproducible local outputs.
.PHONY: api-docs
api-docs: language-sdk
	$(PYTHON) tools/build_api_docs.py

language-docs: api-docs
	$(PYTHON) tools/build_ws_language_docs.py

check-language-docs: check-language-sdk
	$(PYTHON) tools/build_ws_language_docs.py --check

docs: language-docs

check-docs: check-language-docs
	$(PYTHON) tools/build_api_docs.py --check

stubs: version-sync $(BUILD)/tools/lua
	$(PYTHON) tools/build_lua_stubs.py --lua $(BUILD)/tools/lua

check-stubs: $(BUILD)/tools/lua
	$(PYTHON) tools/build_lua_stubs.py --check --lua $(BUILD)/tools/lua

vscode-language-extension: $(BUILD)/bin/ws
	$(PYTHON) tools/build_ws_language_sdk.py --check
	$(PYTHON) tools/package_ws_language.py

vscode-extension: vscode-language-extension
	$(PYTHON) tools/package_vscode_debug.py

test-compiler: $(BUILD)/bin/ws $(BUILD)/tools/lua
	$(PYTHON) tools/ws_version.py --check
	$(PYTHON) tools/build_ws_language_sdk.py --check
	$(PYTHON) tests/test_native_export.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_compiler_core.py --lua $(BUILD)/tools/lua
	WS_COMPILER_CORE_ROOT='$(WS_COMPILER_CORE_ROOT)' $(BUILD)/tools/lua tests/test_compiler_frontend.lua
	$(BUILD)/tools/lua tests/test_ws_language_sdk.lua '$(WS_COMPILER_CORE_ROOT)'
	$(PYTHON) tests/test_ws_language_docs.py --lua $(BUILD)/tools/lua --core '$(WS_COMPILER_CORE_ROOT)'
	$(PYTHON) tests/test_compiler.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_test_discovery.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_generation.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_run.py --binary $(BUILD)/bin/ws

test-debugger: $(BUILD)/bin/ws
	$(PYTHON) tests/test_debugger.py --binary $(BUILD)/bin/ws

test-ide: $(BUILD)/bin/ws
	WS_DEBUG_WS_INTEGRATION=1 WS_BINARY='$(abspath $(BUILD)/bin/ws)' node --test tests/test_vscode_debug.js
	WS_LANGUAGE_INTEGRATION=1 WS_BINARY='$(abspath $(BUILD)/bin/ws)' node --test tests/test_ws_language_vscode.js
	node --test tests/test_ws_language_html.js
	node --test tests/test_ws_symbols.js tests/test_ws_emmy.js tests/test_ws_navigation.js

test-wcp: $(BUILD)/bin/ws
	$(PYTHON) tests/test_wcp.py --binary $(BUILD)/bin/ws

.PHONY: test-wcp
test: test-wcp test-install test-version test-build-all test-clean test-build-paths test-wsio test-framework-extensions verify-vendor verify-compiler-core check-docs check-stubs test-unit test-runtime test-compiler test-lualib test-admin test-http test-web-debug test-restart
ifneq ($(TEST_IDE),0)
	$(MAKE) --no-print-directory test-ide
endif

verify-vendor:
	$(PYTHON) tools/prepare_lua.py --verify-only
	$(PYTHON) tools/prepare_yaml.py --verify-only

verify-compiler-core: check-core-stdlib
	$(PYTHON) tools/build_ws_compiler.py --verify-only

core-stdlib: $(BUILD)/tools/lua
	$(BUILD)/tools/lua tools/build_ws_core_stdlib.lua

check-core-stdlib: $(BUILD)/tools/lua
	$(BUILD)/tools/lua tools/build_ws_core_stdlib.lua --check

test-upstream: $(BUILD)/tools/lua
	$(PYTHON) tools/run_upstream_tests.py --lua $(BUILD)/tools/lua

sanitize:
	$(MAKE) BUILD='$(BUILD)/sanitize' CFLAGS='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer' LDFLAGS='-fsanitize=address,undefined' test

examples: $(BUILD)/bin/ws framework-modules
	$(PYTHON) tools/build_examples.py --binary $(BUILD)/bin/ws

test-examples: $(BUILD)/bin/ws framework-modules
	$(PYTHON) tests/test_examples.py --binary $(BUILD)/bin/ws

demo: $(BUILD)/bin/ws examples
	$(BUILD)/bin/ws examples/demo/runtime.ws

endif

.PHONY: clean clean-current clean-all test-clean test-build-all
clean:
	$(PYTHON) tools/clean.py $(WS_CLEAN_ARGUMENTS)

clean-current:
	$(PYTHON) tools/clean.py $(call clean_shell_quote,$(BUILD))

clean-all:
	$(PYTHON) tools/clean.py --all

test-build-all:
	$(PYTHON) tests/test_build_all.py

test-clean:
	$(PYTHON) tests/test_clean.py

FORCE:

ifneq ($(WS_CLEAN_ONLY),1)
-include $(wildcard $(BUILD)/obj/*.d $(BUILD)/obj/*/*.d)
endif
