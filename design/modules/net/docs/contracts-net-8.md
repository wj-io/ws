# TCP、UDP 与 reactor：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_net_op_context` — 内部原生接口：ws_net_op_context（implemented）
- `ws_net_poll` — 内部原生接口：ws_net_poll（implemented）
- `ws_net_local_address` — 内部原生接口：ws_net_local_address（implemented）
- `ws_net_op_owner` — 内部原生接口：ws_net_op_owner（implemented）
- `ws_net_submit_recvfrom` — 内部原生接口：ws_net_submit_recvfrom（implemented）
- `ws_net_submit_write` — 内部原生接口：ws_net_submit_write（implemented）
- `ws_net_submit_sendto` — 内部原生接口：ws_net_submit_sendto（implemented）
- `ws_net_submit_connect` — 内部原生接口：ws_net_submit_connect（implemented）
- `ws_net_op_done` — 内部原生接口：ws_net_op_done（implemented）
- `ws_net_op_socket` — 内部原生接口：ws_net_op_socket（implemented）
- `ws_net_op_system_error` — 内部原生接口：ws_net_op_system_error（implemented）
- `ws_net_op_bytes` — 内部原生接口：ws_net_op_bytes（implemented）
- `ws_net_op_truncated` — 内部原生接口：ws_net_op_truncated（implemented）
- `ws_net_op_address` — 内部原生接口：ws_net_op_address（implemented）

---

## ws_net_op_context

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-context`。

### 名称

ws_net_op_context

### 完整签名

void * ws_net_op_context(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_context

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

void *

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
void * result = ws_net_op_context(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_poll

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-poll`。

### 名称

ws_net_poll

### 完整签名

int ws_net_poll(WsNet *, uint64_t now_ms, int wait_ms, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_poll

### 行为与约束

- 在配置操作/字节配额内处理就绪和超时，绝不恢复Lua；返回0成功/-1失败。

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

#### now_ms

##### 名称

now_ms

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

运行时逻辑单调时间，毫秒；与timer/restart使用同一时钟。

#### wait_ms

##### 名称

wait_ms

##### 类型

int

##### 必填

true

##### 行为与约束

本次阻塞上界，>=0毫秒；调用者取其他框架期限的最小值。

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
int result = ws_net_poll(net, now_ms, wait_ms, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_local_address

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-local-address`。

### 名称

ws_net_local_address

### 完整签名

int ws_net_local_address(WsNet *, uint64_t owner, WsNetHandle, WsNetAddress *, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_local_address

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
int result = ws_net_local_address(net, owner, argument3, address, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_owner

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-owner`。

### 名称

ws_net_op_owner

### 完整签名

uint64_t ws_net_op_owner(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_owner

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

uint64_t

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
uint64_t result = ws_net_op_owner(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_submit_recvfrom

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-submit-recvfrom`。

### 名称

ws_net_submit_recvfrom

### 完整签名

WsNetOp * ws_net_submit_recvfrom(WsNet *, uint64_t owner, WsNetHandle, WsBufOwner *, size_t max_bytes, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_submit_recvfrom

### 行为与约束

- 提交recvfrom操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。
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

提交recvfrom操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。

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
WsNetOp * result = ws_net_submit_recvfrom(net, owner, argument3, owner2, max_bytes, now_ms, timeout_ms, context, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_submit_write

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-submit-write`。

### 名称

ws_net_submit_write

### 完整签名

WsNetOp * ws_net_submit_write(WsNet *, uint64_t owner, WsNetHandle, WsByteBuf *, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_submit_write

### 行为与约束

- 提交write操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。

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

#### buffer

##### 名称

buffer

##### 类型

WsByteBuf *

##### 必填

true

##### 行为与约束

打开的原生ByteBuf；借用，不转移调用者引用。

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

提交write操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。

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
WsNetOp * result = ws_net_submit_write(net, owner, argument3, buffer, now_ms, timeout_ms, context, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_submit_sendto

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-submit-sendto`。

### 名称

ws_net_submit_sendto

### 完整签名

WsNetOp * ws_net_submit_sendto(WsNet *, uint64_t owner, WsNetHandle, WsByteBuf *, const WsNetAddress *destination, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_submit_sendto

### 行为与约束

- 提交sendto操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。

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

#### buffer

##### 名称

buffer

##### 类型

WsByteBuf *

##### 必填

true

##### 行为与约束

打开的原生ByteBuf；借用，不转移调用者引用。

#### destination

##### 名称

destination

##### 类型

const WsNetAddress *

##### 必填

true

##### 行为与约束

UDP目标地址；NULL仅用于已连接socket。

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

提交sendto操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。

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
WsNetOp * result = ws_net_submit_sendto(net, owner, argument3, buffer, destination, now_ms, timeout_ms, context, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_submit_connect

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-submit-connect`。

### 名称

ws_net_submit_connect

### 完整签名

WsNetOp * ws_net_submit_connect(WsNet *, uint64_t owner, const WsNetAddress *, uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_submit_connect

### 行为与约束

- 提交connect操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。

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

提交connect操作；即时拒绝返回NULL，接受后即使立即完成/失败也必须经completion取回一次。context借用到release，接纳时保留buffer只读快照；receive结果按目标WsBufOwner分配。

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
WsNetOp * result = ws_net_submit_connect(net, owner, address, now_ms, timeout_ms, context, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_done

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-done`。

### 名称

ws_net_op_done

### 完整签名

bool ws_net_op_done(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_done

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

bool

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
bool result = ws_net_op_done(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_socket

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-socket`。

### 名称

ws_net_op_socket

### 完整签名

WsNetHandle ws_net_op_socket(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_socket

### 行为与约束

- 借用成功socket结果，不改变所有权；只有take_socket会转移。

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

WsNetHandle

##### 行为与约束

借用成功socket结果，不改变所有权；只有take_socket会转移。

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
WsNetHandle result = ws_net_op_socket(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_system_error

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-system-error`。

### 名称

ws_net_op_system_error

### 完整签名

int ws_net_op_system_error(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_system_error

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

int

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
int result = ws_net_op_system_error(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_bytes

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-bytes`。

### 名称

ws_net_op_bytes

### 完整签名

size_t ws_net_op_bytes(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_bytes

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

size_t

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
size_t result = ws_net_op_bytes(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_truncated

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-truncated`。

### 名称

ws_net_op_truncated

### 完整签名

bool ws_net_op_truncated(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_truncated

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

bool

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
bool result = ws_net_op_truncated(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_address

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-address`。

### 名称

ws_net_op_address

### 完整签名

const WsNetAddress * ws_net_op_address(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_address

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

const WsNetAddress *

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
const WsNetAddress * result = ws_net_op_address(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


