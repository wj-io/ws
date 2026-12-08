# Redis 原生 module：生命周期

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.call(instance, close)` — 关闭实例的空闲连接/Cluster context。（implemented）

---

## module.call(instance, close)

实现状态：**implemented**；契约来源：`docs/api/data/redis.json`，条目 `redis-close`。

### 名称

module.call(instance, close)

### 完整签名

module.call(instance,"lua","close"): boolean

### 分类

生命周期

### 用途

关闭实例的空闲连接/Cluster context。

### 行为与约束

- standalone 关闭所有 idle valkeyContext；cluster 释放 cluster context。
- 下一次 command 会重新建立。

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

总是 true。

### 失败方式



### 具体示例

#### 关闭池

##### 标题

关闭池

##### 适用语言/范围

WS

##### 错误码/代码

```WS
local instance=module.load("ws.redis")
module.call(instance,"lua","close")
```

### 限制与注意

- 不中断正在执行的 worker 命令。

### 源码溯源

- `modules/c/redis/module.c`；SHA-256 `1bfa6a3b8ce60bcf29005373a0ff1bf1d884f30ebcc21e67b32cbdbfef058cad`；[实现归属](http://127.0.0.1:8770/p/ws/?node=redis)。


