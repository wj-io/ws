# WS/Lua 调试与 DAP：C 内部调试

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_debugger_connected` — 连接仍有效，NULL返回false。（internal）
- `ws_debugger_destroy` — 关闭连接并释放全部调试资源。（internal）
- `WsDebugger` — 持有单进程调试连接和受限控制 state。（internal）
- `WsDebuggerRequest` — 在受保护控制state中构造只读DAP响应体。（internal）
- `ws_debugger_stopped` — 当前有效连接暂停全部业务，NULL返回false。（internal）
- `ws_debugger_waiting` — 连接有效且尚待configurationDone，NULL返回false。（internal）
- `ws_debugger_poll` — owner线程非阻塞处理最多32个DAP请求。（internal）
- `ws_debugger_step_thread` — 最新continue/步进threadId；NULL返回0，脱离后旧值无执行意义。（internal）
- `ws_debugger_connect` — 连接IDE并发送有界握手。（internal）
- `ws_debugger_pause_requested` — 已configurationDone且收到了pause请求，NULL返回false。（internal）
- `ws_debugger_step` — 当前步进模式：0 continue、1 next、2 stepIn、3 stepOut；关闭返回0。（internal）
- `ws_debugger_stop` — 发送当前WS全部线程已停止的事件。（internal）
- `ws_debugger_hook_mask` — 连接有效时LUA_MASKLINE|LUA_MASKCOUNT，否则0。（internal）
- `ws_debugger_hook_count` — 连接有效时10000条Lua指令，否则0。（internal）
- `ws_loader_source_content` — 读取当前VM不可变捕获版本的原始Lua文本。（internal）
- `ws_debugger_extension` — 延迟创建一块有界owner线程扩展存储。（internal）
- `ws_debugger_exited` — 正常退出前尽力发送exited与terminated事件。（internal）

---

## ws_debugger_connected

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-ws-debugger-connected`。

### 名称

ws_debugger_connected

### 完整签名

bool ws_debugger_connected(const WsDebugger *debugger)

### 分类

C 内部调试

### 用途

连接仍有效，NULL返回false。

### 行为与约束

- 连接仍有效，NULL返回false。 不分配、不访问业务VM，不yield。

### 参数

#### debugger

##### 名称

debugger

##### 类型

const WsDebugger * | NULL

##### 必填

true

##### 行为与约束

借用调试器；NULL返回关闭/0状态。

### 返回值

#### value

##### 名称

value

##### 类型

bool

##### 行为与约束

连接仍有效，NULL返回false。

### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
bool value = ws_debugger_connected(d);
(void)value;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_destroy

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-debugger-destroy`。

### 名称

ws_debugger_destroy

### 完整签名

void ws_debugger_destroy(WsDebugger *debugger)

### 分类

C 内部调试

### 用途

关闭连接并释放全部调试资源。

### 行为与约束

- 允许NULL；关闭socket和控制state，释放extension及native收发缓冲。不释放业务VM；宿主必须先退出暂停循环和停止使用所有借用指针。

### 参数

#### debugger

##### 名称

debugger

##### 类型

WsDebugger *

##### 必填

true

##### 行为与约束

connect 创建的独占调试连接；允许 NULL 的查询返回关闭状态，其他参数按各接口说明。

### 返回值



### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_debugger_destroy(d); d = NULL;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## WsDebugger

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-debugger-types`。

### 名称

WsDebugger

### 完整签名

typedef struct WsDebugger WsDebugger;

### 分类

C 内部调试

### 用途

持有单进程调试连接和受限控制 state。

### 行为与约束

- 对象独占一个已连接Unix socket、独立JSON控制Lua state、固定有界收发缓冲与一块运行时扩展内存。业务VM不归其所有，不会关闭业务Lua state。

### 参数



### 返回值

#### WsDebugger *

##### 名称

WsDebugger *

##### 类型

opaque handle

##### 行为与约束

connect分配，destroy释放，不能复制所有权。

### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
WsDebugger *debugger = NULL;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## WsDebuggerRequest

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-debugger-request`。

### 名称

WsDebuggerRequest

### 完整签名

typedef int (*WsDebuggerRequest)(void *context, lua_State *L, const char *command, int args);

### 分类

C 内部调试

### 用途

在受保护控制state中构造只读DAP响应体。

### 行为与约束

- 回调仅在ws_debugger_poll的保护调用中执行；args是控制state中绝对table索引。成功推入一个可JSON序列化plain table并返回1；失败只能向控制state抛Lua错误，不能执行业务Lua或metamethod。

### 参数

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

poll原样传入的借用上下文。

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

调试器独立控制state，不是业务VM；仅本次回调有效。

#### command

##### 名称

command

##### 类型

const char *

##### 必填

true

##### 行为与约束

本次请求的命令，借用到回调返回。

#### args

##### 名称

args

##### 类型

int

##### 必填

true

##### 行为与约束

绝对参数table索引。

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

成功1，且栈顶是JSON body。

### 失败方式

#### 控制Lua错误

##### 错误码/代码

控制Lua错误

##### 行为与约束

转换为success:false响应；控制OOM/非法包导致脱离并恢复业务。

### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
static int inspect(void *ctx, lua_State *L, const char *command, int args) {
    (void)ctx; (void)command; (void)args; lua_newtable(L); return 1;
}
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_stopped

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-ws-debugger-stopped`。

### 名称

ws_debugger_stopped

### 完整签名

bool ws_debugger_stopped(const WsDebugger *debugger)

### 分类

C 内部调试

### 用途

当前有效连接暂停全部业务，NULL返回false。

### 行为与约束

- 当前有效连接暂停全部业务，NULL返回false。 不分配、不访问业务VM，不yield。

### 参数

#### debugger

##### 名称

debugger

##### 类型

const WsDebugger * | NULL

##### 必填

true

##### 行为与约束

借用调试器；NULL返回关闭/0状态。

### 返回值

#### value

##### 名称

value

##### 类型

bool

##### 行为与约束

当前有效连接暂停全部业务，NULL返回false。

### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
bool value = ws_debugger_stopped(d);
(void)value;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_waiting

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-ws-debugger-waiting`。

### 名称

ws_debugger_waiting

### 完整签名

bool ws_debugger_waiting(const WsDebugger *debugger)

### 分类

C 内部调试

### 用途

连接有效且尚待configurationDone，NULL返回false。

### 行为与约束

- 连接有效且尚待configurationDone，NULL返回false。 不分配、不访问业务VM，不yield。

### 参数

#### debugger

##### 名称

debugger

##### 类型

const WsDebugger * | NULL

##### 必填

true

##### 行为与约束

借用调试器；NULL返回关闭/0状态。

### 返回值

#### value

##### 名称

value

##### 类型

bool

##### 行为与约束

连接有效且尚待configurationDone，NULL返回false。

### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
bool value = ws_debugger_waiting(d);
(void)value;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_poll

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-debugger-poll`。

### 名称

ws_debugger_poll

### 完整签名

void ws_debugger_poll(WsDebugger *debugger, void *context, WsDebuggerRequest request)

### 分类

C 内部调试

### 用途

owner线程非阻塞处理最多32个DAP请求。

### 行为与约束

- flush有界响应队列，接收/校验Content-Length请求，保护执行控制分派与回调，支持碎片及连续包。连接丢失、解析错误、超限或5秒不完整包/输出阻塞会脱离。
- initialize返回capabilities；attach响应后发送initialized事件；configurationDone解除wait。continue/next/stepIn/stepOut要求stop且有效threadId，disconnect恢复业务并发送响应后关闭；普通错误只返回success:false。

### 参数

#### debugger

##### 名称

debugger

##### 类型

WsDebugger *

##### 必填

true

##### 行为与约束

connect 创建的独占调试连接；允许 NULL 的查询返回关闭状态，其他参数按各接口说明。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

回调借用上下文，poll期间有效。

#### request

##### 名称

request

##### 类型

WsDebuggerRequest

##### 必填

true

##### 行为与约束

非NULL，处理运行时检查与断点；不保存此指针。

### 返回值



### 失败方式

#### INVALID_DAP_* / JSON_* / DAP_*_LIMIT

##### 错误码/代码

INVALID_DAP_* / JSON_* / DAP_*_LIMIT

##### 行为与约束

非法协议/资源超限脱离；已有业务恢复。

#### notStopped / INVALID_THREAD / UNSUPPORTED_REQUEST

##### 错误码/代码

notStopped / INVALID_THREAD / UNSUPPORTED_REQUEST

##### 行为与约束

请求响应success:false，连接保持可用。

### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_debugger_poll(d, runtime_context, inspect);
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_step_thread

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-ws-debugger-step-thread`。

### 名称

ws_debugger_step_thread

### 完整签名

int ws_debugger_step_thread(const WsDebugger *debugger)

### 分类

C 内部调试

### 用途

最新continue/步进threadId；NULL返回0，脱离后旧值无执行意义。

### 行为与约束

- 最新continue/步进threadId；NULL返回0，脱离后旧值无执行意义。 不分配、不访问业务VM，不yield。

### 参数

#### debugger

##### 名称

debugger

##### 类型

const WsDebugger * | NULL

##### 必填

true

##### 行为与约束

借用调试器；NULL返回关闭/0状态。

### 返回值

#### value

##### 名称

value

##### 类型

int

##### 行为与约束

最新continue/步进threadId；NULL返回0，脱离后旧值无执行意义。

### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
int value = ws_debugger_step_thread(d);
(void)value;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_connect

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-debugger-connect`。

### 名称

ws_debugger_connect

### 完整签名

WsDebugger *ws_debugger_connect(const char *path, const char *configuration, bool wait, char *error, size_t capacity)

### 分类

C 内部调试

### 用途

连接IDE并发送有界握手。

### 行为与约束

- 校验Unix socket的调用用户属主和owner-only权限；非阻塞连接最多等待3秒。内部state和握手字符串均在受保护边界初始化，不加载第三方调试模块。
- 握手是 WSDBG1 {"pid":number,"configuration":string,"protocol":1} 后跟换行（不含额外空行），最大8KiB。之后是标准Content-Length DAP JSON，不与stdout或业务日志混用。

### 参数

#### path

##### 名称

path

##### 类型

const char *

##### 必填

true

##### 行为与约束

NUL结尾本机socket路径，须小于sockaddr_un.sun_path容量。

#### configuration

##### 名称

configuration

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

启动配置路径，握手原样复制；NULL用空字符串。

#### wait

##### 名称

wait

##### 类型

bool

##### 必填

true

##### 行为与约束

是否等configurationDone。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

失败写入错误文本，调用方提供可写缓冲。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

error容量，含结尾NUL；建议256字节以上。

### 返回值

#### debugger

##### 名称

debugger

##### 类型

WsDebugger * | NULL

##### 行为与约束

成功转交独占所有权；失败清理已分配资源并返回NULL。

### 失败方式

#### DEBUG_OUT_OF_MEMORY / DEBUG_HELLO_FAILED

##### 错误码/代码

DEBUG_OUT_OF_MEMORY / DEBUG_HELLO_FAILED

##### 行为与约束

有界资源分配或握手编码失败。

#### DEBUG_SOCKET_PATH_TOO_LONG / DEBUG_SOCKET_MUST_BE_OWNER_ONLY / DEBUG_CONNECT_FAILED

##### 错误码/代码

DEBUG_SOCKET_PATH_TOO_LONG / DEBUG_SOCKET_MUST_BE_OWNER_ONLY / DEBUG_CONNECT_FAILED

##### 行为与约束

地址/权限/连接错误。

### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
char error[256];
WsDebugger *d = ws_debugger_connect(path, config, true, error, sizeof error);
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_pause_requested

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-ws-debugger-pause-requested`。

### 名称

ws_debugger_pause_requested

### 完整签名

bool ws_debugger_pause_requested(const WsDebugger *debugger)

### 分类

C 内部调试

### 用途

已configurationDone且收到了pause请求，NULL返回false。

### 行为与约束

- 已configurationDone且收到了pause请求，NULL返回false。 不分配、不访问业务VM，不yield。

### 参数

#### debugger

##### 名称

debugger

##### 类型

const WsDebugger * | NULL

##### 必填

true

##### 行为与约束

借用调试器；NULL返回关闭/0状态。

### 返回值

#### value

##### 名称

value

##### 类型

bool

##### 行为与约束

已configurationDone且收到了pause请求，NULL返回false。

### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
bool value = ws_debugger_pause_requested(d);
(void)value;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_step

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-ws-debugger-step`。

### 名称

ws_debugger_step

### 完整签名

int ws_debugger_step(const WsDebugger *debugger)

### 分类

C 内部调试

### 用途

当前步进模式：0 continue、1 next、2 stepIn、3 stepOut；关闭返回0。

### 行为与约束

- 当前步进模式：0 continue、1 next、2 stepIn、3 stepOut；关闭返回0。 不分配、不访问业务VM，不yield。

### 参数

#### debugger

##### 名称

debugger

##### 类型

const WsDebugger * | NULL

##### 必填

true

##### 行为与约束

借用调试器；NULL返回关闭/0状态。

### 返回值

#### value

##### 名称

value

##### 类型

int

##### 行为与约束

当前步进模式：0 continue、1 next、2 stepIn、3 stepOut；关闭返回0。

### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
int value = ws_debugger_step(d);
(void)value;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_stop

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-debugger-stop`。

### 名称

ws_debugger_stop

### 完整签名

void ws_debugger_stop(WsDebugger *debugger, int thread_id, const char *reason)

### 分类

C 内部调试

### 用途

发送当前WS全部线程已停止的事件。

### 行为与约束

- 仅在连接有效且完成configurationDone时生效。设置stopped、清除pause/step，发送stopped事件，allThreadsStopped=true；本函数不阻塞，宿主必须自行进入只处理控制请求的暂停循环并冻结逻辑时钟。

### 参数

#### debugger

##### 名称

debugger

##### 类型

WsDebugger *

##### 必填

true

##### 行为与约束

connect 创建的独占调试连接；允许 NULL 的查询返回关闭状态，其他参数按各接口说明。

#### thread_id

##### 名称

thread_id

##### 类型

int

##### 必填

true

##### 行为与约束

当前已登记的正数DAP协程ID。

#### reason

##### 名称

reason

##### 类型

const char *

##### 必填

true

##### 行为与约束

DAP原因，运行时使用breakpoint、step、pause；调用期借用。

### 返回值



### 失败方式

#### 控制OOM/输出失败

##### 错误码/代码

控制OOM/输出失败

##### 行为与约束

脱离连接；宿主循环查询stopped即可恢复。

### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_debugger_stop(d, thread_id, "breakpoint");
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_hook_mask

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-ws-debugger-hook-mask`。

### 名称

ws_debugger_hook_mask

### 完整签名

int ws_debugger_hook_mask(const WsDebugger *debugger)

### 分类

C 内部调试

### 用途

连接有效时LUA_MASKLINE|LUA_MASKCOUNT，否则0。

### 行为与约束

- 连接有效时LUA_MASKLINE|LUA_MASKCOUNT，否则0。 不分配、不访问业务VM，不yield。

### 参数

#### debugger

##### 名称

debugger

##### 类型

const WsDebugger * | NULL

##### 必填

true

##### 行为与约束

借用调试器；NULL返回关闭/0状态。

### 返回值

#### value

##### 名称

value

##### 类型

int

##### 行为与约束

连接有效时LUA_MASKLINE|LUA_MASKCOUNT，否则0。

### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
int value = ws_debugger_hook_mask(d);
(void)value;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_hook_count

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-ws-debugger-hook-count`。

### 名称

ws_debugger_hook_count

### 完整签名

int ws_debugger_hook_count(const WsDebugger *debugger)

### 分类

C 内部调试

### 用途

连接有效时10000条Lua指令，否则0。

### 行为与约束

- 连接有效时10000条Lua指令，否则0。 不分配、不访问业务VM，不yield。

### 参数

#### debugger

##### 名称

debugger

##### 类型

const WsDebugger * | NULL

##### 必填

true

##### 行为与约束

借用调试器；NULL返回关闭/0状态。

### 返回值

#### value

##### 名称

value

##### 类型

int

##### 行为与约束

连接有效时10000条Lua指令，否则0。

### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
int value = ws_debugger_hook_count(d);
(void)value;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_loader_source_content

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-loader-source-content`。

### 名称

ws_loader_source_content

### 完整签名

const char *ws_loader_source_content(const WsLoader *loader, const char *path_or_tag, size_t *length)

### 分类

C 内部调试

### 用途

读取当前VM不可变捕获版本的原始Lua文本。

### 行为与约束

- 只查询loader捕获数据，不读当前磁盘、不调用Lua、不改变package归属或加载权限。允许精确chunk tag或source_root相对文件路径；package声明文件不返回。返回值与长度均以原始字节计，不保证UTF-8。

### 参数

#### loader

##### 名称

loader

##### 类型

const WsLoader * | NULL

##### 必填

true

##### 行为与约束

仍存活的loader，NULL视为未知。

#### path_or_tag

##### 名称

path_or_tag

##### 类型

const char * | NULL

##### 必填

true

##### 行为与约束

精确tag或根相对路径，不做磁盘realpath；NULL视为未知。

#### length

##### 名称

length

##### 类型

size_t * | NULL

##### 必填

false

##### 行为与约束

可选输出指针；未知时置0，成功写原始字节数。

##### 默认值

NULL

### 返回值

#### bytes

##### 名称

bytes

##### 类型

const char * | NULL

##### 行为与约束

借用至loader销毁；空文件可返回非NULL且length=0，调用者不得写入/释放。

### 失败方式



### 限制与注意

- owner线程使用，零分配；VM重启若更换loader则旧指针不可继续使用。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
size_t size;
const char *text = ws_loader_source_content(loader, "worker/main.lua", &size);
/* text belongs to loader; use the explicit size. */
```

### 实现状态

internal

### 实现来源

src/loader/loader.h

### 适用语言/范围

C

### 源码溯源

- `src/loader/loader.h`；SHA-256 `2e8666bee6031f726cdba41c381fc853703f594f861e2a6abf632dfd038507aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=loader_provenance)。


---

## ws_debugger_extension

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-debugger-extension`。

### 名称

ws_debugger_extension

### 完整签名

void *ws_debugger_extension(WsDebugger *debugger, size_t size)

### 分类

C 内部调试

### 用途

延迟创建一块有界owner线程扩展存储。

### 行为与约束

- 首次调用calloc(size)，后续返回相同地址，不调整容量。运行时固定使用sizeof(RuntimeDebug)，保存无所有权的co/module元信息和有界断点/ref表；不强持业务Lua对象。

### 参数

#### debugger

##### 名称

debugger

##### 类型

WsDebugger *

##### 必填

true

##### 行为与约束

connect 创建的独占调试连接；允许 NULL 的查询返回关闭状态，其他参数按各接口说明。

#### size

##### 名称

size

##### 类型

size_t

##### 必填

true

##### 行为与约束

固定扩展大小，字节，0至8MiB；同一对象后续必须传同一大小。

### 返回值

#### storage

##### 名称

storage

##### 类型

void * | NULL

##### 行为与约束

零初始化独占块，借用至destroy；失败NULL。

### 失败方式

#### NULL

##### 错误码/代码

NULL

##### 行为与约束

无debugger、超过8MiB或calloc失败。

### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
void *state = ws_debugger_extension(d, sizeof(MyDebugState));
(void)state;
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


---

## ws_debugger_exited

实现状态：**internal**；契约来源：`docs/api/data/debugger.json`，条目 `c-debugger-exited`。

### 名称

ws_debugger_exited

### 完整签名

void ws_debugger_exited(WsDebugger *debugger, int code)

### 分类

C 内部调试

### 用途

正常退出前尽力发送exited与terminated事件。

### 行为与约束

- 仅向当前IDE连接写事件，不退出/关闭任何业务进程。不保证IDE在进程退出前读完所有事件。NULL或已脱离时无操作。

### 参数

#### debugger

##### 名称

debugger

##### 类型

WsDebugger *

##### 必填

true

##### 行为与约束

connect 创建的独占调试连接；允许 NULL 的查询返回关闭状态，其他参数按各接口说明。

#### code

##### 名称

code

##### 类型

int

##### 必填

true

##### 行为与约束

进程预期退出码，通常0/1/2。

### 返回值



### 失败方式



### 限制与注意

- 内部原型，不是业务 Lua API；仅由当前 ws owner 线程调用，不得跨线程访问控制 Lua state 或业务 VM。
- 独立控制 Lua 16MiB；收发包体最大1MiB、头8KiB，未完成包或输出阻塞5秒后脱离并恢复业务。

### 具体示例

#### 调用示例

##### 标题

调用示例

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_debugger_exited(d, exit_code);
ws_debugger_destroy(d);
```

### 实现状态

internal

### 实现来源

src/debugger/debugger.h

### 适用语言/范围

C

### 源码溯源

- `src/debugger/debugger.h`；SHA-256 `d186e9a36b393cfcad5bc0c06ec38c1f0402af2ceddee4caf6d034d070653691`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debugger)。


