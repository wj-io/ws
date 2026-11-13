#ifndef WS_LANGUAGE_COMPILER_H
#define WS_LANGUAGE_COMPILER_H

#include "lua.h"
#include <stddef.h>
#include "cache/cache.h"

/* Arguments exclude "ws check" / "ws build". Compilation uses an isolated,
 * bounded Lua state and never executes application entry points. Return codes:
 * 0 accepted, 1 source diagnostics, 2 invocation/resource/I/O failure. */
int ws_compiler_main(int argc, char **argv, int build);
/* Append WS language/core identity and historical upstream provenance.
 * Core identity is independent of the Lua VM compiler ABI. */
void ws_compiler_print_version(void);
/* Load a trusted .ws configuration through an isolated bounded WS compiler,
 * or a legacy .lua file through Lua's text loader. Does not execute the chunk.
 * Returns Lua load status, leaving a function or error on the caller's stack.
 * This control-plane profile is not the strict business compilation profile. */
int ws_compiler_loadfile(lua_State *L, const char *path);
/* Isolated synchronous project build, no execution or console output.
 * profile is server/test/gen/run; entries are project-relative or contained absolute
 * paths. Returns 0 success, 1 source diagnostics, 2 infrastructure failure.
 * Success publishes out/current. Error text is written to the caller buffer. */
int ws_compiler_build_project(const char *project,const char *out,
                             const char *const *entries,size_t count,const char *profile,
                             char *error,size_t error_size);
/* As above, with an allocated existing-schema report for return 0 or 1.
 * Caller frees *report_json; return 2 leaves it NULL and reports error text. */
int ws_compiler_build_project_report(const char *project,const char *out,
                                    const char *const *entries,size_t count,const char *profile,
                                    char **report_json,size_t *report_size,
                                    char *error,size_t error_size);

/* Prepare a strict server entry from a single immutable source snapshot.
 * Owns no business VM; lease pins the exact immutable cache generation until
 * ws_cache_release. Returns0 success; out_root identifies internal code only. */
int ws_compiler_prepare_source(const char *project,const char *entry,WsCache *cache,
                               WsCacheLease **lease,char *out_root,size_t root_capacity,
                               char *error,size_t error_capacity);

/* Internal management snippet compiler. It never reads project files,
 * executes imports, or publishes artifacts. Dynamic globals/project imports
 * are runtime-checked; explicit/known SDK types are checked, but this is not
 * the full production type guarantee. Known SDK/function arity remains checked. name is a unique relative ordinary
 * .ws identity <=512 bytes; source <=64KiB. Compiler heap 128MiB, Lua-hook wall
 * budget 1000ms. Returns 0 success, 1 diagnostics, 2 resource/argument failure.
 * All result fields are malloc-owned; clear even on failure. Generated code
 * <=256KiB and WSMP1 map <=1MiB retain exact original bytes/lines/bindings. */
typedef struct WsAdminCompiled {
    unsigned char *code;
    size_t code_size;
    unsigned char *source_map;
    size_t source_map_size;
    char *diagnostics_json;
    size_t diagnostics_size;
} WsAdminCompiled;
int ws_compiler_compile_admin(const char *name,const char *source,size_t size,
                              WsAdminCompiled *out,char *error,size_t error_size);
void ws_compiler_admin_clear(WsAdminCompiled *result);

/* Pure lexical discovery; never executes source or commands. Source <=4MiB,
 * max4096 directives, isolated scanner VM <=64MiB/2s. Commands are raw bytes
 * without leading spaces/tabs or line endings, borrowed until callback returns.
 * callback returns0 to continue, nonzero to stop/fail; callback may fill error.
 * API returns0 success or1 for invalid input/resource/callback failure. */
typedef int (*WsGenDirectiveCallback)(void *context,unsigned line,const char *command,size_t size);
int ws_compiler_scan_gen_directives(const char *source,size_t size,
                                    WsGenDirectiveCallback callback,void *context,
                                    char *error,size_t error_size);

#endif
