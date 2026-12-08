# 进程入口与启动配置：启动配置

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `runtime 配置` — 定义源码根、模块集合、启动列表和进程级共享数据。（implemented）
- `ModuleDefinition` — 定义一个 module 的入口、实例模式、预算和路由。（implemented）
- `RestartPolicy` — 为单例 auto_restart 设置指数退避与累计尝试上限。（implemented）
- `SharedDefinition` — 登记一个公开只读、单发布者的数据集。（implemented）
- `RoutingPolicy` — 配置省略实例编号时的工作分发方式。（implemented）
- `StartItem` — 配置启动时创建的具名实例。（implemented）
- `RestartSourceOptions` — 显式授权指定WS定义在手动/自动重启时严格编译原始项目。（implemented）

---

## runtime 配置

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `config-root`。

### 名称

runtime 配置

### 完整签名

return {source_root,modules,start,shared?,restart_sources?,conf_files?,call_timeout_ms?,max_instances?}

### 分类

启动配置

### 用途

定义源码根、模块集合、启动列表和进程级共享数据。

### 行为与约束

- 配置文件必须返回table，运行于受信任控制state；.ws由隔离编译器的ws-config-0.1单文件profile编译，.lua为文本兼容。编译期不执行导入，标准库和宽松Lua类型边界保留，宏禁用。业务 VM 中没有原版 io、os、package、debug、load、loadfile、dofile 等装载入口。
- source_root相对配置文件真实目录解释；保存受信的原选择路径以便重启刷新，每次实例loader固定实际物理捕获。配置仅在进程启动解析；不因重启重读配置、改写原startup_args或刷新其它实例。
- 生产配置的 require/loadfile/dofile 正常文件加载入口同样禁止请求路径或真实路径的文件名以 .test.ws/.test.lua或旧_test.ws/_test.lua 结尾；配置 require ws.test 在读取 package.loaded/package.preload 前拒绝。
- 上述限制保留正常加载入口的错误约定：loadfile 命中限制返回 nil,error；dofile、require 与 Lua 文件搜索器抛错。配置可以自行处理这些错误；未处理错误才使配置执行失败。
- module_paths提供C/WS目录module根；按需使用module.load等待READY。显式定义可native_library替代entry_script，动态库不是普通require共享函数。
- admin_modules保留为自定义管理module的精确实例授权名单，默认空；真实内置系统module ws.telnet_debug通过框架可信来源自动获得ws.admin，不需重复登记。仅同名业务代码不能获得内置身份。授权不会开启额外统计，仍需stats on/off或admin.set_stats显式控制。
- 普通WS源码入口按保存的source_root或目录catalog准备最新源码，无需restart_sources。显式restart_sources保留兼容来源规则；显式编译代按原规则刷新发布代。产物manifest和WSMP1显示路径不授予其它源码读取权限。
- conf_files与重复CLI --conf在任何业务/系统module VM创建前预载配置数据，根列表先、CLI列表后，各按给定顺序接受，不做命令/源码执行或自动watch；所有module均可读取接受的section。
- 统一预载 conf_files/--conf 成功后先初始化日志：从已接受的 [log] 段读取并验证基线，然后才初始化其它运行时配置和 module。runtime.logging 已移除且明确报错；日志文件和配置监听统一交由 ws.conf 管理，日志本身只在启动或显式管理 reload 时读取全局缓存。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### source_root

##### 名称

source_root

##### 类型

string

##### 必填

false

##### 默认值

.

##### 行为与约束

已存在的WS源码项目根，可为绝对路径；所有业务源码与package.wd在此根下捕获。普通WS入口自动检查/编译至私有缓存，不自动切向源码内的.ws-build/current；entry_script使用原.ws路径。显式指定编译代仍保留兼容。

#### modules

##### 名称

modules

##### 类型

table<string, ModuleDefinition>

##### 必填

true

##### 行为与约束

按定义名索引模块配置。定义名为不超过 80 字节的 ASCII 字母、数字、_、.、-，不能包含 # 或 NUL。 telnet_debug及ws.telnet_debug是保留系统名称，不能在此声明；通过--mod或module.load启动。

#### start

##### 名称

start

##### 类型

array<StartItem>

##### 必填

true

##### 行为与约束

按数组顺序创建初始实例。可为空数组。顺序表示创建/启动任务入调度的顺序，不代表有异步等待的前一个 init 已执行完。

#### shared

##### 名称

shared

##### 类型

table<string, SharedDefinition>

##### 必填

false

##### 默认值

未配置数据集

##### 行为与约束

命名原生共享数据集；默认没有共享数据，发布者必须是已声明定义下的精确实例名，但登记时不要求该实例已经运行。

#### call_timeout_ms

##### 名称

call_timeout_ms

##### 类型

positive integer

##### 必填

false

##### 默认值

5000

##### 行为与约束

module.call 默认超时，毫秒；可被单次 call_timeout 覆盖。

#### max_instances

##### 名称

max_instances

##### 类型

positive integer

##### 必填

false

##### 默认值

256

##### 行为与约束

实例记录数上限；停止后名称仍保留并计数，当前没有 remove API。

#### admin_modules

##### 名称

admin_modules

##### 类型

string[]

##### 必填

false

##### 默认值

{}

##### 行为与约束

自定义管理module的ws.admin精确实例名数组；多例使用精确#id或自定义名称，不接受组名授权全部实例。最多128个，重复或非数组拒绝；只能由可信启动配置授权。真实内置ws.telnet_debug自动授权，不依赖此名单；业务不能通过同名或load选项冒充。

#### admin_script_root

##### 名称

admin_script_root

##### 类型

string

##### 必填

false

##### 默认值

配置文件真实路径所在目录；无配置启动时为调用cwd

##### 行为与约束

仅供可选admin.exec_file读取文件的已有目录；相对配置目录解析，真实文件路径必须留在该根内。单行/多行admin.exec直接提交源码不需要设置此字段，也不需要开启统计。

#### restart_sources

##### 名称

restart_sources

##### 类型

table<string,RestartSourceOptions>|nil

##### 必填

false

##### 默认值

{}（不自动编译源码，只刷新已配置发布来源）

##### 行为与约束

最多128个定义名到可信project_root/build_root的映射；定义名不含#，同定义各实例可用但只重启指定目标。仅普通WS entry_script（包括module.load目录WS的main.ws）适用；拒系统catalog保留名、c.前缀及已知native_library定义。不能通过HTTP/load选项变更，详见RestartSourceOptions。

#### conf_files

##### 名称

conf_files

##### 类型

string[]|nil

##### 必填

false

##### 默认值

{}

##### 行为与约束

plain稠密文件路径数组，最多128项，非空无NUL且小于平台PATH_MAX。任何module VM创建前按顺序使用注册conf.open/close预载全局段；随后处理CLI --conf。相对CONFIG真实目录，无CONFIG时cwd。失败使启动失败，不自动watch，版本/段优先级遵守全局缓存规则。

### 返回值

#### configuration

##### 名称

configuration

##### 类型

table

##### 行为与约束

由配置 chunk 返回给 ws，不是业务函数的返回值。

### 失败方式

#### INVALID_CONFIG

##### 错误码/代码

INVALID_CONFIG

##### 行为与约束

无效路径、非正预算或显式不支持的配置取值等。

#### INVALID_MODULE_NAME

##### 错误码/代码

INVALID_MODULE_NAME

##### 行为与约束

定义名不符合命名规则。

#### INSTANCE_BUDGET_EXCEEDED

##### 错误码/代码

INSTANCE_BUDGET_EXCEEDED

##### 行为与约束

启动或之后创建实例超过记录数上限。

#### Lua 参数/配置执行错误

##### 错误码/代码

Lua 参数/配置执行错误

##### 行为与约束

配置未返回 table，modules/start 类型不正确，或字段 Lua 类型不符；通常报告原始 Lua 错误，不统一加 INVALID_CONFIG 前缀。

#### TEST_SOURCE_FORBIDDEN

##### 错误码/代码

TEST_SOURCE_FORBIDDEN

##### 行为与约束

生产启动配置本身，或配置通过 require/loadfile/dofile 加载的 Lua 文件，其请求/真实文件名以 .test.ws/.test.lua或旧_test.ws/_test.lua 结尾，拒绝执行。 loadfile 返回 nil,error，dofile/require 与文件搜索器抛错。

#### TEST_MODE_REQUIRED

##### 错误码/代码

TEST_MODE_REQUIRED

##### 行为与约束

配置 require ws.test，即使 package.loaded/package.preload 已登记同名值也拒绝。

### 限制与注意

- 完整配置示例见仓库 examples/demo/runtime.ws。所有配置字段的当前默认值以这里及对应细分条目为准。
- 生产启动配置不能以 .test.lua 或旧 _test.lua 结尾，软链接的真实目标同样检查；受信任控制 state 的其他能力不因此成为安全沙箱。
- 控制 state 保留 io/load 等能力；这些检查不追踪经 io 读取并交给 load(reader) 的任意源码，也不把受信任配置变为操作系统沙箱。
- 业务生成代携带.lua.wsmap；entry_script可用真实原始.ws身份。映射只提供来源与已验证实现定位，不改变所有者或生产测试禁令。

### 具体示例

#### Lua兼容片段：最小运行配置

##### 标题

Lua兼容片段：最小运行配置

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- runtime.lua；modules/main/main.lua 及其 package.wd 需存在
return {
    source_root = "modules",
    modules = {
        main = { entry_script = "main/main.lua" },
    },
    start = { {name = "main"} },
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## ModuleDefinition

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `config-module`。

### 名称

ModuleDefinition

### 完整签名

modules[definition_name] = { entry_script, instance_mode?, startup_export?, dispatch_export?, startup_args?, ... }

### 分类

启动配置

### 用途

定义一个 module 的入口、实例模式、预算和路由。

### 行为与约束

- 单例直接使用定义名，多例默认使用 definition#正整数，也可由module.start指定全局唯一名称。每个具名实例拥有独立 Lua state、对象和 MQ；同定义实例不共享 Lua 表或闭包。
- 定义仅在进程启动解析，实例保留各自原startup_args。手动/自动重启重新准备新来源：有restart_sources则严格编译原WS入口，无则刷新保存发布选择路径；原READY在后台准备期间继续服务，失败保留旧VM。切换成功新VM重新初始化，不保留旧Lua堆。
- 可选shutdown回调在旧VM中执行；新实例init必须等旧回调返回或超时、旧任务取消、Lua VM与原生资源关闭全部完成后才开始。关闭异常有独立shutdown_error并写入框架日志，按强制关闭后继续启动的策略处理，不伪装成保状态热更新。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### entry_script

##### 名称

entry_script

##### 类型

string

##### 必填

false

##### 行为与约束

source_root内入口身份，如room/main.ws（通过已验证WSMP1原始路径定位实际Lua）或兼容room/main.lua。不是简单改后缀；映射缺失时报SOURCE_MISSING。入口owner必须等于定义名，不能public；生产.test.ws/.test.lua、旧_test.ws/_test.lua及.gen.ws/.gen.lua均禁止。 与native_library恰好选择一项；原生module不需要WS入口。

#### instance_mode

##### 名称

instance_mode

##### 类型

"singleton" | "multiple"

##### 必填

false

##### 默认值

singleton

##### 行为与约束

单例或多例；多例使用 module.spawn，单例使用 module.start。

#### startup_export

##### 名称

startup_export

##### 类型

string

##### 必填

false

##### 默认值

init

##### 行为与约束

入口导出表中的启动函数名；该字段不存在则直接进入 READY。存在时必须是函数。

#### dispatch_export

##### 名称

dispatch_export

##### 类型

string

##### 必填

false

##### 默认值

dispatch

##### 行为与约束

push/普通实例消息分发函数名；只运行启动任务的实例可省略此导出。

#### startup_args

##### 名称

startup_args

##### 类型

plain data

##### 必填

false

##### 默认值

{}

##### 行为与约束

作为一个参数传给 init。使用跨 VM 数据编码；multi spawn 可用 options.args 覆盖。当前 start 数组项不支持 args 覆盖。 框架保存每个实例实际使用的编码快照，手动/自动重启复用，不读取业务后来对Lua参数表的修改。

#### mq_capacity

##### 名称

mq_capacity

##### 类型

positive integer

##### 必填

false

##### 默认值

128

##### 行为与约束

实例 MQ 的排队消息数上限；pull 组 MQ 则把待领与已领工作一同计入此定义级上限。

#### mq_bytes

##### 名称

mq_bytes

##### 类型

positive integer

##### 必填

false

##### 默认值

1048576

##### 行为与约束

编码负载预算，字节。实例 MQ 计排队负载；pull 组 MQ 同时计待领与已领负载，已领工作保留计费直到处理器结束。不是整个 VM 的堆内存上限。

#### max_payload_bytes

##### 名称

max_payload_bytes

##### 类型

positive integer

##### 必填

false

##### 默认值

65536

##### 行为与约束

本实例发送/回复接收的编码上限及目标接纳的单条消息负载上限，字节。

#### max_active

##### 名称

max_active

##### 类型

positive integer

##### 必填

false

##### 默认值

64

##### 行为与约束

该实例活动任务上限，包含已挂起的任务；也限制 consume.max_inflight 和 spawn_child。

#### max_sessions

##### 名称

max_sessions

##### 类型

positive integer

##### 必填

false

##### 默认值

128

##### 行为与约束

本实例同时等待响应的 RPC 上限。

#### auto_restart

##### 名称

auto_restart

##### 类型

boolean

##### 必填

false

##### 默认值

false

##### 行为与约束

首轮只允许单例启用；启动任务/显式 module.fail 等致命失败后监督重建 VM。普通处理器错误默认只使该任务失败。 仍遵守退避/次数，每次恢复准备新来源，与手动重启使用相同候选边界。

#### restart

##### 名称

restart

##### 类型

RestartPolicy

##### 必填

false

##### 默认值

min_delay_ms=20, max_delay_ms=1000, max_attempts=5

##### 行为与约束

累计重启次数与退避；详见 RestartPolicy。

#### routing

##### 名称

routing

##### 类型

RoutingPolicy

##### 必填

false

##### 默认值

mode=push, strategy=round_robin

##### 行为与约束

push 策略或 pull 模式；详见 RoutingPolicy。

#### shutdown_export

##### 名称

shutdown_export

##### 类型

string

##### 必填

false

##### 默认值

shutdown

##### 行为与约束

入口plain导出表中可选关闭回调的函数名；存在时必须是函数。正常module.stop/restart在旧VM执行该回调，参数为stop或restart。C module继续使用原生destroy，不增加新的C ABI。

#### shutdown_timeout_ms

##### 名称

shutdown_timeout_ms

##### 类型

integer 1..60000

##### 必填

false

##### 默认值

5000

##### 行为与约束

关闭回调的等待预算，单位毫秒；可yield并调用其它实例。超时记录SHUTDOWN_TIMEOUT并强制关闭旧VM，完成资源释放后仍按原请求停止或启动新VM。该预算不能中断阻塞的原生C调用或Lua finalizer。

### 返回值



### 失败方式

#### INVALID_CONFIG

##### 错误码/代码

INVALID_CONFIG

##### 行为与约束

无效实例模式、非正预算、非布尔 auto_restart、多例启用监督等显式配置检查失败。

#### Lua 参数错误

##### 错误码/代码

Lua 参数错误

##### 行为与约束

配置项不是预期 table，或字符串/整数等字段类型不符。

#### BAD_PAYLOAD

##### 错误码/代码

BAD_PAYLOAD

##### 行为与约束

startup_args 包含不可编码值，或超出编码大小/深度/节点数限制。

#### TEST_SOURCE_FORBIDDEN

##### 错误码/代码

TEST_SOURCE_FORBIDDEN

##### 行为与约束

创建生产实例时入口或其依赖的请求/真实文件名以 .test.ws/.test.lua或旧_test.ws/_test.lua 结尾，拒绝加载；区分大小写。

### 限制与注意

- 这是配置表，没有直接返回值。实例数量、存活状态与定义是否存在是不同概念。

### 具体示例

#### Lua兼容片段：配置带预算的多例模块

##### 标题

Lua兼容片段：配置带预算的多例模块

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 配置片段：插入 runtime.lua 的 return { modules = { ... } } 中。
-- 不能将该片段单独作为完整配置；还需 source_root、start 等根字段。
room = {
    instance_mode = "multiple",
    entry_script = "room/main.lua",
    startup_args = { region = "east" },
    max_active = 32,
    mq_capacity = 256,
    routing = { mode = "push", strategy = "least_load" },
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## RestartPolicy

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `config-restart`。

### 名称

RestartPolicy

### 完整签名

modules[name].restart = { min_delay_ms?, max_delay_ms?, max_attempts? }

### 分类

启动配置

### 用途

为单例 auto_restart 设置指数退避与累计尝试上限。

### 行为与约束

- 监督状态和原实例startup_args存放在VM外，保留名称/编号并创建新incarnation。每次自动重启同样准备新来源：有restart_sources则编译原WS入口，没有则刷新原source_root/catalog的最新发布代；不再固定使用最初loader源码。Lua堆、请求栈和内存状态不恢复，共享数据保留最后发布值。
- 自动准备仍遵守退避与累计尝试上限，每Runtime最多一个后台准备任务；prepare/启动失败写入restart_error，并按既有监督策略继续或达到RESTART_LIMIT。手动restart可在运行时直接接纳并重置累计计数。
- 人工stop取消自动退避和未提交准备，立即清除restart_pending并记录RESTART_CANCELLED；正在编译的后台任务只丢弃结果，不能强制终止。旧RPC/MQ不会重放或改投新VM。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### min_delay_ms

##### 名称

min_delay_ms

##### 类型

positive integer

##### 必填

false

##### 默认值

20

##### 行为与约束

第一次重启等待的毫秒数。

#### max_delay_ms

##### 名称

max_delay_ms

##### 类型

positive integer

##### 必填

false

##### 默认值

1000

##### 行为与约束

退避上限，必须不小于 min_delay_ms；后续等待翻倍并封顶。

#### max_attempts

##### 名称

max_attempts

##### 类型

positive integer ≤ 100000

##### 必填

false

##### 默认值

5

##### 行为与约束

该实例累计自动重启次数上限；首轮没有滑动时间窗口复位，手动 restart 会重置计数。

### 返回值



### 失败方式

#### INVALID_CONFIG

##### 错误码/代码

INVALID_CONFIG

##### 行为与约束

无效范围或 min_delay_ms > max_delay_ms。

#### RESTART_LIMIT

##### 错误码/代码

RESTART_LIMIT

##### 行为与约束

重试次数耗尽，框架停止继续自动重启并记录错误。

### 限制与注意

- 配置表无直接返回值；native 进程崩溃不受独立 VM 监督恢复保证。

### 具体示例

#### Lua兼容片段：为配置发布者开启监督

##### 标题

Lua兼容片段：为配置发布者开启监督

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 配置片段：插入 runtime.lua 的 return { modules = { ... } } 中。
-- 不能将该片段单独作为完整配置。
config = {
    entry_script = "config/main.lua",
    auto_restart = true,
    restart = {min_delay_ms=200, max_delay_ms=10000, max_attempts=5},
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## SharedDefinition

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `config-shared`。

### 名称

SharedDefinition

### 完整签名

shared[data_name] = { publisher, max_bytes? }

### 分类

启动配置

### 用途

登记一个公开只读、单发布者的数据集。

### 行为与约束

- 数据名与 module 路由名是不同命名空间；所有本进程业务 VM 可读，只有配置登记的精确实例能取得当前世代的写句柄。数据集登记后尚无内容，直到发布者成功 publish。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### data_name

##### 名称

data_name

##### 类型

string

##### 必填

true

##### 行为与约束

shared 表中的键；非空、不含 NUL、少于 128 字节。

#### publisher

##### 名称

publisher

##### 类型

string

##### 必填

true

##### 行为与约束

单例精确名如 config，或多例精确名 config#17；定义必须存在，不接受裸多例组名。登记不自动创建实例。

#### max_bytes

##### 名称

max_bytes

##### 类型

positive integer

##### 必填

false

##### 默认值

16777216

##### 行为与约束

该数据集的原生容量预算，字节；包括当前、构建候选、未释放旧树和 lease 等开销。读取创建 lease 也可能因预算不足失败。

### 返回值



### 失败方式

#### INVALID_CONFIG

##### 错误码/代码

INVALID_CONFIG

##### 行为与约束

缺少发布者、未知定义、发布者不是合法精确实例名或 max_bytes 非正。

#### INSTANCE_TARGET_REQUIRED

##### 错误码/代码

INSTANCE_TARGET_REQUIRED

##### 行为与约束

将裸多例定义名当作发布者。

#### Lua 参数错误 / INVALID_MODULE_NAME

##### 错误码/代码

Lua 参数错误 / INVALID_MODULE_NAME

##### 行为与约束

字段类型不符，或数据名为空、过长、包含 NUL 等。

#### SHARED_OUT_OF_MEMORY / SHARED_DATA_CONFLICT / INVALID_SHARED_DEFINITION

##### 错误码/代码

SHARED_OUT_OF_MEMORY / SHARED_DATA_CONFLICT / INVALID_SHARED_DEFINITION

##### 行为与约束

原生数据集登记返回的错误被直接透传，不统一包装为 INVALID_CONFIG。

### 限制与注意

- 配置表无直接返回值。publisher VM 崩溃不删除最后成功数据；当前不提供 Lua 动态删除数据集 API。

### 具体示例

#### Lua兼容片段：登记配置数据

##### 标题

Lua兼容片段：登记配置数据

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 配置片段：插入 runtime.lua 的 return { ... } 根表中。
-- modules 须声明 config 单例和 catalog 多例；登记不自动启动实例。
shared = {
    global_config = {publisher = "config", max_bytes = 16 * 1024 * 1024},
    item_catalog = {publisher = "catalog#17"},
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## RoutingPolicy

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `config-routing`。

### 名称

RoutingPolicy

### 完整签名

modules[name].routing = { mode?, strategy? }

### 分类

启动配置

### 用途

配置省略实例编号时的工作分发方式。

### 行为与约束

- push 在接纳时选定 READY 且有容量的实例，接纳后不重选；精确 # 目标失败绝不转投。pull 的裸定义名请求进入定义级组 MQ，等待注册且有额度的消费者领取，领取后固定实例世代且不自动重投。
- 当前策略为等权重：least_traffic 使用近 5 秒尺度的指数衰减接纳字节量；least_load 比较队列、活动任务与等待 Session 压力，不是 VM 的 CPU 使用率。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### mode

##### 名称

mode

##### 类型

"push" | "pull"

##### 必填

false

##### 默认值

push

##### 行为与约束

单例也可设置 pull；pull 必须在实例内登记 module.consume。

#### strategy

##### 名称

strategy

##### 类型

"round_robin" | "least_traffic" | "least_load"

##### 必填

false

##### 默认值

round_robin

##### 行为与约束

仅 push 的组选择使用；pull 使用消费者领取，不使用此策略。

### 返回值



### 失败方式

#### INVALID_CONFIG

##### 错误码/代码

INVALID_CONFIG

##### 行为与约束

不支持的 mode 或 strategy。

#### NO_AVAILABLE_INSTANCE

##### 错误码/代码

NO_AVAILABLE_INSTANCE

##### 行为与约束

push 组没有符合条件的实例。

#### BACKPRESSURE

##### 错误码/代码

BACKPRESSURE

##### 行为与约束

pull 组队列或精确实例接纳预算不足。

### 限制与注意

- 配置表无直接返回值。当前没有 set_routing API、业务权重或动态策略更新。

### 具体示例

#### Lua兼容片段：消费者主动领取

##### 标题

Lua兼容片段：消费者主动领取

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 配置片段：插入 runtime.lua 的 return { modules = { ... } } 中。
-- pool/main.lua 须存在，并在 init 中登记 module.consume。
pool = {
    instance_mode = "multiple",
    entry_script = "pool/main.lua",
    routing = { mode = "pull" },
}
-- pool/main.lua 的 init 中执行 module.consume {handler=..., max_inflight=4}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## StartItem

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `config-start`。

### 名称

StartItem

### 完整签名

start = { {name, id?}, ... }

### 分类

启动配置

### 用途

配置启动时创建的具名实例。

### 行为与约束

- 定义不等于运行实例；这里只创建列出的实例。单例重复 start 幂等返回现存实例，多例编号在 VM 启动前预留，自动号递增并跳过已预留号码。停止后的记录仍占号。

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

modules 中的定义名，不填写 name#id；必须存在对应定义。

#### id

##### 名称

id

##### 类型

positive integer ≤ 2^63-1

##### 必填

false

##### 默认值

单例无编号；多例自动分配

##### 行为与约束

仅 multiple 允许指定。传 0、负数或给单例指定编号均拒绝。

### 返回值



### 失败方式

#### INVALID_CONFIG

##### 错误码/代码

INVALID_CONFIG

##### 行为与约束

启动项缺少或引用未知定义名。

#### INVALID_INSTANCE_NUMBER

##### 错误码/代码

INVALID_INSTANCE_NUMBER

##### 行为与约束

编号非法或用于单例。

#### INSTANCE_ID_CONFLICT

##### 错误码/代码

INSTANCE_ID_CONFLICT

##### 行为与约束

指定编号已预留，包括停止/失败记录。

#### Lua 参数错误

##### 错误码/代码

Lua 参数错误

##### 行为与约束

start 或其中的项不是 table，name/id 字段类型不符等。

#### INSTANCE_BUDGET_EXCEEDED

##### 错误码/代码

INSTANCE_BUDGET_EXCEEDED

##### 行为与约束

启动实例记录数超过 max_instances。

#### SOURCE_* / IMPORT_NOT_ALLOWED / INVALID_ENTRY / Lua 错误

##### 错误码/代码

SOURCE_* / IMPORT_NOT_ALLOWED / INVALID_ENTRY / Lua 错误

##### 行为与约束

创建实例时源码捕获、入口归属、编译/执行或导出检查失败，实际错误透传到配置加载。

### 限制与注意

- 配置表无直接返回值；本实现不读取 start 项的 args，初始参数使用 ModuleDefinition.startup_args。

### 具体示例

#### Lua兼容片段：混合启动单例及多例

##### 标题

Lua兼容片段：混合启动单例及多例

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 配置片段：插入 runtime.lua 的 return { ... } 根表中。
-- modules 须声明 config 单例和 room 多例。
start = {
    {name = "config"},
    {name = "room", id = 17},
    {name = "room"}, -- 自动分配，例如 room#1
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## RestartSourceOptions

实现状态：**implemented**；契约来源：`docs/api/data/runtime.json`，条目 `config-restart-sources`。

### 名称

RestartSourceOptions

### 完整签名

restart_sources[definition_name] = {project_root,build_root?}

### 分类

启动配置

### 用途

显式授权指定WS定义在手动/自动重启时严格编译原始项目。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

src/runtime.c

### 行为与约束

- 仅由可信启动配置登记，最多128项；key是定义名而不是具体#id，字段只接受project_root/build_root。既可对应modules中声明的普通WS定义，也可预登记module.load创建的普通WS目录定义；系统catalog保留module、c.前缀和已知native入口拒绝，避免借源码配置替换可信角色或C动态库。
- entry沿用已登记entry_script，必须为普通.ws（目录WS module为main.ws）；不接受声明、测试、生成或任意浏览器提供的入口。编译采用server生产profile与原package.wd/module/public边界，不执行源码入口或生成指令，不读取其它VM状态，不继承管理调用方权限。
- 路径在启动时相对配置文件真实目录固定为绝对选择路径，重启后台准备时才解析project_root真实目录并检查存在；来源不可用通过restart_error报告。build_root是独立重启缓存，不能覆盖共享生产output或与项目输入冲突。缺省project_root/.ws-restart/<definition_name>；编译器按正规.ws-build-root所有权管理输出，不覆盖未知非空目录。
- 后台严格检查/编译及捕获成功后，按编译报告的build_id固定.ws-generations/<id>，而非再跟随可能变化的current。候选准备失败保留仍在运行的旧VM；成功才在安全边界切换。配置不表示完整状态保持热更新，也不使源码修改后自动无请求更新。
- manifest/wsmap中的source_root、显示路径、源文本和哈希只用于来源/完整性，不自动授予文件访问或写入权限。HTTP及Telnet重启命令只能指定已有精确实例，不能传project_root/build_root扩大范围。
- 后台按真实路径检查缓存冲突：不同定义不得共用同一真实build_root；build_root不得等于或包含本Runtime初始source_root及各Definition.source_root，避免把已有发布current/代目录置于编译输出根内，缓存也不能位于内置系统catalog内部或包含该目录，尚未加载的系统包同样受保护。上述冲突以RESTART_CACHE_CONFLICT写入restart_error并保留旧VM；不可解析的缓存路径或末级符号链接以RESTART_CACHE_PATH报告。项目输入/输出所有权冲突另由编译器检查，不修改配置或发布来源。

### 参数

#### project_root

##### 名称

project_root

##### 类型

string

##### 必填

true

##### 行为与约束

原WS项目根的非空路径，绝对或相对配置目录；配置时保存绝对选择路径，后台重启时realpath并要求现存目录。原entry保持项目相对身份，编译器继续限制文件数、字节和归属。

#### build_root

##### 名称

build_root

##### 类型

string|nil

##### 必填

false

##### 默认值

project_root/.ws-restart/<definition_name>

##### 行为与约束

独立编译输出根，绝对路径或相对配置目录。不同定义不能共用同一真实根；不能等于/包含进程初始source_root或Definition.source_root，不能位于内置系统catalog内部或包含其目录；项目输入/输出冲突仍受编译器检查。路径不可解析/末级符号链接写RESTART_CACHE_PATH，隔离冲突写RESTART_CACHE_CONFLICT，不覆盖共享发布output；候选按报告ID固定代，自定义路径不因此取得删除授权。

### 返回值



### 失败方式

#### INVALID_RESTART_SOURCE / Lua参数错误

##### 错误码/代码

INVALID_RESTART_SOURCE / Lua参数错误

##### 行为与约束

超过128项、非法定义名/类型、未知字段、空/缺少project_root、空build_root、路径过长或系统/C/native目标配置拒绝启动；运行时目录不存在在后台prepare失败后报告。

#### restart_error / COMPILER_* / SOURCE_* / IMPORT_NOT_ALLOWED

##### 错误码/代码

restart_error / COMPILER_* / SOURCE_* / IMPORT_NOT_ALLOWED

##### 行为与约束

运行中的准备失败以module.status/admin.status的有界restart_error报告；严格类型/归属、源文件变化、编译资源或输出所有权失败不会先关闭旧READY实例。

#### restart_error / RESTART_CACHE_CONFLICT / RESTART_CACHE_PATH

##### 错误码/代码

restart_error / RESTART_CACHE_CONFLICT / RESTART_CACHE_PATH

##### 行为与约束

后台发现缓存真实根与其它定义、初始发布来源或可信系统catalog冲突，以RESTART_CACHE_CONFLICT报告；不可解析或末级符号链接以RESTART_CACHE_PATH报告。准备失败保留旧VM；项目输入/输出冲突继续由编译器检查。

### 限制与注意

- 项目编译的现有预算包括最多1024个输入、每文件4MiB、总源32MiB、编译器Lua堆128MiB与Lua阶段10s期限；这不是文件I/O或原生分配的完整进程级资源沙箱。
- 没有映射时仍支持重启刷新最新已发布Lua/WS代；C动态库保持进程驻留，只重建原生实例，不重载.so/.dylib。
- 全项目make clean只清仓库内默认.ws-restart/<definition>中marker精确匹配项目根的已登记缓存；未知/错误marker/符号链接保留。自定义build_root不自动扫描删除，除非本来位于项目ROOT/build标准生成树。

### 具体示例

#### 可信WS运行配置：业务直接使用WS源码，后续重启自动重新准备原源码

##### 标题

可信WS运行配置：业务直接使用WS源码，后续重启自动重新准备原源码

##### 适用语言/范围

ws

##### 错误码/代码

```ws
return {
 source_root="modules",
 restart_sources={room={project_root="modules",build_root="../../build/restart/room"}},
 modules={room={entry_script="room/main.ws",instance_mode="multiple",startup_args={region="east"}}},
 start={{name="room",id=17}},
}
-- 路径相对本runtime.ws；module.restart("room#17")只更新该实例，复用其原args。
```

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


