# 管理能力与目标 VM 执行：管理API

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `admin.modules` — 查看当前进程已创建的全部module实例和运行状态。（implemented）
- `admin.set_stats` — 显式开启或关闭额外运行统计，默认关闭。（implemented）
- `admin.exec` — 在指定业务module的VM中执行WS脚本并等待结果。（implemented）
- `admin.log` — 从进程内管理 module 查询和调整日志状态。（implemented）
- `admin.stats_status` — 读取额外统计开关及采样代次。（implemented）
- `admin.status` — 查看指定精确实例的管理快照。（implemented）
- `admin.runtime_info` — 读取实际运行版本和当前引擎能力。（implemented）

---

## admin.modules

实现状态：**implemented**；契约来源：`docs/api/data/admin.json`，条目 `admin-modules`。

### 名称

admin.modules

### 完整签名

admin.modules() -> instances

### 分类

管理API

### 用途

查看当前进程已创建的全部module实例和运行状态。

### 行为与约束

- 真实内置系统管理module ws.telnet_debug / ws.http_debug的VM由框架按可信来源自动取得ws.admin；不必再配置admin_modules。自定义管理module继续通过可信配置admin_modules的精确实例名单授权。仅同名、复制源码、package声明或module.load参数不能取得内置身份；未授权使用报ADMIN_FORBIDDEN。
- 所有接口在框架owner线程调用；exec/exec_file等待操作要求managed Task；即时接口不yield，仍受源码准备、关闭状态和测试副作用检查。生产测试文件与ws.test隔离继续有效。
- 返回独立快照，包括已停止/失败但仍由框架保留的实例；没有创建实例的定义不在列表。
- 统计默认关闭，关闭时保留基础状态，不执行额外内存/CPU查询；开启后才填充统计字段。
- Luaheap、ByteBuf配额计费、MQ计费和网络排队分列，不能求和冒充实例RSS。

### 参数



### 返回值

#### instances

##### 名称

instances

##### 类型

table[]

##### 行为与约束

以精确实例为单位的快照数组。

#### info.name

##### 名称

info.name

##### 类型

string

##### 行为与约束

精确实例名，多例使用#id或已登记的自定义名称。

#### info.definition

##### 名称

info.definition

##### 类型

string

##### 行为与约束

module定义名。

#### info.number

##### 名称

info.number

##### 类型

integer

##### 行为与约束

多例编号；单例为0。

#### info.incarnation

##### 名称

info.incarnation

##### 类型

integer

##### 行为与约束

本次VM世代，重启变化。

#### info.state

##### 名称

info.state

##### 类型

string

##### 行为与约束

CREATED/LOADING/STARTING/READY/QUIESCING/CLOSED/FAILED。

#### info.active

##### 名称

info.active

##### 类型

integer

##### 行为与约束

当前managed task数，含管理脚本。

#### info.queued

##### 名称

info.queued

##### 类型

integer

##### 行为与约束

本实例MQ排队消息数。

#### info.sessions

##### 名称

info.sessions

##### 类型

integer

##### 行为与约束

本实例等待中的RPC会话数，不是telnet连接数。

#### info.desired

##### 名称

info.desired

##### 类型

boolean

##### 行为与约束

框架是否期望实例继续运行。

#### info.restart_pending

##### 名称

info.restart_pending

##### 类型

boolean

##### 行为与约束

是否尚有手动/自动重启未完成，含自动退避、后台准备、提交及新VM的STARTING；旧READY准备期间仍可为true。完成READY/FAILED或取消后false。

#### info.restart_error

##### 名称

info.restart_error

##### 类型

string|nil

##### 行为与约束

最近重启准备/新VM初始化失败或取消说明，最多2047字节；无错时nil。接纳新请求和进入READY时清空；旧VM仍READY也可能有准备失败错误。

#### info.failure

##### 名称

info.failure

##### 类型

string|nil

##### 行为与约束

已有失败原因，没有则nil。

#### info.stats_enabled

##### 名称

info.stats_enabled

##### 类型

boolean

##### 行为与约束

额外统计开关；默认false。

#### info.stats_generation

##### 名称

info.stats_generation

##### 类型

integer

##### 行为与约束

统计开关的代次；不能跨代计算CPU差值。

#### info.lua_heap_bytes

##### 名称

info.lua_heap_bytes

##### 类型

integer|nil

##### 行为与约束

仅统计开启时查询当前Lua堆字节，不触发完整GC；不是RSS。

#### info.buffer_charged_bytes

##### 名称

info.buffer_charged_bytes

##### 类型

integer|nil

##### 行为与约束

仅统计开启时返回ByteBuf owner配额计费，可重复计入共享块，不能当物理内存相加。

#### info.buffer_views

##### 名称

info.buffer_views

##### 类型

integer|nil

##### 行为与约束

当前owner的ByteBuf视图数。

#### info.buffer_pins

##### 名称

info.buffer_pins

##### 类型

integer|nil

##### 行为与约束

当前owner的ByteBuf pin数。

#### info.mq_charged_bytes

##### 名称

info.mq_charged_bytes

##### 类型

integer

##### 行为与约束

实例MQ已有的payload预算计费，始终可读；不新增采样，也不是物理内存。

#### info.net_sockets

##### 名称

info.net_sockets

##### 类型

integer|nil

##### 行为与约束

当前owner的socket数。

#### info.net_pending

##### 名称

info.net_pending

##### 类型

integer|nil

##### 行为与约束

当前owner待处理网络操作数。

#### info.net_write_bytes

##### 名称

info.net_write_bytes

##### 类型

integer|nil

##### 行为与约束

当前owner排队发送计费字节。

#### info.task_cpu_ns

##### 名称

info.task_cpu_ns

##### 类型

integer|nil

##### 行为与约束

当前统计代/VM世代内task resume片段累计线程CPU纳秒。

#### info.cpu_available

##### 名称

info.cpu_available

##### 类型

boolean|nil

##### 行为与约束

统计开启时线程CPU时钟是否可用；不可用时不计算CPU百分比。

#### info.sampled_at_ns

##### 名称

info.sampled_at_ns

##### 类型

integer|nil

##### 行为与约束

开启统计时采样的单调时钟纳秒；同一快照各行相同。

#### info.shutdown_pending

##### 名称

info.shutdown_pending

##### 类型

boolean

##### 行为与约束

是否正在执行旧VM的关闭回调；此时为QUIESCING，不接纳新业务，不允许重复启动/重启。回调结束、失败或超时并完成旧VM清理后为false。

#### info.shutdown_error

##### 名称

info.shutdown_error

##### 类型

string|nil

##### 行为与约束

最近一次关闭回调报错/超时或关闭清理异常，最多2047字节；没有时nil。下一次关闭尝试开始时清空，新VM成功进入READY仍保留该诊断。此错误按约定不阻止强制旧关后的新实例启动。

### 具体示例

#### 查看全部实例

##### 标题

查看全部实例

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local admin=require("ws.admin")
for _,info in ipairs(admin.modules()) do print(info.name,info.state,info.active) end
```

### 限制与注意

- 快照不yield；读内存不会强制执行完整GC。CPU统计覆盖Lua/C/GC/hook等task resume片段，不完整归属VM启动/析构及调度器成本；同步启动其它VM的成本可能计入调用方片段。
- 重启名称返回只表示接纳；结合restart_pending/restart_error/state/incarnation查看新来源是否成功生效，准备失败可保留旧VM继续READY。

### 失败方式



### 实现来源

src/admin/runtime_adapter.inc

### 适用语言/范围

Lua

### 实现状态

implemented

### 源码溯源

- `src/admin/runtime_adapter.inc`；SHA-256 `f8485934fc4d76b0d8cef659a207e40fc3b0d267b6144fc4dbd0d0214c5c45f4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=admin)。


---

## admin.set_stats

实现状态：**implemented**；契约来源：`docs/api/data/admin.json`，条目 `admin-set-stats`。

### 名称

admin.set_stats

### 完整签名

admin.set_stats(enabled) -> enabled

### 分类

管理API

### 用途

显式开启或关闭额外运行统计，默认关闭。

### 行为与约束

- 真实内置系统管理module ws.telnet_debug / ws.http_debug的VM由框架按可信来源自动取得ws.admin；不必再配置admin_modules。自定义管理module继续通过可信配置admin_modules的精确实例名单授权。仅同名、复制源码、package声明或module.load参数不能取得内置身份；未授权使用报ADMIN_FORBIDDEN。
- 所有接口在框架owner线程调用；exec/exec_file等待操作要求managed Task；即时接口不yield，仍受源码准备、关闭状态和测试副作用检查。生产测试文件与ws.test隔离继续有效。
- 关闭时不进行每次任务的CPU时钟读取，也不运行额外持续采样。模块/MQ原有调度计数不受影响。
- 从关闭切换到开启时重置当前实例CPU累计并建立新的统计代；重复开启幂等；关闭后后续快照统计字段为nil。CPU百分比必须用同一统计代、同一incarnation的两次快照差值计算。

### 参数

#### enabled

##### 名称

enabled

##### 类型

boolean

##### 必填

true

##### 行为与约束

true开启，false关闭。

### 返回值

#### enabled

##### 名称

enabled

##### 类型

boolean

##### 行为与约束

操作后开关状态。

### 具体示例

#### 按需统计

##### 标题

按需统计

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local admin=require("ws.admin")
admin.set_stats(true)
-- 读取两次快照计算区间CPU
admin.set_stats(false)
```

### 限制与注意



### 失败方式



### 实现来源

src/admin/runtime_adapter.inc

### 适用语言/范围

Lua

### 实现状态

implemented

### 源码溯源

- `src/admin/runtime_adapter.inc`；SHA-256 `f8485934fc4d76b0d8cef659a207e40fc3b0d267b6144fc4dbd0d0214c5c45f4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=admin)。


---

## admin.exec

实现状态：**implemented**；契约来源：`docs/api/data/admin.json`，条目 `admin-exec`。

### 名称

admin.exec

### 完整签名

admin.exec(instance_name, source[, options]) -> result

### 分类

管理API

### 用途

在指定业务module的VM中执行WS脚本并等待结果。

### 行为与约束

- 真实内置系统管理module ws.telnet_debug / ws.http_debug的VM由框架按可信来源自动取得ws.admin；不必再配置admin_modules。自定义管理module继续通过可信配置admin_modules的精确实例名单授权。仅同名、复制源码、package声明或module.load参数不能取得内置身份；未授权使用报ADMIN_FORBIDDEN。
- 所有接口在框架owner线程调用；exec/exec_file等待操作要求managed Task；即时接口不yield，仍受源码准备、关闭状态和测试副作用检查。生产测试文件与ws.test隔离继续有效。
- 管理脚本作为独立managed Task在目标VM运行，绑定精确实例名及incarnation；目标必须READY且有任务额度。可使用该VM的全局状态和受控require权限，不自动获得已有函数的lexical local/upvalue。
- 使用内部WS管理编译profile：WS语法、显式类型及已知SDK参与检查，未知动态全局和项目require结果保守处理；不等价于production严格构建，也不复用可信配置权限。不读取当前磁盘业务文件、不执行编译期import。
- print仅覆盖新脚本的环境，读写其它全局回到目标VM；业务函数自己的print仍使用其原环境。保存的新闭包可以继续使用该VM，但已结束脚本的捕获print关闭，后续调用安全地不再输出。
- 脚本来源和映射有界保留至VM关闭，确保保存的闭包仍按正确owner解析require并显示原WS来源。预算耗尽明确拒绝，不删除仍可能被引用的来源。
- 超时/指令取消是Lua协作边界，等待RPC/网络会解除相应等待；不能抢占阻塞的第三方C函数。错误和取消不回滚此前修改，不能保证撤销已发送MQ、已启动子任务或外部副作用。
- 内存预算只在本脚本装载/执行切片临时包裹目标VM原Lua allocator，结束后恢复；默认普通业务不增加此分配计数。由脚本触发的GC/finalizer分配计入该活动；不覆盖C库外部分配。
- options.echo_print=true 时，将本次捕获 print 新生成的有界字节同时直接写到进程 stdout；默认 false。只复用安全渲染结果，不调用业务 print 或 __tostring，返回值不额外打印；终端回显和返回捕获共享 max_output_bytes 预算。脚本结束后保存的 print 闭包对捕获和回显同时关闭。
- 回显是尽力而为：stdout 满、关闭、写入出错或达到有界写次数时停止本次脚本后续回显，不阻塞等待可写、不向脚本抛回显错误、不重试脚本，result.output 仍保留预算内捕获。使用线程局部 SIGPIPE 屏蔽，不改变进程信号处置；写入期间临时设置 stdout open-file-description 的 O_NONBLOCK 并恢复，因此共享同一描述的外部并发写入仍可能观察到短暂非阻塞标志。
- options.expected_incarnation 可绑定预先读取的精确 VM 世代；正整数且不匹配时在脚本执行前抛 ADMIN_INSTANCE_CHANGED。省略时绑定本次调用开始读取的目标世代；编译/分配重入后仍核对同一世代，避免把原请求悄悄执行到重启后的 VM。该检查不回滚已经发生的业务状态。

### 参数

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 必填

true

##### 行为与约束

精确实例名（多例可为 #id 或自定义名称），必须存在且 READY；不使用定义组名、裸 base 或负载均衡。

#### source

##### 名称

source

##### 类型

string

##### 必填

true

##### 行为与约束

WS源码，至多65536字节，不是Lua字节码。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

每次执行的预算与回显选项；省略时采用下方 options.* 的默认值，未知字段或非法类型/范围拒绝。

##### 默认值

{}

#### options.timeout_ms

##### 名称

options.timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

执行时限，毫秒，1..60000。

##### 默认值

1000

#### options.instruction_limit

##### 名称

options.instruction_limit

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

Lua指令预算，1000..100000000。

##### 默认值

1000000

#### options.max_output_bytes

##### 名称

options.max_output_bytes

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

捕获打印与返回值展示的总输出预算，1024..1048576字节。

##### 默认值

65536

#### options.memory_limit_bytes

##### 名称

options.memory_limit_bytes

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

本脚本装载/执行活动的Lua分配正增长累计预算，65536..67108864字节；不覆盖原生库自行malloc。

##### 默认值

8388608

#### options.echo_print

##### 名称

options.echo_print

##### 类型

boolean|nil

##### 必填

false

##### 默认值

false

##### 行为与约束

是否把本次 print 捕获同时尽力回显到运行进程 stdout；只输出预算内新字节，不额外打印返回值。stdout 满/关闭/错误不改变脚本成功状态或捕获结果。

#### options.expected_incarnation

##### 名称

options.expected_incarnation

##### 类型

integer|nil

##### 必填

false

##### 默认值

本次调用读取的目标 incarnation

##### 行为与约束

可选正整数目标 VM 世代，通常来自 admin.status/module.status；不匹配在执行前抛 ADMIN_INSTANCE_CHANGED。用于批量快照，防止同名实例重启后误执行。

### 返回值

#### result.ok

##### 名称

result.ok

##### 类型

boolean

##### 行为与约束

脚本是否成功结束；不是业务状态回滚承诺。

#### result.output

##### 名称

result.output

##### 类型

string

##### 行为与约束

脚本环境print的有界捕获输出。

#### result.values

##### 名称

result.values

##### 类型

string[]

##### 行为与约束

有界、安全渲染后的返回值，不序列化函数/任意userdata。

#### result.error

##### 名称

result.error

##### 类型

string|nil

##### 行为与约束

编译、预算或执行失败说明。

#### result.truncated

##### 名称

result.truncated

##### 类型

boolean

##### 行为与约束

输出或返回值展示是否截断。

#### result.incarnation

##### 名称

result.incarnation

##### 类型

integer

##### 行为与约束

实际绑定的目标VM世代。

### 具体示例

#### 在目标VM执行

##### 标题

在目标VM执行

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 仅在可信配置admin_modules授权的自定义管理module中使用。
local admin=require("ws.admin")
return {init=function()
 local result=admin.exec("room#7",[[
local module=require("ws.module")
print(module.self())
return 6*7
]])
 print(result.ok,result.output,result.values[1])
end}
```

### 限制与注意

- 编译诊断与脚本错误保存在result.error；未授权、目标不存在/不就绪、参数错误等调用前提失败可抛Lua错误。
- 来源附件每VM最多64个、合计4MiB；脚本结束不代表能删除其留下的闭包。无效/未执行的装载失败不发布可运行来源。
- Lua非yieldable原生回调、__close/__gc清理里的恶意吞错循环与阻塞C调用一样无法保证强抢；管理脚本是受信能力，不是完整资源沙箱。独立spawn_child任务属于已发生的业务副作用，后续切片不继续使用该脚本预算。
- 纯C module的VM也可执行脚本；无WS入口时仅能require内置API和登记类库，不能取得项目源码导入权限。
- 读取已有目标全局可直接使用变量名。global n:integer没有右侧表达式仍会按WS默认初始化写0，不是对现有全局的只读类型声明。
- 安全展示最多32个返回值、table深度3/累计64项、单字符串4096字节；不调用tostring元方法。打印与返回值共享输出预算，错误文本另有约1KiB固定上限。
- echo_print不经过ws.log的日志名/等级/格式/文件路由，只回显该脚本安全print字节；截断预算不是终端完整接收保证。

### 失败方式

#### ADMIN_FORBIDDEN / NO_INSTANCE / MODULE_NOT_READY

##### 错误码/代码

ADMIN_FORBIDDEN / NO_INSTANCE / MODULE_NOT_READY

##### 行为与约束

未授权或目标不满足执行前提。

#### ADMIN_SOURCE_LIMIT / ADMIN_SOURCE_BUDGET / memory/instruction/timeout budget

##### 错误码/代码

ADMIN_SOURCE_LIMIT / ADMIN_SOURCE_BUDGET / memory/instruction/timeout budget

##### 行为与约束

来源容量、Lua分配或执行预算超过限制。

#### ADMIN_INSTANCE_CHANGED

##### 错误码/代码

ADMIN_INSTANCE_CHANGED

##### 行为与约束

expected_incarnation 与调用时捕获的目标 VM 世代不一致，脚本尚未执行。

### 实现来源

src/admin/runtime_adapter.inc

### 适用语言/范围

Lua

### 实现状态

implemented

### 源码溯源

- `src/admin/runtime_adapter.inc`；SHA-256 `f8485934fc4d76b0d8cef659a207e40fc3b0d267b6144fc4dbd0d0214c5c45f4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=admin)。


---

## admin.log

实现状态：**implemented**；契约来源：`docs/api/data/admin.json`，条目 `admin-log`。

### 名称

admin.log

### 完整签名

admin.log(request) -> response

### 分类

管理API

### 用途

从进程内管理 module 查询和调整日志状态。

### 行为与约束

- 真实内置系统管理module ws.telnet_debug / ws.http_debug的VM由框架按可信来源自动取得ws.admin；不必再配置admin_modules。自定义管理module继续通过可信配置admin_modules的精确实例名单授权。仅同名、复制源码、package声明或module.load参数不能取得内置身份；未授权使用报ADMIN_FORBIDDEN。
- 所有接口在框架owner线程调用；exec/exec_file等待操作要求managed Task；即时接口不yield，仍受源码准备、关闭状态和测试副作用检查。生产测试文件与ws.test隔离继续有效。
- 复用ws.log的验证、配置基线/overlay、定时屏蔽、输出和reload逻辑，不另起日志状态。
- request的op可使用已有status/get_config/set_level/set_name_level/set_enabled/set_name_enabled/mute/unmute/list_mutes/configure/reset/flush/reload/config_status等管理操作。status/get_config/reset/list_mutes/flush/reload/config_status 无额外参数；configure 必填 config 配置表；set_enabled 必填 enabled:boolean；set_level 必填 level；具名 setter 另必填 name:string，具名 level 可为 nil 表示继承。mute 必填 rule 及 duration_ms（1..86400000 毫秒），unmute 必填 id；rule 和 config 的字段、范围、默认值及错误行为与 ws.log.mute/configure 一致。

### 参数

#### request

##### 名称

request

##### 类型

table

##### 必填

true

##### 行为与约束

纯数据操作表，必须包含op及该操作所需字段。

### 返回值

#### response

##### 名称

response

##### 类型

table

##### 行为与约束

同管理控制协议的{ok=true,result=...}，参数/配置错误抛Lua错误。

### 具体示例

#### 日志状态和总等级

##### 标题

日志状态和总等级

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local admin=require("ws.admin")
admin.log({op="status"})
admin.log({op="set_level",level="warn"})
```

### 限制与注意

- 不依赖 --admin-socket，不提供 ws log CLI 或本机 socket 日志管理协议；Web/Telnet 管理 module 在自身 VM 直接调用此接口，不 yield。
- reload 仅从已接受的全局缓存重新读取 log 段，不读文件；缺段恢复内置基线，失败保留旧日志设置。config_status 返回 section="log"、configured、global_snapshot_version（缺段0）、reloads、failures、可选last_error，不含文件路径或watch_ms；它描述最近成功应用的基线，不是缓存当前版本。

### 失败方式



### 实现来源

src/admin/runtime_adapter.inc

### 适用语言/范围

Lua

### 实现状态

implemented

### 源码溯源

- `src/admin/runtime_adapter.inc`；SHA-256 `f8485934fc4d76b0d8cef659a207e40fc3b0d267b6144fc4dbd0d0214c5c45f4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=admin)。


---

## admin.stats_status

实现状态：**implemented**；契约来源：`docs/api/data/admin.json`，条目 `admin-stats-status`。

### 名称

admin.stats_status

### 完整签名

admin.stats_status() -> stats

### 分类

管理API

### 用途

读取额外统计开关及采样代次。

### 行为与约束

- 真实内置系统管理module ws.telnet_debug / ws.http_debug的VM由框架按可信来源自动取得ws.admin；不必再配置admin_modules。自定义管理module继续通过可信配置admin_modules的精确实例名单授权。仅同名、复制源码、package声明或module.load参数不能取得内置身份；未授权使用报ADMIN_FORBIDDEN。
- 所有接口在框架owner线程调用；exec/exec_file等待操作要求managed Task；即时接口不yield，仍受源码准备、关闭状态和测试副作用检查。生产测试文件与ws.test隔离继续有效。

### 参数



### 返回值

#### stats.enabled

##### 名称

stats.enabled

##### 类型

boolean

##### 行为与约束

默认false。

#### stats.generation

##### 名称

stats.generation

##### 类型

integer

##### 行为与约束

统计代次。

#### stats.started_at_ns

##### 名称

stats.started_at_ns

##### 类型

integer

##### 行为与约束

本代开始的单调纳秒；尚未启动为0。

### 具体示例

#### 管理module中的调用

##### 标题

管理module中的调用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local admin=require("ws.admin")
print(admin.stats_status().enabled)
```

### 限制与注意



### 失败方式



### 实现来源

src/admin/runtime_adapter.inc

### 适用语言/范围

Lua

### 实现状态

implemented

### 源码溯源

- `src/admin/runtime_adapter.inc`；SHA-256 `f8485934fc4d76b0d8cef659a207e40fc3b0d267b6144fc4dbd0d0214c5c45f4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=admin)。


---

## admin.status

实现状态：**implemented**；契约来源：`docs/api/data/admin.json`，条目 `admin-status`。

### 名称

admin.status

### 完整签名

admin.status(instance_name) -> info | nil

### 分类

管理API

### 用途

查看指定精确实例的管理快照。

### 行为与约束

- 真实内置系统管理module ws.telnet_debug / ws.http_debug的VM由框架按可信来源自动取得ws.admin；不必再配置admin_modules。自定义管理module继续通过可信配置admin_modules的精确实例名单授权。仅同名、复制源码、package声明或module.load参数不能取得内置身份；未授权使用报ADMIN_FORBIDDEN。
- 所有接口在框架owner线程调用；exec/exec_file等待操作要求managed Task；即时接口不yield，仍受源码准备、关闭状态和测试副作用检查。生产测试文件与ws.test隔离继续有效。
- 返回结构同admin.modules的info。不存在返回nil，不进行组名负载均衡。
- shutdown_pending在旧VM关闭回调期间为true；shutdown_error独立保留关闭报错/超时，不代表新的READY实例启动失败。相关生命周期错误同时写ws.module日志。

### 参数

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 必填

true

##### 行为与约束

精确实例名，如room#7。

### 返回值

#### info

##### 名称

info

##### 类型

table|nil

##### 行为与约束

独立状态快照；不存在为nil，字段见admin.modules。

#### info.shutdown_pending

##### 名称

info.shutdown_pending

##### 类型

boolean

##### 行为与约束

是否正在执行旧VM的关闭回调；此时为QUIESCING，不接纳新业务，不允许重复启动/重启。回调结束、失败或超时并完成旧VM清理后为false。

#### info.shutdown_error

##### 名称

info.shutdown_error

##### 类型

string|nil

##### 行为与约束

最近一次关闭回调报错/超时或关闭清理异常，最多2047字节；没有时nil。下一次关闭尝试开始时清空，新VM成功进入READY仍保留该诊断。此错误按约定不阻止强制旧关后的新实例启动。

### 具体示例

#### 管理module中的调用

##### 标题

管理module中的调用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local admin=require("ws.admin")
print(admin.stats_status().enabled)
```

### 限制与注意



### 失败方式



### 实现来源

src/admin/runtime_adapter.inc

### 适用语言/范围

Lua

### 实现状态

implemented

### 源码溯源

- `src/admin/runtime_adapter.inc`；SHA-256 `f8485934fc4d76b0d8cef659a207e40fc3b0d267b6144fc4dbd0d0214c5c45f4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=admin)。


---

## admin.runtime_info

实现状态：**implemented**；契约来源：`docs/api/data/admin.json`，条目 `admin-runtime-info`。

### 名称

admin.runtime_info

### 完整签名

admin.runtime_info() -> info

### 分类

管理API

### 用途

读取实际运行版本和当前引擎能力。

### 行为与约束

- 版本来自统一 VERSION 构建信息，不由前端硬编码。该接口准确报告当前进程热更新和 Web 采集接入能力；源码映射不代表支持完整热更新。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数



### 返回值

#### info

##### 名称

info

##### 类型

table

##### 行为与约束

运行内核与能力快照。

#### info.ws_version

##### 名称

info.ws_version

##### 类型

string

##### 行为与约束

WS 产品版本。

#### info.lua_base

##### 名称

info.lua_base

##### 类型

string

##### 行为与约束

内部 Lua 内核基线。

#### info.process_id

##### 名称

info.process_id

##### 类型

integer

##### 行为与约束

操作系统进程号。

#### info.hot_update_supported

##### 名称

info.hot_update_supported

##### 类型

boolean

##### 行为与约束

当前为 false；尚未实现保留状态/旧协程的代码热更新。

#### info.hot_update_mode

##### 名称

info.hot_update_mode

##### 类型

string

##### 行为与约束

当前为 unavailable。

#### info.source_map_kind

##### 名称

info.source_map_kind

##### 类型

string

##### 行为与约束

当前 ws-source-map-v1。

#### info.profiling_web_supported

##### 名称

info.profiling_web_supported

##### 类型

boolean

##### 行为与约束

当前为 true；支持有时限的单实例 WS/Lua 栈采样，独立于 CPU/内存统计开关。

#### info.profiling_metrics_supported

##### 名称

info.profiling_metrics_supported

##### 类型

boolean

##### 行为与约束

当前true；Web采集可组合指令栈样本与函数调用/返回hook，测量目标VM运行段CPU和函数调用次数。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN / MODULE_STOPPING

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN / MODULE_STOPPING

##### 行为与约束

源码准备期或关闭期间不可调用。

#### ADMIN_FORBIDDEN

##### 错误码/代码

ADMIN_FORBIDDEN

##### 行为与约束

调用方未经真实系统来源或可信配置授权。

### 限制与注意

- 即时读取，不 yield；返回独立快照。

### 具体示例

#### Lua兼容片段：在 managed 任务中读取

##### 标题

Lua兼容片段：在 managed 任务中读取

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local admin = require("ws.admin")
return {init=function() print(admin.runtime_info().ws_version) end}
```

### 实现来源

src/admin/runtime_adapter.inc

### 源码溯源

- `src/admin/runtime_adapter.inc`；SHA-256 `f8485934fc4d76b0d8cef659a207e40fc3b0d267b6144fc4dbd0d0214c5c45f4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=admin)。


