# MySQL 原生 module：写入

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, update)` — 用字段/值参数更新满足等值条件的行。（implemented）
- `module.call(instance, insert)` — 用字段/值参数插入一行，标识符和字符串值都不会直接拼接原始 SQL。（implemented）

---

## module.call(instance, update)

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-update`。

### 名称

module.call(instance, update)

### 完整签名

module.call(instance,"lua","update",table,values,conditions): Result|nil,error

### 分类

写入

### 用途

用字段/值参数更新满足等值条件的行。

### 行为与约束

- values 是数组，元素为 {column=列名, value=值, type?=类型}；列名会被反引号引用并转义反引号，不能包含 NUL/控制字符。
- conditions 是非空数组，元素同样为 {column, value, type?}；多个条件按 AND 组合。
- 空 conditions 会被拒绝，避免无条件更新整表。NULL 条件生成 IS NULL；其它值生成 =。
- 字符串/二进制/数值处理与 insert 相同；返回 affected_rows 等 OK 字段。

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

#### values

##### 名称

values

##### 类型

table

##### 必填

true

##### 行为与约束

非空 SET 数组，元素为 {column, value, type?}。

#### conditions

##### 名称

conditions

##### 类型

table

##### 必填

true

##### 行为与约束

非空 WHERE 数组，元素为 {column, value, type?}；等值条件 AND。

### 返回值

#### result

##### 名称

result

##### 类型

table|nil

##### 行为与约束

成功时为 OK 字段表。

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

表名/列名非法、values/conditions 为空或元素结构不支持。

#### MYSQL_SQL

##### 错误码/代码

MYSQL_SQL

##### 行为与约束

生成 SQL 失败。

#### SQL/连接错误

##### 错误码/代码

SQL/连接错误

##### 行为与约束

服务端错误文本。

### 具体示例

#### 按 id 更新文本字段

##### 标题

按 id 更新文本字段

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local r,err=module.call(instance,"lua","update","users",{
  {column="name",value="bob"},
},{{column="id",value=7}})
assert(r,err)
```

### 限制与注意

- 复杂条件（OR、LIKE、IN、范围）仍使用 query 并自行提供完整 SQL。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


---

## module.call(instance, insert)

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-insert`。

### 名称

module.call(instance, insert)

### 完整签名

module.call(instance,"lua","insert",table,values): Result|nil,error

### 分类

写入

### 用途

用字段/值参数插入一行，标识符和字符串值都不会直接拼接原始 SQL。

### 行为与约束

- table 会校验长度并作为标识符加反引号；不能把 SQL 片段当表名执行。
- values 是数组，元素为 {column=列名, value=值, type?=类型}；列名会被反引号引用并转义反引号，不能包含 NUL/控制字符。
- 普通 string 按连接字符集转义后作为字符串字面量；二进制数据使用 type="blob"（或 "binary"），以 X'..' 十六进制字面量发送。
- type="null" 生成 NULL；integer/number/boolean 使用数值字面量。
- 返回与 query 相同的 OK 字段：affected_rows/insert_id/warning_count/info。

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

目标表名，可带 schema.table；每段最长 64 字节。

#### values

##### 名称

values

##### 类型

table

##### 必填

true

##### 行为与约束

非空数组，元素为 {column, value, type?}。type 可选 string/text/blob/binary/integer/int/number/boolean/bool/null。

### 返回值

#### result

##### 名称

result

##### 类型

table|nil

##### 行为与约束

成功时为 OK 字段表；失败为 nil。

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

表名/列名非法、values 为空、元素结构或类型不支持。

#### MYSQL_SQL

##### 错误码/代码

MYSQL_SQL

##### 行为与约束

生成 SQL 失败（例如数值非有限）。

#### SQL/连接错误

##### 错误码/代码

SQL/连接错误

##### 行为与约束

服务端返回的错误文本，连接按错误类型复用或关闭。

### 具体示例

#### 插入文本、二进制和 NULL

##### 标题

插入文本、二进制和 NULL

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local r,err=module.call(instance,"lua","insert","users",{
  {column="name",value="a'b"},
  {column="data",type="blob",value="\0\1\2"},
  {column="note",type="null"},
})
assert(r,err)
```

### 限制与注意

- 列顺序由 values 数组顺序决定。
- 写入不自动重试；需要复杂表达式或函数时继续使用 execute/query。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


