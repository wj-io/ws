# 统一业务调试工具：业务调试扩展

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `debug.list` — 管理端查询当前READY实例的工具快照。（implemented）
- `debug.unregister` — 撤销当前VM自己的工具。（implemented）
- `debug.register` — 注册一次业务功能，由Telnet和Web共用。（implemented）
- `debug.call` — 在精确业务实例VM中执行已注册功能。（implemented）

---

## debug.list

实现状态：**implemented**；契约来源：`docs/api/data/debug.json`，条目 `debug-list`。

### 名称

debug.list

### 完整签名

debug.list(instance?) → providers

### 分类

业务调试扩展

### 用途

管理端查询当前READY实例的工具快照。

### 行为与约束

- 仅真实内置调试模块或显式admin_modules授权实例可调用。同步、不yield、不读FS；总目录wire超过1MiB拒绝，使用instance过滤。
- incarnation必须随点击快照交给call；不共享业务对象或回调指针。

### 实现状态

implemented

### 适用语言/范围

Lua（兼容入口）

### 参数

#### instance

##### 名称

instance

##### 类型

string|nil

##### 行为与约束

可选精确实例名；默认所有READY实例。

##### 必填

false

### 返回值

#### providers

##### 名称

providers

##### 类型

table[]

##### 行为与约束

连续数组；每项{instance:string,incarnation:integer,tools:table[]}；tools为复制的定义，移除handler。无匹配返回空数组，未READY不返回。

##### 必填

true

### 失败方式

#### DEBUG_* / ADMIN_*

##### 错误码/代码

DEBUG_* / ADMIN_*

##### 行为与约束

非法定义、参数、权限、预算或生命周期失败抛异常；已接纳执行的失败返回result.ok=false。安全ERROR限流记录，不输出参数或原始异常。

### 限制与注意

- 注册项属于当前VM，关闭自动撤销；不启动调试监听、不自动开启统计。

### 具体示例

#### 调用示意；完整可运行WS见examples/debug_tools

##### 标题

调用示意；完整可运行WS见examples/debug_tools

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local tools=require("ws.debug"); local providers=tools.list("cache#3")
```

### 实现来源

src/diagnostics/debug_tools.inc

### 源码溯源

- `src/diagnostics/debug_tools.inc`；SHA-256 `84a9e9a6fe05cfd5eb708ec34b71b4abc7084ed28f5d4ad045de7bc55b8cba45`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debug)。


---

## debug.unregister

实现状态：**implemented**；契约来源：`docs/api/data/debug.json`，条目 `debug-unregister`。

### 名称

debug.unregister

### 完整签名

debug.unregister(name) → removed

### 分类

业务调试扩展

### 用途

撤销当前VM自己的工具。

### 行为与约束

- 不yield；不影响其它实例同名工具。已进入回调的调用可能继续，尚未开始的调用会因工具缺失失败。

### 实现状态

implemented

### 适用语言/范围

Lua（兼容入口）

### 参数

#### name

##### 名称

name

##### 类型

string

##### 行为与约束

注册时的工具名。

##### 必填

true

### 返回值

#### removed

##### 名称

removed

##### 类型

boolean

##### 行为与约束

存在并撤销返回true；不存在返回false，属于正常控制流。

##### 必填

true

### 失败方式

#### DEBUG_* / ADMIN_*

##### 错误码/代码

DEBUG_* / ADMIN_*

##### 行为与约束

非法定义、参数、权限、预算或生命周期失败抛异常；已接纳执行的失败返回result.ok=false。安全ERROR限流记录，不输出参数或原始异常。

### 限制与注意

- 注册项属于当前VM，关闭自动撤销；不启动调试监听、不自动开启统计。

### 具体示例

#### 调用示意；完整可运行WS见examples/debug_tools

##### 标题

调用示意；完整可运行WS见examples/debug_tools

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local tools=require("ws.debug"); tools.unregister("cache")
```

### 实现来源

src/diagnostics/debug_tools.inc

### 源码溯源

- `src/diagnostics/debug_tools.inc`；SHA-256 `84a9e9a6fe05cfd5eb708ec34b71b4abc7084ed28f5d4ad045de7bc55b8cba45`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debug)。


---

## debug.register

实现状态：**implemented**；契约来源：`docs/api/data/debug.json`，条目 `debug-register`。

### 名称

debug.register

### 完整签名

debug.register(spec) → true

### 分类

业务调试扩展

### 用途

注册一次业务功能，由Telnet和Web共用。

### 行为与约束

- 在module init或任务中注册；每VM最多16个工具，整个元数据目录wire最多128KiB。定义被校验并复制，后续修改原表不影响已注册项；回调仍保留自己的业务闭包。
- 注册与撤销不yield、不走MQ；目录独立于调试服务，调试服务稍后加载也能发现。失败保留旧目录。

### 实现状态

implemented

### 适用语言/范围

Lua（兼容入口）

### 参数

#### spec

##### 名称

spec

##### 类型

table

##### 行为与约束

普通无metatable定义表；未知字段拒绝。

##### 必填

true

#### spec.name

##### 名称

spec.name

##### 类型

string

##### 行为与约束

必填工具名，1..64字节，ASCII字母开头，后接字母/数字/_/-。同VM不能重复。

##### 必填

true

#### spec.title

##### 名称

spec.title

##### 类型

string

##### 行为与约束

可选标题，默认name，最多256字节。

##### 必填

false

#### spec.commands

##### 名称

spec.commands

##### 类型

table[]

##### 行为与约束

必填非空连续数组，最多32项；每项name唯一且沿工具名的ASCII/64字节规则，handler函数必填。

##### 必填

true

#### spec.commands[].summary

##### 名称

spec.commands[].summary

##### 类型

string

##### 行为与约束

默认空串，最多1024字节。

##### 必填

false

#### spec.commands[].handler

##### 名称

spec.commands[].handler

##### 类型

function(args) → value

##### 行为与约束

所属VM回调，可yield，返回一个codec可复制值；nil允许。不是跨VM函数。

##### 必填

true

#### spec.commands[].mutating

##### 名称

spec.commands[].mutating

##### 类型

boolean

##### 行为与约束

默认false；true时两端要求确认，原生call需confirmed=true。

##### 必填

false

#### spec.commands[].confirm

##### 名称

spec.commands[].confirm

##### 类型

string

##### 行为与约束

可选确认提示，最多256字节。

##### 必填

false

#### spec.commands[].params

##### 名称

spec.commands[].params

##### 类型

table[]

##### 行为与约束

默认空；最多16项{name,type,required?,description?}，名称规则同工具名，type为string/integer/number/boolean；required默认false，description默认空、最多1024字节。不支持隐式类型转换；未知参数拒绝，字符串值最多16384字节，数字必须有限。 confirm为终端确认保留名，不能用作参数名。

##### 必填

false

#### spec.page

##### 名称

spec.page

##### 类型

table

##### 行为与约束

可选{title?,sections?}；title默认工具标题。sections最多32项{type,command}，type=table/metrics/form/json，command必须存在；未定义页面也有自动表单及JSON输出。仅声明式页面，不执行自定义JS/HTML。 每个command最多一个section，用于选择展示布局；全部命令始终提供操作表单，未指定布局的结果显示JSON。

##### 必填

false

### 返回值

#### true

##### 名称

true

##### 类型

boolean

##### 行为与约束

注册成功；不会执行handler。

##### 必填

true

### 失败方式

#### DEBUG_* / ADMIN_*

##### 错误码/代码

DEBUG_* / ADMIN_*

##### 行为与约束

非法定义、参数、权限、预算或生命周期失败抛异常；已接纳执行的失败返回result.ok=false。安全ERROR限流记录，不输出参数或原始异常。

### 限制与注意

- 注册项属于当前VM，关闭自动撤销；不启动调试监听、不自动开启统计。

### 具体示例

#### 调用示意；完整可运行WS见examples/debug_tools

##### 标题

调用示意；完整可运行WS见examples/debug_tools

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local tools=require("ws.debug")
tools.register({name="cache",commands={{name="stats",handler=function(args) return {entries=12} end}}})
```

### 实现来源

src/diagnostics/debug_tools.inc

### 源码溯源

- `src/diagnostics/debug_tools.inc`；SHA-256 `84a9e9a6fe05cfd5eb708ec34b71b4abc7084ed28f5d4ad045de7bc55b8cba45`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debug)。


---

## debug.call

实现状态：**implemented**；契约来源：`docs/api/data/debug.json`，条目 `debug-call`。

### 名称

debug.call

### 完整签名

debug.call(instance, tool, command, args, options) → result

### 分类

业务调试扩展

### 用途

在精确业务实例VM中执行已注册功能。

### 行为与约束

- 调用yield等待管理任务完成；复用原生管理执行预算，不经过业务dispatch，不解析/编译执行源码。回调在所属VM运行，可yield；单次返回一个可复制值，禁止循环表/函数/原生对象。
- 调用前权限、世代、容量失败抛异常；执行失败返回ok=false。TIMEOUT/取消/页面离开不保证撤销副作用，不自动重试；任务时间/指令限制对长期阻塞C存在原管理执行限制。
- 注册业务工具不授予业务ws.admin权限；列表和调用都必须经管理入口认证。失败日志为ws.debug安全摘要，按实例每秒最多一条，附累计失败计数；普通缺失撤销不记ERROR。

### 实现状态

implemented

### 适用语言/范围

Lua（兼容入口）

### 参数

#### instance

##### 名称

instance

##### 类型

string

##### 行为与约束

精确实例名，必须READY；仅管理授权调用方。

##### 必填

true

#### tool

##### 名称

tool

##### 类型

string

##### 行为与约束

工具名。

##### 必填

true

#### command

##### 名称

command

##### 类型

string

##### 行为与约束

已注册命令名。

##### 必填

true

#### args

##### 名称

args

##### 类型

table

##### 行为与约束

普通参数表，按定义逐项检查；快照wire<=64KiB，不传函数或userdata。

##### 必填

true

#### options

##### 名称

options

##### 类型

table

##### 行为与约束

必填预算与世代选项。

##### 必填

true

#### options.expected_incarnation

##### 名称

options.expected_incarnation

##### 类型

integer

##### 行为与约束

必填目标世代，>=1；不匹配ADMIN_INSTANCE_CHANGED，未执行。

##### 必填

true

#### options.confirmed

##### 名称

options.confirmed

##### 类型

boolean

##### 行为与约束

默认false；有副作用命令必须true。

##### 必填

false

#### options.timeout_ms

##### 名称

options.timeout_ms

##### 类型

integer

##### 行为与约束

默认1000，1..60000毫秒。

##### 必填

false

#### options.instruction_limit

##### 名称

options.instruction_limit

##### 类型

integer

##### 行为与约束

默认1000000，1000..100000000。

##### 必填

false

#### options.memory_limit_bytes

##### 名称

options.memory_limit_bytes

##### 类型

integer

##### 行为与约束

默认8388608，65536..67108864；活动分配增长预算，不是整个VM堆大小。

##### 必填

false

#### options.max_output_bytes

##### 名称

options.max_output_bytes

##### 类型

integer

##### 行为与约束

默认65536，1024..1048576；结构化返回wire预算。

##### 必填

false

#### options.echo_print

##### 名称

options.echo_print

##### 类型

boolean

##### 行为与约束

默认false；工具回调使用原VM print，沿业务原输出规则，本参数不捕获也不改变回调print。

##### 必填

false

### 返回值

#### result.ok

##### 名称

result.ok

##### 类型

boolean

##### 行为与约束

回调与结果复制全部成功为true。

##### 必填

true

#### result.data

##### 名称

result.data

##### 类型

any

##### 行为与约束

ok=true时的单个结构化结果；nil时字段缺失。

##### 必填

true

#### result.error

##### 名称

result.error

##### 类型

string|nil

##### 行为与约束

失败诊断，调用方不得将原始错误写入日志。

##### 必填

true

#### result.incarnation

##### 名称

result.incarnation

##### 类型

integer

##### 行为与约束

已绑定目标世代。

##### 必填

true

#### result.output

##### 名称

result.output

##### 类型

string

##### 行为与约束

兼容管理执行结果字段，工具调用为空字符串。

##### 必填

true

#### result.values

##### 名称

result.values

##### 类型

string[]

##### 行为与约束

兼容字段，工具调用为空数组。

##### 必填

true

#### result.truncated

##### 名称

result.truncated

##### 类型

boolean

##### 行为与约束

工具结果不截断：超预算失败；通常false。

##### 必填

true

### 失败方式

#### ADMIN_FORBIDDEN / NO_INSTANCE / MODULE_NOT_READY / ADMIN_INSTANCE_CHANGED / BACKPRESSURE

##### 错误码/代码

ADMIN_FORBIDDEN / NO_INSTANCE / MODULE_NOT_READY / ADMIN_INSTANCE_CHANGED / BACKPRESSURE

##### 行为与约束

接纳前权限、实例状态、世代或容量检查失败，抛异常，不执行回调。

#### DEBUG_* / ADMIN_OPTIONS / OUT_OF_MEMORY

##### 错误码/代码

DEBUG_* / ADMIN_OPTIONS / OUT_OF_MEMORY

##### 行为与约束

非法定义、参数或预算选项抛异常；已接纳任务的参数校验、回调异常、超时、指令/内存耗尽及结果不可复制返回ok=false。结果不可复制或超大小为DEBUG_RESULT_INVALID，超时/取消不证明撤销副作用。

### 限制与注意

- 注册项属于当前VM，关闭自动撤销；不启动调试监听、不自动开启统计。

### 具体示例

#### 调用示意；完整可运行WS见examples/debug_tools

##### 标题

调用示意；完整可运行WS见examples/debug_tools

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local tools=require("ws.debug")
local p=tools.list("cache#3")[1]
local result=tools.call(p.instance,"cache","stats",{}, {expected_incarnation=p.incarnation})
```

### 实现来源

src/diagnostics/debug_tools.inc

### 源码溯源

- `src/diagnostics/debug_tools.inc`；SHA-256 `84a9e9a6fe05cfd5eb708ec34b71b4abc7084ed28f5d4ad045de7bc55b8cba45`；[实现归属](http://127.0.0.1:8770/p/ws/?node=debug)。


