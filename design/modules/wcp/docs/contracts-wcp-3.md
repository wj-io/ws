# WCP 可靠 UDP：WCP

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WcpSession:stats` — 读取对象的有界协议统计。（implemented）
- `wcp.options` — 创建选项与默认值。（implemented）

---

## WcpSession:stats

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-wcpsession-stats`。

### 名称

WcpSession:stats

### 完整签名

WcpSession:stats() -> statistics|nil, error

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

## wcp.options

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-options`。

### 名称

wcp.options

### 完整签名

options: WcpOptions

### 分类

WCP

### 用途

创建选项与默认值。

### 行为与约束

- 配置只在listen/connect时验证复制；不在线修改，不读取全局配置段。
- 自适应RTO默认200ms，范围50..8000ms；窗口64包；session共享最大在途262144字节。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/wcp/runtime_adapter.inc

### 参数

#### mtu

##### 名称

mtu

##### 类型

integer

##### 行为与约束

本机输出UDP数据报总长度256..32767，头预留47字节；单片payload=mtu-47。输入硬上限32767字节，超长报文拒绝。

##### 必填

false

##### 默认值

1200

#### max_sessions

##### 名称

max_sessions

##### 类型

integer

##### 行为与约束

每端点1..128，包括待accept/已关闭但未close的用户session。

##### 必填

false

##### 默认值

128

#### max_links

##### 名称

max_links

##### 类型

integer

##### 行为与约束

每session1..16，包含隐式link0。

##### 必填

false

##### 默认值

16

#### max_message_bytes

##### 名称

max_message_bytes

##### 类型

integer

##### 行为与约束

1..16777216字节；另受queue_packets/ByteBuf限制。

##### 必填

false

##### 默认值

1048576

#### send_queue_bytes

##### 名称

send_queue_bytes

##### 类型

integer

##### 行为与约束

max_message_bytes..16777216字节；session全部link待发与未ACK payload总计。

##### 必填

false

##### 默认值

4194304

#### receive_bytes

##### 名称

receive_bytes

##### 类型

integer

##### 行为与约束

max_message_bytes..16777216字节；session乱序、重组、未取走消息总计。

##### 必填

false

##### 默认值

2097152

#### queue_packets

##### 名称

queue_packets

##### 类型

integer

##### 行为与约束

1..4096；每link待发片段上限，也限制session待交付消息数。

##### 必填

false

##### 默认值

2048

#### handshake_ms

##### 名称

handshake_ms

##### 类型

integer

##### 行为与约束

50..60000毫秒，握手/重连协议期限。

##### 必填

false

##### 默认值

2000

#### idle_ms

##### 名称

idle_ms

##### 类型

integer

##### 行为与约束

1000..3600000毫秒，未收到有效会话包则失败。

##### 必填

false

##### 默认值

30000

#### keepalive_ms

##### 名称

keepalive_ms

##### 类型

integer

##### 行为与约束

50..idle_ms-1毫秒，空闲窗口探测/保活间隔。

##### 必填

false

##### 默认值

1000

#### pacing

##### 名称

pacing

##### 类型

boolean

##### 行为与约束

是否启用session共享的令牌桶发送节奏。

##### 必填

false

##### 默认值

true

#### links

##### 名称

links

##### 类型

WcpLinkOptions[]

##### 行为与约束

最多16项稠密数组，id唯一；未列出link默认为reliable/priority0；配置不预建link。

##### 必填

false

##### 默认值

[]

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


