# 结构化日志与动态控制：终端与文件输出

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `log.set_output` — 为默认日志或指定名字选择终端、文件及滚动保留策略。（implemented）
- `log.flush` — 刷新一个名字或全部目标的日志库文件缓冲。（implemented）

---

## log.set_output

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-set-output`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.set_output

### 完整签名

log.set_output(name, [options]) -> true

### 分类

终端与文件输出

### 用途

为默认日志或指定名字选择终端、文件及滚动保留策略。

### 行为与约束

- nil/空字符串/default 的输出配置是回退目标：所有没有精确输出配置的日志名共用它。其他名字设置独立目标，只接收该日志名的记录。每条记录选择一个目标，不同时复制到终端和文件。
- options 为 nil 或省略时，清除该名字（default 表示回退目标）的运行时输出覆盖，恢复[log] 配置段基线。基线无配置时普通名字使用回退目标，default 使用 console/stderr；不清除等级或开关。
- 终端输出使用 `type="console"`，stream 选择 stderr 或 stdout。默认目标是终端 stderr。文件输出使用 `type="file"` 并指定 filename；使用追加模式打开已存在文件，缺失的父目录会自动递归创建。相对路径按进程工作目录解析。
- 文件可同时启用大小与时间条件，任一满足即在下一条记录写入前滚动。max_bytes=0 关闭大小条件，interval="none" 关闭时间条件。day/hour 按宿主本地日历边界计算，空闲时不主动创建空归档；打开旧文件时参考其修改时间。
- 当前文件始终使用 filename；归档依次为 filename.1（最新）至 filename.N（最旧）。max_files 只计算归档，不包含当前文件；为 0 时滚动丢弃旧内容而不保留归档。超过保留上限的最旧归档被移除。 降低保留数后，下次发生滚动或启用年龄后的清理检查时，移除超出新 max_files 的数字归档。
- 大小按最终编码后的字节数计入。非空当前文件加上待写整行将超过阈值时先滚动；单行大于阈值时允许完整写入空文件，避免同一条记录反复滚动。设置新目标会先验证并打开，再替换旧目标；无效配置不改变原目标。
- 文件输出先递归创建缺失的父目录（0777 再受进程 umask 限制），再以追加方式打开活动文件；相对 filename 基于进程 cwd。无权限、目录位置已有普通文件、悬空链接或无效文件路径使配置失败并保留旧日志设置。路径解析和配置字段校验阶段不创建目录；候选输出准备期间已创建的目录及空文件不承诺回滚。尚未存在的目录后缀不接受 . / .. 路径分量。
- interval=day/hour 按宿主本地日历日/小时切换，在新周期第一条实际写入前滚动；无需定时空建文件。max_bytes 按字节检查，写入下一条会超限时先分卷；若活动文件已有超限内容，下条写入前分卷。单条日志不拆分：一条记录本身大于 max_bytes 时允许独占一个超限卷，后续记录再滚动。
- 活动文件固定为 filename；归档为 filename.1、filename.2…，.1 最新。max_files 限制归档数量，不含活动文件，0 不保留归档；这组数字后缀属于该输出，不能给其他业务文件使用。日期和大小任一条件满足即滚动。
- max_age_days=0 保持只按 max_files 控制归档数量；>0 时增加按最后修改时间计算的年龄清理。数量与年龄任一超限就删除。清理在配置后的首次实际写入、滚动时及持续写入期间每60秒最多一次触发；不创建后台线程，不在无日志写入时单独清理，也不延长进程寿命。扫描/删除失败按 LOG_IO 保留错误返回，不重放日志；已经完成的目录创建、归档移动或删除不能回滚。

### 参数

#### name

##### 名称

name

##### 类型

string | nil

##### 必填

true

##### 行为与约束

精确日志名；nil/空字符串/default 设置未指定名字的回退输出。 非空名称最多 127 字节，不允许 NUL。

#### options

##### 名称

options

##### 类型

table | nil

##### 必填

false

##### 行为与约束

输出选项；以原始 table 读字段，不调用元方法。未知字段以及不属于当前 type 的字段会拒绝。nil/省略清除运行时输出覆盖并恢复[log] 配置段基线。

##### 默认值

nil：恢复[log] 配置段基线/默认输出

#### options.type

##### 名称

options.type

##### 类型

string

##### 必填

true

##### 行为与约束

console 或 file。

#### options.stream

##### 名称

options.stream

##### 类型

string

##### 必填

false

##### 默认值

stderr

##### 行为与约束

console 专用；stderr 或 stdout。

#### options.filename

##### 名称

options.filename

##### 类型

string

##### 必填

false

##### 行为与约束

file 时必填；非空文件路径，不能含 NUL。日志名不会自动当作路径或拼接到文件名。 必须为普通文件路径，不能含控制字符；缺失父目录自动递归创建，目录和完整路径需在平台长度限制内，并为归档后缀留出空间。拒绝 FIFO、目录和悬空软链接。

#### options.max_bytes

##### 名称

options.max_bytes

##### 类型

integer

##### 必填

false

##### 默认值

10485760（10 MiB）

##### 行为与约束

file 专用；滚动阈值，单位字节，0 关闭大小滚动。 必须是非负 Lua integer，且不超过当前平台 size_t 可表示范围。

#### options.interval

##### 名称

options.interval

##### 类型

string

##### 必填

false

##### 默认值

day

##### 行为与约束

file 专用；none、hour、day，分别表示关闭时间条件、按小时、按天。

#### options.max_files

##### 名称

options.max_files

##### 类型

integer

##### 必填

false

##### 默认值

7

##### 行为与约束

file 专用；保留归档数 0..1000，不含当前文件。

#### options.max_age_days

##### 名称

options.max_age_days

##### 类型

integer

##### 必填

false

##### 默认值

0（不按年龄删除）

##### 行为与约束

file 专用；归档最大年龄，0..36500 天。1 天按 86400 秒计，以文件最后修改时间计算；达到年龄的归档自动删除。只处理当前 filename 的数字归档族（如 service.log.1），不删除活动文件或其它日志名的文件；年龄清理不跟随符号链接。

### 返回值

#### ok

##### 名称

ok

##### 类型

true

##### 行为与约束

新输出目标已安装；不 yield。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

业务源码加载/准备阶段禁止调用。可在 init、dispatch、运行中的普通协程及关闭阶段的 __close/__gc 诊断中使用；logger 必须仍存活。

#### LOG_ARGUMENT

##### 错误码/代码

LOG_ARGUMENT

##### 行为与约束

选项类型、未知/不相干字段、取值或路径无效；另一个输出占用同一文件、硬/软链接别名或归档路径族也会拒绝。抛 Lua 错误，保留原输出配置。

#### LOG_IO

##### 错误码/代码

LOG_IO

##### 行为与约束

文件打开、归档清理或文件系统操作失败；配置调用抛 Lua 错误，保留原输出配置。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

命名规则达到 1024 个的限制，或原生内存分配失败；抛 Lua 错误。

### 限制与注意

- 配置以进程为范围；各 module 应约定由一个初始化模块配置，避免启动顺序决定最终值。
- 同步输出：终端直接 write 到 stdout/stderr 文件描述符，文件逐条写入并 fflush。不执行 fsync；成功表示本次数据已交给操作系统，不承诺断电持久性。
- 活动文件及其数字归档族必须由一个 ws 进程独占管理；进程内互斥不协调其他进程或外部 logrotate。不同进程应使用不同文件名。
- 文件系统异常可能发生在部分记录或部分滚动操作之后，不能把失败视为事务回滚；调用方应处理写入返回的 nil,error。
- 原配置不变只保证路由/选项未替换，不是文件系统事务：失败前新建的空文件不会回滚。写入/滚动失败不自动重试原记录。
- 终端重定向到已关闭管道时，日志写入返回 nil,LOG_IO，不会因本次写入的 SIGPIPE 终止 ws。处理仅在本次写入线程内生效，不改变进程全局 SIGPIPE 处理器；宿主原有信号屏蔽与待处理信号保持其原本语义。
- 配置依次叠加内置默认、最近成功的[log] 配置段基线、运行时覆盖。configure 和旧 setter 写运行时覆盖；管理显式 reload 从全局缓存重新读取 [log] 并只替换基线；reset 清全部运行时覆盖。更改不写回文件。
- 配置先准备并验证整体候选，再原子切换配置世代；本条日志持有短期世代引用，格式、限制和输出目标不会混用。失败保留旧配置；预创建的目录及空文件不承诺删除。
- 文件滚动与字节计数由本进程 logger 统一管理；多个 WS 进程应使用不同活动文件/归档族，不保证与外部同时追加、改名或删除日志文件的工具协同滚动。
- console.enabled=true 时，日志及摘要也发送到独立 console 目标；主路由和附加终端的同一 stdout/stderr 会去重。任一目标失败可能已有另一目标写入；普通记录不自动重试。

### 具体示例

#### Lua兼容片段：默认终端，审计单独落盘并按天/大小滚动

##### 标题

Lua兼容片段：默认终端，审计单独落盘并按天/大小滚动

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    log.set_output("", {type = "console", stream = "stderr"})
    -- 缺失的日志目录由日志组件自动创建
    log.set_output("audit", {
        type = "file", filename = "logs/audit.log",
        max_bytes = 10 * 1024 * 1024, interval = "day", max_files = 14,
    })
    local ok, err = log.info("audit", "action", "login", "uid", 42)
    assert(ok ~= nil, err)
end }
```

#### Lua兼容片段：纯大小滚动与不滚动

##### 标题

Lua兼容片段：纯大小滚动与不滚动

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    log.set_output("trace", {type = "file", filename = "trace.log",
        max_bytes = 1024 * 1024, interval = "none", max_files = 3})
    log.set_output("permanent", {type = "file", filename = "permanent.log",
        max_bytes = 0, interval = "none", max_files = 0})
end }
```

#### Lua兼容片段：清除独立输出并重置默认目标

##### 标题

Lua兼容片段：清除独立输出并重置默认目标

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    log.set_output("audit", nil) -- 恢复[log] 配置段基线，基线无专用输出时使用回退目标
    log.set_output(nil, nil)     -- 恢复基线回退目标，缺少 [log] 段时为 stderr
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.flush

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-flush`。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 名称

log.flush

### 完整签名

log.flush([name]) -> true | nil, error

### 分类

终端与文件输出

### 用途

刷新一个名字或全部目标的日志库文件缓冲。

### 行为与约束

- 不传 name 刷新全部已配置输出；显式传 nil 或空字符串选择默认输出。指定普通名字时刷新其精确输出，没有精确配置则刷新默认回退输出。
- 文件写入本身已逐条 fflush；此接口可显式检查文件目标的刷新结果。终端以直接 write 方式即时输出，没有日志库缓冲，flush 对终端为空操作并返回 true。不会刷新 print 或宿主 C stdio 的 stdout/stderr 缓冲，也不替代 fsync、不强制执行时间滚动。
- 同时立即尝试输出全部待汇总的洪泛摘要（即使指定 name），随后刷新所选文件。摘要尊重 enabled 开关；被显式关闭的目标保持静默。摘要失败保留计数并在后续 tick 重试；不延长无业务工作进程的生命周期。

### 参数

#### name

##### 名称

name

##### 类型

string | nil

##### 必填

false

##### 默认值

省略：全部输出

##### 行为与约束

省略表示所有输出；显式 nil/空字符串表示默认输出；其他名字使用自己的目标或回退目标。 非空名称最多 127 字节，不允许 NUL。

### 返回值

#### ok

##### 名称

ok

##### 类型

true | nil

##### 行为与约束

true 表示所选文件目标刷新成功，或所选目标为无日志库缓冲的终端；nil 表示文件刷新失败。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

失败时为 LOG_IO 开头的诊断；成功无第二返回值。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

业务源码加载/准备阶段禁止调用。可在 init、dispatch、运行中的普通协程及关闭阶段的 __close/__gc 诊断中使用；logger 必须仍存活。

#### LOG_IO

##### 错误码/代码

LOG_IO

##### 行为与约束

文件刷新或本次待汇总摘要写入失败返回 nil,LOG_IO，不抛 Lua 错误；部分目标可能已经完成。

### 限制与注意

- 不 yield；不能关闭宿主 stdout/stderr。输出对象在 runtime 销毁时统一释放。
- 终端的已关闭管道错误由实际写入报告；对终端执行 flush 不探测文件描述符或管道状态。
- console.enabled=true 时，日志及摘要也发送到独立 console 目标；主路由和附加终端的同一 stdout/stderr 会去重。任一目标失败可能已有另一目标写入；普通记录不自动重试。

### 具体示例

#### Lua兼容片段：检查刷新结果

##### 标题

Lua兼容片段：检查刷新结果

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return { init = function()
    log.info("", "event", "checkpoint")
    local ok, err = log.flush()
    assert(ok, err)
end }
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


