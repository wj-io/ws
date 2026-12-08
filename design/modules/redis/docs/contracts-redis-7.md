# Redis 原生 module：列表

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, llen)` — 读取列表长度。（implemented）
- `module.call(instance, lpush)` — 从头部插入列表元素。（implemented）
- `module.call(instance, rpop)` — 从尾部弹出元素。（implemented）
- `module.call(instance, rpush)` — 从尾部插入列表元素。（implemented）
- `module.call(instance, lrange)` — 读取列表区间。（implemented）
- `module.call(instance, lpop)` — 从头部弹出元素。（implemented）

---

## module.call(instance, llen)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-llen`。

### 名称

module.call(instance, llen)

### 完整签名

module.call(instance,"lua","llen",key): integer,error

### 分类

列表

### 用途

读取列表长度。

### 行为与约束

- 读取列表长度。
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

#### 读取列表长度。

##### 标题

读取列表长度。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","llen","list")
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, lpush)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-lpush`。

### 名称

module.call(instance, lpush)

### 完整签名

module.call(instance,"lua","lpush",key,members): integer,error

### 分类

列表

### 用途

从头部插入列表元素。

### 行为与约束

- 从头部插入列表元素。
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

#### members

##### 名称

members

##### 类型

table

##### 必填

true

##### 行为与约束

非空数组；元素可为字符串/二进制包装/数值/布尔。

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

#### 从头部插入列表元素。

##### 标题

从头部插入列表元素。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","lpush","list",{"a","b"})
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, rpop)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-rpop`。

### 名称

module.call(instance, rpop)

### 完整签名

module.call(instance,"lua","rpop",key,count?): any|nil,error

### 分类

列表

### 用途

从尾部弹出元素。

### 行为与约束

- 从尾部弹出元素。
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

#### count

##### 名称

count

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

可选数量；省略时返回单个值。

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

#### 从尾部弹出元素。

##### 标题

从尾部弹出元素。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local v=module.call(instance,"lua","rpop","list")
```

### 限制与注意

- 带 count 时返回数组。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, rpush)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-rpush`。

### 名称

module.call(instance, rpush)

### 完整签名

module.call(instance,"lua","rpush",key,members): integer,error

### 分类

列表

### 用途

从尾部插入列表元素。

### 行为与约束

- 从尾部插入列表元素。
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

#### members

##### 名称

members

##### 类型

table

##### 必填

true

##### 行为与约束

非空数组；元素可为字符串/二进制包装/数值/布尔。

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

#### 从尾部插入列表元素。

##### 标题

从尾部插入列表元素。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","rpush","list",{"a","b"})
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, lrange)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-lrange`。

### 名称

module.call(instance, lrange)

### 完整签名

module.call(instance,"lua","lrange",key,start,stop): table,error

### 分类

列表

### 用途

读取列表区间。

### 行为与约束

- 读取列表区间。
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

#### start

##### 名称

start

##### 类型

integer

##### 必填

true

##### 行为与约束

起始索引；-1 表示末尾。

#### stop

##### 名称

stop

##### 类型

integer

##### 必填

true

##### 行为与约束

结束索引；-1 表示末尾。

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

#### 读取列表区间。

##### 标题

读取列表区间。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local values=module.call(instance,"lua","lrange","list",0,-1)
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, lpop)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-lpop`。

### 名称

module.call(instance, lpop)

### 完整签名

module.call(instance,"lua","lpop",key,count?): any|nil,error

### 分类

列表

### 用途

从头部弹出元素。

### 行为与约束

- 从头部弹出元素。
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

#### count

##### 名称

count

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

可选数量；省略时返回单个值。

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

#### 从头部弹出元素。

##### 标题

从头部弹出元素。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local v=module.call(instance,"lua","lpop","list")
```

### 限制与注意

- 带 count 时返回数组。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


