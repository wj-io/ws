> 来源 `modules/c/redis/README.md`；SHA-256 `4e7d83fd1309e3d21ed14f8d62ed31b3556519a2e57df84229689b3c0c1a8fa8`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# ws.redis（原生 module）

Redis 连接池与 worker 线程封装，底层使用 libvalkey。运行在独立原生 module 中，
通过内部 MQ 调用。

## 依赖

- libvalkey 动态库：`libvalkey.0.dylib` / `libvalkey.so.0`
- 构建时设置 `LIBVALKEY_PREFIX=/path/to/libvalkey`，默认尝试
  `/opt/homebrew/opt/libvalkey`、`/usr/local/opt/libvalkey`、`/usr/local`

源码构建示例：

```sh
curl -L -o libvalkey.tar.gz https://github.com/valkey-io/libvalkey/archive/refs/heads/main.tar.gz
tar xzf libvalkey.tar.gz
cd libvalkey-main
make -j4 PREFIX=/opt/homebrew/opt/libvalkey
make install PREFIX=/opt/homebrew/opt/libvalkey
```

## 构建

```
build/<platform>/modules/c/redis/module.dylib   # macOS
build/<platform>/modules/c/redis/module.so      # Linux
```

## 配置与加载

```ini
[redis]
host=cache.example.com
port=6379
username=
password=${REDIS_PASSWORD}
mode=standalone
protocol=3
database=0
pool_max=16
pool_reset_on_release=true
```

Cluster：

```ini
[redis]
mode=cluster
initial_nodes=10.0.0.1:6379,10.0.0.2:6379
```

```lua
return {
  conf_files={"database.ini"},
  modules={
    ["ws.redis"]={native_library="modules/c/redis/module.dylib",multiple=true},
  },
  start={{name="ws.redis"}},
}
```

业务调用：

```lua
local module = require "ws.module"
local value, err = module.call("ws.redis", "lua", "command", "GET", {"k"})
if value == nil and err then error(err) end
```

## 能力与限制

- 支持 `command` / `ping` / `stats` / `close`。
> 第一版每个实例使用一个 worker 和一条活动连接；同一实例内的命令串行。需要并发时
> 请使用 `multiple=true` 并在运行时启动多个实例（例如 `ws.mysql#1`、`ws.mysql#2`）。
> `pool_max` 目前作为配置上界保留，多 worker 池在后续版本实现。

- `command(name, args?)`，参数元素支持 string/integer/boolean。
- standalone 使用 `valkeyContext`；cluster 使用 `valkeyClusterContext`，
  slot/redirect 由 libvalkey 处理。
- RESP2/RESP3；`protocol=3` 时连接后发送 `HELLO 3`。
- `RESET` 会清除认证/RESP 版本/db，归还前默认重新 `AUTH`/`HELLO`/`SELECT`。
- 第一版未提供专用 pipeline/pub-sub API；需要时使用独立实例。
- 依赖动态库；部署时需保证 `libvalkey` 可加载。
