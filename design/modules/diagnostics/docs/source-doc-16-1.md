> 来源 `docs/design/ws_performance_tools_design.md`；SHA-256 `b634e693b63f3617e94ed69ef15732e17634085cf4d1b295259dd5b9447ab205`；同步 2026-12-04。以下保留仓库原文，设计目标/历史时间/旧待办不代表当前已实现状态。相对链接按原仓库位置解释；当前完整能力通过实现树查询。

# ws 性能测试、剖析与报告工具设计

状态：基准、可选报告和首轮 profiler 已实现。本文扩展 [业务测试框架设计](ws_test_framework_design.md)；当前可调用接口以 [诊断 API](docs/api/index.html#system-diagnostics) 与 [测试 API](docs/api/index.html#system-testing) 为准。

| 当前状态 | 范围 |
| --- | --- |
| 已实现 | `ws bench/test.bench`、micro/RPC 闭环、预热与独立 repetitions、显式 HTML/JSON 报告 |
| 已实现 | runtime 运行片段/事件、Lua 指令采样火焰图、逐次调用与1秒窗口 mean/P50/P95曲线、speedscope/Chrome trace 有界导出 |
| 已实现 | `--admin-socket` 与 `ws monitor` 本地在线采集，限时、慢函数筛选和 CPU/RSS/collector 内存 guard；默认不写报告 |
| 已实现 | `ws report` 只读摘要/显式重渲染、至少3独立 repetition 的保守基线对比与 micro ns/op 双阈值门禁；清单 seed 初始化/记录 |
| 尚未实现 | 高样本尾部分位原生聚合、全量任务/MQ等待仪表盘、分配/GC暂停归因、开环、外部NIO驱动、原生CPU采样器、高级统计置信区间 |

正文描述完整目标；容量/导出上限等以当前 HTML API 为准。首轮内部缓冲和导出采用更小固定上限，超出明确 PARTIAL，不承诺已经落盘保存全部原始事件。

窗口 P99 需要每窗至少1000个完整调用，而当前导出最多256条 invocation，因此当前配置下不显示该分位曲线；不能因为UI有选项就声称已有足够尾部样本。在线 RSS/profile 内存告警时，先释放 collector 并返回标明 `snapshot_omitted_for_memory=true` 的小 PARTIAL 结果，省略大快照以减少服务内存压力。

## 1. 总体方案

性能工具复用测试框架的计划准备、目录归属、真实 VM/调度器、fixture、父进程 watchdog、隔离目录和结果协议，仍只发布一个 `ws` 可执行文件。

| 能力 | 回答的问题 | 入口与产物 |
| --- | --- | --- |
| 正确性测试 | 结果是否正确，异常和资源是否处理完整 | `ws test`，终端、JSON、HTML，后续 JUnit |
| 基准测试 | 某个操作消耗多少时间、能完成多少次 | `ws bench`，原始重复实验结果、ns/op、ops/s |
| RPC 压力场景 | 并发、MQ、背压如何影响吞吐和尾延迟 | benchmark 的 RPC 场景，延迟分布、错误率、队列曲线 |
| 运行时 trace | 任务在执行、排队还是等待，RPC 时间花在哪里 | task/queue/call 状态时间线 |
| Lua 热点采样 | 哪些可见 Lua 栈出现得最多 | Lua 指令采样火焰图、栈排行 |
| 详细调用跟踪 | 某函数每次调用耗时如何变化 | 函数调用记录、耗时曲线、调用时间线 |
| 报告与对比 | 哪些变慢了，数据是否可信 | 离线 HTML、版本化 JSON、基线对比和 CI 状态 |

正常性能比较关闭 profiler；需要定位原因时，另跑相同场景的诊断轮。两类结果分开保存，不能用开启详细跟踪后的耗时冒充业务基线。

首版只覆盖测试启动的受监管进程，不提供任意生产进程 attach。未来线上采集继续使用同一数据模型，但需单独实现会话控制和资源预算。

## 2. 时间与指标必须有清楚的含义

当前调度器在 `lua_resume` 周围有明确的任务运行边界，但 `clock_ms()` 只有毫秒分辨率。新增统一的单调纳秒时钟用于观测；超时与观测使用同一单调时钟域，原有超时 API 仍以毫秒表示。

| 指标 | 定义与限制 |
| --- | --- |
| 操作 elapsed | 单次操作开始到完成的单调时间；可包含 RPC、sleep、排队和调度等待 |
| task on-worker elapsed | 各次 resume 到 yield/结束片段的墙钟时长之和；包含原生阻塞和 OS 抢占，不能命名为 CPU 时间 |
| worker thread CPU | 真实 worker 线程 CPU 时钟差；平台不支持时为 unavailable，不能用 elapsed 代替 |
| task READY wait | task 已可运行到下一次实际 resume 的等待 |
| task suspended wait | 按 RPC、sleep 等原因分段记录的挂起时间 |
| MQ queue wait | 消息入队到实际领取的时间；group MQ、instance MQ 分段记录，避免重复累计 |
| RPC client latency | 调用开始到结果交付调用者；包含路由、编解码、队列、处理和恢复等待 |
| RPC handler elapsed | handler 开始到结束；handler 自己也可能挂起，不能直接当作 handler CPU |
| 请求吞吐 | 明确时间窗口内成功完成数/窗口时长；发送数、接纳数、错误数另列 |

task 的完整状态区间可用于时间分解；CPU 与 elapsed 是不同维度，不能相加。函数 inclusive 时间、子函数时间和跨 module RPC 延迟会重叠，不能把它们简单累计成进程总耗时。

worker 总 CPU 不要求等于各 Lua 函数累计值：reply 编码、dispatch、任务创建、GC/close 和采集器可能位于 resume 片段外。保留 runtime、profiler 和 unattributed 类别，不强行分配给最后运行的 Lua 函数。

同进程 trace 共用 epoch；跨进程保存 ClockDomain、ProcessID 和各自相对起点。没有时钟同步就不拼接为精确的跨进程时间线。内部 ns 是存储单位，报告同时记录时钟分辨率和测量开销，不宣称具有纳秒级准确度。

## 3. 基准测试的隔离与执行模型

正确性测试仍然每 case 一个进程。benchmark 改为**每个 repetition 一个进程，同一 repetition 内多次调用**，避免把启动进程、捕获源码和创建 VM 的成本混进每次函数耗时。

```text
独立 repetition 进程
  → fixture READY / before_each
  → warmup
  → micro 模式批量大小校准
  → measurement
  → after_each / defer / drain / 泄漏检查 / 关闭
```

拟议默认：warmup 1000ms、measurement 3000ms、5 个独立 repetitions、正常业务 GC。冷启动另建场景，不与稳态数字混合。每个 repetition 重新准备数据和 VM；warmup 与 measurement 内允许缓存和业务状态自然演进。

- setup、warmup、校准、measurement、cleanup 分别记录时长。执行硬期限覆盖全部阶段；benchmark 不继承正确性 case 的默认 5000ms 来截断合法的测量轮。
- repetition 的执行预算默认 `warmup_ms + measure_ms + 5000ms`，额外 5000ms 包含 setup、校准和有限收尾等待；boot、cleanup 沿用各自独立预算。达到预算仍在执行的单次操作由 watchdog 兜底。
- 超短同步函数采用自适应 batch：按一批调用的时间计算平均 ns/op，保存 batch_size、batch 数和成功操作数。batch 均值分布不能标成逐次调用 P95/P99。
- batch 目标时长不超过 10ms，单次操作更长时退化为单次 batch；每批之间由 runner 合作式让出调度，操作本身仍禁止挂起。ns/op 使用计时批次累计时长，ops/s 使用实际测量阶段时长并包含批间调度，二者分母不同。最后一批跨过目标时刻时使用实际时长，不能多计完成数却仍除以固定 3000ms。
- 每个 benchmark 函数调用默认代表一个业务操作。首版不接受任意手工填写的“已完成操作数”；需要多个元素的批处理场景按“批”计量，额外元素吞吐另注明数据集大小。
- 每次调用的返回值由有界 sink 消费，不累积保存所有对象。空循环/harness 开销独立记录，不直接相减后把负数钳成零。
- 输入生成、状态重置、断言和日志若放在计时函数内，其成本就计入结果。需要排除的准备放在 setup，不能隐藏每次操作实际上必需的工作。
- 默认不停止 GC、不强制清空业务缓存。改变 GC/日志策略属于不同场景，必须进入结果指纹。
- warmup 发起的异步请求必须先有界 drain，再重置测量计数，避免把预热的完成结果计入 measurement。warmup drain 和最终请求收尾计入执行预算，不能无限等待。

独立 repetitions 报告中位数、范围和原始值。一次进程内的一百万次调用不是一百万份独立实验。预热和多次运行的设计也可对照 [Google Benchmark 官方指南](https://google.github.io/benchmark/user_guide.html)，ws 的默认值以本文为准。

## 4. 开发者编写方式

复用 `ws.test`，增加 `test.bench(name, fn, options)`，不用再引入一套 Lua 测试库。suite 可包含 `cases`、`benchmarks` 或两者，至少一项非空；这是对原测试设计中 cases 必填约定的扩展。

```lua
local test = require "ws.test"

return test.suite {
    name = "订单价格",
    before_each = function(t)
        t.subject = require "pricing"
        t:eq(t.subject.price(7), 12) -- setup 中检查基本结果，不计入稳态耗时
    end,
    benchmarks = {
        test.bench("计算单价", function(t)
            return t.subject.price(7)
        end, {
            kind = "micro",
            warmup_ms = 1000,
            measure_ms = 3000,
            repeats = 5,
        }),
    },
}
```

提案约定：

| 字段/行为 | 语义 |
| --- | --- |
| `kind="micro"` | 默认值；同步短操作，不允许 yield 或启动异步工作。计时函数中的 call/sleep/send/spawn_child/start/spawn、启动 watcher 等操作由 C 层拒绝；异步场景使用 rpc |
| `kind="rpc"` | 真实 managed task 中执行，可使用 call/sleep；`concurrency` 默认 1，表示并发在途操作数，不是 OS 线程数 |
| `warmup_ms` | 非负整数毫秒，默认 1000；0 显式表示不预热 |
| `measure_ms` | 正整数毫秒，默认 3000；停止接纳新操作后仍需有界 drain |
| `repeats` | 正整数，默认 5；每个 repetition 独立进程 |
| `before_each/after_each/defer` | 对每个 benchmark repetition 执行一次，不是每次计时调用执行一次 |
| mock/owner/fixture | 与对应 unit/integration suite 相同；依赖替身不能绕过 module 边界 |
| 错误与断言 | warmup、measurement、后台任务和清理错误均保留；有错误的实验不能仅因输出了吞吐数字就算成功 |

`ws test` 只执行 cases，`ws bench` 只执行 benchmarks。benchmark ID 为 `相对测试路径::bench::名称`。RPC benchmark 可以在 integration suite 内使用相同的 fixture 装配配置；其 fn 返回后才算完成一次操作，不能 fire-and-forget 后把入队成功当成处理成功。

测量驱动不得通过普通 coroutine 伪装 managed task；micro 的禁止 yield/异步副作用检查与 RPC 的调度接入均在 C 层实现，setup 不受 micro 计时函数的这项限制。纯入队成本以后可增加独立模式，不混进默认 micro。t 上的测试断言、defer 等沿用原有规则。

## 5. RPC 压力测试与过载行为

第一阶段支持固定并发的闭环场景：每个驱动任务完成一次请求后再发下一次，测量实际 MQ/RPC、容量限制、背压和错误。明确记录请求参数大小、精确目标/组路由、实例数、路由策略及 consumer 模式。

当前 ws 只有一个 worker，内部 driver 也占用同一 worker。报告必须标注 `load_generator=shared-worker`，结果表示这个部署和驱动组合的能力。当前尚无外部 NIO 请求入口，不能宣称已经具备独立网络压测或已经测得排除驱动成本的服务器上限。

后续开环场景按计划到达率发请求，分别记录：

- `planned_start`、`actual_send`、`complete`，据此得到生成器落后、实际请求延迟和从计划时刻计算的端到端延迟。
- planned、sent、accepted、success、error、timeout、rejected、not_sent、inflight；无法发出的到达不能静默省略。
- 队列/在途上限和 overload 策略；上限达到后的拒绝或不发送也要计数，不用无限积压掩盖过载。

闭环结果不能当作恒定到达率下的尾延迟结论。开环计量需防止 coordinated omission，参考 [wrk2 原作者说明](https://github.com/giltene/wrk2)。未来 NIO 就绪后再加入独立负载进程。

测量窗口内停止发起新请求后有界 drain：报告窗口内成功吞吐，以及整批已发请求的最终状态。late completion 单列，不能把 drain 期间完成数算进窗口却仍用原来的窗口时长作分母。成功延迟、超时下界和其他失败分别展示；超时样本不伪造为正常完成耗时。

## 6. 三层性能采集

### 6.1 运行时 trace

在任务创建、READY、resume/yield/finish、消息入队/领取、RPC 发起/结算/恢复、sleep 和 module 生命周期变化处打点。记录真实 OS thread、worker、module 精确实例名、incarnation、CoroutineID、TaskID、CaseID、CallID、MessageID 和父原因链。

trace 对应实际状态，不把挂起协程画成持续占用线程。RPC client/server 使用关联 flow 展示，不把跨 module 调用伪装成同 VM 的 Lua 调用栈。

首版记录运行片段与基本内存计数。Lua heap 当前值、OS 提供的进程 RSS/峰值、shared 当前/保留版本字节和 profiler 自身内存分开；缺少平台数据就标 unavailable。采样峰值不能冒充精确峰值。

分配次数/分配字节需要 allocator 观测；完整 GC 暂停归因需要额外 VM 接点。没有这些接点时，不从 hook 间隔推算“GC 暂停”。allocator/native 内存归因作为后续独立采集器，不默认加入无 profiler 的基线。

### 6.2 Lua 指令采样与火焰图

在 C 层使用 `lua_sethook` COUNT 事件，在执行线程的安全点通过 `lua_getstack/lua_getinfo` 读取可见栈。拟议默认每 10000 条 Lua 指令取样，报告实际间隔、样本数和截断数。

COUNT 以 Lua 指令为触发依据；它不能完整观察长 C 调用、原生阻塞或 GC 内部。该图明确命名为**Lua 指令采样火焰图**，单位为样本/估计 Lua 指令权重，不标成等时间 CPU 火焰图。依据见 [Lua 官方 hook 定义](https://www.lua.org/manual/5.5/manual.html#lua_sethook)。

火焰图回答累计栈权重在哪些路径；横向宽度不表示时间先后。报告同时提供按时间排序的样本视图，但样本之间不可见的区间标为未观测，不按相邻样本时间差全量归给某个 Lua 函数。

真实原生 CPU 栈另设平台适配器，后续可接 Linux perf、macOS Instruments 等平台工具。初版不承诺 Lua 与原生栈可以无损拼接；采集权限、符号和时钟不足时保留独立视图。

### 6.3 详细调用跟踪与函数耗时曲线

显式开启 CALL/RET/TAILCALL 跟踪，结合统一 CoroutineSwitch 和 task resume/yield 维护每个 coroutine 的 activation 状态，生成调用次数、inclusive/self on-worker 时间、调用 elapsed，以及可获得的 CPU 分段。详细模式开销更高，必须标识为诊断结果。

- 递归调用使用独立 activation；同名函数的多个闭包不靠显示名称区分。
- 尾调用替换单独结算，不假设每个 CALL 都有一一对应的 RET；可见栈也不能恢复已被尾调用抹除的历史 caller。首版把物理帧在替换点终止并标 `tail_replaced`，例如 `return g()` 的原帧时长不包含 g 后续运行，不能冒充原函数的逻辑完成耗时或进入普通完成调用分位数。逻辑 tail-chain span 后续另做。
- yield 保留逻辑 activation，恢复后继续累计运行片段，挂起时间单列。
- 错误展开、pcall 捕获、强制关闭和观测开始前已存在的帧需要在可见安全点重新对齐；无法确定结束边界的帧标记 partial/incomplete，不纳入完整调用分位数。
- Lua C hook 只提供边界，不能穿透任意 C 函数内部；C 入口、未符号化原生区间保持明确标签。

函数耗时曲线至少包含三种视图：

1. 逐次调用散点：横轴调用开始时间，纵轴 elapsed/on-worker/可用 CPU，点击可看具体 activation。
2. 时间窗口曲线：默认按完成时刻归入 1 秒窗口，统计 count、mean、P50/P95/P99；用户可调整窗口。
3. 调用时间线：显示长调用横跨多个窗口的完整 span、其中的运行与等待片段。

空窗口显示无数据。分位数同时显示样本数，默认少于 1000 个完整样本不显示 P99；超过门槛也不等于尾部估计已经稳定。未完成、超时和丢失记录单列，不能当作 0ms。函数逐次耗时不能从稀疏采样栈倒推出。

## 7. 采集接入、身份与边界

hook 由框架统一管理，不向业务开放 debug 库。Lua 当前每个 coroutine 只有一个 hook 配置，未来 coverage/debugger 应通过内部 hook multiplexer 组合，不能相互覆盖。

Lua 5.5.1 的新 coroutine 会复制创建者 hook；已有 coroutine 不会因为主状态设置 hook 而自动更新。因此必须登记所有 managed task、普通 coroutine.create/wrap、以及新建/重启 VM，统一安装和卸载。普通 coroutine 使用 CoroutineID 和实际执行归属关联，不伪造 TaskID，不长期保存可能失效的 Task 指针。

统一 CoroutineSwitch 还需观察普通 coroutine 的 resume/wrap/yield/close；只包住现有 coroutine.resume 不足以覆盖 wrap 内部的 resume。嵌套普通 coroutine 时，父 coroutine 暂停执行，task 总运行片段包含子执行，但 coroutine/activation 子层按父子关系去重。无法观察的切换标为 unknown，不能将父子时长和 CPU 重复归因。CPU 观测本身包含测量扰动，不能宣称已经精确扣除 hook 开销。

hook 内不执行用户 Lua、不读业务局部变量/参数、不调用元方法、不打印日志、不做同步磁盘输出。不从信号处理函数或另一线程并发读取 Lua 栈。worker 在安全点写入预分配有界缓冲，批量排出到 artifact；符号渲染和 HTML 生成在离线阶段完成。

拟议函数键包含构建指纹、源码摘要、source tag、定义范围和可获得的内部序号。标准公共 C API 不能稳定给出源码内 prototype 序号；首版以源码/范围分组并保存会话内弱关联的 closure ID，无法唯一识别的情况保留为未知/分组，不伪造持久 FunctionID。以后有编译元数据再补充序号；activation ID 始终独立。

source tag 必须经 loader 登记映射为稳定的 source_root 相对路径、owner 和摘要。当前 `@ws:<loader地址>:<路径>` 原始标签只作会话内来源映射，不能作为跨运行身份；内置脚本保留独立 builtin 来源。

未来热更新接入 FunctionID、CodeVersion/PublicationID，报告默认分版本查看，可显式比较。profiler 只保存有界符号元数据和身份，不强持 Lua 闭包或旧版本对象，避免妨碍热更回收。当前真实 VM 热更新尚未实现，相关图表属于后续能力。

## 8. 容量、采集完整性与扰动

拟议默认：每 worker 原始缓冲 16MiB、最大栈深 128、最多 100000 个符号、一次会话 60 秒、单次诊断 artifact 128MiB。缓冲与符号表分配均受独立预算控制；超限停止或丢弃采集，业务处理不等待无限扩容。

必须报告：采集模式/参数、有效时段、样本/事件总数、dropped、截断栈、未闭合 activation、符号溢出、停止原因和时钟信息。格式损坏或结构不完整的 trace 不尝试修成“完整精确”的调用树。可导出的已验证片段仍保留，但标记 partial。

原始数据与最终控制结果使用不同通道，采集文件有长度/版本/完整性标记。父进程继续消费日志和数据，达到保留上限后也不能因管道堵塞使被测进程挂起。进程被 watchdog 杀死时保留已有片段，不能产生 PASS 报告。

报告列出 profiler 自身内存和开关对照成本。没有测量前不宣称固定百分比开销；不同场景分别对比 disabled、runtime trace、Lua samples、calls 模式。

## 9. 报告与标准导出

完整目标的报告目录布局如下；`<run-id>` 仅表示用户可自己选择的目录名，不是当前命令自动附加。当前首轮产物为显式 DIR 下的总览与 cases 子目录，具体文件名见 HTML API。

```text
build/test-results/<run-id>/
  index.html                 # 离线总报告
  summary.json               # 版本化机器报告
  cases/                     # 正确性结果、阶段、失败、泄漏、日志
  benchmarks/                # 每个 repetition 的结果和有界图表数据
  profiles/                  # 原始 trace、符号与完整性信息
  exports/
    lua.speedscope.json
    runtime.trace.json
  assets/                    # 本地脚本、样式，不使用 CDN
```

HTML 按运行 → module → 测试/benchmark → 函数逐级筛选，仅加载当前视图。默认包含：

| 页面 | 内容 |
| --- | --- |
| 总览 | 正确性状态、性能结果、环境、基线变化、采集完整性 |
| 测试详情 | 失败位置、原始/清理错误、阶段耗时、资源与日志 |
| benchmark | 独立 repetitions、ns/op、吞吐、延迟分布、失败率 |
| 函数分析 | inclusive/self 排行、Lua 火焰图、逐次耗时和窗口曲线 |
| 运行时 | module/协程时间线、RPC flow、MQ/READY 等待、内存曲线 |
| 对比 | 同场景的绝对差、百分比、分散程度及不可比原因 |

HTML 可直接离线打开，不通过 file:// fetch 自动装载 JSON。生成时把有界摘要及当前视图所需索引编入本地资源；大型原始数据通过显式文件选择或外部查看器打开。图表降采样要保留 count/min/max 和原始分位信息，不能把窗口 P99 再取平均冒充整体 P99。

首版支持两种标准导出：

- **speedscope**：Lua 样本导出 sampled profile，`samples` 与 `weights` 一一对应，使用 `none` 单位并在名称/元数据声明指令样本，不能虚填 milliseconds。详细调用若导出 evented，必须转换到明确的累计运行坐标、保证 O/C 栈平衡，等待时间仍在 trace 中查看。参考 [官方类型定义](https://github.com/jlfwong/speedscope/blob/main/src/lib/file-format-spec.ts) 与 [JSON Schema](https://www.speedscope.app/file-format-schema.json)。
- **Perfetto**：先导出兼容的 Chrome Trace JSON。内部相对 ns 转为格式要求的微秒；真实 OS thread track 与标明 synthetic 的 coroutine 逻辑 track 分开，pid/tid 做映射并保留真实 ID 元数据。RPC 用 flow 关联，非嵌套异步 span 不硬塞进线程嵌套栈。参考 [Perfetto 官方格式说明](https://perfetto.dev/docs/getting-started/other-formats)。

标准导出是兼容能力，内置 HTML 仍须支持基本图表，用户不必连接在线查看器。外部工具可选，版本和格式能力在导出器中锁定并用 fixture 验证。

## 10. 基线对比与 CI

每份结果记录：ws/Lua 版本与构建指纹、源码/清单/数据集摘要、编译优化与 sanitizer 状态、OS/架构/CPU、worker 与实例数、GC/日志策略、输入大小、seed、负载模型、计时方式及 profiler 配置。

场景定义、数据、环境和测量方式一致时才自动比较；本次显式选择的业务源码或 ws/Lua 实现版本可以作为被比较变量，必须标明，不能因目标版本变化就拒绝一切升级比较。缺少关键元数据、平台不同、profiler 配置不同或样本不足时输出 `INCONCLUSIVE/NOT_COMPARABLE`，不能标成性能 PASS。改变编译/GC 等因素的对照实验需显式声明，并保留混杂因素提示。

性能门禁由项目显式配置指标、绝对预算、相对回归阈值、最少独立 repetitions、错误率预算和噪声要求。相对与绝对回归差同时超过门槛且证据充分才触发回归失败；绝对 SLO 预算独立校验。噪声较大的共享 CI 默认仅告警，正式门禁优先在固定执行环境中运行。

不自动套用未定义阈值，不因一次最快结果就判定优化。对比保留各 repetition 数据和分散程度；高级置信区间/统计检验后续加入，不能对相关调用样本直接假设独立。

状态分维度保存：correctness、measurement、profile_integrity、comparison。测试错误、请求失败、采集失败、报告损坏和性能回归分别显示。JUnit 后续承载测试结果，详细性能结果使用 JSON/HTML，不能把性能数字塞进普通测试耗时字段后丢失语义。

## 11. 命令与后续扩展

```sh
ws test --config ws.test.lua --report-dir build/test-results
ws bench --config ws.test.lua --filter 'order/tests/*::bench::*'
ws test --config ws.test.lua --profile lua-samples --report-dir build/diagnostic
ws test --config ws.test.lua --profile calls --profile-filter 'order/pricing.lua:*'
ws bench --config ws.test.lua --profile lua-samples --report-dir build/bench-diagnostic
ws report build/bench-current --baseline build/bench-baseline
ws report build/bench-current --baseline build/bench-baseline --report-dir build/bench-compare
```

`ws test`、`ws bench` 均支持 `--profile`，取 `runtime`、`lua-samples`、`calls`，默认关闭；后两者附带必要的 runtime 边界信息。`--profile-filter` 匹配 `source_root相对路径:定义行` 的 glob，只缩减保留的数据，不保证消除所有 hook 调用开销。未采集的图显示“未采集”，不能显示成零耗时。

`ws test/ws bench/ws monitor/ws report` 默认不生成报告文件；显式 `--report-dir DIR` 才直接写 `DIR/index.html`、`DIR/summary.json` 和相关产物，不添加 run-id 子目录。`ws report` 已支持目录或 JSON 输入，严格按数据解析，不执行业务 Lua。最小门禁用 `--max-regression-percent` 与 `--min-regression-ns` 同时限定 micro ns/op；RPC不能套用该ns门禁。未配置门槛只COMPARABLE，环境/场景/数据/样本或噪声不满足则INCONCLUSIVE返回3。`--compare-variable runtime` 显式允许比较实现升级，默认code要求相同ws二进制。

新增命令沿用 0 成功、1 测试/测量失败或已确认回归、2 参数/基础设施错误。明确请求门禁比较但结果不足时返回 3，防止 CI 把不确定结果当绿；未请求比较的成功测量标为 MEASURED，而不是“性能达标”。

达到约定采集容量后得到可用片段，可保留 correctness=PASS、profile_integrity=PARTIAL 并显眼提示，默认不把业务断言改为失败。`--require-complete-profile` 显式要求完整采集，此时 PARTIAL 返回 3；采集文件 I/O/协议损坏属于基础设施错误，返回 2。退出状态有多项问题时优先级为 2、1、3、0，所有分维度结果仍保留，不能用一个退出码覆盖细节。

## 12. 实施顺序与验收

| 阶段 | 交付 |
| --- | --- |
| T1 | 完成原测试框架 P1/P2，并增加离线正确性 HTML；建立共用结果 schema、artifact 和时钟接口 |
| B1 | `test.bench/ws bench`，micro + 固定并发 RPC、预热/独立 repetitions、JSON/HTML、原始数据 |
| P1 | task/MQ/RPC trace、Lua 指令采样、火焰图、speedscope 与 Perfetto 导出 |
| P2 | 详细函数跟踪、逐次/窗口耗时曲线、递归/尾调用/错误展开处理、开关成本验证 |
| R1 | 基线对比、项目性能预算与门禁；随后补开环、独立 NIO 驱动、原生 profiler、分配/GC 分析 |

关键验收：

1. 已知同步/睡眠/RPC 场景的 elapsed、运行和等待分类正确，不把 sleep 算 CPU。
2. micro 的 batch 均值不产生伪造的单次调用 P99；RPC 完成数、错误数、超时、late completion 可核对。
3. 多个 module、普通/managed coroutine、递归、尾调用、pcall 错误、重启和关闭均不破坏 profile 结构；无法完整恢复的段明确标记。
4. 长 C 调用没有 Lua 指令样本时显示观测限制，不把相邻 Lua 样本当整段 CPU 归因。
5. 缓冲溢出、文件失败、日志洪水、进程崩溃和 watchdog 杀死均不阻塞测试命令、不产生假完整报告。
6. 离线 HTML 按视图加载；speedscope schema 与栈约束通过验证，Perfetto 可打开已知 trace 并正确展示运行/等待和 RPC flow。
7. 无 profiler 与各诊断模式分别测量开销；环境或样本不符时比较为不可比/不足，CI 不假绿。
8. profiler 结束后释放缓冲、符号和 hook，不遗留 Lua 闭包/旧版本强引用；未来热更前后按版本区分。

已实现基准命令、按需报告、首轮采集及本地在线控制，`docs/api/` 已按实际能力同步。表中后续阶段不因首轮交付而视为完成；继续新增 API 时仍须同步可查询 HTML 和导出覆盖检查。
