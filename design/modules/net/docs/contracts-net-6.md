# TCP、UDP 与 reactor：资源统计

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `net.stats` — 取得当前module网络资源统计。（implemented）

---

## net.stats

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-stats`。

### 名称

net.stats

### 完整签名

net.stats() -> statistics

### 分类

资源统计

### 用途

取得当前module网络资源统计。

### 行为与约束

- 仅是当前时点快照；不包含其他module的socket，也不触发poll/GC。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数



### 返回值

#### statistics

##### 名称

statistics

##### 类型

NetStats

##### 行为与约束

当前module实例的快照。

#### statistics.sockets

##### 名称

statistics.sockets

##### 类型

integer

##### 行为与约束

本module活跃socket数量，含listener。

#### statistics.pending

##### 名称

statistics.pending

##### 类型

integer

##### 行为与约束

挂起或已完成但尚未释放的operation数量。

#### statistics.write_bytes

##### 名称

statistics.write_bytes

##### 类型

integer

##### 行为与约束

当前module尚未写入socket的在途逻辑字节；发送进度推进会减少，完成待释放operation不再计入。原生pin仍由ByteBuf统计体现。

#### statistics.backend

##### 名称

statistics.backend

##### 类型

string

##### 行为与约束

当前平台后端，macOS为kqueue，Linux为epoll。

### 失败方式

#### 参数错误

##### 错误码/代码

参数错误

##### 行为与约束

参数类型、范围错误抛Lua错误；运行失败以nil,code返回。

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

源码加载/prepare期间禁止产生副作用。

### 限制与注意

- 统计为对象/操作生命周期依据，不代表对端状态。

### 具体示例

#### Lua兼容片段：取得当前module网络资源统计。

##### 标题

Lua兼容片段：取得当前module网络资源统计。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local n=require "ws.net"
return {init=function() local s=n.stats();print(s.sockets,s.pending,s.write_bytes) end}
```

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


