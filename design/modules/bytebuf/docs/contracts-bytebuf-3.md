# ByteBuf 与共享池：启动配置

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `bytebuf 配置` — 设置ByteBuf原生内存池资源预算。（implemented）

---

## bytebuf 配置

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-limits`。

### 名称

bytebuf 配置

### 完整签名

return { bytebuf = { process_bytes=268435456, owner_bytes=67108864, cache_bytes=16777216, max_buffer_bytes=16777216, max_segments=64, max_views=8192 } }

### 分类

启动配置

### 用途

设置ByteBuf原生内存池资源预算。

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

#### bytebuf

##### 名称

bytebuf

##### 类型

table|nil

##### 行为与约束

可信启动配置的可选子表；字段缺省采用各项默认。

##### 必填

false

##### 默认值

采用默认表

#### bytebuf.process_bytes

##### 名称

bytebuf.process_bytes

##### 类型

integer|nil

##### 行为与约束

进程pool原生驻留预算，1MiB..16GiB，包含活数据、缓存与描述符。

##### 必填

false

##### 默认值

268435456

#### bytebuf.owner_bytes

##### 名称

bytebuf.owner_bytes

##### 类型

integer|nil

##### 行为与约束

每个module实例保守预算，64KiB..1GiB且<=process_bytes；view/pin按完整backing容量+描述符计费。

##### 必填

false

##### 默认值

67108864

#### bytebuf.cache_bytes

##### 名称

bytebuf.cache_bytes

##### 类型

integer|nil

##### 行为与约束

空闲block缓存上限，0..process_bytes；0禁用缓存。

##### 必填

false

##### 默认值

16777216

#### bytebuf.max_buffer_bytes

##### 名称

bytebuf.max_buffer_bytes

##### 类型

integer|nil

##### 行为与约束

单buffer最大逻辑容量，1..67108864字节。

##### 必填

false

##### 默认值

16777216

#### bytebuf.max_segments

##### 名称

bytebuf.max_segments

##### 类型

integer|nil

##### 行为与约束

单组合/快照片段上限，1..256。

##### 必填

false

##### 默认值

64

#### bytebuf.max_views

##### 名称

bytebuf.max_views

##### 类型

integer|nil

##### 行为与约束

每module实例存活view+pin合计上限，1..65536；owner_views与owner_pins分别统计。

##### 必填

false

##### 默认值

8192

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
bytebuf = {
   process_bytes = 268435456,
   owner_bytes = 67108864,
   cache_bytes = 16777216,
   max_buffer_bytes = 16777216,
   max_segments = 64,
   max_views = 8192,
},
```

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


