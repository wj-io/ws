# Profiler、monitor 与离线报告：数据与语义

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ProfileResult` — 描述采集容量、完整性、函数身份和时间指标。（implemented）

---

## ProfileResult

实现状态：**implemented**；契约来源：`docs/api/data/diagnostics.json`，条目 `profile-data`。

### 名称

ProfileResult

### 完整签名

result.profile → ProfileResult

### 分类

数据与语义

### 用途

描述采集容量、完整性、函数身份和时间指标。

### 行为与约束

- elapsed是调用开始至结束的单调墙钟时间，可包含等待；on-worker是实际resume运行片段之和，也会包含原生阻塞和OS抢占；thread CPU仅在平台时钟支持时提供，含collector扰动，不能用elapsed冒充。父子函数inclusive值重叠，不能相加当进程总CPU。
- 函数按源码范围分组、ID仅在会话内有效，不强持Lua闭包/旧版本。递归activation独立。普通coroutine与managed task通过切换观察去重；无法观测的切换或溢出明确标记。
- 当前固定采集上限：同时登记256个coroutine（退役slot复用、ID单调增加），metadata历史环512条，深度128、4096 symbols、1024 samples、4096 invocation、4096 trace。控制协议导出最多512 frames、128 samples、256 invocation和256 trace；超出则export_truncated=true并PARTIAL。metadata淘汰也标PARTIAL，不承诺无限原始trace持久化。
- Web组合模式lua-samples-calls同时提供指令样本和函数聚合；function_metrics_available区分真实函数计数与仅采样模式。selected_cpu_ns是目标VM运行段的线程CPU差值，selected_running_ns为这些运行段的经过时间；都包含采集开销。frames新增entered_calls、self_cpu_ns、observed_self_cpu_ns，分别为实际观察到的进入事件、完整调用自身CPU、全部观察片段自身CPU。线程CPU不可用时不能把0显示为测得值。

### 参数

#### mode

##### 名称

mode

##### 类型

string

##### 必填

true

##### 行为与约束

runtime/lua-samples/calls。

#### status

##### 名称

status

##### 类型

string

##### 必填

true

##### 行为与约束

COMPLETE或PARTIAL。

#### thread_cpu_available

##### 名称

thread_cpu_available

##### 类型

boolean

##### 必填

true

##### 行为与约束

当前平台支持CLOCK_THREAD_CPUTIME_ID；false时CPU字段不可用。

#### count_interval

##### 名称

count_interval

##### 类型

integer

##### 必填

true

##### 行为与约束

指令采样间隔（以 Lua 指令计），当前固定 10000。

#### memory_bytes

##### 名称

memory_bytes

##### 类型

integer bytes

##### 必填

true

##### 行为与约束

固定collector C分配大小，不含输出Lua/报告内存。

#### dropped/truncated_stacks/incomplete/tail_replaced

##### 名称

dropped/truncated_stacks/incomplete/tail_replaced

##### 类型

integer

##### 必填

true

##### 行为与约束

丢弃、截断、未完整调用、尾调用替换数量。

#### export_truncated/export_*_limit

##### 名称

export_truncated/export_*_limit

##### 类型

boolean / integer

##### 必填

true

##### 行为与约束

导出是否截断及实际容量。

#### frames/invocations/traceEvents/speedscope

##### 名称

frames/invocations/traceEvents/speedscope

##### 类型

table

##### 必填

true

##### 行为与约束

有界符号、完整/不完整调用记录、Chrome事件及样本导出；不同模式可缺失部分字段。

#### frames[].max_ns

##### 名称

frames[].max_ns

##### 类型

integer ns

##### 必填

true

##### 行为与约束

完整调用的最大elapsed；不包括尾调用替换/不完整窗口。

#### frames[].max_incomplete_ns

##### 名称

frames[].max_incomplete_ns

##### 类型

integer ns

##### 必填

true

##### 行为与约束

尚未完成、异常或窗口结束时的最大已观测区间，不是完整调用耗时。

#### frames[].max_observed_ns

##### 名称

frames[].max_observed_ns

##### 类型

integer ns

##### 必填

true

##### 行为与约束

完整与不完整区间的最大观测值，不可当完整调用分位。

#### snapshot_omitted_for_memory

##### 名称

snapshot_omitted_for_memory

##### 类型

boolean

##### 必填

false

##### 行为与约束

在线RSS/profile内存告警时可为true：collector先释放，只返回小PARTIAL结果，省略frames/trace等大快照。

##### 默认值

false

#### function_metrics_available / thread_cpu_available

##### 名称

function_metrics_available / thread_cpu_available

##### 类型

boolean

##### 必填

true

##### 行为与约束

函数调用指标与线程CPU时钟是否有效，false时相关0不能当已采集值。

#### selected_cpu_ns / selected_running_ns

##### 名称

selected_cpu_ns / selected_running_ns

##### 类型

integer ns

##### 必填

true

##### 行为与约束

被选VM运行段CPU与经过时间，跨coroutine不重复计数；CPU包括采集开销，不含原生后台线程。

#### frames[].entered_calls

##### 名称

frames[].entered_calls

##### 类型

integer

##### 必填

true

##### 行为与约束

实际观察到的调用进入事件数，包含尾调用；区别于calls包含边界恢复的激活数。仅函数hook模式有效。

#### frames[].self_cpu_ns / observed_self_cpu_ns

##### 名称

frames[].self_cpu_ns / observed_self_cpu_ns

##### 类型

integer ns

##### 必填

true

##### 行为与约束

完整返回调用/所有已观察片段的自身线程CPU；排除同协程子调用以及协程挂起期间的CPU。

### 返回值

#### diagnostic

##### 名称

diagnostic

##### 类型

table

##### 行为与约束

用于显式HTML/JSON产物，不是业务可修改的调度状态。

### 失败方式



### 限制与注意

- 火焰图表示累计栈权重；逐次曲线横轴调用开始时刻。窗口曲线按调用完成时刻分入1秒窗，空窗不补零，PARTIAL只代表保留片段。P99需要每窗至少1000完整调用；当前导出最多256条，因此不会显示该分位曲线。
- 尚不提供详细任务状态分解的精确全量仪表盘；当前runtime事件与运行片段是后续MQ/等待曲线的基础。

### 具体示例

#### 内部结果导出

##### 标题

内部结果导出

##### 适用语言/范围

c

##### 错误码/代码

```c
/* Called inside an owner-thread protected Lua output boundary. */
ws_profiler_push_result(collector, output);
```

### 实现状态

implemented

### 实现来源

src/diagnostics/profiler.c

### 适用语言/范围

Data

### 源码溯源

- `src/diagnostics/profiler.c`；SHA-256 `dd580e88f1c8dde4c5b724d66b850510d386cf720fb79f0e74cde48d61eb82ff`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


