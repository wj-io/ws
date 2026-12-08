# Profiler、monitor 与离线报告：报告与导出

本页归并原功能节点的完整契约，保留用途、签名、参数、返回、错误、限制、示例与源码溯源。

## 功能目录

- `PerformanceReport` — 显式生成可离线查看的测试与性能报告。（implemented）

---

## PerformanceReport

实现状态：**implemented**；契约来源：`docs/api/data/diagnostics.json`，条目 `profile-report`。

### 名称

PerformanceReport

### 完整签名

--report-dir DIR → index.html + summary.json + cases/...

### 分类

报告与导出

### 用途

显式生成可离线查看的测试与性能报告。

### 行为与约束

- 只有用户传--report-dir才创建产物，目录直接使用指定路径。HTML与JSON包含运行/用例状态、错误预览、日志和benchmark数据；每case/repetition完整详情在cases子目录，顶层保留有界摘要与artifact链接。
- HTML内置本地脚本、SVG图表和有界数据，不依赖CDN，不使用file:// fetch。展开性能区才构图：指令火焰图、函数排行、逐次调用散点、1秒窗口mean/P50/P95及样本足够时P99、coroutine运行时间线。P99当前受256条导出上限而不显示。
- 有样本时导出speedscope sampled profile，单位none、权重样本数；运行事件导出Chrome Trace JSON，可用于Perfetto。没有采集的视图显示未采集，不显示为0。报告默认不上传数据、不调用在线查看器。

### 参数

#### DIR

##### 名称

DIR

##### 类型

path

##### 必填

true

##### 行为与约束

显式报告目录，相对命令启动目录；可递归创建。

#### summary.schema_version

##### 名称

summary.schema_version

##### 类型

integer

##### 必填

true

##### 行为与约束

报告 schema 版本；当前固定为 1，读取方应拒绝未知主版本。

#### summary.results

##### 名称

summary.results

##### 类型

array

##### 必填

true

##### 行为与约束

每case/repetition有id/status/duration_ms/phase/log预览/artifact等。

#### cases/<case>/

##### 名称

cases/<case>/

##### 类型

directory

##### 必填

true

##### 行为与约束

完整结构化信息和性能导出，具体文件名由生成器给出。

### 返回值

#### files

##### 名称

files

##### 类型

offline artifacts

##### 行为与约束

index.html、summary.json及按需case和profile导出；默认没有任何报告文件。

### 失败方式

#### REPORT_IO / REPORT_DIRECTORY

##### 错误码/代码

REPORT_IO / REPORT_DIRECTORY

##### 行为与约束

目录、文件写入或序列化失败，命令返回2；不承诺所有文件事务回滚。

### 限制与注意

- 错误/日志按数据转义，不作为HTML或脚本执行。
- 已实现ws report只读摘要、显式重渲染和保守基线比较；JUnit、完整内存/分配GC分析仍为后续。比较只支持下述显式micro ns/op双门槛，不是通用统计置信度承诺。
- 重渲染不复制原case/profile；只保留安全且当前输出目录下存在的artifact链接，原报告位置另列source_run。

### 具体示例

#### 显式报告

##### 标题

显式报告

##### 适用语言/范围

sh

##### 错误码/代码

```sh
WS=$(make -s print-ws-path)
"$WS" test --config examples/testing/ws.tests.ws --profile lua-samples --report-dir build/test-report
# 离线打开 build/test-report/index.html
```

### 实现状态

implemented

### 实现来源

src/diagnostics/report.c

### 适用语言/范围

Shell

### 源码溯源

- `src/diagnostics/report.c`；SHA-256 `1a922cae39f284cfee947cc64b4dc3c242b01e7ce51fcc945d3076a5ea0535aa`；[实现归属](http://127.0.0.1:8770/p/ws/?node=diagnostics)。


