> 来源 `lualib/README.md`；SHA-256 `e0cc5b226de0d72e45afb3a692d9f5e5898ccf272c115c08a934568d3121d491`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# 编译进 WS 的外部类库

每个扩展包在 `lualib` 下建立独立目录并提供 `library.json`。普通目录和现有
`lualib/ws` 内部源码不会因为出现在目录中就自动成为公共库。

类库在调用方 VM 内通过 `require("库名")` 使用，直接函数调用。它没有独立
module 名称、MQ 或自动重启策略；这些能力由 `modules/c`、`modules/ws` 中
通过 `module.load` 装载的具名 module 提供。

```json
{
  "format_version": 1,
  "id": "mycodec",
  "build": {
    "sources": ["src/binding.c"],
    "archives": ["lib/libcodec.a"],
    "include_dirs": ["include"],
    "cflags": [],
    "ldflags": [],
    "system_libraries": []
  },
  "exports": [
    {
      "name": "mycodec.core",
      "kind": "c",
      "entry": "luaopen_mycodec_core",
      "declaration": "types/core.wd"
    },
    {
      "name": "mycodec",
      "kind": "ws",
      "source": "src/mycodec.ws",
      "declaration": "types/mycodec.wd",
      "profiles": ["server", "test", "run", "gen"]
    }
  ]
}
```

路径相对于 `library.json` 所在目录，不能越出该目录。清单使用明确文件名，
不展开 shell 通配符或执行 shell 命令。C 入口必须是已链接的 `luaopen_*`
函数，采用当前 WS 内核的 `lua.h` / `lauxlib.h`，返回一个导出值。例如：

```c
#include "lua.h"
#include "lauxlib.h"

static int twice(lua_State *L) {
    lua_pushnumber(L, 2 * luaL_checknumber(L, 1));
    return 1;
}

int luaopen_mycodec_core(lua_State *L) {
    luaL_checkversion(L);
    static const luaL_Reg methods[] = {{"twice", twice}, {NULL, NULL}};
    luaL_newlib(L, methods);
    return 1;
}
```

对应声明必须真实描述接口：

```ws
local record Codec
   twice: function(value: number): number
end
return Codec
```

`kind="ws"` 在构建阶段由 WS 编译器检查并生成 Lua 后嵌入；`kind="lua"`
直接嵌入兼容源码，不能据此认为实现已经通过 WS 类型检查。`.wd` 是类型契约，
不会自动生成 C binding，也不证明 C/Lua 实现和声明一致。

`profiles` 可选值为 `server`、`test`、`run`、`gen`、`config`。省略时允许前
四种，配置求值需要显式加入 `config`。各库入口惰性初始化，每个 VM 分别缓存；
初始化不能挂起协程。初始化错误或循环依赖会报错。配置、脚本、生成工具没有
业务 module 的调度上下文，依赖这类能力的库应限制适用 profile。

库名不能覆盖 `ws.*`、标准库或另一个扩展。扩展源码不能作为路径进入业务
module 的私有目录。C binding 属于受信原生代码，可直接调用系统接口，
profile 只是宿主的装载规则，不是操作系统沙箱。C 全局/静态变量仍是进程共享的，
需要每 VM 隔离的状态应存于 userdata、闭包 upvalue 或 Lua registry。

```sh
make                         # 发现清单、生成/合并声明、编译并链接
make language-sdk            # 只更新声明和编辑器索引
make vscode-extension        # VSIX 自动包含同一批扩展声明
make test-lualib              # 类库构建、运行和发布回归
```

生成声明位于 `language/sdk`，不要手改；新增、修改、删除库后重新生成。
部署服务只需要对应构建的 `ws` 和业务产物；向开发者发布 SDK/VSIX 时应使用
同一次构建的声明。编译、检查和编辑器索引生成不执行类库入口。

静态归档必须是自包含的普通 `.a`，匹配目标平台、架构及当前 Lua/WS ABI，
不能再链接另一份 Lua；thin archive 需要先转换为普通归档。
升级内核或更改类库后需要重新构建并发布可执行文件，嵌入的 WS/Lua 源码也
绑定该构建版本。当前不支持独立在线替换这些类库；普通 userdata 也不会自动
获得跨 VM/MQ 传输能力。
