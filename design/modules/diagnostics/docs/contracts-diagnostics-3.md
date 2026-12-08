# Profiler、monitor 与离线报告：内部C接口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_profiler_memory_required` — 返回固定collector分配预算。（internal）
- `WsProfileSource` — 将原始Lua source tag映射到规范化源码路径。（internal）
- `ws_profiler_hook_mask` — 返回组合hook需要的事件mask。（internal）
- `ws_profiler_destroy` — 释放采集器固定缓冲。（internal）
- `WsProfiler` — 有界采集器句柄。（internal）
- `ws_profiler_resume` — 开始协程实际运行片段。（internal）
- `ws_profiler_suspend` — 结束运行片段，记录yield或终止。（internal）
- `ws_profiler_create` — 固定预分配采集器。（internal）
- `ws_profiler_register_coroutine` — 登记协程身份与来源。（internal）
- `ws_profiler_hook` — 组合hook的collector观察入口。（internal）
- `ws_profiler_unregister_coroutine / ws_profiler_unregister_vm` — 退役C侧协程/VM记账。（internal）
- `ws_profiler_hook_count` — 返回COUNT事件的指令间隔。（internal）
- `ws_report_write` — 写显式要求的离线报告。（internal）
- `WsMonitor` — 单owner线程的本地诊断控制器。（internal）
- `WsMonitorFinish` — 停止/卸载后输出profile的回调。（internal）
- `ws_runtime_run_monitored` — 运行正常业务执行器并显式启用本地诊断。（internal）
- `ws_monitor_main` — 执行ws monitor客户端子命令。（internal）
- `ws_monitor_poll` — 在scheduler/指令安全点非阻塞处理在线请求。（internal）
- `ws_monitor_destroy` — 释放控制器和自身socket路径。（internal）
- `WsMonitorStart` — owner安全点启动collector的回调。（internal）
- `ws_profiler_event` — 记录有界runtime瞬时事件。（internal）
- `ws_profiler_push_result` — 输出有界纯数据profile与标准导出。（internal）

---

## ws_profiler_memory_required

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-memory`。

### 名称

ws_profiler_memory_required

### 完整签名

size_t ws_profiler_memory_required(void)

### 分类

内部C接口

### 用途

返回固定collector分配预算。

### 行为与约束

- 返回sizeof(WsProfiler)，包括预分配事件/符号/协程缓冲；不分配内存，不包含输出Lua table和报告生成内存。

### 参数



### 返回值

#### bytes

##### 名称

bytes

##### 类型

size_t

##### 行为与约束

创建前资源guard使用的字节数。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
if (ws_profiler_memory_required() > limit) return PROFILE_MEMORY_LIMIT;
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## WsProfileSource

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profile-source`。

### 名称

WsProfileSource

### 完整签名

const char *(*WsProfileSource)(void *context, const char *source_tag, int *line, int *last_line)

### 分类

内部C接口

### 用途

将原始Lua source tag映射到规范化源码路径。

### 行为与约束

- 回调返回借用字符串，必须不执行Lua、不分配、不抛错、不留存输入指针；由loader只读元数据提供。
- line/last_line 是输入生成行、输出原始WS定义范围的可写指针，未知映射写0；Runtime resolver 读取所属VM封存的wsmap，不读取当前磁盘。

### 参数

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

调用者保持存活的resolver上下文。

#### source_tag

##### 名称

source_tag

##### 类型

const char *

##### 必填

true

##### 行为与约束

当前Lua debug source标记，借用。

#### line

##### 名称

line

##### 类型

int *

##### 必填

true

##### 行为与约束

非NULL行号输入/输出指针；原地写入封存来源的行号，未知为0。

#### last_line

##### 名称

last_line

##### 类型

int *

##### 必填

true

##### 行为与约束

非NULL行号输入/输出指针；原地写入封存来源的行号，未知为0。

### 返回值

#### path

##### 名称

path

##### 类型

const char * | NULL

##### 行为与约束

规范化路径，或未知NULL。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* owner-thread internal use: WsProfileSource */
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_hook_mask

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-mask`。

### 名称

ws_profiler_hook_mask

### 完整签名

int ws_profiler_hook_mask(const WsProfiler *profiler)

### 分类

内部C接口

### 用途

返回组合hook需要的事件mask。

### 行为与约束

- runtime或NULL为0；lua-samples为COUNT；calls为CALL|RET|COUNT。runtime控制hook另可组合COUNT安全点。

### 参数

#### profiler

##### 名称

profiler

##### 类型

const WsProfiler * | NULL

##### 必填

true

##### 行为与约束

当前collector。

### 返回值

#### mask

##### 名称

mask

##### 类型

int

##### 行为与约束

传给lua_sethook/multiplexer的事件集合。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
int mask=ws_profiler_hook_mask(p);
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_destroy

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-destroy`。

### 名称

ws_profiler_destroy

### 完整签名

void ws_profiler_destroy(WsProfiler *profiler)

### 分类

内部C接口

### 用途

释放采集器固定缓冲。

### 行为与约束

- 调用者先确保没有线程执行其hook，并正确恢复/卸载关联hook和状态；NULL为空操作。不得在当前collector hook仍执行时销毁。

### 参数

#### profiler

##### 名称

profiler

##### 类型

WsProfiler * | NULL

##### 必填

true

##### 行为与约束

独占采集器。

### 返回值



### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_profiler_destroy(p);
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## WsProfiler

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-type`。

### 名称

WsProfiler

### 完整签名

typedef struct WsProfiler WsProfiler

### 分类

内部C接口

### 用途

有界采集器句柄。

### 行为与约束

- C分配对象，不强持业务Lua闭包。一个worker线程上的collector通过register/resume/suspend和hook观察Lua。关闭时先停止/卸载观察，再destroy。

### 参数



### 返回值

#### handle

##### 名称

handle

##### 类型

opaque pointer

##### 行为与约束

由create返回，destroy释放。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* owner-thread internal use: WsProfiler */
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_resume

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-resume`。

### 名称

ws_profiler_resume

### 完整签名

void ws_profiler_resume(WsProfiler *profiler, lua_State *coroutine)

### 分类

内部C接口

### 用途

开始协程实际运行片段。

### 行为与约束

- 支持嵌套resume：暂停父coroutine的CPU/run记账，子执行仍属于task总片段，避免重复相加。必须与suspend配对。

### 参数

#### profiler

##### 名称

profiler

##### 类型

WsProfiler *

##### 必填

true

##### 行为与约束

当前采集器。

#### coroutine

##### 名称

coroutine

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前owner线程将执行的协程。

### 返回值



### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_profiler_resume(p, co);
int status=lua_resume(co,NULL,0,&nresults);
ws_profiler_suspend(p,co,status);
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_suspend

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-suspend`。

### 名称

ws_profiler_suspend

### 完整签名

void ws_profiler_suspend(WsProfiler *profiler, lua_State *coroutine, int status)

### 分类

内部C接口

### 用途

结束运行片段，记录yield或终止。

### 行为与约束

- LUA_YIELD保留逻辑activation；完成/错误结算或标记不完整。恢复嵌套父协程记账。

### 参数

#### profiler

##### 名称

profiler

##### 类型

WsProfiler *

##### 必填

true

##### 行为与约束

当前采集器。

#### coroutine

##### 名称

coroutine

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

刚停止的协程。

#### status

##### 名称

status

##### 类型

int

##### 必填

true

##### 行为与约束

lua_resume返回状态。

### 返回值



### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_profiler_suspend(p, co, status);
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_create

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-create`。

### 名称

ws_profiler_create

### 完整签名

WsProfiler *ws_profiler_create(const char *mode, const char *filter)

### 分类

内部C接口

### 用途

固定预分配采集器。

### 行为与约束

- 模式runtime/lua-samples/calls；filter小于768字节。分配失败、未知模式或过滤器过长返回NULL；collector开始记录单调epoch。
- 额外的lua-samples-calls仅用于Web组合采集，同时启用CALL/RET/COUNT。CLI仍只接受原有runtime/lua-samples/calls；组合模式的sample单位不变，函数CPU/调用统计通过独立字段表达。

### 参数

#### mode

##### 名称

mode

##### 类型

const char *

##### 必填

true

##### 行为与约束

有效模式。

#### filter

##### 名称

filter

##### 类型

const char * | NULL

##### 必填

false

##### 行为与约束

规范化路径:定义行glob。

##### 默认值

无过滤

### 返回值

#### collector

##### 名称

collector

##### 类型

WsProfiler * | NULL

##### 行为与约束

调用者独占、最终必须destroy。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsProfiler *p = ws_profiler_create("lua-samples", NULL);
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_register_coroutine

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-register`。

### 名称

ws_profiler_register_coroutine

### 完整签名

void ws_profiler_register_coroutine(WsProfiler *, lua_State *co, lua_State *main_vm, const char *module, uint64_t incarnation, uint64_t task_id, WsProfileSource resolver, void *context)

### 分类

内部C接口

### 用途

登记协程身份与来源。

### 行为与约束

- 在首次resume前调用；main_vm用于VM关闭时批量退役。不会建立Lua强引用。直接collector模式会装hook；有组合hook的runtime应随后安装multiplexer。超过固定容量明确标partial/unknown。

### 参数

#### profiler

##### 名称

profiler

##### 类型

WsProfiler *

##### 必填

true

##### 行为与约束

当前owner采集器。

#### co/main_vm

##### 名称

co/main_vm

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

借用协程与主VM指针。

#### module

##### 名称

module

##### 类型

const char *

##### 必填

true

##### 行为与约束

精确实例名，内部有界复制。

#### incarnation/task_id

##### 名称

incarnation/task_id

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

实例世代和managed TaskID；普通协程不伪造TaskID。

#### resolver/context

##### 名称

resolver/context

##### 类型

WsProfileSource / void *

##### 必填

false

##### 行为与约束

借用来源解析器及上下文。

##### 默认值

NULL

### 返回值



### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_profiler_register_coroutine(p, co, vm, "room#1", incarnation, task_id, source, module);
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_hook

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-hook`。

### 名称

ws_profiler_hook

### 完整签名

void ws_profiler_hook(WsProfiler *profiler, lua_State *coroutine, lua_Debug *event)

### 分类

内部C接口

### 用途

组合hook的collector观察入口。

### 行为与约束

- 仅在Lua owner线程以匹配的mask/count调用；NULL collector无操作。不可在信号处理函数或其他线程读取Lua栈。

### 参数

#### profiler

##### 名称

profiler

##### 类型

WsProfiler * | NULL

##### 必填

true

##### 行为与约束

当前collector。

#### coroutine

##### 名称

coroutine

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前执行协程。

#### event

##### 名称

event

##### 类型

lua_Debug *

##### 必填

true

##### 行为与约束

Lua提供的当前hook事件，借用。

### 返回值



### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
static void hook(lua_State *L,lua_Debug *ar) { ws_profiler_hook(current,L,ar); }
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_unregister_coroutine / ws_profiler_unregister_vm

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-unregister`。

### 名称

ws_profiler_unregister_coroutine / ws_profiler_unregister_vm

### 完整签名

void ws_profiler_unregister_coroutine(WsProfiler *, lua_State *co); void ws_profiler_unregister_vm(WsProfiler *, lua_State *main_vm)

### 分类

内部C接口

### 用途

退役C侧协程/VM记账。

### 行为与约束

- 不读取已经关闭的Lua state，可在lua_close后调用。不得对当前正在运行的协程退役；释放VM前仍需完成hook/执行边界管理。

### 参数

#### profiler

##### 名称

profiler

##### 类型

WsProfiler *

##### 必填

true

##### 行为与约束

当前collector。

#### co/main_vm

##### 名称

co/main_vm

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

要退役的协程或VM身份，借用地址。

### 返回值



### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
lua_close(vm);
ws_profiler_unregister_vm(p,vm);
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### aliases

- ws_profiler_unregister_coroutine
- ws_profiler_unregister_vm

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_hook_count

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-count`。

### 名称

ws_profiler_hook_count

### 完整签名

int ws_profiler_hook_count(const WsProfiler *profiler)

### 分类

内部C接口

### 用途

返回COUNT事件的指令间隔。

### 行为与约束

- 有hook时10000，否则0。是Lua指令数，不是微秒或CPU采样频率。

### 参数

#### profiler

##### 名称

profiler

##### 类型

const WsProfiler * | NULL

##### 必填

true

##### 行为与约束

当前collector。

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

COUNT间隔或0。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
int count=ws_profiler_hook_count(p);
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_report_write

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-report-write`。

### 名称

ws_report_write

### 完整签名

int ws_report_write(lua_State *L, int summary, const char *directory)

### 分类

内部C接口

### 用途

写显式要求的离线报告。

### 行为与约束

- summary是含results数组的plain table，各result可有profile。写index.html、summary.json及按需导出，不执行报告中的用户字符串。默认无调用即无报告。

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

调用线程拥有的data state。

#### summary

##### 名称

summary

##### 类型

int

##### 必填

true

##### 行为与约束

summary table的栈索引。

#### directory

##### 名称

directory

##### 类型

const char *

##### 必填

true

##### 行为与约束

显式输出目录，调用期间借用。

### 返回值

#### ok

##### 名称

ok

##### 类型

int

##### 行为与约束

成功1；目录/序列化/写文件失败0，可能已有部分文件。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
if (!ws_report_write(L,summary,"build/test-report")) return 2;
```

### 实现状态

internal

### 实现来源

src/diagnostics/report.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/report.h`；SHA-256 `146afa170ddd36c865d0efc66ba9f09ffa06aff7065220bbaec5e4eb6adb252b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## WsMonitor

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-monitor-type`。

### 名称

WsMonitor

### 完整签名

typedef struct WsMonitor WsMonitor

### 分类

内部C接口

### 用途

单owner线程的本地诊断控制器。

### 行为与约束

- 管理0600 Unix监听socket、最多 8 个有界客户端和 1 个 collector、有界协议和资源guard；业务runtime拥有，destroy时回收自身socket和buffer，不覆盖外部已有路径。

### 参数



### 返回值

#### handle

##### 名称

handle

##### 类型

opaque pointer

##### 行为与约束

由create返回，destroy释放。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* owner-thread internal use: WsMonitor */
```

### 实现状态

internal

### 实现来源

src/diagnostics/monitor.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/monitor.h`；SHA-256 `0081db0376b30c3c367972276df9e662b4293a89f669ba71dc33c0b8e31eba07`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## WsMonitorFinish

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-monitor-finish-callback`。

### 名称

WsMonitorFinish

### 完整签名

int (*WsMonitorFinish)(void *context,lua_State *output,const char *stop_reason)

### 分类

内部C接口

### 用途

停止/卸载后输出profile的回调。

### 行为与约束

- 必须先从runtime分离collector并恢复控制hook，再构建结果；即使输出Lua分配失败也要释放collector。成功压入plain {profile=...}并返回1。

### 参数

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

借用runtime上下文。

#### output

##### 名称

output

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

有界monitor输出state。

#### stop_reason

##### 名称

stop_reason

##### 类型

const char *

##### 必填

true

##### 行为与约束

会话终止原因。

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

成功1个table；Lua错误由控制器保护。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* owner-thread internal use: WsMonitorFinish */
```

### 实现状态

internal

### 实现来源

src/diagnostics/monitor.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/monitor.h`；SHA-256 `0081db0376b30c3c367972276df9e662b4293a89f669ba71dc33c0b8e31eba07`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_runtime_run_monitored

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-runtime-monitored`。

### 名称

ws_runtime_run_monitored

### 完整签名

int ws_runtime_run_monitored(const char *configuration_path,unsigned long long max_steps,const char *socket_path)

### 分类

内部C接口

### 用途

运行正常业务执行器并显式启用本地诊断。

### 行为与约束

- 与ws_runtime_run共用生产核心，不编译测试状态。socket_path非NULL时创建控制入口、登记coroutine并安装COUNT控制安全点；NULL为普通生产路径。

### 参数

#### configuration_path

##### 名称

configuration_path

##### 类型

const char *

##### 必填

true

##### 行为与约束

受信任业务配置。

#### max_steps

##### 名称

max_steps

##### 类型

unsigned long long

##### 必填

true

##### 行为与约束

整个Runtime的最大调度轮次（含空闲等待轮次）；0表示不限制，正数启用上限。任务和等待资源耗尽时仍正常退出，不抢占Lua/C长调用。

#### socket_path

##### 名称

socket_path

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

显式本地控制路径，NULL不创建监听。

### 返回值

#### status

##### 名称

status

##### 类型

int

##### 行为与约束

0成功、非0业务/配置/控制初始化失败。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
return ws_runtime_run_monitored("runtime.lua",1000000,"/tmp/ws-app.sock");
```

### 实现状态

internal

### 实现来源

src/runtime.h

### 适用语言/范围

C

### 源码溯源

- `src/runtime.h`；SHA-256 `090d1b9ff77cbb790f737d37a83cc1fd2dbd61560d79eacb994f01709799a86b`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## ws_monitor_main

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-monitor-main`。

### 名称

ws_monitor_main

### 完整签名

int ws_monitor_main(int argc,char **argv)

### 分类

内部C接口

### 用途

执行ws monitor客户端子命令。

### 行为与约束

- argv不含ws monitor；解析选项、发有界请求、等待响应，只有显式report-dir才生成离线报告。

### 参数

#### argc/argv

##### 名称

argc/argv

##### 类型

int / char **

##### 必填

true

##### 行为与约束

剩余命令参数，借用。

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

int

##### 行为与约束

见ws monitor的0/2/3。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
return ws_monitor_main(argc-2,argv+2);
```

### 实现状态

internal

### 实现来源

src/diagnostics/monitor.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/monitor.h`；SHA-256 `0081db0376b30c3c367972276df9e662b4293a89f669ba71dc33c0b8e31eba07`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_monitor_poll

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-monitor-poll`。

### 名称

ws_monitor_poll

### 完整签名

void ws_monitor_poll(WsMonitor *,void *context,WsMonitorStart start,WsMonitorFinish finish)

### 分类

内部C接口

### 用途

在scheduler/指令安全点非阻塞处理在线请求。

### 行为与约束

- 使用最多 8 个有界客户端状态机处理性能采集请求、采集前/中资源 guard、deadline 和结果发送；同时最多一个 collector，第二个采集拒绝 ADMIN_BUSY。只接受性能采集协议；带 action 的旧日志控制请求返回 INVALID_REQUEST / INVALID_ADMIN_ACTION。客户端断开结束自身采集；仅 owner 线程调用，不 yield。

### 参数

#### monitor

##### 名称

monitor

##### 类型

WsMonitor *

##### 必填

true

##### 行为与约束

存活控制器。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

借用runtime。

#### start/finish

##### 名称

start/finish

##### 类型

callbacks

##### 必填

true

##### 行为与约束

在owner线程启动、卸载并输出collector。

### 返回值



### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_monitor_poll(m,rt,start_profile,finish_profile);
```

### 实现状态

internal

### 实现来源

src/diagnostics/monitor.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/monitor.h`；SHA-256 `0081db0376b30c3c367972276df9e662b4293a89f669ba71dc33c0b8e31eba07`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_monitor_destroy

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-monitor-destroy`。

### 名称

ws_monitor_destroy

### 完整签名

void ws_monitor_destroy(WsMonitor *monitor)

### 分类

内部C接口

### 用途

释放控制器和自身socket路径。

### 行为与约束

- 调用者先停止活跃采集、卸载collector；destroy关闭client/listener并清理monitor拥有的内存/state和自身socket。

### 参数

#### monitor

##### 名称

monitor

##### 类型

WsMonitor * | NULL

##### 必填

true

##### 行为与约束

当前线程独占句柄。

### 返回值



### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_monitor_destroy(m);
```

### 实现状态

internal

### 实现来源

src/diagnostics/monitor.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/monitor.h`；SHA-256 `0081db0376b30c3c367972276df9e662b4293a89f669ba71dc33c0b8e31eba07`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## WsMonitorStart

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-monitor-start-callback`。

### 名称

WsMonitorStart

### 完整签名

int (*WsMonitorStart)(void *context,const char *mode,const char *filter,char *error,size_t capacity)

### 分类

内部C接口

### 用途

owner安全点启动collector的回调。

### 行为与约束

- 控制器完成请求和资源guard后调用；创建collector、登记现存coroutine并装组合hook，不执行用户Lua回调。

### 参数

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

借用runtime上下文。

#### mode/filter

##### 名称

mode/filter

##### 类型

const char *

##### 必填

true

##### 行为与约束

已验证采集参数。

#### error/capacity

##### 名称

error/capacity

##### 类型

char * / size_t

##### 必填

true

##### 行为与约束

失败诊断输出缓冲。

### 返回值

#### ok

##### 名称

ok

##### 类型

int

##### 行为与约束

成功非0，失败0并写错误。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
/* owner-thread internal use: WsMonitorStart */
```

### 实现状态

internal

### 实现来源

src/diagnostics/monitor.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/monitor.h`；SHA-256 `0081db0376b30c3c367972276df9e662b4293a89f669ba71dc33c0b8e31eba07`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_event

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-event`。

### 名称

ws_profiler_event

### 完整签名

void ws_profiler_event(WsProfiler *, const char *name, const char *module, uint64_t task_id, uint64_t call_id)

### 分类

内部C接口

### 用途

记录有界runtime瞬时事件。

### 行为与约束

- 复制名称与module，不保留传入字符串。容量达到上限计dropped/partial，不无限扩容。

### 参数

#### profiler

##### 名称

profiler

##### 类型

WsProfiler *

##### 必填

true

##### 行为与约束

当前collector。

#### name/module

##### 名称

name/module

##### 类型

const char *

##### 必填

true

##### 行为与约束

事件名与精确实例名，内部有界复制。

#### task_id/call_id

##### 名称

task_id/call_id

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

关联task/call，未知可0。

### 返回值



### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_profiler_event(p,"rpc-send","room#1",task_id,call_id);
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws_profiler_push_result

实现状态：**internal**；契约来源：`docs/api/data/diagnostics.json`，条目 `c-profiler-output`。

### 名称

ws_profiler_push_result

### 完整签名

void ws_profiler_push_result(WsProfiler *profiler, lua_State *output)

### 分类

内部C接口

### 用途

输出有界纯数据profile与标准导出。

### 行为与约束

- 在output压入一个table，NULL collector压nil。输出可能分配/抛错，必须有保护边界；包含固定导出上限和截断标识，不保证全部原始事件导出。

### 参数

#### profiler

##### 名称

profiler

##### 类型

WsProfiler * | NULL

##### 必填

true

##### 行为与约束

存活collector，输出期间借用。

#### output

##### 名称

output

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前线程独占的输出state。

### 返回值

#### stack

##### 名称

stack

##### 类型

one value

##### 行为与约束

profile table或nil。

### 失败方式

#### allocation / Lua error

##### 错误码/代码

allocation / Lua error

##### 行为与约束

创建/输出可能失败；调用Lua API的路径必须由owner线程在保护边界执行。

### 限制与注意

- 内部接口，不承诺稳定外部HostABI。collector及Lua state均不可跨线程并发操作。

### 具体示例

#### 内部使用

##### 标题

内部使用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_profiler_push_result(p,L);
```

### 实现状态

internal

### 实现来源

src/diagnostics/profiler.h

### 适用语言/范围

C

### 源码溯源

- `src/diagnostics/profiler.h`；SHA-256 `368e1d9f573ab089c108b0dca403c4ff80b2047f6f2aa714432ef24d10d69de9`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


