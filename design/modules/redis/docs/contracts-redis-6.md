# Redis 原生 module：哈希字段TTL

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, hexpireat)` — 设置 hash 字段的绝对过期时间（Unix 秒）。（implemented）
- `module.call(instance, hpexpire)` — 设置 hash 字段的 TTL（毫秒）。（implemented）
- `module.call(instance, hexpire)` — 设置 hash 字段的 TTL（秒）。（implemented）
- `module.call(instance, hpexpireat)` — 设置 hash 字段的绝对过期时间（Unix 毫秒）。（implemented）
- `module.call(instance, httl)` — 读取 hash 字段剩余 TTL（秒）。（implemented）
- `module.call(instance, hpersist)` — 移除 hash 字段的 TTL。（implemented）
- `module.call(instance, hpttl)` — 读取 hash 字段剩余 TTL（毫秒）。（implemented）

---

## module.call(instance, hexpireat)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-hexpireat`。

### 名称

module.call(instance, hexpireat)

### 完整签名

module.call(instance,"lua","hexpireat",key,unix_seconds,fields,options?): table,error

### 分类

哈希字段TTL

### 用途

设置 hash 字段的绝对过期时间（Unix 秒）。

### 行为与约束

- Redis 7.4+ 的 hash 字段级 TTL；作用于一个 hash key 内的指定字段，不是整个 key。
- 返回数组与 fields 顺序对应，元素为 Redis 状态整数。
- 设置 hash 字段的绝对过期时间（Unix 秒）。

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

#### unix_seconds

##### 名称

unix_seconds

##### 类型

integer

##### 必填

true

##### 行为与约束

Unix 时间戳，秒。

#### fields

##### 名称

fields

##### 类型

table

##### 必填

true

##### 行为与约束

非空 hash 字段数组；字符串支持二进制。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选 NX/XX/GT/LT，最多一个。

### 返回值

#### statuses

##### 名称

statuses

##### 类型

table

##### 行为与约束

与 fields 顺序对应的整数数组。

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

key/fields/时间值非法或 fields 为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端错误文本；旧版本服务端可能返回 unknown command。

### 具体示例

#### 设置 hash 字段的绝对过期时间（Unix 秒）。

##### 标题

设置 hash 字段的绝对过期时间（Unix 秒）。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local s=module.call(instance,"lua","hexpireat","session",2000000000,{"user"})
```

### 限制与注意

- 时间戳已过期时字段立即删除。
- Redis 7.4 之前不支持 hash 字段级 TTL；整个 hash key 的 TTL 使用 expire。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, hpexpire)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-hpexpire`。

### 名称

module.call(instance, hpexpire)

### 完整签名

module.call(instance,"lua","hpexpire",key,milliseconds,fields,options?): table,error

### 分类

哈希字段TTL

### 用途

设置 hash 字段的 TTL（毫秒）。

### 行为与约束

- Redis 7.4+ 的 hash 字段级 TTL；作用于一个 hash key 内的指定字段，不是整个 key。
- 返回数组与 fields 顺序对应，元素为 Redis 状态整数。
- 设置 hash 字段的 TTL（毫秒）。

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

#### milliseconds

##### 名称

milliseconds

##### 类型

integer

##### 必填

true

##### 行为与约束

相对毫秒数。

#### fields

##### 名称

fields

##### 类型

table

##### 必填

true

##### 行为与约束

非空 hash 字段数组；字符串支持二进制。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选 NX/XX/GT/LT，最多一个。

### 返回值

#### statuses

##### 名称

statuses

##### 类型

table

##### 行为与约束

与 fields 顺序对应的整数数组。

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

key/fields/时间值非法或 fields 为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端错误文本；旧版本服务端可能返回 unknown command。

### 具体示例

#### 设置 hash 字段的 TTL（毫秒）。

##### 标题

设置 hash 字段的 TTL（毫秒）。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local s=module.call(instance,"lua","hpexpire","session",60000,{"user"})
```

### 限制与注意

- 状态码与 hexpire 相同。
- Redis 7.4 之前不支持 hash 字段级 TTL；整个 hash key 的 TTL 使用 expire。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, hexpire)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-hexpire`。

### 名称

module.call(instance, hexpire)

### 完整签名

module.call(instance,"lua","hexpire",key,seconds,fields,options?): table,error

### 分类

哈希字段TTL

### 用途

设置 hash 字段的 TTL（秒）。

### 行为与约束

- Redis 7.4+ 的 hash 字段级 TTL；作用于一个 hash key 内的指定字段，不是整个 key。
- 返回数组与 fields 顺序对应，元素为 Redis 状态整数。
- 设置 hash 字段的 TTL（秒）。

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

#### seconds

##### 名称

seconds

##### 类型

integer

##### 必填

true

##### 行为与约束

相对秒数。

#### fields

##### 名称

fields

##### 类型

table

##### 必填

true

##### 行为与约束

非空 hash 字段数组；字符串支持二进制。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选 NX/XX/GT/LT，最多一个。

### 返回值

#### statuses

##### 名称

statuses

##### 类型

table

##### 行为与约束

与 fields 顺序对应的整数数组。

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

key/fields/时间值非法或 fields 为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端错误文本；旧版本服务端可能返回 unknown command。

### 具体示例

#### 设置 hash 字段的 TTL（秒）。

##### 标题

设置 hash 字段的 TTL（秒）。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local s=module.call(instance,"lua","hexpire","session",3600,{"user","data"})
```

### 限制与注意

- 每个字段返回 1=已设置/更新，0=条件不满足，-2=字段或 key 不存在。
- Redis 7.4 之前不支持 hash 字段级 TTL；整个 hash key 的 TTL 使用 expire。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, hpexpireat)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-hpexpireat`。

### 名称

module.call(instance, hpexpireat)

### 完整签名

module.call(instance,"lua","hpexpireat",key,unix_milliseconds,fields,options?): table,error

### 分类

哈希字段TTL

### 用途

设置 hash 字段的绝对过期时间（Unix 毫秒）。

### 行为与约束

- Redis 7.4+ 的 hash 字段级 TTL；作用于一个 hash key 内的指定字段，不是整个 key。
- 返回数组与 fields 顺序对应，元素为 Redis 状态整数。
- 设置 hash 字段的绝对过期时间（Unix 毫秒）。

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

#### unix_milliseconds

##### 名称

unix_milliseconds

##### 类型

integer

##### 必填

true

##### 行为与约束

Unix 时间戳，毫秒。

#### fields

##### 名称

fields

##### 类型

table

##### 必填

true

##### 行为与约束

非空 hash 字段数组；字符串支持二进制。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选 NX/XX/GT/LT，最多一个。

### 返回值

#### statuses

##### 名称

statuses

##### 类型

table

##### 行为与约束

与 fields 顺序对应的整数数组。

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

key/fields/时间值非法或 fields 为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端错误文本；旧版本服务端可能返回 unknown command。

### 具体示例

#### 设置 hash 字段的绝对过期时间（Unix 毫秒）。

##### 标题

设置 hash 字段的绝对过期时间（Unix 毫秒）。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local s=module.call(instance,"lua","hpexpireat","session",2000000000000,{"user"})
```

### 限制与注意

- 时间戳已过期时字段立即删除。
- Redis 7.4 之前不支持 hash 字段级 TTL；整个 hash key 的 TTL 使用 expire。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, httl)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-httl`。

### 名称

module.call(instance, httl)

### 完整签名

module.call(instance,"lua","httl",key,fields): table,error

### 分类

哈希字段TTL

### 用途

读取 hash 字段剩余 TTL（秒）。

### 行为与约束

- Redis 7.4+ 的 hash 字段级 TTL；作用于一个 hash key 内的指定字段，不是整个 key。
- 返回数组与 fields 顺序对应，元素为 Redis 状态整数。
- 读取 hash 字段剩余 TTL（秒）。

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

非空 hash 字段数组；字符串支持二进制。

### 返回值

#### statuses

##### 名称

statuses

##### 类型

table

##### 行为与约束

与 fields 顺序对应的整数数组。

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

key/fields/时间值非法或 fields 为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端错误文本；旧版本服务端可能返回 unknown command。

### 具体示例

#### 读取 hash 字段剩余 TTL（秒）。

##### 标题

读取 hash 字段剩余 TTL（秒）。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local t=module.call(instance,"lua","httl","session",{"user"})
```

### 限制与注意

- -1 表示字段无过期时间，-2 表示字段或 key 不存在。
- Redis 7.4 之前不支持 hash 字段级 TTL；整个 hash key 的 TTL 使用 expire。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, hpersist)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-hpersist`。

### 名称

module.call(instance, hpersist)

### 完整签名

module.call(instance,"lua","hpersist",key,fields): table,error

### 分类

哈希字段TTL

### 用途

移除 hash 字段的 TTL。

### 行为与约束

- Redis 7.4+ 的 hash 字段级 TTL；作用于一个 hash key 内的指定字段，不是整个 key。
- 返回数组与 fields 顺序对应，元素为 Redis 状态整数。
- 移除 hash 字段的 TTL。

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

非空 hash 字段数组；字符串支持二进制。

### 返回值

#### statuses

##### 名称

statuses

##### 类型

table

##### 行为与约束

与 fields 顺序对应的整数数组。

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

key/fields/时间值非法或 fields 为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端错误文本；旧版本服务端可能返回 unknown command。

### 具体示例

#### 移除 hash 字段的 TTL。

##### 标题

移除 hash 字段的 TTL。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local s=module.call(instance,"lua","hpersist","session",{"user"})
```

### 限制与注意

- 1=已移除，0=字段本来没有 TTL，-2=字段或 key 不存在。
- Redis 7.4 之前不支持 hash 字段级 TTL；整个 hash key 的 TTL 使用 expire。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, hpttl)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-hpttl`。

### 名称

module.call(instance, hpttl)

### 完整签名

module.call(instance,"lua","hpttl",key,fields): table,error

### 分类

哈希字段TTL

### 用途

读取 hash 字段剩余 TTL（毫秒）。

### 行为与约束

- Redis 7.4+ 的 hash 字段级 TTL；作用于一个 hash key 内的指定字段，不是整个 key。
- 返回数组与 fields 顺序对应，元素为 Redis 状态整数。
- 读取 hash 字段剩余 TTL（毫秒）。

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

非空 hash 字段数组；字符串支持二进制。

### 返回值

#### statuses

##### 名称

statuses

##### 类型

table

##### 行为与约束

与 fields 顺序对应的整数数组。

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

key/fields/时间值非法或 fields 为空。

#### Redis/连接错误

##### 错误码/代码

Redis/连接错误

##### 行为与约束

服务端错误文本；旧版本服务端可能返回 unknown command。

### 具体示例

#### 读取 hash 字段剩余 TTL（毫秒）。

##### 标题

读取 hash 字段剩余 TTL（毫秒）。

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local t=module.call(instance,"lua","hpttl","session",{"user"})
```

### 限制与注意

- -1 表示无过期时间，-2 表示字段或 key 不存在。
- Redis 7.4 之前不支持 hash 字段级 TTL；整个 hash key 的 TTL 使用 expire。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


