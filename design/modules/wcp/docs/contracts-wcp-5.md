# WCP 可靠 UDP：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_wcp_close` — 内部原生接口：ws_wcp_close（implemented）
- `ws_wcp_address` — 内部原生接口：ws_wcp_address（implemented）
- `ws_wcp_take_failure` — 内部原生接口：ws_wcp_take_failure（implemented）
- `原生WCP类型` — 原生WCP句柄与公开结构。（implemented）

---

## ws_wcp_close

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-close`。

### 名称

ws_wcp_close

### 完整签名

void ws_wcp_close(WsWcp *engine, uint64_t owner, WsWcpHandle handle);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_close

### 行为与约束

- 幂等按owner+token关闭；listener级联，session独立关闭。不等待排空、不发远端通知。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/wcp.h

### 参数

#### engine

##### 名称

engine

##### 类型

WsWcp *

##### 必填

true

##### 行为与约束

当前provider创建的引擎，所属worker调用；除destroy/close_owner/step/complete/next_deadline/take_failure明确允许NULL外须有效。不得跨provider释放。

#### owner

##### 名称

owner

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

非零module incarnation/原生所有者ID。句柄只能由创建时owner操作。

#### handle

##### 名称

handle

##### 类型

WsWcpHandle

##### 必填

true

##### 行为与约束

本owner创建的listener或session token；close幂等，其它接口遇到失效token返回WCP_CLOSED。

### 返回值



### 失败方式

#### 失败状态

##### 错误码/代码

失败状态

##### 行为与约束

默认1成功/0失败（error常量code）；create失败NULL；complete/take_failure为是否认领/取出；void清理幂等。调用者按本文约定处理正常EMPTY与实际失败，宿主记录失败日志。

### 限制与注意

- 仅内部C/宿主使用；归属worker线程调用，无Lua回调或yield。
- 动态调用经已验证WsIoApiV1函数表，同进程同provider，net/owner须覆盖所持资源生命周期。
- error输出为借用常量code；失败摘要由宿主负责日志，同一失败避免逐层重复。

### 具体示例

#### 原生有界默认配置

##### 标题

原生有界默认配置

##### 适用语言/范围

c

##### 错误码/代码

```c
WsWcpConfig config;
api->ws_wcp_config_default(&config);
int valid=api->ws_wcp_config_validate(&config);
/* api为已验证函数表；valid为1后将config传给ws_wcp_open。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/wcp.h`；SHA-256 `78160d5213f71919b650b3cff9c2dc52c496c11c868568bde441abe49bce7c0e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_wcp_address

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-address`。

### 名称

ws_wcp_address

### 完整签名

int ws_wcp_address(WsWcp *engine, uint64_t owner, WsWcpHandle handle, bool peer, WsNetAddress *out, const char **error);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_address

### 行为与约束

- 写入独立地址值；1成功/0错误，无fd转交。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/wcp.h

### 参数

#### engine

##### 名称

engine

##### 类型

WsWcp *

##### 必填

true

##### 行为与约束

当前provider创建的引擎，所属worker调用；除destroy/close_owner/step/complete/next_deadline/take_failure明确允许NULL外须有效。不得跨provider释放。

#### owner

##### 名称

owner

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

非零module incarnation/原生所有者ID。句柄只能由创建时owner操作。

#### handle

##### 名称

handle

##### 类型

WsWcpHandle

##### 必填

true

##### 行为与约束

本owner创建的listener或session token；close幂等，其它接口遇到失效token返回WCP_CLOSED。

#### peer

##### 名称

peer

##### 类型

bool

##### 必填

true

##### 行为与约束

true查询session远端，false查询底层UDP本地地址；listener不支持peer查询。

#### out

##### 名称

out

##### 类型

WsNetAddress *

##### 必填

true

##### 行为与约束

必填调用方输出指针，按签名提供正确布局；具体成功所有权、失败初值见函数说明。

#### error

##### 名称

error

##### 类型

const char **

##### 必填

false

##### 行为与约束

可选const char**输出，失败写入借用常量code；成功不依赖旧值。正常EMPTY与失败分类见函数返回约定。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

写入独立地址值；1成功/0错误，无fd转交。

### 失败方式

#### 失败状态

##### 错误码/代码

失败状态

##### 行为与约束

默认1成功/0失败（error常量code）；create失败NULL；complete/take_failure为是否认领/取出；void清理幂等。调用者按本文约定处理正常EMPTY与实际失败，宿主记录失败日志。

### 限制与注意

- 仅内部C/宿主使用；归属worker线程调用，无Lua回调或yield。
- 动态调用经已验证WsIoApiV1函数表，同进程同provider，net/owner须覆盖所持资源生命周期。
- error输出为借用常量code；失败摘要由宿主负责日志，同一失败避免逐层重复。

### 具体示例

#### 原生有界默认配置

##### 标题

原生有界默认配置

##### 适用语言/范围

c

##### 错误码/代码

```c
WsWcpConfig config;
api->ws_wcp_config_default(&config);
int valid=api->ws_wcp_config_validate(&config);
/* api为已验证函数表；valid为1后将config传给ws_wcp_open。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/wcp.h`；SHA-256 `78160d5213f71919b650b3cff9c2dc52c496c11c868568bde441abe49bce7c0e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_wcp_take_failure

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-take-failure`。

### 名称

ws_wcp_take_failure

### 完整签名

bool ws_wcp_take_failure(WsWcp *engine, WsWcpFailure *out);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_take_failure

### 行为与约束

- true时复制并消费一个有界合并失败摘要；false无结果。code为常量，不含token/payload。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/wcp.h

### 参数

#### engine

##### 名称

engine

##### 类型

WsWcp *

##### 必填

true

##### 行为与约束

当前provider创建的引擎，所属worker调用；除destroy/close_owner/step/complete/next_deadline/take_failure明确允许NULL外须有效。不得跨provider释放。

#### out

##### 名称

out

##### 类型

WsWcpFailure *

##### 必填

true

##### 行为与约束

必填WsWcpFailure*输出；true写入并消费一项合并摘要，code借用常量；false不读取旧内容。

### 返回值

#### result

##### 名称

result

##### 类型

bool

##### 行为与约束

true时复制并消费一个有界合并失败摘要；false无结果。code为常量，不含token/payload。

### 失败方式

#### 失败状态

##### 错误码/代码

失败状态

##### 行为与约束

默认1成功/0失败（error常量code）；create失败NULL；complete/take_failure为是否认领/取出；void清理幂等。调用者按本文约定处理正常EMPTY与实际失败，宿主记录失败日志。

### 限制与注意

- 仅内部C/宿主使用；归属worker线程调用，无Lua回调或yield。
- 动态调用经已验证WsIoApiV1函数表，同进程同provider，net/owner须覆盖所持资源生命周期。
- error输出为借用常量code；失败摘要由宿主负责日志，同一失败避免逐层重复。

### 具体示例

#### 原生有界默认配置

##### 标题

原生有界默认配置

##### 适用语言/范围

c

##### 错误码/代码

```c
WsWcpConfig config;
api->ws_wcp_config_default(&config);
int valid=api->ws_wcp_config_validate(&config);
/* api为已验证函数表；valid为1后将config传给ws_wcp_open。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/wcp.h`；SHA-256 `78160d5213f71919b650b3cff9c2dc52c496c11c868568bde441abe49bce7c0e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## 原生WCP类型

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `wcp-native-types`。

### 名称

原生WCP类型

### 完整签名

typedef struct WsWcp WsWcp;
typedef uint64_t WsWcpHandle;
typedef struct WsWcpConfig {
    unsigned mtu, max_sessions, max_links, max_message_bytes;
    unsigned send_queue_bytes, receive_bytes, queue_packets;
    unsigned handshake_ms, idle_ms, keepalive_ms;
    bool pacing;
    /* Unlisted links use reliable policy/priority0. At most max_links live. */
    unsigned char policy[256];
    int priority[256];
} WsWcpConfig;
typedef struct WsWcpStats {
    unsigned state;
    size_t sessions, links, send_bytes, receive_bytes, pending_accept, ready_messages;
    uint64_t sent_packets, retransmits, received_packets, dropped_packets;
    unsigned rto_ms, srtt_ms, cwnd_bytes;
} WsWcpStats;
/* Async failures are bounded/coalesced by owner+code, never contain payload,
 * token or untrusted text. The host drains and logs count at its boundary. */
typedef struct WsWcpFailure {
    uint64_t owner, handle, count;
    const char *code;
} WsWcpFailure;

### 分类

内部C接口

### 用途

原生WCP句柄与公开结构。

### 行为与约束

- 完整定义见wcp.h；WsWcp为opaque engine，WsWcpHandle为引擎内世代token。
- WsWcpConfig字段与wcp.options一致，policy[256]为0..3，priority[256]为-100..100；未配置元素为0。
- WsWcpStats与wcp.statistics对应，state原生枚举为CONNECTING=0/READY=1/RECONNECTING=2/CLOSED=3。
- WsWcpFailure字段为owner、handle、count及借用常量code；最多32项，按owner/code合并；溢出明确WCP_DIAGNOSTIC_OVERFLOW。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/wcp.h

### 参数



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

- WsWcp
- WsWcpHandle
- WsWcpConfig
- WsWcpStats
- WsWcpFailure

### 源码溯源

- `clib/wsio/include/wsio/wcp.h`；SHA-256 `78160d5213f71919b650b3cff9c2dc52c496c11c868568bde441abe49bce7c0e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


