# Redis 原生 module：命令

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, command)` — 在一个池化连接上执行一条 Redis 命令。（implemented）

---

## module.call(instance, command)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-command`。

### 名称

module.call(instance, command)

### 完整签名

module.call(instance,"lua","command",name,args?): any|nil,error

### 分类

命令

### 用途

在一个池化连接上执行一条 Redis 命令。

### 行为与约束

- name 是命令名；args 是可选参数数组；支持 string/integer/number/boolean 和 {type="binary",value=...}。
- 普通 Lua 字符串按原始字节传递，支持 NUL；二进制无需额外编码。
- RESP 错误返回 nil,message；连接仍可复用。
- Cluster 模式由 libvalkey 跟随 MOVED/ASK；多 key 命令需保证同 slot。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数

#### name

##### 名称

name

##### 类型

string

##### 行为与约束

命令名，例如 SET。

##### 必填

true

#### args

##### 名称

args

##### 类型

table|nil

##### 行为与约束

参数数组，例如 {"k","v"}；元素支持 string/integer/number/boolean 和 {type="binary",value=...}。

##### 必填

false

### 返回值

#### value

##### 名称

value

##### 类型

any|nil

##### 行为与约束

字符串、整数、数组、map/set、boolean、nil 或 push 表。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

错误。

### 失败方式

#### WRONGPASS

##### 错误码/代码

WRONGPASS

##### 行为与约束

认证失败。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

命令超时。

### 具体示例

#### SET/GET

##### 标题

SET/GET

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local instance=module.load("ws.redis")
assert(module.call(instance,"lua","command","SET",{"k","v"}))
local v=module.call(instance,"lua","command","GET",{"k"})
```

### 限制与注意

- 不应通过本接口执行 MULTI/SUBSCRIBE 等会改变连接模式的命令；需要时使用独立实例。
- RESP3 map 转为 Lua table，key 统一字符串。
- 未封装的高层操作可直接使用本接口；常用字符串/哈希/列表/集合/有序集合操作优先使用对应方法。
- module.call 的返回值由调用方 VM 按调用方定义的 max_payload_bytes 编码；调用方默认 64 KiB 时大结果会返回 BAD_PAYLOAD。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


