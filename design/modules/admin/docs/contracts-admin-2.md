# 管理能力与目标 VM 执行：管理API

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `admin.profile` — 对一个精确 VM 启动有截止时长的 WS/Lua 栈采样并查询结果。（implemented）
- `admin.exec_file` — 可选地读取允许目录中的WS文件并在目标VM执行。（implemented）

---

## admin.profile

实现状态：**implemented**；契约来源：`docs/api/data/admin.json`，条目 `admin-profile`。

### 名称

admin.profile

### 完整签名

admin.profile(request) -> session

### 分类

管理API

### 用途

对一个精确 VM 启动有截止时长的 WS/Lua 栈采样并查询结果。

### 实现状态

implemented

### 适用语言/范围

Lua

### 实现来源

src/admin/runtime_adapter.inc

### 行为与约束

- 显式 start 才分配 collector 和4MiB上限的独立控制VM，在下一 scheduler 边界开始采集；不要求 --admin-socket，不依赖 HTTP 客户端或 module 计时任务。与 ws monitor 共享一个 collector，拒绝并发；已连接 DAP 时拒绝启动。
- 空闲时不安装采样 hook、不维护新 coroutine 注册表、不启动采集线程/任务、不读取采样时钟。仅显式采集中安装 COUNT hook，function_metrics=true时另启CALL/RET；截止由 hook 和 scheduler 安全点检查，不返回的 C 函数可延迟停止，不能被抢占。截止/停止先卸载 hook 并释放 collector，再有界导出。
- 只输出所选实例与 incarnation 的栈样本；未知 source 行保持0，使用 VM 已捕获来源，不用当前磁盘替换。Lua 指令采样不是等时间 CPU 采样，不能把样本占比称为 CPU 百分比；无法细分 C 内部函数，也不能发现原生阻塞内部耗时。
- 关闭页面、断线或停止轮询不延长采集；目标退出/换代结束原会话，不转投新VM。stop 只停止诊断，不取消业务。结果最多1MiB wire，保留60秒；新 start 替换上次已结束结果；控制VM与collector在结束时释放，结果在下个scheduler/查询清理，不保持空进程存活。
- 导出有界，溢出/丢样/深度截断明确 PARTIAL；取样为空明确未取得样本。实际启动/导出失败保留安全错误并记录 ERROR；请求拒绝由管理调用边界记录，不改变业务返回/副作用。
- 整个采集窗口采用有界 reservoir 保留最多128个指令样本，sampling_strategy=bounded-reservoir；并非只保留窗口起始处。停止后重用scheduler现有时钟清理保留结果，不新增非采集路径的时钟读取。
- 默认function_metrics=true，profile.mode=lua-samples-calls；false时保持lua-samples。两种模式均输出目标VM运行段的selected_cpu_ns/selected_running_ns，CPU使用owner线程CPU时钟差值，嵌套coroutine不重复累计；只在thread_cpu_available=true时有意义，包含collector开销，不包含原生后台线程，不等于无采集时的真实开销。窗口平均CPU为selected_cpu_ns/duration_ns，单逻辑核100%。
- 函数统计按封存来源/定义范围分组，不是闭包唯一身份。entered_calls仅计实际观察到的调用进入（含尾调用），calls还含窗口边界恢复出的激活；completed仅完整返回，incomplete与tail_replaced单列。经过时间含挂起、同步阻塞和子调用，不能直接称IO时间；自身运行时间排除子调用与未运行的挂起段。含子调用CPU只含同协程同步调用，有嵌套，不可逐行相加；嵌套coroutine分别归属，不重复计入父协程CPU。
- Web只保留有界函数聚合与指令样本，不存逐次调用记录；函数指标不从128个样本反推。未完成的窗口边界部分单列并标PARTIAL；平均/最大单次耗时仅用completed完整调用。导出完整JSON包含函数指标，另保留speedscope样本导出；两个导出都只含诊断元数据、不含局部变量或参数。关闭采集后不保留CALL/RET/COUNT采样hook，不新增常驻任务或线程。

### 参数

#### request

##### 名称

request

##### 类型

table

##### 必填

true

##### 行为与约束

普通请求表；只能从授权管理 VM 调用，不 yield。

#### request.op

##### 名称

request.op

##### 类型

string

##### 必填

true

##### 行为与约束

start/status/stop/result。start 接纳采集；status 只查状态；stop 提前停采；result 复制已结束结果。

#### request.instance

##### 名称

request.instance

##### 类型

string

##### 必填

false

##### 默认值

无

##### 行为与约束

start 必填，1..127 字节精确实例名；不广播，不重试，不投向同名新 VM。

#### request.expected_incarnation

##### 名称

request.expected_incarnation

##### 类型

integer

##### 必填

false

##### 默认值

无

##### 行为与约束

start 必填，1..9007199254740991，在 owner 线程原子检查目标世代。目标须 READY 且 VM 存在。

#### request.duration_ms

##### 名称

request.duration_ms

##### 类型

integer

##### 必填

false

##### 默认值

无

##### 行为与约束

start 必填，100..1000000 毫秒，单调时钟截止，不接受无限采集。

#### request.id

##### 名称

request.id

##### 类型

integer

##### 必填

false

##### 默认值

status 查询最近会话

##### 行为与约束

stop/result 必填，1..9007199254740991，精确绑定会话；过期或被新会话替换时报 PROFILE_NOT_FOUND。

#### request.function_metrics

##### 名称

request.function_metrics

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

#### 管理任务中开始短时采集，随后用返回ID查询

##### 标题

管理任务中开始短时采集，随后用返回ID查询

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local admin = require("ws.admin")
local info = assert(admin.status("project#3"))
local session = admin.profile({op="start",instance=info.name,expected_incarnation=info.incarnation,duration_ms=3000})
print(session.id)
-- 在后续管理请求中：
-- admin.profile({op="status",id=session.id})
-- admin.profile({op="result",id=session.id})
-- admin.profile({op="stop",id=session.id})
```

### 源码溯源

- `src/admin/runtime_adapter.inc`；SHA-256 `f8485934fc4d76b0d8cef659a207e40fc3b0d267b6144fc4dbd0d0214c5c45f4`；[实现归属](http://127.0.0.1:8770/p/ws/?node=admin)。


---

## admin.exec_file

实现状态：**implemented**；契约来源：`docs/api/data/admin.json`，条目 `admin-exec-file`。

### 名称

admin.exec_file

### 完整签名

admin.exec_file(instance_name, filename[, options]) -> result

### 分类

管理API

### 用途

可选地读取允许目录中的WS文件并在目标VM执行。

### 行为与约束

- 真实内置系统管理module ws.telnet_debug / ws.http_debug的VM由框架按可信来源自动取得ws.admin；不必再配置admin_modules。自定义管理module继续通过可信配置admin_modules的精确实例名单授权。仅同名、复制源码、package声明或module.load参数不能取得内置身份；未授权使用报ADMIN_FORBIDDEN。
- 所有接口在框架owner线程调用；exec/exec_file等待操作要求managed Task；即时接口不yield，仍受源码准备、关闭状态和测试副作用检查。生产测试文件与ws.test隔离继续有效。
- filename相对可信配置admin_script_root，默认配置文件目录；无配置系统启动时默认调用cwd。绝对路径也须实际位于该根内。只接受普通.ws文件，拒绝.test.ws/_test.ws/.gen.ws/package.wd、目录、越界和超64KiB文件。直接admin.exec可提交源码，不需配置或创建脚本文件。
- 读取一次后按封存字节编译和执行，参数/返回值/任务预算与admin.exec相同。脚本的require按目标module归属解析，不按脚本文件所在目录扩张权限。
- options.echo_print/expected_incarnation 与 admin.exec 一致：可选择终端回显并绑定预期 VM 世代；默认捕获而不回显。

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

#### filename

##### 名称

filename

##### 类型

string

##### 必填

true

##### 行为与约束

admin_script_root 允许目录内的 .ws 常规文件路径；拒绝测试/生成文件、package.wd、目录和越界路径。

#### options

##### 名称

options

##### 类型

table|nil

##### 必填

false

##### 行为与约束

与 admin.exec 相同的预算与回显字段；逐项默认值见 admin.exec 的 options.*。

##### 默认值

{}

### 返回值

#### result

##### 名称

result

##### 类型

table

##### 行为与约束

同admin.exec结果结构。

### 具体示例

#### 执行运维脚本

##### 标题

执行运维脚本

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local admin=require("ws.admin")
local result=admin.exec_file("room#7","scripts/check_room.ws")
print(result.output)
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


