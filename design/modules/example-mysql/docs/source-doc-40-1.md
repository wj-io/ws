> 来源 `examples/mysql/README.md`；SHA-256 `7951794e0698e923b99054dab4f2495569b10a8100a3f7042e7d31daf99c19f2`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# MySQL Web 示例

本例启动一个本地 Web 控制台：

- 浏览器填写 MySQL 连接信息；
- 通过 `ws.mysql` 原生 module 测试连接、执行查询/写入；
- 显示结果集、affected rows 和连接池统计。

`ws.mysql` 使用 MariaDB Connector/C，连接池和 worker 位于独立原生 module 中。

## 前置条件

- 已构建 `ws`：`make`
- 已安装 MariaDB Connector/C 动态库和 `mariadb_config`
- 可访问的 MySQL 8 服务

```sh
brew install mariadb-connector-c
```

## 构建与运行

```sh
WS=$(make -s print-ws-path)
make
python3 tools/build_examples.py --only mysql
"$WS" examples/mysql/runtime.ws
```

如果你直接运行 `PATH` 中的 `ws`（例如 `~/.local/bin/ws`），它使用
`~/.local/share/ws/current` 里的安装快照，而不是当前工作区的
`build/<platform>`。修改原生 module 后需要先执行 `make install`，
否则仍会加载旧版 `modules/c/mysql/module.dylib`。

浏览器打开：

```
http://127.0.0.1:8081/
```

业务源码构建到 `modules/.ws-build/current`；`runtime.ws` 的
`source_root="modules"` 由运行时自动解析到该构建代，不需要在配置里写
Lua/构建路径。`ws.mysql` 是系统原生 module，宿主从可执行文件旁的
`modules/c/mysql/module.dylib`（Linux 为 `.so`）装载，runtime 不需要
`native_library` 定义。


## 配置优先级

每个实例可指定配置段：`module.load("ws.mysql",{args={section="app_mysql"}})`；
默认读取 `[mysql]`。`configure` 不能切换段，需要不同段时请新建实例。


- `database.ini` 只在原生 module `init` 时读取一次；修改后必须重启示例进程。
- 页面加载时通过 `GET /api/config` 读取当前 module 配置并填充表单；
  密码输入框留空表示沿用 `database.ini` 中的密码。
- 提交时只发送非空字段，空字段保留 module 当前值；填写的字段会覆盖当前配置。
- 修改 `database.ini` 后请重启示例并刷新页面，否则运行中的 module 仍使用旧配置。
- `pool_min` 指定启动时预热并保持的空闲连接数（默认 0），例如
  `pool_min=2`、`pool_max=4`。预热在 worker 线程执行，不阻塞运行时线程；
  当前每个实例仍只有一个 worker，真正的并发查询请创建多个 `ws.mysql` 实例。
- 排查预热带宽：`/api/stats` 的 `created`/`idle`/`failures`/`last_error`
  以及 `pool_min`/`pool_max`。若 `created` 达不到 `pool_min`，通常是服务端
  限制连接数，或 `pool_reset_on_release` 与代理不兼容。

## 使用

1. 在连接表单填写 host/port/user/password/database/charset；
2. 点击“测试连接”；
3. 在 SQL 框输入单条语句，例如：
   - `SELECT 1 AS ok`
   - `SELECT id, name FROM users LIMIT 10`
   - `UPDATE t SET n = n + 1 WHERE id = 1`
4. 点击“执行查询”或“执行写入”，查询结果以表格显示（NULL 单独标出）；
5. 点击“连接池统计”查看 created/idle/failures 等计数。

页面最多显示 500 行、约 4 MiB；超出时显示“已截断，请加 LIMIT”。系统
catalog 已把 `ws.mysql` 的内部 MQ 设为 16 MiB、单条 payload 设为 8 MiB。
但 `module.call` 的返回值是在调用方 VM 中编码的，所以示例给 `app` 定义
设置了 `max_payload_bytes=8388608`；业务 module 若保持默认 64 KiB，
大结果会返回 `BAD_PAYLOAD: size limit exceeded`。

查询结果在页面中以表格显示；接口 JSON 仍返回 `columns/rows/truncated`。成功响应示例：

```json
{
  "ok": true,
  "result": {
    "columns": ["id", "name"],
    "rows": [[1, "Alice"]],
    "affected_rows": 1,
    "insert_id": 0,
    "warning_count": 0
  }
}
```

## 安全写入/查询 API

外部输入不要拼接到 `query`。使用字段/值数组，标识符会被引用，值会被转义：

```lua
local db = module.load("ws.mysql")

local inserted, err = module.call(db, "lua", "insert", "users", {
   {column="name", value="a'b"},
   {column="data", type="blob", value="\0\1\2"},
   {column="note", type="null"},
})

local updated, update_err = module.call(db, "lua", "update", "users", {
   {column="name", value="bob"},
}, {
   {column="id", value=7},
})

local rows, select_err = module.call(db, "lua", "select", "users",
   {"id", "name"},
   {{column="id", value=7}},
   {max_rows=100})

-- 不知道表结构时查询所有字段
local all_rows = module.call(db, "lua", "select", "users")

-- 所有字段 + 条件：columns 位置传 nil
local filtered = module.call(db, "lua", "select", "users", nil, {
   {column="id", value=7},
})
```

创建表使用结构化列定义：

```lua
local created, create_err = module.call(db, "lua", "create_table", "users", {
   {name="id", type="bigint", primary=true, auto_increment=true},
   {name="name", type="varchar(64)", null=false},
   {name="data", type="blob"},
   {name="kind", type="varchar(16)", default="normal"},
}, {if_not_exists=true})
```

`update` 的 `conditions` 必须非空，避免误更新整表。复杂 SQL（JOIN、ORDER BY、
LIKE、聚合、enum/set 等）继续使用 `query` / `execute`。

页面新增“结构化 API”面板：选择 `insert` / `update` / `select` / `create_table`，
编辑 JSON 参数数组即可测试。二进制值写成
`{"type":"binary","value":"\u0000\u0001"}` 或 `{"type":"blob","value":"..."}`。
`select` 的返回值仍以表格显示（最多 500 行）。

## 连接与安全

- 连接信息只随本次 HTTP 请求发送到本机 module，不写入浏览器 localStorage。
- 默认只监听 `127.0.0.1:8081`；**不要把这个示例暴露到非可信网络**。
- 当前没有登录、TLS 或权限隔离；生产使用应放在受控管理入口后面。
- Web 表单通过原生 module 的 `configure` 方法更新连接并重启 worker；密码不会写入日志。

## 代码结构

- `modules/app/main.ws`：`ws.http` 页面、`/api/ping`、`/api/query`、`/api/execute`、`/api/stats`。
- `runtime.ws`：只定义并启动 `app`；`app` 在 init 中 `module.load("ws.mysql")`。
- `database.ini`：module 初始 `[mysql]` 配置；Web 表单会覆盖它。

当前第一版每个 `ws.mysql` 实例一个 worker/活动连接；需要并发时启动多个实例。
完整 API 见 [API 文档](../../docs/api/index.html#system-mysql) 和
[设计文档](../../docs/design/mysql_redis_native_module_design.md)。
