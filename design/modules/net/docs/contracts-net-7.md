# TCP、UDP 与 reactor：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_net_limits_default` — 内部原生接口：ws_net_limits_default（implemented）
- `ws_net_address_parse` — 内部原生接口：ws_net_address_parse（implemented）
- `ws_net_create` — 内部原生接口：ws_net_create（implemented）
- `ws_net_destroy` — 内部原生接口：ws_net_destroy（implemented）
- `ws_net_limits_validate` — 内部原生接口：ws_net_limits_validate（implemented）
- `ws_net_peer_address` — 内部原生接口：ws_net_peer_address（implemented）
- `ws_net_address_format` — 内部原生接口：ws_net_address_format（implemented）
- `ws_net_submit_read` — 内部原生接口：ws_net_submit_read（implemented）
- `ws_net_tcp_listen` — 内部原生接口：ws_net_tcp_listen（implemented）
- `ws_net_udp_connect` — 内部原生接口：ws_net_udp_connect（implemented）
- `ws_net_submit_accept` — 内部原生接口：ws_net_submit_accept（implemented）
- `ws_net_take_completion` — 内部原生接口：ws_net_take_completion（implemented）
- `ws_net_op_kind` — 内部原生接口：ws_net_op_kind（implemented）
- `ws_net_udp_bind` — 内部原生接口：ws_net_udp_bind（implemented）

---

## ws_net_limits_default

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-limits-default`。

### 名称

ws_net_limits_default

### 完整签名

void ws_net_limits_default(WsNetLimits *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_limits_default

### 行为与约束

- 写入完整默认限制结构；无内存分配，调用者必须提供非NULL输出。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### limits

##### 名称

limits

##### 类型

WsNetLimits *

##### 必填

true

##### 行为与约束

已初始化并验证的限制表；create时NULL使用默认。

### 返回值



### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
ws_net_limits_default(limits);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_address_parse

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-address-parse`。

### 名称

ws_net_address_parse

### 完整签名

int ws_net_address_parse(const char *numeric, unsigned port, WsNetAddress *, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_address_parse

### 行为与约束

- 同步reactor/地址/资源操作；归属线程调用，不执行Lua；失败通过返回值与error结构报告，不转交裸fd。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### numeric

##### 名称

numeric

##### 类型

const char *

##### 必填

true

##### 行为与约束

纯数字IPv4/IPv6文本，不执行DNS。

#### port

##### 名称

port

##### 类型

unsigned

##### 必填

true

##### 行为与约束

端口0..65535；0仅bind/listen时可用。

#### address

##### 名称

address

##### 类型

WsNetAddress *

##### 必填

true

##### 行为与约束

借用WsNetAddress *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### error

##### 名称

error

##### 类型

WsNetError *

##### 必填

true

##### 行为与约束

调用者提供的错误输出缓冲区或WsNetError；失败读取，成功不依赖旧内容。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

成功0、失败-1；检查WsNetError.code/system_error（address_format使用errno）。该原生返回约定与ByteBuf的1/0不同。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
int result = ws_net_address_parse(numeric, port, address, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_create

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-create`。

### 名称

ws_net_create

### 完整签名

WsNet * ws_net_create(const WsNetLimits *, char *error, size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_create

### 行为与约束

- 创建单owner线程reactor：macOS kqueue/Linux epoll LT，无Lua回调；NULL limits采用默认。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### limits

##### 名称

limits

##### 类型

const WsNetLimits *

##### 必填

true

##### 行为与约束

已初始化并验证的限制表；create时NULL使用默认。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

调用者提供的错误输出缓冲区或WsNetError；失败读取，成功不依赖旧内容。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

error/host输出缓冲区容量，字节；不得小于实际提供的空间。

### 返回值

#### result

##### 名称

result

##### 类型

WsNet *

##### 行为与约束

创建单owner线程reactor：macOS kqueue/Linux epoll LT，无Lua回调；NULL limits采用默认。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
WsNet * result = ws_net_create(limits, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_destroy

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-destroy`。

### 名称

ws_net_destroy

### 完整签名

void ws_net_destroy(WsNet *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_destroy

### 行为与约束

- 注销并关闭所有socket，释放active/completed操作及未取走结果；此前不得再持有外部op指针。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### net

##### 名称

net

##### 类型

WsNet *

##### 必填

true

##### 行为与约束

借用WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

### 返回值



### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
ws_net_destroy(net);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_limits_validate

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-limits-validate`。

### 名称

ws_net_limits_validate

### 完整签名

int ws_net_limits_validate(const WsNetLimits *, char *error, size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_limits_validate

### 行为与约束

- 验证完整限制及字段间关系；1合法/0失败，失败填有界error文本，不修改限制。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### limits

##### 名称

limits

##### 类型

const WsNetLimits *

##### 必填

true

##### 行为与约束

已初始化并验证的限制表；create时NULL使用默认。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

调用者提供的错误输出缓冲区或WsNetError；失败读取，成功不依赖旧内容。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

error/host输出缓冲区容量，字节；不得小于实际提供的空间。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

验证完整限制及字段间关系；1合法/0失败，失败填有界error文本，不修改限制。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
int result = ws_net_limits_validate(limits, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_peer_address

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-peer-address`。

### 名称

ws_net_peer_address

### 完整签名

int ws_net_peer_address(WsNet *, uint64_t owner, WsNetHandle, WsNetAddress *, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_peer_address

### 行为与约束

- 同步reactor/地址/资源操作；归属线程调用，不执行Lua；失败通过返回值与error结构报告，不转交裸fd。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### net

##### 名称

net

##### 类型

WsNet *

##### 必填

true

##### 行为与约束

借用WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### owner

##### 名称

owner

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

非零module incarnation/原生owner；必须与句柄或buffer归属一致。

#### argument3

##### 名称

argument3

##### 类型

WsNetHandle

##### 必填

true

##### 行为与约束

借用WsNetHandle参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### address

##### 名称

address

##### 类型

WsNetAddress *

##### 必填

true

##### 行为与约束

借用WsNetAddress *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### error

##### 名称

error

##### 类型

WsNetError *

##### 必填

true

##### 行为与约束

调用者提供的错误输出缓冲区或WsNetError；失败读取，成功不依赖旧内容。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

成功0、失败-1；检查WsNetError.code/system_error（address_format使用errno）。该原生返回约定与ByteBuf的1/0不同。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
int result = ws_net_peer_address(net, owner, argument3, address, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_address_format

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-address-format`。

### 名称

ws_net_address_format

### 完整签名

int ws_net_address_format(const WsNetAddress *, char *host, size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_address_format

### 行为与约束

- 同步reactor/地址/资源操作；归属线程调用，不执行Lua；失败通过返回值与error结构报告，不转交裸fd。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### address

##### 名称

address

##### 类型

const WsNetAddress *

##### 必填

true

##### 行为与约束

借用const WsNetAddress *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### host

##### 名称

host

##### 类型

char *

##### 必填

true

##### 行为与约束

借用char *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

error/host输出缓冲区容量，字节；不得小于实际提供的空间。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

成功0、失败-1；检查WsNetError.code/system_error（address_format使用errno）。该原生返回约定与ByteBuf的1/0不同。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
int result = ws_net_address_format(address, host, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_submit_read

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-submit-read`。

### 名称

ws_net_submit_read

### 完整签名

WsNetOp * ws_net_submit_read(WsNet *, uint64_t owner, WsNetHandle, WsBufOwner *, size_t max_bytes, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_submit_read

### 行为与约束

- 提交read操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。
- 原生max_bytes=0采用默认TCP65536/UDP65507；非零分别限1MiB/65507。结果为freeze后的只读ByteBuf。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### net

##### 名称

net

##### 类型

WsNet *

##### 必填

true

##### 行为与约束

借用WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### owner

##### 名称

owner

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

非零module incarnation/原生owner；必须与句柄或buffer归属一致。

#### argument3

##### 名称

argument3

##### 类型

WsNetHandle

##### 必填

true

##### 行为与约束

借用WsNetHandle参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### owner2

##### 名称

owner2

##### 类型

WsBufOwner *

##### 必填

true

##### 行为与约束

借用WsBufOwner *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### max_bytes

##### 名称

max_bytes

##### 类型

size_t

##### 必填

true

##### 行为与约束

最大接收字节，TCP1..1048576、UDP1..65507。

#### now_ms

##### 名称

now_ms

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

运行时逻辑单调时间，毫秒；与timer/restart使用同一时钟。

#### timeout_ms

##### 名称

timeout_ms

##### 类型

unsigned

##### 必填

true

##### 行为与约束

毫秒；0采用reactor默认值，正数设置本次期限。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

借用的不透明上下文；生命周期至少持续到op_release/对应对象最终释放。

#### error

##### 名称

error

##### 类型

WsNetError *

##### 必填

true

##### 行为与约束

调用者提供的错误输出缓冲区或WsNetError；失败读取，成功不依赖旧内容。

### 返回值

#### result

##### 名称

result

##### 类型

WsNetOp *

##### 行为与约束

提交read操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
WsNetOp * result = ws_net_submit_read(net, owner, argument3, owner2, max_bytes, now_ms, timeout_ms, context, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_tcp_listen

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-tcp-listen`。

### 名称

ws_net_tcp_listen

### 完整签名

int ws_net_tcp_listen(WsNet *, uint64_t owner, const WsNetAddress *, unsigned backlog, WsNetHandle *, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_tcp_listen

### 行为与约束

- 同步reactor/地址/资源操作；归属线程调用，不执行Lua；失败通过返回值与error结构报告，不转交裸fd。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### net

##### 名称

net

##### 类型

WsNet *

##### 必填

true

##### 行为与约束

借用WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### owner

##### 名称

owner

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

非零module incarnation/原生owner；必须与句柄或buffer归属一致。

#### address

##### 名称

address

##### 类型

const WsNetAddress *

##### 必填

true

##### 行为与约束

借用const WsNetAddress *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### backlog

##### 名称

backlog

##### 类型

unsigned

##### 必填

true

##### 行为与约束

TCP监听积压队列，1..65535。

#### argument5

##### 名称

argument5

##### 类型

WsNetHandle *

##### 必填

true

##### 行为与约束

借用WsNetHandle *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### error

##### 名称

error

##### 类型

WsNetError *

##### 必填

true

##### 行为与约束

调用者提供的错误输出缓冲区或WsNetError；失败读取，成功不依赖旧内容。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

成功0、失败-1；检查WsNetError.code/system_error（address_format使用errno）。该原生返回约定与ByteBuf的1/0不同。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
int result = ws_net_tcp_listen(net, owner, address, backlog, argument5, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_udp_connect

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-udp-connect`。

### 名称

ws_net_udp_connect

### 完整签名

int ws_net_udp_connect(WsNet *, uint64_t owner, WsNetHandle, const WsNetAddress *, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_udp_connect

### 行为与约束

- 同步reactor/地址/资源操作；归属线程调用，不执行Lua；失败通过返回值与error结构报告，不转交裸fd。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### net

##### 名称

net

##### 类型

WsNet *

##### 必填

true

##### 行为与约束

借用WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### owner

##### 名称

owner

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

非零module incarnation/原生owner；必须与句柄或buffer归属一致。

#### argument3

##### 名称

argument3

##### 类型

WsNetHandle

##### 必填

true

##### 行为与约束

借用WsNetHandle参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### address

##### 名称

address

##### 类型

const WsNetAddress *

##### 必填

true

##### 行为与约束

借用const WsNetAddress *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### error

##### 名称

error

##### 类型

WsNetError *

##### 必填

true

##### 行为与约束

调用者提供的错误输出缓冲区或WsNetError；失败读取，成功不依赖旧内容。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

成功0、失败-1；检查WsNetError.code/system_error（address_format使用errno）。该原生返回约定与ByteBuf的1/0不同。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
int result = ws_net_udp_connect(net, owner, argument3, address, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_submit_accept

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-submit-accept`。

### 名称

ws_net_submit_accept

### 完整签名

WsNetOp * ws_net_submit_accept(WsNet *, uint64_t owner, WsNetHandle, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_submit_accept

### 行为与约束

- 提交accept操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### net

##### 名称

net

##### 类型

WsNet *

##### 必填

true

##### 行为与约束

借用WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### owner

##### 名称

owner

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

非零module incarnation/原生owner；必须与句柄或buffer归属一致。

#### argument3

##### 名称

argument3

##### 类型

WsNetHandle

##### 必填

true

##### 行为与约束

借用WsNetHandle参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### now_ms

##### 名称

now_ms

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

运行时逻辑单调时间，毫秒；与timer/restart使用同一时钟。

#### timeout_ms

##### 名称

timeout_ms

##### 类型

unsigned

##### 必填

true

##### 行为与约束

毫秒；0采用reactor默认值，正数设置本次期限。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

借用的不透明上下文；生命周期至少持续到op_release/对应对象最终释放。

#### error

##### 名称

error

##### 类型

WsNetError *

##### 必填

true

##### 行为与约束

调用者提供的错误输出缓冲区或WsNetError；失败读取，成功不依赖旧内容。

### 返回值

#### result

##### 名称

result

##### 类型

WsNetOp *

##### 行为与约束

提交accept操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
WsNetOp * result = ws_net_submit_accept(net, owner, argument3, now_ms, timeout_ms, context, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_take_completion

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-take-completion`。

### 名称

ws_net_take_completion

### 完整签名

WsNetOp * ws_net_take_completion(WsNet *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_take_completion

### 行为与约束

- 取下一条已完成记录；返回借用op，调用者必须release，不表示转交其socket/buffer结果。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### net

##### 名称

net

##### 类型

WsNet *

##### 必填

true

##### 行为与约束

借用WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

### 返回值

#### result

##### 名称

result

##### 类型

WsNetOp *

##### 行为与约束

取下一条已完成记录；返回借用op，调用者必须release，不表示转交其socket/buffer结果。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
WsNetOp * result = ws_net_take_completion(net);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_kind

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-kind`。

### 名称

ws_net_op_kind

### 完整签名

enum WsNetOpKind ws_net_op_kind(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_kind

### 行为与约束

- 只读查询已接受操作状态；返回的地址/字符串/上下文为借用，不能在op_release后使用。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### operation

##### 名称

operation

##### 类型

const WsNetOp *

##### 必填

true

##### 行为与约束

借用const WsNetOp *参数；调用线程与所属reactor/owner一致，按完整签名提供。

### 返回值

#### result

##### 名称

result

##### 类型

enum WsNetOpKind

##### 行为与约束

只读查询已接受操作状态；返回的地址/字符串/上下文为借用，不能在op_release后使用。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
enum WsNetOpKind result = ws_net_op_kind(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_udp_bind

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-udp-bind`。

### 名称

ws_net_udp_bind

### 完整签名

int ws_net_udp_bind(WsNet *, uint64_t owner, const WsNetAddress *, WsNetHandle *, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_udp_bind

### 行为与约束

- 同步reactor/地址/资源操作；归属线程调用，不执行Lua；失败通过返回值与error结构报告，不转交裸fd。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数

#### net

##### 名称

net

##### 类型

WsNet *

##### 必填

true

##### 行为与约束

借用WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### owner

##### 名称

owner

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

非零module incarnation/原生owner；必须与句柄或buffer归属一致。

#### address

##### 名称

address

##### 类型

const WsNetAddress *

##### 必填

true

##### 行为与约束

借用const WsNetAddress *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### argument4

##### 名称

argument4

##### 类型

WsNetHandle *

##### 必填

true

##### 行为与约束

借用WsNetHandle *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### error

##### 名称

error

##### 类型

WsNetError *

##### 必填

true

##### 行为与约束

调用者提供的错误输出缓冲区或WsNetError；失败读取，成功不依赖旧内容。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

成功0、失败-1；检查WsNetError.code/system_error（address_format使用errno）。该原生返回约定与ByteBuf的1/0不同。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
int result = ws_net_udp_bind(net, owner, address, argument4, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


