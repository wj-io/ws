# ByteBuf 与共享池：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_bytebuf_bind` — 内部原生接口：ws_bytebuf_bind（internal）
- `ws_buf_freeze` — 内部原生接口：ws_buf_freeze（implemented）
- `ws_buf_commit` — 内部原生接口：ws_buf_commit（implemented）
- `ws_buf_pin_iov` — 内部原生接口：ws_buf_pin_iov（implemented）
- `ws_buf_from_pin` — 内部原生接口：ws_buf_from_pin（implemented）
- `ws_buf_pin_size` — 内部原生接口：ws_buf_pin_size（implemented）
- `ws_bytebuf_push` — 内部原生接口：ws_bytebuf_push（internal）
- `原生bytebuf类型` — 内部句柄、限制与统计数据结构。（implemented）
- `ws_bytebuf_open` — 内部原生接口：ws_bytebuf_open（internal）
- `ws_buf_read_pin` — 内部原生接口：ws_buf_read_pin（implemented）
- `ws_bytebuf_test` — 内部原生接口：ws_bytebuf_test（internal）
- `ws_buf_pin_retain` — 内部原生接口：ws_buf_pin_retain（implemented）

---

## ws_bytebuf_bind

实现状态：**internal**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-bytebuf-bind`。

### 名称

ws_bytebuf_bind

### 完整签名

void ws_bytebuf_bind(lua_State *L,WsBufOwner *owner);

### 分类

内部C接口

### 用途

内部原生接口：ws_bytebuf_bind

### 行为与约束

- 把owner保留到该VM registry context终结；所有该VM协程共享，不安装业务文件搜索路径。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/buffer/bytebuf.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前受保护Lua栈；可能分配的wrapper必须在pcall/lua_resume边界内调用。

#### owner

##### 名称

owner

##### 类型

WsBufOwner *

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

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
ws_bytebuf_bind(L, owner);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `src/buffer/bytebuf.h`；SHA-256 `d4c5fed51d92e06d792d9490a902246650bb2045c45e9fe365c5d2206ca1c443`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ws_buf_freeze

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-freeze`。

### 名称

ws_buf_freeze

### 完整签名

int ws_buf_freeze(WsByteBuf *buffer,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_freeze

### 行为与约束

- 内部接收结果冻结：要求独占view引用，把已提交字节变为只读并去掉未使用可写空间，不分配；成功1/失败0。业务Lua没有对应方法。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### buffer

##### 名称

buffer

##### 类型

WsByteBuf *

##### 必填

true

##### 行为与约束

打开的原生ByteBuf；借用，不转移调用者引用。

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

同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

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
int result = ws_buf_freeze(buffer, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_commit

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-commit`。

### 名称

ws_buf_commit

### 完整签名

int ws_buf_commit(WsByteBuf *buffer,size_t size,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_commit

### 行为与约束

- 提交<=reserved字节并结束预留；不分配，成功后推进writer。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### buffer

##### 名称

buffer

##### 类型

WsByteBuf *

##### 必填

true

##### 行为与约束

打开的原生ByteBuf；借用，不转移调用者引用。

#### size

##### 名称

size

##### 类型

size_t

##### 必填

true

##### 行为与约束

非负字节长度；不能越过可读范围或预算。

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

提交<=reserved字节并结束预留；不分配，成功后推进writer。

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
int result = ws_buf_commit(buffer, size, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_pin_iov

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-pin-iov`。

### 名称

ws_buf_pin_iov

### 完整签名

size_t ws_buf_pin_iov(const WsBufPin *pin,size_t offset,struct iovec *vectors,size_t capacity,size_t *bytes);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_pin_iov

### 行为与约束

- 借用iov基址只在pin有效期间可用；返回写入vectors的段数，bytes输出本批总字节。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### pin

##### 名称

pin

##### 类型

const WsBufPin *

##### 必填

true

##### 行为与约束

不可变快照引用；操作期间必须有效；retain/release可跨线程。

#### offset

##### 名称

offset

##### 类型

size_t

##### 必填

true

##### 行为与约束

pin内发送进度，字节；不修改源reader索引。

#### vectors

##### 名称

vectors

##### 类型

struct iovec *

##### 必填

true

##### 行为与约束

借用struct iovec *参数；调用线程与所属reactor/owner一致，按完整签名提供。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

vectors数组元素槽数，不是字节；最多WS_BUF_HARD_SEGMENTS。

#### bytes

##### 名称

bytes

##### 类型

size_t *

##### 必填

true

##### 行为与约束

本批iov覆盖的总字节输出；可以分批从offset继续，不consume来源reader。

### 返回值

#### result

##### 名称

result

##### 类型

size_t

##### 行为与约束

借用iov基址只在pin有效期间可用；返回写入vectors的段数，bytes输出本批总字节。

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
size_t result = ws_buf_pin_iov(pin, offset, vectors, capacity, bytes);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_from_pin

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-from-pin`。

### 名称

ws_buf_from_pin

### 完整签名

int ws_buf_from_pin(WsBufOwner *owner,const WsBufPin *pin,WsByteBuf **out,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_from_pin

### 行为与约束

- 为目标owner创建只读view；共享storage零负载复制，并给目标owner保守计费。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### owner

##### 名称

owner

##### 类型

WsBufOwner *

##### 必填

true

##### 行为与约束

非零module incarnation/原生owner；必须与句柄或buffer归属一致。

#### pin

##### 名称

pin

##### 类型

const WsBufPin *

##### 必填

true

##### 行为与约束

不可变快照引用；操作期间必须有效；retain/release可跨线程。

#### out

##### 名称

out

##### 类型

WsByteBuf **

##### 必填

true

##### 行为与约束

成功转交一个新引用给调用者；失败置NULL。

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

为目标owner创建只读view；共享storage零负载复制，并给目标owner保守计费。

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
int result = ws_buf_from_pin(owner, pin, out, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_pin_size

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-pin-size`。

### 名称

ws_buf_pin_size

### 完整签名

size_t ws_buf_pin_size(const WsBufPin *pin);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_pin_size

### 行为与约束

- 返回pin的逻辑可见字节数，供MQ/max_payload/网络写预算计费。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### pin

##### 名称

pin

##### 类型

const WsBufPin *

##### 必填

true

##### 行为与约束

不可变快照引用；操作期间必须有效；retain/release可跨线程。

### 返回值

#### result

##### 名称

result

##### 类型

size_t

##### 行为与约束

返回pin的逻辑可见字节数，供MQ/max_payload/网络写预算计费。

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
size_t result = ws_buf_pin_size(pin);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_bytebuf_push

实现状态：**internal**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-bytebuf-push`。

### 名称

ws_bytebuf_push

### 完整签名

void ws_bytebuf_push(lua_State *L,WsByteBuf *buffer);

### 分类

内部C接口

### 用途

内部原生接口：ws_bytebuf_push

### 行为与约束

- 保留借用buffer并推入Lua userdata；调用者始终保留自己的引用，包括Lua OOM时。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/buffer/bytebuf.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前受保护Lua栈；可能分配的wrapper必须在pcall/lua_resume边界内调用。

#### buffer

##### 名称

buffer

##### 类型

WsByteBuf *

##### 必填

true

##### 行为与约束

打开的原生ByteBuf；借用，不转移调用者引用。

### 返回值



### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
ws_bytebuf_push(L, buffer);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `src/buffer/bytebuf.h`；SHA-256 `d4c5fed51d92e06d792d9490a902246650bb2045c45e9fe365c5d2206ca1c443`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## 原生bytebuf类型

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `bytebuf-native-types`。

### 名称

原生bytebuf类型

### 完整签名

typedef struct WsBufPool WsBufPool;
typedef struct WsBufOwner WsBufOwner;
typedef struct WsByteBuf WsByteBuf;
typedef struct WsBufPin WsBufPin;
enum { WS_BUF_HARD_SEGMENTS = 256 };
typedef struct WsBufLimits {
    size_t process_bytes, owner_bytes, cache_bytes, max_buffer_bytes;
    size_t max_segments, max_views;
} WsBufLimits;

typedef void *(*WsBufAllocator)(void *,void *,size_t,size_t);
typedef struct WsBufStats {
    size_t resident_bytes, cached_bytes, owners, views, pins, blocks;
    size_t owner_bytes, owner_views, owner_pins;
    uint64_t allocations, reuses, copied_bytes, cow_copied_bytes, zero_copy_views;
} WsBufStats;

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

clib/wsio/include/wsio/bytebuf.h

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
#include "buffer/bytebuf.h"
/* 由create/default等函数初始化，不伪造opaque对象。 */
```

### aliases

- WsBufAllocator
- WsBufLimits
- WsBufOwner
- WsBufPin
- WsBufPool
- WsBufStats
- WsByteBuf

### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_bytebuf_open

实现状态：**internal**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-bytebuf-open`。

### 名称

ws_bytebuf_open

### 完整签名

int ws_bytebuf_open(lua_State *L);

### 分类

内部C接口

### 用途

内部原生接口：ws_bytebuf_open

### 行为与约束

- 把ws.bytebuf API table推入已bind owner的Lua栈，返回Lua结果数1；可能分配/抛Lua错误。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/buffer/bytebuf.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前受保护Lua栈；可能分配的wrapper必须在pcall/lua_resume边界内调用。

### 返回值

#### result

##### 名称

result

##### 类型

int

##### 行为与约束

把ws.bytebuf API table推入已bind owner的Lua栈，返回Lua结果数1；可能分配/抛Lua错误。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
int result = ws_bytebuf_open(L);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `src/buffer/bytebuf.h`；SHA-256 `d4c5fed51d92e06d792d9490a902246650bb2045c45e9fe365c5d2206ca1c443`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ws_buf_read_pin

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-read-pin`。

### 名称

ws_buf_read_pin

### 完整签名

int ws_buf_read_pin(WsByteBuf *buffer,size_t index,size_t size,WsBufPin **out,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_read_pin

### 行为与约束

- 为指定范围建立不可变pin；不consume来源。源后续写COW，close/restart不破坏pin。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### buffer

##### 名称

buffer

##### 类型

WsByteBuf *

##### 必填

true

##### 行为与约束

打开的原生ByteBuf；借用，不转移调用者引用。

#### index

##### 名称

index

##### 类型

size_t

##### 必填

true

##### 行为与约束

0-based字节偏移，必须处于已提交writer区间。

#### size

##### 名称

size

##### 类型

size_t

##### 必填

true

##### 行为与约束

非负字节长度；不能越过可读范围或预算。

#### out

##### 名称

out

##### 类型

WsBufPin **

##### 必填

true

##### 行为与约束

成功转交一个新引用给调用者；失败置NULL。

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

为指定范围建立不可变pin；不consume来源。源后续写COW，close/restart不破坏pin。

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
int result = ws_buf_read_pin(buffer, index, size, out, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_bytebuf_test

实现状态：**internal**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-bytebuf-test`。

### 名称

ws_bytebuf_test

### 完整签名

WsByteBuf * ws_bytebuf_test(lua_State *L,int index);

### 分类

内部C接口

### 用途

内部原生接口：ws_bytebuf_test

### 行为与约束

- 仅检验Lua值是否为打开ByteBuf，返回借用原生指针，非ByteBuf/已关闭返回NULL。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/buffer/bytebuf.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前受保护Lua栈；可能分配的wrapper必须在pcall/lua_resume边界内调用。

#### index

##### 名称

index

##### 类型

int

##### 必填

true

##### 行为与约束

0-based字节偏移，必须处于已提交writer区间。

### 返回值

#### result

##### 名称

result

##### 类型

WsByteBuf *

##### 行为与约束

仅检验Lua值是否为打开ByteBuf，返回借用原生指针，非ByteBuf/已关闭返回NULL。

### 失败方式

#### 原生返回状态

##### 错误码/代码

原生返回状态

##### 行为与约束

不调用业务Lua；检查逐项返回约定。ByteBuf同步操作通常1/0；net/reactor同步操作通常0/-1；指针失败NULL。错误写入有界error或WsNetError，调用方按所有权清理。

### 限制与注意

- 仅运行时/内部测试使用，不是WS业务可直接调用的函数；所有权与线程要求不能用类型声明替代。

### 具体示例

#### 内部C调用

##### 标题

内部C调用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* 在owner线程，先按参数表初始化这些变量；引用必须仍有效。 */
WsByteBuf * result = ws_bytebuf_test(L, index);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `src/buffer/bytebuf.h`；SHA-256 `d4c5fed51d92e06d792d9490a902246650bb2045c45e9fe365c5d2206ca1c443`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ws_buf_pin_retain

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-pin-retain`。

### 名称

ws_buf_pin_retain

### 完整签名

void ws_buf_pin_retain(WsBufPin *pin);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_pin_retain

### 行为与约束

- 增加一个原生引用；调用者必须为每个retain配对release，不能复活已释放指针。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### pin

##### 名称

pin

##### 类型

WsBufPin *

##### 必填

true

##### 行为与约束

不可变快照引用；操作期间必须有效；retain/release可跨线程。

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
ws_buf_pin_retain(pin);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


