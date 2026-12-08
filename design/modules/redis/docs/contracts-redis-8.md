# Redis 原生 module：集合

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, scard)` — 读取集合基数。（implemented）
- `module.call(instance, srem)` — 删除集合成员。（implemented）
- `module.call(instance, smembers)` — 读取全部集合成员。（implemented）
- `module.call(instance, sismember)` — 判断集合成员是否存在。（implemented）
- `module.call(instance, sadd)` — 添加集合成员。（implemented）

---

## module.call(instance, scard)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-scard`。

### 名称

module.call(instance, scard)

### 完整签名

module.call(instance,"lua","scard",key): integer,error

### 分类

集合

### 用途

读取集合基数。

### 行为与约束

- 读取集合基数。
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

#### 读取集合基数。

##### 标题

读取集合基数。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","scard","set")
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, srem)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-srem`。

### 名称

module.call(instance, srem)

### 完整签名

module.call(instance,"lua","srem",key,members): integer,error

### 分类

集合

### 用途

删除集合成员。

### 行为与约束

- 删除集合成员。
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

#### 删除集合成员。

##### 标题

删除集合成员。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","srem","set",{"a"})
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, smembers)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-smembers`。

### 名称

module.call(instance, smembers)

### 完整签名

module.call(instance,"lua","smembers",key): table,error

### 分类

集合

### 用途

读取全部集合成员。

### 行为与约束

- 读取全部集合成员。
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

#### 读取全部集合成员。

##### 标题

读取全部集合成员。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local values=module.call(instance,"lua","smembers","set")
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, sismember)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-sismember`。

### 名称

module.call(instance, sismember)

### 完整签名

module.call(instance,"lua","sismember",key,member): boolean|nil,error

### 分类

集合

### 用途

判断集合成员是否存在。

### 行为与约束

- 判断集合成员是否存在。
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

#### member

##### 名称

member

##### 类型

any

##### 必填

true

##### 行为与约束

成员值；可为字符串或 {type="binary",value=...}。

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

#### 判断集合成员是否存在。

##### 标题

判断集合成员是否存在。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local ok=module.call(instance,"lua","sismember","set","a")
```

### 限制与注意

- 返回 boolean。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, sadd)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-sadd`。

### 名称

module.call(instance, sadd)

### 完整签名

module.call(instance,"lua","sadd",key,members): integer,error

### 分类

集合

### 用途

添加集合成员。

### 行为与约束

- 添加集合成员。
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

#### 添加集合成员。

##### 标题

添加集合成员。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","sadd","set",{"a","b"})
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


