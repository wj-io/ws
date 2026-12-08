# C/WS 具名 module 与 SDK：module装载

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.load` — 按目录按需加载C或WS框架module，并等待初始化完成。（implemented）

---

## module.load

实现状态：**implemented**；契约来源：`docs/api/data/native_modules.json`，条目 `module-load`。

### 名称

module.load

### 完整签名

module.load(name[, options]) -> instance_name

### 分类

module装载

### 用途

按目录按需加载C或WS框架module，并等待初始化完成。

### 行为与约束

- 返回精确实例名，可直接用于module.call/send。C来自module.dylib/so；普通WS目录从原始源码透明准备私有代码缓存，显式编译目录保留兼容。
- 可yield，只允许managed Task；源码加载/prepare、普通coroutine、测试predicate/micro或关闭期间拒绝。循环初始化依赖应报告错误，不无限相互等待。
- 单例重复load等待同一实例READY；多例无id创建新实例，有id时复用该精确实例。已READY实例不会因重复load重新初始化。
- 已有多例定义时，省略instance_mode沿用multiple，省略id仍创建新实例；不会隐式切回单例。
- ws.telnet_debug、ws.http_debug、ws.http_server、ws.mysql、ws.redis是保留系统module，来自固定可信部署目录。前两者是管理module，自动取得ws.admin；ws.http_server仅为普通MQ适配module，无管理权限；ws.mysql/ws.redis是普通原生module，无管理权限。ws.http是当前VM内的基础组件，无需module.load。
- 内置ws.telnet_debug/ws.http_debug固定singleton，ws.http_server/ws.mysql/ws.redis固定multiple；省略模式沿用catalog值。CLI --mod默认参数且重复别名去重；应用module.load多例无id则每次创建新实例。
- 首次/新实例load会从普通WS源码准备代码代；显式restart_sources继续控制兼容重编译来源。每个实例实际args由框架保留，重启不改用另一实例或定义当前参数。
- module.load也接受真实系统catalog的短别名telnet_debug、http_debug、http_server、mysql、redis，在定义/实例查找前原子归一为对应的ws.全名；随后仍核对固定可信来源和catalog模式，短名不是业务搜索根或授权绕过。未知短业务名仍INVALID_EXTENSION_NAME，普通目录module继续用c./ws.前缀。
- 系统原生module ws.mysql/ws.redis 通过 args.section 选择 ws.conf 段名，默认分别为 mysql/redis；多实例可各自读取不同段，section 只在 init 时生效。
- 普通WS目录可直接提供package.wd/main.ws，module_paths.ws指向源码目录；无需current或手动build，先后台严格检查编译再等待READY。内置系统catalog仍按可信固定来源加载，C原生module仍是平台动态库。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/runtime.c

### 参数

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 行为与约束

目录module名c.<base>或ws.<base>，或真实系统catalog短别名telnet_debug/http_debug/http_server/mysql/redis；别名原子归一为ws.全名后继续可信来源/模式检查。普通base非空、最长80字节、仅ASCII字母数字/下划线/连字符/点且不以点开头；不是路径。未知短业务名拒绝。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

首次加载/新实例的选项；同定义首次模式固定。

##### 默认值

{}

#### options.instance_mode

##### 名称

options.instance_mode

##### 类型

string|nil

##### 必填

false

##### 行为与约束

singleton或multiple；第一次定义后不能更改。ws.mysql/ws.redis固定multiple。

##### 默认值

新普通目录定义singleton；已有定义沿用首次模式；内置系统按catalog固定模式

#### options.id

##### 名称

options.id

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

多例精确编号，正整数；省略自动分配。单例禁止。

##### 默认值

自动编号（多例）

#### options.args

##### 名称

options.args

##### 类型

table|nil

##### 必填

false

##### 行为与约束

必须无metatable的plain table；ByteBuf可经进程codec快照转移。SDK为接受record字面量保守表示string-key table，运行时还接受其他合法plain table。

##### 默认值

新定义{}；已有定义沿用其startup_args

#### options.auto_restart

##### 名称

options.auto_restart

##### 类型

boolean|nil

##### 必填

false

##### 行为与约束

只允许单例；原生错误返回/module.fail可重建VM实例，不隔离原生进程崩溃。

##### 默认值

false

#### options.timeout_ms

##### 名称

options.timeout_ms

##### 类型

integer|nil

##### 必填

false

##### 行为与约束

1..3600000逻辑毫秒；超时只结束本调用的READY等待，不取消共享实例init。

##### 默认值

call_timeout_ms

#### options.shutdown_export

##### 名称

options.shutdown_export

##### 类型

string|nil

##### 必填

false

##### 默认值

shutdown

##### 行为与约束

首次创建WS定义时确定的可选关闭回调导出名；普通WS入口支持该函数。后续load不得用不同值改写既有定义。C原生module仍由同步destroy完成退出。

#### options.shutdown_timeout_ms

##### 名称

options.shutdown_timeout_ms

##### 类型

integer 1..60000|nil

##### 必填

false

##### 默认值

5000

##### 行为与约束

首次创建定义时确定的关闭回调预算，单位毫秒。回调可yield；超时/报错记录shutdown_error及日志，随后强制清理旧VM，新实例仅在清理结束后启动。后续load不得改成不同值。

### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

READY后的精确地址；系统短别名返回归一后的ws.全名，多例含#id。别名/全名指向同一定义，单例复用同一实例；多例仍遵守id规则。失败抛Lua错误并记录ws.module ERROR。

### 失败方式

#### INVALID_EXTENSION_NAME / INVALID_LOAD_OPTIONS

##### 错误码/代码

INVALID_EXTENSION_NAME / INVALID_LOAD_OPTIONS

##### 行为与约束

未知短名、非法前缀/name字符/范围、选项key、plain table、模式、编号或timeout不符合要求；仅真实系统catalog的三个短别名例外接受。

#### EXTENSION_NOT_FOUND / EXTENSION_NOT_BUILT

##### 错误码/代码

EXTENSION_NOT_FOUND / EXTENSION_NOT_BUILT

##### 行为与约束

目录库缺失、越出搜索根，或WS未构建current。

#### MODULE_NAME_CONFLICT / MODULE_MODE_CONFLICT

##### 错误码/代码

MODULE_NAME_CONFLICT / MODULE_MODE_CONFLICT

##### 行为与约束

同名backend、实例模式或auto_restart与既有定义冲突。

#### INSTANCE_RESERVED

##### 错误码/代码

INSTANCE_RESERVED

##### 行为与约束

精确实例已CLOSED/FAILED，必须显式restart。

#### MODULE_DEPENDENCY_CYCLE

##### 错误码/代码

MODULE_DEPENDENCY_CYCLE

##### 行为与约束

当前初始化READY等待图形成环。

#### TIMEOUT / MODULE_START_FAILED / MODULE_RESTARTED / MODULE_STOPPING

##### 错误码/代码

TIMEOUT / MODULE_START_FAILED / MODULE_RESTARTED / MODULE_STOPPING

##### 行为与约束

READY等待超时、目标初始化失败、世代变化或停止。

#### NATIVE_* / BAD_PAYLOAD / OUT_OF_MEMORY

##### 错误码/代码

NATIVE_* / BAD_PAYLOAD / OUT_OF_MEMORY

##### 行为与约束

库/ABI/schema失败、args codec/预算失败或资源不足。

#### SYSTEM_MODULE_MODE_CONFLICT

##### 错误码/代码

SYSTEM_MODULE_MODE_CONFLICT

##### 行为与约束

指定的模式与系统catalog固定模式冲突（http_server/ws.mysql/ws.redis为multiple，管理后台为singleton）。

#### SYSTEM_MODULE_NOT_BUILT

##### 错误码/代码

SYSTEM_MODULE_NOT_BUILT

##### 行为与约束

二进制相邻固定根内的系统module代/原生库缺失或无效；WS系统module的来源不被业务module_paths.ws替换。

#### INSTANCE_NAME_CONFLICT

##### 错误码/代码

INSTANCE_NAME_CONFLICT

##### 行为与约束

目标精确名称已被其它定义的自定义实例占用，或其文本#id与实际数字身份不一致；不复用冒名实例，不授予系统管理权限。

### 限制与注意

- 库路径来自module_paths或二进制相邻的modules目录，不使用CWD/PATH/package.cpath猜测。 系统ws.telnet_debug始终来自BINDIR/../modules/ws/telnet_debug/current的真实代，需一起部署，不嵌入ws二进制。系统原生module ws.mysql/ws.redis来自BINDIR/../modules/c/<name>/module.dylib|so（可由可信module_paths.c选择根），同样需一起部署。
- 调用返回READY表示init完成，不表示后续业务处理完成；跨module仍通过MQ，不暴露C函数指针。
- 除保留的内置系统module外，已有同名定义可覆盖目录项，但C/WS backend必须匹配；不同backend报MODULE_NAME_CONFLICT。
- CLOSED/FAILED的精确实例名保留，load不会复活，应使用module.restart。auto_restart显式值与首次定义冲突也拒绝。
- 对已运行实例可直接module.restart(name)，返回仅表示后台准备已接纳；原READY在准备时继续工作，失败在status.restart_error报告。普通WS目录定义可由可信restart_sources登记原项目，系统catalog/C定义不能借该配置替换；C实例重建继续使用驻留动态库。
- 每次实际module.load失败（包括被pcall恢复及READY等待TIMEOUT）由框架记录日志名ws.module的ERROR：operation=module.load、phase=load、target和安全code，并带调用方module/任务/incarnation上下文。日志不输出raw args、原始错误文本、脚本源码或token；失败日志不增加Runtime.errors、不改变原异常或超时仅结束等待的副作用语义。日志写入失败采用已有有界stderr兜底；正常筛选仍遵守日志配置。

### aliases



### 具体示例

#### 使用样例

##### 标题

使用样例

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require "ws.module"
return {init=function()
 local target=module.load("c.counter",{args={initial=10}})
 assert(module.call(target,"lua","add",2)==12)
end}
```

#### WS：系统短别名与全名使用同一单例

##### 标题

WS：系统短别名与全名使用同一单例

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local module=require("ws.module")
return {init=function()
 local name=module.load("telnet_debug",{args={host="127.0.0.1",port=0}})
 assert(name=="ws.telnet_debug")
 assert(module.load("ws.telnet_debug")==name)
end}
```

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


