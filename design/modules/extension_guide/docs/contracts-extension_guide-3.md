# 扩展开发与注册流程：添加具名 module

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `添加 WS 具名 module` — 创建有独立 VM、实例名、MQ 和生命周期管理的 WS 模块。（implemented）
- `module.load 选项与实例生命周期` — 理解单例/多例、启动参数、READY 等待和重复加载的行为。（implemented）
- `添加 C 具名 module` — 用版本化 C SDK 实现与 WS module 共享 VM/MQ/监督生命周期的原生模块。（implemented）

---

## 添加 WS 具名 module

实现状态：**implemented**；契约来源：`docs/api/data/extension_guide.json`，条目 `guide-add-ws-module`。

### 名称

添加 WS 具名 module

### 完整签名

modules/ws/<base>/{package.wd,main.ws} → build → module.load("ws.<base>")

### 分类

添加具名 module

### 用途

创建有独立 VM、实例名、MQ 和生命周期管理的 WS 模块。

### 行为与约束

- WS 目录 module 放在 modules/ws/<base>/，至少包含 package.wd 和 main.ws。package.wd 是受限元数据，用 return {module="ws.<base>"} 声明完整逻辑名；不是普通类型声明文件。
- main.ws 返回 init、dispatch 等业务回调。文件顶层可以 require 基础类库并定义函数，但 module 操作、网络等待和共享数据读写要放到 init/dispatch 或已调度任务。
- 普通WS目录直接提供package.wd/main.ws，module_paths.ws指向源码catalog；module.load在后台严格检查并准备不可变缓存。源码修改只在新实例准备或显式重启时生效，不自行替换活跃VM。
- 运行配置用 module_paths.ws 指定 WS module 根目录；缺省取 ws 二进制目录的 ../modules/ws。普通业务名必须带 ws. 前缀。
- module.load("ws.<base>", options) 等待 init 完成并返回精确实例名；之后用 module.call/module.send 路由。default 为单例；多例需 instance_mode="multiple" 和/或 id。

### 实现状态

implemented

### 适用语言/范围

WS / Lua兼容

### 参数

#### 1. package.wd

##### 名称

1. package.wd

##### 类型

步骤

##### 必填

true

##### 行为与约束

受限字面量元数据，声明完整逻辑名，例如 return {module="ws.counter"}；目录名 base 与逻辑名保持一致。

#### 2. main.ws

##### 名称

2. main.ws

##### 类型

步骤

##### 必填

true

##### 行为与约束

返回 init(args) 和 dispatch(command, ...) 等回调；不要把会产生副作用的加载操作放在源码顶层。

#### 3. 构建

##### 名称

3. 构建

##### 类型

步骤

##### 必填

true

##### 行为与约束

将package.wd/main.ws放在module_paths.ws/<base>/；module.load自动准备代码缓存。显式编译目录仍兼容。

#### 4. module_paths.ws

##### 名称

4. module_paths.ws

##### 类型

步骤

##### 必填

false

##### 行为与约束

可信启动配置中的 WS module 搜索根；相对路径基于运行配置目录，缺省是 ws 二进制旁的 ../modules/ws。

#### 5. module.load

##### 名称

5. module.load

##### 类型

步骤

##### 必填

true

##### 行为与约束

在 managed Task 中调用并等待 READY；返回实例名，可直接用于 module.call/send。

### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

精确实例名，例如 ws.counter 或 ws.counter#7；用于后续 MQ 路由和生命周期操作。

### 失败方式

#### INVALID_EXTENSION_NAME

##### 错误码/代码

INVALID_EXTENSION_NAME

##### 行为与约束

名称不是 c.<base>/ws.<base>，或未知短名；普通业务不能使用系统 catalog 短别名。

#### NO_INSTANCE

##### 错误码/代码

NO_INSTANCE

##### 行为与约束

精确目标不存在；先确认已加载和实例编号。

#### MODULE_NOT_READY

##### 错误码/代码

MODULE_NOT_READY

##### 行为与约束

目标还在启动、停止或重建；等待 READY 后再投递业务请求。

#### TIMEOUT

##### 错误码/代码

TIMEOUT

##### 行为与约束

等待 init/READY 超时；只结束本次等待，不保证撤销已共享实例的初始化副作用。

#### INVALID_CONFIG

##### 错误码/代码

INVALID_CONFIG

##### 行为与约束

instance_mode、auto_restart、args 或启动配置字段非法；修正定义，不要靠重试掩盖。

### 限制与注意

- 已存在多例定义时，省略 instance_mode 会沿用 multiple；省略 id 仍创建新实例，不会隐式切回单例。
- 重复加载已 READY 的单例不会重新初始化；显式 restart 才按重启流程准备新代。
- module.load 可能 yield，只能在 init、dispatch 或已调度任务中调用；源码 prepare、普通 coroutine、测试 predicate/micro 中禁止。
- module_paths 只配置普通目录 module；内置系统 module 使用固定可信来源，不能被同名业务名或搜索根覆盖。

### 具体示例

#### package.wd

##### 标题

package.wd

##### 适用语言/范围

ws

##### 错误码/代码

```ws
return {module="ws.counter"}
```

#### main.ws

##### 标题

main.ws

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local module = require("ws.module")
local value: integer = 0

local function init(options: {initial: integer}): nil
   value = options.initial or 0
end

local function dispatch(command: string, argument: integer): integer
   if command == "add" then
      value = value + argument
      return value
   end
   return value
end

return {init = init, dispatch = dispatch}
```

#### 启动配置与加载

##### 标题

启动配置与加载

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- runtime 配置
return {module_paths = {ws = "modules/ws"}}

-- 业务 init
local module = require "ws.module"
local counter = module.load("ws.counter", {args = {initial = 10}})
print(module.call(counter, "lua", "add", 2))
```

### 实现来源

modules/ws/counter/main.ws

### 源码溯源

- `modules/ws/counter/main.ws`；SHA-256 `f317470340e7efb668b102e351be251d4cf85aa91bcfa9d5f66aed34181c9f2a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


---

## module.load 选项与实例生命周期

实现状态：**implemented**；契约来源：`docs/api/data/extension_guide.json`，条目 `guide-module-instance-lifecycle`。

### 名称

module.load 选项与实例生命周期

### 完整签名

module.load(name[, {instance_mode, id, args, auto_restart, timeout_ms}]) -> instance_name

### 分类

添加具名 module

### 用途

理解单例/多例、启动参数、READY 等待和重复加载的行为。

### 行为与约束

- module.load按需创建或复用定义/实例，普通WS源码透明准备代码缓存，等待init完成后返回精确实例名；C仍加载平台动态库。
- 新定义默认单例。已有定义未指定 instance_mode 时沿用首次模式；多例省略 id 会创建新实例。显式模式冲突拒绝，已 READY 的重复单例或指定编号不会重复初始化。
- options.args 是启动参数表，缺省 {}，由框架保留给该实例；重启继续使用原参数，不会改用另一实例或定义当前参数。
- auto_restart 只支持单例，保留原有退避/次数规则；重启先准备候选，失败保留旧 READY 并记录 restart_error。
- timeout_ms 缺省使用调用超时；超时只结束当前调用者的 READY 等待，不承诺回滚已被其他调用者共享的实例。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 行为与约束

目录 module 名 c.<base> 或 ws.<base>；真实系统 catalog 也接受 telnet_debug/http_debug/http_server 短别名并归一为 ws.*。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 默认值

{}

##### 行为与约束

加载选项表；未知字段拒绝，数据被框架保留用于该实例。

#### options.instance_mode

##### 名称

options.instance_mode

##### 类型

"singleton"|"multiple"

##### 必填

false

##### 默认值

定义首次模式；新定义 singleton

##### 行为与约束

单例只有一个实例；多例可按 id 创建/复用。已有定义省略时沿用原模式。

#### options.id

##### 名称

options.id

##### 类型

positive integer

##### 必填

false

##### 行为与约束

多例编号，形成 name#id；省略且模式为 multiple 时创建新实例。单例不接受编号。

#### options.args

##### 名称

options.args

##### 类型

table|nil

##### 必填

false

##### 默认值

{}

##### 行为与约束

传给 init 的启动参数表；按 MQ codec 规则编码，重启保留原值。

#### options.auto_restart

##### 名称

options.auto_restart

##### 类型

boolean|nil

##### 必填

false

##### 默认值

定义值（默认 false）

##### 行为与约束

仅单例支持；自动重启读取可信重启来源，失败保留旧实例并记录错误。

#### options.timeout_ms

##### 名称

options.timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 默认值

call_timeout_ms

##### 行为与约束

等待 READY 的毫秒数；超时只结束本次等待。

### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

精确实例名；单例为定义名，多例为 name#id。可用于 module.call/send、status、stop/restart。

### 失败方式

#### INVALID_EXTENSION_NAME

##### 错误码/代码

INVALID_EXTENSION_NAME

##### 行为与约束

名称不是合法 c.<base>/ws.<base> 或未知短名；修正名称或配置文件。

#### INVALID_CONFIG

##### 错误码/代码

INVALID_CONFIG

##### 行为与约束

instance_mode、id、args、auto_restart 或 timeout 非法；拒绝加载。

#### MODULE_NOT_READY / TIMEOUT

##### 错误码/代码

MODULE_NOT_READY / TIMEOUT

##### 行为与约束

目标未在等待期限内 READY；只表示本次等待结果，不代表实例未创建或被回滚。

#### NO_INSTANCE / INVALID_INSTANCE_NUMBER

##### 错误码/代码

NO_INSTANCE / INVALID_INSTANCE_NUMBER

##### 行为与约束

精确目标不存在或编号非法；先加载正确实例。

#### RESTART_PENDING / RESTART_BUSY / INSTANCE_ACTION_BUSY

##### 错误码/代码

RESTART_PENDING / RESTART_BUSY / INSTANCE_ACTION_BUSY

##### 行为与约束

同一实例已有重启/生命周期操作；等待当前操作完成，不要重复提交。

### 限制与注意

- module.load 可 yield；源码 prepare、普通 coroutine、测试 predicate/micro 和关闭期间拒绝。
- 返回名称或接纳只表示加载/投递被接受，不表示业务处理完成；需要结果时用 module.call。
- 实例名不是世代号；重启后同名新 VM 不能被旧 RPC 误认。框架负责 RPC 世代校验。
- 自动重启与手动 restart 都读取新来源；仅修改磁盘原始 WS 不代表已有产物自动改变。

### 具体示例

#### 单例与多例

##### 标题

单例与多例

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {init = function()
    local config = module.load("ws.config")
    local room = module.load("ws.room", {instance_mode = "multiple", id = 17, args = {name = "lobby"}})
    print(config, room)
end}
```

#### 等待 READY 并调用

##### 标题

等待 READY 并调用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
local counter = module.load("ws.counter", {timeout_ms = 5000, args = {initial = 1}})
print(module.call(counter, "lua", "add", 2))
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## 添加 C 具名 module

实现状态：**implemented**；契约来源：`docs/api/data/extension_guide.json`，条目 `guide-add-c-module`。

### 名称

添加 C 具名 module

### 完整签名

modules/c/<base>/module.c + ws_native_module_v1 → module.dylib/.so → module.load("c.<base>")

### 分类

添加具名 module

### 用途

用版本化 C SDK 实现与 WS module 共享 VM/MQ/监督生命周期的原生模块。

### 行为与约束

- C module 放在 modules/c/<base>/module.c。动态库只导出唯一入口 ws_native_module_v1，返回只读 WsNativeModuleV1 descriptor；不要包含 Lua 头文件、链接另一份 Lua 或依赖宿主全局符号。
- descriptor 声明 name、version、records、methods、create/init/destroy。宿主验证 ABI 版本、struct_size 和 schema 后，为每个实例分别 create，再在框架 Task 中 init。
- 所有 Lua 访问都通过版本化 WsNativeHostV1 函数表：栈索引 1-based，字符串是借用字节，必须在 yield/retain 前复制；只能由当前 worker 访问，不能从插件自建线程进入。
- 构建输出 BUILD/modules/c/<base>/module.dylib（macOS）或 module.so（Linux）。可信配置可用 module_paths.c 指定搜索根，或用 native_library 显式声明库路径，与 entry_script 二选一。
- module.load("c.<base>") 与 WS module 使用同一实例/MQ/生命周期规则。动态库在进程内保留至所有实例、回调和终结器结束；当前没有 C 二进制热卸载或热替换。

### 实现状态

implemented

### 适用语言/范围

C

### 参数

#### 1. module.c

##### 名称

1. module.c

##### 类型

步骤

##### 必填

true

##### 行为与约束

实现 descriptor 与 handler；库内不保存实例可变状态到进程全局，每个 create 独立分配。

#### 2. ws_native_module_v1

##### 名称

2. ws_native_module_v1

##### 类型

步骤

##### 必填

true

##### 行为与约束

唯一公开入口，返回静态 WsNativeModuleV1；C++ 实现使用 extern "C"。入口只返回元数据，不创建 VM 状态。

#### 3. create/init/destroy

##### 名称

3. create/init/destroy

##### 类型

步骤

##### 必填

true

##### 行为与约束

create 同步、不调用 WS，失败前把部分分配写入 *instance 供 destroy 回收；init 以 args 表为首值并可等待；destroy 在 Task/VM/finalizer 关闭后调用一次，不 yield。

#### 4. 构建

##### 名称

4. 构建

##### 类型

步骤

##### 必填

true

##### 行为与约束

使用 tools/build_framework_modules.py 或项目构建流程产出 module.dylib/.so；编译只用 SDK 头，不链接 Lua。

#### 5. module_paths.c / native_library

##### 名称

5. module_paths.c / native_library

##### 类型

步骤

##### 必填

false

##### 行为与约束

module_paths.c 配置普通目录搜索根；可信配置也可用 native_library 显式声明动态库路径。

#### 6. module.load

##### 名称

6. module.load

##### 类型

步骤

##### 必填

true

##### 行为与约束

运行期装载并等待 READY；返回 c.<base> 精确实例名，后续通过 MQ 调用。

### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

精确实例名，例如 c.counter 或 c.counter#7；用于 module.call/send 和生命周期操作。

### 失败方式

#### dlopen/符号错误

##### 错误码/代码

dlopen/符号错误

##### 行为与约束

库不存在、入口缺失或依赖不满足；检查 module_paths/native_library 和构建产物。

#### ABI/struct_size 不匹配

##### 错误码/代码

ABI/struct_size 不匹配

##### 行为与约束

descriptor_abi、host_abi 或结构大小与宿主不一致；按当前 SDK 重新编译。

#### invalid descriptor/schema

##### 错误码/代码

invalid descriptor/schema

##### 行为与约束

名字、版本、record/method 或类型语法非法；宿主拒绝装载并保留旧实例。

#### NATIVE_STACK / 类型错误

##### 错误码/代码

NATIVE_STACK / 类型错误

##### 行为与约束

栈索引、top 截断或 getter 类型不合法；属于可恢复 Task 错误，修正 handler。

#### create/init 失败

##### 错误码/代码

create/init 失败

##### 行为与约束

初始化返回失败或抛错；新实例不 READY。已分配资源必须可由 destroy 回收。

### 限制与注意

- 原生 module 不等于公共函数库：其他 VM 不能直接引用其 C 函数；跨实例仍走 module.call/send。
- ByteBuf 可经 MQ sidecar 传递，socket、函数、任意 userdata 和原生地址默认拒绝。
- 当前不支持动态卸载或 C 代码热替换；升级 .so/.dylib 需要重启宿主进程。
- SIGSEGV、内存破坏等仍是进程级致命错误，由外部重启恢复；不要用阻塞 IO 或无限计算假装异步。

### 具体示例

#### 最小 descriptor（结构示意）

##### 标题

最小 descriptor（结构示意）

##### 适用语言/范围

c

##### 错误码/代码

```c
#include "native/ws_native.h"

static int add(const WsNativeHostV1 *host, WsNativeCall *call) {
    int64_t left = host->get_integer(call, 1);
    int64_t right = host->get_integer(call, 2);
    host->push_integer(call, left + right);
    return 1;
}

static const WsNativeMethodV1 methods[] = {
    {"add", "add two integers", NULL, 0, NULL, 0, add}
};

static const WsNativeModuleV1 module = {
    WS_NATIVE_ABI_V1, sizeof(WsNativeModuleV1), "c.math", "1.0.0",
    "example", NULL, 0, methods, 1, NULL, NULL, NULL
};

WS_NATIVE_EXPORT const WsNativeModuleV1 *ws_native_module_v1(void) {
    return &module;
}
```

#### 加载原生 module

##### 标题

加载原生 module

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {init = function()
    local math = module.load("c.math")
    print(module.call(math, "lua", "add", 20, 22))
end}
```

### 实现来源

src/native/ws_native.h

### 源码溯源

- `src/native/ws_native.h`；SHA-256 `7482516058cccf796465c516bf00bc64d4e74e7035a6067d682d1ad637101409`；[实现归属](http://127.0.0.1:8770/p/ws/?node=native_modules)。


