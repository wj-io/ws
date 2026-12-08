# 框架内部 C 接口：回调 / Log

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `WsLogGuard` — 检查当前阶段是否允许日志 API。（internal）
- `WsLogContextFn` — 延后收集当前日志调用的可信上下文。（internal）

---

## WsLogGuard

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-type-log-guard`。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 名称

WsLogGuard

### 完整签名

typedef int (*WsLogGuard)(void *context);

### 分类

回调 / Log

### 用途

检查当前阶段是否允许日志 API。

### 行为与约束

- 日志绑定在配置、查询或写入前调用宿主 guard。ws 使用该回调禁止业务源码加载/prepare 阶段的副作用，关闭阶段的诊断与 finalizer 日志仍允许执行。

### 参数

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

ws_log_push_api 传入的借用宿主上下文。

### 返回值

#### allowed

##### 名称

allowed

##### 类型

int

##### 行为与约束

非 0 允许访问；0 导致 PREPARE_EFFECT_FORBIDDEN。

### 失败方式



### 限制与注意

- 应快速返回，不分配内存、不抛 Lua 错误、不 yield、不保留 Lua 拥有的指针。上下文寿命覆盖全部绑定 state。

### 具体示例

#### 宿主的阶段检查

##### 标题

宿主的阶段检查

##### 适用语言/范围

c

##### 错误码/代码

```c
static int log_guard(void *context) {
    Module *module = context;
    return !module->loading;
}
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## WsLogContextFn

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-type-log-context-fn`。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 名称

WsLogContextFn

### 完整签名

typedef int (*WsLogContextFn)(lua_State *L, void *context, WsLogContext *out);

### 分类

回调 / Log

### 用途

延后收集当前日志调用的可信上下文。

### 行为与约束

- 过滤通过后从实际绑定宿主取得 module 名、VM 世代、受管任务 id，以及最近 Lua 调用的源码位置。不要从业务可写的字段反向相信 module 身份。

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

本次日志调用所在 Lua 线程，必须由其 owner 线程使用。

#### context

##### 名称

context

##### 类型

void *

##### 必填

true

##### 行为与约束

绑定时传入的借用宿主上下文。

#### out

##### 名称

out

##### 类型

WsLogContext *

##### 必填

true

##### 行为与约束

本次调用的输出结构；填入借用字符串与标量。

### 返回值

#### available

##### 名称

available

##### 类型

int

##### 行为与约束

非 0 表示上下文已填充；0 在本次写入中抛 LOG_ARGUMENT: caller context unavailable。

### 失败方式

#### 回调约束

##### 错误码/代码

回调约束

##### 行为与约束

不能分配内存、yield、抛错或保留 Lua 拥有的指针；结构中的借用字符串须在本次日志调用期间有效。

### 限制与注意

- 回调仅在需要输出时调用，不用于 filtered 调用。不得 yield 或保留 out 指针。
- 不配置此回调时使用 <unknown> module/文件、0 世代和行号；协程身份仍由日志绑定识别。

### 具体示例

#### 提供宿主身份

##### 标题

提供宿主身份

##### 适用语言/范围

c

##### 错误码/代码

```c
static int log_context(lua_State *L, void *context, WsLogContext *out) {
    Module *module = context;
    (void)L;
    *out = (WsLogContext){.moduleid = module->name,
        .incarnation = module->incarnation, .file = "<unknown>", .line = 0};
    return 1;
}
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


