# 业务测试与 benchmark：基准声明

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `test.bench` — 声明同步短操作或真实RPC闭环场景。（implemented）

---

## test.bench

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-bench`。

### 名称

test.bench

### 完整签名

test.bench(name, fn [, options]) → Benchmark

### 分类

基准声明

### 用途

声明同步短操作或真实RPC闭环场景。

### 行为与约束

- before_each/after_each/defer对每个repetition执行一次，不是每次计时调用。每次fn调用默认代表一个操作；批处理按批计数，不接受随意填写的完成数量。fn中输入生成/断言/日志的成本计入测量。
- micro禁止yield和异步副作用，包括call/sleep/send/start/spawn/spawn_child和启动watcher；setup不受这项计时限制。rpc使用managed child任务并发调用，concurrency是操作并发而非OS线程数。
- 保存有界批次/延迟样本与未截断聚合计数。micro最多保留128批，rpc最多保留4096个延迟，截断显式标记；只有保留了全部调用样本才输出完整成功分位，P99还要求至少1000个样本。

### 参数

#### name

##### 名称

name

##### 类型

string

##### 必填

true

##### 行为与约束

非空名称，≤512字节，无NUL。

#### fn

##### 名称

fn

##### 类型

function(t)

##### 必填

true

##### 行为与约束

被重复调用的操作函数；返回值只保留有界sink。

#### options

##### 名称

options

##### 类型

plain table

##### 必填

false

##### 行为与约束

只允许 kind/warmup_ms/measure_ms/repeats/concurrency/timeout_ms/skip；未知字段使声明失败。

##### 默认值

{}

#### options.kind

##### 名称

options.kind

##### 类型

"micro" | "rpc"

##### 必填

false

##### 行为与约束

同步计时或真实managed RPC/异步场景。

##### 默认值

micro

#### options.warmup_ms

##### 名称

options.warmup_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

0..3600000ms，0显式不预热。

##### 默认值

1000

#### options.measure_ms

##### 名称

options.measure_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

1..3600000ms目标测量窗口。

##### 默认值

3000

#### options.repeats

##### 名称

options.repeats

##### 类型

integer

##### 必填

false

##### 行为与约束

1..1000个独立进程实验；单命令最多10000条case/repetition执行。

##### 默认值

5

#### options.concurrency

##### 名称

options.concurrency

##### 类型

integer

##### 必填

false

##### 行为与约束

1..1024，micro必须为1。

##### 默认值

1

#### options.timeout_ms

##### 名称

options.timeout_ms

##### 类型

integer

##### 必填

false

##### 行为与约束

1..3600000ms，可由--timeout-ms覆盖。

##### 默认值

执行器预算

#### options.skip

##### 名称

options.skip

##### 类型

string

##### 必填

false

##### 行为与约束

非空静态跳过原因（≤1024 字节，无 NUL）；提供时不执行该 benchmark。

##### 默认值

不跳过

### 返回值

#### descriptor

##### 名称

descriptor

##### 类型

Benchmark

##### 行为与约束

供suite.benchmarks使用。

#### result.benchmark

##### 名称

result.benchmark

##### 类型

table

##### 行为与约束

kind/operations/elapsed_ns/ops_per_second，micro另有work_ns/ns_per_op/batches/batch_samples；rpc有errors/late_completions/completed_in_window/latencies_ns及采样覆盖率。

### 失败方式

#### TEST_ARGUMENT

##### 错误码/代码

TEST_ARGUMENT

##### 行为与约束

参数类型、范围、数组结构或上下文状态错误时抛 Lua 错误。

#### 测试断言

##### 错误码/代码

测试断言

##### 行为与约束

断言先记录原生 sticky 失败，再抛私有错误标记；业务 pcall 吞掉错误也不会恢复通过。

### 限制与注意

- 不把batch均值当成逐次调用分布，不把超时当成功完成时长。改变GC/日志/输入属于不同实验。

### 具体示例

#### Lua兼容片段：业务测试文件

##### 标题

Lua兼容片段：业务测试文件

##### 适用语言/范围

lua

##### 错误码/代码

```lua
local test=require "ws.test"
return test.suite{name="算术",benchmarks={
  test.bench("加法",function() return 2+3 end,
    {kind="micro",warmup_ms=100,measure_ms=500,repeats=3}),
}}
```

### 实现状态

implemented

### 实现来源

lualib/ws/test.lua

### 适用语言/范围

Lua

### 源码溯源

- `lualib/ws/test.lua`；SHA-256 `c2cab12b336a056df63c7e301f1f8dc746f2f884c8662bda925c82ca381c1a7e`；[实现归属](http://127.0.0.1:8770/p/ws/?node=testing)。


