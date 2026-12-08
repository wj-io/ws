# 框架内部 C 接口：类型 / Log

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsLogger` — 进程内共用的日志配置与输出对象。（internal）
- `WsLogContext` — 宿主为本次写入提供的 module 与源码上下文。（internal）

---

## WsLogger

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-type-logger`。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 名称

WsLogger

### 完整签名

typedef struct WsLogger WsLogger;

### 分类

类型 / Log

### 用途

进程内共用的日志配置与输出对象。

### 行为与约束

- 拥有总等级、精确日志名规则、格式和输出流，协调完整行写入与文件滚动。各 VM 只持有指向它的绑定，不复制进程配置。
- 还拥有不可变配置世代、文件基线/运行时覆盖、限流位置与临时屏蔽规则；配置跨VM共享，写入时固定同一世代的格式和输出。

### 参数



### 返回值

#### handle

##### 名称

handle

##### 类型

WsLogger *

##### 行为与约束

由 ws_log_create 创建，最终通过 ws_log_destroy 释放。

### 失败方式



### 限制与注意

- 先关闭所有使用此对象的 Lua state，再销毁日志对象；不能按值复制或从业务 Lua 访问内部字段。
- 原生互斥保护日志配置和输出，Lua state 仍只能由其 owner 线程访问。
- 终端通过 POSIX write 同步写入，文件使用日志对象拥有的无缓冲 FILE 并执行 fflush。终端 SIGPIPE 仅在写入线程内临时处理，不改变全局处理器，也不消费调用前已有的待处理信号；调用方原有屏蔽设置保持不变。

### 具体示例

#### 管理进程日志对象

##### 标题

管理进程日志对象

##### 适用语言/范围

c

##### 错误码/代码

```c
WsLogger *logger = ws_log_create();
if (!logger) return 1;
/* Bind states; run and lua_close every bound state. */
ws_log_destroy(logger);
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## WsLogContext

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-type-log-context`。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 名称

WsLogContext

### 完整签名

typedef struct WsLogContext {
    const char *moduleid;
    uint64_t incarnation;
    uint64_t task_id;
    const char *file;
    int line;
} WsLogContext;

### 分类

类型 / Log

### 用途

宿主为本次写入提供的 module 与源码上下文。

### 行为与约束

- 只在写入等级过滤通过后收集。结构中的字符串为宿主借用数据，不转移所有权，至少在本次日志调用结束前保持有效；日志对象不持有 VM 对象。
- 框架回调把 moduleid 设置为真实精确实例名，把 file 映射为源码根相对路径。普通 Lua coroutine 不应冒用当前框架 Task 的 id。

### 参数

#### moduleid

##### 名称

moduleid

##### 类型

const char *

##### 必填

true

##### 行为与约束

精确 module 名，例如 room#17；不是内部实例 serial。

#### incarnation

##### 名称

incarnation

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

当前 VM 世代，VM 重建后改变。

#### task_id

##### 名称

task_id

##### 类型

uint64_t

##### 必填

true

##### 行为与约束

本协程对应的受管 Task id；非受管协程或主 state 使用 0。

#### file

##### 名称

file

##### 类型

const char *

##### 必填

true

##### 行为与约束

最近 Lua 调用帧对应的源码根相对路径；无法解析时使用 <unknown>。

#### line

##### 名称

line

##### 类型

int

##### 必填

true

##### 行为与约束

最近 Lua 调用行号；未知为 0。

### 返回值



### 失败方式



### 限制与注意

- 实际 OS 线程号及普通协程标识由日志绑定补充。不要将 Task 指针强制转换为公开标识。

### 具体示例

#### 填充本次日志上下文

##### 标题

填充本次日志上下文

##### 适用语言/范围

c

##### 错误码/代码

```c
WsLogContext context = {
    .moduleid = "room#17", .incarnation = 3, .task_id = 42,
    .file = "room/main.lua", .line = 15
};
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


