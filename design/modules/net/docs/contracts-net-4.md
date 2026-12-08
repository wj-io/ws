# TCP、UDP 与 reactor：TCP读写

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `TcpStream:read` — 读取当前可用的一段TCP字节。（implemented）
- `TcpStream:write` — 完整写出ByteBuf可读区。（implemented）

---

## TcpStream:read

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-read`。

### 名称

TcpStream:read

### 完整签名

TcpStream:read([max_bytes[, timeout_ms]]) -> buffer|nil, error

### 分类

TCP读写

### 用途

读取当前可用的一段TCP字节。

### 行为与约束

- 返回ByteBuf，不承诺填满max_bytes，不保留应用消息边界；无后台预读。
- EOF明确返回nil,"EOF"；成功不返回空ByteBuf。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数

#### max_bytes

##### 名称

max_bytes

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

单次最大读取字节，1..1048576。

##### 默认值

65536

#### timeout_ms

##### 名称

timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

毫秒，0..2147483647；省略或0使用network.default_timeout_ms，正数指定本次逻辑时钟期限。

##### 默认值

30000（可由启动配置覆盖）

### 返回值

#### buffer

##### 名称

buffer

##### 类型

ByteBuf|nil

##### 行为与约束

成功为可读ByteBuf，调用者close。 返回只读快照；可推进自身reader_index，不能write/set/clear。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

失败时稳定错误code；成功为nil。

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

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

期限到达；写可能已发送partial字节。

#### CLOSED / MODULE_STOPPING

##### 错误码/代码

CLOSED / MODULE_STOPPING

##### 行为与约束

对象关闭或所属module停止，等待被唤醒。

#### NET_BUSY / NET_LIMIT / NET_MEMORY

##### 错误码/代码

NET_BUSY / NET_LIMIT / NET_MEMORY

##### 行为与约束

同方向已有操作、资源/背压上限或分配失败。

#### NET_IO

##### 错误码/代码

NET_IO

##### 行为与约束

系统网络错误；不自动重连或重试。

#### EOF

##### 错误码/代码

EOF

##### 行为与约束

对端有序关闭写方向，已读取的数据已交付。

### 限制与注意

- 必须在本module的框架managed Task中调用，即使操作立即完成也一样；可yield，禁止普通coroutine、prepare和不可yield的C回调。
- 同方向只允许一个挂起操作；NET_BUSY表示未接纳。运行错误为nil,code；close/超时/停止竞争只完成一次。

### 具体示例

#### Lua兼容片段：读取当前可用的一段TCP字节。

##### 标题

Lua兼容片段：读取当前可用的一段TCP字节。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- stream已连接；当前为框架任务
local data,e=stream:read(65536,1000)
if data then print(data:to_string());data:close() else print(e) end
```

### aliases

- Socket:read

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## TcpStream:write

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-write`。

### 名称

TcpStream:write

### 完整签名

TcpStream:write(buffer[, timeout_ms]) -> count|nil, error, partial

### 分类

TCP读写

### 用途

完整写出ByteBuf可读区。

### 行为与约束

- 成功表示这次字节已交给本地socket，不保证对端业务处理完成；reader_index不前移。
- 提交时保留只读快照，source修改走COW；等待期间占用写背压预算，完成/失败/关闭释放pin。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数

#### buffer

##### 名称

buffer

##### 类型

ByteBuf

##### 必填

true

##### 行为与约束

要写出的可读区；首版不接受普通string，先bytebuf.from。

#### timeout_ms

##### 名称

timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

毫秒，0..2147483647；省略或0使用network.default_timeout_ms，正数指定本次逻辑时钟期限。

##### 默认值

30000（可由启动配置覆盖）

### 返回值

#### count

##### 名称

count

##### 类型

integer|nil

##### 行为与约束

成功为全部可读字节数。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

失败时稳定错误code；成功为nil。

#### partial

##### 名称

partial

##### 类型

integer

##### 行为与约束

失败时已经写入socket的字节数；成功与count一致。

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

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

期限到达；写可能已发送partial字节。

#### CLOSED / MODULE_STOPPING

##### 错误码/代码

CLOSED / MODULE_STOPPING

##### 行为与约束

对象关闭或所属module停止，等待被唤醒。

#### NET_BUSY / NET_LIMIT / NET_MEMORY

##### 错误码/代码

NET_BUSY / NET_LIMIT / NET_MEMORY

##### 行为与约束

同方向已有操作、资源/背压上限或分配失败。

#### NET_IO

##### 错误码/代码

NET_IO

##### 行为与约束

系统网络错误；不自动重连或重试。

### 限制与注意

- 必须在本module的框架managed Task中调用，即使操作立即完成也一样；可yield，禁止普通coroutine、prepare和不可yield的C回调。
- 同方向只允许一个挂起操作；NET_BUSY表示未接纳。运行错误为nil,code；close/超时/停止竞争只完成一次。
- 失败后不能盲目重试全部数据；partial TCP写取消会关闭连接，避免后续写穿插。

### 具体示例

#### Lua兼容片段：完整写出ByteBuf可读区。

##### 标题

Lua兼容片段：完整写出ByteBuf可读区。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local bytebuf=require "ws.bytebuf"
-- 在框架任务中，stream已连接
local data=bytebuf.from("hello")
local count,e,partial=stream:write(data,1000)
data:close()
if not count then print(e,partial) end
```

### aliases

- Socket:write

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


