# TCP、UDP 与 reactor：地址与释放

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `TcpListener:close` — 幂等关闭本VM网络对象。（implemented）
- `TcpListener:local_address` — 查询本地数字地址。（implemented）
- `TcpStream:peer_address` — 查询对端数字地址。（implemented）
- `TcpStream:local_address` — 查询本地数字地址。（implemented）
- `UdpSocket:local_address` — 查询本地数字地址。（implemented）
- `UdpSocket:peer_address` — 查询对端数字地址。（implemented）
- `UdpSocket:close` — 幂等关闭本VM网络对象。（implemented）
- `TcpStream:close` — 幂等关闭本VM网络对象。（implemented）

---

## TcpListener:close

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-tcplistener-close`。

### 名称

TcpListener:close

### 完整签名

TcpListener:close() -> true

### 分类

地址与释放

### 用途

幂等关闭本VM网络对象。

### 行为与约束

- 释放socket并唤醒挂起操作；取消不执行新的Lua业务回调。
- 允许作为__close/GC清理，module退出期间仍安全；不能经MQ传递socket。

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

boolean

##### 行为与约束

返回true，重复close无副作用。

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

- 不yield；退出不能依赖GC及时性，建议显式close或<close>。

### 具体示例

#### Lua兼容片段：幂等关闭本VM网络对象。

##### 标题

Lua兼容片段：幂等关闭本VM网络对象。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- TcpListener对象已创建
socket:close()
socket:close()
```

### aliases

- Socket:close

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## TcpListener:local_address

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-local-address`。

### 名称

TcpListener:local_address

### 完整签名

TcpListener:local_address() -> address|nil, error

### 分类

地址与释放

### 用途

查询本地数字地址。

### 行为与约束

- 查询不yield；返回table可自由保存修改，不改变socket。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数



### 返回值

#### address

##### 名称

address

##### 类型

NetAddress|nil

##### 行为与约束

成功为独立地址table，不共享原生socket对象。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

失败时稳定错误code；成功为nil。

#### address.host

##### 名称

address.host

##### 类型

string

##### 行为与约束

纯数字IPv4/IPv6文本。

#### address.port

##### 名称

address.port

##### 类型

integer

##### 行为与约束

实际端口，0..65535。

#### address.family

##### 名称

address.family

##### 类型

string

##### 行为与约束

地址族，ipv4或ipv6。

#### address.scope_id

##### 名称

address.scope_id

##### 类型

integer|nil

##### 行为与约束

IPv6非零scope id；无scope时省略。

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

- bind/listen端口0后以这里返回的实际port对外连接。

### 具体示例

#### Lua兼容片段：查询本地数字地址。

##### 标题

Lua兼容片段：查询本地数字地址。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- TcpListener对象已创建
local address,e=socket:local_address()
if address then print(address.host,address.port,address.family) else print(e) end
```

### aliases

- Socket:local_address

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## TcpStream:peer_address

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-tcpstream-peer-address`。

### 名称

TcpStream:peer_address

### 完整签名

TcpStream:peer_address() -> address|nil, error

### 分类

地址与释放

### 用途

查询对端数字地址。

### 行为与约束

- 查询不yield；返回table可自由保存修改，不改变socket。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数



### 返回值

#### address

##### 名称

address

##### 类型

NetAddress|nil

##### 行为与约束

成功为独立地址table，不共享原生socket对象。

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

- 未连接UDP查询peer返回NET_NOT_CONNECTED。

### 具体示例

#### Lua兼容片段：查询对端数字地址。

##### 标题

Lua兼容片段：查询对端数字地址。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- TcpStream对象已创建
local address,e=socket:peer_address()
if address then print(address.host,address.port,address.family) else print(e) end
```

### aliases

- Socket:peer_address

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## TcpStream:local_address

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-tcpstream-local-address`。

### 名称

TcpStream:local_address

### 完整签名

TcpStream:local_address() -> address|nil, error

### 分类

地址与释放

### 用途

查询本地数字地址。

### 行为与约束

- 查询不yield；返回table可自由保存修改，不改变socket。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数



### 返回值

#### address

##### 名称

address

##### 类型

NetAddress|nil

##### 行为与约束

成功为独立地址table，不共享原生socket对象。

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

- bind/listen端口0后以这里返回的实际port对外连接。

### 具体示例

#### Lua兼容片段：查询本地数字地址。

##### 标题

Lua兼容片段：查询本地数字地址。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- TcpStream对象已创建
local address,e=socket:local_address()
if address then print(address.host,address.port,address.family) else print(e) end
```

### aliases

- Socket:local_address

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## UdpSocket:local_address

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-udpsocket-local-address`。

### 名称

UdpSocket:local_address

### 完整签名

UdpSocket:local_address() -> address|nil, error

### 分类

地址与释放

### 用途

查询本地数字地址。

### 行为与约束

- 查询不yield；返回table可自由保存修改，不改变socket。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数



### 返回值

#### address

##### 名称

address

##### 类型

NetAddress|nil

##### 行为与约束

成功为独立地址table，不共享原生socket对象。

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

- bind/listen端口0后以这里返回的实际port对外连接。

### 具体示例

#### Lua兼容片段：查询本地数字地址。

##### 标题

Lua兼容片段：查询本地数字地址。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- UdpSocket对象已创建
local address,e=socket:local_address()
if address then print(address.host,address.port,address.family) else print(e) end
```

### aliases

- Socket:local_address

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## UdpSocket:peer_address

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-udpsocket-peer-address`。

### 名称

UdpSocket:peer_address

### 完整签名

UdpSocket:peer_address() -> address|nil, error

### 分类

地址与释放

### 用途

查询对端数字地址。

### 行为与约束

- 查询不yield；返回table可自由保存修改，不改变socket。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/net/runtime_adapter.inc

### 参数



### 返回值

#### address

##### 名称

address

##### 类型

NetAddress|nil

##### 行为与约束

成功为独立地址table，不共享原生socket对象。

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

- 未连接UDP查询peer返回NET_NOT_CONNECTED。

### 具体示例

#### Lua兼容片段：查询对端数字地址。

##### 标题

Lua兼容片段：查询对端数字地址。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- UdpSocket对象已创建
local address,e=socket:peer_address()
if address then print(address.host,address.port,address.family) else print(e) end
```

### aliases

- Socket:peer_address

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## UdpSocket:close

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-udpsocket-close`。

### 名称

UdpSocket:close

### 完整签名

UdpSocket:close() -> true

### 分类

地址与释放

### 用途

幂等关闭本VM网络对象。

### 行为与约束

- 释放socket并唤醒挂起操作；取消不执行新的Lua业务回调。
- 允许作为__close/GC清理，module退出期间仍安全；不能经MQ传递socket。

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

boolean

##### 行为与约束

返回true，重复close无副作用。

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

- 不yield；退出不能依赖GC及时性，建议显式close或<close>。

### 具体示例

#### Lua兼容片段：幂等关闭本VM网络对象。

##### 标题

Lua兼容片段：幂等关闭本VM网络对象。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- UdpSocket对象已创建
socket:close()
socket:close()
```

### aliases

- Socket:close

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


---

## TcpStream:close

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-tcpstream-close`。

### 名称

TcpStream:close

### 完整签名

TcpStream:close() -> true

### 分类

地址与释放

### 用途

幂等关闭本VM网络对象。

### 行为与约束

- 释放socket并唤醒挂起操作；取消不执行新的Lua业务回调。
- 允许作为__close/GC清理，module退出期间仍安全；不能经MQ传递socket。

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

boolean

##### 行为与约束

返回true，重复close无副作用。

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

- 不yield；退出不能依赖GC及时性，建议显式close或<close>。

### 具体示例

#### Lua兼容片段：幂等关闭本VM网络对象。

##### 标题

Lua兼容片段：幂等关闭本VM网络对象。

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- TcpStream对象已创建
socket:close()
socket:close()
```

### aliases

- Socket:close

### 源码溯源

- `src/net/runtime_adapter.inc`；SHA-256 `e961464842eb3ddc80fc49dcaf1c407695c94925ceb782bc8a502be2d7ecd364`；[实现归属](http://127.0.0.1:8770/p/ws/?node=net)。


