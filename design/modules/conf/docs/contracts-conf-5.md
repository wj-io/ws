# 配置解析与全局分段缓存：更新监控与生命周期

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ConfigFile:status` — 查询文件对象与自动重载状态的独立快照。（implemented）
- `ConfigFile:unwatch` — 请求停止当前文件监控，保留本地及 shared 数据。（implemented）
- `ConfigFile:watch` — 启动一个框架任务，定时检查并重新发布变化文件。（implemented）
- `ConfigFile:close` — 释放本地句柄与监控，保留shared和全局section最后接受状态。（implemented）

---

## ConfigFile:status

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-file-status`。

### 名称

ConfigFile:status

### 完整签名

file:status() -> table

### 分类

更新监控与生命周期

### 用途

查询文件对象与自动重载状态的独立快照。

### 行为与约束

- 读取本 VM 维护的状态，不访问磁盘、不请求其他 module，也不复制配置值。可用于管理接口显示最近成功版本与最近错误。
- source_version/global_version记录File最后成功全局接受的位置，不通过查询自动跟随其它File写入；version仍单指原shared发布版本，reload第二返回值也保持旧shared版本语义。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数



### 返回值

#### path

##### 名称

path

##### 类型

string

##### 行为与约束

打开时使用的配置源路径，按 runtime.lua 目录解析。

#### dataset

##### 名称

dataset

##### 类型

string | nil

##### 行为与约束

成功绑定的数据集名称；尚未发布为 nil。

#### version

##### 名称

version

##### 类型

integer | nil

##### 行为与约束

该对象最后成功发布的 DataVersion；不随其他 WriterHandle 的写入自动刷新。

#### watching

##### 名称

watching

##### 类型

boolean

##### 行为与约束

当前是否登记活动监控循环。

#### interval_ms

##### 名称

interval_ms

##### 类型

integer

##### 行为与约束

最近采用的监控间隔，单位毫秒，尚未 watch 时默认 1000；unwatch/close 后保留该值。

#### last_error

##### 名称

last_error

##### 类型

string | nil

##### 行为与约束

最近 publish/reload/watch 或监控重载失败。成功的 publish/reload/watch 会清除（包括未变更的 reload）；get/status/unwatch/close 不清除。on_error 回调自身的错误只记录日志。

#### reloads

##### 名称

reloads

##### 类型

integer

##### 行为与约束

成功提交的重载次数，不包含首次 open/load 和未变更轮询。

#### closed

##### 名称

closed

##### 类型

boolean

##### 行为与约束

对象是否已经关闭。

#### source_version

##### 名称

source_version

##### 类型

integer|nil

##### 行为与约束

本句柄最后成功接受的规范来源世代；同源其它handle接受后此值不自动刷新，旧handle reload会CONF_SOURCE_STALE。无registry时nil。

#### global_version

##### 名称

global_version

##### 类型

integer|nil

##### 行为与约束

本句柄最后成功接受时的Runtime全局提交序号；不是当前所有来源实时版本，也不是shared DataVersion。无registry时nil。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

源码加载/prepare、VM 关闭或运行器正在退出时，生命周期 guard 禁止配置访问；require 本身可放在文件顶部。请在 init、dispatch 或其他运行任务中使用。close 作为本地清理不执行该检查。

#### CONF_ARGUMENT

##### 错误码/代码

CONF_ARGUMENT

##### 行为与约束

参数、选项、类型名或对象身份无效时抛 Lua 错误。其他已识别的加载/解析/发布失败采用 nil,error 返回。

### 限制与注意

- 返回 table 由调用者独立持有，修改不影响监控；不 yield。

### 具体示例

#### Lua兼容片段：读取监控状态

##### 标题

Lua兼容片段：读取监控状态

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- cfg 是当前 VM 保存的 ConfigFile
local status = cfg:status()
print(status.path, status.version, status.watching, status.last_error)
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## ConfigFile:unwatch

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-file-unwatch`。

### 名称

ConfigFile:unwatch

### 完整签名

file:unwatch() -> boolean | nil, error

### 分类

更新监控与生命周期

### 用途

请求停止当前文件监控，保留本地及 shared 数据。

### 行为与约束

- 使当前监控循环失效，不再进行后续重载。已经进入 sleep 的任务会在下个最多 100ms 的检查片段后退出，active task 额度在任务实际结束后返还。
- 这是监控控制，不关闭配置对象，也不删除已发布数据；之后可手动 reload 或重新 watch。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数



### 返回值

#### stopped

##### 名称

stopped

##### 类型

boolean

##### 行为与约束

原先有活动监控时为 true，否则 false。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

CONF_BUSY 时的诊断。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

源码加载/prepare、VM 关闭或运行器正在退出时，生命周期 guard 禁止配置访问；require 本身可放在文件顶部。请在 init、dispatch 或其他运行任务中使用。close 作为本地清理不执行该检查。

#### CONF_ARGUMENT

##### 错误码/代码

CONF_ARGUMENT

##### 行为与约束

参数、选项、类型名或对象身份无效时抛 Lua 错误。其他已识别的加载/解析/发布失败采用 nil,error 返回。

#### CONF_BUSY

##### 错误码/代码

CONF_BUSY

##### 行为与约束

对象正在变更时返回 nil,error；关闭对象调用 unwatch 返回 false。

### 限制与注意

- 不 yield，不提供任务强制抢占或取消正在执行的业务外部效果。

### 具体示例

#### Lua兼容片段：暂停自动更新

##### 标题

Lua兼容片段：暂停自动更新

##### 适用语言/范围

lua

##### 错误码/代码

```lua
-- 管理 dispatch 中，cfg 已保存
local was_watching = cfg:unwatch()
local changed, version_or_error = cfg:reload() -- 仍可手动操作
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## ConfigFile:watch

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-file-watch`。

### 名称

ConfigFile:watch

### 完整签名

file:watch([options]) -> task_id | nil, error

### 分类

更新监控与生命周期

### 用途

启动一个框架任务，定时检查并重新发布变化文件。

### 行为与约束

- 业务File已成功接受到全局缓存后即可watch，不要求显式shared.publish。每File最多一个当前循环，重复watch返回原任务；module.spawn_child/sleep每轮调用reload，不创建OS watcher线程。无registry内部/standalone旧工厂仍要求先有shared writer。
- 加载失败会保留旧 shared 数据并继续下一轮。last_error 记录当前失败；错误发生变化时使用日志名 config 输出警告，并在提供 on_error 时调用它。回调抛错会额外记录 CONF_CALLBACK 诊断，不终止下一轮。
- 监控任务属于当前 module VM。停止/重启该 VM 会结束旧监控；新 VM 需要重新 open/publish/watch。活动监控包含定时等待，会使运行器保持有工作可等待，直到 unwatch、close、module 排空停止或进程退出；显式设置全局 --max-steps 时也受该调度预算约束。
- 对于 conf.load 返回的句柄，每次成功重载还会同步更新最初绑定的所有对象；失败时对象与 shared 均保留上一份成功值。
- 成功reload同时提交全局缓存；错误时保留原File、绑定对象、全局段和shared。若同源被其它句柄接受，则原watch的reload可能持续CONF_SOURCE_STALE，应主动换用新句柄，不能用轮询覆盖新一代。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数

#### options

##### 名称

options

##### 类型

table | nil

##### 必填

false

##### 行为与约束

监控选项；不改变 open 时的解析规则。

##### 默认值

{}

#### options.interval_ms

##### 名称

options.interval_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

轮询间隔，单位毫秒，范围 10..3600000；不是从文件写入到发布的严格延迟保证。

##### 默认值

1000

#### options.on_error

##### 名称

options.on_error

##### 类型

function(error, file)

##### 必填

false

##### 行为与约束

错误通知回调，参数为诊断及当前文件对象；返回值忽略，回调失败不会提交配置或停止后续轮询。

##### 默认值

使用 ws.log 的 config 警告

### 返回值

#### task_id

##### 名称

task_id

##### 类型

integer | nil

##### 行为与约束

框架监控任务身份；仅用于诊断，不是 module 地址。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

任务创建或监控配置失败。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

源码加载/prepare、VM 关闭或运行器正在退出时，生命周期 guard 禁止配置访问；require 本身可放在文件顶部。请在 init、dispatch 或其他运行任务中使用。close 作为本地清理不执行该检查。

#### CONF_ARGUMENT

##### 错误码/代码

CONF_ARGUMENT

##### 行为与约束

参数、选项、类型名或对象身份无效时抛 Lua 错误。其他已识别的加载/解析/发布失败采用 nil,error 返回。

#### CONF_CLOSED

##### 错误码/代码

CONF_CLOSED

##### 行为与约束

文件句柄已经关闭，不能继续读取、发布或重载。

#### CONF_NOT_PUBLISHED

##### 错误码/代码

CONF_NOT_PUBLISHED

##### 行为与约束

仅无registry内部/standalone兼容File既未全局接受、又没有shared writer时拒绝watch；Runtime业务File接受成功即可监控。

#### CONF_BUSY

##### 错误码/代码

CONF_BUSY

##### 行为与约束

另一项变更正在处理。

#### 任务创建错误

##### 错误码/代码

任务创建错误

##### 行为与约束

module.spawn_child 的 BACKPRESSURE 或创建失败；监控占用一个 active task 额度。

### 限制与注意

- watch 调用本身不等待首轮间隔；异步循环会 yield。on_error 运行在监控任务内，不能把其结果当成发布事务。
- 文件变化检测按当前字节与最后成功字节比较；不是仅比较 mtime，因此可发现时间戳相同的内容变化。
- 重复 watch 不更改已运行任务的 interval_ms 或 on_error；需要先 unwatch 再 watch 才应用新的监控选项。
- on_error 是普通监控任务内的 Lua 回调，可按任务规则 yield；它不属于提交校验阶段。validate 回调则不允许 yield。
- 等待按最多 100ms 的片段检查关闭、监控世代及 module 的 QUIESCING 状态，实际文件轮询仍只在完整 interval_ms 到期时执行。退出检查不保证受负载影响时的严格墙钟期限。

### 具体示例

#### Lua兼容片段：发布后持续监控

##### 标题

Lua兼容片段：发布后持续监控

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local conf = require "ws.conf"
return {init=function()
    local cfg, err = conf.open("app.conf", {types={["server.port"]="integer"}})
    assert(cfg, err)
    local version, publish_err = cfg:publish("app_config")
    assert(version, publish_err)
    local task_id, watch_err = cfg:watch({interval_ms=500})
    assert(task_id, watch_err)
    -- 保留 cfg 供管理 dispatch 调用 cfg:reload()/cfg:unwatch()/cfg:status()。
end}
```

#### WS：直接监控全局配置，不绑定shared

##### 标题

WS：直接监控全局配置，不绑定shared

##### 适用语言/范围

ws

##### 错误码/代码

```ws
local conf=require("ws.conf")
local type T=require("ws.types")
return {init=function()
 local file,err=conf.open("app.ini")
 if file is T.WsConfigFile then
   assert(file:watch({interval_ms=1000}))
 else error(err) end
end}
```

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


---

## ConfigFile:close

实现状态：**implemented**；契约来源：`docs/api/data/conf.json`，条目 `conf-file-close`。

### 名称

ConfigFile:close

### 完整签名

file:close() -> boolean | nil, error

### 分类

更新监控与生命周期

### 用途

释放本地句柄与监控，保留shared和全局section最后接受状态。

### 行为与约束

- 关闭本地句柄、使监控失效并释放本地数据/发布句柄；Runtime全局section缓存和shared最后版本各自由原生registry持有。GC、发布module停止/重启同样不会自动撤销已接受段。
- 支持 Lua 5.5 的 <close> 局部变量；关闭为本地清理，不要求再次执行文件 I/O。重复 close 可以安全调用。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

lualib/ws/conf.lua

### 参数



### 返回值

#### closed_now

##### 名称

closed_now

##### 类型

boolean

##### 行为与约束

首次从未关闭状态关闭时 true，重复关闭 false。

#### error

##### 名称

error

##### 类型

string | nil

##### 行为与约束

CONF_BUSY 时的诊断。

### 失败方式

#### CONF_ARGUMENT

##### 错误码/代码

CONF_ARGUMENT

##### 行为与约束

参数、选项、类型名或对象身份无效时抛 Lua 错误。其他已识别的加载/解析/发布失败采用 nil,error 返回。

#### CONF_BUSY

##### 错误码/代码

CONF_BUSY

##### 行为与约束

对象正在变更时返回 nil,error，不关闭本地状态。

### 限制与注意

- 关闭后 get/values/publish/reload/watch 不再可用。睡眠中的旧监控任务会在下个分段唤醒检查时退出；VM 关闭也会回收其任务。
- close 与 shared 数据集删除不同，不收回已经交给其他 VM 的原生快照。
- conf.load 绑定的业务对象保留当前内容；close 不清空或恢复默认值，也不继续更新这些对象。

### 具体示例

#### Lua兼容片段：作用域关闭本地配置

##### 标题

Lua兼容片段：作用域关闭本地配置

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local conf = require "ws.conf"
return {init=function()
    local cfg <close> = assert(conf.open("app.conf"))
    assert(cfg:publish("app_config"))
end} -- cfg 关闭，shared 的最后版本继续可读。
```

### aliases

- ConfigFile (__close)

### 源码溯源

- `lualib/ws/conf.lua`；SHA-256 `bf8d1f52c2a557f6d75d58a170f31179e219c77b1b6176a57d3b52010b9c4755`；[实现归属](http://127.0.0.1:8770/p/ws/?node=conf)。


