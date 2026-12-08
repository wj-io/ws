> 来源 `src/compiler/core/README.md`；SHA-256 `05b64c31870016664150c46baa3259048df3c5f8a1c8446ddb08cf1ce26a04c9`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# WS compiler core

This directory is the directly maintained implementation of the WS compiler
core, version 1.0.0. Its Lua files are canonical source: edit them here, review
the change, and run the WS compiler tests. Building WS does not invoke Teal,
compile a `.tl` source tree, or download compiler dependencies.

The initial fork came from Teal commit
`28b9e8148adf3aaec029c753c96034adcfd86c6b`. `ORIGIN.json` records its repository,
version, original file paths and original SHA-256 values. Those values describe
the imported originals; they do not freeze the current WS implementation.
Preserve the MIT notice in [LICENSE](LICENSE). New WS files can use an explicit
`{"origin":"ws"}` inventory entry rather than inventing an upstream checksum.

The private module namespace is `ws.compiler.core`; the root module lives in
`init.lua`. Submodules use the corresponding relative file path, such as
`ws.compiler.core.check.check`. The build embeds these modules into `ws`.
Production never uses this directory as a runtime filesystem search path.
`../core_bootstrap.lua` installs the same namespace for trusted local compiler
tests without changing `package.path`:

```lua
dofile("src/compiler/core_bootstrap.lua").install()
local core = require("ws.compiler.core")
local compiler = core.compiler({gen_target = "5.5", gen_compat = "off"})
local input = assert(compiler:input("local value: integer = 42", "example.ws"))
local module, errors = input:check()
assert(module and #errors.type_errors == 0)
```

`WS_COMPILER_CORE_ROOT` or the explicit `install(root)` argument can select a
different trusted working copy for tests. This loader is not a business module
loader or a permissions sandbox. In particular, the core's inherited low-level
file/loading APIs are private compiler utilities; application compilation goes
through `frontend.lua`, which replaces import resolution with its captured
snapshot and performs macro, source-role and package checks before parsing.

The standard type environment in `precompiled/default_env.lua` is generated Lua
data containing serialized type and binding objects, not bytecode or an external
compiler dependency. Its canonical declaration source is `default/prelude.wd`
and `default/stdlib.wd`. After editing these declarations, rebuild and verify it
with the internal Lua 5.5 interpreter:

```sh
BUILD_DIR=$(make -s print-build-dir)
"$BUILD_DIR/tools/lua" tools/build_ws_core_stdlib.lua
"$BUILD_DIR/tools/lua" tools/build_ws_core_stdlib.lua --check
```

The generator is maintained Lua source derived from the fork's serializer, with
its original provenance in `ORIGIN.json` and MIT notice in the tool. It constructs
the type environment using this core and emits deterministic data. This rebuild
does not load the previous generated environment; it also works if that cache
has been deleted or contains invalid Lua. `--check`
regenerates in memory and compares the complete bytes without writing files.
The generated header also records both declaration-source SHA-256 values so the
build can reject stale data before a Lua development tool is available. Review
and test representative standard-library calls whenever those types change.
The bundle and development bootstrap also expose these two `.wd` files as
trusted strings for explicit internal declaration-loading paths, including
`no_stdlib`; their contents are never executed as Lua modules.

The initial WS maintenance changes are the private namespace, WS version and
source extensions, builtin declaration paths, embedded declaration-data lookup,
and the surrounding snapshot front end and mapping-aware emitter. Parser,
checker, type relations, compatibility lowering and emission rules retain the
fork's existing language behavior. Historical internal `_tl_*` names and
existing `TEAL_*` warning codes remain for compatibility; the upstream identity
is provenance, not the active compiler dependency. All normal compilation and
test development uses the project's Lua 5.5 execution kernel.
