> 来源 `docs/design/mysql_redis_native_module_design.md`；SHA-256 `6eb0278fe05b56749c8c1f63962e95f9e83bb606964b4fb05cac96d5ae77f42a`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# MySQL / Redis 原生 module 与连接池设计

状态：第一版实现。代码位于 `modules/c/mysql/`、`modules/c/redis/`；不再提供公开的
`ws.netpool`。

## 1. 目标与边界

目标：

- MySQL 和 Redis 各自作为独立原生 module，通过内部 MQ 访问。
- 每个 module 实例拥有自己的连接池、worker 线程和配置。
- 池参数可配置：上限、借出等待、空闲/寿命、探活、重连退避。
- MySQL 使用 MariaDB Connector/C；Redis 使用 libvalkey。
- 优先动态库：升级 C 库时替换 `.dylib`/`.so`，不重编 `ws`。
- 配置通过 `ws.conf` 的 `[mysql]` / `[redis]` 段读取。

非目标：

- 不提供跨协议统一的“数据库连接池”API。
- 不使用 `ws.net` / `ws.bytebuf` 承载数据库连接；C 客户端拥有 socket 和缓冲区。
- 第一版不包含 Redis pipeline/pub-sub 专用 API、MySQL prepared statement/LOAD DATA。
- 不承诺跨实例共享连接；并发通过多个 module 实例或后续 worker 池扩展。

## 2. 为什么没有 ws.netpool

MySQL 与 Redis 的连接池在协议、会话状态、健康检查、重置和拓扑上不是同一个概念：

| 能力 | MySQL | Redis |
|---|---|---|
| 句柄 | `MYSQL*` | `valkeyContext*` / `valkeyClusterContext*` |
| 探活 | `mysql_ping` / `SELECT 1` | `PING` |
| 归还清理 | `COM_RESET_CONNECTION` + `INIT_DB`/`SET NAMES` | `RESET` + `AUTH`/`HELLO`/`SELECT` |
| 事务/会话 | 临时表、prepared statement、`LAST_INSERT_ID` | `MULTI`、`WATCH`、db index、RESP 版本 |
| 拓扑 | 单 endpoint | 单实例或 Cluster slot map |

因此只保留各自 module 内部的池；共享的只是“槽位/老化/退避”这类很薄的逻辑，不对外暴露
通用池 API。

## 3. 运行时模型

```
业务 module
  │ local db = module.load("ws.mysql")   -- 返回 ws.mysql#N
  │ module.call(db, "lua", "query", sql)
  ▼
modules/c/mysql（原生 module，无 Lua VM）
  ├── 实例状态：Config + Pool + Worker
  ├── worker 线程：mysql_real_query / mysql_store_result
  └── MariaDB Connector/C（动态库 libmariadb）
```

- 原生 module 的 `dispatch` 在运行时的单线程调度器上执行。
- `dispatch` **不能直接阻塞**：它把工作放进实例队列，然后使用
  `host->invoke("ws.module","sleep",1,continuation,cancel,ctx)` 让出任务。
- worker 线程只调用 C 客户端库；它不调用任何 host 函数。
- continuation 在运行时线程检查完成状态；未完成就继续 sleep，完成后把结果压栈。
- `destroy` 设置停止标志、唤醒并 join worker；正在执行的查询由 C 客户端的超时约束。
- 系统 catalog 把 `ws.mysql`/`ws.redis` 固定为 `multiple`；`module.load`
  每次返回新的精确实例名（如 `ws.mysql#1`），同一实例内的命令串行。
  需要并发时装载多个实例（`module.load` 或 `module.spawn`）。`pool_max`
  当前作为配置上界保留，多 worker 池在后续版本实现。

## 4. 连接池

每个实例独立维护：

- `pool_min`：启动时预热并保持的空闲连接数，0..pool_max；worker 启动时建立，归还连接后补齐。
- `pool_max`：最大连接数。
- `pool_acquire_timeout_ms`：module 层等待上限。
- `pool_idle_timeout_ms`：空闲关闭阈值，0 表示关闭该策略。
- `pool_max_lifetime_ms`：连接最大年龄，0 表示关闭该策略。
- `pool_validate_interval_ms`：借出前探活间隔。
- `pool_max_connect_attempts`：单次获取的连接尝试次数。
- `pool_connect_backoff_ms` / `pool_connect_backoff_max_ms`：指数退避与上限。
- `pool_reset_on_release`：归还前是否清理会话；默认 true。

行为：

1. worker 启动后按 `pool_min` 预热连接；预热在 worker 线程执行，不阻塞运行时线程。
2. 取空闲连接，检查寿命/空闲/探活；无效连接关闭。
3. 没有可用连接且未达上限时新建；失败按退避重试。
4. 连接归还后若空闲数低于 `pool_min`，在 worker 线程补齐。
5. 命令失败后按错误类型关闭或复用连接。
6. `close` 只关闭空闲连接；正在执行的 worker 命令完成后再安全释放。
7. MySQL 连接绑定 worker 线程；worker 在启动/结束时调用
   `mysql_thread_init`/`mysql_thread_end`。
8. Redis `RESET` 会清除认证/RESP 版本/db；重置后重新 `AUTH`、`HELLO 3`、`SELECT`。

当前每个实例仍只有一个 worker，因此 `pool_min` 主要消除建连和空闲回收后的延迟，
不会让同一实例的查询并行执行；需要并发查询时请装载多个 `ws.mysql` 实例。

## 5. MySQL module

- 协议与认证由 MariaDB Connector/C 完成，包括 TLS、`caching_sha2_password` 等客户端能力。
- 支持 `configure` / `query` / `execute` / `insert` / `update` / `select` /
  `create_table` / `ping` / `stats` / `close`。
- `insert`/`update`/`select` 使用字段/值数组，不把外部输入拼进原始 SQL；
  表名/列名校验后加反引号并转义反引号，字符串用 `mysql_real_escape_string`，
  二进制用 `type="blob"` 生成十六进制字面量，`type="null"` 生成 NULL。
- `create_table` 只接受结构化列定义；类型名经过白名单和长度/精度语法校验，
  `primary` 列汇总为表级主键。enum/set、外键、分区等复杂 DDL 仍用 `execute`。
- 结构化 API 的 `conditions` 是非空等值条件数组（AND），空条件拒绝无条件更新；
  NULL 条件生成 `IS NULL`。复杂 SQL 继续使用 `query`。
- `configure` 供 Web 表单更新连接/池参数并重启 worker；失败保持旧配置。
- 结果由文本 `MYSQL_RES` 拷贝为 Lua 表后再返回；不在 worker 中调用 host API。
- `query`/`execute` 可传 `{max_rows,max_bytes}`；默认 1000 行 / 4 MiB，超出标记 `truncated` 并继续读空结果以保持连接可复用。
- 默认关闭 TLS 强制与证书校验（`ssl_enforce=false`、`ssl_verify=false`）；
  生产环境应在配置段打开，并按 C 客户端要求提供 CA。
- 连接地址直接传 hostname 给 C 客户端，新连接会重新解析 DNS；旧连接由失败、空闲或
  `pool_max_lifetime_ms` 淘汰。

## 6. Redis module

- 使用 libvalkey 同步 API；`mode=standalone` 使用 `valkeyContext`，`mode=cluster`
  使用 `valkeyClusterContext`（slot/redirects 由 libvalkey 处理）。
- 支持 `configure` / `command` / `ping` / `stats` / `close`，以及应用层高层方法：
  - 字符串/键：`get`、`set`、`del`、`exists`、`expire`、`ttl`、`incr`
  - 哈希：`hget`、`hset`、`hgetall`、`hdel`
  - 哈希字段 TTL（Redis 7.4+）：`hexpire`、`hpexpire`、`hexpireat`、`hpexpireat`、`httl`、`hpttl`、`hpersist`
  - 列表：`lpush`、`rpush`、`lpop`、`rpop`、`lrange`、`llen`
  - 集合：`sadd`、`srem`、`smembers`、`sismember`、`scard`
  - 有序集合：`zadd`、`zrem`、`zscore`、`zrange`、`zcard`
- 所有高层方法共用同一 worker 和异步 `module.call` 语义，不阻塞运行时线程。
- `standalone` 与 `cluster` 共用同一套方法：单 key 操作天然满足 slot 约束；
  多 key 命令继续使用 `command`，Cluster 下由调用方保证同 slot。
- 值统一按字节传递：普通 Lua 字符串就是二进制安全的，可用
  `{type="binary",value=...}` 显式标记；返回的 bulk 字符串保留 NUL。
- `hset` 可在字段记录中带 `ttl`/`pttl`/`expire_at`/`pexpire_at`，或用 options 提供默认
  TTL；写入后自动执行字段 TTL 命令。HSET 与 TTL 命令顺序执行，不是 Redis 事务。
- 字段级 TTL 也可单独使用 `hexpire`/`hpexpire`/`hexpireat`/`hpexpireat`，
  读取用 `httl`/`hpttl`，移除用 `hpersist`（Redis 7.4+）。
- `get`/`hget`/`hgetall` 支持 `{with_ttl=true}`：返回 `{has_value=,value=,ttl=}` 或带 ttl 的字段数组；
  TTL 读取是第二次命令，组合结果不是事务快照。
- 整个 hash key 的 TTL 仍使用 `expire`。
- `hgetall` 统一返回 `{field=,value=}` 数组，避免二进制字段名作为 Lua 表 key；
  `expire`/`sismember` 返回 boolean，`zscore` 返回 number。
- 大回复受调用方 `max_payload_bytes` 限制；Web 示例的 `app` 设为 8 MiB。
- MULTI/SUBSCRIBE 等会改变连接模式的操作不要使用池化高层方法；需要时用
  `command` 配合独立实例，避免污染池中连接。
- `configure` 供 Web 表单更新连接/池参数并重启 worker；Cluster 失败返回错误。
- `command(name, args?)`：`args` 是参数数组，元素支持 string/integer/boolean。
- standalone 支持 RESP2/RESP3：`protocol=3` 时连接后发送 `HELLO 3`，失败会使连接失败；
  RESP3 需要 Redis/Valkey 6.0+。
- cluster 当前由 libvalkey cluster 客户端固定使用 RESP2；配置 `protocol=3` 会按 2 生效，
  `config()` 返回实际生效值。
- 回复映射覆盖 RESP3 map/set/push/double/boolean/verbatim/bignum，以及 RESP2
  array/string/integer/nil。
- Cluster 模式下 `pool_*` 主要作用于 Cluster context 的创建/重连；节点连接由 libvalkey
  管理。
- 第一版不提供专用 pipeline/pub-sub 方法；需要时使用独立实例。

## 7. 配置

```ini
[mysql]
host=db.example.com
port=3306
user=app
password=${MYSQL_PASSWORD}
database=app
charset=utf8mb4
ssl_enforce=false
ssl_verify=false
pool_min=2
pool_max=16
pool_acquire_timeout_ms=5000
pool_idle_timeout_ms=60000
pool_max_lifetime_ms=300000
pool_validate_interval_ms=30000
pool_max_connect_attempts=3
pool_connect_backoff_ms=50
pool_connect_backoff_max_ms=2000
pool_reset_on_release=true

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

`ws.mysql` / `ws.redis` 是系统原生 module，不需要在 runtime 的 `modules`
中写 `native_library`、`multiple` 或 `max_payload_bytes`：

```lua
return {
  conf_files={"database.ini"},
  modules={app={entry_script="app/main.ws"}},
  start={{name="app"}},
}
```

业务代码直接装载：

```lua
local db = module.load("ws.mysql")   -- ws.mysql#1
local result, err = module.call(db, "lua", "query", "SELECT 1")
```

多实例可以各自选择配置段：

```lua
local primary = module.load("ws.mysql", {args={section="app_mysql"}})
local report  = module.load("ws.mysql", {args={section="report_mysql"}})
```

`section` 缺省为 `mysql` / `redis`，只在 `init` 时读取对应 `ws.conf` 段；
`configure` 不能切换段，否则返回 `MYSQL_SECTION` / `REDIS_SECTION`。
`config()` 返回当前实例实际使用的 `section`。

也可以在 `start` 中写 `{name="ws.mysql"}` 预启动一个实例。系统 catalog 已设置
内部 MQ 16 MiB、单条结果 8 MiB；动态库由宿主按可执行文件相对目录
`modules/c/<name>/module.<suffix>` 解析，不使用 CONFIG 目录或 CWD。

`module.call` 的返回值由**调用方** VM 按调用方定义的 `max_payload_bytes` 编码。
业务 module 默认只有 64 KiB，调用 MySQL/Redis 返回大结果前应在调用方定义
（例如 `app`）设置足够上限，否则会得到 `BAD_PAYLOAD: size limit exceeded`；
示例使用 8 MiB。模块自己的 `max_payload_bytes` 只约束发给它的消息。

## 8. 动态库与部署

- MySQL：`libmariadb.3.dylib` / `libmariadb.so.3`（MariaDB Connector/C 3.x）。
- Redis：`libvalkey.0.dylib` / `libvalkey.so.0`（libvalkey 0.x）。
- module 使用动态链接，并写入库目录的 rpath；升级 C 库通常只需替换动态库。
- ABI 大版本变化、符号删除或结构布局变化仍需要重编 module；加载时失败会写
  `NATIVE_LOAD` / `NATIVE_METADATA` 错误。
- 跨平台、跨架构不能复用同一 `.dylib`/`.so`。

## 9. 错误、重试与安全

- C 客户端错误通过 `nil,message` 返回；module 生命周期/加载失败写 `ws.module` ERROR。
- 写语句不自动重试；连接在语句发出后断开时由调用方决定是否重试。
- 日志只记录安全错误码/阶段，不记录密码、SQL 或 Redis 参数值。
- worker 取消/停止通过队列和 join 处理；不跨线程调用 host API。

## 10. 示例

`examples/mysql` 与 `examples/redis` 通过 `ws.http` 提供本地 Web 控制台，
浏览器填写连接信息后调用 `configure`，再执行 SQL/Redis 命令。默认只监听
`127.0.0.1:8081` / `127.0.0.1:8082`。

## 11. 验证

`tests/test_db_native.py` 使用本地 fake MySQL/Redis 服务验证：

- `[mysql]` / `[redis]` 配置驱动真实 C 客户端连接；
- MySQL `SELECT 1`、结果表、池 stats；
- Redis `SET/GET`、池 stats；
- module 定义、worker 异步等待和关闭路径。

尚未覆盖：真实 MySQL/Redis 服务器、TLS、认证失败、Cluster 故障转移、长时间压力。
