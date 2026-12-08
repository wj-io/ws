# 原生共享只读数据：资源释放

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `SharedSnapshot:close` — 幂等关闭整个读取租约及其派生视图。（implemented）

---

## SharedSnapshot:close

实现状态：**implemented**；契约来源：`docs/api/data/shared.json`，条目 `shared-snapshot-close`。

### 名称

SharedSnapshot:close

### 完整签名

snapshot:close() -> ()

### 分类

资源释放

### 用途

幂等关闭整个读取租约及其派生视图。

### 行为与约束

- 立即把对应 SharedReadLease 标为关闭并释放它对原生版本的 pin；若已不是当前版且无其他 Lease 持有，原生版本可实际释放。
- 关闭影响从该快照取得的所有根视图、子视图和迭代器。已经返回的普通数字、布尔、Lua 字符串不受影响。重复 close 不报错。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值



### 失败方式



### 限制与注意

- 关闭后在普通任务中再次读取该快照、派生视图或迭代器会报 CLOSED_VIEW；需要新数据时从 SharedHandle 重新获取 snapshot。
- Lua <close> 会调用同一关闭操作，推荐用于有明确作用域的快照。
- close 本身允许在清理/准备禁止访问期间执行，不调用业务回调。
- close 不是 GC：包装对象/Lease 小结构在全部包装引用释放后才最终归还，shared.info().leases 不一定当场减少。

### 具体示例

#### Lua兼容片段：手动关闭与派生视图失效

##### 标题

Lua兼容片段：手动关闭与派生视图失效

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在 init 或 dispatch 等普通任务中执行
local shared = require "ws.shared"
local snapshot = shared.open("global_config"):snapshot()
local limits = snapshot:root().limits
local online = limits.online
snapshot:close()
snapshot:close() -- 幂等
assert(not pcall(function() return limits.online end))
print(online) -- 普通本地值仍可用
```

### 实现来源

src/shared/shared.c

### 源码溯源

- `src/shared/shared.c`；SHA-256 `814d4eb8b54182aee5336634e12f4de5fd23c9ad24924f9b9b2d29972c5f7d9a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=shared)。


