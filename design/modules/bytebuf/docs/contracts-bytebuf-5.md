# ByteBuf 与共享池：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_buf_owner_close` — 内部原生接口：ws_buf_owner_close（implemented）
- `ws_buf_reader_set` — 内部原生接口：ws_buf_reader_set（implemented）
- `ws_buf_reader_index` — 内部原生接口：ws_buf_reader_index（implemented）
- `ws_buf_clear` — 内部原生接口：ws_buf_clear（implemented）
- `ws_buf_get` — 内部原生接口：ws_buf_get（implemented）
- `ws_buf_write` — 内部原生接口：ws_buf_write（implemented）
- `ws_buf_set` — 内部原生接口：ws_buf_set（implemented）
- `ws_buf_slice` — 内部原生接口：ws_buf_slice（implemented）
- `ws_buf_compose` — 内部原生接口：ws_buf_compose（implemented）
- `ws_buf_copy` — 内部原生接口：ws_buf_copy（implemented）
- `ws_bytebuf_owner` — 内部原生接口：ws_bytebuf_owner（internal）
- `ws_buf_pin_release` — 内部原生接口：ws_buf_pin_release（implemented）
- `ws_buf_reserve` — 内部原生接口：ws_buf_reserve（implemented）
- `ws_bytebuf_push_pin` — 内部原生接口：ws_bytebuf_push_pin（internal）
- `ws_buf_pin_retained_bytes` — 内部原生接口：ws_buf_pin_retained_bytes（implemented）

---

## ws_buf_owner_close

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-owner-close`。

### 名称

ws_buf_owner_close

### 完整签名

void ws_buf_owner_close(WsBufOwner *owner);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_owner_close

### 行为与约束

- 禁止该owner继续访问/分配，不撤销其他owner通过pin导入的快照；不等同release。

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
ws_buf_owner_close(owner);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_reader_set

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-reader-set`。

### 名称

ws_buf_reader_set

### 完整签名

int ws_buf_reader_set(WsByteBuf *buffer,size_t index,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_reader_set

### 行为与约束

- 同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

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
int result = ws_buf_reader_set(buffer, index, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_reader_index

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-reader-index`。

### 名称

ws_buf_reader_index

### 完整签名

size_t ws_buf_reader_index(const WsByteBuf *buffer);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_reader_index

### 行为与约束

- 查询0-based读索引。 参数必须为仍有效的buffer，不得传NULL。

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

查询0-based读索引。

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
size_t result = ws_buf_reader_index(buffer);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_clear

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-clear`。

### 名称

ws_buf_clear

### 完整签名

int ws_buf_clear(WsByteBuf *buffer,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_clear

### 行为与约束

- 同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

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
int result = ws_buf_clear(buffer, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_get

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-get`。

### 名称

ws_buf_get

### 完整签名

int ws_buf_get(WsByteBuf *buffer,size_t index,void *bytes,size_t size,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_get

### 行为与约束

- 同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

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

#### bytes

##### 名称

bytes

##### 类型

void *

##### 必填

true

##### 行为与约束

输入/输出原生字节；借用只在本次同步操作或明确保留pin期间有效。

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
int result = ws_buf_get(buffer, index, bytes, size, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_write

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-write`。

### 名称

ws_buf_write

### 完整签名

int ws_buf_write(WsByteBuf *buffer,const void *bytes,size_t size,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_write

### 行为与约束

- 同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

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

#### bytes

##### 名称

bytes

##### 类型

const void *

##### 必填

true

##### 行为与约束

输入/输出原生字节；借用只在本次同步操作或明确保留pin期间有效。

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
int result = ws_buf_write(buffer, bytes, size, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_set

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-set`。

### 名称

ws_buf_set

### 完整签名

int ws_buf_set(WsByteBuf *buffer,size_t index,const void *bytes,size_t size,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_set

### 行为与约束

- 同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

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

#### bytes

##### 名称

bytes

##### 类型

const void *

##### 必填

true

##### 行为与约束

输入/输出原生字节；借用只在本次同步操作或明确保留pin期间有效。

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
int result = ws_buf_set(buffer, index, bytes, size, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_slice

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-slice`。

### 名称

ws_buf_slice

### 完整签名

int ws_buf_slice(WsByteBuf *buffer,size_t index,size_t size,WsByteBuf **out,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_slice

### 行为与约束

- 同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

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
int result = ws_buf_slice(buffer, index, size, out, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_compose

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-compose`。

### 名称

ws_buf_compose

### 完整签名

int ws_buf_compose(WsBufOwner *owner,WsByteBuf *const *buffers,size_t count,WsByteBuf **out,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_compose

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

#### buffers

##### 名称

buffers

##### 类型

WsByteBuf *const *

##### 必填

true

##### 行为与约束

同pool的ByteBuf指针数组；借用，不消耗输入引用。

#### count

##### 名称

count

##### 类型

size_t

##### 必填

true

##### 行为与约束

输入数组/片段数量，受max_segments限制；0合法。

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
int result = ws_buf_compose(owner, buffers, count, out, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_copy

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-copy`。

### 名称

ws_buf_copy

### 完整签名

int ws_buf_copy(WsByteBuf *buffer,size_t index,size_t size,WsByteBuf **out,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_copy

### 行为与约束

- 同步原生缓冲区操作；0-based范围，读/切片不暴露writer以外容量；失败返回0并填error，成功返回1，输出引用归调用者。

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
int result = ws_buf_copy(buffer, index, size, out, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_bytebuf_owner

实现状态：**internal**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-bytebuf-owner`。

### 名称

ws_bytebuf_owner

### 完整签名

WsBufOwner * ws_bytebuf_owner(lua_State *L);

### 分类

内部C接口

### 用途

内部原生接口：ws_bytebuf_owner

### 行为与约束

- 返回当前独立VM registry绑定的借用owner；未绑定为NULL，不增加引用。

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

WsBufOwner *

##### 行为与约束

同步reactor/地址/资源操作；归属线程调用，不执行Lua；失败通过返回值与error结构报告，不转交裸fd。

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
WsBufOwner * result = ws_bytebuf_owner(L);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `src/buffer/bytebuf.h`；SHA-256 `d4c5fed51d92e06d792d9490a902246650bb2045c45e9fe365c5d2206ca1c443`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ws_buf_pin_release

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-pin-release`。

### 名称

ws_buf_pin_release

### 完整签名

void ws_buf_pin_release(WsBufPin *pin);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_pin_release

### 行为与约束

- 丢弃一个原生引用；最后一个引用释放其拥有的storage/owner引用，不调用Lua。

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
ws_buf_pin_release(pin);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_buf_reserve

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-reserve`。

### 名称

ws_buf_reserve

### 完整签名

int ws_buf_reserve(WsByteBuf *buffer,size_t size,void **bytes,char *error,size_t capacity);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_reserve

### 行为与约束

- 独占接收预留；之后只能commit，即使recv失败也必须commit(0)。不得在预留期间执行Lua或其他buffer操作。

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

#### bytes

##### 名称

bytes

##### 类型

void **

##### 必填

true

##### 行为与约束

输出借用可写原生地址，只有独占reserve..commit期间有效，不交给Lua；失败也必须结束已有预留。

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

独占接收预留；之后只能commit，即使recv失败也必须commit(0)。不得在预留期间执行Lua或其他buffer操作。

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
int result = ws_buf_reserve(buffer, size, bytes, error, capacity);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


---

## ws_bytebuf_push_pin

实现状态：**internal**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-bytebuf-push-pin`。

### 名称

ws_bytebuf_push_pin

### 完整签名

void ws_bytebuf_push_pin(lua_State *L,WsBufOwner *owner,const WsBufPin *pin);

### 分类

内部C接口

### 用途

内部原生接口：ws_bytebuf_push_pin

### 行为与约束

- 由pin导入当前owner的只读Lua包装；可能Lua分配，原调用方仍持有pin。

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
ws_bytebuf_push_pin(L, owner, pin);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `src/buffer/bytebuf.h`；SHA-256 `d4c5fed51d92e06d792d9490a902246650bb2045c45e9fe365c5d2206ca1c443`；[实现归属](http://127.0.0.1:8770/p/ws/?node=bytebuf)。


---

## ws_buf_pin_retained_bytes

实现状态：**implemented**；契约来源：`docs/api/data/bytebuf.json`，条目 `native-ws-buf-pin-retained-bytes`。

### 名称

ws_buf_pin_retained_bytes

### 完整签名

size_t ws_buf_pin_retained_bytes(const WsBufPin *pin);

### 分类

内部C接口

### 用途

内部原生接口：ws_buf_pin_retained_bytes

### 行为与约束

- 返回该pin保留的原生backing容量，区别逻辑长度，防小slice绕过预算。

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

返回该pin保留的原生backing容量，区别逻辑长度，防小slice绕过预算。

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
size_t result = ws_buf_pin_retained_bytes(pin);
/* 按返回约定检查结果；拥有型返回必须配对release/destroy。 */
```

### aliases



### 源码溯源

- `clib/wsio/include/wsio/bytebuf.h`；SHA-256 `86885c675e351cb99c0700ff80788631f988bb8848b088024e4afc2d91626346`；[实现归属](http://127.0.0.1:8770/p/ws/?node=framework_extensions&document=merged-wsio-overview#module-documents)。


