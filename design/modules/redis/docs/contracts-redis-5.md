# Redis 原生 module：哈希

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, hdel)` — 删除一个或多个 hash 字段。（implemented）
- `module.call(instance, hset)` — 写入一个或多个 hash 字段。（implemented）
- `module.call(instance, hget)` — 读取一个 hash 字段。（implemented）
- `module.call(instance, hgetall)` — 读取全部 hash 字段。（implemented）

---

## module.call(instance, hdel)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-hdel`。

### 名称

module.call(instance, hdel)

### 完整签名

module.call(instance,"lua","hdel",key,fields): integer,error

### 分类

哈希

### 用途

删除一个或多个 hash 字段。

### 行为与约束

- 删除一个或多个 hash 字段。
- 返回值按 Redis 回复映射；二进制 bulk 保持原始字节。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数

#### key

##### 名称

key

##### 类型

any

##### 必填

true

##### 行为与约束

Key；可为字符串或 {type="binary",value=...}，按原始字节传递并支持 NUL。

#### fields

##### 名称

fields

##### 类型

table

##### 必填

true

##### 行为与约束

非空数组：HDEL 为字段名；HSET 为 {field=,value=} 记录。

### 返回值

#### value

##### 名称

value

##### 类型

any|nil

##### 行为与约束

成功为映射后的值；失败为 nil。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

REDIS_ARGUMENT、连接/命令错误或 nil。

### 失败方式

#### REDIS_ARGUMENT

##### 错误码/代码

REDIS_ARGUMENT

##### 行为与约束

参数缺失、类型/范围非法或数组为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端返回的错误文本。

### 具体示例

#### 删除一个或多个 hash 字段。

##### 标题

删除一个或多个 hash 字段。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","hdel","h",{"f","g"})
```

### 限制与注意

- fields 为非空字段名数组；返回删除数量。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, hset)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-hset`。

### 名称

module.call(instance, hset)

### 完整签名

module.call(instance,"lua","hset",key,fields,options?): integer,error

### 分类

哈希

### 用途

写入一个或多个 hash 字段。

### 行为与约束

- 写入一个或多个 hash 字段。
- 返回值按 Redis 回复映射；二进制 bulk 保持原始字节。
- 字段记录可带 ttl/pttl/expire_at/pexpire_at；未带时使用 options 的默认 TTL。写入后自动执行 HEXPIRE/HPEXPIRE 等命令。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数

#### key

##### 名称

key

##### 类型

any

##### 必填

true

##### 行为与约束

Hash key；字符串或 {type="binary",value=...}。

#### fields

##### 名称

fields

##### 类型

table

##### 必填

true

##### 行为与约束

非空数组，元素为 {field=,value=,ttl?/pttl?/expire_at?/pexpire_at?}。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选默认 TTL：{ttl=秒}、{pttl=毫秒}、{expire_at=Unix秒} 或 {pexpire_at=Unix毫秒}；字段自身 TTL 优先。

### 返回值

#### value

##### 名称

value

##### 类型

any|nil

##### 行为与约束

成功为映射后的值；失败为 nil。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

REDIS_ARGUMENT、连接/命令错误或 nil。

### 失败方式

#### REDIS_ARGUMENT

##### 错误码/代码

REDIS_ARGUMENT

##### 行为与约束

参数缺失、类型/范围非法或数组为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端返回的错误文本。

### 具体示例

#### 写入字段并携带 TTL

##### 标题

写入字段并携带 TTL

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","hset","session",{
  {field="user",value="alice"},
  {field="data",value={type="binary",value="\0\1"},ttl=120},
},{ttl=60})
```

#### 写入一个或多个 hash 字段。

##### 标题

写入一个或多个 hash 字段。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","hset","h",{
  {field="f",value={type="binary",value="\0\1"}},
})
```

### 限制与注意

- fields 为 {field=,value=} 记录数组；返回新增字段数。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。
- HSET 本身没有 TTL 参数；TTL 是 key/字段属性。设置整个 hash key 的过期时间请调用 expire(key, seconds)。Redis 7.4+ 的字段级 TTL 使用 hexpire/hpexpire/hexpireat/hpexpireat。
- HSET 与字段 TTL 命令在同一 module.call 内顺序执行，但不是 Redis 事务；TTL 命令失败时 HSET 已经生效，调用方应重试 TTL 或清理。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, hget)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-hget`。

### 名称

module.call(instance, hget)

### 完整签名

module.call(instance,"lua","hget",key,field,options?): string|nil|table,error

### 分类

哈希

### 用途

读取一个 hash 字段。

### 行为与约束

- 读取一个 hash 字段。
- 返回值按 Redis 回复映射；二进制 bulk 保持原始字节。
- with_ttl=true 时先 HGET 再 HTTL；ttl 为字段剩余秒数，-1 表示无过期，-2 表示字段/key 不存在。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数

#### key

##### 名称

key

##### 类型

any

##### 必填

true

##### 行为与约束

Key；可为字符串或 {type="binary",value=...}，按原始字节传递并支持 NUL。

#### field

##### 名称

field

##### 类型

any

##### 必填

true

##### 行为与约束

Hash 字段；可为字符串或 {type="binary",value=...}。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选 {with_ttl=true}；为 true 时返回 {has_value=,value=,ttl=}。

### 返回值

#### value

##### 名称

value

##### 类型

any|nil

##### 行为与约束

成功为映射后的值；失败为 nil。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

REDIS_ARGUMENT、连接/命令错误或 nil。

### 失败方式

#### REDIS_ARGUMENT

##### 错误码/代码

REDIS_ARGUMENT

##### 行为与约束

参数缺失、类型/范围非法或数组为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端返回的错误文本。

### 具体示例

#### 读取字段并带 TTL

##### 标题

读取字段并带 TTL

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local r=module.call(instance,"lua","hget","h","f",{with_ttl=true})
if r.has_value then print(r.value,r.ttl) end
```

#### 读取一个 hash 字段。

##### 标题

读取一个 hash 字段。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local v=module.call(instance,"lua","hget","h","f")
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。
- HGET 与 HTTL 是两条命令，组合结果不是事务快照。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, hgetall)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-hgetall`。

### 名称

module.call(instance, hgetall)

### 完整签名

module.call(instance,"lua","hgetall",key,options?): table,error

### 分类

哈希

### 用途

读取全部 hash 字段。

### 行为与约束

- 读取全部 hash 字段。
- 返回值按 Redis 回复映射；二进制 bulk 保持原始字节。
- with_ttl=true 时会再执行 HTTL，返回元素为 {field=,value=,ttl=}；ttl 规则同 httl。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数

#### key

##### 名称

key

##### 类型

any

##### 必填

true

##### 行为与约束

Key；可为字符串或 {type="binary",value=...}，按原始字节传递并支持 NUL。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选 {with_ttl=true}；为 true 时每个元素额外包含 ttl。

### 返回值

#### value

##### 名称

value

##### 类型

any|nil

##### 行为与约束

成功为映射后的值；失败为 nil。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

REDIS_ARGUMENT、连接/命令错误或 nil。

### 失败方式

#### REDIS_ARGUMENT

##### 错误码/代码

REDIS_ARGUMENT

##### 行为与约束

参数缺失、类型/范围非法或数组为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端返回的错误文本。

### 具体示例

#### 读取全部字段并带 TTL

##### 标题

读取全部字段并带 TTL

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local pairs=module.call(instance,"lua","hgetall","h",{with_ttl=true})
for _,pair in ipairs(pairs) do print(pair.field,pair.value,pair.ttl) end
```

#### 读取全部 hash 字段。

##### 标题

读取全部 hash 字段。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local pairs=module.call(instance,"lua","hgetall","h")
print(pairs[1].field,pairs[1].value)
```

### 限制与注意

- 统一返回 1-based 数组，元素为 {field=...,value=...}，避免二进制字段名作为 Lua 表 key。
- RESP2/RESP3 都归一为同一结构。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。
- HGETALL 与 HTTL 是两条命令，组合结果不是事务快照。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


