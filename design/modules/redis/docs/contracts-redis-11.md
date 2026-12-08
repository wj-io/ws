# Redis 原生 module：有序集合

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, zrem)` — 删除有序集合成员。（implemented）
- `module.call(instance, zscore)` — 读取有序集合成员分数。（implemented）
- `module.call(instance, zadd)` — 添加有序集合成员。（implemented）
- `module.call(instance, zrange)` — 按分数顺序读取成员区间。（implemented）
- `module.call(instance, zcard)` — 读取有序集合基数。（implemented）

---

## module.call(instance, zrem)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-zrem`。

### 名称

module.call(instance, zrem)

### 完整签名

module.call(instance,"lua","zrem",key,members): integer,error

### 分类

有序集合

### 用途

删除有序集合成员。

### 行为与约束

- 删除有序集合成员。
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

#### 删除有序集合成员。

##### 标题

删除有序集合成员。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","zrem","z",{"a"})
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, zscore)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-zscore`。

### 名称

module.call(instance, zscore)

### 完整签名

module.call(instance,"lua","zscore",key,member): number|nil,error

### 分类

有序集合

### 用途

读取有序集合成员分数。

### 行为与约束

- 读取有序集合成员分数。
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

#### 读取有序集合成员分数。

##### 标题

读取有序集合成员分数。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local score=module.call(instance,"lua","zscore","z","a")
```

### 限制与注意

- 返回 number 或 nil，RESP2/RESP3 统一。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, zadd)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-zadd`。

### 名称

module.call(instance, zadd)

### 完整签名

module.call(instance,"lua","zadd",key,members): integer,error

### 分类

有序集合

### 用途

添加有序集合成员。

### 行为与约束

- 添加有序集合成员。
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

非空数组，元素为 {score=数值, member=成员}。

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

#### 添加有序集合成员。

##### 标题

添加有序集合成员。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","zadd","z",{
  {score=1.5,member="a"},
})
```

### 限制与注意

- 返回新增成员数；更新已有成员分数不计数。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, zrange)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-zrange`。

### 名称

module.call(instance, zrange)

### 完整签名

module.call(instance,"lua","zrange",key,start,stop): table,error

### 分类

有序集合

### 用途

按分数顺序读取成员区间。

### 行为与约束

- 按分数顺序读取成员区间。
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

#### 按分数顺序读取成员区间。

##### 标题

按分数顺序读取成员区间。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local values=module.call(instance,"lua","zrange","z",0,-1)
```

### 限制与注意

- 当前不提供 WITHSCORES；用 zscore 单独读取。
- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, zcard)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-zcard`。

### 名称

module.call(instance, zcard)

### 完整签名

module.call(instance,"lua","zcard",key): integer,error

### 分类

有序集合

### 用途

读取有序集合基数。

### 行为与约束

- 读取有序集合基数。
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

#### 读取有序集合基数。

##### 标题

读取有序集合基数。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local n=module.call(instance,"lua","zcard","z")
```

### 限制与注意

- module.call 在 worker 线程执行并异步等待，不阻塞运行时线程。
- Lua 字符串按原始字节传递，支持 NUL；可用 {type="binary", value=...} 显式标记二进制。
- standalone 和 cluster 共用同一方法；单 key 方法天然满足 Cluster slot 约束。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


