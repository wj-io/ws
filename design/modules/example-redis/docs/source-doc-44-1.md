> 来源 `examples/redis/README.md`；SHA-256 `029fe930816ec7801374b35b05b6b0cda38391c73e039685c95c98ede8a27e86`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# Redis Web 示例

本例启动一个本地 Web 控制台：

- 浏览器填写 Redis/Valkey 连接信息；
- 通过 `ws.redis` 原生 module 测试连接、执行命令；
- 显示命令回复和连接池统计。

`ws.redis` 使用 libvalkey，连接池和 worker 位于独立原生 module 中。

## 前置条件

- 已构建 `ws`：`make`
- 已安装 libvalkey 动态库
- 可访问的 Redis/Valkey 服务

libvalkey 可用源码构建：

```sh
curl -L -o libvalkey.tar.gz https://github.com/valkey-io/libvalkey/archive/refs/heads/main.tar.gz
tar xzf libvalkey.tar.gz
cd libvalkey-main
make -j4 PREFIX=/opt/homebrew/opt/libvalkey
make install PREFIX=/opt/homebrew/opt/libvalkey
```

## 构建与运行

```sh
WS=$(make -s print-ws-path)
make
python3 tools/build_examples.py --only redis
"$WS" examples/redis/runtime.ws
```

浏览器打开：

```
http://127.0.0.1:8082/
```

业务源码构建到 `modules/.ws-build/current`；`runtime.ws` 的
`source_root="modules"` 由运行时自动解析到该构建代。`ws.redis` 是系统原生
module，宿主从可执行文件旁的 `modules/c/redis/module.dylib`（Linux 为
`.so`）装载，runtime 不需要 `native_library` 定义。


## 配置优先级

每个实例可指定配置段：`module.load("ws.redis",{args={section="app_redis"}})`；
默认读取 `[redis]`。`configure` 不能切换段，需要不同段时请新建实例。


- `database.ini` 只在原生 module `init` 时读取一次；修改后必须重启示例进程。
- 页面加载时通过 `GET /api/config` 读取当前 module 配置并填充表单；
  密码输入框留空表示沿用 `database.ini` 中的密码。
- 提交时只发送非空字段，空字段保留 module 当前值；填写的字段会覆盖当前配置。
- 修改 `database.ini` 后请重启示例并刷新页面，否则运行中的 module 仍使用旧配置。

## 使用

1. 填写 host/port/username/password/database；
2. 选择 `standalone` 或 `cluster`；Cluster 时填写 initial nodes，例如
   `10.0.0.1:6379,10.0.0.2:6379`；
3. 选择 RESP3/RESP2；
4. 点击“测试连接”；
5. 输入命令名和参数 JSON 数组，例如：

| Command | Args |
|---|---|
| `PING` | `[]` |
| `SET` | `["ws:example:key","value"]` |
| `GET` | `["ws:example:key"]` |
| `DEL` | `["ws:example:key"]` |
| `INCR` | `["ws:counter"]` |
| `HGETALL` | `["ws:hash"]` |

点击“执行命令”，回复以 JSON 显示；点击“连接池统计”查看计数。系统 catalog
已把 `ws.redis` 的内部 MQ 设为 16 MiB、单条 payload 设为 8 MiB。但
`module.call` 的返回值是在调用方 VM 中编码的，所以示例给 `app` 定义设置了
`max_payload_bytes=8388608`；业务 module 若保持默认 64 KiB，大回复会返回
`BAD_PAYLOAD: size limit exceeded`。

## 高层 API

常用操作不需要手写命令名和参数数组：

```lua
local redis = module.load("ws.redis")

module.call(redis, "lua", "set", "user:1", {
   type="binary", value="\0\1\2",
}, {ex=60})

local value = module.call(redis, "lua", "get", "user:1")

module.call(redis, "lua", "hset", "user:1", {
   {field="name", value="alice"},
   {field="avatar", value={type="binary", value="\0\1"}},
})
local pairs = module.call(redis, "lua", "hgetall", "user:1")

module.call(redis, "lua", "lpush", "queue", {"a", "b"})
module.call(redis, "lua", "zadd", "rank", {
   {score=1.5, member="alice"},
})
```

`hgetall` 返回 `{field=,value=}` 数组，二进制字段名不会作为 Lua 表 key 被截断。
未封装的操作继续使用 `command`。

协议说明：standalone 支持 RESP2/RESP3，`protocol=3` 会发送 `HELLO 3`；
RESP3 需要 Redis/Valkey 6.0+。Cluster 当前固定使用 RESP2。

`hset` 支持直接携带字段 TTL：

```lua
local n = module.call(redis, "lua", "hset", "session:1", {
   {field="user", value="alice"},
   {field="data", value={type="binary", value="\0\1"}, ttl=120},
}, {ttl=60})

local one = module.call(redis, "lua", "hget", "session:1", "user", {with_ttl=true})
local all = module.call(redis, "lua", "hgetall", "session:1", {with_ttl=true})
```

字段自身 `ttl` 优先于 options 默认值。读取返回 `ttl`；`-1` 表示无过期，`-2` 表示缺失。
`get` 也支持 `{with_ttl=true}`。

也可以手动使用字段级 TTL 命令（Redis 7.4+）：

```lua
module.call(redis, "lua", "hexpire", "session:1", 3600, {"user", "data"})
local ttls = module.call(redis, "lua", "httl", "session:1", {"user", "data"})
module.call(redis, "lua", "hpersist", "session:1", {"data"})
```

返回数组与字段顺序对应：`1` 已设置、`0` 条件不满足、`-2` 字段/key 不存在；
`httl`/`hpttl` 的 `-1` 表示无过期时间。

如果只想设置整个 hash key 的过期时间：

```lua
module.call(redis, "lua", "hset", "session:1", {
   {field="user", value="alice"},
})
module.call(redis, "lua", "expire", "session:1", 3600)
```

字段级 TTL 需要 Redis 7.4+；旧版本服务端会返回 unknown command。

页面新增“高层 API”面板：选择方法、编辑 JSON 参数数组即可调用上述接口；
“填入示例”会给出可直接执行的参数。二进制值写成
`{"type":"binary","value":"\u0000\u0001"}`，普通字符串直接传。

standalone 和 cluster 共用这些方法；单 key 方法天然满足 Cluster slot 约束。
多 key 命令在 Cluster 下需要调用方保证同 slot。

## 连接与安全

- 连接信息只随本次 HTTP 请求发送到本机 module，不写入浏览器 localStorage。
- 默认只监听 `127.0.0.1:8082`；**不要把这个示例暴露到非可信网络**。
- 当前没有登录、TLS 或权限隔离；生产使用应放在受控管理入口后面。
- Web 表单通过原生 module 的 `configure` 方法更新连接并重启 worker；密码不会写入日志。

## 代码结构

- `modules/app/main.ws`：`ws.http` 页面、`/api/ping`、`/api/command`、`/api/stats`。
- `runtime.ws`：只定义并启动 `app`；`app` 在 init 中 `module.load("ws.redis")`。
- `database.ini`：module 初始 `[redis]` 配置；Web 表单会覆盖它。

当前第一版每个 `ws.redis` 实例一个 worker/活动连接；系统 module 固定多例，
需要并发时再次 `module.load("ws.redis")` 得到新的 `ws.redis#N` 实例。
完整 API 见 [API 文档](../../docs/api/index.html#system-redis) 和
[设计文档](../../docs/design/mysql_redis_native_module_design.md)。
