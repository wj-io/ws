# WS 编辑器声明

生成的 `.lua` 声明不纳入 Git；此 README 继续跟踪。运行 `make` 或 `make stubs` 生成编辑器声明，`make check-stubs` 检查本地产物是否与接口一致。

`stubs/ws/` 为 `require "ws.module"`、`ws.log`、`ws.conf`、`ws.shared` 和 `ws.test` 提供补全、参数提示和说明；`types.lua` 描述句柄、配置、回调和返回对象。声明只用于编辑器，不包含实际实现，也不改变 WS 的 Lua 加载与权限规则。`ws.test` 仍然只能用于 `ws test/bench`。

LuaLS 在项目根目录读取 `.luarc.json`，通过 `workspace.library = ["stubs"]` 识别这些定义，无须把目录加入运行时 `package.path`。建议使用支持 Lua 5.5 的 LuaLS（3.16.0 或更新版本）；仓库 `.vscode/extensions.json` 推荐 LuaLS。EmmyLua 用户把 `stubs/` 添加为项目的外部库，基础 `class/field/param/return/alias/fun` 注解可以复用；LuaCATS 与 EmmyLua 的高级注解语法并不完全兼容，此处避免依赖高级类型系统。

```lua
local module = require "ws.module"
local log = require "ws.log"

---@type WsModuleExports
return {
    init = function()
        log.info(nil, "module", module.self())
    end,
}
```

内容来自 `docs/api/data/*.json` 的功能说明，以及 `tools/lua_api_types.json` 的机器类型映射。新增 API 时同时更新这两处，再运行：

```sh
make stubs
make check-stubs
```

也可执行 `python3 tools/build_lua_stubs.py [--check] [--lua /path/to/lua]`。检查会比对实际导出函数、文档条目和声明清单，检测过期文件与未知类型，并通过内部 Lua 工具 `loadfile` 检查语法，不执行声明。可变参数、无环普通 table、只读共享视图等运行时语义仍以离线 API 文档为准；声明不会模拟编解码预算或添加类型强制检查。

依据：[LuaLS Definition Files](https://luals.github.io/wiki/definition-files/)、[LuaLS Annotations](https://luals.github.io/wiki/annotations/)、[LuaLS changelog](https://github.com/LuaLS/lua-language-server/blob/master/changelog.md)。
