# 结构化日志与动态控制：配置与查询

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `log.get_config` — 查询有效配置和运行时覆盖快照。（implemented）
- `log.status` — 检查累计写入/过滤/洪泛指标及有界资源占用。（implemented）
- `log.configure` — 完整验证并原子提交一组运行时配置。（implemented）
- `log.reset` — 清除全部运行时覆盖，恢复[log] 配置段基线和默认值。（implemented）

---

## log.get_config

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-get-config`。

### 名称

log.get_config

### 完整签名

log.get_config() -> config

### 分类

配置与查询

### 用途

查询有效配置和运行时覆盖快照。

### 行为与约束

- 返回所有有效总字段、limits、rate_limit、按名规则与输出配置；文件名是规范化绝对路径。runtime_overrides 单独给出临时覆盖，使文件重载与线上手动调整关系可检查。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 参数



### 返回值

#### config

##### 名称

config

##### 类型

table

##### 行为与约束

完整有效配置，各业务字段同 configure；独立快照。

#### config.config_version

##### 名称

config.config_version

##### 类型

integer

##### 行为与约束

从1开始的已提交世代，成功配置变更后增加，最高饱和到 Lua 最大整数。

#### config.runtime_overrides

##### 名称

config.runtime_overrides

##### 类型

table

##### 行为与约束

仅显式运行时覆盖的稀疏 patch，结构同 configure；不是[log] 配置段基线，也不会自动写盘。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

加载/准备阶段禁止使用；在 init、dispatch 或运行中的协程调用。

#### Lua 内存错误

##### 错误码/代码

Lua 内存错误

##### 行为与约束

构造结果表失败，抛内存错误；不更改配置。

### 限制与注意

- 进程范围，跨 module VM 共用并在 VM 重启后保留；不 yield。加载/准备阶段禁止调用，业务放在 init 或消息处理器内。配置和查询返回表为当前 VM 的独立副本，不保留业务 table 引用。
- 不消耗 token、不检查输出文件、不 yield；可传给 configure 重放有效值，查询元数据会被忽略。

### 具体示例

#### Lua兼容片段：在启动任务中使用

##### 标题

Lua兼容片段：在启动任务中使用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    local config=log.get_config()
    print(config.config_version,config.level,config.rate_limit.enabled)
    assert(log.configure(config))
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.status

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-status`。

### 名称

log.status

### 完整签名

log.status() -> state

### 分类

配置与查询

### 用途

检查累计写入/过滤/洪泛指标及有界资源占用。

### 行为与约束

- 所有字段从同一锁内快照取得。累计计数不会因配置重载、reset或限流桶重建而清零；达到表示上限时饱和。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 参数



### 返回值

#### state

##### 名称

state

##### 类型

table

##### 行为与约束

进程累计统计和当前资源数量的独立快照。

#### state.config_version

##### 名称

state.config_version

##### 类型

integer

##### 行为与约束

当前已提交配置世代。 计数向 Lua 暴露时饱和到其最大整数。

#### state.emitted

##### 名称

state.emitted

##### 类型

integer

##### 行为与约束

全部启用目标成功接收的逻辑业务日志记录数；双写成功只加1，部分成功不计入。

#### state.filtered

##### 名称

state.filtered

##### 类型

integer

##### 行为与约束

被总/按名开关、等级或临时mute过滤的业务记录数。 计数向 Lua 暴露时饱和到其最大整数。

#### state.suppressed

##### 名称

state.suppressed

##### 类型

integer

##### 行为与约束

位置token耗尽而拒绝的业务记录累计数。 计数向 Lua 暴露时饱和到其最大整数。

#### state.summaries

##### 名称

state.summaries

##### 类型

integer

##### 行为与约束

全部当前启用目标成功接收的逻辑汇总批次数，不按目标份数计数。

#### state.io_errors

##### 名称

state.io_errors

##### 类型

integer

##### 行为与约束

业务写入或摘要输出的累计I/O失败次数。 计数向 Lua 暴露时饱和到其最大整数。

#### state.overflow_count

##### 名称

state.overflow_count

##### 类型

integer

##### 行为与约束

overflow共享桶拒绝的记录累计数；是suppressed子集。 计数向 Lua 暴露时饱和到其最大整数。

#### state.sites

##### 名称

state.sites

##### 类型

integer

##### 行为与约束

当前位置数量，含等待写出旧摘要的退休位置。 计数向 Lua 暴露时饱和到其最大整数。

#### state.max_sites

##### 名称

state.max_sites

##### 类型

integer

##### 行为与约束

当前配置的位置桶硬上限。 计数向 Lua 暴露时饱和到其最大整数。

#### state.mutes

##### 名称

state.mutes

##### 类型

integer

##### 行为与约束

当前尚未过期的临时mute数量。 计数向 Lua 暴露时饱和到其最大整数。

#### state.runtime_overrides

##### 名称

state.runtime_overrides

##### 类型

boolean

##### 行为与约束

是否存在至少一项运行时覆盖。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

加载/准备阶段禁止使用；在 init、dispatch 或运行中的协程调用。

#### Lua 内存错误

##### 错误码/代码

Lua 内存错误

##### 行为与约束

分配结果失败，抛错误；累计状态保持有效。

### 限制与注意

- 进程范围，跨 module VM 共用并在 VM 重启后保留；不 yield。加载/准备阶段禁止调用，业务放在 init 或消息处理器内。配置和查询返回表为当前 VM 的独立副本，不保留业务 table 引用。
- 不 yield、不会渲染日志或写文件；查询时移除已过期的mute。

### 具体示例

#### Lua兼容片段：在启动任务中使用

##### 标题

Lua兼容片段：在启动任务中使用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    local s=log.status()
    print(s.emitted,s.filtered,s.suppressed,s.overflow_count,s.io_errors)
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.configure

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-configure`。

### 名称

log.configure

### 完整签名

log.configure(config) -> true

### 分类

配置与查询

### 用途

完整验证并原子提交一组运行时配置。

### 行为与约束

- 启动配置文件格式及全部字段见本页首项“[log] 配置：启动加载、完整字段与重载”。同一字段结构也可用于本接口，但本接口提交的是进程运行时覆盖，不会读取或更新全局配置缓存。
- 配置依次叠加内置默认、最近成功的[log] 配置段基线、运行时覆盖。configure 和旧 setter 写运行时覆盖；管理显式 reload 从全局缓存重新读取 [log] 并只替换基线；reset 清全部运行时覆盖。更改不写回文件。
- 配置字段和输出文件全部验证、文件预打开完成后才切换；任一错误保留旧有效配置、基线与覆盖。失败期间新建目录及空文件不承诺回滚。每条日志以短期引用持有同一世代的格式、限制和输出，渲染期间重载不会混用目标。
- 位置键为 日志名 + 受控加载器相对源码路径 + 行号 + 等级，跨 module 实例共用额度。单位置 token 耗尽返回 false。配置限流字段改变会先尝试刷旧摘要，再重建位置桶；尚未成功输出的摘要以退休位置保留至写出，总计数继续累积。
- 摘要用固定 ws.log suppressed=... name=... source=... level=... window_ms=... overflow_count=... 格式，绕过等级/mute/限流但尊重显式 enabled=false。摘要 I/O 失败保留待汇总计数并推迟重试，io_errors 累加；统计饱和，不回绕。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 参数

#### config

##### 名称

config

##### 类型

table

##### 必填

true

##### 行为与约束

局部运行时 patch。缺项保留原运行时覆盖；空表不更改有效值但可产生新世代。未知字段拒绝（查询元数据除外）。

#### config.enabled

##### 名称

config.enabled

##### 类型

boolean

##### 必填

false

##### 行为与约束

总开关；false 时关闭全部日志输出，但仍验证并保存配置以便后续恢复。

##### 默认值

true

#### config.level

##### 名称

config.level

##### 类型

string

##### 必填

false

##### 行为与约束

总最低等级 debug/info/warn/error。

##### 默认值

info

#### config.format

##### 名称

config.format

##### 类型

string

##### 必填

false

##### 行为与约束

模板，规则与 log.set_format 相同，最多8192字节。

##### 默认值

内置上下文模板

#### config.limits

##### 名称

config.limits

##### 类型

table

##### 必填

false

##### 行为与约束

部分渲染限制；每项类型、范围和默认值同 log.set_limits。

##### 默认值

max_depth=3,max_table_items=64,max_string_bytes=1024,max_nodes=256,max_record_bytes=16384

#### config.output

##### 名称

config.output

##### 类型

table

##### 必填

false

##### 行为与约束

全局回退输出；完整单个输出规则，字段同 log.set_output；传入后替换该输出规则。

##### 默认值

{type="console",stream="stderr"}

#### config.names

##### 名称

config.names

##### 类型

table<string,table>

##### 必填

false

##### 行为与约束

按完整日志名映射规则，逐名字/字段合并；有效配置最多1024个名字。

##### 默认值

{}

#### config.names.<name>.enabled

##### 名称

config.names.<name>.enabled

##### 类型

boolean

##### 必填

false

##### 行为与约束

该名字开关，仍受总开关约束。

##### 默认值

继承：允许

#### config.names.<name>.level

##### 名称

config.names.<name>.level

##### 类型

string

##### 必填

false

##### 行为与约束

该名字附加最低等级 debug/info/warn/error，仍受总等级约束。

##### 默认值

仅总等级

#### config.names.<name>.output

##### 名称

config.names.<name>.output

##### 类型

table | false

##### 必填

false

##### 行为与约束

完整专用输出规则同 set_output；false 表示显式使用总回退输出（可以覆盖[log] 配置段基线的专用路由）。

##### 默认值

继承[log] 配置段基线，否则总回退输出

#### config.names.<name>.rate_limit

##### 名称

config.names.<name>.rate_limit

##### 类型

boolean

##### 必填

false

##### 行为与约束

false 豁免该名字的位置限流；true 接受总限流设置，不能在总限流关闭时单独启用。

##### 默认值

true

#### config.rate_limit

##### 名称

config.rate_limit

##### 类型

table

##### 必填

false

##### 行为与约束

位置 token bucket 部分配置。单位：rate条/秒，burst条。

##### 默认值

以下字段默认值

#### config.rate_limit.enabled

##### 名称

config.rate_limit.enabled

##### 类型

boolean

##### 必填

false

##### 行为与约束

是否启用位置限流，覆盖 debug/info/warn/error 所有级别。

##### 默认值

false

#### config.rate_limit.rate

##### 名称

config.rate_limit.rate

##### 类型

integer

##### 必填

false

##### 行为与约束

每个位置补充 token 速度，1..1000000 条/秒，按单调时钟连续补充。

##### 默认值

100

#### config.rate_limit.burst

##### 名称

config.rate_limit.burst

##### 类型

integer

##### 必填

false

##### 行为与约束

每个位置 token 容量和初始额度，1..1000000 条。

##### 默认值

200

#### config.rate_limit.summary_interval_ms

##### 名称

config.rate_limit.summary_interval_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

从第一次抑制起至摘要的间隔，100..3600000 毫秒；运行时轮询时输出。

##### 默认值

10000

#### config.rate_limit.max_sites

##### 名称

config.rate_limit.max_sites

##### 类型

integer

##### 必填

false

##### 行为与约束

独立位置桶数量上限，1..4096；满额、路径过长或分配失败时进入按等级共享的4个overflow桶，不按新位置无限放行。调低上限时，未写出的旧摘要保留在退休位置并计入sites，暂时可能超过新max_sites（仍不超过4096）；在腾出额度前不新增独立桶。

##### 默认值

1024

#### config.config_version / config.runtime_overrides

##### 名称

config.config_version / config.runtime_overrides

##### 类型

integer / table

##### 必填

false

##### 行为与约束

仅 get_config 返回的查询元数据，configure 忽略，便于直接重放有效快照。

##### 默认值

不传

#### config.console

##### 名称

config.console

##### 类型

table

##### 必填

false

##### 默认值

{enabled=false,stream="stderr"}

##### 行为与约束

进程范围的独立附加终端输出，适用于所有通过统一筛选的日志名。与 output 及具名 output 路由并行；按下面字段部分更新，不替换文件配置。

#### config.console.enabled

##### 名称

config.console.enabled

##### 类型

boolean

##### 必填

false

##### 默认值

false

##### 行为与约束

是否追加终端副本。output.type=file 时设 true 可同时写文件和终端；false 只关闭此附加副本，不关闭原有 output.type=console 主路由。

#### config.console.stream

##### 名称

config.console.stream

##### 类型

string

##### 必填

false

##### 默认值

stderr

##### 行为与约束

附加终端目标：stderr 或 stdout。启用且与当前主路由是同一个 stdout/stderr 时，只写一次；两个不同终端流可分别接收一份。

### 返回值

#### ok

##### 名称

ok

##### 类型

true

##### 行为与约束

候选配置已成为新世代，调用同步完成。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

加载/准备阶段禁止使用；在 init、dispatch 或运行中的协程调用。

#### LOG_ARGUMENT

##### 错误码/代码

LOG_ARGUMENT

##### 行为与约束

参数类型、未知字段或取值越界，抛 Lua 错误；配置变更失败时保留旧配置。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

原生配置、规则、世代分配失败/超过规则上限，或 Lua 分配失败；抛错误。

#### LOG_FORMAT

##### 错误码/代码

LOG_FORMAT

##### 行为与约束

模板无效；抛错误并保留旧配置。

#### LOG_IO

##### 错误码/代码

LOG_IO

##### 行为与约束

任何文件预打开/路径检查失败；抛错误，旧配置继续可用。

### 限制与注意

- 进程范围，跨 module VM 共用并在 VM 重启后保留；不 yield。加载/准备阶段禁止调用，业务放在 init 或消息处理器内。配置和查询返回表为当前 VM 的独立副本，不保留业务 table 引用。
- 不自动落盘；多个 module 的配置调用按提交顺序作用于同一进程。临时 mutes 在单独规则集维护，不受 configure、reset、显式基线重载影响。
- 每条记录仍受原有有界 renderer 保护。显式开关/等级/mute 过滤计入 filtered；位置 token 拒绝才计入 suppressed，避免把主动禁用误判为洪泛。
- 文件输出缺失的父目录会自动递归创建，相对输出路径相对 ws 的当前工作目录，而非日志配置文件目录。数量清理在轮转时执行；启用 max_age_days 后也在实际写入触发的年龄检查中清理。
- output/具名 output 是主路由，console 是独立附加终端目标。保持兼容：仅设置 output.type=file 默认仍只写文件；需要双写时显式设置 console.enabled=true。仅关闭 console.enabled 不会关闭 type=console 的主路由；想只写文件应使用 type=file 且 console.enabled=false。
- 开关、等级、mute 和位置限流只判定一次；字段和 global 占位符只渲染一次，渲染预算不会因双写翻倍。所有已启用且不同的目标各尝试一次，同一 stdout/stderr 自动去重；普通日志不自动重试。
- 所有目标成功才返回 true，emitted 按逻辑日志记录加1，不按目标数加2。任一目标失败返回 nil,error，io_errors 按本次失败操作加1；另一个目标仍会尝试且可能已经写入，不能把错误当成两个目标都没写入，也不应无条件重试。
- 洪泛摘要同样发送到主路由与附加 console；只对尚未成功送达的目标重试，已完成目标不重复发送同一批计数，后来新增抑制量按增量发送。summaries 统计全部当前目标已完成的逻辑汇总批次。失败目标可能已写入部分字节，不能回滚这些字节；关闭附加 console 后不继续向已关闭目标重试。

### 具体示例

#### 文件与终端独立开启

##### 标题

文件与终端独立开启

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log=require("ws.log")
return {init=function()
 log.configure({
  output={type="file",filename="logs/service/service.log",interval="day",max_bytes=104857600,max_files=100,max_age_days=14},
  console={enabled=true,stream="stderr"},
 })
 assert(log.info("", "message", "file and console"))
 log.configure({console={enabled=false}}) -- 后续只写文件，文件配置保持
end}
```

#### Lua兼容片段：在启动任务中使用

##### 标题

Lua兼容片段：在启动任务中使用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    assert(log.configure {
        enabled=true, level="info",
        rate_limit={enabled=true,rate=100,burst=200,summary_interval_ms=1000,max_sites=512},
        names={audit={rate_limit=false}, noisy={level="warn"}},
    })
    for i=1,500 do log.info("request","i",i) end
    assert(log.flush())
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


---

## log.reset

实现状态：**implemented**；契约来源：`docs/api/data/log.json`，条目 `log-reset`。

### 名称

log.reset

### 完整签名

log.reset() -> true

### 分类

配置与查询

### 用途

清除全部运行时覆盖，恢复[log] 配置段基线和默认值。

### 行为与约束

- 原子重建有效配置，保持最近成功的[log] 配置段基线；缺少 [log] 段时恢复内置默认。只重置配置覆盖，不清累计指标或临时mute，也不修改文件。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/log/log_controls.inc

### 参数



### 返回值

#### ok

##### 名称

ok

##### 类型

true

##### 行为与约束

覆盖已全部清除并成为新世代。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

加载/准备阶段禁止使用；在 init、dispatch 或运行中的协程调用。

#### LOG_ARGUMENT

##### 错误码/代码

LOG_ARGUMENT

##### 行为与约束

参数类型、未知字段或取值越界，抛 Lua 错误；配置变更失败时保留旧配置。

#### OUT_OF_MEMORY

##### 错误码/代码

OUT_OF_MEMORY

##### 行为与约束

原生配置、规则、世代分配失败/超过规则上限，或 Lua 分配失败；抛错误。

#### LOG_IO

##### 错误码/代码

LOG_IO

##### 行为与约束

恢复基线时打开文件失败；保留原有效配置和覆盖。

### 限制与注意

- 进程范围，跨 module VM 共用并在 VM 重启后保留；不 yield。加载/准备阶段禁止调用，业务放在 init 或消息处理器内。配置和查询返回表为当前 VM 的独立副本，不保留业务 table 引用。
- 重建输出失败保留原配置；会先尝试汇总已抑制记录。限流设置变化会重建位置桶并保留尚未输出的摘要；未变化则保留token状态。

### 具体示例

#### Lua兼容片段：在启动任务中使用

##### 标题

Lua兼容片段：在启动任务中使用

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local log = require "ws.log"
return {init=function()
    log.set_level("error")
    assert(log.reset())
    print(log.get_config().level) -- [log] 配置段基线值，未配置时 info
end}
```

### 源码溯源

- `src/log/log_controls.inc`；SHA-256 `3c1fe603e8b238dd28d1209e400b53344bdded190a5a2bba4bf741f2bdf29c51`；[实现归属](http://127.0.0.1:8770/p/ws/?node=log)。


