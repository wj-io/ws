# 框架内部 C 接口：Log

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws_log_create` — 创建默认配置的进程日志对象。（internal）
- `ws_log_push_api` — 向当前 Lua 栈压入绑定到宿主的 ws.log API table。（internal）
- `ws_log_destroy` — 释放日志配置并关闭拥有的文件输出。（internal）

---

## ws_log_create

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-log-create`。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 名称

ws_log_create

### 完整签名

WsLogger *ws_log_create(void);

### 分类

Log

### 用途

创建默认配置的进程日志对象。

### 行为与约束

- 创建空的命名规则表与默认 stderr 输出，默认总等级 info、默认逻辑名 default，并安装包含 module/线程/协程/源码位置的默认格式。不执行 Lua 操作。

### 参数



### 返回值

#### logger

##### 名称

logger

##### 类型

WsLogger * | NULL

##### 行为与约束

成功为独占拥有的原生对象；分配或初始化失败为 NULL。

### 失败方式

#### NULL

##### 错误码/代码

NULL

##### 行为与约束

初始化资源失败，通过 NULL 报告；不会抛 Lua 错误。

### 限制与注意

- 一个 runtime 的所有 module VM 共用此对象；不随单个 VM 的重启销毁。

### 具体示例

#### 初始化并检查资源

##### 标题

初始化并检查资源

##### 适用语言/范围

c

##### 错误码/代码

```c
WsLogger *logger = ws_log_create();
if (!logger) {
    fputs("OUT_OF_MEMORY\n", stderr);
    return 1;
}
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## ws_log_push_api

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-log-push-api`。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 名称

ws_log_push_api

### 完整签名

int ws_log_push_api(lua_State *L, WsLogger *logger,
                    WsLogGuard guard, WsLogContextFn context_fn,
                    void *context);

### 分类

Log

### 用途

向当前 Lua 栈压入绑定到宿主的 ws.log API table。

### 行为与约束

- 建立 Lua C 闭包绑定，并压入包含配置、过滤、写入和 flush 函数的 table。函数本身不写日志，允许在加载期的受控 require 中取得 API；实际 API 调用再执行 guard。
- 借用 logger 和 context，不接管宿主对象，不保存业务 table。Lua 分配可能失败，应在正确的 lua_pcall 保护边界内调用。

### 参数

#### L

##### 名称

L

##### 类型

lua_State *

##### 必填

true

##### 行为与约束

当前 owner 线程上的目标 VM/协程；栈需在 Lua 保护边界中访问。

#### logger

##### 名称

logger

##### 类型

WsLogger *

##### 必填

true

##### 行为与约束

共享日志对象，寿命覆盖该 VM 及其协程。

#### guard

##### 名称

guard

##### 类型

WsLogGuard | NULL

##### 必填

true

##### 行为与约束

阶段检查回调；NULL 不执行阶段限制。

#### context_fn

##### 名称

context_fn

##### 类型

WsLogContextFn | NULL

##### 必填

true

##### 行为与约束

可信上下文收集回调；NULL 使用未知 module/文件与 0 世代/行号。

#### context

##### 名称

context

##### 类型

void * | NULL

##### 必填

true

##### 行为与约束

两个回调共用的宿主上下文；可为 NULL（回调须支持），否则借用至 state 完全关闭。

### 返回值

#### count

##### 名称

count

##### 类型

int

##### 行为与约束

成功为 1，栈顶为一个 API table；栈净增加 1。

### 失败方式

#### Lua 分配错误

##### 错误码/代码

Lua 分配错误

##### 行为与约束

创建 table/闭包时可能抛 Lua 内存错误；原生对象仍由宿主拥有。普通协程标识注册表在首次实际输出时按需创建。

### 限制与注意

- 每个 state 由其 owner 线程绑定；不能用此函数突破受控 loader 的归属校验或动态载入边界。
- 生成的终端写入绑定不接管宿主 stdout/stderr 的 FILE 缓冲。log.flush 对终端为空操作，无法替宿主刷新 print 或其他 C stdio 输出。

### 具体示例

#### 受控原生 require 解析

##### 标题

受控原生 require 解析

##### 适用语言/范围

c

##### 错误码/代码

```c
static int native_require(lua_State *L, const char *name, void *context) {
    Module *module = context;
    if (strcmp(name, "ws.log") == 0)
        return ws_log_push_api(L, module->rt->logger, log_guard, log_context, module);
    return 0;
}
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## ws_log_destroy

实现状态：**internal**；契约来源：`docs/api/data/native.json`，条目 `c-log-destroy`。

### 实现状态

internal

### 适用语言/范围

C

### 实现来源

src/log/log.h

### 名称

ws_log_destroy

### 完整签名

void ws_log_destroy(WsLogger *logger);

### 分类

Log

### 用途

释放日志配置并关闭拥有的文件输出。

### 行为与约束

- 所有绑定 state 完全关闭且不再有写入后调用。销毁时释放命名规则、格式和文件资源；宿主 stdout/stderr 不由日志对象关闭。
- 销毁前强制尝试输出仍待汇总的过滤计数；显式关闭的目的地仍保持静默。全部Lua VM和日志API绑定必须已关闭。

### 参数

#### logger

##### 名称

logger

##### 类型

WsLogger * | NULL

##### 必填

true

##### 行为与约束

已停止使用的原生对象；NULL 允许。

### 返回值



### 失败方式



### 限制与注意

- 不能与任何绑定 API 并发销毁，也不能早于执行 Lua __close/__gc 的 state 关闭。最终持久性要求应由宿主另行处理；此接口没有可返回的 flush 错误。

### 具体示例

#### 先关闭 VM，后销毁日志对象

##### 标题

先关闭 VM，后销毁日志对象

##### 适用语言/范围

c

##### 错误码/代码

```c
lua_close(module_vm); /* finalizers may still log */
ws_log_destroy(logger);
```

### 源码溯源

- `src/log/log.h`；SHA-256 `33eabd155917a4e0a973f5b60378018a63c2da01f97ad1f4b99efb28856c3aa4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


