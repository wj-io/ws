# 信号激活与异常保护：内部信号入口

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsDebugSignal` — 信号注册的独占宿主句柄。（internal）
- `ws_debug_signal_create` — 登记默认或选定的用户信号并保存旧处置/屏蔽位。（internal）
- `ws_debug_signal_destroy` — 恢复信号处置与选中屏蔽位并释放句柄。（internal）
- `ws_debug_signal_take` — 消费并合并当前待处理通知。（internal）

---

## WsDebugSignal

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `signal-debug-type`。

### 名称

WsDebugSignal

### 完整签名

typedef struct WsDebugSignal WsDebugSignal;

### 分类

内部信号入口

### 用途

信号注册的独占宿主句柄。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/diagnostics/debug_signal.h

### 行为与约束

- 仅在 owner 线程调用。信号处理器只更新静态无锁原子通知标记，所有配置读取、日志和模块操作由外层调度器处理；不持有业务 VM 或Lua对象。进程最多一个所有者。

### 参数



### 返回值

#### ownership

##### 名称

ownership

##### 类型

opaque handle

##### 行为与约束

由create创建、owner线程destroy释放；寿命覆盖所有take调用。

### 失败方式



### 限制与注意

- 登记选中的SIGUSR1/SIGUSR2；已有非默认处置不被覆盖。不要在 signal handler 中调用本组管理函数。

### 具体示例

#### 宿主调用

##### 标题

宿主调用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsDebugSignal *trigger=NULL;
```

### 源码溯源

- `src/diagnostics/debug_signal.h`；SHA-256 `bddf6cd5422f2821cfebf124211eb070339e23f6f2c976ddf40715076a5dd8a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime_controls)。


---

## ws_debug_signal_create

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `signal-debug-create`。

### 名称

ws_debug_signal_create

### 完整签名

WsDebugSignal *ws_debug_signal_create(int number, char *error, size_t capacity)

### 分类

内部信号入口

### 用途

登记默认或选定的用户信号并保存旧处置/屏蔽位。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/diagnostics/debug_signal.h

### 行为与约束

- 仅在 owner 线程调用。信号处理器只更新静态无锁原子通知标记，所有配置读取、日志和模块操作由外层调度器处理；不持有业务 VM 或Lua对象。进程最多一个所有者。

### 参数

#### number

##### 名称

number

##### 类型

int

##### 必填

true

##### 行为与约束

0/SIGUSR1/SIGUSR2。0选择SIGUSR1，选中信号在owner线程解除屏蔽。

#### error

##### 名称

error

##### 类型

char *

##### 必填

true

##### 行为与约束

调用方借用错误缓冲，capacity=0可为NULL。

#### capacity

##### 名称

capacity

##### 类型

size_t

##### 必填

true

##### 行为与约束

错误缓冲字节数。

### 返回值

#### trigger

##### 名称

trigger

##### 类型

WsDebugSignal *|NULL

##### 行为与约束

成功句柄由调用方独占；失败返回NULL并写稳定有界code，不启动调试module。

### 失败方式

#### DEBUG_SIGNAL_INVALID / DEBUG_SIGNAL_BUSY / DEBUG_SIGNAL_IN_USE / DEBUG_SIGNAL_SETUP / OUT_OF_MEMORY

##### 错误码/代码

DEBUG_SIGNAL_INVALID / DEBUG_SIGNAL_BUSY / DEBUG_SIGNAL_IN_USE / DEBUG_SIGNAL_SETUP / OUT_OF_MEMORY

##### 行为与约束

无效信号、已有控制器/非默认处置、系统调用或分配失败。

### 限制与注意

- 登记选中的SIGUSR1/SIGUSR2；已有非默认处置不被覆盖。不要在 signal handler 中调用本组管理函数。

### 具体示例

#### 宿主调用

##### 标题

宿主调用

##### 适用语言/范围

c

##### 错误码/代码

```c
WsDebugSignal *trigger=ws_debug_signal_create(0,error,sizeof error);
```

### 源码溯源

- `src/diagnostics/debug_signal.h`；SHA-256 `bddf6cd5422f2821cfebf124211eb070339e23f6f2c976ddf40715076a5dd8a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime_controls)。


---

## ws_debug_signal_destroy

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `signal-debug-destroy`。

### 名称

ws_debug_signal_destroy

### 完整签名

void ws_debug_signal_destroy(WsDebugSignal *signal)

### 分类

内部信号入口

### 用途

恢复信号处置与选中屏蔽位并释放句柄。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/diagnostics/debug_signal.h

### 行为与约束

- 仅在 owner 线程调用。信号处理器只更新静态无锁原子通知标记，所有配置读取、日志和模块操作由外层调度器处理；不持有业务 VM 或Lua对象。进程最多一个所有者。

### 参数

#### signal

##### 名称

signal

##### 类型

WsDebugSignal *|NULL

##### 必填

true

##### 行为与约束

owner线程独占句柄；NULL无操作。

### 返回值



### 失败方式

#### restore_failed

##### 错误码/代码

restore_failed

##### 行为与约束

恢复系统调用失败仅走有界宿主诊断，不递归调用日志。

### 限制与注意

- 登记选中的SIGUSR1/SIGUSR2；已有非默认处置不被覆盖。不要在 signal handler 中调用本组管理函数。

### 具体示例

#### 宿主调用

##### 标题

宿主调用

##### 适用语言/范围

c

##### 错误码/代码

```c
ws_debug_signal_destroy(trigger);
```

### 源码溯源

- `src/diagnostics/debug_signal.h`；SHA-256 `bddf6cd5422f2821cfebf124211eb070339e23f6f2c976ddf40715076a5dd8a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime_controls)。


---

## ws_debug_signal_take

实现状态：**internal**；契约来源：`docs/api/data/runtime_controls.json`，条目 `signal-debug-take`。

### 名称

ws_debug_signal_take

### 完整签名

int ws_debug_signal_take(WsDebugSignal *signal)

### 分类

内部信号入口

### 用途

消费并合并当前待处理通知。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/diagnostics/debug_signal.h

### 行为与约束

- 仅在 owner 线程调用。信号处理器只更新静态无锁原子通知标记，所有配置读取、日志和模块操作由外层调度器处理；不持有业务 VM 或Lua对象。进程最多一个所有者。

### 参数

#### signal

##### 名称

signal

##### 类型

WsDebugSignal *|NULL

##### 必填

true

##### 行为与约束

存活句柄，NULL不处理。

### 返回值

#### pending

##### 名称

pending

##### 类型

int

##### 行为与约束

有通知返回1并清除标记，无通知/NULL返回0；重复到达可合并为一个请求。不分配、读配置或执行Lua。

### 失败方式



### 限制与注意

- 登记选中的SIGUSR1/SIGUSR2；已有非默认处置不被覆盖。不要在 signal handler 中调用本组管理函数。

### 具体示例

#### 宿主调用

##### 标题

宿主调用

##### 适用语言/范围

c

##### 错误码/代码

```c
if(ws_debug_signal_take(trigger)){ /* owner scheduling boundary */ }
```

### 源码溯源

- `src/diagnostics/debug_signal.h`；SHA-256 `bddf6cd5422f2821cfebf124211eb070339e23f6f2c976ddf40715076a5dd8a6`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime_controls)。


