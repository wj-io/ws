# 结构化日志与动态控制：日志配置

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `[log] 配置：启动加载、完整字段与重载` — 先看这里：日志配置文件格式、启动顺序、全部字段默认值和显式重载流程。（implemented）

---

## [log] 配置：启动加载、完整字段与重载

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-section-startup`。

### 名称

[log] 配置：启动加载、完整字段与重载

### 完整签名

YAML: log: {...} / INI: [log]; runtime: conf_files={"settings.yaml"}; CLI: ws --conf settings.yaml CONFIG.ws

### 分类

日志配置

### 用途

先看这里：日志配置文件格式、启动顺序、全部字段默认值和显式重载流程。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/section_config.c

### 行为与约束

- 把 log.output.type 设置为 file，并填写 log.output.filename，即可把所有未设置专用输出的日志写入该文件；它不是配置文件路径。下面第一个 YAML/INI 示例直接演示全部日志写文件，无需先在业务代码里调用 set_output。日志组件自动递归创建缺失的父目录。
- 启动按解析 CONFIG → conf_files（按数组顺序）→ CLI --conf（按参数顺序）→ 日志初始化 → 其他运行时内容及 module 执行。日志使用 ws.conf.load_section("log", {}) 从已接受缓存读取，不自行读盘、不走 MQ、不 yield。
- YAML 使用顶层 log 映射，INI 使用 [log] 并以点键表达嵌套项。字段、默认值、类型、范围、输出和错误校验与 log.configure 相同。段缺失使用内置默认值；只有 CONF_SECTION_NOT_FOUND 属于正常缺省，其他转换或日志校验/输出准备失败使启动失败，业务入口尚未执行。
- 配置优先级为内置默认 → 已应用的 [log] 基线 → 日志 API 运行时覆盖。同名段遵循全局缓存整段覆盖/来源回退，不逐字段跨文件合并。INI 原值由 load_section 在接受时冻结的变量环境中转换；YAML 保留类型/引号/null，最终仍由日志组件验证。
- 启动只读取一次。磁盘变化、其他 VM 的 conf.open/reload 提交及模块重启均不自动更新日志。管理 admin.log({op="reload"}) 从当前已接受缓存重读 [log]，不读磁盘；要更新文件须先通过 ws.conf 接受新一代。该过程不构成跨 conf 缓存和 logger 的原子事务，日志校验失败不会撤销已成功接受的配置源。
- 下表字段名从 log 开始，YAML 对应顶层 log 映射内的键；INI 在 [log] 下省略 log. 前缀，以点键表示嵌套对象。启动段中所有字段可省略，缺项用内置默认；这与 log.configure 的增量 patch（缺项保留原运行时覆盖）不同。

### 参数

#### log

##### 名称

log

##### 类型

table

##### 必填

false

##### 默认值

内置默认日志配置

##### 行为与约束

YAML 顶层映射或 INI [log] 命名段；与其他系统配置放在同一文件中。整个段可缺省。

#### log.enabled

##### 名称

log.enabled

##### 类型

boolean

##### 必填

false

##### 行为与约束

总开关；false 时关闭全部日志输出，但仍验证并保存配置以便后续恢复。

##### 默认值

true

#### log.level

##### 名称

log.level

##### 类型

string

##### 必填

false

##### 行为与约束

总最低等级 debug/info/warn/error。

##### 默认值

info

#### log.format

##### 名称

log.format

##### 类型

string

##### 必填

false

##### 行为与约束

模板，规则与 log.set_format 相同，最多8192字节。

##### 默认值

{sys.time} [{sys.level}] [{sys.name}] module={sys.moduleid} thread={sys.thread} co={sys.coroutine} {sys.file}:{sys.line} {fields}

#### log.limits

##### 名称

log.limits

##### 类型

table

##### 必填

false

##### 行为与约束

部分渲染限制；每项类型、范围和默认值同 log.set_limits。

##### 默认值

max_depth=3,max_table_items=64,max_string_bytes=1024,max_nodes=256,max_record_bytes=16384

#### log.limits.max_depth

##### 名称

log.limits.max_depth

##### 类型

integer

##### 必填

false

##### 默认值

3

##### 行为与约束

允许展开的 table 层数，范围 0..16。根 table 是第 1 层；3 展开根及两层嵌套表，后续表显示 <depth-limit>。0 不展开任何 table。

#### log.limits.max_table_items

##### 名称

log.limits.max_table_items

##### 类型

integer

##### 必填

false

##### 默认值

64

##### 行为与约束

每个 table 最多展开的键值对数，范围 1..1024；有剩余项时显示 <item-limit>。不是整条日志的总表项数。

#### log.limits.max_string_bytes

##### 名称

log.limits.max_string_bytes

##### 类型

integer

##### 必填

false

##### 默认值

1024

##### 行为与约束

单个业务字符串的输入字节上限，范围 16..65536，作用于字段名、表中字符串键/值、字段字符串值及 global 字符串值；超过显示 <string-limit>。UTF-8 保留完整字符前缀，非法字节转义；限制转义前字节，不是输出字符数。

#### log.limits.max_nodes

##### 名称

log.limits.max_nodes

##### 类型

integer

##### 必填

false

##### 默认值

256

##### 行为与约束

一次写入中字段及所有 global 值共享的总值节点预算，范围 1..4096；用尽显示 <node-limit> 并停止继续遍历对象。

#### log.limits.max_record_bytes

##### 名称

log.limits.max_record_bytes

##### 类型

integer

##### 必填

false

##### 默认值

16384（16 KiB）

##### 行为与约束

整条物理日志的输出字节上限，包含结尾换行，范围 128..65536；超出使用 <truncated> 标记。转义后的字符串、系统元数据、模板文本都计入。

#### log.output

##### 名称

log.output

##### 类型

table

##### 必填

false

##### 行为与约束

全局回退输出；完整单个输出规则，字段同 log.set_output；传入后替换该输出规则。

##### 默认值

{type="console",stream="stderr"}

#### log.output.type

##### 名称

log.output.type

##### 类型

string

##### 必填

false

##### 行为与约束

提供 output 对象时必填；console 或 file。整个 output 省略时使用默认 console/stderr。

##### 默认值

整个 output 省略时为 console

#### log.output.stream

##### 名称

log.output.stream

##### 类型

string

##### 必填

false

##### 默认值

stderr

##### 行为与约束

console 专用；stderr 或 stdout。 同样适用于 log.names.<name>.output 中的对应字段。

#### log.output.filename

##### 名称

log.output.filename

##### 类型

string

##### 必填

false

##### 行为与约束

file 时必填；非空文件路径，不能含 NUL。日志名不会自动当作路径或拼接到文件名。 必须为普通文件路径，不能含控制字符；缺失父目录自动递归创建，目录和完整路径需在平台长度限制内，并为归档后缀留出空间。拒绝 FIFO、目录和悬空软链接。 同样适用于 log.names.<name>.output 中的对应字段。

##### 默认值

file 时必填，console 时不允许

#### log.output.max_bytes

##### 名称

log.output.max_bytes

##### 类型

integer

##### 必填

false

##### 默认值

10485760（10 MiB）

##### 行为与约束

file 专用；滚动阈值，单位字节，0 关闭大小滚动。 必须是非负 Lua integer，且不超过当前平台 size_t 可表示范围。 同样适用于 log.names.<name>.output 中的对应字段。

#### log.output.interval

##### 名称

log.output.interval

##### 类型

string

##### 必填

false

##### 默认值

day

##### 行为与约束

file 专用；none、hour、day，分别表示关闭时间条件、按小时、按天。 同样适用于 log.names.<name>.output 中的对应字段。

#### log.output.max_files

##### 名称

log.output.max_files

##### 类型

integer

##### 必填

false

##### 默认值

7

##### 行为与约束

file 专用；保留归档数 0..1000，不含当前文件。 同样适用于 log.names.<name>.output 中的对应字段。

#### log.output.max_age_days

##### 名称

log.output.max_age_days

##### 类型

integer

##### 必填

false

##### 默认值

0（不按年龄删除）

##### 行为与约束

file 专用；归档最大年龄，0..36500 天。1 天按 86400 秒计，以文件最后修改时间计算；达到年龄的归档自动删除。只处理当前 filename 的数字归档族（如 service.log.1），不删除活动文件或其它日志名的文件；年龄清理不跟随符号链接。 同样适用于 log.names.<name>.output.max_age_days。

#### log.names

##### 名称

log.names

##### 类型

table<string,table>

##### 必填

false

##### 行为与约束

按完整日志名映射规则，逐名字/字段合并；有效配置最多1024个名字。 日志名为精确字符串，最多127字节且不含 NUL；含点的日志名建议使用 YAML 带引号的完整键。

##### 默认值

{}

#### log.names.<name>.enabled

##### 名称

log.names.<name>.enabled

##### 类型

boolean

##### 必填

false

##### 行为与约束

该名字开关，仍受总开关约束。

##### 默认值

继承：允许

#### log.names.<name>.level

##### 名称

log.names.<name>.level

##### 类型

string

##### 必填

false

##### 行为与约束

该名字附加最低等级 debug/info/warn/error，仍受总等级约束。

##### 默认值

仅总等级

#### log.names.<name>.output

##### 名称

log.names.<name>.output

##### 类型

table | false

##### 必填

false

##### 行为与约束

该日志名的专用完整输出规则；字段同 log.output。false 显式使用总回退输出；省略时使用总回退输出。

##### 默认值

继承[log] 配置段基线，否则总回退输出

#### log.names.<name>.rate_limit

##### 名称

log.names.<name>.rate_limit

##### 类型

boolean

##### 必填

false

##### 行为与约束

false 豁免该名字的位置限流；true 接受总限流设置，不能在总限流关闭时单独启用。

##### 默认值

true

#### log.rate_limit

##### 名称

log.rate_limit

##### 类型

table

##### 必填

false

##### 行为与约束

位置 token bucket 部分配置。单位：rate条/秒，burst条。

##### 默认值

以下字段默认值

#### log.rate_limit.enabled

##### 名称

log.rate_limit.enabled

##### 类型

boolean

##### 必填

false

##### 行为与约束

是否启用位置限流，覆盖 debug/info/warn/error 所有级别。

##### 默认值

false

#### log.rate_limit.rate

##### 名称

log.rate_limit.rate

##### 类型

integer

##### 必填

false

##### 行为与约束

每个位置补充 token 速度，1..1000000 条/秒，按单调时钟连续补充。

##### 默认值

100

#### log.rate_limit.burst

##### 名称

log.rate_limit.burst

##### 类型

integer

##### 必填

false

##### 行为与约束

每个位置 token 容量和初始额度，1..1000000 条。

##### 默认值

200

#### log.rate_limit.summary_interval_ms

##### 名称

log.rate_limit.summary_interval_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

从第一次抑制起至摘要的间隔，100..3600000 毫秒；运行时轮询时输出。

##### 默认值

10000

#### log.rate_limit.max_sites

##### 名称

log.rate_limit.max_sites

##### 类型

integer

##### 必填

false

##### 行为与约束

独立位置桶数量上限，1..4096；满额、路径过长或分配失败时进入按等级共享的4个overflow桶，不按新位置无限放行。调低上限时，未写出的旧摘要保留在退休位置并计入sites，暂时可能超过新max_sites（仍不超过4096）；在腾出额度前不新增独立桶。

##### 默认值

1024

#### log.console

##### 名称

log.console

##### 类型

table

##### 必填

false

##### 默认值

{enabled=false,stream="stderr"}

##### 行为与约束

进程范围的独立附加终端输出，适用于所有通过统一筛选的日志名。与 output 及具名 output 路由并行；按下面字段部分更新，不替换文件配置。

#### log.console.enabled

##### 名称

log.console.enabled

##### 类型

boolean

##### 必填

false

##### 默认值

false

##### 行为与约束

是否追加终端副本。output.type=file 时设 true 可同时写文件和终端；false 只关闭此附加副本，不关闭原有 output.type=console 主路由。

#### log.console.stream

##### 名称

log.console.stream

##### 类型

string

##### 必填

false

##### 默认值

stderr

##### 行为与约束

附加终端目标：stderr 或 stdout。启用且与当前主路由是同一个 stdout/stderr 时，只写一次；两个不同终端流可分别接收一份。

### 返回值

#### baseline

##### 名称

baseline

##### 类型

process logger configuration

##### 行为与约束

所有 VM 共用的已验证日志基线；不共享配置 VM 的 Lua table。

### 失败方式

#### CONF_SECTION_NOT_FOUND

##### 错误码/代码

CONF_SECTION_NOT_FOUND

##### 行为与约束

正常缺段，使用默认日志配置。

#### CONF_* / LOG_* / OUT_OF_MEMORY

##### 错误码/代码

CONF_* / LOG_* / OUT_OF_MEMORY

##### 行为与约束

配置转换、字段/范围验证、输出预打开或内存失败；旧 logger 基线保留，初始化失败终止启动。失败写 ws.log ERROR event=configuration_failed，仅固定安全字段；日志失败用有界宿主诊断，保留原错误。相同控制器失败诊断每秒最多一次，failures累计所有失败，成功后重新允许首条诊断。

#### INVALID_CONFIG

##### 错误码/代码

INVALID_CONFIG

##### 行为与约束

已移除的 runtime.logging 被明确拒绝，迁移到 conf_files/--conf 与 [log] 段。

### 限制与注意

- reset 清除运行时覆盖，恢复最近一次成功应用的 [log] 基线；原文件删除本身不会移除已接受段。新来源接受和段删除/回退由 ws.conf 负责。原子日志提交不回滚可能已创建的空输出文件。
- 首次启动无需业务手动调用 log.configure/load_section；运行时负责在统一预载完成后调用日志组件。不要在源码加载/准备阶段调用日志 setter；业务运行时调整放在 init 或消息处理器。
- 重载的两步为：先 conf.open 或 File:reload 接受新文件代，再 admin.log({op="reload"}) 应用缓存段。直接编辑文件、单独更新缓存、再次 require("ws.log") 或重启某个业务 module 都不会自动刷新进程日志。
- 完整可运行 WS 示例位于 examples/log_controls；示例的业务代码先通过显式构建产生服务产物。上面的 Lua 兼容片段用于说明配置与调用位置，不宣称未经检查的全部片段都是严格 WS。
- 文件输出先递归创建缺失的父目录（0777 再受进程 umask 限制），再以追加方式打开活动文件；相对 filename 基于进程 cwd。无权限、目录位置已有普通文件、悬空链接或无效文件路径使配置失败并保留旧日志设置。路径解析和配置字段校验阶段不创建目录；候选输出准备期间已创建的目录及空文件不承诺回滚。尚未存在的目录后缀不接受 . / .. 路径分量。
- interval=day/hour 按宿主本地日历日/小时切换，在新周期第一条实际写入前滚动；无需定时空建文件。max_bytes 按字节检查，写入下一条会超限时先分卷；若活动文件已有超限内容，下条写入前分卷。单条日志不拆分：一条记录本身大于 max_bytes 时允许独占一个超限卷，后续记录再滚动。
- 活动文件固定为 filename；归档为 filename.1、filename.2…，.1 最新。max_files 限制归档数量，不含活动文件，0 不保留归档；这组数字后缀属于该输出，不能给其他业务文件使用。日期和大小任一条件满足即滚动。
- max_age_days=0 保持只按 max_files 控制归档数量；>0 时增加按最后修改时间计算的年龄清理。数量与年龄任一超限就删除。清理在配置后的首次实际写入、滚动时及持续写入期间每60秒最多一次触发；不创建后台线程，不在无日志写入时单独清理，也不延长进程寿命。扫描/删除失败按 LOG_IO 保留错误返回，不重放日志；已经完成的目录创建、归档移动或删除不能回滚。
- 文件滚动与字节计数由本进程 logger 统一管理；多个 WS 进程应使用不同活动文件/归档族，不保证与外部同时追加、改名或删除日志文件的工具协同滚动。
- output/具名 output 是主路由，console 是独立附加终端目标。保持兼容：仅设置 output.type=file 默认仍只写文件；需要双写时显式设置 console.enabled=true。仅关闭 console.enabled 不会关闭 type=console 的主路由；想只写文件应使用 type=file 且 console.enabled=false。
- 开关、等级、mute 和位置限流只判定一次；字段和 global 占位符只渲染一次，渲染预算不会因双写翻倍。所有已启用且不同的目标各尝试一次，同一 stdout/stderr 自动去重；普通日志不自动重试。
- 所有目标成功才返回 true，emitted 按逻辑日志记录加1，不按目标数加2。任一目标失败返回 nil,error，io_errors 按本次失败操作加1；另一个目标仍会尝试且可能已经写入，不能把错误当成两个目标都没写入，也不应无条件重试。
- 洪泛摘要同样发送到主路由与附加 console；只对尚未成功送达的目标重试，已完成目标不重复发送同一批计数，后来新增抑制量按增量发送。summaries 统计全部当前目标已完成的逻辑汇总批次。失败目标可能已写入部分字节，不能回滚这些字节；关闭附加 console 后不继续向已关闭目标重试。

### 具体示例

#### 文件和 console 同时输出：独立配置、目录创建、滚动与保留

##### 标题

文件和 console 同时输出：独立配置、目录创建、滚动与保留

##### 适用语言/范围

yaml

##### 错误码/代码

```yaml
log:
  enabled: true
  console:
    enabled: true
    stream: stderr
  level: info
  output:
    type: file
    filename: logs/service/service.log
    interval: day
    max_bytes: 104857600
    max_files: 100
    max_age_days: 14

```

#### 完整字段参考（终端回退输出与 audit 专用文件）

##### 标题

完整字段参考（终端回退输出与 audit 专用文件）

##### 适用语言/范围

yaml

##### 错误码/代码

```yaml
log:
  enabled: true
  console:
    enabled: true
    stream: stderr
  level: info
  format: "{sys.time} [{sys.level}] [{sys.name}] {sys.moduleid} {sys.file}:{sys.line} {fields}"
  output:
    type: console
    stream: stderr
  limits:
    max_depth: 3
    max_table_items: 64
    max_string_bytes: 1024
    max_nodes: 256
    max_record_bytes: 16384
  rate_limit:
    enabled: false
    rate: 100
    burst: 200
    summary_interval_ms: 10000
    max_sites: 1024
  names:
    audit:
      enabled: true
      level: info
      rate_limit: false
      output:
        type: file
        filename: logs/audit.log
        max_bytes: 10485760
        interval: day
        max_files: 7

```

#### 2. runtime.ws：只声明统一预载文件，不声明 logging

##### 标题

2. runtime.ws：只声明统一预载文件，不声明 logging

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- settings.yaml 与本运行配置位于同一目录。
-- 日志组件会自动创建输出文件缺失的父目录。
return {
    source_root = "modules",
    conf_files = {"settings.yaml"},
    modules = {app = {entry_script = "app/main.ws"}},
    start = {{name = "app"}},
}
-- 直接启动；框架自动检查/准备业务代码缓存：ws runtime.ws
-- 也可省略 conf_files，改用 CLI 指定：ws --conf settings.yaml runtime.ws
-- 运行日志配置的完整示例：examples/log_controls/runtime.ws

```

#### INI 等价写法：文件和 console 同时输出

##### 标题

INI 等价写法：文件和 console 同时输出

##### 适用语言/范围

ini

##### 错误码/代码

```ini
[log]
enabled=true
console.enabled=true
console.stream=stderr
level=info
output.type=file
output.filename=logs/service/service.log
output.interval=day
output.max_bytes=104857600
output.max_files=100
output.max_age_days=14

```

#### 业务运行时调整：只改 overlay，不写回配置文件

##### 标题

业务运行时调整：只改 overlay，不写回配置文件

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require("ws.log")
return {init=function()
    log.set_level("debug") -- 当前进程的运行时覆盖
    log.configure({names={audit={level="warn"}}})
    log.reset() -- 清除全部运行时覆盖，恢复最近成功应用的 [log] 基线
end}

```

#### 受信任管理任务中显式接受并应用新基线

##### 标题

受信任管理任务中显式接受并应用新基线

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 仅限真实管理 module（ws.admin 授权）；放在 init/消息处理任务中。
local conf = require("ws.conf")
local admin = require("ws.admin")
return {init=function()
    local file <close> = assert(conf.open("settings.yaml"))
    -- open 已把当前文件代接受到全局缓存；已有 File 可先 file:reload(true)。
    local applied = admin.log({op="reload"}) -- 只重读已接受的 [log]，不读磁盘
    assert(applied.ok)
    local state = admin.log({op="config_status"}).result
    print(state.section, state.configured, state.global_snapshot_version)
end}

```

### 源码溯源

- `src/log/section_config.c`；SHA-256 `e263689fdf98ec7e55dce79a55f35cf78e51d16a38d8ce4329bbe5fb8db8b743`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


