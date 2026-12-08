# WCP 可靠 UDP：WCP

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WcpListener:close` — 幂等关闭本地资源。（implemented）
- `wcp.statistics` — 统计字段。（implemented）
- `WcpSession:close` — 幂等关闭本地资源。（implemented）
- `WcpSession:local_address` — 查询本地UDP地址。（implemented）
- `WcpSession:send` — 将完整消息接纳到有界发送队列。（implemented）
- `WcpSession:peer_address` — 查询远端UDP地址。（implemented）
- `wcp.link_options` — 每link策略选项。（implemented）

---

## WcpListener:close

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-wcplistener-close`。

### 名称

WcpListener:close

### 完整签名

WcpListener:close() -> true

### 分类

WCP

### 用途

幂等关闭本地资源。

### 行为与约束

- 不yield；可用于<close>。listener关闭其全部会话；session关闭自身。
- 当前close不发送远端CLOSE包；远端通过空闲超时发现。资源释放不等待ACK，不能视作已排空发送队列。
- GC兜底，module停止/重启/OOM原生清理，不依赖finalizer；在途UDP/已接纳业务副作用不能撤销。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数



### 返回值

#### closed

##### 名称

closed

##### 类型

boolean

##### 行为与约束

成功总为true。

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

## wcp.statistics

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-stats-fields`。

### 名称

wcp.statistics

### 完整签名

statistics: WcpStats

### 分类

WCP

### 用途

统计字段。

### 行为与约束

- 整数计数不代表业务完成；listener仅sessions/pending_accept/state有意义，其余为0。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数



### 返回值

#### statistics.state

##### 名称

statistics.state

##### 类型

string

##### 行为与约束

CONNECTING/READY/RECONNECTING；失败对象返回nil,code。

#### statistics.sessions

##### 名称

statistics.sessions

##### 类型

integer

##### 行为与约束

listener保留的session数；session对象为0。

#### statistics.links

##### 名称

statistics.links

##### 类型

integer

##### 行为与约束

session已创建link数；listener为0。

#### statistics.send_bytes

##### 名称

statistics.send_bytes

##### 类型

integer

##### 行为与约束

session尚未完成的payload逻辑字节。

#### statistics.receive_bytes

##### 名称

statistics.receive_bytes

##### 类型

integer

##### 行为与约束

session仍保留的接收payload总字节。

#### statistics.pending_accept

##### 名称

statistics.pending_accept

##### 类型

integer

##### 行为与约束

listener可accept的会话数；session为0。

#### statistics.ready_messages

##### 名称

statistics.ready_messages

##### 类型

integer

##### 行为与约束

session可recv的完整消息数；listener为0。

#### statistics.sent_packets

##### 名称

statistics.sent_packets

##### 类型

integer

##### 行为与约束

已排入本地UDP待发队列的数据包次数，含重传。

#### statistics.retransmits

##### 名称

statistics.retransmits

##### 类型

integer

##### 行为与约束

数据重传次数。

#### statistics.received_packets

##### 名称

statistics.received_packets

##### 类型

integer

##### 行为与约束

校验通过且匹配会话的协议包数。

#### statistics.dropped_packets

##### 名称

statistics.dropped_packets

##### 类型

integer

##### 行为与约束

重复、越窗、接收背压或latest替换的包/片段数。

#### statistics.rto_ms

##### 名称

statistics.rto_ms

##### 类型

integer

##### 行为与约束

当前RTO毫秒；session初始200。

#### statistics.srtt_ms

##### 名称

statistics.srtt_ms

##### 类型

integer

##### 行为与约束

平滑RTT毫秒；尚无有效样本为0。

#### statistics.cwnd_bytes

##### 名称

statistics.cwnd_bytes

##### 类型

integer

##### 行为与约束

session拥塞窗口字节；初始max(14600,mtu)。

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

## WcpSession:close

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-wcpsession-close`。

### 名称

WcpSession:close

### 完整签名

WcpSession:close() -> true

### 分类

WCP

### 用途

幂等关闭本地资源。

### 行为与约束

- 不yield；可用于<close>。listener关闭其全部会话；session关闭自身。
- 当前close不发送远端CLOSE包；远端通过空闲超时发现。资源释放不等待ACK，不能视作已排空发送队列。
- GC兜底，module停止/重启/OOM原生清理，不依赖finalizer；在途UDP/已接纳业务副作用不能撤销。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数



### 返回值

#### closed

##### 名称

closed

##### 类型

boolean

##### 行为与约束

成功总为true。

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

## WcpSession:local_address

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-wcpsession-local-address`。

### 名称

WcpSession:local_address

### 完整签名

WcpSession:local_address() -> address|nil, error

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

## WcpSession:send

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-send`。

### 名称

WcpSession:send

### 完整签名

WcpSession:send(buffer[, link_id]) -> true|nil, error

### 分类

WCP

### 用途

将完整消息接纳到有界发送队列。

### 行为与约束

- 不yield；true只表示本地接纳，不表示UDP已提交、对端ACK或业务完成。接纳后最终失败可能异步发生并写日志。
- 读取调用时buffer可读区间，保存不可变原生快照，不推进原reader_index；原包装可立即close/修改，写时COW。
- reliable/control支持分片，按link独立有序；latest/lossy仅支持单包(max=mtu-47)，允许丢失。latest只替换尚未分配SN的待发消息；拒绝时保留旧队列。
- 接纳发送不随Task结束或其它等待超时撤销。关闭组件会释放未完成数据，不提供flush/receipt承诺。
- 大消息切片如会放大实际保留存储，datagram采用预算内复制；不承诺每个包都零复制。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数

#### buffer

##### 名称

buffer

##### 类型

ByteBuf

##### 行为与约束

当前VM打开的ByteBuf，空消息允许。

##### 必填

true

#### link_id

##### 名称

link_id

##### 类型

integer|nil

##### 行为与约束

0..255；按需创建，含link0在内最多max_links。

##### 必填

false

##### 默认值

0

### 返回值

#### accepted

##### 名称

accepted

##### 类型

boolean|nil

##### 行为与约束

成功true；失败nil。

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

## WcpSession:peer_address

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-wcpsession-peer-address`。

### 名称

WcpSession:peer_address

### 完整签名

WcpSession:peer_address() -> address|nil, error

### 分类

WCP

### 用途

查询远端UDP地址。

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

## wcp.link_options

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-link-options`。

### 名称

wcp.link_options

### 完整签名

options.links[]: WcpLinkOptions

### 分类

WCP

### 用途

每link策略选项。

### 行为与约束

- 两端应配置一致；独立序号/队列，共享session RTT/cwnd/pacing。
- control和reliable均使用快速重传；priority显式控制顺序，单link每轮最多4新包；不提供严格带宽比例保证。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数

#### id

##### 名称

id

##### 类型

integer

##### 行为与约束

0..255且不重复。

##### 必填

true

#### policy

##### 名称

policy

##### 类型

string

##### 行为与约束

reliable/control/latest/lossy；后两者仅单片。

##### 必填

false

##### 默认值

reliable

#### priority

##### 名称

priority

##### 类型

integer

##### 行为与约束

-100..100；越大越先调度，同优先级轮转。

##### 必填

false

##### 默认值

0

### 返回值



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


