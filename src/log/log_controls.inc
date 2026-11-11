/* Private logger control plane. Included once by log.c so the bounded raw
 * renderer and output implementation remain shared with ordinary logging. */
#define LOG_LIMIT_FIELDS ((1u << 5) - 1)
#define LOG_RATE_FIELDS ((1u << 5) - 1)
#define LOG_ALL_FIELDS (C_ENABLED | C_LEVEL | C_FORMAT | C_OUTPUT | C_CONSOLE_ENABLED | C_CONSOLE_STREAM)
#define LOG_TEMP_META "ws.log.config_guard"

typedef struct ConfigGuard {
    WsLogger *logger;
    LogConfig *configs[4];
} ConfigGuard;

static uint64_t monotonic_ms(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) return 1;
    return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}

static uint64_t sat_add(uint64_t value, uint64_t add) {
    return UINT64_MAX - value < add ? UINT64_MAX : value + add;
}

static void config_release(LogConfig *config) {
    if (!config || --config->refs) return;
    close_output(&config->output);
    while (config->names) {
        NameConfig *entry = config->names;
        config->names = entry->next;
        close_output(&entry->output);
        free(entry);
    }
    free(config);
}

static LogConfig *config_new(bool defaults) {
    LogConfig *config = calloc(1, sizeof *config);
    if (!config) return NULL;
    config->refs = 1;
    if (defaults) {
        config->mask = LOG_ALL_FIELDS;
        config->limit_mask = LOG_LIMIT_FIELDS;
        config->rate_mask = LOG_RATE_FIELDS;
        config->enabled = true;
        config->level = 1;
        memcpy(config->format, default_format, sizeof default_format);
        config->limits = default_limits;
        config->rate = (RateConfig){false, 100, 200, 10000, 1024};
    }
    return config;
}

static LogConfig *config_clone(const LogConfig *source) {
    LogConfig *copy = malloc(sizeof *copy);
    if (!copy) return NULL;
    *copy = *source;
    copy->refs = 1;
    copy->output.stream = NULL;
    copy->names = NULL;
    copy->name_count = 0;
    NameConfig **tail = &copy->names;
    for (const NameConfig *entry = source->names; entry; entry = entry->next) {
        NameConfig *next = malloc(sizeof *next);
        if (!next) { config_release(copy); return NULL; }
        *next = *entry;
        next->output.stream = NULL;
        next->next = NULL;
        *tail = next;
        tail = &next->next;
        ++copy->name_count;
    }
    return copy;
}

static void guard_release(ConfigGuard *guard) {
    pthread_mutex_lock(&guard->logger->mutex);
    for (size_t i = 0; i < 4; ++i) {
        config_release(guard->configs[i]);
        guard->configs[i] = NULL;
    }
    pthread_mutex_unlock(&guard->logger->mutex);
}

static int config_guard_gc(lua_State *L) {
    ConfigGuard *guard = lua_touserdata(L, 1);
    if (guard && guard->logger) guard_release(guard);
    return 0;
}

/* Acquire resources only after the finalizer is installed. Any Lua allocation
 * failure during parsing/rendering then releases the generation eventually. */
static ConfigGuard *new_guard(lua_State *L, WsLogger *logger) {
    if (luaL_newmetatable(L, LOG_TEMP_META)) {
        lua_pushcfunction(L, config_guard_gc); lua_setfield(L, -2, "__gc");
        lua_pushliteral(L, "protected logger guard"); lua_setfield(L, -2, "__metatable");
    }
    ConfigGuard *guard = lua_newuserdatauv(L, sizeof *guard, 0);
    memset(guard, 0, sizeof *guard);
    guard->logger = logger;
    lua_pushvalue(L, -2); lua_setmetatable(L, -2);
    lua_remove(L, -2);
    return guard;
}

static bool config_merge(LogConfig *target, const LogConfig *patch) {
    target->mask &= ~patch->clear;
    if (patch->mask & C_ENABLED) target->enabled = patch->enabled;
    if (patch->mask & C_LEVEL) target->level = patch->level;
    if (patch->mask & C_FORMAT) memcpy(target->format, patch->format, sizeof target->format);
    if (patch->mask & C_OUTPUT) target->output = patch->output;
    if (patch->mask & C_CONSOLE_ENABLED) target->console_enabled = patch->console_enabled;
    if (patch->mask & C_CONSOLE_STREAM) target->console_stdout = patch->console_stdout;
    target->mask |= patch->mask;
    for (size_t i = 0; i < sizeof limit_specs / sizeof limit_specs[0]; ++i)
        if (patch->limit_mask & (1u << i)) {
            size_t *out = (size_t *)((unsigned char *)&target->limits + limit_specs[i].offset);
            const size_t *in = (const size_t *)((const unsigned char *)&patch->limits + limit_specs[i].offset);
            *out = *in;
        }
    target->limit_mask &= ~patch->limit_clear;
    target->limit_mask |= patch->limit_mask;
#define MERGE_RATE(bit, field) if (patch->rate_mask & (1u << bit)) target->rate.field = patch->rate.field
    MERGE_RATE(0, enabled); MERGE_RATE(1, rate); MERGE_RATE(2, burst);
    MERGE_RATE(3, summary_interval_ms); MERGE_RATE(4, max_sites);
#undef MERGE_RATE
    target->rate_mask |= patch->rate_mask;
    for (const NameConfig *in = patch->names; in; in = in->next) {
        NameConfig *out = ensure_name(target, in->name);
        if (!out) return false;
        out->mask &= ~in->clear;
        if (in->mask & N_ENABLED) out->enabled = in->enabled;
        if (in->mask & N_LEVEL) out->level = in->level;
        if (in->mask & N_RATE) out->rate_limit = in->rate_limit;
        if (in->mask & N_OUTPUT) { out->output = in->output; out->has_output = in->has_output; }
        out->mask |= in->mask;
    }
    NameConfig **link = &target->names;
    while (*link) {
        NameConfig *entry = *link;
        if (!entry->mask) {
            *link = entry->next;
            close_output(&entry->output);
            free(entry);
            --target->name_count;
        } else link = &entry->next;
    }
    return true;
}

static bool output_equal(const Output *a, const Output *b) {
    return a->kind == b->kind && a->stdout_stream == b->stdout_stream &&
           a->max_bytes == b->max_bytes && a->period == b->period &&
           a->max_files == b->max_files && a->max_age_days == b->max_age_days &&
           !strcmp(a->filename, b->filename);
}

/* Reuse an identical active sink. Its byte/rotation state then remains shared
 * with short-lived older generations that are still rendering a record. */
static bool prepare_output(LogConfig *config, const char *name, Output *output,
                           LogConfig *old, char *error, size_t capacity) {
    if (conflicts(config, name, output)) {
        snprintf(error, capacity, "LOG_ARGUMENT: output filename/archive family overlaps another log route");
        return false;
    }
    Output *previous = output == &config->output ? &old->output : selected_output(old, name);
    if (output->kind == OUT_FILE) {
        if (old->output.kind == OUT_FILE && !strcmp(old->output.filename, output->filename)) previous = &old->output;
        else for (NameConfig *entry = old->names; entry; entry = entry->next)
            if (entry->has_output && entry->output.kind == OUT_FILE && !strcmp(entry->output.filename, output->filename)) {
                previous = &entry->output;
                break;
            }
    }
    if ((output_equal(previous, output) ||
         (previous->kind == OUT_FILE && output->kind == OUT_FILE && !strcmp(previous->filename, output->filename))) && previous->stream) {
        output->stream = previous->stream;
        ++output->stream->refs;
    } else if (output->kind == OUT_FILE && !open_file(output, error, capacity)) return false;
    if (inode_conflicts(config, name, output)) {
        snprintf(error, capacity, "LOG_ARGUMENT: output file aliases another log route");
        return false;
    }
    return true;
}

static bool prepare_config(LogConfig *config, LogConfig *old, char *error, size_t capacity) {
    if (!prepare_output(config, "default", &config->output, old, error, capacity)) return false;
    for (NameConfig *entry = config->names; entry; entry = entry->next)
        if (entry->has_output && !prepare_output(config, entry->name, &entry->output, old, error, capacity)) return false;
    /* All destinations have been validated and preopened before committing.
     * Archive pruning is deferred to writes/rotation, avoiding partial deletions on
     * a later candidate failure. Precreated directories and empty files are not rolled back. */
    return true;
}

static void strict_keys(lua_State *L, int index, const char *const *keys, size_t count) {
    index = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, index)) {
        size_t length = 0;
        const char *key = lua_type(L, -2) == LUA_TSTRING ? lua_tolstring(L, -2, &length) : NULL;
        bool found = false;
        for (size_t i = 0; key && i < count; ++i)
            if (strlen(keys[i]) == length && !memcmp(keys[i], key, length)) { found = true; break; }
        if (!found) luaL_error(L, "LOG_ARGUMENT: unknown configuration field");
        lua_pop(L, 1);
    }
}

static bool boolean_value(lua_State *L, int index, const char *name) {
    if (lua_type(L, index) != LUA_TBOOLEAN) luaL_error(L, "LOG_ARGUMENT: %s must be boolean", name);
    return lua_toboolean(L, index);
}

static uint64_t integer_value(lua_State *L, int index, uint64_t minimum, uint64_t maximum, const char *name) {
    if (!lua_isinteger(L, index) || lua_tointeger(L, index) < 0 ||
        (uint64_t)lua_tointeger(L, index) < minimum || (uint64_t)lua_tointeger(L, index) > maximum)
        luaL_error(L, "LOG_ARGUMENT: %s is outside its integer range", name);
    return (uint64_t)lua_tointeger(L, index);
}

static const char *string_value(lua_State *L, int index, size_t maximum, const char *name) {
    size_t length = 0;
    const char *value = lua_type(L, index) == LUA_TSTRING ? lua_tolstring(L, index, &length) : NULL;
    if (!value || !length || length > maximum || memchr(value, 0, length))
        luaL_error(L, "LOG_ARGUMENT: invalid %s string", name);
    return value;
}

static void parse_output(lua_State *L, int index, Output *output) {
    static const char *const keys[] = {"type", "stream", "filename", "max_bytes", "interval", "max_files", "max_age_days"};
    if (!lua_istable(L, index)) luaL_error(L, "LOG_ARGUMENT: output must be a table");
    index = lua_absindex(L, index);
    strict_keys(L, index, keys, sizeof keys / sizeof keys[0]);
    raw_field(L, index, "type");
    const char *type = string_value(L, -1, 16, "output type");
    if (strcmp(type, "console") && strcmp(type, "file")) luaL_error(L, "LOG_ARGUMENT: output type must be console or file");
    output->kind = !strcmp(type, "file") ? OUT_FILE : OUT_CONSOLE;
    lua_pop(L, 1);
    raw_field(L, index, "stream");
    if (!lua_isnil(L, -1)) {
        const char *stream = string_value(L, -1, 16, "stream");
        if (output->kind != OUT_CONSOLE || (strcmp(stream, "stderr") && strcmp(stream, "stdout")))
            luaL_error(L, "LOG_ARGUMENT: console stream must be stderr or stdout");
        output->stdout_stream = !strcmp(stream, "stdout");
    }
    lua_pop(L, 1);
    raw_field(L, index, "filename");
    if (output->kind == OUT_FILE) {
        const char *filename = string_value(L, -1, PATH_MAX - 9, "filename");
        char error[512];
        if (!canonical_filename(filename, output->filename, sizeof output->filename, error, sizeof error)) luaL_error(L, "%s", error);
    } else if (!lua_isnil(L, -1)) luaL_error(L, "LOG_ARGUMENT: filename applies only to file output");
    lua_pop(L, 1);
    output->max_bytes = 10 * 1024 * 1024;
    output->max_files = 7;
    output->max_age_days = 0;
    output->next_cleanup_ms = 0;
    output->period = PERIOD_DAY;
    raw_field(L, index, "max_bytes");
    if (!lua_isnil(L, -1)) {
        if (output->kind != OUT_FILE) luaL_error(L, "LOG_ARGUMENT: max_bytes applies only to file output");
        output->max_bytes = (size_t)integer_value(L, -1, 0, SIZE_MAX, "max_bytes");
    }
    lua_pop(L, 1);
    raw_field(L, index, "max_files");
    if (!lua_isnil(L, -1)) {
        if (output->kind != OUT_FILE) luaL_error(L, "LOG_ARGUMENT: max_files applies only to file output");
        output->max_files = (unsigned)integer_value(L, -1, 0, 1000, "max_files");
    }
    lua_pop(L, 1);
    raw_field(L, index, "max_age_days");
    if (!lua_isnil(L, -1)) {
        if (output->kind != OUT_FILE) luaL_error(L, "LOG_ARGUMENT: max_age_days applies only to file output");
        output->max_age_days = (unsigned)integer_value(L, -1, 0, 36500, "max_age_days");
    }
    lua_pop(L, 1);
    raw_field(L, index, "interval");
    if (!lua_isnil(L, -1)) {
        if (output->kind != OUT_FILE) luaL_error(L, "LOG_ARGUMENT: interval applies only to file output");
        const char *interval = string_value(L, -1, 16, "interval");
        if (!strcmp(interval, "none")) output->period = PERIOD_NONE;
        else if (!strcmp(interval, "hour")) output->period = PERIOD_HOUR;
        else if (strcmp(interval, "day")) luaL_error(L, "LOG_ARGUMENT: interval must be none, hour, or day");
    }
    lua_pop(L, 1);
}

static void parse_limits(lua_State *L, int index, LogConfig *patch) {
    if (!lua_istable(L, index)) luaL_error(L, "LOG_ARGUMENT: limits must be a table");
    index = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, index)) {
        size_t length = 0;
        const char *key = lua_type(L, -2) == LUA_TSTRING ? lua_tolstring(L, -2, &length) : NULL;
        size_t i = 0;
        for (; i < sizeof limit_specs / sizeof limit_specs[0]; ++i)
            if (key && strlen(limit_specs[i].name) == length && !memcmp(key, limit_specs[i].name, length)) break;
        if (i == sizeof limit_specs / sizeof limit_specs[0]) luaL_error(L, "LOG_ARGUMENT: unknown rendering limit");
        size_t *field = (size_t *)((unsigned char *)&patch->limits + limit_specs[i].offset);
        *field = (size_t)integer_value(L, -1, limit_specs[i].minimum, limit_specs[i].maximum, limit_specs[i].name);
        patch->limit_mask |= 1u << i;
        lua_pop(L, 1);
    }
}

static void parse_rate(lua_State *L, int index, LogConfig *patch) {
    static const char *const keys[] = {"enabled", "rate", "burst", "summary_interval_ms", "max_sites"};
    if (!lua_istable(L, index)) luaL_error(L, "LOG_ARGUMENT: rate_limit must be a table");
    index = lua_absindex(L, index);
    strict_keys(L, index, keys, sizeof keys / sizeof keys[0]);
    for (unsigned i = 0; i < 5; ++i) {
        raw_field(L, index, keys[i]);
        if (!lua_isnil(L, -1)) {
            patch->rate_mask |= 1u << i;
            if (!i) patch->rate.enabled = boolean_value(L, -1, "rate_limit.enabled");
            else {
                unsigned value = (unsigned)integer_value(L, -1, i == 3 ? 100 : 1,
                    i == 3 ? 3600000 : i == 4 ? 4096 : 1000000, keys[i]);
                if (i == 1) patch->rate.rate = value;
                else if (i == 2) patch->rate.burst = value;
                else if (i == 3) patch->rate.summary_interval_ms = value;
                else patch->rate.max_sites = value;
            }
        }
        lua_pop(L, 1);
    }
}

static void parse_config(lua_State *L, int index, LogConfig *patch) {
    static const char *const keys[] = {"enabled", "level", "format", "output", "console", "limits", "rate_limit", "names", "config_version", "runtime_overrides"};
    if (!lua_istable(L, index)) luaL_error(L, "LOG_ARGUMENT: configuration must be a table");
    index = lua_absindex(L, index);
    strict_keys(L, index, keys, sizeof keys / sizeof keys[0]);
    raw_field(L, index, "enabled");
    if (!lua_isnil(L, -1)) { patch->enabled = boolean_value(L, -1, "enabled"); patch->mask |= C_ENABLED; }
    lua_pop(L, 1);
    raw_field(L, index, "level");
    if (!lua_isnil(L, -1)) { patch->level = check_level(L, -1); patch->mask |= C_LEVEL; }
    lua_pop(L, 1);
    raw_field(L, index, "format");
    if (!lua_isnil(L, -1)) {
        size_t length = 0;
        const char *format = lua_type(L, -1) == LUA_TSTRING ? lua_tolstring(L, -1, &length) : NULL;
        if (!format || length > LOG_FORMAT_MAX || memchr(format, 0, length) || !valid_format(format, length))
            luaL_error(L, "LOG_FORMAT: invalid format/token or format exceeds 8192 bytes");
        memcpy(patch->format, format, length); patch->format[length] = 0; patch->mask |= C_FORMAT;
    }
    lua_pop(L, 1);
    raw_field(L, index, "output");
    if (!lua_isnil(L, -1)) { parse_output(L, -1, &patch->output); patch->mask |= C_OUTPUT; }
    lua_pop(L, 1);
    raw_field(L, index, "console");
    if (!lua_isnil(L, -1)) {
        static const char *const console_keys[] = {"enabled", "stream"};
        if (!lua_istable(L, -1)) luaL_error(L, "LOG_ARGUMENT: console must be a table");
        int console = lua_gettop(L);
        strict_keys(L, console, console_keys, sizeof console_keys / sizeof console_keys[0]);
        raw_field(L, console, "enabled");
        if (!lua_isnil(L, -1)) {
            patch->console_enabled = boolean_value(L, -1, "console.enabled");
            patch->mask |= C_CONSOLE_ENABLED;
        }
        lua_pop(L, 1);
        raw_field(L, console, "stream");
        if (!lua_isnil(L, -1)) {
            const char *stream = string_value(L, -1, 16, "console.stream");
            if (strcmp(stream, "stdout") && strcmp(stream, "stderr"))
                luaL_error(L, "LOG_ARGUMENT: console.stream must be stdout or stderr");
            patch->console_stdout = !strcmp(stream, "stdout");
            patch->mask |= C_CONSOLE_STREAM;
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    raw_field(L, index, "limits");
    if (!lua_isnil(L, -1)) parse_limits(L, -1, patch);
    lua_pop(L, 1);
    raw_field(L, index, "rate_limit");
    if (!lua_isnil(L, -1)) parse_rate(L, -1, patch);
    lua_pop(L, 1);
    raw_field(L, index, "names");
    if (!lua_isnil(L, -1)) {
        if (!lua_istable(L, -1)) luaL_error(L, "LOG_ARGUMENT: names must be a table");
        int names = lua_gettop(L);
        lua_pushnil(L);
        while (lua_next(L, names)) {
            const char *name = check_name(L, -2);
            NameConfig *entry = ensure_name(patch, name);
            if (!entry) luaL_error(L, "OUT_OF_MEMORY: logger name configuration limit/allocation");
            static const char *const name_keys[] = {"enabled", "level", "output", "rate_limit"};
            if (!lua_istable(L, -1)) luaL_error(L, "LOG_ARGUMENT: name configuration must be a table");
            int table = lua_gettop(L);
            strict_keys(L, table, name_keys, sizeof name_keys / sizeof name_keys[0]);
            raw_field(L, table, "enabled");
            if (!lua_isnil(L, -1)) { entry->enabled = boolean_value(L, -1, "name.enabled"); entry->mask |= N_ENABLED; }
            lua_pop(L, 1);
            raw_field(L, table, "level");
            if (!lua_isnil(L, -1)) { entry->level = check_level(L, -1); entry->mask |= N_LEVEL; }
            lua_pop(L, 1);
            raw_field(L, table, "rate_limit");
            if (!lua_isnil(L, -1)) { entry->rate_limit = boolean_value(L, -1, "name.rate_limit"); entry->mask |= N_RATE; }
            lua_pop(L, 1);
            raw_field(L, table, "output");
            if (!lua_isnil(L, -1)) {
                entry->mask |= N_OUTPUT;
                if (lua_isboolean(L, -1) && !lua_toboolean(L, -1)) entry->has_output = false;
                else { parse_output(L, -1, &entry->output); entry->has_output = true; }
            }
            lua_pop(L, 2);
        }
    }
    lua_pop(L, 1);
}

static void clear_sites(WsLogger *logger) {
    RateSite *site = logger->all_sites;
    while (site) { RateSite *next = site->all_next; free(site->file); free(site); site = next; }
    logger->all_sites = NULL;
    memset(logger->sites, 0, sizeof logger->sites);
    memset(logger->overflow, 0, sizeof logger->overflow);
    logger->site_count = 0;
}

/* Retain a failed/disabled summary across token-policy changes. Retired sites
 * remain under the same hard 4096 allocation bound and block new site slots
 * until their summary is delivered; they are never a bypass bucket. */
static void reset_rate_sites(WsLogger *logger, uint64_t now) {
    memset(logger->sites, 0, sizeof logger->sites);
    RateSite **link = &logger->all_sites;
    logger->site_count = 0;
    while (*link) {
        RateSite *site = *link;
        if (!site->pending) {
            *link = site->all_next;
            free(site->file); free(site);
        } else {
            site->retired = true;
            site->next = NULL;
            ++logger->site_count;
            link = &site->all_next;
        }
    }
    for (unsigned i = 0; i < 4; ++i) {
        RateSite *site = &logger->overflow[i];
        if (!site->pending) memset(site, 0, sizeof *site);
        else { site->tokens = logger->active->rate.burst; site->updated = now; }
    }
}

static void tick_locked(WsLogger *logger, uint64_t now, bool force);
static void expire_mutes(WsLogger *logger, uint64_t now);

static bool commit_patch(WsLogger *logger, ConfigGuard *guard, const LogConfig *patch,
                         bool baseline, bool reset, char *error, size_t capacity) {
    pthread_mutex_lock(&logger->mutex);
    LogConfig *base = baseline ? config_new(true) : config_clone(logger->baseline);
    guard->configs[1] = base;
    LogConfig *overrides = reset ? config_new(false) : config_clone(logger->overrides);
    guard->configs[2] = overrides;
    bool ok = base && overrides;
    if (ok && patch) ok = config_merge(baseline ? base : overrides, patch);
    LogConfig *effective = ok ? config_clone(base) : NULL;
    guard->configs[3] = effective;
    if (ok) ok = effective && config_merge(effective, overrides);
    if (!ok) snprintf(error, capacity, "OUT_OF_MEMORY: logger configuration limit/allocation");
    if (ok) ok = prepare_config(effective, logger->active, error, capacity);
    if (ok) {
        /* Flush suppressed counters before changing token policy or deleting
         * destinations. This never extends runtime lifetime. */
        tick_locked(logger, monotonic_ms(), true);
        const RateConfig *a = &effective->rate, *b = &logger->active->rate;
        bool rate_changed = a->enabled != b->enabled || a->rate != b->rate || a->burst != b->burst ||
                            a->summary_interval_ms != b->summary_interval_ms || a->max_sites != b->max_sites;
        config_release(logger->active); config_release(logger->baseline); config_release(logger->overrides);
        logger->active = effective; logger->baseline = base; logger->overrides = overrides;
        guard->configs[1] = guard->configs[2] = guard->configs[3] = NULL;
        logger->version = sat_add(logger->version, 1);
        if (rate_changed) reset_rate_sites(logger, monotonic_ms());
    }
    pthread_mutex_unlock(&logger->mutex);
    return ok;
}

static int parse_config_protected(lua_State *L) {
    parse_config(L, 1, lua_touserdata(L, 2));
    return 0;
}

int ws_log_apply_config(lua_State *L, WsLogger *logger, int index, int baseline) {
    int original_top = lua_gettop(L);
    index = lua_absindex(L, index);
    ConfigGuard *guard = new_guard(L, logger);
    LogConfig *patch = config_new(false);
    guard->configs[0] = patch;
    if (!patch) return luaL_error(L, "OUT_OF_MEMORY: logger configuration");
    lua_pushcfunction(L, parse_config_protected);
    lua_pushvalue(L, index); lua_pushlightuserdata(L, patch);
    if (lua_pcall(L, 2, 0, 0) != LUA_OK) {
        guard_release(guard);
        return lua_error(L);
    }
    char error[512];
    bool ok = commit_patch(logger, guard, patch, baseline != 0, false, error, sizeof error);
    guard_release(guard);
    if (!ok) return luaL_error(L, "%s", error);
    lua_settop(L, original_top);
    lua_pushboolean(L, 1);
    return 1;
}

static void push_count(lua_State *L, uint64_t value) {
    lua_pushinteger(L, (lua_Integer)(value > (uint64_t)LUA_MAXINTEGER ? LUA_MAXINTEGER : value));
}

static void push_output(lua_State *L, const Output *output) {
    lua_createtable(L, 0, 6);
    lua_pushstring(L, output->kind == OUT_FILE ? "file" : "console"); lua_setfield(L, -2, "type");
    if (output->kind == OUT_CONSOLE) {
        lua_pushstring(L, output->stdout_stream ? "stdout" : "stderr"); lua_setfield(L, -2, "stream");
    } else {
        lua_pushstring(L, output->filename); lua_setfield(L, -2, "filename");
        push_count(L, output->max_bytes); lua_setfield(L, -2, "max_bytes");
        lua_pushinteger(L, output->max_files); lua_setfield(L, -2, "max_files");
        lua_pushinteger(L, output->max_age_days); lua_setfield(L, -2, "max_age_days");
        lua_pushstring(L, output->period == PERIOD_HOUR ? "hour" : output->period == PERIOD_DAY ? "day" : "none");
        lua_setfield(L, -2, "interval");
    }
}

static void push_config(lua_State *L, const LogConfig *config) {
    lua_createtable(L, 0, 7);
    if (config->mask & C_ENABLED) { lua_pushboolean(L, config->enabled); lua_setfield(L, -2, "enabled"); }
    if (config->mask & C_LEVEL) { lua_pushstring(L, levels[config->level]); lua_setfield(L, -2, "level"); }
    if (config->mask & C_FORMAT) { lua_pushstring(L, config->format); lua_setfield(L, -2, "format"); }
    if (config->mask & C_OUTPUT) { push_output(L, &config->output); lua_setfield(L, -2, "output"); }
    if (config->mask & (C_CONSOLE_ENABLED | C_CONSOLE_STREAM)) {
        lua_createtable(L, 0, 2);
        if (config->mask & C_CONSOLE_ENABLED) { lua_pushboolean(L, config->console_enabled); lua_setfield(L, -2, "enabled"); }
        if (config->mask & C_CONSOLE_STREAM) { lua_pushstring(L, config->console_stdout ? "stdout" : "stderr"); lua_setfield(L, -2, "stream"); }
        lua_setfield(L, -2, "console");
    }
    if (config->limit_mask) {
        lua_createtable(L, 0, 5);
        for (unsigned i = 0; i < 5; ++i) if (config->limit_mask & (1u << i)) {
            const size_t *value = (const size_t *)((const unsigned char *)&config->limits + limit_specs[i].offset);
            push_count(L, *value); lua_setfield(L, -2, limit_specs[i].name);
        }
        lua_setfield(L, -2, "limits");
    }
    if (config->rate_mask) {
        lua_createtable(L, 0, 5);
#define PUSH_RATE(bit, field) if (config->rate_mask & (1u << bit)) { lua_pushinteger(L, config->rate.field); lua_setfield(L, -2, #field); }
        if (config->rate_mask & 1) { lua_pushboolean(L, config->rate.enabled); lua_setfield(L, -2, "enabled"); }
        PUSH_RATE(1, rate); PUSH_RATE(2, burst); PUSH_RATE(3, summary_interval_ms); PUSH_RATE(4, max_sites);
#undef PUSH_RATE
        lua_setfield(L, -2, "rate_limit");
    }
    lua_newtable(L);
    for (NameConfig *entry = config->names; entry; entry = entry->next) if (entry->mask) {
        lua_createtable(L, 0, 4);
        if (entry->mask & N_ENABLED) { lua_pushboolean(L, entry->enabled); lua_setfield(L, -2, "enabled"); }
        if (entry->mask & N_LEVEL) { lua_pushstring(L, levels[entry->level]); lua_setfield(L, -2, "level"); }
        if (entry->mask & N_RATE) { lua_pushboolean(L, entry->rate_limit); lua_setfield(L, -2, "rate_limit"); }
        if (entry->mask & N_OUTPUT) {
            if (entry->has_output) push_output(L, &entry->output); else lua_pushboolean(L, 0);
            lua_setfield(L, -2, "output");
        }
        lua_setfield(L, -2, entry->name);
    }
    lua_setfield(L, -2, "names");
}

typedef struct ConfigView {
    const LogConfig *config, *overrides;
    uint64_t version;
} ConfigView;

static int push_config_protected(lua_State *L) {
    const ConfigView *view = lua_touserdata(L, 1);
    push_config(L, view->config);
    push_count(L, view->version); lua_setfield(L, -2, "config_version");
    push_config(L, view->overrides); lua_setfield(L, -2, "runtime_overrides");
    return 1;
}

int ws_log_push_config(lua_State *L, WsLogger *logger) {
    int original_top = lua_gettop(L);
    ConfigGuard *guard = new_guard(L, logger);
    pthread_mutex_lock(&logger->mutex);
    LogConfig *config = logger->active, *overrides = logger->overrides;
    ++config->refs; ++overrides->refs;
    guard->configs[0] = config; guard->configs[1] = overrides;
    uint64_t version = logger->version;
    pthread_mutex_unlock(&logger->mutex);
    ConfigView view = {config, overrides, version};
    lua_pushcfunction(L, push_config_protected); lua_pushlightuserdata(L, &view);
    int status = lua_pcall(L, 1, 1, 0);
    guard_release(guard);
    if (status != LUA_OK) return lua_error(L);
    lua_remove(L, original_top + 1);
    return 1;
}

int ws_log_push_state(lua_State *L, WsLogger *logger) {
    uint64_t version, emitted, filtered, suppressed, summaries, io_errors, overflow_count;
    size_t sites, mutes, max_sites;
    bool overrides;
    pthread_mutex_lock(&logger->mutex);
    expire_mutes(logger, monotonic_ms());
    version = logger->version; emitted = logger->emitted; filtered = logger->filtered;
    suppressed = logger->suppressed; summaries = logger->summaries;
    io_errors = logger->io_errors; overflow_count = logger->overflow_count;
    sites = logger->site_count; mutes = logger->mute_count; max_sites = logger->active->rate.max_sites;
    overrides = logger->overrides->mask || logger->overrides->limit_mask || logger->overrides->rate_mask;
    for (NameConfig *entry = logger->overrides->names; entry; entry = entry->next) overrides |= entry->mask != 0;
    pthread_mutex_unlock(&logger->mutex);
    lua_createtable(L, 0, 12);
#define STATE_COUNT(key, value) push_count(L, value); lua_setfield(L, -2, key)
    STATE_COUNT("config_version", version); STATE_COUNT("emitted", emitted); STATE_COUNT("filtered", filtered);
    STATE_COUNT("suppressed", suppressed); STATE_COUNT("summaries", summaries); STATE_COUNT("io_errors", io_errors);
    STATE_COUNT("overflow_count", overflow_count); STATE_COUNT("sites", sites); STATE_COUNT("max_sites", max_sites);
    STATE_COUNT("mutes", mutes);
#undef STATE_COUNT
    lua_pushboolean(L, overrides); lua_setfield(L, -2, "runtime_overrides");
    return 1;
}

static void expire_mutes(WsLogger *logger, uint64_t now) {
    MuteRule **link = &logger->mutes;
    while (*link) {
        MuteRule *rule = *link;
        if (rule->deadline <= now) { *link = rule->next; free(rule); --logger->mute_count; }
        else link = &rule->next;
    }
}

static bool muted(WsLogger *logger, const char *name, int level, const WsLogContext *context, uint64_t now) {
    expire_mutes(logger, now);
    for (MuteRule *rule = logger->mutes; rule; rule = rule->next) {
        if ((rule->mask & 1) && strcmp(rule->name, name)) continue;
        if ((rule->mask & 2) && strcmp(rule->module, context->moduleid)) continue;
        if ((rule->mask & 4) && strcmp(rule->file, context->file)) continue;
        if ((rule->mask & 8) && rule->line != context->line) continue;
        if ((rule->mask & 16) && rule->level != level) continue;
        return true;
    }
    return false;
}

static void parse_mute(lua_State *L, int index, MuteRule *rule) {
    static const char *const keys[] = {"name", "module", "file", "line", "level"};
    if (!lua_istable(L, index)) luaL_error(L, "LOG_ARGUMENT: mute rule must be a table");
    index = lua_absindex(L, index);
    strict_keys(L, index, keys, sizeof keys / sizeof keys[0]);
    for (unsigned i = 0; i < 5; ++i) {
        raw_field(L, index, keys[i]);
        if (!lua_isnil(L, -1)) {
            rule->mask |= 1u << i;
            if (i == 0) {
                const char *name = check_name(L, -1);
                memcpy(rule->name, name, strlen(name) + 1);
            } else if (i == 1 || i == 2) {
                char *out = i == 1 ? rule->module : rule->file;
                const char *value = string_value(L, -1, i == 1 ? LOG_MUTE_MODULE_MAX : PATH_MAX - 1, keys[i]);
                memcpy(out, value, strlen(value) + 1);
            } else if (i == 3) rule->line = (int)integer_value(L, -1, 1, INT_MAX, "line");
            else rule->level = check_level(L, -1);
        }
        lua_pop(L, 1);
    }
    /* The empty rule intentionally means all records for this duration. */
}

static int mute_rule(lua_State *L, WsLogger *logger, int index, int duration_index) {
    MuteRule parsed = {0};
    parse_mute(L, index, &parsed);
    uint64_t duration = integer_value(L, duration_index, 1, 86400000, "duration_ms");
    MuteRule *rule = malloc(sizeof *rule);
    if (!rule) return luaL_error(L, "OUT_OF_MEMORY: mute rule");
    *rule = parsed;
    pthread_mutex_lock(&logger->mutex);
    uint64_t now = monotonic_ms();
    expire_mutes(logger, now);
    bool ok = logger->mute_count < LOG_MUTE_MAX && logger->next_mute < (uint64_t)LUA_MAXINTEGER;
    if (ok) {
        rule->id = ++logger->next_mute;
        rule->deadline = sat_add(now, duration);
        rule->next = logger->mutes;
        logger->mutes = rule;
        ++logger->mute_count;
    }
    uint64_t id = ok ? rule->id : 0;
    pthread_mutex_unlock(&logger->mutex);
    if (!ok) { free(rule); return luaL_error(L, "LOG_LIMIT: at most 256 active mutes or mute IDs exhausted"); }
    /* Copy before any Lua operation: a finalizer can unmute this ID. */
    push_count(L, id);
    return 1;
}

static int unmute_rule(lua_State *L, WsLogger *logger, int index) {
    uint64_t id = integer_value(L, index, 1, LUA_MAXINTEGER, "mute id");
    pthread_mutex_lock(&logger->mutex);
    expire_mutes(logger, monotonic_ms());
    MuteRule **link = &logger->mutes;
    while (*link && (*link)->id != id) link = &(*link)->next;
    bool found = *link != NULL;
    if (found) { MuteRule *rule = *link; *link = rule->next; free(rule); --logger->mute_count; }
    pthread_mutex_unlock(&logger->mutex);
    lua_pushboolean(L, found);
    return 1;
}

static void push_mute(lua_State *L, const MuteRule *rule, uint64_t now) {
    lua_createtable(L, 0, 3);
    push_count(L, rule->id); lua_setfield(L, -2, "id");
    push_count(L, rule->deadline > now ? rule->deadline - now : 0); lua_setfield(L, -2, "remaining_ms");
    lua_createtable(L, 0, 5);
    if (rule->mask & 1) { lua_pushstring(L, rule->name); lua_setfield(L, -2, "name"); }
    if (rule->mask & 2) { lua_pushstring(L, rule->module); lua_setfield(L, -2, "module"); }
    if (rule->mask & 4) { lua_pushstring(L, rule->file); lua_setfield(L, -2, "file"); }
    if (rule->mask & 8) { lua_pushinteger(L, rule->line); lua_setfield(L, -2, "line"); }
    if (rule->mask & 16) { lua_pushstring(L, levels[rule->level]); lua_setfield(L, -2, "level"); }
    lua_setfield(L, -2, "rule");
}

static int list_mutes(lua_State *L, WsLogger *logger) {
    /* Lua owns this temporary snapshot, so allocation errors while building
     * the result cannot leak native memory or retain a mutex. */
    MuteRule *snapshot = lua_newuserdatauv(L, LOG_MUTE_MAX * sizeof *snapshot, 0);
    size_t count = 0;
    uint64_t now = monotonic_ms();
    pthread_mutex_lock(&logger->mutex);
    expire_mutes(logger, now);
    for (MuteRule *rule = logger->mutes; rule; rule = rule->next) snapshot[count++] = *rule;
    pthread_mutex_unlock(&logger->mutex);
    lua_createtable(L, (int)count, 0);
    for (size_t i = 0; i < count; ++i) { push_mute(L, &snapshot[i], now); lua_rawseti(L, -2, (lua_Integer)i + 1); }
    return 1;
}

static uint64_t site_hash(const char *name, const char *file, int line, int level) {
    uint64_t hash = UINT64_C(1469598103934665603);
    for (const unsigned char *p = (const unsigned char *)name; *p; ++p) hash = (hash ^ *p) * UINT64_C(1099511628211);
    hash = (hash ^ 0xff) * UINT64_C(1099511628211);
    for (const unsigned char *p = (const unsigned char *)file; *p; ++p) hash = (hash ^ *p) * UINT64_C(1099511628211);
    return (hash ^ (uint64_t)(unsigned)line * 17 ^ (unsigned)level) % LOG_SITE_SLOTS;
}

static Buffer summary_record(const RateSite *site, uint64_t count, uint64_t now) {
    Buffer record = {.limit = 2047};
    append_text(&record, "ws.log suppressed="); append_u64(&record, count);
    append_text(&record, " name="); append_escaped(&record, site->name, strlen(site->name), true);
    append_text(&record, " source="); append_escaped(&record, site->file, strlen(site->file), true);
    append_text(&record, ":"); append_u64(&record, site->line > 0 ? (uint64_t)site->line : 0);
    append_text(&record, " level="); append_text(&record, levels[site->level]);
    append_text(&record, " window_ms="); append_u64(&record, now >= site->first ? now - site->first : 0);
    append_text(&record, " overflow_count="); append_u64(&record, site->overflow ? count : 0);
    record.data[record.length++] = '\n';
    return record;
}

static void summary_site(WsLogger *logger, RateSite *site, uint64_t now, bool force) {
    if (!site->pending || (!force && now < site->deadline)) return;
    if (!switched_on(logger->active, site->name)) return;
    Output *primary = selected_output(logger->active, site->name);
    bool ok = true;
    char error[512];
    /* A completed destination must not receive the same summary again merely
     * because its peer failed. New suppressed counts are delivered as deltas. */
    if (site->primary_summary_sent < site->pending) {
        Buffer record = summary_record(site, site->pending - site->primary_summary_sent, now);
        if (write_output(primary, record.data, record.length, error, sizeof error))
            site->primary_summary_sent = site->pending;
        else ok = false;
    }
    if (console_mirror_needed(logger->active, primary)) {
        if (site->console_summary_sent < site->pending) {
            Buffer record = summary_record(site, site->pending - site->console_summary_sent, now);
            Output console = {.kind=OUT_CONSOLE, .stdout_stream=logger->active->console_stdout};
            if (write_output(&console, record.data, record.length, error, sizeof error))
                site->console_summary_sent = site->pending;
            else ok = false;
        }
    } else site->console_summary_sent = site->primary_summary_sent;
    if (ok) {
        logger->summaries = sat_add(logger->summaries, 1);
        site->pending = site->first = site->deadline = 0;
        site->primary_summary_sent = site->console_summary_sent = 0;
    } else {
        logger->io_errors = sat_add(logger->io_errors, 1);
        site->deadline = sat_add(now, logger->active->rate.summary_interval_ms);
    }
}

static void tick_locked(WsLogger *logger, uint64_t now, bool force) {
    expire_mutes(logger, now);
    for (RateSite *site = logger->all_sites; site; site = site->all_next) summary_site(logger, site, now, force);
    for (unsigned i = 0; i < 4; ++i) if (logger->overflow[i].file) summary_site(logger, &logger->overflow[i], now, force);
    RateSite **link = &logger->all_sites;
    while (*link) {
        RateSite *site = *link;
        if (site->retired && !site->pending) {
            *link = site->all_next; free(site->file); free(site); --logger->site_count;
        } else link = &site->all_next;
    }
}

void ws_log_tick(WsLogger *logger, uint64_t now_ms, int force) {
    if (!logger) return;
    if (!now_ms) now_ms = monotonic_ms();
    pthread_mutex_lock(&logger->mutex);
    tick_locked(logger, now_ms, force != 0);
    pthread_mutex_unlock(&logger->mutex);
}

uint64_t ws_log_next_deadline(WsLogger *logger) {
    if (!logger) return 0;
    uint64_t deadline = 0;
    pthread_mutex_lock(&logger->mutex);
#define EARLIER(value) do { uint64_t candidate = (value); if (candidate && (!deadline || candidate < deadline)) deadline = candidate; } while (0)
    for (MuteRule *rule = logger->mutes; rule; rule = rule->next) EARLIER(rule->deadline);
    for (RateSite *site = logger->all_sites; site; site = site->all_next)
        if (site->pending && switched_on(logger->active, site->name)) EARLIER(site->deadline);
    for (unsigned i = 0; i < 4; ++i)
        if (logger->overflow[i].pending && switched_on(logger->active, "default")) EARLIER(logger->overflow[i].deadline);
#undef EARLIER
    pthread_mutex_unlock(&logger->mutex);
    return deadline;
}

static bool flood_filtered(WsLogger *logger, const char *name, int level,
                            const WsLogContext *context, uint64_t now) {
    RateConfig *rate = &logger->active->rate;
    NameConfig *named = find_name(logger->active, name);
    if (!rate->enabled || (named && (named->mask & N_RATE) && !named->rate_limit)) return false;
    uint64_t hash = site_hash(name, context->file, context->line, level);
    RateSite *site = logger->sites[hash];
    while (site && (site->line != context->line || site->level != level ||
                   strcmp(site->name, name) || strcmp(site->file, context->file))) site = site->next;
    if (!site && logger->site_count < rate->max_sites && strlen(context->file) < PATH_MAX) {
        site = calloc(1, sizeof *site);
        if (site) site->file = strdup(context->file);
        if (site && !site->file) { free(site); site = NULL; }
        if (site) {
            memcpy(site->name, name, strlen(name) + 1);
            site->line = context->line; site->level = level;
            site->tokens = rate->burst; site->updated = now;
            site->next = logger->sites[hash]; logger->sites[hash] = site;
            site->all_next = logger->all_sites; logger->all_sites = site; ++logger->site_count;
        }
    }
    if (!site) {
        site = &logger->overflow[level];
        if (!site->file) {
            memcpy(site->name, "default", sizeof "default");
            site->file = "<overflow>"; site->level = level; site->overflow = true;
            site->tokens = rate->burst; site->updated = now;
        }
    }
    if (now > site->updated) {
        site->tokens = fmin(rate->burst, site->tokens + (double)(now - site->updated) * rate->rate / 1000.0);
        site->updated = now;
    }
    if (site->tokens >= 1) { site->tokens -= 1; return false; }
    site->pending = sat_add(site->pending, 1);
    if (!site->first) { site->first = now; site->deadline = sat_add(now, rate->summary_interval_ms); }
    logger->suppressed = sat_add(logger->suppressed, 1);
    if (site->overflow) logger->overflow_count = sat_add(logger->overflow_count, 1);
    summary_site(logger, site, now, false);
    return true;
}

typedef struct RenderCall {
    Binding *api;
    LogConfig *config;
    const char *name;
    int level;
    const WsLogContext *context;
} RenderCall;

static int render_record_protected(lua_State *L) {
    RenderCall *call = lua_touserdata(L, 1);
    Binding *api = call->api;
    LogConfig *config = call->config;
    const char *name = call->name;
    int level = call->level, count = lua_gettop(L);
    const WsLogContext *context = call->context;
    const RenderLimits *limits = &config->limits;
    char coroutine[64];
    coroutine_identity(L, context, coroutine, sizeof coroutine);
    Buffer fields = {.limit = limits->max_record_bytes - 1};
    Renderer renderer = {.L = L, .buffer = &fields, .limits = limits};
    bool render_fields = format_has_fields(config->format);
    for (int i = 2; render_fields && i <= count && !fields.truncated; i += 2) {
        if (renderer.nodes >= limits->max_nodes) {
            if (i != 2 && !renderer.exhausted) append_text(&fields, " ");
            node_limit(&renderer); break;
        }
        if (i != 2) append_text(&fields, " ");
        size_t length;
        const char *key = lua_tolstring(L, i, &length);
        append_limited_string(&fields, key, length, false, limits->max_string_bytes);
        append_text(&fields, "="); render_value(&renderer, i + 1, 0);
        if (renderer.exhausted) break;
    }
    Buffer record = {.limit = limits->max_record_bytes - 1};
    render_format(&renderer, &record, config->format, name, level, context, coroutine, &fields);
    record.data[record.length++] = '\n';
    char error[512];
    pthread_mutex_lock(&api->logger->mutex);
    bool ok = write_record(config, name, record.data, record.length, error, sizeof error);
    if (ok) api->logger->emitted = sat_add(api->logger->emitted, 1);
    else api->logger->io_errors = sat_add(api->logger->io_errors, 1);
    pthread_mutex_unlock(&api->logger->mutex);
    if (!ok) { lua_pushnil(L); lua_pushstring(L, error); return 2; }
    lua_pushboolean(L, 1);
    return 1;
}

static int log_write(lua_State *L) {
    Binding *api = binding(L);
    int level = (int)lua_tointeger(L, lua_upvalueindex(2));
    const char *borrowed_name = check_name(L, 1);
    char name[LOG_NAME_MAX + 1];
    memcpy(name, borrowed_name, strlen(borrowed_name) + 1);
    pthread_mutex_lock(&api->logger->mutex);
    bool emit = enabled(api->logger->active, name, level);
    if (!emit) api->logger->filtered = sat_add(api->logger->filtered, 1);
    pthread_mutex_unlock(&api->logger->mutex);
    if (!emit) { lua_pushboolean(L, 0); return 1; }
    WsLogContext context = {.moduleid = "<unknown>", .file = "<unknown>"};
    if (api->context_fn && !api->context_fn(L, api->context, &context))
        return luaL_error(L, "LOG_ARGUMENT: caller context unavailable");
    if (!context.moduleid) context.moduleid = "<unknown>";
    if (!context.file) context.file = "<unknown>";
    /* A generation ref must survive rendering allocations and Lua errors.
     * The guard is created first; it never retains borrowed context strings. */
    int count = lua_gettop(L);
    ConfigGuard *guard = new_guard(L, api->logger);
    pthread_mutex_lock(&api->logger->mutex);
    uint64_t now = monotonic_ms();
    emit = enabled(api->logger->active, name, level) && !muted(api->logger, name, level, &context, now);
    if (!emit) api->logger->filtered = sat_add(api->logger->filtered, 1);
    else emit = !flood_filtered(api->logger, name, level, &context, now);
    LogConfig *config = api->logger->active;
    if (emit) { ++config->refs; guard->configs[0] = config; }
    pthread_mutex_unlock(&api->logger->mutex);
    if (!emit) { lua_pushboolean(L, 0); return 1; }
    if (count > 0 && (count - 1) % 2) {
        guard_release(guard);
        return luaL_error(L, "LOG_ARGUMENT: expected field name/value pairs");
    }
    for (int i = 2; i <= count; i += 2) {
        size_t length = 0;
        const char *key = lua_type(L, i) == LUA_TSTRING ? lua_tolstring(L, i, &length) : NULL;
        if (!key || !length) {
            guard_release(guard);
            return luaL_error(L, "LOG_ARGUMENT: field names must be nonempty strings");
        }
    }
    if (count > INT_MAX - 4 || !lua_checkstack(L, count + 4)) {
        guard_release(guard);
        return luaL_error(L, "OUT_OF_MEMORY: logger rendering stack");
    }
    RenderCall call = {api, config, name, level, &context};
    int before = lua_gettop(L);
    lua_pushcfunction(L, render_record_protected);
    lua_pushlightuserdata(L, &call);
    for (int i = 2; i <= count; ++i) lua_pushvalue(L, i);
    int status = lua_pcall(L, count ? count : 1, LUA_MULTRET, 0);
    guard_release(guard);
    if (status != LUA_OK) return lua_error(L);
    return lua_gettop(L) - before;
}

static int api_configure(lua_State *L) {
    Binding *api = binding(L);
    return ws_log_apply_config(L, api->logger, 1, 0);
}
static int api_get_config(lua_State *L) { return ws_log_push_config(L, binding(L)->logger); }
static int api_status(lua_State *L) { return ws_log_push_state(L, binding(L)->logger); }
static int api_mute(lua_State *L) { return mute_rule(L, binding(L)->logger, 1, 2); }
static int api_unmute(lua_State *L) { return unmute_rule(L, binding(L)->logger, 1); }
static int api_list_mutes(lua_State *L) { return list_mutes(L, binding(L)->logger); }

static int api_reset(lua_State *L) {
    Binding *api = binding(L);
    ConfigGuard *guard = new_guard(L, api->logger);
    char error[512];
    bool ok = commit_patch(api->logger, guard, NULL, false, true, error, sizeof error);
    guard_release(guard);
    if (!ok) return luaL_error(L, "%s", error);
    lua_pushboolean(L, 1); return 1;
}

static int api_set_simple(lua_State *L, const char *field) {
    Binding *api = binding(L);
    lua_newtable(L);
    lua_pushvalue(L, 1); lua_setfield(L, -2, field);
    return ws_log_apply_config(L, api->logger, lua_gettop(L), 0);
}
static int api_set_format(lua_State *L) {
    if (lua_type(L, 1) != LUA_TSTRING) return luaL_error(L, "LOG_FORMAT: format must be a string");
    return api_set_simple(L, "format");
}
static int api_set_level(lua_State *L) { check_level(L, 1); return api_set_simple(L, "level"); }
static int api_set_enabled(lua_State *L) { boolean_value(L, 1, "enabled"); return api_set_simple(L, "enabled"); }

static int clear_override(lua_State *L, WsLogger *logger, const char *name, unsigned field, bool limits) {
    ConfigGuard *guard = new_guard(L, logger);
    guard->configs[0] = config_new(false);
    if (!guard->configs[0]) return luaL_error(L, "OUT_OF_MEMORY: logger configuration");
    if (name) {
        NameConfig *entry = ensure_name(guard->configs[0], name);
        if (!entry) return luaL_error(L, "OUT_OF_MEMORY: logger name configuration");
        entry->clear = field;
    } else guard->configs[0]->clear = field;
    if (limits) guard->configs[0]->limit_clear = LOG_LIMIT_FIELDS;
    char error[512];
    bool ok = commit_patch(logger, guard, guard->configs[0], false, false, error, sizeof error);
    guard_release(guard);
    if (!ok) return luaL_error(L, "%s", error);
    lua_pushboolean(L, 1); return 1;
}

static int api_set_name_field(lua_State *L, const char *field, unsigned bit) {
    Binding *api = binding(L);
    const char *borrowed = check_name(L, 1);
    char name[LOG_NAME_MAX + 1]; memcpy(name, borrowed, strlen(borrowed) + 1);
    if (lua_isnoneornil(L, 2)) return clear_override(L, api->logger, name, bit, false);
    if (bit == N_LEVEL) check_level(L, 2); else boolean_value(L, 2, field);
    lua_newtable(L); lua_newtable(L); lua_newtable(L);
    lua_pushvalue(L, 2); lua_setfield(L, -2, field);
    lua_setfield(L, -2, name); lua_setfield(L, -2, "names");
    return ws_log_apply_config(L, api->logger, lua_gettop(L), 0);
}
static int api_set_name_level(lua_State *L) { return api_set_name_field(L, "level", N_LEVEL); }
static int api_set_name_enabled(lua_State *L) { return api_set_name_field(L, "enabled", N_ENABLED); }

static int api_is_enabled(lua_State *L) {
    Binding *api = binding(L);
    const char *name = check_name(L, 1); int level = check_level(L, 2);
    pthread_mutex_lock(&api->logger->mutex);
    bool result = enabled(api->logger->active, name, level);
    pthread_mutex_unlock(&api->logger->mutex);
    lua_pushboolean(L, result); return 1;
}

static int api_set_limits(lua_State *L) {
    Binding *api = binding(L);
    if (lua_isnoneornil(L, 1)) return clear_override(L, api->logger, NULL, 0, true);
    return api_set_simple(L, "limits");
}
static int api_get_limits(lua_State *L) {
    Binding *api = binding(L);
    RenderLimits limits;
    pthread_mutex_lock(&api->logger->mutex); limits = api->logger->active->limits; pthread_mutex_unlock(&api->logger->mutex);
    lua_createtable(L, 0, 5);
    for (unsigned i = 0; i < 5; ++i) {
        const size_t *value = (const size_t *)((const unsigned char *)&limits + limit_specs[i].offset);
        push_count(L, *value); lua_setfield(L, -2, limit_specs[i].name);
    }
    return 1;
}

static int api_set_output(lua_State *L) {
    Binding *api = binding(L);
    const char *borrowed = check_name(L, 1);
    char name[LOG_NAME_MAX + 1]; memcpy(name, borrowed, strlen(borrowed) + 1);
    if (lua_isnoneornil(L, 2)) return clear_override(L, api->logger,
        !strcmp(name, "default") ? NULL : name, !strcmp(name, "default") ? C_OUTPUT : N_OUTPUT, false);
    lua_newtable(L);
    if (!strcmp(name, "default")) { lua_pushvalue(L, 2); lua_setfield(L, -2, "output"); }
    else {
        lua_newtable(L); lua_newtable(L); lua_pushvalue(L, 2); lua_setfield(L, -2, "output");
        lua_setfield(L, -2, name); lua_setfield(L, -2, "names");
    }
    return ws_log_apply_config(L, api->logger, lua_gettop(L), 0);
}

static int api_flush(lua_State *L) {
    Binding *api = binding(L);
    bool all = lua_gettop(L) == 0;
    const char *name = all ? "default" : check_name(L, 1);
    char error[512];
    pthread_mutex_lock(&api->logger->mutex);
    uint64_t previous_errors = api->logger->io_errors;
    tick_locked(api->logger, monotonic_ms(), true);
    bool summary_failed = api->logger->io_errors != previous_errors;
    bool ok;
    if (all) {
        ok = flush_output(&api->logger->active->output, error, sizeof error);
        for (NameConfig *entry = api->logger->active->names; entry; entry = entry->next)
            if (entry->has_output && !flush_output(&entry->output, error, sizeof error)) ok = false;
    } else ok = flush_output(selected_output(api->logger->active, name), error, sizeof error);
    if (ok && summary_failed) {
        ok = false; snprintf(error, sizeof error, "LOG_IO: suppressed summary output failed; inspect log.status().io_errors");
    }
    pthread_mutex_unlock(&api->logger->mutex);
    if (!ok) { lua_pushnil(L); lua_pushstring(L, error); return 2; }
    lua_pushboolean(L, 1); return 1;
}

WsLogger *ws_log_create(void) {
    WsLogger *logger = calloc(1, sizeof *logger);
    if (!logger) return NULL;
    if (pthread_mutex_init(&logger->mutex, NULL)) { free(logger); return NULL; }
    logger->active = config_new(true); logger->baseline = config_new(true); logger->overrides = config_new(false);
    if (!logger->active || !logger->baseline || !logger->overrides) {
        config_release(logger->active); config_release(logger->baseline); config_release(logger->overrides);
        pthread_mutex_destroy(&logger->mutex); free(logger); return NULL;
    }
    logger->version = 1;
    return logger;
}

void ws_log_destroy(WsLogger *logger) {
    if (!logger) return;
    ws_log_tick(logger, 0, 1);
    config_release(logger->active); config_release(logger->baseline); config_release(logger->overrides);
    clear_sites(logger);
    while (logger->mutes) { MuteRule *next = logger->mutes->next; free(logger->mutes); logger->mutes = next; }
    pthread_mutex_destroy(&logger->mutex); free(logger);
}

int ws_log_push_api(lua_State *L, WsLogger *logger, WsLogGuard guard,
                    WsLogContextFn context_fn, void *context) {
    static const luaL_Reg methods[] = {
        {"set_format", api_set_format}, {"set_level", api_set_level},
        {"set_name_level", api_set_name_level}, {"is_enabled", api_is_enabled},
        {"set_output", api_set_output}, {"flush", api_flush},
        {"set_limits", api_set_limits}, {"get_limits", api_get_limits},
        {"set_enabled", api_set_enabled}, {"set_name_enabled", api_set_name_enabled},
        {"configure", api_configure}, {"get_config", api_get_config}, {"status", api_status},
        {"reset", api_reset}, {"mute", api_mute}, {"unmute", api_unmute}, {"list_mutes", api_list_mutes},
        {"debug", log_write}, {"info", log_write}, {"warn", log_write}, {"error", log_write},
        {NULL, NULL}
    };
    lua_newtable(L);
    int table_index = lua_gettop(L);
    Binding *api = lua_newuserdatauv(L, sizeof *api, 0);
    *api = (Binding){logger, guard, context_fn, context};
    int api_index = lua_gettop(L);
    for (const luaL_Reg *method = methods; method->name; ++method) {
        lua_pushvalue(L, api_index); lua_pushcclosure(L, method->func, 1); lua_setfield(L, table_index, method->name);
    }
    for (int level = 0; level < 4; ++level) {
        lua_pushvalue(L, api_index); lua_pushinteger(L, level); lua_pushcclosure(L, log_write, 2);
        lua_setfield(L, table_index, levels[level]);
    }
    lua_pop(L, 1);
    return 1;
}

int ws_log_control(lua_State *L, WsLogger *logger, int index) {
    int original_top = lua_gettop(L);
    index = lua_absindex(L, index);
    if (!lua_istable(L, index)) return luaL_error(L, "LOG_ARGUMENT: control command must be a table");
    raw_field(L, index, "op");
    const char *borrowed = string_value(L, -1, 31, "op");
    char op[32]; memcpy(op, borrowed, strlen(borrowed) + 1); lua_pop(L, 1);
    /* Use the same registered validation/guard-free API as ordinary Lua. */
    ws_log_push_api(L, logger, NULL, NULL, NULL);
    int api = lua_gettop(L);
    raw_field(L, api, op);
    if (!lua_isfunction(L, -1)) return luaL_error(L, "LOG_ARGUMENT: unsupported log control operation");
    int nargs = 0;
#define ARG(key) do { raw_field(L, index, key); ++nargs; } while (0)
    if (!strcmp(op, "configure")) ARG("config");
    else if (!strcmp(op, "set_enabled")) ARG("enabled");
    else if (!strcmp(op, "set_level")) ARG("level");
    else if (!strcmp(op, "set_name_enabled")) { ARG("name"); ARG("enabled"); }
    else if (!strcmp(op, "set_name_level")) { ARG("name"); ARG("level"); }
    else if (!strcmp(op, "mute")) { ARG("rule"); ARG("duration_ms"); }
    else if (!strcmp(op, "unmute")) ARG("id");
    else if (strcmp(op, "get_config") && strcmp(op, "status") && strcmp(op, "reset") &&
             strcmp(op, "list_mutes") && strcmp(op, "flush"))
        return luaL_error(L, "LOG_ARGUMENT: unsupported log control operation");
#undef ARG
    int before = lua_gettop(L) - nargs - 1;
    lua_call(L, nargs, LUA_MULTRET);
    int results = lua_gettop(L) - before;
    if (results > 1 && lua_isnil(L, before + 1)) return luaL_error(L, "%s", lua_tostring(L, before + 2));
    lua_settop(L, before + 1);
    lua_createtable(L, 0, 2);
    lua_pushboolean(L, 1); lua_setfield(L, -2, "ok");
    lua_pushvalue(L, -2); lua_setfield(L, -2, "result");
    lua_replace(L, original_top + 1); lua_settop(L, original_top + 1);
    return 1;
}
