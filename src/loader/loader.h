#ifndef WS_LOADER_H
#define WS_LOADER_H

#include <stddef.h>
#include <stdint.h>
#include "lua.h"

/* A loader owns one immutable source capture and belongs to one Lua VM.
 * Keep it alive until that VM (including its coroutines) has been closed.
 * The first implementation captures the whole configured source root.
 */
typedef struct WsLoader WsLoader;
typedef int (*WsNativeRequire)(lua_State *L, const char *name, void *context);

/* Immutable embedded-library provenance. Paths are unique virtual identities,
 * never filesystem capabilities. original/lines are either both present (WS)
 * or both absent (Lua identity mapping). A zero line means no source mapping.
 * All storage must remain valid until every attached VM has been closed. */
typedef struct WsLoaderLibrarySource {
    const char *chunk_tag;
    const char *path;
    const char *executable_path;
    const unsigned char *source;
    size_t source_size;
    const unsigned char *original;
    size_t original_size;
    const uint32_t *lines;
    size_t line_count;
} WsLoaderLibrarySource;
typedef const WsLoaderLibrarySource *(*WsLibrarySourceLookup)(
    const char *path_or_tag, void *context);
typedef int (*WsLibraryContains)(const char *name, void *context);
typedef int (*WsLibraryCaller)(lua_State *L);

WsLoader *ws_loader_create(const char *root, const char *definition,
                           char *error, size_t error_capacity);
/* Explicit generator environment: one .gen entry, ordinary same-owner/public
 * helpers, no test sources, generator imports or ws native modules. */
WsLoader *ws_loader_create_tool(const char *root,char *error,size_t error_capacity);
/* Standalone script environment: one ordinary/gen entry, the same restricted
 * imports and native API policy as the generator loader. Capture must already
 * contain package.wd metadata (the run compiler can synthesize a root public). */
WsLoader *ws_loader_create_script(const char *root,char *error,size_t error_capacity);
/* Read-only source-project metadata query. Returns 0 on success, 1 on failure.
 * Outputs are caller-owned buffers; public owner and root directory are "". */
int ws_loader_project_package(const char *project,const char *relative_ws,
                             char *owner,size_t owner_capacity,
                             char *package_directory,size_t directory_capacity,
                             char *error,size_t error_capacity);
void ws_loader_destroy(WsLoader *loader);
void ws_loader_set_native(WsLoader *loader, WsNativeRequire resolver,
                          void *context);
/* Optional trusted, statically registered per-VM libraries. The resolver has
 * the native resolver's contract (one pushed export if found, otherwise zero
 * and unchanged stack), and raises on denied/failed imports. It must enforce
 * its profile before returning cached exports. Embedded library callers may
 * import builtins/catalog entries, never fall through to project sources.
 * contains/source_lookup/is_caller must not execute Lua or allocate, and must
 * preserve the stack. The last hook also identifies native factory initialization,
 * whose Lua caller would otherwise incorrectly appear to be application code.
 * context and every source descriptor must outlive this loader and its VM. */
void ws_loader_set_library(WsLoader *loader, WsNativeRequire resolver,
                           WsLibraryContains contains,
                           WsLibrarySourceLookup source_lookup,
                           WsLibraryCaller is_caller, void *context);
/* Install the per-VM captured loader. Service VMs with package.searchers keep
 * native require and append a WS fallback searcher (idempotent per state).
 * Native loaded/preload/filesystem/C searchers retain Lua semantics and are
 * outside WS capture/ownership policy. Tool VMs or states without package use
 * the controlled require directly. Stack-neutral; may raise Lua allocation
 * errors and must run in a protected boundary. Loader must outlive the VM. */
void ws_loader_install(lua_State *L, WsLoader *loader);

/* Success pushes exactly one entry export. Failure pushes an error string.
 * Returns LUA_OK or a Lua error status. relative_path is source-root relative.
 * Entries must belong to loader's definition, and may not be public scripts.
 * The production loader rejects *_test.lua in both the captured relative path
 * and canonical target before compiling/executing or returning cached exports.
 * Its controlled require also reserves ws.test (TEST_MODE_REQUIRED) before
 * invoking a native resolver. The separately compiled test loader permits it.
 */
int ws_loader_load_entry(lua_State *L, WsLoader *loader,
                          const char *relative_path);

/* Internal management attachment. Must run on the target VM owner thread,
 * within a protected Lua boundary. anchor_entry is a private original entry
 * belonging to this loader definition. NULL anchor selects the low-privilege
 * native-module mode: builtins/linked libraries only, no project imports and
 * no fabricated package owner. tag is unique =ws.admin/<inc>/<request>.
 * code and WSMP1 metadata are copied/validated, then only a function is loaded
 * (never executed); returns Lua status with function or error on stack.
 * Success retains immutable source/code/maps until VM close and explicit
 * clear (or loader destruction), including escaped closures. Limits per VM:
 * 64 attachments/4MiB,
 * code<=256KiB/map<=1MiB. Failed Lua parsing rolls back the attachment. No
 * original capture bytes, source counts or entry enumeration are changed. */
int ws_loader_load_admin(lua_State *L,WsLoader *loader,const char *anchor_entry,
                          const char *tag,const char *code,size_t code_size,
                          const char *source_map,size_t source_map_size);

/* Owner-thread lifecycle hook, only AFTER lua_close and diagnostic observer
 * unregistration for the associated VM. Releases all management attachments
 * and resets their budget, preserving the immutable original capture. Calling
 * this while that VM or any of its closures can run is invalid. Borrowed
 * attachment metadata becomes invalid; old tags become unknown. NULL-safe,
 * free-only: no allocation, Lua access, or filesystem I/O. */
void ws_loader_clear_admin(WsLoader *loader);

const char *ws_loader_error(const WsLoader *loader);
const char *ws_loader_root(const WsLoader *loader);
/* Map an exact captured chunk tag to its source-root-relative filename.
 * Embedded libraries return their exact chunk tag to preserve identity across
 * project paths with identical virtual filenames. A project relative filename
 * colliding with such a tag likewise returns its own exact captured tag.
 * The borrowed string lives until loader destruction; NULL means unknown.
 * Read-only, does not allocate or call Lua. */
const char *ws_loader_source_path(const WsLoader *loader, const char *source_tag);
/* Immutable captured Lua source, by exact chunk tag or root-relative path;
 * registered embedded libraries additionally accept their virtual identities.
 * Borrowed bytes (not necessarily UTF-8), with explicit length; NULL and zero
 * length for unknown/declaration sources. No filesystem reads or Lua calls.
 * Valid until loader destruction. Never changes a source's import permission. */
const char *ws_loader_source_content(const WsLoader *loader, const char *path_or_tag,
                                      size_t *length);
size_t ws_loader_source_count(const WsLoader *loader);
size_t ws_loader_source_bytes(const WsLoader *loader);

/* Read-only WS provenance. All returned storage belongs to this loader's
 * immutable capture. These display identities never grant import permission.
 * Unknown lines map to zero. Legacy Lua sources retain their original path,
 * content and line numbers. No filesystem reads, allocation or Lua callbacks. */
const char *ws_loader_executable_path(const WsLoader *loader, const char *path_or_tag);
const char *ws_loader_display_path(const WsLoader *loader, const char *path_or_tag);
const char *ws_loader_display_relative(const WsLoader *loader, const char *path_or_tag);
const char *ws_loader_display_content(const WsLoader *loader, const char *path_or_tag, size_t *length);
int ws_loader_display_line(const WsLoader *loader, const char *path_or_tag, int generated_line);
int ws_loader_has_source_map(const WsLoader *loader, const char *path_or_tag);
int ws_loader_source_line_exists(const WsLoader *loader, const char *path_or_tag, int source_line);
int ws_loader_compiler_binding(const WsLoader *loader, const char *path_or_tag, int generated_line, const char *name);

/* Test planning metadata. Owner is borrowed until loader destruction; public,
 * declaration, missing and invalid paths have no private owner. Fingerprint is
 * a deterministic FNV-1a identity of the captured paths, declarations and bytes,
 * independent of the loader address and its definition. It is not a security
 * digest. Neither function executes Lua or reads the current filesystem. */
const char *ws_loader_source_owner(const WsLoader *loader, const char *relative_path);
uint64_t ws_loader_fingerprint(const WsLoader *loader);

/* Test-mode import override. Resolves the actual caller and source using normal
 * ownership rules before installing a VM-local replacement. Rejects native
 * ws.* names, nil replacements, cached imports and duplicate canonical sources.
 * Preserves the Lua stack and returns 0; raises a Lua error on failure. The
 * runtime must separately restrict this operation to unit-test setup. */
#ifdef WS_LOADER_TESTING
int ws_loader_mock_import(lua_State *L, WsLoader *loader, const char *name,
                          int replacement_index, int setup_allowed);
#endif

#endif
