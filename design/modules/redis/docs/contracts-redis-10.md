# Redis 原生 module：统计

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, stats)` — 返回池计数快照。（implemented）

---

## module.call(instance, stats)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-stats`。

### 名称

module.call(instance, stats)

### 完整签名

module.call(instance,"lua","stats"): table

### 分类

统计

### 用途

返回池计数快照。

### 行为与约束

- 字段：created/closed/idle/in_use/failures/reconnects/last_error。
- Cluster 模式只统计 Cluster context 创建/关闭。

### 实现状态

implemented

### 适用语言/范围

Lua/WS

### 实现来源

modules/c/redis/module.c

### 参数



### 返回值

#### stats

##### 名称

stats

##### 类型

table

##### 行为与约束

计数快照。

### 失败方式



### 具体示例

#### 统计

##### 标题

统计

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local instance=module.load("ws.redis")
local s=module.call(instance,"lua","stats")
print(s.created,s.idle)
```

### 限制与注意

- in_use 只表示当前 worker 正在使用一个连接。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


