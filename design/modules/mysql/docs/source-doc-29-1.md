> 来源 `modules/c/mysql/README.md`；SHA-256 `1feb920d041ed000c8152dc7c7eb8f9b9bdc5c484ad82906ac8324050e21ac63`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# ws.mysql（原生 module）

MySQL 连接池与 worker 线程封装，底层使用 MariaDB Connector/C。运行在独立原生
module 中，通过内部 MQ 调用。

## 依赖

- MariaDB Connector/C 3.x 动态库：`libmariadb.3.dylib` / `libmariadb.so.3`
- 构建时提供 `mariadb_config`，或设置 `MARIADB_CONFIG=/path/to/mariadb_config`

macOS：

```sh
brew install mariadb-connector-c
```

## 构建

`make native` 会编译到：

```
build/<platform>/modules/c/mysql/module.dylib   # macOS
build/<platform>/modules/c/mysql/module.so      # Linux
```

module 动态链接 `libmariadb` 并写入 rpath；升级 C 库通常只需替换动态库。

## 配置与加载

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
pool_max=16
pool_reset_on_release=true
```

```lua
return {
  conf_files={"database.ini"},
  modules={
    ["ws.mysql"]={native_library="modules/c/mysql/module.dylib",multiple=true},
  },
  start={{name="ws.mysql"}},
}
```

业务调用：

```lua
local module = require "ws.module"
local result, err = module.call("ws.mysql", "lua", "query", "SELECT id FROM t")
if not result then error(err) end
for _, row in ipairs(result.rows or {}) do print(row.id) end
```

## 能力与限制

- 支持 `query` / `execute` / `ping` / `stats` / `close`。
- 每个实例独立池和 worker；多实例用于并发。
> 第一版每个实例使用一个 worker 和一条活动连接；同一实例内的命令串行。需要并发时
> 请使用 `multiple=true` 并在运行时启动多个实例（例如 `ws.mysql#1`、`ws.mysql#2`）。
> `pool_max` 目前作为配置上界保留，多 worker 池在后续版本实现。

- 使用 C 客户端的 TLS、认证和协议实现；结果仍是文本字符串。
- 写语句不自动重试；事务由调用方通过 SQL 管理。
- 暂未暴露 prepared statement / LOAD DATA / 多语句专用 API。
- 依赖动态库；部署时需保证 `libmariadb` 可加载。
