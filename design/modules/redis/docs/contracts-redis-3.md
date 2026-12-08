# Redis 原生 module：配置

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, config)` — 读取当前非敏感连接、配置段名和池参数。（implemented）
- `module.call(instance, configure)` — 更新 Redis/Cluster 连接与池参数并重启实例 worker；Web 表单使用该入口。（implemented）
- `init / 配置` — 初始化实例配置；读取单实例/Cluster、认证和池参数。（implemented）

---

## module.call(instance, config)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-config`。

### 名称

module.call(instance, config)

### 完整签名

module.call(instance,"lua","config"): table

### 分类

配置

### 用途

读取当前非敏感连接、配置段名和池参数。

### 行为与约束

- 返回普通 Lua 表，不包含密码；has_password 只表示是否已设置密码。
- section 是 init 选择的 ws.conf 段名，可用于确认多实例是否读取了预期配置。
- 字段：host, port, username, has_password, section, mode, initial_nodes, database, protocol, pool_max, pool_idle_timeout_ms, pool_max_lifetime_ms, pool_validate_interval_ms, pool_reset_on_release。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数



### 返回值

#### config

##### 名称

config

##### 类型

table

##### 行为与约束

当前配置快照。

### 失败方式



### 具体示例

#### 读取当前段名与池参数

##### 标题

读取当前段名与池参数

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local instance=module.load("ws.redis")
local c=module.call(instance,"lua","config")
print(c.section,c.host,c.port,c.pool_max)
```

### 限制与注意

- config 不重新读取 ws.conf，也不连接数据库/Redis；返回的是实例当前内存配置。
- cluster 模式的 protocol 返回 2；standalone 返回实际协商的 2 或 3。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## module.call(instance, configure)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-configure`。

### 名称

module.call(instance, configure)

### 完整签名

module.call(instance,"lua","configure",config): boolean | nil, string | nil

### 分类

配置

### 用途

更新 Redis/Cluster 连接与池参数并重启实例 worker；Web 表单使用该入口。

### 行为与约束

- section 只能在 init 时选择；configure 不会重新读取另一个配置段。
- config 是普通表，只覆盖提供的字段；未提供字段沿用当前配置。
- mode=standalone 使用 host/port；mode=cluster 使用 initial_nodes，为空时用 host:port。
- 成功后停止 worker、关闭空闲连接/Cluster context、应用配置并启动新 worker。
- Cluster 连接失败时返回 nil,error；命令在 context 不可用时返回 REDIS_CLUSTER。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数

#### config.section

##### 名称

config.section

##### 类型

string|nil

##### 必填

false

##### 行为与约束

仅允许等于当前实例的 init 段名；传入不同值返回 REDIS_SECTION，配置不变。

#### config

##### 名称

config

##### 类型

table

##### 行为与约束

连接与池覆盖字段。

##### 必填

true

#### config.host

##### 名称

config.host

##### 类型

string

##### 行为与约束

Redis host。

##### 必填

false

#### config.port

##### 名称

config.port

##### 类型

integer

##### 行为与约束

1..65535。

##### 必填

false

#### config.username

##### 名称

config.username

##### 类型

string

##### 行为与约束

ACL 用户名。

##### 必填

false

#### config.password

##### 名称

config.password

##### 类型

string

##### 行为与约束

密码。

##### 必填

false

#### config.database

##### 名称

config.database

##### 类型

integer

##### 行为与约束

0..15。

##### 必填

false

#### config.mode

##### 名称

config.mode

##### 类型

string

##### 行为与约束

standalone 或 cluster。

##### 必填

false

#### config.initial_nodes

##### 名称

config.initial_nodes

##### 类型

string

##### 行为与约束

Cluster 初始节点，逗号分隔。

##### 必填

false

#### config.protocol

##### 名称

config.protocol

##### 类型

integer

##### 行为与约束

standalone 为 2 或 3；cluster 会按 2 生效，因为 libvalkey cluster 客户端不提供 RESP3 协商。

##### 必填

false

#### config.pool_max

##### 名称

config.pool_max

##### 类型

integer

##### 行为与约束

1..1024。

##### 必填

false

#### config.pool_acquire_timeout_ms

##### 名称

config.pool_acquire_timeout_ms

##### 类型

integer

##### 行为与约束

0..3600000。

##### 必填

false

#### config.pool_idle_timeout_ms

##### 名称

config.pool_idle_timeout_ms

##### 类型

integer

##### 行为与约束

0..86400000。

##### 必填

false

#### config.pool_max_lifetime_ms

##### 名称

config.pool_max_lifetime_ms

##### 类型

integer

##### 行为与约束

0..86400000。

##### 必填

false

#### config.pool_validate_interval_ms

##### 名称

config.pool_validate_interval_ms

##### 类型

integer

##### 行为与约束

0..3600000。

##### 必填

false

#### config.pool_max_connect_attempts

##### 名称

config.pool_max_connect_attempts

##### 类型

integer

##### 行为与约束

1..10。

##### 必填

false

#### config.pool_reset_on_release

##### 名称

config.pool_reset_on_release

##### 类型

boolean

##### 行为与约束

归还前是否 RESET 并重新认证。

##### 必填

false

### 返回值

#### ok

##### 名称

ok

##### 类型

boolean?

##### 行为与约束

成功 true；失败 nil。

#### error

##### 名称

error

##### 类型

string?

##### 行为与约束

错误码/文本。

### 失败方式

#### REDIS_SECTION

##### 错误码/代码

REDIS_SECTION

##### 行为与约束

试图在 configure 中切换 init 配置段。

#### REDIS_CONFIG

##### 错误码/代码

REDIS_CONFIG

##### 行为与约束

字段/模式/范围非法。

#### REDIS_CONNECT

##### 错误码/代码

REDIS_CONNECT

##### 行为与约束

Cluster 连接失败。

#### REDIS_WORKER

##### 错误码/代码

REDIS_WORKER

##### 行为与约束

worker 启动失败。

#### REDIS_CLUSTER

##### 错误码/代码

REDIS_CLUSTER

##### 行为与约束

Cluster context 不可用。

### 具体示例

#### Web 表单配置

##### 标题

Web 表单配置

##### 适用语言/范围

Lua/WS

##### 错误码/代码

```Lua/WS
local instance=module.load("ws.redis")
local ok,err=module.call(instance,"lua","configure",{
  host="127.0.0.1",port=6379,mode="standalone",protocol=3
})
```

### 限制与注意

- 会重启 worker；不要在高频请求路径反复调用。
- Cluster 模式由 libvalkey 管理节点/slot。
- 设置 protocol=3 后，HELLO 3 失败会使连接失败，不会静默退回 RESP2。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


---

## init / 配置

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-init`。

### 名称

init / 配置

### 完整签名

init({section?}) reads [redis] by default; defaults < selected section

### 分类

配置

### 用途

初始化实例配置；读取单实例/Cluster、认证和池参数。

### 行为与约束

- section 来自 module.load args.section，缺省为 redis；只读取该实例选择的段。
- standalone 支持 RESP2（protocol=2）和 RESP3（protocol=3，发送 HELLO 3）；RESP3 需要 Redis/Valkey 6.0+。cluster 当前由 libvalkey cluster 客户端固定使用 RESP2。
- mode=standalone 使用 host/port；mode=cluster 使用 initial_nodes。
- protocol=2 或 3；默认 3，连接后发送 HELLO 3。
- init 不建立连接；第一次 command 时按需连接。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数

#### section

##### 名称

section

##### 类型

string|nil

##### 必填

false

##### 默认值

redis

##### 行为与约束

ws.conf 段名；由 module.load args.section 传入，缺省 redis。只影响本实例的初始配置读取。

#### host

##### 名称

host

##### 类型

string

##### 行为与约束

默认 127.0.0.1。

##### 必填

false

##### 默认值

127.0.0.1

#### port

##### 名称

port

##### 类型

integer

##### 行为与约束

默认 6379。

##### 必填

false

##### 默认值

6379

#### mode

##### 名称

mode

##### 类型

string

##### 行为与约束

standalone 或 cluster；默认 standalone。

##### 必填

false

##### 默认值

standalone

#### initial_nodes

##### 名称

initial_nodes

##### 类型

string

##### 行为与约束

Cluster 初始节点，逗号分隔。

##### 必填

false

#### username

##### 名称

username

##### 类型

string

##### 行为与约束

ACL 用户名。

##### 必填

false

#### password

##### 名称

password

##### 类型

string

##### 行为与约束

密码；不写日志。

##### 必填

false

#### database

##### 名称

database

##### 类型

integer

##### 行为与约束

0..15；默认 0。

##### 必填

false

##### 默认值

0

#### protocol

##### 名称

protocol

##### 类型

integer

##### 行为与约束

standalone 为 2（RESP2）或 3（RESP3，HELLO 3）；默认 3。cluster 当前固定为 2。

##### 必填

false

##### 默认值

3

#### pool_max

##### 名称

pool_max

##### 类型

integer

##### 行为与约束

第一版每实例一个 worker；pool_max 作为配置上界保留，多 worker 池后续实现。

##### 必填

false

##### 默认值

8

#### pool_acquire_timeout_ms

##### 名称

pool_acquire_timeout_ms

##### 类型

integer

##### 行为与约束

默认 5000。

##### 必填

false

##### 默认值

5000

#### pool_idle_timeout_ms

##### 名称

pool_idle_timeout_ms

##### 类型

integer

##### 行为与约束

默认 60000。

##### 必填

false

##### 默认值

60000

#### pool_max_lifetime_ms

##### 名称

pool_max_lifetime_ms

##### 类型

integer

##### 行为与约束

默认 300000。

##### 必填

false

##### 默认值

300000

#### pool_validate_interval_ms

##### 名称

pool_validate_interval_ms

##### 类型

integer

##### 行为与约束

默认 30000。

##### 必填

false

##### 默认值

30000

#### pool_max_connect_attempts

##### 名称

pool_max_connect_attempts

##### 类型

integer

##### 行为与约束

默认 3。

##### 必填

false

##### 默认值

3

#### pool_connect_backoff_ms

##### 名称

pool_connect_backoff_ms

##### 类型

integer

##### 行为与约束

默认 50。

##### 必填

false

##### 默认值

50

#### pool_connect_backoff_max_ms

##### 名称

pool_connect_backoff_max_ms

##### 类型

integer

##### 行为与约束

默认 2000。

##### 必填

false

##### 默认值

2000

#### pool_reset_on_release

##### 名称

pool_reset_on_release

##### 类型

boolean

##### 行为与约束

归还前是否 RESET 并重新认证；默认 true。

##### 必填

false

##### 默认值

true

### 返回值



### 失败方式

#### CONF_SECTION_NOT_FOUND

##### 错误码/代码

CONF_SECTION_NOT_FOUND

##### 行为与约束

缺段时使用默认值。

#### REDIS_CONF

##### 错误码/代码

REDIS_CONF

##### 行为与约束

配置错误。

### 具体示例

#### [redis]
host=cache.example.com
port=6379
password=${REDIS_PASSWORD}
mode=standalone
protocol=3
pool_max=16

##### 标题

[redis]
host=cache.example.com
port=6379
password=${REDIS_PASSWORD}
mode=standalone
protocol=3
pool_max=16

##### 适用语言/范围

INI

##### 错误码/代码

```INI
[redis]
host=cache.example.com
port=6379
password=${REDIS_PASSWORD}
mode=standalone
protocol=3
pool_max=16
```

### 限制与注意

- Cluster 模式由 libvalkey 管理节点与 slot；池参数主要作用于 standalone。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


