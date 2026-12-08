# MySQL 原生 module：查询

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, execute)` — 与 query 相同；名称用于无结果集语句。（implemented）
- `module.call(instance, select)` — 查询指定列并用参数化等值条件过滤，返回与 query 相同的结果结构。（implemented）
- `module.call(instance, query)` — 在一个池化连接上执行单条 SQL，返回文本结果集或 OK 字段。（implemented）

---

## module.call(instance, execute)

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-execute`。

### 名称

module.call(instance, execute)

### 完整签名

module.call(instance,"lua","execute",sql, options?: {max_rows?:integer,max_bytes?:integer}): Result|nil,error

### 分类

查询

### 用途

与 query 相同；名称用于无结果集语句。

### 行为与约束

- 行为、错误和连接归还与 query 一致。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/mysql/module.c

### 参数

#### sql

##### 名称

sql

##### 类型

string

##### 行为与约束

单条 SQL。

##### 必填

true

#### options

##### 名称

options

##### 类型

table|nil

##### 行为与约束

结果边界；max_rows 默认 1000，max_bytes 默认 4 MiB。

##### 必填

false

### 返回值

#### result

##### 名称

result

##### 类型

any|nil

##### 行为与约束

OK 结果或结果集。 包含 truncated。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

错误。

### 失败方式



### 具体示例

#### 更新

##### 标题

更新

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local instance=module.load("ws.mysql")
local r=module.call(instance,"lua","execute","UPDATE t SET n=n+1")
```

### 限制与注意

- 不自动重试写操作。
- 超过 max_rows/max_bytes 时停止存储并标记 truncated，剩余行仍从连接读取以保持连接可复用。
- module.call 的返回值由调用方 VM 按调用方定义的 max_payload_bytes 编码；调用方默认 64 KiB 时大结果会返回 BAD_PAYLOAD。Web 示例的 app 定义设为 8 MiB。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


---

## module.call(instance, select)

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-select`。

### 名称

module.call(instance, select)

### 完整签名

module.call(instance,"lua","select",table,columns?,conditions?,options?): Result|nil,error

### 分类

查询

### 用途

查询指定列并用参数化等值条件过滤，返回与 query 相同的结果结构。

### 行为与约束

- columns 省略、nil 或空数组时生成 SELECT *；否则每个列名作为标识符加反引号。
- conditions 省略/nil/空数组时不加 WHERE；非空时按 AND 组合等值条件，NULL 生成 IS NULL。
- options 支持 max_rows（1..10000，默认 1000）和 max_bytes（1024..16 MiB，默认 4 MiB）。
- 结果包含 columns/rows/truncated；超限时停止存储并标记 truncated。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/mysql/module.c

### 参数

#### table

##### 名称

table

##### 类型

string

##### 必填

true

##### 行为与约束

目标表名，可带 schema.table。

#### columns

##### 名称

columns

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选列名数组；nil/空表示 *。

#### conditions

##### 名称

conditions

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选等值条件数组；空/nil 表示不过滤。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选 max_rows/max_bytes。

### 返回值

#### result

##### 名称

result

##### 类型

table|nil

##### 行为与约束

columns/rows/truncated 或 nil。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

MYSQL_ARGUMENT、SQL/连接错误或 nil。

### 失败方式

#### MYSQL_ARGUMENT

##### 错误码/代码

MYSQL_ARGUMENT

##### 行为与约束

表名/列名/条件结构或 options 非法。

#### SQL/连接错误

##### 错误码/代码

SQL/连接错误

##### 行为与约束

服务端错误文本。

### 具体示例

#### 查询所有字段

##### 标题

查询所有字段

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local r,err=module.call(instance,"lua","select","users")
if r then print(#r.rows) end
```

#### 所有字段 + 条件

##### 标题

所有字段 + 条件

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local r,err=module.call(instance,"lua","select","users",nil,{
  {column="id",value=7},
},{max_rows=100})
```

#### 按 id 查询指定列

##### 标题

按 id 查询指定列

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local r,err=module.call(instance,"lua","select","users",{"id","name"},{
  {column="id",value=7},
},{max_rows=100})
if r then print(r.rows[1].name) end
```

### 限制与注意

- columns 省略、nil 或空数组都表示 SELECT *，不需要知道表结构。
- 只想传条件时可写 select(table, nil, conditions, options)。
- 需要 JOIN/ORDER BY/聚合/LIKE 等复杂 SQL 时使用 query。
- 调用方 module 的 max_payload_bytes 必须容纳返回结果，否则 BAD_PAYLOAD。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


---

## module.call(instance, query)

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-query`。

### 名称

module.call(instance, query)

### 完整签名

module.call(instance,"lua","query",sql, options?: {max_rows?:integer,max_bytes?:integer}): Result|nil,error

### 分类

查询

### 用途

在一个池化连接上执行单条 SQL，返回文本结果集或 OK 字段。

### 行为与约束

- worker 线程执行 mysql_real_query/mysql_store_result；Lua 任务异步等待。
- 错误返回 nil,message；连接按错误类型复用或关闭。
- 不支持多语句、LOAD DATA、预处理语句。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/mysql/module.c

### 参数

#### sql

##### 名称

sql

##### 类型

string

##### 行为与约束

单条 SQL。

##### 必填

true

#### options

##### 名称

options

##### 类型

table|nil

##### 行为与约束

结果边界；max_rows 默认 1000，max_bytes 默认 4 MiB。

##### 必填

false

### 返回值

#### result

##### 名称

result

##### 类型

any|nil

##### 行为与约束

rows/columns 或 affected_rows/insert_id/warning_count/info。 包含 truncated。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

错误文本。

### 失败方式

#### MYSQL_AUTH

##### 错误码/代码

MYSQL_AUTH

##### 行为与约束

认证失败。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

连接/命令超时。

### 具体示例

#### 查询

##### 标题

查询

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local instance=module.load("ws.mysql")
local r,err=module.call(instance,"lua","query","SELECT id FROM t",{max_rows=500})
if r then print(r.rows[1].id) end
```

### 限制与注意

- 结果值为字符串或 nil。
- 写操作不自动重试。
- 超过 max_rows/max_bytes 时停止存储并标记 truncated，剩余行仍从连接读取以保持连接可复用。
- module.call 的返回值由调用方 VM 按调用方定义的 max_payload_bytes 编码；调用方默认 64 KiB 时大结果会返回 BAD_PAYLOAD。Web 示例的 app 定义设为 8 MiB。
- 字段/值来自外部输入时优先使用 insert/update/select/create_table；它们会校验标识符并转义值。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


