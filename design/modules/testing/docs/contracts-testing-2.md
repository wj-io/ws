# 业务测试与 benchmark：命令行

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `ws bench` — 在真实框架中运行显式声明的基准场景。（implemented）
- `ws test` — 自动发现WS测试，在真实框架的隔离进程中执行；默认显示终端汇总。（implemented）

---

## ws bench

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-bench-cli`。

### 名称

ws bench

### 完整签名

ws bench [--project DIR] [--module NAME ...] [--path PATH ...] [--config FILE] [--filter GLOB] [--timeout-ms N] [--report-dir DIR]

### 分类

命令行

### 用途

在真实框架中运行显式声明的基准场景。

### 行为与约束

- 一个repetition一个独立进程；同一进程内setup→warmup→计时重复操作→清理，不把进程/VM启动成本算进单次函数成本。默认正常GC，profile关闭；诊断轮与无profiler基线分开。
- 只执行suite.benchmarks。micro执行自适应同步batch，批间让出调度，ns/op使用批次累计计时，ops/s使用实际测量阶段时长；不输出伪造的逐次调用P99。rpc是同worker闭环驱动，fn返回才算完成，报告成功/错误、窗口内完成与late completion。
- 默认不生成报告文件。--report-dir直接在指定目录输出HTML/JSON；命令同样支持--list、--profile等选项。已保存的无profiler结果可用ws report做保守基线比较；开环恒定到达率和独立外部NIO负载机仍未实现。
- 与ws test使用相同的*.test.ws自动发现、隔离构建、helper跳过和module/path筛选，只执行已注册suite的benchmarks。

### 参数

#### --project DIR

##### 名称

--project DIR

##### 类型

path

##### 必填

false

##### 默认值

当前目录（自动发现模式）

##### 行为与约束

WS源码根；递归发现*.test.ws，自动检查并构建至该根/.ws-test/current。隐藏文件/目录、符号链接不作为发现入口；跳过build、vendor和node_modules子目录，与编译捕获保持一致。指定后不会使用生产产物作为测试执行根。

#### --module NAME

##### 名称

--module NAME

##### 类型

string[]

##### 必填

false

##### 默认值

全部module

##### 行为与约束

按最近package.wd的module名称筛选；可重复，多个名称取并集。与--path同时使用时取交集。 最多128项；未知module报错，存在但没有测试时成功。

#### --path PATH

##### 名称

--path PATH

##### 类型

path[]

##### 必填

false

##### 默认值

项目内全部测试

##### 行为与约束

相对project的文件或目录，可重复并去重；目录递归选择*.test.ws。选择不放宽module私有导入边界。 支持DIR/...递归；空目录或普通文件范围显示[no tests]，越根路径拒绝。最多128项。

#### --config FILE

##### 名称

--config FILE

##### 类型

path

##### 必填

false

##### 行为与约束

业务测试清单。 未显式指定时优先ws.tests.ws，否则兼容ws.test.lua；显式字段优先。

##### 默认值

project/ws.tests.ws优先，否则兼容project/ws.test.lua；均不存在则自动发现

#### --filter GLOB

##### 名称

--filter GLOB

##### 类型

string

##### 必填

false

##### 行为与约束

完整benchmark ID：文件::bench::名称。

##### 默认值

*

#### --timeout-ms N

##### 名称

--timeout-ms N

##### 类型

integer

##### 必填

false

##### 行为与约束

1..3600000ms，覆盖单repetition执行预算。

##### 默认值

warmup_ms+measure_ms+5000ms

#### --report-dir DIR

##### 名称

--report-dir DIR

##### 类型

path

##### 必填

false

##### 行为与约束

显式生成index.html/summary.json，每个repetition单独记录。

##### 默认值

不生成

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

沿用ws test的0/1/2；profile完整性另见诊断系统。结果为测量数据，不等于已配置/通过性能SLO。

### 失败方式

#### TEST_MICRO_ASYNC

##### 错误码/代码

TEST_MICRO_ASYNC

##### 行为与约束

micro计时函数企图yield或启动异步工作；改用rpc。

#### BENCH_NO_SAMPLES

##### 错误码/代码

BENCH_NO_SAMPLES

##### 行为与约束

测量阶段没有完成任何操作。

### 限制与注意

- 当前只有一个worker，driver占用同一worker，不能宣称测得排除驱动成本的服务器上限。
- warmup RPC会先drain再重置计数；超时不是取消callee，剩余工作仍受清理检查。
- 与ws test共用专用测试runtime/loader。*.test.ws可用ws.test，普通业务源继续受测试导入禁令约束。

### 具体示例

#### 运行并按需报告

##### 标题

运行并按需报告

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" bench --config examples/testing/ws.tests.ws
"$WS" bench --config examples/testing/ws.tests.ws --report-dir build/bench-report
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

## ws test

实现状态：**implemented**；契约来源：`docs/api/data/testing.json`，条目 `test-cli`。

### 名称

ws test

### 完整签名

ws test [--project DIR] [--module NAME ...] [--path PATH ...] [--config FILE] [--list] [--filter GLOB] [--timeout-ms N] [--report-dir DIR]

### 分类

命令行

### 用途

自动发现WS测试，在真实框架的隔离进程中执行；默认显示终端汇总。

### 行为与约束

- 每条 case 使用独立受监管进程，包含独立的 module VM、shared registry、logger 和临时配置目录。测试清单、runtime 配置及 suite 收集也在有硬超时的子进程内执行。父进程持续读取专用结果协议和有界 stdout/stderr，CPU 死循环、子进程崩溃或没有最终结果不会误判通过。
- 默认不生成 HTML、JSON、profile 或日志报告文件。只有显式 --report-dir DIR 才在该目录创建 index.html、summary.json 及相关 artifact；不额外创建 run-id 子目录。框架为隔离创建的系统临时目录会在用例结束后回收。
- unit 模式以被测 module 的真实 owner 身份执行私有测试，跳过生产 entry/init；integration 模式使用 __ws_test_driver，通过真实 module.call 与显式 fixture 协作。start 列表逐个等待 READY。初始化失败不会被 auto_restart 后的成功掩盖。
- 自动发现只选*.test.ws，生成*.test.lua；保持test.suite/case API。测试文件可引用其他测试文件（例如require "helper.test"）；普通源即使处于测试构建也不能引用测试文件或ws.test。module私有边界继续有效。普通table导出的测试助手允许被收集但不贡献case。生产同时继续阻止旧*_test.ws/*_test.lua。
- 无显式配置时自动建立unit测试宿主并跳过业务entry/init；--config保留fixture、预算及兼容清单能力。--project自动构建选中的测试及依赖后再收集，不需要手写逐文件列表或先手动build。普通build不会执行测试或生成工具。

### 参数

#### --project DIR

##### 名称

--project DIR

##### 类型

path

##### 必填

false

##### 默认值

当前目录（自动发现模式）

##### 行为与约束

WS源码根；递归发现*.test.ws，自动检查并构建至该根/.ws-test/current。隐藏文件/目录、符号链接不作为发现入口；跳过build、vendor和node_modules子目录，与编译捕获保持一致。指定后不会使用生产产物作为测试执行根。

#### --module NAME

##### 名称

--module NAME

##### 类型

string[]

##### 必填

false

##### 默认值

全部module

##### 行为与约束

按最近package.wd的module名称筛选；可重复，多个名称取并集。与--path同时使用时取交集。 最多128项；未知module报错，存在但没有测试时成功。

#### --path PATH

##### 名称

--path PATH

##### 类型

path[]

##### 必填

false

##### 默认值

项目内全部测试

##### 行为与约束

相对project的文件或目录，可重复并去重；目录递归选择*.test.ws。选择不放宽module私有导入边界。 支持DIR/...递归；空目录或普通文件范围显示[no tests]，越根路径拒绝。最多128项。

#### --config FILE

##### 名称

--config FILE

##### 类型

path

##### 必填

false

##### 行为与约束

可选可信WS配置（兼容Lua），提供runtime、预算和fixtures。--project启用自动发现时files项作为同路径fixture覆盖；无配置的unit测试自动建立宿主。

##### 默认值

project/ws.tests.ws优先，否则兼容project/ws.test.lua；均不存在则自动发现

#### --list

##### 名称

--list

##### 类型

flag

##### 必填

false

##### 行为与约束

只收集并列出 ID，不运行 case/hook。

##### 默认值

关闭

#### --filter GLOB

##### 名称

--filter GLOB

##### 类型

string

##### 必填

false

##### 行为与约束

匹配完整 case ID：source_root 相对测试路径::名称，按 fnmatch glob 规则。

##### 默认值

*

#### --timeout-ms N

##### 名称

--timeout-ms N

##### 类型

integer

##### 必填

false

##### 行为与约束

1..3600000ms，覆盖每条 case 的执行预算；不是 --max-steps。setup+body 共用预算，cleanup 另有预算。

##### 默认值

清单 defaults.timeout_ms，默认5000

#### --report-dir DIR

##### 名称

--report-dir DIR

##### 类型

path

##### 必填

false

##### 行为与约束

显式要求生成离线 HTML、JSON；目录相对命令启动目录，可含已有目录。文件写入失败使命令失败。

##### 默认值

不生成报告

### 返回值

#### exit_code

##### 名称

exit_code

##### 类型

integer

##### 行为与约束

0：所选执行均通过/skip，或自动发现没有测试；1：用例/收集失败；2：参数、计划准备（含构建）、协议、资源或报告错误，及显式--filter没有匹配用例。

### 失败方式

#### TIMEOUT / CRASH

##### 错误码/代码

TIMEOUT / CRASH

##### 行为与约束

父进程识别硬超时和异常退出，继续执行后续独立 case。

#### NO_TESTS

##### 错误码/代码

NO_TESTS

##### 行为与约束

默认空项目或只有助手时显示[no tests]并成功；显式--filter零匹配仍返回2，防止拼错筛选假绿。

#### REPORT_IO

##### 错误码/代码

REPORT_IO

##### 行为与约束

显式报告写入失败，返回2。

### 限制与注意

- 报告不是默认副作用。--help/-h 显示此子命令用法；性能采集选项见诊断系统。
- 私有导入沿用目录 package.wd 鉴权，不开放 debug、package.loaded 或跨 VM 函数引用。

### 具体示例

#### 终端执行与显式报告

##### 标题

终端执行与显式报告

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" test --project examples/testing/modules --module app
"$WS" test --project examples/testing/modules --module app --filter "*::计算金额"
"$WS" test --project examples/testing/modules --config examples/testing/ws.tests.ws --report-dir build/test-report
```

### 实现状态

implemented

### 实现来源

src/testing/runner.c

### 适用语言/范围

Shell

### 源码溯源

- `src/testing/runner.c`；SHA-256 `163cc77c506891d36ceacc45f3c464e95a06d1dacc93b1981eaecf2a9726a3b2`；[实现归属](http://127.0.0.1:8770/p/ws/?node=testing)。


