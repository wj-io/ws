# 框架内部 C 接口：类型 / Codec

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsPayload` — 跨VM纯数据字节与进程内ByteBuf sidecar的拥有型payload。（internal）

---

## WsPayload

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-type-payload`。

### 名称

WsPayload

### 完整签名

typedef struct WsPayload { unsigned char *data; size_t size, capacity; uint32_t count; WsBufPin **buffers; size_t buffer_count, buffer_capacity, retained_bytes; } WsPayload;

### 分类

类型 / Codec

### 用途

跨VM纯数据字节与进程内ByteBuf sidecar的拥有型payload。

### 行为与约束

- data 保存按当前构建格式编码的参数值序列，count 单独记录参数个数，因而保留中间/末尾 nil。不是可直接跨主机或跨版本使用的稳定网络/持久化格式。
- ByteBuf pin不写入data原始字节；buffers拥有逐项pin引用。不能直接序列化整个结构或经进程IPC传递；clone使用专门API，不得memcpy复制所有权。

### 实现状态

internal

### 适用语言/范围

C

### 参数

#### data

##### 名称

data

##### 类型

unsigned char *

##### 必填

true

##### 行为与约束

malloc/realloc 所有的缓冲；零参数时可为 NULL。

#### size

##### 名称

size

##### 类型

size_t

##### 必填

true

##### 行为与约束

已经使用的编码字节数。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

data 的分配容量，不一定等于 size。

#### count

##### 名称

count

##### 类型

uint32_t

##### 必填

true

##### 行为与约束

序列参数数；解码必须与 data/size 一起保留。

#### buffers

##### 名称

buffers

##### 类型

WsBufPin **

##### 必填

true

##### 行为与约束

拥有型不可变sidecar引用数组；由clear逐项release。

#### buffer_count

##### 名称

buffer_count

##### 类型

size_t

##### 必填

true

##### 行为与约束

有效pin数。

#### buffer_capacity

##### 名称

buffer_capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

sidecar数组分配槽数，不是逻辑字节数。

#### retained_bytes

##### 名称

retained_bytes

##### 类型

size_t

##### 必填

true

##### 行为与约束

所有pin的可读逻辑字节数总和；不是实际保留backing容量。

### 返回值



### 失败方式



### 限制与注意

- 初始化为 {0}；转交所有权后原持有者须清零，释放使用 ws_payload_clear。
- 不能复制结构后让两份同时拥有同一个 data 指针。

### 具体示例

#### 单一所有者

##### 标题

单一所有者

##### 适用语言/范围

c

##### 错误码/代码

```c
WsPayload payload = {0};
/* ws_payload_encode(...) populates payload */
/* use or transfer the payload exactly once */
ws_payload_clear(&payload);
```

### 实现来源

src/message/codec.h

### 源码溯源

- `src/message/codec.h`；SHA-256 `dbec77e8082e48ed4f4b178dbf4d40a304b3dc4c567e18ba8a76cd86604dc1c6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=codec)。


