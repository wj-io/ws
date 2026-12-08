# TCP、UDP 与 reactor：启动配置

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `network 配置` — 设置网络资源预算。（implemented）

---

## network 配置

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-limits`。

### 名称

network 配置

### 完整签名

return { network = { max_sockets=4096, max_sockets_per_owner=1024, max_pending=4096, max_write_bytes=67108864, max_write_bytes_per_owner=16777216, max_write_bytes_per_socket=4194304, default_timeout_ms=30000, max_ops_per_poll=128, max_bytes_per_poll=1048576 } }

### 分类

启动配置

### 用途

设置网络资源预算。

### 行为与约束

- 配置在VM启动前验证；owner指精确module实例/VM，不是module定义组。
- 不合法配置使启动失败；预算不能通过多个视图、空消息或零长度报文绕过。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

src/net/runtime_adapter.inc

### 参数

#### network

##### 名称

network

##### 类型

table|nil

##### 行为与约束

可信启动配置的可选子表；字段缺省采用各项默认。

##### 必填

false

##### 默认值

采用默认表

#### network.max_sockets

##### 名称

network.max_sockets

##### 类型

integer|nil

##### 行为与约束

进程reactor活跃socket上限，1..1048576，含listener。

##### 必填

false

##### 默认值

4096

#### network.max_sockets_per_owner

##### 名称

network.max_sockets_per_owner

##### 类型

integer|nil

##### 行为与约束

每module实例socket上限，1..max_sockets。

##### 必填

false

##### 默认值

1024

#### network.max_pending

##### 名称

network.max_pending

##### 类型

integer|nil

##### 行为与约束

进程未释放operation上限，1..1048576，含已完成未释放项。

##### 必填

false

##### 默认值

4096

#### network.max_write_bytes

##### 名称

network.max_write_bytes

##### 类型

integer|nil

##### 行为与约束

进程尚未写入socket的在途逻辑字节上限，正整数且<=SIZE_MAX/2。

##### 必填

false

##### 默认值

67108864

#### network.max_write_bytes_per_owner

##### 名称

network.max_write_bytes_per_owner

##### 类型

integer|nil

##### 行为与约束

每module实例尚未写入socket的在途逻辑字节上限，1..max_write_bytes。

##### 必填

false

##### 默认值

16777216

#### network.max_write_bytes_per_socket

##### 名称

network.max_write_bytes_per_socket

##### 类型

integer|nil

##### 行为与约束

每socket尚未写入socket的在途逻辑字节上限，1..max_write_bytes_per_owner。

##### 必填

false

##### 默认值

4194304

#### network.default_timeout_ms

##### 名称

network.default_timeout_ms

##### 类型

integer|nil

##### 行为与约束

省略/0操作timeout时采用的期限，1..3600000毫秒。

##### 必填

false

##### 默认值

30000

#### network.max_ops_per_poll

##### 名称

network.max_ops_per_poll

##### 类型

integer|nil

##### 行为与约束

每次poll工作配额，1..4096个操作。

##### 必填

false

##### 默认值

128

#### network.max_bytes_per_poll

##### 名称

network.max_bytes_per_poll

##### 类型

integer|nil

##### 行为与约束

每次poll字节配额，65507..67108864字节；避免单连接洪泛饿死其他Task/timer。

##### 必填

false

##### 默认值

1048576

### 返回值



### 失败方式

#### NET_ARGUMENT / BUF_LIMITS / INVALID_CONFIG

##### 错误码/代码

NET_ARGUMENT / BUF_LIMITS / INVALID_CONFIG

##### 行为与约束

类型、范围或字段之间约束不满足，启动失败，不部分应用。

### 限制与注意

- network限制按逻辑发送长度；ByteBuf owner预算保守计实际保留的完整storage，因此小切片也可能占较大预算。
- pool预算同时受启动进程allocator约束；关闭对象后缓存仍可能驻留，trim只释放空闲块。

### 具体示例

#### 可信运行配置片段

##### 标题

可信运行配置片段

##### 适用语言/范围

ws

##### 错误码/代码

```ws
-- 插入运行配置return table；modules/source_root/start仍需正常配置
network = {
   max_sockets = 4096,
   max_sockets_per_owner = 1024,
   max_pending = 4096,
   max_write_bytes = 67108864,
   max_write_bytes_per_owner = 16777216,
   max_write_bytes_per_socket = 4194304,
   default_timeout_ms = 30000,
   max_ops_per_poll = 128,
   max_bytes_per_poll = 1048576,
},
```

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


