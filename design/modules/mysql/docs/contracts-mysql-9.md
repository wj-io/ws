# MySQL 原生 module：数据结构

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `Result 字段` — query/execute 的返回结构。（implemented）

---

## Result 字段

实现状态：**implemented**；契约来源：`docs/api/data/mysql.json`，条目 `mysql-result`。

### 名称

Result 字段

### 完整签名

rows, columns, affected_rows, insert_id, warning_count, info

### 分类

数据结构

### 用途

query/execute 的返回结构。

### 行为与约束

- rows 每项是 {column=string|nil}。
- columns 是列名数组。
- OK 语句使用 affected_rows/insert_id/warning_count/info。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/mysql/module.c

### 参数



### 返回值

#### result

##### 名称

result

##### 类型

table

##### 行为与约束

rows/columns/affected_rows/insert_id/warning_count/info/truncated。

### 失败方式



### 具体示例

#### 读取

##### 标题

读取

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local row=r.rows[1]; print(row.id)
```

### 限制与注意

- 文本协议不自动把数字列转换为 number。

### 源码溯源

- `modules/c/mysql/module.c`；SHA-256 `13a428c18ce1754a707bdc7314b30d46caed4fb5812edf2a9d31999bc9fc729b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=mysql)。


