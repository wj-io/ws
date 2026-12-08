# Telnet 系统管理终端：终端扩展

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `telnet_debug commands` — 通过终端查看实例并管理其生命周期。（implemented）
- `telnet_debug stats` — 显式控制额外统计，默认关闭。（implemented）
- `telnet_debug help` — 查看命令总览或单个命令的详细说明。（implemented）
- `telnet_debug log` — 在终端管理进程日志状态和配置。（implemented）
- `telnet_debug exec` — 在指定业务module VM中运行WS脚本。（implemented）
- `telnet_debug line protocol` — 支持普通Telnet客户端和有界行模式输入。（implemented）

---

## telnet_debug commands

实现状态：**implemented**；契约来源：`docs/api/data/telnet_debug.json`，条目 `telnet-debug-commands`。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

modules/ws/telnet_debug/main.ws

### 返回值



### 失败方式

#### RESTART_PENDING / RESTART_BUSY / MODULE_BUSY

##### 错误码/代码

RESTART_PENDING / RESTART_BUSY / MODULE_BUSY

##### 行为与约束

已有未完成准备/启动或后台槽占用，或目标LOADING/closing不可接纳；只影响本次命令，不自动重试。

#### status.restart_error

##### 错误码/代码

status.restart_error

##### 行为与约束

异步来源/编译/新初始化失败通过status查询；stop取消未提交准备记录RESTART_CANCELLED，不误报为代码已更新。

### 限制与注意



### 名称

telnet_debug commands

### 完整签名

help [COMMAND] | list [definition] | status NAME | memory [NAME] | cpu [interval_ms] | load NAME [id] | start NAME | stop NAME | restart NAME | quit

### 分类

终端扩展

### 用途

通过终端查看实例并管理其生命周期。

### 行为与约束

- list枚举当前进程已创建的实例，可按定义名过滤；status接受精确实例名。状态、active、queued和sessions来自框架；sessions是RPC等待数。
- memory在统计开启时显示Lua堆、ByteBuf配额计费、MQ和网络计费，不能将共享块重复计费求和当RSS。cpu默认等待1000ms后取第二次快照，以Δtask_cpu_ns/Δmonotonic_ns计算一个核心100%的区间占比。
- load按c./ws.目录module机制加载，可指定多例编号，返回时目标READY；start用于已登记定义，支持start NAME [INSTANCE]，多例可指定全局唯一名称，stop接纳排空请求并取消未提交重启。restart可对运行中或已关闭/失败的精确实例直接提交，返回名称只表示后台准备已接纳；无需先stop，旧READY准备时继续工作。load超时不会回放或取消公共初始化。
- 基础命令错误只影响本次响应，不关闭整个进程。未知命令给出help提示；quit只关闭本连接。
- 重启按restart_sources可信配置编译原WS入口，或刷新原source_root/catalog/current中的最新发布代；保留原实例args、name/#id，成功后新建VM/incarnation并取消旧任务/MQ/RPC/net，不保留Lua状态。终端不能指定project_root/build_root、替换入口或重新传入args。
- status显示restart_pending和restart_error。pending涵盖退避、准备、提交及新init；准备失败保留旧VM，error最多2047字节。只有新世代进入READY并结束pending才是完成；新init失败无法回滚。每Runtime最多一个准备任务，同目标重复RESTART_PENDING，其它占位RESTART_BUSY。
- help无参数列出当前可用命令的用途与完整语法；help COMMAND查询该命令的参数、子命令、默认值、调用前提、返回/等待语义和示例。未认证仅开放help/auth/quit帮助；帮助不执行被查询的命令。

### 参数

#### NAME

##### 名称

NAME

##### 类型

string

##### 必填

true

##### 行为与约束

精确实例名或对应命令的目录module名。

#### interval_ms

##### 名称

interval_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

1..10000毫秒；期间统计开关代次变化或VM重启不计算错误百分比。

##### 默认值

1000

### 具体示例

#### 查看与控制

##### 标题

查看与控制

##### 适用语言/范围

text

##### 错误码/代码

```text
list
status room#7
load ws.counter
restart ws.counter
status ws.counter
# 观察pending/error/新incarnation，再判断完成
stop ws.counter
quit
```

### 源码溯源

- `modules/ws/telnet_debug/main.ws`；SHA-256 `04771fa475bc19067e023eda255e8fa904a380c1373bb621e0266366b277f8de`；[实现归属](http://127.0.0.1:8770/p/ws/?node=telnet_debug)。


---

## telnet_debug stats

实现状态：**implemented**；契约来源：`docs/api/data/telnet_debug.json`，条目 `telnet-debug-stats`。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

modules/ws/telnet_debug/main.ws

### 返回值



### 失败方式



### 限制与注意



### 名称

telnet_debug stats

### 完整签名

stats on | stats off | stats status

### 分类

终端扩展

### 用途

显式控制额外统计，默认关闭。

### 行为与约束

- stats on调用admin.set_stats(true)，开始新一代统计。stats off关闭额外统计。stats status查看enabled/generation/started_at_ns。
- 关闭时不做每次任务CPU计时、不读取额外内存统计，list/status仍提供基本状态并将附加指标标为不可用。memory/cpu提示先开启统计，不自动开启。
- CPU是当前VM世代的task resume片段累计，不完整涵盖VM启动/析构或调度器原生成本。开启统计有额外成本，使用完可关闭。

### 参数



### 具体示例

#### 按需采样

##### 标题

按需采样

##### 适用语言/范围

text

##### 错误码/代码

```text
stats status
stats on
memory
cpu 1000
stats off
```

### 源码溯源

- `modules/ws/telnet_debug/main.ws`；SHA-256 `04771fa475bc19067e023eda255e8fa904a380c1373bb621e0266366b277f8de`；[实现归属](http://127.0.0.1:8770/p/ws/?node=telnet_debug)。


---

## telnet_debug help

实现状态：**implemented**；契约来源：`docs/api/data/telnet_debug.json`，条目 `telnet-debug-help`。

### 名称

telnet_debug help

### 完整签名

help [COMMAND]

### 分类

终端扩展

### 用途

查看命令总览或单个命令的详细说明。

### 实现状态

implemented

### 适用语言/范围

终端命令

### 实现来源

modules/ws/telnet_debug/commands.ws

### 行为与约束

- 省略COMMAND列出每个可用命令的简要用途和语法。认证后包含help、auth、quit、list、status、stats、memory、cpu、log、load、start、stop、restart、exec、execfile共15个主题。
- 指定COMMAND只显示该主题详情，包括参数、子命令、范围/单位、默认值、前提、结果与示例。help log列出全部已实现日志子命令；help exec和help execfile还显示当前终端的输入/输出额度。help help说明查询方式和参数引用规则。
- 未认证仅列出并开放help、auth、quit的帮助；查询已知管理主题返回AUTH_REQUIRED。真实token、命令源码和配置内容不会出现在帮助中。查询帮助不改变认证、统计、日志或module生命周期，也不执行目标命令。
- 输出由Telnet正常编码及max_output_bytes限制，必要时带截断标记；命令名使用小写且区分大小写。普通参数引用和反斜杠规则同终端，不做shell或环境展开。

### 参数

#### COMMAND

##### 名称

COMMAND

##### 类型

string

##### 必填

false

##### 默认值

省略：命令总览

##### 行为与约束

一个已实现的顶层命令名，例如log、exec、restart或help。最多一个主题参数。

### 返回值

#### text

##### 名称

text

##### 类型

UTF-8 text

##### 行为与约束

命令总览或该命令的详情，经Telnet输出预算编码后发送；只查询本地静态说明，不yield等待业务操作。

### 失败方式

#### unknown help topic

##### 错误码/代码

unknown help topic

##### 行为与约束

未识别的主题返回明确提示和help引导，不执行其它命令。

#### AUTH_REQUIRED

##### 错误码/代码

AUTH_REQUIRED

##### 行为与约束

未认证连接查询管理主题时拒绝，认证状态保持不变。

#### usage: help [COMMAND]

##### 错误码/代码

usage: help [COMMAND]

##### 行为与约束

提供多余参数或终端分词失败时，本次命令返回错误；不关闭框架进程。

### 限制与注意

- 这里只描述已经实现的命令，不通过帮助宣称完整热更新、原生库热卸载或未实现的管理能力。

### 具体示例

#### 查询总览和具体功能

##### 标题

查询总览和具体功能

##### 适用语言/范围

text

##### 错误码/代码

```text
help
help log
help exec
help restart
help help
```

### 源码溯源

- `modules/ws/telnet_debug/commands.ws`；SHA-256 `fc4ec27939ec29987c4c3c54d7dcc79b57a20a16163a800ddb0c0e3973be5ee5`；[实现归属](http://127.0.0.1:8770/p/ws/?node=telnet_debug)。


---

## telnet_debug log

实现状态：**implemented**；契约来源：`docs/api/data/telnet_debug.json`，条目 `telnet-debug-log`。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

modules/ws/telnet_debug/main.ws

### 返回值



### 失败方式



### 限制与注意



### 名称

telnet_debug log

### 完整签名

log status | config | configure FILE | level ... | enable ... | mute ... | unmute ... | reset | reload | flush

### 分类

终端扩展

### 用途

在终端管理进程日志状态和配置。

### 行为与约束

- 由命令解析器构造ws.admin.log纯数据请求，复用现有日志验证/定时屏蔽/基线与overlay，不执行shell命令。
- 可设置总等级/指定日志名等级、总开关/指定日志名开关、临时屏蔽及解除、刷新和配置reload/reset；具体命令参数以help输出和扩展README为准。日志默认名使用引号空串""，带空格名称支持引号。
- log configure从服务端配置目录相对/绝对路径读取最多64KiB的YAML/INI数据文件，通过ws.conf解析后提交日志patch，可管理格式、输出目的地/轮转和对象渲染限额。不执行配置脚本，也不会注册新的配置watcher。

### 参数



### 具体示例

#### 日志管理

##### 标题

日志管理

##### 适用语言/范围

text

##### 错误码/代码

```text
log status
log level warn
log enable off
log enable on
log reload
```

### 源码溯源

- `modules/ws/telnet_debug/main.ws`；SHA-256 `04771fa475bc19067e023eda255e8fa904a380c1373bb621e0266366b277f8de`；[实现归属](http://127.0.0.1:8770/p/ws/?node=telnet_debug)。


---

## telnet_debug exec

实现状态：**implemented**；契约来源：`docs/api/data/telnet_debug.json`，条目 `telnet-debug-exec`。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

modules/ws/telnet_debug/main.ws

### 返回值

#### terminal response

##### 名称

terminal response

##### 类型

text

##### 行为与约束

等待脚本完成后展示有界捕获输出、返回值字符串或错误；不是任意Lua对象或MQ数据返回。输出经过Telnet控制字符编码并受max_output_bytes限制。

### 失败方式

#### usage / target / compile / budget / execution error

##### 错误码/代码

usage / target / compile / budget / execution error

##### 行为与约束

参数、目标状态、WS编译或脚本预算/执行错误在当前会话响应中报告，不回滚已发生副作用；输入/协议超限或网络失败可能关闭该会话。

### 限制与注意

- execfile默认根为运行配置目录，无CONFIG启动时为调用cwd；直接exec不受文件定位影响。

### 名称

telnet_debug exec

### 完整签名

exec INSTANCE -- WS_SOURCE | exec INSTANCE … .end | execfile INSTANCE PATH

### 分类

终端扩展

### 用途

在指定业务module VM中运行WS脚本。

### 行为与约束

- INSTANCE必须是精确实例。优先使用直接单行或多行exec；单行--后保留源码原字节，多行模式累积到.end执行，.abort取消尚未执行的输入，总源码最多64KiB。execfile保留为可选兼容命令，仅读取admin_script_root内普通.ws文件；直接exec不需要配置脚本目录。
- 使用ws.admin.exec/exec_file的编译、分配、时间、指令和输出预算，目标READY且绑定当次incarnation。脚本允许目标VM受控require和全局状态，不自动读取其他函数的局部变量。
- 输入出错、编译错误或脚本失败会返回本会话错误结果；先前的业务副作用不会回滚。脚本执行期间连接中断可能在后续I/O时才发现，已启动任务仍受自身预算控制，不承诺断线立即撤销。停止管理module会撤销它拥有的等待；不构成跨module事务。

### 参数

#### INSTANCE

##### 名称

INSTANCE

##### 类型

string

##### 必填

true

##### 行为与约束

精确目标实例名，如app或room#7，不做组负载均衡。目标须READY且有任务额度，执行绑定该次incarnation；含空格时使用终端参数引号规则。

#### WS_SOURCE

##### 名称

WS_SOURCE

##### 类型

WS source text

##### 必填

false

##### 默认值

省略时进入多行收集

##### 行为与约束

单行模式放在--加至少一个空格/tab之后，分隔符后的源码保留原字节而不按终端参数重新分词。单行源码最多65536字节；多行按每行字节加换行累计最多65536字节，并仍受max_line_bytes限制。

#### .end / .abort

##### 名称

.end / .abort

##### 类型

整行控制文本

##### 必填

false

##### 默认值

多行模式继续收集

##### 行为与约束

仅多行收集中识别精确整行.end提交执行、.abort丢弃未执行源码；不执行其它尚未提交的行。

#### PATH（仅execfile）

##### 名称

PATH（仅execfile）

##### 类型

string

##### 必填

true

##### 行为与约束

可选文件命令的.ws路径。相对admin_script_root，默认配置目录，无CONFIG时为调用cwd；绝对路径也须位于允许根内。普通文件最多64KiB，拒绝测试/生成角色、package.wd、目录与越界。直接exec不需要该参数或任何脚本文件。

### 具体示例

#### 独立终端中先加载目标，再直接执行单行WS

##### 标题

独立终端中先加载目标，再直接执行单行WS

##### 适用语言/范围

text

##### 错误码/代码

```text
load ws.counter
exec ws.counter -- local m=require("ws.module"); print(m.self()); return 6*7
```

#### 多行WS：提交执行或放弃尚未执行的输入

##### 标题

多行WS：提交执行或放弃尚未执行的输入

##### 适用语言/范围

text

##### 错误码/代码

```text
exec ws.counter
local m=require("ws.module")
m.sleep(5)
print(m.self())
return 6*7
.end

exec ws.counter
print("this is discarded")
.abort
```

#### 可选文件模式，需已有目标和允许目录内的文件

##### 标题

可选文件模式，需已有目标和允许目录内的文件

##### 适用语言/范围

text

##### 错误码/代码

```text
execfile app scripts/check_app.ws
```

### 源码溯源

- `modules/ws/telnet_debug/main.ws`；SHA-256 `04771fa475bc19067e023eda255e8fa904a380c1373bb621e0266366b277f8de`；[实现归属](http://127.0.0.1:8770/p/ws/?node=telnet_debug)。


---

## telnet_debug line protocol

实现状态：**implemented**；契约来源：`docs/api/data/telnet_debug.json`，条目 `telnet-debug-protocol`。

### 实现状态

implemented

### 适用语言/范围

WS

### 实现来源

modules/ws/telnet_debug/main.ws

### 返回值



### 失败方式



### 限制与注意

- Telnet子协商原始数据最多1024字节；口令连续错误3次关闭连接。

### 名称

telnet_debug line protocol

### 完整签名

Telnet IAC negotiation + bounded UTF-8 command lines

### 分类

终端扩展

### 用途

支持普通Telnet客户端和有界行模式输入。

### 行为与约束

- 增量解析跨TCP分片的CRLF、CR-NUL、裸CR/LF、IAC命令和子协商。CR立即提交命令，紧随的LF/NUL即使跨包也被吞掉，不重复提交；兼容字符模式Telnet按Enter发送CR-NUL。支持BS/DEL删除及Ctrl-U清空当前行，协商ECHO后由服务端回显。
- 支持有限的上下键历史与草稿恢复，不实现完整ANSI编辑或补全。支持ECHO/SGA协商；其他未知DO/WILL选项分别拒绝为WONT/DONT，DONT/WONT不重复响应；子协商和行缓冲有界。
- 有限连接、输入行、脚本和输出预算用于避免空闲或慢客户端无限保留资源；写超时或协议/输入超限可关闭该连接。授权token不写日志。

### 参数



### 具体示例

#### 基本会话

##### 标题

基本会话

##### 适用语言/范围

text

##### 错误码/代码

```text
WS telnet_debug
ws> help
ws> list
ws> stats on
ws> cpu 500
ws> quit
```

### 源码溯源

- `modules/ws/telnet_debug/main.ws`；SHA-256 `04771fa475bc19067e023eda255e8fa904a380c1373bb621e0266366b277f8de`；[实现归属](http://127.0.0.1:8770/p/ws/?node=telnet_debug)。


