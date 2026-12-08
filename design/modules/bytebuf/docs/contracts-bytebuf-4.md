# ByteBuf 与共享池：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_buf_limits_default` — 内部原生接口：ws_buf_limits_default（implemented）
- `ws_buf_pool_retain` — 内部原生接口：ws_buf_pool_retain（implemented）
- `ws_buf_pool_create` — 内部原生接口：ws_buf_pool_create（implemented）
- `ws_buf_pool_stats` — 内部原生接口：ws_buf_pool_stats（implemented）
- `ws_buf_limits_validate` — 内部原生接口：ws_buf_limits_validate（implemented）
- `ws_buf_pool_trim` — 内部原生接口：ws_buf_pool_trim（implemented）
- `ws_buf_owner_retain` — 内部原生接口：ws_buf_owner_retain（implemented）
- `ws_buf_pool_release` — 内部原生接口：ws_buf_pool_release（implemented）
- `ws_buf_owner_release` — 内部原生接口：ws_buf_owner_release（implemented）
- `ws_buf_release` — 内部原生接口：ws_buf_release（implemented）
- `ws_buf_readable_bytes` — 内部原生接口：ws_buf_readable_bytes（implemented）
- `ws_buf_retain` — 内部原生接口：ws_buf_retain（implemented）
- `ws_buf_new` — 内部原生接口：ws_buf_new（implemented）
- `ws_buf_owner_create` — 内部原生接口：ws_buf_owner_create（implemented）
- `ws_buf_max_capacity` — 内部原生接口：ws_buf_max_capacity（implemented）
- `ws_buf_writer_index` — 内部原生接口：ws_buf_writer_index（implemented）
- `ws_buf_owner_limits` — 内部原生接口：ws_buf_owner_limits（implemented）
- `ws_buf_capacity` — 内部原生接口：ws_buf_capacity（implemented）

---

## ws_buf_limits_default

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-limits-default`。

### 名称

ws_buf_limits_default

### 完整签名

void ws_buf_limits_default(WsBufLimits *limits);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_limits_default

### 行为与约束

- 写入完整默认限制结构；无内存分配，调用者必须提供非NULL输出。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### limits

##### 名称

limits

##### 类型

WsBufLimits *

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
ws_buf_limits_default(limits);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_pool_retain

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-pool-retain`。

### 名称

ws_buf_pool_retain

### 完整签名

void ws_buf_pool_retain(WsBufPool *pool);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_pool_retain

### 行为与约束

- 增加一个原生引用；调用者必须为每个retain配对release，不能复活已释放指针。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### pool

##### 名称

pool

##### 类型

WsBufPool *

##### 必填

true

##### 行为与约束

原生pool，必须保持一个有效引用。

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
ws_buf_pool_retain(pool);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_pool_create

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-pool-create`。

### 名称

ws_buf_pool_create

### 完整签名

WsBufPool * ws_buf_pool_create(const WsBufLimits *limits,WsBufAllocator allocator,void *context,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_pool_create

### 行为与约束

- 返回引用计数pool；allocator context必须活到最后一个owner/view/pin释放。创建失败NULL。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### limits

##### 名称

limits

##### 类型

const WsBufLimits *

##### 必填

true

##### 行为与约束

已初始化并验证的限制表；create时NULL使用默认。

#### allocator

##### 名称

allocator

##### 类型

WsBufAllocator

##### 必填

true

##### 行为与约束

可选原生allocator，NULL使用系统分配器；不得调用Lua/重入/抛错。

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

WsBufPool *

##### 行为与约束

返回引用计数pool；allocator context必须活到最后一个owner/view/pin释放。创建失败NULL。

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
WsBufPool * result = ws_buf_pool_create(limits, allocator, context, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_pool_stats

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-pool-stats`。

### 名称

ws_buf_pool_stats

### 完整签名

void ws_buf_pool_stats(WsBufPool *pool,WsBufOwner *owner,WsBufStats *stats);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_pool_stats

### 行为与约束

- 把完整全pool计数写入stats；owner非NULL时同时填当前owner_bytes/owner_views/owner_pins，否则owner字段为0。不得把累计copied计数当存活内存。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### pool

##### 名称

pool

##### 类型

WsBufPool *

##### 必填

true

##### 行为与约束

原生pool，必须保持一个有效引用。

#### owner

##### 名称

owner

##### 类型

WsBufOwner *

##### 必填

true

##### 行为与约束

非零module incarnation/原生owner；必须与句柄或buffer归属一致。

#### stats

##### 名称

stats

##### 类型

WsBufStats *

##### 必填

true

##### 行为与约束

调用者提供的完整统计结构输出空间。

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
ws_buf_pool_stats(pool, owner, stats);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_limits_validate

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-limits-validate`。

### 名称

ws_buf_limits_validate

### 完整签名

int ws_buf_limits_validate(const WsBufLimits *limits,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_limits_validate

### 行为与约束

- 验证完整限制及字段间关系；1合法/0失败，失败填有界error文本，不修改限制。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### limits

##### 名称

limits

##### 类型

const WsBufLimits *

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
int result = ws_buf_limits_validate(limits, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_pool_trim

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-pool-trim`。

### 名称

ws_buf_pool_trim

### 完整签名

void ws_buf_pool_trim(WsBufPool *pool);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_pool_trim

### 行为与约束

- 同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### pool

##### 名称

pool

##### 类型

WsBufPool *

##### 必填

true

##### 行为与约束

原生pool，必须保持一个有效引用。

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
ws_buf_pool_trim(pool);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_owner_retain

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-owner-retain`。

### 名称

ws_buf_owner_retain

### 完整签名

void ws_buf_owner_retain(WsBufOwner *owner);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_owner_retain

### 行为与约束

- 增加一个原生引用；调用者必须为每个retain配对release，不能复活已释放指针。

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
ws_buf_owner_retain(owner);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_pool_release

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-pool-release`。

### 名称

ws_buf_pool_release

### 完整签名

void ws_buf_pool_release(WsBufPool *pool);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_pool_release

### 行为与约束

- 丢弃一个pool引用；最后一个引用释放时，所有owner/view/pin必须已释放。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### pool

##### 名称

pool

##### 类型

WsBufPool *

##### 必填

true

##### 行为与约束

原生pool，必须保持一个有效引用。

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
ws_buf_pool_release(pool);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_owner_release

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-owner-release`。

### 名称

ws_buf_owner_release

### 完整签名

void ws_buf_owner_release(WsBufOwner *owner);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_owner_release

### 行为与约束

- 丢弃一个原生引用；最后一个引用释放其拥有的storage/owner引用，不调用Lua。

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
ws_buf_owner_release(owner);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_release

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-release`。

### 名称

ws_buf_release

### 完整签名

void ws_buf_release(WsByteBuf *buffer);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_release

### 行为与约束

- 丢弃一个原生引用；最后一个引用释放其拥有的storage/owner引用，不调用Lua。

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
ws_buf_release(buffer);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_readable_bytes

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-readable-bytes`。

### 名称

ws_buf_readable_bytes

### 完整签名

size_t ws_buf_readable_bytes(const WsByteBuf *buffer);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_readable_bytes

### 行为与约束

- 查询writer-reader可读逻辑字节数。 参数必须为仍有效的buffer，不得传NULL。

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

const WsByteBuf *

##### 必填

true

##### 行为与约束

打开的原生ByteBuf；借用，不转移调用者引用。

### 返回值

#### result

##### 名称

result

##### 类型

size_t

##### 行为与约束

查询writer-reader可读逻辑字节数。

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
size_t result = ws_buf_readable_bytes(buffer);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_retain

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-retain`。

### 名称

ws_buf_retain

### 完整签名

void ws_buf_retain(WsByteBuf *buffer);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_retain

### 行为与约束

- 增加一个原生引用；调用者必须为每个retain配对release，不能复活已释放指针。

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
ws_buf_retain(buffer);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_new

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-new`。

### 名称

ws_buf_new

### 完整签名

int ws_buf_new(WsBufOwner *owner,size_t initial,size_t maximum,WsByteBuf **out,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_new

### 行为与约束

- 同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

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

#### initial

##### 名称

initial

##### 类型

size_t

##### 必填

true

##### 行为与约束

初始逻辑容量，字节，0..maximum。

#### maximum

##### 名称

maximum

##### 类型

size_t

##### 必填

true

##### 行为与约束

单buffer最大逻辑容量，不超过pool限制。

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
int result = ws_buf_new(owner, initial, maximum, out, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_owner_create

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-owner-create`。

### 名称

ws_buf_owner_create

### 完整签名

WsBufOwner * ws_buf_owner_create(WsBufPool *pool,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_owner_create

### 行为与约束

- 同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

### 实现状态

implemented

### 适用语言/范围

C

### 实现来源

clib/wsio/include/wsio/bytebuf.h

### 参数

#### pool

##### 名称

pool

##### 类型

WsBufPool *

##### 必填

true

##### 行为与约束

原生pool，必须保持一个有效引用。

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

WsBufOwner *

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
WsBufOwner * result = ws_buf_owner_create(pool, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_max_capacity

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-max-capacity`。

### 名称

ws_buf_max_capacity

### 完整签名

size_t ws_buf_max_capacity(const WsByteBuf *buffer);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_max_capacity

### 行为与约束

- 查询该buffer最大逻辑容量，不访问或分配storage。 参数必须为仍有效的buffer，不得传NULL。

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

const WsByteBuf *

##### 必填

true

##### 行为与约束

打开的原生ByteBuf；借用，不转移调用者引用。

### 返回值

#### result

##### 名称

result

##### 类型

size_t

##### 行为与约束

查询该buffer最大逻辑容量，不访问或分配storage。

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
size_t result = ws_buf_max_capacity(buffer);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_writer_index

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-writer-index`。

### 名称

ws_buf_writer_index

### 完整签名

size_t ws_buf_writer_index(const WsByteBuf *buffer);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_writer_index

### 行为与约束

- 查询0-based写索引，不能经此API任意前移。 参数必须为仍有效的buffer，不得传NULL。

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

const WsByteBuf *

##### 必填

true

##### 行为与约束

打开的原生ByteBuf；借用，不转移调用者引用。

### 返回值

#### result

##### 名称

result

##### 类型

size_t

##### 行为与约束

查询0-based写索引，不能经此API任意前移。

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
size_t result = ws_buf_writer_index(buffer);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_owner_limits

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-owner-limits`。

### 名称

ws_buf_owner_limits

### 完整签名

void ws_buf_owner_limits(WsBufOwner *owner,WsBufLimits *limits);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_owner_limits

### 行为与约束

- 把owner所属pool的完整限制快照写入limits，不分配，不改变配置。owner与limits必须有效。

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

#### limits

##### 名称

limits

##### 类型

WsBufLimits *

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
ws_buf_owner_limits(owner, limits);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_capacity

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-capacity`。

### 名称

ws_buf_capacity

### 完整签名

size_t ws_buf_capacity(const WsByteBuf *buffer);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_capacity

### 行为与约束

- 查询当前逻辑容量，不等同writer或实际backing容量。 参数必须为仍有效的buffer，不得传NULL。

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

const WsByteBuf *

##### 必填

true

##### 行为与约束

打开的原生ByteBuf；借用，不转移调用者引用。

### 返回值

#### result

##### 名称

result

##### 类型

size_t

##### 行为与约束

查询当前逻辑容量，不等同writer或实际backing容量。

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
size_t result = ws_buf_capacity(buffer);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


