# MySQL 原生 module：装载

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.load(ws.mysql)` — 从可信系统目录装载 MySQL 原生 module 实例；不需要 runtime 定义。（implemented）

---

## module.load(ws.mysql)

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-load`。

### 名称

module.load(ws.mysql)

### 完整签名

module.load("ws.mysql", options?: table): string

### 分类

装载

### 用途

从可信系统目录装载 MySQL 原生 module 实例；不需要 runtime 定义。

### 行为与约束

- ws.mysql 是内置系统 catalog 成员，动态库由 ws 可执行文件相对目录解析，不来自业务源码或 CWD。
- 固定 multiple；不传 id 时每次创建一个新实例，返回实际实例名（ws.mysql#N）；传入相同 id 会拒绝重复编号。
- 也可在 runtime 的 start 中写 {name="ws.mysql"} 预先启动一个实例；短别名 mysql 归一为 ws.mysql。
- 系统 catalog 已把内部 MQ 上限设为 16 MiB、单条 payload 上限设为 8 MiB，适配查询/命令结果。
- 实例创建或初始化失败按 module 生命周期进入 FAILED，并写 ws.module ERROR。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/mysql/module.c

### 参数

#### options

##### 名称

options

##### 类型

table|nil

##### 行为与约束

module.load 通用选项：instance_mode（必须 multiple）、id、args、timeout_ms、auto_restart。

##### 必填

false

#### options.args

##### 名称

options.args

##### 类型

table|nil

##### 行为与约束

mysql init 参数；可含 section 指定 ws.conf 段名，缺省为 mysql。

##### 必填

false

#### options.args.section

##### 名称

options.args.section

##### 类型

string|nil

##### 必填

false

##### 默认值

mysql

##### 行为与约束

配置段名；默认 mysql。不同实例可指定不同段，例如 app_mysql、report_mysql。

### 返回值

#### instance

##### 名称

instance

##### 类型

string

##### 行为与约束

实际实例名，形如 ws.mysql#1；后续 module.call/module.send/module.stop 使用该名称。

### 失败方式

#### SYSTEM_MODULE_NOT_BUILT

##### 错误码/代码

SYSTEM_MODULE_NOT_BUILT

##### 行为与约束

部署目录缺少对应原生动态库。

#### MODULE_START_FAILED

##### 错误码/代码

MODULE_START_FAILED

##### 行为与约束

实例创建或初始化失败。

#### SYSTEM_MODULE_MODE_CONFLICT

##### 错误码/代码

SYSTEM_MODULE_MODE_CONFLICT

##### 行为与约束

options.instance_mode 与固定 multiple 不一致。

### 具体示例

#### 直接装载系统 module

##### 标题

直接装载系统 module

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local db=module.load("ws.mysql")
local ok,err=module.call(db,"lua","ping")
assert(ok,err)
```

### 限制与注意

- 不再需要 modules 中的 native_library、multiple 或 max_payload_bytes 定义；这些由系统 catalog 提供。
- 每个 load/spawn 得到独立池和 worker；需要并发时使用多个实例，不要共享实例名。
- 部署时需保证 libmariadb 可加载。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


