# 具名实例、MQ 与生命周期：实例生命周期

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `module.spawn` — 为多例定义创建一个独立 VM 的具名实例。（implemented）
- `module.stop` — 请求精确实例停止，执行可选关闭回调，并取消其自动重启意图。（implemented）
- `module.start` — 启动已登记的单例或多例定义，多例可指定全局唯一实例名。（implemented）
- `module.restart` — 接纳精确实例的后台源码重启，保留名称、编号和原启动参数。（implemented）
- `Module shutdown callback` — 在旧实例中执行有界退出清理，旧VM完全关闭后才启动替代实例。（implemented）
- `module.fail` — 标记当前实例发生致命业务故障，交由监督流程关闭/重建。（implemented）

---

## module.spawn

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-spawn`。

### 名称

module.spawn

### 完整签名

module.spawn(definition_name [, options]) → instance_name

### 分类

实例生命周期

### 用途

为多例定义创建一个独立 VM 的具名实例。

### 行为与约束

- 定义必须配置为 multiple。编号可由 options.id 指定，或由定义内递增游标自动分配；已存在或保留的编号不会被悄悄替换。
- options.args 以数据编码复制到新 VM，作为 init(args) 的一个参数；省略或为 nil 时使用定义的 startup_args。
- ByteBuf参数/返回值通过进程内不可变sidecar pin跨VM零负载复制；目标获得只读包装，来源后续修改COW。发送者close或VM重启不撤销已接纳快照，目标可独立close；普通表仍复制，其他userdata（含socket）拒绝。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### definition_name

##### 名称

definition_name

##### 类型

string

##### 必填

true

##### 行为与约束

已配置的 multiple 定义名，例如 room。

#### options

##### 名称

options

##### 类型

table | nil

##### 必填

false

##### 行为与约束

实例启动选项；省略时自动编号并使用定义默认启动参数。

##### 默认值

nil

#### options.id

##### 名称

options.id

##### 类型

integer | nil

##### 必填

false

##### 行为与约束

指定正整数编号，最大 2^63-1；不能为 0/负数。省略时自动分配。

##### 默认值

自动分配

#### options.args

##### 名称

options.args

##### 类型

CodecValue | nil

##### 必填

false

##### 行为与约束

init 接收的一个启动参数；必须满足跨 VM 数据格式。nil 与省略均使用默认 startup_args。

##### 默认值

定义 startup_args；其默认值为 {}

### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

新实例完整名称，例如 room#17；有 init 时返回后实例可仍为 STARTING。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在业务源码加载/准备期间调用 ws.module 的操作会抛出此错误。把操作放在 init、dispatch 或框架子任务中。

#### MODULE_STOPPING

##### 错误码/代码

MODULE_STOPPING

##### 行为与约束

当前调用方的 VM 正在关闭、已经 CLOSED/FAILED，或框架进程正在关闭。

#### NO_MODULE

##### 错误码/代码

NO_MODULE

##### 行为与约束

定义不存在。

#### SINGLETON_REQUIRES_START

##### 错误码/代码

SINGLETON_REQUIRES_START

##### 行为与约束

定义是 singleton，应使用 module.start。

#### INVALID_INSTANCE_NUMBER / Lua 参数错误

##### 错误码/代码

INVALID_INSTANCE_NUMBER / Lua 参数错误

##### 行为与约束

指定编号非正数、非整数或超出 Lua 整数范围。

#### INSTANCE_ID_CONFLICT

##### 错误码/代码

INSTANCE_ID_CONFLICT

##### 行为与约束

指定编号已被实例记录占用，包括已停止但保留的实例。

#### INSTANCE_ID_EXHAUSTED

##### 错误码/代码

INSTANCE_ID_EXHAUSTED

##### 行为与约束

自动编号空间耗尽。

#### INSTANCE_BUDGET_EXCEEDED

##### 错误码/代码

INSTANCE_BUDGET_EXCEEDED

##### 行为与约束

达到 max_instances 上限。

#### BAD_PAYLOAD

##### 错误码/代码

BAD_PAYLOAD

##### 行为与约束

options.args 不符合启动参数编码限制。

#### OUT_OF_MEMORY / INCARNATION_EXHAUSTED

##### 错误码/代码

OUT_OF_MEMORY / INCARNATION_EXHAUSTED

##### 行为与约束

创建 VM、任务或原生数据失败，或世代空间耗尽。

#### 源码加载/启动错误

##### 错误码/代码

源码加载/启动错误

##### 行为与约束

源码捕获、目录归属、编译或入口校验失败。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 自动游标跳过已保留编号，默认不回填旧空洞；当前没有 remove API。
- 返回完整字符串地址，不能以公开编号替代内部 Incarnation；框架自行拒绝迟到旧世代响应。
- 创建新实例会捕获当前磁盘源码；已有实例不会因此更新。
- max_payload与MQ预算包含编码元数据、sidecar描述符和ByteBuf可读逻辑长度；接纳拒绝/超时/取消/队列清理/解码OOM释放对应pin。零拷贝仍占原生pool和owner预算。

### 具体示例

#### Lua兼容片段：创建指定编号及自动编号的 room

##### 标题

Lua兼容片段：创建指定编号及自动编号的 room

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        local exact = module.spawn("room", {id = 17, args = {region = "east"}})
        local automatic = module.spawn("room", {args = {region = "west"}})
        print(exact, automatic)
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.stop

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-stop`。

### 名称

module.stop

### 完整签名

module.stop(instance_name) → true

### 分类

实例生命周期

### 用途

请求精确实例停止，执行可选关闭回调，并取消其自动重启意图。

### 行为与约束

- 立即停止该实例接纳新的业务请求并进入QUIESCING。未定义shutdown回调时保持原排空语义：立即关闭该世代网络/撤销共享发布资格，已有MQ与活动任务排空后销毁VM。有回调时先运行旧VM的shutdown("stop")；回调完成、报错或超时后取消剩余旧任务及队列并强制完成VM/资源清理。
- 清除desired/restart_pending，取消尚未提交的新源码准备，记录restart_error=RESTART_CANCELLED；后台编译不能强制中断，结果只丢弃。停止不会隐式清除最后发布的共享数据。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 必填

true

##### 行为与约束

需要停止的精确实例名，如 config 或 room#17；裸多例组名不会被负载选择。

### 返回值

#### accepted

##### 名称

accepted

##### 类型

true

##### 行为与约束

停止请求已登记；不表示 VM 已经关闭。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在业务源码加载/准备期间调用 ws.module 的操作会抛出此错误。把操作放在 init、dispatch 或框架子任务中。

#### MODULE_STOPPING

##### 错误码/代码

MODULE_STOPPING

##### 行为与约束

当前调用方的 VM 正在关闭、已经 CLOSED/FAILED，或框架进程正在关闭。

#### NO_INSTANCE

##### 错误码/代码

NO_INSTANCE

##### 行为与约束

没有对应精确实例记录。

#### INVALID_MODULE_NAME / Lua 参数错误

##### 错误码/代码

INVALID_MODULE_NAME / Lua 参数错误

##### 行为与约束

实例名称格式或类型错误。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 调用本身不等待排空，也不 yield；通过 status 观察 CLOSED。
- 活动任务可能仍在等待 RPC/sleep，非 yield 长循环会延迟停止；没有shutdown回调时继续保留该兼容排空行为；有回调时结束后取消剩余任务。
- 对已无 VM 的 FAILED/CLOSED 记录调用会保留名称并将状态置为 CLOSED；不会重新启动它。
- pull 模式已领取任务继续处理；未领取的定义级组工作不属于该实例，不因它停止而转成已领取或丢失。
- 取消未提交重启不会让候选稍后复活实例；后台编译线程可能仍在收尾，单Runtime准备槽要到其返回后才能复用。stop按自身关闭回调/排空语义结束旧VM，不把取消准备当作回滚已提交的新初始化。
- 重复stop不会重复回调；若stop取消正在执行的restart关闭阶段，沿用已开始的shutdown(reason)，不改写reason或再调用一次。

### 具体示例

#### Lua兼容片段：停止 room#17 并等待排空

##### 标题

Lua兼容片段：停止 room#17 并等待排空

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        assert(module.stop("room#17"))
        while module.status("room#17").state ~= "CLOSED" do
            module.sleep(1)
        end
        print("stopped")
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.start

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-start`。

### 名称

module.start

### 完整签名

module.start(definition_name [, instance_name]) → instance_name

### 分类

实例生命周期

### 用途

启动已登记的单例或多例定义，多例可指定全局唯一实例名。

### 行为与约束

- 只查当前Runtime已登记的Definition：启动配置modules的键或此前module.load成功登记的目录/系统定义；不按名称搜索磁盘、不隐式执行module.load。NO_MODULE表示定义未登记，模块源码修改仍按原捕获/重启规则。
- instance_mode在启动配置modules[定义名]中指定，缺省singleton；目录module由首次module.load(options.instance_mode)登记并固定，内置系统catalog固定模式优先。package.wd描述编译期归属和权限，不替代运行时定义登记。
- singleton省略名称或名称等于定义名时沿原去重规则返回；multiple每次创建新实例，省略instance_name生成定义名#N，指定时使用原样名称。实例名在整个Runtime全局唯一，包含其它定义和CLOSED/FAILED保留记录；冲突拒绝，不覆盖或改投。
- 返回名称表示接纳，不表示init完成；init参数沿该定义startup_args，不增加参数覆盖语义。number为该定义内自动分配的独立数字身份，不从自定义名称解析；spawn显式编号仍尊重这些已保留编号。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### definition_name

##### 名称

definition_name

##### 类型

string

##### 必填

true

##### 行为与约束

已登记的定义名；配置modules的键。无文件搜索。

#### instance_name

##### 名称

instance_name

##### 类型

string|nil

##### 必填

false

##### 默认值

单例定义名；多例自动生成定义名#N

##### 行为与约束

多例可选精确名称：普通名1..80字节，由ASCII字母/数字/_/-/.组成；也接受现有base#正整数形式（总长<128字节、编号<=INT64_MAX）。不要求以所属定义名为前缀。单例只允许原定义名。

### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

实际精确实例名；可能仍处于STARTING。自定义名称可用于call/send/status/list结果、stop/restart及管理接口。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在业务源码加载/准备期间调用 ws.module 的操作会抛出此错误。把操作放在 init、dispatch 或框架子任务中。

#### MODULE_STOPPING

##### 错误码/代码

MODULE_STOPPING

##### 行为与约束

当前调用方的 VM 正在关闭、已经 CLOSED/FAILED，或框架进程正在关闭。

#### NO_MODULE

##### 错误码/代码

NO_MODULE

##### 行为与约束

没有对应的 module 定义。

#### INSTANCE_RESERVED

##### 错误码/代码

INSTANCE_RESERVED

##### 行为与约束

同名记录已 CLOSED/FAILED，名称保留；需要 module.restart。

#### INSTANCE_BUDGET_EXCEEDED

##### 错误码/代码

INSTANCE_BUDGET_EXCEEDED

##### 行为与约束

达到进程 max_instances 上限。

#### OUT_OF_MEMORY / INCARNATION_EXHAUSTED

##### 错误码/代码

OUT_OF_MEMORY / INCARNATION_EXHAUSTED

##### 行为与约束

创建资源不足，或运行世代空间耗尽。

#### 源码加载/启动错误

##### 错误码/代码

源码加载/启动错误

##### 行为与约束

源码捕获、归属、编译或入口导出校验失败时透传错误字符串。

#### INVALID_INSTANCE_NAME / SINGLETON_NAME_FIXED

##### 错误码/代码

INVALID_INSTANCE_NAME / SINGLETON_NAME_FIXED

##### 行为与约束

非法实例名称，或试图为单例改名。

#### INSTANCE_NAME_CONFLICT

##### 错误码/代码

INSTANCE_NAME_CONFLICT

##### 行为与约束

自定义名已由任意定义的实例保留；不得覆盖或复活，关闭/失败实例用restart。

#### INSTANCE_ID_EXHAUSTED / INSTANCE_ID_CONFLICT

##### 错误码/代码

INSTANCE_ID_EXHAUSTED / INSTANCE_ID_CONFLICT

##### 行为与约束

定义的数字身份耗尽或冲突。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 本函数不 yield 等待 READY；可用 module.status 查询并在当前任务内 sleep 让启动任务运行。
- 对 QUIESCING 的现有单例调用 start 仍返回该记录，不撤销已请求的停止。
- 进入 VM 启动后失败可能保留 FAILED 名称记录；不会把失败当作未发生。
- 消息路由优先命中自定义精确实例名；没有该命中时，原定义名继续用于多例组路由。若自定义实例名等于某定义名，该名称指向精确实例，避免用同名方式访问原组路由；不存在的自定义名不回退到其它实例。
- start实际失败使用ws.module ERROR，operation=module.start、phase=start、安全target/code与调用方任务/世代；每调用方每秒最多一条，failures为饱和累计计数，保留原异常，不记录启动参数或原始异常。

### 具体示例

#### Lua兼容片段：启动并等待单例就绪

##### 标题

Lua兼容片段：启动并等待单例就绪

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    init = function()
        local name = module.start("config")
        while true do
            local info = module.status(name)
            if info.state == "READY" then break end
            assert(info.state ~= "FAILED" and info.state ~= "CLOSED", info.state)
            module.sleep(1)
        end
        print("ready:", name)
    end,
}
```

#### 多例自定义名称（Lua兼容；完整WS见examples/named_instances）

##### 标题

多例自定义名称（Lua兼容；完整WS见examples/named_instances）

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require("ws.module")
return {init=function()
 local east=module.start("worker","worker-east")
 local west=module.start("worker","worker-west")
 while module.status(east).state=="STARTING" do module.sleep(1) end
 print(module.call(east,"lua","who"))
end}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.restart

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-restart`。

### 名称

module.restart

### 完整签名

module.restart(instance_name) → instance_name

### 分类

实例生命周期

### 用途

接纳精确实例的后台源码重启，保留名称、编号和原启动参数。

### 行为与约束

- 可对READY、STARTING、QUIESCING、CLOSED或FAILED的精确实例请求重启，不必先stop。立即返回原实例名称只表示接纳，既不等待源码准备，也不表示新VM已启动。允许当前实例请求自身重启；调用先返回，由调度器在安全边界切换。LOADING或正在原生关闭的实例拒绝。
- 每Runtime最多一个后台源码准备任务；同实例已有准备、自动退避或尚未完成的新init时返回RESTART_PENDING，其它实例占用准备槽时返回RESTART_BUSY。接纳时清空restart_error、标记restart_pending并重置该实例累计自动重启次数，恢复desired意图。
- 后台只捕获/校验/编译候选，不执行业务入口。旧VM在准备期间继续按原状态运行，原本READY的实例仍接纳业务；编译、来源或归属失败保留旧VM及其incarnation，清除pending并把最多2047字节错误写入restart_error。关闭/失败实例没有可继续运行的旧VM，状态不会被伪装成READY。
- 配置restart_sources[定义名]时，从可信project_root对原entry_script普通.ws及可达依赖做server生产检查/编译，写独立build_root缓存，按编译报告build_id固定物理代。未配置则刷新保存的原source_root或catalog/current，捕获最新已发布Lua/WS构建代；不会从wsmap、manifest显示路径或HTTP请求推导读取权限。
- 候选成功后，在旧VM不执行的调度安全边界关闭旧任务/协程、MQ、RPC等待和网络资源，不排空继续执行旧调用，也不搬运或重放旧请求。安装候选loader、创建新VM和新incarnation，用该实例首次启动/创建时保存的m.startup_args重新执行init，完整名称和#id保留；同定义其它实例仍使用各自捕获版本。
- restart_pending涵盖准备、提交及新VM的STARTING，新VM进入READY或FAILED后结束；新init失败已无法保留旧VM，错误写入restart_error，不保证回滚此前副作用。Lua全局、闭包、local/upvalue和活动栈不保留；C动态库仍驻留，重建C实例不会换载.so/.dylib。
- 候选准备成功后进入QUIESCING，先在旧VM运行可选shutdown("restart")；回调报错或超时写shutdown_error及ws.module错误日志，随后强制清理。旧任务、MQ/RPC、网络、Lua GC及native.destroy全部结束后才创建新VM并执行init，不会新旧初始化重叠。关闭错误与准备/新init失败的restart_error分开，新READY仍保留上一关闭错误。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 必填

true

##### 行为与约束

已有的精确实例名，如app或room#17；不按组负载均衡，也不广播。READY/STARTING/QUIESCING/CLOSED/FAILED均可请求；LOADING/原生closing拒绝。

### 返回值

#### instance_name

##### 名称

instance_name

##### 类型

string

##### 行为与约束

已接纳重启的原精确名称；准备/切换/初始化可能尚未发生。轮询module.status，等待restart_pending=false后检查restart_error/state和incarnation确认结果。

### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

源码加载/prepare阶段禁止生命周期副作用；在init、dispatch或框架子任务调用。

#### MODULE_STOPPING

##### 错误码/代码

MODULE_STOPPING

##### 行为与约束

调用方/Runtime正关闭，拒绝登记新请求；目标自身QUIESCING仍可按重启规则接纳。

#### NO_INSTANCE

##### 错误码/代码

NO_INSTANCE

##### 行为与约束

没有对应精确实例记录。

#### MODULE_BUSY

##### 错误码/代码

MODULE_BUSY

##### 行为与约束

目标LOADING或正在原生closing，当前不能接纳重启。

#### RESTART_PENDING

##### 错误码/代码

RESTART_PENDING

##### 行为与约束

同实例已有重启准备、自动退避或尚未完成的新初始化；不重复启动任务。

#### RESTART_BUSY

##### 错误码/代码

RESTART_BUSY

##### 行为与约束

Runtime唯一的后台准备任务槽被其它准备/取消后的收尾占用，稍后重新查询状态再决定操作。

#### INVALID_MODULE_NAME / Lua参数错误 / OUT_OF_MEMORY

##### 错误码/代码

INVALID_MODULE_NAME / Lua参数错误 / OUT_OF_MEMORY

##### 行为与约束

名称/类型不合法或无法接纳任务；通过Lua错误抛出。

#### RESTART_THREAD

##### 错误码/代码

RESTART_THREAD

##### 行为与约束

无法创建后台准备线程，重启未接纳；保持原实例状态。

#### status.restart_error

##### 错误码/代码

status.restart_error

##### 行为与约束

接纳后的来源捕获、编译/归属、候选创建或新VM启动错误通过状态报告，不因异步失败再向已返回的调用抛错；stop取消准备记录RESTART_CANCELLED。

### 限制与注意

- 操作不yield等待完成；返回只是接纳。准备期间旧state=READY且旧incarnation不变，不能只看READY就宣布新代码生效。
- 这是新VM重启，不保留Lua状态或旧协程；源码准备成功才中断旧VM。编译失败保留旧VM，初始化失败发生在切换后，不承诺无副作用回滚。
- 原启动参数是框架保存的每实例编码快照，不是重新读取当前配置或业务改过的Lua参数表；module.spawn/module.load为该实例指定的args也会保留。定义/实例名称、编号和已有宿主预算不改变。
- 独立测试框架继续遵守其封存源码身份和profile限制，不能借重启切换到其它生产/测试来源。
- 共享数据Registry独立于VM，重启不隐式清空或回退最后发布值；切换时旧发布资格失效，新VM按既有授权重新取得。
- 候选准备不能读取其它VM堆或继承管理调用者权限。阻塞C/不yield代码可能延迟到达安全边界，不能并发lua_close正在执行的state。
- 关闭钩子的等待有shutdown_timeout_ms预算；原生C调用及Lua finalizer不能被该预算安全抢占。框架不在新VM开始后继续运行旧VM关闭代码。

### 具体示例

#### 兼容Lua：直接重启运行中实例并等待新结果

##### 标题

兼容Lua：直接重启运行中实例并等待新结果

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require("ws.module")
return {init=function()
 local target="room#17"
 local old=assert(module.status(target)).incarnation
 assert(module.restart(target)==target) -- 仅接纳，无需先stop
 while true do
   local info=assert(module.status(target))
   if not info.restart_pending then
     assert(not info.restart_error,info.restart_error)
     assert(info.state=="READY" and info.incarnation~=old)
     break
   end
   module.sleep(10)
 end
end}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## Module shutdown callback

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-shutdown`。

### 名称

Module shutdown callback

### 完整签名

exports[shutdown_export or "shutdown"](reason) -> ()

### 分类

实例生命周期

### 用途

在旧实例中执行有界退出清理，旧VM完全关闭后才启动替代实例。

### 实现状态

implemented

### 适用语言/范围

Lua

### 行为与约束

- 入口plain导出表可提供shutdown函数，或使用definition/首次module.load的shutdown_export指定另一个名称。该字段缺省可不实现；存在时必须为函数。每次正常stop/restart至多执行一次；重复stop复用进行中的关闭，不重复回调。
- 重启先完成新代码准备，成功后旧实例进入QUIESCING、停止接纳新业务，再在旧loader/VM中以独立managed task执行回调。回调可以module.sleep、module.call其它仍可用实例及释放自己管理的资源，必须协作完成退出；不能向正退出的自身发起新的业务请求。
- 回调执行期间已运行任务可能在其yield时继续运行；回调完成、报错或超时后取消剩余旧任务及队列，再关闭网络、ByteBuf owner、共享发布资格、Lua VM/finalizer和原生instance。全部同步清理返回后才新建VM并按原args执行init。不能用回调承诺所有已接纳业务均成功完成。
- 默认5000ms，definition/首次load通过shutdown_timeout_ms设为1..60000ms。回调错误/超时不阻止重启：保留最多2047字节shutdown_error，写error级ws.module日志，强制关闭旧VM后继续新实例；新READY仍保留该关闭警告，下一次关闭尝试开始才清空。
- 初始化/入口失败、致命VM失败/OOM和进程销毁直接走框架原生清理，不执行可能不可靠的业务shutdown；原生C module的destroy维持原有同步不yield约定。进程信号退出也不承诺执行此回调。
- 普通stop没有关闭回调时保留已有排空行为；提供回调是选择有界清理后取消剩余任务的方式。stop取消已经开始的restart关闭阶段时，原回调继续使用restart原因，最终只停止，不启动候选。
- 重启准备、同步重启拒绝、关闭异常和新实例启动失败均通过error级日志名ws.module记录；fields含module、definition、instance_number、phase、old_incarnation、new_incarnation、error。遵守ws.log的等级、路由、屏蔽及大小上限；未执行阶段的世代为0。宿主日志上下文为<lifecycle>:0，global变量来自独立诊断VM而非业务VM；日志分配或I/O失败时有界stderr兜底，不把可恢复失败变成进程失败。

### 参数

#### reason

##### 名称

reason

##### 类型

"stop" | "restart"

##### 必填

true

##### 行为与约束

正常module.stop传stop，成功准备后的module.restart传restart；在旧VM内调用，保留原闭包/local/upvalue及源码捕获。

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

配置字段而非回调实参，单位毫秒。限制协程等待和可中断Lua执行，不是阻塞C代码/文件I/O/finalizer的进程级超时保证。

### 返回值



### 失败方式

#### SHUTDOWN_TIMEOUT / callback error

##### 错误码/代码

SHUTDOWN_TIMEOUT / callback error

##### 行为与约束

记录shutdown_error与框架日志，强制旧关后继续原stop/restart意图；新实例不会在旧VM清理前开始。

#### INVALID_ENTRY

##### 错误码/代码

INVALID_ENTRY

##### 行为与约束

指定关闭导出存在且不是函数时，入口校验失败。

#### MODULE_STOPPING / MODULE_BUSY

##### 错误码/代码

MODULE_STOPPING / MODULE_BUSY

##### 行为与约束

关闭阶段不允许创建新业务任务或重复启动/重启；仍可使用被允许的清理API。

### 限制与注意

- 回调的返回值忽略；失败请error抛出。不能用__gc替代有序、可yield的关闭回调。最终资源清理仍由框架执行。
- 完整状态保持热更新仍未实现，旧Lua堆与活动栈不传给新实例。

### 具体示例

#### 兼容Lua：关闭回调先完成清理再替换实例

##### 标题

兼容Lua：关闭回调先完成清理再替换实例

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module=require("ws.module")
local log=require("ws.log")
local stopped=false
return {
 init=function(args) log.info("app","started",true) end,
 shutdown=function(reason)
  stopped=true -- 通知已有任务协作结束
  log.info("app","shutdown_reason",reason)
  module.sleep(10) -- 可等待异步清理；不要超过配置预算
 end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## module.fail

实现状态：**implemented**；契约来源：`docs/api/data/module.json`，条目 `module-fail`。

### 名称

module.fail

### 完整签名

module.fail([reason])

### 分类

实例生命周期

### 用途

标记当前实例发生致命业务故障，交由监督流程关闭/重建。

### 行为与约束

- 设置当前实例 fatal 标记并撤销共享写令牌，然后抛出 MODULE_FAILED 错误。单例配置 auto_restart=true 且仍 desired 时，监督者按退避/次数预算重建。
- 没有自动重启策略或预算耗尽时，实例保留为失败/停止状态；普通处理器 error 默认只结束该任务，和显式 module.fail 的含义不同。

### 实现状态

implemented

### 适用语言/范围

Lua

### 参数

#### reason

##### 名称

reason

##### 类型

string

##### 必填

false

##### 行为与约束

故障原因，用于框架错误和诊断；保存的原生原因字段有长度限制。

##### 默认值

"module.fail"

### 返回值



### 失败方式

#### PREPARE_EFFECT_FORBIDDEN

##### 错误码/代码

PREPARE_EFFECT_FORBIDDEN

##### 行为与约束

在业务源码加载/准备期间调用 ws.module 的操作会抛出此错误。把操作放在 init、dispatch 或框架子任务中。

#### MODULE_STOPPING

##### 错误码/代码

MODULE_STOPPING

##### 行为与约束

当前调用方的 VM 正在关闭、已经 CLOSED/FAILED，或框架进程正在关闭。

#### MODULE_FAILED

##### 错误码/代码

MODULE_FAILED

##### 行为与约束

此函数故意抛出的致命故障错误；监督状态已经被设置。

#### Lua 参数错误

##### 错误码/代码

Lua 参数错误

##### 行为与约束

显式 reason 不能转换为当前接口接受的字符串。

### 限制与注意

- 先在文件顶层执行 local module = require "ws.module" 取得 API；顶层只保存引用，实际操作放在 init、dispatch 或已调度任务中。
- 下面的错误通过 Lua error 抛出，除非该条明确说明为 nil, error 返回；需要恢复处理时使用 pcall。
- 没有正常返回值。pcall 捕获错误不会撤销已经设置的 fatal 标记。
- 监督动作需要当前 Lua 执行片段让出/结束后才能处理，不能在非 yield 长循环中保证即时关闭或重建。
- 该 API 不处理 native 段错误、进程终止或任意内存破坏；当前运行的是同一个框架进程。

### 具体示例

#### Lua兼容片段：由命令显式触发监督重建

##### 标题

Lua兼容片段：由命令显式触发监督重建

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local module = require "ws.module"
return {
    dispatch = function(command)
        if command == "fatal" then
            module.fail("configuration loader cannot continue")
        end
        return "ok"
    end,
}
```

### 实现来源

src/runtime.c

### 源码溯源

- `src/runtime.c`；SHA-256 `b703391525cdf163a20e110808c5229cec9cafed13e8ee80ed949017ede1e58e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


