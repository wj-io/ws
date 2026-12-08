# Profiler、monitor 与离线报告：命令行

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws test --profile` — 按需采集测试/基准性能信息，默认关闭。（implemented）
- `ws --admin-socket` — 显式启用本地在线性能诊断控制入口。（implemented）
- `ws monitor` — 向已启用admin socket的正常运行进程请求有界采集。（implemented）
- `ws report` — 只读摘要、显式离线重渲染及保守性能基线比较。（implemented）

---

## ws test --profile

实现状态：**implemented**；契约来源：`docs/api/data/diagnostics.json`，条目 `profile-test-cli`。

### 名称

ws test --profile

### 完整签名

ws test|bench ... [--profile runtime|lua-samples|calls] [--profile-filter GLOB] [--require-complete-profile]

### 分类

命令行

### 用途

按需采集测试/基准性能信息，默认关闭。

### 行为与约束

- runtime记录协程运行片段及基本事件；lua-samples以每10000条Lua指令采样可见调用栈，生成指令样本火焰图；calls跟踪调用/返回/尾调用，输出完整调用的elapsed/on-worker/可用thread CPU数据和函数逐次耗时散点。
- 采集与报告是两个开关：仅--profile会在终端显示采集完整性，不写报告文件；同时显式--report-dir才保存HTML/JSON及speedscope、Chrome trace等导出。基准比较应关闭profiler，另跑诊断轮。
- Lua指令样本不是等时间CPU采样，长C调用、GC内部和挂起期间没有相同采样覆盖。不能从采样反推逐次调用耗时/P99。calls中的尾调用替换和不完整帧单列，不进入完整调用曲线。

### 参数

#### --profile MODE

##### 名称

--profile MODE

##### 类型

enum

##### 必填

false

##### 行为与约束

runtime/lua-samples/calls。

##### 默认值

关闭

#### --profile-filter GLOB

##### 名称

--profile-filter GLOB

##### 类型

string

##### 必填

false

##### 行为与约束

匹配规范化source_root相对路径:定义行；只减少保留数据，不保证消除所有hook开销。

##### 默认值

不筛选

#### --require-complete-profile

##### 名称

--require-complete-profile

##### 类型

flag

##### 必填

false

##### 行为与约束

需配合--profile，要求完整采集；PARTIAL不可当成功。

##### 默认值

允许明确标记的PARTIAL

#### --report-dir DIR

##### 名称

--report-dir DIR

##### 类型

path

##### 必填

false

##### 行为与约束

显式保存报告与导出；未指定则只显示终端摘要。

##### 默认值

不写文件

### 返回值

#### profile.status

##### 名称

profile.status

##### 类型

"COMPLETE" | "PARTIAL"

##### 行为与约束

容量、导出截断、未跟踪切换等使结果PARTIAL；不自动修改业务断言结果。

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

测试/测量状态沿用0/1/2；显式require-complete且采集PARTIAL返回3，已有业务/基础设施失败仍优先非零。

### 失败方式

#### INVALID_PROFILE_MODE / invalid --profile

##### 错误码/代码

INVALID_PROFILE_MODE / invalid --profile

##### 行为与约束

无效模式或附属选项未指定profile。

#### PARTIAL

##### 错误码/代码

PARTIAL

##### 行为与约束

有界采集/导出不完整，保留原因和计数。

### 限制与注意

- 当前没有原生C栈CPU采样器、覆盖率或分配/GC暂停全归因。calls图可切换逐次/1秒窗口mean/P50/P95；P99要求每窗1000样本，当前256条导出上限下不足则不画。
- 生产普通执行器与测试执行器分别编译；生产不会提供ws.test或每case状态。线上采集走显式admin socket，见ws monitor。

### 具体示例

#### 测试性能采集

##### 标题

测试性能采集

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" test --config examples/testing/ws.tests.ws --profile lua-samples
# 显式保存火焰图/函数曲线等报告
"$WS" test --config examples/testing/ws.tests.ws --profile calls --report-dir build/calls-report
```

### 实现状态

implemented

### 实现来源

src/testing/runner.c

### 适用语言/范围

Shell

### 源码溯源

- `src/testing/runner.c`；SHA-256 `163cc77c506891d36ceacc45f3c464e95a06d1dacc93b1981eaecf2a9726a3b2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=testing)。


---

## ws --admin-socket

实现状态：**implemented**；契约来源：`docs/api/data/diagnostics.json`，条目 `monitor-enable`。

### 名称

ws --admin-socket

### 完整签名

ws [--admin-socket PATH] [--max-steps N] CONFIG.ws|CONFIG.lua

### 分类

命令行

### 用途

显式启用本地在线性能诊断控制入口。

### 行为与约束

- 未设置--admin-socket时不创建监听socket，也不安装用于在线控制的COUNT hook。设置后在owner线程的scheduler/指令安全点轮询控制请求，最多 8 个有界客户端，并且只允许一个 active collector；不提供日志管理协议。
- socket创建为0600，拒绝覆盖任何已存在路径。生产执行器始终不提供ws.test。线上控制与测试case状态分离，但启用admin后即使未采集也会增加控制轮询/COUNT安全点开销，应按实际业务测量。
- CPU长循环可在COUNT安全点处理控制；任意不可返回的C调用/原生阻塞期间无法响应启动或停止，也不能通过另一个线程并发读取Lua栈。入口不会把当前短生命周期执行器改造成NIO daemon。

### 参数

#### --admin-socket PATH

##### 名称

--admin-socket PATH

##### 类型

Unix socket path

##### 必填

false

##### 行为与约束

本地套接字路径，必须未存在且长度符合sockaddr_un.sun_path；相对启动目录。

##### 默认值

关闭在线控制

#### CONFIG.ws / CONFIG.lua

##### 名称

CONFIG.ws / CONFIG.lua

##### 类型

path

##### 必填

true

##### 行为与约束

正常业务启动配置。 支持可信WS配置单文件编译，兼容Lua文本；普通WS业务模块从源码透明准备缓存。

### 返回值

#### runtime

##### 名称

runtime

##### 类型

process

##### 行为与约束

业务运行语义不变，额外允许本地ws monitor控制会话；socket随owner退出回收。

### 失败方式

#### socket exists / bind / permissions

##### 错误码/代码

socket exists / bind / permissions

##### 行为与约束

无法安全创建admin socket，启动失败；不会删除用户已有文件。

### 限制与注意

- 同一UID可访问0600控制入口；当前仅本地Unix socket，不提供TCP监听。
- --max-steps仍是调度轮次预算，不抢占C；在线会话资源阈值只停止采集，不杀业务进程。

### 具体示例

#### 启用控制入口

##### 标题

启用控制入口

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" --admin-socket /tmp/ws-app.sock examples/monitoring/runtime.ws
```

### 实现状态

implemented

### 实现来源

src/main.c

### 适用语言/范围

Shell

### 源码溯源

- `src/main.c`；SHA-256 `e58d61e7d8f704d42afba9d400ada531a9c5a8cec7ca6311bc7a15331c418134`；[实现归属](http://127.0.0.1:8770/p/ws/?node=runtime)。


---

## ws monitor

实现状态：**implemented**；契约来源：`docs/api/data/diagnostics.json`，条目 `monitor-cli`。

### 名称

ws monitor

### 完整签名

ws monitor --socket PATH [--profile MODE] [--duration-ms N] [--slow-ms N] [--report-dir DIR] [resource limits]

### 分类

命令行

### 用途

向已启用admin socket的正常运行进程请求有界采集。

### 行为与约束

- 通过独立Unix socket协议请求采集并接收结果；默认只打印模式、完整性和停止原因，不写报告文件。显式--report-dir才在本地生成离线HTML/JSON。
- CPU/RSS阈值在采集前检查，已经超限则拒绝；采集中超限只终止诊断会话、保留partial结果，业务继续。CPU使用进程总CPU的500ms滚动观察窗，一个逻辑核满载为100%，多线程进程可超过100%。RSS为平台读取的当前驻留字节，不是Lua heap。
- collector为固定预分配C缓冲，须小于max-profile预算；此外每个客户端的 monitor 控制 Lua state 和响应分别有 4 MiB 上限，请求 8 KiB；最多 8 个客户端共享一个 collector。max-profile不是整个业务进程的内存配额，也不包括所有输出临时内存。
- RSS_LIMIT/PROFILE_MEMORY_LIMIT触发停采时优先降低服务内存：先分离并释放collector，再返回snapshot_omitted_for_memory=true的小PARTIAL结果，不在内存告警时构建大snapshot；慢函数列表/frames/trace此时可能缺失。

### 参数

#### --socket PATH

##### 名称

--socket PATH

##### 类型

Unix socket path

##### 必填

true

##### 行为与约束

正在运行ws的--admin-socket路径。

#### --profile MODE

##### 名称

--profile MODE

##### 类型

enum

##### 必填

false

##### 行为与约束

runtime/lua-samples/calls；指定--slow-ms且未显式profile时自动calls。

##### 默认值

lua-samples

#### --duration-ms N

##### 名称

--duration-ms N

##### 类型

integer

##### 必填

false

##### 行为与约束

10..60000ms诊断时长，单调计时。

##### 默认值

1000

#### --slow-ms N

##### 名称

--slow-ms N

##### 类型

integer ms

##### 必填

false

##### 行为与约束

1..60000慢调用阈值；未显式profile时自动calls，显式非calls报参数错误。输出已导出符号中Top20，完整max_complete_ns与不完整max_incomplete_ns分开，不按累计耗时判慢。

##### 默认值

不筛慢函数

#### --profile-filter GLOB

##### 名称

--profile-filter GLOB

##### 类型

string

##### 必填

false

##### 行为与约束

source_root相对路径:定义行，最长767字节。

##### 默认值

不筛选

#### --report-dir DIR

##### 名称

--report-dir DIR

##### 类型

path

##### 必填

false

##### 行为与约束

显式生成离线报告目录；省略时只把摘要输出到终端。

##### 默认值

不生成

#### --require-complete-profile

##### 名称

--require-complete-profile

##### 类型

flag

##### 必填

false

##### 行为与约束

PARTIAL结果不可返回成功。

##### 默认值

允许PARTIAL并提示

#### --max-cpu-percent N

##### 名称

--max-cpu-percent N

##### 类型

finite number

##### 必填

false

##### 行为与约束

0..100000，进程总CPU；0关闭阈值。

##### 默认值

0

#### --max-rss-mb N

##### 名称

--max-rss-mb N

##### 类型

integer MiB

##### 必填

false

##### 行为与约束

0..1048576，当前进程RSS；0关闭。

##### 默认值

0

#### --max-profile-mb N

##### 名称

--max-profile-mb N

##### 类型

integer MiB

##### 必填

false

##### 行为与约束

1..16，collector固定分配上限，采集前校验。

##### 默认值

16

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

0：获得可用结果（可明确PARTIAL）；2：CLI/传输/协议/报告错误；3：CPU/RSS/profile memory拒绝，或require-complete未满足。

#### stop_reason

##### 名称

stop_reason

##### 类型

string

##### 行为与约束

完成、断开、CPU_LIMIT、RSS_LIMIT等实际停止原因。

#### profile.slow_threshold_ms

##### 名称

profile.slow_threshold_ms

##### 类型

integer ms

##### 行为与约束

--slow-ms阈值。

#### profile.slow_functions

##### 名称

profile.slow_functions

##### 类型

array ≤20

##### 行为与约束

保留符号中的慢函数Top20，name/file/line、max_complete_ns、max_incomplete_ns及说明；不保证全程序未保留符号排名。

### 失败方式

#### CPU_LIMIT / RSS_LIMIT

##### 错误码/代码

CPU_LIMIT / RSS_LIMIT

##### 行为与约束

采前超限拒绝，采中超限停止会话；不杀服务。

#### PROFILE_MEMORY_LIMIT

##### 错误码/代码

PROFILE_MEMORY_LIMIT

##### 行为与约束

固定collector分配超过允许值，采前拒绝。

#### protocol/transport timeout

##### 错误码/代码

protocol/transport timeout

##### 行为与约束

服务退出或C阻塞无法处理安全点等，客户端有界等待后返回错误。

#### ADMIN_BUSY

##### 错误码/代码

ADMIN_BUSY

##### 行为与约束

另一个性能采集正在进行，当前请求拒绝且不影响已有采集。

### 限制与注意

- --help/-h列出子命令选项；默认资源阈值CPU/RSS关闭，可按部署显式设置。
- COMPLETE仅表示本采集器/导出范围完整，不表示任意原生C栈已被观察。

### 具体示例

#### 按需采集与报告

##### 标题

按需采集与报告

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" monitor --socket /tmp/ws-app.sock --duration-ms 1000
"$WS" monitor --socket /tmp/ws-app.sock --profile calls \
  --max-cpu-percent 90 --max-rss-mb 512 --max-profile-mb 16 \
  --report-dir build/online-profile
```

#### 查找慢函数

##### 标题

查找慢函数

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" monitor --socket /tmp/ws-app.sock --slow-ms 10 --duration-ms 1000
# 自动calls；如需保存再加--report-dir build/slow-profile
```

### 实现状态

implemented

### 实现来源

src/diagnostics/monitor.c

### 适用语言/范围

Shell

### 源码溯源

- `src/diagnostics/monitor.c`；SHA-256 `11e93f893fff53d0fc5b07748e12e38abc9c3a65a01e87e32f490cc84b0c5f0a`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


---

## ws report

实现状态：**implemented**；契约来源：`docs/api/data/diagnostics.json`，条目 `report-cli`。

### 名称

ws report

### 完整签名

ws report RUN [--baseline BASE] [--report-dir DIR] [--compare-variable code|runtime] [--max-regression-percent N --min-regression-ns N]

### 分类

命令行

### 用途

只读摘要、显式离线重渲染及保守性能基线比较。

### 行为与约束

- RUN/BASE可为报告目录（读取summary.json）或JSON文件。只解析数据，不执行业务Lua。默认只输出终端摘要/比较，不写新文件；显式--report-dir才写新的HTML/JSON。不复制原case/profile目录；重渲染显示source_run，指向不存在或不安全URL的artifact不生成链接。
- 严格UTF-8 JSON：文件≤16MiB、单字符串≤4MiB、深度≤48、节点≤1000000；拒绝重复对象键、非有限数、非法转义和Lua源码。验证schema_version=1和最多10000条结果，不把数据当HTML或脚本执行。
- 按benchmark ID去掉repeat后缀分组，至少3次独立repetition，比较中位数与范围。环境OS/CPU/编译标志/worker/seed/GC日志策略一致且profile=off；场景、配置和fixture数据摘要一致才自动比较。缺失/不同数据、无基准或样本不足输出INCONCLUSIVE并返回3。
- 默认compare-variable=code只允许业务源码作为变化因素，ws/Lua/VM ABI、ws_binary_fingerprint（可执行文件）与wsio_binary_fingerprint（配套I/O动态库）的指纹需一致且可用；显式runtime允许这些实现指纹变化，但仍要求字段存在，其余环境/场景需一致。旧报告缺少库指纹时为INCONCLUSIVE。未配置门槛仅COMPARABLE，不宣称性能达标。
- 门禁必须同时给百分比和绝对ns门槛，目前仅micro ns/op。两种差值都严格超过预算且repetition范围未超过相应噪声预算才判REGRESSION；噪声过大或用ns门槛比较RPC为INCONCLUSIVE。原测试/测量错误仍失败，不被比较成功覆盖。

### 参数

#### RUN

##### 名称

RUN

##### 类型

path

##### 必填

true

##### 行为与约束

当前报告目录或summary.json。

#### --baseline BASE

##### 名称

--baseline BASE

##### 类型

path

##### 必填

false

##### 行为与约束

用于比较的基线报告目录或 summary.json；省略时只校验/摘要当前报告。

##### 默认值

仅校验/摘要

#### --report-dir DIR

##### 名称

--report-dir DIR

##### 类型

path

##### 必填

false

##### 行为与约束

显式输出重渲染/比较HTML及summary.json。

##### 默认值

只读，不写文件

#### --compare-variable code|runtime

##### 名称

--compare-variable code|runtime

##### 类型

enum

##### 必填

false

##### 行为与约束

code要求相同ws实现；runtime显式允许实现版本变化。

##### 默认值

code

#### --max-regression-percent N

##### 名称

--max-regression-percent N

##### 类型

finite number

##### 必填

false

##### 行为与约束

0..1e18百分比，必须与min-regression-ns及baseline同时使用。

##### 默认值

无门禁

#### --min-regression-ns N

##### 名称

--min-regression-ns N

##### 类型

finite number ns/op

##### 必填

false

##### 行为与约束

0..1e18绝对ns/op退化门槛，与百分比门槛共同生效。

##### 默认值

无门禁

### 返回值

#### comparison.status

##### 名称

comparison.status

##### 类型

string

##### 行为与约束

COMPARABLE / WITHIN_CONFIGURED_GATE / REGRESSION / INCONCLUSIVE / ERROR；无门槛不是性能PASS。

#### comparison.items

##### 名称

comparison.items

##### 类型

array

##### 行为与约束

每个benchmark的中位数/范围、绝对差、回归百分比、状态和不可比原因。

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

0校验/可比或在显式门槛内；1原结果失败或确认回归；2参数、JSON、schema、读写等错误；3不可比/样本或噪声证据不足。

#### summary.source_run

##### 名称

summary.source_run

##### 类型

string

##### 行为与约束

离线重渲染所读取的原报告位置；保留原目录以查看完整case/profile。

### 失败方式

#### REPORT_READ / REPORT_JSON / REPORT_SCHEMA

##### 错误码/代码

REPORT_READ / REPORT_JSON / REPORT_SCHEMA

##### 行为与约束

输入路径、大小、UTF-8/JSON/schema失败。

#### INCONCLUSIVE

##### 错误码/代码

INCONCLUSIVE

##### 行为与约束

不足3次独立repetition、缺元数据、环境/数据不同、profile开启、过大噪声或不支持的门禁指标。

#### REGRESSION

##### 错误码/代码

REGRESSION

##### 行为与约束

micro ns/op同时超过显式绝对与相对门槛。

### 限制与注意

- 首次要用ws bench --report-dir显式保存无profiler实验，才能作为以后baseline。
- 当前使用中位数/范围与保守噪声检查，不提供统计置信区间、自动硬件隔离或coordinated-omission修正。
- 报告环境中的wsio_binary_fingerprint与可执行文件指纹使用同一FNV-1a算法，对实际可执行文件相对lib目录中的库字节计算；读取失败记unavailable，不装载/执行原生库。发布包manifest另使用SHA-256完整性锁。

### 具体示例

#### 只读对比与显式门禁

##### 标题

只读对比与显式门禁

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" report build/bench-current --baseline build/bench-baseline
# 显式生成比较页
"$WS" report build/bench-current --baseline build/bench-baseline --report-dir build/compare
# 只有两个阈值都满足才确认micro回归
"$WS" report build/bench-current --baseline build/bench-baseline \
  --max-regression-percent 5 --min-regression-ns 100
```

### 实现状态

implemented

### 实现来源

src/diagnostics/report.c

### 适用语言/范围

Shell

### 源码溯源

- `src/diagnostics/report.c`；SHA-256 `1a922cae39f284cfee947cc64b4dc3c242b01e7ce51fcc945d3076a5ea0535aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


