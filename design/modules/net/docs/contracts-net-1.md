# TCP、UDP 与 reactor：TCP连接

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `net.tcp_connect` — 连接数字IP的TCP端点。（implemented）
- `TcpStream:shutdown_write` — 关闭TCP写方向，保留读方向。（implemented）

---

## net.tcp_connect

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-tcp-connect`。

### 名称

net.tcp_connect

### 完整签名

net.tcp_connect(host, port[, timeout_ms]) -> stream|nil, error

### 分类

TCP连接

### 用途

连接数字IP的TCP端点。

### 行为与约束

- 连接通过reactor完成，成功返回所属VM的stream；失败不返回半初始化对象。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数

#### host

##### 名称

host

##### 类型

string

##### 必填

true

##### 行为与约束

数字IPv4/IPv6地址，不执行DNS；IPv6 scope_id通过地址文本的数字zone表达。

#### port

##### 名称

port

##### 类型

integer

##### 必填

true

##### 行为与约束

目标端口，1..65535。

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

#### stream

##### 名称

stream

##### 类型

TcpStream|nil

##### 行为与约束

成功连接；由调用者close。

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

### 限制与注意

- 必须在本module的框架managed Task中调用，即使操作立即完成也一样；可yield，禁止普通coroutine、prepare和不可yield的C回调。
- 同方向只允许一个挂起操作；NET_BUSY表示未接纳。运行错误为nil,code；close/超时/停止竞争只完成一次。

### 具体示例

#### Lua兼容片段：连接数字IP的TCP端点。

##### 标题

Lua兼容片段：连接数字IP的TCP端点。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local net=require "ws.net"
return {init=function()
 local stream,e=net.tcp_connect("127.0.0.1",8080,1000)
 if stream then stream:close() else print(e) end
end}
```

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## TcpStream:shutdown_write

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-shutdown-write`。

### 名称

TcpStream:shutdown_write

### 完整签名

TcpStream:shutdown_write() -> true|nil, error

### 分类

TCP连接

### 用途

关闭TCP写方向，保留读方向。

### 行为与约束

- 发送FIN，不丢弃已经可读的数据；后续read仍可等待响应或EOF。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数



### 返回值

#### ok

##### 名称

ok

##### 类型

boolean|nil

##### 行为与约束

成功true，失败nil。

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

### 限制与注意

- 不yield；不等同完整close。
- 虽不yield，仍要求managed Task与测试wait guard；prepare、QUIESCING和非任务调用禁止。

### 具体示例

#### Lua兼容片段：关闭TCP写方向，保留读方向。

##### 标题

Lua兼容片段：关闭TCP写方向，保留读方向。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在框架任务中，stream已连接
assert(stream:shutdown_write())
local response,e=stream:read(1024,1000)
if response then response:close() else print(e) end
```

### aliases

- Socket:shutdown_write

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


