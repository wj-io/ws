CC = cc
AR = ar
PYTHON = python3
BUILD ?= build
CFLAGS ?= -O2 -g
CPPFLAGS ?=
LDFLAGS ?=
WARN = -Wall -Wextra -Wpedantic -Werror
COMMON = -std=c17 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 -DLUA_USE_APICHECK -pthread
INCLUDES = -I$(BUILD)/lua/src -Isrc -I$(BUILD)/include
LIBS = -lm -pthread
LUA_NAMES = $(filter-out lua luac,$(basename $(notdir $(wildcard vendor/lua/5.5.1/src/*.c))))
LUA_OBJS = $(addprefix $(BUILD)/obj/lua/,$(addsuffix .o,$(LUA_NAMES)))
RUNTIME_NAMES = runtime main message/codec loader/loader shared/shared log/log
RUNTIME_OBJS = $(addprefix $(BUILD)/obj/,$(addsuffix .o,$(RUNTIME_NAMES)))
LOCK_INPUTS = tools/prepare_lua.py vendor/lua/upstream.lock patches/lua/series.json $(wildcard patches/lua/backports/*.patch)

.PHONY: all prepare verify-vendor docs check-docs test test-unit test-runtime test-upstream sanitize demo clean FORCE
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

$(BUILD)/bin/ws: $(RUNTIME_OBJS) $(BUILD)/lib/liblua.a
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

test-unit: $(BUILD)/tools/lua $(BUILD)/tests/test_shared $(BUILD)/tests/test_loader $(BUILD)/tests/test_log
	$(BUILD)/tests/test_shared
	$(BUILD)/tests/test_loader
	$(BUILD)/tests/test_log
	$(BUILD)/tools/lua tests/test_hot_model.lua
	$(BUILD)/tools/lua tests/test_upstream_fixes.lua

test-runtime: $(BUILD)/bin/ws
	$(PYTHON) tests/test_runtime.py --binary $(BUILD)/bin/ws
	$(PYTHON) tests/test_log.py --binary $(BUILD)/bin/ws

docs:
	$(PYTHON) tools/build_api_docs.py

check-docs:
	$(PYTHON) tools/build_api_docs.py --check

test: verify-vendor check-docs test-unit test-runtime

verify-vendor:
	$(PYTHON) tools/prepare_lua.py --verify-only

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
