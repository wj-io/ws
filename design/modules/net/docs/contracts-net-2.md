# TCP、UDP 与 reactor：TCP监听

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `net.tcp_listen` — 创建非阻塞TCP监听器。（implemented）
- `TcpListener:accept` — 等待并接受一个TCP连接。（implemented）

---

## net.tcp_listen

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-tcp-listen`。

### 名称

net.tcp_listen

### 完整签名

net.tcp_listen(host, port[, backlog]) -> listener|nil, error

### 分类

TCP监听

### 用途

创建非阻塞TCP监听器。

### 行为与约束

- 监听器只属于当前VM，不能经MQ传递；不会后台accept或预读。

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

#### backlog

##### 名称

backlog

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

待接受连接队列上限，1..65535，传递给操作系统。

##### 默认值

128

### 返回值

#### listener

##### 名称

listener

##### 类型

TcpListener|nil

##### 行为与约束

成功为本VM对象，失败为nil。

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

- 创建时不yield；加载/关闭期间拒绝。
- 虽不yield，仍要求managed Task与测试wait guard；prepare、QUIESCING和非任务调用禁止。

### 具体示例

#### Lua兼容片段：创建非阻塞TCP监听器。

##### 标题

Lua兼容片段：创建非阻塞TCP监听器。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local net=require "ws.net"
return {init=function()
 local listener,e=net.tcp_listen("127.0.0.1",0)
 assert(listener,e);print(listener:local_address().port);listener:close()
end}
```

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## TcpListener:accept

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-accept`。

### 名称

TcpListener:accept

### 完整签名

TcpListener:accept([timeout_ms]) -> stream|nil, error, peer|nil

### 分类

TCP监听

### 用途

等待并接受一个TCP连接。

### 行为与约束

- 返回的stream属于监听器所属VM，不跨线程/VM转移fd；listener close会唤醒等待。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数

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

成功为新连接；调用者close。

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

对端数字地址，失败为nil。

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

#### Lua兼容片段：等待并接受一个TCP连接。

##### 标题

Lua兼容片段：等待并接受一个TCP连接。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 在init/框架任务中，listener由net.tcp_listen创建
local stream,e,peer=listener:accept(1000)
if stream then print(peer.host,peer.port);stream:close() else print(e) end
```

### aliases

- Socket:accept

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


