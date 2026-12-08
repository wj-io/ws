# Redis 原生 module：健康检查

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, ping)` — 借出连接执行 PING。（implemented）

---

## module.call(instance, ping)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-ping`。

### 名称

module.call(instance, ping)

### 完整签名

module.call(instance,"lua","ping"): boolean

### 分类

健康检查

### 用途

借出连接执行 PING。

### 行为与约束

- 成功返回 true；失败返回 false 或 module 错误。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数



### 返回值

#### ok

##### 名称

ok

##### 类型

boolean

##### 行为与约束

连接可用。

### 失败方式

#### REDIS_PING

##### 错误码/代码

REDIS_PING

##### 行为与约束

没有可用连接或 PING 失败。

### 具体示例

#### 探活

##### 标题

探活

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local instance=module.load("ws.redis")
assert(module.call(instance,"lua","ping"))
```

### 限制与注意

- 池在借出时也会按 validate_interval_ms 自动 PING。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


