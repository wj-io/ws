# TCP、UDP 与 reactor：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_net_op_error` — 内部原生接口：ws_net_op_error（implemented）
- `ws_net_op_buffer` — 内部原生接口：ws_net_op_buffer（implemented）
- `ws_net_shutdown_write` — 内部原生接口：ws_net_shutdown_write（implemented）
- `ws_net_op_release` — 内部原生接口：ws_net_op_release（implemented）
- `原生net类型` — 内部句柄、限制与统计数据结构。（implemented）
- `ws_net_op_take_socket` — 内部原生接口：ws_net_op_take_socket（implemented）
- `ws_reactor_update` — 更新LT兴趣；fd必须已nonblocking，token复制到event不解引用。previous为旧兴趣，interests为新READ/WRITE位。（implemented）
- `ws_reactor_destroy` — 注销并释放reactor内核对象；监控的业务fd由net层管理，不由该API接管。（implemented）
- `ws_net_op_cancel` — 内部原生接口：ws_net_op_cancel（implemented）
- `ws_net_stats` — 内部原生接口：ws_net_stats（implemented）
- `ws_net_close_owner` — 内部原生接口：ws_net_close_owner（implemented）
- `ws_reactor_remove` — 撤销fd兴趣，不关闭fd；在fd关闭/复用前调用。（implemented）
- `WsReactor / WsReactorEvent` — reactor句柄与就绪事件。（implemented）
- `ws_reactor_create` — 创建kqueue/epoll LT，失败NULL并写有界error。（implemented）
- `ws_net_next_deadline` — 内部原生接口：ws_net_next_deadline（implemented）
- `ws_net_close` — 内部原生接口：ws_net_close（implemented）
- `ws_net_has_live` — 内部原生接口：ws_net_has_live（implemented）
- `ws_reactor_wait` — 等待就绪事件，不执行Lua/回调；每次最多capacity项。（implemented）

---

## ws_net_op_error

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-error`。

### 名称

ws_net_op_error

### 完整签名

const char * ws_net_op_error(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_error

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

const char *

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
const char * result = ws_net_op_error(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_buffer

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-buffer`。

### 名称

ws_net_op_buffer

### 完整签名

WsByteBuf * ws_net_op_buffer(const WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_buffer

### 行为与约束

- 借用成功ByteBuf结果，不增加引用；只有take_buffer会转移。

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

WsByteBuf *

##### 行为与约束

借用成功ByteBuf结果，不增加引用；只有take_buffer会转移。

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
WsByteBuf * result = ws_net_op_buffer(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_shutdown_write

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-shutdown-write`。

### 名称

ws_net_shutdown_write

### 完整签名

int ws_net_shutdown_write(WsNet *, uint64_t owner, WsNetHandle, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_shutdown_write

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
int result = ws_net_shutdown_write(net, owner, argument3, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_release

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-release`。

### 名称

ws_net_op_release

### 完整签名

void ws_net_op_release(WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_release

### 行为与约束

- 撤销active或completed记录，释放pin/未取走结果，不再访问context；部分TCP写取消同时关闭socket。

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

WsNetOp *

##### 必填

true

##### 行为与约束

借用WsNetOp *参数；调用线程与所属reactor/owner一致，按完整签名提供。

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
ws_net_op_release(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## 原生net类型

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-native-types`。

### 名称

原生net类型

### 完整签名

typedef struct WsNet WsNet;
typedef struct WsNetOp WsNetOp;
typedef struct WsByteBuf WsByteBuf;
typedef struct WsBufOwner WsBufOwner;
typedef uint64_t WsNetHandle;
typedef struct WsNetAddress {
    unsigned family;
    uint16_t port;
    uint32_t scope_id;
    unsigned char bytes[16];
} WsNetAddress;
typedef struct WsNetError {
    const char *code;
    int system_error;
} WsNetError;
typedef struct WsNetLimits {
    size_t max_sockets, max_sockets_per_owner, max_pending;
    size_t max_write_bytes, max_write_bytes_per_owner, max_write_bytes_per_socket;
    unsigned default_timeout_ms, max_ops_per_poll;
    size_t max_bytes_per_poll;
} WsNetLimits;
typedef struct WsNetStats {
    size_t sockets, pending, write_bytes;
} WsNetStats;
enum WsNetOpKind { WS_NET_ACCEPT, WS_NET_CONNECT, WS_NET_READ, WS_NET_WRITE, WS_NET_RECVFROM, WS_NET_SENDTO };

### 分类

内部C接口

### 用途

内部句柄、限制与统计数据结构。

### 行为与约束

- opaque pointer不能由业务构造；WsNetHandle是不透明世代句柄，不是OS fd。ByteBuf view属于owner线程，不可变pin仅retain/release可跨线程。
- WsBufAllocator回调遵守(void*context,void*pointer,size_t old_size,size_t new_size)->void*；new_size0释放、old_size精确，不调用Lua/重入/抛错。
- WsNetAddress.family=4/6、port为host-order、scope_id用于IPv6、bytes按网络地址字节；WsNetError.code为稳定code、system_error为errno，仅失败时使用。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/net.h

### 参数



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
#include "net/net.h"
/* 由create/default等函数初始化，不伪造opaque对象。 */
```

### aliases

- WsBufOwner
- WsByteBuf
- WsNet
- WsNetAddress
- WsNetError
- WsNetLimits
- WsNetOp
- WsNetStats
- WsNetHandle
- WsNetOpKind

### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_take_socket

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-take-socket`。

### 名称

ws_net_op_take_socket

### 完整签名

WsNetHandle ws_net_op_take_socket(WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_take_socket

### 行为与约束

- 把成功socket结果转交给调用者，最多一次；未取走结果由op_release关闭。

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

WsNetOp *

##### 必填

true

##### 行为与约束

借用WsNetOp *参数；调用线程与所属reactor/owner一致，按完整签名提供。

### 返回值

#### result

##### 名称

result

##### 类型

WsNetHandle

##### 行为与约束

把成功socket结果转交给调用者，最多一次；未取走结果由op_release关闭。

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
WsNetHandle result = ws_net_op_take_socket(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_reactor_update

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-reactor-update`。

### 名称

ws_reactor_update

### 完整签名

int ws_reactor_update(WsReactor *reactor,int fd,uint64_t token,unsigned previous,unsigned interests);

### 分类

内部C接口

### 用途

更新LT兴趣；fd必须已nonblocking，token复制到event不解引用。previous为旧兴趣，interests为新READ/WRITE位。

### 行为与约束

- 更新LT兴趣；fd必须已nonblocking，token复制到event不解引用。previous为旧兴趣，interests为新READ/WRITE位。
- 全部调用限所属worker线程；无Lua、无线程安全转交fd能力。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/reactor.h

### 参数

#### reactor

##### 名称

reactor

##### 类型

WsReactor *

##### 必填

true

##### 行为与约束

当前worker的reactor。

#### fd

##### 名称

fd

##### 类型

int

##### 必填

true

##### 行为与约束

借用非阻塞fd。

#### token

##### 名称

token

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

包含世代的身份，不能只用可复用fd。

#### previous

##### 名称

previous

##### 类型

unsigned

##### 必填

true

##### 行为与约束

上次成功注册兴趣位。

#### interests

##### 名称

interests

##### 类型

unsigned

##### 必填

true

##### 行为与约束

新的WS_REACTOR_READ/WRITE组合，0撤销。

### 返回值

#### ok

##### 名称

ok

##### 类型

int

##### 行为与约束

成功0、失败-1，errno保留系统原因。

### 失败方式

#### system error

##### 错误码/代码

system error

##### 行为与约束

创建/更新/等待可能失败；检查返回值及errno，不把空事件误认为完成。

### 限制与注意

- fd和token必须通过net层世代校验；迟到事件不得访问释放的Task。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部reactor调用

##### 标题

内部reactor调用

##### 适用语言/范围

c

##### 错误码/代码

```c
if(ws_reactor_update(reactor,fd,token,0,WS_REACTOR_READ)<0){ /* inspect errno */ }
```

### 源码溯源

- `clib/wsio/include/wsio/reactor.h`；SHA-256 `c9de5f9ea0ab563e4e9d9eddd3087163494986814e27593e6fbf16a4f7c34521`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_reactor_destroy

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-reactor-destroy`。

### 名称

ws_reactor_destroy

### 完整签名

void ws_reactor_destroy(WsReactor *reactor);

### 分类

内部C接口

### 用途

注销并释放reactor内核对象；监控的业务fd由net层管理，不由该API接管。

### 行为与约束

- 注销并释放reactor内核对象；监控的业务fd由net层管理，不由该API接管。
- 全部调用限所属worker线程；无Lua、无线程安全转交fd能力。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/reactor.h

### 参数

#### reactor

##### 名称

reactor

##### 类型

WsReactor *

##### 必填

true

##### 行为与约束

拥有的reactor；NULL允许。

### 返回值



### 失败方式

#### system error

##### 错误码/代码

system error

##### 行为与约束

创建/更新/等待可能失败；检查返回值及errno，不把空事件误认为完成。

### 限制与注意

- fd和token必须通过net层世代校验；迟到事件不得访问释放的Task。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部reactor调用

##### 标题

内部reactor调用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_reactor_destroy(reactor);
```

### 源码溯源

- `clib/wsio/include/wsio/reactor.h`；SHA-256 `c9de5f9ea0ab563e4e9d9eddd3087163494986814e27593e6fbf16a4f7c34521`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_op_cancel

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-op-cancel`。

### 名称

ws_net_op_cancel

### 完整签名

void ws_net_op_cancel(WsNetOp *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_op_cancel

### 行为与约束

- 取消操作并进入完成队列；仍需take/release，不能直接释放context。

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

WsNetOp *

##### 必填

true

##### 行为与约束

借用WsNetOp *参数；调用线程与所属reactor/owner一致，按完整签名提供。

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
ws_net_op_cancel(operation);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_stats

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-stats`。

### 名称

ws_net_stats

### 完整签名

void ws_net_stats(const WsNet *, uint64_t owner, WsNetStats *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_stats

### 行为与约束

- owner=0返回全reactor统计，否则仅该module incarnation；pending含完成未释放操作。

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

const WsNet *

##### 必填

true

##### 行为与约束

借用const WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### owner

##### 名称

owner

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

0查询整个reactor，非零module incarnation仅查询该实例。

#### argument3

##### 名称

argument3

##### 类型

WsNetStats *

##### 必填

true

##### 行为与约束

借用WsNetStats *参数；调用线程与所属reactor/owner一致，按完整签名提供。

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
ws_net_stats(net, owner, argument3);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_close_owner

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-close-owner`。

### 名称

ws_net_close_owner

### 完整签名

void ws_net_close_owner(WsNet *, uint64_t owner);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_close_owner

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
ws_net_close_owner(net, owner);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_reactor_remove

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-reactor-remove`。

### 名称

ws_reactor_remove

### 完整签名

void ws_reactor_remove(WsReactor *reactor,int fd,unsigned previous);

### 分类

内部C接口

### 用途

撤销fd兴趣，不关闭fd；在fd关闭/复用前调用。

### 行为与约束

- 撤销fd兴趣，不关闭fd；在fd关闭/复用前调用。
- 全部调用限所属worker线程；无Lua、无线程安全转交fd能力。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/reactor.h

### 参数

#### reactor

##### 名称

reactor

##### 类型

WsReactor *

##### 必填

true

##### 行为与约束

所属reactor。

#### fd

##### 名称

fd

##### 类型

int

##### 必填

true

##### 行为与约束

要移除的fd。

#### previous

##### 名称

previous

##### 类型

unsigned

##### 必填

true

##### 行为与约束

旧兴趣位。

### 返回值



### 失败方式

#### system error

##### 错误码/代码

system error

##### 行为与约束

创建/更新/等待可能失败；检查返回值及errno，不把空事件误认为完成。

### 限制与注意

- fd和token必须通过net层世代校验；迟到事件不得访问释放的Task。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部reactor调用

##### 标题

内部reactor调用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_reactor_remove(reactor,fd,WS_REACTOR_READ);
```

### 源码溯源

- `clib/wsio/include/wsio/reactor.h`；SHA-256 `c9de5f9ea0ab563e4e9d9eddd3087163494986814e27593e6fbf16a4f7c34521`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## WsReactor / WsReactorEvent

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `net-reactor-types`。

### 名称

WsReactor / WsReactorEvent

### aliases

- WsReactor
- WsReactorEvent

### 完整签名

typedef struct WsReactor WsReactor; typedef struct WsReactorEvent { uint64_t token; unsigned events; } WsReactorEvent;

### 分类

内部C接口

### 用途

reactor句柄与就绪事件。

### 行为与约束

- token为复制的世代标识；events为WS_REACTOR_READ=1、WRITE=2、ERROR=4、HUP=8位集合。就绪只说明应尝试非阻塞系统调用，不保证读写一定成功。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/reactor.h

### 参数



### 返回值



### 失败方式



### 限制与注意

- opaque reactor由create/destroy配对；事件table不持有Lua对象。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 检查就绪位

##### 标题

检查就绪位

##### 适用语言/范围

c

##### 错误码/代码

```c
if(event.events & WS_REACTOR_READ){ /* attempt bounded nonblocking read */ }
```

### 源码溯源

- `clib/wsio/include/wsio/reactor.h`；SHA-256 `c9de5f9ea0ab563e4e9d9eddd3087163494986814e27593e6fbf16a4f7c34521`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_reactor_create

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-reactor-create`。

### 名称

ws_reactor_create

### 完整签名

WsReactor *ws_reactor_create(char *error,size_t capacity);

### 分类

内部C接口

### 用途

创建kqueue/epoll LT，失败NULL并写有界error。

### 行为与约束

- 创建kqueue/epoll LT，失败NULL并写有界error。
- 全部调用限所属worker线程；无Lua、无线程安全转交fd能力。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/reactor.h

### 参数

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

诊断输出空间。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

error容量，字节。

### 返回值

#### reactor

##### 名称

reactor

##### 类型

WsReactor *

##### 行为与约束

拥有型reactor，destroy释放。

### 失败方式

#### system error

##### 错误码/代码

system error

##### 行为与约束

创建/更新/等待可能失败；检查返回值及errno，不把空事件误认为完成。

### 限制与注意

- fd和token必须通过net层世代校验；迟到事件不得访问释放的Task。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部reactor调用

##### 标题

内部reactor调用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsReactor *reactor=ws_reactor_create(error,sizeof error);
```

### 源码溯源

- `clib/wsio/include/wsio/reactor.h`；SHA-256 `c9de5f9ea0ab563e4e9d9eddd3087163494986814e27593e6fbf16a4f7c34521`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_next_deadline

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-next-deadline`。

### 名称

ws_net_next_deadline

### 完整签名

uint64_t ws_net_next_deadline(const WsNet *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_next_deadline

### 行为与约束

- 返回最早未完成网络期限（逻辑毫秒），没有期限返回UINT64_MAX。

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

const WsNet *

##### 必填

true

##### 行为与约束

借用const WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

### 返回值

#### result

##### 名称

result

##### 类型

uint64_t

##### 行为与约束

返回最早未完成网络期限（逻辑毫秒），没有期限返回UINT64_MAX。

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
uint64_t result = ws_net_next_deadline(net);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_close

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-close`。

### 名称

ws_net_close

### 完整签名

int ws_net_close(WsNet *, uint64_t owner, WsNetHandle, WsNetError *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_close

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
int result = ws_net_close(net, owner, argument3, error);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_net_has_live

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-net-has-live`。

### 名称

ws_net_has_live

### 完整签名

bool ws_net_has_live(const WsNet *);

### 分类

内部C接口

### 用途

内部原生接口：ws_net_has_live

### 行为与约束

- 返回是否仍有socket或未释放操作，供调度器liveness使用。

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

const WsNet *

##### 必填

true

##### 行为与约束

借用const WsNet *参数；调用线程与所属reactor/owner一致，按完整签名提供。

### 返回值

#### result

##### 名称

result

##### 类型

bool

##### 行为与约束

返回是否仍有socket或未释放操作，供调度器liveness使用。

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
bool result = ws_net_has_live(net);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/net.h`；SHA-256 `a8390b78325fdc887b3c7eb9e0cfe8d3670f370b72e09300ef0533978e3dd5a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_reactor_wait

实现状态：**implemented**；契约来源：`docs/api/data/net.json`，条目 `native-ws-reactor-wait`。

### 名称

ws_reactor_wait

### 完整签名

int ws_reactor_wait(WsReactor *reactor,int wait_ms,WsReactorEvent *events,size_t capacity);

### 分类

内部C接口

### 用途

等待就绪事件，不执行Lua/回调；每次最多capacity项。

### 行为与约束

- 等待就绪事件，不执行Lua/回调；每次最多capacity项。
- 全部调用限所属worker线程；无Lua、无线程安全转交fd能力。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/reactor.h

### 参数

#### reactor

##### 名称

reactor

##### 类型

WsReactor *

##### 必填

true

##### 行为与约束

所属reactor。

#### wait_ms

##### 名称

wait_ms

##### 类型

int

##### 必填

true

##### 行为与约束

毫秒，0不阻塞，-1无限；runtime传其他期限约束后的上界。

#### events

##### 名称

events

##### 类型

WsReactorEvent *

##### 必填

true

##### 行为与约束

调用者提供输出数组。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

输出数组元素数，不是字节。

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

>=0事件数，-1系统失败，errno提供原因。

### 失败方式

#### system error

##### 错误码/代码

system error

##### 行为与约束

创建/更新/等待可能失败；检查返回值及errno，不把空事件误认为完成。

### 限制与注意

- fd和token必须通过net层世代校验；迟到事件不得访问释放的Task。
- 动态库调用须经已校验的WsIoApiV1同名表项；直接函数调用样例用于可选libwsio.a静态C接入。WS宿主通过动态provider适配，不能跨provider释放对象。

### 具体示例

#### 内部reactor调用

##### 标题

内部reactor调用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsReactorEvent events[128];
int count=ws_reactor_wait(reactor,10,events,128);
```

### 源码溯源

- `clib/wsio/include/wsio/reactor.h`；SHA-256 `c9de5f9ea0ab563e4e9d9eddd3087163494986814e27593e6fbf16a4f7c34521`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


