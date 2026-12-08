# TCP、UDP 与 reactor：UDP

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `net.udp_bind` — 创建绑定本地地址的UDP对象。（implemented）
- `UdpSocket:recvfrom` — 等待一条UDP报文。（implemented）
- `UdpSocket:send` — 发送一条UDP报文。（implemented）
- `UdpSocket:sendto` — 发送一条UDP报文。（implemented）
- `net.udp_connect` — 创建已连接UDP对象。（implemented）

---

## net.udp_bind

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-udp-bind`。

### 名称

net.udp_bind

### 完整签名

net.udp_bind(host, port) -> socket|nil, error

### 分类

UDP

### 用途

创建绑定本地地址的UDP对象。

### 行为与约束

- UDP保持报文边界；使用sendto发送到指定peer。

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

端口，0..65535；0由操作系统分配，使用local_address查询。

### 返回值

#### socket

##### 名称

socket

##### 类型

UdpSocket|nil

##### 行为与约束

本VM对象；调用者close。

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

- 不yield；不后台接收。只能由创建它的module使用。
- 虽不yield，仍要求managed Task与测试wait guard；prepare、QUIESCING和非任务调用禁止。

### 具体示例

#### Lua兼容片段：创建绑定本地地址的UDP对象。

##### 标题

Lua兼容片段：创建绑定本地地址的UDP对象。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local net=require "ws.net"
return {init=function()
 local socket,e=net.udp_bind("127.0.0.1",0)
 assert(socket,e);socket:close()
end}
```

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## UdpSocket:recvfrom

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-recvfrom`。

### 名称

UdpSocket:recvfrom

### 完整签名

UdpSocket:recvfrom([max_bytes[, timeout_ms]]) -> buffer|nil, error, peer|nil, truncated

### 分类

UDP

### 用途

等待一条UDP报文。

### 行为与约束

- 每次成功消费一条报文，包括零长度报文；不拼接多条报文。
- 超过max_bytes的报文返回前缀及truncated=true，余下字节丢弃；不会报告未知的完整原长度。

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

接收上限字节，1..65507。

##### 默认值

65507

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

成功为ByteBuf；0字节报文仍返回对象。 返回只读快照；可推进自身reader_index，不能write/set/clear。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

失败时稳定错误code；成功为nil。

#### peer

##### 名称

peer

##### 类型

NetAddress|nil

##### 行为与约束

来源地址；失败nil。

#### truncated

##### 名称

truncated

##### 类型

boolean

##### 行为与约束

成功报文被截断时true；失败false。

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

#### Lua兼容片段：等待一条UDP报文。

##### 标题

Lua兼容片段：等待一条UDP报文。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- socket由net.udp_bind/udp_connect创建；框架任务内
local data,e,peer,truncated=socket:recvfrom(1024,1000)
if data then print(data:readable_bytes(),peer.host,truncated);data:close() else print(e) end
```

### aliases

- Socket:recvfrom

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## UdpSocket:send

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-send`。

### 名称

UdpSocket:send

### 完整签名

UdpSocket:send(buffer[, timeout_ms]) -> count|nil, error

### 分类

UDP

### 用途

发送一条UDP报文。

### 行为与约束

- 使用udp_connect固定的peer，未连接返回NET_NOT_CONNECTED。
- 成功仅表示交给本地socket；不保证交付，不自动重发；提交时pin可读快照。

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

一条报文的可读字节，0..65507；不消耗reader_index。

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

成功为整条报文字节数，空报文为0。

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

#### Lua兼容片段：发送一条UDP报文。

##### 标题

Lua兼容片段：发送一条UDP报文。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local b=require "ws.bytebuf"
-- socket已创建，在框架任务内
local data=b.from("ping")
local count,e=socket:send(data,1000)
data:close();assert(count,e)
```

### aliases

- Socket:send

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## UdpSocket:sendto

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-sendto`。

### 名称

UdpSocket:sendto

### 完整签名

UdpSocket:sendto(buffer, host, port[, timeout_ms]) -> count|nil, error

### 分类

UDP

### 用途

发送一条UDP报文。

### 行为与约束

- 使用显式目标地址。
- 成功仅表示交给本地socket；不保证交付，不自动重发；提交时pin可读快照。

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

一条报文的可读字节，0..65507；不消耗reader_index。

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

#### count

##### 名称

count

##### 类型

integer|nil

##### 行为与约束

成功为整条报文字节数，空报文为0。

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

#### Lua兼容片段：发送一条UDP报文。

##### 标题

Lua兼容片段：发送一条UDP报文。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local b=require "ws.bytebuf"
-- socket已创建，在框架任务内
local data=b.from("ping")
local count,e=socket:sendto(data,"127.0.0.1",9000,1000)
data:close();assert(count,e)
```

### aliases

- Socket:sendto

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## net.udp_connect

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-udp-connect`。

### 名称

net.udp_connect

### 完整签名

net.udp_connect(host, port) -> socket|nil, error

### 分类

UDP

### 用途

创建已连接UDP对象。

### 行为与约束

- UDP保持报文边界；send使用固定peer，连接不执行TCP握手。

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

### 返回值

#### socket

##### 名称

socket

##### 类型

UdpSocket|nil

##### 行为与约束

本VM对象；调用者close。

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

- 不yield；不后台接收。只能由创建它的module使用。
- 虽不yield，仍要求managed Task与测试wait guard；prepare、QUIESCING和非任务调用禁止。

### 具体示例

#### Lua兼容片段：创建已连接UDP对象。

##### 标题

Lua兼容片段：创建已连接UDP对象。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local net=require "ws.net"
return {init=function()
 local socket,e=net.udp_connect("127.0.0.1",9000)
 assert(socket,e);socket:close()
end}
```

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


