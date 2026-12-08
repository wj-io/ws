# MySQL 原生 module：配置

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `init / 配置` — 初始化实例配置；读取 host/port/认证和连接池参数。（implemented）
- `module.call(instance, config)` — 读取当前非敏感连接、配置段名和池参数。（implemented）
- `module.call(instance, configure)` — 更新连接/池参数并重启实例 worker；Web 表单使用该入口。（implemented）

---

## init / 配置

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-init`。

### 名称

init / 配置

### 完整签名

init({section?}) reads [mysql] by default; defaults < selected section

### 分类

配置

### 用途

初始化实例配置；读取 host/port/认证和连接池参数。

### 行为与约束

- section 来自 module.load args.section，缺省为 mysql；只读取该实例选择的段。
- section 缺失时使用默认值；其它配置读取失败使 init 失败。
- 连接在第一次 query/execute 时按需建立；init 不连接数据库。
- 每个实例独立配置、独立池；修改配置需重启实例。
- pool_min>0 时由 worker 线程在启动后预热连接，不阻塞运行时线程；连接失败保留 last_error 并在后续归还时重试补齐。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/mysql/module.c

### 参数

#### section

##### 名称

section

##### 类型

string|nil

##### 必填

false

##### 默认值

mysql

##### 行为与约束

ws.conf 段名；由 module.load args.section 传入，缺省 mysql。只影响本实例的初始配置读取。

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

默认 3306。

##### 必填

false

##### 默认值

3306

#### user

##### 名称

user

##### 类型

string

##### 行为与约束

默认 root。

##### 必填

false

##### 默认值

root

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

string

##### 行为与约束

可选默认数据库。

##### 必填

false

#### charset

##### 名称

charset

##### 类型

string

##### 行为与约束

默认 utf8mb4。

##### 必填

false

##### 默认值

utf8mb4

#### ssl_enforce

##### 名称

ssl_enforce

##### 类型

boolean

##### 行为与约束

是否强制 TLS；默认 false。

##### 必填

false

##### 默认值

false

#### ssl_verify

##### 名称

ssl_verify

##### 类型

boolean

##### 行为与约束

是否校验证书；默认 false。

##### 必填

false

##### 默认值

false

#### pool_min

##### 名称

pool_min

##### 类型

integer

##### 必填

false

##### 默认值

0

##### 行为与约束

启动时预热并保持的空闲连接数，范围 0..pool_max；worker 启动时建立，归还连接后补齐。当前每实例仍只有一个 worker，pool_min 主要消除首次连接和空闲回收后的建连延迟；并发查询请使用多个实例。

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

归还前是否 COM_RESET_CONNECTION；默认 true。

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

缺段时使用默认值，不视为失败。

#### MYSQL_CONF

##### 错误码/代码

MYSQL_CONF

##### 行为与约束

配置读取失败或字段非法。

### 具体示例

#### [mysql]
host=db.example.com
port=3306
user=app
password=${MYSQL_PASSWORD}
database=app
pool_min=2
pool_max=16

##### 标题

[mysql]
host=db.example.com
port=3306
user=app
password=${MYSQL_PASSWORD}
database=app
pool_min=2
pool_max=16

##### 适用语言/范围

INI

##### 错误码/代码

```INI
[mysql]
host=db.example.com
port=3306
user=app
password=${MYSQL_PASSWORD}
database=app
pool_min=2
pool_max=16
```

### 限制与注意

- 密码只用于 C 客户端认证；日志只记录安全错误码。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


---

## module.call(instance, config)

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-config`。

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
- 字段：host, port, user, database, charset, section, has_password, pool_min, pool_max, pool_idle_timeout_ms, pool_max_lifetime_ms, pool_validate_interval_ms, pool_reset_on_release。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/mysql/module.c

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
local instance=module.load("ws.mysql")
local c=module.call(instance,"lua","config")
print(c.section,c.host,c.port,c.pool_max)
```

### 限制与注意

- config 不重新读取 ws.conf，也不连接数据库/Redis；返回的是实例当前内存配置。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


---

## module.call(instance, configure)

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-configure`。

### 名称

module.call(instance, configure)

### 完整签名

module.call(instance,"lua","configure",config): boolean | nil, string | nil

### 分类

配置

### 用途

更新连接/池参数并重启实例 worker；Web 表单使用该入口。

### 行为与约束

- section 只能在 init 时选择；configure 不会重新读取另一个配置段。
- config 是普通表，只覆盖提供的字段；未提供的字段沿用当前配置。
- 配置校验失败返回 nil,error，不修改旧连接。
- 成功后停止当前 worker、关闭空闲连接、应用新配置并启动新 worker；在途命令完成或受超时约束后切换。
- 密码只用于 C 客户端认证，不写入日志。
- pool_min 大于 pool_max 时返回 MYSQL_CONFIG，旧配置和 worker 保持不变。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/mysql/module.c

### 参数

#### config.section

##### 名称

config.section

##### 类型

string|nil

##### 必填

false

##### 行为与约束

仅允许等于当前实例的 init 段名；传入不同值返回 MYSQL_SECTION/REDIS_SECTION，配置不变。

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

MySQL host；空值拒绝。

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

#### config.user

##### 名称

config.user

##### 类型

string

##### 行为与约束

账号；空值拒绝。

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

string

##### 行为与约束

可选数据库。

##### 必填

false

#### config.charset

##### 名称

config.charset

##### 类型

string

##### 行为与约束

字符集。

##### 必填

false

#### config.pool_min

##### 名称

config.pool_min

##### 类型

integer

##### 必填

false

##### 行为与约束

0..config.pool_max；重启 worker 后按新值预热。必须不大于 pool_max。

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

归还前是否清理会话。

##### 必填

false

#### config.ssl_enforce

##### 名称

config.ssl_enforce

##### 类型

boolean

##### 行为与约束

是否强制 TLS。

##### 必填

false

#### config.ssl_verify

##### 名称

config.ssl_verify

##### 类型

boolean

##### 行为与约束

是否校验证书。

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

#### MYSQL_SECTION

##### 错误码/代码

MYSQL_SECTION

##### 行为与约束

试图在 configure 中切换 init 配置段。

#### MYSQL_CONFIG

##### 错误码/代码

MYSQL_CONFIG

##### 行为与约束

字段缺失/类型/范围非法。

#### MYSQL_WORKER

##### 错误码/代码

MYSQL_WORKER

##### 行为与约束

worker 启动失败。

### 具体示例

#### Web 表单配置

##### 标题

Web 表单配置

##### 适用语言/范围

Lua/WS

##### 错误码/代码

```Lua/WS
local instance=module.load("ws.mysql")
local ok,err=module.call(instance,"lua","configure",{
  host="127.0.0.1",port=3306,user="app",password="secret",database="app"
})
```

### 限制与注意

- 会重启 worker；不要在高频请求路径反复调用。
- 旧配置在失败时保持不变。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


