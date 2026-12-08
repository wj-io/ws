# MySQL 原生 module：建表

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, create_table)` — 用结构化列定义创建表，类型白名单校验后再生成 DDL。（implemented）

---

## module.call(instance, create_table)

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-create-table`。

### 名称

module.call(instance, create_table)

### 完整签名

module.call(instance,"lua","create_table",table,columns,options?): Result|nil,error

### 分类

建表

### 用途

用结构化列定义创建表，类型白名单校验后再生成 DDL。

### 行为与约束

- columns 是非空数组，元素字段：name、type 必填；null/not_null、primary、auto_increment、unique、default 可选。
- type 由白名单校验：tinyint/smallint/mediumint/int/integer/bigint/decimal/numeric/float/double/real/bit/bool/boolean、char/varchar/binary/varbinary、text/blob 系列、date/datetime/timestamp/time/year、json、geometry 系列。可带 (n) 或 (p,s)，数值类型可追加 unsigned/zerofill。
- primary=true 的列汇总为一个 PRIMARY KEY (...)；auto_increment/unique 作为列属性。
- default 支持 null/字符串/整数/小数/布尔，以及 {type="blob",value=...}；字符串和二进制值按与 insert 相同的规则转义。
- options.if_not_exists=true 生成 IF NOT EXISTS。enum/set 及未列入白名单的类型请使用 execute 执行受控 DDL。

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

新表名，可带 schema.table；每段最长 64 字节。

#### columns

##### 名称

columns

##### 类型

table

##### 必填

true

##### 行为与约束

非空列定义数组。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

可选 {if_not_exists=true}。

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

表名/列名/类型/属性非法或 columns 为空。

#### MYSQL_SQL

##### 错误码/代码

MYSQL_SQL

##### 行为与约束

生成 SQL 失败。

#### SQL/连接错误

##### 错误码/代码

SQL/连接错误

##### 行为与约束

服务端 DDL 错误文本。

### 具体示例

#### 创建带主键、默认值和 BLOB 的表

##### 标题

创建带主键、默认值和 BLOB 的表

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local r,err=module.call(instance,"lua","create_table","users",{
  {name="id",type="bigint",primary=true,auto_increment=true},
  {name="name",type="varchar(64)",null=false},
  {name="data",type="blob"},
  {name="kind",type="varchar(16)",default="normal"},
},{if_not_exists=true})
assert(r,err)
```

### 限制与注意

- 建表是 DDL；失败不会被自动重试。
- 复杂表选项（外键、分区、CHECK、生成列、enum/set）使用 execute 执行受控 SQL。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


