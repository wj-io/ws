# MySQL 原生 module：统计

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, stats)` — 返回池计数快照。（implemented）

---

## module.call(instance, stats)

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-stats`。

### 名称

module.call(instance, stats)

### 完整签名

module.call(instance,"lua","stats"): table

### 分类

统计

### 用途

返回池计数快照。

### 行为与约束

- 字段：created/closed/idle/in_use/failures/reconnects/pool_min/pool_max/last_error。
- idle 是当前空闲连接数；pool_min/pool_max 是实例配置目标。预热失败时 failures 增加并保留 last_error。
- 由 worker 串行读取，避免与连接操作竞争。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/mysql/module.c

### 参数



### 返回值

#### stats

##### 名称

stats

##### 类型

table

##### 行为与约束

计数快照。

### 失败方式



### 具体示例

#### 统计

##### 标题

统计

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local instance=module.load("ws.mysql")
local s=module.call(instance,"lua","stats")
print(s.created,s.idle)
```

### 限制与注意

- in_use 只表示当前 worker 正在使用一个连接；单 worker 实例同一时刻最多 1 个 in_use。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


