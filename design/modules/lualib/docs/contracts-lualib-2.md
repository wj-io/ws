# 静态/嵌入类库 catalog：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_lualib_contains` — 只读判断名称是否属于生成catalog。（internal）
- `ws_loader_set_library` — 给一个loader挂接受信静态类库解析、名称探测和来源查询。（internal）
- `WsLoaderLibrarySource` — 嵌入源码的不可变字节及来源映射。（internal）
- `ws_lualib_loader_require` — 将VM内类库初始化适配到WsNativeRequire协议。（internal）
- `ws_lualib_require` — 在当前VM惰性初始化并缓存登记类库。（internal）
- `WsLuaLibrary` — 生成的不可变静态类库描述。（internal）
- `WsLibrarySourceLookup` — loader静态类库挂接的只读回调类型。（internal）
- `WsLuaLibraryProfile` — 构建catalog与运行时共用的profile位值。（internal）
- `ws_lualib_is_caller` — 识别当前是否处于类库工厂或最近Lua调用帧属于嵌入库。（internal）
- `ws_lualib_source_lookup` — 按精确虚拟路径或chunk标记查询嵌入源码。（internal）
- `ws_lualib_find` — 按名称查询生成的进程级只读catalog。（internal）

---

## ws_lualib_contains

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-contains`。

### 名称

ws_lualib_contains

### aliases



### 完整签名

int ws_lualib_contains(const char *name, void *context)

### 分类

内部C接口

### 用途

只读判断名称是否属于生成catalog。

### 行为与约束

- 只读判断名称是否属于生成catalog。
- 不初始化、不分配、不读取profile缓存；装载权限仍由require检查。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/lualib/library.h

### 参数

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

库名。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

loader回调兼容参数，当前忽略。

### 返回值

#### exists

##### 名称

exists

##### 类型

int

##### 行为与约束

登记为非0，未知0。

### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意



### 源码溯源

- `src/lualib/library.h`；SHA-256 `ba5582b73fdd4103ce491740158c81d64453eb13a9f8040456c2a88757bc7d60`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


---

## ws_loader_set_library

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-loader-install`。

### 名称

ws_loader_set_library

### aliases



### 完整签名

void ws_loader_set_library(loader, resolver, contains, source_lookup, is_caller, context)

### 分类

内部C接口

### 用途

给一个loader挂接受信静态类库解析、名称探测和来源查询。

### 行为与约束

- 给一个loader挂接受信静态类库解析、名称探测和来源查询。
- 内置API解析保持原规则；有效项目调用者如有同名源码/声明候选，在初始化扩展前报LUALIB_NAME_CONFLICT。库调用者只能进入catalog或允许的内置API，不能回退业务源码。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 参数

#### loader

##### 名称

loader

##### 类型

WsLoader *

##### 必填

true

##### 行为与约束

目标VM对应的loader。

#### resolver

##### 名称

resolver

##### 类型

WsNativeRequire

##### 必填

true

##### 行为与约束

命中须压入恰好一个导出并返回1，未知保持栈并返回0；失败抛Lua错误。

#### contains

##### 名称

contains

##### 类型

WsLibraryContains

##### 必填

true

##### 行为与约束

无副作用探测库名。

#### source_lookup

##### 名称

source_lookup

##### 类型

WsLibrarySourceLookup

##### 必填

true

##### 行为与约束

无副作用查询嵌入来源。

#### is_caller

##### 名称

is_caller

##### 类型

WsLibraryCaller

##### 必填

true

##### 行为与约束

识别当前库调用者，含C初始化。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

借用上下文；内置适配器使用uintptr_t转换的profile位。

### 返回值



### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意

- 所有回调和context必须存活至VM关闭；resolver须先检查profile再查缓存。

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## WsLoaderLibrarySource

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-source`。

### 名称

WsLoaderLibrarySource

### aliases



### 完整签名

struct WsLoaderLibrarySource { chunk_tag, path, executable_path, source, source_size, original, original_size, lines, line_count; }

### 分类

内部C接口

### 用途

嵌入源码的不可变字节及来源映射。

### 行为与约束

- 嵌入源码的不可变字节及来源映射。
- 虚拟路径只用于来源识别和显示，不授予文件系统或业务目录权限。WS条目同时提供原文与行表；Lua兼容条目二者为空，保留Lua身份映射；未知WS行保持0。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 参数

#### chunk_tag

##### 名称

chunk_tag

##### 类型

const char *

##### 必填

true

##### 行为与约束

load使用的精确@虚拟chunk标记。

#### path

##### 名称

path

##### 类型

const char *

##### 必填

true

##### 行为与约束

原始展示路径，WS保留.ws身份。

#### executable_path

##### 名称

executable_path

##### 类型

const char *

##### 必填

true

##### 行为与约束

执行源码的虚拟.lua路径。

#### source / source_size

##### 名称

source / source_size

##### 类型

const unsigned char * / size_t

##### 必填

true

##### 行为与约束

执行Lua字节及长度；不依赖NUL终止。

#### original / original_size

##### 名称

original / original_size

##### 类型

const unsigned char * / size_t

##### 必填

true

##### 行为与约束

原始WS封存字节及长度；兼容Lua时为NULL/0。

#### lines / line_count

##### 名称

lines / line_count

##### 类型

const uint32_t * / size_t

##### 必填

true

##### 行为与约束

生成行到原始WS行的表及条目数；0表示未知。

### 返回值

#### source

##### 名称

source

##### 类型

borrowed descriptor

##### 行为与约束

全部存储须存活至所有挂接VM关闭。

### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意

- 来源查询不读当前磁盘，不分配内存。嵌入库不加入原project的source_count/source_bytes指标；当前不额外提供库的变量绑定隐藏映射。
- 调试协议对嵌入源码仅返回虚拟name与sourceReference，不伪造磁盘path；客户端应从sourceReference读取封存内容。

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_lualib_loader_require

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-loader-require`。

### 名称

ws_lualib_loader_require

### aliases



### 完整签名

int ws_lualib_loader_require(lua_State *L, const char *name, void *context)

### 分类

内部C接口

### 用途

将VM内类库初始化适配到WsNativeRequire协议。

### 行为与约束

- 将VM内类库初始化适配到WsNativeRequire协议。
- context转换为单个profile。未知库若来自库工厂/嵌入代码则立即拒绝；普通项目调用者的未知库保持0，继续受控项目解析。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/lualib/library.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前VM/协程。

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

请求的库名。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

(void *)(uintptr_t)profile，无须分配或释放。

### 返回值

#### found

##### 名称

found

##### 类型

int

##### 行为与约束

与ws_lualib_require相同；失败抛Lua错误。

### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意



### 源码溯源

- `src/lualib/library.h`；SHA-256 `ba5582b73fdd4103ce491740158c81d64453eb13a9f8040456c2a88757bc7d60`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


---

## ws_lualib_require

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-require`。

### 名称

ws_lualib_require

### aliases



### 完整签名

int ws_lualib_require(lua_State *L, const char *name, unsigned profile)

### 分类

内部C接口

### 用途

在当前VM惰性初始化并缓存登记类库。

### 行为与约束

- 在当前VM惰性初始化并缓存登记类库。
- 先校验profile再返回缓存；未命中返回0且不改栈，命中返回1并压一个导出。失败清除初始化状态并抛Lua错误，使后续受保护重试可行。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/lualib/library.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前VM/协程，调用在Lua保护边界内。

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

NUL结尾的库名。

#### profile

##### 名称

profile

##### 类型

unsigned

##### 必填

true

##### 行为与约束

当前环境的单个合法profile位。

### 返回值

#### found

##### 名称

found

##### 类型

int

##### 行为与约束

0未知/栈不变；1命中/额外一个导出值。

### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意

- 初始化不能yield；LUALIB_PROFILE_FORBIDDEN、循环依赖、入口错误、语法/类型产物异常及OOM通过Lua错误处理。

### 源码溯源

- `src/lualib/library.h`；SHA-256 `ba5582b73fdd4103ce491740158c81d64453eb13a9f8040456c2a88757bc7d60`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


---

## WsLuaLibrary

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-entry`。

### 名称

WsLuaLibrary

### aliases



### 完整签名

struct WsLuaLibrary { name, profiles, open, source; }

### 分类

内部C接口

### 用途

生成的不可变静态类库描述。

### 行为与约束

- 生成的不可变静态类库描述。
- open和source二选一，存储与引用的源码描述在所有VM关闭前一直有效。C入口获得库名和:linked:加载数据，初始化返回nil或无值时缓存true，false也会被缓存；不自动设置Lua全局变量。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/lualib/library.h

### 参数

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

唯一、NUL结尾的登记名称。

#### profiles

##### 名称

profiles

##### 类型

unsigned

##### 必填

true

##### 行为与约束

允许profile位集合。

#### open

##### 名称

open

##### 类型

lua_CFunction

##### 必填

true

##### 行为与约束

标准luaopen_*入口；脚本条目为NULL。

#### source

##### 名称

source

##### 类型

const WsLoaderLibrarySource *

##### 必填

true

##### 行为与约束

脚本条目的借用来源描述；C条目为NULL。

### 返回值

#### descriptor

##### 名称

descriptor

##### 类型

const WsLuaLibrary *

##### 行为与约束

进程级只读存储；不得修改或释放。

### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意

- 入口不能yield。C实现与当前内核ABI绑定；C自身的全局状态、资源和系统调用由库作者负责。

### 源码溯源

- `src/lualib/library.h`；SHA-256 `ba5582b73fdd4103ce491740158c81d64453eb13a9f8040456c2a88757bc7d60`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


---

## WsLibrarySourceLookup

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-hooks`。

### 名称

WsLibrarySourceLookup

### aliases

- WsLibraryContains
- WsLibraryCaller

### 完整签名

WsLibrarySourceLookup(path_or_tag, context) -> source; WsLibraryContains(name, context) -> bool; WsLibraryCaller(L) -> bool

### 分类

内部C接口

### 用途

loader静态类库挂接的只读回调类型。

### 行为与约束

- loader静态类库挂接的只读回调类型。
- contains只判断是否存在登记项，不调用初始化；source_lookup识别精确虚拟路径/chunk；is_caller识别嵌入Lua帧或正在执行的C工厂，防止误借应用调用者权限。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/loader/loader.h

### 参数

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char *

##### 必填

true

##### 行为与约束

被查询的来源身份。

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

contains查询的库名。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

宿主借用上下文，和loader生命周期一致。

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前VM/协程。

### 返回值

#### source

##### 名称

source

##### 类型

const WsLoaderLibrarySource *

##### 行为与约束

命中返回借用描述，未知NULL。

#### bool

##### 名称

bool

##### 类型

int

##### 行为与约束

命中/库调用者为非0，否则0。

### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意

- 所有hook不得分配、执行Lua或改变Lua栈。

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## WsLuaLibraryProfile

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-profile`。

### 名称

WsLuaLibraryProfile

### aliases



### 完整签名

SERVER=1, TEST=2, RUN=4, GEN=8, CONFIG=16

### 分类

内部C接口

### 用途

构建catalog与运行时共用的profile位值。

### 行为与约束

- 构建catalog与运行时共用的profile位值。
- 清单可组合允许位；每次resolver调用必须传且仅传一个合法profile。config默认不包含在允许集合。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/lualib/library.h

### 参数



### 返回值

#### profile

##### 名称

profile

##### 类型

unsigned

##### 行为与约束

当前环境的单个位值。

### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意



### 源码溯源

- `src/lualib/library.h`；SHA-256 `ba5582b73fdd4103ce491740158c81d64453eb13a9f8040456c2a88757bc7d60`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


---

## ws_lualib_is_caller

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-caller`。

### 名称

ws_lualib_is_caller

### aliases



### 完整签名

int ws_lualib_is_caller(lua_State *L)

### 分类

内部C接口

### 用途

识别当前是否处于类库工厂或最近Lua调用帧属于嵌入库。

### 行为与约束

- 识别当前是否处于类库工厂或最近Lua调用帧属于嵌入库。
- 只读访问Lua调试帧和内部registry标记，不分配，不改变栈。用于来源边界，不授予额外权限。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/lualib/library.h

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

被检查的VM/协程。

### 返回值

#### is_library

##### 名称

is_library

##### 类型

int

##### 行为与约束

库调用者非0，其他0。

### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意



### 源码溯源

- `src/lualib/library.h`；SHA-256 `ba5582b73fdd4103ce491740158c81d64453eb13a9f8040456c2a88757bc7d60`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


---

## ws_lualib_source_lookup

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-source-lookup`。

### 名称

ws_lualib_source_lookup

### aliases



### 完整签名

const WsLoaderLibrarySource *ws_lualib_source_lookup(const char *path_or_tag, void *context)

### 分类

内部C接口

### 用途

按精确虚拟路径或chunk标记查询嵌入源码。

### 行为与约束

- 按精确虚拟路径或chunk标记查询嵌入源码。
- 不访问磁盘、不分配、不执行Lua；C条目没有伪造的Lua源码。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/lualib/library.h

### 参数

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char *

##### 必填

true

##### 行为与约束

chunk_tag、展示path或执行path。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

回调兼容参数，当前忽略。

### 返回值

#### source

##### 名称

source

##### 类型

const WsLoaderLibrarySource *

##### 行为与约束

借用只读描述，未知NULL。

### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意



### 源码溯源

- `src/lualib/library.h`；SHA-256 `ba5582b73fdd4103ce491740158c81d64453eb13a9f8040456c2a88757bc7d60`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


---

## ws_lualib_find

实现状态：**internal**；契约来源：`docs/api/data/lualib.json`，条目 `c-lualib-find`。

### 名称

ws_lualib_find

### aliases



### 完整签名

const WsLuaLibrary *ws_lualib_find(const char *name)

### 分类

内部C接口

### 用途

按名称查询生成的进程级只读catalog。

### 行为与约束

- 按名称查询生成的进程级只读catalog。
- 不初始化类库、不分配内存、不执行Lua；name为NULL或未知时返回NULL。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/lualib/library.h

### 参数

#### name

##### 名称

name

##### 类型

const char *

##### 必填

true

##### 行为与约束

NUL结尾库名，允许NULL。

### 返回值

#### library

##### 名称

library

##### 类型

const WsLuaLibrary *

##### 行为与约束

借用描述或NULL；不得释放。

### 失败方式



### 具体示例

#### 宿主loader接入

##### 标题

宿主loader接入

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_loader_set_library(loader, ws_lualib_loader_require, ws_lualib_contains,
    ws_lualib_source_lookup, ws_lualib_is_caller,
    (void *)(uintptr_t)WS_LUALIB_SERVER);
```

### 限制与注意



### 源码溯源

- `src/lualib/library.h`；SHA-256 `ba5582b73fdd4103ce491740158c81d64453eb13a9f8040456c2a88757bc7d60`；[实现归属](http://127.0.0.1:8770/p/ws/?node=lualib)。


