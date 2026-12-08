# WCP 可靠 UDP：WCP

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `wcp.connect` — 连接并等待WCP握手。（implemented）
- `WcpSession:recv` — 等待并取出一条完整消息。（implemented）
- `wcp.listen` — 创建WCP监听器。（implemented）
- `WcpListener:stats` — 读取对象的有界协议统计。（implemented）
- `WcpSession:reconnect` — 显式发起客户端原会话重连。（implemented）
- `WcpListener:local_address` — 查询本地UDP地址。（implemented）
- `WcpListener:accept` — 等待一个完成服务器握手的会话。（implemented）

---

## wcp.connect

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-connect`。

### 名称

wcp.connect

### 完整签名

wcp.connect(host, port[, options[, timeout_ms]]) -> session|nil, error

### 分类

WCP

### 用途

连接并等待WCP握手。

### 行为与约束

- 可yield；成功表示本端收到服务器分配ID/token并完成握手，不表示业务处理完成。
- connect超时关闭本地候选，不保证服务器没有临时会话；服务器没有强认证握手。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数

#### host

##### 名称

host

##### 类型

string

##### 行为与约束

数字IPv4/IPv6地址，不执行DNS；IPv6 zone使用数字scope。

##### 必填

true

#### port

##### 名称

port

##### 类型

integer

##### 行为与约束

目的UDP端口1..65535；0拒绝。

##### 必填

true

#### options

##### 名称

options

##### 类型

WcpOptions|nil

##### 行为与约束

创建时完整验证并复制，后续修改原table不影响组件。详见wcp.options。

##### 必填

false

##### 默认值

框架默认配置

#### timeout_ms

##### 名称

timeout_ms

##### 类型

integer|nil

##### 行为与约束

毫秒，0..3600000；0与省略采用本接口默认值。

##### 必填

false

##### 默认值

accept/recv/reconnect=30000；connect=handshake_ms+100

### 返回值

#### session

##### 名称

session

##### 类型

WcpSession|nil

##### 行为与约束

当前VM会话；调用者close。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

成功nil；失败为稳定错误码。

### 失败方式

#### WCP_ARGUMENT / 参数错误

##### 错误码/代码

WCP_ARGUMENT / 参数错误

##### 行为与约束

非法字段、类型、范围或错误对象种类抛异常；记录安全错误摘要。

#### WCP_BUSY

##### 错误码/代码

WCP_BUSY

##### 行为与约束

同一对象已有同类等待，本次未接纳。

#### WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 错误码/代码

WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 行为与约束

队列、link、会话、原生元数据或ByteBuf预算不足；send拒绝保留旧队列和原buffer。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

等待超时；accept/recv保留对象，connect/reconnect关闭本地候选；已接纳发送/对端状态不保证撤销。

#### WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 错误码/代码

WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 行为与约束

对象、对端或所属module关闭；等待唤醒，资源由原生边界回收。

#### WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 错误码/代码

WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 行为与约束

握手/重连/空闲期限或异步网络失败；会话/端点停止，宿主ws.wcp ERROR有界汇总。

#### WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 错误码/代码

WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 行为与约束

消息过大或两端策略不兼容；首版拒绝reset flags，可丢策略不允许多片；严重协议错误关闭会话。

### 限制与注意

- require("ws.wcp")为当前VM原生组件，server/test profile可用；不需要具名module、MQ或管理权限。
- 除close外均要求managed Task；prepare禁副作用，遵守测试wait guard。对象绑定精确incarnation，不能经MQ共享句柄。
- 无加密或数据包认证；随机会话ID及重连token不是安全传输保证。跨语言必须配置相同link策略。
- 兼容wtools/net/wcp当前自定义变长包头；当前不支持ClearSend/ClearRecv控制标记、不提供自动重连或任意业务Lua datagram layer。
- 协议每10ms有界驱动；每轮输出最多128包/1MiB，端点待发最多64包。全Runtime最多128端点、1024会话、32MiB协议元数据，另受ByteBuf与net限制。
- 实际失败记录ws.wcp ERROR；异步按owner/code有界合并，最多32项、每秒汇总。正常重复/乱序/重传及accept/recv轮询超时不记错误。
- 同步错误最多每Runtime每秒直接记录32次，其余保留有界抑制计数并汇总；异步摘要在关闭/销毁前尽力排出。

### 具体示例

#### Lua兼容片段：在启动任务中握手与回显

##### 标题

Lua兼容片段：在启动任务中握手与回显

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require("ws.module")
local wcp=require("ws.wcp")
local bytebuf=require("ws.bytebuf")
return {init=function()
 local listener=assert(wcp.listen("127.0.0.1",0))
 local port=listener:local_address().port
 module.spawn_child(function()
  local peer=assert(listener:accept(2000))
  local input,e,link=peer:recv(2000);assert(input,e)
  assert(peer:send(input,link));input:close()
 end)
 local client=assert(wcp.connect("127.0.0.1",port))
 local output=bytebuf.from("hello")
 assert(client:send(output));output:close()
 local reply,e=client:recv(2000);assert(reply,e)
 assert(reply:to_string()=="hello");reply:close()
 client:close();listener:close()
end}
```

### aliases



### 源码溯源

- `src/wcp/runtime_adapter.inc`；SHA-256 `cca51a9c31241311f81c80160be98dc0273a7b659ba68b24235e1c650d377a93`；[实现归属](http://127.0.0.1:8770/p/ws/?node=wcp)。


---

## WcpSession:recv

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-recv`。

### 名称

WcpSession:recv

### 完整签名

WcpSession:recv([timeout_ms]) -> buffer|nil, error, link_id|nil

### 分类

WCP

### 用途

等待并取出一条完整消息。

### 行为与约束

- 可yield；每session一个recv等待。每link有序，不保证跨link顺序。
- 完整消息是只读ByteBuf，调用者close；可推进自身reader_index。单片共享存储，多片优先compose；超段数时预算内复制，非任意大包全程零复制。
- ByteBuf可经现有MQ快照规则转交其它VM。慢消费者、重组和乱序缓存共同计receive_bytes并影响通告窗口。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数

#### timeout_ms

##### 名称

timeout_ms

##### 类型

integer|nil

##### 行为与约束

毫秒，0..3600000；0与省略采用本接口默认值。

##### 必填

false

##### 默认值

accept/recv/reconnect=30000；connect=handshake_ms+100

### 返回值

#### buffer

##### 名称

buffer

##### 类型

ByteBuf|nil

##### 行为与约束

拥有的新只读引用；空消息仍返回ByteBuf。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

成功nil；失败为稳定错误码。

#### link_id

##### 名称

link_id

##### 类型

integer|nil

##### 行为与约束

成功0..255，失败nil。

### 失败方式

#### WCP_ARGUMENT / 参数错误

##### 错误码/代码

WCP_ARGUMENT / 参数错误

##### 行为与约束

非法字段、类型、范围或错误对象种类抛异常；记录安全错误摘要。

#### WCP_BUSY

##### 错误码/代码

WCP_BUSY

##### 行为与约束

同一对象已有同类等待，本次未接纳。

#### WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 错误码/代码

WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 行为与约束

队列、link、会话、原生元数据或ByteBuf预算不足；send拒绝保留旧队列和原buffer。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

等待超时；accept/recv保留对象，connect/reconnect关闭本地候选；已接纳发送/对端状态不保证撤销。

#### WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 错误码/代码

WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 行为与约束

对象、对端或所属module关闭；等待唤醒，资源由原生边界回收。

#### WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 错误码/代码

WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 行为与约束

握手/重连/空闲期限或异步网络失败；会话/端点停止，宿主ws.wcp ERROR有界汇总。

#### WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 错误码/代码

WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 行为与约束

消息过大或两端策略不兼容；首版拒绝reset flags，可丢策略不允许多片；严重协议错误关闭会话。

### 限制与注意

- require("ws.wcp")为当前VM原生组件，server/test profile可用；不需要具名module、MQ或管理权限。
- 除close外均要求managed Task；prepare禁副作用，遵守测试wait guard。对象绑定精确incarnation，不能经MQ共享句柄。
- 无加密或数据包认证；随机会话ID及重连token不是安全传输保证。跨语言必须配置相同link策略。
- 兼容wtools/net/wcp当前自定义变长包头；当前不支持ClearSend/ClearRecv控制标记、不提供自动重连或任意业务Lua datagram layer。
- 协议每10ms有界驱动；每轮输出最多128包/1MiB，端点待发最多64包。全Runtime最多128端点、1024会话、32MiB协议元数据，另受ByteBuf与net限制。
- 实际失败记录ws.wcp ERROR；异步按owner/code有界合并，最多32项、每秒汇总。正常重复/乱序/重传及accept/recv轮询超时不记错误。
- 同步错误最多每Runtime每秒直接记录32次，其余保留有界抑制计数并汇总；异步摘要在关闭/销毁前尽力排出。

### 具体示例

#### Lua兼容片段：在启动任务中握手与回显

##### 标题

Lua兼容片段：在启动任务中握手与回显

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require("ws.module")
local wcp=require("ws.wcp")
local bytebuf=require("ws.bytebuf")
return {init=function()
 local listener=assert(wcp.listen("127.0.0.1",0))
 local port=listener:local_address().port
 module.spawn_child(function()
  local peer=assert(listener:accept(2000))
  local input,e,link=peer:recv(2000);assert(input,e)
  assert(peer:send(input,link));input:close()
 end)
 local client=assert(wcp.connect("127.0.0.1",port))
 local output=bytebuf.from("hello")
 assert(client:send(output));output:close()
 local reply,e=client:recv(2000);assert(reply,e)
 assert(reply:to_string()=="hello");reply:close()
 client:close();listener:close()
end}
```

### aliases



### 源码溯源

- `src/wcp/runtime_adapter.inc`；SHA-256 `cca51a9c31241311f81c80160be98dc0273a7b659ba68b24235e1c650d377a93`；[实现归属](http://127.0.0.1:8770/p/ws/?node=wcp)。


---

## wcp.listen

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-listen`。

### 名称

wcp.listen

### 完整签名

wcp.listen(host, port[, options]) -> listener|nil, error

### 分类

WCP

### 用途

创建WCP监听器。

### 行为与约束

- 不yield；立即bind UDP，不等待客户端。后台协议进度由Runtime驱动。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数

#### host

##### 名称

host

##### 类型

string

##### 行为与约束

数字IPv4/IPv6地址，不执行DNS；IPv6 zone使用数字scope。

##### 必填

true

#### port

##### 名称

port

##### 类型

integer

##### 行为与约束

端口0..65535；listen的0由系统分配；连接目标应使用已知非零端口。

##### 必填

true

#### options

##### 名称

options

##### 类型

WcpOptions|nil

##### 行为与约束

创建时完整验证并复制，后续修改原table不影响组件。详见wcp.options。

##### 必填

false

##### 默认值

框架默认配置

### 返回值

#### listener

##### 名称

listener

##### 类型

WcpListener|nil

##### 行为与约束

当前VM拥有；调用者close，关闭时一并关闭其会话。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

成功nil；失败为稳定错误码。

### 失败方式

#### WCP_ARGUMENT / 参数错误

##### 错误码/代码

WCP_ARGUMENT / 参数错误

##### 行为与约束

非法字段、类型、范围或错误对象种类抛异常；记录安全错误摘要。

#### WCP_BUSY

##### 错误码/代码

WCP_BUSY

##### 行为与约束

同一对象已有同类等待，本次未接纳。

#### WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 错误码/代码

WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 行为与约束

队列、link、会话、原生元数据或ByteBuf预算不足；send拒绝保留旧队列和原buffer。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

等待超时；accept/recv保留对象，connect/reconnect关闭本地候选；已接纳发送/对端状态不保证撤销。

#### WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 错误码/代码

WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 行为与约束

对象、对端或所属module关闭；等待唤醒，资源由原生边界回收。

#### WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 错误码/代码

WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 行为与约束

握手/重连/空闲期限或异步网络失败；会话/端点停止，宿主ws.wcp ERROR有界汇总。

#### WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 错误码/代码

WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 行为与约束

消息过大或两端策略不兼容；首版拒绝reset flags，可丢策略不允许多片；严重协议错误关闭会话。

### 限制与注意

- require("ws.wcp")为当前VM原生组件，server/test profile可用；不需要具名module、MQ或管理权限。
- 除close外均要求managed Task；prepare禁副作用，遵守测试wait guard。对象绑定精确incarnation，不能经MQ共享句柄。
- 无加密或数据包认证；随机会话ID及重连token不是安全传输保证。跨语言必须配置相同link策略。
- 兼容wtools/net/wcp当前自定义变长包头；当前不支持ClearSend/ClearRecv控制标记、不提供自动重连或任意业务Lua datagram layer。
- 协议每10ms有界驱动；每轮输出最多128包/1MiB，端点待发最多64包。全Runtime最多128端点、1024会话、32MiB协议元数据，另受ByteBuf与net限制。
- 实际失败记录ws.wcp ERROR；异步按owner/code有界合并，最多32项、每秒汇总。正常重复/乱序/重传及accept/recv轮询超时不记错误。
- 同步错误最多每Runtime每秒直接记录32次，其余保留有界抑制计数并汇总；异步摘要在关闭/销毁前尽力排出。

### 具体示例

#### Lua兼容片段：在启动任务中握手与回显

##### 标题

Lua兼容片段：在启动任务中握手与回显

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require("ws.module")
local wcp=require("ws.wcp")
local bytebuf=require("ws.bytebuf")
return {init=function()
 local listener=assert(wcp.listen("127.0.0.1",0))
 local port=listener:local_address().port
 module.spawn_child(function()
  local peer=assert(listener:accept(2000))
  local input,e,link=peer:recv(2000);assert(input,e)
  assert(peer:send(input,link));input:close()
 end)
 local client=assert(wcp.connect("127.0.0.1",port))
 local output=bytebuf.from("hello")
 assert(client:send(output));output:close()
 local reply,e=client:recv(2000);assert(reply,e)
 assert(reply:to_string()=="hello");reply:close()
 client:close();listener:close()
end}
```

### aliases



### 源码溯源

- `src/wcp/runtime_adapter.inc`；SHA-256 `cca51a9c31241311f81c80160be98dc0273a7b659ba68b24235e1c650d377a93`；[实现归属](http://127.0.0.1:8770/p/ws/?node=wcp)。


---

## WcpListener:stats

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-wcplistener-stats`。

### 名称

WcpListener:stats

### 完整签名

WcpListener:stats() -> statistics|nil, error

### 分类

WCP

### 用途

读取对象的有界协议统计。

### 行为与约束

- 不yield；字段详见wcp.statistics。关闭/失败对象返回nil,code；不是业务送达确认。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数



### 返回值

#### statistics

##### 名称

statistics

##### 类型

WcpStats|nil

##### 行为与约束

当前快照，未采样RTT时srtt_ms=0。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

成功nil；失败为稳定错误码。

### 失败方式

#### WCP_ARGUMENT / 参数错误

##### 错误码/代码

WCP_ARGUMENT / 参数错误

##### 行为与约束

非法字段、类型、范围或错误对象种类抛异常；记录安全错误摘要。

#### WCP_BUSY

##### 错误码/代码

WCP_BUSY

##### 行为与约束

同一对象已有同类等待，本次未接纳。

#### WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 错误码/代码

WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 行为与约束

队列、link、会话、原生元数据或ByteBuf预算不足；send拒绝保留旧队列和原buffer。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

等待超时；accept/recv保留对象，connect/reconnect关闭本地候选；已接纳发送/对端状态不保证撤销。

#### WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 错误码/代码

WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 行为与约束

对象、对端或所属module关闭；等待唤醒，资源由原生边界回收。

#### WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 错误码/代码

WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 行为与约束

握手/重连/空闲期限或异步网络失败；会话/端点停止，宿主ws.wcp ERROR有界汇总。

#### WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 错误码/代码

WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 行为与约束

消息过大或两端策略不兼容；首版拒绝reset flags，可丢策略不允许多片；严重协议错误关闭会话。

### 限制与注意

- require("ws.wcp")为当前VM原生组件，server/test profile可用；不需要具名module、MQ或管理权限。
- 除close外均要求managed Task；prepare禁副作用，遵守测试wait guard。对象绑定精确incarnation，不能经MQ共享句柄。
- 无加密或数据包认证；随机会话ID及重连token不是安全传输保证。跨语言必须配置相同link策略。
- 兼容wtools/net/wcp当前自定义变长包头；当前不支持ClearSend/ClearRecv控制标记、不提供自动重连或任意业务Lua datagram layer。
- 协议每10ms有界驱动；每轮输出最多128包/1MiB，端点待发最多64包。全Runtime最多128端点、1024会话、32MiB协议元数据，另受ByteBuf与net限制。
- 实际失败记录ws.wcp ERROR；异步按owner/code有界合并，最多32项、每秒汇总。正常重复/乱序/重传及accept/recv轮询超时不记错误。
- 同步错误最多每Runtime每秒直接记录32次，其余保留有界抑制计数并汇总；异步摘要在关闭/销毁前尽力排出。

### 具体示例

#### Lua兼容片段：在启动任务中握手与回显

##### 标题

Lua兼容片段：在启动任务中握手与回显

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require("ws.module")
local wcp=require("ws.wcp")
local bytebuf=require("ws.bytebuf")
return {init=function()
 local listener=assert(wcp.listen("127.0.0.1",0))
 local port=listener:local_address().port
 module.spawn_child(function()
  local peer=assert(listener:accept(2000))
  local input,e,link=peer:recv(2000);assert(input,e)
  assert(peer:send(input,link));input:close()
 end)
 local client=assert(wcp.connect("127.0.0.1",port))
 local output=bytebuf.from("hello")
 assert(client:send(output));output:close()
 local reply,e=client:recv(2000);assert(reply,e)
 assert(reply:to_string()=="hello");reply:close()
 client:close();listener:close()
end}
```

### aliases



### 源码溯源

- `src/wcp/runtime_adapter.inc`；SHA-256 `cca51a9c31241311f81c80160be98dc0273a7b659ba68b24235e1c650d377a93`；[实现归属](http://127.0.0.1:8770/p/ws/?node=wcp)。


---

## WcpSession:reconnect

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-reconnect`。

### 名称

WcpSession:reconnect

### 完整签名

WcpSession:reconnect([timeout_ms]) -> true|nil, error

### 分类

WCP

### 用途

显式发起客户端原会话重连。

### 行为与约束

- 仅客户端READY会话可调用，可yield；保留原UDP socket和窗口，按token+各link窗口摘要与服务器核对，不重新创建业务session或重放消息。
- 无自动重连，不承诺NAT迁移工具接口或进程/VM重启后续接。窗口不一致、对端已丢会话或超时会关闭本地session。
- 重连请求若因过多link/较小MTU不能装入单包，以WCP_RECONNECT_TOO_LARGE失败。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数

#### timeout_ms

##### 名称

timeout_ms

##### 类型

integer|nil

##### 行为与约束

毫秒，0..3600000；0与省略采用本接口默认值。

##### 必填

false

##### 默认值

accept/recv/reconnect=30000；connect=handshake_ms+100

### 返回值

#### ready

##### 名称

ready

##### 类型

boolean|nil

##### 行为与约束

收到重连成功响应为true；不代表旧业务副作用可撤销。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

成功nil；失败为稳定错误码。

### 失败方式

#### WCP_ARGUMENT / 参数错误

##### 错误码/代码

WCP_ARGUMENT / 参数错误

##### 行为与约束

非法字段、类型、范围或错误对象种类抛异常；记录安全错误摘要。

#### WCP_BUSY

##### 错误码/代码

WCP_BUSY

##### 行为与约束

同一对象已有同类等待，本次未接纳。

#### WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 错误码/代码

WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 行为与约束

队列、link、会话、原生元数据或ByteBuf预算不足；send拒绝保留旧队列和原buffer。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

等待超时；accept/recv保留对象，connect/reconnect关闭本地候选；已接纳发送/对端状态不保证撤销。

#### WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 错误码/代码

WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 行为与约束

对象、对端或所属module关闭；等待唤醒，资源由原生边界回收。

#### WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 错误码/代码

WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 行为与约束

握手/重连/空闲期限或异步网络失败；会话/端点停止，宿主ws.wcp ERROR有界汇总。

#### WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 错误码/代码

WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 行为与约束

消息过大或两端策略不兼容；首版拒绝reset flags，可丢策略不允许多片；严重协议错误关闭会话。

### 限制与注意

- require("ws.wcp")为当前VM原生组件，server/test profile可用；不需要具名module、MQ或管理权限。
- 除close外均要求managed Task；prepare禁副作用，遵守测试wait guard。对象绑定精确incarnation，不能经MQ共享句柄。
- 无加密或数据包认证；随机会话ID及重连token不是安全传输保证。跨语言必须配置相同link策略。
- 兼容wtools/net/wcp当前自定义变长包头；当前不支持ClearSend/ClearRecv控制标记、不提供自动重连或任意业务Lua datagram layer。
- 协议每10ms有界驱动；每轮输出最多128包/1MiB，端点待发最多64包。全Runtime最多128端点、1024会话、32MiB协议元数据，另受ByteBuf与net限制。
- 实际失败记录ws.wcp ERROR；异步按owner/code有界合并，最多32项、每秒汇总。正常重复/乱序/重传及accept/recv轮询超时不记错误。
- 同步错误最多每Runtime每秒直接记录32次，其余保留有界抑制计数并汇总；异步摘要在关闭/销毁前尽力排出。

### 具体示例

#### Lua兼容片段：在启动任务中握手与回显

##### 标题

Lua兼容片段：在启动任务中握手与回显

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require("ws.module")
local wcp=require("ws.wcp")
local bytebuf=require("ws.bytebuf")
return {init=function()
 local listener=assert(wcp.listen("127.0.0.1",0))
 local port=listener:local_address().port
 module.spawn_child(function()
  local peer=assert(listener:accept(2000))
  local input,e,link=peer:recv(2000);assert(input,e)
  assert(peer:send(input,link));input:close()
 end)
 local client=assert(wcp.connect("127.0.0.1",port))
 local output=bytebuf.from("hello")
 assert(client:send(output));output:close()
 local reply,e=client:recv(2000);assert(reply,e)
 assert(reply:to_string()=="hello");reply:close()
 client:close();listener:close()
end}
```

### aliases



### 源码溯源

- `src/wcp/runtime_adapter.inc`；SHA-256 `cca51a9c31241311f81c80160be98dc0273a7b659ba68b24235e1c650d377a93`；[实现归属](http://127.0.0.1:8770/p/ws/?node=wcp)。


---

## WcpListener:local_address

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-wcplistener-local-address`。

### 名称

WcpListener:local_address

### 完整签名

WcpListener:local_address() -> address|nil, error

### 分类

WCP

### 用途

查询本地UDP地址。

### 行为与约束

- 不yield；返回独立普通table，与ws.net address结构一致。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数



### 返回值

#### address

##### 名称

address

##### 类型

NetAddress|nil

##### 行为与约束

host、port、family及可选scope_id；不暴露fd/token。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

成功nil；失败为稳定错误码。

### 失败方式

#### WCP_ARGUMENT / 参数错误

##### 错误码/代码

WCP_ARGUMENT / 参数错误

##### 行为与约束

非法字段、类型、范围或错误对象种类抛异常；记录安全错误摘要。

#### WCP_BUSY

##### 错误码/代码

WCP_BUSY

##### 行为与约束

同一对象已有同类等待，本次未接纳。

#### WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 错误码/代码

WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 行为与约束

队列、link、会话、原生元数据或ByteBuf预算不足；send拒绝保留旧队列和原buffer。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

等待超时；accept/recv保留对象，connect/reconnect关闭本地候选；已接纳发送/对端状态不保证撤销。

#### WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 错误码/代码

WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 行为与约束

对象、对端或所属module关闭；等待唤醒，资源由原生边界回收。

#### WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 错误码/代码

WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 行为与约束

握手/重连/空闲期限或异步网络失败；会话/端点停止，宿主ws.wcp ERROR有界汇总。

#### WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 错误码/代码

WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 行为与约束

消息过大或两端策略不兼容；首版拒绝reset flags，可丢策略不允许多片；严重协议错误关闭会话。

### 限制与注意

- require("ws.wcp")为当前VM原生组件，server/test profile可用；不需要具名module、MQ或管理权限。
- 除close外均要求managed Task；prepare禁副作用，遵守测试wait guard。对象绑定精确incarnation，不能经MQ共享句柄。
- 无加密或数据包认证；随机会话ID及重连token不是安全传输保证。跨语言必须配置相同link策略。
- 兼容wtools/net/wcp当前自定义变长包头；当前不支持ClearSend/ClearRecv控制标记、不提供自动重连或任意业务Lua datagram layer。
- 协议每10ms有界驱动；每轮输出最多128包/1MiB，端点待发最多64包。全Runtime最多128端点、1024会话、32MiB协议元数据，另受ByteBuf与net限制。
- 实际失败记录ws.wcp ERROR；异步按owner/code有界合并，最多32项、每秒汇总。正常重复/乱序/重传及accept/recv轮询超时不记错误。
- 同步错误最多每Runtime每秒直接记录32次，其余保留有界抑制计数并汇总；异步摘要在关闭/销毁前尽力排出。

### 具体示例

#### Lua兼容片段：在启动任务中握手与回显

##### 标题

Lua兼容片段：在启动任务中握手与回显

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require("ws.module")
local wcp=require("ws.wcp")
local bytebuf=require("ws.bytebuf")
return {init=function()
 local listener=assert(wcp.listen("127.0.0.1",0))
 local port=listener:local_address().port
 module.spawn_child(function()
  local peer=assert(listener:accept(2000))
  local input,e,link=peer:recv(2000);assert(input,e)
  assert(peer:send(input,link));input:close()
 end)
 local client=assert(wcp.connect("127.0.0.1",port))
 local output=bytebuf.from("hello")
 assert(client:send(output));output:close()
 local reply,e=client:recv(2000);assert(reply,e)
 assert(reply:to_string()=="hello");reply:close()
 client:close();listener:close()
end}
```

### aliases



### 源码溯源

- `src/wcp/runtime_adapter.inc`；SHA-256 `cca51a9c31241311f81c80160be98dc0273a7b659ba68b24235e1c650d377a93`；[实现归属](http://127.0.0.1:8770/p/ws/?node=wcp)。


---

## WcpListener:accept

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-accept`。

### 名称

WcpListener:accept

### 完整签名

WcpListener:accept([timeout_ms]) -> session|nil, error

### 分类

WCP

### 用途

等待一个完成服务器握手的会话。

### 行为与约束

- 可yield；每个监听器只允许一个accept等待。TIMEOUT是正常轮询，监听器继续工作。
- Go兼容握手不要求CONNECT_ACK；pending accept与全部session共享max_sessions上限，重复CONNECT在同地址活会话存在时幂等。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数

#### timeout_ms

##### 名称

timeout_ms

##### 类型

integer|nil

##### 行为与约束

毫秒，0..3600000；0与省略采用本接口默认值。

##### 必填

false

##### 默认值

accept/recv/reconnect=30000；connect=handshake_ms+100

### 返回值

#### session

##### 名称

session

##### 类型

WcpSession|nil

##### 行为与约束

服务器会话，精确归属创建监听器的VM。

#### error

##### 名称

error

##### 类型

string|nil

##### 行为与约束

成功nil；失败为稳定错误码。

### 失败方式

#### WCP_ARGUMENT / 参数错误

##### 错误码/代码

WCP_ARGUMENT / 参数错误

##### 行为与约束

非法字段、类型、范围或错误对象种类抛异常；记录安全错误摘要。

#### WCP_BUSY

##### 错误码/代码

WCP_BUSY

##### 行为与约束

同一对象已有同类等待，本次未接纳。

#### WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 错误码/代码

WCP_QUEUE_FULL / WCP_LINK_LIMIT / WCP_LIMIT / WCP_MEMORY

##### 行为与约束

队列、link、会话、原生元数据或ByteBuf预算不足；send拒绝保留旧队列和原buffer。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

等待超时；accept/recv保留对象，connect/reconnect关闭本地候选；已接纳发送/对端状态不保证撤销。

#### WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 错误码/代码

WCP_CLOSED / WCP_PEER_CLOSED / MODULE_STOPPING

##### 行为与约束

对象、对端或所属module关闭；等待唤醒，资源由原生边界回收。

#### WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 错误码/代码

WCP_HANDSHAKE_TIMEOUT / WCP_RECONNECT_TIMEOUT / WCP_TIMEOUT / WCP_SEND_IO / WCP_RECEIVE_IO

##### 行为与约束

握手/重连/空闲期限或异步网络失败；会话/端点停止，宿主ws.wcp ERROR有界汇总。

#### WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 错误码/代码

WCP_MESSAGE_TOO_LARGE / WCP_FRAGMENT_POLICY / WCP_POLICY_MISMATCH / WCP_RESET_UNSUPPORTED / WCP_REASSEMBLY

##### 行为与约束

消息过大或两端策略不兼容；首版拒绝reset flags，可丢策略不允许多片；严重协议错误关闭会话。

### 限制与注意

- require("ws.wcp")为当前VM原生组件，server/test profile可用；不需要具名module、MQ或管理权限。
- 除close外均要求managed Task；prepare禁副作用，遵守测试wait guard。对象绑定精确incarnation，不能经MQ共享句柄。
- 无加密或数据包认证；随机会话ID及重连token不是安全传输保证。跨语言必须配置相同link策略。
- 兼容wtools/net/wcp当前自定义变长包头；当前不支持ClearSend/ClearRecv控制标记、不提供自动重连或任意业务Lua datagram layer。
- 协议每10ms有界驱动；每轮输出最多128包/1MiB，端点待发最多64包。全Runtime最多128端点、1024会话、32MiB协议元数据，另受ByteBuf与net限制。
- 实际失败记录ws.wcp ERROR；异步按owner/code有界合并，最多32项、每秒汇总。正常重复/乱序/重传及accept/recv轮询超时不记错误。
- 同步错误最多每Runtime每秒直接记录32次，其余保留有界抑制计数并汇总；异步摘要在关闭/销毁前尽力排出。

### 具体示例

#### Lua兼容片段：在启动任务中握手与回显

##### 标题

Lua兼容片段：在启动任务中握手与回显

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require("ws.module")
local wcp=require("ws.wcp")
local bytebuf=require("ws.bytebuf")
return {init=function()
 local listener=assert(wcp.listen("127.0.0.1",0))
 local port=listener:local_address().port
 module.spawn_child(function()
  local peer=assert(listener:accept(2000))
  local input,e,link=peer:recv(2000);assert(input,e)
  assert(peer:send(input,link));input:close()
 end)
 local client=assert(wcp.connect("127.0.0.1",port))
 local output=bytebuf.from("hello")
 assert(client:send(output));output:close()
 local reply,e=client:recv(2000);assert(reply,e)
 assert(reply:to_string()=="hello");reply:close()
 client:close();listener:close()
end}
```

### aliases



### 源码溯源

- `src/wcp/runtime_adapter.inc`；SHA-256 `cca51a9c31241311f81c80160be98dc0273a7b659ba68b24235e1c650d377a93`；[实现归属](http://127.0.0.1:8770/p/ws/?node=wcp)。


