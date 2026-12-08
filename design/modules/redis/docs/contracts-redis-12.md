# Redis 原生 module：数据结构

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `Reply 映射` — Redis 回复到 Lua 的映射。（implemented）

---

## Reply 映射

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-reply`。

### 名称

Reply 映射

### 完整签名

string/integer/number/boolean/nil/table

### 分类

数据结构

### 用途

Redis 回复到 Lua 的映射。

### 行为与约束

- simple string/bulk/verbatim/bignum → string。
- integer → integer；double → number；boolean → boolean；nil → nil。
- array/set → 1-based 数组；map → string key 表；push → {push=数组}。
- 高层方法会进一步归一化：expire/sismember 返回 boolean，zscore 返回 number，hgetall 返回 {field=,value=} 数组。
- RESP3 类型包括 map/set/push/double/boolean/verbatim/bignum；RESP2 只有 array/string/integer/nil 等基础类型。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数



### 返回值

#### value

##### 名称

value

##### 类型

any

##### 行为与约束

映射后的值。

### 失败方式



### 具体示例

#### 读取

##### 标题

读取

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local instance=module.load("ws.redis")
local v=module.call(instance,"lua","command","GET",{"k"})
```

### 限制与注意

- 嵌套错误保留为 {err=message}。
- RESP3 map 只保留字符串可表示的 key。
- 字符串回复是二进制安全的 Lua 字符串；NUL 字节不会被截断。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


