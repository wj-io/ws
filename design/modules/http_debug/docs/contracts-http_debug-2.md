# HTTP/Web 系统管理后台：Web 调试管理

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `POST /api/v1/exec` — 在指定实例VM中直接执行WS源码并有界捕获/回显print。（implemented）
- `HTTP Web profile` — 在 Web 页面设置时长采集精确实例并查看指令样本火焰图。（implemented）
- `GET/POST /api/v1/log` — 查询和管理日志。（implemented）
- `POST /api/v1/exec-file` — 在指定实例VM中执行允许目录中的WS文件。（implemented）

---

## POST /api/v1/exec

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-exec`。

### 名称

POST /api/v1/exec

### 完整签名

POST /api/v1/exec {instance,source,expected_incarnation?,options?}

### 分类

Web 调试管理

### 用途

在指定实例VM中直接执行WS源码并有界捕获/回显print。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。
- instance 是精确实例名，不做组负载均衡；READY 的业务、系统、C module 和各多例实例均可作为目标。脚本使用目标自己的权限、受控 require 和全局状态，不继承 Web 后台权限，不自动访问已有函数的 local/upvalue；没有 WS 入口的 C module 仅能导入内置 API 和登记类库。
- expected_incarnation 是请求 body 的可选顶层字段。后台将它交给原生执行入口，在脚本执行前原子核对目标 VM 世代，并继续绑定该世代；不会只在 Web 层先查状态再无条件执行。同名实例若已重启，返回 HTTP 409/ADMIN_INSTANCE_CHANGED、error.uncertain=false，脚本未执行；目标不存在或未就绪同样返回明确的 409，不能改投新 VM。
- HTTP 的 options.echo_print 默认 true：脚本 print 仍作为有界 data.output 返回，同时把本次安全捕获的新字节尽力写到 WS 进程 stdout。仅回显预算内 print 的 tab/换行和展示字节，无额外前缀、不回显返回 values，不经过 ws.log 等级、格式或文件路由。设 false 只关闭 stdout 回显，不关闭页面捕获。直接调用原生 admin.exec/exec_file 的默认值仍为 false。
- print 与返回值展示共享每实例 max_output_bytes；stdout 满、关闭、部分写或错误会停止本次脚本后续回显，不改变脚本结果或捕获内容，也不重执行。echo_print 不是终端完整接收保证。每个目标继续使用独立时间、指令、Lua 分配及输出预算；HTTP 等待 yield，不强制抢占阻塞原生 C 调用。
- HTTP 200 的外层 ok=true 表示取得执行结果；必须继续检查 data.ok 判断脚本是否成功。编译、脚本错误和预算失败保存在 data.error，不代表业务状态已回滚。浏览器批量模式逐实例调用同一接口，不存在特殊 bulk HTTP 端点。

### 参数

#### instance

##### 名称

instance

##### 类型

string

##### 必填

true

##### 默认值

无

##### 行为与约束

1..127字节精确实例名，含多例 #id；执行目标必须是对应世代的 READY 实例。

#### source

##### 名称

source

##### 类型

string

##### 必填

true

##### 默认值

无

##### 行为与约束

直接输入的 WS 源码，最多65536字节，不是文件名或Lua字节码；直接执行不要求 admin_script_root。

#### expected_incarnation

##### 名称

expected_incarnation

##### 类型

integer|nil

##### 必填

false

##### 默认值

nil（按原生入口本次绑定的当前世代执行）

##### 行为与约束

可选预期VM世代，1..9007199254740991的正安全整数，通常取自当前实例快照的incarnation；不是options子字段。工作台单目标和全部module模式均携带快照世代，避免同名重建后误执行。

#### options

##### 名称

options

##### 类型

object|nil

##### 必填

false

##### 默认值

{}

##### 行为与约束

每次目标执行的预算及echo_print开关；必须是JSON对象，未知字段或非法类型/范围拒绝。

#### options.timeout_ms

##### 名称

options.timeout_ms

##### 类型

integer

##### 必填

false

##### 默认值

1000

##### 行为与约束

单次执行 wall-clock 上限，1..60000 毫秒；超时只结束等待，不撤销脚本已产生的业务副作用。

#### options.instruction_limit

##### 名称

options.instruction_limit

##### 类型

integer

##### 必填

false

##### 默认值

1000000

##### 行为与约束

1000..100000000条Lua指令。

#### options.max_output_bytes

##### 名称

options.max_output_bytes

##### 类型

integer

##### 必填

false

##### 默认值

65536

##### 行为与约束

1024..524288字节；该实例 print 与返回值安全展示的共享额度，默认65536。JSON转义后仍受1MiB响应预算；全部module模式进一步按批次READY数量分配。

#### options.memory_limit_bytes

##### 名称

options.memory_limit_bytes

##### 类型

integer

##### 必填

false

##### 默认值

8388608

##### 行为与约束

65536..67108864字节；本脚本装载/执行活动的Lua分配正增长累计预算，默认8MiB，不覆盖原生库自行malloc，不是整个VM内存上限。

#### options.echo_print

##### 名称

options.echo_print

##### 类型

boolean

##### 必填

false

##### 默认值

true（仅HTTP入口；原生admin入口默认false）

##### 行为与约束

是否在有界页面捕获之外，同时尽力回显安全print字节至运行WS的进程stdout；false只关闭终端回显，返回values不参与回显。

### 返回值

#### data.ok

##### 名称

data.ok

##### 类型

boolean

##### 行为与约束

脚本是否成功结束；外层HTTP ok=true不替代此字段，不承诺业务副作用回滚。

#### data.output

##### 名称

data.output

##### 类型

string

##### 行为与约束

脚本print的有界安全捕获；echo_print=false时仍返回，过预算时截断。

#### data.values

##### 名称

data.values

##### 类型

string[]

##### 行为与约束

返回值的有界安全展示字符串数组，保留空数组；不把函数/任意userdata序列化，也不自动输出到stdout。

#### data.error

##### 名称

data.error

##### 类型

string|nil

##### 行为与约束

编译、指令/时间/内存预算或执行失败说明；没有此类错误时可省略。

#### data.truncated

##### 名称

data.truncated

##### 类型

boolean

##### 行为与约束

print或返回值展示是否发生截断；不是stdout实际接收字节数。

#### data.incarnation

##### 名称

data.incarnation

##### 类型

integer

##### 行为与约束

原生入口实际绑定的目标VM世代；提供expected_incarnation时只有该世代可执行。

### 失败方式

#### 409 / ADMIN_INSTANCE_CHANGED

##### 错误码/代码

409 / ADMIN_INSTANCE_CHANGED

##### 行为与约束

预期世代与目标不一致，执行前拒绝；error.uncertain=false，未执行本次脚本，不自动改投同名新VM。

#### 409 / NO_INSTANCE / MODULE_NOT_READY / INSTANCE_ACTION_BUSY

##### 错误码/代码

409 / NO_INSTANCE / MODULE_NOT_READY / INSTANCE_ACTION_BUSY

##### 行为与约束

目标不存在、不就绪或正处于不接纳该操作的实例生命周期阶段，明确拒绝；error.uncertain=false，本次脚本未执行。

#### 400 / 401 / 403 / 405 / 415

##### 错误码/代码

400 / 401 / 403 / 405 / 415

##### 行为与约束

参数/JSON错误、未认证、Host/Origin/请求头被拒、方法错误或非application/json。操作阶段其它异常可能带error.uncertain=true，应读取响应字段，不能一概视为无副作用。

#### 504 / OPERATION_RESULT_UNKNOWN

##### 错误码/代码

504 / OPERATION_RESULT_UNKNOWN

##### 行为与约束

等待超时，操作可能已开始或已完成，error.uncertain=true；前端不自动重试POST。

#### 507 / RESPONSE_LIMIT

##### 错误码/代码

507 / RESPONSE_LIMIT

##### 行为与约束

结果超出JSON安全预算，操作可能已经执行，error.uncertain=true；先查询状态，不自动重试。

### 限制与注意

- 同一实例的管理执行互斥。错误、停止浏览器等待或取消不回滚已修改的状态、MQ及外部副作用；不承诺强抢占阻塞原生C函数，也不是完整资源沙箱。
- 全部module模式使用点击时的name/incarnation/state快照；READY实例逐个调用本接口，非READY跳过、单目标失败不阻断其它目标，详见工作台批量执行条目。
- print回显使用进程stdout，与页面结果同时存在；通过shell重定向运行进程stdout时遵守该重定向，不由ws.log输出配置控制。

### 具体示例

#### 绑定当前实例世代并同时回显print（示例7需替换为state返回的实际incarnation）

##### 标题

绑定当前实例世代并同时回显print（示例7需替换为state返回的实际incarnation）

##### 适用语言/范围

text

##### 错误码/代码

```text
POST /api/v1/exec
Content-Type: application/json
X-WS-Debug-Request: 1

{"instance": "app", "source": "print(\"hello WS\"); return 1+1", "expected_incarnation": 7, "options": {"echo_print": true}}
```

#### 关闭本次stdout回显，继续接收页面print捕获

##### 标题

关闭本次stdout回显，继续接收页面print捕获

##### 适用语言/范围

json

##### 错误码/代码

```json
{
  "instance": "app",
  "source": "print(\"captured only\")",
  "options": {
    "echo_print": false
  }
}
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## HTTP Web profile

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-profile`。

### 名称

HTTP Web profile

### 完整签名

GET /api/v1/profile | POST /api/v1/profile {op,...} -> {ok,data:session}

### 分类

Web 调试管理

### 用途

在 Web 页面设置时长采集精确实例并查看指令样本火焰图。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 实现来源

modules/ws/http_debug/main.ws

### 行为与约束

- 显式 start 才分配 collector 和4MiB上限的独立控制VM，在下一 scheduler 边界开始采集；不要求 --admin-socket，不依赖 HTTP 客户端或 module 计时任务。与 ws monitor 共享一个 collector，拒绝并发；已连接 DAP 时拒绝启动。
- 空闲时不安装采样 hook、不维护新 coroutine 注册表、不启动采集线程/任务、不读取采样时钟。仅显式采集中安装 COUNT hook，function_metrics=true时另启CALL/RET；截止由 hook 和 scheduler 安全点检查，不返回的 C 函数可延迟停止，不能被抢占。截止/停止先卸载 hook 并释放 collector，再有界导出。
- 只输出所选实例与 incarnation 的栈样本；未知 source 行保持0，使用 VM 已捕获来源，不用当前磁盘替换。Lua 指令采样不是等时间 CPU 采样，不能把样本占比称为 CPU 百分比；无法细分 C 内部函数，也不能发现原生阻塞内部耗时。
- 关闭页面、断线或停止轮询不延长采集；目标退出/换代结束原会话，不转投新VM。stop 只停止诊断，不取消业务。结果最多1MiB wire，保留60秒；新 start 替换上次已结束结果；控制VM与collector在结束时释放，结果在下个scheduler/查询清理，不保持空进程存活。
- 导出有界，溢出/丢样/深度截断明确 PARTIAL；取样为空明确未取得样本。实际启动/导出失败保留安全错误并记录 ERROR；请求拒绝由管理调用边界记录，不改变业务返回/副作用。
- 沿用 Host/Origin、Authorization、X-WS-Debug-Request:1 与 JSON POST 校验；GET仅查状态。POST不重试。目标冲突/PROFILE_BUSY/DAP_ACTIVE/PROFILE_NOT_FOUND返回409、uncertain=false；其它采集请求失败400，响应使用安全摘要。
- 页面提供时长、开始、提前停止、剩余时间、PARTIAL/空样本提示、函数来源与行号、火焰图点击放大/返回全部和 speedscope JSON 导出。宽度是已导出指令样本数占比，不是CPU百分比。页面隐藏暂停轮询，后台继续至截止。
- 整个采集窗口采用有界 reservoir 保留最多128个指令样本，sampling_strategy=bounded-reservoir；并非只保留窗口起始处。停止后重用scheduler现有时钟清理保留结果，不新增非采集路径的时钟读取。
- 默认function_metrics=true，profile.mode=lua-samples-calls；false时保持lua-samples。两种模式均输出目标VM运行段的selected_cpu_ns/selected_running_ns，CPU使用owner线程CPU时钟差值，嵌套coroutine不重复累计；只在thread_cpu_available=true时有意义，包含collector开销，不包含原生后台线程，不等于无采集时的真实开销。窗口平均CPU为selected_cpu_ns/duration_ns，单逻辑核100%。
- 函数统计按封存来源/定义范围分组，不是闭包唯一身份。entered_calls仅计实际观察到的调用进入（含尾调用），calls还含窗口边界恢复出的激活；completed仅完整返回，incomplete与tail_replaced单列。经过时间含挂起、同步阻塞和子调用，不能直接称IO时间；自身运行时间排除子调用与未运行的挂起段。含子调用CPU只含同协程同步调用，有嵌套，不可逐行相加；嵌套coroutine分别归属，不重复计入父协程CPU。
- Web只保留有界函数聚合与指令样本，不存逐次调用记录；函数指标不从128个样本反推。未完成的窗口边界部分单列并标PARTIAL；平均/最大单次耗时仅用completed完整调用。导出完整JSON包含函数指标，另保留speedscope样本导出；两个导出都只含诊断元数据、不含局部变量或参数。关闭采集后不保留CALL/RET/COUNT采样hook，不新增常驻任务或线程。

### 参数

#### body

##### 名称

body

##### 类型

table

##### 必填

true

##### 行为与约束

普通请求表；只能从授权管理 VM 调用，不 yield。

#### body.op

##### 名称

body.op

##### 类型

string

##### 必填

true

##### 行为与约束

start/status/stop/result。start 接纳采集；status 只查状态；stop 提前停采；result 复制已结束结果。

#### body.instance

##### 名称

body.instance

##### 类型

string

##### 必填

false

##### 默认值

无

##### 行为与约束

start 必填，1..127 字节精确实例名；不广播，不重试，不投向同名新 VM。

#### body.expected_incarnation

##### 名称

body.expected_incarnation

##### 类型

integer

##### 必填

false

##### 默认值

无

##### 行为与约束

start 必填，1..9007199254740991，在 owner 线程原子检查目标世代。目标须 READY 且 VM 存在。

#### body.duration_ms

##### 名称

body.duration_ms

##### 类型

integer

##### 必填

false

##### 默认值

无

##### 行为与约束

start 必填，100..1000000 毫秒，单调时钟截止，不接受无限采集。

#### body.id

##### 名称

body.id

##### 类型

integer

##### 必填

false

##### 默认值

status 查询最近会话

##### 行为与约束

stop/result 必填，1..9007199254740991，精确绑定会话；过期或被新会话替换时报 PROFILE_NOT_FOUND。

#### body.function_metrics

##### 名称

body.function_metrics

##### 类型

boolean

##### 必填

false

##### 默认值

true

##### 行为与约束

true组合采集函数调用/返回/尾调用与指令栈样本，CPU时间与调用次数可用但采集期间开销更高；false仅指令采样，函数指标标记未采集。

### 返回值

#### session

##### 名称

session

##### 类型

table

##### 行为与约束

独立快照，不共享业务对象指针；idle 只有 state，其余字段见下。

#### session.state

##### 名称

session.state

##### 类型

string

##### 行为与约束

idle/collecting/complete/failed；collecting 包含等待下一个 scheduler 边界安装 hook。

#### session.id / instance / incarnation

##### 名称

session.id / instance / incarnation

##### 类型

integer / string / integer

##### 行为与约束

精确会话与目标身份；会话 ID 进程内递增。

#### session.duration_ms / remaining_ms

##### 名称

session.duration_ms / remaining_ms

##### 类型

integer

##### 行为与约束

请求时长与剩余毫秒；结束后 remaining_ms=0，非采集消耗 CPU 时间。

#### session.stop_reason / error

##### 名称

session.stop_reason / error

##### 类型

string

##### 行为与约束

采集中为空；DURATION 到时、STOPPED 手动结束、TARGET_CHANGED 目标退出或换代、START_FAILED 启动失败。error 为空或安全的 PROFILE_START_FAILED/PROFILE_RESULT_LIMIT。

#### session.profile

##### 名称

session.profile

##### 类型

table|nil

##### 行为与约束

仅 result 且结束后提供。包含 mode=lua-samples-calls或lua-samples、unit=lua_instruction_samples、status COMPLETE/PARTIAL、frames、speedscope sampled stacks/weights、observed_samples/dropped/export_truncated 等既有有界 profiler 数据。样本下标从0开始，对应 frames；导出最多512 frame、128 sample、128层栈。无样本不代表 CPU 为0。

#### session.function_metrics

##### 名称

session.function_metrics

##### 类型

boolean

##### 行为与约束

本会话是否请求函数调用与计时，不是采集是否正在运行的开关。

#### session.profile.function_metrics_available / thread_cpu_available

##### 名称

session.profile.function_metrics_available / thread_cpu_available

##### 类型

boolean

##### 行为与约束

分别表示启用函数hook指标、线程CPU时钟有效。false时对应字段数字不得当作已采集的0。

#### session.profile.selected_cpu_ns / selected_running_ns / duration_ns

##### 名称

session.profile.selected_cpu_ns / selected_running_ns / duration_ns

##### 类型

integer

##### 行为与约束

纳秒；目标VM运行段的线程CPU、经过时间与全窗口经过时间。前两者不重复累计协程嵌套，不含其他VM执行；running包含同步阻塞C函数，不能直接称作CPU时间。

#### session.profile.frames[].entered_calls / calls / completed / incomplete / tail_replaced

##### 名称

session.profile.frames[].entered_calls / calls / completed / incomplete / tail_replaced

##### 类型

integer

##### 行为与约束

实际进入、观察到的激活（含窗口边界）、完整返回、不完整、尾调用替换次数；非负，只在function_metrics_available时解释。

#### session.profile.frames[].observed_self_cpu_ns / observed_cpu_ns

##### 名称

session.profile.frames[].observed_self_cpu_ns / observed_cpu_ns

##### 类型

integer

##### 行为与约束

纳秒，已观察窗口内自身/含子调用线程CPU；包括未完成调用的已观察部分，不包含挂起期间其他VM CPU；自身CPU份额以selected_cpu_ns为分母。

#### session.profile.frames[].observed_elapsed_ns / observed_self_ns / observed_running_ns

##### 名称

session.profile.frames[].observed_elapsed_ns / observed_self_ns / observed_running_ns

##### 类型

integer

##### 行为与约束

纳秒，所有观察到激活的经过时间、自身运行时间、含子调用运行段时间；elapsed可包含yield挂起和同步阻塞，递归/嵌套不可直接求和。

#### session.profile.frames[].self_cpu_ns / cpu_ns / elapsed_ns / max_ns

##### 名称

session.profile.frames[].self_cpu_ns / cpu_ns / elapsed_ns / max_ns

##### 类型

integer

##### 行为与约束

纳秒，仅完整返回调用的自身CPU、含子调用CPU、累计经过时间、单次最大经过时间；平均为elapsed_ns/completed，completed=0时不显示平均/最大0。

### 失败方式

#### ADMIN_FORBIDDEN / PREPARE_EFFECT_FORBIDDEN / MODULE_STOPPING

##### 错误码/代码

ADMIN_FORBIDDEN / PREPARE_EFFECT_FORBIDDEN / MODULE_STOPPING

##### 行为与约束

沿用管理权限与生命周期限制。

#### PROFILE_BUSY / DAP_ACTIVE

##### 错误码/代码

PROFILE_BUSY / DAP_ACTIVE

##### 行为与约束

其它 Web/monitor 采集中或已连接调试器，未启动新采集。

#### NO_INSTANCE / ADMIN_INSTANCE_CHANGED / MODULE_NOT_READY

##### 错误码/代码

NO_INSTANCE / ADMIN_INSTANCE_CHANGED / MODULE_NOT_READY

##### 行为与约束

精确目标不存在、换代或未就绪；未采集新目标。

#### PROFILE_DURATION / PROFILE_TARGET / PROFILE_INCARNATION / PROFILE_OPERATION / PROFILE_ID_REQUIRED / PROFILE_NOT_FOUND / PROFILE_METRICS_OPTION

##### 错误码/代码

PROFILE_DURATION / PROFILE_TARGET / PROFILE_INCARNATION / PROFILE_OPERATION / PROFILE_ID_REQUIRED / PROFILE_NOT_FOUND / PROFILE_METRICS_OPTION

##### 行为与约束

无效请求、缺少必填项或会话已失效；不修改其它采集。

#### PROFILE_OUT_OF_MEMORY / PROFILE_ID_EXHAUSTED

##### 错误码/代码

PROFILE_OUT_OF_MEMORY / PROFILE_ID_EXHAUSTED

##### 行为与约束

接纳前资源失败；原有已结束结果不被替换。

### 限制与注意

- 返回 collecting 仅表示接纳，不能证明已经取得样本；轮询 status 后再 result。结果与活跃 VM 不共享对象。

### 具体示例

#### 按点击快照采集3秒

##### 标题

按点击快照采集3秒

##### 适用语言/范围

http

##### 错误码/代码

```http
POST /api/v1/profile
Content-Type: application/json
X-WS-Debug-Request: 1

{"op":"start","instance":"project#3","expected_incarnation":7,"duration_ms":3000}
```

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## GET/POST /api/v1/log

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-log`。

### 名称

GET/POST /api/v1/log

### 完整签名

GET /api/v1/log?op=status|get_config|list_mutes|config_status; POST /api/v1/log request

### 分类

Web 调试管理

### 用途

查询和管理日志。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。

### 参数

#### op

##### 名称

op

##### 类型

string

##### 必填

true

##### 默认值

GET默认status

##### 行为与约束

POST使用admin.log的全部现有操作及对应字段，包括等级、日志名、开关、输出、滚动、屏蔽、刷新、重载、重置与配置。

#### request

##### 名称

request

##### 类型

table

##### 必填

false

##### 默认值

无

##### 行为与约束

POST完整admin.log请求；level:null用于恢复日志名等级继承。

### 返回值

#### data

##### 名称

data

##### 类型

table

##### 行为与约束

保留admin.log原始{ok,result/error}结构；请同时检查内层结果。

### 失败方式

#### 400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 错误码/代码

400 / 401 / 403 / 404 / 405 / 415 / 501 / 507

##### 行为与约束

参数错误、未认证、来源/Host/Origin被拒、资源不存在、方法错误、JSON格式要求、能力未实现或响应预算超限；请求侧网络超时不保证取消已发生的业务操作。

### 限制与注意

- 字段与边界见 admin.log 和日志系统；完整配置以事务应用，失败不覆盖原配置。

### 具体示例

#### 查询和管理日志。

##### 标题

查询和管理日志。

##### 适用语言/范围

text

##### 错误码/代码

```text
POST /api/v1/log
X-WS-Debug-Request: 1
Content-Type: application/json

{"op":"set_level","level":"warn"}
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


---

## POST /api/v1/exec-file

实现状态：**implemented**；契约来源：`docs/api/data/http_debug.json`，条目 `http-debug-exec-file`。

### 名称

POST /api/v1/exec-file

### 完整签名

POST /api/v1/exec-file {instance,filename,expected_incarnation?,options?}

### 分类

Web 调试管理

### 用途

在指定实例VM中执行允许目录中的WS文件。

### 实现状态

implemented

### 适用语言/范围

HTTP

### 行为与约束

- 基于 ws.http 基础组件；真实内置 ws.http_debug 的可信来源取得 ws.admin。请求通过本VM私有HTTP回调处理，不开放可伪造的 MQ http_request 接口。
- JSON API 使用 {ok:true,data:...} 或 {ok:false,error:{code,message}}；所有私有请求携带 X-WS-Debug-Request: 1，配置 token 后携带 Authorization: Bearer TOKEN。只允许同源 Origin 和已允许的 Host。
- instance 是精确实例名，不做组负载均衡；READY 的业务、系统、C module 和各多例实例均可作为目标。脚本使用目标自己的权限、受控 require 和全局状态，不继承 Web 后台权限，不自动访问已有函数的 local/upvalue；没有 WS 入口的 C module 仅能导入内置 API 和登记类库。
- expected_incarnation 是请求 body 的可选顶层字段。后台将它交给原生执行入口，在脚本执行前原子核对目标 VM 世代，并继续绑定该世代；不会只在 Web 层先查状态再无条件执行。同名实例若已重启，返回 HTTP 409/ADMIN_INSTANCE_CHANGED、error.uncertain=false，脚本未执行；目标不存在或未就绪同样返回明确的 409，不能改投新 VM。
- HTTP 的 options.echo_print 默认 true：脚本 print 仍作为有界 data.output 返回，同时把本次安全捕获的新字节尽力写到 WS 进程 stdout。仅回显预算内 print 的 tab/换行和展示字节，无额外前缀、不回显返回 values，不经过 ws.log 等级、格式或文件路由。设 false 只关闭 stdout 回显，不关闭页面捕获。直接调用原生 admin.exec/exec_file 的默认值仍为 false。
- print 与返回值展示共享每实例 max_output_bytes；stdout 满、关闭、部分写或错误会停止本次脚本后续回显，不改变脚本结果或捕获内容，也不重执行。echo_print 不是终端完整接收保证。每个目标继续使用独立时间、指令、Lua 分配及输出预算；HTTP 等待 yield，不强制抢占阻塞原生 C 调用。
- HTTP 200 的外层 ok=true 表示取得执行结果；必须继续检查 data.ok 判断脚本是否成功。编译、脚本错误和预算失败保存在 data.error，不代表业务状态已回滚。浏览器批量模式逐实例调用同一接口，不存在特殊 bulk HTTP 端点。

### 参数

#### instance

##### 名称

instance

##### 类型

string

##### 必填

true

##### 默认值

无

##### 行为与约束

1..127字节精确实例名，含多例 #id；执行目标必须是对应世代的 READY 实例。

#### filename

##### 名称

filename

##### 类型

string

##### 必填

true

##### 默认值

无

##### 行为与约束

1..4096字节的 .ws 文件路径；文件最多65536字节，遵守 admin.exec_file 的 admin_script_root、普通文件与目录边界，不接受测试/生成文件。

#### expected_incarnation

##### 名称

expected_incarnation

##### 类型

integer|nil

##### 必填

false

##### 默认值

nil（按原生入口本次绑定的当前世代执行）

##### 行为与约束

可选预期VM世代，1..9007199254740991的正安全整数，通常取自当前实例快照的incarnation；不是options子字段。工作台单目标和全部module模式均携带快照世代，避免同名重建后误执行。

#### options

##### 名称

options

##### 类型

object|nil

##### 必填

false

##### 默认值

{}

##### 行为与约束

每次目标执行的预算及echo_print开关；必须是JSON对象，未知字段或非法类型/范围拒绝。

#### options.timeout_ms

##### 名称

options.timeout_ms

##### 类型

integer

##### 必填

false

##### 默认值

1000

##### 行为与约束

单次执行 wall-clock 上限，1..60000 毫秒；超时只结束等待，不撤销脚本已产生的业务副作用。

#### options.instruction_limit

##### 名称

options.instruction_limit

##### 类型

integer

##### 必填

false

##### 默认值

1000000

##### 行为与约束

1000..100000000条Lua指令。

#### options.max_output_bytes

##### 名称

options.max_output_bytes

##### 类型

integer

##### 必填

false

##### 默认值

65536

##### 行为与约束

1024..524288字节；该实例 print 与返回值安全展示的共享额度，默认65536。JSON转义后仍受1MiB响应预算；全部module模式进一步按批次READY数量分配。

#### options.memory_limit_bytes

##### 名称

options.memory_limit_bytes

##### 类型

integer

##### 必填

false

##### 默认值

8388608

##### 行为与约束

65536..67108864字节；本脚本装载/执行活动的Lua分配正增长累计预算，默认8MiB，不覆盖原生库自行malloc，不是整个VM内存上限。

#### options.echo_print

##### 名称

options.echo_print

##### 类型

boolean

##### 必填

false

##### 默认值

true（仅HTTP入口；原生admin入口默认false）

##### 行为与约束

是否在有界页面捕获之外，同时尽力回显安全print字节至运行WS的进程stdout；false只关闭终端回显，返回values不参与回显。

### 返回值

#### data.ok

##### 名称

data.ok

##### 类型

boolean

##### 行为与约束

脚本是否成功结束；外层HTTP ok=true不替代此字段，不承诺业务副作用回滚。

#### data.output

##### 名称

data.output

##### 类型

string

##### 行为与约束

脚本print的有界安全捕获；echo_print=false时仍返回，过预算时截断。

#### data.values

##### 名称

data.values

##### 类型

string[]

##### 行为与约束

返回值的有界安全展示字符串数组，保留空数组；不把函数/任意userdata序列化，也不自动输出到stdout。

#### data.error

##### 名称

data.error

##### 类型

string|nil

##### 行为与约束

编译、指令/时间/内存预算或执行失败说明；没有此类错误时可省略。

#### data.truncated

##### 名称

data.truncated

##### 类型

boolean

##### 行为与约束

print或返回值展示是否发生截断；不是stdout实际接收字节数。

#### data.incarnation

##### 名称

data.incarnation

##### 类型

integer

##### 行为与约束

原生入口实际绑定的目标VM世代；提供expected_incarnation时只有该世代可执行。

### 失败方式

#### 409 / ADMIN_INSTANCE_CHANGED

##### 错误码/代码

409 / ADMIN_INSTANCE_CHANGED

##### 行为与约束

预期世代与目标不一致，执行前拒绝；error.uncertain=false，未执行本次脚本，不自动改投同名新VM。

#### 409 / NO_INSTANCE / MODULE_NOT_READY / INSTANCE_ACTION_BUSY

##### 错误码/代码

409 / NO_INSTANCE / MODULE_NOT_READY / INSTANCE_ACTION_BUSY

##### 行为与约束

目标不存在、不就绪或正处于不接纳该操作的实例生命周期阶段，明确拒绝；error.uncertain=false，本次脚本未执行。

#### 400 / 401 / 403 / 405 / 415

##### 错误码/代码

400 / 401 / 403 / 405 / 415

##### 行为与约束

参数/JSON错误、未认证、Host/Origin/请求头被拒、方法错误或非application/json。操作阶段其它异常可能带error.uncertain=true，应读取响应字段，不能一概视为无副作用。

#### 504 / OPERATION_RESULT_UNKNOWN

##### 错误码/代码

504 / OPERATION_RESULT_UNKNOWN

##### 行为与约束

等待超时，操作可能已开始或已完成，error.uncertain=true；前端不自动重试POST。

#### 507 / RESPONSE_LIMIT

##### 错误码/代码

507 / RESPONSE_LIMIT

##### 行为与约束

结果超出JSON安全预算，操作可能已经执行，error.uncertain=true；先查询状态，不自动重试。

### 限制与注意

- 同一实例的管理执行互斥。错误、停止浏览器等待或取消不回滚已修改的状态、MQ及外部副作用；不承诺强抢占阻塞原生C函数，也不是完整资源沙箱。
- 全部module模式使用点击时的name/incarnation/state快照；READY实例逐个调用本接口，非READY跳过、单目标失败不阻断其它目标，详见工作台批量执行条目。
- print回显使用进程stdout，与页面结果同时存在；通过shell重定向运行进程stdout时遵守该重定向，不由ws.log输出配置控制。

### 具体示例

#### 绑定当前实例世代并同时回显print（示例7需替换为state返回的实际incarnation）

##### 标题

绑定当前实例世代并同时回显print（示例7需替换为state返回的实际incarnation）

##### 适用语言/范围

text

##### 错误码/代码

```text
POST /api/v1/exec-file
Content-Type: application/json
X-WS-Debug-Request: 1

{"instance": "app", "filename": "inspect.ws", "expected_incarnation": 7, "options": {"echo_print": true}}
```

#### 关闭本次stdout回显，继续接收页面print捕获

##### 标题

关闭本次stdout回显，继续接收页面print捕获

##### 适用语言/范围

json

##### 错误码/代码

```json
{
  "instance": "app",
  "filename": "inspect.ws",
  "options": {
    "echo_print": false
  }
}
```

### 实现来源

modules/ws/http_debug/main.ws

### 源码溯源

- `modules/ws/http_debug/main.ws`；SHA-256 `4e5cba5d33deace994b61afd2de1669d7696153b6724eac214df5da655f340d2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=http_debug)。


