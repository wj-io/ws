# WCP 可靠 UDP：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_wcp_config_validate` — 内部原生接口：ws_wcp_config_validate（implemented）
- `ws_wcp_send` — 内部原生接口：ws_wcp_send（implemented）
- `ws_wcp_accept` — 内部原生接口：ws_wcp_accept（implemented）
- `ws_wcp_destroy` — 内部原生接口：ws_wcp_destroy（implemented）
- `ws_wcp_layout` — 内部原生接口：ws_wcp_layout（implemented）
- `ws_wcp_config_default` — 内部原生接口：ws_wcp_config_default（implemented）
- `ws_wcp_open` — 内部原生接口：ws_wcp_open（implemented）
- `ws_wcp_create` — 内部原生接口：ws_wcp_create（implemented）
- `ws_wcp_next_deadline` — 内部原生接口：ws_wcp_next_deadline（implemented）
- `ws_wcp_receive` — 内部原生接口：ws_wcp_receive（implemented）
- `ws_wcp_status` — 内部原生接口：ws_wcp_status（implemented）
- `ws_wcp_step` — 内部原生接口：ws_wcp_step（implemented）
- `ws_wcp_reconnect` — 内部原生接口：ws_wcp_reconnect（implemented）
- `ws_wcp_close_owner` — 内部原生接口：ws_wcp_close_owner（implemented）
- `ws_wcp_complete` — 内部原生接口：ws_wcp_complete（implemented）

---

## ws_wcp_config_validate

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-config-validate`。

### 名称

ws_wcp_config_validate

### 完整签名

int ws_wcp_config_validate(const WsWcpConfig *config);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_config_validate

### 行为与约束

- 验证全部字段，1有效/0无效，不改变输入。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/wcp.h

### 参数

#### config

##### 名称

config

##### 类型

const WsWcpConfig *

##### 必填

true

##### 行为与约束

完整配置结构；default写入输出，其它函数只借用/复制。字段类型、单位、范围见wcp.options和原生类型定义。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

验证全部字段，1有效/0无效，不改变输入。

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

## ws_wcp_send

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-send`。

### 名称

ws_wcp_send

### 完整签名

int ws_wcp_send(WsWcp *engine, uint64_t owner, WsWcpHandle session, WsByteBuf *buffer, unsigned link_id, uint64_t now_ms, const char **error);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_send

### 行为与约束

- 保存ByteBuf可读区不可变快照；1仅接纳/0失败不改变原buffer或旧待发消息。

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

#### session

##### 名称

session

##### 类型

WsWcpHandle

##### 必填

true

##### 行为与约束

本owner、本引擎创建的精确session token，不能用listener token代替。

#### buffer

##### 名称

buffer

##### 类型

WsByteBuf *

##### 必填

true

##### 行为与约束

本buffers owner的打开ByteBuf，借用可读区；成功保存不可变快照，不消费索引，不转移调用者引用；原包装可立即修改或关闭。

#### link_id

##### 名称

link_id

##### 类型

unsigned

##### 必填

true

##### 行为与约束

发送时unsigned 0..255；receive时必填输出unsigned*，成功写入消息link，失败不读取旧值。

#### now_ms

##### 名称

now_ms

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

与WsNet一致的逻辑单调毫秒，不能倒退；由宿主传入，不使用wall clock。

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

保存ByteBuf可读区不可变快照；1仅接纳/0失败不改变原buffer或旧待发消息。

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

## ws_wcp_accept

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-accept`。

### 名称

ws_wcp_accept

### 完整签名

int ws_wcp_accept(WsWcp *engine, uint64_t owner, WsWcpHandle listener, WsWcpHandle *out, const char **error);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_accept

### 行为与约束

- 非阻塞取一个READY未接收会话，1成功/0失败；WCP_EMPTY为正常无结果。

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

#### listener

##### 名称

listener

##### 类型

WsWcpHandle

##### 必填

true

##### 行为与约束

open中的bool：true创建UDP监听器，false创建客户端候选；accept中的WsWcpHandle：本owner精确监听器token。

#### out

##### 名称

out

##### 类型

WsWcpHandle *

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

非阻塞取一个READY未接收会话，1成功/0失败；WCP_EMPTY为正常无结果。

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

## ws_wcp_destroy

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-destroy`。

### 名称

ws_wcp_destroy

### 完整签名

void ws_wcp_destroy(WsWcp *engine);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_destroy

### 行为与约束

- NULL安全；关闭全部对象与net op，释放ByteBuf引用；之后不能再complete旧op。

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

## ws_wcp_layout

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-layout`。

### 名称

ws_wcp_layout

### 完整签名

int ws_wcp_layout(size_t config_size, size_t stats_size, size_t failure_size);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_layout

### 行为与约束

- 比较三个公开结构sizeof，1匹配/0不匹配；不分配、不加载动态库。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/wcp.h

### 参数

#### config_size

##### 名称

config_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

调用方sizeof(WsWcpConfig)，单位字节，须与provider一致。

#### stats_size

##### 名称

stats_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

调用方sizeof(WsWcpStats)，单位字节，须与provider一致。

#### failure_size

##### 名称

failure_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

调用方sizeof(WsWcpFailure)，单位字节，须与provider一致。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

比较三个公开结构sizeof，1匹配/0不匹配；不分配、不加载动态库。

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

## ws_wcp_config_default

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-config-default`。

### 名称

ws_wcp_config_default

### 完整签名

void ws_wcp_config_default(WsWcpConfig *config);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_config_default

### 行为与约束

- 写入全部默认字段，调用方提供有效输出指针。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/wcp.h

### 参数

#### config

##### 名称

config

##### 类型

WsWcpConfig *

##### 必填

true

##### 行为与约束

必填WsWcpConfig*输出，写入全部默认值和256个link策略/优先级。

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

## ws_wcp_open

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-open`。

### 名称

ws_wcp_open

### 完整签名

int ws_wcp_open(WsWcp *engine, uint64_t owner, WsBufOwner *buffers, const WsNetAddress *address, const WsWcpConfig *config, bool listener, uint64_t now_ms, WsWcpHandle *out, const char **error);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_open

### 行为与约束

- 复制配置，保留buffer owner；返回listener或CONNECTING session token；1成功/0失败，out先清0。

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

#### buffers

##### 名称

buffers

##### 类型

WsBufOwner *

##### 必填

true

##### 行为与约束

同一provider、当前VM的有效WsBufOwner；open保留引用，关闭端点时释放；必须先关闭WCP再close此owner。

#### address

##### 名称

address

##### 类型

const WsNetAddress *

##### 必填

true

##### 行为与约束

数字IP的WsNetAddress值，family4/6、host-order port；listener端口0允许，client目的端口必须1..65535；只复制不保留指针。

#### config

##### 名称

config

##### 类型

const WsWcpConfig *

##### 必填

true

##### 行为与约束

完整配置结构；default写入输出，其它函数只借用/复制。字段类型、单位、范围见wcp.options和原生类型定义。

#### listener

##### 名称

listener

##### 类型

bool

##### 必填

true

##### 行为与约束

open中的bool：true创建UDP监听器，false创建客户端候选；accept中的WsWcpHandle：本owner精确监听器token。

#### now_ms

##### 名称

now_ms

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

与WsNet一致的逻辑单调毫秒，不能倒退；由宿主传入，不使用wall clock。

#### out

##### 名称

out

##### 类型

WsWcpHandle *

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

复制配置，保留buffer owner；返回listener或CONNECTING session token；1成功/0失败，out先清0。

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

## ws_wcp_create

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-create`。

### 名称

ws_wcp_create

### 完整签名

WsWcp * ws_wcp_create(WsNet *net);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_create

### 行为与约束

- 借用存活的WsNet，分配引擎；成功拥有指针，失败NULL。net必须比引擎长寿。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/wcp.h

### 参数

#### net

##### 名称

net

##### 类型

WsNet *

##### 必填

true

##### 行为与约束

同一provider的有效WsNet，借用，必须比引擎及全部内部net op长寿。

### 返回值

#### result

##### 名称

result

##### 类型

WsWcp *

##### 行为与约束

借用存活的WsNet，分配引擎；成功拥有指针，失败NULL。net必须比引擎长寿。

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

## ws_wcp_next_deadline

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-next-deadline`。

### 名称

ws_wcp_next_deadline

### 完整签名

uint64_t ws_wcp_next_deadline(const WsWcp *engine);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_next_deadline

### 行为与约束

- 返回下一协议驱动毫秒期限；无活动端点返回UINT64_MAX。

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

const WsWcp *

##### 必填

true

##### 行为与约束

当前provider创建的引擎，所属worker调用；除destroy/close_owner/step/complete/next_deadline/take_failure明确允许NULL外须有效。不得跨provider释放。

### 返回值

#### result

##### 名称

result

##### 类型

uint64_t

##### 行为与约束

返回下一协议驱动毫秒期限；无活动端点返回UINT64_MAX。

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

## ws_wcp_receive

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-receive`。

### 名称

ws_wcp_receive

### 完整签名

int ws_wcp_receive(WsWcp *engine, uint64_t owner, WsWcpHandle session, WsByteBuf **out, unsigned *link_id, const char **error);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_receive

### 行为与约束

- 非阻塞取完整消息，1成功转移一个ByteBuf引用，调用方release；0失败且out=NULL。WCP_EMPTY正常。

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

#### session

##### 名称

session

##### 类型

WsWcpHandle

##### 必填

true

##### 行为与约束

本owner、本引擎创建的精确session token，不能用listener token代替。

#### out

##### 名称

out

##### 类型

WsByteBuf **

##### 必填

true

##### 行为与约束

必填WsByteBuf**，进入时置NULL；成功转移一个完整只读ByteBuf引用，调用方必须ws_buf_release；失败不消费消息。

#### link_id

##### 名称

link_id

##### 类型

unsigned *

##### 必填

true

##### 行为与约束

发送时unsigned 0..255；receive时必填输出unsigned*，成功写入消息link，失败不读取旧值。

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

非阻塞取完整消息，1成功转移一个ByteBuf引用，调用方release；0失败且out=NULL。WCP_EMPTY正常。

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

## ws_wcp_status

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-status`。

### 名称

ws_wcp_status

### 完整签名

int ws_wcp_status(WsWcp *engine, uint64_t owner, WsWcpHandle handle, WsWcpStats *out, const char **error);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_status

### 行为与约束

- 写入统计快照；1活动/0不存在或已失败，失败仍填写可获得状态。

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

#### out

##### 名称

out

##### 类型

WsWcpStats *

##### 必填

true

##### 行为与约束

必填WsWcpStats*输出，先清零；存在的对象即使失败也尽可能写入状态。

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

写入统计快照；1活动/0不存在或已失败，失败仍填写可获得状态。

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

## ws_wcp_step

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-step`。

### 名称

ws_wcp_step

### 完整签名

void ws_wcp_step(WsWcp *engine, uint64_t now_ms);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_step

### 行为与约束

- 仅驱动有界状态机与提交net op，不poll、不调用Lua；与net使用同一单调毫秒时钟。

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

#### now_ms

##### 名称

now_ms

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

与WsNet一致的逻辑单调毫秒，不能倒退；由宿主传入，不使用wall clock。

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

## ws_wcp_reconnect

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-reconnect`。

### 名称

ws_wcp_reconnect

### 完整签名

int ws_wcp_reconnect(WsWcp *engine, uint64_t owner, WsWcpHandle session, uint64_t now_ms, const char **error);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_reconnect

### 行为与约束

- 客户端READY会话转RECONNECTING；1仅接纳/0失败；不自动重连。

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

#### session

##### 名称

session

##### 类型

WsWcpHandle

##### 必填

true

##### 行为与约束

本owner、本引擎创建的精确session token，不能用listener token代替。

#### now_ms

##### 名称

now_ms

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

与WsNet一致的逻辑单调毫秒，不能倒退；由宿主传入，不使用wall clock。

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

客户端READY会话转RECONNECTING；1仅接纳/0失败；不自动重连。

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

## ws_wcp_close_owner

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-close-owner`。

### 名称

ws_wcp_close_owner

### 完整签名

void ws_wcp_close_owner(WsWcp *engine, uint64_t owner);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_close_owner

### 行为与约束

- NULL安全，销毁指定owner全部WCP对象；须先于该ByteBuf owner关闭。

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

## ws_wcp_complete

实现状态：**implemented**；契约来源：`docs/api/data/wcp.json`，条目 `ws-wcp-complete`。

### 名称

ws_wcp_complete

### 完整签名

bool ws_wcp_complete(WsWcp *engine, WsNetOp *operation, uint64_t now_ms);

### 分类

内部C接口

### 用途

内部原生接口：ws_wcp_complete

### 行为与约束

- 仅通过op指针身份认领内部op；true时已处理/释放op，false时调用方继续普通net完成分派。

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

#### operation

##### 名称

operation

##### 类型

WsNetOp *

##### 必填

true

##### 行为与约束

由共享WsNet take_completion得到的完成op。引擎仅通过指针身份认领；true后已释放不得再次访问，false不转移引用。

#### now_ms

##### 名称

now_ms

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

与WsNet一致的逻辑单调毫秒，不能倒退；由宿主传入，不使用wall clock。

### 返回值

#### result

##### 名称

result

##### 类型

bool

##### 行为与约束

仅通过op指针身份认领内部op；true时已处理/释放op，false时调用方继续普通net完成分派。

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


