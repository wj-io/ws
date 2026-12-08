# 信号激活与异常保护：内部 C 接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsRuntimeAllocator` — 为Lua VM与ByteBuf池提供宿主内存管理和故障注入。（internal）
- `WsRuntimeOptions` — 选择诊断、日志、分配器、系统module和全局配置数据预载。（internal）
- `ws_fault_install` — 为 CLI 安装原生致命信号的最小诊断和终止路径。（internal）
- `ws_fault_lua_panic` — 在未受保护的 Lua panic 上保留诊断并终止。（internal）
- `ws_runtime_run_options` — 用显式选项运行完整服务环境并回收本次资源。（internal）
- `ws_fault_write` — 有界、不分配的普通紧急诊断写入。（internal）
- `ws_fault_lua_error` — 将已有 Lua 错误及最多24个可见栈帧复制到C缓冲。（internal）

---

## WsRuntimeAllocator

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `native-runtime-allocator`。

### 名称

WsRuntimeAllocator

### 完整签名

void *(*WsRuntimeAllocator)(void *context, void *pointer, size_t old_size, size_t new_size)

### 分类

内部 C 接口

### 用途

为Lua VM与ByteBuf池提供宿主内存管理和故障注入。

### 行为与约束

- 回调必须满足 Lua lua_Alloc 协议，不可调用 Lua、throw或longjmp。pointer=NULL 时 old_size 是对象类型标记而非已有字节；new_size=0释放并返回NULL。增长失败返回NULL，旧块保持有效；缩小必须成功。状态创建使用seed=0，默认NULL allocator使用luaL_newstate。
- ByteBuf原生pool也使用该回调：old_size为精确分配字节，pointer=NULL时old_size=0；不要把此时0误认为Lua对象类型。原生预算/分配失败由BUF_*错误报告，不保证与Lua LUA_ERRMEM相同。

### 参数

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

WsRuntimeOptions.allocator_context。

#### pointer

##### 名称

pointer

##### 类型

void *

##### 必填

true

##### 行为与约束

旧分配块或NULL。

#### old_size

##### 名称

old_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

已有块的分配字节；pointer=NULL时，Lua可能传对象类型标记，ByteBuf pool传0。

#### new_size

##### 名称

new_size

##### 类型

size_t

##### 必填

true

##### 行为与约束

请求长度；0表示释放。

### 返回值

#### pointer

##### 名称

pointer

##### 类型

void * | NULL

##### 行为与约束

新块或分配失败NULL；成功后旧指针失效。

### 失败方式

#### LUA_ERRMEM

##### 错误码/代码

LUA_ERRMEM

##### 行为与约束

拒绝分配在受保护边界返回错误；回调违反协议或原生内存损坏不属于可恢复错误。

#### BUF_PROCESS_BUDGET / BUF_OUT_OF_MEMORY

##### 错误码/代码

BUF_PROCESS_BUDGET / BUF_OUT_OF_MEMORY

##### 行为与约束

ByteBuf pool增长分配失败以BUF_*返回/抛错；所有原生引用仍按所有权回收。

### 限制与注意



### 具体示例

#### 使用示例

##### 标题

使用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
/* tests/test_runtime_faults.c 中的 allocate 演示逐次拒绝增长分配。 */
WsRuntimeOptions options={.allocator=allocate,.allocator_context=&state};
```

### 实现来源

src/runtime.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/runtime.h`；SHA-256 `090d1b9ff77cbb790f737d37a83cc1fd2dbd61560d79eacb994f01709799a86b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## WsRuntimeOptions

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `native-runtime-options`。

### 名称

WsRuntimeOptions

### 完整签名

typedef struct WsRuntimeOptions { ... } WsRuntimeOptions

### 分类

内部 C 接口

### 用途

选择诊断、日志、分配器、系统module和全局配置数据预载。

### 行为与约束

- 普通调用使用全零结构。结构由运行时按值复制，字符串与 allocator_context 在调用期间借用；函数返回前所有由本次调用创建的 VM 都已关闭。各业务 module 仍拥有独立 VM。此类型是内部 C 嵌入接口，业务 Lua 不可访问。 同一allocator还用于本次ByteBuf原生pool；所有相关owner/view/pin均须在返回前回收，allocator_context至少活到调用返回。
- startup_modules的数组及每个NUL结尾字符串同样在整个run_options调用期间借用，不复制到可提前释放的调用方缓冲。最多128项；只接受内置系统catalog名称，不是动态业务module路径。
- 全部启动名称在执行配置前验证；别名及重复项复用同一系统单例，不重复init。无配置时配置基目录是调用cwd，不将cwd捕获为业务源码。系统module使用二进制相邻的固定部署根，独立于用户module_paths.ws。
- configuration_files按借用数组给出显式配置数据路径，最多128项，排在CONFIG.conf_files之后逐文件全局open/close，module VM创建前完成；相对CONFIG真实目录，无CONFIG时cwd。失败停止启动，不自动watch；字符串及数组均须活到run_options返回。

### 参数

#### admin_socket

##### 名称

admin_socket

##### 类型

const char *

##### 必填

false

##### 行为与约束

mode0600 Unix控制socket，拒绝覆盖已有路径。

##### 默认值

NULL

#### debug_connect

##### 名称

debug_connect

##### 类型

const char *

##### 必填

false

##### 行为与约束

主动连接的VSCode本机Unix socket路径。

##### 默认值

NULL

#### debug_wait

##### 名称

debug_wait

##### 类型

int

##### 必填

false

##### 行为与约束

非零等待 configurationDone 再启动业务VM；应同时设置debug_connect。

##### 默认值

0

#### allocator

##### 名称

allocator

##### 类型

WsRuntimeAllocator

##### 必填

false

##### 行为与约束

用于本次控制/业务VM的Lua分配，以及ByteBuf原生pool分配/释放；不覆盖其他框架malloc、网络reactor bookkeeping或独立诊断控制VM。

##### 默认值

NULL：Lua与ByteBuf各使用系统默认分配器

#### allocator_context

##### 名称

allocator_context

##### 类型

void *

##### 必填

false

##### 行为与约束

跨本次Lua VM和ByteBuf原生pool共享的借用上下文；至少活到ws_runtime_run_options返回，回收路径仍会调用它。

##### 默认值

NULL

#### startup_modules

##### 名称

startup_modules

##### 类型

const char *const *

##### 必填

false

##### 默认值

NULL

##### 行为与约束

启动内置系统module的借用字符串数组。接受telnet_debug、http_debug、http_server及各自ws.全名，使用module默认参数；只有startup_module_count个元素有效，数组及字符串须存活到run_options返回。

#### startup_module_count

##### 名称

startup_module_count

##### 类型

size_t

##### 必填

false

##### 默认值

0

##### 行为与约束

startup_modules的有效项数，0..128；非零时数组及有效名称均须提供。至少一个有效系统module时configuration_path可为NULL。

#### configuration_files

##### 名称

configuration_files

##### 类型

const char *const *

##### 必填

false

##### 默认值

NULL

##### 行为与约束

借用配置数据文件路径数组；前configuration_file_count个元素有效，文件按原扩展名解析，全部预载先于module，排列在根conf_files之后。

#### configuration_file_count

##### 名称

configuration_file_count

##### 类型

size_t

##### 必填

false

##### 默认值

0

##### 行为与约束

0..128；非零必须提供数组和非空有效路径。列表自身不放宽configuration_path=NULL的前提，仍须至少一个startup_module。

#### disable_signal_debug

##### 名称

disable_signal_debug

##### 类型

int

##### 必填

false

##### 默认值

0：开启

##### 行为与约束

非0关闭服务信号调试入口；保留宿主既有信号处置。不创建信号控制器。

#### debug_signal

##### 名称

debug_signal

##### 类型

int

##### 必填

false

##### 默认值

0：SIGUSR1

##### 行为与约束

0/SIGUSR1 或 SIGUSR2（平台 signal.h 常量）。仅在入口开启时登记；不支持其它信号。登记时保存 owner 线程此信号的屏蔽位并解除屏蔽，关闭时恢复；其它信号位不受影响。

#### options.cache_directory

##### 名称

options.cache_directory

##### 类型

const char*|NULL

##### 行为与约束

借用到runtime_run返回；覆盖cache.directory/WS_CACHE_DIR，NULL沿默认；相对cwd。

##### 必填

false

### 返回值



### 失败方式

#### INVALID_STARTUP_MODULES / SYSTEM_MODULE_UNKNOWN

##### 错误码/代码

INVALID_STARTUP_MODULES / SYSTEM_MODULE_UNKNOWN

##### 行为与约束

数量超过128、非零count缺少数组、存在NULL元素或未知名称；保护边界中报告，run_options返回1。

#### INVALID_CONFIG / CONF_*

##### 错误码/代码

INVALID_CONFIG / CONF_*

##### 行为与约束

无效预载数组/路径，或读取、解析、全局缓存接受失败，保护边界中报告，run_options返回1。

### 限制与注意

- 同一进程最多一个信号调试 Runtime 所有者，已有非默认信号处置拒绝启动 DEBUG_SIGNAL_IN_USE；嵌入多个 Runtime 可显式关闭该功能或管理唯一所有者。宿主在登记之后显式替换处置时，退出不覆盖该新处置。

### 具体示例

#### 统一预载日志配置段

##### 标题

统一预载日志配置段

##### 适用语言/范围

c

##### 错误码/代码

```c
const char *files[]={"settings.yaml"};
WsRuntimeOptions options={.configuration_files=files,.configuration_file_count=1};
return ws_runtime_run_options("runtime.ws",0,&options);
```

### 实现来源

src/runtime.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/runtime.h`；SHA-256 `090d1b9ff77cbb790f737d37a83cc1fd2dbd61560d79eacb994f01709799a86b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## ws_fault_install

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `fault-install`。

### 名称

ws_fault_install

### 完整签名

int ws_fault_install(char *error, size_t capacity)

### 分类

内部 C 接口

### 用途

为 CLI 安装原生致命信号的最小诊断和终止路径。

### 行为与约束

- 在创建应用线程前由CLI调用，当前单worker使用128KiB备用信号栈。对SIGSEGV/SIGABRT/SIGBUS/SIGILL/SIGFPE仅接管默认handler，保留ASan或宿主已安装handler。成功后重复调用幂等。
- handler只使用异步信号安全操作和栈缓冲；以非阻塞write尽力向stderr写WS_FATAL、signal、pid与可用地址，然后恢复默认处理并重新发送原信号；fallback为_exit(128+signal)。原生内存破坏不尝试恢复，外部supervisor负责重启。

### 参数

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

失败时写错误文本的宿主缓冲区。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

缓冲长度，0不写。

### 返回值

#### ok

##### 名称

ok

##### 类型

int

##### 行为与约束

1安装成功；0平台调用失败，错误见error。

### 失败方式

#### FAULT_HANDLER_SETUP

##### 错误码/代码

FAULT_HANDLER_SETUP

##### 行为与约束

sigaltstack/sigaction安装失败；CLI不启动应用。

### 限制与注意



### 具体示例

#### 使用示例

##### 标题

使用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
if (!ws_fault_install(error,sizeof error)) return 2;
```

### 实现来源

src/diagnostics/fault.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/diagnostics/fault.h`；SHA-256 `e9df79114a7f69a7eb9408448d623e92fb4f8a3f7b8c574ce9f6bf6131605a5d`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime_controls)。


---

## ws_fault_lua_panic

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `fault-lua-panic`。

### 名称

ws_fault_lua_panic

### 完整签名

int ws_fault_lua_panic(lua_State *L)

### 分类

内部 C 接口

### 用途

在未受保护的 Lua panic 上保留诊断并终止。

### 行为与约束

- 作为lua_atpanic回调使用。栈顶已有错误是string时直接读取，否则记录non-string Lua panic；不调用__tostring。写WS_LUA_PANIC后abort，不从失去保护的Lua状态恢复。正常业务/初始化OOM应由外部保护帧捕获。

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

触发panic、栈顶已有错误值的Lua状态。

### 返回值

#### return

##### 名称

return

##### 类型

int

##### 行为与约束

正常不返回，终止进程。

### 失败方式



### 限制与注意



### 具体示例

#### 使用示例

##### 标题

使用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
lua_atpanic(L,ws_fault_lua_panic);
```

### 实现来源

src/diagnostics/fault.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/diagnostics/fault.h`；SHA-256 `e9df79114a7f69a7eb9408448d623e92fb4f8a3f7b8c574ce9f6bf6131605a5d`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime_controls)。


---

## ws_runtime_run_options

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `native-runtime-run-options`。

### 名称

ws_runtime_run_options

### 完整签名

int ws_runtime_run_options(const char *configuration_path, unsigned long long max_steps, const WsRuntimeOptions *options)

### 分类

内部 C 接口

### 用途

用显式选项运行完整服务环境并回收本次资源。

### 行为与约束

- 与 ws_runtime_run 使用相同核心；启动配置、VM初始化、任务resume及显式协程close位于可恢复错误边界。配置分配与luaL_openlibs也在首个保护帧内。错误报告使用有界C缓冲，避免分配Lua traceback或调用业务__tostring。
- 任务错误保留 module、incarnation、task 与可用源码帧；RPC处理器错误由调用方pcall处理，不自动使整个进程失败。__gc错误和新增__close错误进入运行错误报告。单例auto_restart行为保持原规则。
- 此函数不安装进程级信号处理器；CLI main先调用ws_fault_install。原生致命错误不在原进程继续运行。调试/profiler控制VM分别有自己的有界分配器。
- options可请求内置系统module启动；configuration_path为NULL时只启动这些系统module，不读取用户配置。未指定系统module时仍要求有效配置路径。

### 参数

#### configuration_path

##### 名称

configuration_path

##### 类型

const char *

##### 必填

false

##### 行为与约束

受信运行配置.ws或兼容.lua路径，调用期间借用；有有效startup_modules请求时可为NULL以独立启动系统module。配置profile不等价于严格业务编译。

##### 默认值

NULL仅在startup_module_count>0时允许

#### max_steps

##### 名称

max_steps

##### 类型

unsigned long long

##### 必填

true

##### 行为与约束

整个Runtime的最大调度轮次（含空闲等待轮次）；0表示不限制，正数启用上限。CLI默认不限制，任务和等待资源耗尽时仍正常退出；不能限制单次Lua/C长调用。

#### options

##### 名称

options

##### 类型

const WsRuntimeOptions *

##### 必填

false

##### 行为与约束

可选选项，NULL等价全零。

##### 默认值

NULL

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

int

##### 行为与约束

0成功；1可恢复运行错误；2诊断连接/监听启动错误。所有本次VM和运行时资源已释放。

### 失败方式

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

保护边界内的分配失败作为普通运行错误返回。

#### DAP_ACTIVE

##### 错误码/代码

DAP_ACTIVE

##### 行为与约束

调试连接期间拒绝在线profiler采集请求。

#### CONFIG_REQUIRED

##### 错误码/代码

CONFIG_REQUIRED

##### 行为与约束

configuration_path为NULL且未请求任何系统module。

#### SYSTEM_MODULE_NOT_BUILT / SYSTEM_MODULE_NAME_RESERVED

##### 错误码/代码

SYSTEM_MODULE_NOT_BUILT / SYSTEM_MODULE_NAME_RESERVED

##### 行为与约束

内置系统部署代缺失/无效，或配置试图定义保留名称。显式请求系统module启动失败会结束本次运行并非零返回。

### 限制与注意



### 具体示例

#### 使用示例

##### 标题

使用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
return ws_runtime_run_options("examples/demo/runtime.ws",0,NULL);
```

#### 独立启动内置管理终端

##### 标题

独立启动内置管理终端

##### 适用语言/范围

c

##### 错误码/代码

```c
const char *modules[]={"telnet_debug"};
WsRuntimeOptions options={.startup_modules=modules,.startup_module_count=1};
return ws_runtime_run_options(NULL,0,&options);
```

### 实现来源

src/runtime.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/runtime.h`；SHA-256 `090d1b9ff77cbb790f737d37a83cc1fd2dbd61560d79eacb994f01709799a86b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## ws_fault_write

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `fault-write`。

### 名称

ws_fault_write

### 完整签名

void ws_fault_write(const char *message, size_t length)

### 分类

内部 C 接口

### 用途

有界、不分配的普通紧急诊断写入。

### 行为与约束

- 最多写16384字节到stderr，逐线程临时屏蔽SIGPIPE，只消费本次EPIPE产生的新信号，再恢复原mask与errno。不调用Lua、stdio或malloc。这个普通错误writer可能等待阻塞stderr；致命信号handler另用非阻塞write。

### 参数

#### message

##### 名称

message

##### 类型

const char *

##### 必填

true

##### 行为与约束

借用字节；NULL不输出。

#### length

##### 名称

length

##### 类型

size_t

##### 必填

true

##### 行为与约束

待写字节数，上限16384。

### 返回值



### 失败方式



### 限制与注意



### 具体示例

#### 使用示例

##### 标题

使用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_fault_write("OUT_OF_MEMORY\n",14);
```

### 实现来源

src/diagnostics/fault.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/diagnostics/fault.h`；SHA-256 `e9df79114a7f69a7eb9408448d623e92fb4f8a3f7b8c574ce9f6bf6131605a5d`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime_controls)。


---

## ws_fault_lua_error

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `fault-lua-error`。

### 名称

ws_fault_lua_error

### 完整签名

void ws_fault_lua_error(lua_State *L, char *output, size_t capacity)

### 分类

内部 C 接口

### 用途

将已有 Lua 错误及最多24个可见栈帧复制到C缓冲。

### 行为与约束

- 调用时错误值已在栈顶，VM和可见帧尚有效。不分配Lua对象，不调用业务代码或__tostring；只读lua_getstack/getinfo(nSl)及已有string。栈帧可能已被上层pcall展开，只输出实际仍可见的帧。

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

栈顶已有错误的有效Lua状态。

#### output

##### 名称

output

##### 类型

char *

##### 必填

true

##### 行为与约束

调用方拥有的输出缓冲。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

缓冲字节数；正数时始终NUL终止，超限截断，0无操作。

### 返回值



### 失败方式



### 限制与注意



### 具体示例

#### 使用示例

##### 标题

使用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
char message[3072];
ws_fault_lua_error(co,message,sizeof message);
```

### 实现来源

src/diagnostics/fault.h

### 适用语言/范围

C

### 实现状态

internal

### 源码溯源

- `src/diagnostics/fault.h`；SHA-256 `e9df79114a7f69a7eb9408448d623e92fb4f8a3f7b8c574ce9f6bf6131605a5d`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime_controls)。


