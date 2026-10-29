CC = cc
AR = ar
PYTHON = python3
BUILD ?= build
TEST_MONITOR ?= 1
CFLAGS ?= -O2 -g
CPPFLAGS ?=
LDFLAGS ?=
WARN = -Wall -Wextra -Wpedantic -Werror
COMMON = -std=c17 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 -DLUA_USE_APICHECK -pthread
INCLUDES = -I$(BUILD)/lua/src -Isrc -I$(BUILD)/include -I$(BUILD)/yaml/include
LIBS = -lm -pthread
LUA_NAMES = $(filter-out lua luac,$(basename $(notdir $(wildcard vendor/lua/5.5.1/src/*.c))))
LUA_OBJS = $(addprefix $(BUILD)/obj/lua/,$(addsuffix .o,$(LUA_NAMES)))
RUNTIME_NAMES = runtime main message/codec loader/loader shared/shared log/log conf/conf conf/yaml testing/runtime testing/loader testing/runner diagnostics/profiler diagnostics/monitor diagnostics/report
RUNTIME_OBJS = $(addprefix $(BUILD)/obj/,$(addsuffix .o,$(RUNTIME_NAMES)))
YAML_NAMES = api reader scanner parser writer emitter loader dumper
YAML_OBJS = $(addprefix $(BUILD)/obj/yaml/,$(addsuffix .o,$(YAML_NAMES)))
LOCK_INPUTS = tools/prepare_lua.py vendor/lua/upstream.lock patches/lua/series.json $(wildcard patches/lua/backports/*.patch)

.PHONY: all prepare verify-vendor docs check-docs test test-unit test-runtime test-monitor test-upstream sanitize demo clean FORCE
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

$(BUILD)/tests/test_log: tests/test_log.c $(BUILD)/obj/log/log.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_conf_native: tests/test_conf_native.c $(BUILD)/obj/conf/conf.o $(BUILD)/obj/conf/yaml.o $(BUILD)/obj/shared/shared.o $(BUILD)/lib/liblua.a $(BUILD)/lib/libyaml.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/tests/test_profiler: tests/test_profiler.c $(BUILD)/obj/diagnostics/profiler.o $(BUILD)/obj/message/codec.o $(BUILD)/lib/liblua.a
	@mkdir -p $(@D)
	$(CC) $(COMMON) $(CPPFLAGS) $(CFLAGS) $(WARN) $(INCLUDES) $(LDFLAGS) $^ $(LIBS) -o $@

test-unit: $(BUILD)/tools/lua $(BUILD)/tests/test_shared $(BUILD)/tests/test_loader $(BUILD)/tests/test_log $(BUILD)/tests/test_conf_native $(BUILD)/tests/test_profiler
	$(BUILD)/tests/test_shared
	$(BUILD)/tests/test_loader
	$(BUILD)/tests/test_log
	$(BUILD)/tests/test_conf_native
	$(BUILD)/tests/test_profiler
	$(BUILD)/tools/lua tests/test_hot_model.lua
	$(BUILD)/tools/lua tests/test_upstream_fixes.lua

test-runtime: $(BUILD)/bin/ws
	$(PYTHON) tests/test_runtime.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_log.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_conf.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_conf_load.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_testing.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_testing_edges.py --binary $(BUILD)/bin/ws
ifneq ($(TEST_MONITOR),0)
	$(MAKE) --no-print-directory test-monitor
endif

test-monitor: $(BUILD)/bin/ws
	$(PYTHON) tests/test_monitor.py --binary $(BUILD)/bin/ws

docs:
	$(PYTHON) tools/build_api_docs.py

check-docs:
	$(PYTHON) tools/build_api_docs.py --check

test: verify-vendor check-docs test-unit test-runtime

verify-vendor:
	$(PYTHON) tools/prepare_lua.py --verify-only
	$(PYTHON) tools/prepare_yaml.py --verify-only

test-upstream: $(BUILD)/tools/lua
	$(PYTHON) tools/run_upstream_tests.py --lua $(BUILD)/tools/lua

sanitize:
	$(MAKE) BUILD=build/sanitize CFLAGS='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer' LDFLAGS='-fsanitize=address,undefined' test

demo: $(BUILD)/bin/ws
	$(BUILD)/bin/ws examples/demo/runtime.lua

clean:
	$(PYTHON) tools/clean.py '$(BUILD)'

FORCE:

-include $(wildcard $(BUILD)/obj/*.d $(BUILD)/obj/*/*.d)
