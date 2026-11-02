CC = cc
AR = ar
PYTHON = python3
BUILD ?= build
TEST_MONITOR ?= 1
TEST_IDE ?= 1
CFLAGS ?= -O2 -g
CPPFLAGS ?=
LDFLAGS ?=
WARN = -Wall -Wextra -Wpedantic -Werror
COMMON = -std=c17 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 -DLUA_USE_APICHECK -pthread
INCLUDES = -I$(BUILD)/lua/src -Isrc -I$(BUILD)/include -I$(BUILD)/yaml/include
LIBS = -lm -pthread
LUA_NAMES = $(filter-out lua luac,$(basename $(notdir $(wildcard vendor/lua/5.5.1/src/*.c))))
LUA_OBJS = $(addprefix $(BUILD)/obj/lua/,$(addsuffix .o,$(LUA_NAMES)))
RUNTIME_NAMES = runtime main buffer/bytebuf net/reactor net/net message/codec loader/loader shared/shared log/log log/file_config conf/conf conf/yaml testing/runtime testing/loader testing/runner generation/generation execution/script diagnostics/profiler diagnostics/monitor diagnostics/report diagnostics/fault debugger/debugger compiler/compiler
RUNTIME_OBJS = $(addprefix $(BUILD)/obj/,$(addsuffix .o,$(RUNTIME_NAMES)))
YAML_NAMES = api reader scanner parser writer emitter loader dumper
YAML_OBJS = $(addprefix $(BUILD)/obj/yaml/,$(addsuffix .o,$(YAML_NAMES)))
LOCK_INPUTS = tools/prepare_lua.py vendor/lua/upstream.lock patches/lua/series.json $(wildcard patches/lua/backports/*.patch)
WS_COMPILER_CORE_ROOT = src/compiler/core
WS_SDK_INPUTS = tools/build_ws_language_sdk.py tools/build_lua_stubs.py tools/lua_api_types.json $(wildcard docs/api/data/*.json)

.PHONY: all prepare verify-vendor verify-compiler-core core-stdlib check-core-stdlib docs check-docs language-docs check-language-docs language-sdk check-language-sdk stubs check-stubs vscode-extension vscode-language-extension examples test-examples test test-unit test-runtime test-compiler test-monitor test-debugger test-ide test-upstream sanitize demo clean FORCE
all: $(BUILD)/bin/ws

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

$(BUILD)/include/ws_test_lua.h: lualib/ws/test.lua tools/embed_lua.py
	$(PYTHON) tools/embed_lua.py $< $@ ws_test_lua

$(BUILD)/include/ws_report_js.h: src/diagnostics/report.js tools/embed_lua.py
	$(PYTHON) tools/embed_lua.py $< $@ ws_report_js

$(BUILD)/include/ws_report_tools_lua.h: src/diagnostics/report_tools.lua tools/embed_lua.py
	$(PYTHON) tools/embed_lua.py $< $@ ws_report_tools_lua

$(BUILD)/obj/testing/runtime.o: $(BUILD)/include/ws_test_lua.h
$(BUILD)/obj/diagnostics/report.o: $(BUILD)/include/ws_report_js.h $(BUILD)/include/ws_report_tools_lua.h

$(BUILD)/obj/conf/conf.o: $(BUILD)/include/ws_conf_lua.h
$(BUILD)/obj/conf/yaml.o: $(BUILD)/yaml/.prepared

$(BUILD)/include/ws_compiler_bundle.h: tools/build_ws_compiler.py tools/build_ws_core_stdlib.lua $(BUILD)/tools/lua src/compiler/compiler.c src/compiler/compiler.h src/common/sha256.inc $(wildcard src/compiler/*.lua) src/compiler/core/ORIGIN.json src/compiler/core/LICENSE $(wildcard src/compiler/core/*.lua src/compiler/core/*/*.lua src/compiler/core/default/*.wd) $(WS_SDK_INPUTS) $(wildcard language/sdk/ws/*.wd) FORCE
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

$(BUILD)/bin/ws: $(RUNTIME_OBJS) $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LIBS) -o $@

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

$(BUILD)/tests/test_conf_native: tests/test_conf_native.c $(BUILD)/obj/conf/conf.o $(BUILD)/obj/conf/yaml.o $(BUILD)/obj/shared/shared.o $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_profiler: tests/test_profiler.c $(BUILD)/obj/diagnostics/profiler.o $(BUILD)/obj/message/codec.o $(BUILD)/obj/buffer/bytebuf.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_bytebuf: tests/test_bytebuf.c $(BUILD)/obj/buffer/bytebuf.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_codec_buffers: tests/test_codec_buffers.c $(BUILD)/obj/message/codec.o $(BUILD)/obj/buffer/bytebuf.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_reactor: tests/test_reactor.c $(BUILD)/obj/net/reactor.o
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_net_native: tests/test_net_native.c $(BUILD)/obj/net/net.o $(BUILD)/obj/net/reactor.o $(BUILD)/obj/buffer/bytebuf.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_runtime_faults: tests/test_runtime_faults.c $(filter-out $(BUILD)/obj/main.o,$(RUNTIME_OBJS)) $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

test-unit: $(BUILD)/tests/test_bytebuf $(BUILD)/tests/test_codec_buffers $(BUILD)/tests/test_reactor $(BUILD)/tests/test_net_native $(BUILD)/tools/lua $(BUILD)/tests/test_shared $(BUILD)/tests/test_loader $(BUILD)/tests/test_source_maps $(BUILD)/tests/test_log $(BUILD)/tests/test_conf_native $(BUILD)/tests/test_profiler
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
	$(PYTHON) tests/test_net.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_runtime.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_log.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_log_config.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_conf.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_conf_load.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_testing.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_testing_edges.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_faults.py --binary $(BUILD)/bin/ws --driver $(BUILD)/tests/test_runtime_faults
ifneq ($(TEST_MONITOR),0)
	$(MAKE) --no-print-directory test-monitor
endif

test-monitor: $(BUILD)/bin/ws $(BUILD)/tests/test_runtime_faults
	$(PYTHON) tests/test_monitor.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_log_admin.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_debugger.py --binary $(BUILD)/bin/ws

language-sdk:
	$(PYTHON) tools/build_ws_language_sdk.py

check-language-sdk:
	$(PYTHON) tools/build_ws_language_sdk.py --check

language-docs: check-language-sdk
	$(PYTHON) tools/build_ws_language_docs.py

check-language-docs: check-language-sdk
	$(PYTHON) tools/build_ws_language_docs.py --check

docs: language-docs
	$(PYTHON) tools/build_api_docs.py

check-docs: check-language-docs
	$(PYTHON) tools/build_api_docs.py --check

stubs: $(BUILD)/tools/lua
	$(PYTHON) tools/build_lua_stubs.py --lua $(BUILD)/tools/lua

check-stubs: $(BUILD)/tools/lua
	$(PYTHON) tools/build_lua_stubs.py --check --lua $(BUILD)/tools/lua

vscode-language-extension: check-language-sdk
	$(PYTHON) tools/package_ws_language.py --output $(BUILD)/extensions/ws-language-0.1.0.vsix

vscode-extension: vscode-language-extension
	$(PYTHON) tools/package_vscode_debug.py --output $(BUILD)/extensions/ws-lua-debug-0.1.0.vsix

test-compiler: $(BUILD)/bin/ws $(BUILD)/tools/lua check-language-sdk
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

test: verify-vendor verify-compiler-core check-docs check-stubs test-unit test-runtime test-compiler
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
	$(MAKE) BUILD=build/sanitize CFLAGS='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer' LDFLAGS='-fsanitize=address,undefined' test

examples: $(BUILD)/bin/ws
	$(PYTHON) tools/build_examples.py --binary $(BUILD)/bin/ws

test-examples: $(BUILD)/bin/ws
	$(PYTHON) tests/test_examples.py --binary $(BUILD)/bin/ws

demo: $(BUILD)/bin/ws examples
	$(BUILD)/bin/ws examples/demo/runtime.ws

clean:
	$(PYTHON) tools/clean.py '$(BUILD)'

FORCE:

-include $(wildcard $(BUILD)/obj/*.d $(BUILD)/obj/*/*.d)
