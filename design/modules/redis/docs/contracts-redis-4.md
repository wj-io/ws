# Redis 原生 module：字符串

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, ttl)` — 读取 key 剩余 TTL。（implemented）
- `module.call(instance, get)` — 读取一个字符串/二进制值。（implemented）
- `module.call(instance, incr)` — 对整数 key 自增。（implemented）
- `module.call(instance, expire)` — 设置 key 过期时间。（implemented）
- `module.call(instance, del)` — 删除一个 key。（implemented）
- `module.call(instance, set)` — 写入字符串/二进制值，可带 NX/XX/EX/PX/KEEPTTL。（implemented）
- `module.call(instance, exists)` — 判断 key 是否存在。（implemented）

---

## module.call(instance, ttl)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-ttl`。

### 名称

module.call(instance, ttl)

### 完整签名

module.call(instance,"lua","ttl",key): integer,error

### 分类

字符串

### 用途

读取 key 剩余 TTL。

### 行为与约束

- 读取 key 剩余 TTL。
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

#### 读取 key 剩余 TTL。

##### 标题

读取 key 剩余 TTL。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local seconds=module.call(instance,"lua","ttl","k")
```

### 限制与注意

- -2 表示 key 不存在，-1 表示无过期时间。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, get)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-get`。

### 名称

module.call(instance, get)

### 完整签名

module.call(instance,"lua","get",key,options?): string|nil|table,error

### 分类

字符串

### 用途

读取一个字符串/二进制值。

### 行为与约束

- 读取一个字符串/二进制值。
- 返回值按 Redis 回复映射；二进制 bulk 保持原始字节。
- with_ttl=true 时先 GET 再 TTL；ttl 为 key 剩余秒数，-1 表示无过期，-2 表示 key 不存在。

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

Key；字符串或 {type="binary",value=...}。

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

#### 读取值并带 TTL

##### 标题

读取值并带 TTL

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local r=module.call(instance,"lua","get","k",{with_ttl=true})
if r.has_value then print(r.value,r.ttl) end
```

#### 读取一个字符串/二进制值。

##### 标题

读取一个字符串/二进制值。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local v=module.call(instance,"lua","get","k")
```

### 限制与注意

- GET 返回 bulk 字符串或 nil；NUL 字节保留。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。
- GET 与 TTL 是两条命令，返回的是两次读取的组合快照，不是事务。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, incr)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-incr`。

### 名称

module.call(instance, incr)

### 完整签名

module.call(instance,"lua","incr",key,delta?): integer,error

### 分类

字符串

### 用途

对整数 key 自增。

### 行为与约束

- 对整数 key 自增。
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

#### delta

##### 名称

delta

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

增量；省略时使用 INCR。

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

#### 对整数 key 自增。

##### 标题

对整数 key 自增。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","incr","counter",2)
```

### 限制与注意

- 等价 INCRBY；负增量会递减。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, expire)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-expire`。

### 名称

module.call(instance, expire)

### 完整签名

module.call(instance,"lua","expire",key,seconds,options?): boolean|nil,error

### 分类

字符串

### 用途

设置 key 过期时间。

### 行为与约束

- 设置 key 过期时间。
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

#### seconds

##### 名称

seconds

##### 类型

integer

##### 必填

true

##### 行为与约束

过期秒数。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选 {nx=true,xx=true,gt=true,lt=true}，最多一个。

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

#### 设置 key 过期时间。

##### 标题

设置 key 过期时间。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local ok=module.call(instance,"lua","expire","k",60,{nx=true})
```

### 限制与注意

- 返回 boolean；NX/XX/GT/LT 最多一个。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。
- 适用于任意 key，包括 hash/list/set/zset；hash 字段级 TTL 需 Redis 7.4+ 的 HEXPIRE。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, del)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-del`。

### 名称

module.call(instance, del)

### 完整签名

module.call(instance,"lua","del",key): integer,error

### 分类

字符串

### 用途

删除一个 key。

### 行为与约束

- 删除一个 key。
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

#### 删除一个 key。

##### 标题

删除一个 key。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","del","k")
```

### 限制与注意

- 多 key 删除使用 command，Cluster 需同 slot。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, set)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-set`。

### 名称

module.call(instance, set)

### 完整签名

module.call(instance,"lua","set",key,value,options?): string|nil,error

### 分类

字符串

### 用途

写入字符串/二进制值，可带 NX/XX/EX/PX/KEEPTTL。

### 行为与约束

- 写入字符串/二进制值，可带 NX/XX/EX/PX/KEEPTTL。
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

#### value

##### 名称

value

##### 类型

any

##### 必填

true

##### 行为与约束

字符串/二进制包装、整数、小数或布尔值。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选 {nx=true,xx=true,ex=秒,px=毫秒,keepttl=true}；NX/XX 互斥，EX/PX 互斥且与 KEEPTTL 互斥。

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

#### 写入字符串/二进制值，可带 NX/XX/EX/PX/KEEPTTL。

##### 标题

写入字符串/二进制值，可带 NX/XX/EX/PX/KEEPTTL。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local ok=module.call(instance,"lua","set","k",{type="binary",value="\0\1"},
  {ex=60,nx=true})
```

### 限制与注意

- 成功返回 "OK"；条件不满足返回 nil。
- 同一连接池不提供跨命令事务。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, exists)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-exists`。

### 名称

module.call(instance, exists)

### 完整签名

module.call(instance,"lua","exists",key): integer,error

### 分类

字符串

### 用途

判断 key 是否存在。

### 行为与约束

- 判断 key 是否存在。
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

#### 判断 key 是否存在。

##### 标题

判断 key 是否存在。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","exists","k")
```

### 限制与注意

- 返回 0 或 1。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


