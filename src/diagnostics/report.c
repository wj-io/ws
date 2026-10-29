#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif
#include "report.h"
#include "lauxlib.h"
#include "ws_report_js.h"
#include "ws_report_tools_lua.h"
#include "lualib.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

static bool make_directories(const char *path) {
    if (strlen(path) >= PATH_MAX) return false;
    char copy[PATH_MAX]; snprintf(copy, sizeof copy, "%s", path);
    for (char *p = copy + 1; *p; ++p) {
        if (*p == '/') {
            *p = 0;
            if (mkdir(copy, 0700) && errno != EEXIST) return false;
            struct stat st;
            if (stat(copy, &st) || !S_ISDIR(st.st_mode)) return false;
            *p = '/';
        }
    }
    if (mkdir(copy, 0700) && errno != EEXIST) return false;
    struct stat st;
    return !stat(copy, &st) && S_ISDIR(st.st_mode);
}

static size_t utf8_length(const unsigned char *s, size_t n) {
    if (!n) return 0;
    size_t count = s[0] >= 0xc2 && s[0] <= 0xdf ? 2 : s[0] >= 0xe0 && s[0] <= 0xef ? 3 : s[0] >= 0xf0 && s[0] <= 0xf4 ? 4 : 0;
    if (!count || n < count) return 0;
    for (size_t i = 1; i < count; ++i) if ((s[i] & 0xc0) != 0x80) return 0;
    if ((s[0] == 0xe0 && s[1] < 0xa0) || (s[0] == 0xed && s[1] >= 0xa0) ||
        (s[0] == 0xf0 && s[1] < 0x90) || (s[0] == 0xf4 && s[1] >= 0x90)) return 0;
    return count;
}

static void json_string(FILE *file, const char *s, size_t length) {
    fputc('"', file);
    for (size_t i = 0; i < length; ++i) {
        unsigned char ch = (unsigned char)s[i];
        switch (ch) {
        case '"': fputs("\\\"", file); break;
        case '\\': fputs("\\\\", file); break;
        case '\b': fputs("\\b", file); break;
        case '\f': fputs("\\f", file); break;
        case '\n': fputs("\\n", file); break;
        case '\r': fputs("\\r", file); break;
        case '\t': fputs("\\t", file); break;
        default:
            if (ch >= 128) {
                size_t count = utf8_length((const unsigned char *)s + i, length - i);
                if (count) { fwrite(s + i, 1, count, file); i += count - 1; }
                else fprintf(file, "\\u%04x", ch);
            }
            else if (ch < 32 || ch == 127 || ch == '<' || ch == '>' || ch == '&') fprintf(file, "\\u%04x", ch);
            else fputc(ch, file);
        }
    }
    fputc('"', file);
}

static bool table_is_array(lua_State *L, int index, size_t *length) {
    index = lua_absindex(L, index); *length = lua_rawlen(L, index);
    size_t count = 0; bool array = *length > 0;
    lua_pushnil(L);
    while (lua_next(L, index)) {
        if (!lua_isinteger(L, -2) || lua_tointeger(L, -2) < 1 || (uint64_t)lua_tointeger(L, -2) > *length) array = false;
        ++count; lua_pop(L, 1);
    }
    return array && count == *length;
}

static bool json_value_kind(FILE *file, lua_State *L, int index, unsigned depth, bool force_array) {
    if (depth > 48) return false;
    index = lua_absindex(L, index);
    switch (lua_type(L, index)) {
    case LUA_TNIL: fputs("null", file); break;
    case LUA_TBOOLEAN: fputs(lua_toboolean(L, index) ? "true" : "false", file); break;
    case LUA_TNUMBER:
        if (lua_isinteger(L, index)) fprintf(file, "%" LUA_INTEGER_FRMLEN "d", lua_tointeger(L, index));
        else { lua_Number n = lua_tonumber(L, index); if (!isfinite(n)) return false; fprintf(file, "%.17g", (double)n); }
        break;
    case LUA_TSTRING: { size_t n; const char *s = lua_tolstring(L, index, &n); json_string(file, s, n); break; }
    case LUA_TTABLE: {
        bool array_hint = force_array;
        if (lua_getmetatable(L, index)) {
            lua_pushliteral(L, "__json_null"); lua_rawget(L, -2); bool is_null = lua_toboolean(L, -1); lua_pop(L, 1);
            if (is_null) { lua_pop(L, 1); fputs("null", file); break; }
            lua_pushliteral(L, "__json_array"); lua_rawget(L, -2);
            if (lua_isboolean(L, -1)) array_hint = lua_toboolean(L, -1);
            lua_pop(L, 2);
        }
        size_t n; bool array = table_is_array(L, index, &n), comma = false;
        if (!n && array_hint) {
            lua_pushnil(L);
            bool empty = lua_next(L, index) == 0;
            if (!empty) lua_pop(L, 2);
            array = empty;
        }
        fputc(array ? '[' : '{', file);
        if (array) for (size_t i = 1; i <= n; ++i) {
            if (i > 1) fputc(',', file);
            lua_rawgeti(L, index, (lua_Integer)i);
            bool ok = json_value_kind(file, L, -1, depth + 1, true); lua_pop(L, 1);
            if (!ok) return false;
        } else {
            lua_pushnil(L);
            while (lua_next(L, index)) {
                if (comma) fputc(',', file);
                bool child_array = false;
                if (lua_type(L, -2) == LUA_TSTRING) {
                    size_t length; const char *key = lua_tolstring(L, -2, &length); json_string(file, key, length);
                    const char *arrays[] = {"results", "frames", "invocations", "traceEvents", "profiles", "samples", "weights", "events", "errors", "cases", "benchmarks", "batch_samples", "latency_samples_ns", NULL};
                    for (const char **a = arrays; *a; ++a) if (!strcmp(key, *a)) child_array = true;
                } else if (lua_isinteger(L, -2)) {
                    char key[32]; snprintf(key, sizeof key, "%" LUA_INTEGER_FRMLEN "d", lua_tointeger(L, -2)); json_string(file, key, strlen(key));
                } else { lua_pop(L, 2); return false; }
                fputc(':', file);
                if (!json_value_kind(file, L, -1, depth + 1, child_array)) { lua_pop(L, 2); return false; }
                comma = true; lua_pop(L, 1);
            }
        }
        fputc(array ? ']' : '}', file); break;
    }
    default: return false;
    }
    return !ferror(file);
}

static bool json_value(FILE *file, lua_State *L, int index, unsigned depth) {
    return json_value_kind(file, L, index, depth, false);
}

static FILE *create_file(const char *path) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
    if (fd < 0) return NULL;
    FILE *file = fdopen(fd, "wb");
    if (!file) close(fd);
    return file;
}

static bool write_json_file(lua_State *L, int value, const char *path) {
    FILE *file = create_file(path);
    if (!file) return false;
    bool ok = json_value(file, L, value, 0); fputc('\n', file);
    if (fclose(file)) ok = false;
    return ok;
}

static bool export_profile(lua_State *L, int profile, const char *directory, size_t index) {
    profile = lua_absindex(L, profile);
    char path[PATH_MAX];
    const char *subdirs[] = {"profiles", "exports"};
    for (size_t i = 0; i < 2; ++i) {
        int n = snprintf(path, sizeof path, "%s/%s", directory, subdirs[i]);
        if (n < 0 || n >= (int)sizeof path || !make_directories(path)) return false;
    }
    int n = snprintf(path, sizeof path, "%s/profiles/case-%zu.profile.json", directory, index);
    if (n < 0 || n >= (int)sizeof path || !write_json_file(L, profile, path)) return false;
    lua_getfield(L, profile, "speedscope");
    if (lua_istable(L, -1)) {
        n = snprintf(path, sizeof path, "%s/exports/case-%zu.speedscope.json", directory, index);
        if (n < 0 || n >= (int)sizeof path || !write_json_file(L, -1, path)) { lua_pop(L, 1); return false; }
    }
    lua_pop(L, 1);
    lua_getfield(L, profile, "traceEvents");
    if (lua_istable(L, -1)) {
        lua_newtable(L); lua_pushvalue(L, -2); lua_setfield(L, -2, "traceEvents");
        n = snprintf(path, sizeof path, "%s/exports/case-%zu.trace.json", directory, index);
        bool ok = n >= 0 && n < (int)sizeof path && write_json_file(L, -1, path);
        lua_pop(L, 2); if (!ok) return false;
    } else lua_pop(L, 1);
    return true;
}

static void html_text(FILE *file, const char *s, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c == '&') fputs("&amp;", file);
        else if (c == '<') fputs("&lt;", file);
        else if (c == '>') fputs("&gt;", file);
        else if (c == '"') fputs("&quot;", file);
        else if (!c) fputs("&#0;", file);
        else fputc(c, file);
    }
}

static void html_field(FILE *file, lua_State *L, int table, const char *key) {
    lua_getfield(L, table, key);
    size_t n; const char *s = lua_tolstring(L, -1, &n);
    if (s) html_text(file, s, n);
    lua_pop(L, 1);
}

static bool artifact_path(const char *path, size_t length) {
    if (!path || !length || path[0] == '/' || strlen(path) != length || strchr(path, ':') || strchr(path, '\\')) return false;
    const char *part = path;
    for (const char *s = path;; ++s) {
        if ((unsigned char)*s < 32 && *s) return false;
        if (*s == '/' || !*s) {
            size_t n = (size_t)(s - part);
            if (!n || (n == 1 && part[0] == '.') || (n == 2 && part[0] == '.' && part[1] == '.')) return false;
            if (!*s) return true;
            part = s + 1;
        }
    }
}

static void html_number(FILE *file, lua_State *L, int table, const char *key) {
    lua_getfield(L, table, key);
    if (lua_isnumber(L, -1) && isfinite((double)lua_tonumber(L, -1))) fprintf(file, "%.6g", (double)lua_tonumber(L, -1));
    else fputs("—", file);
    lua_pop(L, 1);
}

static void html_comparison(FILE *file, lua_State *L, int summary) {
    lua_getfield(L, summary, "comparison");
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return; }
    int comparison = lua_gettop(L);
    fputs("<section><h2>性能基线对比 · ", file); html_field(file, L, comparison, "status");
    fputs("</h2><p>正回归百分比表示变慢；无门禁预算时只展示差异，不代表性能达标。</p><div style=\"overflow:auto\"><table><tr><th>benchmark</th><th>状态</th><th>当前中位数 [min,max]</th><th>基线中位数 [min,max]</th><th>指标</th><th>回归 %</th><th>说明</th></tr>", file);
    lua_getfield(L, comparison, "items"); int items = lua_gettop(L);
    if (lua_istable(L, items)) for (size_t i = 1; i <= lua_rawlen(L, items); ++i) {
        lua_rawgeti(L, items, (lua_Integer)i); int item = lua_gettop(L);
        if (lua_istable(L, item)) {
            fputs("<tr><td>", file); html_field(file, L, item, "id"); fputs("</td><td>", file); html_field(file, L, item, "status");
            const char *sides[] = {"current", "baseline"};
            for (size_t j = 0; j < 2; ++j) {
                fputs("</td><td>", file); lua_getfield(L, item, sides[j]);
                if (lua_istable(L, -1)) {
                    html_number(file, L, -1, "median"); fputs(" [", file); html_number(file, L, -1, "minimum");
                    fputs(", ", file); html_number(file, L, -1, "maximum"); fputc(']', file);
                } else fputs("—", file);
                lua_pop(L, 1);
            }
            fputs("</td><td>", file); html_field(file, L, item, "metric"); fputs("</td><td>", file); html_number(file, L, item, "regression_percent");
            fputs("</td><td>", file); html_field(file, L, item, "reason"); fputs("</td></tr>", file);
        }
        lua_pop(L, 1);
    }
    fputs("</table></div></section>", file); lua_pop(L, 2);
}

int ws_report_write(lua_State *L, int summary, const char *directory) {
    summary = lua_absindex(L, summary);
    if (!make_directories(directory)) { fprintf(stderr, "REPORT_DIRECTORY: %s\n", strerror(errno)); return false; }
    char canonical[PATH_MAX];
    if (!realpath(directory, canonical)) return false;
    directory = canonical;
    char path[PATH_MAX]; int n = snprintf(path, sizeof path, "%s/summary.json", directory);
    if (n < 0 || n >= (int)sizeof path) return false;
    FILE *json = create_file(path);
    if (!json) return false;
    bool ok = json_value(json, L, summary, 0); fputc('\n', json);
    if (fclose(json)) ok = false;
    n = snprintf(path, sizeof path, "%s/index.html", directory);
    if (n < 0 || n >= (int)sizeof path) return false;
    FILE *html = create_file(path);
    if (!html) return false;
    fputs("<!doctype html><html lang=\"zh-CN\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>ws 测试报告</title><style>body{font:15px system-ui;max-width:1200px;margin:32px auto;padding:0 20px;color:#1d2939;background:#f8fafc}header{display:flex;justify-content:space-between}article{background:white;border:1px solid #d0d5dd;border-radius:10px;margin:12px 0;padding:16px}summary{cursor:pointer;font-weight:600}pre{white-space:pre-wrap;overflow-wrap:anywhere;background:#f2f4f7;padding:12px;border-radius:6px;max-height:500px;overflow:auto}.PASS,.MEASURED{color:#067647}.FAIL,.ERROR,.TIMEOUT,.CRASH,.LEAK{color:#b42318}.SKIP{color:#667085}small{color:#667085}input{font:inherit;padding:9px;width:min(500px,90%)}table{border-collapse:collapse}td,th{text-align:left;padding:5px 15px 5px 0}</style><header><h1>ws 测试报告</h1><a href=\"summary.json\">JSON</a></header><p>本地离线报告；所有时间单位均在指标中标明。</p><input id=\"search\" placeholder=\"筛选 module / 用例名称\" aria-label=\"筛选用例\"><main>", html);
    lua_getfield(L, summary, "source_run");
    if (lua_isstring(L, -1)) {
        fputs("<p class=\"muted\">本页由摘要重新生成，不复制完整 case/profile 文件；原始报告位置：", html);
        html_field(html, L, summary, "source_run"); fputs("。仅显示当前目录中实际存在的安全 artifact 链接。</p>", html);
    }
    lua_pop(L, 1);
    html_comparison(html, L, summary);
    lua_getfield(L, summary, "results"); int results = lua_gettop(L);
    for (size_t i = 1; i <= lua_rawlen(L, results); ++i) {
        lua_rawgeti(L, results, (lua_Integer)i); int item = lua_gettop(L);
        fputs("<article><details><summary><span class=\"", html); html_field(html, L, item, "status");
        fputs("\">", html); html_field(html, L, item, "status"); fputs("</span> · ", html); html_field(html, L, item, "id"); fputs("</summary><p><small>", html); html_field(html, L, item, "duration_ms"); fputs(" ms · phase=", html); html_field(html, L, item, "phase"); fputs("</small></p><pre>", html); html_field(html, L, item, "error"); fputs("</pre><details><summary>日志</summary><pre>", html); html_field(html, L, item, "log"); fputs("</pre></details><details><summary>结构化详情</summary><pre>", html);
        FILE *temporary = tmpfile();
        if (temporary) {
            if (json_value(temporary, L, item, 0) && !fflush(temporary) && !fseek(temporary, 0, SEEK_SET)) {
                char bytes[4096]; size_t count;
                while ((count = fread(bytes, 1, sizeof bytes, temporary))) html_text(html, bytes, count);
            }
            fclose(temporary);
        }
        fputs("</pre></details>", html);
        lua_getfield(L, item, "benchmark");
        if (lua_istable(L, -1)) {
            int benchmark = lua_gettop(L);
            fputs("<h3>基准测量 · ", html); html_field(html, L, benchmark, "kind"); fputs("</h3><table>", html);
            const char *metrics[][2] = {{"ns_per_op", "批次平均 ns/op"}, {"ops_per_second", "成功 ops/s"},
                                        {"operations", "完整操作数"}, {"errors", "失败数"},
                                        {"warmup_ms", "预热 ms"}, {"measure_ms", "目标测量 ms"},
                                        {"elapsed_ns", "实际观测 ns"}, {"late_completions", "窗口后完成数"},
                                        {"latency_p50_ns", "成功延迟 P50 ns"}, {"latency_p95_ns", "成功延迟 P95 ns"}, {"latency_p99_ns", "成功延迟 P99 ns"}};
            for (size_t j = 0; j < sizeof metrics / sizeof metrics[0]; ++j) {
                lua_getfield(L, benchmark, metrics[j][0]); bool present = lua_isnumber(L, -1); lua_pop(L, 1);
                if (!present) continue;
                fputs("<tr><th>", html); html_text(html, metrics[j][1], strlen(metrics[j][1])); fputs("</th><td>", html);
                html_number(html, L, benchmark, metrics[j][0]); fputs("</td></tr>", html);
            }
            fputs("</table><p class=\"muted\">批次平均值不是逐次调用 P99；采集模式与场景配置见结构化详情。</p>", html);
        }
        lua_pop(L, 1);
        lua_getfield(L, item, "artifact");
        if (lua_isstring(L, -1)) {
            size_t length; const char *artifact = lua_tolstring(L, -1, &length);
            char target[PATH_MAX]; struct stat exists;
            int target_length = snprintf(target, sizeof target, "%s/%s", directory, artifact);
            if (artifact_path(artifact, length) && target_length >= 0 && target_length < (int)sizeof target && !stat(target, &exists) && S_ISREG(exists.st_mode)) {
                fputs("<p><a href=\"", html); html_field(html, L, item, "artifact"); fputs("\">打开完整用例报告与性能图表</a></p>", html);
            }
        }
        lua_pop(L, 1);
        lua_getfield(L, item, "profile");
        if (lua_istable(L, -1)) {
            int profile = lua_gettop(L);
            if (!export_profile(L, profile, directory, i)) ok = false;
            fputs("<details class=\"profile\"><summary>性能图表 · ", html); html_field(html, L, profile, "status"); fputs("</summary><p>火焰图为 Lua 指令样本权重；运行时间与 CPU 分开。完整导出：", html);
            fprintf(html, "<a href=\"profiles/case-%zu.profile.json\">Profile JSON</a>", i);
            lua_getfield(L, profile, "traceEvents");
            if (lua_istable(L, -1)) fprintf(html, " · <a href=\"exports/case-%zu.trace.json\">Perfetto trace</a>", i);
            lua_pop(L, 1);
            lua_getfield(L, profile, "snapshot_omitted_for_memory");
            if (lua_toboolean(L, -1)) fputs(" · 内存保护已省略完整快照，以下图表可能未采集", html);
            lua_pop(L, 1);
            lua_getfield(L, profile, "speedscope");
            if (lua_istable(L, -1)) fprintf(html, " · <a href=\"exports/case-%zu.speedscope.json\">speedscope</a>", i);
            lua_pop(L, 1);
            fputs("</p><h3>函数观测排行</h3><div class=\"chart ranking\"></div><h3>Lua 指令采样火焰图</h3><div class=\"chart flame\"></div><h3>函数逐次耗时曲线</h3><div class=\"calls\"></div><h3>运行时时间线</h3><div class=\"chart timeline\"></div><script type=\"application/json\" class=\"profile-data\">", html);
            if (!json_value(html, L, profile, 0)) ok = false;
            fputs("</script></details>", html);
        }
        lua_pop(L, 1);
        fputs("</details></article>", html); lua_pop(L, 1);
    }
    lua_pop(L, 1);
    fputs("</main><style>.chart{overflow:auto;border:1px solid #eaecf0;padding:6px;margin:8px 0}.muted{color:#667085;font-size:13px}select{font:inherit;max-width:48%;margin:5px;padding:5px}.profile h3{margin-top:24px;font-size:16px}</style><script>", html);
    fputs((const char *)ws_report_js, html);
    fputs("</script></html>\n", html);
    if (fclose(html)) ok = false;
    return ok;
}

typedef struct ReportOptions {
    const char *run, *baseline, *directory, *variable;
    bool percent_set, absolute_set;
    double percent, absolute;
} ReportOptions;

static bool parse_threshold(const char *text, double *value) {
    char *end; errno = 0; double number = strtod(text, &end);
    if (errno || !*text || *end || !isfinite(number) || number < 0 || number > 1e18) return false;
    *value = number; return true;
}

static void report_usage(void) {
    puts("Usage: ws report RUN [--baseline BASE] [--report-dir DIR]\n"
         "       [--compare-variable code|runtime]\n"
         "       [--max-regression-percent N --min-regression-ns N]\n"
         "Without --report-dir, reports are read and summarized without writing files.");
}

static bool report_options(int argc, char **argv, ReportOptions *options) {
    *options = (ReportOptions){.variable = "code"};
    for (int i = 0; i < argc; ++i) {
        const char *argument = argv[i];
        if (!strcmp(argument, "--help") || !strcmp(argument, "-h")) { report_usage(); return false; }
        if (*argument != '-') {
            if (options->run) { fputs("only one report RUN is allowed\n", stderr); return false; }
            options->run = argument; continue;
        }
        if (i + 1 >= argc) { fprintf(stderr, "missing value for %s\n", argument); return false; }
        const char *value = argv[++i];
        if (!strcmp(argument, "--baseline")) options->baseline = value;
        else if (!strcmp(argument, "--report-dir")) options->directory = value;
        else if (!strcmp(argument, "--compare-variable")) options->variable = value;
        else if (!strcmp(argument, "--max-regression-percent")) {
            options->percent_set = parse_threshold(value, &options->percent);
            if (!options->percent_set) return false;
        } else if (!strcmp(argument, "--min-regression-ns")) {
            options->absolute_set = parse_threshold(value, &options->absolute);
            if (!options->absolute_set) return false;
        } else { fprintf(stderr, "unknown report option: %s\n", argument); return false; }
    }
    if (!options->run || (strcmp(options->variable, "code") && strcmp(options->variable, "runtime")) ||
        options->percent_set != options->absolute_set || (options->percent_set && !options->baseline)) {
        fputs("invalid report arguments; gate requires baseline and both thresholds\n", stderr); return false;
    }
    return true;
}

static int report_tools(lua_State *L) {
    if (luaL_loadbufferx(L, (const char *)ws_report_tools_lua, sizeof ws_report_tools_lua - 1,
                         "@builtin/ws/report_tools.lua", "t") != LUA_OK) return lua_error(L);
    lua_call(L, 0, 1);
    return lua_gettop(L);
}

static void read_report(lua_State *L, int tools, const char *path) {
    tools = lua_absindex(L, tools);
    char name[PATH_MAX]; struct stat st;
    if (stat(path, &st)) luaL_error(L, "REPORT_READ: %s", strerror(errno));
    int count = S_ISDIR(st.st_mode) ? snprintf(name, sizeof name, "%s/summary.json", path) : snprintf(name, sizeof name, "%s", path);
    if (count < 0 || count >= (int)sizeof name || stat(name, &st) || !S_ISREG(st.st_mode) || st.st_size < 0 || st.st_size > 16*1024*1024)
        luaL_error(L, "REPORT_READ: expected regular JSON file of at most 16MiB");
    size_t capacity = (size_t)st.st_size + 1;
    unsigned char *bytes = lua_newuserdatauv(L, capacity, 0);
    int fd = open(name, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) luaL_error(L, "REPORT_READ: %s", strerror(errno));
    size_t used = 0; bool ok = true;
    while (used < capacity) {
        ssize_t n = read(fd, bytes + used, capacity - used);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) { ok = false; break; }
        if (!n) break;
        used += (size_t)n;
    }
    if (close(fd)) ok = false;
    if (!ok || used >= capacity) luaL_error(L, "REPORT_READ: read failed or file changed");
    lua_getfield(L, tools, "decode"); lua_pushlstring(L, (const char *)bytes, used); lua_call(L, 1, 1);
    lua_remove(L, -2); /* input userdata */
    lua_getfield(L, tools, "validate"); lua_pushvalue(L, -2); lua_call(L, 1, 1); lua_pop(L, 1);
}

static int report_command(lua_State *L) {
    ReportOptions *options = lua_touserdata(L, 1);
    report_tools(L); int tools = lua_gettop(L);
    read_report(L, tools, options->run); int summary = lua_gettop(L);
    int exit_code = 0;
    if (options->baseline) {
        read_report(L, tools, options->baseline); int baseline = lua_gettop(L);
        lua_getfield(L, tools, "compare"); lua_pushvalue(L, summary); lua_pushvalue(L, baseline);
        lua_newtable(L);
        lua_pushstring(L, options->variable); lua_setfield(L, -2, "variable");
        lua_pushboolean(L, options->percent_set); lua_setfield(L, -2, "gate");
        lua_pushnumber(L, options->percent); lua_setfield(L, -2, "max_regression_percent");
        lua_pushnumber(L, options->absolute); lua_setfield(L, -2, "min_regression_ns");
        lua_call(L, 3, 1); int comparison = lua_gettop(L);
        lua_getfield(L, comparison, "status"); printf("Comparison: %s\n", lua_tostring(L, -1)); lua_pop(L, 1);
        lua_getfield(L, comparison, "exit_code"); exit_code = (int)lua_tointeger(L, -1); lua_pop(L, 1);
        lua_getfield(L, comparison, "items"); int items = lua_gettop(L);
        for (size_t i = 1; i <= lua_rawlen(L, items); ++i) {
            lua_rawgeti(L, items, (lua_Integer)i); int item = lua_gettop(L);
            lua_getfield(L, item, "id"); const char *id = lua_tostring(L, -1);
            lua_getfield(L, item, "status"); const char *status = lua_tostring(L, -1);
            printf("%-24s %s", status ? status : "UNKNOWN", id ? id : "unknown");
            lua_getfield(L, item, "regression_percent");
            if (lua_isnumber(L, -1)) printf(" regression=%+.3f%%", (double)lua_tonumber(L, -1));
            lua_pop(L, 1);
            lua_getfield(L, item, "reason"); if (lua_isstring(L, -1)) printf(" · %s", lua_tostring(L, -1)); lua_pop(L, 1);
            fputc('\n', stdout); lua_pop(L, 3);
        }
        lua_pop(L, 1);
        lua_pushvalue(L, comparison); lua_setfield(L, summary, "comparison");
        lua_pop(L, 2);
    } else {
        lua_getfield(L, tools, "validate"); lua_pushvalue(L, summary); lua_call(L, 1, 1);
        exit_code = lua_toboolean(L, -1) ? 1 : 0; lua_pop(L, 1);
        lua_getfield(L, summary, "results"); printf("Report: %zu results (no baseline comparison)\n", (size_t)lua_rawlen(L, -1)); lua_pop(L, 1);
    }
    if (options->directory) {
        lua_pushstring(L, options->run); lua_setfield(L, summary, "source_run");
        if (!ws_report_write(L, summary, options->directory)) return luaL_error(L, "REPORT_IO: could not write report");
        printf("Report: %s/index.html\n", options->directory);
    }
    lua_pushinteger(L, exit_code);
    return 1;
}

int ws_report_main(int argc, char **argv) {
    ReportOptions options;
    if (!report_options(argc, argv, &options)) {
        for (int i = 0; i < argc; ++i) if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) return 0;
        return 2;
    }
    lua_State *L = luaL_newstate();
    if (!L) return 2;
    luaL_openlibs(L);
    lua_pushcfunction(L, report_command); lua_pushlightuserdata(L, &options);
    int status = lua_pcall(L, 1, 1, 0), result = 2;
    if (status == LUA_OK) result = (int)lua_tointeger(L, -1);
    else fprintf(stderr, "%s\n", lua_tostring(L, -1) ? lua_tostring(L, -1) : "REPORT_ERROR");
    lua_close(L); return result;
}

